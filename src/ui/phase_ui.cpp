#include "ui/phase_ui.h"

#include <algorithm>
#include <cstring>

#include "engine/query.h"
#include "engine/rules.h"
#include "gfx/font.h"
#include "ui/art_card.h"
#include "ui/cards.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/icons.h"
#include "ui/info_screens.h"
#include "ui/pcolors.h"
#include "ui/theme.h"
#include "ui/widgets.h"

using namespace ti;

namespace phaseui {
namespace {

uint32_t playerCol(const Game& g, int p) { return p >= 0 && p < g.numPlayers ? pcolours::base(g.players[size_t(p)].color) : theme::text; }

// a tick box
void tick(Canvas& c, int x, int y, bool on, int s = 11) {
    c.fillRect(x, y, s, s, rgb(8, 14, 24));
    c.frameRect(x, y, s, s, on ? holo::tint() : theme::dim, 1, on ? 255 : 150);
    if (on) {
        c.fillRect(x + 1, y + 1, s - 2, s - 2, holo::tint(), 235);
        c.line(float(x) + 2.5f, float(y) + 5.6f, float(x) + 4.6f, float(y) + 7.8f, rgb(6, 14, 24), 1.5f);
        c.line(float(x) + 4.6f, float(y) + 7.8f, float(x) + 8.6f, float(y) + 3.2f, rgb(6, 14, 24), 1.5f);
    }
}

// =================================================================== the strategy phase
class StrategyUI : public DecisionUI {
public:
    StrategyUI(const Game& g, const Decision& d) : DecisionUI(g, d) {
        for (const Option& o : d.options)
            if (o.id >= 0 && o.id < kStrategyCards && o.enabled) open_[o.id] = true;
        for (int k = kStrategyCards - 1; k >= 0; --k)
            if (open_[k]) cur_ = k;
    }
    bool fullScreen() const override { return true; }
    bool centred() const override { return false; }
    bool bareClickConfirms() const override { return false; }
    bool stepsWithKeys() const override { return true; }
    bool besideNothing() const override { return true; }
    int highlightedValue() const override { return cur_; }
    bool backAvailable() const override { return false; }
    Rect area() const override { return page_; }
    std::vector<std::pair<std::string, std::string>> hints() const override { return {{"D-PAD", "Card"}, {"A", "Take it"}}; }

    bool update(const Input& in, uint32_t) override {
        auto go = [&](int dir) {
            for (int i = 1; i <= kStrategyCards; ++i) {
                const int k = ((cur_ + dir * i) % kStrategyCards + kStrategyCards) % kStrategyCards;
                if (open_[k]) {
                    cur_ = k;
                    return;
                }
            }
        };
        if (cur_ < 0) return false;
        if (in.pressed(Btn::Right)) go(1);
        if (in.pressed(Btn::Left)) go(-1);
        if (in.pressed(Btn::Down) || in.pressed(Btn::Up)) {  // the other row: the nearest card still there
            const int row = 1 - cur_ / 4, col = cur_ % 4;
            for (int off = 0; off < 4; ++off) {
                const int a = col - off, b = col + off;
                const int k = a >= 0 && open_[row * 4 + a] ? row * 4 + a : b < 4 && open_[row * 4 + b] ? row * 4 + b : -1;
                if (k >= 0) {
                    cur_ = k;
                    break;
                }
            }
        }
        if ((in.pressed(Btn::A) || in.pressed(Btn::Start)) && open_[cur_]) {
            answer_ = Answer();
            answer_.picks = {cur_};
            return true;
        }
        return false;
    }

    void draw(Canvas& c, uint32_t) override {
        const std::string sub = d_.context.empty() ? "Its primary is yours on your turn; the others may follow its secondary" : d_.context;
        const Rect in = holo::page(c, d_.prompt, sub, 860, &page_);
        const int gap = 10, cw = std::min(184, (in.w - 24 - 3 * gap) / 4), ch = cards::strategyHeight(cw), rowH = ch + 20;
        const int x0 = in.x + (in.w - 4 * cw - 3 * gap) / 2, y0 = in.y + 9;
        for (int k = 0; k < kStrategyCards; ++k) {
            const Rect r{x0 + (k % 4) * (cw + gap), y0 + (k / 4) * rowH, cw, ch};
            const bool sel = k == cur_;
            const int owner = g_.cardOwner[k];
            if (sel) {
                c.fillRect(r.x - 4, r.y - 4, r.w + 8, rowH + 1, holo::tint(), 34);
                c.frameRect(r.x - 4, r.y - 4, r.w + 8, rowH + 1, mix(holo::tint(), rgb(255, 255, 255), 90), 2);
            }
            cards::strategyFull(c, k, r.x, r.y, cw, open_[k] ? 255 : 80);
            const int tg = g_.cardTradeGoods[k];
            const int ty = r.y + ch + 1;
            if (owner >= 0 && owner < g_.numPlayers) {
                const std::string t = "Taken by " + (owner == d_.player ? std::string("you") : playerName(g_, owner));
                const std::string s = fitText(FONT_XS, t, cw - 20);
                const int w = textWidth(FONT_XS, s) + 17, x = r.x + (cw - w) / 2;
                drawFactionIcon(c, g_.players[size_t(owner)].faction, x, ty, 14);
                drawText(c, FONT_XS, x + 17, ty + 1, s, theme::dim);
            } else if (!open_[k]) {
                drawTextAligned(c, FONT_XS, r.x, ty + 1, cw, Align::Center, "Can't be chosen now", theme::faint);
            } else if (tg > 0) {
                const std::string a = "+" + std::to_string(tg), b = cw >= 170 ? "on it - yours with the card" : "yours with it";
                const int w = textWidth(FONT_XS, a) + 16 + textWidth(FONT_XS, b), x = r.x + (cw - w) / 2;
                int xx = x + drawText(c, FONT_XS, x, ty + 1, a, holo::trim()) + 1;
                icons::draw(c, "trade_good", xx, ty + 1, 12);
                drawText(c, FONT_XS, xx + 15, ty + 1, b, holo::trim());
                const Rect tag{r.x + cw - 38, r.y + 3, 36, 17};  // (and on the card's corner)
                c.fillRoundRect(tag.x, tag.y, tag.w, tag.h, 8, rgb(20, 14, 4), 240);
                c.frameRoundRect(tag.x, tag.y, tag.w, tag.h, 8, holo::trim(), 1);
                icons::draw(c, "trade_good", tag.x + 5, tag.y + 2, 13);
                drawText(c, FONT_SMB, tag.x + 19, tag.y + 1, a, rgb(255, 224, 138));
            } else {
                drawTextAligned(c, FONT_XS, r.x, ty + 1, cw, Align::Center, "Available", sel ? theme::text : holo::tintText());
            }
            if (open_[k]) hits::addAction(Rect{r.x - 4, r.y - 4, r.w + 8, rowH + 1}, [this, k]() { cur_ = k; }, hits::Light::None);
        }
        // the foot: the picking order, the button
        const int footH = 42, footY = in.y + in.h - footH - 6, btnW = std::min(206, in.w * 26 / 100);
        // the words of the card under the cursor, large enough to read across the room
        if (cur_ >= 0) {
            const int ty = y0 + 2 * rowH + 2, room = footY - 15 - ty, half = (in.w - 40) / 2;
            const std::string words[2] = {strategyPrimary(cur_), strategySecondary(cur_)};
            for (int k = 0; k < 2; ++k) {
                const int x = in.x + 14 + k * (half + 12);
                drawCaps(c, FONT_CAP, x, ty, (k ? "Secondary" : std::to_string(cur_ + 1) + " " + strategyName(cur_) + " \xC2\xB7 primary"), k ? theme::dim : strategyCardColor(cur_), 1.2f);
                const FontData* f = &FONT_SM;
                std::vector<std::string> ls = wrapText(*f, words[k], half);
                if (int(ls.size()) * f->lineHeight + 15 > room) f = &FONT_XS, ls = wrapText(*f, words[k], half);
                int y = ty + 15;
                for (size_t i = 0; i < ls.size(); ++i) {
                    if (y + f->lineHeight > ty + room + 2) break;
                    const bool cut = y + 2 * f->lineHeight > ty + room + 2 && i + 1 < ls.size();
                    drawText(c, *f, x, y, cut ? fitText(*f, ls[i] + " ...", half) : ls[i], rgb(212, 222, 234));
                    y += f->lineHeight;
                }
            }
        }
        holo::label(c, in.x + 12, footY - 14, "Picking order");
        std::vector<int> order;
        for (int p : fromSpeaker(g_))
            if (!g_.players[size_t(p)].eliminated) order.push_back(p);
        const int n = std::max(1, int(order.size())), ox = in.x + 12, ow = in.w - 24 - btnW - 10, cellW = std::min(116, ow / n);
        for (int i = 0; i < int(order.size()); ++i) {
            const int p = order[size_t(i)];
            const Rect r{ox + i * cellW, footY, cellW - 5, footH};
            const bool now = p == d_.player;
            holo::glass(c, r, now ? 2 : 0, now ? holo::tint() : 0, 240, false);
            c.fillRect(r.x, r.y, 3, r.h, playerCol(g_, p));
            std::string has;
            for (int k = 0; k < kStrategyCards; ++k)
                if (g_.cardOwner[k] == p) has += (has.empty() ? "" : ", ") + std::to_string(k + 1) + (cellW >= 90 ? std::string(" ") + strategyName(k) : std::string());
            const std::string what = now ? "choosing now" : has.empty() ? "waiting" : has;
            const int tx = r.x + 26, tw = r.w - 30;
            drawFactionIcon(c, g_.players[size_t(p)].faction, r.x + 7, r.y + 5, 16);
            drawText(c, FONT_SMB, tx, r.y + 5, fitText(FONT_SMB, now ? "You" : playerName(g_, p), tw), theme::text);
            const std::string line = now && !has.empty() ? has + " + this" : what;
            drawText(c, FONT_XS, r.x + 8, r.y + 24, fitText(FONT_XS, line + (p == g_.speaker ? " \xE2\x98\x85" : ""), r.w - 12), now ? holo::tintText() : theme::dim);
        }
        const Rect btn{in.x + in.w - btnW - 12, footY + 4, btnW, footH - 8};
        holo::button(c, btn, cur_ >= 0 ? std::string("Take ") + strategyName(cur_) : "Take it", "A", holo::Btn_::Primary, true);
        hits::addButton(btn, Btn::A);
        if (!error_.empty()) drawTextAligned(c, FONT_XS, btn.x - 60, btn.y - 15, btn.w + 60, Align::Right, fitText(FONT_XS, error_, btn.w + 60), theme::red);
    }

private:
    bool open_[kStrategyCards] = {};
    int cur_ = -1;
    Rect page_{0, 28, 640, 420};
};

// =================================================================== the vote
VoteView g_vote;

class VoteUI : public DecisionUI {
public:
    VoteUI(const Game& g, const Decision& d) : DecisionUI(g, d) {
        view_.agenda = g.currentAgenda >= 0 ? g.currentAgenda : d.agenda;
        view_.player = d.player;
        view_.context = d_.context;
        for (const Option& o : d_.options) {
            VoteView::Outcome v;
            v.id = o.id;
            v.label = o.label;
            v.detail = o.detail;
            const size_t at = v.detail.find(" votes so far");
            if (at != std::string::npos) {  // ("21 votes so far. Reveal ...": the count goes to the right)
                size_t n = at;
                while (n > 0 && v.detail[n - 1] >= '0' && v.detail[n - 1] <= '9') --n;
                v.votes = std::atoi(v.detail.c_str() + n);
                const size_t dot = v.detail.find(". ", at);
                v.detail = v.detail.substr(0, n) + (dot == std::string::npos ? std::string() : v.detail.substr(dot + 2));
            }
            view_.outcomes.push_back(v);
        }
        g_vote = view_;
        avail_ = d.value;
        planets_ = readyPlanets(g, d.player);
    }
    bool fullScreen() const override { return true; }
    bool centred() const override { return false; }
    bool bareClickConfirms() const override { return false; }
    bool besideNothing() const override { return true; }
    bool backAvailable() const override { return false; }
    int highlightedValue() const override { return view_.outcomes.empty() ? -1 : view_.outcomes[size_t(view_.at)].id; }
    std::vector<std::pair<std::string, std::string>> hints() const override { return {{"\xE2\x86\x91\xE2\x86\x93", "Outcome"}, {"A", "Vote for it"}}; }

    bool update(const Input& in, uint32_t) override {
        const int n = int(view_.outcomes.size());
        if (!n) return false;
        if (in.pressed(Btn::Up)) view_.at = (view_.at + n - 1) % n;
        if (in.pressed(Btn::Down)) view_.at = (view_.at + 1) % n;
        if (in.pressed(Btn::L1)) view_.at = std::max(0, view_.at - 5);
        if (in.pressed(Btn::R1)) view_.at = std::min(n - 1, view_.at + 5);
        if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
            g_vote = view_;
            answer_ = Answer();
            answer_.picks = {view_.outcomes[size_t(view_.at)].id};
            return true;
        }
        return false;
    }
    void draw(Canvas& c, uint32_t now) override {
        const int rows = std::min(int(planets_.size()), 7);
        const VoteLayout l = drawVote(c, g_, view_, now, rows, std::to_string(avail_) + (avail_ == 1 ? " vote to cast" : " votes to cast"));
        // your planets, still to be chosen: the next step
        if (rows > 0 && l.list.h > 40) {
            holo::label(c, l.list.x, l.list.y, "Your ready planets");
            drawTextAligned(c, FONT_XS, l.list.x, l.list.y, l.list.w, Align::Right, "chosen after the outcome", theme::dim);
            const int rh = 16, cols = l.list.w >= 300 ? 2 : 1, cw = (l.list.w - (cols - 1) * 10) / cols, room = std::max(1, (l.list.h - 18) / rh);
            const int fit = cols > 1 ? std::min(room, std::max(4, (int(planets_.size()) + 1) / 2)) : room;
            for (size_t i = 0; i < planets_.size() && int(i) < fit * cols; ++i) {
                const int x = l.list.x + int(i) / fit * (cw + 10), y = l.list.y + 17 + int(i) % fit * rh, p = planets_[i];
                drawText(c, FONT_XS, x + 4, y + 1, fitText(FONT_XS, kPlanets[g_.planets[size_t(p)].def].name, cw - 50), theme::dim);
                drawResourceIcon(c, x + cw - 28, y + 7, 14, planetResources(g_, p), FONT_XS, false);
                drawResourceIcon(c, x + cw - 10, y + 7, 14, planetInfluence(g_, p), FONT_XS, true);
            }
        }
        const auto& o = view_.outcomes[size_t(view_.at)];
        holo::button(c, l.button, o.id == kAbstain ? "Abstain" : voteWords("Vote", o.label, l.button.w, "A"), "A", holo::Btn_::Primary, true);
        hits::addButton(l.button, Btn::A);
        int k = 0;
        for (const Rect& r : g_rows) {
            const int i = g_first + k++;
            hits::addAction(r, [this, i]() { view_.at = i; }, hits::Light::None);
        }
    }

    static std::vector<Rect> g_rows;  // the outcomes' rows as drawn last, from g_first on
    static int g_first;
    static constexpr int kAbstain = -100;

private:
    VoteView view_;
    int avail_ = 0;
    std::vector<int> planets_;
};
std::vector<Rect> VoteUI::g_rows;
int VoteUI::g_first = 0;

// =================================================================== "cancel it with Sabotage?"
class CancelUI : public DecisionUI {
public:
    CancelUI(const Game& g, const Decision& d) : DecisionUI(g, d) {}
    bool fullScreen() const override { return true; }
    bool centred() const override { return false; }
    bool bareClickConfirms() const override { return false; }
    bool besideNothing() const override { return true; }
    bool backAvailable() const override { return false; }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        return {{"A", "Let it happen"}, {"X", std::string("Play ") + kActionCards[d_.options[0].id].name}};
    }
    // (owner 2026-12-24: X plays Sabotage, Space lets it happen - Space is also Continue, so it can't be played by accident)
    bool update(const Input& in, uint32_t) override {
        if (!in.pressed(Btn::X) && !in.pressed(Btn::A) && !in.pressed(Btn::Start)) return false;
        answer_ = Answer();
        answer_.picks = {in.pressed(Btn::X) ? d_.options[0].id : -1};
        return true;
    }
    void draw(Canvas& c, uint32_t now) override {
        const int W = c.width(), who = d_.targetPlayer;
        c.fillRect(0, 24, W, 428, rgb(0, 0, 0), 150);
        hits::addBlock(Rect{0, 0, W, 452});
        const uint32_t col = playerCol(g_, who);
        // who plays what
        const Rect b{std::max(0, (W - 760) / 2), 44, std::min(W, 760), 42};
        for (int k = 0; k < 10; ++k)
            c.fillRect(b.x + b.w * k / 10, b.y, b.w * (k + 1) / 10 - b.w * k / 10, b.h, rgb(6, 12, 22), k == 0 || k == 9 ? 130 : 240);
        c.fillRect(b.x, b.y, b.w, 2, col);
        c.fillRect(b.x, b.y + b.h - 2, b.w, 2, col);
        int x = b.x + 24;
        if (who >= 0 && who < g_.numPlayers) {
            const std::string name = playerName(g_, who);
            const int pw = capsWidth(FONT_CAPB, name, 1.2f) + 54;
            const float fx = float(x), fy = float(b.y + 6), fw = float(pw), fh = float(b.h - 12);
            const float xs[4] = {fx + 10, fx + fw, fx + fw - 10, fx}, ys[4] = {fy, fy, fy + fh, fy + fh};
            c.fillPolygon(xs, ys, 4, shade(col, 0.62f));
            drawFactionIcon(c, g_.players[size_t(who)].faction, x + 13, b.y + b.h / 2 - 12, 24);
            drawCaps(c, FONT_CAPB, x + 42, b.y + (b.h - FONT_CAPB.lineHeight) / 2, name, rgb(255, 255, 255), 1.2f);
            x += pw + 14;
        }
        icons::draw(c, "action_card", x, b.y + b.h / 2 - 10, 20);
        x += 28;
        drawCaps(c, FONT_MDB, x, b.y + 4, "Plays an action card", theme::text, 1.4f);
        drawText(c, FONT_SM, x, b.y + 23, kActionCards[d_.card].name, pcolours::readable(col));
        // the card, large; your answer beside it
        const int cw = 220, boxW = std::min(330, W - cw - 50), x0 = (W - cw - 16 - boxW) / 2;
        tfcards::Kind k = tfcards::Kind::ActionCard;
        tfcards::Face f;
        const bool tf = kActionCards[d_.card].source == Source::TwilightsFall;
        if (tf ? tfcards::tfFace(5, d_.card, k, f) : tfcards::baseFace(tfcards::Deck::Action, d_.card, k, f)) drawFace(c, k, f, Rect{x0, 98, cw, 340}, now);
        const int sabo = d_.options[0].id;
        const std::string name = kActionCards[sabo].name;
        const std::vector<std::string> lines = wrapText(FONT_SM, "You hold " + name + ". Play it to cancel this card?", boxW - 28);
        const int h = 34 + int(lines.size()) * 16 + 10 + 30 + 8 + 30 + 14;
        const Rect box{x0 + cw + 16, 98 + (340 - h) / 2, boxW, h};
        holo::glass(c, box, 1, 0, 246);
        holo::label(c, box.x + 14, box.y + 9, "Your answer");
        int y = box.y + 28;
        for (const std::string& l : lines) {
            drawText(c, FONT_SM, box.x + 14, y, l, theme::text);
            y += 16;
        }
        y += 8;
        const Rect no{box.x + 14, y, boxW - 28, 30}, yes{box.x + 14, y + 38, boxW - 28, 30};
        holo::button(c, no, "Let it happen", "A", holo::Btn_::Primary, true);
        holo::button(c, yes, "Play " + name, "X", holo::Btn_::On, true);
        hits::addButton(no, Btn::A);
        hits::addButton(yes, Btn::X);
    }
};

}  // namespace

Rect drawFace(Canvas& c, tfcards::Kind k, const tfcards::Face& f, Rect box, uint32_t now, bool top, int alpha) {
    int w = box.w, h = tfcards::faceHeight(k, f, w);
    while (h > box.h && w > 80) h = tfcards::faceHeight(k, f, w -= 4);
    const Rect r{box.x + (box.w - w) / 2, top ? box.y : box.y + (box.h - h) / 2, w, h};
    tfcards::face(c, k, f, r, now, alpha);
    return r;
}

const VoteView& lastVote() { return g_vote; }

std::string voteWords(const std::string& verb, const std::string& outcome, int buttonW, const char* key) {
    const std::string s = verb + " " + outcome;
    return holo::buttonWidth(s, key, true) <= buttonW ? s : verb;
}

std::string outcomeName(const Game& g, int agenda, int o) {
    if (agenda < 0) return std::to_string(o);
    int shown = agenda;
    if (!std::strcmp(kAgendas[agenda].key, "covert") && g.covertAgenda >= 0) shown = g.covertAgenda;
    switch (kAgendas[shown].elect) {
        case Elect::ForAgainst: return o == 0 ? "For" : "Against";
        case Elect::Player: return playerName(g, o);
        case Elect::Planet:
        case Elect::NonHome:
        case Elect::NonHomePlanet: return o >= 0 && o < int(g.planets.size()) ? kPlanets[g.planets[size_t(o)].def].name : "?";
        case Elect::UnitUpgrade: return o >= 0 && o < kTechCount ? kTechs[o].name : std::to_string(o);
        case Elect::Law: return kAgendas[o].name;
        case Elect::ScoredSecret: return kObjectives[o].name;
        case Elect::StrategyCard: return strategyName(o);
        default: return std::to_string(o);
    }
}

VoteLayout drawVote(Canvas& c, const Game& g, const VoteView& v, uint32_t now, int listRows, const std::string& youCast) {
    VoteLayout out;
    const int a = v.agenda;
    const bool covert = a >= 0 && !std::strcmp(kAgendas[a].key, "covert") && g.covertAgenda >= 0;
    const int shown = covert && g.speaker == v.player ? g.covertAgenda : a;
    const bool law = shown >= 0 && kAgendas[shown].law;
    const Rect in = holo::page(c, std::string("Vote \xC2\xB7 ") + (a >= 0 ? kAgendas[a].name : ""), std::string(law ? "Law" : "Directive") + " \xC2\xB7 the speaker votes last", 830);
    const int cardW = in.w >= 700 ? 196 : 152, sideW = in.w >= 700 ? 178 : 142;
    // the agenda itself
    tfcards::Kind k = tfcards::Kind::Agenda;
    tfcards::Face f;
    const Rect cb{in.x + 12, in.y + 10, cardW, in.h - 22};
    if (shown >= 0 && tfcards::baseFace(tfcards::Deck::Agenda, shown, k, f)) {
        const Rect at = drawFace(c, k, f, cb, now, true);
        if (covert && g.speaker != v.player) {
            int y = at.y + at.h + 6;
            for (const std::string& l : wrapText(FONT_XS, "Only the speaker knows what is being voted on.", cardW)) drawText(c, FONT_XS, cb.x, y, l, holo::trim()), y += 13;
        }
    }
    const Rect mid{cb.x + cardW + 14, in.y + 10, in.w - cardW - sideW - 52, in.h - 20};
    const Rect side{in.x + in.w - sideW - 12, in.y + 10, sideW, in.h - 20};
    // what you have, and what was said before you (promises; the votes themselves are in the right column)
    int y = mid.y;
    {
        const std::string s = "You: ";
        int x = mid.x + drawText(c, FONT_SM, mid.x, y, s, theme::dim);
        drawText(c, FONT_SMB, x, y, fitText(FONT_SMB, youCast, mid.w - (x - mid.x)), theme::text);
        y += 18;
    }
    std::string note = v.context;
    {
        const std::string words = shown >= 0 ? std::string(agendaText(shown, false)) + " " : std::string();
        const size_t p = words.size() > 1 ? note.find(words) : std::string::npos;
        if (p != std::string::npos) note.erase(p, words.size());  // (they are on the card)
        const size_t bef = note.find(" Before you: ");
        if (bef != std::string::npos) note.erase(bef);
        const size_t have = note.find("You have ");
        const size_t end = have == std::string::npos ? have : note.find("ready planets.", have);
        if (end != std::string::npos) note.erase(have, end + 14 - have);
    }
    while (!note.empty() && note[0] == ' ') note.erase(0, 1);
    if (!note.empty()) {
        std::vector<std::string> ls = wrapText(FONT_XS, note, mid.w);
        if (ls.size() > 3) ls.resize(3), ls[2] = fitText(FONT_XS, ls[2] + " ...", mid.w);
        for (const std::string& l : ls) drawText(c, FONT_XS, mid.x, y, l, rgb(255, 205, 130)), y += 13;
        y += 3;
    }
    // the outcomes: large while there are few; a list that follows the cursor otherwise
    const int n = int(v.outcomes.size());
    const int reserve = listRows > 0 ? std::min(150, 24 + (listRows + 1) * 17) : 0;  // (room for the planets below)
    const int room = mid.y + mid.h - y - reserve;
    const bool tall = n * 44 <= room;
    const int rh = tall ? 44 : 22, fit = std::max(1, std::min(n, room / rh));
    const int first = std::max(0, std::min(n - fit, v.at - fit / 2));
    VoteUI::g_rows.clear();
    VoteUI::g_first = first;
    for (int i = first; i < first + fit; ++i) {
        const auto& o = v.outcomes[size_t(i)];
        const Rect r{mid.x, y, mid.w - (n > fit ? 8 : 0), rh - 4};
        const bool sel = i == v.at;
        if (sel) holo::row(c, r);
        else holo::glass(c, r, 0, 0, 220, false);
        const std::string right = o.id == VoteUI::kAbstain ? (tall ? "keep your planets ready" : "") : std::to_string(o.votes) + (o.votes == 1 ? " vote" : " votes") + (tall ? " so far" : "");
        const int rw = textWidth(FONT_XS, right);
        drawText(c, tall ? FONT_MDB : FONT_SMB, r.x + 10, r.y + 2, fitText(tall ? FONT_MDB : FONT_SMB, o.label, r.w - rw - 30), theme::text);
        drawTextAligned(c, FONT_XS, r.x, r.y + (tall ? 5 : 3), r.w - 10, Align::Right, right, o.votes ? holo::trim() : theme::dim);
        if (tall) drawText(c, FONT_XS, r.x + 10, r.y + 22, fitText(FONT_XS, o.detail, r.w - 20), sel ? rgb(212, 222, 234) : theme::dim);
        VoteUI::g_rows.push_back(r);
        y += rh;
    }
    if (n > fit) drawScrollBar(c, Rect{mid.x + mid.w - 4, y - fit * rh, 4, fit * rh - 4}, first, fit, n, [](int) {});
    if (!tall && v.at >= 0 && v.at < n && !v.outcomes[size_t(v.at)].detail.empty() && y + 28 < mid.y + mid.h) {  // (its words under the list)
        for (const std::string& l : wrapText(FONT_XS, v.outcomes[size_t(v.at)].detail, mid.w)) {
            if (y + 13 > mid.y + mid.h - reserve + 14) break;
            drawText(c, FONT_XS, mid.x, y, l, theme::dim);
            y += 13;
        }
    }
    out.list = Rect{mid.x, y + 4, mid.w, mid.y + mid.h - y - 4};
    // the table: who votes when, and for what
    holo::label(c, side.x, side.y, "The vote");
    std::vector<int> order;
    for (int i = 1; i <= g.numPlayers; ++i) order.push_back((std::max(0, int(g.speaker)) + i) % g.numPlayers);
    const int argent = playerOfFaction(g, "argent");
    if (argent >= 0 && g.phase == Phase::Agenda) {
        order.erase(std::remove(order.begin(), order.end(), argent), order.end());
        order.insert(order.begin(), argent);
    }
    const int btnH = 34, foot = 44;
    const int each = std::min(34, (side.h - 18 - btnH - foot) / std::max(1, int(order.size())));
    int sy = side.y + 18, total[2] = {0, 0};
    const std::string before = v.context;
    for (int p : order) {
        if (g.players[size_t(p)].eliminated) continue;
        const Rect r{side.x, sy, side.w, each - 4};
        const bool me = p == v.player;
        if (me) holo::row(c, r);
        c.fillRect(r.x, r.y, 3, r.h, playerCol(g, p));
        std::string what = me ? "voting now" : "waiting";
        const std::string nm = playerName(g, p);
        if (p < int(g.votedFor.size()) && g.votedFor[size_t(p)] != kNoVote) {
            const int o = g.votedFor[size_t(p)], cnt = p < int(g.voteCount.size()) ? g.voteCount[size_t(p)] : 0;
            what = std::to_string(cnt) + " for " + (covert && g.speaker != v.player && kAgendas[g.covertAgenda].elect != Elect::ForAgainst ? "an outcome" : outcomeName(g, a, o));
            if (o == 0 || o == 1) total[o] += cnt;
        } else if (!me && before.find(nm + " didn't vote") != std::string::npos) what = "didn't vote";
        else if (!me && before.find(nm + " voted in secret") != std::string::npos) what = "voted in secret";
        const std::string label = (me ? std::string("You") : nm) + (p == g.speaker ? " \xC2\xB7 speaker" : "");
        if (each >= 30) {
            drawText(c, FONT_SMB, r.x + 10, r.y + 1, fitText(FONT_SMB, label, r.w - 14), theme::text);
            drawText(c, FONT_XS, r.x + 10, r.y + 16, fitText(FONT_XS, what, r.w - 14), me ? holo::tintText() : theme::dim);
        } else {
            const int ww = std::min(r.w / 2, textWidth(FONT_XS, what));
            drawText(c, FONT_XS, r.x + 9, r.y + (r.h - 12) / 2, fitText(FONT_XS, label, r.w - ww - 16), theme::text);
            drawTextAligned(c, FONT_XS, r.x, r.y + (r.h - 12) / 2, r.w - 4, Align::Right, fitText(FONT_XS, what, ww), me ? holo::tintText() : theme::dim);
        }
        sy += each;
    }
    if (shown >= 0 && kAgendas[shown].elect == Elect::ForAgainst) {  // for against against, as one bar
        const int sum = total[0] + total[1], w = side.w;
        c.fillRect(side.x, sy + 4, w, 6, rgb(20, 30, 44));
        if (sum > 0) {
            const int fw = w * total[0] / sum;
            c.fillRect(side.x, sy + 4, fw, 6, rgb(70, 205, 104));
            c.fillRect(side.x + fw, sy + 4, w - fw, 6, rgb(226, 74, 66));
        }
        drawText(c, FONT_XS, side.x, sy + 12, "For " + std::to_string(total[0]), theme::dim);
        drawTextAligned(c, FONT_XS, side.x, sy + 12, side.w, Align::Right, "Against " + std::to_string(total[1]), theme::dim);
    }
    out.button = Rect{side.x, side.y + side.h - btnH, side.w, btnH};
    out.side = Rect{side.x, sy, side.w, out.button.y - sy};
    return out;
}

bool fits(const Game&, const Decision& d) {
    if (d.kind != DecisionKind::Pick || d.maxPick != 1 || d.minPick != 1 || d.options.empty()) return false;
    if (d.tag == Tag::StrategyPick) return true;
    if (d.tag == Tag::VoteOutcome) return true;
    if (d.tag == Tag::PlayActionCard && d.options.size() == 2 && d.options[1].id == -1 && d.options[0].id >= 0 && d.options[0].id < kActionCardCount && d.card >= 0 &&
        d.card < kActionCardCount && d.prompt.compare(0, 7, "Cancel ") == 0)
        return true;
    return false;
}

std::unique_ptr<DecisionUI> make(const Game& g, const Decision& d) {
    if (d.tag == Tag::StrategyPick) return std::unique_ptr<DecisionUI>(new StrategyUI(g, d));
    if (d.tag == Tag::VoteOutcome) return std::unique_ptr<DecisionUI>(new VoteUI(g, d));
    return std::unique_ptr<DecisionUI>(new CancelUI(g, d));
}

}  // namespace phaseui
