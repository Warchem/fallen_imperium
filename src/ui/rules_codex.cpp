#include "ui/rules_codex.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "gfx/canvas.h"

namespace {

constexpr float kPi = 3.14159265f;
// the codex's own pixel grid round the spine: -kHalfW..kHalfW across, -kUp..kDown down
constexpr int kHalfW = 56, kUp = 60, kDown = 54;
constexpr int kGW = kHalfW * 2 + 1, kGH = kUp + kDown + 1;

struct Cell {
    float r = 0.f, g = 0.f, b = 0.f, a = 0.f;
};
struct Col {
    float r, g, b;
};
constexpr Col kCyan{70, 220, 255}, kMag{255, 70, 210}, kWhite{255, 255, 255}, kIce{190, 240, 255}, kGold{240, 190, 70},
    kPurple{120, 40, 150}, kDeep{60, 20, 90}, kInk{60, 140, 190};

// the ordered dither (4 x 4 Bayer), placed as the draft's layer had it
inline float bayer(int i, int j) {
    static const int kB[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    return (float(kB[(j + 64) & 3][(i + 67) & 3]) + 0.5f) / 16.f;
}
// a steady random number for spark k (the draft's sparks came from a seeded generator)
inline float hashf(int k, int salt) {
    uint32_t h = uint32_t(k) * 2654435761U ^ uint32_t(salt) * 40503U;
    h ^= h >> 15;
    h *= 2246822519U;
    h ^= h >> 13;
    return float(h % 10000U) / 10000.f;
}

struct Pt {
    float x, y;
};

class Grid {
public:
    Grid() : cells_(size_t(kGW * kGH)) {}
    void clear() { std::fill(cells_.begin(), cells_.end(), Cell{}); }
    void put(int i, int j, Col c, float alpha) {
        if (i < -kHalfW || i > kHalfW || j < -kUp || j > kDown) return;
        Cell& p = cells_[size_t((j + kUp) * kGW + (i + kHalfW))];
        const float a = alpha / 255.f;
        p.r = p.r * (1.f - a) + c.r * a;
        p.g = p.g * (1.f - a) + c.g * a;
        p.b = p.b * (1.f - a) + c.b * a;
        p.a = std::max(p.a, alpha);
    }
    void dot(float x, float y, Col c, float alpha = 255.f) { put(int(std::lround(x)), int(std::lround(y)), c, alpha); }
    void line(Pt p0, Pt p1, Col c, float alpha = 255.f) {
        const float dx = p1.x - p0.x, dy = p1.y - p0.y;
        const int n = std::max(1, int(std::ceil(std::max(std::fabs(dx), std::fabs(dy)))));
        for (int k = 0; k <= n; ++k) dot(p0.x + dx * float(k) / float(n), p0.y + dy * float(k) / float(n), c, alpha);
    }
    // a filled polygon: each row, the cells between pairs of edge crossings
    void poly(const std::vector<Pt>& p, Col c, float alpha = 255.f) {
        if (p.size() < 3) return;
        float y0 = p[0].y, y1 = p[0].y;
        for (const Pt& q : p) y0 = std::min(y0, q.y), y1 = std::max(y1, q.y);
        std::vector<float> xs;
        for (int j = int(std::ceil(y0)); j <= int(std::floor(y1)); ++j) {
            xs.clear();
            const float y = float(j);
            for (size_t k = 0; k < p.size(); ++k) {
                const Pt a = p[k], b = p[(k + 1) % p.size()];
                if ((a.y <= y && b.y > y) || (b.y <= y && a.y > y)) xs.push_back(a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y));
            }
            std::sort(xs.begin(), xs.end());
            for (size_t k = 0; k + 1 < xs.size(); k += 2)
                for (int i = int(std::ceil(xs[k] - 0.5f)); i <= int(std::floor(xs[k + 1] + 0.5f)); ++i) put(i, j, c, alpha);
        }
    }
    const Cell& cell(int k) const { return cells_[size_t(k)]; }

private:
    std::vector<Cell> cells_;
};

// a flat-topped hex turning round the upright axis, tilted toward us
void hexagon(Pt out[6], float cx, float cy, float r, float turn) {
    for (int k = 0; k < 6; ++k) {
        const float a = kPi / 3.f * float(k);
        const float x = std::cos(a) * r, z = std::sin(a) * r;
        out[k] = Pt{cx + x * std::cos(turn) - z * std::sin(turn), cy + (x * std::sin(turn) + z * std::cos(turn)) * 0.5f};
    }
}

}  // namespace

namespace rulescodex {

void draw(Canvas& c, float cx, float cy, uint32_t now, bool hover, int fade, bool small) {
    static Grid grid;
    grid.clear();
    const float t = float(now % 600000U) / 1000.f;
    if (hover && !small)  // the glow under the pointer (the black hole's is magenta, the star's cyan: this one gold)
        for (int j = -52; j <= 52; ++j)
            for (int i = -52; i <= 52; ++i)
                if (i * i + j * j < 52 * 52 && bayer(i, j) < 0.16f) grid.put(i, j, kGold, 120.f);
    const float top0 = -4.f;
    // the hologram: a dithered cone rising from the pages, scan lines through it
    for (int j = -52; j <= -6; ++j) {
        const float k = std::min(1.f, std::max(0.f, float(-6 - j) / 46.f));
        const float halfw = 10.f + 18.f * k, dens = 0.10f + 0.22f * (1.f - k) + (hover ? 0.08f : 0.f);
        for (int i = -int(halfw); i <= int(halfw); ++i) {
            const float th = bayer(i, j);
            if ((j & 1) == 0) {
                if (th < dens) grid.put(i, j, kCyan, 150.f);
            } else if (th < dens * 0.5f) {
                grid.put(i, j, kIce, 110.f);
            }
        }
    }
    // the galaxy hex turning in it (Mecatol Rex a gold dot at its heart, a smaller hex ring round it), a faint beam from the spine
    const float spin = t * (hover ? 1.6f : 0.9f), hy = -34.f + std::sin(t * 2.2f) * 1.5f;
    for (int j = int(std::floor(hy)) + 1; j < -5; ++j)
        if (bayer(0, j) < 0.5f) grid.put(0, j, kMag, 170.f);
    Pt hex[6];
    hexagon(hex, 0.f, hy, 18.f, spin);
    for (int a = 0; a < 6; ++a) grid.line(hex[a], hex[(a + 1) % 6], kCyan);
    for (int a = 0; a < 6; ++a) grid.dot(hex[a].x, hex[a].y, kWhite);  // the six systems round Mecatol Rex
    hexagon(hex, 0.f, hy, 8.f, -spin * 1.3f);
    for (int a = 0; a < 6; ++a) grid.line(hex[a], hex[(a + 1) % 6], kIce);
    for (int j = int(std::ceil(hy - 1.5f)); j <= int(std::floor(hy + 1.5f)); ++j)
        for (int i = -1; i <= 1; ++i)
            if (std::fabs(float(j) - hy) < 1.5f) grid.put(i, j, kGold, 255.f);
    // sparks drifting up out of the cone
    for (int s = 0; s < 9; ++s) {
        const float ph = hashf(s, 1), sp = 0.6f + 0.8f * hashf(s, 2);
        const float k = std::fmod(t * sp / 3.f + ph, 1.f);
        const float x = -14.f + 28.f * hashf(s, 3) + std::sin((t + ph * 7.f) * 2.f) * 2.f, y = -6.f - 48.f * k;
        const Col col = s % 3 == 0 ? kCyan : s % 3 == 1 ? kWhite : kMag;
        grid.put(int(std::floor(x)), int(std::floor(y)), col, k < 0.7f ? 255.f : 255.f * (1.f - k) / 0.3f);
    }
    // the tome: covers (deep purple, gold corners) under two arched pages with lines of text
    auto pageTop = [top0](float u) { return top0 - 7.f * std::sin(kPi * std::min(u, 1.f) * 0.85f) + 3.f * (1.f - u); };
    for (int side = -1; side <= 1; side += 2) {
        std::vector<Pt> cover, page;
        for (int i = 0; i <= 12; ++i) cover.push_back(Pt{float(side) * 24.f * float(i) / 12.f, pageTop(float(i) / 12.f) - 1.f});
        for (int i = 12; i >= 0; --i) cover.push_back(Pt{float(side) * 25.f * float(i) / 12.f, pageTop(float(i) / 12.f) + 16.f});
        grid.poly(cover, kDeep);
        for (int i = 0; i <= 12; ++i) page.push_back(Pt{float(side) * 22.f * float(i) / 12.f, pageTop(float(i) / 12.f)});
        for (int i = 12; i >= 0; --i) page.push_back(Pt{float(side) * 22.f * float(i) / 12.f, pageTop(float(i) / 12.f) + 13.f});
        grid.poly(page, kIce);
        for (int row = 3; row < 12; row += 3)  // the text: rows of short bars
            for (int i = 2; i <= 20; ++i)
                if ((i * 7 + row * 3) % 5 != 0) grid.dot(float(side * i), pageTop(float(i) / 22.f) + float(row), kInk);
        const int ex = side * 25;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                grid.dot(float(ex + dx), pageTop(1.f) + 15.f + float(dy), kGold);
                grid.dot(float(ex + dx), pageTop(1.f) - 1.f + float(dy), kGold);
            }
    }
    for (int j = int(top0) + 2; j <= int(top0) + 18; ++j) grid.put(0, j, kPurple, 255.f);  // the spine's crease
    // a page turning every 3 s (in 0.9 s), right to left over the spine
    const float ph = std::fmod(t, 3.f) / 0.9f;
    if (ph < 1.f) {
        const float th = kPi * (ph * ph * (3.f - 2.f * ph)), w = 22.f * std::cos(th), lift = 12.f * std::sin(th);
        const std::vector<Pt> pts = {{0.f, top0 + 2.f}, {w, top0 - lift - 3.f}, {w, top0 - lift + 10.f}, {0.f, top0 + 15.f}};
        grid.poly(pts, std::fabs(std::cos(th)) > 0.3f ? kWhite : kIce);
        grid.line(pts[1], pts[2], kCyan);
    }
    for (int j = 15; j <= 17; ++j)  // a soft cyan light under the book
        for (int i = -29; i <= 29; ++i)
            if (bayer(i, j) < 0.35f) grid.put(i, j, kCyan, 140.f);

    // onto the canvas: each cell a block of real pixels (about 0.9 units on a PC screen, a unit on the Miyoo's; half that small)
    const float s = c.scale() * (small ? 0.5f : 1.f);
    const int k = s <= 1.f ? 1 : std::max(1, int(std::lround(s * 0.889f)));
    const int step = small && c.scale() <= 1.f ? 2 : 1;  // (the Miyoo's small one: every other cell)
    const int px0 = int(std::lround(c.fX(cx))), py0 = int(std::lround(c.fY(cy)));
    for (int j = -kUp; j <= kDown; j += step) {
        const int y = py0 + (j / step) * k;
        if (y + k <= 0 || y >= c.ph()) continue;
        for (int i = -kHalfW; i <= kHalfW; i += step) {
            const Cell& p = grid.cell((j + kUp) * kGW + (i + kHalfW));
            if (p.a <= 0.f) continue;
            const float u = 255.f / p.a;
            auto ch = [u](float v) { return int(std::min(255.f, v * u)); };
            const int al = int(p.a) * fade / 255;
            if (al <= 0) continue;
            const int x = px0 + (i / step) * k;
            c.pxFillRect(x, y, x + k, y + k, rgb(ch(p.r), ch(p.g), ch(p.b)), al);
        }
    }
}

}  // namespace rulescodex
