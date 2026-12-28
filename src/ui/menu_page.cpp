#include "ui/menu_page.h"

#include <algorithm>

#include "gfx/font.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace menupage {

Page::Page(Canvas& c, const std::string& crumb, const std::string& back, int foot)
    : c_(c), ox_(c.viewX()), vw_(c.width()), oh_(hits::origin()), foot_(foot), clip_(c.clip()) {
    if (holo::embedded()) {  // (inside a pop-up window: the whole of its canvas, no frame)
        W = c.width();
        c.fillRect(0, 0, W, c.height(), rgb(5, 9, 16));
        in = Rect{8, 8, W - 16, c.height() - 30 - 14};
        return;
    }
    c.setView(0, c.fullWidth());
    c.resetClip();
    hits::origin() = 0;
    W = c.width();
    holo::deck(c, kTop, foot_, foot_ < 40 && W < 700 ? 5 : 12);  // (4:3: an old 640-wide layout fills the opening)
    // the name in the title's colours
    const std::string name = "Fallen Imperium";
    const bool wide = W >= 760;
    const FontData& nf = wide ? FONT_LG : FONT_MDB;
    const float ng = wide ? 2.6f : 1.6f;
    const int nw = capsWidth(nf, name, ng), ny = (kTop - nf.lineHeight) / 2;
    holo::gradient(c, nf, wide ? 34 : 24, ny, name, ng, 4, nf.lineHeight - 8);
    // Back, at the right
    int right = W - (wide ? 34 : 24);
    if (!back.empty()) {
        const int bw = textWidth(FONT_SM, back), kw = holo::keyWidth("B"), x = right - bw - kw - 6;
        holo::key(c, x, 10, "B");
        drawText(c, FONT_SM, x + kw + 6, (kTop - FONT_SM.lineHeight) / 2, back, theme::dim);
        hits::addButton(Rect{x - 6, 4, right - x + 12, kTop - 8}, Btn::B);
        right = x - 14;
    }
    // where you are, in the middle (beside the name on a narrow screen)
    const int left = (wide ? 34 : 24) + nw + 18;
    float gap = wide ? 3.f : 1.6f;
    if (capsWidth(FONT_CAPB, crumb, gap) > right - left) gap = 0.6f;
    const int cw = capsWidth(FONT_CAPB, crumb, gap);
    drawCaps(c, FONT_CAPB, std::max(left, std::min((W - cw) / 2, right - cw)), (kTop - FONT_CAPB.lineHeight) / 2, crumb, theme::text, gap);
    // the light in the console's edge
    const int lw = W / 3, ly = c.height() - foot_ + 4;
    if (foot_ >= 40) c.fillRect((W - lw) / 2, ly, lw, 2, mix(holo::tint(), rgb(255, 255, 255), 70));
    if (foot_ >= 40) c.fillRect((W - lw) / 2 - 10, ly - 1, lw + 20, 4, holo::tint(), 60);
    in = Rect{24, kTop + 10, W - 48, c.height() - kTop - foot_ - 20};
}

Page::~Page() {
    if (holo::embedded()) return;
    c_.setView(ox_, vw_);
    c_.setClip(clip_);
    hits::origin() = oh_;
}

Rect Page::panel(int w, int h) {
    w = std::min(w, in.w);
    if (h <= 0 || h > in.h) h = in.h;
    const Rect r{(W - w) / 2, in.y + (in.h - h) / 2, w, h};
    holo::glass(c_, r, 1, 0, 226);
    return Rect{r.x + 16, r.y + 12, r.w - 32, r.h - 24};
}

void Page::hints(const std::vector<std::pair<std::string, std::string>>& h, int rightRoom) {
    const int room = W - 24 - rightRoom;
    if (h.empty()) return;
    if (holo::embedded()) {
        drawHintBar(c_, h);
        return;
    }
    int gap = 20;
    const FontData* f = &FONT_SM;
    auto width = [&]() {
        int w = -gap;
        for (const auto& p : h) w += holo::keyWidth(p.first) + 6 + textWidth(*f, p.second) + gap;
        return w;
    };
    if (width() > room) gap = 12;
    if (width() > room) f = &FONT_XS;
    int x = std::max(12, (W - rightRoom - width()) / 2);
    const int y = c_.height() - 28;
    static const std::pair<const char*, Btn> kBtns[] = {{"A", Btn::A},   {"B", Btn::B},   {"X", Btn::X},         {"Y", Btn::Y},           {"L1", Btn::L1},   {"R1", Btn::R1},
                                                        {"L2", Btn::L2}, {"R2", Btn::R2}, {"START", Btn::Start}, {"SELECT", Btn::Select}, {"MENU", Btn::Menu}};
    for (const auto& p : h) {
        const int x0 = x;
        x += holo::key(c_, x, y + 1, p.first) + 6;
        x += drawText(c_, *f, x, y + (16 - f->lineHeight) / 2, p.second, theme::dim);
        for (const auto& b : kBtns)
            if (p.first == b.first) hits::addButton(Rect{x0 - 4, y - 4, x - x0 + 8, 24}, b.second);
        x += gap;
    }
}

int tabs(Canvas& c, int x, int y, const std::vector<std::string>& names, int sel, const std::function<void(int)>& pick, bool focus) {
    for (int i = 0; i < int(names.size()); ++i) {
        const int w = capsWidth(FONT_CAP, names[size_t(i)], 1.2f) + 22;
        const Rect r{x, y, w, 22};
        const bool on = i == sel;
        holo::button(c, r, "", "", on ? holo::Btn_::On : holo::Btn_::Plain);
        if (on && focus) c.frameRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, holo::trim(), 1);
        drawCaps(c, FONT_CAP, x + 11, y + (22 - FONT_CAP.lineHeight) / 2, names[size_t(i)], on ? theme::text : theme::dim, 1.2f);
        if (!on) hits::addAction(r, [pick, i]() { pick(i); });
        x += w + 6;
    }
    return x;
}

void tick(Canvas& c, int x, int y, bool on, bool enabled) {
    c.fillRect(x, y, 14, 14, on ? mix(rgb(8, 16, 26), holo::tint(), enabled ? 150 : 60) : rgb(8, 14, 22), 235);
    c.frameRect(x, y, 14, 14, enabled ? holo::tint() : theme::border, 1);
    if (on) {
        const uint32_t w = enabled ? rgb(255, 255, 255) : theme::dim;
        c.line(float(x) + 3.f, float(y) + 7.f, float(x) + 6.f, float(y) + 10.5f, w, 1.8f);
        c.line(float(x) + 6.f, float(y) + 10.5f, float(x) + 11.f, float(y) + 3.8f, w, 1.8f);
    }
}

int words(Canvas& c, const FontData& f, int x, int y, int w, const std::string& text, uint32_t col, int lines, int lineH) {
    if (lineH <= 0) lineH = f.lineHeight;
    std::vector<std::string> ls = wrapText(f, text, w);
    if (lines > 0 && int(ls.size()) > lines) {
        ls.resize(size_t(lines));
        ls.back() = fitText(f, ls.back() + " ...", w);
    }
    for (const std::string& l : ls) drawText(c, f, x, y, l, col), y += lineH;
    return y;
}

}  // namespace menupage
