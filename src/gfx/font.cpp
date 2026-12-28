#include "gfx/font.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "gfx/drawlist.h"
#include "gfx/font_data.inc"
#include "gfx/hdfont.h"

namespace {

// Decode one UTF-8 code point; advances i. Invalid bytes become '?'.
uint32_t nextCp(const std::string& s, size_t& i) {
    unsigned char c = (unsigned char)s[i++];
    if (c < 0x80) return c;
    int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : -1;
    if (extra < 0) return '?';
    uint32_t cp = c & (0x3F >> extra);
    for (int k = 0; k < extra; ++k) {
        if (i >= s.size()) return '?';
        cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
    }
    return cp;
}

const GlyphInfo* findGlyph(const FontData& f, uint32_t cp) {
    if (cp >= 32 && cp < 127) return &f.glyphs[cp - 32];  // ASCII is stored first, in order
    for (int i = 95; i < f.count; ++i)
        if (f.glyphs[i].cp == cp) return &f.glyphs[i];
    return &f.glyphs['?' - 32];
}

}  // namespace

const FontData FONT_CAP = {10, FONT_XS.ascent, FONT_XS.lineHeight, FONT_XS.count, FONT_XS.glyphs, FONT_XS.bits};
const FontData FONT_CAPB = {12, FONT_SMB.ascent, FONT_SMB.lineHeight, FONT_SMB.count, FONT_SMB.glyphs, FONT_SMB.bits};

int textWidth(const FontData& f, const std::string& s) {
    if (hdfont::uiFace(f)) {  // (the PC interface's letters have their own widths)
        float w = 0.f;
        for (size_t i = 0; i < s.size();) w += hdfont::uiAdvance(f, nextCp(s, i));
        return int(std::ceil(w - 0.05f));
    }
    int w = 0;
    for (size_t i = 0; i < s.size();) w += findGlyph(f, nextCp(s, i))->adv;
    return w;
}

static int s_halo = 0;
TextHalo::TextHalo(int alpha) : prev_(s_halo) { s_halo = alpha; }
TextHalo::~TextHalo() { s_halo = prev_; }

int drawText(Canvas& c, const FontData& f, int x, int y, const std::string& s, uint32_t color, int alpha) {
    if (s_halo > 0 && alpha > 0) {
        const int h = s_halo, ha = h * alpha / 255;
        s_halo = 0;
        drawText(c, f, x + 1, y, s, 0, ha);
        drawText(c, f, x - 1, y, s, 0, ha);
        drawText(c, f, x, y + 1, s, 0, ha);
        drawText(c, f, x, y - 1, s, 0, ha);
        s_halo = h;
    }
    if (!c.unscaled() && hdfont::available()) {
        // the sharp picture (0.27.0): glyphs rasterised at the real size, spaced so the line
        // is exactly as wide as on the 640x480 screen (the layout never changes)
        const float sc = c.scale();
        std::vector<const hdfont::Glyph*> gs;
        float natural = 0;
        for (size_t i = 0; i < s.size();) {
            const hdfont::Glyph* g = hdfont::glyph(f, nextCp(s, i), sc);
            gs.push_back(g);
            if (g) natural += g->adv;
        }
        const int lw = textWidth(f, s);
        const float k = natural > 0.f && !hdfont::uiFace(f) ? float(lw) * sc / natural : 1.f;
        const int baseline = int(std::floor(float(y + f.ascent) * sc + 0.5f));
        float pen = float(c.X(x));
        const Rect cl = c.recording() ? c.pxClip() : Rect{};
        for (const hdfont::Glyph* g : gs) {
            if (!g) continue;
            const int gx = int(std::floor(pen + 0.5f)) + g->xo, gy = baseline + g->yo;
            if (c.recording()) {  // (0.91.4: the graphics card draws the letter from its own copy)
                if (g->w > 0 && g->h > 0 && alpha > 0 && gx < cl.x + cl.w && gy < cl.y + cl.h && gx + g->w > cl.x && gy + g->h > cl.y) {
                    dl::Tex t;
                    t.key = g->id ^ 0x6C79ull << 48;
                    t.w = t.stride = g->w;
                    t.h = g->h;
                    t.fmt = dl::Tex::Alpha8;
                    t.data = g->bits.data();
                    dl::Cmd& cmd = c.record(int(dl::Op::Glyph));
                    cmd.tex = c.recorder()->addTex(t);
                    cmd.i[0] = gx, cmd.i[1] = gy, cmd.color = color & 0xFFFFFFu, cmd.alpha = alpha;
                }
                pen += g->adv * k;
                continue;
            }
            for (int j = 0; j < g->h; ++j)
                for (int q = 0; q < g->w; ++q) {
                    const int a = g->bits[size_t(j) * size_t(g->w) + size_t(q)];
                    if (a) c.pxPixel(gx + q, gy + j, color, alpha >= 255 ? a : (a * alpha) / 255);
                }
            pen += g->adv * k;
        }
        return lw;
    }
    const int baseline = y + f.ascent;
    int pen = x;
    for (size_t i = 0; i < s.size();) {
        const GlyphInfo* g = findGlyph(f, nextCp(s, i));
        const uint8_t* src = f.bits + g->off;
        const int gx = pen + g->xo, gy = baseline + g->yo;
        if (c.recording() && c.unscaled()) {  // (0.91.4: the letters of the 640x480 picture, recorded the same way)
            const Rect cl = c.pxClip();
            const int px = gx + c.viewX();
            if (g->w > 0 && g->h > 0 && alpha > 0 && px < cl.x + cl.w && gy < cl.y + cl.h && px + g->w > cl.x && gy + g->h > cl.y) {
                dl::Tex t;
                t.key = uint64_t(uintptr_t(src)) ^ 0x626Dull << 48;
                t.w = t.stride = g->w;
                t.h = g->h;
                t.fmt = dl::Tex::Alpha8;
                t.data = src;
                dl::Cmd& cmd = c.record(int(dl::Op::Glyph));
                cmd.tex = c.recorder()->addTex(t);
                cmd.i[0] = px, cmd.i[1] = gy, cmd.color = color & 0xFFFFFFu, cmd.alpha = alpha;
            }
            pen += g->adv;
            continue;
        }
        for (int j = 0; j < g->h; ++j) {
            for (int k = 0; k < g->w; ++k) {
                int a = src[j * g->w + k];
                if (a) c.pixel(gx + k, gy + j, color, alpha >= 255 ? a : (a * alpha) / 255);
            }
        }
        pen += g->adv;
    }
    return pen - x;
}

int drawTextAligned(Canvas& c, const FontData& f, int x, int y, int w, Align al, const std::string& s,
                    uint32_t color, int alpha) {
    int tw = textWidth(f, s);
    int px = al == Align::Left ? x : al == Align::Center ? x + (w - tw) / 2 : x + w - tw;
    return drawText(c, f, px, y, s, color, alpha);
}

int drawTextShadow(Canvas& c, const FontData& f, int x, int y, const std::string& s, uint32_t color,
                   uint32_t shadow) {
    drawText(c, f, x + 1, y + 1, s, shadow, 200);
    return drawText(c, f, x, y, s, color);
}

std::vector<std::string> wrapText(const FontData& f, const std::string& s, int maxW) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flushWord = [&]() {
        if (word.empty()) return;
        std::string cand = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(f, cand) > maxW) {
            lines.push_back(line);
            line = word;
        } else {
            line = cand;
        }
        word.clear();
    };
    for (char ch : s) {
        if (ch == ' ') {
            flushWord();
        } else if (ch == '\n') {
            flushWord();
            lines.push_back(line);
            line.clear();
        } else {
            word += ch;
        }
    }
    flushWord();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

std::string fitText(const FontData& f, const std::string& s, int maxW) {
    if (textWidth(f, s) <= maxW) return s;
    std::string t = s;
    while (!t.empty()) {
        // drop one UTF-8 code point from the end
        size_t n = t.size() - 1;
        while (n > 0 && ((unsigned char)t[n] & 0xC0) == 0x80) --n;
        t.erase(n);
        if (textWidth(f, t + "\xE2\x80\xA6") <= maxW) return t + "\xE2\x80\xA6";
    }
    return t;
}

FitWrap fitWrap(std::initializer_list<const FontData*> fonts, const std::string& s, int maxW, int maxH, int extraGap) {
    FitWrap r{nullptr, {}, false, 0};
    for (const FontData* f : fonts) {
        r.font = f;
        r.step = f->lineHeight + extraGap;
        r.lines = wrapText(*f, s, maxW);
        r.fits = int(r.lines.size()) * r.step - extraGap <= maxH;
        if (r.fits) break;
    }
    return r;
}

std::string narrowName(const FontData& f, const std::string& name, int maxW) {
    if (textWidth(f, name) <= maxW) return name;
    std::string rest = name.compare(0, 4, "The ") == 0 ? name.substr(4) : name;
    const size_t sp = rest.find(' ');
    const std::string first = sp == std::string::npos ? rest : rest.substr(0, sp);
    return textWidth(f, first) <= maxW ? first : fitText(f, first, maxW);
}

namespace {
std::string upper(const std::string& s) {
    std::string u = s;
    for (char& ch : u)
        if (ch >= 'a' && ch <= 'z') ch = char(ch - 32);
    return u;
}
}  // namespace

int capsWidth(const FontData& f, const std::string& s, float track) {
    const std::string u = upper(s);
    if (!hdfont::uiFace(f)) return textWidth(f, u);
    float w = 0.f;
    for (size_t i = 0; i < u.size();) w += hdfont::uiAdvance(f, nextCp(u, i)) + track;
    return int(std::ceil(std::max(0.f, w - track)));
}

int drawCaps(Canvas& c, const FontData& f, int x, int y, const std::string& s, uint32_t color, float track, int alpha) {
    const std::string u = upper(s);
    if (c.unscaled() || !hdfont::uiFace(f)) return drawText(c, f, x, y, u, color, alpha);
    if (s_halo > 0 && alpha > 0) {
        const int h = s_halo;
        s_halo = 0;
        for (const auto& d : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) drawCaps(c, f, x + d.first, y + d.second, s, 0, track, h * alpha / 255);
        s_halo = h;
    }
    // letter by letter, each at its own real pixel
    const float sc = c.scale();
    float pen = 0.f;
    const int baseline = int(std::floor(float(y + f.ascent) * sc + 0.5f)), x0 = c.X(x);
    const Rect cl = c.recording() ? c.pxClip() : Rect{};
    for (size_t i = 0; i < u.size();) {
        const uint32_t cp = nextCp(u, i);
        const hdfont::Glyph* g = hdfont::glyph(f, cp, sc);
        if (g) {
            const int gx = x0 + int(std::floor(pen * sc + 0.5f)) + g->xo, gy = baseline + g->yo;
            if (c.recording()) {
                if (g->w > 0 && g->h > 0 && alpha > 0 && gx < cl.x + cl.w && gy < cl.y + cl.h && gx + g->w > cl.x && gy + g->h > cl.y) {
                    dl::Tex t;
                    t.key = g->id ^ 0x6C79ull << 48;
                    t.w = t.stride = g->w;
                    t.h = g->h;
                    t.fmt = dl::Tex::Alpha8;
                    t.data = g->bits.data();
                    dl::Cmd& cmd = c.record(int(dl::Op::Glyph));
                    cmd.tex = c.recorder()->addTex(t);
                    cmd.i[0] = gx, cmd.i[1] = gy, cmd.color = color & 0xFFFFFFu, cmd.alpha = alpha;
                }
            } else {
                for (int j = 0; j < g->h; ++j)
                    for (int q = 0; q < g->w; ++q) {
                        const int a = g->bits[size_t(j) * size_t(g->w) + size_t(q)];
                        if (a) c.pxPixel(gx + q, gy + j, color, alpha >= 255 ? a : (a * alpha) / 255);
                    }
            }
        }
        pen += hdfont::uiAdvance(f, cp) + track;
    }
    return int(std::ceil(std::max(0.f, pen - track)));
}
