#include "ui/art_card.h"

#include "gfx/look.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "engine/data.h"
#include "gfx/drawlist.h"
#include "gfx/font.h"
#include "gfx/image.h"
#include "gfx/picture.h"
#include "ui/theme.h"

namespace artcard {
using namespace ti;

namespace {

// ------------------------------------------------------------------ the pictures (as monument_card.cpp: palette indices, loaded
// when first shown, the least recently drawn dropped first - on the Miyoo at most 6 stay loaded: 1.7 MB each)
struct Strip {
    std::string name;
    std::vector<uint8_t> idx;
    uint32_t pal[256] = {};
    int w = 0, h = 0, frames = 0;
    bool ok = false;
    uint32_t used = 0;
    // the last frame scaled for drawing (real pixels)
    Image cache;
    int cacheFrame = -1, cacheW = 0, cacheH = 0, cacheY0 = 0, cacheY1 = 0;
    uint32_t loads = 0;  // (0.91.5) bumped each time its picture is loaded (the graphics card's copy)
};
std::deque<Strip> g_strips;  // (0.91.5: a deque - a recorded piece keeps a pointer to its strip)
uint32_t g_clock = 0;
#ifdef __arm__
constexpr size_t kMaxLoaded = 6;
#else
constexpr size_t kMaxLoaded = 80;
#endif

bool loadFile(const std::string& path, Image& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<unsigned char> b;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + n);
    std::fclose(f);
    return decodePicture(b.data(), b.size(), out);
}

void palettize(const Image& img, Strip& s) {
    s.w = img.w, s.h = img.h;
    s.idx.assign(size_t(img.w) * size_t(img.h), 0);
    std::vector<uint32_t> keys(1024, 0);
    std::vector<uint16_t> vals(1024, 0);
    int used = 0;
    for (size_t i = 0; i < img.px.size(); ++i) {
        const uint32_t v = img.px[i] | 0xFF000000u;
        size_t h = size_t((v * 2654435761u) >> 22);
        while (vals[h] && keys[h] != v) h = (h + 1) & 1023;
        if (!vals[h]) {
            keys[h] = v;
            if (used < 256) s.pal[used] = v, vals[h] = uint16_t(++used);
            else vals[h] = 256;
        }
        s.idx[i] = uint8_t(vals[h] - 1);
    }
}

std::string nameOf(Kind k, int index) {
    if (k == Kind::Objective) return index >= 0 && index < kObjectiveCount ? std::string("obj_") + kObjectives[index].key : std::string();
    return index >= 0 && index < kRelicCount ? std::string("relic_") + kRelics[index].key : std::string();
}

Strip* stripNamed(const std::string& name, int cardW) {
    if (name.empty()) return nullptr;
    ++g_clock;
    for (Strip& s : g_strips)
        if (s.name == name) {
            s.used = g_clock;
            return s.ok ? &s : nullptr;
        }
    size_t loaded = 0;
    for (const Strip& s : g_strips) loaded += s.ok ? 1 : 0;
    while (loaded >= kMaxLoaded) {
        size_t old = g_strips.size();
        for (size_t i = 0; i < g_strips.size(); ++i)
            if (g_strips[i].ok && (old == g_strips.size() || g_strips[i].used < g_strips[old].used)) old = i;
        if (old == g_strips.size()) break;
        g_strips[old].ok = false;  // (kept as "known": its file is there; reloaded when shown again)
        g_strips[old].idx.clear();
        g_strips[old].idx.shrink_to_fit();
        g_strips[old].cache = Image();
        g_strips[old].cacheFrame = -1;
        g_strips[old].frames = -2;
        --loaded;
    }
    Strip* s = nullptr;
    for (Strip& t : g_strips)
        if (t.name == name) s = &t;
    if (!s) {
        g_strips.push_back(Strip());
        s = &g_strips.back();
        s->name = name;
    }
    s->used = g_clock;
    Image img;
    const bool ok = (loadFile("cards/" + name + ".png", img) || loadFile("assets/cards/" + name + ".png", img)) && img.h == kH &&
                    img.w >= cardW && img.w % cardW == 0;
    if (!ok) {
        s->frames = -1;
        return nullptr;
    }
    palettize(img, *s);
    s->frames = img.w / cardW;
    s->ok = true;
    ++s->loads;
    return s;
}

// Sharp-bilinear scaling of frame `frame` rows y0..y1 of the strip to pw x ph real pixels: every source pixel stays a crisp block,
// only the 1-pixel seams between blocks are blended (no uneven pixel sizes at scales like 1.76x). Cached per strip.
const Image& scaled(Strip& s, int cardW, int frame, int pw, int ph, int y0, int y1) {
    if (s.cacheFrame == frame && s.cacheW == pw && s.cacheH == ph && s.cacheY0 == y0 && s.cacheY1 == y1) return s.cache;
    s.cache.w = pw, s.cache.h = ph;
    s.cache.px.assign(size_t(pw) * size_t(ph), 0xFF000000u);
    const float kx = float(pw) / float(cardW), ky = float(ph) / float(y1 - y0);
    const int base = frame * cardW;
    auto axis = [](float u, float k, int n, int& i0, int& i1, int& w1) {  // the two source pixels and the weight of the second (0..256)
        const float p = u - 0.5f;
        const float fl = std::floor(p);
        float f = p - fl;
        f = std::min(1.f, std::max(0.f, (f - 0.5f) * k + 0.5f));
        i0 = std::max(0, std::min(n - 1, int(fl)));
        i1 = std::max(0, std::min(n - 1, int(fl) + 1));
        w1 = int(f * 256.f + 0.5f);
    };
    std::vector<int> xa(static_cast<size_t>(pw)), xb(static_cast<size_t>(pw)), xw(static_cast<size_t>(pw));
    for (int x = 0; x < pw; ++x) axis((float(x) + 0.5f) / kx, kx, cardW, xa[size_t(x)], xb[size_t(x)], xw[size_t(x)]);
    for (int y = 0; y < ph; ++y) {
        int ya, yb, yw;
        axis((float(y) + 0.5f) / ky, ky, y1 - y0, ya, yb, yw);
        const uint8_t* ra = s.idx.data() + size_t(ya + y0) * size_t(s.w) + size_t(base);
        const uint8_t* rb = s.idx.data() + size_t(yb + y0) * size_t(s.w) + size_t(base);
        uint32_t* d = s.cache.px.data() + size_t(y) * size_t(pw);
        for (int x = 0; x < pw; ++x) {
            const int a = xa[size_t(x)], b = xb[size_t(x)], w = xw[size_t(x)];
            const uint32_t p00 = s.pal[ra[a]], p01 = s.pal[ra[b]], p10 = s.pal[rb[a]], p11 = s.pal[rb[b]];
            if (w == 0 && yw == 0) {
                d[x] = p00;
                continue;
            }
            uint32_t out = 0xFF000000u;
            for (int sh = 0; sh <= 16; sh += 8) {
                const int c00 = int(p00 >> sh) & 255, c01 = int(p01 >> sh) & 255, c10 = int(p10 >> sh) & 255, c11 = int(p11 >> sh) & 255;
                const int top = c00 * (256 - w) + c01 * w, bot = c10 * (256 - w) + c11 * w;
                out |= uint32_t(((top * (256 - yw) + bot * yw) >> 16) & 255) << sh;
            }
            d[x] = out;
        }
    }
    s.cacheFrame = frame, s.cacheW = pw, s.cacheH = ph, s.cacheY0 = y0, s.cacheY1 = y1;
    return s.cache;
}

void blitDim(Canvas& c, const Image& img, int px, int py, int alpha, bool dim);

// (0.91.5) the strip's frame rows y0..y1 enlarged to pw x ph real pixels at (px, py): drawn directly (scaled, blitDim), or
// recorded for the graphics card - the frame's palette picture (copied into the list), enlarged there the same way
void cpuScaled(Canvas& c, const dl::Cmd& k) {
    Strip& s = *static_cast<Strip*>(const_cast<void*>(k.src));
    if (!s.ok) return;
    if (k.mode & 2) {  // (the reveal's turn: enlarged to f[2] x f[3], then squeezed into i[2] x i[3] - as squeezeBlit does it)
        const Image& img = scaled(s, int(k.f[1]), int(k.f[0]), int(k.f[2]), int(k.f[3]), k.i[4], k.i[5]);
        c.pxStretchPx(img.px.data(), img.w, img.h, k.i[0], k.i[1], k.i[2], k.i[3], int(k.f[4]), k.alpha);
        return;
    }
    blitDim(c, scaled(s, int(k.f[1]), int(k.f[0]), k.i[2], k.i[3], k.i[4], k.i[5]), k.i[0], k.i[1], k.alpha, (k.mode & 1) != 0);
}
// (turn: the picture made pw x ph, then squeezed into tw x th with its colours x shade / 256 - only when recording)
void drawScaled(Canvas& c, Strip& s, int cardW, int frame, int pw, int ph, int y0, int y1, int px, int py, int alpha, bool dim,
                int tw = 0, int th = 0, int shade = 256) {
    if (!c.recording()) {
        blitDim(c, scaled(s, cardW, frame, pw, ph, y0, y1), px, py, alpha, dim);
        return;
    }
    if (alpha <= 0 || pw <= 0 || ph <= 0) return;
    const Rect cl = c.pxClip();
    if (px >= cl.x + cl.w || py >= cl.y + cl.h || px + pw <= cl.x || py + ph <= cl.y) return;
    dl::DrawList& l = *c.recorder();
    l.owned.emplace_back(size_t(cardW) * size_t(kH) / 4 + 256 + 1, 0u);  // (the frame's indices, then its palette)
    std::vector<uint32_t>& o = l.owned.back();
    uint8_t* idx = reinterpret_cast<uint8_t*>(o.data());
    for (int y = 0; y < kH; ++y) std::memcpy(idx + size_t(y) * size_t(cardW), s.idx.data() + size_t(y) * size_t(s.w) + size_t(frame * cardW), size_t(cardW));
    uint32_t* pal = o.data() + size_t(cardW) * size_t(kH) / 4 + 1;
    std::memcpy(pal, s.pal, sizeof s.pal);
    dl::Tex t;
    uint64_t key = 1469598103934665603ull;
    for (char ch : s.name) key = (key ^ uint64_t(uint8_t(ch))) * 1099511628211ull;
    t.key = (key ^ uint64_t(frame) << 40) * 1099511628211ull;
    t.version = uint64_t(s.loads);
    t.w = t.stride = cardW;
    t.h = kH;
    t.fmt = dl::Tex::Index8;
    t.data = idx;
    t.pal = pal;
    dl::Cmd& k = c.record(int(dl::Op::Scaled));
    k.tex = l.addTex(t);
    k.i[0] = px, k.i[1] = py, k.i[2] = tw > 0 ? tw : pw, k.i[3] = tw > 0 ? th : ph, k.i[4] = y0, k.i[5] = y1;
    k.f[0] = float(frame), k.f[1] = float(cardW);
    k.f[2] = float(pw), k.f[3] = float(ph), k.f[4] = float(tw > 0 ? shade : 256);
    k.mode = uint8_t((dim ? 1 : 0) | (tw > 0 ? 2 : 0));
    k.alpha = alpha;
    k.src = &s;
    k.cpu = cpuScaled;
}

void blitDim(Canvas& c, const Image& img, int px, int py, int alpha, bool dim) {
    if (!dim) {
        c.pxBlit(img, px, py, alpha);
        return;
    }
    Image d = img;
    for (uint32_t& p : d.px) {
        const uint32_t r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
        const uint32_t l = (r * 77 + g * 150 + b * 29) >> 8;
        p = 0xFF000000u | (((r + l) * 2 / 7) << 16) | (((g + l) * 2 / 7) << 8) | ((b + l) * 2 / 7 + 6);
    }
    c.pxBlit(d, px, py, alpha);
}

std::string upper(std::string s) {
    for (char& ch : s) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    return s;
}

// ------------------------------------------------------------------ the words, laid out in card pixels (132 / 144 x 200) x s
struct Fit {
    const FontData* f = nullptr;
    std::vector<std::string> lines;
};
// the largest of the fonts whose lines fit in w x h (at most maxLines)
Fit fitText(const std::string& text, int w, int h, std::initializer_list<const FontData*> fonts, int maxLines = 99, int gap = 1) {
    Fit out;
    for (const FontData* f : fonts) {
        std::vector<std::string> l = wrapText(*f, text, w);
        bool wide = false;
        for (const std::string& s : l) wide = wide || textWidth(*f, s) > w;
        if (!wide && int(l.size()) <= maxLines && int(l.size()) * (f->lineHeight + gap) - gap <= h) {
            out.f = f;
            out.lines = l;
            return out;
        }
    }
    return out;
}

const char* phaseLabel(int index) {
    if (index < 0 || index >= kObjectiveCount) return "STATUS PHASE";
    switch (kObjectives[index].phase) {
        case ObjPhase::Action: return "ACTION PHASE";
        case ObjPhase::Agenda: return "AGENDA PHASE";
        default: return "STATUS PHASE";
    }
}

// title: big, upper case, at the top of the picture; the phase plate on the gold line; the text centred over the stage numeral
bool objectiveWords(Canvas& c, int index, Rect r, int alpha, int words) {
    const float s = float(r.w) / float(kObjW);
    auto X = [&](float u) { return r.x + int(std::lround(u * s)); };
    auto Y = [&](float v) { return r.y + int(std::lround(v * s)); };
    TextHalo halo(std::min(230, alpha));
    const std::string title = upper(kObjectives[index].name);
    const Fit t = fitText(title, X(124) - X(8), Y(40) - Y(6), {&FONT_XL, &FONT_LG, &FONT_MDB, &FONT_SMB, &FONT_XS}, 2, 0);
    if (t.f) {
        int y = Y(6) + std::max(0, (Y(36) - Y(6) - int(t.lines.size()) * t.f->lineHeight) / 2);
        for (const std::string& l : t.lines) {
            drawTextAligned(c, *t.f, r.x, y, r.w, Align::Center, l, rgb(250, 250, 255), alpha);
            y += t.f->lineHeight;
        }
    }
    if (words < 2 || !t.f) return t.f != nullptr;
    // the phase plate
    const char* lab = phaseLabel(index);
    const FontData& pf = s >= 2.3f ? FONT_SMB : FONT_XS;
    const int tw = textWidth(pf, lab), ph = std::max(pf.lineHeight + 2, Y(141.5f) - Y(131.5f));
    const int cx = r.x + r.w / 2, cy = Y(136.5f);
    const float hw = float(tw) / 2.f + 4.f * s, nib = std::min(float(ph) / 2.f, 4.f * s);
    float px[6] = {float(cx) - hw - nib, float(cx) - hw, float(cx) + hw, float(cx) + hw + nib, float(cx) + hw, float(cx) - hw};
    float py[6] = {float(cy), float(cy - ph / 2), float(cy - ph / 2), float(cy), float(cy + ph / 2), float(cy + ph / 2)};
    c.fillPolygon(px, py, 6, rgb(14, 10, 8), alpha);
    for (int k = 0; k < 6; ++k) c.line(px[k], py[k], px[(k + 1) % 6], py[(k + 1) % 6], rgb(214, 170, 70), 1.f, alpha);
    drawTextAligned(c, pf, cx - tw / 2 - 2, cy - pf.lineHeight / 2, tw + 4, Align::Center, lab, rgb(245, 240, 230), alpha);
    // the text
    const std::string txt = objectiveSummary(index);
    const int bx0 = X(14), bx1 = X(118), by0 = Y(146), by1 = Y(191);
    const Fit b = fitText(txt, bx1 - bx0, by1 - by0, {&FONT_LG, &FONT_MDB, &FONT_SMB, &FONT_SM, &FONT_XS});
    if (!b.f) return false;
    const int lh = b.f->lineHeight + 1;
    int y = by0 + (by1 - by0 - (int(b.lines.size()) * lh - 1)) / 2;
    for (const std::string& l : b.lines) {
        drawTextAligned(c, *b.f, bx0, y, bx1 - bx0, Align::Center, l, rgb(250, 248, 240), alpha);
        y += lh;
    }
    return true;
}

// the relic's text box bottom (the Quantumcore's box is short: the technology diagram under it)
float relicTextBottom(int index) { return index >= 0 && !std::strcmp(kRelics[index].key, "quantumcore") ? 143.f : 183.f; }

// title: upper case, the first half of its words gold, the rest white (as his cards); the text under it, left aligned
bool relicWords(Canvas& c, int index, Rect r, int alpha, int words) {
    const float s = float(r.w) / float(kRelicW);
    auto X = [&](float u) { return r.x + int(std::lround(u * s)); };
    auto Y = [&](float v) { return r.y + int(std::lround(v * s)); };
    TextHalo halo(std::min(200, alpha));
    const std::string title = upper(kRelics[index].name);
    const int tx0 = X(16), tx1 = X(128);
    const Fit t = fitText(title, tx1 - tx0, Y(words < 2 ? 112.f : 104.f) - Y(80), {&FONT_LG, &FONT_MDB, &FONT_SMB, &FONT_XS}, 2, 0);
    int y = Y(82);
    if (t.f) {
        // the gold words: the first half of the title's words
        std::vector<std::string> ws;
        {
            std::string w;
            for (char ch : title) {
                if (ch == ' ') {
                    if (!w.empty()) ws.push_back(w);
                    w.clear();
                } else w += ch;
            }
            if (!w.empty()) ws.push_back(w);
        }
        const size_t goldN = (ws.size() + 1) / 2;
        size_t wi = 0;
        for (const std::string& l : t.lines) {
            const int lw = textWidth(*t.f, l);
            int x = r.x + (r.w - lw) / 2;
            std::string w;
            for (size_t i = 0; i <= l.size(); ++i) {
                if (i < l.size() && l[i] != ' ') {
                    w += l[i];
                    continue;
                }
                if (w.empty()) continue;
                const uint32_t col = wi < goldN ? rgb(244, 196, 64) : rgb(250, 250, 255);
                x += drawText(c, *t.f, x, y, w, col, alpha);
                x += textWidth(*t.f, " ");
                w.clear();
                ++wi;
            }
            y += t.f->lineHeight;
        }
    }
    if (words < 2 || !t.f) return t.f != nullptr;
    y += std::max(2, int(3.f * s));
    const int bx0 = X(17), bx1 = X(127), by1 = Y(relicTextBottom(index));
    const Fit b = fitText(relicText(index), bx1 - bx0, by1 - y, {&FONT_MD, &FONT_SM, &FONT_XS});
    if (!b.f) return false;
    for (const std::string& l : b.lines) {
        drawText(c, *b.f, bx0, y, l, rgb(236, 236, 242), alpha);
        y += b.f->lineHeight + 1;
    }
    return true;
}

void squeezeBlit(Canvas& c, const Image& img, float cxp, float cyp, float kx, float ky, float shadeK, int alpha) {
    const int w = std::max(1, int(float(img.w) * kx)), h = std::max(1, int(float(img.h) * ky));
    c.pxStretch(img, int(cxp) - w / 2, int(cyp) - h / 2, w, h, int(shadeK * 256.f), alpha);  // (0.91.5: the card stretches it when recorded)
}

// a card drawn by draw functions, captured as an image in real pixels (the reveal's turn)
template <class F>
Image capture(const Canvas& like, Rect r, F fn) {
    Canvas off(r.w, r.h, like.scale());
    off.fillRect(0, 0, r.w, r.h, rgb(0, 0, 0));
    fn(off, Rect{0, 0, r.w, r.h});
    Image img;
    img.w = off.pw(), img.h = off.ph();
    img.px.assign(off.pixels(), off.pixels() + size_t(off.pw()) * size_t(off.ph()));
    for (uint32_t& p : img.px) p |= 0xFF000000u;
    return img;
}

}  // namespace

bool has(Kind k, int index) {
    const std::string n = nameOf(k, index);
    if (n.empty()) return false;
    for (const Strip& s : g_strips)
        if (s.name == n) return s.frames != -1;
    static std::vector<std::pair<std::string, bool>> known;  // (whether the file is there: checked once)
    for (const auto& e : known)
        if (e.first == n) return e.second;
    bool there = false;
    for (const char* dir : {"cards/", "assets/cards/"})
        if (FILE* f = std::fopen((std::string(dir) + n + ".png").c_str(), "rb")) {
            std::fclose(f);
            there = true;
            break;
        }
    known.push_back({n, there});
    return there;
}

Rect fit(Kind k, Rect box) {
    const int cw = cardW(k);
    int w = box.w, h = box.w * kH / cw;
    if (h > box.h) h = box.h, w = box.h * cw / kH;
    return Rect{box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, w, h};
}

bool draw(Canvas& c, Kind k, int index, Rect r, uint32_t now, int alpha, int words, bool dim) {
    const look::Classic classic;  // (our own design, whatever the interface looks like)
    Strip* s = stripNamed(nameOf(k, index), cardW(k));
    const Rect p = c.toPx(r);
    if (!s || p.w <= 2 || p.h <= 2) return false;
    const int frame = int((now / 100u) % uint32_t(std::max(1, s->frames)));
    drawScaled(c, *s, cardW(k), frame, p.w, p.h, 0, kH, p.x, p.y, alpha, dim);
    if (words <= 0) return true;
    const int a = dim ? alpha * 3 / 5 : alpha;
    return k == Kind::Objective ? objectiveWords(c, index, r, a, words) : relicWords(c, index, r, a, words);
}

void picture(Canvas& c, Kind k, int index, Rect box, uint32_t now, int alpha, bool dim) {
    const look::Classic classic;  // (our own design, whatever the interface looks like)
    Strip* s = stripNamed(nameOf(k, index), cardW(k));
    const Rect p = c.toPx(box);
    if (!s || p.w <= 1 || p.h <= 1) return;
    const int cw = cardW(k), artH = k == Kind::Objective ? 118 : 70;
    // cut the picture to the box's shape around its middle
    int y0 = 0, y1 = artH, x0 = 0, x1 = cw;
    const float want = float(p.w) / float(p.h);
    if (float(cw) / float(artH) > want) {
        const int w = std::max(4, int(float(artH) * want));
        x0 = (cw - w) / 2, x1 = x0 + w;
    } else {
        const int h = std::max(4, int(float(cw) / want));
        y0 = std::max(0, (artH - h) / 2), y1 = std::min(artH, y0 + h);
    }
    const int frame = int((now / 100u) % uint32_t(std::max(1, s->frames)));
    // (crop x: scale the full width of the rows, then cut)
    const float kx = float(p.w) / float(x1 - x0);
    if (c.recording()) {  // (0.91.5: the whole width enlarged by the card, cut by the clip)
        const int fw = int(float(cw) * kx + 0.5f);
        const int ox = std::min(fw - p.w, std::max(0, int(float(x0) * kx + 0.5f)));
        const Rect old = c.clip();
        Rect cut = c.clip();
        const int lx = std::max(cut.x, box.x), rx = std::min(cut.x + cut.w, box.x + box.w);
        const int ty = std::max(cut.y, box.y), by = std::min(cut.y + cut.h, box.y + box.h);
        c.setClip(Rect{lx, ty, std::max(0, rx - lx), std::max(0, by - ty)});
        drawScaled(c, *s, cw, frame, fw, p.h, y0, y1, p.x - ox, p.y, alpha, dim);
        c.setClip(old);
        return;
    }
    const Image& full = scaled(*s, cw, frame, int(float(cw) * kx + 0.5f), p.h, y0, y1);
    Image cut;
    cut.w = p.w, cut.h = p.h;
    cut.px.resize(size_t(p.w) * size_t(p.h));
    const int ox = std::min(full.w - p.w, std::max(0, int(float(x0) * kx + 0.5f)));
    for (int y = 0; y < p.h; ++y)
        std::memcpy(cut.px.data() + size_t(y) * size_t(p.w), full.px.data() + size_t(y) * size_t(full.w) + size_t(ox), size_t(p.w) * 4);
    blitDim(c, cut, p.x, p.y, alpha, dim);
}

bool back(Canvas& c, int stage, Rect r, int alpha) {
    const look::Classic classic;  // (our own design, whatever the interface looks like)
    Strip* s = stripNamed(stage == 2 ? "back_2" : "back_1", kObjW);
    const Rect p = c.toPx(r);
    if (!s || p.w <= 2 || p.h <= 2) return false;
    drawScaled(c, *s, kObjW, 0, p.w, p.h, 0, kH, p.x, p.y, alpha, false);
    return true;
}

void reveal(Canvas& c, Kind k, int index, Rect r, int age, uint32_t now, void (*backFn)(Canvas&, Rect, int, void*), void* ctx) {
    const look::Classic classic;  // (our own design, whatever the interface looks like)
    // 0-260 ms the back comes in; 260-680 a band of light crosses it; 680-1040 it turns over (squeezed to its edge, the face turning
    // toward you); then the face, its words fading in (as tfcards::reveal)
    const int tIn = 260, tTurn = 680, tFace = 1040;
    const float kPi = 3.14159265f;
    auto ease = [](float t) { t = std::min(1.f, std::max(0.f, t)); return t * t * (3.f - 2.f * t); };
    if (age < tTurn) {
        const float a = ease(float(age) / float(tIn));
        const float sc = 0.9f + 0.1f * a;
        const Rect rr{r.x + int(float(r.w) * (1.f - sc) * 0.5f), r.y + int(float(r.h) * (1.f - sc) * 0.5f), int(float(r.w) * sc), int(float(r.h) * sc)};
        backFn(c, rr, int(255.f * a), ctx);
        if (age > tIn) {
            const float u = float(age - tIn) / float(tTurn - tIn);
            const Rect old = c.clip();
            c.setClip(rr);
            const float bx = float(rr.x) - float(rr.w) * 0.3f + u * float(rr.w) * 1.6f;
            for (int i = 0; i < 6; ++i)
                c.line(bx + float(i) * 2.f, float(rr.y + rr.h), bx + float(i) * 2.f + float(rr.h) * 0.5f, float(rr.y), rgb(255, 255, 255), 2.f, 26 + i * 4);
            c.setClip(old);
        }
        return;
    }
    if (age < tFace) {
        const float th = ease(float(age - tTurn) / float(tFace - tTurn)) * kPi;
        const float kx = std::fabs(std::cos(th)), ky = 1.f + 0.05f * std::sin(th);
        const bool showBack = th < kPi * 0.5f;
        if (!showBack && c.recording()) {  // (0.91.5: the face enlarged and squeezed by the graphics card)
            Strip* s = stripNamed(nameOf(k, index), cardW(k));
            const Rect p = c.toPx(r);
            if (s && p.w > 2 && p.h > 2) {
                const int pw = c.unscaled() ? r.w : int(std::floor(float(r.w) * c.scale() + 0.5f));
                const int ph = c.unscaled() ? r.h : int(std::floor(float(r.h) * c.scale() + 0.5f));
                const float sx = std::max(0.02f, kx);
                const int w = std::max(1, int(float(pw) * sx)), h = std::max(1, int(float(ph) * ky));
                const float cxp = float(p.x) + float(p.w) * 0.5f, cyp = float(p.y) + float(p.h) * 0.5f;
                const int frame = int((now / 100u) % uint32_t(std::max(1, s->frames)));
                drawScaled(c, *s, cardW(k), frame, pw, ph, 0, kH, int(cxp) - w / 2, int(cyp) - h / 2, 255, false, w, h,
                           int((0.5f + 0.5f * kx) * 256.f));
                return;
            }
        }
        // (0.91.5: the side drawn once per tenth of a second - its art's frame - and kept: only the squeeze is new each frame)
        static Image img;
        static uint64_t madeFor = 0;
        uint64_t key = 1469598103934665603ull;
        for (uint64_t v : {uint64_t(showBack), uint64_t(k), uint64_t(uint32_t(index)), uint64_t(uint32_t(r.w)), uint64_t(uint32_t(r.h)),
                           uint64_t(c.scale() * 1000.f), uint64_t(showBack ? now / 1000u : now / 100u)})
            key = (key ^ v) * 1099511628211ull;
        if (key != madeFor || img.empty()) {
            img = showBack ? capture(c, r, [&](Canvas& o, Rect rr) { backFn(o, rr, 255, ctx); })
                           : capture(c, r, [&](Canvas& o, Rect rr) { draw(o, k, index, rr, now, 255, 0); });
            madeFor = key;
        }
        const Rect p = c.toPx(r);
        squeezeBlit(c, img, float(p.x) + float(p.w) * 0.5f, float(p.y) + float(p.h) * 0.5f, std::max(0.02f, kx), ky, 0.5f + 0.5f * kx, 255);
        return;
    }
    draw(c, k, index, r, now, 255, 0);
    const int wa = std::min(255, (age - tFace) * 255 / 260);
    if (wa > 0) (void)(k == Kind::Objective ? objectiveWords(c, index, r, wa, 2) : relicWords(c, index, r, wa, 2));
}

bool textFits(Canvas& c, Kind k, int index, int w, int words) {
    const look::Classic classic;  // (our own design, whatever the interface looks like)
    const Rect r{0, 0, w, w * kH / cardW(k)};
    Canvas off(r.w + 2, r.h + 2, c.scale());
    return k == Kind::Objective ? objectiveWords(off, index, r, 255, words) : relicWords(off, index, r, 255, words);
}

}  // namespace artcard
