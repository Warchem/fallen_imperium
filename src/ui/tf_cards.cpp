// Twilight's Fall cards - see tf_cards.h.
#include "ui/tf_cards.h"

#include "gfx/image_cache.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <functional>
#include <map>
#include <vector>

#include "engine/data.h"
#include "gfx/font.h"
#include "gfx/hdfont.h"
#include "gfx/image.h"
#include "ui/icons.h"

namespace tfcards {
namespace {

#include "ui/tf_icons.inc"
#include "ui/card_icons_base.inc"
const IconDef& iconDef(Kind k) { return int(k) < int(Kind::ActionCard) ? kIcons[int(k)] : kBaseIcons[int(k) - int(Kind::ActionCard)]; }
bool isBase(Kind k) { return int(k) >= int(Kind::ActionCard); }

constexpr float kPi = 3.14159265f;

// ------------------------------------------------------------------ caches (as cards.cpp: drawn on black and on white, the
// difference gives the coverage, so a design can be laid over anything and faded)
// (0.91.x, Step 2: 40 MB filled up and everything was made again - 192 MB on a PC, the least recently drawn going first)
imgcache::Cache& cache() {
    static imgcache::Cache m(192u * 1024 * 1024);
    return m;
}
// w x h in layout units, drawn at `scale` real pixels a unit; round > 0: everything outside a rounded rectangle of that radius
// (in units) cut away, so the bands can run off the card's edges
const Image* bakeAt(const std::string& key, int w, int h, float scale, const std::function<void(Canvas&)>& draw, float round = 0.f) {
    imgcache::Cache& m = cache();
    if (const Image* hit = m.find(key)) return hit;
    w = std::max(1, w);
    h = std::max(1, h);
    // (0.89.95, owner: the card text "looks difficult to read. Is there a way to clean the font to match the cleanliness of the card's
    // title font?") (1) a card is drawn once and kept: drawn while a screen's TextHalo was on (the side panel's), every letter got a
    // dark 4-way halo - smudged dark text on the light paper. Cards are drawn without it. (2) Without the sharp font (the Miyoo: only
    // the 640 x 480 bitmap letters), a card drawn at another scale lost or doubled rows of the letters' pixels: it is drawn at its
    // layout size and the picture shrunk / grown, area-averaged.
    TextHalo noHalo(0);
    if (!hdfont::available() && std::fabs(scale - 1.f) > 0.01f) {
        const Image* one = bakeAt(key + "@1x", w, h, 1.f, draw, round);
        Image img = resizeImage(*one, std::max(1, int(float(w) * scale + 0.5f)), std::max(1, int(float(h) * scale + 0.5f)));
        return m.put(key, std::move(img));
    }
    Canvas blk(w, h, scale), wht(w, h, scale);
    blk.clear(0);
    wht.clear(rgb(255, 255, 255));
    draw(blk);
    draw(wht);
    Image img;
    img.w = blk.pw();
    img.h = blk.ph();
    img.px.resize(size_t(img.w) * size_t(img.h));
    const uint32_t* pb = blk.pixels();
    const uint32_t* pw = wht.pixels();
    for (size_t i = 0; i < img.px.size(); ++i) {
        const uint32_t b = pb[i], q = pw[i];
        const int d = (int((q >> 16) & 255) - int((b >> 16) & 255) + int((q >> 8) & 255) - int((b >> 8) & 255) + int(q & 255) -
                       int(b & 255)) / 3;
        const int a = std::max(0, std::min(255, 255 - d));
        const uint32_t r = std::min<uint32_t>((b >> 16) & 255, uint32_t(a)), g = std::min<uint32_t>((b >> 8) & 255, uint32_t(a)),
                       bl = std::min<uint32_t>(b & 255, uint32_t(a));
        img.px[i] = (uint32_t(a) << 24) | (r << 16) | (g << 8) | bl;
    }
    if (round > 0.f) {
        const float r = round * scale;
        const int R = int(std::ceil(r));
        for (int y = 0; y < img.h; ++y) {
            const bool top = y < R, bot = y >= img.h - R;
            if (!top && !bot) continue;
            for (int x = 0; x < img.w; ++x) {
                const bool lft = x < R, rgt = x >= img.w - R;
                if (!lft && !rgt) continue;
                const float cx = lft ? r : float(img.w) - r, cy = top ? r : float(img.h) - r;
                const float dx = float(x) + 0.5f - cx, dy = float(y) + 0.5f - cy;
                if ((lft ? dx > 0 : dx < 0) || (top ? dy > 0 : dy < 0)) continue;
                const float cov = std::max(0.f, std::min(1.f, r - std::sqrt(dx * dx + dy * dy) + 0.5f));
                if (cov >= 1.f) continue;
                const uint32_t p = img.px[size_t(y) * img.w + x], k = uint32_t(cov * 256.f);
                img.px[size_t(y) * img.w + x] = ((((p >> 24) & 255) * k >> 8) << 24) | ((((p >> 16) & 255) * k >> 8) << 16) |
                                                 ((((p >> 8) & 255) * k >> 8) << 8) | ((p & 255) * k >> 8);
            }
        }
    }
    return m.put(key, std::move(img));
}
const Image* bake(const Canvas& target, const std::string& key0, int w, int h, const std::function<void(Canvas&)>& draw) {
    return bakeAt(key0 + "@" + std::to_string(int(target.scale() * 1000.f)), w, h, target.scale(), draw);
}

uint32_t lighter(uint32_t c, float k) { return mix(c, rgb(255, 255, 255), int(k * 255)); }
float ease(float u) {
    u = std::max(0.f, std::min(1.f, u));
    return u * u * (3.f - 2.f * u);
}

// ------------------------------------------------------------------ the type icons: rasterised from their outlines
// (even-odd over every contour, 4 x 4 samples a pixel), a white core and a soft glow, per size in real pixels
struct IconImages {
    Image core, glow;
};
std::vector<float> coverage(Kind k, int px, bool solid = false) {  // solid: the holes left filled (the outer silhouette)
    const IconDef& d = iconDef(k);
    const int ss = 4, n = px * ss;
    std::vector<float> cov(size_t(px) * size_t(px), 0.f);
    std::vector<float> xs;
    const float half = float(px) * 0.5f, sc = float(px) * 0.5f * 0.94f;
    for (int sy = 0; sy < n; ++sy) {
        const float y = (float(sy) + 0.5f) / float(ss);
        xs.clear();
        for (int ci = 0; ci < d.n; ++ci) {
            const IconContour& ct = d.contours[ci];
            if (solid && ct.hole) continue;
            for (int i = 0, j = ct.n - 1; i < ct.n; j = i++) {
                const float ya = half + ct.xy[2 * j + 1] * sc, yb = half + ct.xy[2 * i + 1] * sc;
                if ((ya <= y && yb > y) || (yb <= y && ya > y)) {
                    const float xa = half + ct.xy[2 * j] * sc, xb = half + ct.xy[2 * i] * sc;
                    xs.push_back(xa + (y - ya) * (xb - xa) / (yb - ya));
                }
            }
        }
        std::sort(xs.begin(), xs.end());
        const int row = sy / ss;
        for (size_t i = 0; i + 1 < xs.size(); i += 2) {
            const int a = std::max(0, int(std::ceil(xs[i] * ss - 0.5f))), b = std::min(n, int(std::ceil(xs[i + 1] * ss - 0.5f)));
            for (int sx = a; sx < b; ++sx) cov[size_t(row) * size_t(px) + size_t(sx / ss)] += 1.f / float(ss * ss);
        }
    }
    return cov;
}
void boxBlur(std::vector<float>& v, int w, int h, int r) {
    if (r < 1) return;
    std::vector<float> t(v.size());
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            float s = 0.f;
            for (int x = -r; x <= r; ++x) s += v[size_t(y) * w + size_t(std::max(0, std::min(w - 1, x)))];
            for (int x = 0; x < w; ++x) {
                t[size_t(y) * w + x] = s / float(2 * r + 1);
                s += v[size_t(y) * w + size_t(std::min(w - 1, x + r + 1))] - v[size_t(y) * w + size_t(std::max(0, x - r))];
            }
        }
        for (int x = 0; x < w; ++x) {
            float s = 0.f;
            for (int y = -r; y <= r; ++y) s += t[size_t(std::max(0, std::min(h - 1, y))) * w + x];
            for (int y = 0; y < h; ++y) {
                v[size_t(y) * w + x] = s / float(2 * r + 1);
                s += t[size_t(std::min(h - 1, y + r + 1)) * w + x] - t[size_t(std::max(0, y - r)) * w + x];
            }
        }
    }
}
Image tinted(const std::vector<float>& cov, int w, int h, uint32_t col, float gain) {
    Image img;
    img.w = w, img.h = h;
    img.px.resize(size_t(w) * size_t(h));
    const int R = int((col >> 16) & 255), G = int((col >> 8) & 255), B = int(col & 255);
    for (size_t i = 0; i < img.px.size(); ++i) {
        const int a = std::max(0, std::min(255, int(cov[i] * gain * 255.f)));
        img.px[i] = (uint32_t(a) << 24) | (uint32_t(R * a / 255) << 16) | (uint32_t(G * a / 255) << 8) | uint32_t(B * a / 255);
    }
    return img;
}
const IconImages& iconImages(Kind k, int px, uint32_t core, uint32_t glowCol) {
    static std::map<std::string, IconImages> m;
    const std::string key = std::to_string(int(k)) + "_" + std::to_string(px) + "_" + std::to_string(core) + "_" + std::to_string(glowCol);
    auto it = m.find(key);
    if (it != m.end()) return it->second;
    if (m.size() > 64) m.clear();
    const int pad = std::max(2, px / 4), W = px + 2 * pad;
    std::vector<float> cov = coverage(k, px), big(size_t(W) * size_t(W), 0.f);
    for (int y = 0; y < px; ++y)
        for (int x = 0; x < px; ++x) big[size_t(y + pad) * W + size_t(x + pad)] = cov[size_t(y) * px + size_t(x)];
    IconImages ii;
    ii.core = tinted(big, W, W, core, 1.f);
    // the glow round the outside only: the holes stay dark, as printed
    std::vector<float> g = big, sol = coverage(k, px, true);
    boxBlur(g, W, W, std::max(1, px / 14));
    for (int y = 0; y < px; ++y)
        for (int x = 0; x < px; ++x) g[size_t(y + pad) * W + size_t(x + pad)] *= 1.f - sol[size_t(y) * px + size_t(x)];
    ii.glow = tinted(g, W, W, glowCol, 2.2f);
    return m[key] = std::move(ii);
}
// how large a back's icon is (the secret objective's octagon is a solid block: a little smaller)
float iconSize(Kind k, Rect r) {
    return landscape(k) ? float(r.h) * 0.5f
                        : float(r.w) * (k == Kind::Edict ? 0.56f : k == Kind::Secret || k == Kind::Stage1 || k == Kind::Stage2 ? 0.44f : 0.5f);
}
// the icon centred on (cx, cy), `size` game units across; glow 0..1 (and more for a flare)
void drawIcon(Canvas& c, Kind k, float cx, float cy, float size, uint32_t core, uint32_t glowCol, float glow, int alpha) {
    const int px = std::max(8, int(c.fx(size)));
    const IconImages& ii = iconImages(k, px, core, glowCol);
    const float pad = float(ii.core.w - px) * 0.5f / std::max(0.01f, c.scale());
    const int x = int(std::lround(cx - size * 0.5f - pad)), y = int(std::lround(cy - size * 0.5f - pad));
    const int ga = std::max(0, std::min(255, int(float(alpha) * std::min(1.f, glow))));
    c.blit(ii.glow, x, y, ga);
    if (glow > 1.f) c.blit(ii.glow, x, y, std::max(0, std::min(255, int(float(alpha) * (glow - 1.f)))));
    c.blit(ii.core, x, y, alpha);
}

// ------------------------------------------------------------------ the decks' looks
struct Look {
    uint32_t base, deep, rim, grid, glow, core;
};
Look lookOf(Kind k) {
    switch (k) {
        case Kind::Ability: return {rgb(74, 26, 132), rgb(26, 6, 50), rgb(200, 110, 255), rgb(190, 130, 255), rgb(235, 140, 255), rgb(255, 255, 255)};
        case Kind::UnitUpgrade: return {rgb(12, 14, 24), rgb(3, 4, 8), rgb(70, 90, 150), rgb(120, 140, 200), rgb(170, 190, 255), rgb(255, 255, 255)};
        case Kind::Genome: return {rgb(120, 54, 8), rgb(30, 12, 2), rgb(255, 150, 50), rgb(255, 150, 60), rgb(255, 120, 50), rgb(255, 255, 255)};
        case Kind::Paradigm: return {rgb(112, 10, 76), rgb(30, 2, 20), rgb(255, 70, 200), rgb(255, 80, 200), rgb(255, 100, 220), rgb(255, 255, 255)};
        case Kind::Edict: return {rgb(8, 7, 4), rgb(0, 0, 0), rgb(205, 172, 34), rgb(255, 220, 80), rgb(255, 200, 40), rgb(255, 236, 120)};
        case Kind::ActionCard: return {rgb(96, 30, 8), rgb(14, 4, 2), rgb(255, 130, 50), rgb(255, 150, 70), rgb(255, 120, 50), rgb(255, 255, 255)};
        case Kind::Relic: return {rgb(96, 66, 10), rgb(18, 12, 2), rgb(255, 205, 90), rgb(255, 215, 120), rgb(255, 190, 80), rgb(255, 250, 232)};
        case Kind::Cultural: return {rgb(16, 44, 110), rgb(2, 8, 26), rgb(100, 175, 255), rgb(130, 195, 255), rgb(110, 185, 255), rgb(255, 255, 255)};
        case Kind::Hazardous: return {rgb(110, 20, 14), rgb(24, 3, 2), rgb(255, 100, 80), rgb(255, 130, 100), rgb(255, 90, 70), rgb(255, 255, 255)};
        case Kind::Industrial: return {rgb(14, 86, 34), rgb(2, 18, 6), rgb(100, 235, 130), rgb(130, 245, 160), rgb(100, 235, 130), rgb(255, 255, 255)};
        case Kind::Frontier: return {rgb(44, 44, 62), rgb(6, 6, 12), rgb(200, 200, 228), rgb(210, 210, 235), rgb(215, 215, 245), rgb(255, 255, 255)};
        case Kind::Agenda: return {rgb(20, 34, 92), rgb(3, 5, 18), rgb(120, 170, 255), rgb(150, 185, 255), rgb(140, 190, 255), rgb(255, 255, 255)};
        case Kind::Secret: return {rgb(110, 8, 22), rgb(22, 2, 5), rgb(255, 80, 95), rgb(255, 110, 120), rgb(255, 80, 95), rgb(255, 255, 255)};
        case Kind::Stage1: return {rgb(110, 76, 8), rgb(22, 14, 2), rgb(255, 200, 60), rgb(255, 215, 110), rgb(255, 200, 70), rgb(255, 255, 255)};
        case Kind::Stage2: return {rgb(14, 48, 110), rgb(2, 8, 24), rgb(90, 170, 255), rgb(130, 190, 255), rgb(110, 180, 255), rgb(255, 255, 255)};
        case Kind::Promissory: return {rgb(8, 74, 68), rgb(1, 16, 15), rgb(80, 225, 205), rgb(120, 235, 215), rgb(90, 225, 205), rgb(255, 255, 255)};
        default: return {rgb(8, 7, 4), rgb(0, 0, 0), rgb(196, 162, 28), rgb(255, 220, 80), rgb(255, 215, 90), rgb(255, 252, 230)};
    }
}

std::vector<float> clipped(float x0, float y0, float x1, float y1, float cut) {
    return {x0 + cut, y0, x1 - cut, y0, x1, y0 + cut, x1, y1 - cut, x1 - cut, y1, x0 + cut, y1, x0, y1 - cut, x0, y0 + cut};
}
void poly(Canvas& c, const std::vector<float>& p, uint32_t col, int a = 255) {
    std::vector<float> xs, ys;
    for (size_t i = 0; i + 1 < p.size(); i += 2) xs.push_back(p[i]), ys.push_back(p[i + 1]);
    c.fillPolygon(xs.data(), ys.data(), int(xs.size()), col, a);
}
void outline(Canvas& c, const std::vector<float>& p, uint32_t col, float t, int a = 255, bool closed = true) {
    const size_t n = p.size() / 2;
    for (size_t i = 0; i + (closed ? 0 : 1) < n; ++i) {
        const size_t j = (i + 1) % n;
        c.line(p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1], col, t, a);
    }
}
void ellipse(Canvas& c, float cx, float cy, float rx, float ry, uint32_t col, float t, int a) {
    const int n = 48;
    for (int i = 0; i < n; ++i) {
        const float a0 = float(i) / n * 2.f * kPi, a1 = float(i + 1) / n * 2.f * kPi;
        c.line(cx + std::cos(a0) * rx, cy + std::sin(a0) * ry, cx + std::cos(a1) * rx, cy + std::sin(a1) * ry, col, t, a);
    }
}
uint32_t rnd(uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return s >> 8;
}
void specks(Canvas& c, Rect r, int count, uint32_t seed, uint32_t col = rgb(235, 235, 255)) {
    uint32_t s = seed * 2654435761u + 977u;
    for (int i = 0; i < count; ++i) {
        const int x = r.x + int(rnd(s) % uint32_t(std::max(1, r.w))), y = r.y + int(rnd(s) % uint32_t(std::max(1, r.h)));
        c.pixel(x, y, col, 40 + int(rnd(s) % 160));
    }
}
// the striped edge bands of the printed backs: slanted bars of magenta, purple, violet and pink, packed along the band
// (the base game's cards: the same bands in shades of the deck's own colour - bandOf)
const uint32_t kBandCols[6] = {rgb(214, 60, 200), rgb(110, 58, 214), rgb(255, 150, 236), rgb(64, 22, 120), rgb(170, 80, 240), rgb(40, 14, 70)};
struct Band {
    uint32_t c[6];
    uint32_t bg;
};
Band bandOf(Kind k) {
    if (!isBase(k)) return {{kBandCols[0], kBandCols[1], kBandCols[2], kBandCols[3], kBandCols[4], kBandCols[5]}, rgb(18, 8, 34)};
    const Look L = lookOf(k);
    return {{L.rim, lighter(L.rim, 0.45f), mix(L.base, L.rim, 140), mix(L.deep, L.base, 150), L.grid, mix(L.deep, L.base, 70)}, L.deep};
}
void stripeBand(Canvas& c, float x0, float y0, float x1, float y1, uint32_t seed, const Band* pal = nullptr) {
    static const Band tf = {{kBandCols[0], kBandCols[1], kBandCols[2], kBandCols[3], kBandCols[4], kBandCols[5]}, rgb(18, 8, 34)};
    const Band& P = pal ? *pal : tf;
    const Rect old = c.clip();
    c.setClip(Rect{int(x0), int(y0), int(std::ceil(x1 - x0)) + 1, int(std::ceil(y1 - y0)) + 1});
    c.fillRect(int(x0), int(y0), int(std::ceil(x1 - x0)) + 1, int(std::ceil(y1 - y0)) + 1, P.bg);
    uint32_t s = seed * 2246822519u + 3u;
    const bool across = x1 - x0 >= y1 - y0;  // a band along the top / bottom (bars across it) or down a side
    const float len = across ? x1 - x0 : y1 - y0, thick = across ? y1 - y0 : x1 - x0, slant = thick * 0.9f;
    float u = -slant - thick;
    while (u < len + thick) {
        const float bw = thick * (0.18f + float(rnd(s) % 100) / 160.f);
        const uint32_t col = P.c[rnd(s) % 6];
        if (across) poly(c, {x0 + u, y1, x0 + u + bw, y1, x0 + u + bw + slant, y0, x0 + u + slant, y0}, col, 235);
        else poly(c, {x0, y0 + u + slant, x0, y0 + u + slant + bw, x1, y0 + u + bw, x1, y0 + u}, col, 235);
        u += bw + thick * (rnd(s) % 3 == 0 ? 0.25f : 0.04f);
    }
    // a bright line along the band's inner edge
    c.setClip(old);
}
// circuit traces along a panel's border: right-angled runs ending in small pads, and half circles at the sides
void traces(Canvas& c, float x0, float y0, float x1, float y1, uint32_t col, int a, float u, bool sideRings) {
    const float w = x1 - x0, h = y1 - y0;
    auto run = [&](std::initializer_list<float> pts) {
        std::vector<float> p(pts);
        for (size_t i = 0; i + 3 < p.size(); i += 2) c.line(x0 + p[i] * w, y0 + p[i + 1] * h, x0 + p[i + 2] * w, y0 + p[i + 3] * h, col, u, a);
        c.ring(x0 + p[p.size() - 2] * w, y0 + p[p.size() - 1] * h, u * 1.6f, u * 0.9f, col, a);
    };
    run({0.08f, 0.09f, 0.30f, 0.09f, 0.34f, 0.17f, 0.46f, 0.17f});
    run({0.92f, 0.09f, 0.70f, 0.09f, 0.66f, 0.17f, 0.54f, 0.17f});
    run({0.08f, 0.91f, 0.30f, 0.91f, 0.34f, 0.83f, 0.46f, 0.83f});
    run({0.92f, 0.91f, 0.70f, 0.91f, 0.66f, 0.83f, 0.54f, 0.83f});
    run({0.035f, 0.26f, 0.035f, 0.74f});
    run({0.965f, 0.26f, 0.965f, 0.74f});
    run({0.11f, 0.24f, 0.17f, 0.31f, 0.17f, 0.69f, 0.11f, 0.76f});
    run({0.89f, 0.24f, 0.83f, 0.31f, 0.83f, 0.69f, 0.89f, 0.76f});
    if (sideRings) {
        c.ring(x0 + 0.06f * w, y0 + 0.5f * h, h * 0.13f, u, col, a);
        c.ring(x0 + 0.94f * w, y0 + 0.5f * h, h * 0.13f, u, col, a);
        c.ring(x0 + 0.06f * w, y0 + 0.5f * h, h * 0.08f, u, col, a * 2 / 3);
        c.ring(x0 + 0.94f * w, y0 + 0.5f * h, h * 0.08f, u, col, a * 2 / 3);
    }
}
// a panel lit like the printed ones: the deck's colour, deep in the middle, glowing along its rim
void litPanel(Canvas& k, float x0, float y0, float x1, float y1, float cut, const Look& L) {
    const std::vector<float> pan = clipped(x0, y0, x1, y1, cut);
    poly(k, pan, L.base);
    const Rect old = k.clip();
    k.setClip(Rect{int(x0), int(y0), int(x1 - x0) + 1, int(y1 - y0) + 1});
    const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f, R = std::max(x1 - x0, y1 - y0) * 0.5f;
    for (int i = 10; i >= 1; --i) k.fillCircle(cx, cy, R * (0.08f + 0.09f * float(i)), L.deep, 30);
    k.setClip(old);
    const float h = std::min(x1 - x0, y1 - y0), step = std::max(0.6f, h / 90.f);
    for (int i = 0; i < 9; ++i) {
        const float q = float(i) * step, f = 1.f - float(i) / 9.f;
        outline(k, clipped(x0 + q, y0 + q, x1 - q, y1 - q, std::max(1.f, cut - q * 0.4f)), L.rim, step * 1.3f, int(150.f * f * f));
    }
    outline(k, pan, lighter(L.rim, 0.35f), step * 0.9f, 230);
}

// the bands round a landscape back (where they sit differs per deck, as printed)
void landscapeBands(Canvas& k, Kind kind, float W, float H, float rad, float m) {
    const uint32_t s = uint32_t(kind) * 11;
    const float b = m * 1.05f;
    auto TL = [&] { stripeBand(k, rad * 0.6f, 0, W * 0.33f, b, s + 1); stripeBand(k, 0, rad * 0.6f, b, H * 0.42f, s + 2); };
    auto BR = [&] { stripeBand(k, W * 0.67f, H - b, W - rad * 0.6f, H, s + 3); stripeBand(k, W - b, H * 0.58f, W, H - rad * 0.6f, s + 4); };
    auto TR = [&] { stripeBand(k, W * 0.67f, 0, W - rad * 0.6f, b, s + 5); stripeBand(k, W - b, rad * 0.6f, W, H * 0.42f, s + 6); };
    auto BL = [&] { stripeBand(k, rad * 0.6f, H - b, W * 0.33f, H, s + 7); stripeBand(k, 0, H * 0.58f, b, H - rad * 0.6f, s + 8); };
    switch (kind) {
        case Kind::Ability: TL(), BR(); break;
        case Kind::UnitUpgrade:
            stripeBand(k, 0, rad * 0.6f, b, H - rad * 0.6f, s + 9);
            stripeBand(k, W * 0.55f, H - b, W - rad * 0.6f, H, s + 10);
            break;
        default: TR(), BL(); break;
    }
}

// ------------------------------------------------------------------ the backs' still part
void drawLandscapeBack(Canvas& k, Kind kind, int w, int h) {
    const Look L = lookOf(kind);
    const float W = float(w), H = float(h), rad = H * 0.07f, m = H * 0.075f, u = std::max(0.5f, H / 220.f);
    k.fillRoundRect(0, 0, w, h, int(rad), rgb(10, 9, 16));
    landscapeBands(k, kind, W, H, rad, m);
    const float cut = H * 0.14f;
    litPanel(k, m, m, W - m, H - m, cut, L);
    const Rect pr{int(m), int(m), int(W - 2 * m), int(H - 2 * m)};
    const Rect old = k.clip();
    k.setClip(pr);
    if (kind == Kind::Ability) {  // a square grid
        for (float y = m; y < H - m; y += H / 13.f) k.line(m, y, W - m, y, L.grid, u * 0.6f, 40);
        for (float x = m; x < W - m; x += H / 13.f) k.line(x, m, x, H - m, L.grid, u * 0.6f, 40);
    } else if (kind == Kind::Genome) {  // fine vertical ruling
        for (float x = m; x < W - m; x += H / 30.f) k.line(x, m, x, H - m, L.grid, u * 0.45f, 30);
    } else if (kind == Kind::Paradigm) {  // a globe's meridians and parallels, larger than the panel
        const float cx = W * 0.5f, cy = H * 0.55f, R = H * 0.95f;
        for (int i = 1; i <= 4; ++i) ellipse(k, cx, cy, R * float(i) / 4.5f, R, L.grid, u * 0.6f, 46);
        for (int i = -3; i <= 3; ++i) {
            const float yy = cy + R * float(i) / 4.f, rx = R * std::sqrt(std::max(0.f, 1.f - float(i * i) / 16.f));
            ellipse(k, cx, yy, rx, R * 0.16f, L.grid, u * 0.6f, 40);
        }
    } else {  // unit upgrade: long diagonal circuit runs over the dark field
        for (int i = 0; i < 10; ++i) {
            const float x = m + float(i) * (W - 2 * m) / 9.f;
            k.line(x, H - m, x + H * 0.25f, H * 0.6f, L.grid, u * 0.5f, 34);
            k.line(x + H * 0.25f, H * 0.6f, x + H * 0.25f, m, L.grid, u * 0.5f, 22);
        }
    }
    specks(k, pr, w * h / 150, uint32_t(kind) * 7 + 3);
    k.setClip(old);
    traces(k, m, m, W - m, H - m, lighter(L.grid, 0.15f), kind == Kind::UnitUpgrade ? 150 : 105, u * 0.8f, kind == Kind::Genome);
    k.frameRoundRect(0, 0, w, h, int(rad), rgb(70, 60, 90), 1);
}
std::vector<float> ngon(float cx, float cy, float r, int n, float rot) {
    std::vector<float> p;
    for (int i = 0; i < n; ++i) {
        const float a = rot + float(i) / float(n) * 2.f * kPi;
        p.push_back(cx + std::cos(a) * r), p.push_back(cy + std::sin(a) * r);
    }
    return p;
}
void ellipseRot(Canvas& c, float cx, float cy, float rx, float ry, float rot, uint32_t col, float t, int a) {
    const int n = 56;
    const float cr = std::cos(rot), sr = std::sin(rot);
    float px = 0.f, py = 0.f;
    for (int i = 0; i <= n; ++i) {
        const float th = float(i) / n * 2.f * kPi, ex = std::cos(th) * rx, ey = std::sin(th) * ry;
        const float x = cx + ex * cr - ey * sr, y = cy + ex * sr + ey * cr;
        if (i) c.line(px, py, x, y, col, t, a);
        px = x, py = y;
    }
}
// a cog: a ring and its teeth (the action card back's big gear behind the icon)
void gear(Canvas& c, float cx, float cy, float r, uint32_t col, float t, int a) {
    c.ring(cx, cy, r, t * 1.6f, col, a);
    c.ring(cx, cy, r * 0.8f, t, col, a * 2 / 3);
    for (int i = 0; i < 12; ++i) {
        const float an = float(i) / 12.f * 2.f * kPi, ca = std::cos(an), sa = std::sin(an);
        c.line(cx + ca * r, cy + sa * r, cx + ca * r * 1.13f, cy + sa * r * 1.13f, col, r * 0.13f, a);
    }
}
// the base game's backs: the same build as the Twilight's Fall ones, in the deck's colour, each with its own pattern
void drawBaseBack(Canvas& k, Kind kind, int w, int h) {
    const Look L = lookOf(kind);
    const Band B = bandOf(kind);
    const float W = float(w), H = float(h), rad = W * 0.07f, u = std::max(0.5f, W / 160.f);
    k.fillRoundRect(0, 0, w, h, int(rad), rgb(8, 7, 9));
    const float side = W * 0.085f;
    const uint32_t s = uint32_t(kind) * 5;
    stripeBand(k, W - side, rad * 0.6f, W, H * 0.62f, s + 1, &B);
    stripeBand(k, 0, H * 0.38f, side, H - rad * 0.6f, s + 2, &B);
    stripeBand(k, W * 0.6f, 0, W - rad * 0.6f, side * 0.6f, s + 3, &B);
    stripeBand(k, rad * 0.6f, H - side * 0.6f, W * 0.4f, H, s + 4, &B);
    const float x0 = side + W * 0.015f, x1 = W - side - W * 0.015f, y0 = H * 0.03f, y1 = H * 0.97f;
    litPanel(k, x0, y0, x1, y1, W * 0.09f, L);
    const Rect pr{int(x0), int(y0), int(x1 - x0) + 1, int(y1 - y0) + 1};
    const Rect old = k.clip();
    k.setClip(pr);
    const float cx = W * 0.5f, cy = H * 0.49f;
    switch (kind) {
        case Kind::ActionCard: {  // dark bands slanting down to the right, the big gear behind the icon
            const float bar = H * 0.075f, sl = (y1 - y0) * 0.62f;
            for (float x = x0 - H; x < x1 + bar; x += bar * 1.8f) poly(k, {x, y0, x + bar, y0, x + bar + sl, y1, x + sl, y1}, L.deep, 120);
            gear(k, cx, cy, W * 0.36f, L.grid, u, 70);
            break;
        }
        case Kind::Relic:  // rays out of the middle, rings round it
            for (int i = 0; i < 28; ++i) {
                const float a = float(i) / 28.f * 2.f * kPi;
                k.line(cx + std::cos(a) * W * 0.12f, cy + std::sin(a) * W * 0.12f, cx + std::cos(a) * H, cy + std::sin(a) * H, L.grid, u * (i % 2 ? 0.6f : 1.6f), i % 2 ? 30 : 46);
            }
            for (int i = 1; i <= 3; ++i) k.ring(cx, cy, W * (0.2f + 0.1f * float(i)), u * 0.8f, L.grid, 50);
            break;
        case Kind::Cultural:  // orbits
            for (int i = 0; i < 6; ++i) ellipseRot(k, cx, cy, W * (0.16f + 0.1f * float(i)), W * (0.06f + 0.035f * float(i)), -0.55f, L.grid, u * 0.8f, 60 - i * 6);
            for (int i = 0; i < 6; ++i) {
                const float a = float(i) * 1.7f, r = W * (0.16f + 0.1f * float(i));
                const float ex = std::cos(a) * r, ey = std::sin(a) * W * (0.06f + 0.035f * float(i));
                k.fillCircle(cx + ex * std::cos(-0.55f) - ey * std::sin(-0.55f), cy + ex * std::sin(-0.55f) + ey * std::cos(-0.55f), u * 2.2f, L.grid, 120);
            }
            break;
        case Kind::Hazardous:  // warning triangles, one inside another
            for (int i = 1; i <= 6; ++i) outline(k, ngon(cx, cy, W * 0.12f * float(i), 3, kPi * 0.5f), L.grid, u * 0.9f, 70 - i * 7);
            for (float x = x0 - H; x < x1; x += W * 0.09f) k.line(x, y1, x + (y1 - y0) * 0.5f, y0, L.deep, W * 0.025f, 70);
            break;
        case Kind::Industrial: {  // a hex lattice
            const float hr = W * 0.075f, dx = hr * 1.5f, dy = hr * 1.732f;
            for (int col = 0; x0 + float(col) * dx < x1 + hr; ++col)
                for (float y = y0 + (col % 2 ? dy * 0.5f : 0.f); y < y1 + hr; y += dy) outline(k, ngon(x0 + float(col) * dx, y, hr * 0.94f, 6, 0.f), L.grid, u * 0.7f, 46);
            break;
        }
        case Kind::Frontier:  // the dark between the stars: crescent arcs and a brighter field
            for (int i = 0; i < 4; ++i) k.ring(cx + W * 0.08f, cy - W * 0.04f, W * (0.26f + 0.12f * float(i)), u * 0.7f, L.grid, 44 - i * 6);
            specks(k, pr, w * h / 60, 911u, rgb(255, 255, 255));
            break;
        case Kind::Promissory:  // (0.91.0) a contract: ruled lines and a seal in the lower corner
            for (float y = y0 + H * 0.06f; y < y1; y += H * 0.055f) k.line(x0, y, x1, y, L.grid, u * 0.7f, 46);
            for (int i = 1; i <= 4; ++i) k.ring(x1 - W * 0.2f, y1 - W * 0.22f, W * 0.035f * float(i), u * (i % 2 ? 1.3f : 0.7f), L.grid, 70 - i * 10);
            break;
        case Kind::Agenda:  // the council's chamber: rings of seats and the aisles between them
            for (int i = 1; i <= 6; ++i) k.ring(cx, cy, W * (0.1f + 0.09f * float(i)), u * (i % 2 ? 1.4f : 0.7f), L.grid, 56 - i * 5);
            for (int i = 0; i < 12; ++i) {
                const float a = float(i) / 12.f * 2.f * kPi + kPi / 12.f;
                k.line(cx + std::cos(a) * W * 0.2f, cy + std::sin(a) * W * 0.2f, cx + std::cos(a) * H, cy + std::sin(a) * H, L.grid, u * 0.7f, 40);
            }
            break;
        default:  // secret objective: octagons, one inside another
            for (int i = 1; i <= 7; ++i) outline(k, ngon(cx, cy, W * 0.1f * float(i), 8, kPi / 8.f), L.grid, u * (i % 2 ? 1.2f : 0.6f), 64 - i * 6);
            break;
    }
    specks(k, pr, w * h / 150, uint32_t(kind) * 7 + 3);
    k.setClip(old);
    traces(k, x0, y0, x1, y1, lighter(L.grid, 0.15f), 80, u * 0.8f, false);
    k.frameRoundRect(0, 0, w, h, int(rad), rgb(70, 64, 70), 1);
}
void drawPortraitBack(Canvas& k, Kind kind, int w, int h) {
    if (isBase(kind)) return drawBaseBack(k, kind, w, h);
    const float W = float(w), H = float(h), rad = W * 0.07f, u = std::max(0.5f, W / 160.f);
    k.fillRoundRect(0, 0, w, h, int(rad), rgb(8, 7, 7));
    // the bands: down the right side's upper half and the left side's lower half, and the corners between
    const float side = W * 0.085f;
    const uint32_t s = uint32_t(kind) * 5;
    stripeBand(k, W - side, rad * 0.6f, W, H * 0.62f, s + 1);
    stripeBand(k, 0, H * 0.38f, side, H - rad * 0.6f, s + 2);
    stripeBand(k, W * 0.6f, 0, W - rad * 0.6f, side * 0.6f, s + 3);
    stripeBand(k, rad * 0.6f, H - side * 0.6f, W * 0.4f, H, s + 4);
    const float x0 = side + W * 0.015f, x1 = W - side - W * 0.015f, y0 = H * 0.03f, y1 = H * 0.97f;
    const std::vector<float> pan = clipped(x0, y0, x1, y1, W * 0.05f);
    const Rect pr{int(x0), int(y0), int(x1 - x0) + 1, int(y1 - y0) + 1};
    const Rect old = k.clip();
    k.setClip(pr);
    poly(k, pan, rgb(10, 9, 6));
    if (kind == Kind::Edict) {
        // gold bands top and bottom, ruled and traced, a black oval through the middle with a faint hexagon pattern
        for (int band = 0; band < 2; ++band) {
            const float ya = band ? H * 0.75f : y0, yb = band ? y1 : H * 0.27f;
            k.fillRect(int(x0), int(ya), int(x1 - x0) + 1, int(yb - ya) + 1, rgb(190, 158, 24));
            for (float y = ya + H * 0.01f; y < yb; y += H * 0.026f) k.fillRect(int(x0), int(y), int(x1 - x0) + 1, std::max(1, int(H * 0.006f)), rgb(232, 200, 60), 150);
            const float ty = band ? H * 0.8f : H * 0.2f;
            k.ring(W * 0.5f, band ? y1 : y0, W * 0.16f, u * 1.2f, rgb(255, 236, 120), 170);
            k.line(x0, ty, W * 0.3f, ty, rgb(255, 236, 120), u, 150);
            k.line(W * 0.7f, ty, x1, ty, rgb(255, 236, 120), u, 150);
        }
        for (int i = 7; i >= 1; --i) k.fillCircle(W * 0.5f, H * 0.5f, W * (0.3f + 0.04f * float(i)), rgb(0, 0, 0), 55);
        k.fillCircle(W * 0.5f, H * 0.5f, W * 0.44f, rgb(5, 5, 4));
        for (int i = 0; i < 6; ++i) {
            const float a = float(i) / 6.f * 2.f * kPi + kPi / 6.f;
            k.ring(W * 0.5f + std::cos(a) * W * 0.3f, H * 0.5f + std::sin(a) * W * 0.3f, W * 0.075f, u * 0.8f, rgb(54, 50, 30), 160);
        }
        ellipse(k, W * 0.5f, H * 0.5f, W * 0.44f, W * 0.44f, rgb(120, 100, 30), u, 120);
    } else {
        // gold and black bands slanting down to the right, soft, a dark heart behind the icon
        poly(k, pan, rgb(74, 60, 12));
        const float bar = H * 0.075f;
        uint32_t q = 77;
        for (float x = x0 - H; x < x1 + bar; x += bar * 1.7f) {
            const float bw = bar * (0.7f + float(rnd(q) % 70) / 100.f), sl = (y1 - y0) * 0.62f;
            poly(k, {x, y0, x + bw, y0, x + bw + sl, y1, x + sl, y1}, rgb(184, 150, 28), 200);
            poly(k, {x + bw * 0.1f, y0, x + bw * 0.25f, y0, x + bw * 0.25f + sl, y1, x + bw * 0.1f + sl, y1}, rgb(232, 204, 90), 70);
            poly(k, {x + bw, y0, x + bw + bar * 0.12f, y0, x + bw + bar * 0.12f + sl, y1, x + bw + sl, y1}, rgb(20, 16, 4), 120);
        }
        for (int i = 10; i >= 1; --i) k.fillCircle(W * 0.5f, H * 0.48f, W * (0.06f + 0.055f * float(i)), rgb(0, 0, 0), 30);
    }
    specks(k, pr, w * h / 140, uint32_t(kind) * 13 + 5);
    k.setClip(old);
    outline(k, pan, rgb(255, 222, 100), u * 0.9f, 140);
    k.frameRoundRect(0, 0, w, h, int(rad), rgb(70, 60, 50), 1);
}

// ------------------------------------------------------------------ rich text: a bold lead-in ("ACTION:"), paragraphs, bullets
struct Fonts {
    const FontData* body;
    const FontData* bold;
};
const Fonts kFontSteps[3] = {{&FONT_MD, &FONT_MDB}, {&FONT_SM, &FONT_SMB}, {&FONT_XS, &FONT_XS}};
// lays the words out (draw = false: only measures); returns the y under the last line
int layWords(Canvas* c, const Fonts& F, const std::string& text, int x, int y, int w, uint32_t col, int alpha) {
    const FontData& body = *F.body;
    const int lh = body.lineHeight + 1;
    size_t p0 = 0;
    bool firstPara = true;
    while (p0 <= text.size()) {
        size_t p1 = text.find('\n', p0);
        if (p1 == std::string::npos) p1 = text.size();
        std::string para = text.substr(p0, p1 - p0);
        p0 = p1 + 1;
        int indent = 0;
        const bool bullet = para.rfind("* ", 0) == 0;
        if (bullet) {
            para = para.substr(2);
            indent = textWidth(body, "\xe2\x80\xa2 ") + 2;
            if (c) drawText(*c, body, x + 2, y, "\xe2\x80\xa2", col, alpha);
        }
        std::vector<std::pair<std::string, bool>> words;
        size_t i = 0;
        bool lead = firstPara && !bullet, boldOn = false;
        while (i < para.size()) {
            while (i < para.size() && para[i] == ' ') ++i;
            size_t j = para.find(' ', i);
            if (j == std::string::npos) j = para.size();
            if (j > i) {
                std::string wd = para.substr(i, j - i);
                if (wd.rfind("**", 0) == 0) boldOn = true, wd = wd.substr(2);  // "**...**": bold
                bool endBold = false;
                if (wd.size() >= 2 && wd.compare(wd.size() - 2, 2, "**") == 0) endBold = true, wd.resize(wd.size() - 2);
                if (!wd.empty()) {
                    const bool isLead = lead && !boldOn && wd.back() == ':' && wd.size() > 2;
                    words.push_back({wd, isLead || boldOn});
                    if (!isLead) lead = false;
                }
                if (endBold) boldOn = false;
            }
            i = j;
        }
        std::vector<std::vector<std::pair<std::string, bool>>> lines(1);
        int lx = 0;
        const int space = textWidth(body, " ");
        for (const auto& wd : words) {
            const int ww = textWidth(wd.second ? *F.bold : body, wd.first);
            if (lx > 0 && lx + space + ww > w - indent) {
                lines.emplace_back();
                lx = 0;
            }
            if (lx > 0) lx += space;
            lx += ww;
            lines.back().push_back(wd);
        }
        for (const auto& ln : lines) {
            if (c) {
                int cx = x + indent;
                for (size_t k = 0; k < ln.size(); ++k) {
                    if (k) cx += space;
                    drawText(*c, ln[k].second ? *F.bold : body, cx, y, ln[k].first, col, alpha);
                    cx += textWidth(ln[k].second ? *F.bold : body, ln[k].first);
                }
            }
            y += lh;
        }
        y += bullet ? lh / 4 : lh / 2;
        firstPara = false;
        if (p1 >= text.size()) break;
    }
    return y;
}
// the words in the largest font that fits the box
void words(Canvas& c, const std::string& text, int x, int y, int w, int h, uint32_t col) {
    for (int i = 0; i < 3; ++i)
        if (i == 2 || layWords(nullptr, kFontSteps[i], text, x, y, w, col, 255) <= y + h) {
            layWords(&c, kFontSteps[i], text, x, y, w, col, 255);
            return;
        }
}
std::string upper(std::string s) {
    for (char& ch : s)
        if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
    return s;
}
// a title in the largest font that fits; a long one on two lines (split where the lines come out most even) before a small font
void title(Canvas& c, const std::string& s, int x, int y, int w, int h, uint32_t col, bool centred) {
    const FontData* fs[3] = {&FONT_XL, &FONT_LG, &FONT_MDB};
    for (const FontData* f : fs)
        if (textWidth(*f, s) <= w && f->lineHeight <= h + 4) {
            const int ty = y + (h - f->lineHeight) / 2 + 1;
            drawText(c, *f, centred ? x + (w - textWidth(*f, s)) / 2 : x, ty, s, col);
            return;
        }
    for (const FontData* f : {&FONT_MDB, &FONT_SMB}) {
        size_t best = std::string::npos;
        int bestW = 1 << 30;
        for (size_t i = s.find(' '); i != std::string::npos; i = s.find(' ', i + 1)) {
            const int mw = std::max(textWidth(*f, s.substr(0, i)), textWidth(*f, s.substr(i + 1)));
            if (mw < bestW) bestW = mw, best = i;
        }
        if (best == std::string::npos || bestW > w || 2 * f->lineHeight > h + 6) continue;
        const std::string l[2] = {s.substr(0, best), s.substr(best + 1)};
        const int ty = y + (h - 2 * f->lineHeight) / 2 + 1;
        for (int i = 0; i < 2; ++i) drawText(c, *f, centred ? x + (w - textWidth(*f, l[i])) / 2 : x, ty + i * f->lineHeight, l[i], col);
        return;
    }
    drawText(c, FONT_SMB, centred ? x + (w - textWidth(FONT_SMB, s)) / 2 : x, y + (h - FONT_SMB.lineHeight) / 2 + 1, s, col);
}
// an 8-pointed burst (the extra die on a unit upgrade's combat)
void burst(Canvas& c, float cx, float cy, float r, uint32_t col) {
    std::vector<float> p;
    for (int i = 0; i < 16; ++i) {
        const float a = float(i) / 16.f * 2.f * kPi, rr = (i & 1) ? r * 0.42f : r;
        p.push_back(cx + std::cos(a) * rr), p.push_back(cy + std::sin(a) * rr);
    }
    poly(c, p, col);
}

// the picture's place on a genome's or paradigm's face: the deck's panel with its icon behind slanted glass strips
void emblemPanel(Canvas& c, Kind kind, Rect r) {
    const Look L = lookOf(kind);
    const float x0 = float(r.x), y0 = float(r.y), x1 = float(r.x + r.w), y1 = float(r.y + r.h);
    litPanel(c, x0, y0, x1, y1, float(r.w) * 0.1f, L);
    const Rect old = c.clip();
    c.setClip(r);
    drawIcon(c, kind, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, float(r.w) * 0.66f, L.core, L.glow, 0.9f, 255);
    uint32_t s = 91u + uint32_t(kind);
    for (float x = x0 - float(r.h) * 0.2f; x < x1; x += float(r.w) * 0.11f) {  // the glass strips
        const float bw = float(r.w) * (0.04f + float(rnd(s) % 50) / 1000.f), sl = float(r.h) * 0.12f;
        poly(c, {x, y1, x + bw, y1, x + bw + sl, y0, x + sl, y0}, rnd(s) % 2 ? rgb(255, 255, 255) : L.grid, 26 + int(rnd(s) % 30));
    }
    specks(c, r, r.w * r.h / 60, 300u + uint32_t(kind));
    c.setClip(old);
}
// faint circuit runs printed on a face's paper
void paperTraces(Canvas& c, float W, float H, uint32_t col) {
    auto run = [&](std::initializer_list<float> pts) {
        std::vector<float> p(pts);
        for (size_t i = 0; i + 3 < p.size(); i += 2) c.line(p[i] * W, p[i + 1] * H, p[i + 2] * W, p[i + 3] * H, col, 1.1f, 255);
    };
    run({0.32f, 1.0f, 0.32f, 0.78f, 0.38f, 0.72f, 0.38f, 0.6f});
    run({0.36f, 1.0f, 0.36f, 0.8f, 0.42f, 0.74f, 0.42f, 0.64f});
    run({0.5f, 1.0f, 0.5f, 0.84f, 0.56f, 0.78f, 0.66f, 0.78f, 0.7f, 0.72f});
    run({0.54f, 1.0f, 0.54f, 0.86f, 0.6f, 0.82f, 0.7f, 0.82f, 0.74f, 0.76f});
    run({0.75f, 1.0f, 0.75f, 0.9f, 0.82f, 0.84f, 0.82f, 0.7f});
}

// the faces are laid out at one size (in these units) and scaled to the card asked for
constexpr int kLandW = 360, kLandH = 257, kPortW = 250, kPortH = 350;

void drawLandscapeFace(Canvas& kc, Kind k, const Face& f) {
    const float W = float(kLandW), H = float(kLandH), rad = 15.f;
    const uint32_t ink = rgb(26, 26, 32), paper = rgb(246, 246, 248), banner = rgb(22, 21, 26);
    kc.fillRoundRect(0, 0, kLandW, kLandH, int(rad), paper);
    paperTraces(kc, W, H, k == Kind::Ability ? rgb(250, 228, 222) : rgb(232, 232, 240));
    if (k == Kind::UnitUpgrade)  // the white vapour behind the words
        for (int i = 0; i < 26; ++i)
            kc.fillCircle(14.f + float((i * 53) % 340), 132.f + float((i * 37) % 46), 14.f + float((i * 29) % 16), rgb(234, 236, 242), 70);
    // the deck's edge: ability - a purple band down the left; paradigm - magenta down the right; upgrade - a blue corner
    float left = 0.f, right = W;
    const Rect old = kc.clip();
    if (k == Kind::Ability || k == Kind::Paradigm) {
        const float ew = 15.f, ex = k == Kind::Ability ? 0.f : W - ew;
        kc.setClip(Rect{int(ex), 0, int(ew) + 1, kLandH});
        kc.fillRoundRect(k == Kind::Ability ? 0 : int(W - ew * 2.f), 0, int(ew * 2.f), kLandH, int(rad), kindColour(k));
        for (float y = -W; y < H; y += 9.f) kc.line(ex, y + ew * 1.5f, ex + ew, y, lighter(kindColour(k), 0.4f), 2.6f, 150);
        kc.setClip(old);
        (k == Kind::Ability ? left : right) = k == Kind::Ability ? ew : W - ew;
    }
    if (k == Kind::UnitUpgrade) {  // the blue corner, bottom left: a striped band along the bottom and up the edge
        kc.setClip(Rect{0, int(H * 0.62f), int(W * 0.34f), int(H * 0.38f) + 1});
        const std::vector<float> band = {0, H * 0.66f, 7.f, H * 0.7f, 7.f, H - 13.f, W * 0.26f, H - 13.f, W * 0.31f, H, 0, H};
        poly(kc, band, rgb(28, 110, 210));
        for (float x = -30.f; x < W * 0.34f; x += 7.f) kc.line(x, H, x + 14.f, H - 14.f, rgb(110, 200, 255), 2.f, 150);
        for (float y = H * 0.66f; y < H; y += 7.f) kc.line(0, y + 8.f, 7.f, y, rgb(110, 200, 255), 2.f, 150);
        poly(kc, {7.f, H * 0.7f, 16.f, H * 0.7f + 8.f, 16.f, H - 13.f, 7.f, H - 13.f}, paper);
        poly(kc, {7.f, H - 13.f, W * 0.26f, H - 13.f, W * 0.26f + 6.f, H - 7.f, 7.f, H - 7.f}, rgb(60, 160, 240), 120);
        kc.setClip(old);
    }
    // the title banner, slanted at its end; the second band under it
    const float th = 46.f, end = W * 0.88f;
    poly(kc, {left, 0, end, 0, end - 22.f, th, left, th}, banner);
    specks(kc, Rect{int(left), 0, int(end - left), int(th)}, 70, 41 + uint32_t(k), rgb(255, 255, 255));
    title(kc, upper(f.title), int(left + 12.f), 2, int(end - left - 70.f), int(th - 4.f), rgb(255, 255, 255), false);
    float top = th;
    if (!f.sub.empty()) {
        const float sh = 19.f;
        poly(kc, {left, th - 1.f, W * 0.64f, th - 1.f, W * 0.64f - 9.f, th + sh, left, th + sh}, banner);
        kc.line(left + 10.f, th + 0.5f, W * 0.62f, th + 0.5f, rgb(80, 78, 96), 1.f, 255);
        drawText(kc, FONT_SMB, int(left + 12.f), int(th + (sh - float(FONT_SMB.lineHeight)) * 0.5f), upper(f.sub), rgb(240, 240, 246));
        top = th + sh;
    }
    // the faction origin, top right: a pale ghost of its emblem
    if (f.origin >= 0) {
        const float s = 36.f, cx = std::min(right, W) - 24.f, cy = 23.f;
        kc.fillCircle(cx, cy, s * 0.55f, rgb(232, 232, 236));
        kc.ring(cx, cy, s * 0.55f, 1.2f, rgb(200, 200, 208));
        drawFactionIcon(kc, f.origin, int(cx - s * 0.4f), int(cy - s * 0.4f), int(s * 0.8f), 110);
    }
    float tx = left + 14.f, tw = right - tx - 14.f;
    int tb = int(H - 14.f);
    if (k == Kind::Genome || k == Kind::Paradigm) {
        const Rect pr{int(left + 8.f), int(top + 6.f), int(W * 0.3f), int(H - top - 14.f)};
        emblemPanel(kc, k, pr);
        tx = float(pr.x + pr.w) + 14.f;
        tw = right - tx - 12.f;
    }
    if (k == Kind::UnitUpgrade) tb = int(H * 0.6f);
    if (k == Kind::Ability && f.techColour >= 0) tw -= 8.f;
    words(kc, f.text, int(tx), int(top + 12.f), int(tw), tb - int(top + 12.f), ink);
    if (k == Kind::UnitUpgrade) {  // the three stat plates along the bottom
        static const char* labels[3] = {"COMBAT", "MOVE", "CAPACITY"};
        const float bw = 68.f, bh = 52.f, gap = 5.f, by = H - 22.f - bh;
        float bx = W - 10.f - 3.f * bw - 2.f * gap;
        for (int i = 0; i < 3; ++i) {
            const std::vector<float> box = clipped(bx, by, bx + bw, by + bh, 12.f);
            poly(kc, box, rgb(48, 18, 52));
            outline(kc, clipped(bx + 2.f, by + 2.f, bx + bw - 2.f, by + bh - 2.f, 11.f), rgb(120, 60, 130), 1.2f);
            // the value: its first part large, a "+1d" small with the burst
            std::string v = f.stats[i].empty() ? "-" : f.stats[i], extra;
            const size_t sp = v.find(' ');
            if (sp != std::string::npos) extra = v.substr(sp + 1), v = v.substr(0, sp);
            const int ew = extra.empty() ? 0 : 20;
            const FontData& vf = textWidth(FONT_XL, v) + ew <= int(bw) - 6 ? FONT_XL : FONT_LG;
            const int vw = textWidth(vf, v), vx = int(bx + (bw - float(vw + ew)) * 0.5f);
            drawText(kc, vf, vx, int(by + (bh - float(vf.lineHeight)) * 0.5f), v, rgb(255, 255, 255));
            if (!extra.empty()) {
                drawText(kc, FONT_SMB, vx + vw + 2, int(by + bh * 0.5f - 7.f), "+", rgb(255, 255, 255));
                burst(kc, float(vx + vw + 15), by + bh * 0.5f, 6.5f, rgb(255, 255, 255));
            }
            poly(kc, {bx + 2.f, by + bh - 1.f, bx + bw - 2.f, by + bh - 1.f, bx + bw - 7.f, H, bx + 7.f, H}, banner);
            const int lw = textWidth(FONT_XS, labels[i]);
            drawText(kc, FONT_XS, int(bx + (bw - float(lw)) * 0.5f), int(by + bh + (22.f - float(FONT_XS.lineHeight)) * 0.5f), labels[i], rgb(240, 240, 248));
            bx += bw + gap;
        }
    }
    if (k == Kind::Ability && f.techColour >= 0) {  // the colour it counts as: a black corner, an accent band along the bottom
        static const uint32_t tc[4] = {rgb(40, 120, 230), rgb(40, 170, 70), rgb(220, 50, 40), rgb(240, 200, 30)};
        const uint32_t col = tc[f.techColour & 3];
        poly(kc, {W * 0.6f, H - 6.f, W * 0.82f, H - 6.f, W * 0.8f, H, W * 0.6f - 2.f, H}, col);
        poly(kc, {W * 0.82f, H, W, H * 0.74f, W, H}, banner);
        specks(kc, Rect{int(W * 0.84f), int(H * 0.78f), int(W * 0.16f), int(H * 0.22f)}, 30, 5, rgb(255, 255, 255));
        drawSkipIcon(kc, ti::TechColor(f.techColour), int(W - 34.f), int(H - 34.f), 26);
    }
    kc.frameRoundRect(0, 0, kLandW, kLandH, int(rad), rgb(160, 160, 172), 1);
}
// where a portrait face's words go (layout units) for a layout height H
struct WordsBox {
    float x, y, w, bottom;
};
bool platedKind(Kind k) { return k == Kind::Edict || (isBase(k) && k != Kind::ActionCard); }
WordsBox portraitBox(Kind k, const Face& f, float W, float H) {
    const float side = 13.f, th = 54.f;
    const float bottom = f.foot.empty() ? H - side - 10.f : H - side - 24.f - 8.f;
    return {side + 12.f, platedKind(k) ? th + 36.f : th + 14.f, W - 2.f * side - 22.f, bottom};
}
// a portrait face's layout size: 250 x 350, taller when its words would not fit in the small font (up to 465 - the most that
// still shows that font at a readable size on a 480-line screen), then wider too (up to 470, a squarish card) - a long agenda
// (Absol's ones above all) reads better that way than in a tiny font
struct LayoutSize {
    int w, h;
};
LayoutSize portraitSize(Kind k, const Face& f) {
    static std::map<std::string, LayoutSize> memo;
    const std::string key = std::to_string(int(k)) + "|" + f.text + "|" + f.foot;
    auto it = memo.find(key);
    if (it != memo.end()) return it->second;
    if (memo.size() > 512) memo.clear();
    auto fits = [&](int W, int H) {
        const WordsBox b = portraitBox(k, f, float(W), float(H));
        return layWords(nullptr, kFontSteps[1], f.text, int(b.x), int(b.y), int(b.w), 0, 255) <= int(b.bottom);
    };
    LayoutSize out{470, 465};
    bool found = false;
    for (int H = kPortH; H <= 465 && !found; H += 10)
        if (fits(kPortW, H)) out = {kPortW, H}, found = true;
    for (int W = kPortW + 20; W <= 470 && !found; W += 20)
        if (fits(W, 465)) out = {W, 465}, found = true;
    return memo[key] = out;
}
void drawPortraitFace(Canvas& kc, Kind k, const Face& f, int WI, int HI) {
    const float W = float(WI), H = float(HI), rad = 15.f, side = 13.f;
    const int kPortW = WI, kPortH = HI;  // (this card's size)
    const uint32_t ink = rgb(26, 26, 32), paper = rgb(248, 248, 246), banner = rgb(22, 21, 26);
    const Look L = lookOf(k);
    const bool base = isBase(k);
    // an edict and the base game's cards (but the action card) carry a plate under the title: EDICT, LAW, STATUS PHASE, RELIC ...
    const bool plated = platedKind(k);
    const uint32_t trim = base ? L.rim : rgb(240, 205, 60);  // the plate's and the footer's line
    kc.fillRoundRect(0, 0, kPortW, kPortH, int(rad), paper);
    // the watermark: a pale glow and the deck's icon
    const uint32_t wglow = k == Kind::Edict ? rgb(250, 238, 190) : base ? mix(paper, L.rim, 40) : rgb(240, 234, 214);
    for (int i = 6; i >= 1; --i) kc.fillCircle(W * 0.5f, H * 0.62f, W * (0.12f + 0.06f * float(i)), wglow, 40);
    drawIcon(kc, k, W * 0.5f, H * 0.62f, W * 0.56f, base ? mix(paper, L.rim, 70) : rgb(240, 226, 170), rgb(250, 240, 200), 0.f, base ? 90 : 70);
    // the edges: an edict's and the base game's bands down both sides and along the bottom (the base game's in the deck's own
    // shades); a Twilight's Fall action card's gold and black
    {
        const Band B = bandOf(k);
        const Rect old = kc.clip();
        for (int s = 0; s < 2; ++s) {
            const float x0 = s ? W - side : 0.f;
            kc.setClip(Rect{int(x0), 0, int(side) + 1, kPortH});
            kc.fillRoundRect(s ? int(W - side * 2.f) : 0, 0, int(side * 2.f), kPortH, int(rad), rgb(16, 14, 10));
            if (k != Kind::Action) stripeBand(kc, x0, 0, x0 + side, H, uint32_t(s) + 9 + uint32_t(k) * 3, &B);
            else
                for (float y = -W; y < H; y += 16.f) poly(kc, {x0, y + side, x0 + side, y, x0 + side, y + 8.f, x0, y + side + 8.f}, L.rim, 235);
        }
        if (k != Kind::Action) {
            kc.setClip(Rect{0, int(H - side), kPortW, int(side) + 1});
            kc.fillRoundRect(0, int(H - side * 2.f), kPortW, int(side * 2.f), int(rad), rgb(16, 14, 10));
            stripeBand(kc, 0, H - side, W, H, 15 + uint32_t(k), &B);
        }
        kc.setClip(old);
    }
    // the footer: a dark band above the bottom edge ("1 VICTORY POINT", "ATTACH"; portraitBox keeps the words above it)
    if (!f.foot.empty()) {
        const float fh = 24.f, fy = H - side - fh;
        poly(kc, {side, fy, W - side, fy, W - side, H - side, side, H - side}, banner);
        kc.line(side, fy + 0.5f, W - side, fy + 0.5f, trim, 1.6f, 255);
        const std::string ft = upper(f.foot);
        const FontData& ff = textWidth(FONT_MDB, ft) <= int(W - 2 * side - 16.f) ? FONT_MDB : FONT_SMB;
        drawText(kc, ff, int((W - float(textWidth(ff, ft))) * 0.5f), int(fy + (fh - float(ff.lineHeight)) * 0.5f + 1.f), ft, lighter(trim, 0.35f));
    }
    const float th = 54.f;
    if (plated) {
        // the banner's lower edge steps down into the plate, lined in the deck's colour (an edict's in gold)
        const std::string plate = !f.sub.empty() ? upper(f.sub) : k == Kind::Edict ? std::string("EDICT") : std::string(kindName(k));
        const FontData& pf = textWidth(FONT_MDB, plate) <= int(W * 0.56f) ? FONT_MDB : FONT_SMB;
        const float half = std::max(W * 0.18f, float(textWidth(pf, plate)) * 0.5f + 16.f), pl = W * 0.5f - half, pr = W * 0.5f + half;
        const std::vector<float> b = {side, 0, W - side, 0, W - side, th, pr + 6.f, th, pr, th + 24.f, pl, th + 24.f, pl - 6.f, th, side, th};
        poly(kc, b, banner);
        specks(kc, Rect{int(side), 0, int(W - 2 * side), int(th)}, 60, 77 + uint32_t(k), rgb(255, 255, 255));
        title(kc, upper(f.title), int(side + 4.f), 4, int(W - 2 * side - 8.f), int(th - 6.f), rgb(255, 255, 255), true);
        outline(kc, {side, th, pl - 6.f, th, pl, th + 24.f, pr, th + 24.f, pr + 6.f, th, W - side, th}, trim, 1.6f, 255, false);
        drawText(kc, pf, int((W - float(textWidth(pf, plate))) * 0.5f), int(th + (24.f - float(pf.lineHeight)) * 0.5f), plate, rgb(250, 250, 255));
        const WordsBox wb = portraitBox(k, f, W, H);
        words(kc, f.text, int(wb.x), int(wb.y), int(wb.w), int(wb.bottom - wb.y), ink);
    } else {
        poly(kc, {side, 0, W - side, 0, W - side, th * 0.7f, W * 0.82f, th, side, th}, banner);
        if (base) kc.line(side, th - 0.5f, W * 0.82f, th - 0.5f, trim, 1.6f, 255);
        specks(kc, Rect{int(side), 0, int(W - 2 * side), int(th)}, 60, 78, rgb(255, 255, 255));
        title(kc, upper(f.title), int(side + 12.f), 2, int(W * 0.74f), int(th - 4.f), rgb(255, 255, 255), false);
        const WordsBox wb = portraitBox(k, f, W, H);
        words(kc, f.text, int(wb.x), int(wb.y), int(wb.w), int(wb.bottom - wb.y), ink);
    }
    kc.frameRoundRect(0, 0, kPortW, kPortH, int(rad), rgb(160, 160, 172), 1);
}

// the face drawn at its layout size and kept as a picture the size of the card asked for
const Image* faceImage(const Canvas& target, Kind k, const Face& f, int w, int h) {
    const bool land = landscape(k);
    const LayoutSize ps = land ? LayoutSize{kLandW, kLandH} : portraitSize(k, f);
    const int lw = ps.w, lh = ps.h;
    const float sc = target.scale() * float(w) / float(lw);
    const std::string key = "tfface" + std::to_string(int(k)) + "_" + std::to_string(int(sc * 1000.f)) + "_" + std::to_string(lw) + "x" + std::to_string(lh) + "_" + f.title + "_" +
                            std::to_string(std::hash<std::string>()(f.text + f.sub + f.stats[0] + f.stats[1] + f.stats[2] + f.foot) & 0xffffff) +
                            "_" + std::to_string(f.origin) + "_" + std::to_string(f.techColour);
    (void)h;
    return bakeAt(key, lw, lh, sc, [&](Canvas& kc) {
        if (land) drawLandscapeFace(kc, k, f);
        else drawPortraitFace(kc, k, f, lw, lh);
    }, 15.f);
}

}  // namespace

bool landscape(Kind k) { return int(k) <= int(Kind::Paradigm); }
bool baseGame(Kind k) { return isBase(k); }
const char* kindName(Kind k) {
    static const char* n[] = {"ABILITY", "UNIT UPGRADE", "GENOME", "PARADIGM", "EDICT", "ACTION", "ACTION CARD", "RELIC",
                              "CULTURAL", "HAZARDOUS", "INDUSTRIAL", "FRONTIER", "AGENDA", "SECRET OBJECTIVE", "STAGE I", "STAGE II",
                              "PROMISSORY NOTE"};
    return n[std::max(0, std::min(int(Kind::Count) - 1, int(k)))];
}
uint32_t kindColour(Kind k) {
    static const uint32_t c[] = {rgb(140, 64, 220), rgb(110, 60, 150), rgb(235, 120, 30), rgb(225, 40, 160), rgb(225, 185, 40), rgb(225, 185, 40),
                                 rgb(230, 90, 40),  rgb(230, 180, 60), rgb(70, 150, 255),  rgb(235, 70, 55),  rgb(60, 200, 100), rgb(180, 180, 205),
                                 rgb(90, 140, 255), rgb(220, 40, 60),   rgb(235, 180, 40), rgb(70, 150, 240), rgb(60, 190, 175)};
    return c[std::max(0, std::min(int(Kind::Count) - 1, int(k)))];
}

void back(Canvas& c, Kind k, Rect r, uint32_t now, int alpha) {
    if (r.w < 12 || r.h < 12) return;
    const std::string key = "tfback" + std::to_string(int(k)) + "_" + std::to_string(r.w) + "x" + std::to_string(r.h);
    const Image* img = bake(c, key, r.w, r.h, [&](Canvas& kc) {
        if (landscape(k)) drawLandscapeBack(kc, k, r.w, r.h);
        else drawPortraitBack(kc, k, r.w, r.h);
    });
    c.blit(*img, r.x, r.y, alpha);
    const Look L = lookOf(k);
    const float breathe = 0.72f + 0.28f * std::sin(float(now % 100000u) / 520.f);
    const float size = iconSize(k, r);
    drawIcon(c, k, float(r.x) + float(r.w) * 0.5f, float(r.y) + float(r.h) * (landscape(k) ? 0.5f : 0.49f), size, L.core, L.glow,
             breathe, alpha);
}

bool baseFace(Deck d, int c, Kind& k, Face& f) {
    using namespace ti;
    f = Face();
    switch (d) {
        case Deck::Action: {
            if (c < 0 || c >= kActionCardCount) return false;
            k = Kind::ActionCard;
            f.title = kActionCards[c].name;
            const std::string when = actionCardWhen(c), what = actionCardText(c);
            f.text = when.empty() ? what : "**" + when + ":** " + what;
            return true;
        }
        case Deck::Explore: {
            if (c < 0 || c >= kExploreCardCount) return false;
            k = Kind(int(Kind::Cultural) + (int(kExploreCards[c].type) & 3));
            f.title = kExploreCards[c].name;
            f.text = exploreText(c);
            if (f.text.rfind("ATTACH: ", 0) == 0) f.text = f.text.substr(8), f.foot = "Attach";
            else if (kExploreCards[c].kind == ExploreKind::Fragment) f.foot = "Relic fragment";
            return true;
        }
        case Deck::Relic:
            if (c < 0 || c >= kRelicCount) return false;
            k = Kind::Relic;
            f.title = kRelics[c].name;
            f.text = relicText(c);
            return true;
        case Deck::Agenda: {
            if (c < 0 || c >= kAgendaCount) return false;
            k = Kind::Agenda;
            f.title = kAgendas[c].name;
            f.sub = kAgendas[c].law ? "Law" : "Directive";
            static const char* kElect[] = {"", "Elect Player", "Elect Planet", "Elect Non-Home Planet Other Than Mecatol Rex", "Elect Law",
                                           "Elect Scored Secret Objective", "Elect Strategy Card", "", "Elect Non-Home Planet",
                                           "Elect Unit Upgrade Technology", ""};
            const int e = std::max(0, std::min(10, int(kAgendas[c].elect)));
            if (kAgendas[c].elect == Elect::ForAgainst) {
                f.text = std::string("**For:** ") + agendaText(c, false) + "\n**Against:** " + agendaText(c, true);
            } else {
                const std::string head = kElect[e];
                f.text = (head.empty() ? std::string() : "**" + head + "**\n") + agendaText(c, false);
                const std::string against = agendaText(c, true);
                if (!against.empty()) f.text += "\n**Against:** " + against;
            }
            return true;
        }
        case Deck::Objective: {
            if (c < 0 || c >= kObjectiveCount) return false;
            const int ok = kObjectives[c].kind;
            k = ok == 3 ? Kind::Secret : ok == 2 ? Kind::Stage2 : Kind::Stage1;
            f.title = kObjectives[c].name;
            static const char* phase[3] = {"Status phase", "Action phase", "Agenda phase"};
            f.sub = phase[int(kObjectives[c].phase) % 3];
            f.text = objectiveSummary(c);
            const int pts = kObjectives[c].points;
            f.foot = std::to_string(pts) + (pts == 1 ? " victory point" : " victory points");
            return true;
        }
    }
    return false;
}

int faceHeight(Kind k, const Face& f, int w) {
    if (landscape(k)) return int(std::lround(float(w) * float(kLandH) / float(kLandW)));
    const LayoutSize ps = portraitSize(k, f);
    return int(std::lround(float(w) * float(ps.h) / float(ps.w)));
}
void faceLayout(Kind k, const Face& f, int& w, int& h) {
    const LayoutSize ps = landscape(k) ? LayoutSize{kLandW, kLandH} : portraitSize(k, f);
    w = ps.w, h = ps.h;
}

void face(Canvas& c, Kind k, const Face& f, Rect r, uint32_t now, int alpha) {
    (void)now;
    if (r.w < 20 || r.h < 20) return;
    c.blit(*faceImage(c, k, f, r.w, r.h), r.x, r.y, alpha);
}

namespace {
// the back as one picture, icon included (for the turn, when it is squeezed)
const Image* backImage(const Canvas& c, Kind k, Rect r) {
    const std::string key = "tfbackfull" + std::to_string(int(k)) + "_" + std::to_string(r.w) + "x" + std::to_string(r.h);
    return bake(c, key, r.w, r.h, [&](Canvas& kc) {
        if (landscape(k)) drawLandscapeBack(kc, k, r.w, r.h);
        else drawPortraitBack(kc, k, r.w, r.h);
        const Look L = lookOf(k);
        const float size = iconSize(k, r);
        drawIcon(kc, k, float(r.w) * 0.5f, float(r.h) * (landscape(k) ? 0.5f : 0.49f), size, L.core, L.glow, 1.f, 255);
    });
}
// img drawn kx as wide and ky as tall, centred on (cx, cy) (game units), its colours times shade (a card turning away darkens)
void squeezed(Canvas& c, const Image& img, float cx, float cy, float kx, float ky, float shade, int alpha) {
    // (0.91.x, Step 2: per pixel it was float maths - 8-11 ms a frame at 1080p) the columns' sources worked out once, the
    // pixels mixed two channels at a time in integers
    static thread_local Image out;
    out.w = std::max(1, int(float(img.w) * kx + 0.5f));
    out.h = std::max(1, int(float(img.h) * ky + 0.5f));
    out.px.resize(size_t(out.w) * size_t(out.h));
    const uint32_t sh = uint32_t(std::max(0.f, std::min(1.f, shade)) * 256.f);
    std::vector<int> x0s(size_t(out.w)), x1s(size_t(out.w));
    std::vector<uint32_t> ts(size_t(out.w));
    for (int x = 0; x < out.w; ++x) {
        const float fx = std::max(0.f, (float(x) + 0.5f) / kx - 0.5f);
        x0s[size_t(x)] = std::min(img.w - 1, int(fx));
        x1s[size_t(x)] = std::min(img.w - 1, x0s[size_t(x)] + 1);
        ts[size_t(x)] = uint32_t((fx - float(int(fx))) * 256.f);
    }
    for (int y = 0; y < out.h; ++y) {
        const int sy = std::min(img.h - 1, int((float(y) + 0.5f) / ky));
        const uint32_t* row = &img.px[size_t(sy) * img.w];
        uint32_t* o = &out.px[size_t(y) * out.w];
        for (int x = 0; x < out.w; ++x) {
            const uint32_t p = row[x0s[size_t(x)]], q = row[x1s[size_t(x)]];
            if (((p | q) >> 24) == 0) {
                o[x] = 0;
                continue;
            }
            const uint32_t t = ts[size_t(x)], u = 256 - t;
            const uint32_t rb = (((p & 0x00FF00FFu) * u + (q & 0x00FF00FFu) * t) >> 8) & 0x00FF00FFu;
            const uint32_t ag = ((((p >> 8) & 0x00FF00FFu) * u + ((q >> 8) & 0x00FF00FFu) * t)) & 0xFF00FF00u;
            uint32_t v = ag | rb;
            if (sh < 256) {  // (darkening as it turns away: the colour, not the coverage)
                const uint32_t crb = (((v & 0x00FF00FFu) * sh) >> 8) & 0x00FF00FFu, cg = (((v & 0x0000FF00u) * sh) >> 8) & 0x0000FF00u;
                v = (v & 0xFF000000u) | crb | cg;
            }
            o[x] = v;
        }
    }
    const float s = std::max(0.01f, c.scale());
    c.blit(out, int(std::lround(cx - float(out.w) / s * 0.5f)), int(std::lround(cy - float(out.h) / s * 0.5f)), alpha);
}
}  // namespace

void reveal(Canvas& c, Kind k, const Face& f, Rect r, int age, uint32_t now) {
    // 0-260 ms the back comes in (a little smaller, fading up); 260-680 its icon flares and a light runs over it; 680-1040 it
    // turns over (squeezed to its edge, lifted a little, darkening as it turns away) and the face turns toward you; then the face.
    const int tIn = 260, tTurn = 680, tFace = 1040;
    const float cx = float(r.x) + float(r.w) * 0.5f, cy = float(r.y) + float(r.h) * 0.5f;
    if (age < tIn) {  // (0.91.x: the back made once at its full size and drawn smaller - not made again at every size)
        const float a = ease(float(age) / float(tIn));
        const float s = 0.9f + 0.1f * a;
        squeezed(c, *backImage(c, k, r), cx, float(r.y) + float(r.h) * 0.5f, s, s, 1.f, int(255.f * a));
        return;
    }
    if (age < tTurn) {
        const Rect rr = r;
        back(c, k, rr, now, 255);
        {  // the flare: the icon brightens, a band of light crosses the card
            const float u = float(age - tIn) / float(tTurn - tIn);
            const Look L = lookOf(k);
            const float size = iconSize(k, rr);
            drawIcon(c, k, float(rr.x) + float(rr.w) * 0.5f, float(rr.y) + float(rr.h) * (landscape(k) ? 0.5f : 0.49f), size, L.core, L.glow,
                     1.f + 0.9f * std::sin(u * kPi), int(160.f * std::sin(u * kPi)));
            // (0.91.x) the band as spans in real pixels, row by row (lines across the whole card tested every pixel of it)
            const Rect pr = c.toPx(rr);
            const float s = c.scale();
            const float bx = (float(rr.x) - float(rr.w) * 0.3f + u * float(rr.w) * 1.6f + float(c.viewX())) * s;  // at the bottom edge
            const float slope = 0.5f;  // (across per down: the band leans right going up)
            for (int y = 0; y < pr.h; ++y) {
                const float x0 = bx + float(pr.h - y) * slope;
                for (int i = 0; i < 6; ++i) {
                    const int xa = int(x0 + float(i) * 2.f * s), xb = int(x0 + float(i) * 2.f * s + 2.f * s + 0.5f);
                    const int l = std::max(pr.x, xa), rgt = std::min(pr.x + pr.w, xb);
                    if (rgt > l) c.pxSpan(l, rgt, pr.y + y, rgb(255, 255, 255), 26 + i * 4);
                }
            }
        }
        return;
    }
    if (age < tFace) {
        const float th = ease(float(age - tTurn) / float(tFace - tTurn)) * kPi;  // the card's angle, 0 (back) .. pi (face)
        const float kx = std::fabs(std::cos(th)), ky = 1.f + 0.05f * std::sin(th);
        const bool showBack = th < kPi * 0.5f;
        const Image* img = showBack ? backImage(c, k, r) : faceImage(c, k, f, r.w, r.h);
        squeezed(c, *img, cx, cy, std::max(0.02f, kx), ky, 0.5f + 0.5f * kx, 255);
        if (kx < 0.2f) {  // the card's edge catching the light
            const int a = int(220.f * (1.f - kx / 0.2f));
            c.fillRect(int(cx) - 1, int(cy - float(r.h) * ky * 0.5f), 2, int(float(r.h) * ky), lighter(lookOf(k).glow, 0.5f), a);
        }
        return;
    }
    face(c, k, f, r, now, 255);
}


// ------------------------------------------------------------------ the strategy cards
namespace {
// keeps only what lies inside the polygon (layout units; `scale` real pixels a unit), its edges smoothed (4 x 4 samples a pixel)
void polyMask(Image& img, const std::vector<float>& pts, float scale) {
    const size_t n = pts.size() / 2;
    std::vector<float> cov(size_t(img.w), 0.f), xs;
    for (int y = 0; y < img.h; ++y) {
        std::fill(cov.begin(), cov.end(), 0.f);
        for (int sub = 0; sub < 4; ++sub) {
            const float sy = (float(y) + (float(sub) + 0.5f) / 4.f) / scale;
            xs.clear();
            for (size_t i = 0, j = n - 1; i < n; j = i++) {
                const float ya = pts[2 * j + 1], yb = pts[2 * i + 1];
                if ((ya <= sy && yb > sy) || (yb <= sy && ya > sy)) xs.push_back((pts[2 * j] + (sy - ya) * (pts[2 * i] - pts[2 * j]) / (yb - ya)) * scale);
            }
            std::sort(xs.begin(), xs.end());
            for (size_t k = 0; k + 1 < xs.size(); k += 2) {
                const float a = std::max(0.f, xs[k]), b = std::min(float(img.w), xs[k + 1]);
                if (b <= a) continue;
                const int ia = int(a), ib = int(b);
                if (ia == ib) {
                    if (ia < img.w) cov[size_t(ia)] += (b - a) * 0.25f;
                    continue;
                }
                cov[size_t(ia)] += (float(ia + 1) - a) * 0.25f;
                for (int x = ia + 1; x < ib && x < img.w; ++x) cov[size_t(x)] += 0.25f;
                if (ib < img.w) cov[size_t(ib)] += (b - float(ib)) * 0.25f;
            }
        }
        for (int x = 0; x < img.w; ++x) {
            const float cv = std::min(1.f, cov[size_t(x)]);
            if (cv >= 0.999f) continue;
            const uint32_t p = img.px[size_t(y) * img.w + x], k = uint32_t(cv * 256.f);
            img.px[size_t(y) * img.w + x] = ((((p >> 24) & 255) * k >> 8) << 24) | ((((p >> 16) & 255) * k >> 8) << 16) |
                                             ((((p >> 8) & 255) * k >> 8) << 8) | ((p & 255) * k >> 8);
        }
    }
}
// text k times its font's size (the card's big number): drawn on a finer canvas and laid in
void bigText(Canvas& kc, const FontData& f, const std::string& t, float x, float y, float k, uint32_t col) {
    const int w = textWidth(f, t) + 6, h = f.lineHeight + 6;
    Canvas tmp(w, h, kc.scale() * k);
    tmp.clear(0);
    drawText(tmp, f, 3, 3, t, rgb(255, 255, 255));
    Image img;
    img.w = tmp.pw(), img.h = tmp.ph();
    img.px.resize(size_t(img.w) * size_t(img.h));
    const uint32_t R = (col >> 16) & 255, G = (col >> 8) & 255, B = col & 255;
    for (size_t i = 0; i < img.px.size(); ++i) {
        const uint32_t a = tmp.pixels()[i] & 255;
        img.px[i] = (a << 24) | ((R * a / 255) << 16) | ((G * a / 255) << 8) | (B * a / 255);
    }
    kc.blit(img, int(std::lround(x - 3.f * k)), int(std::lround(y - 3.f * k)));
}
// a four-pointed star (the cards' bullets)
void star4(Canvas& c, float cx, float cy, float r, uint32_t col) {
    poly(c, {cx, cy - r, cx + r * 0.28f, cy - r * 0.28f, cx + r, cy, cx + r * 0.28f, cy + r * 0.28f, cx, cy + r, cx - r * 0.28f, cy + r * 0.28f, cx - r, cy,
             cx - r * 0.28f, cy - r * 0.28f},
         col);
}
// bullets with a hanging indent; each line as wide as the card's slanted right edge allows at its height (right(y))
int bulletLines(Canvas* c, const Fonts& F, const std::vector<std::string>& items, int x, int y, const std::function<int(int)>& right,
                uint32_t col) {
    const FontData& body = *F.body;
    const int lh = body.lineHeight + 1, indent = body.lineHeight + 2, space = textWidth(body, " ");
    for (const std::string& item : items) {
        if (c) star4(*c, float(x) + float(indent) * 0.42f, float(y) + float(body.ascent) * 0.62f, float(body.lineHeight) * 0.32f, col);
        std::vector<std::pair<std::string, bool>> words;
        bool boldOn = false;
        size_t i = 0;
        while (i < item.size()) {
            while (i < item.size() && item[i] == ' ') ++i;
            size_t j = item.find(' ', i);
            if (j == std::string::npos) j = item.size();
            if (j > i) {
                std::string wd = item.substr(i, j - i);
                if (wd.rfind("**", 0) == 0) boldOn = true, wd = wd.substr(2);
                bool endBold = false;
                if (wd.size() >= 2 && wd.compare(wd.size() - 2, 2, "**") == 0) endBold = true, wd.resize(wd.size() - 2);
                if (!wd.empty()) words.push_back({wd, boldOn});
                if (endBold) boldOn = false;
            }
            i = j;
        }
        size_t k = 0;
        while (k < words.size()) {
            const int maxW = right(y + lh) - (x + indent);
            int lx = 0;
            size_t e = k;
            while (e < words.size()) {
                const int ww = textWidth(words[e].second ? *F.bold : body, words[e].first);
                if (e > k && lx + space + ww > maxW) break;
                lx += (e > k ? space : 0) + ww;
                ++e;
            }
            if (c) {
                int cx = x + indent;
                for (size_t q = k; q < e; ++q) {
                    if (q > k) cx += space;
                    drawText(*c, words[q].second ? *F.bold : body, cx, y, words[q].first, col);
                    cx += textWidth(words[q].second ? *F.bold : body, words[q].first);
                }
            }
            y += lh;
            k = e;
        }
        y += lh / 3;
    }
    return y;
}
// neon streaks: thin glowing lines in the card's colour along a band (the strips over the black bars)
void streaks(Canvas& c, float x0, float y0, float x1, float y1, uint32_t col, uint32_t seed) {
    uint32_t s = seed * 2654435761u + 11u;
    const float h = y1 - y0;
    poly(c, {x0 + h, y0, x1, y0, x1 - h * 0.6f, y1, x0, y1}, col, 235);
    for (int i = 0; i < 9; ++i) {
        const float yy = y0 + h * (0.15f + 0.7f * float(rnd(s) % 100) / 100.f), xa = x0 + (x1 - x0) * float(rnd(s) % 60) / 100.f;
        const float len = (x1 - x0) * (0.1f + float(rnd(s) % 40) / 100.f);
        c.line(xa, yy, std::min(x1, xa + len), yy, lighter(col, 0.6f), 0.9f + float(rnd(s) % 10) / 10.f, 200);
    }
    for (int i = 0; i < 5; ++i) {
        const float xa = x0 + (x1 - x0) * float(rnd(s) % 100) / 100.f;
        poly(c, {xa, y1, xa + h * 0.25f, y1, xa + h * 0.85f, y0, xa + h * 0.6f, y0}, lighter(col, 0.35f), 120);
    }
}

void drawStrategy(Canvas& kc, const StrategyFace& f) {
    const float W = float(kStrategyW), H = float(kStrategyH);
    const uint32_t col = f.colour, black = rgb(18, 17, 22), ink = rgb(28, 26, 30);
    // the card's edge: x where the slanted right side is at height y
    auto edge = [&](float y) { return y <= H * 0.1f ? W : W - (y - H * 0.1f) / (H * 0.9f) * W * 0.465f; };
    // the words first (measured): the largest font for which both parts fit; the SECONDARY bar sits at 0.585 of the height when
    // there is room, higher when the secondary words need it (as Calamitas is printed); a long text gets a tighter layout (narrower
    // margins, a smaller gap) before a smaller font
    const int px = int(W * 0.05f), sx = int(W * 0.05f);
    const float barH = H * 0.053f, streakH = H * 0.037f, foot = H * (f.tf ? 0.91f : 0.965f);  // (the set's mark)
    float margin = W * 0.06f, gap = H * 0.03f;
    int py = int(H * 0.215f);
    auto right = [&](int y) { return int(edge(float(y)) - margin); };
    int fi = 2;
    float y2 = H * 0.585f;
    bool found = false;
    for (int i = 0; i < 3 && !found; ++i)
        for (int tight = 0; tight < 2 && !found; ++tight) {
            margin = tight ? W * 0.035f : W * 0.06f, gap = tight ? H * 0.014f : H * 0.03f, py = int(tight ? H * 0.207f : H * 0.215f);
            const int pEnd = bulletLines(nullptr, kFontSteps[i], f.primary, px, py, right, ink);
            // where the secondary words would end with the bar at y: they get narrower the lower they are, so try the heights in turn
            for (float y = H * 0.585f; y >= float(pEnd) + 2.f && y >= H * 0.3f; y -= 2.f)
                if (bulletLines(nullptr, kFontSteps[i], f.secondary, sx, int(y + streakH + barH + gap), right, ink) <= int(foot)) {
                    fi = i, y2 = y, found = true;
                    break;
                }
            if (!found && i == 2 && tight) fi = 2, y2 = std::max(float(pEnd) + 2.f, H * 0.3f);
        }
    const float barY = y2 + streakH, sy = barY + barH + gap;
    // the paper: tinted, deeper toward each section's foot, a white haze to the right
    for (int y = 0; y < kStrategyH; y += 2) {
        const float yy = float(y);
        const float u = yy < y2 ? (yy - H * 0.18f) / std::max(1.f, y2 - H * 0.18f) : (yy - barY) / std::max(1.f, H - barY);
        kc.fillRect(0, y, kStrategyW, 2, mix(rgb(255, 255, 255), col, int(85.f + 80.f * std::max(0.f, std::min(1.f, u)))));
    }
    for (int i = 6; i >= 1; --i) kc.fillCircle(W * 0.72f, H * 0.42f, W * 0.08f * float(i), rgb(255, 255, 255), 36);
    for (int i = 6; i >= 1; --i) kc.fillCircle(W * 0.6f, H * 0.86f, W * 0.07f * float(i), rgb(255, 255, 255), 36);
    // the faint deck icons behind the words
    if (f.mark[0] >= 0) drawIcon(kc, Kind(f.mark[0]), W * 0.48f, (H * 0.2f + y2) * 0.5f, W * 0.42f, rgb(255, 255, 255), rgb(255, 255, 255), 0.f, 150);
    if (f.mark[1] >= 0) drawIcon(kc, Kind(f.mark[1]), W * 0.33f, (sy + H) * 0.5f, W * 0.3f, rgb(255, 255, 255), rgb(255, 255, 255), 0.f, 150);
    // the left margin's grid of light: two bright rules down the edge, crossings at the bars
    for (float x : {2.5f, 7.f}) kc.line(x, 0, x, H, lighter(col, 0.5f), 1.3f, 220);
    kc.fillRect(0, 0, 10, kStrategyH, col, 90);
    for (float y : {H * 0.115f, y2 + streakH * 0.4f}) {
        kc.line(0, y, W * 0.12f, y, lighter(col, 0.6f), 1.2f, 230);
        for (int i = 4; i >= 1; --i) kc.fillCircle(5.f, y, float(i) * 3.f, rgb(255, 255, 255), 40);
    }
    // the title band and the number's block, black with stars
    poly(kc, {0, 0, W * 0.895f, 0, W, H * 0.1f, 0, H * 0.1f}, black);
    poly(kc, {W * 0.7f, H * 0.09f, W, H * 0.09f, edge(H * 0.2f), H * 0.2f, W * 0.8f, H * 0.2f}, black);
    specks(kc, Rect{0, 0, kStrategyW, int(H * 0.2f)}, 70, uint32_t(f.number) * 7, rgb(255, 255, 255));
    // the streaks under the title band, the PRIMARY bar, the streaks over the SECONDARY bar and the bar
    streaks(kc, W * 0.08f, H * 0.098f, W * 0.74f, H * 0.135f, col, uint32_t(f.number));
    poly(kc, {W * 0.05f, H * 0.135f, W * 0.76f, H * 0.135f, W * 0.83f, H * 0.192f, W * 0.05f, H * 0.192f}, black);
    streaks(kc, 0.f, y2, edge(y2) - W * 0.04f, barY, col, uint32_t(f.number) + 50);
    poly(kc, {W * 0.03f, barY, edge(barY), barY, edge(barY + barH), barY + barH, W * 0.03f, barY + barH}, black);
    specks(kc, Rect{int(W * 0.03f), int(barY), int(W * 0.7f), int(barH)}, 16, uint32_t(f.number) * 13, rgb(255, 255, 255));
    // the words on them: the name (a little larger than the font), the number (larger still), the two headings
    const std::string name = upper(f.name);
    const float tk = std::min(1.3f, W * 0.68f / float(std::max(1, textWidth(FONT_LG, name))));
    bigText(kc, FONT_LG, name, W * 0.055f, (H * 0.1f - float(FONT_LG.lineHeight) * tk) * 0.5f + 1.f, tk, rgb(255, 255, 255));
    const std::string num = std::to_string(f.number);
    const float nk = 1.35f;
    bigText(kc, FONT_XL, num, W * 0.88f - float(textWidth(FONT_XL, num)) * nk * 0.5f, H * 0.012f, nk, rgb(255, 255, 255));
    const char* ph = f.tf || f.primary.size() > 1 ? "PRIMARY ABILITIES" : "PRIMARY ABILITY";
    const char* sh = "SECONDARY ABILITY";
    const float hk = std::min({1.f, (W * 0.7f) / float(textWidth(FONT_MDB, ph)), (edge(barY + barH) - W * 0.1f) / float(textWidth(FONT_MDB, sh))});
    bigText(kc, FONT_MDB, ph, W * 0.075f, H * 0.135f + (H * 0.057f - float(FONT_MDB.lineHeight) * hk) * 0.5f + 1.f, hk, rgb(255, 255, 255));
    bigText(kc, FONT_MDB, sh, W * 0.06f, barY + (barH - float(FONT_MDB.lineHeight) * hk) * 0.5f + 1.f, hk, rgb(255, 255, 255));
    // the bullets
    bulletLines(&kc, kFontSteps[fi], f.primary, px, py, right, ink);
    bulletLines(&kc, kFontSteps[fi], f.secondary, sx, int(sy), right, ink);
    // the set's mark at the foot (Twilight's Fall)
    if (f.tf) {
        const float mx = edge(H * 0.95f) - W * 0.09f, my = H * 0.95f;
        kc.fillCircle(mx, my, 5.2f, black);
        poly(kc, {mx + 1.5f, my - 4.f, mx - 2.5f, my + 0.6f, mx - 0.2f, my + 0.6f, mx - 1.5f, my + 4.f, mx + 2.5f, my - 0.6f, mx + 0.2f, my - 0.6f}, rgb(255, 255, 255));
    }
}
}  // namespace

void strategyCard(Canvas& c, const StrategyFace& f, Rect r, int alpha) {
    if (r.w < 20 || r.h < 20) return;
    const float sc = c.scale() * float(r.w) / float(kStrategyW);
    std::string key = "tfstrat_" + f.name + "_" + std::to_string(f.number) + "_" + std::to_string(f.colour) + "_" + std::to_string(int(sc * 1000.f));
    std::string all;
    for (const auto& t : f.primary) all += t + "|";
    for (const auto& t : f.secondary) all += t + "|";
    key += "_" + std::to_string(std::hash<std::string>()(all) & 0xffffff);
    const float W = float(kStrategyW), H = float(kStrategyH);
    static std::map<std::string, Image> masked;
    auto it = masked.find(key);
    if (it == masked.end()) {
        if (masked.size() > 48) masked.clear();
        const Image* img = bakeAt(key, kStrategyW, kStrategyH, sc, [&](Canvas& kc) { drawStrategy(kc, f); });
        Image m = *img;
        polyMask(m, {0, H * 0.012f, W * 0.012f, 0, W * 0.895f, 0, W, H * 0.1f, W * 0.535f, H, 0, H}, sc);
        it = masked.emplace(key, std::move(m)).first;
    }
    c.blit(it->second, r.x, r.y, alpha);
}

// The small strategy card (draft, owner 2026-11-26 19:00: "make the small strategy cards draft as well (that shows when a bot player
// uses the strategy card on the right screen)"): the big card's look on the landscape shape of cards::strategy - a black title band
// with the name and the number's black block, neon streaks in the card's colour, the tinted paper, the PRIMARY bar and the first
// primary ability, the faint deck icon. Under 70 units wide: the shape, the colour and a large number only (the web's mini cards).
namespace {
void drawStrategyMini(Canvas& kc, const StrategyFace& f, bool tiny) {
    const float W = float(kStrategyMiniW), H = float(kStrategyMiniH);
    const uint32_t col = f.colour, black = rgb(18, 17, 22), ink = rgb(28, 26, 30);
    for (int y = 0; y < kStrategyMiniH; y += 2)
        kc.fillRect(0, y, kStrategyMiniW, 2, mix(rgb(255, 255, 255), col, int(95.f + 75.f * float(y) / H)));
    for (int i = 6; i >= 1; --i) kc.fillCircle(W * 0.72f, H * 0.66f, W * 0.045f * float(i), rgb(255, 255, 255), 34);
    // the left margin's light, as on the big card
    for (float x : {2.5f, 7.f}) kc.line(x, 0, x, H, lighter(col, 0.5f), 1.3f, 220);
    kc.fillRect(0, 0, 10, kStrategyMiniH, col, 90);
    if (tiny) {
        poly(kc, {0, 0, W * 0.93f, 0, W, H * 0.12f, W, H * 0.3f, 0, H * 0.3f}, black);
        specks(kc, Rect{0, 0, kStrategyMiniW, int(H * 0.3f)}, 24, uint32_t(f.number) * 7, rgb(255, 255, 255));
        streaks(kc, W * 0.02f, H * 0.3f, W * 0.96f, H * 0.4f, col, uint32_t(f.number));
        const std::string num = std::to_string(f.number);
        const float nk = 1.75f;
        const float nw = float(textWidth(FONT_XL, num)) * nk, ny = H * 0.4f + (H * 0.6f - float(FONT_XL.lineHeight) * nk) * 0.5f;
        // a dark outline under the white number so it reads on any colour
        for (int dx = -3; dx <= 3; dx += 3)
            for (int dy = -3; dy <= 3; dy += 3)
                if (dx || dy) bigText(kc, FONT_XL, num, (W - nw) * 0.5f + float(dx), ny + float(dy), nk, black);
        bigText(kc, FONT_XL, num, (W - nw) * 0.5f, ny, nk, rgb(255, 255, 255));
        return;
    }
    if (f.mark[0] >= 0) drawIcon(kc, Kind(f.mark[0]), W * 0.8f, H * 0.7f, H * 0.5f, rgb(255, 255, 255), rgb(255, 255, 255), 0.f, 150);
    // the title band and the number's block, black with stars
    poly(kc, {0, 0, W * 0.74f, 0, W * 0.74f, H * 0.3f, 0, H * 0.3f}, black);
    poly(kc, {W * 0.74f, 0, W * 0.93f, 0, W, H * 0.12f, W, H * 0.42f, W * 0.8f, H * 0.42f, W * 0.74f, H * 0.3f}, black);
    specks(kc, Rect{0, 0, kStrategyMiniW, int(H * 0.4f)}, 40, uint32_t(f.number) * 7, rgb(255, 255, 255));
    streaks(kc, W * 0.03f, H * 0.3f, W * 0.72f, H * 0.39f, col, uint32_t(f.number));
    // the PRIMARY bar
    poly(kc, {W * 0.035f, H * 0.44f, W * 0.5f, H * 0.44f, W * 0.54f, H * 0.53f, W * 0.035f, H * 0.53f}, black);
    const std::string name = upper(f.name);
    const float tk = std::min(1.25f, W * 0.66f / float(std::max(1, textWidth(FONT_LG, name))));
    bigText(kc, FONT_LG, name, W * 0.05f, (H * 0.3f - float(FONT_LG.lineHeight) * tk) * 0.5f + 1.f, tk, rgb(255, 255, 255));
    const std::string num = std::to_string(f.number);
    const float nk = 1.2f;
    bigText(kc, FONT_XL, num, W * 0.87f - float(textWidth(FONT_XL, num)) * nk * 0.5f, H * 0.01f, nk, rgb(255, 255, 255));
    const char* ph = f.tf || f.primary.size() > 1 ? "PRIMARY ABILITIES" : "PRIMARY ABILITY";
    const float hk = std::min(1.f, W * 0.42f / float(textWidth(FONT_XS, ph)));
    bigText(kc, FONT_XS, ph, W * 0.055f, H * 0.44f + (H * 0.09f - float(FONT_XS.lineHeight) * hk) * 0.5f + 1.f, hk, rgb(255, 255, 255));
    // the first primary ability (the words without the bold marks), up to 3 lines
    if (!f.primary.empty()) {
        std::string t;
        for (const std::string& b : f.primary) t += (t.empty() ? "" : " ") + b;
        for (size_t k; (k = t.find("**")) != std::string::npos;) t.erase(k, 2);
        const auto lines = wrapText(FONT_XS, t, int(W * 0.66f));
        float y = H * 0.56f;
        for (size_t i = 0; i < lines.size() && i < 3; ++i) {
            std::string l = lines[i];
            if (i == 2 && lines.size() > 3) l += " ...";
            drawText(kc, FONT_XS, int(W * 0.055f), int(y), l, ink);
            y += float(FONT_XS.lineHeight) - 1.f;
        }
    }
    if (f.tf) {  // the set's mark
        const float mx = W * 0.95f, my = H * 0.9f;
        kc.fillCircle(mx, my, 5.2f, black);
        poly(kc, {mx + 1.5f, my - 4.f, mx - 2.5f, my + 0.6f, mx - 0.2f, my + 0.6f, mx - 1.5f, my + 4.f, mx + 2.5f, my - 0.6f, mx + 0.2f, my - 0.6f}, rgb(255, 255, 255));
    }
}
}  // namespace

void strategyMini(Canvas& c, const StrategyFace& f, Rect r, int alpha) {
    if (r.w < 8 || r.h < 5) return;
    const bool tiny = r.w < 70;
    const float sc = c.scale() * float(r.w) / float(kStrategyMiniW);
    const std::string key = "tfmini_" + std::string(tiny ? "t" : "f") + f.name + "_" + std::to_string(f.number) + "_" + std::to_string(f.colour) +
                            "_" + std::to_string(int(sc * 1000.f)) + (f.primary.empty() ? "" : "_" + std::to_string(std::hash<std::string>()(f.primary[0]) & 0xffff));
    const float W = float(kStrategyMiniW), H = float(kStrategyMiniH);
    static std::map<std::string, Image> masked;
    auto it = masked.find(key);
    if (it == masked.end()) {
        if (masked.size() > 64) masked.clear();
        const Image* img = bakeAt(key, kStrategyMiniW, kStrategyMiniH, sc, [&](Canvas& kc) { drawStrategyMini(kc, f, tiny); });
        Image m = *img;
        polyMask(m, {0, 0, W * 0.93f, 0, W, H * 0.12f, W, H, W * 0.05f, H, 0, H * 0.9f}, sc);
        it = masked.emplace(key, std::move(m)).first;
    }
    c.blit(it->second, r.x, r.y, alpha);
}

bool tfFace(int deck, int card, Kind& k, Face& f) {
    using namespace ti;
    f = Face();
    switch (deck) {
        case 0:
            if (card < 0 || card >= kTfAbilityCount) return false;
            k = Kind::Ability;
            f.title = kTfAbilities[card].name;
            f.text = kTfAbilities[card].text;
            f.origin = kTfAbilities[card].origin;
            f.techColour = int(kTfAbilities[card].color);
            return true;
        case 1: {
            if (card < 0 || card >= kTfUpgradeCount) return false;
            const TfUpgradeDef& u = kTfUpgrades[card];
            k = Kind::UnitUpgrade;
            f.title = u.name;
            f.sub = unitTypeName(u.type);
            f.text = u.text;
            f.origin = u.origin;
            if (u.unit >= 0 && u.unit < kUnitCount) {
                const UnitDef& d = kUnits[u.unit];
                // (0.90.1, owner 2026-11-29: "Its showing no production on the card during the inaugural splice") the unit's own
                // abilities, listed under the card's text as the printed card does ("+ PRODUCTION 2") - Letani Warrior, Saggitaria and
                // Advanced Carrier have no other words, so their cards looked blank. One line of bullets, so long cards still fit.
                const std::string own = u.text ? u.text : "";
                std::string kw;
                auto roll = [](int v, int dice) { return std::to_string(v) + (dice > 1 ? " (x" + std::to_string(dice) + ")" : ""); };
                auto add = [&](const std::string& word) { kw += (kw.empty() ? "" : "   ") + std::string("\xE2\x80\xA2 ") + word; };
                if (d.afb > 0) add("ANTI-FIGHTER BARRAGE " + roll(d.afb, d.afbDice));
                if (d.bombard > 0) add("BOMBARDMENT " + roll(d.bombard, d.bombardDice));
                if (d.shield) add("PLANETARY SHIELD");
                if (d.cannon > 0) add("SPACE CANNON " + roll(d.cannon, d.cannonDice));
                if (d.sustain) add("SUSTAIN DAMAGE");
                // (Helios Entity: "This unit's PRODUCTION value is equal to 2 more than the resource value of this planet" - the game
                // adds the resources in unitDef; its data says 2)
                if (!std::strcmp(u.key, "tf-heliosentity") || d.productionPlusResources) add("PRODUCTION X");
                else if (d.production > 0) add("PRODUCTION " + std::to_string(d.production));
                // (the mech / flagship cards that only adjust the king's own unit - "Keep this card in your play area; ..." - list none)
                if (!kw.empty() && own.rfind("Keep this card in your play area", 0) != 0) f.text = (own.empty() ? "" : own + "\n") + "**" + kw + "**";
                if (d.combat > 0) f.stats[0] = std::to_string(d.combat) + (d.combatDice > 1 ? " x" + std::to_string(d.combatDice) : "");
                if (d.move > 0) f.stats[1] = std::to_string(d.move);
                if (d.capacity > 0) f.stats[2] = std::to_string(d.capacity);
            }
            return true;
        }
        case 2:
        case 3: {
            const int n = deck == 2 ? kTfGenomeCount : kTfParadigmCount;
            if (card < 0 || card >= n) return false;
            const TfLeaderCard& l = deck == 2 ? kTfGenomes[card] : kTfParadigms[card];
            k = deck == 2 ? Kind::Genome : Kind::Paradigm;
            f.title = l.name;
            f.sub = l.title ? l.title : "";
            f.text = std::string(l.window ? l.window : "") + (l.window && *l.window ? " " : "") + (l.text ? l.text : "");
            f.origin = l.origin;
            return true;
        }
        case 4:
            if (card < 0 || card >= kTfEdictCount) return false;
            k = Kind::Edict;
            f.title = kTfEdicts[card].name;
            f.text = kTfEdicts[card].text;
            return true;
        case 5:
            if (card < 0 || card >= kActionCardCount) return false;
            k = Kind::Action;
            f.title = kActionCards[card].name;
            f.text = std::string("**") + actionCardWhen(card) + ":** " + actionCardText(card);
            return true;
        default: return false;
    }
}

StrategyFace tfStrategy(int i) {
    StrategyFace f;
    f.number = i + 1;
    static const char* names[8] = {"Lux", "Noctis", "Tyrannus", "Civitas", "Amicus", "Calamitas", "Magus", "Aeterna"};
    static const uint32_t cols[8] = {rgb(232, 36, 40),  rgb(246, 126, 18), rgb(250, 206, 24), rgb(40, 188, 64),
                                     rgb(36, 170, 148), rgb(34, 150, 230), rgb(128, 60, 200), rgb(232, 40, 168)};
    f.name = names[i & 7];
    f.colour = cols[i & 7];
    switch (i & 7) {
        case 0:
            f.primary = {"Gain 3 command tokens.", "Spend any amount of influence to gain 1 command token for every 3 influence spent."};
            f.secondary = {"Spend any amount of influence to gain 1 command token for every 3 influence spent."};
            break;
        case 1:
            f.primary = {"Initiate a genome splice.", "Ready up to 2 planets."};
            f.secondary = {"Spend 1 token from your strategy pool to participate in the genome splice."};
            f.mark[0] = int(Kind::Genome);
            break;
        case 2:
            f.primary = {"Choose a player other than the speaker. That player gains the speaker token.",
                         "Choose a player other than the speaker or tyrant. That player gains the benediction token.", "Draw 2 action cards."};
            f.secondary = {"Spend 1 token from your strategy pool to draw 2 action cards."};
            f.mark[0] = int(Kind::Edict), f.mark[1] = int(Kind::Action);
            break;
        case 3:
            f.primary = {"Either place 1 structure on a planet you control or use the **PRODUCTION** ability of 1 of your space docks.",
                         "Place 1 structure on a planet you control."};
            f.secondary = {"Spend 1 token from your strategy pool to place 1 structure on a planet you control."};
            break;
        case 4:
            f.primary = {"Gain 3 trade goods.", "Replenish commodities.",
                         "Choose any number of other players. Those players use the secondary ability of this strategy card without "
                         "spending a command token."};
            f.secondary = {"Spend 1 token from your strategy pool to replenish your commodities."};
            break;
        case 5:
            f.primary = {"Initiate a unit upgrade splice.", "Resolve the **PRODUCTION** abilities of your units in 1 system."};
            f.secondary = {"Spend 1 token from your strategy pool and 4 resources to either participate in the unit upgrade splice or use "
                           "the Production abilities of the units in your home system."};
            f.mark[0] = int(Kind::UnitUpgrade);
            break;
        case 6:
            f.primary = {"Initiate an ability splice. You may spend 3 resources and 3 influence to add 1 additional ability to the pool; "
                         "if you do, after each player has chosen, it passes back to you and you take an additional ability."};
            f.secondary = {"Spend 1 token from your strategy pool and 3 resources or 3 influence to participate in the ability splice."};
            f.mark[0] = int(Kind::Ability);
            break;
        default:
            f.primary = {"Immediately score 1 public objective if you fulfill its requirements; otherwise, draw 1 paradigm.",
                         "Gain 1 victory point if you control Mecatol Rex; otherwise, draw 1 secret objective."};
            f.secondary = {"Spend 1 token from your strategy pool to draw 1 secret objective or 1 paradigm."};
            f.mark[0] = int(Kind::Paradigm);
            break;
    }
    return f;
}

}  // namespace tfcards
