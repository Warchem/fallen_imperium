#include "ui/title_classic.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "gfx/canvas.h"
#include "gfx/image.h"
#include "core/log.h"
#include "ui/retro.h"
#include "ui/voidfall.h"

namespace titleclassic {
namespace {

constexpr float kPi = 3.14159265358979f;
// Mecatol Rex in game units of the 640 x 480 title (centred across the whole canvas): the draft's 1440 x 1080 numbers / 2.25
constexpr float kCy = 764.f, kR = 489.f, kRise = 300.f;
constexpr float kTilt = 0.55f;            // the globe leans back: we look at its northern half
constexpr float kTurnS = 360.f;           // seconds for one turn
const float kL[3] = {-0.78f, -0.42f, 0.46f};  // the dawn light: low, from the upper left

uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

struct State {
    bool tried = false, ok = false;
    Image map, lightsImg;          // title_mr (the surface), title_mr_e (the cities, grey)
    std::vector<uint8_t> lights;   // the cities, one byte a texel
    uint32_t rim = 0;
    // made for one canvas size
    int pw = 0, ph = 0;
    Image sky;                     // title_sky covering the canvas
    int top = 0;                   // the first row of the planet's layer (its picture starts there)
    Image layer;                   // the planet, premultiplied, rows top .. ph
    // per pixel of the layer (row-major from `top`): where on the map (u fixed 16.16, v row), light, night, rim glow, cover
    std::vector<int32_t> u0;
    std::vector<int32_t> vrow;
    std::vector<uint8_t> lit, night, fres, cover;
    int lastStep = -1;
    float pxPerTurn = 1.f;         // how far the globe's middle moves in one turn, real pixels
    std::vector<float> starX, starY, starB, starP;
};
State& st() {
    static State s;
    return s;
}

bool load() {
    State& s = st();
    if (s.tried) return s.ok;
    s.tried = true;
    if (retro::tileset() != retro::kClassic) {
        s.tried = false;  // (another tileset in use: try again when Classic is)
        return false;
    }
    const bool got = voidfall::pictureRaw("title_mr", s.map) && s.map.w >= 16;
    voidfall::forget("title_mr");  // (our own copy is kept: not the pack's too)
    if (!got) return false;
    if (voidfall::pictureRaw("title_mr_e", s.lightsImg) && s.lightsImg.w == s.map.w && s.lightsImg.h == s.map.h) {
        s.lights.resize(s.lightsImg.px.size());
        for (size_t i = 0; i < s.lights.size(); ++i) s.lights[i] = uint8_t((s.lightsImg.px[i] >> 8) & 255);
    }
    s.lightsImg = Image();
    voidfall::forget("title_mr_e");
    LOG("titleclassic: Mecatol Rex %dx%d", s.map.w, s.map.h);
    s.rim = voidfall::titleRim();
    if (!s.rim) s.rim = 0x5a9cffu;
    s.ok = true;
    return true;
}

// the tables for this canvas: which texel and how lit each pixel of the planet's cap is (the globe at pan 1)
void build(Canvas& c) {
    State& s = st();
    s.pw = c.pw();
    s.ph = c.ph();
    s.sky = Image();
    voidfall::pictureCover("title_sky", s.pw, s.ph, s.sky);
    voidfall::forget("title_sky");
    const float sc = c.scale();
    const float cx = float(s.pw) * 0.5f, cy = kCy * sc, R = kR * sc;
    const float halo = std::max(3.f, R * 0.045f);
    s.top = std::max(0, int(std::floor(cy - R - halo)));
    const int W = s.pw, H = std::max(0, s.ph - s.top);
    const size_t n = size_t(W) * size_t(H);
    s.u0.assign(n, 0);
    s.vrow.assign(n, -1);
    s.lit.assign(n, 0);
    s.night.assign(n, 0);
    s.fres.assign(n, 0);
    s.cover.assign(n, 0);
    s.layer.w = W;
    s.layer.h = H;
    s.layer.px.assign(n, 0);
    const float ct = std::cos(kTilt), stt = std::sin(kTilt);
    const float ln = std::sqrt(kL[0] * kL[0] + kL[1] * kL[1] + kL[2] * kL[2]);
    const float lx = kL[0] / ln, ly = kL[1] / ln, lz = kL[2] / ln;
    const int mw = s.map.w, mh = s.map.h;
    for (int y = 0; y < H; ++y) {
        const float dy = (float(y + s.top) + 0.5f - cy) / R;
        for (int x = 0; x < W; ++x) {
            const float dx = (float(x) + 0.5f - cx) / R;
            const float d2 = dx * dx + dy * dy, d = std::sqrt(d2);
            const size_t i = size_t(y) * size_t(W) + size_t(x);
            if (d > 1.f + halo / R) continue;
            const float nz = std::sqrt(std::max(0.f, 1.f - d2));
            const float ndl = dx * lx + dy * ly + nz * lz;
            if (d > 1.f) {  // the atmosphere's glow just outside the limb, brighter on the lit side
                const float h = std::max(0.f, 1.f - (d - 1.f) * R / halo) * std::max(0.1f, std::min(1.f, ndl + 0.5f));
                s.fres[i] = uint8_t(std::min(255.f, h * 0.7f * 255.f));
                continue;
            }
            const float y2 = dy * ct + nz * stt, z2 = -dy * stt + nz * ct;
            const float lon = std::atan2(dx, z2), la = std::asin(std::max(-1.f, std::min(1.f, y2)));
            const float u = (lon / (2.f * kPi) + 0.5f) * float(mw);
            const int v = std::max(0, std::min(mh - 1, int((la / kPi + 0.5f) * float(mh))));
            s.u0[i] = int32_t(u * 65536.f);
            s.vrow[i] = v;
            const float soft = std::max(0.f, std::min(1.f, (ndl + 0.12f) / 0.34f));
            const float l = 0.05f + 0.95f * std::max(0.f, ndl) * soft;
            s.lit[i] = uint8_t(std::min(255.f, l * 255.f));
            s.night[i] = uint8_t(std::max(0.f, std::min(1.f, 1.f - soft * 1.6f)) * 255.f);
            const float e1 = std::max(0.f, 1.f - nz), e5 = e1 * e1 * e1 * e1 * e1;  // (no powf: the Miyoo's C library is older)
            const float fr = e5 * (0.15f + 0.8f * std::max(0.f, std::min(1.f, ndl + 0.35f)));
            s.fres[i] = uint8_t(std::min(255.f, fr * 255.f));
            s.cover[i] = uint8_t(std::max(0.f, std::min(1.f, (1.f - d) * R + 0.5f)) * 255.f);
        }
    }
    // stars: fixed spots over the upper sky, each with its own beat
    s.starX.clear();
    s.starY.clear();
    s.starB.clear();
    s.starP.clear();
    const int ns = 140;
    for (int k = 0; k < ns; ++k) {
        s.starX.push_back(float(hash32(uint32_t(k) * 3u + 1u) % uint32_t(std::max(1, s.pw))));
        s.starY.push_back(float(hash32(uint32_t(k) * 3u + 2u) % uint32_t(std::max(1, int(cy - R)))));
        s.starB.push_back(0.35f + float(hash32(uint32_t(k) * 7u + 5u) % 1000u) / 1500.f);
        s.starP.push_back(float(hash32(uint32_t(k) * 11u + 3u) % 6283u) / 1000.f);
    }
    s.lastStep = -1;
    s.pxPerTurn = 2.f * kPi * R;
}

// the planet's layer turned by rot (texels, 16.16 fixed): each pixel blends the two texels either side of its spot, so the
// turn moves smoothly by fractions of a texel
void paintLayer(int32_t rot, int shimmer) {
    State& s = st();
    dl::imageGoing(s.layer);  // (a draw list that drew the last one keeps a copy)
    const int W = s.layer.w, H = s.layer.h, mw = s.map.w;
    const int32_t wrap = int32_t(mw) << 16;
    const uint32_t* const M = s.map.px.data();
    const uint8_t* const E = s.lights.empty() ? nullptr : s.lights.data();
    const int rr = int((s.rim >> 16) & 255), rg = int((s.rim >> 8) & 255), rb = int(s.rim & 255);
    const size_t n = size_t(W) * size_t(H);
    const int32_t* const U = s.u0.data();
    const int32_t* const V = s.vrow.data();
    const uint8_t *const LIT = s.lit.data(), *const NIGHT = s.night.data(), *const FR = s.fres.data(), *const COV = s.cover.data();
    uint32_t* const out = s.layer.px.data();
    for (size_t i = 0; i < n; ++i) {
        const int fr = FR[i];
        const int32_t v = V[i];
        if (v < 0) {  // outside the limb: the glow alone
            out[i] = fr ? (uint32_t(fr) << 24) | (uint32_t(rr * fr >> 8) << 16) | (uint32_t(rg * fr >> 8) << 8) | uint32_t(rb * fr >> 8) : 0u;
            continue;
        }
        int32_t uf = U[i] + rot;
        if (uf >= wrap) uf -= wrap;
        const int u = uf >> 16, u1 = u + 1 < mw ? u + 1 : 0, f = (uf >> 8) & 255;
        const uint32_t* row = M + size_t(v) * size_t(mw);
        const uint32_t t0 = row[u], t1 = row[u1];
        const uint32_t rbm = (((t0 & 0xFF00FFu) * uint32_t(256 - f) + (t1 & 0xFF00FFu) * uint32_t(f)) >> 8) & 0xFF00FFu;
        const uint32_t gm = (((t0 & 0x00FF00u) * uint32_t(256 - f) + (t1 & 0x00FF00u) * uint32_t(f)) >> 8) & 0x00FF00u;
        const int l = LIT[i];
        int r = int(rbm >> 16) * l >> 8, g = int(gm >> 8) * l >> 8, b = int(rbm & 255) * l >> 8;
        if (E && NIGHT[i]) {  // the cities, gold, on the night side
            const int e = int(E[size_t(v) * size_t(mw) + size_t(u)]) * NIGHT[i] * shimmer >> 16;
            r += e * 3 >> 1;
            g += e * 9 >> 3;
            b += e >> 1;
        }
        r += rr * fr >> 8;
        g += rg * fr >> 8;
        b += rb * fr >> 8;
        const int a = COV[i];
        r = (r > 255 ? 255 : r) * (a + 1) >> 8;
        g = (g > 255 ? 255 : g) * (a + 1) >> 8;
        b = (b > 255 ? 255 : b) * (a + 1) >> 8;
        out[i] = (uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
    }
}

// the cyan half-rings, round the planet in game units
void rings(Canvas& c, float cxU, float cyU, float t) {
    const uint32_t cyan = rgb(120, 214, 255);
    struct Ring {
        float r, speed;
        float arcs[3][2];
        float tick;
    };
    static const Ring kRings[2] = {{kR + 31.f, 2.0f, {{200.f, 250.f}, {262.f, 300.f}, {318.f, 338.f}}, 4.f},
                                   {kR + 53.f, -1.3f, {{214.f, 236.f}, {244.f, 296.f}, {304.f, 330.f}}, 2.2f}};
    for (const Ring& rg : kRings) {
        const float a0 = t * rg.speed;
        for (const auto& arc : rg.arcs) {
            const float s0 = (arc[0] + a0) * kPi / 180.f, s1 = (arc[1] + a0) * kPi / 180.f;
            const int seg = std::max(6, int((s1 - s0) * rg.r / 6.f));
            float px = cxU + std::cos(s0) * rg.r, py = cyU + std::sin(s0) * rg.r;
            for (int k = 1; k <= seg; ++k) {
                const float a = s0 + (s1 - s0) * float(k) / float(seg);
                const float qx = cxU + std::cos(a) * rg.r, qy = cyU + std::sin(a) * rg.r;
                if (std::max(py, qy) > -20.f && std::min(py, qy) < 520.f) {
                    c.line(px, py, qx, qy, cyan, 3.f, 40);  // (the glow)
                    c.line(px, py, qx, qy, cyan, 1.f, 170);
                }
                px = qx;
                py = qy;
            }
            for (float tk = arc[0] + 3.f; tk < arc[1] - 2.f; tk += 6.f) {  // ticks along it
                const float a = (tk + a0) * kPi / 180.f;
                const float ca = std::cos(a), sa = std::sin(a);
                const float y0 = cyU + sa * (rg.r - rg.tick);
                if (y0 < -20.f || y0 > 520.f) continue;
                c.line(cxU + ca * (rg.r - rg.tick), y0, cxU + ca * (rg.r + rg.tick), cyU + sa * (rg.r + rg.tick), cyan, 1.f, 110);
            }
        }
    }
}

}  // namespace

bool ready() { return load(); }

void release() {
    State& s = st();
    if (!s.tried && s.pw == 0) return;
    s = State();  // (the pictures tell any draw list that still points at them as they go)
    LOG("titleclassic: let go");
}

void draw(Canvas& c, uint32_t now, float pan, float sky) {
    if (!load()) return;
    // (0.91.71, the owner: "The main menu background for the Classic tileset in the main menu is not full screen") the whole
    // screen, not just the centred 4:3 view, as the other title backdrops do (unless the caller narrowed the clip itself)
    struct Whole {
        Canvas& c;
        Rect old;
        bool set;
        explicit Whole(Canvas& cc) : c(cc), old(cc.clip()), set(cc.clipIsView()) {
            if (set) c.setClip(Rect{-c.viewX(), 0, c.fullWidth(), c.height()});
        }
        ~Whole() {
            if (set) c.setClip(old);
        }
    } whole(c);
    State& s = st();
    if (s.pw != c.pw() || s.ph != c.ph()) build(c);
    if (s.layer.empty()) return;
    const float t = float(now % 3600000u) / 1000.f;
    // the sky
    const int skyA = int(std::max(0.f, std::min(1.f, sky)) * 255.f);
    if (s.sky.empty() || skyA < 255) c.pxFillRect(0, 0, s.pw, s.ph, rgb(3, 5, 14));
    if (!s.sky.empty() && skyA > 0) c.pxBlit(s.sky, 0, 0, skyA);
    // stars twinkling
    for (size_t k = 0; k < s.starX.size(); ++k) {
        const float b = s.starB[k] * (0.6f + 0.4f * std::sin(t * (1.1f + 0.3f * float(k % 5)) + s.starP[k]));
        const int a = int(b * float(std::max(skyA, 60)));
        c.pxPixel(int(s.starX[k]), int(s.starY[k]), rgb(225, 236, 255), a);
        if (b > 0.75f) {
            c.pxPixel(int(s.starX[k]) + 1, int(s.starY[k]), rgb(225, 236, 255), a / 3);
            c.pxPixel(int(s.starX[k]) - 1, int(s.starY[k]), rgb(225, 236, 255), a / 3);
            c.pxPixel(int(s.starX[k]), int(s.starY[k]) + 1, rgb(225, 236, 255), a / 3);
            c.pxPixel(int(s.starX[k]), int(s.starY[k]) - 1, rgb(225, 236, 255), a / 3);
        }
    }
    // Mecatol Rex: its layer is made again when the turn has moved its middle on by a pixel (two on a canvas over twice the
    // PC's 1080 rows: the same look, half the work)
    const int stepPx = std::max(1, int(c.scale() / 2.25f + 0.5f));
    const int steps = std::max(1, int(s.pxPerTurn) / stepPx);
    const double turns = double(t) / double(kTurnS);  // (no fmod: glibc 2.38 versions it; the Deck build stays at 2.35)
    const float turn = float(turns - std::floor(turns));
    const int step = int(turn * float(steps)) % steps;
    if (step != s.lastStep) {
        s.lastStep = step;
        const double rot = double(step) / double(steps) * double(s.map.w) * 65536.0;
        paintLayer(int32_t(rot), int((0.88f + 0.12f * std::sin(t * 2.1f)) * 256.f));
    }
    const float rise = (1.f - std::max(0.f, std::min(1.f, pan))) * kRise;
    const int dy = int(c.fY(rise));
    if (!s.layer.empty()) c.pxBlit(s.layer, 0, s.top + dy, 255);
    // the half-rings
    const float cxU = float(s.pw) * 0.5f / c.scale() - float(c.viewX());
    rings(c, cxU, kCy + rise, t);
}

}  // namespace titleclassic
