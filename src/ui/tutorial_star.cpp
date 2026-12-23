#include "ui/tutorial_star.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "gfx/canvas.h"

namespace {
#include "app/gen/tutorial_emblems.inc"

constexpr float kPi = 3.14159265f;
// (the float powf / expf need a newer glibc than the Miyoo's 2.4 symbols: the double ones don't)
inline float powD(float a, float b) { return float(std::pow(double(a), double(b))); }
inline float expD(float a) { return float(std::exp(double(a))); }
// the star's own pixel grid: cells from -kHalfW to kHalfW across, -kUp to kDown down (in star pixels round the centre)
constexpr int kHalfW = 84, kUp = 62, kDown = 64;
constexpr int kGW = kHalfW * 2 + 1, kGH = kUp + kDown + 1;

struct Cell {
    float r = 0.f, g = 0.f, b = 0.f, a = 0.f;
};
struct Col {
    float r, g, b;
};
constexpr Col kCyan{70, 220, 255}, kMag{255, 70, 210}, kWhite{255, 255, 255}, kIce{190, 240, 255}, kBeamFar{60, 150, 200},
    kPath{130, 110, 190}, kGlow{70, 220, 255};

// the ordered dither of the art's skies (4 x 4 Bayer), by the cell's place on the grid
inline float bayer(int i, int j) {
    static const int kB[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    return (float(kB[(j + 64) & 3][(i + 64) & 3]) + 0.5f) / 16.f;
}

class Grid {
public:
    Grid() : cells_(size_t(kGW * kGH)) {}
    void clear() { std::fill(cells_.begin(), cells_.end(), Cell{}); }
    // the cell at star pixel (i, j) (0, 0 = the centre); nullptr off the grid
    Cell* at(int i, int j) {
        if (i < -kHalfW || i > kHalfW || j < -kUp || j > kDown) return nullptr;
        return &cells_[size_t((j + kUp) * kGW + (i + kHalfW))];
    }
    void put(int i, int j, Col c, float alpha) {  // over what is there (alpha 0..255)
        Cell* p = at(i, j);
        if (!p) return;
        const float a = alpha / 255.f;
        p->r = p->r * (1.f - a) + c.r * a;
        p->g = p->g * (1.f - a) + c.g * a;
        p->b = p->b * (1.f - a) + c.b * a;
        p->a = std::max(p->a, alpha);
    }
    const Cell& cell(int k) const { return cells_[size_t(k)]; }

private:
    std::vector<Cell> cells_;
};

}  // namespace

namespace tutstar {

void draw(Canvas& c, float cx, float cy, uint32_t now, bool hover, bool attract, int fade) {
    static Grid grid;
    grid.clear();
    const float t = float(now % 600000U) / 1000.f;
    const float pulse = 0.5f + 0.5f * std::sin(2.f * kPi * t / 1.5f);
    // the beam axis turns round a tilted cone (a lighthouse); facing you (z > 0) it flashes
    const float gam = 38.f * kPi / 180.f, om = 2.f * kPi / 3.f;
    const float mx = std::sin(gam) * std::cos(om * t), my = -std::cos(gam), mz = std::sin(gam) * std::sin(om * t);
    const float flash = powD(std::max(0.f, mz / std::sin(gam)), 6.f);

    // the glow under the pointer (the black hole's is magenta; this one cyan) - or, not opened yet, one that comes and goes
    const float glowFill = hover ? 0.16f : attract ? 0.02f + 0.06f * (0.5f + 0.5f * std::sin(2.f * kPi * t / 2.4f)) : 0.f;
    const float glowR = hover ? 52.f : 44.f;
    if (glowFill > 0.f)
        for (int j = -52; j <= 52; ++j)
            for (int i = -52; i <= 52; ++i)
                if (float(i * i + j * j) < glowR * glowR && bayer(i, j) < glowFill) grid.put(i, j, kGlow, hover ? 120.f : 100.f);

    // the haze: sparse magenta outside, cyan denser toward the core
    const float hazeR = 9.f + 2.f * pulse + 6.f * flash;
    for (int j = -30; j <= 30; ++j)
        for (int i = -30; i <= 30; ++i) {
            const float d = std::sqrt(float(i * i + j * j));
            const float haze = expD(-d / hazeR), th = bayer(i, j);
            if (d < 30.f && d > 13.f && th < haze * 0.9f) grid.put(i, j, kMag, 200);
            if (d < 22.f && d > 6.f && th < haze * 1.6f) grid.put(i, j, kCyan, 230);
        }

    auto beams = [&](bool front) {
        for (int s = -1; s <= 1; s += 2) {
            const float ux = float(s) * mx, uy = float(s) * my, uz = float(s) * mz;
            if ((uz > 0.f) != front) continue;
            const float ln = std::hypot(ux, uy);
            if (ln < 1e-3f) continue;
            const float dx = ux / ln, dy = uy / ln, len = 50.f * ln + 6.f;
            const float boost = 1.f + 1.5f * powD(std::max(uz, 0.f) / std::sin(gam), 4.f);
            // the beam's box on the grid
            const float ex = dx * len, ey = dy * len, wmax = 1.2f + len * 0.11f + 1.f;
            const int i0 = int(std::floor(std::min(0.f, ex) - wmax)), i1 = int(std::ceil(std::max(0.f, ex) + wmax));
            const int j0 = int(std::floor(std::min(0.f, ey) - wmax)), j1 = int(std::ceil(std::max(0.f, ey) + wmax));
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i) {
                    const float along = float(i) * dx + float(j) * dy;
                    const float across = std::fabs(-float(i) * dy + float(j) * dx);
                    const float width = 1.2f + along * 0.11f;
                    if (along <= 3.f || along >= len || across >= width) continue;
                    const float k = std::max(0.f, 1.f - along / len) * std::max(0.f, 1.f - across / (width + 0.01f));
                    const float th = bayer(i, j);
                    if (th < k * 0.9f * boost) grid.put(i, j, front ? kCyan : kBeamFar, front ? 235.f : 150.f);
                    if (th < k * 0.35f * boost && across < width * 0.45f) grid.put(i, j, kIce, front ? 255.f : 160.f);
                }
        }
    };
    auto orbit = [&](bool front) {  // the emblems' path, faint
        for (int k = 0; k < 360; k += 5) {
            const float a = float(k) * kPi / 180.f;
            if ((std::sin(a) > 0.f) != front) continue;
            grid.put(int(std::cos(a) * 46.f), int(std::sin(a) * 15.f), kPath, front ? 150.f : 80.f);
        }
    };
    auto dust = [&](bool front) {  // a ring of 2 x 2 sparks, as the black hole's disc
        for (int k = 0; k < 34; ++k) {
            const float a = 2.f * kPi * t / 7.f * (k % 3 == 0 ? 1.3f : 1.f) + float(k) * 0.185f;
            if ((std::sin(a) > 0.f) != front) continue;
            const float rr = 30.f + float((k * 37) % 13);
            const int x = int(std::floor(std::cos(a) * rr)), y = int(std::floor(std::sin(a) * rr * 0.32f));
            const Col col = k % 4 == 0 ? kWhite : k % 2 ? kCyan : kMag;
            const float al = hover ? 255.f : front ? 230.f : 110.f;
            for (int oy = 0; oy < 2; ++oy)
                for (int ox = 0; ox < 2; ++ox) grid.put(x + ox, y + oy, col, al);
        }
    };
    auto emblems = [&](bool front) {  // Sol, Hacan and Xxcha round the star, larger as they come near
        for (int k = 0; k < 3; ++k) {
            const float a = 2.f * kPi * t / 6.f + float(k) * 2.f * kPi / 3.f + 0.6f;
            if ((std::sin(a) > 0.f) != front) continue;
            const float depth = (std::sin(a) + 1.f) / 2.f;
            const TutEmblem& e = kTutEmblem[k][std::min(4, int(depth * 5.f))];
            const float fadeFar = !front && !hover ? 0.5f + 0.5f * depth : 1.f;
            const int x0 = int(std::lround(std::cos(a) * 46.f - float(e.n) / 2.f));
            const int y0 = int(std::lround(std::sin(a) * 15.f - float(e.n) / 2.f));
            for (int y = 0; y < e.n; ++y)
                for (int x = 0; x < e.n; ++x) {
                    const uint32_t p = e.px[y * e.n + x];
                    if (!p) continue;
                    grid.put(x0 + x, y0 + y, Col{float((p >> 16) & 255U), float((p >> 8) & 255U), float(p & 255U)}, 255.f * fadeFar);
                }
        }
    };

    // the far side, the star, the near side
    orbit(false);
    beams(false);
    dust(false);
    emblems(false);
    const float core = 4.2f + 0.8f * pulse + 2.f * flash;
    const float spike = 12.f + 7.f * pulse + 10.f * flash;
    for (int j = -32; j <= 32; ++j)
        for (int i = -32; i <= 32; ++i) {
            const float d = std::sqrt(float(i * i + j * j));
            if (d < core + 2.2f) grid.put(i, j, kIce, 255);
            if (d < core) grid.put(i, j, kWhite, 255);
            // the twinkling cross: four spikes, longer on the pulse (and on a flash)
            if (d <= core || d >= spike) continue;
            const float ang = std::atan2(float(j), float(i));
            for (int q = 0; q < 4; ++q) {
                float da = std::fabs(std::fmod(ang - float(q) * kPi / 2.f + 3.f * kPi, 2.f * kPi) - kPi);
                if (da * d >= 0.7f) continue;
                if (bayer(i, j) < (1.f - d / spike) * 1.7f || d < core + 4.f) grid.put(i, j, kWhite, 255);
            }
        }
    orbit(true);
    beams(true);
    dust(true);
    emblems(true);

    // onto the canvas: each cell a block of real pixels (about 0.9 units on a PC screen, a unit on the Miyoo's)
    const float s = c.scale();
    const int k = s <= 1.f ? 1 : std::max(1, int(std::lround(s * 0.889f)));
    const int px0 = int(std::lround(c.fX(cx))), py0 = int(std::lround(c.fY(cy)));
    for (int j = -kUp; j <= kDown; ++j) {
        const int y = py0 + j * k;
        if (y + k <= 0 || y >= c.ph()) continue;
        for (int i = -kHalfW; i <= kHalfW; ++i) {
            const Cell& p = grid.cell((j + kUp) * kGW + (i + kHalfW));
            if (p.a <= 0.f) continue;
            // the colours were laid over clear: brought back to full strength, the cell's own transparency kept
            const float u = 255.f / p.a;
            auto ch = [u](float v) { return int(std::min(255.f, v * u)); };
            const int al = int(p.a) * fade / 255;
            if (al <= 0) continue;
            const int x = px0 + i * k;
            c.pxFillRect(x, y, x + k, y + k, rgb(ch(p.r), ch(p.g), ch(p.b)), al);
        }
    }
}

}  // namespace tutstar
