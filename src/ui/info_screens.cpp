#include "ui/info_screens.h"
#include "ui/hits.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "engine/tf.h"
#include "ui/tf_cards.h"
#include "engine/breakthroughs.h"
#include "engine/deal.h"
#include "engine/query.h"
#include "gfx/look.h"
#include "gfx/font.h"
#include "ui/cards.h"
#include "ui/art_card.h"
#include "ui/breakthrough_card.h"
#include "ui/faction_pieces.h"
#include "ui/superweapon_ui.h"
#include "core/log.h"
#include "ui/holo.h"
#include "ui/icons.h"
#include "ui/phase_ui.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "ui/pcolors.h"
#include "ui/monument_card.h"

using namespace ti;

uint32_t strategyCardColor(int card) {
    if (twilightStrategy() && card >= 0 && card < 8) return cards::strategyTfColour(card);  // (0.89.0) Twilight's Fall's colours
    static const uint32_t k[8] = {rgb(206, 58, 52),  rgb(232, 132, 44), rgb(226, 196, 58), rgb(64, 170, 84),
                                  rgb(38, 168, 158), rgb(70, 146, 226), rgb(64, 88, 214),  rgb(146, 76, 196)};
    return card >= 0 && card < 8 ? k[card] : theme::gold;
}

uint32_t techColor(int tech) {
    if (tech < 0 || tech >= kTechCount) return theme::dim;
    const TechDef& d = kTechs[tech];
    if (d.unitUpgrade) return rgb(176, 182, 198);
    switch (d.color) {
        case TechColor::Blue: return rgb(80, 146, 240);
        case TechColor::Green: return rgb(84, 196, 100);
        case TechColor::Red: return rgb(228, 80, 70);
        case TechColor::Yellow: return rgb(238, 206, 70);
        default: return rgb(196, 150, 236);
    }
}

namespace {

uint32_t pcol(const Game& g, int p) {
    return p == kNeutral ? theme::neutral : p >= 0 && p < g.numPlayers ? pcolours::base(g.players[p].color) : theme::text;
}

std::string capitalize(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = char(s[0] - 32);
    return s;
}

const uint32_t kColorDot[4] = {rgb(80, 146, 240), rgb(84, 196, 100), rgb(228, 80, 70), rgb(238, 206, 70)};
const char* kColorWord[4] = {"blue", "green", "red", "yellow"};

uint32_t traitColor(Trait t) {
    switch (t) {
        case Trait::Cultural: return theme::cultural;
        case Trait::Hazardous: return theme::hazardous;
        case Trait::Industrial: return theme::industrial;
        default: return rgb(170, 160, 140);
    }
}

// Draws wrapped text, returns the y after it. Stops at maxY.
int drawWrapped(Canvas& c, const FontData& f, int x, int y, int w, const std::string& s, uint32_t col, int maxY = 10000) {
    for (const std::string& l : wrapText(f, s, w)) {
        if (y + f.lineHeight > maxY) break;
        drawText(c, f, x, y, l, col);
        y += f.lineHeight + 1;
    }
    return y;
}

// onClick (0.30.0, owner): clicking a tab's title opens it
// minLeft (0.61.2, owner: "the 'Your Cards' title clipping the 'action cards' tab"): the tabs never reach left of it - with
// many tabs (the fifth, Faction) they take the small font, then shorter names
// (the PC interface) the tabs from the left, as the window's buttons; returns where they end
int drawTabsPc(Canvas& c, const std::vector<std::string>& tabs, int sel, int x, int y, int room, const std::function<void(int)>& onClick) {
    float gap = 1.2f;
    auto total = [&](int pad) {
        int w = 0;
        for (const std::string& t : tabs) w += capsWidth(FONT_CAP, t, gap) + pad + 5;
        return w;
    };
    int pad = 22;
    if (total(pad) > room) pad = 12, gap = 0.6f;
    if (total(pad) > room) pad = 8, gap = 0.f;
    for (int i = 0; i < int(tabs.size()); ++i) {
        const int w = capsWidth(FONT_CAP, tabs[size_t(i)], gap) + pad;
        const Rect r{x, y, w, 21};
        holo::button(c, r, "", "", i == sel ? holo::Btn_::On : holo::Btn_::Plain);
        drawCaps(c, FONT_CAP, x + pad / 2, y + (21 - FONT_CAP.lineHeight) / 2, tabs[size_t(i)], i == sel ? theme::text : theme::dim, gap);
        if (onClick && i != sel) hits::addAction(r, [onClick, i]() { onClick(i); });
        x += w + 5;
    }
    return x;
}

void drawTabs(Canvas& c, const std::vector<std::string>& tabs, int sel, int right, int y,
              const std::function<void(int)>& onClick = nullptr, int minLeft = 0) {
    if (tabs.size() < 2) return;
    auto label = [&](int i, bool shortNames) {
        if (!shortNames) return tabs[size_t(i)];
        const std::string& t = tabs[size_t(i)];
        if (t == "Promissory notes") return std::string("Notes");
        if (t == "Action cards") return std::string("Actions");
        return t;
    };
    const FontData* font = &FONT_SMB;
    int pad = 18;
    bool shortNames = false;
    auto total = [&]() {
        int w = 0;
        for (int i = 0; i < int(tabs.size()); ++i) w += textWidth(*font, label(i, shortNames)) + pad + 6;
        return w - 6;
    };
    if (minLeft > 0 && right - total() < minLeft) {
        font = &FONT_XS;
        pad = 12;
        if (right - total() < minLeft) shortNames = true;
    }
    int x = right;
    for (int i = int(tabs.size()) - 1; i >= 0; --i) {
        const std::string t = label(i, shortNames);
        int w = textWidth(*font, t) + pad;
        x -= w;
        bool on = i == sel;
        if (onClick) hits::addAction(Rect{x, y, w, 22}, [onClick, i]() { onClick(i); });
        c.fillRoundRect(x, y, w, 22, 6, on ? theme::gold : theme::panelHi);
        drawTextAligned(c, *font, x, y + (font == &FONT_XS ? 5 : 3), w, Align::Center, t, on ? theme::black : theme::dim);
        x -= 6;
    }
}

std::string prereqText(const TechDef& d) {
    std::string s;
    for (int k = 0; k < 4; ++k) {
        if (!d.req[k]) continue;
        if (!s.empty()) s += ", ";
        s += std::to_string(d.req[k]) + " " + kColorWord[k];
    }
    return s.empty() ? "No prerequisites" : "Requires " + s + " technolog" + (d.req[0] + d.req[1] + d.req[2] + d.req[3] > 1 ? "ies" : "y");
}

std::string costText(const UnitDef& u) {
    if (u.cost2 <= 0) return "-";
    if (u.cost2 == 1) return "1 for 2";
    return std::to_string(u.cost2 / 2);
}

std::string rollText(int value, int dice) {
    if (value <= 0) return "-";
    return std::to_string(value) + (dice > 1 ? " x" + std::to_string(dice) : "");
}

// ======================================================================== grid base
class GridScreen : public InfoScreen {
public:
    GridScreen(const Game& g, int human) : g_(g), human_(human) {}

    bool wide() const override { return look::pc(); }
    bool update(const Input& in) override {
        if (look::pc()) return updatePc(in);
        if (detail_) {
            if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Menu)) detail_ = false;
            if (in.pressed(Btn::Left) && sel_ > 0) --sel_;
            if (in.pressed(Btn::Right) && sel_ + 1 < count_) ++sel_;
            return true;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) return false;
        if (tabs_.size() > 1 && (in.pressed(Btn::L1) || in.pressed(Btn::R1))) {
            int n = int(tabs_.size());
            tab_ = (tab_ + (in.pressed(Btn::R1) ? 1 : n - 1)) % n;
            sel_ = scroll_ = 0;
            rebuild();
        }
        if (count_ > 0) {
            // (0.81.1, owner) the mouse wheel moves the grid; the highlight follows only when it would leave the screen
            const bool byWheel = in.mouse().wheel != 0.f && (in.pressed(Btn::Up) || in.pressed(Btn::Down));
            if (in.pressed(Btn::Right)) sel_ = std::min(count_ - 1, sel_ + 1);
            if (in.pressed(Btn::Left)) sel_ = std::max(0, sel_ - 1);
            if (byWheel) scrollRows(in.pressed(Btn::Up) ? -1 : 1);
            else if (in.pressed(Btn::Down) && sel_ + cols_ < count_) sel_ += cols_;
            else if (in.pressed(Btn::Down) && sel_ / cols_ < (count_ - 1) / cols_) sel_ = count_ - 1;
            if (!byWheel && in.pressed(Btn::Up) && sel_ - cols_ >= 0) sel_ -= cols_;
            if (in.pressed(Btn::A)) detail_ = true;
        }
        return true;
    }
    // (0.81.1) the grid moves by d rows (the wheel, the scroll bar); the highlighted card stays on screen
    void scrollRows(int d) {
        const int totalRows = (count_ + cols_ - 1) / cols_;
        scroll_ = std::max(0, std::min(std::max(0, totalRows - rowsVisible_), scroll_ + d));
        const int row = sel_ / cols_, col = sel_ % cols_;
        if (row < scroll_) sel_ = scroll_ * cols_ + col;
        else if (row >= scroll_ + rowsVisible_) sel_ = std::min(count_ - 1, (scroll_ + rowsVisible_ - 1) * cols_ + col);
    }

    // ---- the PC interface (the approved boards: Research, Your cards, Laws, the card viewer): the cards on the left, the one under
    // the cursor large on the right with its words; A opens it over the whole window
    bool updatePc(const Input& in) {
        if (detail_) {
            if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Menu)) detail_ = false;
            if (in.pressed(Btn::Left) && sel_ > 0) --sel_;
            if (in.pressed(Btn::Right) && sel_ + 1 < count_) ++sel_;
            return true;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) return false;
        if (tabs_.size() > 1 && (in.pressed(Btn::L1) || in.pressed(Btn::R1))) {
            const int n = int(tabs_.size());
            setTab((tab_ + (in.pressed(Btn::R1) ? 1 : n - 1)) % n);
        }
        if (count_ > 0) {
            const float wheel = in.mouse().wheel;
            if (wheel != 0.f && (in.pressed(Btn::Up) || in.pressed(Btn::Down))) {  // the wheel moves the cards, not the cursor
                scrollY_ += in.pressed(Btn::Up) ? -48 : 48;
                follow_ = false;
            } else {
                int dx = 0, dy = 0;
                if (in.pressed(Btn::Right)) dx = 1;
                if (in.pressed(Btn::Left)) dx = -1;
                if (in.pressed(Btn::Down)) dy = 1;
                if (in.pressed(Btn::Up)) dy = -1;
                if (dx || dy) go(dx, dy);
            }
            if (in.pressed(Btn::A)) detail_ = true;
        }
        return true;
    }
    void setTab(int t) {
        tab_ = t;
        sel_ = scroll_ = scrollY_ = 0;
        rebuild();
    }
    // the nearest card in a direction, by where they lie
    void go(int dx, int dy) {
        follow_ = true;
        if (int(at_.size()) != count_ || sel_ >= count_) return;
        int best = holo::nearest(at_, sel_, dx, dy);
        if (best < 0 && dx) best = sel_ + dx >= 0 && sel_ + dx < count_ ? sel_ + dx : -1;  // (the end of a row: the next one)
        if (best >= 0) sel_ = best;
    }
    // Where each card goes (at_, in the list's own units) and the headings between them; returns the whole height.
    struct Head {
        int x, y, w;
        std::string text, note;
        uint32_t col = 0;     // its line and words (0: the trim's)
        std::string icon;     // before the words
    };
    virtual int layoutPc(int w) {
        const int n = std::max(1, std::min(6, (w + 8) / (cellMin_ + 8))), cw = (w - (n - 1) * 8) / n;
        for (int i = 0; i < count_; ++i) at_.push_back(Rect{i % n * (cw + 8), i / n * (cardH_ + 8), cw, cardH_});
        return (count_ + n - 1) / n * (cardH_ + 8) - 8;
    }
    virtual void drawCell(Canvas& c, int i, Rect r, bool sel, uint32_t now) { drawCard(c, i, r, sel, now); }
    // the chosen card, large, in the right column (r ends above the buttons)
    virtual void drawSide(Canvas& c, int i, Rect r) { drawDetail(c, i, r); }
    virtual int sideButtons(Canvas&, Rect) { return 0; }  // buttons at the column's foot; returns their height
    virtual bool clickReads() const { return true; }      // a click on the chosen card opens it large
    virtual int sideW(int w) const { return w >= 780 ? 290 : w >= 700 ? 262 : 224; }

    void drawPc(Canvas& c, uint32_t now) {
        now_ = now;
        const int W = c.width();
        Rect win;
        std::string t = title_;
        const bool pic = titleFaction_ >= 0 || titleIcon();
        const Rect in = holo::page(c, (pic ? "    " : "") + t, header(), 860, &win);
        if (holo::embedded()) {
        } else if (titleFaction_ >= 0) drawFactionIcon(c, titleFaction_, win.x + 7, win.y + 3, 16);
        else if (titleIcon()) icons::draw(c, titleIcon(), win.x + 8, win.y + 3, 16, 255, holo::tintText());
        const int sw = sideW(in.w);
        const Rect side{in.x + in.w - sw - 10, in.y + 8, sw, in.h - 16};
        int y = in.y + 9;
        const int lx = in.x + 12, lw = side.x - 14 - lx;
        if (tabs_.size() > 1) {
            drawTabsPc(c, tabs_, tab_, lx, y, lw, detail_ ? std::function<void(int)>() : [this](int i) { setTab(i); });
            y += 29;
        }
        const Rect list{lx, y, lw - 10, in.y + in.h - 8 - y};
        at_.clear();
        heads_.clear();
        const int total = layoutPc(list.w);
        listH_ = list.h;
        if (sel_ >= count_) sel_ = std::max(0, count_ - 1);
        if (follow_ && sel_ < int(at_.size())) {
            const Rect& a = at_[size_t(sel_)];
            if (a.y - 22 < scrollY_) scrollY_ = a.y - 22;
            if (a.y + a.h + 16 > scrollY_ + list.h) scrollY_ = a.y + a.h + 16 - list.h;
        }
        scrollY_ = std::max(0, std::min(scrollY_, std::max(0, total - list.h)));
        const Rect old = c.clip();
        c.setClip(Rect{list.x - 4, list.y - 3, list.w + 8, list.h + 6});
        for (const Head& h : heads_) {
            const int hy = list.y + h.y - scrollY_;
            if (hy + 18 < list.y || hy > list.y + list.h) continue;
            int x = list.x + h.x;
            if (!h.icon.empty() && icons::draw(c, h.icon, x, hy + 1, 13)) x += 17;
            const std::string words = h.w < 130 && capsWidth(FONT_CAP, h.text, 1.4f) > h.w - (x - list.x - h.x) ? fitText(FONT_XS, h.text, h.w - 18) : h.text;
            x += drawCaps(c, FONT_CAP, x, hy, words, h.col ? h.col : holo::trim(), 1.4f) + 10;
            if (!h.note.empty()) drawText(c, FONT_XS, x, hy + 1, fitText(FONT_XS, h.note, list.x + h.x + h.w - x), theme::dim);
            if (h.col) c.fillRect(list.x + h.x, hy + 15, h.w, 1, h.col, 200);
        }
        for (int i = 0; i < count_ && i < int(at_.size()); ++i) {
            Rect r = at_[size_t(i)];
            r.x += list.x;
            r.y += list.y - scrollY_;
            if (r.y + r.h < list.y - 2 || r.y > list.y + list.h) continue;
            drawCell(c, i, r, i == sel_ && !detail_, now);
            if (!detail_) {
                const int y0 = std::max(r.y, list.y), y1 = std::min(r.y + r.h, list.y + list.h);
                if (y1 > y0)
                    hits::addAction(Rect{r.x, y0, r.w, y1 - y0}, [this, i]() {
                        if (sel_ == i && clickReads()) detail_ = true;
                        sel_ = i;
                        follow_ = true;
                    }, hits::Light::None);
            }
        }
        c.setClip(old);
        if (count_ == 0) {
            int ey = list.y + 40;
            for (const std::string& l : wrapText(FONT_SM, emptyText(), list.w - 20)) drawTextAligned(c, FONT_SM, list.x, ey, list.w, Align::Center, l, theme::dim), ey += 16;
        }
        if (total > list.h)
            drawScrollBar(c, Rect{list.x + list.w + 5, list.y, 4, list.h}, scrollY_, list.h, total, [this](int dir) {
                scrollY_ += dir * std::max(40, listH_ - 40);
                follow_ = false;
            });
        c.vline(side.x - 7, side.y, side.y + side.h, theme::border, 160);
        const int bh = sideButtons(c, side);
        if (count_ > 0 && sel_ < count_) {
            c.setClip(Rect{side.x - 3, side.y - 3, side.w + 6, side.h - bh + 4});
            drawSide(c, sel_, Rect{side.x, side.y, side.w, side.h - bh});
            c.setClip(old);
        }
        if (detail_ && sel_ < count_) {
            c.fillRect(0, 24, W, c.height() - 24, rgb(0, 0, 0), 150);
            hits::addBackdrop(Rect{0, 0, W, 452}, [this] { detail_ = false; });
            drawDetail(c, sel_, Rect{(W - 540) / 2, 36, 540, 404});
            if (!noHints_) drawHintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", "Previous / next"}, {"B", "Close"}});
        } else if (!noHints_) {
            std::vector<std::pair<std::string, std::string>> hints = {{"D-PAD", "Choose"}, {"A", "Read it large"}};
            if (tabs_.size() > 1) hints.push_back({"L1/R1", "Switch list"});
            hints.push_back({"B", "Back"});
            drawHintBar(c, hints);
        }
    }

    void draw(Canvas& c, uint32_t now) override {
        if (look::pc()) {
            drawPc(c, now);
            return;
        }
        now_ = now;
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 150);
        Rect r{10, 10, 620, 436};
        drawPanel(c, r, theme::panel, theme::gold, 12);
        int tx = r.x + 14;
        if (titleFaction_ >= 0 && icons::available()) {
            drawFactionIcon(c, titleFaction_, tx, r.y + 7, 28);
            tx += 34;
        } else if (const char* ic = titleIcon()) {
            if (icons::draw(c, ic, tx, r.y + 9, 24, 255, theme::gold)) tx += 30;
        }
        drawText(c, FONT_LG, tx, r.y + 10, title_, theme::gold);
        drawTabs(
            c, tabs_, tab_, r.x + r.w - 12, r.y + 12,
            [this](int i) {
                if (detail_ || i == tab_) return;
                tab_ = i;
                sel_ = scroll_ = 0;
                rebuild();
            },
            tx + textWidth(FONT_LG, title_) + 12);  // (0.61.2: never over the title)
        std::string h = header();
        if (!h.empty()) drawText(c, FONT_SM, r.x + 14, r.y + 40, fitText(FONT_SM, h, r.w - 28), theme::dim);
        const int gap = 8;
        Rect area{r.x + 8, r.y + 60, r.w - 16, r.h - 66};
        int rowsVisible = std::max(1, (area.h + gap) / (cardH_ + gap));
        rowsVisible_ = rowsVisible;
        int selRow = sel_ / cols_;
        if (selRow < scroll_) scroll_ = selRow;
        if (selRow >= scroll_ + rowsVisible) scroll_ = selRow - rowsVisible + 1;
        if (count_ == 0) drawTextAligned(c, FONT_MD, area.x, area.y + 60, area.w, Align::Center, emptyText(), theme::dim);
        int cw = (area.w - gap * (cols_ - 1)) / cols_;
        for (int i = scroll_ * cols_; i < count_ && i < (scroll_ + rowsVisible) * cols_; ++i) {
            int row = i / cols_ - scroll_, col = i % cols_;
            Rect cr{area.x + col * (cw + gap), area.y + row * (cardH_ + gap), cw, cardH_};
            if (!detail_) hits::add(cr, [this, i]() { sel_ = i; });  // the mouse (0.27.0): point at a card, click to read it
            drawCard(c, i, cr, i == sel_ && !detail_, now);
        }
        int totalRows = (count_ + cols_ - 1) / cols_;
        if (scroll_ > 0) drawTextAligned(c, FONT_SM, r.x, r.y + 44, r.w - 16, Align::Right, "\xE2\x96\xB2 more", theme::dim);
        if (scroll_ + rowsVisible < totalRows)
            drawTextAligned(c, FONT_SM, r.x, r.y + r.h - 18, r.w - 16, Align::Right, "\xE2\x96\xBC more", theme::dim);
        if (!detail_)  // (0.81.1, owner) a slim scroll bar at the right edge
            drawScrollBar(c, Rect{r.x + r.w - 7, area.y, 4, std::min(area.h, rowsVisible * (cardH_ + gap) - gap)}, scroll_, rowsVisible, totalRows,
                          [this](int dir) { scrollRows(dir * rowsVisible_); });
        if (detail_ && sel_ < count_) {
            c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 120);
            Rect d{50, 30, 540, 404};
            drawDetail(c, sel_, d);
            if (!noHints_) drawHintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", "Previous / next"}, {"B", "Close"}});
        } else if (noHints_) {
        } else {
            std::vector<std::pair<std::string, std::string>> hints = {{"D-PAD", "Select"}, {"A", "Read card"}};
            if (tabs_.size() > 1) hints.push_back({"L1/R1", "Switch list"});
            hints.push_back({"B", "Back"});
            drawHintBar(c, hints);
        }
    }

protected:
    virtual void rebuild() = 0;
    virtual void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) = 0;
    virtual void drawDetail(Canvas& c, int i, Rect r) = 0;
    virtual std::string header() const { return ""; }
    virtual std::string emptyText() const { return "Nothing here yet."; }
    virtual const char* titleIcon() const { return nullptr; }
    // An icon in a card's top-right corner; returns the width it takes from the title.
    static int cornerIcon(Canvas& c, Rect r, const char* name, uint32_t tint, int size = 20) {
        return icons::draw(c, name, r.x + r.w - size - 7, r.y + 5, size, 255, tint) ? size + 4 : 0;
    }

    void cardFrame(Canvas& c, Rect r, bool sel, uint32_t stripe, uint32_t now) const {
        if (look::pc()) {
            holo::glass(c, r, sel ? 2 : 0, sel ? mix(holo::tint(), rgb(255, 255, 255), 90) : 0, 240, false);
            c.fillRect(r.x, r.y, 4, r.h, stripe);
            return;
        }
        c.fillRoundRect(r.x, r.y, r.w, r.h, 8, sel ? rgb(30, 40, 68) : rgb(20, 27, 46));
        c.fillRoundRect(r.x, r.y, 7, r.h, 4, stripe);
        if (sel) {
            float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 8, mix(theme::goldDim, theme::gold, int(pulse * 255)), 2);
        } else {
            c.frameRoundRect(r.x, r.y, r.w, r.h, 8, theme::border, 1);
        }
    }
    void detailFrame(Canvas& c, Rect r, uint32_t stripe) const {
        if (look::pc()) {
            holo::glass(c, r, 0, stripe, detail_ ? 252 : 200, false);
            c.fillRect(r.x, r.y, r.w, 3, stripe);
            return;
        }
        drawPanel(c, r, rgb(16, 22, 40), stripe, 12);
        c.fillRoundRect(r.x + 2, r.y + 2, r.w - 4, 8, 6, stripe);
    }

    const Game& g_;
    int human_;
    std::string title_;
    std::vector<std::string> tabs_;
    int tab_ = 0, count_ = 0, sel_ = 0, scroll_ = 0;
    int rowsVisible_ = 4;  // (0.81.1) from the last draw
    int cols_ = 3, cardH_ = 84;
    std::vector<Rect> at_;     // (the PC interface) where the cards lie in the list
    std::vector<Head> heads_;  // ... the headings between them
    int scrollY_ = 0, listH_ = 300, cellMin_ = 156;
    bool follow_ = true;  // the list keeps the chosen card in sight (not while the wheel moves it)
    int titleFaction_ = -1;
    bool detail_ = false;
    bool noHints_ = false;  // the research picker: the game screen draws the hints
    uint32_t now_ = 0;      // (the clock of the frame being drawn)
};

// ======================================================================== technology
class TechScreen : public GridScreen {
public:
    TechScreen(const Game& g, int human) : GridScreen(g, human) {
        title_ = "Technology";
        tabs_ = {"Yours", "Can research", "All"};
        if (breakthroughsOn(g)) {  // 0.44.3 (owner): breakthroughs shown like technologies
            title_ = "Tech & Breakthroughs";
            tabs_.push_back("Breakthroughs");
        }
        cols_ = 3;
        cardH_ = 78;
        rebuild();
    }

protected:
    static constexpr int kBtItem = 20000;  // items_: a player's breakthrough card (kBtItem + player)
    static int order(int t) {
        const TechDef& d = kTechs[t];
        int col = d.unitUpgrade ? 4 : d.color == TechColor::None ? 5 : int(d.color);
        return col * 100 + d.req[0] + d.req[1] + d.req[2] + d.req[3];
    }
    // Valefar Assimilator (0.29.0, owner): the X / Y token on a technology the Nekro copied -
    // shown on the Nekro's card and on the owner's card. 'X' / 'Y', or 0.
    char valefar(int t) const {
        for (int q = 0; q < g_.numPlayers; ++q) {
            const Player& n = g_.players[size_t(q)];
            if (n.assimX != t && n.assimY != t) continue;
            if (q == human_ || (human_ >= 0 && g_.players[size_t(human_)].hasTech(t))) return n.assimX == t ? 'X' : 'Y';
        }
        return 0;
    }
    static void valefarMark(Canvas& c, int x, int y, char letter, int size) {
        c.fillCircle(float(x), float(y), float(size) * 0.5f + 1.5f, rgb(20, 4, 6));
        c.fillCircle(float(x), float(y), float(size) * 0.5f, rgb(196, 30, 40));
        c.ring(float(x), float(y), float(size) * 0.5f, 1.5f, rgb(255, 170, 160), 230);
        drawTextAligned(c, size >= 26 ? FONT_LG : FONT_SMB, x - size, y - (size >= 26 ? 10 : 7), 2 * size, Align::Center,
                        std::string(1, letter), theme::text);
    }
    void rebuild() override {
        items_.clear();
        if (human_ < 0) return;
        const Player& p = g_.players[human_];
        for (int t = 0; t < kTechCount; ++t) {
            bool owned = p.hasTech(t) || p.assimX == t || p.assimY == t;  // (the Nekro's copied technologies too)
            bool ok = false;
            if (tab_ == 0) ok = owned;
            else if (tab_ == 1) ok = canResearchNow(g_, human_, t);
            else ok = owned || techAvailableToResearch(g_, human_, t);
            if (ok && tab_ != 3) items_.push_back(t);
        }
        std::stable_sort(items_.begin(), items_.end(), [](int a, int b) { return order(a) < order(b); });
        // 0.44.3: your breakthrough first (Yours / All), every player's on their own tab
        if ((tab_ == 0 || tab_ == 2) && btcard::has(g_, human_)) items_.insert(items_.begin(), kBtItem + human_);
        if (tab_ == 3) {
            items_.clear();
            for (int k = 0; k < g_.numPlayers; ++k) {
                const int q = (human_ + k) % g_.numPlayers;
                if (btcard::has(g_, q)) items_.push_back(kBtItem + q);
            }
        }
        count_ = int(items_.size());
    }
    std::string header() const override {
        if (tab_ == 3) return "Every player's breakthrough \xC2\xB7 gained ones give their synergy and ability";
        if (human_ < 0) return "";
        const Player& p = g_.players[human_];
        std::string s = "You own " + std::to_string(p.techs.size()) + ":";
        for (int k = 0; k < 4; ++k) s += " " + std::to_string(techCount(g_, human_, TechColor(k))) + " " + kColorWord[k];
        if (btcard::has(g_, human_))
            s += btcard::stateOf(g_, human_) == btcard::NotGained ? " \xC2\xB7 breakthrough not gained yet" : " \xC2\xB7 breakthrough gained";
        if (tab_ == 1) s = "Prerequisites met now (counting planets that can skip one)";
        return s;
    }
    std::string emptyText() const override { return tab_ == 1 ? "Nothing can be researched right now." : "No technology yet."; }

    virtual std::string status(int t, uint32_t& col) const {
        const Player& p = g_.players[human_];
        if (!p.hasTech(t) && (p.assimX == t || p.assimY == t)) {
            col = theme::green;
            return p.assimX == t ? "Copied (X)" : "Copied (Y)";  // (0.91.25: the token's mark is beside it; the longer one was cut)
        }
        if (p.hasTech(t)) {
            col = p.techExhausted(t) ? theme::dim : theme::green;
            // (0.91.25, GitHub #24) the Nekro's Valefar Assimilator X / Y: which technology its token is on
            const bool vx = !std::strcmp(kTechs[t].key, "vax"), vy = !std::strcmp(kTechs[t].key, "vay");
            if (vx || vy) {
                const int on = vx ? p.assimX : p.assimY;
                return on >= 0 ? std::string("Owned \xC2\xB7 on ") + kTechs[on].name : std::string("Owned \xC2\xB7 not placed yet");
            }
            return p.techExhausted(t) ? "Owned (exhausted)" : "Owned";
        }
        if (canResearchNow(g_, human_, t)) {
            col = theme::cyan;
            return "Can research";
        }
        col = theme::faint;
        return "Locked";
    }

    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        int t = items_[i];
        if (t >= kBtItem) {  // 0.44.3: a breakthrough card
            const int q = t - kBtItem;
            btcard::draw(c, g_.players[size_t(q)].faction, r, btcard::stateOf(g_, q), sel, now);
            return;
        }
        const TechDef& d = kTechs[t];
        uint32_t tc = techColor(t);
        const bool colored = !d.unitUpgrade && d.color != TechColor::None;
        cards::techTile(c, t, r);  // the card design
        c.fillRoundRect(r.x, r.y, 5, r.h, 3, tc);
        if (const char v = valefar(t)) valefarMark(c, r.x + r.w - 14, r.y + r.h - 14, v, 18);
        if (sel) {
            float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 6, mix(theme::goldDim, theme::gold, int(pulse * 255)), 2);
        }
        int x = r.x + 14, w = r.w - (colored ? 52 : 22);
        auto lines = wrapText(FONT_SMB, d.name, w);
        int y = r.y + 6;
        for (size_t k = 0; k < lines.size() && k < 2; ++k) {
            drawText(c, FONT_SMB, x, y, lines[k], theme::text);
            y += 16;
        }
        std::string kind = d.unitUpgrade ? "Unit upgrade" : d.color == TechColor::None ? "Faction" : colorName(d.color);
        if (d.faction >= 0) kind += " \xC2\xB7 faction";
        drawText(c, FONT_XS, x, r.y + r.h - 34, kind, shade(tc, 0.85f));
        // prerequisite pips
        int px = x;
        for (int k = 0; k < 4; ++k)
            for (int n = 0; n < d.req[k]; ++n) {
                if (icons::available()) drawSkipIcon(c, TechColor(k), px, r.y + r.h - 19, 13);
                else c.fillCircle(float(px + 5), float(r.y + r.h - 12), 4.5f, kColorDot[k]);
                px += icons::available() ? 14 : 12;
            }
        uint32_t sc;
        std::string st = status(t, sc);
        drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 19, r.w - 8 - (colored ? r.h * 9 / 10 : 0), Align::Right, st, sc);
        if (!techImplemented(t)) {
            int ex = r.x + r.w - 12 - (colored && icons::available() ? 22 : 0);
            c.fillCircle(float(ex), float(r.y + 12), 7.f, rgb(90, 70, 20));
            drawTextAligned(c, FONT_XS, ex - 7, r.y + 5, 14, Align::Center, "!", theme::gold);
        }
    }

    // ---- the PC interface: a column for each colour, then the unit upgrades and the rest under headings of their own
    static bool coloured(int t) { return t < kBtItem && !kTechs[t].unitUpgrade && kTechs[t].color != TechColor::None; }
    int layoutPc(int w) override {
        static const int kOrder[4] = {0, 1, 3, 2};
        static const char* const kIcon[4] = {"propulsion", "biotic", "warfare", "cybernetic"};
        const int gap = 8, cols = w >= 430 ? 4 : 3, cw = (w - (cols - 1) * gap) / cols, ch = cols == 4 ? 50 : 54;
        at_.assign(size_t(count_), Rect{});
        int y = 0;
        if (cols == 4) {
            int foot = 20;
            for (int k = 0; k < 4; ++k) {
                const int col = kOrder[k], x = k * (cw + gap);
                heads_.push_back(Head{x, 0, cw, colorName(TechColor(col)), "", kColorDot[col], kIcon[col]});
                int yy = 20;
                for (int i = 0; i < count_; ++i)
                    if (coloured(items_[size_t(i)]) && int(kTechs[items_[size_t(i)]].color) == col) at_[size_t(i)] = Rect{x, yy, cw, ch}, yy += ch + 6;
                foot = std::max(foot, yy);
            }
            y = foot == 20 ? 24 : foot + 4;
        } else {
            int n = 0;
            for (int i = 0; i < count_; ++i)
                if (coloured(items_[size_t(i)])) at_[size_t(i)] = Rect{n % cols * (cw + gap), n / cols * (ch + 6), cw, ch}, ++n;
            y = (n + cols - 1) / cols * (ch + 6) + (n ? 4 : 0);
        }
        for (int kind = 0; kind < 3; ++kind) {  // unit upgrades, faction technologies without a colour, breakthroughs
            int n = 0;
            const int per = kind == 2 ? std::max(1, w / 200) : cols, xw = kind == 2 ? (w - (per - 1) * gap) / per : cw, xh = kind == 2 ? 78 : ch;
            for (int i = 0; i < count_; ++i) {
                const int t = items_[size_t(i)];
                if (coloured(t) || (t >= kBtItem ? 2 : kTechs[t].unitUpgrade ? 0 : 1) != kind) continue;
                if (!n) {
                    heads_.push_back(Head{0, y, w, kind == 0 ? "Unit upgrades" : kind == 1 ? "Faction technology" : "Breakthroughs", "", kind == 2 ? rgb(236, 196, 90) : rgb(150, 160, 180), ""});
                    y += 20;
                }
                at_[size_t(i)] = Rect{n % per * (xw + gap), y + n / per * (xh + 6), xw, xh};
                ++n;
            }
            if (n) y += (n + per - 1) / per * (xh + 6) + 4;
        }
        return y - 6;
    }
    void drawCell(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        const int t = items_[size_t(i)];
        if (t >= kBtItem) {
            drawCard(c, i, r, sel, now);
            return;
        }
        const TechDef& d = kTechs[t];
        const uint32_t tc = techColor(t);
        const bool col = coloured(t);
        uint32_t sc;
        const std::string st = status(t, sc);
        const bool locked = st == "Locked";
        cards::techTile(c, t, r, locked ? 120 : 255);
        const int x = r.x + 9, w = r.w - (col ? r.h * 9 / 10 + 12 : 16);
        const FontData* f = &FONT_SMB;
        std::vector<std::string> lines = wrapText(*f, d.name, w);
        bool over = lines.size() > 2;
        for (const std::string& l : lines) over = over || textWidth(*f, l) > w;
        const int nw = over && col ? w + 15 : w + 6;  // (a long name in the small letters may touch the symbol's edge)
        if (over) f = &FONT_XS, lines = wrapText(*f, d.name, nw);
        int y = r.y + 4;
        for (size_t k = 0; k < lines.size() && k < 2; ++k)
            drawText(c, *f, x, y, fitText(*f, k == 1 && lines.size() > 2 ? lines[k] + " " + lines[2] : lines[k], nw), locked ? theme::dim : theme::text), y += f->lineHeight - 1;
        int px = x;
        for (int k = 0; k < 4; ++k)
            for (int n = 0; n < d.req[k]; ++n) drawSkipIcon(c, TechColor(k), px, r.y + r.h - 15, 11), px += 12;
        const std::string word = st == "Can research" ? (tab_ == 1 ? "" : "Can research") : st == "Can research (ability)" ? "By ability" : st == "Owned (exhausted)" ? "Exhausted" : locked ? "" : st;
        if (!word.empty() && px + 4 + textWidth(FONT_XS, word) <= x + w + 4) drawTextAligned(c, FONT_XS, px, r.y + r.h - 16, x + w + 2 - px, Align::Right, word, sc);
        else if (!word.empty()) c.fillCircle(float(r.x + r.w - (col ? r.h * 9 / 10 + 6 : 8)), float(r.y + r.h - 9), 3.f, sc);
        if (d.faction >= 0) drawFactionIcon(c, d.faction, r.x + r.w - 15, r.y + 2, 13);
        if (const char v = valefar(t)) valefarMark(c, r.x + r.w - 12, r.y + r.h - 11, v, 16);
        if (sel) c.frameRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, mix(holo::tint(), rgb(255, 255, 255), 110), 2);
        (void)tc;
    }
    // the card, what it needs, and what you have
    void drawSide(Canvas& c, int i, Rect r) override {
        const int t = items_[size_t(i)];
        if (t >= kBtItem) {
            btcard::drawLarge(c, g_, t - kBtItem, human_, r, now_);
            return;
        }
        const TechDef& d = kTechs[t];
        const int cw = std::min(r.w, 290), ch = cw * 494 / 759;
        cards::techFull(c, t, Rect{r.x + (r.w - cw) / 2, r.y, cw, ch});
        int y = r.y + ch + 7;
        const std::string kind = d.unitUpgrade ? "Unit upgrade" : d.color == TechColor::None ? "Faction technology" : std::string(colorName(d.color)) + " technology";
        for (const std::string& l : wrapText(FONT_SM, kind + " \xC2\xB7 " + prereqText(d), r.w)) drawText(c, FONT_SM, r.x, y, l, techColor(t)), y += 15;
        if (d.faction >= 0) {
            drawFactionIcon(c, d.faction, r.x, y, 14);
            drawText(c, FONT_XS, r.x + 18, y + 1, fitText(FONT_XS, kFactions[d.faction].name, r.w - 18), theme::dim);
            y += 16;
        }
        uint32_t sc;
        std::string st = status(t, sc);
        if (st == "Locked" && human_ >= 0) {
            int miss[4];
            missingPrereqs(g_, human_, t, miss);
            std::string m;
            for (int k = 0; k < 4; ++k)
                if (miss[k]) m += (m.empty() ? "" : ", ") + std::to_string(miss[k]) + " more " + kColorWord[k];
            if (!m.empty()) st = "You need " + m;
        }
        y = drawWrapped(c, FONT_SMB, r.x, y, r.w, st, sc) + 2;
        const std::string note = sideNote(t);
        if (!note.empty()) y = drawWrapped(c, FONT_XS, r.x, y, r.w, note, rgb(255, 205, 130)) + 2;
        if (d.unitUpgrade)
            for (int u = 0; u < kUnitCount; ++u) {
                if (kUnits[u].tech != t) continue;
                const UnitDef& ud = kUnits[u];
                std::string s = "Cost " + costText(ud) + " \xC2\xB7 combat " + rollText(ud.combat, ud.combatDice) + " \xC2\xB7 move " + unitMoveText(ud) + " \xC2\xB7 capacity " + std::to_string(ud.capacity);
                if (ud.afb) s += " \xC2\xB7 anti-fighter barrage " + rollText(ud.afb, ud.afbDice);
                if (ud.cannon) s += " \xC2\xB7 space cannon " + rollText(ud.cannon, ud.cannonDice);
                if (ud.production) s += " \xC2\xB7 production " + std::to_string(ud.production);
                y = drawWrapped(c, FONT_XS, r.x, y, r.w, s, theme::cyan) + 2;
                break;
            }
        if (!techImplemented(t)) y = drawWrapped(c, FONT_XS, r.x, y, r.w, "Its special effect isn't active in this version yet.", theme::gold);
        if (const char v = valefar(t)) y = drawWrapped(c, FONT_XS, r.x, y, r.w, std::string("Valefar Assimilator ") + v + " is on this technology (the Nekro use it too).", rgb(255, 170, 160));
        const bool vx = !std::strcmp(d.key, "vax"), vy = !std::strcmp(d.key, "vay");
        if ((vx || vy) && human_ >= 0 && g_.players[size_t(human_)].hasTech(t)) {
            const int on = vx ? g_.players[size_t(human_)].assimX : g_.players[size_t(human_)].assimY;
            y = drawWrapped(c, FONT_XS, r.x, y, r.w, std::string("Token ") + (vx ? "X" : "Y") + ": " + (on < 0 ? std::string("not placed yet - it goes on the next faction technology you copy.") : std::string("on ") + kTechs[on].name + "."), rgb(255, 170, 160));
        }
        if (human_ >= 0 && y + 60 < r.y + r.h) {  // what you have to build on
            y += 6;
            holo::label(c, r.x, y, "Your technology");
            y += 18;
            const Player& me = g_.players[size_t(human_)];
            drawText(c, FONT_SM, r.x, y, "Researched", theme::text);
            int x = r.x + r.w;
            for (int k = 3; k >= 0; --k) {
                const std::string n = std::to_string(techCount(g_, human_, TechColor(k)));
                x -= textWidth(FONT_SMB, n);
                drawText(c, FONT_SMB, x, y, n, theme::text);
                x -= 17;
                drawSkipIcon(c, TechColor(k), x, y, 14);
                x -= 8;
            }
            drawTextAligned(c, FONT_SMB, r.x, y, x - r.x, Align::Right, std::to_string(me.techs.size()) + " \xC2\xB7", theme::dim);
            y += 18;
            std::string mine;
            for (int16_t k : me.techs)
                if (kTechs[k].faction >= 0) mine += (mine.empty() ? "" : ", ") + std::string(kTechs[k].name);
            if (!mine.empty()) drawWrapped(c, FONT_XS, r.x, y, r.w, "Faction technology: " + mine, theme::dim, r.y + r.h);
        }
    }
    virtual std::string sideNote(int) const { return ""; }

    void drawDetail(Canvas& c, int i, Rect r) override {
        int t = items_[i];
        if (t >= kBtItem) {  // 0.44.3: the breakthrough card, large
            btcard::drawLarge(c, g_, t - kBtItem, human_, r, now_);
            return;
        }
        const TechDef& d = kTechs[t];
        uint32_t tc = techColor(t);
        drawArtDetail(c, t, r);
        if (const char v = valefar(t)) {
            valefarMark(c, r.x + r.w - 30, r.y + 30, v, 30);
            drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 16, r.w - 14, Align::Right,
                            std::string("Valefar Assimilator ") + v + " is on this technology (the Nekro use it too).", rgb(255, 170, 160));
        }
        // (0.91.25, GitHub #24) the Valefar Assimilator X / Y card itself: the technology its token is on, and whose
        const bool vx = !std::strcmp(d.key, "vax"), vy = !std::strcmp(d.key, "vay");
        if ((vx || vy) && human_ >= 0 && g_.players[size_t(human_)].hasTech(t)) {
            const int on = vx ? g_.players[size_t(human_)].assimX : g_.players[size_t(human_)].assimY;
            std::string line = std::string("Token ") + (vx ? "X" : "Y") + ": ";
            if (on < 0) line += "not placed yet - it goes on the next faction technology you copy.";
            else {
                line += std::string("on ") + kTechs[on].name;
                if (kTechs[on].faction >= 0) line += std::string(" (") + kFactions[kTechs[on].faction].name + ")";
                line += ".";
            }
            drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 16, r.w - 14, Align::Right, line, rgb(255, 170, 160));
        }
        return;
        detailFrame(c, r, tc);
        int x = r.x + 20, w = r.w - 40, y = r.y + 20;
        if (!d.unitUpgrade && d.color != TechColor::None && icons::available()) {
            drawSkipIcon(c, d.color, r.x + r.w - 62, r.y + 18, 42);
            w -= 48;
        }
        y = drawWrapped(c, FONT_XL, x, y, w, d.name, theme::text);
        w = r.w - 40;
        std::string kind = d.unitUpgrade ? "Unit upgrade technology" : d.color == TechColor::None ? "Faction technology"
                                                                                                    : std::string(colorName(d.color)) + " technology";
        if (d.faction >= 0) kind += " \xC2\xB7 " + std::string(kFactions[d.faction].name);
        drawText(c, FONT_MDB, x, y + 2, kind, tc);
        y += 26;
        int px = x;
        for (int k = 0; k < 4; ++k)
            for (int n = 0; n < d.req[k]; ++n) {
                if (icons::available()) drawSkipIcon(c, TechColor(k), px, y, 17);
                else c.fillCircle(float(px + 7), float(y + 8), 6.5f, kColorDot[k]);
                px += icons::available() ? 19 : 16;
            }
        drawText(c, FONT_SM, px + (px > x ? 6 : 0), y + 1, prereqText(d), theme::dim);
        y += 24;
        uint32_t sc;
        std::string st = status(t, sc);
        if (st == "Locked" && human_ >= 0) {
            int miss[4];
            missingPrereqs(g_, human_, t, miss);
            std::string m;
            for (int k = 0; k < 4; ++k)
                if (miss[k]) m += (m.empty() ? "" : ", ") + std::to_string(miss[k]) + " more " + kColorWord[k];
            if (!m.empty()) st += " - you need " + m;
        }
        drawText(c, FONT_SMB, x, y, st, sc);
        y += 24;
        c.hline(x, x + w, y, theme::border);
        y += 10;
        y = drawWrapped(c, FONT_MD, x, y, w, techSummary(t), theme::text, r.y + r.h - 60);
        y += 8;
        if (d.unitUpgrade) {
            for (int u = 0; u < kUnitCount; ++u) {
                if (kUnits[u].tech != t) continue;
                const UnitDef& ud = kUnits[u];
                std::string s = std::string(ud.name) + ": cost " + costText(ud) + ", combat " + rollText(ud.combat, ud.combatDice) +
                                ", move " + unitMoveText(ud) + ", capacity " + std::to_string(ud.capacity);
                if (ud.afb) s += ", anti-fighter barrage " + rollText(ud.afb, ud.afbDice);
                if (ud.cannon) s += ", space cannon " + rollText(ud.cannon, ud.cannonDice);
                if (ud.production) s += ", production " + std::to_string(ud.production);
                y = drawWrapped(c, FONT_SM, x, y, w, s, theme::cyan, r.y + r.h - 40);
                break;
            }
        }
        if (!techImplemented(t))
            drawWrapped(c, FONT_SM, x, r.y + r.h - 40, w, "This technology's special effect isn't active in this version yet.",
                        theme::gold);
    }

    // The card itself, with what it means for you below.
    void drawArtDetail(Canvas& c, int t, Rect r) {
        const TechDef& d = kTechs[t];
        uint32_t tc = techColor(t);
        drawPanel(c, r, rgb(10, 14, 26), tc, 12);
        const int cw = r.w - 40, ch = cw * 494 / 759;
        Rect card{r.x + (r.w - cw) / 2, r.y + 10, cw, ch};
        cards::tech(c, t, card);
        int x = r.x + 20, w = r.w - 40, y = card.y + card.h + 8;
        std::string kind = d.unitUpgrade ? "Unit upgrade technology" : d.color == TechColor::None ? "Faction technology"
                                                                                                    : std::string(colorName(d.color)) + " technology";
        if (d.faction >= 0) kind += " \xC2\xB7 " + std::string(kFactions[d.faction].name);
        std::string pre = prereqText(d);
        drawText(c, FONT_SMB, x, y, fitText(FONT_SMB, kind + (pre.empty() ? "" : " \xC2\xB7 " + pre), w), tc);
        y += 18;
        uint32_t sc;
        std::string st = status(t, sc);
        if (st == "Locked" && human_ >= 0) {
            int miss[4];
            missingPrereqs(g_, human_, t, miss);
            std::string m;
            for (int k = 0; k < 4; ++k)
                if (miss[k]) m += (m.empty() ? "" : ", ") + std::to_string(miss[k]) + " more " + kColorWord[k];
            if (!m.empty()) st += " - you need " + m;
        }
        drawText(c, FONT_SMB, x, y, fitText(FONT_SMB, st, w), sc);
        y += 18;
        if (d.unitUpgrade) {
            for (int u = 0; u < kUnitCount; ++u) {
                if (kUnits[u].tech != t) continue;
                const UnitDef& ud = kUnits[u];
                std::string s = std::string(ud.name) + ": cost " + costText(ud) + ", combat " + rollText(ud.combat, ud.combatDice) +
                                ", move " + unitMoveText(ud) + ", capacity " + std::to_string(ud.capacity);
                if (ud.afb) s += ", anti-fighter barrage " + rollText(ud.afb, ud.afbDice);
                if (ud.cannon) s += ", space cannon " + rollText(ud.cannon, ud.cannonDice);
                if (ud.production) s += ", production " + std::to_string(ud.production);
                y = drawWrapped(c, FONT_XS, x, y, w, s, theme::cyan, r.y + r.h - 6);
                break;
            }
        }
        if (!techImplemented(t)) drawWrapped(c, FONT_XS, x, y, w, "This technology's special effect isn't active in this version yet.", theme::gold, r.y + r.h - 4);
    }

protected:
    std::vector<int> items_;
};

// ================================================================ research picker (0.28.0)
// Owner: research from the technology cards instead of a list - the card opens
// large with its text, and A there researches it.
class ResearchPicker : public TechScreen, public ResearchPick {
public:
    ResearchPicker(const Game& g, int player, const std::vector<int>& ids, const std::vector<std::string>& notes,
                   const std::string& prompt)
        : TechScreen(g, player), ids_(ids), notes_(notes), prompt_(prompt) {
        title_ = "Research a technology";
        tabs_.clear();
        noHints_ = true;
        if (look::pc()) tabs_ = {"Yours", "Can research", "All"}, tab_ = 1;  // (the approved board: the lists to compare with)
        rebuild();
    }
    void setSkip(bool s) override { skip_ = s; }
    int pick(const Input& in) override {
        if (look::pc() && !detail_) {  // (A researches the card on the right)
            if (in.pressed(Btn::A)) return sel_ < count_ && offered(items_[size_t(sel_)]) ? items_[size_t(sel_)] : -2;
            if (!in.pressed(Btn::B) && !in.pressed(Btn::Menu)) GridScreen::update(in);
            return -2;
        }
        if (detail_) {
            if (in.pressed(Btn::A) && sel_ < count_ && offered(items_[size_t(sel_)])) return items_[size_t(sel_)];
            if (in.pressed(Btn::B)) detail_ = false;
            if (in.pressed(Btn::Left) && sel_ > 0) --sel_;
            if (in.pressed(Btn::Right) && sel_ + 1 < count_) ++sel_;
            return -2;
        }
        if (!in.pressed(Btn::B) && !in.pressed(Btn::Menu)) GridScreen::update(in);
        return -2;
    }
    void paint(Canvas& c, uint32_t now) override { GridScreen::draw(c, now); }
    bool detailOpen() const override { return detail_; }

protected:
    bool offered(int t) const { return std::find(ids_.begin(), ids_.end(), t) != ids_.end(); }
    std::string sideNote(int t) const override {
        for (size_t k = 0; k < ids_.size() && k < notes_.size(); ++k)
            if (ids_[k] == t && notes_[k].find("(uses") != std::string::npos) {
                const size_t a = notes_[k].find("(uses"), b = notes_[k].find(')', a);
                std::string n = notes_[k].substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
                return "It " + n + ".";
            }
        return "";
    }
    int sideButtons(Canvas& c, Rect side) override {
        const bool ok = sel_ < count_ && offered(items_[size_t(sel_)]);
        int h = 40;
        const Rect b{side.x, side.y + side.h - 34, side.w, 34};
        std::string words = ok ? std::string("Research ") + kTechs[items_[size_t(sel_)]].name : count_ ? "Can't be researched now" : "Research";
        if (holo::buttonWidth(words, "A", true) > b.w) words = "Research it";
        holo::button(c, b, words, ok ? "A" : "", ok ? holo::Btn_::Primary : holo::Btn_::Off, true);
        if (ok) hits::addButton(b, Btn::A);
        if (skip_) {
            const Rect s{side.x, b.y - 30, side.w, 25};
            holo::button(c, s, "Don't research", "X");
            hits::addButton(s, Btn::X);
            h += 32;
        }
        return h;
    }
    void rebuild() override {
        if (look::pc() && tab_ != 1 && !ids_.empty()) {
            TechScreen::rebuild();
            return;
        }
        items_ = ids_;
        std::stable_sort(items_.begin(), items_.end(), [](int a, int b) { return order(a) < order(b); });
        count_ = int(items_.size());
    }
    std::string header() const override {
        if (look::pc()) return prompt_;
        std::string h = prompt_;
        if (sel_ < count_)
            for (size_t k = 0; k < ids_.size() && k < notes_.size(); ++k)
                if (ids_[k] == items_[size_t(sel_)] && notes_[k].find("(uses") != std::string::npos) {
                    size_t a = notes_[k].find("(uses"), b = notes_[k].find(')', a);
                    h += "  " + notes_[k].substr(a, b == std::string::npos ? std::string::npos : b - a + 1);
                }
        return h;
    }

    // 0.43.0 (owner: with AI Development Algorithm the cards said "Locked"): everything this question offers can be
    // researched - some only through an ability (AI Development Algorithm, The Prophet's Tears, Riftmeld...)
    std::string status(int t, uint32_t& col) const override {
        if (std::find(ids_.begin(), ids_.end(), t) != ids_.end() && !g_.players[human_].hasTech(t)) {
            col = theme::cyan;
            for (size_t k = 0; k < ids_.size() && k < notes_.size(); ++k)
                if (ids_[k] == t && notes_[k].find("(uses") != std::string::npos) return "Can research (ability)";
            return canResearchNow(g_, human_, t) ? "Can research" : "Can research (ability)";
        }
        return TechScreen::status(t, col);
    }

private:
    std::vector<int> ids_;
    std::vector<std::string> notes_;
    std::string prompt_;
    bool skip_ = false;
};

// ======================================================================== planets
class PlanetScreen : public GridScreen {
public:
    PlanetScreen(const Game& g, int human) : GridScreen(g, human) {
        title_ = "Planets";
        tabs_ = {"Yours", "Everyone's"};
        cellMin_ = 160;
        cols_ = 3;
        cardH_ = 74;
        rebuild();
    }

protected:
    void rebuild() override {
        items_.clear();
        for (int pl = 0; pl < int(g_.planets.size()); ++pl) {
            int o = g_.planets[pl].owner;
            if (tab_ == 0 ? o == human_ && human_ >= 0 : o >= 0) items_.push_back(pl);
        }
        if (tab_ == 1)
            std::stable_sort(items_.begin(), items_.end(),
                             [&](int a, int b) { return g_.planets[a].owner < g_.planets[b].owner; });
        count_ = int(items_.size());
    }
    std::string header() const override {
        if (tab_ != 0 || human_ < 0) return "Planets controlled by every player";
        int res = 0, inf = 0, rr = 0, ri = 0;
        for (int pl : items_) {
            res += planetResources(g_, pl);
            inf += planetInfluence(g_, pl);
            if (!g_.planets[pl].exhausted) {
                rr += planetResources(g_, pl);
                ri += planetInfluence(g_, pl);
            }
        }
        return std::to_string(items_.size()) + " planets \xC2\xB7 resources " + std::to_string(res) + " (" + std::to_string(rr) +
               " ready) \xC2\xB7 influence " + std::to_string(inf) + " (" + std::to_string(ri) + " ready)";
    }
    std::string emptyText() const override { return "You don't control any planets."; }

    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        int pl = items_[i];
        const PlanetState& ps = g_.planets[pl];
        const PlanetDef& d = kPlanets[ps.def];
        cardFrame(c, r, sel, traitColor(d.trait), now);
        int x = r.x + 14;
        drawText(c, FONT_SMB, x, r.y + 6, fitText(FONT_SMB, d.name, r.w - 74), ps.exhausted ? theme::dim : theme::text);
        drawResourceIcon(c, r.x + r.w - 43, r.y + 15, 23, planetResources(g_, pl), FONT_SMB, false);
        drawResourceIcon(c, r.x + r.w - 17, r.y + 15, 23, planetInfluence(g_, pl), FONT_SMB, true);
        const bool ic = icons::available();
        int bx = x;
        const std::vector<Trait> traits = traitsOf(g_, pl);  // (owner 2026-11-13: as they are now - Terraform gives all three)
        if (ic)
            for (Trait tr : traits) {  // (Thunder's Edge: a second trait)
                drawTraitIcon(c, tr, bx - 1, r.y + 27, 15);
                bx += 16;
            }
        std::string sub;
        for (size_t k = 0; k < traits.size(); ++k) sub += std::string(k ? (ic ? "/" : " / ") : "") + traitName(traits[k]);
        if (d.flags & kPlanetStation) sub = "Space station";
        if (d.home) sub = "Home planet";
        if (!std::strcmp(d.key, "mr")) sub = "Galactic capital";
        drawText(c, FONT_XS, bx, r.y + 28, fitText(FONT_XS, sub, r.w / 2), !traits.empty() ? traitColor(traits[0]) : theme::faint);
        bx += textWidth(FONT_XS, fitText(FONT_XS, sub, r.w / 2)) + 8;
        const int skips = planetSkips(g_, pl);
        for (int k = 0; k < 4; ++k)
            for (int twice = 0; twice < ((d.skip == TechColor(k) && d.skip2 == TechColor(k)) ? 2 : 1); ++twice)
                if (skips & (1 << k)) {
                    if (ic) drawSkipIcon(c, TechColor(k), bx, r.y + 27, 15);
                    else c.fillCircle(float(bx + 5), float(r.y + 35), 5.f, kColorDot[k]);
                    bx += ic ? 17 : 14;
                }
        if (isLegendaryPlanet(g_, pl)) {
            if (!(ic && icons::draw(c, "legendary_complete", bx, r.y + 27, 15, ps.abilityExhausted ? 120 : 255))) drawText(c, FONT_XS, bx, r.y + 28, "\xE2\x98\x85", theme::gold);
            bx += ic ? 17 : 14;
        }
        if (!ps.attachments.empty())
            drawText(c, FONT_XS, bx, r.y + 28, hasAttachment(g_, pl, "dmz") ? "DMZ" : "+" + std::to_string(ps.attachments.size()) + " attached",
                     hasAttachment(g_, pl, "dmz") ? theme::text : theme::cyan);
        if (ps.owner >= 0)  // the owner's control token
            cards::controlToken(c, g_.players[ps.owner].faction, pcol(g_, ps.owner), r.x + r.w - 16, r.y + r.h - 15, 22);
        std::string st = tab_ == 1 ? playerName(g_, ps.owner) : "";
        if (ps.exhausted) st += std::string(st.empty() ? "" : " \xC2\xB7 ") + "Exhausted";
        else st += std::string(st.empty() ? "" : " \xC2\xB7 ") + "Ready";
        drawText(c, FONT_XS, x, r.y + r.h - 20, fitText(FONT_XS, st, r.w - 22),
                 tab_ == 1 ? pcolours::readable(pcol(g_, ps.owner)) : ps.exhausted ? theme::faint : theme::green);
    }

    void drawDetail(Canvas& c, int i, Rect r) override {
        int pl = items_[i];
        const PlanetState& ps = g_.planets[pl];
        const PlanetDef& d = kPlanets[ps.def];
        uint32_t tc = traitColor(d.trait);
        detailFrame(c, r, tc);
        const bool slim = r.w < 400;  // (the PC interface's right column)
        int x = r.x + (slim ? 12 : 20), w = r.w - (slim ? 24 : 40), y = r.y + (slim ? 12 : 20);
        drawText(c, slim ? FONT_LG : FONT_XL, x, y, fitText(slim ? FONT_LG : FONT_XL, d.name, slim ? w - 108 : w), theme::text);
        const int is = slim ? 30 : 38, iy = y + (slim ? 12 : 16);
        if (ps.owner >= 0)
            cards::controlToken(c, g_.players[ps.owner].faction, pcol(g_, ps.owner), r.x + r.w - (slim ? 90 : 130), iy, is);
        drawResourceIcon(c, r.x + r.w - (slim ? 56 : 84), iy, is, planetResources(g_, pl), slim ? FONT_MDB : FONT_LG, false);
        drawResourceIcon(c, r.x + r.w - (slim ? 22 : 40), iy, is, planetInfluence(g_, pl), slim ? FONT_MDB : FONT_LG, true);
        y += slim ? 32 : 40;
        const SystemState& s = g_.systems[ps.system];
        std::string where = s.home >= 0 ? playerName(g_, s.home) + "'s home system" : std::string("System ") + s.d().name;
        drawText(c, FONT_SM, x, y, where, theme::dim);
        y += 20;
        drawText(c, FONT_SMB, x, y,
                 std::to_string(planetResources(g_, pl)) + " resources \xC2\xB7 " + std::to_string(planetInfluence(g_, pl)) +
                     " influence",
                 theme::text);
        y += 20;
        const int ix = icons::available() ? 22 : 0;
        const std::vector<Trait> traits = traitsOf(g_, pl);  // (owner 2026-11-13: as they are now - Terraform gives all three)
        if (!traits.empty()) {
            if (ix)
                for (size_t k = 0; k < traits.size(); ++k) drawTraitIcon(c, traits[k], x + ix * int(k), y - 2, 18);
            std::string tn = traitName(traits[0]);
            for (size_t k = 1; k < traits.size(); ++k) tn += std::string(k + 1 == traits.size() ? " and " : ", ") + traitName(traits[k]);
            tn += traits.size() == 3 ? " planet (all three traits)" : traits.size() == 2 ? " planet (both traits)" : " planet";
            drawText(c, FONT_SM, x + ix * int(traits.size()), y, tn, tc);
            y += 20;
        }
        if (ps.terraform || ps.ulHero || ps.sleeper) {  // (Titans: what's on it beside exploration attachments)
            std::string on;
            if (ps.terraform) on = "Terraform attached: +1 resource, +1 influence, all three traits.";
            if (ps.ulHero) on += std::string(on.empty() ? "" : " ") + "Ul the Progenitor attached: +3 resources, +3 influence, Space Cannon 5 (x3).";
            if (ps.sleeper) on += std::string(on.empty() ? "" : " ") + "A Titans sleeper token (Awaken turns it into a PDS).";
            y = drawWrapped(c, FONT_SM, x, y, w, on, theme::gold);
        }
        if (d.flags & kPlanetStation) {  // Thunder's Edge: space stations (our wording)
            y = drawWrapped(c, FONT_SM, x, y, w,
                            "Space station: you take it by being the only player with ships in its system, and keep it when they leave. "
                            "No ground forces or structures on it; it doesn't count as a planet for votes or objectives. "
                            "+1 commodity value; trade with any other station holder; exhaust it to turn your commodities into trade goods.",
                            theme::cyan);
        }
        {
            const int skips = planetSkips(g_, pl);
            for (int k = 0; k < 4; ++k)
                if (skips & (1 << k)) {
                    if (d.skip == TechColor(k) && d.skip2 == TechColor(k)) {  // two of one colour
                        if (ix) drawSkipIcon(c, TechColor(k), x, y - 1, 18);
                        y = drawWrapped(c, FONT_SM, x + ix, y, w - ix,
                                        std::string("Two ") + kColorWord[k] + " specialties: exhaust it to ignore up to two " + kColorWord[k] +
                                            " prerequisites when researching.",
                                        kColorDot[k]);
                        continue;
                    }
                    if (ix) drawSkipIcon(c, TechColor(k), x, y - 1, 18);
                    y = drawWrapped(c, FONT_SM, x + ix, y, w - ix,
                                    std::string("Technology specialty (") + kColorWord[k] + "): exhaust it to ignore one " +
                                        kColorWord[k] + " prerequisite when researching.",
                                    kColorDot[k]);
                }
        }
        for (int16_t a : ps.attachments) {
            std::string txt = exploreText(a);
            if (txt.compare(0, 8, "Attach: ") == 0 || txt.compare(0, 8, "ATTACH: ") == 0) txt = txt.substr(8);
            std::string t = "Attached - " + std::string(kExploreCards[a].name) + ": " + txt;
            y = drawWrapped(c, FONT_SM, x, y, w, t, theme::cyan, r.y + r.h - 90);
        }
        if (*legendaryName(ps.def)) {
            std::string t = std::string(ix ? "" : "\xE2\x98\x85 ") + legendaryName(ps.def) + " - " + legendaryText(ps.def);
            if (ps.owner >= 0) t += ps.abilityExhausted ? "  (exhausted)" : "  (ready)";
            if (ix) icons::draw(c, "legendary_complete", x, y - 1, 18, ps.owner >= 0 && ps.abilityExhausted ? 120 : 255);
            y = drawWrapped(c, FONT_SM, x + ix, y, w - ix, t, theme::gold, r.y + r.h - 70);
        } else if (isLegendaryPlanet(g_, pl)) {
            if (ix) icons::draw(c, "legendary_complete", x, y - 1, 18);
            // (0.61.0) Thunder's Edge's Mecatol Rex card: The Galactic Council
            const bool council = !std::strcmp(kPlanets[ps.def].key, "mr") && (g_.modules & kModThundersEdge);
            y = drawWrapped(c, FONT_SM, x + ix, y, w - ix,
                            std::string(ix ? "" : "\xE2\x98\x85 ") +
                                (council ? std::string("The Galactic Council - You may exhaust this card at the end of your turn and discard 1 secret "
                                                       "objective to draw 1 secret objective.") +
                                               (ps.owner >= 0 ? (ps.abilityExhausted ? "  (exhausted)" : "  (ready)") : "")
                                         : std::string("Legendary planet")),
                            theme::gold);
        }
        y += 6;
        drawText(c, FONT_SMB, x, y,
                 "Controlled by " + playerName(g_, ps.owner) + (ps.exhausted ? " \xC2\xB7 exhausted until the status phase" : " \xC2\xB7 ready"),
                 pcolours::readable(pcol(g_, ps.owner)));
        y += 22;
        c.hline(x, x + w, y, theme::border);
        y += 8;
        bool any = false;
        for (int q = 0; q < g_.numPlayers; ++q) {
            const Force& f = ps.units[q];
            if (f.empty()) continue;
            std::string u;
            for (int t = 0; t < kUnitTypes; ++t)
                if (f.n[t]) u += (u.empty() ? "" : ", ") + std::to_string(f.n[t]) + " " + unitTypeName(UnitType(t), f.n[t] > 1);
            y = drawWrapped(c, FONT_SM, x, y, w, playerName(g_, q) + ": " + u, pcol(g_, q), r.y + r.h - 14);
            any = true;
        }
        if (!any) drawText(c, FONT_SM, x, y, "No units on this planet.", theme::faint);
    }

private:
    std::vector<int> items_;
};

// ======================================================================== units
class UnitScreen : public GridScreen {
public:
    UnitScreen(const Game& g, int human) : GridScreen(g, human) {
        title_ = "Units";
        cellMin_ = 112;
        for (int q = 0; q < g.numPlayers; ++q) {
            players_.push_back(q);
            tabs_.push_back(q == human ? std::string("Yours") : std::string(factionShortName(g.players[q].faction)));
        }
        if (human >= 0) {  // your units first
            for (size_t k = 0; k < players_.size(); ++k)
                if (players_[k] == human) {
                    std::swap(players_[k], players_[0]);
                    std::swap(tabs_[k], tabs_[0]);
                }
        }
        if (tabs_.size() > 4 && !look::pc()) {  // too many tabs to show: name only the current one
            fullTabs_ = tabs_;
            tabs_.assign(fullTabs_.size(), "");
        }
        cols_ = 4;
        cardH_ = 116;  // (0.81.1, owner: players missed the mech card below the fold) 3 rows - all 11 units on one screen
        rebuild();
    }

    void draw(Canvas& c, uint32_t now) override {
        if (!fullTabs_.empty()) {
            for (size_t k = 0; k < tabs_.size(); ++k) tabs_[k] = int(k) == tab_ ? fullTabs_[k] : "\xC2\xB7";
        }
        GridScreen::draw(c, now);
    }

protected:
    int who() const { return players_.empty() ? 0 : players_[tab_]; }
    // (0.52.0) a player with a second flagship (the Ghemina's Lady) has one more card, next to the first flagship
    bool second() const { return g_.players[size_t(who())].unit[int(UnitType::Flagship2)] >= 0; }
    UnitType typeAt(int i) const {
        if (!second() || i <= int(UnitType::Flagship)) return UnitType(i);
        return i == int(UnitType::Flagship) + 1 ? UnitType::Flagship2 : UnitType(i - 1);
    }
    // the 11 unit types (+ the second flagship); (0.82.0) the Monuments+ monument isn't a unit card here - its own card
    void rebuild() override { count_ = int(UnitType::Flagship2) + (second() ? 1 : 0); }
    std::string header() const override {
        int p = who();
        return playerName(g_, p) + " \xC2\xB7 " + kFactions[g_.players[p].faction].name + keyText("  (L1/R1: other players)");
    }

    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        int p = who();
        UnitType t = typeAt(i);
        const UnitDef& u = unitDef(g_, p, t);
        bool locked = u.tech >= 0 && t == UnitType::WarSun && unitsAvailable(g_, p, t) == 0 && unitsOnBoard(g_, p, t) == 0;
        cardFrame(c, r, sel, pcol(g_, p), now);
        // the unit's wireframe behind the text, as on the printed unit cards
        cards::unitWireframe(c, t, Rect{r.x + 10, r.y + 34, r.w - 16, r.h - 46}, mix(pcol(g_, p), rgb(225, 235, 255), 150),
                             locked ? 28 : 56);
        int x = r.x + 13, w = r.w - 18;
        auto lines = wrapText(FONT_SMB, u.name, w);
        int y = r.y + 5;
        for (size_t k = 0; k < lines.size() && k < 2; ++k) {
            drawText(c, FONT_SMB, x, y, lines[k], locked ? theme::dim : theme::text);
            y += 15;
        }
        if (lines.size() < 2) y += 4;
        auto stat = [&](int col, int row, const char* label, const std::string& v) {
            int sx = x + col * (w / 2), sy = y + row * 15;
            drawText(c, FONT_XS, sx, sy, label, theme::faint);
            drawText(c, FONT_XS, sx + 30, sy, v, theme::gold);
        };
        stat(0, 0, "Cost", costText(u));
        stat(1, 0, "Hit", rollText(u.combat, u.combatDice));
        stat(0, 1, "Move", unitMoveText(u));
        stat(1, 1, "Cap", u.capacity ? std::to_string(u.capacity) : "-");
        std::string ab;
        if (u.sustain) ab += "Sustain ";
        if (u.bombard) ab += "Bombard ";
        if (u.afb) ab += "Barrage ";
        if (u.cannon) ab += "Cannon ";
        if (u.shield) ab += "Shield ";
        if (u.production) ab += "Prod ";
        if (locked) ab = "Needs War Sun tech";
        drawText(c, FONT_XS, x, r.y + r.h - 34, fitText(FONT_XS, ab, w), locked ? theme::red : theme::cyan);
        int on = unitsOnBoard(g_, p, t);
        int lim = unitLimitOf(g_, p, t);
        std::string cnt = lim >= 99 ? std::to_string(on) + " on board" : std::to_string(on) + " / " + std::to_string(lim) + " on board";
        drawText(c, FONT_XS, x, r.y + r.h - 19, cnt, theme::dim);
    }

    void drawDetail(Canvas& c, int i, Rect r) override {
        int p = who();
        UnitType t = typeAt(i);
        int idx = g_.players[p].unit[int(t)];
        if (idx < 0) return;
        const UnitDef& u = kUnits[idx];
        detailFrame(c, r, pcol(g_, p));
        const bool slim = r.w < 400;
        if (!slim) cards::unitWireframe(c, t, Rect{r.x + 24, r.y + 120, r.w - 48, r.h - 175}, mix(pcol(g_, p), rgb(225, 235, 255), 150), 58);
        int x = r.x + (slim ? 12 : 20), w = r.w - (slim ? 24 : 40), y = r.y + (slim ? 12 : 20);
        drawText(c, slim ? FONT_LG : FONT_XL, x, y, fitText(slim ? FONT_LG : FONT_XL, u.name, w), theme::text);
        y += slim ? 24 : 34;
        std::string kind = std::string(unitTypeName(t)) + (isShip(t) ? " \xC2\xB7 ship" : isGroundForce(t) ? " \xC2\xB7 ground force" : " \xC2\xB7 structure");
        if (u.faction >= 0) kind += " \xC2\xB7 " + std::string(factionShortName(u.faction)) + " special unit";
        drawText(c, FONT_SM, x, y, kind, pcolours::readable(pcol(g_, p)));
        y += slim ? 18 : 22;
        if (slim) {  // (the approved board: the wireframe in the clear, over the numbers)
            const int wh = std::min(96, r.h / 4);
            cards::unitWireframe(c, t, Rect{x + 4, y, w - 8, wh}, mix(pcol(g_, p), rgb(225, 235, 255), 90), 255);
            y += wh + 8;
        }
        // stat row
        const char* labels[4] = {"Cost", "Combat", "Move", "Capacity"};
        std::string vals[4] = {costText(u), rollText(u.combat, u.combatDice), unitMoveText(u),
                               u.capacity && !(t == UnitType::SpaceDock && !u.spaceOnly) ? std::to_string(u.capacity) : "-"};  // (a dock carries nothing)
        for (int k = 0; k < 4; ++k) {
            int bx = x + k * (w / 4);
            c.fillRoundRect(bx, y, w / 4 - 8, 44, 6, rgb(26, 34, 58));
            drawTextAligned(c, FONT_XS, bx, y + 4, w / 4 - 8, Align::Center, labels[k], theme::faint);
            drawTextAligned(c, FONT_LG, bx, y + 18, w / 4 - 8, Align::Center, vals[k], theme::gold);
        }
        y += 54;
        std::vector<std::string> notes;
        if (u.combat) notes.push_back("Combat " + rollText(u.combat, u.combatDice) + ": rolls " + std::to_string(std::max<int>(1, u.combatDice)) +
                                      (u.combatDice > 1 ? " dice" : " die") + " each combat round; each " +
                                      std::to_string(u.combat) + " or higher is a hit.");
        if (u.cost2 == 1) notes.push_back("Costs 1 resource for 2 of them.");
        if (u.move)
            notes.push_back("Move " + std::to_string(u.move) + ": can move up to " + std::to_string(u.move) +
                            (u.move == 1 ? " system away." : " systems away."));
        // (the shared technologies review, 2026-11-14) a space dock on a planet carries nothing: its "capacity" is the fighters
        // in its system that don't count against your ships' capacity (its card text says so when it has one)
        const bool dockFighters = t == UnitType::SpaceDock && !u.spaceOnly;
        if (u.capacity && !dockFighters)
            notes.push_back("Capacity " + std::to_string(u.capacity) + ": carries up to " + std::to_string(u.capacity) + " fighters and ground forces.");
        else if (u.capacity && !*unitAbilityText(idx))
            notes.push_back("Up to " + std::to_string(u.capacity) + " fighters in this system do not count against your ships' capacity.");
        if (u.sustain) notes.push_back("Sustain Damage: when it would be hit, it can become damaged instead of destroyed. "
                                       "It is repaired in the status phase.");
        if (u.bombard) notes.push_back("Bombardment " + rollText(u.bombard, u.bombardDice) + ": before landing on a planet, it fires at "
                                       "the defending ground forces; each " + std::to_string(u.bombard) +
                                       "+ destroys one. Planetary shields stop it.");
        if (u.afb) notes.push_back("Anti-fighter barrage " + rollText(u.afb, u.afbDice) + ": at the start of space combat it fires at "
                                   "enemy fighters; each " + std::to_string(u.afb) + "+ destroys one.");
        if (u.cannon) notes.push_back("Space cannon " + rollText(u.cannon, u.cannonDice) + ": fires at enemy ships that move into "
                                      "its system" + std::string(u.deepCannon ? " or an adjacent one" : "") +
                                      ", and at ground forces landing on its planet.");
        if (u.shield) notes.push_back("Planetary shield: its planet can't be bombarded (war suns ignore this).");
        if (u.ignoresShield) notes.push_back("Ignores planetary shields when bombarding.");
        if (u.production) notes.push_back(std::string("Production ") + (u.productionPlusResources ? "(planet's resources + " : "(") +
                                          std::to_string(u.production) + "): can build that many units in its system.");
        const bool implemented = factionImplemented(g_.players[p].faction) || u.faction < 0;
        if (u.spaceOnly && !(*unitAbilityText(idx) && implemented)) notes.push_back("Sits in the space area instead of on a planet.");
        if (*unitAbilityText(idx) && implemented)
            notes.push_back(unitAbilityText(idx));
        else if (!implemented && (u.faction >= 0 || t == UnitType::Flagship || t == UnitType::Mech))  // (the Saar review: only
            // for factions not built yet - Son of Ragh, Super Dreadnought I, ... have no text on their cards)
            notes.push_back("Its special faction ability isn't active yet (a later update adds it).");
        if (slim && !notes.empty() && *unitAbilityText(idx) && implemented) std::rotate(notes.begin(), notes.end() - 1, notes.end());  // (its own words first)
        for (const std::string& n : notes) {
            if (y > r.y + r.h - 70) break;
            y = drawWrapped(c, slim ? FONT_XS : FONT_SM, x, y, w, "\xE2\x80\xA2 " + n, theme::text, r.y + r.h - 50);
            y += 2;
        }
        // upgrade
        std::string up;
        for (int k = 0; k < kUnitCount; ++k) {
            if (kUnits[k].upgradeOf != idx) continue;
            const UnitDef& v = kUnits[k];
            std::string techName = v.tech >= 0 ? kTechs[v.tech].name : v.name;
            up = "Upgrade: " + techName + " - cost " + costText(v) + ", combat " + rollText(v.combat, v.combatDice) + ", move " +
                 unitMoveText(v) + ", capacity " + std::to_string(v.capacity);
            if (v.production) up += ", production " + std::to_string(v.production);
            break;
        }
        if (u.tech >= 0 && u.upgradeOf >= 0) up = "Upgraded with " + std::string(kTechs[u.tech].name) + ".";
        if (t == UnitType::WarSun && u.tech >= 0 && !g_.players[p].hasTech(u.tech) && u.upgradeOf < 0)
            up = "Can't be built until you research " + std::string(kTechs[u.tech].name) + ".";
        int on = unitsOnBoard(g_, p, t), lim = unitLimitOf(g_, p, t);
        std::string cnt = lim >= 99 ? std::to_string(on) + " on the board (no limit)"
                                    : std::to_string(on) + " of " + std::to_string(lim) + " on the board";
        drawText(c, FONT_SMB, x, r.y + r.h - 44, cnt, theme::dim);
        if (!up.empty() && slim) {
            const std::vector<std::string> ls = wrapText(FONT_XS, up, w);
            for (size_t k = 0; k < ls.size() && k < 2; ++k) drawText(c, FONT_XS, x, r.y + r.h - 29 + int(k) * 13, k == 1 && ls.size() > 2 ? fitText(FONT_XS, ls[k] + " ...", w) : ls[k], theme::cyan);
        } else if (!up.empty()) drawText(c, FONT_SM, x, r.y + r.h - 24, fitText(FONT_SM, up, w), theme::cyan);
    }

private:
    std::vector<int> players_;
    std::vector<std::string> fullTabs_;
};

// ======================================================================== action cards & notes
class HandScreen : public GridScreen {
public:
    HandScreen(const Game& g, int human) : GridScreen(g, human) {
        title_ = "Your cards";
        tabs_ = {"Action cards", "Promissory notes", "Relics", "Discards"};  // discard pile (0.30.0, owner)
        // 0.44.1 (owner: "I can't see my unplayed plot cards anywhere ... Same issue with my Axis orders"): a fifth tab
        // with the cards only some factions have
        if (human >= 0 && !factionCards().empty()) tabs_.push_back("Faction");
        cols_ = 2;
        cardH_ = 92;
        if (look::pc()) tabs_.clear();  // (the approved board: everything you hold on one table)
        rebuild();
    }

protected:
    std::vector<int> kindOf_;  // (the PC interface) which of the old lists each card belongs to: 0 action cards .. 4 the faction's
    void rebuild() override {
        if (!look::pc()) {
            collect();
            return;
        }
        std::vector<int> all;
        kindOf_.clear();
        for (int t : {0, 1, 2, 4, 3}) {
            tab_ = t;
            collect();
            all.insert(all.end(), items_.begin(), items_.end());
            kindOf_.insert(kindOf_.end(), items_.size(), t);
        }
        items_ = all;
        count_ = int(items_.size());
        tab_ = 0;
    }
    // the card as it is printed: false where the game has no face for it (a faction's own pieces)
    bool faceOf(int i, tfcards::Kind& k, tfcards::Face& f) const {
        const int id = items_[size_t(i)], t = kindOf_[size_t(i)];
        if (t == 0 || t == 3)
            return kActionCards[id].source == Source::TwilightsFall ? tfcards::tfFace(5, id, k, f) : tfcards::baseFace(tfcards::Deck::Action, id, k, f);
        if (t == 1) {
            const int n = id >= kSeen ? (id - kSeen) % 100 : id >= 10000 ? id - 10000 : id, owner = noteOwner(n);
            k = tfcards::Kind::Promissory;
            f = tfcards::Face();
            f.title = noteNameOf(g_, n);
            f.text = noteTextOf(g_, n);
            if (owner >= 0 && owner < g_.numPlayers) {
                f.origin = g_.players[size_t(owner)].faction;
                f.sub = "FROM " + std::string(owner == human_ ? "YOU" : factionShortName(g_.players[size_t(owner)].faction));
                for (char& ch : f.sub) ch = char(std::toupper(static_cast<unsigned char>(ch)));
            }
            return true;
        }
        if (t == 2) {
            if (id >= kEnigmatic) return tfcards::baseFace(tfcards::Deck::Explore, findExploreCard("ed"), k, f);
            if (id >= kFragmentBase) return tfcards::baseFace(tfcards::Deck::Explore, id - kFragmentBase, k, f);
            return tfcards::baseFace(tfcards::Deck::Relic, id, k, f);
        }
        return false;
    }
    std::string under(int i) const {  // the small line under a card
        const int id = items_[size_t(i)], t = kindOf_[size_t(i)];
        if (t == 1) {
            if (id >= kSeen) return "seen: " + playerName(g_, (id - kSeen) / 100);
            const int owner = noteOwner(id >= 10000 ? id - 10000 : id);
            return id >= 10000 ? "in play" : owner == human_ ? "yours to give" : "from " + playerName(g_, owner);
        }
        if (t == 2 && id < kFragmentBase && g_.players[size_t(human_)].relicExhausted(id)) return "exhausted";
        return "";
    }
    int layoutPc(int w) override {
        static const char* const kHead[5] = {"Action cards", "Promissory notes", "Relics and fragments", "Discards", "Your faction's cards"};
        static const char* const kIcon[5] = {"action_card", "promissory", "relic", "action_card", ""};
        at_.assign(size_t(count_), Rect{});
        const int cw = 74, ch = 104, gap = 7, headH = 20;
        int y = 0, x = 0, rowH = 0;
        for (int t : {0, 1, 2, 4, 3}) {
            std::vector<int> mine;
            for (int i = 0; i < count_; ++i)
                if (kindOf_[size_t(i)] == t) mine.push_back(i);
            const int n = int(mine.size());
            if (!n && t != 0) continue;
            const bool wide = t == 4;  // (tiles with words: plots, orders, the breakthrough)
            const int iw = wide ? (w - gap) / 2 : cw, ih = wide ? 84 : ch, lab = t == 1 || t == 2 ? 14 : 3;
            const int per = std::max(1, (w + gap) / (iw + gap)), need = std::max(118, n * (iw + gap) - gap);
            if (x > 0 && (x + 16 + need > w || wide)) y += rowH + 8, x = 0, rowH = 0;  // (short shelves stand side by side)
            if (x > 0) x += 16;
            const bool one = x > 0;
            std::string note;
            if (t == 0) note = std::to_string(g_.players[size_t(human_)].actionCards.size()) + " of " + std::to_string(actionCardLimit(g_, human_)) + " \xC2\xB7 played when their moment comes: the game asks you";
            if (t == 3) note = std::to_string(n) + " played or discarded, the latest first";
            if (t == 1 && !one) note = "yours are for giving away";
            if (t == 2 && !one) {
                const int charts = starChartCount(g_, human_);
                note = std::to_string(fragmentCount(g_, human_)) + " fragments: 3 of one type buy a relic" + (charts ? " \xC2\xB7 " + std::to_string(charts) + " star charts" : "");
            }
            heads_.push_back(Head{x, y, one ? need : w, kHead[t], note, 0, kIcon[t]});
            for (int k = 0; k < n; ++k)
                at_[size_t(mine[size_t(k)])] = Rect{x + k % per * (iw + gap), y + headH + k / per * (ih + lab + 6), iw, ih};
            const int rows = std::max(1, (n + per - 1) / per), h = headH + (n ? rows * (ih + lab + 6) - 6 : 18);
            rowH = std::max(rowH, h);
            if (rows > 1 || wide || x + need + 134 > w) y += rowH + 8, x = 0, rowH = 0;
            else x += need;
        }
        return y + rowH;
    }
    void drawCell(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        const int t = kindOf_[size_t(i)], id = items_[size_t(i)];
        tab_ = t;
        tfcards::Kind k;
        tfcards::Face f;
        if (t == 4) drawFactionCard(c, id, r, sel, now);
        else {
            Rect at = r;
            const bool ex = t == 2 && id < kFragmentBase && g_.players[size_t(human_)].relicExhausted(id);
            if (t == 2 && id < kFragmentBase && artcard::has(artcard::Kind::Relic, id)) {
                at = artcard::fit(artcard::Kind::Relic, r);
                artcard::draw(c, artcard::Kind::Relic, id, at, now, 255, 1, ex);
            } else if (faceOf(i, k, f)) at = cards::small(c, k, f, r, now, t == 3 || ex ? 170 : 255);
            if (sel) c.frameRect(at.x - 3, at.y - 3, at.w + 6, at.h + 6, mix(holo::tint(), rgb(255, 255, 255), 110), 2);
            const std::string u = under(i);
            if (!u.empty()) drawTextAligned(c, FONT_XS, r.x - 3, r.y + r.h + 2, r.w + 6, Align::Center, fitText(FONT_XS, u, r.w + 6), sel ? theme::text : theme::dim);
        }
        tab_ = 0;
    }
    void drawSide(Canvas& c, int i, Rect r) override {
        const int t = kindOf_[size_t(i)], id = items_[size_t(i)];
        tfcards::Kind k;
        tfcards::Face f;
        std::string use;
        int y = r.y;
        tab_ = t;
        if (t == 2 && id < kFragmentBase && artcard::has(artcard::Kind::Relic, id)) {
            const Rect at = artcard::fit(artcard::Kind::Relic, Rect{r.x, r.y, r.w, r.h - 74});
            const Rect top{at.x, r.y, at.w, at.h};
            const bool ok = artcard::draw(c, artcard::Kind::Relic, id, top, now_, 255, 2, g_.players[size_t(human_)].relicExhausted(id));
            y = top.y + top.h + 8;
            if (!ok) y = drawWrapped(c, FONT_XS, r.x, y, r.w, relicText(id), theme::text) + 3;
            use = std::string(g_.players[size_t(human_)].relicExhausted(id) ? "Exhausted until the status phase. " : "") + relicUse(id);
        } else if (faceOf(i, k, f)) {
            const Rect at = phaseui::drawFace(c, k, f, Rect{r.x, r.y, r.w, r.h - 74}, now_, true);
            y = at.y + at.h + 8;
            if (t == 3) use = "In the discard pile.";
            else if (t == 0) use = actionCardIsComponent(id) ? "Play it as your action: Component action, on your turn." : "When its moment comes, the game asks whether you want to play it.";
            else if (t == 1) use = keyText("Promissory notes change hands in deals (Negotiations) and through cards like Diplomatic Pressure.");
            else if (id >= kEnigmatic || kExploreCards[id - kFragmentBase].kind == ExploreKind::Chart) use = "Use it as your action: Component action, on your turn.";
            else use = "3 fragments of one type buy a relic: Component action, on your turn. Unknown ones count as any type.";
        } else {
            drawFactionDetail(c, id, r);
            tab_ = 0;
            return;
        }
        tab_ = 0;
        drawWrapped(c, FONT_SM, r.x, y, r.w, use, theme::dim, r.y + r.h);
    }
    void collect() {
        items_.clear();
        if (human_ < 0) {
            count_ = 0;
            return;
        }
        const Player& p = g_.players[human_];
        if (tab_ == 4) {
            items_ = factionCards();
        } else if (tab_ == 3) {  // the action card discard pile, newest first
            for (auto it = g_.actionDiscard.rbegin(); it != g_.actionDiscard.rend(); ++it) items_.push_back(*it);
        } else if (tab_ == 0)
            for (int16_t c : p.actionCards) items_.push_back(c);
        else if (tab_ == 1) {
            for (int16_t n : p.notes) items_.push_back(n);
            for (int16_t n : p.notesInPlay) items_.push_back(10000 + n);
            // M'aban (Naalu commander): the neighbours' promissory notes
            if (commanderUsable(g_, human_, "naalu"))
                for (int q = 0; q < g_.numPlayers; ++q)
                    if (q != human_ && !g_.players[q].eliminated && areNeighbours(g_, human_, q))
                        for (int16_t n : g_.players[q].notes) items_.push_back(kSeen + q * 100 + n);
        } else {
            for (int16_t r : p.relics) items_.push_back(r);
            for (int16_t f : p.fragments) items_.push_back(kFragmentBase + f);
            for (int k = 0; k < p.enigmatic; ++k) items_.push_back(kEnigmatic);
        }
        count_ = int(items_.size());
    }
    std::string header() const override {
        if (human_ < 0) return "";
        if (look::pc()) return "everything you hold";
        if (tab_ == 0)
            return std::to_string(g_.players[human_].actionCards.size()) + " of " + std::to_string(actionCardLimit(g_, human_)) +
                   " action cards. They are played when their timing comes up - the game asks you.";
        if (tab_ == 1) return "Your own notes are for giving away; notes from other players can be played.";
        if (tab_ == 4) return "Cards of your faction (and ones you bought from another faction), wherever they are now.";
        if (tab_ == 3)
            return std::to_string(g_.actionDiscard.size()) + " action card" + (g_.actionDiscard.size() == 1 ? "" : "s") +
                   " played or discarded so far, the latest first.";
        const Player& p = g_.players[human_];
        const int frags = fragmentCount(g_, human_), charts = starChartCount(g_, human_);
        return std::to_string(p.relics.size()) + " relic" + (p.relics.size() == 1 ? "" : "s") + " \xC2\xB7 " + std::to_string(frags) +
               " relic fragment" + (frags == 1 ? "" : "s") +
               (charts ? " \xC2\xB7 " + std::to_string(charts) + " Star Chart" + (charts == 1 ? "" : "s") : std::string()) +
               ". 3 fragments of one type (unknown ones count as any) buy a relic.";
    }
    const char* titleIcon() const override {
        return tab_ == 0 || tab_ == 3 ? "action_card" : tab_ == 1 ? "promissory" : tab_ == 4 ? nullptr : "relic";
    }
    std::string emptyText() const override {
        if (tab_ == 4) return "No faction cards.";
        if (tab_ == 0) return "No action cards. You draw one each status phase (Politics draws more).";
        if (tab_ == 3) return "No action cards have been discarded yet.";
        if (tab_ == 1) return "No promissory notes.";
        return "No relics or fragments yet. Exploring planets can turn up relic fragments.";
    }
    static constexpr int kFragmentBase = 30000, kEnigmatic = 40000, kSeen = 20000;
    // ---- the faction cards (0.44.1): plots (Firmament / Obsidian), Axis Orders, Olradin policies, Li-Zho traps,
    // ocean cards (Deepwrought) and the faction's breakthrough (Thunder's Edge)
    static constexpr int kPlotBase = 50000, kOrderBase = 51000, kPolicyBase = 52000, kTrapBase = 53000, kOceanBase = 54000,
                         kBreakthrough = 55000;
    std::vector<int> factionCards() const {
        std::vector<int> v;
        if (human_ < 0 || human_ >= g_.numPlayers) return v;
        const Player& p = g_.players[size_t(human_)];
        const bool te = (g_.modules & kModThundersEdge) != 0, ds = (g_.modules & kModDiscordant) != 0;
        if (te && (isFaction(g_, human_, "firmament") || isFaction(g_, human_, "obsidian")))
            for (int k = 0; k < kPlotCount; ++k) v.push_back(kPlotBase + k);
        if (ds) {
            const bool axis = isFaction(g_, human_, "axis");
            for (int i = 0; i < 8; ++i)
                if (axis || g_.dsOrders[i] == human_) v.push_back(kOrderBase + i);
            if (isFaction(g_, human_, "olradin"))
                for (int k = 0; k < 3; ++k) v.push_back(kPolicyBase + k);
            if (isFaction(g_, human_, "lizho"))
                for (int k = 0; k < 5; ++k) v.push_back(kTrapBase + k);
        }
        for (int k = 0; k < p.oceans; ++k) v.push_back(kOceanBase + k);
        if (breakthroughsOn(g_) && p.faction >= 0 && breakthroughOf(kFactions[size_t(p.faction)].key)) v.push_back(kBreakthrough);
        return v;
    }
    struct FCard {
        std::string name, kind, status, text, use;
        uint32_t col = 0;
        bool dim = false;
        int faction = -1;
    };
    std::string names(uint32_t bits) const {
        std::string out;
        for (int q = 0; q < g_.numPlayers; ++q)
            if ((bits >> q) & 1) out += (out.empty() ? "" : ", ") + playerName(g_, q);
        return out;
    }
    FCard factionCard(int id) const {
        FCard f;
        const Player& p = g_.players[size_t(human_)];
        f.faction = p.faction;
        if (id >= kBreakthrough) {
            const BreakthroughDef* b = breakthroughOf(kFactions[size_t(p.faction)].key);
            f.name = b ? b->name : "Breakthrough";
            f.kind = "BREAKTHROUGH";
            f.col = rgb(236, 196, 90);
            f.dim = !p.breakthrough || p.btExhausted;
            f.status = !p.breakthrough ? "Not gained yet" : p.btExhausted ? "Gained - exhausted until the status phase" : "Gained";
            f.text = b ? b->text : "";
            if (b && b->a != TechColor::None)
                f.use = std::string("Synergy (once gained): your ") + colorName(b->a) + " and " + colorName(b->b) +
                        " technologies stand in for each other as prerequisites.";
        } else if (id >= kOceanBase) {
            const int k = id - kOceanBase;
            f.name = "Ocean card";
            f.kind = "OCEANBOUND \xC2\xB7 1 resource or 1 influence";
            f.col = rgb(70, 150, 230);
            f.dim = k < p.oceansExhausted;
            f.status = f.dim ? "Exhausted - readied in the status phase" : "Ready to spend";
            f.text = "Spend it like a planet: 1 resource or 1 influence. The game offers it when you pay.";
        } else if (id >= kTrapBase) {
            const int k = id - kTrapBase, at = g_.dsTrap[k];
            f.name = trapName(k);
            f.kind = "TRAP";
            f.col = rgb(60, 170, 160);
            f.status = at >= 0 && at < int(g_.planets.size()) ? std::string("Set on ") + kPlanets[size_t(g_.planets[size_t(at)].def)].name + " (face down)"
                                                              : "In your reinforcements";
            f.text = trapText(k);
        } else if (id >= kPolicyBase) {
            static const char* kPlus[3] = {"Connect", "Preserve", "Empower"};
            static const char* kMinus[3] = {"Control", "Plunder", "Exploit"};
            static const char* kCard[3] = {"The People", "The Environment", "The Economy"};
            const int k = id - kPolicyBase;
            const bool minus = (p.dsPolicy >> k) & 1;
            f.name = std::string(kCard[k]) + ": " + (minus ? kMinus[k] : kPlus[k]);
            f.kind = minus ? "POLICY \xC2\xB7 - side" : "POLICY \xC2\xB7 + side";
            f.col = minus ? rgb(220, 90, 80) : rgb(90, 200, 120);
            f.status = minus ? "On its - side" : "On its + side";
            f.text = olradinPolicyText(k, minus);
        } else if (id >= kOrderBase) {
            const int i = id - kOrderBase, at = g_.dsOrders[i], ax = playerOfFaction(g_, "axis");
            const bool used = (g_.dsOrderEx >> i) & 1;
            f.name = axisOrderName(i);
            f.kind = "AXIS ORDER";
            f.col = rgb(200, 150, 80);
            if (ax >= 0) f.faction = g_.players[size_t(ax)].faction;
            f.dim = used || at < 0;
            if (human_ == ax)
                f.status = at < 0 ? "In your reinforcements - Military Industrial Complex buys it with commodities"
                           : at == human_ ? (used ? "Used - back to you at the status phase" : "In your play area - for sale in deals")
                                          : "Sold to " + playerName(g_, at) + (used ? " (used - comes back at the status phase)" : "");
            else
                f.status = used ? "Used - goes back to the Axis at the status phase" : "In your play area - bought from the Axis";
            f.text = axisOrderText(i);
        } else {
            const int k = id - kPlotBase;
            const bool in = (p.plotsIn >> k) & 1, obs = isFaction(g_, human_, "obsidian");
            f.name = plotName(k);
            f.kind = obs ? "PLOT \xC2\xB7 the Obsidian" : "PLOT \xC2\xB7 the Firmament";
            f.col = rgb(150, 90, 210);
            f.dim = !in;
            const std::string who = names(p.plotTok[size_t(k)]);
            f.status = !in ? "Not played yet - in your hand"
                       : obs ? "Revealed - puppets: " + (who.empty() ? std::string("nobody") : who)
                             : "In your play area, face down - " + (who.empty() ? std::string("no tokens") : who + "'s token");
            f.text = plotText(k);
            f.use = obs ? "Its puppets (the players whose control tokens are on it) suffer it."
                        : "Plots go face down with another player's control token (Plots Within Plots, Black Ops). Puppets of the Blade "
                          "reveals them all.";
        }
        return f;
    }
    void drawFactionCard(Canvas& c, int id, Rect r, bool sel, uint32_t now) const {
        if (id >= kBreakthrough && btcard::has(g_, human_)) {  // 0.44.3: the breakthrough card as printed
            btcard::draw(c, g_.players[size_t(human_)].faction, r, btcard::stateOf(g_, human_), sel, now);
            return;
        }
        const FCard f = factionCard(id);
        cardFrame(c, r, sel, f.col, now);
        int iw = 0;
        if (f.faction >= 0 && icons::available()) {
            drawFactionIcon(c, f.faction, r.x + r.w - 27, r.y + 5, 20, f.dim ? 120 : 255);
            iw = 24;
        }
        drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, f.name, r.w - 22 - iw), f.dim ? theme::dim : theme::text);
        drawText(c, FONT_XS, r.x + 14, r.y + 23, fitText(FONT_XS, f.status, r.w - 22), f.dim ? theme::faint : shade(f.col, 1.25f));
        drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22, f.text, theme::dim, r.y + r.h - 4);
    }
    void drawFactionDetail(Canvas& c, int id, Rect r) const {
        if (id >= kBreakthrough && btcard::has(g_, human_)) {
            btcard::drawLarge(c, g_, human_, human_, r, now_);
            return;
        }
        const FCard f = factionCard(id);
        const int x = r.x + 20, w = r.w - 40;
        detailFrame(c, r, f.col);
        int iw = 0;
        if (f.faction >= 0 && icons::available()) {
            drawFactionIcon(c, f.faction, r.x + r.w - 62, r.y + 18, 42);
            iw = 48;
        }
        const FontData* nf = &FONT_XL;  // (0.92.01: a narrow column - a long word ran into the emblem)
        for (const std::string& l : wrapText(FONT_XL, f.name, w - iw))
            if (textWidth(FONT_XL, l) > w - iw) nf = &FONT_LG;
        int y = drawWrapped(c, *nf, x, r.y + 20, w - iw, f.name, theme::text);
        drawText(c, FONT_SMB, x, y + 4, f.kind, shade(f.col, 1.3f));
        y += 26;
        y = drawWrapped(c, FONT_SM, x, y, w, f.status, f.dim ? theme::dim : theme::gold) + 10;
        drawWrapped(c, FONT_MD, x, y, w, f.text, theme::text);
        if (!f.use.empty()) {
            const int uh = int(wrapText(FONT_SM, f.use, w).size()) * FONT_SM.lineHeight;
            drawWrapped(c, FONT_SM, x, r.y + r.h - std::max(60, uh + 10), w, f.use, theme::dim);
        }
    }
    static const char* fragmentIcon(int card) {
        static const char* k[4] = {"cultural", "hazardous", "industrial", "frontier"};
        return card >= 0 && card < kExploreCardCount ? k[int(kExploreCards[card].type) & 3] : "frontier";
    }
    static uint32_t exploreColor(int card) {
        static const uint32_t k[4] = {rgb(70, 130, 220), rgb(210, 70, 60), rgb(70, 170, 90), rgb(150, 90, 200)};
        return card >= 0 && card < kExploreCardCount ? k[int(kExploreCards[card].type)] : theme::dim;
    }
    static const char* relicUse(int r) {
        const char* k = kRelics[r].key;
        if (!std::strcmp(k, "codex") || !std::strcmp(k, "stellarconverter") || !std::strcmp(k, "decrypted_cartoglyph") ||
            !std::strcmp(k, "throne_of_the_false_emperor"))
            return "Use it as your action: choose it from the action menu (Component action) on your turn.";
        if (!std::strcmp(k, "shard") || !std::strcmp(k, "obsidian") || !std::strcmp(k, "boon_of_the_cerulean_god") ||
            !std::strcmp(k, "starfall_array"))
            return "Always active while you hold it.";
        if (!std::strcmp(k, "e6-g0_network"))
            return "Always active: 2 more action cards. To draw one, choose it from the action menu on your turn (it doesn't use your action).";
        return "When its moment comes, the game asks whether you want to use it.";
    }
    void drawRelicCard(Canvas& c, int id, Rect r, bool sel, uint32_t now) {
        const Player& p = g_.players[human_];
        if (id >= kEnigmatic) {
            cardFrame(c, r, sel, exploreColor(findExploreCard("ed")), now);
            cornerIcon(c, r, "frontier", theme::text);
            drawText(c, FONT_SMB, r.x + 14, r.y + 6, "Enigmatic Device", theme::text);
            drawText(c, FONT_XS, r.x + 14, r.y + 23, "Frontier exploration \xC2\xB7 action", rgb(190, 150, 236));
            drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22, exploreText(findExploreCard("ed")), theme::dim, r.y + r.h - 4);
        } else if (id >= kFragmentBase && kExploreCards[id - kFragmentBase].kind == ExploreKind::Chart) {  // Uncharted Space
            const int f = id - kFragmentBase;
            cardFrame(c, r, sel, exploreColor(f), now);
            int iw = cornerIcon(c, r, fragmentIcon(f), theme::text);
            drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, kExploreCards[f].name, r.w - 22 - iw), theme::text);
            drawText(c, FONT_XS, r.x + 14, r.y + 23, "Star Chart \xC2\xB7 can be traded", shade(exploreColor(f), 1.4f));
            drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22,
                        "Purge 2 for a new system at the edge of the board. You have " + std::to_string(starChartCount(g_, human_)) + ".",
                        theme::dim, r.y + r.h - 4);
        } else if (id >= kFragmentBase) {
            int f = id - kFragmentBase;
            cardFrame(c, r, sel, exploreColor(f), now);
            int iw = cornerIcon(c, r, fragmentIcon(f), theme::text);
            drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, kExploreCards[f].name, r.w - 22 - iw), theme::text);
            std::string t = kExploreCards[f].type == ExploreType::Frontier ? "Unknown - counts as any type"
                                                                           : capitalize(exploreTypeName(kExploreCards[f].type)) + " fragment";
            drawText(c, FONT_XS, r.x + 14, r.y + 23, t, shade(exploreColor(f), 1.4f));
            int same = relicFragments(g_, human_, kExploreCards[f].type == ExploreType::Frontier ? -1 : int(kExploreCards[f].type));
            drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22,
                        "Purge 3 of a type to gain a relic. You can count " + std::to_string(same) + " for this type.", theme::dim,
                        r.y + r.h - 4);
        } else if (artcard::has(artcard::Kind::Relic, id)) {  // (0.89.93) Mobius's card: its picture beside the name and text
            bool ex = p.relicExhausted(id);
            cardFrame(c, r, sel, rgb(222, 180, 70), now);
            const Rect pic{r.x + 12, r.y + 6, std::min(118, r.w / 3), r.h - 12};
            artcard::picture(c, artcard::Kind::Relic, id, pic, now, 255, ex);
            c.frameRect(pic.x, pic.y, pic.w, pic.h, rgb(200, 190, 60), 1, ex ? 110 : 220);
            const int tx = pic.x + pic.w + 8, tw = r.x + r.w - 8 - tx;
            drawText(c, FONT_SMB, tx, r.y + 6, fitText(FONT_SMB, kRelics[id].name, tw), ex ? theme::dim : theme::text);
            drawText(c, FONT_XS, tx, r.y + 23, ex ? "Relic \xC2\xB7 exhausted" : "Relic", ex ? theme::faint : theme::gold);
            drawWrapped(c, FONT_XS, tx, r.y + 39, tw, relicText(id), theme::dim, r.y + r.h - 4);
        } else {
            bool ex = p.relicExhausted(id);
            cardFrame(c, r, sel, rgb(222, 180, 70), now);
            int iw = cornerIcon(c, r, "relic", theme::text);
            drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, kRelics[id].name, r.w - 22 - iw), ex ? theme::dim : theme::text);
            drawText(c, FONT_XS, r.x + 14, r.y + 23, ex ? "Relic \xC2\xB7 exhausted until the status phase" : "Relic",
                     ex ? theme::faint : theme::gold);
            drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22, relicText(id), theme::dim, r.y + r.h - 4);
        }
    }
    void drawRelicDetail(Canvas& c, int id, Rect r) {
        int x = r.x + 20, w = r.w - 40, y = r.y + 20;
        const Player& p = g_.players[human_];
        std::string name, kind, text, use;
        const char* ic = "relic";
        uint32_t col;
        if (id >= kEnigmatic) {
            int e = findExploreCard("ed");
            col = exploreColor(e);
            ic = "frontier";
            name = "Enigmatic Device";
            kind = "FRONTIER EXPLORATION CARD";
            text = exploreText(e);
            use = "Use it as your action: choose it from the action menu (Component action) on your turn.";
        } else if (id >= kFragmentBase && kExploreCards[id - kFragmentBase].kind == ExploreKind::Chart) {
            const int f = id - kFragmentBase;
            col = exploreColor(f);
            ic = fragmentIcon(f);
            name = kExploreCards[f].name;
            kind = std::string("STAR CHART \xC2\xB7 ") + capitalize(exploreTypeName(kExploreCards[f].type)) + " exploration (Uncharted Space)";
            text = exploreText(f);
            use = "With 2 of them, choose \"Star Charts\" from the action menu (Component action). They can be traded in a deal.";
        } else if (id >= kFragmentBase) {
            int f = id - kFragmentBase;
            col = exploreColor(f);
            ic = fragmentIcon(f);
            name = kExploreCards[f].name;
            kind = std::string("RELIC FRAGMENT \xC2\xB7 ") +
                   (kExploreCards[f].type == ExploreType::Frontier ? "unknown (counts as any type)" : capitalize(exploreTypeName(kExploreCards[f].type)));
            text = "As your action, purge 3 relic fragments of the same type to gain the top card of the relic deck. Unknown "
                   "fragments can stand in for any type.";
            use = "When you have enough, choose \"Relic fragments\" from the action menu (Component action).";
        } else {
            col = rgb(222, 180, 70);
            name = kRelics[id].name;
            kind = p.relicExhausted(id) ? "RELIC \xC2\xB7 exhausted until the status phase" : "RELIC \xC2\xB7 ready";
            text = relicText(id);
            use = relicUse(id);
        }
        detailFrame(c, r, col);
        if (id < kFragmentBase && artcard::has(artcard::Kind::Relic, id)) {  // (0.89.93) Mobius's card on the left, words on it
            const Rect cr = artcard::fit(artcard::Kind::Relic, Rect{r.x + 16, r.y + 16, 258, r.h - 32});
            const bool ex = p.relicExhausted(id);
            const bool fits = artcard::draw(c, artcard::Kind::Relic, id, cr, now_, 255, 2, ex);
            const int tx = cr.x + cr.w + 18, tw = r.x + r.w - 18 - tx;
            int ty = drawWrapped(c, FONT_LG, tx, r.y + 22, tw, name, theme::text);
            ty = drawWrapped(c, FONT_SMB, tx, ty + 4, tw, kind, ex ? theme::dim : shade(col, 1.3f)) + 12;
            if (!fits) ty = drawWrapped(c, FONT_SM, tx, ty, tw, text, theme::text) + 10;
            drawWrapped(c, FONT_SM, tx, ty, tw, use, theme::dim);
            return;
        }
        if (icons::draw(c, ic, r.x + r.w - 62, r.y + 18, 42)) w -= 48;
        y = drawWrapped(c, FONT_XL, x, y, w, name, theme::text);
        w = r.w - 40;
        drawText(c, FONT_SMB, x, y + 4, kind, shade(col, 1.3f));
        y += 30;
        drawWrapped(c, FONT_MD, x, y, w, text, theme::text);
        drawWrapped(c, FONT_SM, x, r.y + r.h - 60, w, use, theme::dim);
    }
    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        int id = items_[i];
        if (tab_ == 4) {
            drawFactionCard(c, id, r, sel, now);
        } else if (tab_ == 2) {
            drawRelicCard(c, id, r, sel, now);
        } else if (tab_ == 0 || tab_ == 3) {
            cardFrame(c, r, sel, rgb(200, 70, 60), now);
            int iw = cornerIcon(c, r, "action_card", rgb(240, 160, 140), 18);
            drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, kActionCards[id].name, r.w - 22 - iw), theme::text);
            drawText(c, FONT_XS, r.x + 14, r.y + 23, fitText(FONT_XS, actionCardWhen(id), r.w - 22), rgb(240, 160, 140));
            drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22, actionCardText(id), theme::dim, r.y + r.h - 4);
        } else {
            const bool seen = id >= kSeen;
            bool inPlay = !seen && id >= 10000;
            int n = seen ? (id - kSeen) % 100 : inPlay ? id - 10000 : id;
            int owner = noteOwner(n);
            cardFrame(c, r, sel, pcol(g_, owner), now);
            int iw = 0;
            if (owner >= 0 && icons::available()) {
                drawFactionIcon(c, g_.players[owner].faction, r.x + r.w - 27, r.y + 5, 20);
                iw = 24;
            }
            drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, noteNameOf(g_, n), r.w - 22 - iw), theme::text);
            std::string who = seen ? "Held by " + playerName(g_, (id - kSeen) / 100) + " (seen with M'aban)"
                              : owner == human_ ? "Yours - to give away" : "From " + playerName(g_, owner);
            if (inPlay) who += " (in play)";
            drawText(c, FONT_XS, r.x + 14, r.y + 23, who, pcolours::readable(pcol(g_, owner)));
            drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22, noteTextOf(g_, n), theme::dim, r.y + r.h - 4);
        }
    }
    void drawDetail(Canvas& c, int i, Rect r) override {
        if (look::pc()) {  // (the card itself, as large as the window)
            const int t = kindOf_[size_t(i)], card = items_[size_t(i)];
            tfcards::Kind k;
            tfcards::Face f;
            if (t == 2 && card < kFragmentBase && artcard::has(artcard::Kind::Relic, card)) {
                artcard::draw(c, artcard::Kind::Relic, card, artcard::fit(artcard::Kind::Relic, r), now_, 255, 2, false);
                return;
            }
            if (faceOf(i, k, f)) {
                phaseui::drawFace(c, k, f, r, now_);
                return;
            }
            tab_ = t;
        }
        struct Back {  // (tab_ says which list a card is from while it is drawn)
            int& t;
            ~Back() { if (look::pc()) t = 0; }
        } back{tab_};
        int id = items_[i];
        int x = r.x + 20, w = r.w - 40, y = r.y + 20;
        if (tab_ == 4) {
            drawFactionDetail(c, id, r);
        } else if (tab_ == 2) {
            drawRelicDetail(c, id, r);
        } else if (tab_ == 0 || tab_ == 3) {
            detailFrame(c, r, rgb(200, 70, 60));
            int iw = icons::draw(c, "action_card", r.x + r.w - 58, r.y + 18, 38, 255, rgb(240, 160, 140)) ? 46 : 0;
            y = drawWrapped(c, FONT_XL, x, y, w - iw, kActionCards[id].name, theme::text);
            drawText(c, FONT_SMB, x, y + 4, "ACTION CARD", rgb(240, 160, 140));
            y += 28;
            drawText(c, FONT_SMB, x, y, "When:", theme::gold);
            y = drawWrapped(c, FONT_MD, x + 60, y, w - 60, actionCardWhen(id), theme::text) + 10;
            drawText(c, FONT_SMB, x, y, "Effect:", theme::gold);
            y = drawWrapped(c, FONT_MD, x + 60, y, w - 60, actionCardText(id), theme::text) + 14;
            drawWrapped(c, FONT_SM, x, r.y + r.h - 60, w,
                        tab_ == 3 ? "In the discard pile."
                        : actionCardIsComponent(id) ? "Play it as your action: choose it from the action menu on your turn."
                                                    : "When this moment comes, the game asks whether you want to play it.",
                        theme::dim);
        } else {
            int n = id >= kSeen ? (id - kSeen) % 100 : id >= 10000 ? id - 10000 : id;
            detailFrame(c, r, pcol(g_, noteOwner(n)));
            int iw = 0;
            if (noteOwner(n) >= 0 && icons::available()) {
                drawFactionIcon(c, g_.players[noteOwner(n)].faction, r.x + r.w - 62, r.y + 18, 42);
                iw = 48;
            }
            y = drawWrapped(c, FONT_XL, x, y, w - iw, noteNameOf(g_, n), theme::text);
            drawText(c, FONT_SMB, x, y + 4, "PROMISSORY NOTE \xC2\xB7 " + playerName(g_, noteOwner(n)), pcolours::readable(pcol(g_, noteOwner(n))));
            y += 30;
            drawWrapped(c, FONT_MD, x, y, w, noteTextOf(g_, n), theme::text);
            drawWrapped(c, FONT_SM, x, r.y + r.h - 60, w,
                        keyText("Promissory notes change hands in deals (MENU, Negotiations) and through cards like Diplomatic Pressure."),
                        theme::dim);
        }
    }

private:
    std::vector<int> items_;
};

// ======================================================================== laws & agendas
class LawScreen : public GridScreen {
public:
    LawScreen(const Game& g, int human) : GridScreen(g, human) {
        title_ = "Laws";
        tabs_ = {"In play", "All agendas"};
        if (human >= 0 && commanderUsable(g, human, "naalu")) tabs_.push_back("M'aban");
        cols_ = 2;
        cardH_ = 92;
        rebuild();
    }

protected:
    void rebuild() override {
        items_.clear();
        if (tab_ == 0) {
            for (size_t i = 0; i < g_.laws.size(); ++i) items_.push_back(int(i));
        } else if (tab_ == 2) {  // M'aban: top and bottom of the agenda deck (top = back)
            if (!g_.agendaDeck.empty()) items_.push_back(g_.agendaDeck.back());
            if (g_.agendaDeck.size() > 1) items_.push_back(g_.agendaDeck.front());
        } else {
            // (0.81.0) the deck in play: Absol's Agendas replace the normal deck with the module
            const bool absol = (g_.modules & kModAbsol) != 0;
            for (int a = 0; a < kAgendaCount; ++a)
                if (agendaImplemented(a) && (kAgendas[a].source == Source::Monuments ? (g_.modules & kModMonuments) != 0  // (0.82.0)
                                                                                      : (kAgendas[a].source == Source::Absol) == absol)) {
                    if (absol && kAgendas[a].elect == Elect::None && std::strcmp(kAgendas[a].key, "absol_emergency1")) continue;  // (one Emergency Session)
                    items_.push_back(a);
                }
        }
        count_ = int(items_.size());
    }
    std::string header() const override {
        if (tab_ == 2) return "M'aban (your commander): the top and bottom cards of the agenda deck";
        if (tab_ == 1) return "Every agenda in the deck (" + std::to_string(g_.agendaDeck.size()) + " still to come)";
        if (!g_.custodiansRemoved) return "No agenda phase yet: it starts after someone removes the custodians token from Mecatol Rex.";
        return std::to_string(g_.laws.size()) + (g_.laws.size() == 1 ? " law in play" : " laws in play");
    }
    std::string emptyText() const override { return "No laws in play."; }
    const char* titleIcon() const override { return "agenda"; }
    int agendaOf(int i) const { return tab_ == 0 ? g_.laws[items_[i]].agenda : items_[i]; }
    // ---- the PC interface: the agenda cards themselves
    int layoutPc(int w) override {
        const int n = std::max(3, (w + 10) / 128), cw = (w - (n - 1) * 10) / n, ch = cw * 7 / 5, lab = tab_ == 0 ? 34 : 8;
        for (int i = 0; i < count_; ++i) at_.push_back(Rect{i % n * (cw + 10), i / n * (ch + lab) + 3, cw, ch});
        return (count_ + n - 1) / n * (ch + lab);
    }
    std::string stateOf(int i) const {  // who holds it, what it is on
        if (tab_ != 0) return tab_ == 2 ? (i == 0 ? "top of the deck (next)" : "bottom of the deck") : "";
        const Law& l = g_.laws[size_t(items_[size_t(i)])];
        const AgendaDef& d = kAgendas[l.agenda];
        std::string s;
        auto add = [&](const std::string& t) { s += (s.empty() ? "" : " \xC2\xB7 ") + t; };
        if (l.owner >= 0) add("held by " + playerName(g_, l.owner));
        else if (d.elect == Elect::Player && d.source == Source::Absol) add("in the common play area");
        if (l.target >= 0 && d.elect == Elect::ScoredSecret) add(kObjectives[l.target].name);
        if (l.target >= 0 && d.elect == Elect::UnitUpgrade) add(kTechs[l.target].name);
        if (l.target >= 0 && l.target < int(g_.planets.size()) && (d.elect == Elect::NonHome || d.elect == Elect::NonHomePlanet || d.elect == Elect::Planet))
            add(std::string("on ") + kPlanets[g_.planets[size_t(l.target)].def].name);
        if (d.elect == Elect::ForAgainst) add(l.against ? "Against" : "For");
        if (l.exhausted) add("exhausted");
        return s;
    }
    void drawCell(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        tfcards::Kind k;
        tfcards::Face f;
        Rect at = r;
        if (tfcards::baseFace(tfcards::Deck::Agenda, agendaOf(i), k, f)) at = cards::small(c, k, f, r, now, 255);
        if (sel) c.frameRect(at.x - 3, at.y - 3, at.w + 6, at.h + 6, mix(holo::tint(), rgb(255, 255, 255), 110), 2);
        const std::string st = stateOf(i);
        if (st.empty()) return;
        const int owner = tab_ == 0 ? g_.laws[size_t(items_[size_t(i)])].owner : -1;
        std::vector<std::string> ls = wrapText(FONT_XS, st, r.w - (owner >= 0 ? 17 : 0));
        if (owner >= 0) drawFactionIcon(c, g_.players[size_t(owner)].faction, r.x, r.y + r.h + 4, 14);
        for (size_t q = 0; q < ls.size() && q < 2; ++q)
            drawText(c, FONT_XS, r.x + (owner >= 0 ? 17 : 2), r.y + r.h + 4 + int(q) * 12, q == 1 && ls.size() > 2 ? fitText(FONT_XS, ls[q] + " ...", r.w - 17) : ls[q], sel ? theme::text : theme::dim);
    }
    void drawSide(Canvas& c, int i, Rect r) override {
        const int a = agendaOf(i);
        tfcards::Kind k;
        tfcards::Face f;
        int y = r.y;
        if (tfcards::baseFace(tfcards::Deck::Agenda, a, k, f)) {
            const Rect at = phaseui::drawFace(c, k, f, Rect{r.x, r.y, r.w, r.h - 60}, now_, true);
            y = at.y + at.h + 8;
        }
        const std::string st = stateOf(i);
        if (!st.empty()) y = drawWrapped(c, FONT_SMB, r.x, y, r.w, capitalize(st), theme::text, r.y + r.h) + 2;
        if (tab_ == 0) {
            const Law& l = g_.laws[size_t(items_[size_t(i)])];
            std::string toks;
            for (int q = 0; q < g_.numPlayers; ++q)
                if (l.tokens[size_t(q)]) toks += (toks.empty() ? "" : ", ") + playerName(g_, q) + (l.tokens[size_t(q)] > 1 ? " x" + std::to_string(l.tokens[size_t(q)]) : "");
            if (!toks.empty()) y = drawWrapped(c, FONT_XS, r.x, y, r.w, "Control tokens on it: " + toks + ".", theme::gold, r.y + r.h);
            if (l.against) y = drawWrapped(c, FONT_XS, r.x, y, r.w, "In play with its Against side: the custodians token is on it.", theme::gold, r.y + r.h);
        }
        if (kAgendas[a].source == Source::Absol) drawWrapped(c, FONT_XS, r.x, y, r.w, "Absol's Agendas (fan-made, by Absol197)", theme::faint, r.y + r.h);
        else if (kAgendas[a].source == Source::Monuments) drawWrapped(c, FONT_XS, r.x, y, r.w, "Monuments+", theme::faint, r.y + r.h);
    }
    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        int a = agendaOf(i);
        cardFrame(c, r, sel, kAgendas[a].law ? rgb(70, 120, 220) : rgb(110, 110, 150), now);
        int iw = cornerIcon(c, r, "agenda", rgb(150, 180, 240), 18);
        drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, kAgendas[a].name, r.w - 22 - iw), theme::text);
        std::string sub = kAgendas[a].law ? "Law" : "Directive";
        if (tab_ == 2) sub += i == 0 ? " \xC2\xB7 top of the deck (next)" : " \xC2\xB7 bottom of the deck";
        bool against = false;
        if (tab_ == 0) {
            const Law& l = g_.laws[items_[i]];
            against = l.against;
            if (l.owner >= 0) sub += " \xC2\xB7 held by " + playerName(g_, l.owner);
            else if (kAgendas[a].elect == Elect::Player && kAgendas[a].source == Source::Absol) sub += " \xC2\xB7 in the common play area";
            if (l.target >= 0 && kAgendas[a].elect == Elect::ScoredSecret) sub += std::string(" \xC2\xB7 ") + kObjectives[l.target].name;
            if (l.target >= 0 && kAgendas[a].elect == Elect::UnitUpgrade) sub += std::string(" \xC2\xB7 ") + kTechs[l.target].name;
            // (0.82.0) a law attached to a planet (Cathedral of Ixth; Absol's planet laws)
            if (l.target >= 0 && l.target < int(g_.planets.size()) &&
                (kAgendas[a].elect == Elect::NonHome || kAgendas[a].elect == Elect::NonHomePlanet || kAgendas[a].elect == Elect::Planet))
                sub += std::string(" \xC2\xB7 on ") + kPlanets[g_.planets[size_t(l.target)].def].name;
            if (l.against) sub += " \xC2\xB7 Against side, the custodians token on it";
            if (l.exhausted) sub += " \xC2\xB7 exhausted";
            std::string toks;  // (0.81.0) control tokens on the card
            for (int q = 0; q < g_.numPlayers; ++q)
                if (l.tokens[size_t(q)]) toks += (toks.empty() ? "" : ", ") + playerName(g_, q) + (l.tokens[size_t(q)] > 1 ? " x" + std::to_string(l.tokens[size_t(q)]) : "");
            if (!toks.empty()) sub += " \xC2\xB7 tokens: " + toks;
        } else if (kAgendas[a].source == Source::Absol) {
            sub += " \xC2\xB7 Absol's Agendas";
        } else if (kAgendas[a].source == Source::Monuments) {
            sub += " \xC2\xB7 Monuments+";
        }
        drawText(c, FONT_XS, r.x + 14, r.y + 23, fitText(FONT_XS, sub, r.w - 22), rgb(150, 180, 240));
        drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22, agendaText(a, against), theme::dim, r.y + r.h - 4);
    }
    void drawDetail(Canvas& c, int i, Rect r) override {
        int a = agendaOf(i);
        if (look::pc()) {  // (the card itself, as large as the window)
            tfcards::Kind k;
            tfcards::Face f;
            if (tfcards::baseFace(tfcards::Deck::Agenda, a, k, f)) {
                phaseui::drawFace(c, k, f, r, now_);
                return;
            }
        }
        detailFrame(c, r, kAgendas[a].law ? rgb(70, 120, 220) : rgb(110, 110, 150));
        int x = r.x + 20, w = r.w - 40, y = r.y + 20;
        int iw = icons::draw(c, "agenda", r.x + r.w - 60, r.y + 18, 40, 255, rgb(150, 180, 240)) ? 48 : 0;
        y = drawWrapped(c, FONT_XL, x, y, w - iw, kAgendas[a].name, theme::text);
        static const char* kElect[] = {"For / Against", "Elect a player", "Elect a planet", "Elect a non-home planet (not Mecatol Rex)",
                                       "Elect a law", "Elect a scored secret objective", "Elect a strategy card", "Covert",
                                       "Elect a non-home planet", "Elect an owned non-faction unit upgrade technology", "Not voted on"};
        drawText(c, FONT_SMB, x, y + 4, std::string(kAgendas[a].law ? "LAW" : "DIRECTIVE") + " \xC2\xB7 " + kElect[int(kAgendas[a].elect)],
                 rgb(150, 180, 240));
        y += 30;
        bool fa = kAgendas[a].elect == Elect::ForAgainst;
        drawText(c, FONT_SMB, x, y, fa ? "For:" : "Outcome:", theme::gold);
        y = drawWrapped(c, FONT_MD, x + 80, y, w - 80, agendaText(a, false), theme::text) + 10;
        if (fa) {
            drawText(c, FONT_SMB, x, y, "Against:", theme::gold);
            y = drawWrapped(c, FONT_MD, x + 80, y, w - 80, agendaText(a, true), theme::text) + 10;
        }
        if (tab_ == 0) {
            const Law& l = g_.laws[items_[i]];
            if (l.owner >= 0) drawText(c, FONT_SMB, x, r.y + r.h - 40, "Held by " + playerName(g_, l.owner), pcolours::readable(pcol(g_, l.owner)));
            // (0.81.0, Absol's Agendas) control tokens on the card, the Against side in play, exhausted
            std::string toks;
            for (int q = 0; q < g_.numPlayers; ++q)
                if (l.tokens[size_t(q)]) toks += (toks.empty() ? "" : ", ") + playerName(g_, q) + (l.tokens[size_t(q)] > 1 ? " x" + std::to_string(l.tokens[size_t(q)]) : "");
            std::string extra = toks.empty() ? "" : "Control tokens on it: " + toks + ".";
            if (l.against) extra += std::string(extra.empty() ? "" : " ") + "In play with its Against side: the custodians token is on it.";
            if (l.exhausted) extra += std::string(extra.empty() ? "" : " ") + "Exhausted until the status phase.";
            if (!extra.empty()) drawWrapped(c, FONT_SM, x, r.y + r.h - 22 - (l.owner >= 0 ? 34 : 0), w, extra, theme::gold);
        }
        if (kAgendas[a].source == Source::Absol)
            drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 16, r.w - 14, Align::Right, "Absol's Agendas (fan-made, by Absol197)", theme::faint);
    }

private:
    std::vector<int> items_;
};

// ======================================================================== faction cards
// Faction abilities, leaders, faction notes, special units and faction
// technologies of one player, with their full text (opened from the faction sheet).
class FactionCards : public GridScreen {
public:
    FactionCards(const Game& g, int human, int who) : GridScreen(g, human), who_(who) {
        title_ = std::string(factionShortName(g.players[who].faction)) + " - abilities and leaders";
        titleFaction_ = g.players[who].faction;
        cols_ = 2;
        cardH_ = 96;
        rebuild();
    }

protected:
    enum { kAbility = 0, kLeader = 100, kNote = 200, kUnit = 1000, kTech = 2000 };
    void rebuild() override {
        items_.clear();
        const Player& pl = g_.players[who_];
        const FactionInfo& fi = kFactionInfo[pl.faction];
        for (int i = 0; i < 3; ++i)
            if (fi.abilities[i]) items_.push_back(kAbility + i);
        for (size_t i = 0; i < pl.leaders.size(); ++i) items_.push_back(kLeader + int(i));
        for (int t : {kNoteFaction, kNoteFaction2, kNoteFaction3, kNoteFaction4})
            if (*factionNoteName(pl.faction, t)) items_.push_back(kNote + t);
        for (int u : kFactions[pl.faction].units)
            if (u >= 0 && *unitAbilityText(u)) items_.push_back(kUnit + u);
        for (int16_t t : kFactions[pl.faction].factionTechs)
            if (t >= 0) items_.push_back(kTech + t);
        count_ = int(items_.size());
    }
    std::string header() const override {
        const Player& pl = g_.players[who_];
        return factionImplemented(pl.faction) ? std::string(kFactions[pl.faction].name) + keyText(" \xC2\xB7 press A to read a card")
                                              : std::string(kFactions[pl.faction].name) +
                                                    " \xC2\xB7 these abilities aren't active yet (a later update adds them)";
    }
    struct Info {
        std::string title, kind, text, extra;
        uint32_t stripe;
        bool dim = false;
    };
    Info info(int id) const {
        const Player& pl = g_.players[who_];
        const bool on = factionImplemented(pl.faction);
        const uint32_t col = pcol(g_, who_);
        Info r;
        if (id >= kTech) {
            int t = id - kTech;
            r.title = kTechs[t].name;
            r.kind = std::string(kTechs[t].unitUpgrade ? "Unit upgrade" : "Faction technology") + (pl.hasTech(t) ? " \xC2\xB7 owned" : "");
            r.text = techSummary(t);
            if (kTechs[t].unitUpgrade)  // the upgraded unit's own ability text, if it has one
                for (int u = 0; u < kUnitCount; ++u)
                    if (kUnits[u].tech == t && *unitAbilityText(u)) r.text = std::string(kUnits[u].name) + ": " + unitAbilityText(u);
            r.stripe = techColor(t);
            r.dim = !pl.hasTech(t);
            if (!techImplemented(t) && !kTechs[t].unitUpgrade) r.extra = "Not active yet.";
            // Valefar Assimilator: which technology its token is on
            int on2 = !std::strcmp(kTechs[t].key, "vax") ? pl.assimX : !std::strcmp(kTechs[t].key, "vay") ? pl.assimY : -1;
            if (on2 >= 0) r.extra = std::string("Token on ") + kTechs[on2].name + ": " + techSummary(on2);
        } else if (id >= kUnit) {
            int u = id - kUnit;
            r.title = kUnits[u].name;
            r.kind = std::string("Special unit \xC2\xB7 ") + unitTypeName(kUnits[u].type);
            r.text = unitAbilityText(u);
            r.stripe = theme::cyan;
            if (!on) r.extra = "Not active yet.";
        } else if (id >= kNote) {
            int t = id - kNote;
            r.title = factionNoteName(pl.faction, t);
            r.kind = "Faction promissory note";
            r.text = on ? factionNoteText(pl.faction, t) : "";
            r.stripe = col;
            if (!on) r.extra = "Not active yet.";
        } else if (id >= kLeader) {
            static const char* kType[3] = {"Agent", "Commander", "Hero"};
            const LeaderState& ls = pl.leaders[id - kLeader];
            const LeaderDef& L = kLeaders[ls.leader];
            r.title = L.name;
            const char* st = "";
            switch (ls.status) {
                case kLocked: st = "locked"; break;
                case kReady: st = L.type == kAgent ? "ready" : "unlocked"; break;
                case kExhausted: st = L.type == kHero ? "in play" : "exhausted"; break;
                case kPurged: {
                    // (the Titans review, fixes 27) Ul the Progenitor is attached to Elysium, not purged
                    bool ul = false;
                    for (const PlanetState& q : g_.planets) ul = ul || q.ulHero;
                    st = ul && !std::strcmp(L.key, "titanshero") ? "attached to Elysium" : "purged";
                    break;
                }
            }
            r.kind = std::string(kType[L.type]) + " \xC2\xB7 " + st;
            r.text = on ? leaderText(ls.leader) : "";
            if (on && ls.status == kLocked) r.extra = std::string("Unlock: ") + leaderUnlock(ls.leader);
            if (!on) r.extra = "Not active yet.";
            r.stripe = rgb(170, 120, 220);
            r.dim = ls.status == kLocked || ls.status == kPurged;
        } else {
            r.title = kFactionInfo[pl.faction].abilities[id];
            r.kind = "Faction ability";
            r.text = abilityText(pl.faction, id);
            r.stripe = theme::gold;
            if (!on) {
                r.text.clear();
                r.extra = "Not active yet.";
            }
        }
        return r;
    }
    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        Info in = info(items_[i]);
        cardFrame(c, r, sel, in.stripe, now);
        drawText(c, FONT_SMB, r.x + 14, r.y + 6, fitText(FONT_SMB, in.title, r.w - 22), in.dim ? theme::dim : theme::text);
        drawText(c, FONT_XS, r.x + 14, r.y + 23, fitText(FONT_XS, in.kind, r.w - 22), shade(in.stripe, 1.2f));
        int y = drawWrapped(c, FONT_XS, r.x + 14, r.y + 39, r.w - 22, in.text, theme::dim, r.y + r.h - 16);
        if (!in.extra.empty()) drawText(c, FONT_XS, r.x + 14, std::min(y, r.y + r.h - 16), fitText(FONT_XS, in.extra, r.w - 22), theme::faint);
    }
    void drawDetail(Canvas& c, int i, Rect r) override {
        Info in = info(items_[i]);
        detailFrame(c, r, in.stripe);
        int x = r.x + 20, w = r.w - 40, y = r.y + 20;
        y = drawWrapped(c, FONT_XL, x, y, w, in.title, theme::text);
        drawText(c, FONT_SMB, x, y + 4, in.kind, shade(in.stripe, 1.3f));
        y += 30;
        y = drawWrapped(c, FONT_MD, x, y, w, in.text, theme::text) + 10;
        if (!in.extra.empty()) drawWrapped(c, FONT_SM, x, y, w, in.extra, theme::dim);
    }

private:
    int who_;
    std::vector<int> items_;
};

// ======================================================================== faction sheet
}  // namespace

// (0.90.02, owner 2026-11-29 22:24 "Captured units are not showing at the faction sheet play area in twilights fall") a player's
// captured units, by whose they were: "Radiant Aur: 1 dreadnought" ... and "Tokens: 2 infantry" (fighters / ground forces are
// tokens, LRR 17.3). `shortNames`: the factions' short names (the narrow panels)
std::vector<std::string> capturedLines(const Game& g, int p, bool shortNames) {
    std::vector<std::string> out;
    if (p < 0 || p >= g.numPlayers) return out;
    const Player& pl = g.players[size_t(p)];
    std::vector<int> owners;
    for (int16_t x : pl.captured)
        if (std::find(owners.begin(), owners.end(), x / 16) == owners.end()) owners.push_back(x / 16);
    std::sort(owners.begin(), owners.end());  // (the tokens - owner 15 - last)
    for (int o : owners) {
        int n[kUnitTypes] = {};
        for (int16_t x : pl.captured)
            if (x / 16 == o) ++n[x % 16];
        std::string s;
        for (int t = 0; t < kUnitTypes; ++t)
            if (n[t]) s += (s.empty() ? "" : ", ") + std::to_string(n[t]) + " " + unitTypeName(UnitType(t), n[t] > 1);
        std::string who = o == kCapturedToken ? std::string("Tokens")
                          : o == p             ? std::string("Your own")
                          : o >= 0 && o < g.numPlayers && g.players[size_t(o)].faction >= 0
                              ? std::string(shortNames ? factionShortName(g.players[size_t(o)].faction) : kFactions[g.players[size_t(o)].faction].name)
                              : playerName(g, o);
        out.push_back(who + ": " + s);
    }
    return out;
}

// (0.88.2) the faction's own pieces in one line - captured units, plots, debt tokens, ... (the faction sheet, the faction overview)
void factionSpecialLine(const Game& g_, int p, int human_, std::string& special, std::string& value) {
    special.clear();
    value.clear();
    if (p < 0 || p >= g_.numPlayers) return;
    const Player& pl = g_.players[size_t(p)];
        if (tfOn(g_)) {  // (0.90.02) Twilight's Fall: anyone can capture (the Ravenous Genome, Amalgamation, Vortexer, ...)
            if (pl.captured.empty()) return;
            special = "Captured units";
            int n[kUnitTypes] = {};
            for (int16_t x : pl.captured) ++n[x % 16];
            for (int t = 0; t < kUnitTypes; ++t)
                if (n[t]) value += (value.empty() ? "" : ", ") + std::to_string(n[t]) + " " + (look::pc() ? unitTypeName(UnitType(t), n[t] > 1) : unitTypeShort(UnitType(t)));
        } else if (isFaction(g_, p, "cabal")) {
            special = "Captured units";
            int n[kUnitTypes] = {};
            for (int16_t x : pl.captured) ++n[x % 16];
            for (int t = 0; t < kUnitTypes; ++t)
                if (n[t]) value += (value.empty() ? "" : ", ") + std::to_string(n[t]) + " " + (look::pc() ? unitTypeName(UnitType(t), n[t] > 1) : unitTypeShort(UnitType(t)));
            if (value.empty()) value = "none";
        } else if (isFaction(g_, p, "titans")) {
            int n = 0;
            for (const PlanetState& ps : g_.planets)
                if (ps.sleeper) ++n;
            special = "Sleeper tokens";
            value = std::to_string(n) + " of 5 on planets";
        } else if (isFaction(g_, p, "nomad")) {
            special = "On Artuno";
            value = std::to_string(pl.agentTG) + " trade goods";
        } else if (isFaction(g_, p, "keleres") && pl.tribunii >= 0) {
            special = "The Tribunii";
            value = std::string(factionShortName(pl.tribunii)) + " home";
        } else if (isFaction(g_, p, "mahact")) {
            special = "Edict tokens";
            for (int q = 0; q < g_.numPlayers; ++q)
                if ((pl.edict >> q) & 1) value += (value.empty() ? "" : ", ") + playerName(g_, q);
            if (value.empty()) value = "none";
        } else if (isFaction(g_, p, "deepwrought")) {  // Thunder's Edge factions (0.35.0)
            special = "Ocean cards";
            value = std::to_string(pl.oceans) + " (" + std::to_string(pl.oceans - pl.oceansExhausted) + " ready)";
        } else if (isFaction(g_, p, "bastion")) {
            special = "Galvanized";
            value = std::to_string(galvanizedOnBoard(g_, p)) + " units";
        } else if (isFaction(g_, p, "crimson") && !pl.phantom.empty()) {
            special = "Homesick Phantom";
            value = std::to_string(pl.phantom.ships()) + " ships waiting";
        } else if (isFaction(g_, p, "firmament") || isFaction(g_, p, "obsidian")) {
            // plots: named once the Obsidian reveal them (or to their own player); tokens are public
            const bool open = isFaction(g_, p, "obsidian") || p == human_;
            special = "Plots";
            for (int k = 0; k < kPlotCount; ++k) {
                if (!((pl.plotsIn >> k) & 1)) continue;
                std::string who;
                for (int q = 0; q < g_.numPlayers; ++q)
                    if ((pl.plotTok[size_t(k)] >> q) & 1) who += (who.empty() ? "" : "+") + playerName(g_, q);
                value += (value.empty() ? "" : ", ") + (open ? std::string(plotName(k)) : std::string("?")) + ": " + (who.empty() ? "-" : who);
            }
            if (value.empty()) value = "none";
            if (pl.sowing) value += " \xC2\xB7 " + std::to_string(pl.sowing) + " TG on the card";
        } else if (isFaction(g_, p, "bentor")) {  // Discordant Stars batch 3 (0.39.0)
            special = "Fragment tokens";
            static const char* kKind[4] = {"cultural", "hazardous", "industrial", "unknown"};
            for (int k = 0; k < 4; ++k)
                if ((pl.dsFrags >> k) & 1) value += (value.empty() ? "" : ", ") + std::string(kKind[k]);
            if (value.empty()) value = "none yet";
        } else if (isFaction(g_, p, "augers")) {
            special = "Faction sheet";  // (Oracle AI: only its own player may look at it)
            bool sees = p == human_;  // (or Read the Fates face up in front of the human player)
            if (human_ >= 0 && human_ < g_.numPlayers) {
                const auto& v = g_.players[size_t(human_)].notesInPlay;
                sees = sees || std::find(v.begin(), v.end(), makeNote(p, kNoteFaction)) != v.end();
            }
            value = pl.dsSheet < 0 ? std::string("no objective") : sees ? std::string(kObjectives[pl.dsSheet].name) + " (next)" : std::string("1 objective, face down");
        } else if (isFaction(g_, p, "kjalengard")) {
            special = "Glory tokens";
            value = std::to_string(g_.dsGlory.size()) + "/3 \xC2\xB7 " + std::to_string(pl.captured.size()) + " captured";
            if (breakthroughIs(g_, p, "kjalengard") && !g_.dsGlory.empty())  // Bannerhalls (0.43.0)
                value += " \xC2\xB7 Bannerhalls " + std::to_string(oceansReady(g_, p)) + "/" + std::to_string(oceanCards(g_, p)) + " ready";
        } else if (isFaction(g_, p, "gledge")) {
            special = "Core tokens";
            value = std::to_string(g_.dsCores.size()) + " of 3 placed";
        } else if (isFaction(g_, p, "kollecc")) {  // Discordant Stars batch 4 (0.40.0)
            special = "Cloaked units";
            int ships = 0, gf = 0;
            for (int16_t x : pl.captured)
                if (x / 16 == p) (isGroundForce(UnitType(x % 16)) ? gf : ships) += 1;
            value = std::to_string(ships) + " ships, " + std::to_string(gf) + " ground forces";
        } else if (isFaction(g_, p, "vaden")) {
            special = "Debt tokens";
            for (int q = 0; q < g_.numPlayers; ++q)
                if (q != p && g_.dsDebt[q] > 0) {  // (3 letters of the faction key, capitalised: the full names don't fit)
                    std::string k = std::string(kFactions[g_.players[size_t(q)].faction].key).substr(0, 3);
                    if (!k.empty()) k[0] = char(std::toupper(static_cast<unsigned char>(k[0])));
                    value += (value.empty() ? "" : ", ") + k + " " + std::to_string(g_.dsDebt[q]);
                }
            if (value.empty()) value = "none";
        } else if (brQhet(g_, p)) {  // (0.87.0) Data Recovery
            special = "Control tokens";
            for (int q = 0; q < g_.numPlayers; ++q)
                if (q != p && qhetTokensOf(g_, p, q) > 0) {
                    std::string k = std::string(kFactions[g_.players[size_t(q)].faction].key).substr(0, 3);
                    if (!k.empty()) k[0] = char(std::toupper(static_cast<unsigned char>(k[0])));
                    value += (value.empty() ? "" : ", ") + k + " " + std::to_string(qhetTokensOf(g_, p, q));
                }
            if (value.empty()) value = "none";
        } else if (brUydai(g_, p)) {  // (0.88.0) Prescience, The Starlit Path
            special = "Path tokens";
            value = std::to_string(pl.pathTokens) + "/" + std::to_string(kPathTokenMax) + " \xC2\xB7 plan: " +
                    (pl.uydaiMust > 0 ? std::string(uydaiPlanName(pl.uydaiMust)) + " (following)"
                     : pl.uydaiPlan <= 0 ? std::string("none")
                     : p == human_ ? std::string(uydaiPlanName(pl.uydaiPlan)) : std::string("face down"));
        } else if (isFaction(g_, p, "olradin")) {
            special = "Policies";
            value = std::string((pl.dsPolicy & 1) ? "Control" : "Connect") + ", " + ((pl.dsPolicy & 2) ? "Plunder" : "Preserve") + ", " +
                    ((pl.dsPolicy & 4) ? "Exploit" : "Empower");
        } else if (isFaction(g_, p, "mykomentori")) {  // Discordant Stars batch 5 (0.41.0)
            special = "Omen dice";
            for (int8_t o : pl.dsOmen)
                if (o > 0) value += (value.empty() ? "" : " ") + std::to_string(o);
            if (value.empty()) value = "none left";
            if (pl.dsMykoMechs) value += " \xC2\xB7 " + std::to_string(pl.dsMykoMechs) + " mech on the card";
            if (!g_.dsSoulCage.empty()) value += " \xC2\xB7 " + std::to_string(g_.dsSoulCage.size()) + " hero bound";
        } else if (isFaction(g_, p, "axis")) {
            special = "Axis Orders";
            int mine = 0, sold = 0, left = 0;
            for (int8_t h : g_.dsOrders) (h < 0 ? left : h == p ? mine : sold) += 1;
            value = std::to_string(mine) + " for sale, " + std::to_string(sold) + " sold, " + std::to_string(left) + " left";
        } else if (isFaction(g_, p, "ghemina")) {
            special = "The Lady";
            int ls = g_.dsLadySys;
            if (g_.fixes >= 16) {  // (0.52.0: her own unit type)
                ls = -1;
                for (size_t sy = 0; sy < g_.systems.size() && ls < 0; ++sy)
                    if (g_.systems[sy].space[size_t(p)].count(UnitType::Flagship2)) ls = int(sy);
            }
            value = ls < 0 ? std::string("not on the board")
                           : g_.systems[size_t(ls)].home >= 0 ? playerName(g_, g_.systems[size_t(ls)].home) + " home"
                                                              : std::string(g_.systems[size_t(ls)].d().name);
        } else if (isFaction(g_, p, "edyn")) {
            special = "Sigils";
            int n = 0;
            for (size_t sy = 0; sy < g_.systems.size(); ++sy) {
                bool m = g_.systems[sy].space[size_t(p)].count(UnitType::Mech) > 0;
                for (int16_t x : g_.systems[sy].planets) m = m || g_.planets[size_t(x)].units[size_t(p)].count(UnitType::Mech) > 0;
                n += m ? 1 : 0;
            }
            value = std::to_string(n) + (n == 1 ? " system with a mech" : " systems with mechs");
        } else if (isFaction(g_, p, "freesystems")) {
            special = "Heart of Rebellion";
            value = g_.dsHeart < 0 ? std::string("not attached") : std::string(kPlanets[g_.planets[size_t(g_.dsHeart)].def].name);
        } else if (isFaction(g_, p, "nokar")) {
            special = "Destroyers";
            value = std::to_string(unitsOnBoard(g_, p, UnitType::Destroyer)) + " of 12 on the board";
        } else if (isFaction(g_, p, "veldyr")) {  // Discordant Stars batch 6 (0.42.0)
            special = "Branch Offices";
            int on = 0;
            for (int16_t b : g_.dsBranch) on += b >= 0 ? 1 : 0;
            value = std::to_string(on) + " open, " + std::to_string(4 - on) + " to place";
        } else if (isFaction(g_, p, "lizho")) {
            special = "Traps";
            int on = 0;
            std::string names;
            for (int k = 0; k < 5; ++k)
                if (g_.dsTrap[k] >= 0) {
                    ++on;
                    names += (names.empty() ? "" : ", ") + std::string(trapName(k));
                }
            value = p == human_ && on ? names : std::to_string(on) + " hidden, " + std::to_string(5 - on) + " in reserve";
        } else if (isFaction(g_, p, "mirveda")) {
            special = "Gauss Cannons";
            int n = 0;
            for (const SystemState& sy : g_.systems) n += sy.space[size_t(p)].count(UnitType::PDS);
            value = std::to_string(n) + " in space";
        } else if (isFaction(g_, p, "ghoti")) {
            special = "Ghoti planet";
            value = std::string(pl.dsGhotiExhausted ? "exhausted" : "ready") + " (3/3)";
        } else if (isFaction(g_, p, "nivyn")) {
            special = "The Wound";
            value = g_.dsWound < 0 ? std::string("not placed")
                    : g_.systems[size_t(g_.dsWound)].home >= 0 ? playerName(g_, g_.systems[size_t(g_.dsWound)].home) + " home"
                                                               : std::string(g_.systems[size_t(g_.dsWound)].d().name);
        }
}

// (0.88.2) what the player holds from the galactic events (atomics, event alliances, purged ships, monument points)
std::string factionEventsLine(const Game& g_, int p) {
    if (p < 0 || p >= g_.numPlayers || !g_.events) return std::string();
    const Player& pl = g_.players[size_t(p)];
    std::string ev;
            if (eventOn(g_, kEvAtomics)) ev += pl.atomics ? "atomics ready" : "atomics spent";
            for (int8_t f : pl.alliances) ev += (ev.empty() ? "" : " \xC2\xB7 ") + std::string(factionShortName(f)) + " Alliance";
            int purged = 0;
            for (int t = 0; t < kUnitTypes; ++t) purged += pl.purgedUnits[size_t(t)];
            if (purged) ev += (ev.empty() ? "" : " \xC2\xB7 ") + std::to_string(purged) + " ships purged";
            if (pl.monumentVP) ev += (ev.empty() ? "" : " \xC2\xB7 ") + std::to_string(pl.monumentVP) + (monumentsTexts() ? " VP from monoliths" : " VP from monuments");
    return ev;
}

namespace {

class FactionSheet : public InfoScreen {
    // 0.43.0 (P12): the "◀ ▶" right-aligned at (right, y): each one clickable
    static void arrowHits(int right, int y) {
        const int w = textWidth(FONT_SM, "\xE2\x96\xB6"), sp = textWidth(FONT_SM, " ");
        hits::addButton(Rect{right - w - 2, y, w + 4, 18}, Btn::Right);
        hits::addButton(Rect{right - 2 * w - sp - 3, y, w + 3, 18}, Btn::Left);
    }

public:
    FactionSheet(const Game& g, int human, int start = -1, bool objectivesPage = false) : g_(g), human_(human), page_(objectivesPage ? 1 : 0) {
        for (int q = 0; q < g.numPlayers; ++q) order_.push_back(q);
        if (human >= 0) std::rotate(order_.begin(), order_.begin() + human, order_.end());
        for (size_t i = 0; i < order_.size(); ++i)
            if (order_[i] == start) sel_ = int(i);
    }

    bool update(const Input& in) override {
        mouseX_ = in.mouse().active ? in.mouse().x - float(theme::legacyX()) : -1.f;  // (widescreen: drawn centred)
        mouseY_ = in.mouse().y;
        if (cards_) {
            if (!cards_->update(in)) cards_.reset();
            return true;
        }
        if (piecesOpen_) {  // 0.44.1: the faction pieces, large
            if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Y) || in.pressed(Btn::Menu)) piecesOpen_ = false;
            if (in.pressed(Btn::Down)) piecesScroll_ = std::min(std::max(0, piecesH_ - 380), piecesScroll_ + 40);
            if (in.pressed(Btn::Up)) piecesScroll_ = std::max(0, piecesScroll_ - 40);
            const int n = int(order_.size());  // (L1 / R1: the next player's pieces)
            if (in.pressed(Btn::R1) || in.pressed(Btn::L1)) {
                for (int k = 1; k < n; ++k) {
                    const int s = (sel_ + (in.pressed(Btn::R1) ? k : n - k)) % n;
                    if (!pieces::of(g_, order_[size_t(s)], human_).empty()) {
                        sel_ = s;
                        piecesScroll_ = 0;
                        break;
                    }
                }
            }
            return true;
        }
        if (btOpen_) {  // 0.44.3: the breakthrough card, large
            if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Y) || in.pressed(Btn::Menu)) btOpen_ = false;
            const int n = int(order_.size());  // (L1 / R1: the next player's)
            if (in.pressed(Btn::R1) || in.pressed(Btn::L1) || in.pressed(Btn::Right) || in.pressed(Btn::Left)) {
                const bool fwd = in.pressed(Btn::R1) || in.pressed(Btn::Right);
                for (int k = 1; k < n; ++k) {
                    const int s = (sel_ + (fwd ? k : n - k)) % n;
                    if (btcard::has(g_, order_[size_t(s)])) {
                        sel_ = s;
                        break;
                    }
                }
            }
            return true;
        }
        if (in.pressed(Btn::Y) && page_ == 1 && btcard::has(g_, order_[size_t(sel_)])) {
            btOpen_ = true;
            return true;
        }
        if (in.pressed(Btn::Y) && page_ == 0 && !pieces::of(g_, order_[size_t(sel_)], human_).empty()) {
            piecesOpen_ = true;
            piecesScroll_ = 0;
            return true;
        }
        if (in.pressed(Btn::A)) {
            cards_.reset(new FactionCards(g_, human_, order_[sel_]));
            return true;
        }
        if (in.pressed(Btn::X)) page_ = 1 - page_;  // 0.20.0: secret objectives and technology
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) return false;
        int n = int(order_.size());
        if (in.pressed(Btn::R1) || in.pressed(Btn::Right)) sel_ = (sel_ + 1) % n;
        if (in.pressed(Btn::L1) || in.pressed(Btn::Left)) sel_ = (sel_ + n - 1) % n;
        return true;
    }

    void draw(Canvas& c, uint32_t now) override {
        if (cards_) {
            cards_->draw(c, now);
            return;
        }
        if (btOpen_) {
            c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 170);
            btcard::drawLarge(c, g_, order_[size_t(sel_)], human_, Rect{30, 20, 580, 420}, now);
            drawHintBar(c, {{"L1/R1", "Other players"}, {"B", "Close"}});
            return;
        }
        if (page_ == 1) {
            drawObjectivesPage(c, now);
            return;
        }
        if (piecesOpen_) {
            drawPieces(c, now);
            return;
        }
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 150);
        const int p = order_[sel_];
        const Player& pl = g_.players[p];
        const FactionDef& fd = kFactions[pl.faction];
        const FactionInfo& fi = kFactionInfo[pl.faction];
        const uint32_t col = pcol(g_, p);
        Rect r{10, 10, 620, 436};
        drawPanel(c, r, theme::panel, col, 12);
        c.fillRoundRect(r.x + 2, r.y + 2, r.w - 4, 6, 5, col);
        std::string title = fd.name;
        int titleX = r.x + 14;
        if (icons::available()) {
            drawFactionIcon(c, pl.faction, titleX, r.y + 9, 30);
            titleX += 36;
        }
        drawText(c, FONT_LG, titleX, r.y + 12, fitText(FONT_LG, title, 400), col);
        std::string who = p == human_ ? "You" : "Computer player";
        if (p == g_.speaker) who += " \xC2\xB7 speaker";
        if (tfOn(g_) && p == g_.tf.tyrant) who += " \xC2\xB7 tyrant";  // (0.89.0) Twilight's Fall
        if (pl.eliminated) who += " \xC2\xB7 eliminated";
        drawTextAligned(c, FONT_SM, r.x, r.y + 16, r.w - 16, Align::Right, who + "  \xE2\x97\x80 \xE2\x96\xB6", theme::dim);
        arrowHits(r.x + r.w - 16, r.y + 14);  // 0.43.0 (P12): the arrows switch players with the mouse too

        // ---------------- left: command sheet
        Rect L{r.x + 12, r.y + 44, 300, 380};
        c.fillRoundRect(L.x, L.y, L.w, L.h, 10, rgb(22, 30, 52));
        drawText(c, FONT_MDB, L.x + 12, L.y + 8, "Command sheet", theme::gold);
        int onBoard = 0;
        for (const SystemState& s : g_.systems)
            if (s.hasToken(p)) ++onBoard;
        int reinf = kCommandTokens - pl.tactic - pl.fleet - pl.strategy - onBoard - edictTokensOf(g_, p);
        int edict = 0;  // Mahact: other players' tokens in the fleet pool (Edict)
        for (int q = 0; q < g_.numPlayers; ++q)
            if ((pl.edict >> q) & 1) ++edict;
        struct Pool {
            const char* name;
            const char* what;
            int n;
        } pools[3] = {{"Tactic pool", "Spend 1 to activate a system", pl.tactic},
                      {"Fleet pool", edict ? "Max non-fighter ships in one system (+ Edict tokens)" : "Max non-fighter ships in one system",
                       pl.fleet + edict},
                      {"Strategy pool", "Spend 1 to use another player's strategy card", pl.strategy}};
        int y = L.y + 32;
        for (const Pool& po : pools) {
            c.fillRoundRect(L.x + 8, y, L.w - 16, 61, 8, rgb(14, 20, 36));
            drawText(c, FONT_SMB, L.x + 16, y + 4, po.name, theme::text);
            drawTextAligned(c, FONT_LG, L.x + 8, y + 2, L.w - 28, Align::Right, std::to_string(po.n), col);
            drawText(c, FONT_XS, L.x + 16, y + 21, po.what, theme::faint);
            float tx = float(L.x + 28), ty = float(y + 46);
            std::vector<uint32_t> tokCol(size_t(std::max(0, po.n)), col);
            std::vector<int> tokFac(size_t(std::max(0, po.n)), pl.faction);
            const bool fleet = &po == &pools[1];  // fleet pool tokens sit ship side up
            if (fleet) {  // Edict tokens in their owners' colours (faction side, so you see whose)
                size_t k = size_t(pl.fleet);
                for (int q = 0; q < g_.numPlayers && k < tokCol.size(); ++q)
                    if ((pl.edict >> q) & 1) {
                        tokFac[k] = g_.players[q].faction;
                        tokCol[k++] = pcol(g_, q);
                    }
            }
            for (int k = 0; k < po.n; ++k) {
                cards::commandToken(c, tokFac[size_t(k)], tokCol[size_t(k)], int(tx), int(ty), 23, 255,
                                    fleet && k < pl.fleet);
                tx += 25.f;
                if (tx > L.x + L.w - 20) {
                    tx = float(L.x + 28);
                    ty += 6.f;
                }
            }
            if (po.n == 0) drawText(c, FONT_XS, L.x + 16, y + 40, "empty", theme::faint);
            y += 63;
        }
        drawText(c, FONT_SMB, L.x + 12, y + 2, "Reinforcements", theme::text);
        drawTextAligned(c, FONT_SMB, L.x, y + 2, L.w - 16, Align::Right, std::to_string(std::max(0, reinf)) + " tokens", theme::dim);
        y += 18;
        float tx = float(L.x + 22);
        for (int k = 0; k < std::max(0, reinf) && k < 16; ++k) {
            cards::commandToken(c, pl.faction, col, int(tx), y + 10, 16, 150);
            tx += 18.f;
        }
        y += 24;
        drawText(c, FONT_XS, L.x + 12, y,
                 fitText(FONT_XS, "Plus " + std::to_string(onBoard) + " on the board, back in the status phase.", L.w - 24),
                 theme::faint);
        y += 16;
        // rows with an icon in front of the label when the icon pack is there
        const int ix = icons::available() ? 19 : 0;
        auto rowIcon = [&](const char* name, int yy, uint32_t tint) {
            if (ix) icons::draw(c, name, L.x + 11, yy, 15, 255, tint);
        };
        rowIcon("trade_good", y, theme::text);
        drawText(c, FONT_SMB, L.x + 12 + ix, y, "Trade goods", theme::text);
        drawTextAligned(c, FONT_SMB, L.x, y, L.w - 16, Align::Right, std::to_string(pl.tradeGoods), theme::gold);
        y += 17;
        rowIcon("commodity", y, theme::text);
        drawText(c, FONT_SMB, L.x + 12 + ix, y, "Commodities", theme::text);
        drawTextAligned(c, FONT_SMB, L.x, y, L.w - 16, Align::Right,
                        std::to_string(pl.commodities) + " / " + std::to_string(fd.commodities), theme::dim);
        y += 17;
        rowIcon("action_card", y, rgb(240, 160, 140));
        drawText(c, FONT_SMB, L.x + 12 + ix, y, "Action cards", theme::text);
        drawTextAligned(c, FONT_SMB, L.x, y, L.w - 16, Align::Right, std::to_string(pl.actionCards.size()), theme::dim);
        y += 17;
        rowIcon("promissory", y, theme::text);
        drawText(c, FONT_SMB, L.x + 12 + ix, y, "Promissory notes", theme::text);
        std::string notes = std::to_string(pl.notes.size()) + " in hand";
        if (!pl.notesInPlay.empty()) notes += ", " + std::to_string(pl.notesInPlay.size()) + " in play";
        drawTextAligned(c, FONT_SM, L.x, y + 1, L.w - 16, Align::Right, notes, theme::dim);
        y += 17;
        rowIcon("relic", y, theme::text);
        drawText(c, FONT_SMB, L.x + 12 + ix, y, "Relics", theme::text);
        const int frags = fragmentCount(g_, p), charts = starChartCount(g_, p);
        std::string rel = std::to_string(pl.relics.size()) + (pl.relics.size() == 1 ? " relic \xC2\xB7 " : " relics \xC2\xB7 ") + std::to_string(frags) + " fragment" +
                          (frags == 1 ? "" : "s");
        if (charts) rel += " \xC2\xB7 " + std::to_string(charts) + " chart" + (charts == 1 ? "" : "s");
        if (pl.enigmatic) rel += " \xC2\xB7 " + std::to_string(pl.enigmatic) + " device";
        drawTextAligned(c, FONT_SM, L.x, y + 1, L.w - 16, Align::Right, rel, pl.relics.empty() ? theme::dim : theme::gold);
        // faction-specific pieces (batch 4; 0.88.2: factionSpecialLine, shared with the faction overview)
        std::string special, value;
        factionSpecialLine(g_, p, human_, special, value);
        if (!special.empty()) {
            y += 17;
            drawText(c, FONT_SMB, L.x + 12, y, special, theme::text);
            drawTextAligned(c, FONT_SM, L.x + 120, y + 1, L.w - 136, Align::Right, fitText(FONT_SM, value, L.w - 136), theme::dim);
        }
        if (g_.events) {  // galactic events (0.36.0): what this player holds from them
            const std::string ev = factionEventsLine(g_, p);
            if (!ev.empty() && !special.empty()) {  // (no room for two rows: under the faction's own one)
                drawTextAligned(c, FONT_XS, L.x + 12, y + 15, L.w - 28, Align::Right, fitText(FONT_XS, ev, L.w - 28), theme::faint);
            } else if (!ev.empty()) {
                y += 17;
                drawText(c, FONT_SMB, L.x + 12, y, "Events", theme::text);
                drawTextAligned(c, FONT_SM, L.x + 70, y + 1, L.w - 86, Align::Right, fitText(FONT_SM, ev, L.w - 86), theme::dim);
            }
        }

        // ---------------- right: faction details
        int x = L.x + L.w + 14, w = r.x + r.w - 14 - x;
        y = L.y + 4;
        auto section = [&](const std::string& s) {
            drawText(c, FONT_MDB, x, y, s, theme::gold);
            y += 19;
        };
        drawText(c, FONT_SMB, x, y, std::to_string(pl.vp) + " / " + std::to_string(g_.vpGoal) + " victory points", theme::text);
        y += 18;
        int hs = pl.homeSystem;
        if (hs >= 0) {
            std::string hp;
            for (int16_t q : g_.systems[hs].planets) hp += (hp.empty() ? "" : ", ") + std::string(kPlanets[g_.planets[q].def].name);
            if (hp.empty()) hp = "deep space (no planets)";  // 0.42.0: Ghoti
            drawText(c, FONT_XS, x, y, fitText(FONT_XS, "Home: " + hp, w), theme::dim);
            y += 16;
        }
        y += 4;
        section("Strategy cards");
        if (pl.cards.empty()) {
            drawText(c, FONT_XS, x, y, "None this round", theme::faint);
            y += 16;
        }
        for (int8_t cd : pl.cards) {
            bool used = (pl.cardsUsed >> cd) & 1;
            uint32_t cc = strategyCardColor(cd);
            c.fillRoundRect(x, y, w, 18, 5, used ? shade(cc, 0.35f) : shade(cc, 0.7f));
            drawText(c, FONT_SMB, x + 6, y + 1, std::to_string(cd + 1) + " " + strategyName(cd), used ? theme::dim : theme::text);
            drawTextAligned(c, FONT_XS, x, y + 3, w - 6, Align::Right, used ? "used" : "ready", used ? theme::faint : theme::text);
            y += 21;
        }
        y += 4;
        const bool active = factionImplemented(pl.faction);
        section("Faction abilities");
        for (const char* a : fi.abilities) {
            if (!a) continue;
            drawText(c, FONT_SM, x + 4, y, a, theme::text);
            y += 15;
        }
        if (!active) {
            drawText(c, FONT_XS, x + 4, y, fitText(FONT_XS, tfOn(g_) ? "Twilight's Fall: the spliced cards are on the kings' sheet." : "Not active yet - coming in a later update.", w - 4), theme::faint);
            y += 15;
        }
        y += 3;
        section("Leaders");
        static const char* kType[3] = {"Agent", "Commander", "Hero"};
        for (const LeaderState& ls : pl.leaders) {
            const LeaderDef& L = kLeaders[ls.leader];
            const char* st = ls.status == kLocked ? "locked" : ls.status == kReady ? (L.type == kAgent ? "ready" : "unlocked")
                           : ls.status == kExhausted ? (L.type == kHero ? "in play" : "exhausted") : "purged";
            bool on = active && ls.status != kLocked && ls.status != kPurged;
            drawText(c, FONT_XS, x + 4, y + 1, kType[L.type], theme::faint);
            drawText(c, FONT_SM, x + 72, y, fitText(FONT_SM, L.name, w - 130), on ? theme::text : theme::dim);
            if (active) drawTextAligned(c, FONT_XS, x, y + 1, w, Align::Right, st, ls.status == kReady ? theme::green : theme::faint);
            y += 15;
        }
        if (!active) {
            drawText(c, FONT_XS, x + 4, y, fitText(FONT_XS, tfOn(g_) ? "Twilight's Fall: the spliced cards are on the kings' sheet." : "Not active yet - coming in a later update.", w - 4), theme::faint);
            y += 15;
        }
        y += 3;
        section("Promissory notes");
        for (const char* n : fi.notes)
            if (n) {
                drawText(c, FONT_SM, x + 4, y, n, theme::text);
                y += 15;
            }
        for (int16_t n : pl.notesInPlay)
            if (noteType(n) == kNoteAlliance) {
                drawText(c, FONT_XS, x + 4, y + 1, fitText(FONT_XS, "Alliance with " + playerName(g_, noteOwner(n)), w - 4), theme::cyan);
                y += 14;
            }
        y += 3;
        section("Faction technology");
        for (int16_t t : fd.factionTechs) {
            if (t < 0) continue;
            int sx = 0;
            if (!kTechs[t].unitUpgrade && kTechs[t].color != TechColor::None && icons::available()) {
                drawSkipIcon(c, kTechs[t].color, x + 4, y, 14);
                sx = 18;
            }
            drawText(c, FONT_SM, x + 4 + sx, y, fitText(FONT_SM, std::string(kTechs[t].name) + (pl.hasTech(t) ? "  (owned)" : ""), w - 4 - sx),
                     techColor(t));
            y += 15;
        }
        // ---------------- bottom right: the faction's pieces (0.44.1, owner) - click / Y opens them large
        const std::vector<pieces::Group> pcs = pieces::of(g_, p, human_);
        if (!pcs.empty()) {
            const int bottom = r.y + r.h - 8;
            const int top = std::max(y + 4, bottom - 66);
            const Rect T{x - 6, top, w + 6, bottom - top};
            trayRect_ = T;
            if (T.h >= 34) {
                const bool hover = mouseX_ >= float(T.x) && mouseX_ < float(T.x + T.w) && mouseY_ >= float(T.y) && mouseY_ < float(T.y + T.h);
                pieces::drawTray(c, pcs, T, now, hover);
                hits::addAction(T, [this]() {
                    piecesOpen_ = true;
                    piecesScroll_ = 0;
                });
            } else {
                LOG("faction sheet: no room for the pieces tray (%s, %d px)", kFactions[pl.faction].key, T.h);
            }
            drawHintBar(c, {{"A", "Abilities"}, {"X", "Secrets, tech"}, {"Y", "Pieces"}, {"L1/R1", "Other players"}, {"B", "Back"}});
        } else {
            trayRect_ = Rect{};
            drawHintBar(c, {{"A", "Abilities and leaders"}, {"X", "Secrets and technology"}, {"L1/R1", "Other players"}, {"B", "Back"}});
        }
    }

    // 0.44.1: the faction pieces, large (a click or B closes; Up / Down scroll; L1 / R1 the next faction with pieces)
    void drawPieces(Canvas& c, uint32_t now) {
        const int p = order_[size_t(sel_)];
        if (brBelkosea(g_, p) || g_.players[size_t(p)].swCards || g_.players[size_t(p)].swPurged) {  // (0.84.0) the superweapons window
            hits::addAction(Rect{0, 0, 640, 456}, [this]() { piecesOpen_ = false; }, hits::Light::None);
            superweapon::drawWindow(c, g_, p, now);
            return;
        }
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 150);
        const Player& pl = g_.players[size_t(p)];
        const uint32_t col = pcol(g_, p);
        Rect r{10, 10, 620, 436};
        drawPanel(c, r, theme::panel, col, 12);
        c.fillRoundRect(r.x + 2, r.y + 2, r.w - 4, 6, 5, col);
        int tx = r.x + 14;
        if (icons::available()) {
            drawFactionIcon(c, pl.faction, tx, r.y + 9, 30);
            tx += 36;
        }
        drawText(c, FONT_LG, tx, r.y + 12, fitText(FONT_LG, std::string(factionShortName(pl.faction)) + " - faction pieces", 520), col);
        drawTextAligned(c, FONT_SM, r.x, r.y + 16, r.w - 16, Align::Right, p == human_ ? "You" : "Computer player", theme::dim);
        hits::addAction(Rect{0, 0, 640, 456}, [this]() { piecesOpen_ = false; }, hits::Light::None);
        piecesH_ = pieces::drawDetail(c, g_, p, pieces::of(g_, p, human_), r, now, piecesScroll_);
        if (piecesScroll_ > 0) drawTextAligned(c, FONT_XS, r.x, r.y + 32, r.w - 16, Align::Right, "\xE2\x96\xB2 more", theme::dim);
        if (piecesScroll_ + 380 < piecesH_) drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 12, r.w - 16, Align::Right, "\xE2\x96\xBC more", theme::dim);
        drawScrollBar(c, Rect{r.x + r.w - 7, r.y + 46, 4, r.h - 62}, piecesScroll_, 380, piecesH_, [this](int dir) {  // (0.81.1)
            piecesScroll_ = std::max(0, std::min(std::max(0, piecesH_ - 380), piecesScroll_ + dir * 340));
        });
        drawHintBar(c, {{"B", "Back"}, {"UP/DOWN", "Scroll"}, {"L1/R1", "Other factions"}});
    }

    // Page 2 (0.20.0, owner): secret objectives - yours in full, other players'
    // unscored ones only as a count (face down), scored ones in full - public
    // objectives scored, and the technology the faction owns.
    void drawObjectivesPage(Canvas& c, uint32_t now) {
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 150);
        const int p = order_[sel_];
        const Player& pl = g_.players[size_t(p)];
        const uint32_t col = pcol(g_, p);
        Rect r{10, 10, 620, 436};
        drawPanel(c, r, theme::panel, col, 12);
        c.fillRoundRect(r.x + 2, r.y + 2, r.w - 4, 6, 5, col);
        int titleX = r.x + 14;
        if (icons::available()) {
            drawFactionIcon(c, pl.faction, titleX, r.y + 9, 30);
            titleX += 36;
        }
        drawText(c, FONT_LG, titleX, r.y + 12, fitText(FONT_LG, playerName(g_, p) + ": secrets and technology", 470), col);
        drawTextAligned(c, FONT_SM, r.x, r.y + 16, r.w - 16, Align::Right, "\xE2\x97\x80 \xE2\x96\xB6", theme::dim);
        arrowHits(r.x + r.w - 16, r.y + 14);
        // left: objectives
        const int lx = r.x + 14, lw = 290;
        int y = r.y + 50;
        drawText(c, FONT_MDB, lx, y, "Secret objectives", theme::gold);
        y += 20;
        std::vector<int> scoredSecrets, scoredPublic;
        for (int16_t o : pl.scored) (scoredAsSecret(g_, p, o) ? scoredSecrets : scoredPublic).push_back(o);
        auto objective = [&](int o, uint32_t tc, const char* tag) {
            drawText(c, FONT_SMB, lx + 4, y, fitText(FONT_SMB, kObjectives[o].name, lw - 60), tc);
            drawTextAligned(c, FONT_XS, lx, y + 2, lw, Align::Right, tag, theme::faint);
            y += 16;
            for (const std::string& l : wrapText(FONT_XS, objectiveSummary(o), lw - 8)) {
                if (y > r.y + r.h - 40) break;
                drawText(c, FONT_XS, lx + 8, y, l, theme::dim);
                y += 13;
            }
            y += 4;
        };
        for (int o : scoredSecrets) objective(o, theme::green, "scored");
        const bool warrant = lawOwner(g_, "warrant") == p || (absolLaw(g_, "absol_warrant") && absolLaw(g_, "absol_warrant")->owner == p);  // (0.81.0)
        if (p == human_ || human_ < 0 || warrant) {  // Search Warrant: played face up
            for (int16_t o : pl.secrets) objective(o, theme::text, p == human_ || human_ < 0 ? "held" : "held (Search Warrant)");
        } else if (!pl.secrets.empty()) {
            const int n = int(pl.secrets.size());
            for (int k = 0; k < n && k < 4; ++k) {  // face down
                c.fillRoundRect(lx + 4 + k * 30, y, 26, 34, 4, rgb(70, 20, 24));
                c.frameRoundRect(lx + 4 + k * 30, y, 26, 34, 4, rgb(200, 70, 70), 1);
                if (!icons::draw(c, "secret", lx + 8 + k * 30, y + 8, 18)) c.fillCircle(float(lx + 17 + k * 30), float(y + 17), 6.f, rgb(200, 70, 70));
            }
            drawText(c, FONT_SM, lx + 8 + std::min(n, 4) * 30, y + 9, std::to_string(n) + (n == 1 ? " held - hidden" : " held - hidden"),
                     theme::dim);
            y += 42;
        }
        if (scoredSecrets.empty() && pl.secrets.empty()) {
            drawText(c, FONT_XS, lx + 4, y, "None", theme::faint);
            y += 16;
        }
        y += 6;
        drawText(c, FONT_MDB, lx, y, "Public objectives scored", theme::gold);
        y += 20;
        if (scoredPublic.empty()) {
            drawText(c, FONT_XS, lx + 4, y, "None yet", theme::faint);
            y += 16;
        }
        for (int o : scoredPublic) {
            if (y > r.y + r.h - 30) break;
            drawText(c, FONT_SM, lx + 4, y, fitText(FONT_SM, kObjectives[o].name, lw - 40), kObjectives[o].kind == 2 ? rgb(130, 170, 255) : theme::text);
            drawTextAligned(c, FONT_XS, lx, y + 1, lw, Align::Right, std::to_string(kObjectives[o].points) + " VP", theme::faint);
            y += 15;
        }
        drawText(c, FONT_SMB, lx, r.y + r.h - 24, std::to_string(pl.vp) + " / " + std::to_string(g_.vpGoal) + " victory points", theme::text);
        // right: technology by colour
        const int rx = r.x + 326, rw = r.x + r.w - 14 - rx;
        // 0.44.3 (owner): the breakthrough card under the technology - click / Y opens it large
        const bool bt = btcard::has(g_, p);
        const Rect btR{rx, r.y + r.h - 12 - 82, rw, 82};
        const int limY = bt ? btR.y - 12 : r.y + r.h;  // where the technology list must stop
        if (bt) {
            drawText(c, FONT_MDB, rx, btR.y - 20, "Breakthrough", theme::gold);
            const bool hover = mouseX_ >= float(btR.x) && mouseX_ < float(btR.x + btR.w) && mouseY_ >= float(btR.y) && mouseY_ < float(btR.y + btR.h);
            btcard::draw(c, pl.faction, btR, btcard::stateOf(g_, p), hover, now);
            hits::addAction(btR, [this]() { btOpen_ = true; });
        }
        y = r.y + 50;
        drawText(c, FONT_MDB, rx, y, "Technology (" + std::to_string(pl.techs.size()) + ")", theme::gold);
        y += 20;
        static const char* kCol[4] = {"Propulsion", "Biotic", "Warfare", "Cybernetic"};
        for (int colour = -1; colour < 5; ++colour) {  // the four colours, then unit upgrades, then the rest
            std::vector<int> list;
            for (int16_t t : pl.techs) {
                const TechDef& d = kTechs[size_t(t)];
                const bool upg = d.unitUpgrade;
                if (colour >= 0 && colour < 4 ? (!upg && int(d.color) == colour) : colour == 4 ? upg : (!upg && d.color == TechColor::None))
                    list.push_back(t);
            }
            if (list.empty()) continue;
            if (y > limY - 40) break;
            const char* head = colour >= 0 && colour < 4 ? kCol[colour] : colour == 4 ? "Unit upgrades" : "Other";
            int hx = rx;
            if (colour >= 0 && colour < 4 && icons::available()) {
                drawSkipIcon(c, TechColor(colour), rx, y, 14);
                hx += 18;
            }
            drawText(c, FONT_SMB, hx, y, head, colour >= 0 && colour < 4 ? techColor(list[0]) : theme::text);
            y += 16;
            for (int t : list) {
                if (y > limY - 24) break;
                drawText(c, FONT_SM, rx + 10, y, fitText(FONT_SM, std::string(kTechs[size_t(t)].name) + (kTechs[size_t(t)].faction >= 0 ? "  (faction)" : ""), rw - 10),
                         techColor(t));
                y += 14;
            }
            y += 4;
        }
        if (pl.techs.empty()) drawText(c, FONT_XS, rx + 4, y, "None", theme::faint);
        if (bt) drawHintBar(c, {{"X", "Faction sheet"}, {"Y", "Breakthrough"}, {"L1/R1", "Other players"}, {"B", "Back"}});
        else drawHintBar(c, {{"X", "Faction sheet"}, {"L1/R1", "Other players"}, {"B", "Back"}});
    }

private:
    const Game& g_;
    int human_;
    int page_ = 0;
    std::vector<int> order_;
    int sel_ = 0;
    std::unique_ptr<InfoScreen> cards_;
    bool piecesOpen_ = false;  // 0.44.1: the faction pieces, large
    bool btOpen_ = false;      // 0.44.3: the breakthrough card, large
    int piecesScroll_ = 0, piecesH_ = 0;
    Rect trayRect_{};
    float mouseX_ = -1.f, mouseY_ = -1.f;
};

}  // namespace

bool factionsChosen(const Game& g) {
    for (int p = 0; p < g.numPlayers; ++p)
        if (g.players[size_t(p)].faction < 0 || g.players[size_t(p)].faction >= kFactionCount) return false;
    return true;
}
namespace {
class NotYetScreen : public InfoScreen {
public:
    explicit NotYetScreen(bool tf) : tf_(tf) {}
    bool update(const Input& in) override {
        return !(in.pressed(Btn::A) || in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.pressed(Btn::Start));
    }
    void draw(Canvas& c, uint32_t) override {
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 150);
        const Rect r{110, 150, 420, 150};
        drawPanel(c, r, theme::panel, theme::gold, 12);
        hits::addBlock(r);
        drawTextAligned(c, FONT_LG, r.x, r.y + 16, r.w, Align::Center, "Not yet", theme::gold);
        const std::string t = tf_ ? "The factions are chosen in the starting draft: the kings come at its end. Faction sheets, units, "
                                    "technology, planets and negotiations open once every player has one."
                                  : "The factions aren't chosen yet. This opens once every player has one.";
        int y = r.y + 52;
        for (const std::string& l : wrapText(FONT_SM, t, r.w - 40)) {
            drawTextAligned(c, FONT_SM, r.x, y, r.w, Align::Center, l, theme::text);
            y += 18;
        }
        drawHintBar(c, {{"B", "Close"}});
    }

private:
    bool tf_;
};
}  // namespace
std::unique_ptr<InfoScreen> makeNotYetScreen(const Game& g) { return std::unique_ptr<InfoScreen>(new NotYetScreen(tfOn(g))); }

std::unique_ptr<InfoScreen> makeTfSheet(const Game& g, int human, int start, bool objectivesPage);  // tf_sheet.cpp (0.89.0)
std::unique_ptr<InfoScreen> makeClassicFactionSheet(const Game& g, int human, int start, bool objectivesPage) {
    return std::unique_ptr<InfoScreen>(new FactionSheet(g, human, start, objectivesPage));
}
std::unique_ptr<InfoScreen> makeFactionSheet(const Game& g, int human, int start, bool objectivesPage) {
    if (!factionsChosen(g)) return makeNotYetScreen(g);  // (0.89.93)
    // (0.89.0) Twilight's Fall: the kings' sheet with the spliced cards (X there: this classic sheet)
    if (tfOn(g) && !objectivesPage) return makeTfSheet(g, human, start, objectivesPage);
    return makeClassicFactionSheet(g, human, start, objectivesPage);
}
// (0.91.6, owner 2026-12-01: "the technology from the base game is showing in the tech tab, when it should only be the wavelength
// and antimatter cards as they are specific to the twilights fall game mode") Twilight's Fall's technology: the kings' two faction
// technologies, as cards - yours ticked
class TfTechScreen : public GridScreen {
public:
    TfTechScreen(const Game& g, int human) : GridScreen(g, human) {
        title_ = "Technology";
        cols_ = 2;
        cardH_ = 230;
        rebuild();
    }

protected:
    static tfcards::Face faceOf(int k) {
        tfcards::Face f;
        f.title = k == 0 ? "Wavelength" : "Antimatter";
        f.sub = "Faction technology";
        f.text = kTfFactionTechText[k];
        return f;
    }
    bool owns(int k) const { return human_ >= 0 && ((g_.players[size_t(human_)].tf.techs >> k) & 1) != 0; }
    void rebuild() override {
        items_ = {0, 1};
        count_ = 2;
    }
    std::string header() const override {
        return "Twilight's Fall: the two faction technologies - gained instead of a card in a splice, each once";
    }
    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        const int k = items_[size_t(i)];
        const tfcards::Face f = faceOf(k);
        int w = r.w - 16;  // (the cards are landscape: as wide as the cell allows)
        int h = tfcards::faceHeight(tfcards::Kind::Ability, f, w);
        if (h > r.h - 26) {
            w = w * (r.h - 26) / h;
            h = tfcards::faceHeight(tfcards::Kind::Ability, f, w);
        }
        const Rect cr{r.x + (r.w - w) / 2, r.y + 2, w, h};
        tfcards::face(c, tfcards::Kind::Ability, f, cr, now, owns(k) ? 255 : 150);
        if (sel) {
            const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
            c.frameRoundRect(cr.x - 3, cr.y - 3, cr.w + 6, cr.h + 6, 8, mix(theme::goldDim, theme::gold, int(pulse * 255)), 2);
        }
        drawTextAligned(c, FONT_SMB, r.x, cr.y + cr.h + 6, r.w, Align::Center, owns(k) ? "Yours" : "Not yours",
                        owns(k) ? theme::green : theme::faint);
    }
    void drawDetail(Canvas& c, int i, Rect r) override {
        const int k = items_[size_t(i)];
        const tfcards::Face f = faceOf(k);
        detailFrame(c, r, tfcards::kindColour(tfcards::Kind::Ability));
        int w = r.w - 60;
        int h = tfcards::faceHeight(tfcards::Kind::Ability, f, w);
        if (h > r.h - 60) {
            w = w * (r.h - 60) / h;
            h = tfcards::faceHeight(tfcards::Kind::Ability, f, w);
        }
        const int y = r.y + (r.h - 30 - h) / 2;
        tfcards::face(c, tfcards::Kind::Ability, f, Rect{r.x + (r.w - w) / 2, y, w, h}, now_, 255);
        drawTextAligned(c, FONT_MDB, r.x, y + h + 8, r.w, Align::Center, owns(k) ? "Yours" : "Not yours", owns(k) ? theme::green : theme::dim);
    }
    std::vector<int> items_;
};

std::unique_ptr<InfoScreen> makeTechScreen(const Game& g, int human) {
    if (!factionsChosen(g)) return makeNotYetScreen(g);  // (0.89.93)
    if (tfOn(g)) return std::unique_ptr<InfoScreen>(new TfTechScreen(g, human));  // (0.91.6)
    return std::unique_ptr<InfoScreen>(new TechScreen(g, human));
}
std::unique_ptr<ResearchPick> makeResearchPick(const Game& g, int player, const std::vector<int>& techs,
                                               const std::vector<std::string>& notes, const std::string& prompt) {
    return std::unique_ptr<ResearchPick>(new ResearchPicker(g, player, techs, notes, prompt));
}
std::unique_ptr<InfoScreen> makeHandScreen(const Game& g, int human) { return std::unique_ptr<InfoScreen>(new HandScreen(g, human)); }
// ======================================================================== monuments (0.82.0, Monuments+)
// Owner 2026-11-21 (the card framing draft): every player's monument as a tile - the animated picture where the ability text would
// be (the full card on A), where it stands, its placement icons; tabs Everyone's / Yours. The Nekro's copied cards (Valefar
// Assimilator "M") are tiles of their own.
class MonumentScreen : public GridScreen {
public:
    MonumentScreen(const Game& g, int human) : GridScreen(g, human) {
        title_ = "Monuments";
        tabs_ = {"Everyone's"};
        if (human >= 0) tabs_.push_back("Yours");
        cols_ = 2;
        cardH_ = look::pc() ? 108 : 116;  // (three whole rows)
        cellMin_ = 212;  // (0.92.01, the PC interface: room for the monuments' names)
        rebuild();
    }

protected:
    struct Entry {
        int seat, card;
        bool copied;
    };
    std::vector<Entry> list_;
    void rebuild() override {
        list_.clear();
        for (int q = 0; q < g_.numPlayers; ++q) {
            if (tab_ == 1 && q != human_) continue;
            const Player& pl = g_.players[size_t(q)];
            const int own = playerMonument(g_, q);  // (0.82.1: the card they have - none for a Thunder's Edge faction in an older game)
            if (own >= 0) list_.push_back({q, own, false});
            for (int8_t k : pl.nekroMon)
                if (k >= 0 && k < kMonumentCount && k != own) list_.push_back({q, int(k), true});
        }
        count_ = int(list_.size());
    }
    std::string header() const override {
        int on = 0;
        for (int q = 0; q < g_.numPlayers; ++q)
            if (unitsOnBoard(g_, q, UnitType::Monument) > 0) ++on;
        bool ds = false, older = false;  // (a Discordant Stars faction: its monument comes in 0.82.2 - 0.82.4; a Thunder's Edge faction in a
        // game started before 0.82.1 has none)
        for (int q = 0; q < g_.numPlayers; ++q)
            if (playerMonument(g_, q) < 0) (monumentForFaction(g_.players[size_t(q)].faction) >= 0 ? older : ds) = true;
        return std::to_string(count_) + (count_ == 1 ? " monument" : " monuments") + " \xC2\xB7 " + std::to_string(on) + " on the board. " +
               (ds ? "Discordant Stars monuments are still to come."
                   : older ? "This game began before some of these factions' monuments."
                   : (g_.modules & kModTwilight) ? "Placed with the Civitas card's primary ability."  // (0.89.88: Twilight's Fall)
                                                 : "Placed with the Construction card's primary ability.");
    }
    std::string emptyText() const override { return "No monuments in this game."; }
    std::string where(int q) const {  // where the player's monument stands
        int planet = -1;
        const int sys = monumentSystem(g_, q, &planet);
        if (sys < 0) return "";
        if (planet >= 0) return std::string("On ") + kPlanets[g_.planets[size_t(planet)].def].name;
        if (g_.players[size_t(q)].monStation >= 0 && !g_.planets[size_t(g_.players[size_t(q)].monStation)].destroyed)
            return std::string("In ") + g_.systems[size_t(sys)].d().name + " (space station)";  // (0.82.1 Seraph Data Center)
        return std::string("In ") + g_.systems[size_t(sys)].d().name + " (space)";
    }
    static float focusOf(int card) {  // where the picture's subject sits (the tile shows a strip of it)
        static const std::pair<const char*, float> kFocus[] = {{"creuss", 0.42f}, {"hacan", 0.4f}, {"jolnar", 0.6f}, {"letnev", 0.5f}, {"muaat", 0.5f}};
        for (const auto& f : kFocus)
            if (!std::strcmp(kMonuments[card].key, f.first)) return f.second;
        return 0.45f;
    }
    void drawCard(Canvas& c, int i, Rect r, bool sel, uint32_t now) override {
        const Entry& e = list_[size_t(i)];
        const MonumentDef& m = kMonuments[e.card];
        const Player& pl = g_.players[size_t(e.seat)];
        cardFrame(c, r, sel, pcol(g_, e.seat), now);
        drawFactionIcon(c, pl.faction, r.x + 14, r.y + 8, 22);
        const int u = unitByKey(m.unit);
        const bool pc = look::pc();  // (the PC interface: the name has the first line to itself)
        const int iconsLeft = monumentcard::placeIcons(c, e.card, r.x + r.w - 10, r.y + (pc ? 22 : 8), pc ? 14 : 18, 3);
        drawText(c, FONT_SMB, r.x + 42, r.y + 7, fitText(FONT_SMB, u >= 0 ? kUnits[u].name : m.subtitle, (pc ? r.x + r.w - 6 : iconsLeft) - r.x - 48), theme::text);
        const std::string sub = e.copied ? std::string(m.subtitle) + " \xC2\xB7 copied by the " + factionShortName(pl.faction)
                                         : (pc && e.seat == human_ ? std::string("Your") : std::string(factionShortName(pl.faction))) + " monument" +
                                               (pc && e.seat == human_ ? std::string()
                                                : pc && playerName(g_, e.seat) == factionShortName(pl.faction) ? std::string() : " \xC2\xB7 " + playerName(g_, e.seat));
        drawText(c, FONT_XS, r.x + 42, r.y + 24, fitText(FONT_XS, sub, iconsLeft - r.x - 48), pcolours::readable(pcol(g_, e.seat)));
        // the animated picture in place of the ability text (the full card: A); tiles start at different frames
        const Rect ar{r.x + 14, r.y + 38, r.w - 50, r.h - 58};
        c.fillRect(ar.x - 1, ar.y - 1, ar.w + 2, ar.h + 2, sel ? theme::gold : theme::border);
        monumentcard::art(c, e.card, ar, now + uint32_t(i) * 1300, true, focusOf(e.card));
        // the monument itself, small, in its owner's colour; and where it is
        const std::string at = where(e.seat);
        const bool on = !at.empty();
        icons::drawUnitArtOn(c, "unit/monument", float(r.x + r.w - 20), float(r.y + r.h - 6), 22, 30, on ? pcol(g_, e.seat) : rgb(70, 76, 92), false,
                             on ? 255 : 160);
        std::string line = on ? at : "Not on the board";
        if (on && pl.monExhausted) line += " \xC2\xB7 exhausted";
        if (pl.monTG > 0 && !std::strcmp(m.key, "winnu")) line += " \xC2\xB7 " + std::to_string(pl.monTG) + " trade goods on it";
        if (pl.monTokens > 0) line += " \xC2\xB7 " + std::to_string(pl.monTokens) + (pl.monTokens == 1 ? " token" : " tokens") + " on it";
        if (const int et = !std::strcmp(m.key, "firmament") ? epiphanyTokens(g_, e.seat) : 0)  // (0.82.1) Epiphany's control tokens
            line += " \xC2\xB7 " + std::to_string(et) + (et == 1 ? " control token" : " control tokens") + " on it";
        if (pl.monCove > 0 && !std::strcmp(m.key, "florzen"))  // (0.82.3) Corsairs' Cove's fighters
            line += " \xC2\xB7 " + std::to_string(pl.monCove) + (pl.monCove == 1 ? " fighter" : " fighters") + " on it";
        drawText(c, FONT_XS, r.x + 14, r.y + r.h - 16, fitText(FONT_XS, line, r.w - 50), on ? theme::green : theme::faint);
    }
    void drawDetail(Canvas& c, int i, Rect r) override {
        // the card in its own landscape shape, as large as the box allows
        const float aspect = 574.f / 388.f;
        int w = r.w, h = int(float(w) / aspect);
        if (h > r.h) h = r.h, w = int(float(h) * aspect);
        monumentcard::draw(c, list_[size_t(i)].card, Rect{r.x + (r.w - w) / 2, r.y + (r.h - h) / 2, w, h}, now_);
    }
    // (0.92.01) the right column: the card upright, and whose it is and where it stands under it (the wide card squeezed in there was a
    // jumble: its parts have fixed sizes)
    void drawSide(Canvas& c, int i, Rect r) override {
        const Entry& e = list_[size_t(i)];
        const std::string at = where(e.seat);
        const bool on = !at.empty();
        monumentcard::upright(c, e.card, Rect{r.x, r.y, r.w, r.h - 24}, now_, focusOf(e.card));
        const int y = r.y + r.h - 18;
        drawFactionIcon(c, g_.players[size_t(e.seat)].faction, r.x + 2, y, 16);
        const std::string who = playerName(g_, e.seat) + (e.copied ? " (copied)" : "");
        const int x = r.x + 24 + drawText(c, FONT_SMB, r.x + 24, y + 1, fitText(FONT_SMB, who, r.w * 45 / 100), pcolours::readable(pcol(g_, e.seat))) + 10;
        drawTextAligned(c, FONT_SM, x, y + 1, r.x + r.w - 2 - x, Align::Right, fitText(FONT_SM, on ? at : "Not on the board", r.x + r.w - 2 - x), on ? theme::green : theme::dim);
    }
};

std::unique_ptr<InfoScreen> makeLawScreen(const Game& g, int human) { return std::unique_ptr<InfoScreen>(new LawScreen(g, human)); }
std::unique_ptr<InfoScreen> makeMonumentScreen(const Game& g, int human) {
    if (!factionsChosen(g)) return makeNotYetScreen(g);  // (0.89.93)
    return std::unique_ptr<InfoScreen>(new MonumentScreen(g, human));
}
std::unique_ptr<InfoScreen> makePlanetScreen(const Game& g, int human) {
    if (!factionsChosen(g)) return makeNotYetScreen(g);  // (0.89.93)
    return std::unique_ptr<InfoScreen>(new PlanetScreen(g, human));
}
std::unique_ptr<InfoScreen> makeUnitScreen(const Game& g, int human) {
    if (!factionsChosen(g)) return makeNotYetScreen(g);  // (0.89.93)
    return std::unique_ptr<InfoScreen>(new UnitScreen(g, human));
}
