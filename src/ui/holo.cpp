#include "ui/holo.h"

#include <algorithm>
#include <cmath>

#include "core/input.h"
#include "ui/hits.h"
#include "ui/retro.h"
#include "ui/theme.h"

namespace holo {
namespace {
// Classic (and Simplistic), Retrowave, Voidfall, Cosmic Hatred, Artificial - the drafts' board "Hologram tint per tileset"
const Palette kClassic{rgb(111, 216, 255), rgb(212, 172, 82), rgb(46, 57, 70)};
const Palette kRetro{rgb(255, 79, 216), rgb(63, 240, 255), rgb(52, 41, 80)};
const Palette kVoidfall{rgb(255, 176, 64), rgb(255, 122, 78), rgb(62, 52, 46)};
const Palette kHatred{rgb(255, 84, 84), rgb(232, 217, 196), rgb(60, 34, 42)};
const Palette kArtificial{rgb(52, 245, 230), rgb(255, 104, 188), rgb(36, 43, 68)};

const uint32_t kInk = rgb(6, 12, 22);  // the dark under the glass

// a filled polygon from points
void poly(Canvas& c, std::initializer_list<std::pair<float, float>> p, uint32_t col, int a = 255) {
    float xs[12], ys[12];
    int n = 0;
    for (const auto& q : p) {
        if (n == 12) break;
        xs[n] = q.first;
        ys[n++] = q.second;
    }
    c.fillPolygon(xs, ys, n, col, a);
}
void outline(Canvas& c, std::initializer_list<std::pair<float, float>> p, uint32_t col, float t, int a = 255) {
    const auto* b = p.begin();
    const size_t n = p.size();
    for (size_t i = 0; i < n; ++i) c.line(b[i].first, b[i].second, b[(i + 1) % n].first, b[(i + 1) % n].second, col, t, a);
}
}  // namespace

const Palette& palette() {
    switch (retro::tileset()) {
        case 1: return kRetro;
        case 2: return kVoidfall;
        case 3: return kHatred;
        case 4: return kArtificial;
        default: return kClassic;
    }
}
uint32_t tint() { return palette().tint; }
uint32_t trim() { return palette().trim; }
uint32_t tintText() { return mix(palette().tint, rgb(255, 255, 255), 60); }

void refresh() {
    static int was = -2;
    const int now = on() ? retro::tileset() : -1;
    if (now == was) return;
    was = now;
    if (now < 0) {
        theme::bg = theme::old::bg, theme::bgTop = theme::old::bgTop, theme::panel = theme::old::panel, theme::panelHi = theme::old::panelHi;
        theme::border = theme::old::border, theme::dim = theme::old::dim, theme::faint = theme::old::faint, theme::cyan = theme::old::cyan;
        return;
    }
    const Palette& p = palette();
    theme::bg = rgb(3, 6, 11);
    theme::bgTop = mix(rgb(6, 12, 22), p.tint, 14);
    theme::panel = mix(kInk, p.tint, 18);
    theme::panelHi = mix(kInk, p.tint, 62);
    theme::border = mix(kInk, p.tint, 96);
    theme::dim = rgb(159, 176, 195);
    theme::faint = rgb(118, 134, 154);
    theme::cyan = mix(p.tint, rgb(255, 255, 255), 40);
}

void glass(Canvas& c, Rect r, int bright, uint32_t edge, int alpha, bool panel) {
    if (r.w <= 2 || r.h <= 2) return;
    if (panel) hits::addPanel(r);
    const uint32_t t = tint();
    // lit from the top: bands of a slowly darker glass (a gradient with transparency)
    const int bands = std::max(1, std::min(10, r.h / 10));
    const int top = bright == 0 ? 30 : bright == 1 ? 46 : 66, low = bright == 0 ? 4 : bright == 1 ? 12 : 24;
    for (int i = 0; i < bands; ++i) {
        const int y0 = r.y + r.h * i / bands, y1 = r.y + r.h * (i + 1) / bands;
        const int k = top + (low - top) * i / std::max(1, bands - 1);
        c.fillRect(r.x, y0, r.w, y1 - y0, mix(kInk, t, k), alpha - (bright == 2 ? 26 : 8) * i / bands);
    }
    // the scan lines: one real pixel every four of the draft's (2.6 units)
    const Rect px = c.toPx(r);
    const int step = std::max(3, int(std::lround(2.6f * c.scale())));
    for (int y = px.y + step; y < px.y + px.h - 1; y += step) c.pxFillRect(px.x, y, px.x + px.w, y + 1, t, bright == 2 ? 24 : 14);
    const uint32_t e = edge ? edge : t;
    const int ea = edge ? 220 : bright == 2 ? 170 : bright == 1 ? 130 : 96;
    const int pt = std::max(1, int(std::lround(0.6f * c.scale())));
    c.pxFillRect(px.x, px.y, px.x + px.w, px.y + pt, e, ea);
    c.pxFillRect(px.x, px.y + px.h - pt, px.x + px.w, px.y + px.h, e, ea);
    c.pxFillRect(px.x, px.y + pt, px.x + pt, px.y + px.h - pt, e, ea);
    c.pxFillRect(px.x + px.w - pt, px.y + pt, px.x + px.w, px.y + px.h - pt, e, ea);
}

void metal(Canvas& c, Rect r, uint32_t line, int alpha) {
    if (r.w <= 0 || r.h <= 0) return;
    const uint32_t m = palette().metal, lo = mix(m, rgb(8, 11, 16), 170);
    const int bands = std::max(2, std::min(12, r.h / 2));
    for (int i = 0; i < bands; ++i) {
        const int y0 = r.y + r.h * i / bands, y1 = r.y + r.h * (i + 1) / bands;
        c.fillRect(r.x, y0, r.w, y1 - y0, mix(m, lo, 255 * i / (bands - 1)), alpha);
    }
    c.hline(r.x, r.x + r.w - 1, r.y, mix(m, rgb(255, 255, 255), 46), alpha * 150 / 255);
    // the lit line, a soft glow under it
    const Rect px = c.toPx(r);
    const uint32_t l = line ? line : tint();
    const int t = std::max(1, int(std::lround(1.1f * c.scale())));
    c.pxFillRect(px.x, px.y + px.h - t, px.x + px.w, px.y + px.h, l, 200);
    for (int i = 0; i < 3; ++i) c.pxFillRect(px.x, px.y + px.h + i * t, px.x + px.w, px.y + px.h + (i + 1) * t, l, 46 - 15 * i);
}

int caption(Canvas& c, Rect r, const std::string& title, const std::string& sub, uint32_t line, int rightPad) {
    metal(c, r, line);
    const int ty = r.y + (r.h - FONT_CAPB.lineHeight) / 2;
    int room = r.w - 20 - rightPad;
    const int tw = capsWidth(FONT_CAPB, title, 1.7f);
    int right = r.x + r.w - 10 - rightPad;
    if (!sub.empty()) {
        const std::string s = fitText(FONT_XS, sub, std::max(0, room - tw - 16));
        if (s.size() > 4 || s == sub) {
            const int sw = textWidth(FONT_XS, s);
            drawText(c, FONT_XS, right - sw, r.y + (r.h - FONT_XS.lineHeight) / 2, s, theme::dim);
            right -= sw + 10;
            room -= sw + 10;
        }
    }
    if (tw <= room) {
        drawCaps(c, FONT_CAPB, r.x + 10, ty, title, theme::text, 1.7f);
    } else if (capsWidth(FONT_CAPB, title, 0.6f) <= room) {
        drawCaps(c, FONT_CAPB, r.x + 10, ty, title, theme::text, 0.6f);
    } else {
        drawText(c, FONT_SMB, r.x + 10, r.y + (r.h - FONT_SMB.lineHeight) / 2, fitText(FONT_SMB, title, room), theme::text);
    }
    return right;
}

void emitter(Canvas& c, Rect w) {
    if (w.w < 60) return;
    const int y = w.y - 6, x = w.x + 12, ew = w.w - 24;
    const uint32_t m = palette().metal, t = tint();
    c.fillRect(x, y, ew, 5, mix(m, rgb(255, 255, 255), 24));
    c.fillRect(x, y + 3, ew, 2, mix(m, rgb(0, 0, 0), 120));
    const int lx = x + ew / 8, lw = ew - ew / 4;
    c.fillRect(lx - 3, y - 1, lw + 6, 6, t, 40);
    c.fillRect(lx, y + 1, lw, 2, mix(t, rgb(255, 255, 255), 90));
}

Rect window(Canvas& c, Rect r, const std::string& title, const std::string& sub, uint32_t line, bool withEmitter) {
    hits::addPanel(r);
    if (withEmitter) emitter(c, r);
    glass(c, Rect{r.x, r.y + kCapH, r.w, r.h - kCapH}, 0, line, 250, false);
    caption(c, Rect{r.x, r.y, r.w, kCapH}, title, sub, line);
    return Rect{r.x, r.y + kCapH, r.w, r.h - kCapH};
}

int nearest(const std::vector<Rect>& v, int at, int dx, int dy) {
    if (at < 0 || at >= int(v.size())) return -1;
    const Rect& a = v[size_t(at)];
    const int ax = a.x + a.w / 2, ay = a.y + a.h / 2;
    int best = -1;
    float score = 1e9f;
    for (int i = 0; i < int(v.size()); ++i) {
        if (i == at) continue;
        const int bx = v[size_t(i)].x + v[size_t(i)].w / 2, by = v[size_t(i)].y + v[size_t(i)].h / 2;
        const float along = float(dx ? (bx - ax) * dx : (by - ay) * dy), off = float(dx ? std::abs(by - ay) : std::abs(bx - ax));
        if (along < 4.f || (dx && off > float(a.h) * 0.6f)) continue;
        const float s = along + off * (dx ? 2.f : 0.7f);
        if (s < score) score = s, best = i;
    }
    return best;
}

void gradient(Canvas& c, const FontData& f, int x, int y, const std::string& s, float gap, int top, int span) {
    const Rect clip = c.clip();
    const int w = capsWidth(f, s, gap) + 6, bands = std::max(4, std::min(24, span));
    for (int k = 0; k < bands; ++k) {
        const int y0 = k == 0 ? y - 2 : y + top + span * k / bands, y1 = k == bands - 1 ? y + f.lineHeight + 4 : y + top + span * (k + 1) / bands;
        if (y1 <= y0) continue;
        c.setClip(Rect{x - 3, y0, w, y1 - y0});
        drawCaps(c, f, x, y, s, mix(rgb(238, 80, 17), rgb(250, 212, 31), 255 * k / (bands - 1)), gap);
    }
    c.setClip(clip);
}

bool& embedded() {
    static bool e = false;
    return e;
}

Rect page(Canvas& c, const std::string& title, const std::string& sub, int maxW, Rect* at) {
    if (embedded()) {
        const Rect r{1, 1, c.width() - 2, c.height() - 30};
        if (at) *at = r;
        if (sub.empty()) {
            glass(c, r, 0, 0, 240);
            return Rect{r.x + 1, r.y + 4, r.w - 2, r.h - 5};
        }
        const Rect in = window(c, r, "", "", 0, false);  // (its title is on the pop-up window's own bar: the words beside it stay)
        drawText(c, FONT_SM, r.x + 12, r.y + (kCapH - FONT_SM.lineHeight) / 2, fitText(FONT_SM, sub, r.w - 24), theme::dim);
        return in;
    }
    const int W = c.width(), w = std::min(W - 20, maxW);
    c.fillRect(0, 24, W, c.height() - 24, rgb(0, 0, 0), 150);
    hits::addBlock(Rect{0, 0, W, c.height()});
    const Rect r{(W - w) / 2, 35, w, c.height() - 28 - 35 - 5};
    if (at) *at = r;
    return window(c, r, title, sub);
}

void console(Canvas& c, Rect r) {
    hits::addPanel(r);
    const uint32_t m = palette().metal, lo = mix(m, rgb(8, 11, 16), 190);
    const float x = float(r.x), y = float(r.y), w = float(r.w), h = float(r.h), cut = std::min(12.f, h * 0.4f);
    // (narrower at the top: bands, each a little wider than the one above)
    const int bands = 9;
    for (int i = 0; i < bands; ++i) {
        const float a = float(i) / bands, b = float(i + 1) / bands;
        const float xa = cut * (1.f - a), xb = cut * (1.f - b);
        poly(c, {{x + xa, y + h * a}, {x + w - xa, y + h * a}, {x + w - xb, y + h * b + 0.6f}, {x + xb, y + h * b + 0.6f}}, mix(m, lo, 255 * i / (bands - 1)));
    }
    c.line(x + cut, y, x + w - cut, y, tint(), 1.3f, 210);
    c.line(x + cut, y, x, y + h, mix(m, rgb(255, 255, 255), 40), 0.8f, 160);
    c.line(x + w - cut, y, x + w, y + h, mix(m, rgb(255, 255, 255), 40), 0.8f, 160);
}

void deck(Canvas& c, int top, int bottom, int side) {
    const int W = c.width(), H = c.height();
    const uint32_t m = palette().metal, lo = mix(m, rgb(8, 11, 16), 200);
    const int cut = 20;
    auto shadeAt = [&](int y) { return mix(m, lo, std::min(255, y * 330 / std::max(1, H))); };
    // the bars and the sides, in bands down the screen
    for (int y = 0; y < H; y += 6) {
        const uint32_t col = shadeAt(y);
        const int h = std::min(6, H - y);
        if (y < top || y >= H - bottom) {
            c.fillRect(0, y, W, h, col);
        } else {
            c.fillRect(0, y, side, h, col);
            c.fillRect(W - side, y, side, h, col);
        }
    }
    // (the bars end where the opening begins, not at a band's edge)
    c.fillRect(0, top - 6, W, 6, shadeAt(top - 6));
    c.fillRect(0, H - bottom, W, 6, shadeAt(H - bottom));
    const float l = float(side), r = float(W - side), t = float(top), b = float(H - bottom), k = float(cut);
    poly(c, {{l, t}, {l + k, t}, {l, t + k}}, shadeAt(top));
    poly(c, {{r, t}, {r - k, t}, {r, t + k}}, shadeAt(top));
    poly(c, {{l, b}, {l + k, b}, {l, b - k}}, shadeAt(H - bottom - 6));
    poly(c, {{r, b}, {r - k, b}, {r, b - k}}, shadeAt(H - bottom - 6));
    outline(c, {{l + k, t}, {r - k, t}, {r, t + k}, {r, b - k}, {r - k, b}, {l + k, b}, {l, b - k}, {l, t + k}}, tint(), 1.1f, 150);
}

int keyWidth(const std::string& l) { return std::max(16, textWidth(FONT_XS, keyLabel(l)) + 9); }

int key(Canvas& c, int x, int y, const std::string& l, bool onTrim) {
    const int w = keyWidth(l), h = 14;
    const uint32_t ink = rgb(14, 20, 28);
    if (onTrim) {
        c.fillRoundRect(x, y, w, h, 2, mix(trim(), ink, 40));
        c.frameRoundRect(x, y, w, h, 2, ink, 1, 190);
        c.fillRect(x + 1, y + h - 2, w - 2, 1, ink, 190);
        drawTextAligned(c, FONT_XS, x, y - 1, w, Align::Center, keyLabel(l), ink);
        return w;
    }
    c.fillRoundRect(x, y, w, h, 2, rgb(90, 107, 128));
    c.fillRoundRect(x + 1, y + 1, w - 2, h - 4, 2, rgb(20, 28, 39));
    drawTextAligned(c, FONT_XS, x, y - 1, w, Align::Center, keyLabel(l), rgb(219, 230, 242));
    return w;
}

int buttonWidth(const std::string& label, const std::string& keyName, bool caps) {
    const int tw = caps ? capsWidth(FONT_CAPB, label, 1.3f) : textWidth(FONT_SM, label);
    return tw + 20 + (keyName.empty() ? 0 : keyWidth(keyName) + 7);
}

void button(Canvas& c, Rect r, const std::string& label, const std::string& keyName, Btn_ st, bool caps) {
    const uint32_t t = tint();
    const uint32_t ink = rgb(16, 22, 30);
    const bool prim = st == Btn_::Primary;
    if (prim) {
        const float x = float(r.x), y = float(r.y), w = float(r.w), h = float(r.h), k = std::min(8.f, h * 0.35f);
        poly(c, {{x + k, y}, {x + w, y}, {x + w, y + h - k}, {x + w - k, y + h}, {x, y + h}, {x, y + k}}, trim());
        c.line(x + k, y + 0.6f, x + w, y + 0.6f, mix(trim(), rgb(255, 255, 255), 90), 1.f, 200);
    } else {
        const uint32_t accent = st == Btn_::Good ? theme::green : st == Btn_::Bad ? theme::red : t;
        const uint32_t base = rgb(14, 22, 34);
        c.fillRect(r.x, r.y, r.w, r.h, st == Btn_::On ? mix(base, t, 58) : st == Btn_::Good || st == Btn_::Bad ? mix(base, accent, 60) : base, 235);
        c.frameRect(r.x, r.y, r.w, r.h, st == Btn_::Plain || st == Btn_::Off ? rgb(47, 62, 80) : accent, 1, st == Btn_::Off ? 150 : 255);
    }
    const uint32_t col = prim ? ink : st == Btn_::Off ? theme::faint : rgb(226, 236, 246);
    const int kw = keyName.empty() ? 0 : keyWidth(keyName) + 7;
    const FontData& f = caps ? FONT_CAPB : FONT_SM;
    std::string s = label;
    int tw = caps ? capsWidth(f, s, 1.3f) : textWidth(f, s);
    float track = 1.3f;
    if (caps && tw > r.w - kw - 8) track = 0.4f, tw = capsWidth(f, s, track);
    if (tw > r.w - kw - 6) s = fitText(f, s, r.w - kw - 6), tw = caps ? capsWidth(f, s, track) : textWidth(f, s);
    int x = r.x + (r.w - tw - kw) / 2;
    const int ty = r.y + (r.h - f.lineHeight) / 2;
    if (caps) drawCaps(c, f, x, ty, s, col, track);
    else drawText(c, f, x, ty, s, col);
    if (kw) key(c, x + tw + 7, r.y + (r.h - 14) / 2, keyName, prim);
}

void row(Canvas& c, Rect r, bool strong, int alpha) {
    const uint32_t t = tint();
    c.fillRect(r.x, r.y, r.w, r.h, t, (strong ? 52 : 26) * alpha / 255);
    if (strong) {
        const Rect px = c.toPx(r);
        const int pt = std::max(1, int(std::lround(0.7f * c.scale())));
        const int a = 190 * alpha / 255;
        c.pxFillRect(px.x, px.y, px.x + px.w, px.y + pt, t, a);
        c.pxFillRect(px.x, px.y + px.h - pt, px.x + px.w, px.y + px.h, t, a);
        c.pxFillRect(px.x, px.y + pt, px.x + pt, px.y + px.h - pt, t, a);
        c.pxFillRect(px.x + px.w - pt, px.y + pt, px.x + px.w, px.y + px.h - pt, t, a);
    }
}

int label(Canvas& c, int x, int y, const std::string& s, bool light) { return drawCaps(c, FONT_CAP, x, y, s, light ? tintText() : trim(), 1.5f); }

void rule(Canvas& c, int x0, int x1, int y, int alpha) { c.hline(x0, x1, y, tint(), alpha); }

}  // namespace holo
