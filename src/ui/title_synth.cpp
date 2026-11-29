#include "ui/title_synth.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "gfx/canvas.h"
#include "gfx/image.h"
#include "platform/platform.h"

namespace titlesynth {
namespace {

constexpr float kPi = 3.14159265358979f;
constexpr uint32_t kCycle = 36000u;  // the race loops every 36 s
// the chase camera: the ground is y = 0, the camera kHc above it, kF the focal length (game units); the grid rushes at kSpeed
constexpr float kHc = 70.f, kF = 520.f, kSpeed = 420.f, kGrid = 40.f, kPod = 60.f, kRoad = 104.f;
constexpr float kCx = 320.f;  // the vanishing point across

uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
float h01(uint32_t s) { return float(hash32(s) & 0xFFFFFFu) / 16777216.f; }
float clamp01(float x) { return x < 0.f ? 0.f : x > 1.f ? 1.f : x; }
float smooth(float a, float b, float x) {
    const float t = clamp01((x - a) / (b - a));
    return t * t * (3.f - 2.f * t);
}
float fracf(float x) { return x - std::floor(x); }
int ci(float v) { return v < 0.f ? 0 : v > 255.f ? 255 : int(v); }
uint32_t col3(float r, float g, float b) { return 0xFF000000u | uint32_t(ci(r)) << 16 | uint32_t(ci(g)) << 8 | uint32_t(ci(b)); }
struct C3 {
    float r, g, b;
};
C3 lerp(C3 a, C3 b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
C3 unpack(uint32_t p) { return {float((p >> 16) & 255), float((p >> 8) & 255), float(p & 255)}; }
// a colour ramp: stops at 0..1
C3 ramp(const C3* cs, const float* at, int n, float t) {
    if (t <= at[0]) return cs[0];
    for (int i = 1; i < n; ++i)
        if (t <= at[i]) return lerp(cs[i - 1], cs[i], (t - at[i - 1]) / (at[i] - at[i - 1]));
    return cs[n - 1];
}
// a cheap atan2 (for the wire globe's meridians), within ~0.005 rad
float fastAtan2(float y, float x) {
    const float ax = std::fabs(x), ay = std::fabs(y);
    if (ax < 1e-6f && ay < 1e-6f) return 0.f;
    const float a = std::min(ax, ay) / std::max(ax, ay), s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = 1.57079637f - r;
    if (x < 0.f) r = 3.14159274f - r;
    return y < 0.f ? -r : r;
}

// light: an additive, soft radial glow (aspect < 1 flattens it - a glow lying on the grid)
void glow(Canvas& c, float gx, float gy, float r, float aspect, C3 col, float k) {
    const float cx = c.fX(gx), cy = c.fY(gy), R = std::max(0.6f, c.fx(r)), Ry = std::max(0.6f, R * aspect);
    const Rect clip = c.pxClip();
    const int x0 = std::max(clip.x, int(cx - R)), x1 = std::min(clip.x + clip.w, int(cx + R) + 1);
    const int y0 = std::max(clip.y, int(cy - Ry)), y1 = std::min(clip.y + clip.h, int(cy + Ry) + 1);
    if (x0 >= x1 || y0 >= y1 || k <= 0.f) return;
    uint32_t* px = c.pixels();
    const int W = c.pw();
    const float iR = 1.f / R, iRy = 1.f / Ry;
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = px + size_t(y) * size_t(W);
        const float dy = (float(y) + 0.5f - cy) * iRy, dy2 = dy * dy;
        if (dy2 >= 1.f) continue;
        for (int x = x0; x < x1; ++x) {
            const float dx = (float(x) + 0.5f - cx) * iR, d2 = dx * dx + dy2;
            if (d2 >= 1.f) continue;
            float f = 1.f - d2;
            f = f * f * k;
            const uint32_t p = row[x];
            row[x] = col3(float((p >> 16) & 255) + col.r * f, float((p >> 8) & 255) + col.g * f, float(p & 255) + col.b * f);
        }
    }
}

// ------------------------------------------------------------------ the chase camera
struct Cam {
    float H;  // the horizon's height on the screen (game units; moves with the pan)
    bool P(float x, float y, float z, float& sx, float& sy) const {  // world -> screen; false behind the camera
        if (z < 1.f) return false;
        sx = kCx + x * kF / z;
        sy = H + (kHc - y) * kF / z;
        return true;
    }
};

// ------------------------------------------------------------------ the sky
C3 skyAt(float hgt) {  // the sky's colour this far above the horizon: night far up, the sunset's glow at the horizon
    static const C3 cs[] = {{255, 132, 118}, {232, 60, 140}, {120, 26, 124}, {44, 12, 82}, {16, 6, 40}, {6, 4, 20}};
    static const float at[] = {0.f, 34.f, 120.f, 250.f, 430.f, 640.f};
    if (hgt >= at[5]) return cs[5];
    for (int i = 1; i < 6; ++i)
        if (hgt <= at[i]) return lerp(cs[i - 1], cs[i], smooth(0.f, 1.f, (hgt - at[i - 1]) / (at[i] - at[i - 1])));
    return cs[5];
}

void skyFill(Canvas& c, const Cam& cam, float skyK) {
    uint32_t* px = c.pixels();
    const int W = c.pw(), Hp = c.ph();
    const float s = c.scale();
    const int last = std::min(Hp, int(std::ceil(c.fY(cam.H))) + 1);
    for (int y = 0; y < last; ++y) {
        C3 k = skyAt(cam.H - (float(y) + 0.5f) / s);
        const uint32_t v = col3(k.r * skyK, k.g * skyK, k.b * skyK);
        std::fill(px + size_t(y) * size_t(W), px + size_t(y) * size_t(W) + size_t(W), v);
    }
}

// stars: thick far up, gone in the sunset's glow (drawn live over the kept sky - not over the setting planet and its rings)
void stars(Canvas& c, const Cam& cam, float skyK, float t, float xl, float xr, Rect sun) {
    const int n = c.unscaled() ? 170 : 300;
    for (int i = 0; i < n; ++i) {
        const float hgt = 70.f + h01(uint32_t(i) * 40503u + 11u) * 900.f;
        const float y = cam.H - hgt;
        if (y < -3.f || y > 483.f) continue;
        const float x = xl + h01(uint32_t(i) * 2654435761u + 7u) * (xr - xl);
        if (x > float(sun.x) && x < float(sun.x + sun.w) && y > float(sun.y) && y < float(sun.y + sun.h)) continue;
        const float vis = smooth(110.f, 300.f, hgt) * skyK;
        if (vis <= 0.f) continue;
        const float b = h01(uint32_t(i) * 7u + 13u);
        const float tw = 0.65f + 0.35f * std::sin(t * (0.7f + 2.f * h01(uint32_t(i) + 5u)) + float(i));
        c.fillCircle(x, y, b > 0.93f ? 1.25f : 0.7f, b > 0.75f ? rgb(255, 226, 236) : rgb(196, 214, 255), int(vis * tw * (110.f + 140.f * b)));
    }
}

// ------------------------------------------------------------------ the ringed planet setting on the horizon
// (owner: "the retro planet ... It has a gradient like the retro sunset") a ringed giant in a synth sun's colours - pale gold at the
// top, coral, hot pink below - its lower half cut by the drifting stripes, faint cloud bands; the rings cross in front of it (and
// behind, seen through the stripes); a pink glow round it
void ringedSun(Canvas& c, const Cam& cam, float SX, float SY, float R, float t, float skyK) {
    uint32_t* px = c.pixels();
    const int W = c.pw(), Hp = c.ph();
    const float cx = c.fX(SX), cy = c.fY(SY), Rp = c.fx(R);
    const float A = 2.5f * Rp, kFlat = 0.2f, rho = -0.21f;
    const float cr = std::cos(rho), sr = std::sin(rho);
    const int x0 = std::max(0, int(cx - A - 3.f)), x1 = std::min(W, int(cx + A + 4.f));
    const float ext = std::max(Rp * 1.6f, A * (std::fabs(sr) + kFlat) + 4.f);
    const int y0 = std::max(0, int(cy - ext)), y1 = std::min(std::min(Hp, int(cy + ext)), int(std::ceil(c.fY(cam.H))) + 1);
    static const C3 pc[] = {{255, 242, 150}, {255, 200, 96}, {255, 128, 108}, {255, 66, 150}, {206, 40, 178}};
    static const float pat[] = {0.f, 0.33f, 0.58f, 0.8f, 1.f};
    static const C3 rc[] = {{120, 232, 255}, {160, 150, 255}, {200, 110, 255}, {255, 96, 206}};
    static const float rat[] = {0.f, 0.35f, 0.65f, 1.f};
    const float stripeK = 8.2f, drift = t * 0.f;  // (still, as in the owner's picture: the sky is drawn once and kept)
    const float px1 = 1.f / Rp;
    const float fadeK = skyK < 1.f ? skyK : 1.f;  // (0.88.0, owner: a darker box round it while the sky faded in - it was faded twice)
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = px + size_t(y) * size_t(W);
        const float dy = float(y) + 0.5f - cy, ny = dy / Rp;
        // the stripes of the lower half: wider further down, drifting down
        const float gw = ny > -0.08f ? 0.1f + 0.46f * smooth(-0.08f, 0.95f, ny) : 0.f;
        const float ph = fracf(ny * stripeK - drift);
        const bool gap = gw > 0.f && ph < gw;
        const C3 base = ramp(pc, pat, 5, clamp01((ny + 1.f) * 0.5f));
        for (int x = x0; x < x1; ++x) {
            const float dx = float(x) + 0.5f - cx, nx = dx / Rp;
            const float d2 = nx * nx + ny * ny;
            // the rings
            const float u = dx * cr + dy * sr, v = -dx * sr + dy * cr;
            const float q = std::sqrt(u * u + (v / kFlat) * (v / kFlat)) / A;
            float ra = 0.f;
            C3 rcol{0, 0, 0};
            if (q > 0.47f && q < 1.f) {
                float band = 0.55f + 0.4f * std::sin(q * 97.f) * std::sin(q * 97.f);
                if (q > 0.70f && q < 0.735f) band *= 0.12f;  // a gap like Cassini's
                if (q > 0.885f && q < 0.9f) band *= 0.25f;
                band *= smooth(0.47f, 0.5f, q) * (1.f - smooth(0.975f, 1.f, q));
                ra = band * 0.85f;
                rcol = ramp(rc, rat, 4, (q - 0.47f) / 0.53f);
            }
            const bool front = v > 0.f;
            C3 o = unpack(row[x]);
            if (d2 < 2.25f && d2 >= 0.97f) {  // the glow round it
                const float g = 1.f - (std::sqrt(d2) - 1.f) / 0.5f, gg = g * g * 0.5f * fadeK;
                o.r += 255.f * gg * 0.55f, o.g += 110.f * gg * 0.55f, o.b += 150.f * gg * 0.55f;
            }
            rcol = C3{rcol.r * fadeK, rcol.g * fadeK, rcol.b * fadeK};
            if (ra > 0.f && !front) o = lerp(o, rcol, ra);
            if (d2 < 1.f && !gap) {
                const float d = std::sqrt(d2), nz = std::sqrt(std::max(0.f, 1.f - d2));
                const float bands = 1.f + 0.07f * std::sin(ny * 26.f + 1.4f * std::sin(nx * 2.5f + ny * 4.f + t * 0.05f));
                const float limb = 0.8f + 0.2f * nz;
                C3 p{base.r * bands * limb * fadeK, base.g * bands * limb * fadeK, base.b * bands * limb * fadeK};
                const float aa = clamp01((1.f - d) / px1);
                o = lerp(o, p, aa);
            }
            if (ra > 0.f && front) o = lerp(o, rcol, ra);
            row[x] = col3(o.r, o.g, o.b);  // (the sky under it is already faded: only what's drawn here takes the fade)
        }
    }
}

// ------------------------------------------------------------------ the wireframe mountains (baked once per screen)
// dark triangles with neon edges (the owner's vaporwave picture), a dimmer violet range behind; in a strip whose row kBase is the
// horizon. Drawn on black and on white: the difference gives the alpha.
constexpr int kMtnH = 120, kBase = 112;
void mountainsOn(Canvas& m, float x0, float x1) {
    struct Peak {
        float x, h, w;
    };
    // across the widest screen (-110 .. 750): a gap round the middle where the track runs to the setting planet
    static const Peak back[] = {{-120, 44, 120}, {-10, 52, 140}, {120, 40, 110}, {210, 30, 100}, {430, 32, 100}, {520, 56, 130}, {650, 42, 120}, {760, 50, 140}};
    static const Peak front[] = {{-90, 78, 110}, {20, 96, 120}, {150, 60, 100}, {244, 22, 60},  {396, 26, 60},
                                 {490, 92, 120}, {600, 70, 100}, {700, 88, 120}, {790, 60, 100}};
    for (int layer = 0; layer < 2; ++layer) {
        const Peak* pk = layer ? front : back;
        const int np = layer ? int(sizeof(front) / sizeof(front[0])) : int(sizeof(back) / sizeof(back[0]));
        auto hAt = [&](float x) {
            float h = 0.f;
            for (int i = 0; i < np; ++i) {
                const float d = std::fabs(x - pk[i].x) / pk[i].w;
                if (d < 1.f) h = std::max(h, pk[i].h * (1.f - d) * (1.f - d * 0.35f));
            }
            return h;
        };
        const float dx = layer ? 13.f : 17.f;
        const int rows = layer ? 5 : 3;
        const int cols = int((x1 - x0) / dx) + 2;
        std::vector<float> X(size_t((cols + 1) * (rows + 1))), Y(X.size());
        for (int j = 0; j <= rows; ++j)
            for (int i = 0; i <= cols; ++i) {
                const float jit = (j > 0 && j < rows) ? (h01(uint32_t(i * 31 + j * 977 + layer * 5)) - 0.5f) * dx * 0.7f : 0.f;
                const float x = x0 + float(i) * dx + jit + (j % 2 ? dx * 0.5f : 0.f);
                const float hh = hAt(x);
                const float yj = (h01(uint32_t(i * 13 + j * 7 + 101 + layer)) - 0.5f) * (j > 0 && j < rows ? 5.f : 0.f);
                X[size_t(j * (cols + 1) + i)] = x;
                Y[size_t(j * (cols + 1) + i)] = float(kBase) - hh * float(j) / float(rows) + yj * (hh > 4.f ? 1.f : 0.f);
            }
        const uint32_t fillLo = layer ? rgb(14, 8, 46) : rgb(34, 12, 64), fillHi = layer ? rgb(26, 18, 80) : rgb(52, 22, 86);
        const uint32_t edge = layer ? rgb(70, 150, 255) : rgb(170, 90, 230), ridge = layer ? rgb(150, 230, 255) : rgb(220, 140, 255);
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i) {
                const size_t a = size_t(j * (cols + 1) + i), b = a + 1, cc = a + size_t(cols + 1), d = cc + 1;
                const float k = float(j) / float(rows);
                for (int tri = 0; tri < 2; ++tri) {
                    float xs[3], ys[3];
                    if (tri == 0) xs[0] = X[a], ys[0] = Y[a], xs[1] = X[b], ys[1] = Y[b], xs[2] = X[cc], ys[2] = Y[cc];
                    else xs[0] = X[b], ys[0] = Y[b], xs[1] = X[d], ys[1] = Y[d], xs[2] = X[cc], ys[2] = Y[cc];
                    if (std::max(std::fabs(ys[0] - kBase), std::max(std::fabs(ys[1] - kBase), std::fabs(ys[2] - kBase))) < 0.6f) continue;
                    m.fillPolygon(xs, ys, 3, mix(fillLo, fillHi, int(k * 255.f)));
                    const int ea = layer ? 150 : 90;
                    for (int e = 0; e < 3; ++e) {
                        const float ax = xs[e], ay = ys[e], bx = xs[(e + 1) % 3], by = ys[(e + 1) % 3];
                        if (std::fabs(ay - kBase) < 0.6f && std::fabs(by - kBase) < 0.6f) continue;
                        m.line(ax, ay, bx, by, edge, layer ? 1.f : 0.8f, ea);
                    }
                }
            }
        for (int i = 0; i < cols; ++i) {  // the ridge line, brighter
            const size_t a = size_t(rows * (cols + 1) + i);
            if (Y[a] < kBase - 2.f || Y[a + 1] < kBase - 2.f) m.line(X[a], Y[a], X[a + 1], Y[a + 1], ridge, layer ? 1.2f : 0.9f, layer ? 220 : 140);
        }
    }
}
const Image& mountains(const Canvas& c) {
    static Image img;
    static float madeS = -1.f;
    static int madeW = -1, madeV = -99999;
    if (madeS == c.scale() && madeW == c.fullWidth() && madeV == c.viewX()) return img;
    madeS = c.scale(), madeW = c.fullWidth(), madeV = c.viewX();
    Canvas a(c.fullWidth(), kMtnH, c.scale()), b(c.fullWidth(), kMtnH, c.scale());
    a.clear(rgb(0, 0, 0));
    b.clear(rgb(255, 255, 255));
    Canvas* cs[2] = {&a, &b};
    for (Canvas* m : cs) {  // the same view as the screen's: game x -viewX is the strip's left edge
        m->setView(c.viewX(), c.width());
        m->setClip(Rect{-m->viewX(), 0, m->fullWidth(), kMtnH});
        mountainsOn(*m, -float(m->viewX()) - 20.f, float(m->fullWidth() - m->viewX()) + 20.f);
    }
    img.w = a.pw(), img.h = a.ph();
    img.px.assign(size_t(img.w) * size_t(img.h), 0);
    const uint32_t* pa = a.pixels();
    const uint32_t* pb = b.pixels();
    for (size_t i = 0; i < img.px.size(); ++i) {
        const int ga = int((pa[i] >> 8) & 255), gb = int((pb[i] >> 8) & 255);
        const int al = std::max(0, std::min(255, 255 - (gb - ga)));
        if (al <= 0) continue;
        img.px[i] = uint32_t(al) << 24 | (pa[i] & 0xFFFFFFu);
    }
    return img;
}

// ------------------------------------------------------------------ the grid racing towards us
// per real pixel below the horizon: the ground plane's z for the row, the nearest grid lines (anti-aliased, glowing, fading out
// where they'd crowd together), the darker track down the middle with its cyan rails, the setting planet's glow on the grid, haze
void ground(Canvas& c, const Cam& cam, float t, float skyK) {
    uint32_t* px = c.pixels();
    const int W = c.pw(), Hp = c.ph();
    const float s = c.scale(), ox = float(c.viewX());
    const float scroll = std::fmod(t * kSpeed, kGrid);
    const int y0 = std::max(0, int(std::floor(c.fY(cam.H))));
    // the setting planet's glow along the grid: by column
    static std::vector<float> refl;
    refl.assign(size_t(W), 0.f);
    for (int x = 0; x < W; ++x) {
        const float q = ((float(x) + 0.5f) / s - ox - kCx) / 110.f;
        refl[size_t(x)] = q * q < 1.f ? (1.f - q * q) * (1.f - q * q) : 0.f;
    }
    // the picture is mirrored round the vanishing point: work out the right half (and whatever the mirror doesn't reach), copy
    const float mirror = 2.f * (kCx + ox) * s - 1.f;  // real x -> mirror - x
    const int xm = std::max(0, std::min(W, int(std::ceil(mirror * 0.5f))));
    const int leftOnly = std::max(0, int(std::floor(mirror - float(W - 1))));  // columns left of the mirror's reach
    const float invG = 1.f / kGrid;
    for (int y = y0; y < Hp; ++y) {
        const float gy = (float(y) + 0.5f) / s, dy = gy - cam.H;
        if (dy <= 0.25f) continue;
        uint32_t* row = px + size_t(y) * size_t(W);
        const float z = kHc * kF / dy;
        const float zpp = z * z / (kHc * kF * s);  // ground depth per real pixel row
        const float fz = (z + scroll) * invG, dl = std::fabs(fz - std::floor(fz + 0.5f)) * kGrid / zpp;
        const float fadeH = clamp01(1.f - zpp / (kGrid * 0.4f));
        const float hl = clamp01(1.25f - dl) * fadeH, hg = (dl < 6.f ? (1.f - dl / 6.f) * (1.f - dl / 6.f) * 0.32f : 0.f) * fadeH;
        const float fog = smooth(500.f, 2400.f, z);
        const float haze = 1.f - smooth(0.f, 34.f, dy);
        const float xpp = z / (kF * s), ixpp = 1.f / xpp;
        const float fadeV = clamp01(1.f - xpp / (kGrid * 0.3f));
        const C3 base = lerp(C3{20, 5, 40}, C3{44, 10, 66}, smooth(150.f, 1400.f, z));
        const C3 road{base.r * 0.55f, base.g * 0.6f, base.b * 0.7f};
        const float k = 1.f - fog * 0.85f;
        const float rr = (1.f - smooth(0.f, 150.f, dy)) * 0.42f;
        // the fog and haze as one affine step: out = o * A + B (times the fade-in)
        const float f1 = fog * 0.55f, h1 = haze * 0.75f, A = (1.f - f1) * (1.f - h1) * skyK;
        const C3 B{(150.f * f1 * (1.f - h1) + 255.f * h1) * skyK, (40.f * f1 * (1.f - h1) + 118.f * h1) * skyK, (120.f * f1 * (1.f - h1) + 150.f * h1) * skyK};
        auto shadeAt = [&](int x, float wx) -> uint32_t {
            const float aw = std::fabs(wx);
            const bool onRoad = aw < kRoad;
            const float fx = wx * invG, dv = std::fabs(fx - std::floor(fx + 0.5f)) * kGrid * ixpp;
            const float vl = dv < 1.15f ? (1.15f - dv) * fadeV : 0.f, vg = (dv < 4.f ? (1.f - dv * 0.25f) * (1.f - dv * 0.25f) * 0.28f : 0.f) * fadeV;
            float I = std::max(hl, vl), Gl = hg + vg;
            const C3& b0 = onRoad ? road : base;
            if (onRoad) I *= 0.42f, Gl *= 0.5f;
            float r = b0.r + (255.f * Gl + 255.f * I) * k, g = b0.g + (40.f * Gl + 120.f * I) * k, bl = b0.b + (190.f * Gl + 232.f * I) * k;
            const float de = std::fabs(aw - kRoad) * ixpp;  // the track's rails: cyan
            if (de < 7.f) {
                const float el = clamp01(1.6f - de), eg = (1.f - de / 7.f) * (1.f - de / 7.f) * 0.5f;
                r += (60.f * eg + 150.f * el) * k, g += (200.f * eg + 245.f * el) * k, bl += (255.f * eg + 255.f * el) * k;
            }
            const float rf = refl[size_t(x)] * rr;
            r += 255.f * rf, g += 110.f * rf, bl += 140.f * rf;
            return col3(r * A + B.r, g * A + B.g, bl * A + B.b);
        };
        const float wx0 = ((0.5f / s - ox) - kCx) * z / kF;
        for (int x = xm; x < W; ++x) {
            const uint32_t v = shadeAt(x, wx0 + float(x) * xpp);
            row[x] = v;
            const int xr = int(mirror - float(x) + 0.5f);
            if (xr >= 0 && xr < xm) row[xr] = v;
        }
        for (int x = 0; x < std::min(leftOnly, xm); ++x) row[x] = shadeAt(x, wx0 + float(x) * xpp);
    }
}

// the haze above the horizon, in front of the mountains' feet
void hazeAbove(Canvas& c, const Cam& cam, float skyK) {
    uint32_t* px = c.pixels();
    const int W = c.pw();
    const float s = c.scale();
    const int y1 = std::min(c.ph(), int(std::ceil(c.fY(cam.H))));
    const int y0 = std::max(0, int(c.fY(cam.H - 30.f)));
    for (int y = y0; y < y1; ++y) {
        const float hgt = cam.H - (float(y) + 0.5f) / s;
        const float k = (1.f - clamp01(hgt / 30.f));
        const int a = int(k * k * 150.f * skyK);
        if (a <= 0) continue;
        uint32_t* row = px + size_t(y) * size_t(W);
        const uint32_t hz = rgb(255, 120, 158);
        for (int x = 0; x < W; ++x) row[x] = mix(row[x], hz, a);
    }
}

// the track's lights (F-Zero's): pods along both rails, rushing past
void pods(Canvas& c, const Cam& cam, float t, float skyK) {
    const float scroll = std::fmod(t * kSpeed, kPod);
    for (int side = -1; side <= 1; side += 2)
        for (int k = 60; k >= 2; --k) {
            const float z = float(k) * kPod - scroll;
            float sx, sy;
            if (!cam.P(float(side) * (kRoad + 8.f), 1.5f, z, sx, sy)) continue;
            const float r = 3.4f * kF / z;
            if (r < 0.3f || sy > 490.f) continue;
            const float fade = (1.f - smooth(700.f, 3400.f, z)) * skyK;
            const float pulse = 0.8f + 0.2f * std::sin(t * 9.f + float(k));
            glow(c, sx, sy, r * 4.f, 0.75f, C3{40, 255, 150}, 0.55f * fade * pulse);
            c.fillCircle(sx, sy, r * 0.9f, rgb(110, 255, 190), int(200.f * fade));
            c.fillCircle(sx, sy - r * 0.12f, r * 0.5f, rgb(230, 255, 240), int(240.f * fade));
        }
}

// ------------------------------------------------------------------ the planets rushing past
struct Fly {
    int kind;
    float x, y, R, t0;
};
// 0 a chrome sphere mirroring the sunset and the grid, 1 a wireframe globe, 2 a banded giant, 3 a pink moon, 4 an ocean world
// with lit cities, 5 a teal giant with rings - one every 6 s, side to side
const Fly kFlies[] = {{0, 330.f, 150.f, 78.f, 0.f},  {1, -360.f, 196.f, 110.f, 6.f}, {2, 390.f, 236.f, 150.f, 12.f},
                      {3, -300.f, 118.f, 60.f, 18.f}, {4, 345.f, 120.f, 96.f, 24.f},  {5, -410.f, 250.f, 135.f, 30.f}};
constexpr float kFlyFar = 4300.f, kFlyNear = 150.f, kFlyDur = 7.4f;

void flyer(Canvas& c, const Cam& cam, const Fly& f, float z, float t) {
    float sx, sy;
    if (!cam.P(f.x, f.y, z, sx, sy)) return;
    const float r = f.R * kF / z;
    const float ringK = f.kind == 5 ? 2.15f : 1.f;
    const float fade = 1.f - smooth(3300.f, kFlyFar, z), haze = smooth(900.f, 4000.f, z) * 0.65f;
    if (fade <= 0.f) return;
    uint32_t* px = c.pixels();
    const int W = c.pw(), Hp = c.ph();
    const float cx = c.fX(sx), cy = c.fY(sy), Rp = c.fx(r);
    if (Rp < 0.6f) return;
    const int x0 = std::max(0, int(cx - Rp * ringK - 2.f)), x1 = std::min(W, int(cx + Rp * ringK + 3.f));
    const int y0 = std::max(0, int(cy - Rp * (f.kind == 5 ? 1.15f : 1.f) - 2.f)), y1 = std::min(Hp, int(cy + Rp * (f.kind == 5 ? 1.15f : 1.f) + 3.f));
    if (x0 >= x1 || y0 >= y1) return;
    const float spin = t * 0.25f + float(f.kind) * 1.7f;
    const float cs = std::cos(spin), sn = std::sin(spin);
    const float side = f.x > 0.f ? -1.f : 1.f;  // the lit edge faces the track (and the setting planet ahead)
    const float aaK = Rp;
    const C3 hz{150, 44, 124};
    // the teal giant's rings: tilted, flattened
    const float rr = -0.32f * side, rcr = std::cos(rr), rsr = std::sin(rr);
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = px + size_t(y) * size_t(W);
        const float ny = (float(y) + 0.5f - cy) / Rp;
        for (int x = x0; x < x1; ++x) {
            const float nx = (float(x) + 0.5f - cx) / Rp;
            const float d2 = nx * nx + ny * ny;
            float ringA = 0.f;
            bool ringFront = false;
            C3 ringC{0, 0, 0};
            if (f.kind == 5) {
                const float u = nx * rcr + ny * rsr, v = -nx * rsr + ny * rcr;
                const float q = std::sqrt(u * u + (v / 0.26f) * (v / 0.26f));
                if (q > 1.35f && q < 2.1f) {
                    ringA = (0.45f + 0.35f * std::sin(q * 40.f) * std::sin(q * 40.f)) * smooth(1.35f, 1.42f, q) * (1.f - smooth(2.f, 2.1f, q));
                    if (q > 1.68f && q < 1.74f) ringA *= 0.15f;
                    ringC = lerp(C3{255, 150, 220}, C3{120, 240, 240}, (q - 1.35f) / 0.75f);
                    ringFront = v > 0.f;
                }
            }
            if (d2 >= 1.f && ringA <= 0.f) continue;
            C3 o = unpack(row[x]);
            if (ringA > 0.f && !ringFront) o = lerp(o, lerp(ringC, hz, haze), ringA * fade);
            if (d2 < 1.f) {
                const float nz = std::sqrt(1.f - d2);
                // texture coordinates on the turning sphere
                const float tx = nx * cs + nz * sn, tz = -nx * sn + nz * cs;
                C3 al{0, 0, 0};
                float emit = 0.f, alpha = 1.f;
                C3 em{0, 0, 0};
                switch (f.kind) {
                    case 0: {  // chrome: mirrors the sky above and the grid below
                        const float rx = 2.f * nz * nx, ry = -2.f * nz * ny, rz = 2.f * nz * nz - 1.f;  // reflection of the view ray
                        if (ry > 0.f) {
                            al = skyAt(ry * 520.f);
                            if (ry < 0.05f) al = lerp(C3{255, 236, 200}, al, ry / 0.05f);
                        } else {
                            const float gu = rx / (-ry + 0.02f), gv = rz / (-ry + 0.02f) + t * 3.f;
                            const float lu = std::fabs(fracf(gu * 2.f) - 0.5f), lv = std::fabs(fracf(gv * 2.f) - 0.5f);
                            const float line = std::max(smooth(0.42f, 0.5f, lu), smooth(0.42f, 0.5f, lv)) * clamp01(-ry * 3.f);
                            al = lerp(C3{30, 8, 50}, C3{255, 80, 220}, line);
                        }
                        const float spec = clamp01((nx * 0.35f - ny * 0.5f + nz * 0.8f - 0.9f) * 9.f);
                        al = lerp(al, C3{255, 255, 255}, spec);
                        break;
                    }
                    case 1: {  // a wireframe globe: meridians and parallels, the far side seen through it
                        const float lat = ny, lonF = fastAtan2(tx, tz), lonB = fastAtan2(-nx * cs - nz * sn, nx * sn - nz * cs);
                        const float w = 1.6f / aaK;  // a line's width (in sphere units)
                        auto lines = [&](float lon, float zz) {
                            const float pl = std::fabs(fracf(lat * 6.f + 0.5f) - 0.5f) / 6.f;
                            const float ml = std::fabs(fracf(lon / (kPi / 9.f) + 0.5f) - 0.5f) * (kPi / 9.f) * std::max(0.05f, zz);
                            return clamp01(1.f - pl / w) + clamp01(1.f - ml / w);
                        };
                        const float fl = clamp01(lines(lonF, nz)), bl = clamp01(lines(lonB, nz)) * 0.35f;
                        al = C3{8, 16, 40};
                        alpha = 0.55f;
                        em = C3{90, 240, 255};
                        emit = std::max(fl, bl);
                        break;
                    }
                    case 2: {  // a banded giant: orange, cream, magenta, violet
                        static const C3 bc[] = {{255, 140, 64}, {255, 214, 168}, {226, 56, 140}, {120, 40, 150}, {255, 120, 90}};
                        static const float bat[] = {0.f, 0.25f, 0.5f, 0.75f, 1.f};
                        const float b = 0.5f + 0.5f * std::sin(ny * 13.f + 0.9f * std::sin(tx * 4.f + ny * 3.f) + 0.3f * std::sin(tz * 7.f));
                        al = ramp(bc, bat, 5, b);
                        break;
                    }
                    case 3: {  // a pink moon, cratered
                        al = C3{232, 150, 196};
                        static const float cr[6][4] = {{0.3f, 0.2f, 0.93f, 0.22f}, {-0.5f, -0.3f, 0.81f, 0.16f}, {0.1f, -0.6f, 0.79f, 0.12f},
                                                       {-0.2f, 0.55f, 0.81f, 0.18f}, {0.7f, -0.1f, 0.7f, 0.14f},  {-0.8f, 0.3f, 0.52f, 0.2f}};
                        for (const auto& k : cr) {
                            const float ddx = tx - k[0], ddy = ny - k[1], ddz = tz - k[2];
                            const float dd = std::sqrt(ddx * ddx + ddy * ddy + ddz * ddz) / k[3];
                            if (dd < 1.f) al = lerp(al, C3{170, 90, 150}, 0.6f * (1.f - dd * dd));
                            else if (dd < 1.18f) al = lerp(al, C3{255, 210, 236}, 0.5f * (1.f - (dd - 1.f) / 0.18f));
                        }
                        break;
                    }
                    case 4: {  // an ocean world: dark seas, teal land, cities lit in a grid, cloud streaks
                        const float land = std::sin(tx * 5.f + 1.f) * std::sin(ny * 4.f + tz * 3.f) + 0.4f * std::sin(tz * 9.f + tx * 2.f);
                        al = land > 0.25f ? C3{30, 120, 120} : C3{16, 44, 104};
                        if (land > 0.25f) {
                            const float gu = std::fabs(fracf(tx * 22.f) - 0.5f), gv = std::fabs(fracf(ny * 22.f) - 0.5f);
                            if (gu < 0.12f || gv < 0.12f) emit = 0.85f, em = C3{120, 255, 240};
                        }
                        const float cl = std::sin(ny * 22.f + std::sin(tx * 6.f) * 2.f);
                        if (cl > 0.75f) al = lerp(al, C3{236, 230, 255}, (cl - 0.75f) * 3.f), emit *= 0.3f;
                        break;
                    }
                    default: {  // a teal giant
                        const float b = 0.5f + 0.5f * std::sin(ny * 16.f + 0.6f * std::sin(tx * 5.f));
                        al = lerp(C3{30, 110, 140}, C3{110, 230, 220}, b);
                        break;
                    }
                }
                // light: cool from above, warm from the grid below, the setting planet's light on the edge facing the track
                const float up = clamp01(-ny * 0.8f + 0.25f), down = clamp01(ny * 0.9f);
                const float rim = clamp01((nx * side * 0.9f + (1.f - nz) * 0.6f - 0.45f) * 2.2f);
                C3 lit{al.r * (0.34f + 0.32f * up) + al.r * down * 0.25f + 255.f * rim * 0.55f, al.g * (0.34f + 0.3f * up) + 60.f * down * 0.25f + 150.f * rim * 0.55f,
                       al.b * (0.38f + 0.4f * up) + al.b * down * 0.25f + 130.f * rim * 0.55f};
                if (f.kind == 0) lit = lerp(al, C3{255, 170, 160}, rim * 0.4f);  // chrome is its own light
                if (emit > 0.f) lit = lerp(lit, em, emit);
                lit = lerp(lit, hz, haze);
                const float aa = clamp01((1.f - std::sqrt(d2)) * aaK) * alpha * fade;
                o = lerp(o, lit, aa);
            }
            if (ringA > 0.f && ringFront) o = lerp(o, lerp(ringC, hz, haze), ringA * fade);
            row[x] = col3(o.r, o.g, o.b);
        }
    }
}

// ------------------------------------------------------------------ the racers
// Blocks: a rear rectangle (at z0, nearest us) and a front one (z1); the ship flies along +z. Drawn in the order given (hull, keel,
// wings, the engine section, the bridge): the camera is always behind and above.
struct Blk {
    float z0, z1, x0, y0, w0, h0, x1, y1, w1, h1;
    int mat;  // 0 hull, 1 the engine section, 2 the bridge
};
// (the TI4 pieces seen from above: the dreadnought a long arrowhead, a wide stern with swept wing plates and four engines in a row;
// the cruiser slim, its stern flared, two engines side by side)
const Blk kDread[] = {{20, 140, 0, 0, 30, 12, 0, -1, 3, 3, 0},       // the hull, to the prow
                      {2, 56, -30, -3, 18, 4, -21, -2, 4, 2, 0},     // the wing plates, swept forward
                      {2, 56, 30, -3, 18, 4, 21, -2, 4, 2, 0},
                      {0, 34, 0, -1, 44, 11, 0, -1, 40, 10, 1},      // the engine deck
                      {8, 72, 0, 9, 18, 8, 0, 6, 6, 3, 2},           // the superstructure
                      {14, 34, 0, 16, 10, 6, 0, 15, 8, 4, 2}};       // the bridge
const Blk kCruiser[] = {{18, 112, 0, 0, 16, 8, 0, -0.5f, 2.5f, 2.5f, 0},  // the hull
                        {0, 36, -17, 0, 12, 2.5f, -10, 0, 3, 1.5f, 0},    // the flared fins
                        {0, 36, 17, 0, 12, 2.5f, 10, 0, 3, 1.5f, 0},
                        {0, 26, 0, 0, 24, 9, 0, 0, 18, 8, 1},             // the stern block
                        {6, 58, 0, 7, 6, 6, 0, 4, 2, 2, 2}};              // the spine
struct Nozzle {
    float x, y, z, r;
};
const Nozzle kDreadN[] = {{-15.f, -1.f, 0, 4.1f}, {-5.f, -1.f, 0, 4.4f}, {5.f, -1.f, 0, 4.4f}, {15.f, -1.f, 0, 4.1f}};
const Nozzle kCruiserN[] = {{-5.6f, 0, 0, 3.7f}, {5.6f, 0, 0, 3.7f}};

struct Ship {
    float x, y, z, roll, flare;
    const Blk* blk;
    int nb;
    const Nozzle* nz;
    int nn;
    C3 hull, engine;
    float len, wid;
    bool dread;
};

void toWorld(const Ship& s, float lx, float ly, float lz, float& wx, float& wy, float& wz) {
    const float c = std::cos(s.roll), sn = std::sin(s.roll);
    wx = s.x + lx * c - ly * sn;
    wy = s.y + lx * sn + ly * c;
    wz = s.z + lz;
}

void shadow(Canvas& c, const Cam& cam, const Ship& s, float skyK) {
    const float hw = s.wid * 0.5f;
    const float pts[5][2] = {{-hw, 0}, {hw, 0}, {hw * 0.55f, s.len * 0.35f}, {0, s.len}, {-hw * 0.55f, s.len * 0.35f}};
    for (int pass = 0; pass < 3; ++pass) {  // soft-edged: three sizes
        float xs[5], ys[5];
        const float grow = 1.f + 0.14f * float(2 - pass);
        bool ok = true;
        for (int i = 0; i < 5; ++i) ok = ok && cam.P(s.x + pts[i][0] * grow, 0.f, s.z + pts[i][1] * (0.96f + 0.04f * grow) - 3.f * float(2 - pass), xs[i], ys[i]);
        if (ok) c.fillPolygon(xs, ys, 5, rgb(4, 0, 12), int((pass == 2 ? 70.f : 34.f) * skyK));
    }
    // the engines' light on the grid
    for (int i = 0; i < s.nn; ++i) {
        const Nozzle& n = s.nz[i];
        float sx, sy;
        if (!cam.P(s.x + n.x, 0.f, s.z - 14.f, sx, sy)) continue;
        const float rad = (n.r * 2.6f + 5.f) * (1.f + s.flare * 0.4f) * kF / (s.z - 14.f);
        glow(c, sx, sy, rad, 0.42f, s.engine, 0.22f * skyK);
    }
}

void ship(Canvas& c, const Cam& cam, const Ship& s, float t, float skyK) {
    const C3 sun{255, 150, 124}, skyL{130, 96, 230}, grid{255, 40, 200};
    float lsx = 0.f, lsy = 0.2f, lsz = 1.f;
    {
        const float n = std::sqrt(lsx * lsx + lsy * lsy + lsz * lsz);
        lsx /= n, lsy /= n, lsz /= n;
    }
    for (int b = 0; b < s.nb; ++b) {
        const Blk& k = s.blk[b];
        float V[8][3];
        const float loc[8][3] = {{k.x0 - k.w0 / 2, k.y0 - k.h0 / 2, k.z0}, {k.x0 + k.w0 / 2, k.y0 - k.h0 / 2, k.z0}, {k.x0 + k.w0 / 2, k.y0 + k.h0 / 2, k.z0},
                                 {k.x0 - k.w0 / 2, k.y0 + k.h0 / 2, k.z0}, {k.x1 - k.w1 / 2, k.y1 - k.h1 / 2, k.z1}, {k.x1 + k.w1 / 2, k.y1 - k.h1 / 2, k.z1},
                                 {k.x1 + k.w1 / 2, k.y1 + k.h1 / 2, k.z1}, {k.x1 - k.w1 / 2, k.y1 + k.h1 / 2, k.z1}};
        float cxm = 0.f, cym = 0.f, czm = 0.f;
        for (int i = 0; i < 8; ++i) {
            toWorld(s, loc[i][0], loc[i][1], loc[i][2], V[i][0], V[i][1], V[i][2]);
            cxm += V[i][0] / 8.f, cym += V[i][1] / 8.f, czm += V[i][2] / 8.f;
        }
        static const int F[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {3, 2, 6, 7}, {0, 1, 5, 4}, {0, 3, 7, 4}, {1, 2, 6, 5}};
        for (int f = 0; f < 6; ++f) {
            const float* a = V[F[f][0]];
            const float* bb = V[F[f][1]];
            const float* cc = V[F[f][2]];
            const float* d = V[F[f][3]];
            const float ux = cc[0] - a[0], uy = cc[1] - a[1], uz = cc[2] - a[2], vx = d[0] - bb[0], vy = d[1] - bb[1], vz = d[2] - bb[2];
            float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nzv = ux * vy - uy * vx;
            const float fx = (a[0] + bb[0] + cc[0] + d[0]) / 4.f, fy = (a[1] + bb[1] + cc[1] + d[1]) / 4.f, fz = (a[2] + bb[2] + cc[2] + d[2]) / 4.f;
            if (nx * (fx - cxm) + ny * (fy - cym) + nzv * (fz - czm) < 0.f) nx = -nx, ny = -ny, nzv = -nzv;
            const float nl = std::sqrt(nx * nx + ny * ny + nzv * nzv);
            if (nl < 1e-5f) continue;
            nx /= nl, ny /= nl, nzv /= nl;
            if (nx * (0.f - fx) + ny * (kHc - fy) + nzv * (0.f - fz) <= 0.f) continue;  // facing away from the camera
            float xs[4], ys[4];
            bool ok = true;
            for (int i = 0; i < 4; ++i) ok = ok && cam.P(V[F[f][i]][0], V[F[f][i]][1], V[F[f][i]][2], xs[i], ys[i]);
            if (!ok) continue;
            const C3 base = k.mat == 1 ? C3{s.hull.r * 0.7f, s.hull.g * 0.68f, s.hull.b * 0.76f} : k.mat == 2 ? C3{s.hull.r * 1.12f, s.hull.g * 1.1f, s.hull.b * 1.08f} : s.hull;
            // the sunset ahead lights what faces forward and the flanks turned to it (a rim); the sky the tops; the grid the undersides
            const float ls = std::max(0.f, nx * lsx + ny * lsy + nzv * lsz);
            const float rim = std::max(0.f, nzv + 0.3f) * (1.f - std::fabs(ny)) * 0.9f;
            const float up = std::max(0.f, ny), dn = std::max(0.f, -ny), back = std::max(0.f, -nzv);
            C3 col{base.r * (0.2f + 0.55f * up + 0.16f * back) + sun.r * (ls * 0.75f + rim * 0.55f) + grid.r * dn * 0.3f + skyL.r * up * 0.22f,
                   base.g * (0.2f + 0.55f * up + 0.16f * back) + sun.g * (ls * 0.75f + rim * 0.55f) + grid.g * dn * 0.3f + skyL.g * up * 0.22f,
                   base.b * (0.2f + 0.55f * up + 0.16f * back) + sun.b * (ls * 0.75f + rim * 0.55f) + grid.b * dn * 0.3f + skyL.b * up * 0.22f};
            col = C3{col.r * skyK, col.g * skyK, col.b * skyK};
            c.fillPolygon(xs, ys, 4, col3(col.r, col.g, col.b) & 0xFFFFFFu);
            // the edges: neon-thin, brightest where the sunset catches them
            const uint32_t edge = col3(col.r * 1.4f + 30.f, col.g * 1.3f + 18.f, col.b * 1.35f + 40.f) & 0xFFFFFFu;
            for (int e = 0; e < 4; ++e) c.line(xs[e], ys[e], xs[(e + 1) % 4], ys[(e + 1) % 4], edge, 0.9f, rim > 0.3f || ls > 0.25f ? 210 : 110);
            // the bridge's stern: a row of lit windows; the engine deck's: a lit stripe
            if (nzv < -0.8f && k.mat == 2 && k.y0 > (s.dread ? 12.f : 5.f)) {
                const int nw = s.dread ? 3 : 1;
                for (int w = -nw; w <= nw; ++w) {
                    float wx, wy, wz, sx, sy;
                    toWorld(s, float(w) * k.w0 / float(2 * nw + 2), k.y0 + k.h0 * 0.1f, k.z0 - 0.2f, wx, wy, wz);
                    if (cam.P(wx, wy, wz, sx, sy)) c.fillCircle(sx, sy, std::max(0.45f, 0.55f * kF / wz), rgb(150, 245, 255), int(230.f * skyK));
                }
            }
            if (nzv < -0.8f && k.mat == 1) {
                float ax, ay, az, bx, by, bz, sa, ta, sb, tb;
                toWorld(s, -k.w0 * 0.42f, k.y0 + k.h0 * 0.36f, k.z0 - 0.2f, ax, ay, az);
                toWorld(s, k.w0 * 0.42f, k.y0 + k.h0 * 0.36f, k.z0 - 0.2f, bx, by, bz);
                if (cam.P(ax, ay, az, sa, ta) && cam.P(bx, by, bz, sb, tb)) c.line(sa, ta, sb, tb, col3(s.engine.r, s.engine.g, s.engine.b) & 0xFFFFFFu, 1.f, int(170.f * skyK));
            }
        }
    }
    // running lights on the wingtips / fins: red to port, green to starboard, blinking
    {
        const float tip = s.dread ? 38.f : 22.f, ty = s.dread ? -3.f : 0.f;
        const bool on = std::fmod(t + (s.dread ? 0.f : 0.4f), 1.2f) < 0.18f;
        for (int sd = -1; sd <= 1; sd += 2) {
            float wx, wy, wz, sx, sy;
            toWorld(s, float(sd) * tip, ty, 3.f, wx, wy, wz);
            if (!cam.P(wx, wy, wz, sx, sy)) continue;
            const C3 lc = sd < 0 ? C3{255, 50, 50} : C3{70, 255, 110};
            const float rr = 0.8f * kF / wz;
            c.fillCircle(sx, sy, rr, col3(lc.r, lc.g, lc.b) & 0xFFFFFFu, int(220.f * skyK));
            if (on) glow(c, sx, sy, rr * 6.f, 1.f, lc, 0.7f * skyK);
        }
    }
    // the engines: nozzles, their glow, and the plumes streaming back towards us (longer when boosting)
    for (int i = 0; i < s.nn; ++i) {
        const Nozzle& n = s.nz[i];
        float wx, wy, wz, sx, sy;
        toWorld(s, n.x, n.y, n.z - 0.3f, wx, wy, wz);
        if (!cam.P(wx, wy, wz, sx, sy)) continue;
        const float r = n.r * kF / wz;
        const float flick = 0.86f + 0.14f * std::sin(t * 37.f + float(i) * 2.1f) * std::sin(t * 23.f + float(i));
        const C3 e{s.engine.r * skyK, s.engine.g * skyK, s.engine.b * skyK};
        c.fillCircle(sx, sy, r * 1.12f, col3(26 * skyK, 24 * skyK, 36 * skyK) & 0xFFFFFFu);  // the nozzle's rim
        c.fillCircle(sx, sy, r * 0.9f, col3(e.r * 0.8f, e.g * 0.8f, e.b * 0.8f) & 0xFFFFFFu);
        // the plume: a string of glows from the nozzle back towards the camera, shrinking
        const float L = (18.f + 30.f * s.flare) * flick * (n.r / 4.f);
        for (int k = 6; k >= 1; --k) {
            const float u = float(k) / 6.f;
            float pwx, pwy, pwz, px2, py2;
            toWorld(s, n.x, n.y - 0.8f * u, n.z - L * u, pwx, pwy, pwz);
            if (!cam.P(pwx, pwy, pwz, px2, py2)) continue;
            const float pr = n.r * (1.f - 0.6f * u) * kF / pwz;
            glow(c, px2, py2, pr * 1.9f, 1.f, e, (1.f - u) * 0.6f + 0.16f);
        }
        glow(c, sx, sy, r * (3.f + 1.2f * s.flare), 1.f, e, 0.75f * flick);
        c.fillCircle(sx, sy, r * 0.55f * flick, rgb(255, 255, 255), int(240.f * skyK));
    }
}

// ------------------------------------------------------------------ the race
// the cruiser's place against the dreadnought over the loop: (s, how far ahead, across) - Catmull-Rom through the keys
struct Key {
    float t, dz, x;
};
const Key kRace[] = {{0, -34, 50},  {5, -28, 52}, {9, 20, 50},  {12, 76, 36}, {16, 92, 10},
                     {20, 88, 14}, {23, 52, 38}, {27, -10, 54}, {31, -52, 50}};
constexpr int kKeys = int(sizeof(kRace) / sizeof(kRace[0]));
void race(float t, float& dz, float& x, float& ddz, float& dx) {
    const float L = float(kCycle) / 1000.f;
    t = std::fmod(t, L);
    int i = kKeys - 1;
    for (int k = 0; k < kKeys; ++k)
        if (kRace[k].t <= t) i = k;
    auto at = [&](int k) {
        const int n = ((k % kKeys) + kKeys) % kKeys;
        Key r = kRace[n];
        r.t += float((k - n) / kKeys) * L;
        if (k < 0) r.t -= L;
        return r;
    };
    const Key p0 = at(i - 1), p1 = at(i), p2 = at(i + 1), p3 = at(i + 2);
    const float seg = p2.t - p1.t, u = (t - p1.t) / seg;
    auto cr = [&](float a, float b, float c, float d, float& val, float& der) {
        const float m1 = (c - a) / (p2.t - p0.t) * seg, m2 = (d - b) / (p3.t - p1.t) * seg;
        const float u2 = u * u, u3 = u2 * u;
        val = (2 * u3 - 3 * u2 + 1) * b + (u3 - 2 * u2 + u) * m1 + (-2 * u3 + 3 * u2) * c + (u3 - u2) * m2;
        der = ((6 * u2 - 6 * u) * b + (3 * u2 - 4 * u + 1) * m1 + (-6 * u2 + 6 * u) * c + (3 * u2 - 2 * u) * m2) / seg;
    };
    cr(p0.dz, p1.dz, p2.dz, p3.dz, dz, ddz);
    cr(p0.x, p1.x, p2.x, p3.x, x, dx);
}

// (as the Cosmic Hatred title, the Retrowave title's grain) chunky pixels - 2 real pixels a side on a big screen - and fewer colours,
// ordered-dithered
void pixelate(Canvas& c) {
    static const int kB[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const int f = c.scale() >= 1.75f ? 2 : 1;
    const int W = c.pw(), H = c.ph();
    uint32_t* px = c.pixels();
    constexpr int kLevels = 14;
    int lut[16][256];
    for (int d = 0; d < 16; ++d)
        for (int v = 0; v < 256; ++v) {
            const float sv = std::sqrt(float(v) / 255.f) * float(kLevels - 1) + (float(d) + 0.5f) / 16.f - 0.5f;
            const int lv = std::max(0, std::min(kLevels - 1, int(std::floor(sv + 0.5f))));
            const float o = float(lv) / float(kLevels - 1);
            lut[d][v] = int(o * o * 255.f + 0.5f);
        }
    for (int by = 0; by < H; by += f) {
        const int yh = std::min(f, H - by);
        for (int bx = 0; bx < W; bx += f) {
            const int xw = std::min(f, W - bx);
            int r = 0, g = 0, b = 0;
            for (int y = 0; y < yh; ++y) {
                const uint32_t* row = px + size_t(by + y) * size_t(W) + size_t(bx);
                for (int x = 0; x < xw; ++x) r += int((row[x] >> 16) & 255), g += int((row[x] >> 8) & 255), b += int(row[x] & 255);
            }
            const int n = xw * yh;
            const int* q = lut[kB[(by / f) & 3][(bx / f) & 3]];
            const uint32_t col = 0xFF000000u | uint32_t(q[r / n]) << 16 | uint32_t(q[g / n]) << 8 | uint32_t(q[b / n]);
            for (int y = 0; y < yh; ++y) {
                uint32_t* row = px + size_t(by + y) * size_t(W) + size_t(bx);
                for (int x = 0; x < xw; ++x) row[x] = col;
            }
        }
    }
}

void scene(Canvas& c, uint32_t cyc, float pan, float skyK, bool calm = false) {
    static const bool prof = std::getenv("TI4_SYNTH_PROF") != nullptr;
    uint32_t tp = prof ? monotonicMs() : 0u;
    auto lap = [&](const char* what) {
        if (!prof) return;
        const uint32_t n = monotonicMs();
        std::printf("  %-10s %3u ms\n", what, unsigned(n - tp));
        tp = n;
    };
    const Rect old = c.clip();
    c.setClip(Rect{-c.viewX(), 0, c.fullWidth(), c.height()});
    const float xl = float(-c.viewX()), xr = float(c.fullWidth() - c.viewX());
    const float t = float(cyc) / 1000.f;
    Cam cam;
    cam.H = 262.f + (1.f - pan) * 560.f;
    skyK = clamp01(skyK);
    // above the horizon - the sky, the setting planet, the mountains, the haze - drawn once and kept (again while the view pans down)
    {
        static std::vector<uint32_t> keep;
        static float kS = -1.f, kH = -1e9f, kSky = -1.f;
        static int kW = -1, kPh = -1, kOx = -99999;
        const int rows = std::min(c.ph(), int(std::ceil(c.fY(cam.H))) + 1);
        if (rows > 0) {
            if (kS != c.scale() || kW != c.pw() || kPh != c.ph() || kOx != c.viewX() || std::fabs(kH - cam.H) > 0.01f || std::fabs(kSky - skyK) > 0.004f) {
                kS = c.scale(), kW = c.pw(), kPh = c.ph(), kOx = c.viewX(), kH = cam.H, kSky = skyK;
                skyFill(c, cam, skyK);
                ringedSun(c, cam, kCx, cam.H - 64.f, 96.f, 0.f, skyK);
                const Image& m = mountains(c);
                c.pxBlit(m, 0, int(c.fY(cam.H - float(kBase))), int(255.f * skyK));
                hazeAbove(c, cam, skyK);
                keep.assign(c.pixels(), c.pixels() + size_t(rows) * size_t(c.pw()));
            } else {
                std::memcpy(c.pixels(), keep.data(), std::min(keep.size(), size_t(rows) * size_t(c.pw())) * 4);
            }
        }
        lap("upper");
        stars(c, cam, skyK, t, xl, xr, Rect{int(kCx - 96.f * 2.6f), int(cam.H - 64.f - 96.f * 1.6f), int(96.f * 5.2f), int(96.f * 3.2f)});
        lap("stars");
    }

    ground(c, cam, t, skyK);
    lap("ground");
    // the planets rushing past (each pass also seen as it ends at the start of the next loop)
    const float L = float(kCycle) / 1000.f;
    struct Draw {
        const Fly* f;
        float z;
    };
    Draw ds[12];
    int nd = 0;
    for (const Fly& f : kFlies)
        for (float off : {0.f, -L}) {
            const float u = (t - f.t0 - off) / kFlyDur;
            if (u < 0.f || u > 1.f) continue;
            ds[nd++] = {&f, kFlyFar + (kFlyNear - kFlyFar) * u};
        }
    for (int i = 1; i < nd; ++i)  // the farthest first
        for (int j = i; j > 0 && ds[j].z > ds[j - 1].z; --j) std::swap(ds[j], ds[j - 1]);
    for (int i = 0; i < nd; ++i) flyer(c, cam, *ds[i].f, ds[i].z, t);
    lap("planets");
    pods(c, cam, t, skyK);
    lap("pods");
    // the racers: the dreadnought holds its place (the grid moves); the cruiser races it
    float dz, cxr, ddz, dxr;
    race(t, dz, cxr, ddz, dxr);
    const float dLag = clamp01(-ddz / 26.f);  // the dreadnought gaining = boosting
    Ship d{-24.f + 4.f * std::sin(t * 2.f * kPi / 12.f), 30.f + 1.4f * std::sin(t * 1.3f), 232.f + 5.f * dLag,
           -0.06f * std::cos(t * 2.f * kPi / 12.f) + 0.012f * std::sin(t * 2.3f), dLag,
           kDread, int(sizeof(kDread) / sizeof(kDread[0])), kDreadN, int(sizeof(kDreadN) / sizeof(kDreadN[0])), C3{104, 100, 136}, C3{70, 220, 255}, 140.f, 60.f, true};
    Ship cr{cxr, 27.f + 1.1f * std::sin(t * 1.9f + 1.f), 232.f + dz, -dxr * 0.014f + 0.03f * std::sin(t * 1.7f), clamp01(ddz / 26.f),
            kCruiser, int(sizeof(kCruiser) / sizeof(kCruiser[0])), kCruiserN, int(sizeof(kCruiserN) / sizeof(kCruiserN[0])), C3{118, 112, 150}, C3{255, 80, 196}, 112.f, 36.f,
            false};
    if (calm) {  // (New Game) after the race: the two far ahead, cruising side by side into the sunset
        d.z += 420.f, cr.z = d.z + 30.f + 20.f * std::sin(t * 0.7f), cr.x = 40.f, d.x = -30.f, d.flare = cr.flare = 0.f, d.roll = cr.roll = 0.f;
    }
    shadow(c, cam, d, skyK);
    shadow(c, cam, cr, skyK);
    if (cr.z > d.z) {
        ship(c, cam, cr, t, skyK);
        ship(c, cam, d, t, skyK);
    } else {
        ship(c, cam, d, t, skyK);
        ship(c, cam, cr, t, skyK);
    }
    lap("ships");
    c.setClip(old);
    if (!calm) pixelate(c);
    lap("pixelate");
}

uint32_t g_t0 = 0;
bool g_started = false;

}  // namespace

void draw(Canvas& c, uint32_t now, float pan, float sky) {
    if (!g_started) {
        g_started = true;
        g_t0 = now;
    }
    scene(c, (now - g_t0) % kCycle, pan, sky);
}

void drawAt(Canvas& c, uint32_t cycleMs, float pan, float sky) { scene(c, cycleMs % kCycle, pan, sky); }

void drawCalm(Canvas& c, uint32_t now) { scene(c, uint32_t((uint64_t(now) / 4u) % kCycle), 1.f, 1.f, true); }

}  // namespace titlesynth
