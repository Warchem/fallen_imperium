#include "ui/title_hatred.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "gfx/canvas.h"
#include "gfx/image.h"

namespace titlehate {
namespace {

constexpr float kPi = 3.14159265358979f;
constexpr uint32_t kCycle = 48000u;  // two turns of the station
constexpr uint32_t kTurn = 24000u;
// the second turn: the breach faces us at kPeak; the horrors come from kComeAt; reality stutters back at kFlickAt
constexpr uint32_t kPeak = 36000u, kComeAt = 34000u, kFlickAt = 41600u, kFlickLen = 850u;

uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
float h01(uint32_t s) { return float(hash32(s) & 0xFFFFFFu) / 16777216.f; }
float smooth(float a, float b, float x) {
    float t = std::max(0.f, std::min(1.f, (x - a) / (b - a)));
    return t * t * (3.f - 2.f * t);
}

// ------------------------------------------------------------------ the view of the station
// (owner 14:15: "offset the axis to about 50 degrees to the right") the station's axis leans right: the picture of it is
// turned clockwise round its middle (the light stays where it is)
constexpr float kRoll = 50.f * 3.14159265358979f / 180.f;
struct View {
    float cx = 320.f, cy = 250.f, th = 0.f;  // centre, turn
    float cphi = std::cos(0.42f), sphi = std::sin(0.42f);
    float cr = std::cos(kRoll), sr = std::sin(kRoll);
    // world (x right, y up, z towards us before the turn) -> screen; depth > 0 nearer
    void P(float x, float y, float z, float& sx, float& sy, float& depth) const {
        const float c = std::cos(th), s = std::sin(th);
        const float xr = x * c + z * s, zr = -x * s + z * c;
        const float u = xr, w = -y * cphi + zr * sphi;  // right / down before the lean
        sx = cx + u * cr - w * sr;
        sy = cy + u * sr + w * cr;
        depth = zr * cphi + y * sphi;
    }
    float facing(float nx, float ny, float nz) const {  // how much a world normal points at us (-1..1)
        const float c = std::cos(th), s = std::sin(th);
        const float zr = -nx * s + nz * c;
        return zr * cphi + ny * sphi;
    }
    float lit(float nx, float ny, float nz) const {  // a world normal's light (key light upper left, in front)
        const float c = std::cos(th), s = std::sin(th);
        const float xr = nx * c + nz * s, zr = -nx * s + nz * c;
        const float u = xr, w = -ny * cphi + zr * sphi, vz = zr * cphi + ny * sphi;
        const float su = u * cr - w * sr, sw = u * sr + w * cr;  // on the screen (sw down)
        const float l = -0.5f * su - 0.55f * sw + 0.67f * vz;
        return std::max(0.f, l);
    }
};

// (owner 14:24: "redesign the space station to give it a more grim realistic yet futuristic appearance") gunmetal gone dull with
// use - grey with a little brown in the shadows; tone shifts plate to plate
uint32_t steel(float l, float black, float tone = 0.f) {  // lit 0..1; black 0..1 = how far into the other reality
    l = std::max(0.f, std::min(1.f, l));
    uint32_t c = l < 0.5f ? mix(rgb(16, 15, 16), rgb(70, 66, 62), int(l * 2.f * 255.f)) : mix(rgb(70, 66, 62), rgb(168, 164, 154), int((l - 0.5f) * 2.f * 255.f));
    if (tone != 0.f) c = shade(c, 1.f + tone);
    return mix(rgb(0, 0, 0), c, int((1.f - black) * 255.f));
}

void quad(Canvas& c, const float* xs, const float* ys, uint32_t col, int a = 255) { c.fillPolygon(xs, ys, 4, col, a); }

// 3-D value noise (0..1), a few octaves - for the world below
float vnoise(float x, float y, float z) {
    const int xi = int(std::floor(x)), yi = int(std::floor(y)), zi = int(std::floor(z));
    const float fx = x - float(xi), fy = y - float(yi), fz = z - float(zi);
    auto hv = [](int a, int b, int c) { return h01(uint32_t(a) * 73856093u ^ uint32_t(b) * 19349663u ^ uint32_t(c) * 83492791u); };
    auto sm = [](float t) { return t * t * (3.f - 2.f * t); };
    const float u = sm(fx), v = sm(fy), w = sm(fz);
    float r = 0.f;
    for (int k = 0; k < 8; ++k) {
        const int dx = k & 1, dy = (k >> 1) & 1, dz = (k >> 2) & 1;
        r += hv(xi + dx, yi + dy, zi + dz) * (dx ? u : 1.f - u) * (dy ? v : 1.f - v) * (dz ? w : 1.f - w);
    }
    return r;
}
float fbm3(float x, float y, float z, int oct) {
    float s = 0.f, a = 0.5f, n = 0.f;
    for (int o = 0; o < oct; ++o) {
        s += a * vnoise(x, y, z);
        n += a;
        x = x * 2.03f + 11.7f;
        y = y * 2.03f + 3.1f;
        z = z * 2.03f + 7.9f;
        a *= 0.5f;
    }
    return s / n;
}

// (owner 14:24: "add detail to the planet, the atmosphere") the world the station keeps watch over, painted once per screen size:
// seas and continents, mountains, ice at the pole, clouds, the terminator, city lights on the night side, a blue haze of air
// round its edge. Lit from the upper left like the station.
const Image& world(float scale, int R) {
    static Image img;
    static float madeFor = -1.f;
    static int madeR = -1;
    if (madeFor == scale && madeR == R) return img;
    madeFor = scale;
    madeR = R;
    const int halo = R / 14 + 2, D = 2 * (R + halo);
    img.w = img.h = D;
    img.px.assign(size_t(D) * size_t(D), 0);
    float lx = -0.55f, ly = -0.62f, lz = 0.56f;
    const float ln = std::sqrt(lx * lx + ly * ly + lz * lz);
    lx /= ln, ly /= ln, lz /= ln;
    const int oct = R > 400 ? 6 : 5;
    for (int y = 0; y < D; ++y)
        for (int x = 0; x < D; ++x) {
            const float dx = (float(x) + 0.5f - float(D) / 2.f) / float(R), dy = (float(y) + 0.5f - float(D) / 2.f) / float(R);
            const float d2 = dx * dx + dy * dy, d = std::sqrt(d2);
            if (d > 1.f + float(halo) / float(R)) continue;
            uint32_t col = 0;
            int alpha = 0;
            if (d <= 1.f) {
                const float nz = std::sqrt(std::max(0.f, 1.f - d2));
                const float lam = dx * lx + dy * ly + nz * lz;  // -1..1
                const float day = smooth(-0.08f, 0.25f, lam);
                // the surface: the sphere point turned a little, noise for land and sea
                const float sx = dx * 2.1f + 3.f, sy = dy * 2.1f + 5.f, sz = nz * 2.1f + 1.f;
                const float h = fbm3(sx, sy, sz, oct);
                const float lat = std::fabs(dy * 0.9f + dx * 0.25f);
                uint32_t sfc;
                if (h < 0.5f) {  // sea: deeper further from the coast
                    const float k = smooth(0.25f, 0.5f, h);
                    sfc = mix(rgb(8, 22, 54), rgb(26, 74, 116), int(k * 255.f));
                } else {  // land: green lowlands, brown hills, grey peaks
                    const float k = smooth(0.5f, 0.75f, h);
                    sfc = k < 0.4f ? mix(rgb(40, 72, 38), rgb(86, 92, 52), int(k / 0.4f * 255.f)) : mix(rgb(96, 82, 60), rgb(150, 142, 132), int((k - 0.4f) / 0.6f * 255.f));
                }
                if (lat > 0.82f) sfc = mix(sfc, rgb(226, 232, 240), int(smooth(0.82f, 0.9f, lat) * 255.f));  // ice
                // clouds: drifting bands, broken
                const float cl = fbm3(sx * 1.7f + 20.f, sy * 3.2f, sz * 1.7f, oct);
                const float cover = smooth(0.52f, 0.68f, cl);
                const uint32_t lit = mix(shade(sfc, 0.12f), sfc, int(day * 255.f));
                col = mix(lit, mix(rgb(30, 34, 48), rgb(236, 240, 246), int(day * 255.f)), int(cover * 230.f));
                // city lights on the night side, along the coasts and lowlands
                if (h > 0.5f && h < 0.62f && day < 0.6f && cover < 0.5f) {
                    const float town = fbm3(sx * 9.f, sy * 9.f, sz * 9.f, 3);
                    if (town > 0.6f) col = mix(col, rgb(255, 190, 110), int((1.f - day / 0.6f) * smooth(0.6f, 0.72f, town) * 230.f));
                }
                // the air: a blue haze thickening to the edge, a bright line where the sun meets it
                const float edge = 1.f - nz;
                col = mix(col, rgb(90, 150, 230), int(std::min(1.f, edge * edge * 1.6f) * 200.f * std::max(0.15f, day)));
                const float rimLit = float(std::exp(double(-((d - 0.985f) / 0.02f) * ((d - 0.985f) / 0.02f)))) * smooth(-0.2f, 0.4f, lam);
                col = mix(col, rgb(170, 214, 255), int(std::min(1.f, rimLit) * 220.f));
                alpha = int(std::min(1.f, (1.f - d) * float(R) + 0.5f) * 255.f);
            } else {  // the glow of the atmosphere into space, on the lit side
                const float out = (d - 1.f) / (float(halo) / float(R));
                const float lam = (dx * lx + dy * ly) / d;
                const float g = (1.f - out) * (1.f - out) * smooth(-0.3f, 0.6f, lam);
                col = rgb(110, 170, 255);
                alpha = int(g * 150.f);
            }
            if (alpha <= 0) continue;
            const uint32_t a = uint32_t(std::min(255, alpha));
            const uint32_t r = ((col >> 16) & 255) * a / 255, g2 = ((col >> 8) & 255) * a / 255, b = (col & 255) * a / 255;
            img.px[size_t(y) * size_t(D) + size_t(x)] = a << 24 | r << 16 | g2 << 8 | b;
        }
    return img;
}

// ------------------------------------------------------------------ the sky
void background(Canvas& c, float xl, float xr, float red, float sky, float pan, uint32_t now) {
    const int W = int(xr - xl) + 1;
    // ordinary space: deep blue-black, a wash of nebula, stars drifting with the pan
    c.verticalGradient(int(xl), 0, W, 480, mix(rgb(0, 0, 0), rgb(4, 6, 16), int(sky * 255.f)), mix(rgb(0, 0, 0), rgb(10, 16, 36), int(sky * 255.f)));
    const float py = (1.f - pan) * 300.f;  // the sky moves a little while the view comes down
    if (sky > 0.f)
        for (int k = 0; k < 7; ++k) {
            const float x = xl + h01(uint32_t(k) * 31u + 3u) * float(W), y = 60.f + h01(uint32_t(k) * 17u + 9u) * 380.f - py * 0.3f;
            const float r = 80.f + 120.f * h01(uint32_t(k) * 5u + 1u);
            c.fillCircle(x, y, r, k % 2 ? rgb(30, 60, 110) : rgb(60, 40, 110), int(14.f * sky));
        }
    const int nStars = c.unscaled() ? 140 : 260;
    const float t = float(now % 3600000u) / 1000.f;
    for (int i = 0; i < nStars; ++i) {
        const float x = xl + h01(uint32_t(i) * 2654435761u + 7u) * float(W);
        const float y = std::fmod(h01(uint32_t(i) * 40503u + 11u) * 900.f - py * 0.6f + 900.f, 900.f) - 200.f;
        if (y < -4.f || y > 484.f) continue;
        const float tw = 0.6f + 0.4f * std::sin(t * (0.8f + h01(uint32_t(i) + 5u) * 2.f) + float(i));
        const float b = h01(uint32_t(i) * 7u + 13u);
        c.fillCircle(x, y, b > 0.92f ? 1.3f : 0.7f, b > 0.7f ? rgb(255, 236, 214) : rgb(200, 214, 255), int((90.f + 150.f * b) * tw));
    }
    // the world far below (painted once per screen size)
    {
        const float px = xl + float(W) * 0.12f, pyy = 560.f + py * 0.8f, pr = 260.f;
        const int R = int(c.fx(pr) + 0.5f);
        const Image& wimg = world(c.scale(), R);
        c.pxBlit(wimg, int(c.fX(px)) - wimg.w / 2, int(c.fY(pyy)) - wimg.h / 2, int(std::max(0.f, std::min(1.f, sky)) * 255.f));
    }
    if (red <= 0.f) return;
    // the other reality: blood red, darker at the edges, black clouds boiling
    const int a = int(red * 255.f);
    const int bands = 60;
    for (int k = 0; k < bands; ++k) {
        const float f = float(k) / float(bands - 1);
        const float mid = 1.f - std::fabs(f - 0.45f) * 1.6f;
        c.fillRect(int(xl), k * 8, W, 9, mix(rgb(56, 0, 0), rgb(196, 12, 6), int(std::max(0.f, mid) * 255.f)), a);
    }
    for (int k = 0; k < 14; ++k) {  // black clouds boiling: soft, drifting
        const float x = xl + h01(uint32_t(k) * 977u + 5u) * float(W) + std::sin(t * 0.2f + float(k)) * 30.f;
        const float y = h01(uint32_t(k) * 131u + 2u) * 480.f + std::cos(t * 0.17f + float(k)) * 20.f;
        const float r = 50.f + 80.f * h01(uint32_t(k) + 77u);
        for (int j = 0; j < 5; ++j) c.fillCircle(x, y, r * (1.f - 0.17f * float(j)), rgb(24, 0, 0), int(red * 16.f));
    }
    // the world below: a black disc now
    c.fillCircle(xl + float(W) * 0.12f, 560.f + py * 0.8f, 260.f, rgb(0, 0, 0), a);
}

// ------------------------------------------------------------------ tentacles and the horrors (pure black)
void tentacle(Canvas& c, float x, float y, float ang, float len, float w0, float t, float ph, int segs, float writhe = 1.f) {
    float px = x, py = y;
    for (int s = 1; s <= segs; ++s) {
        const float u = float(s) / float(segs);
        const float a = ang + writhe * (0.55f * u * std::sin(t * 1.7f + ph + u * 5.f) + 0.25f * u * u * std::sin(t * 2.9f + ph * 1.7f + u * 9.f));
        const float qx = px + std::cos(a) * len / float(segs), qy = py + std::sin(a) * len / float(segs);
        const float w = std::max(0.8f, w0 * (1.f - 0.92f * u));
        c.line(px, py, qx, qy, rgb(0, 0, 0), w);
        c.fillCircle(qx, qy, w * 0.5f, rgb(0, 0, 0));
        px = qx;
        py = qy;
    }
}

void claw(Canvas& c, float x, float y, float ang, float sc, float t, float ph) {
    // an arm reaching in from (x, y), a hand at its end: palm, five jointed fingers, hooked claws
    const float ca = std::cos(ang), sa = std::sin(ang), px = -sa, py = ca;
    const float L = 150.f * sc, wd = 15.f * sc;
    const float tx = x + ca * L, ty = y + sa * L;
    float ax[4] = {x + px * wd, x - px * wd, tx - px * wd * 0.7f, tx + px * wd * 0.7f}, ay[4] = {y + py * wd, y - py * wd, ty - py * wd * 0.7f, ty + py * wd * 0.7f};
    c.fillPolygon(ax, ay, 4, rgb(0, 0, 0));
    const float hx = tx + ca * wd * 2.f, hy = ty + sa * wd * 2.f, pw = wd * 1.6f;
    float bx[4] = {tx + px * wd * 0.8f, tx - px * wd * 0.8f, hx - px * pw, hx + px * pw}, by[4] = {ty + py * wd * 0.8f, ty - py * wd * 0.8f, hy - py * pw, hy + py * pw};
    c.fillPolygon(bx, by, 4, rgb(0, 0, 0));
    const float grip = 0.25f + 0.2f * std::sin(t * 1.3f + ph);  // the fingers flex
    for (int f = 0; f < 5; ++f) {
        const float off = float(f - 2) / 2.f;
        float kx = hx + px * pw * off * 0.9f, ky = hy + py * pw * off * 0.9f;
        float fa = ang + off * 0.25f + (f == 0 ? -0.8f : 0.f);
        if (f == 0) kx = tx + px * wd * 1.3f, ky = ty + py * wd * 1.3f;
        float seg = 30.f * sc * (f == 0 || f == 4 ? 0.75f : 1.f);
        const float bend = grip * (off < 0.f ? 1.f : off > 0.f ? -1.f : 0.6f);
        float fw = wd * 0.5f;
        for (int j = 0; j < 3; ++j) {
            const float nx = kx + std::cos(fa) * seg, ny = ky + std::sin(fa) * seg;
            c.line(kx, ky, nx, ny, rgb(0, 0, 0), fw);
            c.fillCircle(nx, ny, fw * 0.6f, rgb(0, 0, 0));
            kx = nx;
            ky = ny;
            fa += bend;
            seg *= 0.8f;
            fw *= 0.82f;
        }
        fa += bend * 1.4f;
        float cx2[3] = {kx + std::cos(fa + 1.57f) * fw * 0.5f, kx - std::cos(fa + 1.57f) * fw * 0.5f, kx + std::cos(fa) * seg * 1.4f};
        float cy2[3] = {ky + std::sin(fa + 1.57f) * fw * 0.5f, ky - std::sin(fa + 1.57f) * fw * 0.5f, ky + std::sin(fa) * seg * 1.4f};
        c.fillPolygon(cx2, cy2, 3, rgb(0, 0, 0));
    }
}

// a tentacle that forks (owner 14:15: "alien and truly lovecraftian, appearing 'not of this world'"): it runs most of its length,
// then splits into two or three thinner ones, which may split again
void branchy(Canvas& c, float x, float y, float ang, float len, float w0, float t, float ph, int depth, int segs) {
    const float part = depth > 0 ? 0.6f : 1.f;
    float px = x, py = y, a = ang;
    const int n = std::max(3, int(float(segs) * part));
    for (int s = 1; s <= n; ++s) {
        const float u = float(s) / float(n);
        a = ang + 0.5f * u * std::sin(t * 1.3f + ph + u * 4.f) + 0.3f * u * u * std::sin(t * 2.3f + ph * 1.9f + u * 7.f);
        const float qx = px + std::cos(a) * len * part / float(n), qy = py + std::sin(a) * len * part / float(n);
        const float w = std::max(0.8f, w0 * (1.f - (depth > 0 ? 0.45f : 0.92f) * u));
        c.line(px, py, qx, qy, rgb(0, 0, 0), w);
        c.fillCircle(qx, qy, w * 0.5f, rgb(0, 0, 0));
        px = qx;
        py = qy;
    }
    if (depth <= 0) return;
    const int forks = 2 + int(h01(uint32_t(ph * 1000.f) + uint32_t(depth)) * 1.99f);
    for (int k = 0; k < forks; ++k) {
        const float da = (float(k) / float(forks - 1) - 0.5f) * 1.3f + 0.15f * std::sin(t * 0.9f + ph + float(k));
        branchy(c, px, py, a + da, len * 0.55f, w0 * 0.5f, t, ph + 1.7f * float(k + 1), depth - 1, std::max(4, segs * 2 / 3));
    }
}

// a ring of teeth: spikes along an arc of a body's outline, pointing out
void teeth(Canvas& c, float x, float y, float r, float a0, float a1, int n, float len) {
    for (int k = 0; k < n; ++k) {
        const float a = a0 + (a1 - a0) * (float(k) + 0.5f) / float(n), w = (a1 - a0) / float(n) * 0.45f;
        float xs[3] = {x + std::cos(a - w) * r, x + std::cos(a + w) * r, x + std::cos(a) * (r + len * (0.7f + 0.6f * float(k % 3) / 2.f))};
        float ys[3] = {y + std::sin(a - w) * r, y + std::sin(a + w) * r, y + std::sin(a) * (r + len * (0.7f + 0.6f * float(k % 3) / 2.f))};
        c.fillPolygon(xs, ys, 3, rgb(0, 0, 0));
    }
}

// a body that won't keep one shape: lumps sliding round its outline, stretched one way
void blob(Canvas& c, float x, float y, float r, float ang, float stretch, float t, float ph) {
    float xs[36], ys[36];
    const float ca = std::cos(ang), sa = std::sin(ang);
    for (int k = 0; k < 36; ++k) {
        const float a = float(k) / 36.f * 2.f * kPi;
        const float rr = r * (1.f + 0.22f * std::sin(a * 2.f + t * 0.7f + ph) + 0.14f * std::sin(a * 5.f - t * 1.3f + ph * 2.f) +
                              0.08f * std::sin(a * 11.f + t * 2.1f));
        const float u = std::cos(a) * rr * stretch, v = std::sin(a) * rr;
        xs[k] = x + u * ca - v * sa;
        ys[k] = y + u * sa + v * ca;
    }
    c.fillPolygon(xs, ys, 36, rgb(0, 0, 0));
}

// one of the things closing in: at (x, y), facing the station (ang), size sc. Pure black, never two alike, nothing an animal
// would be: asymmetric, too many limbs, limbs that fork, mouths where there should be none.
void horror(Canvas& c, int kind, float x, float y, float ang, float sc, float t, uint32_t seed, bool small) {
    const float ph = h01(seed) * 6.28f;
    const int segs = small ? 9 : 16;
    if (kind == 0) {  // the mass: a heaving body, a mouth of teeth gaping at the station, forking tentacles all round
        blob(c, x, y, 52.f * sc, ang + 0.4f, 1.35f, t, ph);
        teeth(c, x + std::cos(ang) * 30.f * sc, y + std::sin(ang) * 30.f * sc, 26.f * sc, ang - 1.2f, ang + 1.2f, 11, 12.f * sc);
        for (int k = 0; k < 13; ++k) {
            const float a = ang + (h01(seed + uint32_t(k) * 3u) - 0.5f) * 5.6f;
            const float reach = std::cos(a - ang) > 0.f ? 1.f : 0.55f;  // longer towards the station
            branchy(c, x + std::cos(a) * 44.f * sc, y + std::sin(a) * 40.f * sc, a, (80.f + 90.f * h01(seed + uint32_t(k))) * sc * reach,
                    (6.f + 10.f * h01(seed + uint32_t(k) * 7u)) * sc, t, ph + float(k) * 1.1f, k % 3 == 0 ? 2 : 1, segs);
        }
    } else if (kind == 1) {  // the crowned: a stalk leaning in, a crown of curved spines, a veil of tendrils trailing behind,
                             // one arm far too long
        const float bx = x - std::cos(ang) * 60.f * sc, by = y - std::sin(ang) * 60.f * sc;
        c.line(bx, by, x, y, rgb(0, 0, 0), 22.f * sc);
        blob(c, x, y, 26.f * sc, ang, 1.6f, t, ph);
        for (int k = 0; k < 11; ++k) {  // the crown
            const float a = ang + (float(k) / 10.f - 0.5f) * 3.0f;
            float px = x + std::cos(a) * 24.f * sc, py = y + std::sin(a) * 24.f * sc, aa = a;
            for (int j = 0; j < 4; ++j) {
                aa += 0.25f * (k % 2 ? 1.f : -1.f);
                const float qx = px + std::cos(aa) * 12.f * sc, qy = py + std::sin(aa) * 12.f * sc;
                c.line(px, py, qx, qy, rgb(0, 0, 0), std::max(1.f, (5.f - float(j)) * sc));
                px = qx;
                py = qy;
            }
        }
        for (int k = 0; k < 18; ++k)  // the veil, drifting behind
            branchy(c, bx + std::cos(ang + kPi + (float(k) / 17.f - 0.5f) * 1.8f) * 10.f * sc, by, ang + kPi + (float(k) / 17.f - 0.5f) * 1.9f,
                    (110.f + 70.f * h01(seed + uint32_t(k))) * sc, 2.5f * sc, t * 0.6f, ph + float(k), 0, segs);
        branchy(c, x, y, ang + 0.5f, 230.f * sc, 9.f * sc, t, ph + 3.f, 2, segs);  // the arm
    } else if (kind == 2) {  // the hydra: one body, five necks, each ending in a fan of feelers round a split jaw
        blob(c, x, y, 40.f * sc, ang, 1.2f, t, ph);
        for (int k = 0; k < 5; ++k) {
            const float a = ang + (float(k) / 4.f - 0.5f) * 2.2f + 0.2f * std::sin(t * 0.8f + float(k) * 1.3f + ph);
            float px = x + std::cos(a) * 30.f * sc, py = y + std::sin(a) * 30.f * sc, aa = a;
            const int n = segs;
            for (int s = 1; s <= n; ++s) {
                const float u = float(s) / float(n);
                aa = a + 0.6f * u * std::sin(t * 1.5f + ph + float(k) + u * 4.f);
                const float qx = px + std::cos(aa) * 120.f * sc / float(n), qy = py + std::sin(aa) * 120.f * sc / float(n);
                const float w = 16.f * sc * (1.f - 0.6f * u);
                c.line(px, py, qx, qy, rgb(0, 0, 0), w);
                c.fillCircle(qx, qy, w * 0.5f, rgb(0, 0, 0));
                px = qx;
                py = qy;
            }
            for (int j = -1; j <= 1; j += 2) {  // the jaw
                const float ja = aa + float(j) * (0.35f + 0.25f * std::sin(t * 2.f + float(k)));
                float xs[3] = {px + std::cos(ja + 1.57f) * 4.f * sc, px - std::cos(ja + 1.57f) * 4.f * sc, px + std::cos(ja) * 26.f * sc};
                float ys[3] = {py + std::sin(ja + 1.57f) * 4.f * sc, py - std::sin(ja + 1.57f) * 4.f * sc, py + std::sin(ja) * 26.f * sc};
                c.fillPolygon(xs, ys, 3, rgb(0, 0, 0));
            }
            for (int f = 0; f < 6; ++f)
                tentacle(c, px, py, aa + (float(f) / 5.f - 0.5f) * 2.4f, 34.f * sc, 2.5f * sc, t, ph + float(k * 6 + f), segs / 2 + 2);
        }
    } else if (kind == 3) {  // a hand with too many fingers, each too long, small tentacles where the palm should be
        claw(c, x - std::cos(ang) * 150.f * sc, y - std::sin(ang) * 150.f * sc, ang + 0.08f * std::sin(t * 0.7f + ph), sc, t, ph);
        const float hx = x + std::cos(ang) * 30.f * sc, hy = y + std::sin(ang) * 30.f * sc;
        for (int k = 0; k < 7; ++k)
            tentacle(c, hx, hy, ang + (float(k) / 6.f - 0.5f) * 2.6f, 50.f * sc, 4.f * sc, t, ph + float(k), segs / 2 + 2, 1.6f);
    } else if (kind == 4) {  // the branching one: a knot of limbs that fork and fork again, spiked at every joint
        blob(c, x, y, 34.f * sc, ang, 1.3f, t, ph);
        for (int k = 0; k < 7; ++k) {
            const float a = ang + (float(k) / 6.f - 0.5f) * 4.6f;
            branchy(c, x, y, a, (130.f + 60.f * h01(seed + uint32_t(k))) * sc, 13.f * sc, t * 0.8f, ph + float(k) * 0.9f, 2, segs);
        }
        teeth(c, x, y, 30.f * sc, 0.f, 2.f * kPi, 11, 16.f * sc);
    } else {  // the leviathan: a body like a river, frills of feelers down both sides, its head a bloom of tentacles
        const int n = small ? 18 : 30;
        std::vector<float> lx(size_t(n) + 1), ly(size_t(n) + 1);
        const float L = 420.f * sc;
        for (int s = 0; s <= n; ++s) {
            const float u = float(s) / float(n);  // 0 the head
            const float side = std::sin(u * 7.f - t * 2.2f + ph) * 40.f * sc * u;
            lx[size_t(s)] = x - std::cos(ang) * u * L - std::sin(ang) * side;
            ly[size_t(s)] = y - std::sin(ang) * u * L + std::cos(ang) * side;
        }
        for (int s = 0; s < n; ++s) {
            const float u = float(s) / float(n);
            const float w = 34.f * sc * (u < 0.15f ? 0.5f + 3.3f * u : 1.f - 0.85f * (u - 0.15f) / 0.85f);
            c.line(lx[size_t(s)], ly[size_t(s)], lx[size_t(s) + 1], ly[size_t(s) + 1], rgb(0, 0, 0), w);
            c.fillCircle(lx[size_t(s)], ly[size_t(s)], w * 0.5f, rgb(0, 0, 0));
            if (s % 2 == 1 && u > 0.1f && u < 0.85f) {  // the frills: feelers out of both sides
                const float dx = lx[size_t(s) + 1] - lx[size_t(s)], dy = ly[size_t(s) + 1] - ly[size_t(s)];
                const float l = std::max(0.01f, std::hypot(dx, dy)), nx = -dy / l, ny = dx / l;
                for (int sd = -1; sd <= 1; sd += 2)
                    tentacle(c, lx[size_t(s)] + nx * w * 0.4f * float(sd), ly[size_t(s)] + ny * w * 0.4f * float(sd), std::atan2(ny * float(sd), nx * float(sd)),
                             w * 1.3f, 2.f * sc, t, ph + float(s * 2 + sd), 5);
            }
        }
        for (int k = 0; k < 9; ++k)  // the bloom
            branchy(c, lx[0], ly[0], ang + (float(k) / 8.f - 0.5f) * 2.6f, 80.f * sc, 6.f * sc, t, ph + float(k) * 1.3f, k % 2, segs / 2 + 2);
    }
}

// ------------------------------------------------------------------ the station
// (owner 14:24: "redesign the space station to give it a more grim realistic yet futuristic appearance") a working station, not a
// toy: a spine of hull modules of different sizes stacked on its axis (a reactor with its vents below, engineering, the main
// habitat - where the breach opens - a command block, a mast with a dish on top), faceted, plated, grimed; a ring of habitat
// modules joined by open truss, hung on truss spokes; long radiator wings; sparse lights.
constexpr float kR = 150.f, kH = 24.f, kW = 20.f;
constexpr float kHub = 30.f;                           // the main habitat's radius (the breach is in its side)
// the breach: on the main habitat's side, its middle at this angle and height - on the far side as the cycle starts, facing us at kPeak
constexpr float kBreach = 4.712389f, kBreachY = 6.f, kBreachDa = 0.62f, kBreachDy = 26.f;

struct Mod {  // a hull module on the axis
    float y0, y1, r0, r1;  // bottom / top, their radii (a cone when they differ)
    int sides;
    bool windows, main;
};
const Mod kMods[] = {
    {-118.f, -84.f, 8.f, 22.f, 8, false, false},   // the reactor cone
    {-84.f, -50.f, 24.f, 24.f, 8, false, false},   // engineering
    {-50.f, 46.f, kHub, kHub, 10, true, true},     // the main habitat
    {46.f, 72.f, 22.f, 18.f, 8, true, false},      // the command block
    {72.f, 84.f, 12.f, 12.f, 6, false, false},     // the mast's foot
};

void station(Canvas& c, const View& v, float black, bool breach, float t, bool small) {
    const float rot = v.th;
    (void)rot;
    // ---- the ring: habitat modules with truss between
    const int N = small ? 36 : 60;
    const int perMod = N / 12;  // 12 modules; the last piece of each is truss
    struct Seg {
        float depth;
        int i;
    };
    std::vector<Seg> segs;
    for (int i = 0; i < N; ++i) {
        const float a = (float(i) + 0.5f) / float(N) * 2.f * kPi;
        float sx, sy, d;
        v.P(std::cos(a) * kR, 0.f, std::sin(a) * kR, sx, sy, d);
        segs.push_back({d, i});
    }
    std::sort(segs.begin(), segs.end(), [](const Seg& a, const Seg& b) { return a.depth < b.depth; });
    auto drawSeg = [&](int i) {
        const float a0 = float(i) / float(N) * 2.f * kPi, a1 = float(i + 1) / float(N) * 2.f * kPi, am = (a0 + a1) * 0.5f;
        const bool truss = i % perMod == perMod - 1;
        float x[4], y[4], d;
        auto pt = [&](float a, float r, float h, int k) { v.P(std::cos(a) * r, h, std::sin(a) * r, x[k], y[k], d); };
        if (truss) {  // open truss: two rails top and bottom, zigzag struts
            float p[4][2];
            for (int k = 0; k < 4; ++k) {
                const float a = k < 2 ? a0 : a1, h = (k % 2 ? -1.f : 1.f) * kH * 0.35f;
                float qd;
                v.P(std::cos(a) * (kR - kW * 0.5f), h, std::sin(a) * (kR - kW * 0.5f), p[k][0], p[k][1], qd);
            }
            const uint32_t tc = steel(0.35f, black);
            c.line(p[0][0], p[0][1], p[2][0], p[2][1], tc, 2.f);
            c.line(p[1][0], p[1][1], p[3][0], p[3][1], tc, 2.f);
            c.line(p[0][0], p[0][1], p[3][0], p[3][1], tc, 1.2f);
            c.line(p[1][0], p[1][1], p[2][0], p[2][1], tc, 1.2f);
            return;
        }
        const uint32_t hv = hash32(uint32_t(i) * 2654435761u);
        const float tone = (float(hv & 255u) / 255.f - 0.5f) * 0.25f;
        // the top face
        pt(a0, kR, kH * 0.5f, 0);
        pt(a1, kR, kH * 0.5f, 1);
        pt(a1, kR - kW, kH * 0.5f, 2);
        pt(a0, kR - kW, kH * 0.5f, 3);
        const float lTop = v.lit(0.f, 1.f, 0.f);
        quad(c, x, y, steel(0.3f + 0.55f * lTop, black, tone));
        if (i % perMod == 1) {  // a hatch / a raised box on the roof
            float mx[4], my[4];
            const float b0 = a0 + (a1 - a0) * 0.2f, b1 = a1 - (a1 - a0) * 0.2f;
            v.P(std::cos(b0) * (kR - 4.f), kH * 0.5f + 5.f, std::sin(b0) * (kR - 4.f), mx[0], my[0], d);
            v.P(std::cos(b1) * (kR - 4.f), kH * 0.5f + 5.f, std::sin(b1) * (kR - 4.f), mx[1], my[1], d);
            v.P(std::cos(b1) * (kR - kW + 4.f), kH * 0.5f + 5.f, std::sin(b1) * (kR - kW + 4.f), mx[2], my[2], d);
            v.P(std::cos(b0) * (kR - kW + 4.f), kH * 0.5f + 5.f, std::sin(b0) * (kR - kW + 4.f), mx[3], my[3], d);
            quad(c, mx, my, steel(0.45f + 0.4f * lTop, black, tone));
        }
        // the side we see: outer in front, inner behind
        const float nx = std::cos(am), nz = std::sin(am);
        const bool front = v.facing(nx, 0.f, nz) > 0.f;
        const float rr = front ? kR : kR - kW;
        pt(a0, rr, kH * 0.5f, 0);
        pt(a1, rr, kH * 0.5f, 1);
        pt(a1, rr, -kH * 0.5f, 2);
        pt(a0, rr, -kH * 0.5f, 3);
        const float l = front ? v.lit(nx, 0.f, nz) : v.lit(-nx, 0.f, -nz) * 0.6f;
        quad(c, x, y, steel(0.12f + 0.78f * l, black, tone));
        // plating: a seam, a darker lower band of grime, a streak or two
        c.line(x[0], y[0], x[3], y[3], steel(0.05f, black), 1.f, 200);
        float gx[4] = {x[3] + (x[0] - x[3]) * 0.3f, x[2] + (x[1] - x[2]) * 0.3f, x[2], x[3]}, gy[4] = {y[3] + (y[0] - y[3]) * 0.3f, y[2] + (y[1] - y[2]) * 0.3f, y[2], y[3]};
        quad(c, gx, gy, mix(rgb(0, 0, 0), rgb(24, 18, 14), int((1.f - black) * 255.f)), 120);
        if ((hv >> 8) % 3u == 0u) {
            const float u = 0.2f + float((hv >> 12) & 63u) / 63.f * 0.6f;
            c.line(x[0] + (x[1] - x[0]) * u, y[0] + (y[1] - y[0]) * u, x[3] + (x[2] - x[3]) * u, y[3] + (y[2] - y[3]) * u,
                   mix(rgb(0, 0, 0), rgb(54, 34, 22), int((1.f - black) * 255.f)), 1.2f, 150);  // a rust streak
        }
        if (front && black < 0.95f) {  // a few lit windows; a red light on every third module
            const int wa = int((1.f - black) * 220.f);
            for (int k = 0; k < 3; ++k)
                if ((hv >> (16 + k)) & 1u) {
                    const float u = 0.2f + 0.3f * float(k);
                    c.fillRect(int(x[0] + (x[1] - x[0]) * u + (x[3] - x[0]) * 0.35f), int(y[0] + (y[1] - y[0]) * u + (y[3] - y[0]) * 0.35f), 2, 1,
                               rgb(255, 196, 120), wa);
                }
            if (i % (perMod * 3) == 0 && std::fmod(t + float(i) * 0.31f, 2.2f) < 0.3f) c.fillCircle(x[0], y[0], 1.8f, rgb(255, 40, 30), wa);
        }
    };
    // ---- a faceted hull module (cylinder or cone) on the axis: the facets facing us, flat-shaded, plated, grimed
    auto module = [&](const Mod& m, int idx) {
        const int n = small ? std::max(6, m.sides - 2) : m.sides;
        const float off = float(idx) * 0.37f;
        for (int k = 0; k < n; ++k) {
            const float a0 = off + float(k) / float(n) * 2.f * kPi, a1 = off + float(k + 1) / float(n) * 2.f * kPi, am = (a0 + a1) * 0.5f;
            const float slope = (m.r0 - m.r1) / std::max(1.f, m.y1 - m.y0);
            const float nx = std::cos(am), nz = std::sin(am), nl = std::sqrt(1.f + slope * slope);
            if (v.facing(nx / nl, slope / nl, nz / nl) <= -0.02f) continue;
            float x[4], y[4], d;
            v.P(std::cos(a0) * m.r1, m.y1, std::sin(a0) * m.r1, x[0], y[0], d);
            v.P(std::cos(a1) * m.r1, m.y1, std::sin(a1) * m.r1, x[1], y[1], d);
            v.P(std::cos(a1) * m.r0, m.y0, std::sin(a1) * m.r0, x[2], y[2], d);
            v.P(std::cos(a0) * m.r0, m.y0, std::sin(a0) * m.r0, x[3], y[3], d);
            const uint32_t hv = hash32(uint32_t(idx * 97 + k) * 2246822519u);
            const float tone = (float(hv & 255u) / 255.f - 0.5f) * 0.3f;
            const float l = v.lit(nx / nl, slope / nl, nz / nl);
            quad(c, x, y, steel(0.1f + 0.85f * l, black, tone));
            // plate seams across, grime gathering low on each plate
            const int bands = std::max(1, int((m.y1 - m.y0) / 18.f));
            for (int b2 = 1; b2 < bands; ++b2) {
                const float u = float(b2) / float(bands);
                c.line(x[0] + (x[3] - x[0]) * u, y[0] + (y[3] - y[0]) * u, x[1] + (x[2] - x[1]) * u, y[1] + (y[2] - y[1]) * u, steel(0.04f, black), 1.f, 190);
            }
            float gx[4] = {x[3] + (x[0] - x[3]) * 0.22f, x[2] + (x[1] - x[2]) * 0.22f, x[2], x[3]}, gy[4] = {y[3] + (y[0] - y[3]) * 0.22f, y[2] + (y[1] - y[2]) * 0.22f, y[2], y[3]};
            quad(c, gx, gy, mix(rgb(0, 0, 0), rgb(26, 18, 12), int((1.f - black) * 255.f)), 110);
            c.line(x[0], y[0], x[3], y[3], steel(0.03f, black), 1.f, 210);  // the edge between facets
            if (m.windows && black < 0.95f && (hv >> 9) % 2u == 0u)  // rows of small windows, most dark
                for (int w = 0; w < bands; ++w) {
                    if (((hv >> (12 + w)) & 3u) != 0u) continue;
                    const float u = (float(w) + 0.5f) / float(bands);
                    c.fillRect(int(x[0] + (x[1] - x[0]) * 0.5f + (x[3] - x[0]) * u), int(y[0] + (y[1] - y[0]) * 0.5f + (y[3] - y[0]) * u), 2, 1,
                               rgb(255, 200, 130), int((1.f - black) * 210.f));
                }
            if (idx == 0 && black < 0.9f) {  // the reactor's vents: a cold blue glow in the cone's slots
                const float pul = 0.6f + 0.4f * std::sin(t * 2.3f + float(k));
                c.line(x[0] + (x[3] - x[0]) * 0.3f + (x[1] - x[0]) * 0.5f, y[0] + (y[3] - y[0]) * 0.3f + (y[1] - y[0]) * 0.5f,
                       x[0] + (x[3] - x[0]) * 0.75f + (x[1] - x[0]) * 0.5f, y[0] + (y[3] - y[0]) * 0.75f + (y[1] - y[0]) * 0.5f, rgb(140, 210, 255), 1.6f,
                       int((1.f - black) * 200.f * pul));
            }
        }
        // its top (a polygon, seen from above)
        float cx[12], cy[12], d;
        for (int k = 0; k < n; ++k) v.P(std::cos(off + float(k) / float(n) * 2.f * kPi) * m.r1, m.y1, std::sin(off + float(k) / float(n) * 2.f * kPi) * m.r1, cx[k], cy[k], d);
        c.fillPolygon(cx, cy, n, steel(0.3f + 0.5f * v.lit(0.f, 1.f, 0.f), black, -0.1f));
    };
    // ---- the breach in the main habitat's side: torn, plates peeled outward, dark inside; its edge glows at first
    auto drawBreach = [&]() {
        if (!breach || v.facing(std::cos(kBreach), 0.f, std::sin(kBreach)) <= -0.2f) return;
        float hx[28], hy[28], d;
        for (int k = 0; k < 28; ++k) {
            const float q = float(k) / 28.f * 2.f * kPi;
            const float jag = 0.62f + 0.38f * h01(uint32_t(k) * 37u + 5u) + 0.12f * std::sin(t * 3.f + float(k));
            v.P(std::cos(kBreach + std::cos(q) * kBreachDa * jag) * kHub, kBreachY + std::sin(q) * kBreachDy * jag,
                std::sin(kBreach + std::cos(q) * kBreachDa * jag) * kHub, hx[k], hy[k], d);
        }
        for (int k = 0; k < 28; k += 3) {  // peeled plates, bent outward
            const float q = float(k) / 28.f * 2.f * kPi;
            const float a = kBreach + std::cos(q) * kBreachDa * 1.05f, yy = kBreachY + std::sin(q) * kBreachDy * 1.05f;
            float qx, qy;
            v.P(std::cos(a) * (kHub + 12.f), yy + std::sin(q) * 8.f, std::sin(a) * (kHub + 12.f), qx, qy, d);
            float tx[3] = {hx[k], hx[(k + 2) % 28], qx}, ty[3] = {hy[k], hy[(k + 2) % 28], qy};
            c.fillPolygon(tx, ty, 3, steel(0.55f, black, -0.1f));
        }
        c.fillPolygon(hx, hy, 28, rgb(0, 0, 0));
        if (black < 0.6f)
            for (int k = 0; k < 28; ++k) c.line(hx[k], hy[k], hx[(k + 1) % 28], hy[(k + 1) % 28], rgb(255, 110, 50), 1.4f, int((1.f - black / 0.6f) * 200.f));
    };
    // ---- truss spokes
    auto spoke = [&](int k, bool front) {
        const float a = float(k) * kPi / 2.f + 0.4f;
        float x0, y0, d0, x1, y1, d1, x2, y2, x3, y3;
        v.P(std::cos(a) * kHub, 8.f, std::sin(a) * kHub, x0, y0, d0);
        v.P(std::cos(a) * (kR - kW), 8.f, std::sin(a) * (kR - kW), x1, y1, d1);
        if ((d1 > 0.f) != front) return;
        v.P(std::cos(a) * kHub, -8.f, std::sin(a) * kHub, x2, y2, d0);
        v.P(std::cos(a) * (kR - kW), -8.f, std::sin(a) * (kR - kW), x3, y3, d1);
        const uint32_t tc = steel(0.3f, black);
        c.line(x0, y0, x1, y1, tc, 2.2f);
        c.line(x2, y2, x3, y3, tc, 2.2f);
        const int n = 6;
        for (int s2 = 0; s2 < n; ++s2) {
            const float u0 = float(s2) / float(n), u1 = float(s2 + 1) / float(n);
            c.line(x0 + (x1 - x0) * u0, y0 + (y1 - y0) * u0, x2 + (x3 - x2) * u1, y2 + (y3 - y2) * u1, tc, 1.f);
        }
    };
    // ---- radiator wings off engineering: long dark panels, a dull glow along their ribs
    auto radiator = [&](float a) {
        float x[4], y[4], d;
        v.P(std::cos(a) * 26.f, -58.f, std::sin(a) * 26.f, x[0], y[0], d);
        v.P(std::cos(a) * 128.f, -58.f, std::sin(a) * 128.f, x[1], y[1], d);
        v.P(std::cos(a) * 128.f, -76.f, std::sin(a) * 128.f, x[2], y[2], d);
        v.P(std::cos(a) * 26.f, -76.f, std::sin(a) * 26.f, x[3], y[3], d);
        quad(c, x, y, mix(rgb(0, 0, 0), rgb(30, 28, 30), int((1.f - black) * 255.f)));
        for (int k = 1; k < 9; ++k) {
            const float u = float(k) / 9.f;
            c.line(x[0] + (x[1] - x[0]) * u, y[0] + (y[1] - y[0]) * u, x[3] + (x[2] - x[3]) * u, y[3] + (y[2] - y[3]) * u,
                   mix(rgb(0, 0, 0), rgb(150, 60, 30), int((1.f - black) * 255.f)), 1.f, 120);
        }
        return d;
    };
    // ---- the mast and its dish, the docking arm
    auto mast = [&]() {
        float x0, y0, x1, y1, d;
        v.P(0.f, 84.f, 0.f, x0, y0, d);
        v.P(0.f, 140.f, 0.f, x1, y1, d);
        c.line(x0, y0, x1, y1, steel(0.5f, black), 2.f);
        for (int k = 1; k < 4; ++k) {  // cross-members
            float ax, ay, bx, by;
            const float yy = 84.f + float(k) * 14.f;
            v.P(-6.f, yy, 0.f, ax, ay, d);
            v.P(6.f, yy, 0.f, bx, by, d);
            c.line(ax, ay, bx, by, steel(0.4f, black), 1.f);
        }
        // the dish: a disc tilted out to one side, turning with the station
        const float da = 0.9f;
        float dx[14], dy[14];
        for (int k = 0; k < 14; ++k) {
            const float q = float(k) / 14.f * 2.f * kPi;
            const float ux = std::cos(da), uz = std::sin(da);
            const float px = ux * 14.f + std::cos(q) * 16.f * (-uz) * 0.4f, pz = uz * 14.f + std::cos(q) * 16.f * ux * 0.4f;
            v.P(px + (-uz) * std::cos(q) * 10.f, 118.f + std::sin(q) * 16.f, pz + ux * std::cos(q) * 10.f, dx[k], dy[k], d);
        }
        c.fillPolygon(dx, dy, 14, steel(0.55f, black, 0.1f));
        if (std::fmod(t, 2.f) < 0.3f && black < 0.9f) c.fillCircle(x1, y1, 2.6f, rgb(255, 60, 40), int((1.f - black) * 255.f));
    };
    auto dockArm = [&]() {  // an arm off the command block with a craft moored at its end
        const float a = 2.2f;
        float x0, y0, x1, y1, d0, d1;
        v.P(std::cos(a) * 20.f, 58.f, std::sin(a) * 20.f, x0, y0, d0);
        v.P(std::cos(a) * 70.f, 58.f, std::sin(a) * 70.f, x1, y1, d1);
        c.line(x0, y0, x1, y1, steel(0.3f, black), 3.f);
        float sx[4], sy[4], d;
        v.P(std::cos(a) * 66.f, 64.f, std::sin(a) * 66.f, sx[0], sy[0], d);
        v.P(std::cos(a) * 100.f, 62.f, std::sin(a) * 100.f, sx[1], sy[1], d);
        v.P(std::cos(a) * 100.f, 54.f, std::sin(a) * 100.f, sx[2], sy[2], d);
        v.P(std::cos(a) * 66.f, 52.f, std::sin(a) * 66.f, sx[3], sy[3], d);
        quad(c, sx, sy, steel(0.4f, black, 0.05f));
        return d1;
    };
    // painter's order: far ring, far spokes and wings, the spine (bottom up: the camera looks down), the near ones, near ring
    for (const Seg& s : segs)
        if (s.depth <= 0.f) drawSeg(s.i);
    for (int k = 0; k < 4; ++k) spoke(k, false);
    float tx, ty, rd1, rd2;
    v.P(std::cos(0.2f) * 90.f, -66.f, std::sin(0.2f) * 90.f, tx, ty, rd1);
    v.P(std::cos(0.2f + kPi) * 90.f, -66.f, std::sin(0.2f + kPi) * 90.f, tx, ty, rd2);
    if (rd1 < 0.f) radiator(0.2f);
    if (rd2 < 0.f) radiator(0.2f + kPi);
    float ax, ay, armD;
    v.P(std::cos(2.2f) * 70.f, 58.f, std::sin(2.2f) * 70.f, ax, ay, armD);
    if (armD < 0.f) dockArm();
    for (int m = 0; m < int(sizeof(kMods) / sizeof(kMods[0])); ++m) {
        module(kMods[m], m);
        if (kMods[m].main) drawBreach();
    }
    mast();
    if (armD >= 0.f) dockArm();
    if (rd1 >= 0.f) radiator(0.2f);
    if (rd2 >= 0.f) radiator(0.2f + kPi);
    for (int k = 0; k < 4; ++k) spoke(k, true);
    for (const Seg& s : segs)
        if (s.depth > 0.f) drawSeg(s.i);
}

// reality tearing: bands of the picture slip sideways, the colours pulled apart
void tears(Canvas& c, uint32_t key, int bands) {
    uint32_t* px = c.pixels();
    const int W = c.pw(), H = c.ph();
    std::vector<uint32_t> tmp(static_cast<size_t>(W));
    for (int k = 0; k < bands; ++k) {
        const uint32_t h = hash32(key * 7u + uint32_t(k) * 977u);
        const int y0 = int(h % uint32_t(H)), hh = 2 + int((h >> 10) % uint32_t(std::max(3, H / 30)));
        const int sh = int((h >> 18) % uint32_t(std::max(2, W / 8))) - W / 16;
        for (int y = y0; y < std::min(H, y0 + hh); ++y) {
            uint32_t* row = px + size_t(y) * size_t(W);
            std::memcpy(tmp.data(), row, size_t(W) * 4);
            for (int x = 0; x < W; ++x) {
                const int xr = std::max(0, std::min(W - 1, x - sh - 4)), xg = std::max(0, std::min(W - 1, x - sh)), xb = std::max(0, std::min(W - 1, x - sh + 4));
                row[x] = (tmp[size_t(xr)] & 0xFFFF0000u) | (tmp[size_t(xg)] & 0x00FF00u) | (tmp[size_t(xb)] & 0x0000FFu);
            }
        }
    }
}

// (owner 14:15: "it feels too 'clean' in presentation. Go ahead and pixelate it in a hi-def retrowave fashion to give it more
// grit") chunky pixels - a few real pixels each (more on a big screen) - and fewer colours, ordered-dithered
void pixelate(Canvas& c) {
    static const int kB[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const int f = c.scale() >= 1.75f ? 2 : 1;  // (owner 14:24: "match the grain of ... the hi-def retrowave main menu" - its blowOf)
    const int W = c.pw(), H = c.ph();
    uint32_t* px = c.pixels();
    constexpr int kLevels = 12;  // per channel
    for (int by = 0; by < H; by += f) {
        const int yh = std::min(f, H - by);
        for (int bx = 0; bx < W; bx += f) {
            const int xw = std::min(f, W - bx);
            int r = 0, g = 0, b = 0;
            for (int y = 0; y < yh; ++y) {
                const uint32_t* row = px + size_t(by + y) * size_t(W) + size_t(bx);
                for (int x = 0; x < xw; ++x) {
                    r += int((row[x] >> 16) & 255);
                    g += int((row[x] >> 8) & 255);
                    b += int(row[x] & 255);
                }
            }
            const int n = xw * yh;
            const int d = kB[(by / f) & 3][(bx / f) & 3];  // 0..15
            // levels spaced on a square-root scale (fine in the darks, as the Retrowave title's ramps are), dithered
            auto q = [&](int v) {
                const float sv = std::sqrt(float(v) / 255.f) * float(kLevels - 1) + (float(d) + 0.5f) / 16.f - 0.5f;
                const int lv = std::max(0, std::min(kLevels - 1, int(std::floor(sv + 0.5f))));
                const float o = float(lv) / float(kLevels - 1);
                return int(o * o * 255.f + 0.5f);
            };
            const uint32_t col = uint32_t(q(r / n)) << 16 | uint32_t(q(g / n)) << 8 | uint32_t(q(b / n));  // (opaque: 0.91.4)
            for (int y = 0; y < yh; ++y) {
                uint32_t* row = px + size_t(by + y) * size_t(W) + size_t(bx);
                for (int x = 0; x < xw; ++x) row[x] = col;
            }
        }
    }
}

void scene(Canvas& c, uint32_t cyc, uint32_t now, float pan, float sky, bool calm = false) {
    const Rect old = c.clip();
    c.setClip(Rect{-c.viewX(), 0, c.fullWidth(), c.height()});
    const float xl = float(-c.viewX()), xr = float(c.fullWidth() - c.viewX());
    const bool small = c.unscaled();
    const float t = float(cyc) / 1000.f;
    View v;
    v.cy = 252.f + (1.f - pan) * 560.f;
    v.th = float(cyc % kTurn) / float(kTurn) * 2.f * kPi;
    // how far into the other reality: the breach turning towards us (second turn), single frames before (first turn)
    float red = 0.f;
    bool breach = false, flick = false;
    if (cyc >= kTurn && cyc < kFlickAt + kFlickLen) {
        breach = true;
        const float facing = v.facing(std::cos(kBreach), 0.f, std::sin(kBreach));
        // first it is only seen - a dark tear in the hull turning into view; then reality goes with it
        red = cyc >= kPeak ? 1.f : smooth(0.12f, 0.97f, facing);
        if (cyc >= kFlickAt) {  // the stutter: flipping between the two, faster towards the end, tearing
            const uint32_t into = cyc - kFlickAt;
            flick = true;
            const uint32_t per = into < 400u ? 110u : 60u;
            red = ((into / per) % 2u) ? 0.f : 1.f;
            if (into > kFlickLen - 120u) red = 0.f;
            breach = red > 0.f;
        }
    } else if (cyc < kTurn) {
        for (uint32_t at : {6300u, 14100u, 20800u})  // single frames of the other reality slipping through
            if (cyc >= at && cyc < at + 70u) red = 1.f;
    }
    background(c, xl, xr, red, sky, pan, now);
    // the horrors behind the station (the far ones), then the station, then the near ones
    const float come = breach && cyc >= kComeAt ? smooth(float(kComeAt), float(kFlickAt), float(cyc)) : 0.f;
    struct H {
        int kind;
        float ang, d0, d1, sc;
    };
    // kinds: 0 the mass, 1 the crowned, 2 the hydra, 3 the hand, 4 the branching one, 5 the leviathan
    static const H hs[] = {{5, 0.3f, 760.f, 250.f, 0.9f}, {0, 1.25f, 640.f, 230.f, 1.1f}, {1, 2.05f, 620.f, 210.f, 1.15f}, {4, 2.75f, 600.f, 240.f, 1.0f},
                           {2, 3.5f, 700.f, 250.f, 1.2f}, {3, 4.2f, 640.f, 220.f, 1.1f},  {0, 4.95f, 780.f, 260.f, 0.85f}, {4, 5.6f, 620.f, 230.f, 0.9f}};
    auto drawHorrors = [&](bool far) {
        if (come <= 0.f || red < 0.5f) return;
        for (size_t k = 0; k < sizeof(hs) / sizeof(hs[0]); ++k) {
            const H& h = hs[k];
            if ((std::sin(h.ang) < 0.f) != far) continue;  // the upper ones are further away
            const float delay = float(k % 3) * 0.08f;
            const float q = std::max(0.f, std::min(1.f, (come - delay) / (1.f - delay)));
            const float d = h.d0 + (h.d1 - h.d0) * q;
            const float wob = 0.06f * std::sin(t * 0.5f + float(k));
            const float x = v.cx + std::cos(h.ang + wob) * d * 1.25f, y = v.cy + std::sin(h.ang + wob) * d;
            const float face = std::atan2(v.cy - y, v.cx - x);
            horror(c, h.kind, x, y, face, h.sc * (0.75f + 0.35f * q), t, uint32_t(k) * 131u + 7u, small);
        }
    };
    drawHorrors(true);
    station(c, v, red, breach && red > 0.f, t, small);
    // tentacles out of the breach, more of them the further reality has gone
    if (breach && red > 0.05f) {
        float bx, by, bd, ox, oy, od;
        v.P(std::cos(kBreach) * kHub, kBreachY, std::sin(kBreach) * kHub, bx, by, bd);
        v.P(std::cos(kBreach) * (kHub + 30.f), kBreachY, std::sin(kBreach) * (kHub + 30.f), ox, oy, od);
        if (v.facing(std::cos(kBreach), 0.f, std::sin(kBreach)) > -0.3f) {
            const float out = std::atan2(oy - by, ox - bx);
            const int n = small ? 7 : 12;
            for (int k = 0; k < n; ++k) {
                const float a = out + (float(k) / float(n - 1) - 0.5f) * 2.4f;
                const float len = (60.f + 110.f * h01(uint32_t(k) * 13u + 1u)) * std::min(1.f, red * 1.3f) * (0.6f + 0.6f * come + 0.2f);
                tentacle(c, bx + std::cos(a) * 4.f, by + std::sin(a) * 4.f, a, len, 9.f + 5.f * h01(uint32_t(k) + 3u), t, float(k) * 1.9f, small ? 10 : 18, 1.4f);
            }
            c.fillCircle(bx, by, 10.f, rgb(0, 0, 0));
        }
    }
    drawHorrors(false);
    c.setClip(old);
    if (!calm) pixelate(c);  // (the New Game screen: sharp)
    // tears: in the stutter, and on the single frames
    if (flick) tears(c, now / 40u, 6);
    else if (red > 0.f && cyc < kTurn) tears(c, cyc / 30u, 4);
}

uint32_t g_t0 = 0;
bool g_started = false;

}  // namespace

void draw(Canvas& c, uint32_t now, float pan, float sky) {
    if (!g_started) {
        g_started = true;
        g_t0 = now;
    }
    scene(c, (now - g_t0) % kCycle, now, pan, sky);
}

void drawAt(Canvas& c, uint32_t cycleMs, float pan, float sky) { scene(c, cycleMs % kCycle, cycleMs, pan, sky); }

// (0.88.1, owner: the New Game background was "slightly blurry and stationary") the station's first turn, over and over: all
// is well - except the single frames where the other reality slips through. Drawn live, sharp.
void drawCalm(Canvas& c, uint32_t now) { scene(c, now % kTurn, now, 1.f, 1.f, true); }

}  // namespace titlehate
