// The Twilight's Fall faction sheet (0.89.0; owner 2026-11-26 19:00: "you may also need to make a new faction sheet design to
// accommodate all the genome/paradigm/ability cards"). A king's sheet: the command sheet and the king's own pieces on the left;
// on the right the spliced cards in four rows of tiles - abilities (their technology colour), unit upgrades, genomes (exhausted
// dimmed), paradigms - every tile opens the card itself, drawn like the cards when they are spliced (ui/tf_cards). Face-down
// cards (the Veiled Heart) show their back to the other players. L1 / R1 the other players; X the classic sheet (objectives,
// technology page).
#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "core/input.h"
#include "engine/data.h"
#include "engine/query.h"
#include "engine/tf.h"
#include "gfx/font.h"
#include "ui/hits.h"
#include "ui/icons.h"
#include "ui/info_screens.h"
#include "ui/pcolors.h"
#include "ui/tf_cards.h"
#include "ui/theme.h"
#include "ui/widgets.h"

using namespace ti;

namespace {

const uint32_t kTechCol[4] = {rgb(80, 146, 240), rgb(84, 196, 100), rgb(228, 80, 70), rgb(238, 206, 70)};

// the kings' units' abilities, as printed (0.89.2: kept in the engine's texts - faction_text.cpp tfKingUnitText)
const char* kingUnitText(const char* key) { return tfKingUnitText(key); }

struct Tile {
    int deck = 0, card = -1;
    bool exhausted = false, hidden = false;
    Rect r{};
};

class TfSheet : public InfoScreen {
public:
    TfSheet(const Game& g, int human, int start, bool objectivesPage) : g_(g), human_(human), objectives_(objectivesPage) {
        for (int p : initiativeOrder(g)) order_.push_back(p);
        if (order_.empty())
            for (int p = 0; p < g.numPlayers; ++p) order_.push_back(p);
        const int want = start >= 0 ? start : human;
        for (size_t i = 0; i < order_.size(); ++i)
            if (order_[i] == want) sel_ = int(i);
    }
    bool update(const Input& in) override {
        if (classic_) {  // the classic sheet's secrets and technology page for this player (X): its own keys, B back here
            if (!classic_->update(in)) classic_.reset();
            return true;
        }
        if (open_ >= 0) {
            if (in.pressed(Btn::A) || in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.pressed(Btn::Y)) open_ = -1;
            if (in.pressed(Btn::Right) || in.pressed(Btn::Down)) open_ = std::min(int(tiles_.size()) - 1, open_ + 1);
            if (in.pressed(Btn::Left) || in.pressed(Btn::Up)) open_ = std::max(0, open_ - 1);
            return true;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) return false;
        const int n = int(order_.size());
        if (in.pressed(Btn::R1) || in.pressed(Btn::L1)) {
            sel_ = (sel_ + (in.pressed(Btn::R1) ? 1 : n - 1)) % std::max(1, n);
            cur_ = 0;
        }
        if (in.pressed(Btn::X)) {
            classic_ = makeClassicSheet();
            return true;
        }
        buildTiles();
        if (!tiles_.empty()) {
            auto step = [&](int dx, int dy) {  // the nearest tile that way
                const Rect& a = tiles_[size_t(cur_)].r;
                int best = -1;
                float bv = 1e9f;
                for (size_t i = 0; i < tiles_.size(); ++i) {
                    if (int(i) == cur_) continue;
                    const Rect& b = tiles_[i].r;
                    const float vx = float((b.x + b.w / 2) - (a.x + a.w / 2)), vy = float((b.y + b.h / 2) - (a.y + a.h / 2));
                    const float along = vx * float(dx) + vy * float(dy);
                    if (along <= 0.f) continue;
                    const float across = dx ? std::abs(vy) : std::abs(vx);
                    const float v = along + across * 2.5f;
                    if (v < bv) bv = v, best = int(i);
                }
                if (best >= 0) cur_ = best;
            };
            if (in.pressed(Btn::Right)) step(1, 0);
            if (in.pressed(Btn::Left)) step(-1, 0);
            if (in.pressed(Btn::Down)) step(0, 1);
            if (in.pressed(Btn::Up)) step(0, -1);
            if (in.pressed(Btn::A)) open_ = cur_;
        }
        return true;
    }
    void draw(Canvas& c, uint32_t now) override {
        if (classic_) {
            classic_->draw(c, now);
            return;
        }
        const int p = order_.empty() ? 0 : order_[size_t(sel_)];
        const Player& pl = g_.players[size_t(p)];
        c.fillRect(0, 0, c.width(), c.height(), theme::bg);
        const uint32_t pc = pcolours::base(pl.color);
        // ---- the header
        drawPanel(c, Rect{6, 4, 628, 44}, theme::panel, mix(theme::border, pc, 110), 8);
        if (icons::available()) drawFactionIcon(c, pl.faction, 12, 7, 38);
        const std::string name = pl.faction >= 0 ? kFactions[pl.faction].name : "Player";
        const int nw = drawText(c, FONT_LG, 58, 6, fitText(FONT_LG, name, 360), rgb(250, 250, 255));
        std::string who = p == human_ ? "You" : playerName(g_, p);
        who += std::string(" \xC2\xB7 ") + pcolours::info(pl.color).name;
        if (p == g_.speaker) who += " \xC2\xB7 speaker";
        if (p == g_.tf.tyrant) who += " \xC2\xB7 tyrant";
        if (pl.tf.home >= 0) who += std::string(" \xC2\xB7 ") + kFactions[pl.tf.home].name + " home";
        drawText(c, FONT_SM, 59, 29, fitText(FONT_SM, who, 420), mix(theme::dim, pc, 60));
        int sx = 58 + std::max(nw, 0) + 14;
        for (int8_t cd : pl.cards) {  // the strategy cards held
            if (sx > 430) break;
            drawText(c, FONT_SMB, sx, 10, std::to_string(cd + 1) + " " + strategyName(cd), ((pl.cardsUsed >> cd) & 1) ? theme::faint : theme::gold);
            sx += textWidth(FONT_SMB, std::to_string(cd + 1) + " " + strategyName(cd)) + 10;
        }
        drawTextAligned(c, FONT_LG, 430, 8, 196, Align::Right, std::to_string(pl.vp) + " VP", theme::gold);
        // ---- left: command sheet, faction technologies, the king's units
        const Rect L{6, 52, 196, 396};
        drawPanel(c, L, theme::panel, theme::border, 8);
        int y = L.y + 6;
        auto head = [&](const char* t) {
            drawText(c, FONT_SMB, L.x + 8, y, t, theme::gold);
            y += 17;
        };
        auto line = [&](const std::string& a, const std::string& b, uint32_t col = theme::text) {
            drawText(c, FONT_XS, L.x + 10, y, a, theme::dim);
            drawTextAligned(c, FONT_XS, L.x, y, L.w - 10, Align::Right, b, col);
            y += 13;
        };
        head("Command sheet");
        line("Tactic / fleet / strategy", std::to_string(pl.tactic) + " / " + std::to_string(pl.fleet) + " / " + std::to_string(pl.strategy));
        line("Trade goods", std::to_string(pl.tradeGoods));
        line("Commodities", std::to_string(pl.commodities) + " / " + std::to_string(commodityValue(g_, pl)));
        line("Action cards", std::to_string(pl.actionCards.size()));
        line("Secret objectives", std::to_string(pl.secrets.size()));
        // (0.90.02, owner 2026-11-29 22:24 "Captured units are not showing at the faction sheet play area") what this king holds
        // captured, by whose it was (the Ravenous Genome, Amalgamation, Vortexer, Bone Picked Clean, ...)
        if (!pl.captured.empty()) {
            line("Captured units", std::to_string(pl.captured.size()), theme::gold);
            for (const std::string& l : capturedLines(g_, p, true))
                for (const std::string& w : wrapMaxLines(l.c_str(), L.w - 26, 2)) {
                    drawText(c, FONT_XS, L.x + 18, y, w, rgb(214, 196, 150));
                    y += 11;
                }
        }
        y += 6;
        head("Faction technologies");
        static const char* kFt[2] = {"Wavelength", "Antimatter"};
        for (int k = 0; k < 2; ++k) {
            const bool own = (pl.tf.techs >> k) & 1;
            drawText(c, FONT_XS, L.x + 10, y, own ? "\xE2\x9C\x93" : "-", own ? theme::green : theme::faint);
            drawText(c, FONT_XS, L.x + 24, y, kFt[k], own ? theme::text : theme::faint);
            y += 13;
            for (const std::string& l : wrapMaxLines(kTfFactionTechText[k], L.w - 30, own ? 8 : 2)) {
                drawText(c, FONT_XS, L.x + 24, y, l, own ? theme::dim : theme::faint);
                y += 11;
            }
            y += 3;
        }
        y += 4;
        head("The king's units");
        for (UnitType t : {UnitType::Flagship, UnitType::Mech, UnitType::WarSun}) {
            const UnitDef& u = unitDef(g_, p, t);
            if (!u.name) continue;
            drawText(c, FONT_XS, L.x + 10, y, fitText(FONT_XS, std::string(unitTypeName(t)) + ": " + u.name, L.w - 20), theme::text);
            y += 12;
            std::string st;
            if (u.cost2 > 0) st += "cost " + std::to_string(u.cost2 / 2) + "  ";
            if (u.combat > 0) st += "combat " + std::to_string(u.combat) + (u.combatDice > 1 ? "x" + std::to_string(u.combatDice) : "") + "  ";
            if (u.move > 0 || unitMoveText(u) == "0") st += "move " + unitMoveText(u) + "  ";  // (0.90.0: the war sun's printed 0)
            if (u.capacity > 0) st += "cap " + std::to_string(u.capacity);
            drawText(c, FONT_XS, L.x + 18, y, fitText(FONT_XS, st, L.w - 26), theme::dim);
            y += 12;
            if (const char* ab = kingUnitText(u.key)) {
                const int room = std::max(1, (L.y + L.h - 8 - y) / 11 - (t == UnitType::Flagship ? 6 : 2));
                for (const std::string& l : wrapMaxLines(ab, L.w - 26, std::min(4, room))) {
                    drawText(c, FONT_XS, L.x + 18, y, l, rgb(190, 196, 212));
                    y += 11;
                }
            }
            y += 4;
            if (y > L.y + L.h - 20) break;
        }
        // ---- right: the spliced cards
        const Rect R = kRight;
        drawPanel(c, R, theme::panel, theme::border, 8);
        static const char* kHead[4] = {"Abilities", "Unit upgrades", "Genomes", "Paradigms"};
        const bool mine = p == human_;
        buildTiles();
        for (int d = 0; d < 4; ++d) {
            drawText(c, FONT_SMB, R.x + 8, secY_[d], std::string(kHead[d]) + " (" + std::to_string(secN_[d]) + ")", theme::gold);
            if (secN_[d] == 0) drawText(c, FONT_XS, R.x + 12, secY_[d] + 19, "none", theme::faint);
        }
        if (cur_ >= int(tiles_.size())) cur_ = std::max(0, int(tiles_.size()) - 1);
        for (size_t i = 0; i < tiles_.size(); ++i) drawTile(c, tiles_[i], int(i) == cur_, !mine && tiles_[i].hidden, int(i));
        // ---- the hint bar and the opened card
        if (open_ < 0 || open_ >= int(tiles_.size()))
            drawHintBar(c, {{"D-PAD", "Card"}, {"A", "Open"}, {"L1/R1", "Player"}, {"X", "Secrets, objectives"}, {"B", "Back"}});
        if (open_ >= 0 && open_ < int(tiles_.size())) {
            const Tile& t = tiles_[size_t(open_)];
            c.fillRect(0, 0, c.width(), c.height(), rgb(0, 0, 0), 190);
            tfcards::Kind k;
            tfcards::Face f;
            const bool back = (!mine && t.hidden) || !tfcards::tfFace(t.deck, t.card, k, f);
            if (back) k = tfcards::Kind(t.deck);
            const int w = 420;
            const int hgt = back ? w * 5 / 7 : tfcards::faceHeight(k, f, w);
            const Rect r{(c.width() - w) / 2, std::max(8, (c.height() - hgt) / 2 - 10), w, hgt};
            if (back) tfcards::back(c, k, r, now);
            else tfcards::face(c, k, f, r, now);
            if (t.exhausted) drawTextAligned(c, FONT_MDB, r.x, r.y + r.h + 6, r.w, Align::Center, "EXHAUSTED", theme::dim);
            else if (t.hidden && !back)
                drawTextAligned(c, FONT_MDB, r.x, r.y + r.h + 6, r.w, Align::Center, "FACE DOWN - no effect until you reveal it", theme::dim);
            drawHintBar(c, {{"D-PAD", "Next card"}, {"A", "Close"}, {"B", "Close"}});
        }
    }

private:
    static constexpr Rect kRight{208, 52, 426, 396};
    // the tiles of the player shown (also before the first draw: the keys work on them)
    void buildTiles() {
        tiles_.clear();
        const int p = order_.empty() ? 0 : order_[size_t(sel_)];
        const Player& pl = g_.players[size_t(p)];
        const Rect R = kRight;
        std::vector<int> cards[4];
        for (int d = 0; d < 4; ++d) cards[d] = tfCardsOf(g_, p, TfDeck(d));
        int rows = 0;  // three across; the rows shrink when there are many cards
        for (int d = 0; d < 4; ++d) rows += std::max(1, (int(cards[d].size()) + 2) / 3);
        const int avail = R.h - 12 - 4 * 17;
        const int th = std::max(22, std::min(58, avail / std::max(1, rows) - 4));
        const int tw = (R.w - 16 - 2 * 6) / 3;
        int y = R.y + 6;
        for (int d = 0; d < 4; ++d) {
            secY_[d] = y;
            secN_[d] = int(cards[d].size());
            y += 17;
            if (cards[d].empty()) {
                y += th + 4;
                continue;
            }
            for (size_t i = 0; i < cards[d].size(); ++i) {
                Tile t;
                t.deck = d;
                t.card = cards[d][i];
                const TfHand& h = pl.tf;
                t.hidden = (d == 0 && h.abHidden.has(t.card)) || (d == 1 && h.upHidden.has(t.card)) || (d == 2 && h.genHidden.has(t.card)) ||
                           (d == 3 && h.parHidden.has(t.card));
                t.exhausted = (d == 0 && h.abExhausted.has(t.card)) || (d == 2 && h.genExhausted.has(t.card));
                t.r = Rect{R.x + 8 + int(i % 3) * (tw + 6), y + int(i / 3) * (th + 4), tw, th};
                tiles_.push_back(t);
            }
            y += int((cards[d].size() + 2) / 3) * (th + 4);
        }
        if (cur_ >= int(tiles_.size())) cur_ = std::max(0, int(tiles_.size()) - 1);
    }
    int secY_[4] = {}, secN_[4] = {};
    std::unique_ptr<InfoScreen> makeClassicSheet() const;
    void drawTile(Canvas& c, const Tile& t, bool sel, bool faceDown, int index) {
        const Rect& r = t.r;
        hits::add(r, [this, index]() { cur_ = index; });  // (0.91.43: pointing only chooses - it opened the card when the mouse moved on it; a click presses A, which opens it)
        const tfcards::Kind kind = tfcards::Kind(t.deck);
        const uint32_t deckCol = tfcards::kindColour(kind);
        uint32_t bar = deckCol;
        if (t.deck == 0 && !faceDown) {
            const int tc = int(kTfAbilities[t.card].color);
            if (tc >= 0 && tc < 4) bar = kTechCol[tc];
        }
        const int a = t.exhausted ? 130 : 255;
        c.fillRoundRect(r.x, r.y, r.w, r.h, 5, sel ? theme::panelHi : rgb(12, 16, 30), 255);
        c.fillRoundRect(r.x, r.y, 5, r.h, 2, bar, a);
        if (sel) c.frameRoundRect(r.x, r.y, r.w, r.h, 5, theme::gold, 2);
        else c.frameRoundRect(r.x, r.y, r.w, r.h, 5, mix(theme::border, deckCol, 90), 1);
        std::string title, sub;
        if (faceDown) {
            title = "Face down";
            sub = tfcards::kindName(kind);
        } else {
            title = tfCardName(TfDeck(t.deck), t.card);
            const int o = tfCardOrigin(TfDeck(t.deck), t.card);
            if (t.deck == 1) sub = unitTypeName(kTfUpgrades[t.card].type);
            else if (t.deck == 2 || t.deck == 3) sub = (t.deck == 2 ? kTfGenomes[t.card].title : kTfParadigms[t.card].title);
            if (o >= 0) sub += std::string(sub.empty() ? "" : " \xC2\xB7 ") + factionShortName(o);
            if (t.exhausted) sub = "exhausted \xC2\xB7 " + sub;
            if (t.hidden) sub = "face down \xC2\xB7 " + sub;  // (0.89.1) the Veiled Heart variant: your own secret card
        }
        const bool tall = r.h >= 30;
        drawText(c, FONT_SMB, r.x + 9, r.y + (tall ? 3 : 4), fitText(FONT_SMB, title, r.w - 14), t.exhausted ? theme::dim : theme::text);
        if (tall) drawText(c, FONT_XS, r.x + 9, r.y + 19, fitText(FONT_XS, sub, r.w - 14), theme::dim, a);
        if (r.h >= 48 && !faceDown) {  // a line of the card's words
            const std::string words = tfCardText(TfDeck(t.deck), t.card);
            int yy = r.y + 32;
            for (const std::string& l : wrapMaxLines(words.c_str(), r.w - 14, (r.h - 34) / 11)) {
                drawText(c, FONT_XS, r.x + 9, yy, l, rgb(150, 158, 178), a);
                yy += 11;
            }
        }
    }
    static std::vector<std::string> wrapMaxLines(const char* s, int w, int n) {
        std::vector<std::string> l = wrapText(FONT_XS, s ? s : "", w);
        if (int(l.size()) > n) {
            l.resize(size_t(n));
            l.back() = fitText(FONT_XS, l.back() + " ...", w);
        }
        return l;
    }

    const Game& g_;
    int human_;
    bool objectives_;
    std::vector<int> order_;
    int sel_ = 0, cur_ = 0, open_ = -1;
    std::vector<Tile> tiles_;
    std::unique_ptr<InfoScreen> classic_;
};

}  // namespace

std::unique_ptr<InfoScreen> makeClassicFactionSheet(const Game& g, int human, int start, bool objectivesPage);  // info_screens.cpp

std::unique_ptr<InfoScreen> TfSheet::makeClassicSheet() const {
    return makeClassicFactionSheet(g_, human_, order_.empty() ? -1 : order_[size_t(sel_)], true);
}

std::unique_ptr<InfoScreen> makeTfSheet(const Game& g, int human, int start, bool objectivesPage) {
    return std::unique_ptr<InfoScreen>(new TfSheet(g, human, start, objectivesPage));
}
