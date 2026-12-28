#include "ui/decision_ui.h"
#include "ui/monument_card.h"
#include "ui/hits.h"

#include "ui/cards.h"

#include <algorithm>
#include <array>
#include <deque>
#include <map>
#include <cstring>
#include <set>

#include "ai/ai.h"
#include "engine/tf.h"
#include "engine/map.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "gfx/font.h"
#include "ui/deal_ui.h"
#include "ui/decor_tiles.h"
#include "ui/draft_ui.h"
#include "ui/icons.h"
#include "ui/holo.h"
#include "ui/phase_ui.h"
#include "ui/info_screens.h"
#include "ui/theme.h"
#include "ui/turn_ui.h"
#include "ui/tile_view.h"
#include "ui/widgets.h"
#include "ui/pcolors.h"

using namespace ti;

Rect decisionPanelRect() {  // leaves room for the event feed below
    return Rect{6, decisionPanelTop(), decisionPanelWidth(), gameLayoutH() - gameBarH() - 64 - decisionPanelTop()};
}
int& decisionPanelTop() {
    static int t = 26;
    return t;
}
int gameBarH() { return look::pc() && gameLayoutH() >= 540 ? 42 : 28; }
Rect consoleRect() {
    const int W = gameLayoutW() > 0 ? gameLayoutW() : theme::screenW(), h = gameBarH();
    const int w = std::min(W - 8, std::max(700, W * 86 / 100));
    return Rect{(W - w) / 2, gameLayoutH() - h, w, h};
}
int& gameLayoutW() {
    static int w = 0;  // (0: the screen's width, theme::screenW())
    return w;
}
int& gameLayoutH() {
    static int h = 480;
    return h;
}
int& decisionPanelWidth() {
    static int w = 410;
    return w;
}

namespace {

// Frame with title, context and error; returns the y where content starts.
// contentH > 0 shrinks the panel to fit that much content (short lists).
int drawFrame(Canvas& c, const std::string& title, const std::string& context, int* bottom, int contentH = -1) {
    Rect r = decisionPanelRect();
    const std::vector<std::string> titleLines = wrapText(FONT_MDB, title, r.w - 24);
    if (contentH > 0) {
        int ctxLines = context.empty() ? 0 : std::min<int>(4, int(wrapText(FONT_SM, context, r.w - 24).size()));
        int need = 8 + int(titleLines.size()) * 19 + ctxLines * 15 + 10 + contentH + (holo::on() ? 14 : 10);
        r.h = std::min(r.h, std::max(need, 90));
    }
    int y = r.y + 8;
    if (holo::on()) {
        holo::emitter(c, r);
        const bool one = titleLines.size() == 1;  // (a long question keeps its own lines under the caption's light)
        holo::glass(c, r, 0, 0, 242);
        const int capH = one ? holo::kCapH : int(titleLines.size()) * 18 + 6;
        holo::metal(c, Rect{r.x, r.y, r.w, capH});
        for (size_t i = 0; i < titleLines.size(); ++i)
            drawText(c, FONT_MDB, r.x + 12, r.y + (one ? (capH - FONT_MDB.lineHeight) / 2 : 3 + int(i) * 18), titleLines[i], theme::text);
        y = r.y + capH + 6;
    } else
        drawPanel(c, r, rgb(12, 17, 32), theme::gold, 10);
    for (const std::string& line : holo::on() ? std::vector<std::string>() : titleLines) {
        drawText(c, FONT_MDB, r.x + 12, y, line, theme::gold);
        y += 19;
    }
    if (!context.empty()) {
        // 0.43.0: the text after kRedNote (a rule reminder, e.g. "Mecatol Rex can't be used") is drawn in red
        const size_t cut = context.find(kRedNote);
        const std::string dim = context.substr(0, cut), red = cut == std::string::npos ? "" : context.substr(cut + 1);
        int n = 0;
        // (0.91.2, from the Spanish edition: four lines when there is no red reminder - the panel's height already allowed
        // them - and "..." when even that is cut)
        const std::vector<std::string> dimLines = wrapText(FONT_SM, dim, r.w - 24);
        const int maxDim = red.empty() ? 4 : 3;
        for (const std::string& line : dimLines) {
            if (n >= maxDim) break;
            const bool last = n == maxDim - 1 && int(dimLines.size()) > maxDim;
            drawText(c, FONT_SM, r.x + 12, y, last ? fitText(FONT_SM, line + " ...", r.w - 24) : line, theme::dim);
            ++n;
            y += 15;
        }
        for (const std::string& line : red.empty() ? std::vector<std::string>() : wrapText(FONT_SM, red, r.w - 24)) {
            if (n++ >= 4) break;
            drawText(c, FONT_SM, r.x + 12, y, line, theme::red);
            y += 15;
        }
    }
    y += 4;
    c.hline(r.x + 10, r.x + r.w - 10, y, theme::border);
    if (bottom) *bottom = r.y + r.h - 8;
    return y + 6;
}

// warning = true: a live hint about the current choice (amber) rather than an error (red)
void drawError(Canvas& c, const std::string& err, int y, bool warning = false) {
    if (err.empty()) return;
    Rect r = decisionPanelRect();
    auto lines = wrapText(FONT_SM, err, r.w - 24);
    int h = int(lines.size()) * 15 + 6;
    c.fillRoundRect(r.x + 8, y - h, r.w - 16, h, 6, warning ? rgb(60, 44, 12) : rgb(70, 18, 18), 235);
    int yy = y - h + 3;
    for (const std::string& l : lines) {
        drawText(c, FONT_SM, r.x + 14, yy, l, warning ? rgb(255, 225, 150) : rgb(255, 200, 200));
        yy += 15;
    }
}

// (the PC interface) a small question over the open window: its words, and a button for yes and for no
void askBox(Canvas& c, Rect over, const std::string& title, const std::string& text, const char* yes, const char* no, uint32_t line = 0) {
    const int w = over.w - 32;
    const std::vector<std::string> lines = wrapText(FONT_SM, text, w - 28);
    const int h = holo::kCapH + 10 + int(lines.size()) * 16 + 8 + 30 + 10;
    const Rect b{over.x + 16, std::max(over.y + 4, over.y + over.h / 2 - h / 2), w, h};
    c.fillRect(over.x, over.y, over.w, std::max(over.h, b.y + b.h - over.y), rgb(2, 4, 9), 150);
    hits::addBlock(Rect{over.x, over.y, over.w, std::max(over.h, b.y + b.h - over.y)});
    const Rect in = holo::window(c, b, title, "", line, false);
    int y = in.y + 9;
    for (const std::string& l : lines) drawText(c, FONT_SM, in.x + 14, y, l, theme::text), y += 16;
    y += 8;
    const int nw = holo::buttonWidth(no, "B") + 6;
    const Rect rn{in.x + 12, y, nw, 28}, ry{rn.x + nw + 8, y, in.w - 24 - nw - 8, 28};
    holo::button(c, rn, no, "B");
    holo::button(c, ry, yes, "A", holo::Btn_::Primary);
    hits::addButton(rn, Btn::B);
    hits::addButton(ry, Btn::A);
}

// =================================================================== list picks
class ListUI : public DecisionUI {
    bool confirmPass_ = false;  // 0.30.0: asking "are you sure" about Pass
    int confirmTake_ = -1;      // 0.61.1 (owner W19): the piece about to come off the board (LRR 23.4a), waiting for A

public:
    bool bareClickConfirms() const override { return false; }  // (0.58.4)
    ListUI(const Game& g, const Decision& d) : DecisionUI(g, d) {
        multi_ = d.maxPick > 1 || d.minPick != 1;
        for (size_t i = 0; i < d_.options.size(); ++i)
            if (d_.options[i].enabled) {
                cursor_ = int(i);
                break;
            }
    }

    int highlightedValue() const override {
        return cursor_ >= 0 && cursor_ < int(d_.options.size()) ? d_.options[cursor_].id : -1;
    }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (confirmPass_) return {{"A", "Pass"}, {"B", "Keep playing"}};
        if (confirmTake_ >= 0) return {{"A", "Remove it"}, {"B", "Choose another"}};
        if (multi_) {
            std::vector<std::pair<std::string, std::string>> h = {{"A", "Toggle"}, {"START", "Confirm"}};
            if (!chosen_.empty()) h.push_back({"B", "Clear"});
            return h;
        }
        // 0.43.4 (owner + tester): B never answers ("No", "Skip", "Nothing" are picked with A) - it is back / undo
        return {{"A", "Choose"}};
    }
    bool backAvailable() const override { return multi_ ? !chosen_.empty() : confirmPass_ || confirmTake_ >= 0; }

    bool update(const Input& in, uint32_t) override {
        const int n = int(d_.options.size());
        if (n == 0) return false;
        // 0.61.2 (owner: "for Trade, I have to press the enter button instead of space"): a choose-several list ends in a Confirm row -
        // A (Space, a click) on it confirms, as START does
        const int rows = n + (multi_ ? 1 : 0);
        if (in.pressed(Btn::Up)) cursor_ = (cursor_ + rows - 1) % rows;
        if (in.pressed(Btn::Down)) cursor_ = (cursor_ + 1) % rows;
        if (in.pressed(Btn::L1)) cursor_ = std::max(0, cursor_ - 5);
        if (in.pressed(Btn::R1)) cursor_ = std::min(rows - 1, cursor_ + 5);
        if (!multi_) {
            if (confirmPass_) {  // 0.30.0 (owner): "are you sure" before passing for the round
                if (in.pressed(Btn::A)) {
                    answer_ = Answer();
                    answer_.picks.push_back(99);
                    return true;
                }
                if (in.pressed(Btn::B)) confirmPass_ = false;
                return false;
            }
            if (confirmTake_ >= 0) {  // 0.61.1: "remove this piece from the board?"
                if (in.pressed(Btn::A)) {
                    answer_ = Answer();
                    answer_.picks.push_back(d_.options[size_t(confirmTake_)].id);
                    confirmTake_ = -1;
                    return true;
                }
                if (in.pressed(Btn::B)) confirmTake_ = -1;
                return false;
            }
            if (in.pressed(Btn::A)) {
                if (!d_.options[cursor_].enabled) {
                    setError("That option isn't available.");
                    return false;
                }
                if (d_.tag == Tag::ActionChoice && d_.options[cursor_].id == 99 && n > 1) {
                    confirmPass_ = true;
                    return false;
                }
                if (d_.tag == Tag::ReclaimUnit && d_.options[cursor_].id >= 0) {
                    confirmTake_ = cursor_;
                    return false;
                }
                answer_ = Answer();
                answer_.picks.push_back(d_.options[cursor_].id);
                return true;
            }
            return false;  // (B: the scene goes back a step - 0.43.4)
        }
        const bool confirmRow = cursor_ >= n;
        if (in.pressed(Btn::A) && !confirmRow) {
            int id = d_.options[cursor_].id;
            if (chosen_.count(id)) chosen_.erase(id);
            else if (int(chosen_.size()) < d_.maxPick) chosen_.insert(id);
            else setError("You can choose at most " + std::to_string(d_.maxPick) + ".");
        }
        if (in.pressed(Btn::B)) chosen_.clear();
        if (in.pressed(Btn::Start) || (confirmRow && in.pressed(Btn::A))) {
            answer_ = Answer();
            for (const Option& o : d_.options)
                if (chosen_.count(o.id)) answer_.picks.push_back(o.id);
            return true;
        }
        return false;
    }

    void draw(Canvas& c, uint32_t) override {
        int bottom;
        std::string ctx = d_.context;
        if (multi_)
            ctx += (ctx.empty() ? "" : " ") + std::string("Choose ") +
                   (d_.minPick == d_.maxPick ? std::to_string(d_.minPick)
                                             : std::to_string(d_.minPick) + "-" + std::to_string(d_.maxPick)) +
                   (holo::on() ? std::string(", then Confirm.") : keyText(", then Confirm (the last row, or START)."));
        Rect r = decisionPanelRect();
        const int w = r.w - 24;
        // compute row heights
        std::vector<std::vector<std::string>> details;
        std::vector<int> heights;
        int total = 0;
        for (const Option& o : d_.options) {
            auto lines = wrapText(FONT_XS, o.detail, w - 30);
            if (lines.size() > 2) {
                lines.resize(2);
                lines[1] = fitText(FONT_XS, lines[1] + " ...", w - 30);
            }
            details.push_back(lines);
            heights.push_back(21 + int(lines.size()) * 13 + 4);
            total += heights.back();
        }
        const int n = int(d_.options.size());
        if (multi_) {  // (0.61.2) the Confirm row
            details.push_back({});
            heights.push_back(28);
            total += 28;
        }
        const bool scoring = holo::on() && !multi_ && (d_.tag == Tag::ScorePublic || d_.tag == Tag::ScoreSecret || d_.tag == Tag::ImperialScore);
        int y0 = drawFrame(c, d_.prompt, ctx, &bottom, total + (error_.empty() ? 0 : 34) + (scoring ? 36 : 0));
        if (scoring) {  // (the board's gold button; a click on a row still answers at once)
            const bool none = cursor_ < 0 || cursor_ >= n || d_.options[size_t(cursor_)].id < 0 || d_.options[size_t(cursor_)].label.rfind("Don't", 0) == 0;
            const Rect b{r.x + 10, bottom - 28, r.w - 20, 28};
            holo::button(c, b, none ? "Don't score" : "Score it", "A", holo::Btn_::Primary);
            hits::addButton(b, Btn::A);
            bottom -= 34;
        }
        // scroll so the cursor is visible
        int avail = bottom - y0 - (error_.empty() ? 0 : 30);
        if (cursor_ < scroll_) scroll_ = cursor_;
        for (;;) {
            int h = 0;
            for (int i = scroll_; i <= cursor_ && i < int(heights.size()); ++i) h += heights[i];
            if (h <= avail || scroll_ >= cursor_) break;
            ++scroll_;
        }
        int y = y0;
        int shown = 0;
        for (int i = scroll_; i < int(heights.size()); ++i) {
            if (y + heights[i] > y0 + avail) break;
            ++shown;
            bool sel = i == cursor_;
            hits::add(Rect{r.x + 8, y - 2, r.w - 16, heights[i]}, [this, i]() { cursor_ = i; });  // the mouse (0.27.0)
            if (i >= n) {  // (0.61.2) the Confirm row of a choose-several list
                const int k = int(chosen_.size());
                const bool ok = k >= d_.minPick;
                if (holo::on()) {
                    holo::button(c, Rect{r.x + 8, y - 1, r.w - 16, 26}, "Confirm (" + std::to_string(k) + " chosen)", sel ? "A" : "START",
                                 !ok ? holo::Btn_::Off : sel ? holo::Btn_::Primary : holo::Btn_::On);
                    y += heights[i];
                    continue;
                }
                c.fillRoundRect(r.x + 8, y, r.w - 16, 24, 6, sel ? (ok ? rgb(40, 70, 40) : rgb(70, 50, 30)) : rgb(24, 34, 30), 245);
                c.frameRoundRect(r.x + 8, y, r.w - 16, 24, 6, sel ? theme::gold : theme::border, 1);
                drawTextAligned(c, FONT_MDB, r.x + 8, y + 3, r.w - 16, Align::Center,
                                "Confirm (" + std::to_string(k) + " chosen)", ok ? (sel ? theme::text : theme::green) : theme::dim);
                y += heights[i];
                continue;
            }
            const Option& o = d_.options[i];
            if (sel) {
                if (holo::on()) holo::row(c, Rect{r.x + 8, y - 2, r.w - 16, heights[i] - 1});
                else {
                    c.fillRoundRect(r.x + 8, y - 2, r.w - 16, heights[i], 6, theme::panelHi, 245);
                    c.frameRoundRect(r.x + 8, y - 2, r.w - 16, heights[i], 6, theme::gold, 1);
                }
            }
            int x = r.x + 16;
            if (multi_) {
                bool on = chosen_.count(o.id) > 0;
                c.frameRect(x, y + 3, 12, 12, theme::text, 1);
                if (on) c.fillRect(x + 3, y + 6, 6, 6, theme::gold);
                x += 18;
            }
            uint32_t col = !o.enabled ? theme::faint : sel ? theme::text : rgb(190, 196, 212);
            const int lw = r.x + r.w - 16 - x;  // (the PC interface: a long choice in smaller letters rather than cut)
            const bool small = holo::on() && textWidth(FONT_MDB, o.label) > lw;
            const FontData& lf = !small ? FONT_MDB : textWidth(FONT_SMB, o.label) <= lw ? FONT_SMB : FONT_SM;
            drawText(c, lf, x, y + (small ? 2 : 0), fitText(lf, o.label, lw), col);
            int yy = y + 20;
            for (const std::string& l : details[i]) {
                drawText(c, FONT_XS, x, yy, l, sel ? theme::dim : theme::faint);
                yy += 13;
            }
            y += heights[i];
        }
        if (scroll_ > 0) drawText(c, FONT_SM, r.x + r.w - 24, y0 - 4, "\xE2\x96\xB2", theme::dim);
        {  // (0.81.1, owner) a slim scroll bar when some choices are hidden
            const int nAll = int(heights.size());
            drawScrollBar(c, Rect{r.x + r.w - 7, y0 - 2, 4, avail}, scroll_, std::max(1, shown), nAll, [this, shown, nAll](int dir) {
                cursor_ = std::max(0, std::min(nAll - 1, cursor_ + dir * std::max(1, shown - 1)));
            });
        }
        drawError(c, error_, bottom);
        if (confirmPass_ && holo::on()) {
            askBox(c, r, "Pass for the rest of the round?", "You take no more actions until the next round.", "Pass", "Keep playing");
        } else if (confirmPass_) {
            const Rect b{r.x + 20, r.y + r.h / 2 - 40, r.w - 40, 80};
            c.fillRoundRect(b.x, b.y, b.w, b.h, 10, rgb(14, 18, 32), 245);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 10, theme::gold, 2);
            drawTextAligned(c, FONT_MDB, b.x, b.y + 12, b.w, Align::Center, "Pass for the rest of the round?", theme::gold);
            drawTextAligned(c, FONT_SM, b.x, b.y + 38, b.w, Align::Center, "You take no more actions until the next round.", theme::dim);
            hits::addButton(Rect{b.x, b.y, b.w / 2, b.h}, Btn::A);
            hits::addButton(Rect{b.x + b.w / 2, b.y, b.w / 2, b.h}, Btn::B);
            drawTextAligned(c, FONT_SMB, b.x, b.y + 58, b.w, Align::Center, keyText("A: Pass     B: Keep playing"), theme::text);
        }
        if (confirmTake_ >= 0 && confirmTake_ < int(d_.options.size())) {  // 0.61.1 (owner W19): the warning before a piece goes
            const Option& o = d_.options[size_t(confirmTake_)];
            std::string dest = "its new place";  // (the engine's context: "... placed in <system> at once.")
            const size_t at = d_.context.find("placed in "), end = d_.context.rfind(" at once");
            if (at != std::string::npos && end != std::string::npos && end > at + 10) dest = d_.context.substr(at + 10, end - at - 10);
            const std::string words = "Your " + o.label + " is removed from the board, then placed in " + dest + ".";
            if (holo::on()) {
                askBox(c, r, "Take this piece off the board?", words, "Remove it", "Choose another", rgb(240, 170, 60));
                return;
            }
            const std::vector<std::string> lines = wrapText(FONT_SM, words, r.w - 64);
            const int h = 62 + int(lines.size()) * 15;
            const Rect b{r.x + 20, r.y + r.h / 2 - h / 2, r.w - 40, h};
            c.fillRoundRect(b.x, b.y, b.w, b.h, 10, rgb(32, 22, 8), 245);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 10, rgb(240, 170, 60), 2);
            drawTextAligned(c, FONT_MDB, b.x, b.y + 10, b.w, Align::Center, "Take this piece off the board?", rgb(255, 205, 120));
            int ly = b.y + 34;
            for (const std::string& l : lines) {
                drawTextAligned(c, FONT_SM, b.x, ly, b.w, Align::Center, l, rgb(255, 225, 150));
                ly += 15;
            }
            hits::addButton(Rect{b.x, b.y, b.w / 2, b.h}, Btn::A);
            hits::addButton(Rect{b.x + b.w / 2, b.y, b.w / 2, b.h}, Btn::B);
            drawTextAligned(c, FONT_SMB, b.x, b.y + b.h - 22, b.w, Align::Center, keyText("A: Remove it     B: Choose another"), theme::text);
        }
    }

private:
    bool multi_ = false;
    int cursor_ = 0, scroll_ = 0;
    std::set<int> chosen_;
};

// =================================================================== map picks
class MapPickUI : public DecisionUI {
public:
    MapPickUI(const Game& g, const Decision& d, MapView& map) : DecisionUI(g, d), map_(map), list_(g, d) {
        std::vector<int> sys;
        for (const Option& o : d_.options)
            if (o.id >= 0 && o.enabled && o.id < int(g.systems.size())) sys.push_back(o.id);
        map_.setHighlights(sys);
        if (!sys.empty() && !map_.highlighted(map_.cursor())) {
            // start on the nearest highlighted system (from an info / placeholder tile: from the first one)
            int best = sys[0], bd = 1 << 20;
            const int from = map_.cursor() >= 0 && map_.cursor() < int(g.systems.size()) ? map_.cursor() : sys[0];
            for (int s : sys) {
                int dd = hexDistance(g.systems[s].pos, g.systems[from].pos);
                if (dd < bd) {
                    bd = dd;
                    best = s;
                }
            }
            map_.setCursor(g, best);
        }
    }
    ~MapPickUI() override { map_.clearHighlights(); }

    bool mapMode() const override { return !listMode_; }
    bool bareClickConfirms() const override { return mapMode(); }  // (0.58.4: tiles on the map, not the list)

    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (listMode_) return {{"A", "Choose"}, {"Y", "Map"}, {"B", "Map"}};
        std::vector<std::pair<std::string, std::string>> h = {{"D-PAD", "Move"}, {"X", "Next"}, {"A", "Choose"}, {"Y", "List"}};
        for (const Option& o : d_.options)  // 0.43.4: "Done" / "Skip" on START - B is back / undo only
            if (o.id < 0 && o.enabled) {
                h.push_back({"START", o.label});
                break;
            }
        return h;
    }
    bool backAvailable() const override { return listMode_; }

    bool update(const Input& in, uint32_t now) override {
        if (in.pressed(Btn::Y)) {
            listMode_ = !listMode_;
            return false;
        }
        if (listMode_) {
            if (in.pressed(Btn::B)) {  // back to the map
                listMode_ = false;
                return false;
            }
            if (list_.update(in, now)) {
                answer_ = list_.answer();
                return true;
            }
            return false;
        }
        if (in.pressed(Btn::Up)) map_.moveCursor(g_, 0);
        if (in.pressed(Btn::Right)) map_.moveCursor(g_, 1);
        if (in.pressed(Btn::Down)) map_.moveCursor(g_, 2);
        if (in.pressed(Btn::Left)) map_.moveCursor(g_, 3);
        if (int z = in.zoom()) map_.setZoom(map_.zoom() + z);  // L1 / R1, mouse wheel
        if (in.pressed(Btn::X)) {  // jump to the next system that can be chosen
            std::vector<int> sys;
            for (const Option& o : d_.options)
                if (o.id >= 0 && o.enabled) sys.push_back(o.id);
            if (!sys.empty()) {
                auto it = std::find(sys.begin(), sys.end(), map_.cursor());
                int next = (it == sys.end()) ? sys[0] : sys[(it - sys.begin() + 1) % sys.size()];
                map_.setCursor(g_, next);
            }
            error_.clear();
        }
        if (in.pressed(Btn::A)) {
            if (!map_.highlighted(map_.cursor())) {
                setError("You can't choose that system here.");
                return false;
            }
            answer_ = Answer();
            answer_.picks.push_back(map_.cursor());
            return true;
        }
        if (in.pressed(Btn::Start)) {
            for (const Option& o : d_.options)
                if (o.id < 0 && o.enabled) {
                    answer_ = Answer();
                    answer_.picks.push_back(o.id);
                    return true;
                }
        }
        return false;
    }

    void draw(Canvas& c, uint32_t now) override {
        if (listMode_) {
            list_.draw(c, now);
            return;
        }
        Rect r{6, decisionPanelTop(), 410, 0};
        auto lines = wrapText(FONT_MDB, d_.prompt, r.w - 20);
        int h = int(lines.size()) * 19 + 10 + (d_.context.empty() ? 0 : 15);
        c.fillRoundRect(r.x, r.y, r.w, h, 8, rgb(12, 17, 32), 225);
        c.frameRoundRect(r.x, r.y, r.w, h, 8, theme::cyan, 1);
        hits::addPanel(Rect{r.x, r.y, r.w, h});  // (0.61.2: no picking through the banner)
        int y = r.y + 5;
        for (const std::string& l : lines) {
            drawText(c, FONT_MDB, r.x + 10, y, l, theme::cyan);
            y += 19;
        }
        if (!d_.context.empty()) {
            const size_t cut = d_.context.find(kRedNote);  // a red rule reminder takes the line when there is one
            if (cut == std::string::npos) drawText(c, FONT_SM, r.x + 10, y, fitText(FONT_SM, d_.context, r.w - 20), theme::dim);
            else drawText(c, FONT_SM, r.x + 10, y, fitText(FONT_SM, d_.context.substr(cut + 1), r.w - 20), theme::red);
        }
        if (!error_.empty()) {
            int ey = 446 - 70;
            c.fillRoundRect(r.x, ey, r.w, 22, 6, rgb(70, 18, 18), 235);
            drawText(c, FONT_SM, r.x + 8, ey + 3, fitText(FONT_SM, error_, r.w - 16), rgb(255, 200, 200));
        }
    }

private:
    MapView& map_;
    ListUI list_;
    bool listMode_ = false;
};

// =================================================================== empty spaces picked on the map (0.61.2)
// Star Charts, Age of Exploration, Dark Energy Tap: a new tile at the edge of the board - the spaces light up on the map; the
// D-pad / X steps through them (the map follows), the mouse points at one, A places the tile there; Y shows the list.
class SpotPickUI : public DecisionUI {
public:
    SpotPickUI(const Game& g, const Decision& d, MapView& map) : DecisionUI(g, d), map_(map), list_(g, d) {
        for (const Option& o : d_.options)
            if (o.enabled && o.id >= 0) {
                hexes_.push_back(spotHex(o.id));
                ids_.push_back(o.id);
            }
        sel_ = hexes_.empty() ? -1 : 0;
        show();
    }
    ~SpotPickUI() override { map_.clearFreeSpots(); }
    bool mapMode() const override { return !listMode_; }
    bool bareClickConfirms() const override { return mapMode(); }
    bool backAvailable() const override { return listMode_; }
    int highlightedValue() const override { return listMode_ ? list_.highlightedValue() : sel_ >= 0 ? ids_[size_t(sel_)] : -1; }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (listMode_) return {{"A", "Choose"}, {"Y", "Map"}, {"B", "Map"}};
        return {{"\xE2\x97\x80\xE2\x96\xB6", "Next space"}, {"A", "Place it here"}, {"Y", "List"}};
    }
    bool update(const Input& in, uint32_t now) override {
        if (in.pressed(Btn::Y)) {
            listMode_ = !listMode_;
            if (!listMode_) show();
            else map_.clearFreeSpots();
            return false;
        }
        if (listMode_) {
            if (in.pressed(Btn::B) && !list_.backAvailable()) {
                listMode_ = false;
                show();
                return false;
            }
            if (list_.update(in, now)) {
                answer_ = list_.answer();
                return true;
            }
            return false;
        }
        if (hexes_.empty()) return false;
        const int n = int(hexes_.size());
        int step = 0;
        if (in.pressed(Btn::Right) || in.pressed(Btn::Down) || in.pressed(Btn::X)) step = 1;
        if (in.pressed(Btn::Left) || in.pressed(Btn::Up)) step = -1;
        if (step) {
            sel_ = ((sel_ + step) % n + n) % n;
            show();
        }
        if (int z = in.zoom()) map_.setZoom(map_.zoom() + z);
        const Mouse& m = in.mouse();
        const int under = m.active ? map_.hitFreeSpot(g_, m.x, m.y) : -1;
        if (m.active && m.moved && under >= 0 && under != sel_) {
            sel_ = under;
            map_.setFreeSpots(hexes_, sel_);
        }
        if (in.pressed(Btn::A)) {
            if (m.active && m.leftPress && under < 0) {  // (a click beside the spaces does nothing)
                setError("Click one of the lit-up spaces at the edge of the board.");
                return false;
            }
            answer_ = Answer();
            answer_.picks.push_back(ids_[size_t(sel_)]);
            return true;
        }
        return false;
    }
    void draw(Canvas& c, uint32_t now) override {
        if (listMode_) {
            list_.draw(c, now);
            return;
        }
        Rect r{6, decisionPanelTop(), 410, 0};
        const auto lines = wrapText(FONT_MDB, d_.prompt, r.w - 20);
        std::string label;
        for (const Option& o : d_.options)
            if (sel_ >= 0 && o.id == ids_[size_t(sel_)]) label = o.label;
        r.h = int(lines.size()) * 19 + 10 + 30;
        c.fillRoundRect(r.x, r.y, r.w, r.h, 8, rgb(12, 17, 32), 225);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 8, theme::cyan, 1);
        hits::addPanel(r);
        int y = r.y + 5;
        for (const std::string& l : lines) {
            drawText(c, FONT_MDB, r.x + 10, y, l, theme::cyan);
            y += 19;
        }
        drawText(c, FONT_SM, r.x + 10, y, fitText(FONT_SM, keyText("Press A on a lit-up space at the edge, press Y for the list"), r.w - 20), theme::dim);
        drawText(c, FONT_SM, r.x + 10, y + 15, fitText(FONT_SM, label, r.w - 20), theme::gold);
        if (!error_.empty()) {
            const int ey = 446 - 70;
            c.fillRoundRect(r.x, ey, r.w, 22, 6, rgb(70, 18, 18), 235);
            drawText(c, FONT_SM, r.x + 8, ey + 3, fitText(FONT_SM, error_, r.w - 16), rgb(255, 200, 200));
        }
    }

private:
    void show() {  // the spaces on the map, the camera by the chosen one (on its nearest neighbour on the board)
        map_.setFreeSpots(hexes_, sel_);
        if (sel_ < 0) return;
        int best = -1, bd = 1 << 20;
        for (size_t s = 0; s < g_.systems.size(); ++s) {
            if (g_.systems[s].offBoard) continue;
            const int dd = hexDistance(g_.systems[s].pos, hexes_[size_t(sel_)]);
            if (dd < bd) {
                bd = dd;
                best = int(s);
            }
        }
        if (best >= 0) map_.setCursor(g_, best);
    }
    MapView& map_;
    ListUI list_;
    bool listMode_ = false;
    std::vector<Hex> hexes_;
    std::vector<int> ids_;
    int sel_ = -1;
};

// =================================================================== planets picked on the map (0.61.2)
// Owner's document: "making a choice in game (like structure placement with Construction ...) has me going through a menu with
// names of planets. Some other choices instead allow me to pick the tile ... Can we make tile picking uniform for all options
// that are still pulling up planet lists unless it doesn't make sense?" - a one-choice question whose options sit in 2 or more
// systems is answered on the map: the systems with a choice light up, A on one picks its choice (several there: a short list of
// just those), Y shows the whole list, START the "don't" choice.
int optionSystem(const Game& g, const Decision& d, const Option& o) {
    if (o.at >= 0 && o.at < int(g.systems.size())) return o.at;
    (void)d;
    if (o.id < 0 || o.id >= int(g.planets.size())) return -1;
    const PlanetState& ps = g.planets[size_t(o.id)];
    if (ps.system < 0 || ps.def < 0) return -1;
    return o.label.find(kPlanets[ps.def].name) != std::string::npos ? int(ps.system) : -1;  // (a planet's id and its name)
}
bool planetsOnMap(const Game& g, const Decision& d) {
    if (d.kind != DecisionKind::Pick || d.onMap || d.maxPick != 1 || d.minPick != 1) return false;
    if (d.tag == Tag::VoteOutcome) return false;  // (a vote keeps its list: the votes so far, the agenda's outcomes side by side)
    // (0.89.90, a tester: "making me move sleeper tokens once I have 3, even though there are 5") Terragenesis' first answer is
    // "Place a new sleeper token" - not on the map; with sleepers in 2+ systems the map pick lit up only the moves and tucked the
    // new token into its "Also:" line. It keeps its list: place a new one (first, chosen), move one, or none.
    if (d.tag == Tag::Faction && d.ability == int(Ab::Terragenesis)) return false;
    std::vector<int> sys;
    for (const Option& o : d.options)
        if (const int s = o.enabled ? optionSystem(g, d, o) : -1; s >= 0 && std::find(sys.begin(), sys.end(), s) == sys.end()) sys.push_back(s);
    return sys.size() >= 2;
}

class PlanetMapPickUI : public DecisionUI {
public:
    PlanetMapPickUI(const Game& g, const Decision& d, MapView& map) : DecisionUI(g, d), map_(map), list_(g, d) {
        std::vector<int> sys;
        for (size_t i = 0; i < d_.options.size(); ++i) {
            const Option& o = d_.options[i];
            const int s = o.enabled ? optionSystem(g, d_, o) : -1;
            if (s < 0) {
                if (o.enabled) others_.push_back(int(i));
                continue;
            }
            at_[s].push_back(int(i));
            if (std::find(sys.begin(), sys.end(), s) == sys.end()) sys.push_back(s);
        }
        systems_ = sys;
        map_.setHighlights(sys);
        if (!sys.empty() && !map_.highlighted(map_.cursor())) {
            int best = sys[0], bd = 1 << 20;
            const int from = d.system >= 0 && d.system < int(g.systems.size()) ? d.system
                             : map_.cursor() >= 0 && map_.cursor() < int(g.systems.size()) ? map_.cursor()
                                                                                             : sys[0];
            for (int s : sys) {
                const int dd = hexDistance(g.systems[size_t(s)].pos, g.systems[size_t(from)].pos);
                if (dd < bd) {
                    bd = dd;
                    best = s;
                }
            }
            map_.setCursor(g, best);
        }
    }
    ~PlanetMapPickUI() override { map_.clearHighlights(); }

    bool mapMode() const override { return !listMode_ && !sub_; }
    bool bareClickConfirms() const override { return mapMode(); }
    bool backAvailable() const override { return listMode_ || sub_ != nullptr || (sub_ && sub_->backAvailable()); }
    int highlightedValue() const override {
        if (sub_) return sub_->highlightedValue();
        if (listMode_) return list_.highlightedValue();
        const auto it = at_.find(map_.cursor());
        return it != at_.end() && it->second.size() == 1 ? d_.options[size_t(it->second[0])].id : -1;
    }

    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (sub_) return {{"A", "Choose"}, {"B", "Map"}};
        if (listMode_) return {{"A", "Choose"}, {"Y", "Map"}, {"B", "Map"}};
        std::vector<std::pair<std::string, std::string>> h = {{"D-PAD", "Move"}, {"X", "Next"}, {"A", "Choose"}, {"Y", "List"}};
        for (int i : others_)
            if (d_.options[size_t(i)].id < 0) {
                h.push_back({"START", d_.options[size_t(i)].label});
                break;
            }
        return h;
    }

    bool update(const Input& in, uint32_t now) override {
        if (sub_) {  // the choices in one system
            if (in.pressed(Btn::B) && !sub_->backAvailable()) {
                sub_.reset();
                return false;
            }
            if (sub_->update(in, now)) {
                answer_ = sub_->answer();
                return true;
            }
            return false;
        }
        if (in.pressed(Btn::Y)) {
            listMode_ = !listMode_;
            return false;
        }
        if (listMode_) {
            if (in.pressed(Btn::B) && !list_.backAvailable()) {
                listMode_ = false;
                return false;
            }
            if (list_.update(in, now)) {
                answer_ = list_.answer();
                return true;
            }
            return false;
        }
        if (in.pressed(Btn::Up)) map_.moveCursor(g_, 0);
        if (in.pressed(Btn::Right)) map_.moveCursor(g_, 1);
        if (in.pressed(Btn::Down)) map_.moveCursor(g_, 2);
        if (in.pressed(Btn::Left)) map_.moveCursor(g_, 3);
        if (int z = in.zoom()) map_.setZoom(map_.zoom() + z);
        if (in.pressed(Btn::X) && !systems_.empty()) {  // the next system with a choice
            auto it = std::find(systems_.begin(), systems_.end(), map_.cursor());
            map_.setCursor(g_, it == systems_.end() ? systems_[0] : systems_[size_t((it - systems_.begin() + 1) % systems_.size())]);
            error_.clear();
        }
        if (in.pressed(Btn::A)) {
            const auto it = at_.find(map_.cursor());
            if (it == at_.end()) {
                setError("Nothing to choose in that system - pick one that is lit up (Y: the list).");
                return false;
            }
            if (it->second.size() == 1) {
                const Option& o = d_.options[size_t(it->second[0])];
                if (d_.tag == Tag::ReclaimUnit) {  // (the warning box before a piece leaves the board: the list asks it)
                    openSub(it->second);
                    return false;
                }
                answer_ = Answer();
                answer_.picks.push_back(o.id);
                return true;
            }
            openSub(it->second);
            return false;
        }
        if (in.pressed(Btn::Start))
            for (int i : others_)
                if (d_.options[size_t(i)].id < 0) {
                    answer_ = Answer();
                    answer_.picks.push_back(d_.options[size_t(i)].id);
                    return true;
                }
        return false;
    }

    void draw(Canvas& c, uint32_t now) override {
        if (sub_) {
            sub_->draw(c, now);
            return;
        }
        if (listMode_) {
            list_.draw(c, now);
            return;
        }
        Rect r{6, decisionPanelTop(), 410, 0};
        const auto lines = wrapText(FONT_MDB, d_.prompt, r.w - 20);
        // the choices in the system under the cursor, listed under the prompt (so you see what A will do)
        std::vector<std::string> here;
        if (const auto it = at_.find(map_.cursor()); it != at_.end())
            for (int i : it->second) here.push_back(d_.options[size_t(i)].label);
        std::string other;
        for (int i : others_) other += (other.empty() ? "" : ", ") + d_.options[size_t(i)].label;
        const int h = int(lines.size()) * 19 + 10 + 15 + (here.empty() ? 15 : 15 * int(std::min<size_t>(here.size(), 4))) + (other.empty() ? 0 : 15);
        r.h = h;
        c.fillRoundRect(r.x, r.y, r.w, h, 8, rgb(12, 17, 32), 225);
        c.frameRoundRect(r.x, r.y, r.w, h, 8, theme::cyan, 1);
        hits::addPanel(r);
        int y = r.y + 5;
        for (const std::string& l : lines) {
            drawText(c, FONT_MDB, r.x + 10, y, l, theme::cyan);
            y += 19;
        }
        drawText(c, FONT_SM, r.x + 10, y,
                 fitText(FONT_SM, keyText("Press A on a lit-up system, press Y for the list"), r.w - 20), theme::dim);
        y += 15;
        if (here.empty()) {
            drawText(c, FONT_SM, r.x + 10, y, "Nothing to choose in this system.", theme::faint);
            y += 15;
        }
        for (size_t k = 0; k < here.size() && k < 4; ++k) {
            const std::string t = k == 3 && here.size() > 4 ? "... and " + std::to_string(here.size() - 3) + " more" : here[k];
            drawText(c, FONT_SM, r.x + 14, y, fitText(FONT_SM, "\xE2\x80\xA2 " + t, r.w - 28), theme::gold);
            y += 15;
        }
        if (!other.empty()) drawText(c, FONT_XS, r.x + 10, y + 1, fitText(FONT_XS, "Also: " + other, r.w - 20), theme::faint);
        if (!error_.empty()) {
            const int ey = 446 - 70;
            c.fillRoundRect(r.x, ey, r.w, 22, 6, rgb(70, 18, 18), 235);
            drawText(c, FONT_SM, r.x + 8, ey + 3, fitText(FONT_SM, error_, r.w - 16), rgb(255, 200, 200));
        }
    }

private:
    void openSub(const std::vector<int>& idx) {
        Decision d = d_;
        d.options.clear();
        for (int i : idx) d.options.push_back(d_.options[size_t(i)]);
        sub_ = std::make_unique<ListUI>(g_, d);
    }
    MapView& map_;
    ListUI list_;
    bool listMode_ = false;
    std::unique_ptr<ListUI> sub_;
    std::map<int, std::vector<int>> at_;  // system -> option indices
    std::vector<int> systems_, others_;
};

// =================================================================== editable rows
struct Row {
    std::string label, sub;
    int value = 0, min = 0, max = 0;
    bool header = false;
    bool info = false;                 // (with header) a dim line of information - 0.44.2: ships that can't reach, and why
    std::vector<std::string> choices;  // cycling text choices (value = index)
    int a = 0, b = 0, c = 0;           // encoding helpers
    const char* icon = nullptr;        // drawn in front of the label
    int token = 0;                     // a command token in front of the label: 1 faction side, 2 ship side
    int res = -1, inf = -1;            // planet values, shown as icons instead of `sub`
};

class RowsUI : public DecisionUI {
public:
    bool bareClickConfirms() const override { return mapMode(); }  // (0.58.4: Waypoint Mode picks stops on the map)
    using DecisionUI::DecisionUI;

    // 0.28.0 (owner, keyboard): moving ships - Space moves, Q / E fewer / more
    virtual bool spaceConfirms() const { return true; }  // 0.29.0 (owner): every editor, not only moving
    bool stepsWithKeys() const override { return true; }
    bool kbConfirm() const { return spaceConfirms() && keyboardKeys(); }

    std::vector<std::pair<std::string, std::string>> hints() const override {
        std::vector<std::pair<std::string, std::string>> h = {{"\xE2\x97\x80\xE2\x96\xB6", "Change"},
                                                                {"START", confirmLabel()}};
        if (kbConfirm()) h = {{"\xE2\x97\x80\xE2\x96\xB6", "Change"}, {"L1/R1", "Less/more"}, {"A", confirmLabel()}};
        if (hasSuggestion()) h.push_back({"Y", "Suggest"});
        if (onBackAvailable()) h.push_back({"X", declineLabel()});  // 0.43.4: declining is X, B is back / undo
        if (backAvailable()) h.push_back({"B", clearLabel()});
        return h;
    }
    bool backAvailable() const override {
        for (const Row& x : rows_)
            if (!x.header && x.choices.empty() && x.value != x.min) return true;
        return false;
    }

    bool update(const Input& in, uint32_t) override {
        if (!warn_.empty()) {  // 0.43.0: "this costs you something - go on?"
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
                warn_.clear();
                return true;
            }
            if (in.pressed(Btn::B)) warn_.clear();
            return false;
        }
        if (rows_.empty()) {
            if (in.pressed(Btn::Start) || in.pressed(Btn::A)) {
                buildAnswer();
                return true;
            }
            return false;
        }
        if (in.pressed(Btn::Up)) moveCursor(-1);
        if (in.pressed(Btn::Down)) moveCursor(1);
        Row& r = rows_[cursor_];
        if (!r.header) {
            int step = 0;
            const bool kb = kbConfirm();
            if (in.pressed(Btn::Right) || (!kb && in.pressed(Btn::A))) step = 1;
            if (in.pressed(Btn::Left)) step = -1;
            if (in.pressed(Btn::R1)) step = kb ? 1 : 5;
            if (in.pressed(Btn::L1)) step = kb ? -1 : -5;
            if (step) stepRow(cursor_, step, !kb && in.pressed(Btn::A));
        }
        if (in.pressed(Btn::Y) && hasSuggestion()) {
            suggest();
            changed();
        }
        if (in.pressed(Btn::X) && onBackAvailable() && onBack()) return true;  // 0.43.4: decline (optional payment)
        if (in.pressed(Btn::B)) {
            for (Row& x : rows_)
                if (!x.header && x.choices.empty()) x.value = x.min;
            changed();
        }
        if (in.pressed(Btn::Start) || (kbConfirm() && in.pressed(Btn::A))) {
            buildAnswer();
            std::string e = d_.validate ? d_.validate(answer_) : "";
            if (e.empty()) {
                warn_ = confirmWarning();
                if (warn_.empty()) return true;
                return false;
            }
            setError(e);
        }
        return false;
    }

    void draw(Canvas& c, uint32_t) override {
        int bottom;
        std::vector<std::string> sum = summary();
        // (the PC interface: a window as tall as what it holds - room for a warning kept, so the buttons don't jump about)
        const int fitH = holo::on() ? std::max(3, int(rows_.size())) * 22 + int(sum.size()) * 15 + (sum.empty() ? 0 : 8) + 34 + 76 : -1;
        int y0 = drawFrame(c, d_.prompt, d_.context, &bottom, fitH);
        Rect r = decisionPanelRect();
        if (holo::on()) {
            r.h = bottom + 8 - r.y;
            bottom -= drawButtons(c, r);  // (the approved boards: Suggest, Clear and the main button at the window's foot)
        }
        int sumH = int(sum.size()) * 15 + (sum.empty() ? 0 : 8);
        int errH = live_.empty() && error_.empty() ? 0 : 34;
        int avail = bottom - y0 - sumH - errH;
        const int rowH = 22;
        int visible = std::max(1, avail / rowH);
        if (cursor_ < scroll_) scroll_ = cursor_;
        if (cursor_ >= scroll_ + visible) scroll_ = cursor_ - visible + 1;
        int y = y0;
        if (rows_.empty()) drawText(c, FONT_SM, r.x + 16, y, emptyText(), theme::dim);
        // (0.81.1, owner) a slim scroll bar when some rows are hidden
        drawScrollBar(c, Rect{r.x + r.w - 7, y0, 4, visible * rowH - 2}, scroll_, visible, int(rows_.size()), [this, visible](int dir) {
            const int n = int(rows_.size());
            cursor_ = std::max(0, std::min(n - 1, cursor_ + dir * std::max(1, visible - 1)));
            for (int k = 0; k < n && rows_[size_t(cursor_)].header; ++k) cursor_ = std::max(0, std::min(n - 1, cursor_ + (dir > 0 ? 1 : -1)));
        });
        for (int i = scroll_; i < int(rows_.size()) && i < scroll_ + visible; ++i) {
            const Row& row = rows_[i];
            if (row.header && row.info) {
                drawText(c, FONT_SM, r.x + 20, y + 3, fitText(FONT_SM, row.label, 190), theme::faint);
                drawText(c, FONT_XS, r.x + 214, y + 4, fitText(FONT_XS, row.sub, r.w - 230), theme::faint);
                y += rowH;
                continue;
            }
            if (row.header) {
                drawText(c, FONT_SMB, r.x + 14, y + 4, fitText(FONT_SMB, row.label, r.w - 30), row.label.rfind("Can't", 0) == 0 ? theme::dim : theme::cyan);
                y += rowH;
                continue;
            }
            bool sel = i == cursor_;
            if (sel) c.fillRoundRect(r.x + 8, y, r.w - 16, rowH - 2, 5, theme::panelHi, 245);
            {  // the mouse (0.27.0): point at a row; click its arrows to change it
                if (kbConfirm())  // a click picks the row; on the picked row it adds one (toggles a planet)
                    hits::addAction(Rect{r.x + 8, y, r.w - 16, rowH - 2}, [this, i]() {
                        if (cursor_ == i) stepRow(i, 1, true);
                        else cursor_ = i;
                    });
                else hits::add(Rect{r.x + 8, y, r.w - 16, rowH - 2}, [this, i]() { cursor_ = i; });
                const int ax = r.x + r.w - 80;
                hits::addAction(Rect{ax - 10, y, 22, rowH - 2}, [this, i]() {
                    cursor_ = i;
                    stepRow(i, -1, false);
                });
                hits::addAction(Rect{ax + 50, y, 24, rowH - 2}, [this, i]() {
                    cursor_ = i;
                    stepRow(i, 1, false);
                });
            }
            int lx = r.x + 20;
            if (row.icon && icons::draw(c, row.icon, lx - 2, y + 2, 15)) lx += 17;
            if (row.token && d_.player >= 0) {
                const Player& tp = g_.players[size_t(d_.player)];
                cards::commandToken(c, tp.faction, pcolours::base(tp.color), lx + 7, y + 10, 17, 255, row.token == 2);
                lx += 20;
            }
            drawText(c, FONT_SM, lx, y + 3, fitText(FONT_SM, row.label, r.x + 210 - lx), sel ? theme::text : rgb(190, 196, 212));
            if (row.res >= 0 && icons::available()) {
                drawResourceIcon(c, r.x + 226, y + 10, 18, row.res, FONT_XS, false);
                drawResourceIcon(c, r.x + 250, y + 10, 18, row.inf, FONT_XS, true);
            } else if (!row.sub.empty()) {
                drawText(c, FONT_XS, r.x + 214, y + 4, fitText(FONT_XS, row.sub, 100), theme::faint);
            }
            std::string val = row.choices.empty() ? std::to_string(row.value) : row.choices[row.value];
            int vx = r.x + r.w - 80;
            uint32_t vc = (row.choices.empty() && row.value == 0) ? theme::faint : theme::gold;
            drawTextAligned(c, FONT_MDB, vx, y + 1, 60, Align::Center, fitText(FONT_MDB, val, 58), vc);
            if (sel) {
                drawText(c, FONT_SM, vx - 4, y + 3, "\xE2\x97\x80", theme::dim);
                drawText(c, FONT_SM, vx + 58, y + 3, "\xE2\x96\xB6", theme::dim);
            }
            y += rowH;
        }
        int sy = bottom - sumH - errH + 4;
        if (!sum.empty()) {
            c.hline(r.x + 10, r.x + r.w - 10, sy - 4, theme::border);
            for (const std::string& s : sum) {
                drawText(c, FONT_SM, r.x + 14, sy, fitText(FONT_SM, s, r.w - 28), theme::text);
                sy += 15;
            }
        }
        if (!error_.empty()) drawError(c, error_, bottom);
        else drawError(c, live_, bottom, true);
        if (!warn_.empty() && holo::on()) askBox(c, r, "Are you sure?", warn_, "Go ahead", "Back", rgb(232, 170, 60));
        else if (!warn_.empty()) {
            const std::vector<std::string> lines = wrapText(FONT_SM, warn_, r.w - 60);
            const int bh = 54 + int(lines.size()) * 15;
            const Rect b{r.x + 20, r.y + r.h / 2 - bh / 2, r.w - 40, bh};
            c.fillRoundRect(b.x, b.y, b.w, b.h, 10, rgb(14, 18, 32), 245);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 10, rgb(232, 170, 60), 2);
            int ly = b.y + 10;
            for (const std::string& l : lines) {
                drawTextAligned(c, FONT_SM, b.x, ly, b.w, Align::Center, l, rgb(255, 225, 150));
                ly += 15;
            }
            hits::addButton(Rect{b.x, b.y, b.w / 2, b.h}, Btn::A);
            hits::addButton(Rect{b.x + b.w / 2, b.y, b.w / 2, b.h}, Btn::B);
            drawTextAligned(c, FONT_SMB, b.x, b.y + b.h - 24, b.w, Align::Center, keyText("A: Go ahead     B: Back"), theme::text);
        }
    }

    // the window's own buttons; returns the room they take
    int drawButtons(Canvas& c, Rect r) {
        struct B {
            std::string label;
            const char* key;
            Btn b;
        };
        std::vector<B> small;
        if (hasSuggestion()) small.push_back({"Suggest", "Y", Btn::Y});
        if (waypointsAvailable()) small.push_back({"Waypoints", "X", Btn::X});
        else if (onBackAvailable()) small.push_back({declineLabel(), "X", Btn::X});
        if (backAvailable()) small.push_back({clearLabel(), "B", Btn::B});
        const int x = r.x + 10, w = r.w - 20, mainH = 30;
        const Rect m{x, r.y + r.h - mainH - 9, w, mainH};
        holo::button(c, m, confirmLabel(), kbConfirm() ? "A" : "START", holo::Btn_::Primary, true);
        hits::addButton(m, Btn::Start);
        if (small.empty()) return mainH + 8;
        const int n = int(small.size()), bw = (w - (n - 1) * 6) / n, y = m.y - 30;
        for (int i = 0; i < n; ++i) {
            const Rect b{x + i * (bw + 6), y, bw, 24};
            holo::button(c, b, small[size_t(i)].label, small[size_t(i)].key);
            hits::addButton(b, small[size_t(i)].b);
        }
        return mainH + 38;
    }

protected:
    std::string warn_;  // 0.43.0: a legal answer that costs something, waiting for A
    virtual std::string confirmWarning() const { return ""; }
    virtual void buildAnswer() = 0;
    virtual std::vector<std::string> summary() { return {}; }
    virtual bool hasSuggestion() const { return false; }
    virtual void suggest() {}
    virtual bool onBack() { return false; }  // true = answer ready (e.g. decline)
    virtual bool onBackAvailable() const { return false; }  // onBack() would answer
    // Lets a widget limit a row by the others (e.g. a shared pool of tokens).
    virtual int clampValue(int row, int proposed) { return proposed; }
    virtual std::string confirmLabel() const { return "Confirm"; }
    virtual std::string clearLabel() const { return "Clear"; }
    virtual std::string declineLabel() const { return "Decline"; }
    virtual std::string emptyText() const { return keyText(kbConfirm() ? "Nothing to choose. Press A." : "Nothing to choose. Press START."); }

    void changed() {
        error_.clear();
        buildAnswer();
        live_ = d_.validate ? d_.validate(answer_) : "";
    }
    // a row's value up or down (wrap: A at the top goes back to the bottom)
    void stepRow(int i, int step, bool wrap) {
        if (i < 0 || i >= int(rows_.size()) || rows_[size_t(i)].header) return;
        Row& r = rows_[size_t(i)];
        if (!r.choices.empty()) {
            int n = int(r.choices.size());
            r.value = ((r.value + (step > 0 ? 1 : -1)) % n + n) % n;
        } else {
            int nv = std::max(r.min, std::min(r.max, r.value + step));
            if (wrap && r.value == r.max) nv = r.min;
            r.value = clampValue(i, nv);
        }
        changed();
    }
    void moveCursor(int dir) {
        int n = int(rows_.size());
        for (int k = 0; k < n; ++k) {
            cursor_ = (cursor_ + dir + n) % n;
            if (!rows_[cursor_].header) return;
        }
    }
    void firstRow() {
        cursor_ = 0;
        while (cursor_ < int(rows_.size()) && rows_[cursor_].header) ++cursor_;
        if (cursor_ >= int(rows_.size())) cursor_ = 0;
    }

    std::vector<Row> rows_;
    int cursor_ = 0, scroll_ = 0;
    std::string live_;  // live validation message
};

// ------------------------------------------------------------------- pay
class PayUI : public RowsUI {
public:
    PayUI(const Game& g, const Decision& d) : RowsUI(g, d) {
        for (int x : d_.planets) {
            Row r;
            r.label = kPlanets[g.planets[x].def].name;
            r.sub = std::to_string(planetResources(g, x)) + " res / " + std::to_string(planetInfluence(g, x)) + " inf";
            if (d_.tag == Tag::VotePlanets) {  // (0.82.5, a tester's report) the votes it really casts - e.g. Elder Qanoj's +1
                const int v = votesOf(x);
                r.sub += " - " + std::to_string(v) + (v == 1 ? " vote" : " votes");
            }
            r.res = planetResources(g, x);
            r.inf = planetInfluence(g, x);
            r.choices = {"-", "Use"};
            r.a = x;
            rows_.push_back(r);
        }
        if (g.players[d.player].tradeGoods > 0 && d.allowTradeGoods) {
            Row r;
            r.label = "Trade goods";
            r.icon = "trade_good";
            r.sub = "have " + std::to_string(g.players[d.player].tradeGoods) +
                    (tgWorth(g, d.player) > 1 ? " (worth 2 each: Mirror Computing)" : "");
            r.max = g.players[d.player].tradeGoods;
            r.a = -1;
            rows_.push_back(r);
        }
        suggest();
        firstRow();
        changed();
    }

protected:
    // (0.82.5) a planet's votes as the engine counts them (rules_agenda.cpp: Executive Order - resources or votes, the higher;
    // Absol's Representative Government - 1, Mecatol Rex 2; else voteValue: influence + Elder Qanoj, Council Preserve, ...)
    int votesOf(int x) const {
        if (d_.mixed) return std::max(voteValue(g_, d_.player, x), planetResources(g_, x));
        if (absolLaw(g_, "absol_government"))
            return 1 + (g_.planets[size_t(x)].system == g_.mecatol() && !std::strcmp(kPlanets[g_.planets[size_t(x)].def].key, "mr") ? 1 : 0);
        return voteValue(g_, d_.player, x);
    }
    void buildAnswer() override {
        answer_ = Answer();
        for (const Row& r : rows_) {
            if (r.a >= 0 && r.value == 1) answer_.picks.push_back(r.a);
            if (r.a == -1) answer_.number = r.value;
        }
    }
    std::vector<std::string> summary() override {
        int total = 0;
        for (const Row& r : rows_) {
            if (r.a >= 0 && r.value == 1)
                total += d_.tag == Tag::VotePlanets ? votesOf(r.a) : planetPayValue(g_, r.a, d_.influence, d_.mixed);
            if (r.a == -1) total += r.value * (d_.allowTradeGoods && d_.tag != Tag::VotePlanets ? tgWorth(g_, d_.player) : 1);
        }
        if (d_.tag == Tag::VotePlanets) return {"Votes: " + std::to_string(total)};
        return {"Paying " + std::to_string(total) + " of " + std::to_string(d_.amount) +
                (d_.mixed ? " (resources or influence)" : d_.influence ? " influence" : " resources") +
                (d_.amount2 ? " (then " + std::to_string(d_.amount2) + " influence)" : "")};
    }
    bool hasSuggestion() const override { return true; }
    void suggest() override {
        Rng rng(3);
        Answer s = d_.tag == Tag::VotePlanets ? aiAnswer(g_, d_, rng) : aiPayment(g_, d_);
        for (Row& r : rows_) {
            if (r.a >= 0) r.value = std::find(s.picks.begin(), s.picks.end(), r.a) != s.picks.end() ? 1 : 0;
            if (r.a == -1) r.value = std::min(r.max, std::max(0, s.number));
        }
    }
    bool onBackAvailable() const override { return d_.maxPick == 1; }
    bool onBack() override {
        if (d_.maxPick == 1) {  // optional payment: decline
            answer_ = Answer();
            answer_.number = -1;
            return true;
        }
        return false;
    }
    std::string confirmLabel() const override { return d_.tag == Tag::VotePlanets ? "Vote" : "Pay"; }
    std::string clearLabel() const override { return "Clear"; }
    std::string declineLabel() const override { return d_.tag == Tag::VotePlanets ? "No votes" : "Don't pay"; }
};

// (the PC interface) the vote's second question in the same window as its first: the outcome chosen, the planets to tick
class VotePlanetsUI : public PayUI {
public:
    using PayUI::PayUI;
    bool fullScreen() const override { return true; }
    bool centred() const override { return false; }
    bool besideNothing() const override { return true; }
    bool backAvailable() const override { return !warn_.empty(); }  // (B: back to the outcome)

    void draw(Canvas& c, uint32_t now) override {
        phaseui::VoteView v = phaseui::lastVote();
        v.at = -1;
        for (size_t i = 0; i < v.outcomes.size(); ++i)
            if (v.outcomes[i].id == d_.value) v.at = int(i);
        if (v.at < 0 || v.player != d_.player || v.agenda != g_.currentAgenda) {  // (a saved game opened here: the outcome alone)
            v = phaseui::VoteView();
            v.agenda = g_.currentAgenda;
            v.player = d_.player;
            phaseui::VoteView::Outcome o;
            o.id = d_.value;
            o.label = phaseui::outcomeName(g_, g_.currentAgenda, d_.value);
            v.outcomes.push_back(o);
            v.at = 0;
        }
        if (d_.context.find("Executive Order") != std::string::npos || d_.context.find("Representative") != std::string::npos) v.context = d_.context;
        int total = 0, all = 0;
        for (const Row& r : rows_) {
            const int one = r.a >= 0 ? votesOf(r.a) : 1;
            total += r.a >= 0 ? (r.value == 1 ? one : 0) : r.value;
            all += r.a >= 0 ? one : r.max;
        }
        const int n = int(rows_.size());
        const phaseui::VoteLayout l = phaseui::drawVote(c, g_, v, now, std::min(n, 8), std::to_string(all) + (all == 1 ? " vote to cast" : " votes to cast"));
        const Rect a{l.list.x, l.list.y, l.list.w, l.list.h - 30};
        holo::label(c, a.x, a.y, "Planets to exhaust");
        {
            const std::string s = std::to_string(total) + (total == 1 ? " vote chosen" : " votes chosen");
            drawTextAligned(c, FONT_SMB, a.x, a.y - 1, a.w, Align::Right, s, holo::tintText());
        }
        const int rh = 18, room = std::max(1, (a.h - 17) / rh), cols = n > room && a.w >= 300 ? 2 : 1, vis = room * cols;
        if (cursor_ < scroll_) scroll_ = cursor_;
        if (cursor_ >= scroll_ + vis) scroll_ = cursor_ - vis + 1;
        scroll_ = std::max(0, std::min(scroll_, std::max(0, n - vis)));
        const int cw = (a.w - 8 - (cols - 1) * 10) / cols;
        for (int i = scroll_; i < n && i < scroll_ + vis; ++i) {
            const int k = i - scroll_;
            const Rect r{a.x + k / room * (cw + 10), a.y + 17 + k % room * rh, cw, rh - 1};
            const Row& row = rows_[size_t(i)];
            if (i == cursor_) holo::row(c, r);
            hits::addAction(r, [this, i]() { cursor_ = i, stepRow(i, 1, true); }, hits::Light::None);
            int x = r.x + 5;
            if (row.a >= 0) {
                const bool on = row.value == 1;
                c.fillRect(x, r.y + 3, 11, 11, on ? holo::tint() : rgb(8, 14, 24));
                c.frameRect(x, r.y + 3, 11, 11, on ? holo::tint() : theme::dim, 1, on ? 255 : 160);
                if (on) {
                    c.line(float(x) + 2.5f, float(r.y) + 8.6f, float(x) + 4.6f, float(r.y) + 10.8f, rgb(6, 14, 24), 1.5f);
                    c.line(float(x) + 4.6f, float(r.y) + 10.8f, float(x) + 8.6f, float(r.y) + 6.2f, rgb(6, 14, 24), 1.5f);
                }
                x += 17;
                const int votes = votesOf(row.a);
                drawText(c, FONT_SM, x, r.y + 1, fitText(FONT_SM, row.label, cw - 78), on ? theme::text : rgb(190, 200, 214));
                drawResourceIcon(c, r.x + cw - 32, r.y + 9, 15, row.res, FONT_XS, false);
                drawResourceIcon(c, r.x + cw - 13, r.y + 9, 15, row.inf, FONT_XS, true);
                if (votes != row.inf) drawTextAligned(c, FONT_XS, r.x + cw - 78, r.y + 2, 34, Align::Right, "= " + std::to_string(votes), holo::trim());
            } else {
                icons::draw(c, "trade_good", x, r.y + 2, 13);
                x += 17;
                drawText(c, FONT_SM, x, r.y + 1, fitText(FONT_SM, row.label + " (" + row.sub + ")", cw - 74), theme::text);
                drawTextAligned(c, FONT_SMB, r.x + cw - 50, r.y + 1, 46, Align::Center, "\xE2\x97\x80 " + std::to_string(row.value) + " \xE2\x96\xB6", holo::trim());
            }
        }
        if (n > vis)
            drawScrollBar(c, Rect{a.x + a.w - 4, a.y + 17, 4, room * rh}, scroll_, vis, n, [this, vis](int dir) {
                cursor_ = std::max(0, std::min(int(rows_.size()) - 1, cursor_ + dir * std::max(1, vis - 1)));
            });
        const int by = l.list.y + l.list.h - 25, bw = (a.w - 6) / 2;
        const Rect sug{a.x, by, bw, 24}, none{a.x + bw + 6, by, bw, 24};
        holo::button(c, sug, "Suggest", "Y");
        holo::button(c, none, "No votes", "X");
        hits::addButton(sug, Btn::Y);
        hits::addButton(none, Btn::X);
        holo::button(c, l.button, phaseui::voteWords("Cast " + std::to_string(total), v.outcomes[size_t(v.at)].label, l.button.w, kbConfirm() ? "A" : "START"), kbConfirm() ? "A" : "START", total ? holo::Btn_::Primary : holo::Btn_::Plain, true);
        hits::addButton(l.button, Btn::Start);
        const std::string& e = !error_.empty() ? error_ : live_;
        if (!e.empty()) drawTextAligned(c, FONT_XS, a.x, by - 14, a.w, Align::Center, fitText(FONT_XS, e, a.w), error_.empty() ? rgb(255, 205, 130) : theme::red);
    }
};

// ------------------------------------------------------------------- tokens
class TokensUI : public RowsUI {
public:
    TokensUI(const Game& g, const Decision& d) : RowsUI(g, d) {
        const Player& p = g.players[d.player];
        const char* names[3] = {"Tactic pool", "Fleet pool", "Strategy pool"};
        const char* subs[3] = {"activations", "ships per system", "secondary abilities"};
        int base[3] = {p.tactic, p.fleet, p.strategy};
        total_ = base[0] + base[1] + base[2] + d.newTokens;
        for (int i = 0; i < 3; ++i) {
            Row r;
            r.label = names[i];
            r.sub = subs[i];
            r.min = d.redistribute ? 0 : base[i];
            r.max = total_;
            r.value = base[i];
            r.a = i;
            r.token = i == 1 ? 2 : 1;  // the fleet pool's tokens sit ship side up
            rows_.push_back(r);
        }
        rows_[0].value += d.newTokens;  // default: new tokens go to the tactic pool
        firstRow();
        changed();
    }

protected:
    void buildAnswer() override {
        answer_ = Answer();
        answer_.data = {rows_[0].value, rows_[1].value, rows_[2].value};
    }
    std::vector<std::string> summary() override {
        int sum = rows_[0].value + rows_[1].value + rows_[2].value;
        int left = total_ - sum;
        if (left > 0) return {"Tokens left to place: " + std::to_string(left)};
        return {"All " + std::to_string(total_) + keyText(kbConfirm() ? " tokens placed - press A" : " tokens placed - press START")};
    }
    int clampValue(int row, int proposed) override {
        int others = 0;
        for (int i = 0; i < 3; ++i)
            if (i != row) others += rows_[i].value;
        return std::min(proposed, total_ - others);
    }
    bool hasSuggestion() const override { return true; }
    void suggest() override {
        Answer s = aiTokens(g_, d_);
        for (int i = 0; i < 3; ++i) rows_[i].value = s.data[i];
    }
    std::string clearLabel() const override { return "Reset"; }

private:
    int total_ = 0;
};

// ------------------------------------------------------------------- hits
class HitsUI : public RowsUI {
public:
    HitsUI(const Game& g, const Decision& d) : RowsUI(g, d) {
        const Force& f = d.planet >= 0 ? g.planets[d.planet].units[d.player] : g.systems[d.system].space[d.player];
        const bool remove = d.noSustain;
        for (int t = 0; t < kUnitTypes; ++t) {
            if (!f.n[t] || (d.hitMask && !((d.hitMask >> t) & 1))) continue;
            UnitType ut = UnitType(t);
            const int modular = remove ? 0 : modularSustainLeft(g, d.player, ut, d.system, d.planet);  // (0.83.0) Modular Designs
            if (!remove && (unitSustainsAt(g, d.player, ut, d.system, d.planet) || modular > 0) && f.n[t] - f.dmg[t] > 0) {
                Row r;
                r.label = std::string("Sustain: ") + unitLabel(g, d.player, ut);
                r.sub = modular > 0 ? std::string("1 (Modular Designs)") : std::to_string(f.n[t] - f.dmg[t]) + " undamaged";
                r.max = modular > 0 ? 1 : f.n[t] - f.dmg[t];
                r.a = t;
                r.b = 1;
                rows_.push_back(r);
            }
            Row r;
            r.label = std::string(remove ? "Remove: " : "Destroy: ") + unitLabel(g, d.player, ut);
            r.sub = std::to_string(f.n[t]) + " here";
            if (f.dmg[t]) r.sub += ", " + std::to_string(f.dmg[t]) + " damaged";
            r.max = f.n[t];
            r.a = t;
            r.b = 0;
            rows_.push_back(r);
        }
        need_ = std::min(d.hits, maxAbsorbableHits(g, d.player, d.system, d.planet, d.hitMask, d.noSustain));
        suggest();
        firstRow();
        changed();
    }

protected:
    void buildAnswer() override {
        answer_ = Answer();
        for (const Row& r : rows_)
            for (int i = 0; i < r.value; ++i) answer_.data.insert(answer_.data.end(), {r.a, r.b});
    }
    // hits one entry of this row absorbs (Sustain Damage: 2 with Non-Euclidean Shielding)
    int worth(const Row& r) const { return r.b == 1 && !d_.noSustain ? sustainWorth(g_, d_.player) : 1; }
    std::vector<std::string> summary() override {
        int sum = 0;
        for (const Row& r : rows_) sum += r.value * worth(r);
        return {std::string(d_.noSustain ? "Units chosen: " : "Hits assigned: ") + std::to_string(std::min(sum, need_)) + " of " +
                std::to_string(need_)};
    }
    int clampValue(int row, int proposed) override {
        int others = 0;
        for (int i = 0; i < int(rows_.size()); ++i)
            if (i != row) others += rows_[i].value * worth(rows_[i]);
        int w = worth(rows_[row]);
        int v = std::min(proposed, (need_ - others + w - 1) / w);
        return std::max(0, v);
    }
    bool hasSuggestion() const override { return true; }
    void suggest() override {
        Answer s = aiHits(g_, d_);
        for (Row& r : rows_) r.value = 0;
        for (size_t i = 0; i < s.data.size(); i += 2)
            for (Row& r : rows_)
                if (r.a == s.data[i] && r.b == s.data[i + 1]) ++r.value;
    }

private:
    int need_ = 0;
};

// ------------------------------------------------------------------- land
// Landing ground forces on planets, or choosing bombardment targets.
class LandUI : public RowsUI {
public:
    LandUI(const Game& g, const Decision& d) : RowsUI(g, d) {
        const SystemState& s = g.systems[d.system];
        bombard_ = d.tag == Tag::BombardPlan;
        int mask = d.hitMask ? d.hitMask : ((1 << int(UnitType::Infantry)) | (1 << int(UnitType::Mech)));
        for (int16_t pl : s.planets) {
            if (!d.planets.empty() && std::find(d.planets.begin(), d.planets.end(), int(pl)) == d.planets.end()) continue;
            if (!bombard_ && isDMZ(g, pl)) continue;  // Demilitarized Zone: nothing can land
            Row h;
            h.header = true;
            h.a = pl;  // (0.82.0: the planet, for the Nefishh Projector hint / warning)
            int owner = g.planets[pl].owner;
            h.label = std::string(kPlanets[g.planets[pl].def].name) +
                      (owner >= 0 ? " (" + (owner == d.player ? std::string("yours") : playerName(g, owner)) + ")" : " (unclaimed)");
            int def = 0;
            for (int q = 0; q < g.numPlayers; ++q)
                if (q != d.player) def += g.planets[pl].units[q].groundForces();
            if (def) h.label += " - " + std::to_string(def) + (bombard_ ? " enemy ground forces" : " defender(s)");
            if (pl == d.planet && !bombard_) h.label += " - land here";
            rows_.push_back(h);
            for (int t = 0; t < kUnitTypes; ++t) {
                if (!((mask >> t) & 1)) continue;
                int have = bombard_ ? bombardAvailable(g, d.player, d.system, UnitType(t)) : int(s.space[d.player].n[t]);
                if (!have) continue;
                const UnitDef& u = unitDef(g, d.player, UnitType(t));
                Row r;
                r.label = std::string("  ") + unitLabel(g, d.player, UnitType(t), true);
                if (bombard_)
                    r.sub = std::to_string(have) + " can fire (hit on " + std::to_string(u.bombard) + "+" +
                            (u.bombardDice > 1 ? ", " + std::to_string(u.bombardDice) + " dice" : "") + ")";
                else
                    r.sub = std::to_string(have) + " in space";
                r.max = have;
                r.a = pl;
                r.b = t;
                if (const int must = mustLand(pl, t)) r.sub = "at least " + std::to_string(must) + " of " + std::to_string(have);
                rows_.push_back(r);
            }
        }
        suggest();
        firstRow();
        changed();
    }

protected:
    void buildAnswer() override {
        answer_ = Answer();
        for (const Row& r : rows_)
            if (!r.header && r.value > 0) answer_.data.insert(answer_.data.end(), {r.a, r.b, r.value});
    }
    std::vector<std::string> summary() override {
        int used[kUnitTypes] = {};
        for (const Row& r : rows_)
            if (!r.header) used[r.b] += r.value;
        const Force& f = g_.systems[d_.system].space[d_.player];
        std::string line = bombard_ ? "Firing: " : "Landing: ";
        bool any = false;
        for (int t = 0; t < kUnitTypes; ++t) {
            bool listed = false;
            for (const Row& r : rows_)
                if (!r.header && r.b == t) listed = true;
            if (!listed) continue;
            const int have = bombard_ ? bombardAvailable(g_, d_.player, d_.system, UnitType(t)) : int(f.n[t]);
            line += std::string(any ? ", " : "") + std::to_string(used[t]) + "/" + std::to_string(have) + " " +
                    unitLabel(g_, d_.player, UnitType(t), true);
            any = true;
        }
        std::vector<std::string> out{line};
        // (0.82.0, owner M7) Nefishh Projector: say which planets infantry alone may coexist on
        if (!bombard_) {
            std::string names;
            for (const Row& r : rows_)
                if (r.header && r.a >= 0 && nefishhCovers(g_, d_.player, r.a))
                    names += (names.empty() ? "" : ", ") + std::string(kPlanets[g_.planets[size_t(r.a)].def].name);
            if (!names.empty())
                for (const std::string& l : wrapText(FONT_SM, "Nefishh Projector: infantry landing ALONE on " + names + " may coexist. With a mech, they fight.",
                                                     decisionPanelRect().w - 28))
                    out.push_back(l);
        }
        return out;
    }
    // (0.82.0, owner 2026-11-22 M7: "make sure the player is aware of the implication for invasion if they try to commit infantry
    // and mechs") a mech sent to a planet where infantry alone could coexist (Nefishh Projector) - asked once more before landing
    std::string confirmWarning() const override {
        if (bombard_) return "";
        std::string names;
        for (const Row& h : rows_) {
            if (!h.header || h.a < 0 || !nefishhCovers(g_, d_.player, h.a)) continue;
            bool mech = false;
            for (const Row& r : rows_)
                if (!r.header && r.a == h.a && r.b == int(UnitType::Mech) && r.value > 0) mech = true;
            if (mech) names += (names.empty() ? "" : ", ") + std::string(kPlanets[g_.planets[size_t(h.a)].def].name);
        }
        if (names.empty()) return "";
        return "Nefishh Projector: you are sending a mech to " + names +
               ". Only infantry committed on their own may coexist - with a mech there, your ground forces fight the units there "
               "(ground combat). Land only infantry to be offered coexistence.";
    }
    int clampValue(int row, int proposed) override {
        int others = 0;
        for (int i = 0; i < int(rows_.size()); ++i)
            if (i != row && !rows_[i].header && rows_[i].b == rows_[row].b) others += rows_[i].value;
        return std::max(std::min(proposed, rows_[row].max - others), mustLand(rows_[row].a, rows_[row].b));
    }
    // (fixes 66, GitHub #50) Impactor I: so many infantry have to land where they bombarded
    int mustLand(int planet, int type) const {
        if (bombard_ || type != int(UnitType::Infantry)) return 0;
        for (size_t i = 0; i + 1 < d_.commits.size(); i += 2)
            if (d_.commits[i] == planet) return d_.commits[i + 1];
        return 0;
    }
    bool hasSuggestion() const override { return true; }
    void suggest() override {
        Decision d = d_;
        Answer s = aiAnswer(g_, d, rng_);
        for (Row& r : rows_)
            if (!r.header) r.value = 0;
        for (size_t i = 0; i + 2 < s.data.size(); i += 3) {
            for (Row& r : rows_)
                if (!r.header && r.a == s.data[i] && r.b == s.data[i + 1]) r.value = std::min(r.max, s.data[i + 2]);
        }
    }
    std::string confirmLabel() const override { return bombard_ ? "Fire" : "Land"; }
    std::string emptyText() const override { return "No planets here."; }

private:
    bool bombard_ = false;
    Rng rng_{7};
};

// ------------------------------------------------------------------- produce
class ProduceUI : public RowsUI {
public:
    ProduceUI(const Game& g, const Decision& d) : RowsUI(g, d) {
        const int p = d.player;
        bool enemyShips = blockaded(g, p, d.system);
        for (int t = 0; t < kUnitTypes; ++t) {
            UnitType ut = UnitType(t);
            if (isStructure(ut)) continue;
            if (enemyShips && isShip(ut)) continue;  // blockaded: ground forces only
            if (d.hitMask && !((d.hitMask >> t) & 1)) continue;  // ships only / Umbat
            // (0.61.1, fixes 32: past the reinforcements by the units that could come back off the board - LRR 23.4a)
            const int have = (d.reclaim ? unitsPlaceable(g, p, ut) : unitsAvailable(g, p, ut)) + amalgamationOwn(g, p, ut);  // (fixes 35)
            int avail = std::min(have, d.amount);
            // 0.44.4: Bellum Gloriosum (Sol breakthrough) - ground forces and fighters for the new ships' capacity don't
            // count against the production limit, so the row isn't capped by it (the rules check the total)
            if ((isGroundForce(ut) || ut == UnitType::Fighter) && breakthroughIs(g, p, "sol")) avail = have;
            if (avail <= 0) continue;
            const UnitDef& u = unitDef(g, p, ut);
            if (u.cost2 <= 0) continue;
            Row r;
            r.label = u.name;
            int c2 = unitCost2(g, p, ut);
            r.sub = c2 == 1 ? "1 res for 2" : std::to_string((c2 + 1) / 2) + " res";
            r.max = avail;
            r.a = t;
            rows_.push_back(r);
        }
        // where new ground forces go (Integrated Economy: that planet - after 0.44.4)
        std::vector<int> dest = d.planet >= 0 ? std::vector<int>{d.planet} : groundForceDestinations(g, p, d.system);
        if (!dest.empty()) {
            Row r;
            r.label = "Ground forces go to";
            r.a = -1;
            for (int x : dest) {
                r.choices.push_back(x >= 0 ? kPlanets[g.planets[x].def].name : "Space");
                destIds_.push_back(x);
                infOk_.push_back(mitosisInfantryOk(g, p, d.system, x));  // (fixes 61) Arborec infantry: only beside a Letani
            }
            for (size_t i = 0; i < infOk_.size(); ++i)  // (the first planet that takes every kind of ground force)
                if (infOk_[i]) {
                    r.value = int(i);
                    break;
                }
            destRow_ = int(rows_.size());
            rows_.push_back(r);
        }
        if (enemyShips)
            d_.context += " Blockaded by enemy ships: only ground forces can be produced.";
        firstRow();
        changed();
    }

protected:
    void buildAnswer() override {
        answer_ = Answer();
        answer_.data.assign(kUnitTypes + 1, 0);
        answer_.data[kUnitTypes] = destIds_.empty() ? -1 : destIds_[0];
        for (const Row& r : rows_) {
            if (r.a >= 0) answer_.data[r.a] = r.value;
            else answer_.data[kUnitTypes] = destIds_[r.value];
        }
        balance();
        if (split())  // (0.91.17, pull request #17) the ground forces split between planets: [planet, infantry, mech] for each
            for (size_t i = 0; i < alloc_.size(); ++i)
                if (alloc_[i][0] + alloc_[i][1] > 0) answer_.data.insert(answer_.data.end(), {destIds_[i], alloc_[i][0], alloc_[i][1]});
    }
    std::vector<std::string> summary() override {
        int counts[kUnitTypes] = {};
        int units = 0;
        for (const Row& r : rows_)
            if (r.a >= 0) {
                counts[r.a] = r.value;
                units += r.value;
            }
        // (0.90.02) what the engine charges: captured units paying (Amalgamation) come off, as in the question's own check
        const int captured = d_.value >= 1000 ? 0 : amalgamationSavings(g_, d_.player, counts);
        int cost = std::max(0, productionCost(g_, d_.player, counts) - d_.value - captured) + terrafactoryExtra(g_, d_.player, d_.system, counts);
        if (d_.planet >= 0 && d_.costCap > 0)  // Integrated Economy (after 0.44.4): the cost limit, not a unit count
            return {"Combined cost " + std::to_string(unitsCostValue(g_, d_.player, counts)) + " / " + std::to_string(d_.costCap) + "    Pay " +
                    std::to_string(cost) + " (you can spend " + std::to_string(spendable(g_, d_.player, false)) + ")"};
        std::vector<std::string> out = {"Units " + std::to_string(units) + " / " + std::to_string(d_.amount) + "    Cost " + std::to_string(cost) +
                                        " (you can spend " + std::to_string(spendable(g_, d_.player, false)) + ")"};
        if (d_.reclaim) {  // (0.61.1: LRR 23.4a - said before the confirmation asks)
            int back = 0;
            for (int t = 0; t < kUnitTypes; ++t)
                back += std::max(0, counts[t] - unitsAvailable(g_, d_.player, UnitType(t)) - amalgamationOwn(g_, d_.player, UnitType(t)));
            if (back) out.push_back(std::to_string(back) + (back > 1 ? " units come" : " unit comes") + " off the board (none left in reinforcements)");
        }
        if (captured > 0) out.push_back("Captured units pay " + std::to_string(captured) + " (Amalgamation)");
        return out;
    }
    bool hasSuggestion() const override { return true; }
    void suggest() override {
        Answer s = aiAnswer(g_, d_, rng_);
        lastMain_ = -1;  // (all the ground forces on the suggested planet again)
        for (Row& r : rows_) {
            if (r.a >= 0) r.value = std::min(r.max, s.data[r.a]);
            else
                for (size_t i = 0; i < destIds_.size(); ++i)
                    if (destIds_[i] == s.data[kUnitTypes]) r.value = int(i);
        }
    }
    std::string confirmLabel() const override { return "Produce"; }
    // 0.61.1 (owner 2026-11-18 W19: "Make sure that a warning appears if a player is about to remove a piece") LRR 23.4a
    std::string confirmWarning() const override {
        if (!d_.reclaim || answer_.data.size() < size_t(kUnitTypes)) return "";
        std::string list;
        int n = 0;
        for (int t = 0; t < kUnitTypes; ++t) {
            const int k = answer_.data[size_t(t)] - unitsAvailable(g_, d_.player, UnitType(t)) - amalgamationOwn(g_, d_.player, UnitType(t));
            if (k <= 0) continue;
            list += std::string(list.empty() ? "" : ", ") + std::to_string(k) + " " + unitTypeName(UnitType(t), k > 1);
            n += k;
        }
        if (!n) return "";
        return "None left in your reinforcements: " + list + std::string(n > 1 ? " are" : " is") +
               " taken OFF THE BOARD to be placed here (Living Rules 23.4a). You pick which right after paying - from systems without your "
               "command token.";
    }

protected:
    // ---- (0.91.17, pull request #17 by nellthu; GitHub #16: "I should have the option to distribute them in any way between all planets which have
    // units that contributed to the production") how many new infantry [0] / mechs [1] go to each destination; the planet picked
    // in the "Ground forces go to" row (the main one) takes whatever the others don't
    int produced(UnitType t) const {
        for (const Row& r : rows_)
            if (r.a == int(t)) return r.value;
        return 0;
    }
    int mainDest() const { return destRow_ >= 0 ? rows_[size_t(destRow_)].value : 0; }
    bool split() const {
        const int m = mainDest();
        for (size_t i = 0; i < alloc_.size(); ++i)
            if (int(i) != m && alloc_[i][0] + alloc_[i][1] > 0) return true;
        return false;
    }
    bool canDistribute() const { return destIds_.size() > 1 && produced(UnitType::Infantry) + produced(UnitType::Mech) > 0; }
    // keeps the split adding up to the counts: new ones go to the main planet, fewer come off the others last first; another main
    // planet picked puts them all there
    void balance() {
        if (destIds_.empty()) return;
        alloc_.resize(destIds_.size(), {0, 0});
        const int m = mainDest(), n = int(alloc_.size());
        if (m != lastMain_) {
            for (auto& x : alloc_) x = {0, 0};
            lastMain_ = m;
        }
        const int want[2] = {produced(UnitType::Infantry), produced(UnitType::Mech)};
        for (int k = 0; k < 2; ++k) {
            int have = 0;
            for (const auto& x : alloc_) have += x[size_t(k)];
            if (have < want[k]) alloc_[size_t(m)][size_t(k)] += want[k] - have;
            for (int i = n - 1; i >= 0 && have > want[k]; --i) {
                if (i == m) continue;
                const int take = std::min(alloc_[size_t(i)][size_t(k)], have - want[k]);
                alloc_[size_t(i)][size_t(k)] -= take;
                have -= take;
            }
            if (have > want[k]) alloc_[size_t(m)][size_t(k)] -= have - want[k];
        }
    }
    // one more (dir 1) or one fewer (dir -1) of kind k (0 infantry, 1 mechs) on destination i - taken from / given to the main
    // planet (from / to the other planets when i is the main one)
    void moveOne(int i, int k, int dir) {
        const int m = mainDest(), n = int(alloc_.size());
        if (i < 0 || i >= n) return;
        auto takes = [&](int j) { return k == 1 || infOk_[size_t(j)]; };
        if (dir > 0) {
            if (!takes(i)) return;
            int from = -1;
            if (i != m && alloc_[size_t(m)][size_t(k)] > 0) from = m;
            else
                for (int j = n - 1; j >= 0 && from < 0; --j)
                    if (j != i && alloc_[size_t(j)][size_t(k)] > 0) from = j;
            if (from < 0) return;
            --alloc_[size_t(from)][size_t(k)];
            ++alloc_[size_t(i)][size_t(k)];
        } else {
            if (alloc_[size_t(i)][size_t(k)] <= 0) return;
            int to = i != m ? m : -1;
            for (int j = 0; j < n && to < 0; ++j)
                if (j != m && takes(j)) to = j;
            if (to < 0) return;
            --alloc_[size_t(i)][size_t(k)];
            ++alloc_[size_t(to)][size_t(k)];
        }
    }
    std::string destName(int i) const {
        const int x = destIds_[size_t(i)];
        return x >= 0 ? kPlanets[g_.planets[size_t(x)].def].name : "Space";
    }
    // "2 infantry on Arc Prime, 1 mech in space" - the split, for the line under the wheel
    std::string splitText() const {
        std::string out;
        for (size_t i = 0; i < alloc_.size(); ++i) {
            const int inf = alloc_[i][0], mech = alloc_[i][1];
            if (!inf && !mech) continue;
            std::string what = inf ? std::to_string(inf) + " inf" : "";
            if (mech) what += std::string(what.empty() ? "" : " + ") + std::to_string(mech) + (mech > 1 ? " mechs" : " mech");
            out += std::string(out.empty() ? "" : ", ") + what + " " + destName(int(i));
        }
        return out;
    }

    std::vector<int> destIds_;
    std::vector<bool> infOk_;
    std::vector<std::array<int, 2>> alloc_;
    int destRow_ = -1;
    int lastMain_ = -1;
    Rng rng_{11};
};

// ------------------------------------------------------------------- radial menus (0.58.4)
// Shared drawing for the owner's wheel menus: angles in radians, 0 = right, growing clockwise on screen.
namespace radial {
constexpr float kPi = 3.14159265f;
// a ring slice from r0 to r1 between angles a0 and a1
void slice(Canvas& c, float cx, float cy, float r0, float r1, float a0, float a1, uint32_t col, int alpha) {
    const int steps = std::max(2, int((a1 - a0) / (kPi / 36.f)) + 1);
    float xs[160], ys[160];
    int n = 0;
    for (int i = 0; i <= steps && n < 78; ++i) {
        const float a = a0 + (a1 - a0) * float(i) / float(steps);
        xs[n] = cx + std::cos(a) * r1;
        ys[n++] = cy + std::sin(a) * r1;
    }
    for (int i = steps; i >= 0 && n < 158; --i) {
        const float a = a0 + (a1 - a0) * float(i) / float(steps);
        xs[n] = cx + std::cos(a) * r0;
        ys[n++] = cy + std::sin(a) * r0;
    }
    c.fillPolygon(xs, ys, n, col, alpha);
}
void spoke(Canvas& c, float cx, float cy, float r0, float r1, float a, uint32_t col, int alpha) {
    c.line(cx + std::cos(a) * r0, cy + std::sin(a) * r0, cx + std::cos(a) * r1, cy + std::sin(a) * r1, col, 1.5f, alpha);
}
// a small solid triangle pointing up or down, centred on (x, y)
void arrow(Canvas& c, float x, float y, bool up, uint32_t col, int alpha = 255) {
    const float w = 6.f, h = 4.5f;
    const float xs[3] = {x - w, x + w, x}, ys[3] = {up ? y + h : y - h, up ? y + h : y - h, up ? y - h : y + h};
    c.fillPolygon(xs, ys, 3, col, alpha);
}
// the centre button: always lit (yellow) or grey until there is something to confirm
void centre(Canvas& c, float cx, float cy, float r, const std::string& label, const std::string& sub, bool lit, uint32_t now) {
    const uint32_t fill = lit ? rgb(234, 190, 64) : rgb(70, 74, 88);
    const uint32_t ink = lit ? rgb(36, 26, 6) : rgb(150, 154, 168);
    if (lit) {  // a slow glow round it
        const int pulse = 40 + int(30.f * (0.5f + 0.5f * std::sin(float(now % 100000u) / 300.f)));
        c.ring(cx, cy, r + 4.f, 4.f, rgb(255, 210, 90), pulse);
    }
    c.fillCircle(cx, cy, r, fill);
    c.ring(cx, cy, r, 2.f, lit ? rgb(255, 236, 160) : rgb(110, 114, 130));
    // (0.91.2, from the Spanish edition: a label wider than the hub in the bold medium letters - then the small bold ones)
    const FontData& lf = textWidth(FONT_MDB, label) <= int(2.f * r) - 8 ? FONT_MDB : FONT_SMB;
    drawTextAligned(c, lf, int(cx - r), int(cy) - (sub.empty() ? 9 : 14) + (&lf == &FONT_MDB ? 0 : 2), int(2.f * r), Align::Center, label, ink);
    if (!sub.empty()) drawTextAligned(c, FONT_XS, int(cx - r), int(cy) + 5, int(2.f * r), Align::Center, fitText(FONT_XS, sub, int(2.f * r) - 6), ink);
}
}  // namespace radial

// 0.58.4 (owner: "Whenever the human player is producing a ship, a pop-up radial wheel menu appears. Between each
// spoke of the wheel, the ship type in that player's color shows. Next to the ship, inside the wheel menu, is the
// number window and some arrows ... The center of the wheel is a button that says Confirm. It is always yellow as
// players can choose whether or not they want to produce a unit."). Every unit type the faction can produce has a
// place (the ones it can't produce here are dimmed and say why), clockwise from the top; the ground forces'
// destination is a stop of its own under the wheel. Left / right turn, up / down (the arrows, the mouse wheel) change
// the number; the values live in ProduceUI's rows, so the answer, the suggestion and the checks are unchanged.
class ProduceWheelUI : public ProduceUI {
public:
    ProduceWheelUI(const Game& g, const Decision& d) : ProduceUI(g, d) {
        const int p = d.player;
        const bool enemyShips = blockaded(g, p, d.system);
        static const UnitType kOrder[] = {UnitType::Carrier, UnitType::Cruiser,  UnitType::Destroyer, UnitType::Dreadnought,
                                          UnitType::Flagship, UnitType::Flagship2, UnitType::WarSun,    UnitType::Fighter,
                                          UnitType::Infantry, UnitType::Mech};
        for (UnitType ut : kOrder) {
            const int t = int(ut);
            if (t >= kUnitTypes) continue;
            const UnitDef& u = unitDef(g, p, ut);
            if (u.cost2 <= 0) continue;  // (Flagship2, the Lady, is only the Ghemina's)
            Item it;
            it.type = ut;
            it.name = u.name;
            for (size_t i = 0; i < rows_.size(); ++i)
                if (rows_[i].a == t) it.row = int(i);
            if (it.row >= 0) {
                const int c2 = unitCost2(g, p, ut);
                it.why = c2 == 1 ? "1 res for 2" : std::to_string((c2 + 1) / 2) + " res";
                if (unitsAvailable(g, p, ut) <= 0 && amalgamationOwn(g, p, ut) > 0) it.why += ", captured";  // (fixes 35: Amalgamation)
                else if (d.reclaim && unitsAvailable(g, p, ut) <= 0) it.why += ", take back";  // (0.61.1: none left - LRR 23.4a)
            } else if (d.hitMask && !((d.hitMask >> t) & 1)) it.why = "not here";
            else if (enemyShips && isShip(ut)) it.why = "blockaded";
            else if (ut == UnitType::WarSun && !ownsWarSunTech(g, p)) it.why = "needs the tech";
            else it.why = "none left";
            items_.push_back(it);
        }
        for (size_t k = 0; k < items_.size(); ++k)
            if (items_[k].row >= 0) {
                sel_ = int(k);
                break;
            }
        if (sel_ < 0 && destRow_ >= 0) sel_ = int(items_.size());
    }

    bool update(const Input& in, uint32_t) override {
        if (!warn_.empty()) {
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
                warn_.clear();
                return true;
            }
            if (in.pressed(Btn::B)) warn_.clear();
            return false;
        }
        if (dist_) return updateDist(in);
        if (in.pressed(Btn::X) && canDistribute()) {  // (0.91.17) split the ground forces between planets
            openDist();
            return false;
        }
        const int stops = int(items_.size()) + (destRow_ >= 0 ? 1 : 0);
        auto turn = [&](int dir) {
            for (int k = 1; k <= stops; ++k) {
                const int s = ((sel_ + dir * k) % stops + stops) % stops;
                if (rowOf(s) >= 0) {
                    sel_ = s;
                    return;
                }
            }
        };
        if (stops > 0) {
            if (in.pressed(Btn::Right)) turn(1);
            if (in.pressed(Btn::Left)) turn(-1);
        }
        const bool kb = kbConfirm();
        const int row = rowOf(sel_);
        if (row >= 0) {
            int step = 0;
            if (in.pressed(Btn::Up) || in.pressed(Btn::R1) || (!kb && in.pressed(Btn::A))) step = 1;
            if (in.pressed(Btn::Down) || in.pressed(Btn::L1)) step = -1;
            if (step) stepRow(row, step, !kb && in.pressed(Btn::A));
        }
        if (in.pressed(Btn::Y)) {
            suggest();
            changed();
        }
        if (in.pressed(Btn::B)) {
            for (Row& x : rows_)
                if (!x.header && x.choices.empty()) x.value = x.min;
            changed();
        }
        if (in.pressed(Btn::Start) || (kb && in.pressed(Btn::A))) {
            buildAnswer();
            const std::string e = d_.validate ? d_.validate(answer_) : "";
            if (e.empty()) {
                warn_ = confirmWarning();
                return warn_.empty();
            }
            setError(e);
        }
        return false;
    }

    bool backAvailable() const override { return dist_ || ProduceUI::backAvailable(); }  // (B leaves the Distribute page, no undo)
    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (dist_) return {{"\xE2\x96\xB2\xE2\x96\xBC", "Planet"}, {"\xE2\x97\x80\xE2\x96\xB6", "Fewer/more"}, {"B", "Done"}};
        std::vector<std::pair<std::string, std::string>> h = {{"\xE2\x97\x80\xE2\x96\xB6", "Unit"}, {"\xE2\x96\xB2\xE2\x96\xBC", "How many"}};
        h.push_back({kbConfirm() ? "A" : "START", "Confirm"});
        h.push_back({"Y", "Suggest"});
        if (canDistribute()) h.push_back({"X", "Distribute"});
        if (backAvailable()) h.push_back({"B", "Clear"});
        return h;
    }
    // (0.91.17) 8 more at the bottom while the ground forces are split: the line that says how fits above the totals
    Rect area() const override { return Rect{6, decisionPanelTop(), 410, (split() ? 428 : 420) + roomy()}; }
    // (the PC interface at sizes with the height for it: two more lines of the question's words over the wheel)
    static int roomy() { return holo::on() && gameLayoutH() >= 540 ? 30 : 0; }
    // the window: hologram glass with its caption, or the old panel
    static void frame(Canvas& c, Rect a, const std::string& title) {
        if (holo::on()) {
            holo::emitter(c, a);
            holo::glass(c, a, 0, 0, 242);
            holo::metal(c, Rect{a.x, a.y, a.w, holo::kCapH});
            drawText(c, FONT_MDB, a.x + 12, a.y + (holo::kCapH - FONT_MDB.lineHeight) / 2, fitText(FONT_MDB, title, a.w - 24), theme::text);
        } else {
            c.fillRoundRect(a.x, a.y, a.w, a.h, 10, rgb(8, 11, 22), 214);
            c.frameRoundRect(a.x, a.y, a.w, a.h, 10, theme::border);
            drawText(c, FONT_MDB, a.x + 12, a.y + 6, fitText(FONT_MDB, title, a.w - 24), theme::text);
        }
    }

    void draw(Canvas& c, uint32_t now) override {
        if (dist_) {
            drawDist(c);
            return;
        }
        const Rect a = area();
        const int p = d_.player;
        const uint32_t pc = p >= 0 && p < g_.numPlayers ? pcolours::base(g_.players[size_t(p)].color) : theme::gold;
        frame(c, a, d_.prompt);
        hits::addBlock(a);  // (a click inside the window is not for the map)
        int ty = a.y + 26;
        const std::vector<std::string> words = wrapText(FONT_XS, d_.context, a.w - 24);
        const size_t most = roomy() ? 4 : 2;
        for (size_t k = 0; k < words.size() && k < most; ++k) {
            const bool cut = holo::on() && k + 1 == most && words.size() > most;
            drawText(c, FONT_XS, a.x + 12, ty, cut ? fitText(FONT_XS, words[k] + " ...", a.w - 24) : words[k], theme::dim);
            ty += 12;
        }
        const float cx = float(a.x + a.w / 2), cy = float(a.y + 214 + roomy());
        const float R0 = 48.f, R1 = 158.f;
        const int n = std::max(1, int(items_.size()));
        const float span = 2.f * radial::kPi / float(n);
        c.fillCircle(cx, cy, R1 + 3.f, rgb(4, 6, 14), 200);
        for (int k = 0; k < int(items_.size()); ++k) {  // the slices
            const Item& it = items_[size_t(k)];
            const float mid = -radial::kPi / 2.f + span * float(k);
            const bool on = k == sel_, avail = it.row >= 0;
            const int v = avail ? rows_[size_t(it.row)].value : 0;
            const uint32_t fill = on ? mix(theme::panelHi, pc, 70) : v > 0 ? mix(rgb(16, 20, 36), pc, 40) : rgb(14, 18, 32);
            radial::slice(c, cx, cy, R0, R1, mid - span / 2.f, mid + span / 2.f, fill, avail ? 240 : 170);
        }
        for (int k = 0; k < n && items_.size() > 1; ++k)
            radial::spoke(c, cx, cy, R0, R1, -radial::kPi / 2.f + span * (float(k) - 0.5f), theme::border, 255);
        c.ring(cx, cy, R1, 2.f, theme::border);
        if (sel_ >= 0 && sel_ < int(items_.size())) {  // the chosen slice's rim in gold
            const float mid = -radial::kPi / 2.f + span * float(sel_);
            for (float t = -span / 2.f; t < span / 2.f; t += 0.02f)
                c.fillCircle(cx + std::cos(mid + t) * R1, cy + std::sin(mid + t) * R1, 1.6f, theme::gold);
        }
        const bool kb = kbConfirm();
        for (int k = 0; k < int(items_.size()); ++k) {
            const Item& it = items_[size_t(k)];
            const float mid = -radial::kPi / 2.f + span * float(k);
            const float ux = std::cos(mid), uy = std::sin(mid);
            const bool avail = it.row >= 0, on = k == sel_;
            // the unit, in the player's colour
            const float ax = cx + ux * 110.f, ay = cy + uy * 110.f;
            const float len = it.type == UnitType::WarSun || it.type == UnitType::Flagship || it.type == UnitType::Flagship2 ? 46.f
                              : it.type == UnitType::Fighter || isGroundForce(it.type)                             ? 26.f
                                                                                                                    : 38.f;
            tileview::drawUnit(c, it.type, ax, ay, len, pc, false, avail ? 255 : 70, false, now, isGroundForce(it.type));
            // its name and price on the picture's outer side (above it in the top half, below it in the bottom half)
            const float halfH = it.type == UnitType::WarSun ? 22.f : isGroundForce(it.type) ? 14.f : it.type == UnitType::Fighter ? 8.f : 13.f;
            const int ty = uy < 0.f ? int(ay - halfH) - 25 : int(ay + halfH) + 2;
            drawTextAligned(c, FONT_XS, int(ax) - 50, ty, 100, Align::Center, fitText(FONT_XS, it.name, 96),
                            avail ? (on ? theme::text : rgb(196, 202, 218)) : theme::faint);
            drawTextAligned(c, FONT_XS, int(ax) - 50, ty + 11, 100, Align::Center, it.why, avail ? theme::faint : rgb(150, 110, 110));
            // the number window and its arrows, toward the centre
            const float bx = cx + ux * 70.f, by = cy + uy * 70.f;
            const int k2 = k;
            if (avail) {
                const int v = rows_[size_t(it.row)].value;
                c.fillRoundRect(int(bx) - 14, int(by) - 10, 28, 20, 5, rgb(5, 7, 14), 245);
                c.frameRoundRect(int(bx) - 14, int(by) - 10, 28, 20, 5, on ? theme::gold : theme::border, on ? 2 : 1);
                drawTextAligned(c, FONT_MDB, int(bx) - 14, int(by) - 9, 28, Align::Center, std::to_string(v), v > 0 ? theme::gold : theme::faint);
                const bool canUp = v < rows_[size_t(it.row)].max, canDown = v > rows_[size_t(it.row)].min;
                radial::arrow(c, bx, by - 16.f, true, canUp ? (on ? theme::text : theme::dim) : theme::faint, canUp ? 255 : 90);
                radial::arrow(c, bx, by + 16.f, false, canDown ? (on ? theme::text : theme::dim) : theme::faint, canDown ? 255 : 90);
                // the mouse: point at the unit to pick it; a click on it adds one (with keyboard & mouse), the arrows step
                if (kb)
                    hits::addAction(
                        Rect{int(ax) - 28, int(ay) - 22, 56, 54},
                        [this, k2]() {
                            if (sel_ == k2) stepRow(rowOf(k2), 1, true);
                            else sel_ = k2;
                        },
                        hits::Light::Round);
                else hits::add(Rect{int(ax) - 28, int(ay) - 22, 56, 54}, [this, k2]() { sel_ = k2; });
                hits::addAction(Rect{int(bx) - 12, int(by) - 23, 24, 12}, [this, k2]() {
                    sel_ = k2;
                    stepRow(rowOf(k2), 1, false);
                });
                hits::addAction(Rect{int(bx) - 12, int(by) + 11, 24, 12}, [this, k2]() {
                    sel_ = k2;
                    stepRow(rowOf(k2), -1, false);
                });
                hits::addAction(Rect{int(bx) - 14, int(by) - 10, 28, 20}, [this, k2]() { sel_ = k2; });
            } else {
                drawTextAligned(c, FONT_MDB, int(bx) - 14, int(by) - 9, 28, Align::Center, "-", theme::faint);
            }
        }
        // the centre: Confirm, always lit (producing nothing is allowed)
        int counts[kUnitTypes] = {};
        int units = 0;
        for (const Row& r : rows_)
            if (r.a >= 0) {
                counts[r.a] = r.value;
                units += r.value;
            }
        const int cost = std::max(0, productionCost(g_, d_.player, counts) - d_.value - (d_.value >= 1000 ? 0 : amalgamationSavings(g_, d_.player, counts))) +
                         terrafactoryExtra(g_, d_.player, d_.system, counts);
        radial::centre(c, cx, cy, 42.f, "Confirm", units ? std::to_string(units) + (units == 1 ? " unit, " : " units, ") + std::to_string(cost) + " res" : "nothing",
                       true, now);
        hits::addButton(Rect{int(cx) - 40, int(cy) - 40, 80, 80}, Btn::Start);
        // under the wheel: where the ground forces go, the totals, the checks
        int y = int(cy + R1) + 8;
        if (destRow_ >= 0) {
            const Row& r = rows_[size_t(destRow_)];
            const bool on = sel_ == int(items_.size());
            const std::string label = "Ground forces go to:";
            const std::string val = r.choices.empty() ? "" : r.choices[size_t(r.value)];
            const bool distBtn = canDistribute();  // (0.91.17) X / the button: split them between the planets
            const int maxV = distBtn ? 120 : 170;
            const int lw = textWidth(FONT_SM, label), vw = std::min(maxV, textWidth(FONT_SMB, val));
            const int x0 = distBtn ? a.x + 14 : a.x + (a.w - (lw + vw + 46)) / 2;
            if (distBtn) {
                const Rect b{a.x + a.w - 104, y - 3, 92, 19};
                if (holo::on()) holo::button(c, b, "Distribute", "X", split() ? holo::Btn_::On : holo::Btn_::Plain);
                else {
                    c.fillRoundRect(b.x, b.y, b.w, b.h, 5, split() ? mix(theme::panelHi, theme::gold, 30) : theme::panelHi, 245);
                    c.frameRoundRect(b.x, b.y, b.w, b.h, 5, split() ? theme::gold : theme::border);
                    drawTextAligned(c, FONT_SM, b.x, b.y + 2, b.w, Align::Center, keyText("X: Distribute"), theme::text);
                }
                hits::addButton(b, Btn::X);
            }
            if (on) c.fillRoundRect(x0 - 8, y - 2, lw + vw + 62, 18, 5, theme::panelHi, 245);
            drawText(c, FONT_SM, x0, y, label, on ? theme::text : theme::dim);
            const int vx = x0 + lw + 22;
            drawText(c, FONT_SM, vx - 14, y, "\xE2\x97\x80", on ? theme::text : theme::faint);
            drawText(c, FONT_SMB, vx, y, fitText(FONT_SMB, val, maxV), theme::gold);
            drawText(c, FONT_SM, vx + vw + 6, y, "\xE2\x96\xB6", on ? theme::text : theme::faint);
            const int dsel = int(items_.size());
            hits::add(Rect{x0 - 8, y - 2, lw + 14, 18}, [this, dsel]() { sel_ = dsel; });
            hits::addAction(Rect{vx - 18, y - 2, 18, 18}, [this, dsel]() {
                sel_ = dsel;
                stepRow(destRow_, -1, false);
            });
            hits::addAction(Rect{vx, y - 2, vw + 20, 18}, [this, dsel]() {
                sel_ = dsel;
                stepRow(destRow_, 1, false);
            });
            y += 18;
            if (split()) {  // (0.91.17) the split, in place of the totals' first line
                drawTextAligned(c, FONT_XS, a.x, y, a.w, Align::Center, fitText(FONT_XS, splitText(), a.w - 20), rgb(232, 200, 120));
                y += 12;
            }
        }
        const std::vector<std::string> sum = summary();
        for (const std::string& l : sum) {
            drawTextAligned(c, FONT_SM, a.x, y, a.w, Align::Center, fitText(FONT_SM, l, a.w - 20), theme::text);
            y += 14;
        }
        const std::string& msg = !error_.empty() ? error_ : live_;
        if (!msg.empty())
            drawTextAligned(c, FONT_XS, a.x, y + 1, a.w, Align::Center, fitText(FONT_XS, msg, a.w - 20), !error_.empty() ? theme::red : rgb(232, 170, 60));
        if (!warn_.empty() && holo::on()) askBox(c, a, "Are you sure?", warn_, "Go ahead", "Back", rgb(232, 170, 60));
        else if (!warn_.empty()) {
            const std::vector<std::string> lines = wrapText(FONT_SM, warn_, a.w - 60);
            const int bh = 54 + int(lines.size()) * 15;
            const Rect b{a.x + 20, int(cy) - bh / 2, a.w - 40, bh};
            c.fillRoundRect(b.x, b.y, b.w, b.h, 10, rgb(14, 18, 32), 245);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 10, rgb(232, 170, 60), 2);
            int ly = b.y + 10;
            for (const std::string& l : lines) {
                drawTextAligned(c, FONT_SM, b.x, ly, b.w, Align::Center, l, rgb(255, 225, 150));
                ly += 15;
            }
            hits::addButton(Rect{b.x, b.y, b.w / 2, b.h}, Btn::A);
            hits::addButton(Rect{b.x + b.w / 2, b.y, b.w / 2, b.h}, Btn::B);
            drawTextAligned(c, FONT_SMB, b.x, b.y + b.h - 24, b.w, Align::Center, keyText("A: Go ahead     B: Back"), theme::text);
        }
    }

private:
    struct Item {
        UnitType type = UnitType::Carrier;
        std::string name, why;
        int row = -1;  // its row in ProduceUI (-1: can't be produced here)
    };
    int rowOf(int s) const {
        if (s >= 0 && s < int(items_.size())) return items_[size_t(s)].row;
        if (s == int(items_.size())) return destRow_;
        return -1;
    }
    std::vector<Item> items_;
    int sel_ = -1;

    // ---- (0.91.17, pull request #17) the Distribute page: the new ground forces split between the planets with units that have PRODUCTION
    struct DistRow {
        int dest, kind;  // destIds_ index, 0 infantry / 1 mechs
    };
    std::vector<DistRow> distRows() const {
        std::vector<DistRow> v;
        const bool inf = produced(UnitType::Infantry) > 0, mech = produced(UnitType::Mech) > 0;
        for (int i = 0; i < int(destIds_.size()); ++i) {
            if (inf && (infOk_[size_t(i)] || alloc_[size_t(i)][0] > 0)) v.push_back({i, 0});
            if (mech) v.push_back({i, 1});
        }
        return v;
    }
    void openDist() {
        if (!canDistribute()) return;
        buildAnswer();
        dist_ = true;
        distCur_ = 0;
    }
    void distStep(int row, int dir) {
        const std::vector<DistRow> rows = distRows();
        if (row < 0 || row >= int(rows.size())) return;
        moveOne(rows[size_t(row)].dest, rows[size_t(row)].kind, dir);
        changed();
    }
    bool updateDist(const Input& in) {
        const int n = int(distRows().size());
        if (n == 0 || in.pressed(Btn::A) || in.pressed(Btn::B) || in.pressed(Btn::X) || in.pressed(Btn::Start)) {
            dist_ = false;  // back to the wheel (confirmed there)
            return false;
        }
        if (in.pressed(Btn::Up)) distCur_ = (distCur_ + n - 1) % n;
        if (in.pressed(Btn::Down)) distCur_ = (distCur_ + 1) % n;
        distCur_ = std::min(distCur_, n - 1);
        if (in.pressed(Btn::Right) || in.pressed(Btn::R1)) distStep(distCur_, 1);
        if (in.pressed(Btn::Left) || in.pressed(Btn::L1)) distStep(distCur_, -1);
        return false;
    }
    void drawDist(Canvas& c) {
        const Rect a = area();
        frame(c, a, "Place the new ground forces");
        hits::addBlock(a);
        int ty = a.y + 26;
        for (const std::string& l : wrapText(FONT_XS, "On any planet here with your units that have PRODUCTION. The planet picked under the wheel "
                                                       "takes the rest.", a.w - 24)) {
            drawText(c, FONT_XS, a.x + 12, ty, l, theme::dim);
            ty += 12;
        }
        const std::vector<DistRow> rows = distRows();
        const int rowH = 24, mainI = mainDest();
        int y = ty + 8;
        int last = -1;
        for (int r = 0; r < int(rows.size()) && y + rowH < a.y + a.h - 60; ++r) {
            const DistRow& dr = rows[size_t(r)];
            const bool on = r == distCur_;
            if (on && holo::on()) holo::row(c, Rect{a.x + 8, y, a.w - 16, rowH - 2});
            else if (on) c.fillRoundRect(a.x + 8, y, a.w - 16, rowH - 2, 5, theme::panelHi, 245);
            if (dr.dest != last)
                drawText(c, FONT_SMB, a.x + 18, y + 4, fitText(FONT_SMB, destName(dr.dest) + (dr.dest == mainI ? " (the rest)" : ""), 200),
                         on ? theme::text : rgb(190, 196, 212));
            last = dr.dest;
            drawText(c, FONT_SM, a.x + 226, y + 4, dr.kind == 0 ? "Infantry" : "Mechs", on ? theme::text : theme::dim);
            const int v = alloc_[size_t(dr.dest)][size_t(dr.kind)], vx = a.x + a.w - 84;
            drawTextAligned(c, FONT_MDB, vx, y + 2, 60, Align::Center, std::to_string(v), v > 0 ? theme::gold : theme::faint);
            drawText(c, FONT_SM, vx - 4, y + 4, "\xE2\x97\x80", on ? theme::text : theme::faint);
            drawText(c, FONT_SM, vx + 58, y + 4, "\xE2\x96\xB6", on ? theme::text : theme::faint);
            const int r2 = r;
            hits::add(Rect{a.x + 8, y, a.w - 110, rowH - 2}, [this, r2]() { distCur_ = r2; });
            hits::addAction(Rect{vx - 10, y, 24, rowH - 2}, [this, r2]() {
                distCur_ = r2;
                distStep(r2, -1);
            });
            hits::addAction(Rect{vx + 48, y, 26, rowH - 2}, [this, r2]() {
                distCur_ = r2;
                distStep(r2, 1);
            });
            y += rowH;
        }
        const std::string& msg = !error_.empty() ? error_ : live_;
        if (!msg.empty())
            drawTextAligned(c, FONT_XS, a.x, a.y + a.h - 50, a.w, Align::Center, fitText(FONT_XS, msg, a.w - 20), !error_.empty() ? theme::red : rgb(232, 170, 60));
        const Rect done{a.x + a.w / 2 - 50, a.y + a.h - 34, 100, 24};
        if (holo::on()) holo::button(c, done, "Done", "B", holo::Btn_::Primary);
        else {
            c.fillRoundRect(done.x, done.y, done.w, done.h, 6, theme::panelHi, 245);
            c.frameRoundRect(done.x, done.y, done.w, done.h, 6, theme::gold);
            drawTextAligned(c, FONT_SMB, done.x, done.y + 5, done.w, Align::Center, "Done", theme::text);
        }
        hits::addButton(done, Btn::B);
    }
    bool dist_ = false;
    int distCur_ = 0;
};

// ------------------------------------------------------------------- move
class MoveUI : public RowsUI {
public:
    MoveUI(const Game& g, const Decision& d, MapView& map) : RowsUI(g, d), map_(map) {
        const int p = d.player, act = d.system;
        struct Carrier {
            int sys, mv;
        };
        std::vector<Carrier> carriers;
        std::vector<int> shipSystems;
        for (size_t s = 0; s < g.systems.size(); ++s) {
            if (int(s) == act ||
                (g.systems[s].hasToken(p) && !g.fx.dominusOrb && !(heroActive(g, p, "nomad") && flagshipIn(g, p, int(s))) && !freeholdAt(g, p, int(s))) ||
                g.systems[s].isHyperlane())
                continue;
            const Force& f = g.systems[s].space[p];
            bool anyShip = false;
            for (int t : kShipIdx) {
                if (!f.n[t] || t == int(UnitType::Fighter)) continue;
                const bool mendosa = !shipReach(g, p, int(s), act, UnitType(t), moveBonusMax(g, p)).ok;
                if (mendosa && !mendosaReach(g, p, int(s), act, UnitType(t)).ok) continue;  // (0.91.12) Captain Mendosa's ship too
                anyShip = true;
                if (unitDef(g, p, UnitType(t)).capacity > 0)
                    carriers.push_back({int(s), (mendosa || (g.fixes >= 67 && mendosaGain(g, p, int(s), UnitType(t)) > 0) ? maxShipMove(g) : moveValue(g, p, int(s), UnitType(t))) + moveBonusMax(g, p)});
            }
            if (f.n[int(UnitType::Fighter)] && shipReach(g, p, int(s), act, UnitType::Fighter, moveBonusMax(g, p)).ok) anyShip = true;
            // Floating factories (Saar) move and carry like ships
            if (f.count(UnitType::SpaceDock) && movesAsShip(g, p, UnitType::SpaceDock) &&
                (shipReach(g, p, int(s), act, UnitType::SpaceDock, moveBonusMax(g, p)).ok ||
                 (g.fixes >= 67 && mendosaReach(g, p, int(s), act, UnitType::SpaceDock).ok))) {  // (0.91.75: Captain Mendosa's too)
                anyShip = true;
                carriers.push_back({int(s), moveValue(g, p, int(s), UnitType::SpaceDock) + (g.fixes >= 67 ? mendosaGain(g, p, int(s), UnitType::SpaceDock) : 0) + moveBonusMax(g, p)});
            }
            if (anyShip) shipSystems.push_back(int(s));
        }
        for (int s : shipSystems) addSystemRows(s, false);
        // (0.91.2, fixes 54 - R1, LRR 58.4e) the ships with capacity already here may fly out and back in on a route (Waypoints)
        if (act >= 0 && g.fixes >= 54 && roundTripPickup(g, p, act)) {
            for (int t = 0; t < kUnitTypes; ++t) {
                const UnitType ut = UnitType(t);
                if (!g.systems[size_t(act)].space[size_t(p)].n[t] || ut == UnitType::Fighter || !movesAsShip(g, p, ut) || unitDef(g, p, ut).capacity <= 0)
                    continue;
                carriers.push_back({act, moveValue(g, p, act, ut) + moveBonusMax(g, p)});  // (round trips: the pick-ups below)
            }
            if (addTripRows()) shipSystems.push_back(act);
        }
        shipSystems_ = shipSystems;
        // Systems a moving carrier passes through: fighters and ground forces can be picked up there.
        for (size_t s = 0; s < g.systems.size(); ++s) {
            if (int(s) == act ||
                (g.systems[s].hasToken(p) && !g.fx.dominusOrb && !(heroActive(g, p, "nomad") && flagshipIn(g, p, int(s))) && !freeholdAt(g, p, int(s))) ||
                g.systems[s].isHyperlane())
                continue;
            if (std::find(shipSystems.begin(), shipSystems.end(), int(s)) != shipSystems.end()) continue;
            if (!passableFor(g, p, int(s))) continue;
            bool units = g.systems[s].space[p].count(UnitType::Fighter) || g.systems[s].space[p].groundForces() ||
                         avatarCount(g, p, g.systems[s].space[p]);  // (0.89.88: the Avatar of Mirrors)
            for (int16_t pl : g.systems[s].planets)
                if (g.planets[pl].units[p].groundForces() || avatarCount(g, p, g.planets[pl].units[p])) units = true;
            if (!units) continue;
            bool onRoute = false;
            for (const Carrier& c : carriers)
                if (travelCost(g, p, c.sys, int(s)) + travelCost(g, p, int(s), act) <= c.mv) onRoute = true;
            if (onRoute) addSystemRows(int(s), true);
        }
        // (0.90.03, owner 2026-11-30: "if a ground unit is in space or on a separate planet, I can't move that unit to an unexplored
        // planet there") what the player's units already in the active system can do - said under the rows
        if (act >= 0) {
            const SystemState& as = g.systems[size_t(act)];
            const Force& sp = as.space[size_t(p)];
            if (sp.groundForces() > 0)
                hereNotes_.push_back(forceWords(sp.count(UnitType::Infantry), sp.count(UnitType::Mech)) + " in space here: they land after the move.");
            if (carriers.empty())
                for (int16_t pl : as.planets) {
                    const Force& pf = g.planets[size_t(pl)].units[size_t(p)];
                    if (pf.groundForces() > 0)
                        hereNotes_.push_back(forceWords(pf.count(UnitType::Infantry), pf.count(UnitType::Mech)) + " on " + kPlanets[g.planets[size_t(pl)].def].name +
                                             ": only a ship moving in can carry them.");
                }
        }
        // 0.30.0 (owner, LRR 95.1): ground forces on the active system's planets can be picked up by the
        // ships moving in, then landed on another planet of that system
        if (!carriers.empty() && act >= 0) {
            bool header = false;
            for (int16_t pl : g.systems[act].planets) {
                const Force& pf = g.planets[pl].units[p];
                for (UnitType ut : {UnitType::Infantry, UnitType::Mech, UnitType::Monument}) {
                    if (!pf.count(ut) || (ut == UnitType::Monument && !avatarMech(g, p))) continue;  // (0.89.88: the Avatar of Mirrors)
                    if (!header) {
                        Row h;
                        h.header = true;
                        h.label = "Pick up in " + systemLabel(act) + " (to land elsewhere there)";
                        rows_.push_back(h);
                        header = true;
                    }
                    Row r;
                    r.label = std::string("  ") + (ut == UnitType::Monument ? unitLabel(g, p, ut) : unitTypeName(ut, true)) + " on " + kPlanets[g.planets[pl].def].name;
                    r.sub = std::to_string(pf.count(ut)) + " there, carried";
                    r.max = pf.count(ut);
                    r.a = act;
                    r.b = pl;
                    r.c = int(ut);
                    rows_.push_back(r);
                }
            }
        }
        addUnreachable();
        firstRow();
        changed();
    }
    ~MoveUI() override {
        map_.clearRoutes();
        if (wp_) map_.clearHighlights();
    }

    // ---- Waypoint Mode (0.56.0, owner: "a button option on the bottom right ... a cross-hair as its icon"): the ships
    // leaving a system follow a route picked on the map, stop by stop; pick-ups on it are offered; a gravity rift on
    // it is rolled for. X or the button switches it on; the routes stay when it is switched off.
    bool waypointsAvailable() const override { return d_.system >= 0 && !shipSystems_.empty(); }
    bool waypointsOn() const override { return wp_; }
    void toggleWaypoints() override {
        if (wp_) leaveWp();
        else enterWp();
    }
    bool mapMode() const override { return wp_; }
    bool backAvailable() const override { return wp_ || RowsUI::backAvailable(); }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (wp_ && wpFrom_ < 0) return {{"D-PAD", "Move"}, {"A", "Ships from here"}, {"B", "Back to the list"}};
        if (wp_)
            return {{"D-PAD", "Move"}, {"A", "Add stop"}, {"B", "Remove last"}, {"X", "Automatic route"}, {"START", "Done"}};
        std::vector<std::pair<std::string, std::string>> h = RowsUI::hints();
        if (waypointsAvailable()) h.push_back({"X", "Waypoints"});
        return h;
    }
    bool update(const Input& in, uint32_t now) override {
        if (!warn_.empty()) return RowsUI::update(in, now);
        if (wp_) return updateWp(in);
        if (in.pressed(Btn::X) && waypointsAvailable()) {
            enterWp();
            return false;
        }
        return RowsUI::update(in, now);
    }
    void draw(Canvas& c, uint32_t now) override {
        if (!wp_) {
            RowsUI::draw(c, now);
            return;
        }
        // Waypoint Mode: the list steps aside for the map; a banner over it, as when a system is picked on the map
        const Rect r{6, decisionPanelTop(), 410, 0};
        std::vector<std::string> lines;
        std::string title = "Waypoint Mode";
        uint32_t warnCol = theme::red;
        std::string warn;
        if (wpFrom_ < 0) {
            lines.push_back("Choose the system your ships leave from (highlighted).");
        } else {
            const std::vector<int>& st = routes_[wpFrom_];
            title += ": ships from " + systemLabel(wpFrom_);
            std::string path = systemLabel(wpFrom_);
            for (int x : st) path += " > " + systemLabel(x);
            lines.push_back(path);
            lines.push_back(st.empty() ? "Choose the first system on the way (highlighted)."
                                       : "Choose the next system - the active one ends the route.");
            int rolls = riftRollsLeaving(g_, d_.player, wpFrom_) ? 1 : 0;
            for (int x : st) rolls += riftRollsLeaving(g_, d_.player, x) ? 1 : 0;
            if (rolls > 0)
                warn = "Leaving a gravity rift: each ship rolls " + std::to_string(rolls) + (rolls == 1 ? " die" : " dice") +
                       " - on 1-3 it is removed from the board with what it carries.";
        }
        std::vector<std::string> body, warnLines = warn.empty() ? std::vector<std::string>() : wrapText(FONT_SM, warn, r.w - 20);
        for (const std::string& l : lines)
            for (const std::string& w : wrapText(FONT_SM, l, r.w - 20)) body.push_back(w);
        // what moves (the list's summary), so the count of ships and the capacity stay in sight
        std::vector<std::string> sum = summaryCore();
        const int h = 26 + 15 * int(body.size() + warnLines.size() + sum.size()) + 8;
        c.fillRoundRect(r.x, r.y, r.w, h, 8, rgb(12, 17, 32), 225);
        c.frameRoundRect(r.x, r.y, r.w, h, 8, theme::gold, 1);
        drawText(c, FONT_MDB, r.x + 10, r.y + 5, fitText(FONT_MDB, title, r.w - 20), theme::gold);
        int y = r.y + 26;
        for (const std::string& l : body) {
            drawText(c, FONT_SM, r.x + 10, y, l, theme::text);
            y += 15;
        }
        for (const std::string& l : warnLines) {
            drawText(c, FONT_SM, r.x + 10, y, l, warnCol);
            y += 15;
        }
        for (const std::string& l : sum) {
            drawText(c, FONT_XS, r.x + 10, y + 1, fitText(FONT_XS, l, r.w - 20), theme::dim);
            y += 15;
        }
        if (!wpError_.empty()) {
            const int ey = 446 - 98;
            c.fillRoundRect(r.x, ey, r.w, 22, 6, rgb(70, 18, 18), 235);
            drawText(c, FONT_SM, r.x + 8, ey + 3, fitText(FONT_SM, wpError_, r.w - 16), rgb(255, 200, 200));
        }
    }

protected:
    MapView& map_;
    std::vector<int> shipSystems_;
    bool wp_ = false;
    int wpFrom_ = -1;
    std::vector<int> wpSources_;
    std::map<int, std::vector<int>> routes_;  // from -> stops (done or being made)
    std::string wpError_;

    std::vector<int> selectedSources() const {
        std::vector<int> out;
        for (const Row& r : rows_)
            if (!r.header && r.value > 0 && r.b == -1 && (r.a != d_.system || g_.fixes >= 54) && movesAsShip(g_, d_.player, UnitType(r.c)) &&
                std::find(out.begin(), out.end(), r.a) == out.end() &&
                std::find(shipSystems_.begin(), shipSystems_.end(), r.a) != shipSystems_.end())
                out.push_back(r.a);
        return out;
    }
    void enterWp() {
        std::vector<int> src = selectedSources();
        if (src.empty()) src = shipSystems_;
        if (src.empty()) return;
        wp_ = true;
        wpError_.clear();
        wpSources_ = src;
        wpFrom_ = src.size() == 1 ? src[0] : -1;
        refreshWp(true);
    }
    void leaveWp() {
        wp_ = false;
        wpFrom_ = -1;
        wpError_.clear();
        map_.clearHighlights();
        for (auto it = routes_.begin(); it != routes_.end();) it = it->second.empty() ? routes_.erase(it) : std::next(it);
        syncMap();
        changed();
    }
    std::vector<int> nextSteps() const {
        if (wpFrom_ < 0) return wpSources_;
        auto it = routes_.find(wpFrom_);
        static const std::vector<int> none;
        return routeNextSteps(g_, d_.player, wpFrom_, it == routes_.end() ? none : it->second, d_.system);
    }
    void refreshWp(bool moveCursor) {
        const std::vector<int> next = nextSteps();
        map_.setHighlights(next);
        if (moveCursor) {
            int at = wpFrom_;
            if (wpFrom_ >= 0 && !routes_[wpFrom_].empty()) at = routes_[wpFrom_].back();
            if (at < 0 && !next.empty()) at = next[0];
            if (at >= 0) map_.setCursor(g_, at);
        }
        syncMap();
    }
    // the routes on the map: done ones end in the active system; the one being made ends where it has got to
    void syncMap() {
        std::vector<MapView::RouteLine> lines;
        for (const auto& rt : routes_) {
            const bool editing = wp_ && rt.first == wpFrom_;
            if (rt.second.empty() && !editing) continue;
            MapView::RouteLine l;
            l.from = rt.first;
            l.stops = rt.second;
            l.to = editing ? -1 : d_.system;
            l.editing = editing;
            l.color = editing ? theme::gold : theme::cyan;
            l.roll.push_back(riftRollsLeaving(g_, d_.player, rt.first) ? 1 : 0);
            for (int x : rt.second) l.roll.push_back(riftRollsLeaving(g_, d_.player, x) ? 1 : 0);
            lines.push_back(l);
        }
        map_.setRoutes(lines);
    }
    bool updateWp(const Input& in) {
        if (in.pressed(Btn::Up)) map_.moveCursor(g_, 0);
        if (in.pressed(Btn::Right)) map_.moveCursor(g_, 1);
        if (in.pressed(Btn::Down)) map_.moveCursor(g_, 2);
        if (in.pressed(Btn::Left)) map_.moveCursor(g_, 3);
        if (int z = in.zoom()) map_.setZoom(map_.zoom() + z);
        const int act = d_.system, cur = map_.cursor();
        if (in.pressed(Btn::A)) {
            wpError_.clear();
            const std::vector<int> next = nextSteps();
            if (std::find(next.begin(), next.end(), cur) == next.end()) {
                wpError_ = wpFrom_ < 0 ? "Choose one of the highlighted systems - your ships move from there."
                                       : "That system isn't a step on from the end of the route (the next steps are highlighted).";
                return false;
            }
            if (wpFrom_ < 0) {
                wpFrom_ = cur;
                refreshWp(true);
                return false;
            }
            if (cur == act) {  // the route is complete
                finishRoute();
                return false;
            }
            routes_[wpFrom_].push_back(cur);
            addPickupRows(cur);
            refreshWp(false);
            changed();
            return false;
        }
        if (in.pressed(Btn::B)) {
            wpError_.clear();
            if (wpFrom_ >= 0 && !routes_[wpFrom_].empty()) {
                routes_[wpFrom_].pop_back();
                refreshWp(true);
                changed();
            } else if (wpFrom_ >= 0 && wpSources_.size() > 1) {
                routes_.erase(wpFrom_);
                wpFrom_ = -1;
                refreshWp(true);
                changed();
            } else {
                if (wpFrom_ >= 0) routes_.erase(wpFrom_);
                leaveWp();
            }
            return false;
        }
        if (in.pressed(Btn::X)) {  // the automatic route for these ships
            if (wpFrom_ >= 0) routes_.erase(wpFrom_);
            leaveWp();
            return false;
        }
        if (in.pressed(Btn::Start)) {
            wpError_.clear();
            if (wpFrom_ < 0 || routes_[wpFrom_].empty()) {
                if (wpFrom_ >= 0) routes_.erase(wpFrom_);
                leaveWp();
                return false;
            }
            const std::vector<int> next = nextSteps();
            if (std::find(next.begin(), next.end(), act) == next.end()) {
                wpError_ = "The route doesn't reach the active system yet - keep adding stops.";
                return false;
            }
            finishRoute();
        }
        return false;
    }
    void finishRoute() {
        const int from = wpFrom_;
        if (routes_[from].empty()) routes_.erase(from);  // (straight in: the automatic route)
        wp_ = false;
        wpFrom_ = -1;
        map_.clearHighlights();
        syncMap();
        // the list again, on the ships of that system
        for (int i = 0; i < int(rows_.size()); ++i)
            if (!rows_[size_t(i)].header && rows_[size_t(i)].a == from && rows_[size_t(i)].b == -1) {
                cursor_ = i;
                break;
            }
        changed();
    }
    // a stop with our fighters / ground forces: rows to pick them up (if the list doesn't have them yet)
    void addPickupRows(int s) {
        const int p = d_.player;
        bool units = g_.systems[size_t(s)].space[size_t(p)].count(UnitType::Fighter) || g_.systems[size_t(s)].space[size_t(p)].groundForces() ||
                     avatarCount(g_, p, g_.systems[size_t(s)].space[size_t(p)]);  // (0.89.88: the Avatar of Mirrors)
        for (int16_t pl : g_.systems[size_t(s)].planets)
            if (g_.planets[size_t(pl)].units[size_t(p)].groundForces() || avatarCount(g_, p, g_.planets[size_t(pl)].units[size_t(p)])) units = true;
        if (!units || g_.systems[size_t(s)].hasToken(p)) return;
        for (const Row& r : rows_)
            if (r.header && !r.info && r.a == s) return;
        std::vector<Row> keep;
        keep.swap(rows_);
        addSystemRows(s, true);
        std::vector<Row> added;
        added.swap(rows_);
        rows_.swap(keep);
        size_t at = rows_.size();
        for (size_t i = 0; i < rows_.size(); ++i)
            if (rows_[i].header && rows_[i].label.rfind("Can't reach", 0) == 0) {
                at = i;
                break;
            }
        if (int(at) <= cursor_) cursor_ += int(added.size());
        rows_.insert(rows_.begin() + long(at), added.begin(), added.end());
    }

    // 0.44.2 (tester: "2 Exotrireme IIs with move 2 ... don't show up"): ships near enough to wonder about that can't
    // reach the active system, listed at the end with the reason
    void addUnreachable() {
        const Game& g = g_;
        const int p = d_.player, act = d_.system;
        if (act < 0) return;
        const bool gd = moveBoost(g, p);  // (0.44.7: every +1 effect - Lightning Drives, Ionian Fuel Refinery... - not only Gravity Drive)
        const int n = int(g.systems.size());
        std::vector<int> plain(size_t(n), -1);  // moves away, ignoring everything in the way
        std::deque<int> q{act};
        plain[size_t(act)] = 0;
        while (!q.empty()) {
            const int u = q.front();
            q.pop_front();
            for (int v : routeNeighbors(g, p, u))
                if (plain[size_t(v)] < 0) {
                    plain[size_t(v)] = plain[size_t(u)] + 1;
                    q.push_back(v);
                }
        }
        bool header = false;
        for (int sys = 0; sys < n; ++sys) {
            if (sys == act || g.systems[size_t(sys)].isHyperlane() || plain[size_t(sys)] < 0) continue;
            const Force& f = g.systems[size_t(sys)].space[size_t(p)];
            for (int t : kShipIdx) {
                if (!f.n[t] || t == int(UnitType::Fighter)) continue;
                const UnitType ut = UnitType(t);
                const bool token = g.systems[size_t(sys)].hasToken(p) && !g.fx.dominusOrb && !(heroActive(g, p, "nomad") && flagshipIn(g, p, sys)) &&
                                   !freeholdAt(g, p, sys);
                if (!token && (shipReach(g, p, sys, act, ut, moveBonusMax(g, p)).ok || mendosaReach(g, p, sys, act, ut).ok)) continue;
                const int mv = moveValue(g, p, sys, ut), away = plain[size_t(sys)];
                if (mv <= 0 || away > mv + (gd ? 1 : 0) + 1) continue;  // (only the near ones)
                std::string why;
                if (token) why = "your command token is there";
                else if (anomaliesFor(g, p, sys) & kNebula) why = "starts in a nebula: move 1";
                else if (away > mv + (gd ? 1 : 0)) why = std::to_string(away) + " away, move " + std::to_string(mv) + (gd ? " (+1)" : "");
                else why = "blocked on the way (ships, anomaly)";
                if (!header) {
                    Row h;
                    h.header = true;
                    h.label = "Can't reach the active system";
                    rows_.push_back(h);
                    header = true;
                }
                Row r;
                r.header = r.info = true;
                r.label = std::string("  ") + std::to_string(f.n[t]) + " " + unitLabel(g, p, ut, f.n[t] > 1) + " in " + systemLabel(sys);
                r.sub = why;
                rows_.push_back(r);
            }
        }
    }

    // (fixes 54, R1) the active system's ships with capacity, to fly out and back: false if there are none
    bool addTripRows() {
        const int p = d_.player, act = d_.system;
        const Force& f = g_.systems[size_t(act)].space[size_t(p)];
        bool header = false;
        for (int t = 0; t < kUnitTypes; ++t) {
            const UnitType ut = UnitType(t);
            if (!f.n[t] || ut == UnitType::Fighter || !movesAsShip(g_, p, ut) || unitDef(g_, p, ut).capacity <= 0) continue;
            if (!header) {
                Row h;
                h.header = true;
                h.label = "Out of " + systemLabel(act) + keyText(" and back (route: X)");
                h.a = act;
                rows_.push_back(h);
                header = true;
            }
            Row r;
            r.label = std::string("  ") + (ut == UnitType::SpaceDock ? "Floating factories" : unitLabel(g_, p, ut, true));
            r.sub = std::to_string(f.n[t]) + " here, move " + std::to_string(moveValue(g_, p, act, ut));
            r.max = f.n[t];
            r.a = act;
            r.b = -1;
            r.c = t;
            rows_.push_back(r);
        }
        return header;
    }
    void addSystemRows(int s, bool pickupOnly) {
        const int p = d_.player, act = d_.system;
        const Force& f = g_.systems[s].space[p];
        Row h;
        h.header = true;
        h.label = pickupOnly ? "Pick up in " + systemLabel(s) + " (on the way)" : "From " + systemLabel(s);
        h.a = s;  // (0.56.0: Waypoint Mode looks for the systems already listed)
        rows_.push_back(h);
        for (int t = 0; t < kUnitTypes; ++t) {
            if (!f.n[t]) continue;
            UnitType ut = UnitType(t);
            const bool shipLike = movesAsShip(g_, p, ut);  // ships and floating factories
            if (isStructure(ut) && !shipLike && !(ut == UnitType::Monument && avatarMech(g_, p))) continue;  // (0.89.88: the Avatar - carried)
            Reach rch = shipReach(g_, p, s, act, ut, moveBonusMax(g_, p));
            bool mendosa = false;  // (0.91.12, the tester) reaches only with Captain Mendosa / Captain's Genome: 1 ship of the plan
            if (shipLike && ut != UnitType::Fighter && !rch.ok && mendosaReach(g_, p, s, act, ut).ok) {
                rch = mendosaReach(g_, p, s, act, ut);
                mendosa = true;
            }
            if (shipLike && ut != UnitType::Fighter && !rch.ok) continue;
            if (pickupOnly && shipLike && ut != UnitType::Fighter) continue;
            Row r;
            int eyeMax = -1;
            r.label = std::string("  ") + (ut == UnitType::SpaceDock ? "Floating factories" : unitLabel(g_, p, ut, true));
            r.sub = std::to_string(f.n[t]) + " here" + (rch.viaRift ? ", rift" : "") + (rch.needsBonus ? ", +" + std::to_string(std::max(1, int(rch.bonus))) + " move" : std::string());
            if (!shipLike || (ut == UnitType::Fighter && (!rch.ok || pickupOnly)))
                r.sub = std::to_string(f.n[t]) + " here, carried";
            else if (ut == UnitType::Fighter && rch.needsBonus && g_.fixes >= 7)  // (0.44.2: carried first, the +1 only if no room)
                r.sub = std::to_string(f.n[t]) + " here, carried / +1";
            // (0.91.75, the tester) a ship the +move could bring, or Captain Mendosa: both are said - he takes it when the +move is needed elsewhere
            if (!mendosa && shipLike && ut != UnitType::Fighter && rch.needsBonus && g_.fixes >= 67 && mendosaGain(g_, p, s, ut) > 0)
                r.sub = std::to_string(f.n[t]) + " here, +" + std::to_string(std::max(1, int(rch.bonus))) + (tfOn(g_) ? " or Genome" : " or Mendosa");
            if (rch.ok && shipLike) {  // (0.91.73) the Eye of Vogul: the ships it was used on (the others need a way of their own)
                const int eye = vogulShips(g_, p, s, ut);
                if (eye > 0) {
                    r.sub += ", " + (eye < f.n[t] ? std::to_string(eye) + " by the Eye" : std::string("Eye of Vogul"));
                    if (rch.vogul && eye < f.n[t] && !shipReachNoVogul(g_, p, s, act, ut, moveBonusMax(g_, p)).ok) eyeMax = eye;
                }
            }
            if (mendosa) {
                r.sub = std::string(tfOn(g_) ? "Genome" : "Mendosa") + ": move " + std::to_string(maxShipMove(g_));  // (1 of them)
                r.max = 1;
            } else
                r.max = eyeMax >= 0 && ut != UnitType::Fighter ? eyeMax : f.n[t];
            r.a = s;
            r.b = -1;
            r.c = t;
            rows_.push_back(r);
        }
        const bool mini = isFaction(g_, p, "ralnel");  // Miniaturization (Thunder's Edge): structures ride along
        if (mini && !pickupOnly)
            for (UnitType ut : {UnitType::PDS, UnitType::SpaceDock}) {
                if (!f.count(ut) || movesAsShip(g_, p, ut)) continue;
                Row r;
                r.label = std::string("  ") + unitTypeName(ut, true) + " (carried)";
                r.sub = std::to_string(f.count(ut)) + " here, no capacity needed";
                r.max = f.count(ut);
                r.a = s;
                r.b = -1;
                r.c = int(ut);
                rows_.push_back(r);
            }
        for (int16_t pl : g_.systems[s].planets) {
            const Force& pf = g_.planets[pl].units[p];
            for (UnitType ut : {UnitType::Infantry, UnitType::Mech, UnitType::PDS, UnitType::SpaceDock, UnitType::Monument}) {
                if (!pf.count(ut)) continue;
                const bool avatar = ut == UnitType::Monument && avatarMech(g_, p);  // (0.89.88) the Avatar of Mirrors: a mech
                if (ut == UnitType::Monument && !avatar) continue;
                if (isStructure(ut) && !avatar && (!mini || pickupOnly)) continue;
                Row r;
                r.label = std::string("  ") + (avatar ? unitLabel(g_, p, ut) : unitTypeName(ut, true)) + " on " + kPlanets[g_.planets[pl].def].name;
                r.sub = std::to_string(pf.count(ut)) + (isStructure(ut) && !avatar ? " there, no capacity needed" : " there, carried");
                r.max = pf.count(ut);
                r.a = s;
                r.b = pl;
                r.c = int(ut);
                rows_.push_back(r);
            }
        }
    }
    std::string systemLabel(int s) const {
        const SystemState& sy = g_.systems[s];
        if (sy.home >= 0) return playerName(g_, sy.home) + " home";
        const SystemDef& d = sy.d();
        return std::string(d.name) + (d.planetCount == 0 ? std::string(" (") + d.key + ")" : "");
    }
    void buildAnswer() override {
        answer_ = Answer();
        for (const Row& r : rows_)
            if (!r.header && r.value > 0) answer_.data.insert(answer_.data.end(), {r.a, r.b, r.c, r.value});
        // Waypoints: the routes of systems whose ships move (a route set before the ships are chosen waits)
        const std::vector<int> moving = selectedSources();
        for (const auto& rt : routes_) {
            if (rt.second.empty() || (wp_ && rt.first == wpFrom_)) continue;  // (the one being made isn't finished)
            if (std::find(moving.begin(), moving.end(), rt.first) == moving.end()) continue;
            for (int st : rt.second) answer_.data.insert(answer_.data.end(), {kWaypointTuple, rt.first, st, 0});
        }
        // (fixes 54, R1) the active system's ships out and back with no route set: when the units picked up elsewhere are all in one
        // system next door they can all fly to and back from, that system is the route
        const int act = d_.system;
        auto rt = routes_.find(act);
        if (act >= 0 && g_.fixes >= 54 && std::find(moving.begin(), moving.end(), act) != moving.end() && (rt == routes_.end() || rt->second.empty())) {
            std::set<int> from;
            for (const Row& r : rows_)
                if (!r.header && r.value > 0 && r.a != act && std::find(shipSystems_.begin(), shipSystems_.end(), r.a) == shipSystems_.end())
                    from.insert(r.a);
            if (from.size() == 1) {
                const std::vector<int> via{*from.begin()};
                bool all = true;
                for (const Row& r : rows_)
                    if (!r.header && r.value > 0 && r.a == act && r.b == -1 &&
                        !shipReachVia(g_, d_.player, act, via, act, UnitType(r.c), moveBonusMax(g_, d_.player)).ok)
                        all = false;
                if (all) answer_.data.insert(answer_.data.end(), {kWaypointTuple, act, via[0], 0});
            }
        }
    }
    std::vector<std::string> routeLines() const {
        std::vector<std::string> out;
        for (const auto& rt : routes_) {
            if (rt.second.empty()) continue;
            std::string l = "Route from " + systemLabel(rt.first) + ":";
            for (int st : rt.second) l += " " + systemLabel(st) + " >";
            l += " here";
            int rolls = riftRollsLeaving(g_, d_.player, rt.first) ? 1 : 0;
            for (int st : rt.second) rolls += riftRollsLeaving(g_, d_.player, st) ? 1 : 0;
            if (rolls) l += " (rift: " + std::to_string(rolls) + (rolls == 1 ? " roll)" : " rolls)");
            const std::vector<int> moving = selectedSources();
            if (std::find(moving.begin(), moving.end(), rt.first) == moving.end()) l += " - choose its ships";
            out.push_back(l);
        }
        return out;
    }
    std::vector<std::string> summary() override {
        std::vector<std::string> out = summaryCore();
        for (const std::string& l : routeLines()) out.push_back(l);
        for (const std::string& l : hereNotes_) out.push_back(l);
        return out;
    }
    static std::string forceWords(int inf, int mech) {
        std::string s;
        if (inf) s = std::to_string(inf) + (inf == 1 ? " infantry" : " infantry");
        if (mech) s += (s.empty() ? "" : " and ") + std::to_string(mech) + (mech == 1 ? " mech" : " mechs");
        return s.empty() ? std::string("ground forces") : s;
    }
    std::vector<std::string> summaryCore() {
        Force arriving;
        for (const Row& r : rows_)  // (fixes 54: not the ships flying out of here and back - they are here already)
            if (!r.header && r.value > 0 && !(r.a == d_.system && r.b == -1)) arriving.add(UnitType(r.c), r.value);
        Force after = g_.systems[d_.system].space[d_.player];
        for (int t = 0; t < kUnitTypes; ++t) after.n[t] = uint8_t(after.n[t] + arriving.n[t]);
        const int cap = forceCapacity(g_, d_.player, after);  // ships and floating factories
        std::vector<std::string> out = {
            "Ships arriving: " + std::to_string(arriving.nonFighterShips()) + " (fleet limit " + std::to_string(fleetLimit(g_, d_.player)) + ")",
            "Capacity used: " + std::to_string(after.count(UnitType::Fighter) + after.groundForces() + avatarCount(g_, d_.player, after)) + " / " +
                std::to_string(cap + dockFighterSlots(g_, d_.player, d_.system))};
        // (0.90.03, owner 2026-11-30) picking up ground forces on this system's planets: only the ships moving in carry them (LRR 95.1) -
        // the capacity above also counts the ships already here, which don't move
        int pickedHere = 0;
        for (const Row& r : rows_)
            if (!r.header && r.value > 0 && r.a == d_.system && r.b >= 0) pickedHere += r.value;
        if (pickedHere > 0) {
            Force movingShips;
            int carried = 0;
            for (const Row& r : rows_) {
                if (r.header || r.value <= 0) continue;
                const UnitType t = UnitType(r.c);
                if (t == UnitType::Fighter || isGroundForce(t)) carried += r.value;
                else if (r.b < 0) movingShips.add(t, r.value);
            }
            out.push_back("Ships moving in carry: " + std::to_string(carried) + " / " + std::to_string(forceCapacity(g_, d_.player, movingShips)) +
                          (movingShips.ships() == 0 ? " (move a ship in to pick them up)" : ""));
        }
        return out;
    }
    bool hasSuggestion() const override { return true; }
    void suggest() override {
        Answer s = aiAnswer(g_, d_, rng_);
        routes_.clear();  // (the suggestion takes the automatic routes - and the routes it sets: fixes 54, out of here and back)
        for (const auto& rt : moveRoutes(s.data)) {
            routes_[rt.first] = rt.second;
            for (int st : rt.second) addPickupRows(st);
        }
        syncMap();
        for (Row& r : rows_)
            if (!r.header) r.value = 0;
        for (size_t i = 0; i + 3 < s.data.size(); i += 4) {
            for (Row& r : rows_)
                if (!r.header && r.a == s.data[i] && r.b == s.data[i + 1] && r.c == s.data[i + 2])
                    r.value = std::min(r.max, s.data[i + 3]);
        }
    }
    std::string confirmLabel() const override { return "Move"; }
    std::string confirmWarning() const override {
        const std::string w = strandWarning(g_, d_.player, d_.system, answer_.data);
        return w.empty() ? fleetOverWarning(g_, d_.player, d_.system, answer_.data) : w;  // (0.58.5)
    }
    std::string clearLabel() const override { return "Clear"; }
    std::string emptyText() const override {
        std::string t = kbConfirm() ? "None of your ships can reach this system. Press A." : "None of your ships can reach this system. Press START.";
        for (const std::string& l : hereNotes_) t += " " + l;  // (0.90.03: what the units already here can do)
        return keyText(t);
    }

private:
    Rng rng_{5};
    std::vector<std::string> hereNotes_;  // (0.90.03) the player's ground forces already in the active system
};

}  // namespace

// Research (0.28.0, owner): the "can research" technology cards; A opens a card, A again researches it.
class ResearchUI : public DecisionUI {
public:
    ResearchUI(const Game& g, const Decision& d) : DecisionUI(g, d) {
        std::vector<int> ids;
        std::vector<std::string> notes;
        for (const auto& o : d.options) {
            if (o.id < 0) {
                skip_ = true;
                continue;
            }
            ids.push_back(o.id);
            notes.push_back(o.detail);
        }
        pick_ = makeResearchPick(g, d.player, ids, notes, d_.prompt);
        pick_->setSkip(skip_);
    }
    bool update(const Input& in, uint32_t) override {
        if (skip_ && !pick_->detailOpen() && in.pressed(Btn::X)) {
            answer_ = Answer();
            answer_.picks.push_back(-1);
            return true;
        }
        const int t = pick_->pick(in);
        if (t >= 0) {
            answer_ = Answer();
            answer_.picks.push_back(t);
            return true;
        }
        return false;
    }
    void draw(Canvas& c, uint32_t now) override { pick_->paint(c, now); }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (pick_->detailOpen()) return {{"\xE2\x97\x80\xE2\x96\xB6", "Previous / next"}, {"A", "Research"}, {"B", "Back"}};
        std::vector<std::pair<std::string, std::string>> h = {{"D-PAD", "Select"}, {"A", "Read card"}};
        if (look::pc()) h = {{"D-PAD", "Choose"}, {"A", "Research it"}, {"L1/R1", "Switch list"}};
        if (skip_) h.push_back({"X", "Don't research"});
        return h;
    }
    bool backAvailable() const override { return pick_->detailOpen(); }
    bool fullScreen() const override { return true; }
    bool centred() const override { return !look::pc(); }
    bool besideNothing() const override { return look::pc(); }

private:
    std::unique_ptr<ResearchPick> pick_;
    bool skip_ = false;
};

// 0.58.4 (owner: "Whenever the human player is choosing an available strategy card, a pop-up radial wheel menu
// appears. Between each spoke of the wheel holds the strategy cards. Dimmed cards are unavailable. When the player
// chooses an available card, the slice where the card resides is highlighted. The center of the wheel, which holds
// the button Confirm goes from grayed out to yellow."). The eight cards clockwise from the top (1 to 8 like a clock);
// left / right point at a card (its text in the right-hand panel), A chooses it, A again or the centre confirms.
class StrategyWheelUI : public DecisionUI {
public:
    StrategyWheelUI(const Game& g, const Decision& d) : DecisionUI(g, d) {
        for (const Option& o : d.options)
            if (o.id >= 0 && o.id < kStrategyCards && o.enabled) open_[o.id] = true;
        for (int k = 0; k < kStrategyCards; ++k)
            if (open_[k]) {
                cursor_ = k;
                break;
            }
    }
    bool bareClickConfirms() const override { return false; }
    bool stepsWithKeys() const override { return true; }
    int highlightedValue() const override { return cursor_; }
    bool backAvailable() const override { return chosen_ >= 0; }
    Rect area() const override { return Rect{6, decisionPanelTop(), 410, 420}; }

    bool update(const Input& in, uint32_t) override {
        auto turn = [&](int dir) {
            for (int i = 1; i <= kStrategyCards; ++i) {
                const int k = ((cursor_ + dir * i) % kStrategyCards + kStrategyCards) % kStrategyCards;
                if (open_[k]) {
                    cursor_ = k;
                    return;
                }
            }
        };
        if (in.pressed(Btn::Right) || in.pressed(Btn::Down)) turn(1);
        if (in.pressed(Btn::Left) || in.pressed(Btn::Up)) turn(-1);
        if (in.pressed(Btn::B) && chosen_ >= 0) chosen_ = -1;
        if (in.pressed(Btn::A) && cursor_ >= 0 && open_[cursor_]) {
            if (chosen_ == cursor_) return confirm();
            chosen_ = cursor_;
            error_.clear();
        }
        if (in.pressed(Btn::Start)) {
            if (chosen_ >= 0) return confirm();
            setError(keyText("Choose a card first (press A), then confirm."));
        }
        return false;
    }

    std::vector<std::pair<std::string, std::string>> hints() const override {
        std::vector<std::pair<std::string, std::string>> h = {{"\xE2\x97\x80\xE2\x96\xB6", "Card"}};
        if (chosen_ >= 0 && chosen_ == cursor_) h.push_back({"A", "Confirm"});
        else h.push_back({"A", "Choose"});
        if (chosen_ >= 0) {
            if (chosen_ != cursor_) h.push_back({"START", "Confirm"});
            h.push_back({"B", "Unchoose"});
        }
        return h;
    }

    void draw(Canvas& c, uint32_t now) override {
        const Rect a = area();
        c.fillRoundRect(a.x, a.y, a.w, a.h, 10, rgb(8, 11, 22), 214);
        c.frameRoundRect(a.x, a.y, a.w, a.h, 10, theme::border);
        hits::addBlock(a);  // (a click inside the window is not for the map)
        drawText(c, FONT_MDB, a.x + 12, a.y + 6, fitText(FONT_MDB, d_.prompt, a.w - 24), theme::text);
        int ty = a.y + 26;
        for (const std::string& l : wrapText(FONT_XS, d_.context, a.w - 24)) {
            if (ty > a.y + 40) break;
            drawText(c, FONT_XS, a.x + 12, ty, l, theme::dim);
            ty += 12;
        }
        const float cx = float(a.x + a.w / 2), cy = float(a.y + 214);
        const float R0 = 48.f, R1 = 158.f;
        const float span = 2.f * radial::kPi / float(kStrategyCards);
        c.fillCircle(cx, cy, R1 + 3.f, rgb(4, 6, 14), 200);
        for (int k = 0; k < kStrategyCards; ++k) {
            const float mid = -radial::kPi / 2.f + span * float(k);
            const uint32_t sc = strategyCardColor(k);
            uint32_t fill = rgb(14, 18, 32);
            int al = 240;
            if (!open_[k]) fill = rgb(10, 12, 20), al = 200;
            else if (k == chosen_) fill = mix(theme::panelHi, sc, 110);
            else if (k == cursor_) fill = mix(rgb(22, 28, 48), sc, 45);
            radial::slice(c, cx, cy, R0, R1, mid - span / 2.f, mid + span / 2.f, fill, al);
        }
        for (int k = 0; k < kStrategyCards; ++k) radial::spoke(c, cx, cy, R0, R1, -radial::kPi / 2.f + span * (float(k) - 0.5f), theme::border, 255);
        c.ring(cx, cy, R1, 2.f, theme::border);
        auto rim = [&](int k, uint32_t col, float rad) {
            const float mid = -radial::kPi / 2.f + span * float(k);
            for (float t = -span / 2.f; t < span / 2.f; t += 0.02f) c.fillCircle(cx + std::cos(mid + t) * R1, cy + std::sin(mid + t) * R1, rad, col);
        };
        if (cursor_ >= 0 && cursor_ != chosen_) rim(cursor_, theme::dim, 1.2f);
        if (chosen_ >= 0) rim(chosen_, theme::gold, 2.f);
        for (int k = 0; k < kStrategyCards; ++k) {
            const float mid = -radial::kPi / 2.f + span * float(k);
            const float ux = std::cos(mid), uy = std::sin(mid);
            const float ax = cx + ux * 104.f, ay = cy + uy * 104.f;
            const int w = 64, h = cards::strategyHeight(w);
            const bool open = open_[k];
            cards::strategy(c, k, int(ax) - w / 2, int(ay) - h / 2, w, open ? 255 : 70);
            // the card's name on its outer side; a taken card says by whom
            const int ty2 = uy < -0.2f ? int(ay) - h / 2 - 14 : uy > 0.2f ? int(ay) + h / 2 + 2 : int(ay) - h / 2 - 14;
            drawTextAligned(c, FONT_XS, int(ax) - 50, ty2, 100, Align::Center, strategyName(k),
                            open ? (k == cursor_ || k == chosen_ ? theme::text : rgb(196, 202, 218)) : theme::faint);
            const int owner = g_.cardOwner[k];
            if (!open && owner >= 0 && owner < g_.numPlayers) {
                const Player& op = g_.players[size_t(owner)];
                c.fillCircle(ax + float(w) / 2.f - 4.f, ay - float(h) / 2.f + 4.f, 10.f, rgb(10, 14, 26));
                c.ring(ax + float(w) / 2.f - 4.f, ay - float(h) / 2.f + 4.f, 10.f, 2.f, pcolours::base(op.color));
                drawFactionIcon(c, op.faction, int(ax) + w / 2 - 12, int(ay) - h / 2 - 4, 16);
            } else if (open && g_.cardTradeGoods[k] > 0) {  // trade goods waiting on it
                const float gx = ax + float(w) / 2.f - 2.f, gy = ay - float(h) / 2.f + 2.f;
                c.fillCircle(gx, gy, 10.f, rgb(232, 190, 60));
                drawTextAligned(c, FONT_XS, int(gx) - 10, int(gy) - 6, 20, Align::Center, "+" + std::to_string(g_.cardTradeGoods[k]), rgb(36, 26, 6));
            }
            if (open) {  // the mouse: point at a card; a click chooses it (and on the chosen one confirms)
                const int kk = k;
                hits::add(Rect{int(ax) - w / 2 - 4, int(ay) - h / 2 - 16, w + 8, h + 32}, [this, kk]() { cursor_ = kk; });
            }
        }
        radial::centre(c, cx, cy, 42.f, "Confirm", chosen_ >= 0 ? strategyName(chosen_) : "choose a card", chosen_ >= 0, now);
        hits::addButton(Rect{int(cx) - 40, int(cy) - 40, 80, 80}, Btn::Start);
        int y = int(cy + R1) + 10;
        if (cursor_ >= 0) {
            drawTextAligned(c, FONT_SM, a.x, y, a.w, Align::Center,
                            fitText(FONT_SM, std::to_string(cursor_ + 1) + " " + strategyName(cursor_) + (open_[cursor_] ? "" : " (taken)"), a.w - 20),
                            theme::text);
            y += 15;
        }
        if (!error_.empty()) drawTextAligned(c, FONT_XS, a.x, y, a.w, Align::Center, fitText(FONT_XS, error_, a.w - 20), theme::red);
    }

private:
    bool confirm() {
        answer_ = Answer();
        answer_.picks = {chosen_};
        return true;
    }
    bool open_[kStrategyCards] = {};
    int cursor_ = -1, chosen_ = -1;
};

// 0.43.0 (owner): joining the Thunder's Edge expedition as a rotary menu - the shrouded tile large, its six winglets
// round it; left / right (or the mouse) turns to a winglet, A takes it (then the payment asks), B = not now.
class ExpeditionUI : public DecisionUI {
public:
    ExpeditionUI(const Game& g, const Decision& d) : DecisionUI(g, d) {
        for (const auto& o : d.options) {
            if (o.id >= 0 && o.id < 6 && o.enabled) open_[o.id] = true;
            if (o.id < 0) notNow_ = true;
        }
        for (int k = 0; k < 6; ++k)
            if (open_[k]) {
                sel_ = k;
                break;
            }
    }
    bool update(const Input& in, uint32_t) override {
        auto step = [&](int dir) {
            for (int i = 1; i <= 6; ++i) {
                const int k = ((sel_ + dir * i) % 6 + 6) % 6;
                if (open_[k]) {
                    sel_ = k;
                    return;
                }
            }
        };
        if (in.pressed(Btn::Right) || in.pressed(Btn::Down)) step(1);
        if (in.pressed(Btn::Left) || in.pressed(Btn::Up)) step(-1);
        if (in.pressed(Btn::A) && sel_ >= 0 && open_[sel_]) return pickIt(sel_);
        if (in.pressed(Btn::X) && notNow_) return pickIt(-1);
        return false;
    }
    void draw(Canvas& c, uint32_t now) override {
        const Rect area{0, 24, 640, 432};
        c.fillRect(area.x, area.y, area.w, area.h, rgb(6, 8, 16), 245);
        drawText(c, FONT_LG, 14, area.y + 6, "The expedition to Thunder's Edge", rgb(230, 200, 120));
        int y = area.y + 32;
        for (const std::string& l : wrapText(FONT_XS, d_.context, 612)) {
            drawText(c, FONT_XS, 14, y, l, theme::dim);
            y += 12;
        }
        const float cx = 320.f, cy = float(area.y) + 236.f, R = 118.f;
        decor::Tile t;
        t.kind = decor::ThundersEdge;
        t.index = 7;
        decor::paint(c, t, cx, cy, R, now, true);
        uint32_t claim[6] = {};
        int fac[6] = {-1, -1, -1, -1, -1, -1};
        for (int k = 0; k < 6; ++k) {
            const int q = g_.expedition[size_t(k)];
            if (q >= 0 && q < g_.numPlayers) {
                claim[k] = pcolours::base(g_.players[size_t(q)].color);
                fac[k] = g_.players[size_t(q)].faction;
            }
        }
        float wx[6], wy[6];
        decor::drawWinglets(c, cx, cy, R, claim, now, sel_, fac, open_, wx, wy);
        for (int k = 0; k < 6; ++k)  // the mouse: hover turns to it, a click takes it
            if (open_[k]) {
                const int kk = k;
                hits::add(Rect{int(wx[k]) - 34, int(wy[k]) - 20, 68, 40}, [this, kk]() { sel_ = kk; });  // (a click also presses A)
            }
        if (sel_ >= 0) {
            static const char* cost[6] = {"Spend 5 resources", "Spend 5 influence", "Discard 2 action cards", "Discard 1 secret objective",
                                          "Exhaust 1 planet with a technology specialty", "Spend 3 trade goods"};
            drawTextAligned(c, FONT_SMB, 0, area.y + area.h - 34, 640, Align::Center, std::string(cost[sel_]) + " to join this part?", theme::text);
        }
        if (!error_.empty()) drawTextAligned(c, FONT_SM, 0, area.y + area.h - 16, 640, Align::Center, error_, theme::red);
    }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        std::vector<std::pair<std::string, std::string>> h = {{"\xE2\x97\x80\xE2\x96\xB6", "Turn"}, {"A", "Join this part"}};
        if (notNow_) h.push_back({"X", "Not now"});  // 0.43.4: B is back / undo
        return h;
    }
    bool backAvailable() const override { return false; }
    bool fullScreen() const override { return true; }
    bool stepsWithKeys() const override { return true; }

private:
    bool pickIt(int id) {
        answer_ = Answer();
        answer_.picks.push_back(id);
        return true;
    }
    bool open_[6] = {};
    bool notNow_ = false;
    int sel_ = -1;
};

// 0.80.1 (GitHub issue #1 "Add confirmation on binding actions"; owner 2026-11-20 21:47: "Draw secret objective cards, similar to
// how the exploration and relic cards were drawn, but keep it in a portrait mode when showing the text. Do that for two secret
// objective cards and have them be side-to-side. Then do the click again recommendation. Let's keep the focus of this bug only on
// secret objectives"): the secret objectives to choose from as cards side by side. The D-pad turns to a card and A keeps it; with
// the mouse the first click on a card picks it out and a second click on it keeps it (a stray click can't keep the wrong one).
int g_secretCardCut = 0;  // (0.91.67) secret objective cards whose text didn't fit (the screen tests read it)
class SecretPickUI : public DecisionUI {
public:
    SecretPickUI(const Game& g, const Decision& d) : DecisionUI(g, d) {
        for (size_t i = 0; i < d.options.size(); ++i)
            if (d.options[i].enabled) {
                sel_ = int(i);
                break;
            }
    }
    bool update(const Input& in, uint32_t now) override {
        now_ = now;
        const int n = int(d_.options.size());
        auto step = [&](int dir) {
            for (int i = 1; i <= n; ++i) {
                const int k = ((sel_ + dir * i) % n + n) % n;
                if (d_.options[size_t(k)].enabled) {
                    if (k != sel_) sel_ = k, armed_ = -1, turnedAt_ = now;
                    return;
                }
            }
        };
        if (in.pressed(Btn::Right) || in.pressed(Btn::Down)) step(1);
        if (in.pressed(Btn::Left) || in.pressed(Btn::Up)) step(-1);
        if (keep_ >= 0) {  // (the mouse: the second click on the picked card)
            const int k = keep_;
            keep_ = -1;
            return keepIt(k);
        }
        if (in.pressed(Btn::A) && sel_ >= 0) return keepIt(sel_);  // (the keyboard / a controller: A on the card turned to)
        return false;
    }
    void draw(Canvas& c, uint32_t now) override {
        now_ = now;
        const int W = c.width(), n = int(d_.options.size());
        c.fillRect(0, 24, W, 480 - 24 - 28, rgb(2, 4, 10), 218);
        hits::addBlock(Rect{0, 24, W, 480 - 24 - 28});
        drawTextAligned(c, FONT_XL, 0, 30, W, Align::Center, d_.prompt, theme::gold);
        drawTextAligned(c, FONT_SM, 0, 72, W, Align::Center, d_.context, theme::dim);
        const int cw = 232, ch = 300, gap = 34;
        const int x0 = (W - (n * cw + (n - 1) * gap)) / 2;
        for (int i = 0; i < n; ++i) {
            const Option& o = d_.options[size_t(i)];
            const bool on = i == sel_, armed = i == armed_;
            const int lift = on ? 8 : 0;
            const Rect r{x0 + i * (cw + gap), 102 - lift, cw, ch};
            card(c, o.id, r, on, armed, o.enabled);
            const int k = i;
            if (o.enabled)
                hits::addAction(r, [this, k]() {
                    if (armed_ == k) keep_ = k;  // the second click on it: keep it
                    else sel_ = k, armed_ = k, turnedAt_ = now_;
                });
        }
        if (!error_.empty()) drawTextAligned(c, FONT_SM, 0, 424, W, Align::Center, error_, theme::red);
    }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        return {{"\xE2\x97\x80\xE2\x96\xB6", "Choose"}, {"A", "Keep this one"}};
    }
    int highlightedValue() const override { return sel_ >= 0 ? d_.options[size_t(sel_)].id : -1; }
    bool bareClickConfirms() const override { return false; }
    bool backAvailable() const override { return false; }
    bool fullScreen() const override { return true; }
    bool centred() const override { return false; }  // (laid out on the whole width: the dimmed map behind reaches the edges)
    bool stepsWithKeys() const override { return true; }

private:
    bool keepIt(int i) {
        if (i < 0 || i >= int(d_.options.size()) || !d_.options[size_t(i)].enabled) return false;
        answer_ = Answer();
        answer_.picks.push_back(d_.options[size_t(i)].id);
        return true;
    }
    // One secret objective card, portrait: the coloured header with the secret objective's mark, its name, its text, when it is
    // scored and its victory points; the card turned to stands out in gold, a card clicked once asks for the second click.
    void card(Canvas& c, int obj, Rect r, bool on, bool armed, bool enabled) {
        const uint32_t base = rgb(200, 60, 80);
        const int a = enabled ? 255 : 110;
        if (on) {  // a soft gold glow round the card turned to
            const float pulse = 0.5f + 0.5f * std::sin(float(now_ % 1600) / 1600.f * 6.2831853f);
            for (int k = 3; k >= 1; --k)
                c.fillRoundRect(r.x - 2 * k - 2, r.y - 2 * k - 2, r.w + 4 * k + 4, r.h + 4 * k + 4, 16 + 2 * k, theme::gold,
                                int((18.f + 20.f * pulse) / float(k)));
        }
        c.fillRoundRect(r.x - 4, r.y - 4, r.w + 8, r.h + 8, 14, rgb(0, 0, 0), 170);
        c.fillRoundRect(r.x, r.y, r.w, r.h, 12, shade(base, on ? 0.27f : 0.2f), a);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 12, on ? theme::gold : shade(base, 1.3f), on ? 3 : 2, a);
        // the mark, faint, behind the text
        icons::draw(c, "secret", r.x + (r.w - 100) / 2, r.y + 128, 100, on ? 30 : 20);
        // the header
        c.fillRoundRect(r.x + 6, r.y + 6, r.w - 12, 28, 9, shade(base, 0.7f), a);
        icons::draw(c, "secret", r.x + 11, r.y + 8, 22, a);
        icons::draw(c, "secret", r.x + r.w - 33, r.y + 8, 22, a);
        drawTextAligned(c, FONT_SMB, r.x, r.y + 12, r.w, Align::Center, "SECRET OBJECTIVE", theme::text, a);
        if (obj < 0 || obj >= kObjectiveCount) return;
        const ObjectiveDef& od = kObjectives[obj];
        int y = r.y + 44;
        for (const std::string& l : wrapText(FONT_LG, od.name, r.w - 24)) {
            drawTextAligned(c, FONT_LG, r.x, y, r.w, Align::Center, l, on ? theme::gold : theme::text, a);
            y += 24;
        }
        y += 4;
        c.hline(r.x + 30, r.x + r.w - 30, y, shade(base, 1.2f), a);
        y += 10;
        // (0.91.67, GitHub #38: Become the Gatekeeper's text was cut off) the largest size the whole text fits in
        const FitWrap fw = fitWrap({&FONT_MD, &FONT_SM, &FONT_XS}, objectiveSummary(obj), r.w - 28, r.y + r.h - 88 - y, 2);
        if (!fw.fits) ++g_secretCardCut;
        for (const std::string& l : fw.lines) {
            if (y + fw.font->lineHeight > r.y + r.h - 86) break;
            drawTextAligned(c, *fw.font, r.x, y, r.w, Align::Center, l, rgb(236, 230, 214), a);
            y += fw.step;
        }
        // when it is scored, and its points
        const char* when = od.phase == ObjPhase::Action ? "Scored in the action phase"
                           : od.phase == ObjPhase::Agenda ? "Scored in the agenda phase"
                                                          : "Scored in the status phase";
        drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 82, r.w, Align::Center, when, shade(base, 1.6f), a);
        const float vx = float(r.x + r.w / 2), vy = float(r.y + r.h - 54);
        c.fillCircle(vx, vy, 15.f, shade(base, 0.55f), a);
        c.ring(vx, vy, 15.f, 2.f, on ? theme::gold : shade(base, 1.4f), a);
        drawTextAligned(c, FONT_LG, int(vx) - 15, int(vy) - 11, 30, Align::Center, std::to_string(int(od.points)), theme::text, a);
        drawTextAligned(c, FONT_XS, r.x, int(vy) + 17, r.w, Align::Center, od.points == 1 ? "victory point" : "victory points", theme::dim, a);
        // the card turned to: how to keep it
        if (on) {
            const Rect b{r.x + 18, r.y + r.h + 12, r.w - 36, 26};
            const float pulse = 0.5f + 0.5f * std::sin(float(now_ - turnedAt_) / 260.f);
            c.fillRoundRect(b.x, b.y, b.w, b.h, 9, armed ? mix(theme::panelHi, theme::gold, 60) : theme::panelHi, 240);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 9, theme::gold, armed ? 2 : 1, armed ? 140 + int(115.f * pulse) : 200);
            drawTextAligned(c, FONT_SMB, b.x, b.y + 6, b.w, Align::Center, armed ? "Click again to keep it" : keyText("A: keep this one"),
                            armed ? theme::gold : theme::text);
            const int k = sel_;
            hits::addAction(b, [this, k]() { keep_ = k; });  // (the button keeps it at once)
        }
    }
    int sel_ = -1, armed_ = -1, keep_ = -1;
    uint32_t now_ = 0, turnedAt_ = 0;
};

// (0.82.0 Monuments+, owner 2026-11-21: "whenever a player is placing a monument, can it show the monument card to the human
// player with a confirm so they can read it?") Your monument: its card first (A: choose where, B: not now), then the pick on the map.
class MonumentPlaceUI : public DecisionUI {
public:
    MonumentPlaceUI(const Game& g, const Decision& d, MapView& map) : DecisionUI(g, d), map_(map) {
        mon_ = playerMonument(g, d.player);
        for (const Option& o : d.options) notNow_ = notNow_ || o.id == -1;
    }
    bool update(const Input& in, uint32_t now) override {
        now_ = now;
        if (inner_) {
            if (in.pressed(Btn::B) && !inner_->backAvailable()) {  // back to the card
                inner_.reset();
                return false;
            }
            if (inner_->update(in, now)) {
                answer_ = inner_->answer();
                return true;
            }
            return false;
        }
        if (in.pressed(Btn::A) || go_) {
            go_ = false;
            open();
            return false;
        }
        if ((in.pressed(Btn::B) || skip_) && notNow_) {
            skip_ = false;
            answer_ = Answer();
            answer_.picks.push_back(-1);
            return true;
        }
        return false;
    }
    void draw(Canvas& c, uint32_t now) override {
        now_ = now;
        if (inner_) {
            inner_->draw(c, now);
            return;
        }
        const int W = c.width();
        c.fillRect(0, 24, W, 480 - 24 - 28, rgb(2, 4, 10), 246);  // (the map and panel stay out of sight: only the card)
        hits::addBlock(Rect{0, 24, W, 480 - 24 - 28});
        CentredView v(c);
        drawTextAligned(c, FONT_MDB, 0, 30, 640, Align::Center, d_.prompt, theme::text);
        monumentcard::draw(c, mon_, Rect{33, 52, 574, 372}, now);
        const int bw = 170, gap = 12, total = notNow_ ? bw * 2 + gap : bw, bx = (640 - total) / 2, by = 430;
        auto button = [&](int x, const char* key, const char* label, bool primary, std::function<void()> act) {
            c.fillRoundRect(x, by, bw, 24, 8, primary ? rgb(30, 70, 80) : rgb(26, 30, 44));
            c.frameRoundRect(x, by, bw, 24, 8, primary ? theme::cyan : theme::border, 1);
            const int kx = x + 10;
            drawButtonBadge(c, kx, by + 4, key);
            drawText(c, FONT_SMB, kx + 28, by + 4, label, theme::text);
            hits::addAction(Rect{x, by, bw, 24}, std::move(act));
        };
        button(bx, "A", "Choose where", true, [this]() { go_ = true; });
        if (notNow_) button(bx + bw + gap, "B", "Not now", false, [this]() { skip_ = true; });
        if (!error_.empty()) drawTextAligned(c, FONT_SM, 0, 412, 640, Align::Center, error_, theme::red);
    }
    bool mapMode() const override { return inner_ && inner_->mapMode(); }
    bool bareClickConfirms() const override { return inner_ && inner_->bareClickConfirms(); }
    int highlightedValue() const override { return inner_ ? inner_->highlightedValue() : -1; }
    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (inner_) {
            auto h = inner_->hints();
            if (!inner_->backAvailable()) h.push_back({"B", "The card"});
            return h;
        }
        std::vector<std::pair<std::string, std::string>> h{{"A", "Choose where"}};
        if (notNow_) h.push_back({"B", "Not now"});
        return h;
    }
    bool backAvailable() const override { return inner_ != nullptr || notNow_; }
    bool fullScreen() const override { return !inner_; }

private:
    void open() {
        Decision d = d_;
        if (planetsOnMap(g_, d)) inner_.reset(new PlanetMapPickUI(g_, d, map_));
        else inner_.reset(new ListUI(g_, d));
    }
    MapView& map_;
    std::unique_ptr<DecisionUI> inner_;
    int mon_ = -1;
    bool notNow_ = false, go_ = false, skip_ = false;
    uint32_t now_ = 0;
};

void DecisionUI::tfWords() {
    if (!tfOn(g_)) return;
    tfRename(d_.prompt);
    tfRename(d_.context);
    for (Option& o : d_.options) {
        tfRename(o.label);
        tfRename(o.detail);
    }
}

std::unique_ptr<DecisionUI> makeDecisionUI(const Game& g, const Decision& d, MapView& map) {
    if (d.tag == Tag::StrategyPick && d.kind == DecisionKind::Pick && !d.options.empty())  // 0.58.4: the wheel
        return std::unique_ptr<DecisionUI>(new StrategyWheelUI(g, d));
    if (d.tag == Tag::Research && d.kind == DecisionKind::Pick && !d.onMap && !d.options.empty())
        return std::unique_ptr<DecisionUI>(new ResearchUI(g, d));
    if (d.tag == Tag::Faction && d.ability == int(Ab::Expedition) && d.kind == DecisionKind::Pick)  // 0.43.0: the winglet menu
        return std::unique_ptr<DecisionUI>(new ExpeditionUI(g, d));
    if (d.tag == Tag::GalaxyPlace) return makeGalaxyDraftUI(g, d, map);
    if (d.tag == Tag::SetupSecret && d.kind == DecisionKind::Pick && !d.options.empty() && d.options.size() <= 3)  // 0.80.1: the cards
        return std::unique_ptr<DecisionUI>(new SecretPickUI(g, d));
    if (d.tag == Tag::DealResponse) return makeDealResponseUI(g, d, map);
    if (d.tag == Tag::MonumentPlace && d.kind == DecisionKind::Pick && playerMonument(g, d.player) >= 0)  // (0.82.0) the card first
        return std::unique_ptr<DecisionUI>(new MonumentPlaceUI(g, d, map));
    if (d.tag == Tag::Negotiate) return makeNegotiateUI(g, d);
    switch (d.kind) {
        case DecisionKind::Deal: return makeDealUI(g, d, map);
        case DecisionKind::Pick:
            if (d.onMap) return std::unique_ptr<DecisionUI>(new MapPickUI(g, d, map));
            if (d.onSpots) return std::unique_ptr<DecisionUI>(new SpotPickUI(g, d, map));                  // (0.61.2)
            if (planetsOnMap(g, d)) return std::unique_ptr<DecisionUI>(new PlanetMapPickUI(g, d, map));  // (0.61.2)
            return std::unique_ptr<DecisionUI>(new ListUI(g, d));
        case DecisionKind::Pay:
            if (d.tag == Tag::VotePlanets && look::pc()) return std::unique_ptr<DecisionUI>(new VotePlanetsUI(g, d));
            return std::unique_ptr<DecisionUI>(new PayUI(g, d));
        case DecisionKind::Tokens: return std::unique_ptr<DecisionUI>(new TokensUI(g, d));
        case DecisionKind::Hits: return std::unique_ptr<DecisionUI>(new HitsUI(g, d));
        case DecisionKind::Land: return std::unique_ptr<DecisionUI>(new LandUI(g, d));
        case DecisionKind::Produce: return std::unique_ptr<DecisionUI>(new ProduceWheelUI(g, d));  // 0.58.4: the wheel
        case DecisionKind::Move: return std::unique_ptr<DecisionUI>(new MoveUI(g, d, map));
    }
    return std::unique_ptr<DecisionUI>(new ListUI(g, d));
}
