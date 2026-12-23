// The Vuil'raith Dimensional Tear token (tear.h): draft D "Reaching Dark" of the 2026-12-13 drafts.
#include "ui/tear.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tear {
namespace {
constexpr float kPi = 3.14159265f;
float hash(uint32_t n) {  // 0..1
    n = (n << 13) ^ n;
    return float((n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu) / 2147483647.f;
}
}  // namespace

void draw(Canvas& f, float tx, float ty, float r, uint32_t now, int look, bool flat) {
    const float t = float(now % 3600000u) * 0.001f;
    const bool hate = look == 1, wire = look == 2;
    // the hole: jagged, black, its edges burning
    const int n = 22;
    float xs[n], ys[n];
    for (int i = 0; i < n; ++i) {
        const float a = float(i) / float(n) * 2.f * kPi, j = (i % 2 ? 0.86f : 1.04f) + 0.12f * hash(uint32_t(i) * 11u);
        const float rr = r * j * (1.f + 0.04f * std::sin(t * 1.3f + float(i)));
        xs[i] = tx + std::cos(a) * rr * 1.18f;
        ys[i] = ty + std::sin(a) * rr * 0.9f;
    }
    const uint32_t burn = hate ? rgb(220, 30, 20) : wire ? rgb(255, 40, 200) : rgb(255, 60, 120);
    const uint32_t lip = hate ? rgb(255, 150, 110) : wire ? rgb(255, 170, 240) : rgb(255, 150, 190);
    f.fillCircle(tx, ty, r * 1.45f, hate ? rgb(140, 10, 10) : wire ? rgb(150, 10, 130) : rgb(160, 20, 70), 45);
    if (!flat)
        for (int i = 0; i < n; ++i) f.line(xs[i], ys[i], xs[(i + 1) % n], ys[(i + 1) % n], burn, std::max(1.2f, r * 0.14f), 90);
    f.fillPolygon(xs, ys, n, rgb(3, 0, 4), 250);
    for (int i = 0; i < n; ++i) f.line(xs[i], ys[i], xs[(i + 1) % n], ys[(i + 1) % n], lip, std::max(0.7f, r * 0.03f), flat ? 170 : 200);
    // the tentacles: tubes along curling spines, reaching out from under the planet and drawing back
    const uint32_t outline = hate ? rgb(6, 0, 0) : wire ? rgb(30, 0, 30) : rgb(20, 4, 16);
    const uint32_t flesh = hate ? rgb(104, 18, 18) : wire ? rgb(120, 10, 100) : rgb(122, 118, 162);
    const uint32_t lit = hate ? rgb(158, 42, 34) : wire ? rgb(220, 50, 190) : rgb(188, 186, 228);
    const uint32_t shine = hate ? rgb(220, 96, 76) : wire ? rgb(255, 170, 240) : rgb(242, 240, 255);
    const uint32_t sucker = hate ? rgb(40, 0, 0) : wire ? rgb(255, 90, 230) : rgb(140, 40, 84);
    for (int k = 0; k < 6; ++k) {
        const float dir = k % 2 ? 1.f : -1.f;
        const float reach = 0.6f + 0.4f * (0.5f + 0.5f * std::sin(t * 0.55f + float(k) * 1.9f));
        const float len = r * (1.25f + 0.5f * hash(uint32_t(k) * 7u)) * reach;
        const float a0 = float(k) / 6.f * 2.f * kPi + 0.4f;
        const int segsFull = std::max(12, int(len * 0.5f));
        const int segs = flat ? std::max(8, segsFull * 3 / 5) : segsFull;  // (flat: fewer, longer steps - the same curl)
        const float step = float(segsFull) / float(segs);
        float x = tx + std::cos(a0) * r * 0.62f, y = ty + std::sin(a0) * r * 0.5f, a = a0;
        const float w0 = r * 0.17f;
        std::vector<float> sx, sy, sw;
        for (int sg = 0; sg <= segs; ++sg) {
            const float u = float(sg) / float(segs);
            sx.push_back(x);
            sy.push_back(y);
            sw.push_back(std::max(0.5f, w0 * (1.f - u * 0.92f)));
            a += (dir * (0.03f + 0.22f * u * u) + 0.06f * std::sin(t * 1.4f + u * 5.f + float(k))) * step;
            x += std::cos(a) * len / float(segs);
            y += std::sin(a) * len / float(segs);
        }
        auto tube = [&](float grow, uint32_t col, int alpha, float shift) {
            for (size_t i = 0; i + 1 < sx.size(); ++i) {
                const float w = sw[i] + grow;
                if (w <= 0.3f) continue;
                const float l = std::hypot(sx[i + 1] - sx[i], sy[i + 1] - sy[i]);
                const int m = std::max(1, int(l / std::max(0.6f, w * (flat ? 0.7f : 0.45f))));
                for (int jj = 0; jj < m; ++jj) {
                    const float u = float(jj) / float(m);
                    f.fillCircle(sx[i] + (sx[i + 1] - sx[i]) * u - shift * w, sy[i] + (sy[i + 1] - sy[i]) * u - shift * w, w, col,
                                 int(float(alpha) * std::min(1.f, float(i) / 3.f + 0.35f)));
                }
            }
        };
        tube(std::max(1.f, w0 * 0.25f), outline, 170, 0.f);
        tube(0.f, flesh, 235, 0.f);
        if (!flat) {
            tube(-0.4f * w0, lit, 185, 0.25f);
            tube(-0.7f * w0, shine, 120, 0.4f);
            for (size_t i = 2; i + 2 < sx.size(); i += 2)
                if (sw[i] > 1.4f) f.fillCircle(sx[i] + sw[i] * 0.45f, sy[i] + sw[i] * 0.45f, sw[i] * 0.26f, sucker, 170);
        } else
            tube(-0.45f * w0, lit, 200, 0.25f);
    }
}
}  // namespace tear
