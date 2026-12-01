// Fog of war on the map (0.89.88; the owner's mock-up of 2026-11-25, tools/fog_mockup.py): a system out of the viewer's sight
// is drawn without the other players' units and command tokens, darkened and greyed under a slowly drifting mist; the units last
// seen there come back as faded, cold ghosts with the round they were seen; a faint line runs where sight ends.
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include "game/fog.h"
#include "gfx/drawlist.h"
#include "gfx/font.h"
#include "ui/map_view.h"
#include "ui/retro.h"
#include "ui/theme.h"

using namespace ti;

namespace {
constexpr float kPi = 3.14159265f;

// soft clouds 0..255, 256 x 256, wrapping at the edges (value noise: three random grids scaled up smoothly, made once)
const uint8_t* fogNoise() {
    static std::vector<uint8_t> tex;
    if (!tex.empty()) return tex.data();
    constexpr int N = 256;
    std::vector<float> acc(size_t(N * N), 0.f);
    uint32_t seed = 0x9E3779B9u;
    auto rnd = [&] {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return float(seed % 10000u) / 10000.f;
    };
    float amp = 1.f, total = 0.f;
    for (int cells : {4, 9, 20}) {
        std::vector<float> grid(size_t(cells * cells));
        for (float& v : grid) v = rnd();
        const float step = float(N) / float(cells);
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                const float gx = float(x) / step, gy = float(y) / step;
                const int x0 = int(gx), y0 = int(gy);
                float fx = gx - float(x0), fy = gy - float(y0);
                fx = fx * fx * (3.f - 2.f * fx);
                fy = fy * fy * (3.f - 2.f * fy);
                auto at = [&](int i, int j) { return grid[size_t(((j % cells) * cells) + (i % cells))]; };
                const float a = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * fx;
                const float b = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * fx;
                acc[size_t(y * N + x)] += amp * (a + (b - a) * fy);
            }
        total += amp;
        amp *= 0.55f;
    }
    float lo = 1e9f, hi = -1e9f;
    for (float& v : acc) {
        v /= total;
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    tex.resize(size_t(N * N));
    for (size_t i = 0; i < acc.size(); ++i) tex[i] = uint8_t(std::min(255.f, (acc[i] - lo) / (hi - lo + 1e-6f) * 255.f));
    return tex.data();
}

// the mist's colour by tileset (the mock-up: cold blue-grey; violet under Voidfall's skies)
uint32_t fogColour() { return retro::hd() ? rgb(104, 86, 132) : rgb(92, 104, 132); }
uint32_t edgeColour() { return retro::hd() ? rgb(150, 200, 255) : rgb(120, 210, 255); }

void corners(float cx, float cy, float s, float* xs, float* ys) {
    for (int i = 0; i < 6; ++i) {
        const float a = kPi / 3.f * float(i);
        xs[i] = cx + s * std::cos(a);
        ys[i] = cy + s * std::sin(a);
    }
}
}  // namespace

// The rows of a flat-topped hex in real pixels: centre (rx, ry), corner radius R; clipped to `clip`.
template <class F>
static void hexRows(float rx, float ry, float R, Rect clip, F&& row) {
    const float h = R * 0.8660254f;
    const int y0 = std::max(clip.y, int(std::ceil(ry - h))), y1 = std::min(clip.y + clip.h, int(std::floor(ry + h)) + 1);
    for (int y = y0; y < y1; ++y) {
        const float dy = std::fabs(float(y) + 0.5f - ry);
        const float half = R - dy * 0.57735027f;
        if (half <= 0.f) continue;
        const int x0 = std::max(clip.x, int(std::ceil(rx - half - 0.5f))), x1 = std::min(clip.x + clip.w, int(std::floor(rx + half - 0.5f)) + 1);
        if (x1 > x0) row(y, x0, x1);
    }
}

void MapView::drawFogged(Canvas& c, const Game& g, int sys, float cx, float cy, float size, uint32_t now) const {
    const fog::View& f = *fog_;
    const bool ghost = f.remembers(sys);
    const Rect clip = c.toPx(drawArea());
    const float k = c.fx(1.f);
    const float rx = (cx + float(c.viewX())) * k, ry = cy * k, R = (size - 1.f) * k;
    uint32_t* px = c.recording() ? nullptr : c.pixels();  // (a recording canvas: islands, below)
    const int pw = c.pw();
    const int bx0 = std::max(clip.x, int(rx - R) - 1), by0 = std::max(clip.y, int(ry - R) - 1);
    const int bx1 = std::min(clip.x + clip.w, int(rx + R) + 2), by1 = std::min(clip.y + clip.h, int(ry + R) + 2);
    const int bw = bx1 - bx0, bh = by1 - by0;
    if (bw <= 0 || bh <= 0) return;
    // (0.91.4) a map recorded for the graphics card: the tile (and its ghost) drawn on small canvases of their own, the mist
    // worked on those, the result laid into the list as one island
    std::unique_ptr<Canvas> isA, isB;
    if (c.recording()) {
        dl::DrawList& l = *c.recorder();
        auto island = [&](const Game& gg) {
            const size_t start = l.cmds.size();
            drawSystem(c, gg, sys, cx, cy, size);
            std::unique_ptr<Canvas> k(new Canvas(bw, bh, c.scale(), bw, bh));
            k->clear(kTransparent);
            dl::replayRange(*k, l, start, l.cmds.size(), -bx0, -by0);
            l.cmds.resize(start);
            return k;
        };
        isA = island(g);
        if (ghost) isB = island(f.known());
        fogBuf_.assign(isA->pixels(), isA->pixels() + size_t(bw) * size_t(bh));
    }
    auto save = [&](std::vector<uint32_t>& buf) {
        buf.resize(size_t(bw) * size_t(bh));
        for (int y = 0; y < bh; ++y)
            std::copy(px + size_t(by0 + y) * size_t(pw) + size_t(bx0), px + size_t(by0 + y) * size_t(pw) + size_t(bx1), buf.begin() + size_t(y) * size_t(bw));
    };
    if (!c.recording()) {
        if (ghost) save(fogBack_);  // (what was under the tile: the nexus's tile lets its warp show through)
        drawSystem(c, g, sys, cx, cy, size);  // the tile with nothing of the others' on it
        // the ghost: the same tile with the units last seen there, drawn over the same ground; where it differs from the empty
        // one is a unit
        if (ghost) {
            save(fogBuf_);
            for (int y = 0; y < bh; ++y)
                std::copy(fogBack_.begin() + size_t(y) * size_t(bw), fogBack_.begin() + size_t(y + 1) * size_t(bw), px + size_t(by0 + y) * size_t(pw) + size_t(bx0));
            drawSystem(c, f.known(), sys, cx, cy, size);
        }
    }
    // the pixels the mist goes over: the canvas's own, or the island's (whose top left is (bx0, by0))
    uint32_t* mp = px;
    int mpw = pw, mox = 0, moy = 0;
    if (c.recording()) {
        Canvas& top = ghost ? *isB : *isA;
        mp = top.pixels();
        mpw = bw;
        mox = bx0;
        moy = by0;
    }
    // the mist: under it the tile darker and greyer, clouds of the fog's colour drifting over (two layers, crossing slowly)
    const uint8_t* noise = fogNoise();
    const uint32_t fc = fogColour();
    int addR[256], addG[256], addB[256];
    {
        static int lut[256] = {-1};
        if (lut[0] < 0)
            for (int n = 0; n < 256; ++n) {
                const float u = float(n) / 255.f;
                lut[n] = int((0.08f + 0.55f * u * std::sqrt(u)) * 256.f);  // (the mock-up: 0.08 + 0.55 n^1.5)
            }
        for (int n = 0; n < 256; ++n) {
            addR[n] = int((fc >> 16) & 255) * lut[n] >> 8;
            addG[n] = int((fc >> 8) & 255) * lut[n] >> 8;
            addB[n] = int(fc & 255) * lut[n] >> 8;
        }
    }
    // noise coordinates in game units (the same clouds at every picture size), 16.16 fixed point
    const float inv = 1.f / k;
    const float t = float(now % 2000000u) * 0.001f;
    const int32_t du1 = int32_t(inv * 65536.f), du2 = int32_t(inv * 0.62f * 65536.f);
    const float ox1 = t * 3.1f, oy1 = t * 1.3f, ox2 = -t * 2.2f + 97.f, oy2 = t * 1.9f + 41.f;
    hexRows(rx, ry, R, clip, [&](int y, int x0, int x1) {
        uint32_t* row = mp + size_t(y - moy) * size_t(mpw) - size_t(mox);
        const float gy = float(y) * inv;
        const int v1 = int(gy + oy1) & 255, v2 = int(gy * 0.62f + oy2) & 255;
        const uint8_t* n1 = noise + size_t(v1) * 256u;
        const uint8_t* n2 = noise + size_t(v2) * 256u;
        int32_t u1 = int32_t((float(x0) * inv + ox1) * 65536.f), u2 = int32_t((float(x0) * inv * 0.62f + ox2) * 65536.f);
        const uint32_t* before = ghost ? fogBuf_.data() + size_t(y - by0) * size_t(bw) - size_t(bx0) : nullptr;
        for (int x = x0; x < x1; ++x, u1 += du1, u2 += du2) {
            const uint32_t now = row[x];
            const uint32_t base = before ? before[x] : now;
            const int r = int((base >> 16) & 255), gg = int((base >> 8) & 255), b = int(base & 255);
            const int grey = (r + gg + b) * 85 >> 8;
            const int n = (n1[(u1 >> 16) & 255] + n2[(u2 >> 16) & 255]) >> 1;
            // under = p * 0.55 + grey * 0.45, then * 0.46 (a touch lighter than the mock-up's 0.42: the planets stay readable)
            int orr = (r * 65 + grey * 53) >> 8, og = (gg * 65 + grey * 53) >> 8, ob = (b * 65 + grey * 53) >> 8;
            orr += addR[n];
            og += addG[n];
            ob += addB[n];
            if (before && now != base) {  // a unit last seen here: faded and cold over the mist
                const int nr = int((now >> 16) & 255), ng = int((now >> 8) & 255), nb = int(now & 255);
                const int diff = std::abs(nr - r) + std::abs(ng - gg) + std::abs(nb - b);
                if (diff > 24) {
                    const int a = std::min(256, (diff - 24) * 6) * 158 >> 8;  // up to 0.62
                    const int ng2 = (nr + ng + nb) * 85 >> 8;
                    const int cr = std::min(255, ng2 * 200 >> 8), cg = std::min(255, ng2 * 230 >> 8), cb = std::min(255, ng2 * 294 >> 8);
                    orr += (cr - orr) * a >> 8;
                    og += (cg - og) * a >> 8;
                    ob += (cb - ob) * a >> 8;
                }
            }
            row[x] = rgb(std::min(255, orr), std::min(255, og), std::min(255, ob));
        }
    });
    if (c.recording()) {
        const int cl[4] = {bx0, by0, bx1, by1};
        dl::addIsland(*c.recorder(), ghost ? *isB : *isA, bx0, by0, cl);
    }
    // when it was last seen (zoomed in far enough to read it): a small tag along the top
    if (ghost && size >= 34.f) {
        const std::string tag = (size >= 60.f ? "last seen R" : "seen R") + std::to_string(std::max(1, f.lastSeen(sys)));
        const int tw = textWidth(FONT_XS, tag);
        const int tx = int(cx) - tw / 2 - 3, ty = int(cy - size * 0.83f) + 1;
        c.fillRoundRect(tx, ty, tw + 6, FONT_XS.lineHeight, 4, rgb(8, 12, 22), 200);
        c.frameRoundRect(tx, ty, tw + 6, FONT_XS.lineHeight, 4, rgb(200, 220, 255), 1, 110);
        drawText(c, FONT_XS, tx + 3, ty, tag, rgb(190, 208, 240));
    }
}

// Where sight ends: a faint line on the fog's side of each edge between a system in sight and one out of it.
void MapView::drawFogEdges(Canvas& c, const Game& g, float ox, float oy, float size, uint32_t now) const {
    (void)now;
    const fog::View& f = *fog_;
    constexpr int R = 8, N = 2 * R + 1;
    std::vector<int> at(size_t(N * N), -1);
    auto idx = [&](Hex h) { return h.q < -R || h.q > R || h.r < -R || h.r > R ? -1 : (h.q + R) * N + (h.r + R); };
    for (size_t i = 0; i < g.systems.size(); ++i)
        if (!g.systems[i].offBoard)
            if (const int k = idx(g.systems[i].pos); k >= 0) at[size_t(k)] = int(i);
    const Rect area = drawArea();
    const uint32_t ec = edgeColour();
    for (size_t i = 0; i < g.systems.size(); ++i) {
        const SystemState& sy = g.systems[i];
        if (sy.offBoard || sy.isHyperlane() || f.sees(int(i))) continue;
        float x, y;
        hexToPixel(sy.pos, size, x, y);
        x += ox;
        y += oy;
        if (x + size < area.x || x - size > area.x + area.w || y + size < area.y || y - size > area.y + area.h) continue;
        float xs[6], ys[6], xi[6], yi[6];
        corners(x, y, size - 2.f, xs, ys);
        corners(x, y, size - 5.f, xi, yi);
        for (int e = 0; e < 6; ++e) {
            const int k = idx(hexNeighbor(sy.pos, (e + 2) % 6));
            const int nb = k >= 0 ? at[size_t(k)] : -1;
            if (nb < 0 || g.systems[size_t(nb)].isHyperlane() || !f.sees(nb)) continue;
            // (as thin quads: a polygon is filled row by row; Canvas::line tests every pixel of its box)
            const int e1 = (e + 1) % 6;
            const float w = std::max(1.2f, size * 0.03f);
            float qx[4] = {xs[e], xs[e1], xi[e1], xi[e]}, qy[4] = {ys[e], ys[e1], yi[e1], yi[e]};
            c.fillPolygon(qx, qy, 4, ec, 34);  // a soft band on the fog's side
            const float kx = (xi[e] - xs[e]) / 3.f * w, ky = (yi[e] - ys[e]) / 3.f * w, kx1 = (xi[e1] - xs[e1]) / 3.f * w, ky1 = (yi[e1] - ys[e1]) / 3.f * w;
            float lx[4] = {xs[e], xs[e1], xs[e1] + kx1, xs[e] + kx}, ly[4] = {ys[e], ys[e1], ys[e1] + ky1, ys[e] + ky};
            c.fillPolygon(lx, ly, 4, ec, 120);  // the line itself
        }
    }
}
