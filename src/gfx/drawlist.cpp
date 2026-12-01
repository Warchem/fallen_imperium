#include "gfx/drawlist.h"

#include <algorithm>

#include "gfx/canvas.h"
#include "gfx/image.h"

namespace dl {

int g_keeping = 0;
namespace {
std::vector<DrawList*>& lists() {
    static std::vector<DrawList*> l;
    return l;
}
}  // namespace

DrawList::DrawList() { lists().push_back(this); }
DrawList::~DrawList() {
    clear();
    auto& l = lists();
    l.erase(std::remove(l.begin(), l.end(), this), l.end());
}

uint64_t DrawList::ownedKey(int x, int y, int w, int h, uint64_t tag) const {
    uint64_t k = 1469598103934665603ull;
    for (uint64_t v : {uint64_t(uint32_t(x)), uint64_t(uint32_t(y)), uint64_t(uint32_t(w)), uint64_t(uint32_t(h)), uint64_t(ownedCount), tag})
        k = (k ^ v) * 1099511628211ull;
    return k;
}
uint64_t DrawList::nextVersion() {
    static uint64_t v = 0;
    return ++v;
}

void DrawList::clear() {
    if (!keep.empty()) --g_keeping;
    ownedCount = 0;
    tainted = false;
    cmds.clear();
    texs.clear();
    pts.clear();
    owned.clear();
    texOf.clear();
    keep.clear();
}

int DrawList::addImage(const Image& img) {
    const int i = addTex(imageTex(img));
    std::vector<int>& v = keep[img.px.data()];
    if (keep.size() == 1 && v.empty()) ++g_keeping;
    if (std::find(v.begin(), v.end(), i) == v.end()) v.push_back(i);
    return i;
}

void imageGoing(const Image& img) {
    for (DrawList* l : lists()) {
        auto it = l->keep.find(img.px.data());
        if (it == l->keep.end()) continue;
        l->owned.emplace_back(img.px.begin(), img.px.end());
        for (int i : it->second) l->texs[size_t(i)].data = l->owned.back().data();
        l->keep.erase(it);
        if (l->keep.empty()) --g_keeping;
    }
}

int DrawList::addTex(const Tex& t) {
    auto it = texOf.find(t.key);
    if (it != texOf.end() && texs[size_t(it->second)].version == t.version) return it->second;
    texs.push_back(t);
    const int i = int(texs.size()) - 1;
    texOf[t.key] = i;
    return i;
}

namespace {
inline uint64_t mixIn(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }
}  // namespace

Tex imageTex(const Image& img) {
    Tex t;
    uint64_t k = 1469598103934665603ull;
    k = mixIn(k, uint64_t(uintptr_t(&img)));
    k = mixIn(k, uint64_t(uintptr_t(img.px.data())));
    k = mixIn(k, uint64_t(img.w) << 32 | uint64_t(uint32_t(img.h)));
    t.key = k;
    // the version: a sample of the pixels (a picture made again in the same place shows the new one)
    uint64_t v = mixIn(1469598103934665603ull, img.px.size());
    const size_t n = img.px.size();
    for (size_t i = 0; i < 61 && n; ++i) v = mixIn(v, img.px[(i * 2654435761u + i * i * 97u) % n]);
    t.version = v;
    t.w = img.w;
    t.h = img.h;
    t.stride = img.w;
    t.fmt = Tex::Argb;
    t.data = img.px.data();
    return t;
}

void replay(Canvas& c, const DrawList& l) { replayRange(c, l, 0, l.cmds.size(), 0, 0); }

void composite(Canvas& out, const DrawList& l, const Canvas& picture) {
    out.clear(0);
    if (l.w == out.pw() && l.h == out.ph()) replay(out, l);
    const size_t n = std::min(size_t(out.pw()) * size_t(out.ph()), size_t(picture.pw()) * size_t(picture.ph()));
    uint32_t* d = out.pixels();
    const uint32_t* p = picture.pixels();
    for (size_t i = 0; i < n; ++i) {
        const uint32_t q = p[i], t = q >> 24;
        if (t == 0) {
            d[i] = q;
            continue;
        }
        const uint32_t m = d[i];
        uint32_t o = 0;
        for (int sh = 0; sh < 24; sh += 8) o |= std::min(255u, ((q >> sh) & 255u) + (((m >> sh) & 255u) * t + 127u) / 255u) << sh;
        d[i] = o;
    }
}

namespace {
// a piece moved by (dx, dy)
Cmd shifted(const Cmd& in, int dx, int dy) {
    Cmd k = in;
    const float fx = float(dx), fy = float(dy);
    k.clip[0] += dx, k.clip[2] += dx, k.clip[1] += dy, k.clip[3] += dy;
    switch (k.op) {
        case Op::Fill:
        case Op::Gradient:
            k.i[0] += dx, k.i[2] += dx, k.i[1] += dy, k.i[3] += dy;
            break;
        case Op::RoundFill:
        case Op::RoundFrame:
        case Op::Pixel:
        case Op::Blit:
        case Op::Glyph:
        case Op::Copy:
        case Op::Island:
        case Op::Scaled:
        case Op::Stretch:
            k.i[0] += dx, k.i[1] += dy;
            break;
        case Op::Line:
            k.f[0] += fx, k.f[2] += fx, k.f[1] += fy, k.f[3] += fy;
            break;
        case Op::Circle:
        case Op::Ring:
        case Op::Art:
        case Op::Light:
            k.f[0] += fx, k.f[1] += fy;
            break;
        case Op::Masked:
            k.i[0] += dx, k.i[1] += dy, k.i[2] += dx, k.i[3] += dy;
            k.f[0] += fx, k.f[1] += fy;
            break;
        case Op::Polygon:
            break;  // (its points: moved where it is drawn)
        case Op::LayerBegin:
        case Op::LayerEnd:
            k.i[0] += dx, k.i[2] += dx, k.i[1] += dy, k.i[3] += dy;
            k.f[0] += fx, k.f[1] += fy;
            break;
    }
    return k;
}
}  // namespace

void addIsland(DrawList& l, const Canvas& island, int x, int y, const int clip[4]) {
    l.owned.emplace_back(island.pixels(), island.pixels() + size_t(island.pw()) * size_t(island.ph()));
    Tex t;
    t.key = l.ownedKey(x, y, island.pw(), island.ph(), 0x6973);
    t.version = DrawList::nextVersion();
    ++l.ownedCount;
    t.w = t.stride = island.pw();
    t.h = island.ph();
    t.fmt = Tex::Trgb;
    t.data = l.owned.back().data();
    l.cmds.emplace_back();
    Cmd& k = l.cmds.back();
    k.op = Op::Island;
    for (int q = 0; q < 4; ++q) k.clip[q] = clip[q];
    k.tex = l.addTex(t);
    k.i[0] = x;
    k.i[1] = y;
}

void replayRange(Canvas& c, const DrawList& l, size_t from, size_t to, int dx, int dy) {
    const int saved[4] = {c.cx0_, c.cy0_, c.cx1_, c.cy1_};
    std::vector<float> xs, ys;
    struct Under {  // what was under an open layer (put back outside its hex)
        int x0, y0, x1, y1;
        std::vector<uint32_t> px;
    };
    std::vector<Under> under;
    for (size_t idx = from; idx < to && idx < l.cmds.size(); ++idx) {
        const Cmd k = dx || dy ? shifted(l.cmds[idx], dx, dy) : l.cmds[idx];
        c.cx0_ = std::max(0, k.clip[0]);
        c.cy0_ = std::max(0, k.clip[1]);
        c.cx1_ = std::min(c.pw_, k.clip[2]);
        c.cy1_ = std::min(c.ph_, k.clip[3]);
        if (k.op == Op::LayerBegin) {  // (whatever the clip: its end must find it)
            Under u;
            u.x0 = std::max(0, k.i[0]), u.y0 = std::max(0, k.i[1]), u.x1 = std::min(c.pw_, k.i[2]), u.y1 = std::min(c.ph_, k.i[3]);
            if (k.mode == 1 && u.x1 > u.x0 && u.y1 > u.y0) {  // (a picture of its own: what is under it comes back outside its cut)
                u.px.resize(size_t(u.x1 - u.x0) * size_t(u.y1 - u.y0));
                for (int y = u.y0; y < u.y1; ++y)
                    std::copy(c.px_.data() + size_t(y) * size_t(c.pw_) + size_t(u.x0), c.px_.data() + size_t(y) * size_t(c.pw_) + size_t(u.x1),
                              u.px.begin() + long(size_t(y - u.y0) * size_t(u.x1 - u.x0)));
            }
            under.push_back(std::move(u));
            continue;
        }
        if (k.op == Op::LayerEnd) {
            if (k.cpu) k.cpu(c, k);  // the effect, in place
            if (!under.empty()) {
                const Under& u = under.back();
                if (k.i[4] && !u.px.empty()) {  // outside the hex: what was there before (space_battle.cpp's restore)
                    const float pcx = k.f[0], pcy = k.f[1], pR = k.f[2];
                    const int W = u.x1 - u.x0;
                    for (int y = u.y0; y < u.y1; ++y) {
                        const float ddy = std::fabs(float(y) + 0.5f - pcy);
                        int xl = u.x1, xr = u.x1;
                        if (ddy <= pR * 1.7320508f / 2.f) {
                            const float half = pR - ddy / 1.7320508f;
                            xl = std::max(u.x0, int(pcx - half));
                            xr = std::min(u.x1, int(pcx + half));
                        }
                        uint32_t* line = c.px_.data() + size_t(y) * size_t(c.pw_);
                        const uint32_t* sv = u.px.data() + size_t(y - u.y0) * size_t(W);
                        if (xl > u.x0) std::copy(sv, sv + (xl - u.x0), line + u.x0);
                        if (xr < u.x1 && xr >= u.x0) std::copy(sv + (xr - u.x0), sv + W, line + xr);
                        else if (xl >= u.x1) std::copy(sv, sv + W, line + u.x0);
                    }
                }
                under.pop_back();
            }
            continue;
        }
        if (c.cx1_ <= c.cx0_ || c.cy1_ <= c.cy0_) continue;
        switch (k.op) {
            case Op::Fill:
                if (k.alpha > 255) {  // (clear: as it is)
                    std::fill(c.px_.begin(), c.px_.end(), k.color);
                    break;
                }
                c.pxFillRect(k.i[0], k.i[1], k.i[2], k.i[3], k.color, k.alpha);
                break;
            case Op::Gradient: {
                const int ph = k.i[3] - k.i[1];
                for (int j = 0; j < ph; ++j) {
                    const int a = ph > 1 ? (j * 255) / (ph - 1) : 0;
                    c.pxSpan(k.i[0], k.i[2], k.i[1] + j, mix(k.color, k.color2, a), 255);
                }
                break;
            }
            case Op::RoundFill: c.pxRoundRect(k.i[0], k.i[1], k.i[2], k.i[3], k.i[4], k.color, k.alpha); break;
            case Op::RoundFrame: c.pxFrameRoundRect(k.i[0], k.i[1], k.i[2], k.i[3], k.i[4], k.i[5], k.color, k.alpha); break;
            case Op::Line: c.pxLine(k.f[0], k.f[1], k.f[2], k.f[3], k.color, k.f[4], k.alpha); break;
            case Op::Circle: c.pxCircle(k.f[0], k.f[1], k.f[2], k.color, k.alpha); break;
            case Op::Light: c.pxLight(k.f[0], k.f[1], k.f[2], k.color, k.i[0], k.i[1], k.i[2]); break;  // (0.91.8)
            case Op::Ring: c.pxRing(k.f[0], k.f[1], k.f[2], k.f[3], k.color, k.alpha); break;
            case Op::Polygon: {
                xs.resize(size_t(k.i[1]));
                ys.resize(size_t(k.i[1]));
                for (int i = 0; i < k.i[1]; ++i) {
                    xs[size_t(i)] = l.pts[size_t(k.i[0] + 2 * i)] + float(dx);
                    ys[size_t(i)] = l.pts[size_t(k.i[0] + 2 * i + 1)] + float(dy);
                }
                c.pxPolygon(xs.data(), ys.data(), k.i[1], k.color, k.alpha);
                break;
            }
            case Op::Pixel: c.pxPixel(k.i[0], k.i[1], k.color, k.alpha); break;
            case Op::Blit: {  // (from the list's own record of the picture: the Image may have moved since)
                const Tex& t = l.texs[size_t(k.tex)];
                const uint32_t* px = static_cast<const uint32_t*>(t.data);
                if (k.mode == 0) c.pxBlitPx(px, t.w, t.h, k.i[0], k.i[1], k.alpha);
                else if (k.mode == 1) c.pxBlitTintPx(px, t.w, t.h, k.i[0], k.i[1], k.color, k.alpha);
                else c.pxBlitShadePx(px, t.w, t.h, k.i[0], k.i[1], k.color, k.alpha, k.mode == 3);
                break;
            }
            case Op::Glyph: {
                const Tex& t = l.texs[size_t(k.tex)];
                const uint8_t* bits = static_cast<const uint8_t*>(t.data);
                for (int j = 0; j < t.h; ++j)
                    for (int q = 0; q < t.w; ++q) {
                        const int a = bits[size_t(j) * size_t(t.stride) + size_t(q)];
                        if (a) c.pxPixel(k.i[0] + q, k.i[1] + j, k.color, k.alpha >= 255 ? a : (a * k.alpha) / 255);
                    }
                break;
            }
            case Op::Art:
            case Op::Masked:
            case Op::Scaled:
                if (k.cpu) k.cpu(c, k);
                break;
            case Op::Stretch: {
                const Tex& t = l.texs[size_t(k.tex)];
                c.pxStretchPx(static_cast<const uint32_t*>(t.data), t.w, t.h, k.i[0], k.i[1], k.i[2], k.i[3], k.i[4], k.alpha, k.mode, k.f[0], k.f[1]);
                break;
            }
            case Op::Copy: {
                const Tex& t = l.texs[size_t(k.tex)];
                const uint32_t* px = static_cast<const uint32_t*>(t.data);
                const int x0 = std::max(c.cx0_, k.i[0]), x1 = std::min(c.cx1_, k.i[0] + t.w);
                const int y0 = std::max(c.cy0_, k.i[1]), y1 = std::min(c.cy1_, k.i[1] + t.h);
                for (int y = y0; y < y1; ++y) {
                    const uint32_t* s = px + size_t(y - k.i[1]) * size_t(t.stride) + size_t(x0 - k.i[0]);
                    uint32_t* d = c.px_.data() + size_t(y) * size_t(c.pw_) + size_t(x0);
                    if (k.alpha >= 255) std::copy(s, s + (x1 - x0), d);
                    else  // (0.91.5: faded in - each byte mixed, the transparency too, as the scene does it)
                        for (int x = x0; x < x1; ++x, ++s, ++d) *d = mix(*d, *s, k.alpha);
                }
                break;
            }
            case Op::LayerBegin:
            case Op::LayerEnd:
                break;  // (above)
            case Op::Island: {  // over: each channel (the transparency too) + what is under it x transparency
                const Tex& t = l.texs[size_t(k.tex)];
                const uint32_t* px = static_cast<const uint32_t*>(t.data);
                const int x0 = std::max(c.cx0_, k.i[0]), x1 = std::min(c.cx1_, k.i[0] + t.w);
                const int y0 = std::max(c.cy0_, k.i[1]), y1 = std::min(c.cy1_, k.i[1] + t.h);
                for (int y = y0; y < y1; ++y) {
                    const uint32_t* s = px + size_t(y - k.i[1]) * size_t(t.stride) + size_t(x0 - k.i[0]);
                    uint32_t* d = c.px_.data() + size_t(y) * size_t(c.pw_) + size_t(x0);
                    for (int x = x0; x < x1; ++x, ++s, ++d) {
                        const uint32_t p = *s, tt = p >> 24;
                        if (tt == 0) *d = p;
                        else if (tt < 255) {
                            const uint32_t q = *d;
                            uint32_t o = 0;
                            for (int sh = 0; sh < 32; sh += 8) {
                                const uint32_t v = ((p >> sh) & 255u) * (sh == 24 ? 0u : 1u) + (((q >> sh) & 255u) * tt + 127u) / 255u;
                                o |= std::min(v, 255u) << sh;
                            }
                            *d = o;
                        }
                    }
                }
                break;
            }
        }
    }
    c.cx0_ = saved[0], c.cy0_ = saved[1], c.cx1_ = saved[2], c.cy1_ = saved[3];
}

}  // namespace dl
