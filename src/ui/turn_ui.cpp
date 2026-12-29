#include "ui/turn_ui.h"

#include <algorithm>
#include <cstring>

#include "engine/query.h"
#include "gfx/font.h"
#include "ui/cards.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/icons.h"
#include "ui/pcolors.h"
#include "ui/theme.h"
#include "ui/widgets.h"

using namespace ti;

namespace turnui {
namespace {

constexpr int kTactical = 0, kEnd = 98, kPass = 99, kNegotiate = 650;
bool strategic(int id) { return id >= 10 && id < 18; }

bool starts(const std::string& s, const char* p) { return s.compare(0, std::strlen(p), p) == 0; }
bool has(const std::string& s, const char* p) { return s.find(p) != std::string::npos; }
std::string after(const std::string& s, const char* p) {
    std::string r = s.substr(std::strlen(p));
    if (!r.empty() && r[0] >= 'a' && r[0] <= 'z') r[0] = char(r[0] - 32);
    return r;
}

class TurnUI : public DecisionUI {
public:
    TurnUI(const Game& g, const Decision& d, CardHook card) : DecisionUI(g, d), card_(std::move(card)) {
        for (size_t i = 0; i < d_.options.size(); ++i) {
            const Option& o = d_.options[i];
            if (o.id == kTactical || strategic(o.id)) bar_.push_back(int(i));
            else if (o.id == kPass || o.id == kEnd) ends_.push_back(int(i));
            else if (o.id == kNegotiate) nego_ = int(i);
            else rows_.push_back({int(i), sourceOf(o)});
        }
        std::stable_sort(rows_.begin(), rows_.end(), [](const Row& a, const Row& b) { return a.src.order < b.src.order; });
        if (!rows_.empty()) bar_.push_back(kComponents);
        for (int i : ends_) bar_.push_back(i);
        if (nego_ >= 0) bar_.push_back(nego_);
        while (cur_ + 1 < int(bar_.size()) && !enabled(bar_[size_t(cur_)])) ++cur_;
    }

    bool update(const Input& in, uint32_t) override {
        if (confirmPass_) {
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) return pick(passIdx_);
            if (in.pressed(Btn::B)) confirmPass_ = false;
            return false;
        }
        if (clicked_ >= 0) {  // (another button of the row, clicked while the component actions are open)
            const int i = clicked_;
            clicked_ = -1;
            if (open_ && i < int(bar_.size())) {
                open_ = false;
                cur_ = i;
                return bar_[size_t(i)] == kComponents ? false : choose(bar_[size_t(i)]);
            }
        }
        if (open_) return updateWindow(in);
        const int n = int(bar_.size());
        if (n == 0) return false;
        if (in.pressed(Btn::Left) || in.pressed(Btn::Up)) step(-1);
        if (in.pressed(Btn::Right) || in.pressed(Btn::Down)) step(1);
        if (in.pressed(Btn::A)) {
            const int b = bar_[size_t(cur_)];
            if (b == kComponents) {
                open_ = true;
                return false;
            }
            return choose(b);
        }
        return false;
    }

    int highlightedValue() const override {
        const int o = current();
        return o >= 0 ? d_.options[size_t(o)].id : -1;
    }
    bool backAvailable() const override { return open_ || confirmPass_; }
    bool bareClickConfirms() const override { return false; }
    Rect area() const override { return open_ ? windowRect() : consoleRect(); }
    bool ownsConsole() const override { return true; }
    bool besideNothing() const override { return true; }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (confirmPass_) return {{"A", "Pass"}, {"B", "Keep playing"}};
        if (open_) return {{"A", "Do it"}, {"B", "Back to your turn"}};
        return {{"A", "Choose"}};
    }

    void draw(Canvas& c, uint32_t now) override {
        if (open_) drawWindow(c, now);
        else drawPrompt(c, now);
        if (confirmPass_) drawConfirm(c);
    }

    // the console: the actions on the left, looking and dealing on the right
    void drawConsole(Canvas& c, Rect r, bool canUndo, uint32_t now) override {
        holo::console(c, r);
        const int h = std::min(26, r.h - 8), y = r.y + (r.h - h) / 2 + 1;
        const bool wide = r.w >= 760;
        const int gap = wide ? 6 : 4;
        // the right end first: View the map, Negotiations, Undo
        int right = r.x + r.w - 20;
        auto rightBtn = [&](const std::string& label, const char* pad, Btn b) {
            const int w = holo::buttonWidth(label, pad) - (wide ? 0 : 6);
            right -= w;
            holo::button(c, Rect{right, y, w, h}, label, pad);
            hits::addButton(Rect{right, y, w, h}, b);
            right -= gap;
        };
        rightBtn("Undo", "B", Btn::B);
        if (!canUndo) c.fillRect(right + gap, y, r.x + r.w - 20 - right - gap, h, mix(holo::palette().metal, 0, 150), 150);
        int negoAt = -1;
        for (size_t i = 0; i < bar_.size(); ++i)
            if (nego_ >= 0 && bar_[i] == nego_) negoAt = int(i);
        if (negoAt >= 0) {
            const std::string key = keyboardKeys() ? "KEY-NEGO" : "";
            const int w = holo::buttonWidth("Negotiations", key) + 18;
            right -= w;
            button(c, Rect{right, y, w, h}, negoAt, "Negotiations", key, "nego", now);
            right -= gap;
        }
        rightBtn(wide ? "View the map" : "Map", "R2", Btn::R2);
        // the actions
        int x = r.x + 20;
        for (int pass = 0; pass < 2; ++pass) {  // (a first pass with the whole words; short ones when they don't fit)
            const bool brief = pass == 1;
            int need = 0;
            for (size_t i = 0; i < bar_.size(); ++i)
                if (int(i) != negoAt) need += widthOf(int(i), brief) + gap;
            if (x + need > right && !brief) continue;
            for (size_t i = 0; i < bar_.size(); ++i) {
                if (int(i) == negoAt) continue;
                std::string icon;
                const std::string text = words(int(i), brief, icon);
                const int w = std::min(widthOf(int(i), brief), std::max(30, right - x));
                button(c, Rect{x, y, w, h}, int(i), text, "", icon, now);
                x += w + gap;
            }
            break;
        }
    }

private:
    static constexpr int kComponents = -7;
    struct Row {
        int opt;
        Source src;
    };
    CardHook card_;
    std::vector<int> bar_, ends_;
    std::vector<Row> rows_;
    int nego_ = -1, cur_ = 0, sel_ = 0, scroll_ = 0, passIdx_ = -1, shown_ = 1, clicked_ = -1;
    bool open_ = false, confirmPass_ = false;

    bool enabled(int b) const { return b == kComponents || (b >= 0 && d_.options[size_t(b)].enabled); }
    void step(int dir) {
        const int n = int(bar_.size());
        for (int k = 0; k < n; ++k) {
            cur_ = (cur_ + dir + n) % n;
            if (enabled(bar_[size_t(cur_)])) break;
        }
    }
    int current() const {
        if (open_) return sel_ >= 0 && sel_ < int(rows_.size()) ? rows_[size_t(sel_)].opt : -1;
        const int b = cur_ >= 0 && cur_ < int(bar_.size()) ? bar_[size_t(cur_)] : -1;
        return b >= 0 ? b : -1;
    }
    bool choose(int opt) {
        if (opt < 0) return false;
        const Option& o = d_.options[size_t(opt)];
        if (!o.enabled) {
            setError(o.detail.empty() ? "You can't do that now." : o.detail);
            return false;
        }
        if (o.id == kPass && d_.options.size() > 1) {  // (0.30.0: passing asks first)
            passIdx_ = opt;
            confirmPass_ = true;
            return false;
        }
        return pick(opt);
    }
    bool pick(int opt) {
        confirmPass_ = false;
        answer_ = Answer();
        answer_.picks = {d_.options[size_t(opt)].id};
        return true;
    }

    std::string words(int i, bool brief, std::string& icon) const {
        const int b = bar_[size_t(i)];
        icon.clear();
        if (b == kComponents) {
            icon = "action_card";
            return (brief ? "Component \xC2\xB7 " : "Component action \xC2\xB7 ") + std::to_string(rows_.size());
        }
        const Option& o = d_.options[size_t(b)];
        if (strategic(o.id)) {
            icon = "strategy" + std::to_string(o.id - 10);
            const std::string name = starts(o.label, "Strategic action: ") ? after(o.label, "Strategic action: ") : o.label;
            return brief ? name : "Strategic \xC2\xB7 " + name;
        }
        if (o.id == kTactical) return brief ? "Tactical" : "Tactical action";
        if (o.id == kPass) return "Pass";
        return o.label;
    }
    int widthOf(int i, bool brief) const {
        std::string icon;
        const std::string t = words(i, brief, icon);
        return holo::buttonWidth(t, "") + (icon.empty() ? 0 : icon.compare(0, 8, "strategy") == 0 ? 26 : 18);
    }
    void button(Canvas& c, Rect r, int i, const std::string& text, const std::string& key, const std::string& icon, uint32_t) {
        const int b = bar_[size_t(i)];
        const bool on = !open_ && i == cur_, off = !enabled(b);
        const int iw = icon.empty() ? 0 : icon.compare(0, 8, "strategy") == 0 ? 24 : 16;
        // the plate, then the picture and the words side by side
        holo::button(c, r, "", "", open_ && b == kComponents ? holo::Btn_::On : on ? holo::Btn_::On : off ? holo::Btn_::Off : holo::Btn_::Plain);
        const int kw = key.empty() ? 0 : holo::keyWidth(key) + 7;
        const std::string s = fitText(FONT_SM, text, r.w - 10 - iw - kw);
        int x = r.x + (r.w - textWidth(FONT_SM, s) - iw - (iw ? 5 : 0) - kw) / 2;
        const int cy = r.y + r.h / 2;
        if (icon == "nego") {  // (two people and a line between them: the web)
            const uint32_t col = holo::tintText();
            c.ring(float(x + 3), float(cy), 2.6f, 1.2f, col);
            c.ring(float(x + 12), float(cy - 4), 2.6f, 1.2f, col);
            c.ring(float(x + 12), float(cy + 4), 2.6f, 1.2f, col);
            c.line(float(x + 5), float(cy - 1), float(x + 10), float(cy - 3), col, 1.1f);
            c.line(float(x + 5), float(cy + 1), float(x + 10), float(cy + 3), col, 1.1f);
        } else if (iw == 24) {
            const int ch = cards::strategyHeight(24);
            cards::strategy(c, std::atoi(icon.c_str() + 8), x, cy - ch / 2, 24);
        } else if (iw) {
            icons::draw(c, icon, x, cy - 7, 14);
        }
        if (iw) x += iw + 5;
        drawText(c, FONT_SM, x, r.y + (r.h - FONT_SM.lineHeight) / 2, s, off ? theme::faint : rgb(226, 236, 246));
        if (kw) holo::key(c, x + textWidth(FONT_SM, s) + 7, cy - 7, key);
        // (0.91.77, owner: "component actions, when clicked on, closes immediately when I move the mouse away from the component action button":
        // pointing at a button of the row closed the window) with the window open only a click on one does something
        if (open_) hits::addAction(r, [this, i]() { clicked_ = i; });
        else hits::add(r, [this, i]() { cur_ = i; });
    }

    // over the console: what the button under the cursor does
    void drawPrompt(Canvas& c, uint32_t) {
        const Rect con = consoleRect();
        const int o = current();
        const int b = cur_ >= 0 && cur_ < int(bar_.size()) ? bar_[size_t(cur_)] : -1;
        std::string text = o >= 0 ? d_.options[size_t(o)].detail
                           : b == kComponents ? "Action cards, leaders, relics, technologies and the rest - everything the game offers you this turn." : "";
        const std::string head = d_.prompt;
        // (clear of the game's log at the left and the side column at the right, however narrow the screen)
        const int W = gameLayoutW() > 0 ? gameLayoutW() : theme::screenW();
        const int x0 = std::max(con.x + (con.w - std::min(620, con.w - 60)) / 2, 214), x1 = std::min(con.x + con.w - (x0 - con.x), W - 224);
        const int w = std::max(300, x1 - x0);
        std::vector<std::string> lines = wrapText(FONT_SM, text, w - 28);
        if (lines.size() > 3) lines.resize(3), lines[2] = fitText(FONT_SM, lines[2] + " ...", w - 28);
        std::string note = !error_.empty() ? error_ : d_.context;
        const size_t cut = note.find(kRedNote);
        if (cut != std::string::npos) note.erase(cut, 1);
        std::vector<std::string> notes = wrapText(FONT_XS, note, w - 28);
        if (notes.size() > 3) notes.resize(3);
        const int h = 24 + int(lines.size()) * 15 + int(notes.size()) * 13 + (notes.empty() ? 0 : 4);
        const Rect r{x0, con.y - h - 6, w, h};
        holo::glass(c, r, 1, 0, 244);
        const int hw = capsWidth(FONT_CAPB, head, 1.3f), kw = holo::keyWidth("A");
        const int hx = r.x + (r.w - hw - kw - 8) / 2;
        drawCaps(c, FONT_CAPB, hx, r.y + 4, head, holo::tintText(), 1.3f);
        holo::key(c, hx + hw + 8, r.y + 4, "A");
        int y = r.y + 21;
        for (const std::string& l : lines) {
            drawTextAligned(c, FONT_SM, r.x, y, r.w, Align::Center, l, theme::text);
            y += 15;
        }
        y += 2;
        for (const std::string& l : notes) {
            drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, l, error_.empty() ? rgb(255, 205, 130) : rgb(255, 170, 160));
            y += 13;
        }
    }

    // ---- the component actions
    static Rect con_() { return consoleRect(); }
    static Rect windowRect() {
        const int W = gameLayoutW() > 0 ? gameLayoutW() : theme::screenW(), top = decisionPanelTop(), bottom = consoleRect().y - 10;
        const int w = std::min(W - 24, std::max(616, W * 79 / 100));
        return Rect{(W - w) / 2, top + 4, w, bottom - top - 4};
    }
    bool updateWindow(const Input& in) {
        const int n = int(rows_.size());
        if (in.pressed(Btn::B)) {
            open_ = false;
            return false;
        }
        if (n == 0) return false;
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        if (in.pressed(Btn::L1)) sel_ = std::max(0, sel_ - 6);
        if (in.pressed(Btn::R1)) sel_ = std::min(n - 1, sel_ + 6);
        if (in.pressed(Btn::A)) return choose(rows_[size_t(sel_)].opt);
        return false;
    }
    void drawWindow(Canvas& c, uint32_t now) {
        const Rect r = windowRect();
        c.fillRect(0, 0, c.fullWidth(), con_().y, rgb(0, 0, 0), 120);  // (the game behind it, dimmed)
        const Rect in = holo::window(c, r, "Component action", "everything the game offers on your turn, grouped by where it comes from");
        hits::addBlock(r);
        const int side = std::max(176, r.w * 27 / 100);
        const Rect list{in.x + 12, in.y + 8, in.w - side - 40, in.h - 16};
        // the rows, with a heading where a new group starts
        const int rowH = 19, headH = 21, noteH = 14;
        struct Line {
            int kind;  // 0 heading, 1 row, 2 the note under the free ones
            int row;
        };
        std::vector<Line> lines;
        for (size_t i = 0; i < rows_.size(); ++i) {
            if (i == 0 || std::strcmp(rows_[i].src.group, rows_[i - 1].src.group)) {
                if (i && rows_[i - 1].src.free) lines.push_back({2, -1});
                lines.push_back({0, int(i)});
            }
            lines.push_back({1, int(i)});
        }
        if (!rows_.empty() && rows_.back().src.free) lines.push_back({2, -1});
        auto heightOf = [&](const Line& l) { return l.kind == 0 ? headH : l.kind == 1 ? rowH : noteH; };
        int at = 0, total = 0;
        for (size_t k = 0; k < lines.size(); ++k) {
            if (lines[k].kind == 1 && lines[k].row == sel_) at = int(k);
            total += heightOf(lines[k]);
        }
        // the chosen row in sight (its heading too when it is the first of its group)
        const int want = at > 0 && lines[size_t(at - 1)].kind == 0 ? at - 1 : at;
        if (want < scroll_) scroll_ = want;
        for (;;) {
            int h = 0;
            for (int k = scroll_; k <= at; ++k) h += heightOf(lines[size_t(k)]);
            if (h <= list.h || scroll_ >= at) break;
            ++scroll_;
        }
        if (total <= list.h) scroll_ = 0;
        int y = list.y;
        shown_ = 0;
        const int me = d_.player;
        for (int k = scroll_; k < int(lines.size()); ++k) {
            const Line& l = lines[size_t(k)];
            const int h = heightOf(l);
            if (y + h > list.y + list.h) break;
            ++shown_;
            if (l.kind == 0) {
                const Source& s = rows_[size_t(l.row)].src;
                int x = list.x;
                if (s.free) {
                    c.frameRect(x, y + 5, 32, 13, theme::green, 1);
                    drawCaps(c, FONT_CAP, x + 5, y + 5, "Free", theme::green, 1.f);
                    x += 39;
                } else if (!std::strcmp(s.icon, "faction") && me >= 0 && me < g_.numPlayers) {
                    drawFactionIcon(c, g_.players[size_t(me)].faction, x, y + 3, 16);
                    x += 22;
                } else if (*s.icon && icons::draw(c, s.icon, x, y + 4, 14)) {
                    x += 22;
                }
                drawCaps(c, FONT_CAP, x, y + 5, s.group, s.free ? rgb(123, 224, 143) : holo::trim(), 1.5f);
            } else if (l.kind == 2) {
                drawText(c, FONT_XS, list.x + 8, y, "Use any of these first: you still take your action afterwards.", theme::dim);
            } else {
                const Row& row = rows_[size_t(l.row)];
                const Option& o = d_.options[size_t(row.opt)];
                const Rect rr{list.x, y, list.w, rowH - 1};
                hits::add(rr, [this, i = l.row]() { sel_ = i; });
                if (l.row == sel_) holo::row(c, rr);
                const int nw = std::min(textWidth(FONT_SMB, row.src.name), rr.w * 45 / 100);
                drawText(c, FONT_SMB, rr.x + 8, y + 1, fitText(FONT_SMB, row.src.name, nw), o.enabled ? theme::text : theme::faint);
                std::string t = o.detail;
                drawTextAligned(c, FONT_XS, rr.x + nw + 20, y + 2, rr.w - nw - 28, Align::Right, fitText(FONT_XS, t, rr.w - nw - 28), theme::dim);
            }
            y += h;
        }
        drawScrollBar(c, Rect{list.x + list.w + 6, list.y, 4, list.h}, scroll_, std::max(1, shown_), int(lines.size()),
                      [this](int dir) { sel_ = std::max(0, std::min(int(rows_.size()) - 1, sel_ + dir * 8)); });
        // the chosen one, large: its card, its words, the button
        const Rect d{in.x + in.w - side - 12, in.y + 8, side, in.h - 16};
        c.vline(d.x - 8, d.y, d.y + d.h, theme::border);
        const Row& row = rows_[size_t(sel_)];
        const Option& o = d_.options[size_t(row.opt)];
        const Rect btn{d.x, d.y + d.h - 32, d.w, 32};
        int dy = d.y;
        const int cardH = std::min(d.h - 32 - 70, d.w * 14 / 10);
        const bool drew = card_ && card_(c, Rect{d.x, d.y, d.w, cardH}, o.id, now);
        if (drew) dy += cardH + 8;
        for (const std::string& t : wrapText(FONT_MDB, row.src.name, d.w)) {
            if (dy + 18 > btn.y - 20) break;
            drawText(c, FONT_MDB, d.x, dy, t, theme::text);
            dy += 18;
        }
        if (!drew) {  // (a card has its words on it)
            dy += 2;
            for (const std::string& t : wrapText(FONT_SM, o.detail, d.w)) {
                if (dy + 15 > btn.y - 20) break;
                drawText(c, FONT_SM, d.x, dy, t, rgb(201, 213, 226));
                dy += 15;
            }
        }
        if (!error_.empty()) {
            for (const std::string& t : wrapText(FONT_SM, error_, d.w)) {
                if (dy + 15 > btn.y - 4) break;
                drawText(c, FONT_SM, d.x, dy, t, rgb(255, 170, 160));
                dy += 15;
            }
        }
        drawText(c, FONT_XS, d.x, btn.y - 17, fitText(FONT_XS, row.src.free ? "Doesn't use your action." : "Uses your action for this turn.", d.w),
                 row.src.free ? rgb(123, 224, 143) : theme::dim);
        holo::button(c, btn, row.src.free ? "Use it" : "Do it", "A", o.enabled ? holo::Btn_::Primary : holo::Btn_::Off, true);
        hits::addButton(btn, Btn::A);
    }

    void drawConfirm(Canvas& c) {
        const Rect con = consoleRect();
        const int w = 380, h = 104;
        const Rect r{con.x + (con.w - w) / 2, con.y - h - 26, w, h};
        hits::addBackdrop(Rect{0, 0, c.fullWidth(), c.height()}, [this] { confirmPass_ = false; });
        const Rect in = holo::window(c, r, "Pass for the rest of the round?", "", holo::trim());
        hits::addBlock(r);
        drawTextAligned(c, FONT_SM, in.x, in.y + 10, in.w, Align::Center, "You take no more actions until the next round.", theme::text);
        const int bw = (w - 36) / 2, by = in.y + in.h - 38;
        const Rect a{r.x + 12, by, bw, 28}, b{r.x + 24 + bw, by, bw, 28};
        holo::button(c, a, "Pass", "A", holo::Btn_::Primary, true);
        holo::button(c, b, "Keep playing", "B");
        hits::addButton(a, Btn::A);
        hits::addButton(b, Btn::B);
    }
};

}  // namespace

Source sourceOf(const Option& o) {
    const std::string& l = o.label;
    const bool free = has(o.detail, "oesn't use your action") || has(o.detail, "not use your action");
    if (free) {
        std::string n = l;
        for (const char* p : {"Breakthrough: ", "Monument: "})
            if (starts(n, p)) n = after(n, p);
        return {"Doesn't use your action", "", 0, true, n};
    }
    if (starts(l, "Action card: ")) return {"Action cards", "action_card", 1, false, after(l, "Action card: ")};
    if (has(l, "(hero)") || has(l, "(agent)") || has(l, "(commander)") || starts(l, "Hero") || starts(l, "Agent") || starts(l, "Commander"))
        return {"Leaders", "faction", 2, false, l};
    if (starts(l, "Technology: ")) return {"Technologies", "propulsion", 4, false, after(l, "Technology: ")};
    if (starts(l, "Breakthrough: ")) return {"Breakthroughs", "faction", 5, false, after(l, "Breakthrough: ")};
    if (starts(l, "Relic fragments: ")) return {"Relic fragments", "cultural", 7, false, after(l, "Relic fragments: ")};
    if (starts(l, "Relic: ")) return {"Relics", "relic", 6, false, after(l, "Relic: ")};
    if (starts(l, "Star Charts: ")) return {"Star charts", "frontier", 8, false, after(l, "Star Charts: ")};
    if (starts(l, "Play ")) return {"Promissory notes", "promissory", 9, false, after(l, "Play ")};
    if (starts(l, "Promissory note: ")) return {"Promissory notes", "promissory", 9, false, after(l, "Promissory note: ")};
    if (o.id == 5000) return {"Exploration cards", "industrial", 10, false, l};
    if (starts(l, "Legendary: ") || starts(l, "Legendary planet: ")) return {"Legendary planets", "legendary_complete", 11, false, after(l, starts(l, "Legendary: ") ? "Legendary: " : "Legendary planet: ")};
    if (starts(l, "Monument: ")) return {"Monuments", "", 12, false, after(l, "Monument: ")};
    if (starts(l, "Superweapon: ")) return {"Superweapons", "warfare", 13, false, after(l, "Superweapon: ")};
    if (starts(l, "Paradigm: ")) return {"Paradigms", "", 13, false, after(l, "Paradigm: ")};
    if (starts(l, "Genome: ")) return {"Genomes", "", 14, false, after(l, "Genome: ")};
    if (starts(l, "Law: ")) return {"Laws", "agenda", 15, false, after(l, "Law: ")};
    return {"Faction and planet abilities", "faction", 3, false, l};
}

bool fits(const Decision& d) {
    if (d.tag != Tag::ActionChoice || d.kind != DecisionKind::Pick || d.maxPick != 1 || d.minPick != 1 || d.options.size() < 2) return false;
    for (const Option& o : d.options)
        if (o.id == kPass || o.id == kEnd || o.id == kTactical || strategic(o.id)) return true;
    return false;
}

std::unique_ptr<DecisionUI> make(const Game& g, const Decision& d, CardHook card) { return std::unique_ptr<DecisionUI>(new TurnUI(g, d, std::move(card))); }

}  // namespace turnui
