// The trailer (0.89.90, owner 2026-11-28 12:06: "do an updated trailer for the game. Be creative and have fun with it" - his
// "Cohort" track from 1:30 to 2:50 in it, 2:25 - 2:40 under the space and ground combat; it opens on black, no music: the
// Empyrean at the bottom with a text box and its voice, "The Imperium of this galaxy has fallen.", a pause, a second line
// (12:12: "make your own text for the second line"), then the music, the title and the Retrowave backdrop).
//
// Every shot is drawn by the game's own code, frame by frame, at 1920 x 1080 and 30 frames a second, and piped into ffmpeg -
// one file per shot (OUTDIR/shot_NN.mp4) - the sound is mixed afterwards (tools: scratchpad trailer/). Test only:
//   TI4_UITEST_ONLY=trailer TI4_SCALE=2.25 TI4_SCREENW=854 TI4_VOIDFALL_PC=1 ti4 --uitest OUTDIR
//   TI4_TRAILER_SHOTS=0,3,7   only those shots
//   TI4_TRAILER_STILLS=12.5,30 those moments (trailer seconds) as OUTDIR/still_<ms>.ppm instead of video
// The music edit it is timed to: the track's opening (0.40 - 18.546 s: a boom, then a bar of hits every 2 s) and, from its
// crash at 1:22.52, the rest of the track to its end; the boom lands at kBoom, the crash at kA1.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "engine/deal.h"
#include "engine/engine.h"
#include "engine/map.h"
#include "engine/personality.h"
#include "engine/query.h"
#include "engine/tf.h"
#include "game/fog.h"
#include "core/input.h"
#include "galaxy/hex.h"
#include "gfx/canvas.h"
#include "gfx/image_cache.h"
#include "gfx/font.h"
#include "platform/platform.h"
#include "ui/codec.h"
#include "ui/combat_talk.h"
#include "ui/decision_ui.h"
#include "ui/fracture_ripple.h"
#include "ui/ground_battle.h"
#include "ui/icons.h"
#include "ui/map_view.h"
#include "ui/pcolors.h"
#include "ui/retro.h"
#include "ui/space_battle.h"
#include "ui/speech.h"
#include "ui/tf_cards.h"
#include "ui/theme.h"
#include "ui/title_bg.h"
#include "ui/title_war.h"
#include "ui/warsun_scene.h"
#include "ui/widgets.h"

void drawTitleOpeningName(Canvas& c, int t);  // app/scene_title.cpp

namespace {

using namespace ti;

constexpr int kFps = 30;
// the music's moments on the trailer's clock (seconds)
constexpr double kBoom = 11.504;  // the track's first note (0.484 s): the opening boom
constexpr double kA1 = 29.566;    // the crash at 1:22.52 - the galaxy
constexpr double kA2 = 45.600;    // 1:38.55 - the quieter stretch: diplomacy
constexpr double kB = 61.590;     // the crash at 1:54.54
constexpr double kC = 77.488;     // the crash at 2:10.44
constexpr double kD = 93.514;     // the crash at 2:26.47 - the combat (the owner's 2:25 - 2:40)
constexpr double kEnd = 109.460;  // the last hit at 2:42.41
constexpr double kLast = 117.90;  // the track has rung out

// ------------------------------------------------------------------ small helpers
float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
float smooth(float v) {
    v = clamp01(v);
    return v * v * (3.f - 2.f * v);
}
float easeOut(float v) {
    v = clamp01(v);
    return 1.f - (1.f - v) * (1.f - v) * (1.f - v);
}
float easeIn(float v) {
    v = clamp01(v);
    return v * v * v;
}
// 0 .. 1 .. 0: in over `in` seconds from a, out over `out` seconds to b
float window(double t, double a, double b, double in = 0.25, double out = 0.35) {
    if (t <= a || t >= b) return 0.f;
    return float(std::min(1.0, std::min((t - a) / in, (b - t) / out)));
}

// The frame's pixels, as a whole: darken toward black, wash toward white, split the colours (a glitch)
void fadeBlack(Canvas& c, float a) {
    if (a <= 0.f) return;
    const int k = int((1.f - clamp01(a)) * 256.f);
    uint32_t* p = c.pixels();
    for (int i = 0, n = c.pw() * c.ph(); i < n; ++i) {
        const uint32_t v = p[i];
        p[i] = (((v >> 16 & 255) * k >> 8) << 16) | (((v >> 8 & 255) * k >> 8) << 8) | ((v & 255) * k >> 8);
    }
}
void washWhite(Canvas& c, float a, uint32_t col = 0xFFFFFF) {
    if (a <= 0.f) return;
    const int k = int(clamp01(a) * 256.f);
    const int cr = int(col >> 16 & 255), cg = int(col >> 8 & 255), cb = int(col & 255);
    uint32_t* p = c.pixels();
    for (int i = 0, n = c.pw() * c.ph(); i < n; ++i) {
        const uint32_t v = p[i];
        const int r = int(v >> 16 & 255), g = int(v >> 8 & 255), b = int(v & 255);
        p[i] = uint32_t((r + ((cr - r) * k >> 8)) << 16 | (g + ((cg - g) * k >> 8)) << 8 | (b + ((cb - b) * k >> 8)));
    }
}
void splitColours(Canvas& c, int shift) {
    if (shift <= 0) return;
    const int w = c.pw(), h = c.ph();
    std::vector<uint32_t> src(c.pixels(), c.pixels() + size_t(w) * size_t(h));
    uint32_t* p = c.pixels();
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int xr = std::min(w - 1, x + shift), xb = std::max(0, x - shift);
            p[y * w + x] = (src[size_t(y * w + xr)] & 0xFF0000) | (src[size_t(y * w + x)] & 0x00FF00) | (src[size_t(y * w + xb)] & 0x0000FF);
        }
}
// The frame enlarged k times round (cx, cy) (real pixels), bilinear - a camera pushing in
void zoomFrame(Canvas& c, float k, float cx, float cy) {
    if (k <= 1.001f) return;
    const int w = c.pw(), h = c.ph();
    std::vector<uint32_t> src(c.pixels(), c.pixels() + size_t(w) * size_t(h));
    uint32_t* p = c.pixels();
    for (int y = 0; y < h; ++y) {
        const float sy = cy + (float(y) - cy) / k;
        const int y0 = std::max(0, std::min(h - 2, int(sy)));
        const float fy = clamp01(sy - float(y0));
        for (int x = 0; x < w; ++x) {
            const float sx = cx + (float(x) - cx) / k;
            const int x0 = std::max(0, std::min(w - 2, int(sx)));
            const float fx = clamp01(sx - float(x0));
            const uint32_t a = src[size_t(y0 * w + x0)], b = src[size_t(y0 * w + x0 + 1)], cc = src[size_t((y0 + 1) * w + x0)],
                           d = src[size_t((y0 + 1) * w + x0 + 1)];
            uint32_t out = 0;
            for (int sh = 0; sh <= 16; sh += 8) {
                const float top = float(a >> sh & 255) * (1.f - fx) + float(b >> sh & 255) * fx;
                const float bot = float(cc >> sh & 255) * (1.f - fx) + float(d >> sh & 255) * fx;
                out |= uint32_t(top * (1.f - fy) + bot * fy + 0.5f) << sh;
            }
            p[y * w + x] = out;
        }
    }
}
// A soft dark edge round the frame
void vignette(Canvas& c, float strength) {
    static std::vector<uint8_t> mask;
    const int w = c.pw(), h = c.ph();
    if (mask.size() != size_t(w) * size_t(h)) {
        mask.resize(size_t(w) * size_t(h));
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const float dx = (float(x) - w / 2.f) / (w / 2.f), dy = (float(y) - h / 2.f) / (h / 2.f);
                const float d = std::sqrt(dx * dx * 0.8f + dy * dy * 0.9f);
                mask[size_t(y * w + x)] = uint8_t(255.f * clamp01((d - 0.62f) / 0.75f));
            }
    }
    uint32_t* p = c.pixels();
    for (int i = 0, n = w * h; i < n; ++i) {
        const int k = 256 - int(float(mask[size_t(i)]) * strength);
        const uint32_t v = p[i];
        p[i] = (((v >> 16 & 255) * uint32_t(k) >> 8) << 16) | (((v >> 8 & 255) * uint32_t(k) >> 8) << 8) | ((v & 255) * uint32_t(k) >> 8);
    }
}

// Text k times the font's size: drawn white on black on a canvas k times as sharp, then laid onto the frame in `col` (its
// brightness is the coverage), with a soft glow under it. (cx, y): the middle of the line's top, in game units. letter: extra
// space between letters (units of the big text).
void bigText(Canvas& c, const FontData& f, float cx, float y, const std::string& s, float k, uint32_t col, int alpha, uint32_t glow = 0,
             int letter = 0, float glowK = 1.6f) {
    if (alpha <= 0 || s.empty()) return;
    const float sc = c.fx(1.f) * k;
    int tw = 0;
    std::vector<int> xs;
    for (size_t i = 0; i < s.size();) {  // letter by letter (UTF-8 aware) when spaced
        size_t n = 1;
        const unsigned char ch = (unsigned char)s[i];
        if (ch >= 0xF0) n = 4;
        else if (ch >= 0xE0) n = 3;
        else if (ch >= 0xC0) n = 2;
        xs.push_back(tw);
        tw += textWidth(f, s.substr(i, n)) + letter;
        i += n;
    }
    tw -= letter;
    const int pad = 6;
    const int uw = tw + 2 * pad, uh = f.lineHeight + 2 * pad;
    Canvas t(uw, uh, sc);
    t.fillRect(0, 0, uw, uh, rgb(0, 0, 0));
    if (letter == 0) drawText(t, f, pad, pad, s, rgb(255, 255, 255));
    else {
        size_t li = 0;
        for (size_t i = 0; i < s.size(); ++li) {
            size_t n = 1;
            const unsigned char ch = (unsigned char)s[i];
            if (ch >= 0xF0) n = 4;
            else if (ch >= 0xE0) n = 3;
            else if (ch >= 0xC0) n = 2;
            drawText(t, f, pad + xs[li], pad, s.substr(i, n), rgb(255, 255, 255));
            i += n;
        }
    }
    const int tw2 = t.pw(), th2 = t.ph();
    std::vector<float> cov(size_t(tw2) * size_t(th2));
    for (int i = 0; i < tw2 * th2; ++i) {
        const uint32_t v = t.pixels()[i];
        cov[size_t(i)] = float(std::max({v >> 16 & 255, v >> 8 & 255, v & 255})) / 255.f;
    }
    const int ox = int(c.fX(cx) - float(tw2) / 2.f), oy = int(c.fY(y) - float(pad) * sc);
    const int W = c.pw(), H = c.ph();
    uint32_t* p = c.pixels();
    auto blend = [&](int x, int y2, uint32_t cl, float a) {
        if (x < 0 || y2 < 0 || x >= W || y2 >= H || a <= 0.f) return;
        a = std::min(1.f, a);
        const uint32_t v = p[y2 * W + x];
        const float r = float(v >> 16 & 255) + (float(cl >> 16 & 255) - float(v >> 16 & 255)) * a;
        const float g = float(v >> 8 & 255) + (float(cl >> 8 & 255) - float(v >> 8 & 255)) * a;
        const float b = float(v & 255) + (float(cl & 255) - float(v & 255)) * a;
        p[y2 * W + x] = uint32_t(r + 0.5f) << 16 | uint32_t(g + 0.5f) << 8 | uint32_t(b + 0.5f);
    };
    const float A = float(alpha) / 255.f;
    if (glow) {  // a box-blurred copy, twice (near-gaussian)
        const int rad = std::max(2, int(sc * 2.2f));
        std::vector<float> a1(cov.size()), a2(cov.size());
        for (int y2 = 0; y2 < th2; ++y2) {
            float sum = 0;
            for (int x = -rad; x <= rad; ++x) sum += x >= 0 && x < tw2 ? cov[size_t(y2 * tw2 + x)] : 0.f;
            for (int x = 0; x < tw2; ++x) {
                a1[size_t(y2 * tw2 + x)] = sum / float(2 * rad + 1);
                const int xo = x - rad, xi = x + rad + 1;
                if (xo >= 0) sum -= cov[size_t(y2 * tw2 + xo)];
                if (xi < tw2) sum += cov[size_t(y2 * tw2 + xi)];
            }
        }
        for (int x = 0; x < tw2; ++x) {
            float sum = 0;
            for (int y2 = -rad; y2 <= rad; ++y2) sum += y2 >= 0 && y2 < th2 ? a1[size_t(y2 * tw2 + x)] : 0.f;
            for (int y2 = 0; y2 < th2; ++y2) {
                a2[size_t(y2 * tw2 + x)] = sum / float(2 * rad + 1);
                const int yo = y2 - rad, yi = y2 + rad + 1;
                if (yo >= 0) sum -= a1[size_t(yo * tw2 + x)];
                if (yi < th2) sum += a1[size_t(yi * tw2 + x)];
            }
        }
        for (int y2 = 0; y2 < th2; ++y2)
            for (int x = 0; x < tw2; ++x) blend(ox + x, oy + y2, glow, a2[size_t(y2 * tw2 + x)] * glowK * A);
    }
    for (int y2 = 0; y2 < th2; ++y2)
        for (int x = 0; x < tw2; ++x) blend(ox + x, oy + y2, col, cov[size_t(y2 * tw2 + x)] * A);
}

// A trailer caption: one big word (or a few) across the middle on a dark band, gold over a magenta glow; in on `a`, out by `b`
void bigCaption(Canvas& c, double T, double a, double b, const std::string& word, float k = 2.2f, uint32_t col = 0, float yMid = 0.f) {
    const float v = window(T, a, b, 0.12, 0.3);
    if (v <= 0.f) return;
    const float y = yMid > 0.f ? yMid : 240.f;
    const float h = float(FONT_XL.lineHeight) * k;
    const int bandA = int(150.f * v);
    c.setView(0, c.fullWidth());
    for (int i = 0; i < 24; ++i) {  // the band, soft at its edges
        const float e = float(i) / 23.f;
        const int rowA = int(float(bandA) * (1.f - e * e));
        const int y0 = int(y - h * 0.15f - float(i) * 2.f), y1 = int(y + h * 0.85f + float(i) * 2.f);
        c.fillRect(0, y0, c.fullWidth(), 2, rgb(0, 0, 0), rowA / 3);
        c.fillRect(0, y1, c.fullWidth(), 2, rgb(0, 0, 0), rowA / 3);
    }
    c.fillRect(0, int(y - h * 0.15f), c.fullWidth(), int(h), rgb(0, 0, 0), bandA);
    const float grow = 1.f + 0.04f * float(T - a);  // a slow push
    const int letter = int(6.f * grow);
    bigText(c, FONT_XL, float(c.fullWidth()) / 2.f, y, word, k * grow, col ? col : rgb(255, 222, 140), int(255.f * v), rgb(255, 50, 190), letter);
}
// A smaller line in the lower third (white over a thin magenta rule)
void lowerCaption(Canvas& c, double T, double a, double b, const std::string& line, const std::string& sub = "", float yTop = 392.f) {
    const float v = window(T, a, b, 0.2, 0.35);
    if (v <= 0.f) return;
    c.setView(0, c.fullWidth());
    const int W = c.fullWidth();
    const int A = int(255.f * v);
    c.fillRect(0, int(yTop) - 10, W, 62, rgb(0, 0, 0), A * 120 / 255);
    const int rule = int(220.f * easeOut(float((T - a) / 0.6)));
    c.fillRect(W / 2 - rule, int(yTop) - 4, 2 * rule, 1, rgb(255, 80, 200), A);
    float k = 1.35f;
    {
        int lw = 0;
        for (size_t i = 0; i < line.size(); ++i)
            if ((unsigned char)line[i] < 0x80 || (unsigned char)line[i] >= 0xC0) lw += 2;
        lw += textWidth(FONT_MDB, line);
        if (float(lw) * k > float(W) * 0.92f) k = float(W) * 0.92f / float(lw);
    }
    bigText(c, FONT_MDB, float(W) / 2.f, yTop + (1.35f - k) * 8.f, line, k, rgb(248, 244, 255), A, rgb(120, 60, 255), 2, 1.2f);
    if (!sub.empty()) drawTextAligned(c, FONT_SM, 0, int(yTop) + 30, W, Align::Center, sub, rgb(190, 200, 235), A);
}
// The name of the tileset on screen, small, bottom right
void tag(Canvas& c, double T, double a, double b, const std::string& s) {
    const float v = window(T, a, b, 0.2, 0.2);
    if (v <= 0.f) return;
    c.setView(0, c.fullWidth());
    const int w = textWidth(FONT_SMB, s);
    const int x = c.fullWidth() - w - 18, y = 452;
    c.fillRoundRect(x - 8, y - 3, w + 16, 18, 4, rgb(0, 0, 0), int(150.f * v));
    c.frameRoundRect(x - 8, y - 3, w + 16, 18, 4, rgb(110, 220, 235), 1, int(200.f * v));
    drawText(c, FONT_SMB, x, y, s, rgb(170, 240, 250), int(255.f * v));
}

// ------------------------------------------------------------------ the games the shots are taken from
Answer ai(Engine& e, Rng& rng) { return aiAnswer(e.game(), e.decision(), rng); }

struct World {
    Engine galaxy;  // 8 players, Codex, round 4 - the map, the tilesets, the fog
    fog::View fog;
    bool galaxyOk = false;
    std::unique_ptr<Engine> te;  // Thunder's Edge: played until the Fracture opens
    Game teAt;
    int fractureSys = -1;
    std::string fractureText;
    bool teOk = false;
};
World& world() {
    static World w;
    return w;
}

void makeGalaxy() {
    World& w = world();
    if (w.galaxyOk) return;
    Setup s;
    s.players = 8;
    s.human = 0;
    s.autoplay = true;
    s.seed = 6161;
    s.modules = kModCodex;
    s.draft = 0;
    w.galaxy.start(s);
    Rng rng(9);
    uint64_t v = 1;
    for (int steps = 0; w.galaxy.waiting() && steps < 90000; ++steps) {
        const Game& g = w.galaxy.game();
        if (g.round >= 4 && g.phase == Phase::Action && g.activePlayer == 3) break;
        if (!w.galaxy.answer(ai(w.galaxy, rng))) break;
        w.galaxy.takeEvents();
        w.fog.refresh(w.galaxy.game(), 0, ++v);
    }
    w.galaxyOk = true;
    std::printf("trailer: galaxy round %d, %d systems\n", w.galaxy.game().round, int(w.galaxy.game().systems.size()));
}

void makeFracture() {
    World& w = world();
    if (w.teOk) return;
    for (uint32_t seed = 7001; seed < 7040 && !w.teOk; ++seed) {
        Setup s;
        s.players = 6;
        s.human = 0;
        s.autoplay = true;
        s.seed = seed;
        s.modules = kModCodex | kModThundersEdge;
        s.draft = 0;
        w.te.reset(new Engine());
        Engine& te = *w.te;
        te.start(s);
        Rng rng(seed);
        for (int steps = 0; te.waiting() && steps < 90000 && !w.teOk; ++steps) {
            if (te.game().round > 7) break;
            if (!te.answer(ai(te, rng))) break;
            for (const Event& e : te.takeEvents())
                if (e.kind == EventKind::Ability && e.label == "The Fracture") {
                    w.teOk = true;
                    w.fractureText = e.text;
                    w.fractureSys = e.system;
                }
        }
        if (w.teOk) {
            w.teAt = w.te->game();
            if (w.fractureSys < 0 || w.fractureSys >= int(w.teAt.systems.size()))
                for (size_t q = 0; q < w.teAt.systems.size(); ++q)
                    if (!std::strcmp(kSystems[w.teAt.systems[q].def].key, "fracture4")) w.fractureSys = int(q);
            std::printf("trailer: the Fracture opened (seed %u, round %d): %s\n", unsigned(seed), w.teAt.round, w.fractureText.c_str());
        }
    }
}

// A game a few rounds in for the codecs and the battles, these factions in seats 0 and 1
Game factionGame(const char* f0, const char* f1, int round = 3) {
    Engine e;
    Setup s;
    s.players = 6;
    s.human = -1;
    s.seed = 4242;
    s.draft = 0;
    s.factions = {findFaction(f0), findFaction(f1)};
    e.start(s);
    Rng rng(5);
    for (int steps = 0; e.waiting() && steps < 60000 && !(e.game().round >= round && e.game().phase == Phase::Action); ++steps)
        if (!e.answer(ai(e, rng))) break;
    return e.game();
}

uint32_t pcol(const Game& g, int p) { return pcolours::base(g.players[size_t(p)].color); }
std::string upper(std::string s) {
    for (char& ch : s) ch = char(std::toupper((unsigned char)ch));
    return s;
}

// the map's units at tile size 1 for a system
void systemXY(const Game& g, int sys, float& x, float& y) {
    if (sys < 0 || sys >= int(g.systems.size())) {
        x = y = 0.f;
        return;
    }
    hexToPixel(g.systems[size_t(sys)].pos, 1.f, x, y);
}

// ------------------------------------------------------------------ the shots
struct Ctx {
    double T = 0;   // trailer seconds
    double u = 0;   // seconds into the shot
    int frame = 0;  // frame of the shot
    uint32_t now = 0;
};
struct Shot {
    const char* name;
    double from, to;
    std::function<void(Canvas&, const Ctx&)> draw;
    int uw = 0, uh = 0;  // a canvas of its own size in game units (scaled to 1080 high), 0 = the screen's 854 x 480
};

// ---- 0. The cold open: black, no music. The Empyrean at the bottom: two lines, its voice with each.
constexpr double kOpenOn = 1.20, kLine1 = 1.95, kLine1Typed = 2.6, kBox1Out = 6.10, kLine2 = 6.95, kLine2Typed = 2.6, kClose = 10.70;
void shotColdOpen(Canvas& c, const Ctx& x) {
    static const int emp = findFaction("empyrean");
    static speech::Speech sp1, sp2;
    static bool laid = false;
    const uint32_t col = rgb(176, 120, 255);
    const int W = c.fullWidth(), H = c.height();  // (683 x 384: everything a quarter larger than on the game screen)
    const int x0 = (W - (124 + 12 + 380)) / 2, wy = H - 124 - 34;
    const Rect win{x0, wy, 124, 124}, box{x0 + 136, wy + 17, 380, 90};
    if (!laid) {
        laid = true;
        const Rect ar = codec::speechArea(box);
        sp1 = speech::layoutFit(emp, "The Imperium of this galaxy has fallen.", ar.w, ar.h, col, rgb(240, 236, 250), 11);
        sp2 = speech::layoutFit(emp, "Who among you will rise from its ashes?", ar.w, ar.h, col, rgb(240, 236, 250), 17);
    }
    c.setView(0, W);
    c.fillRect(0, 0, W, H, rgb(0, 0, 0));
    const double T = x.T;
    if (T < kOpenOn) return;
    // the codec collapses to a line, then a point, as the channel closes
    const float shut = clamp01(float((T - kClose) / 0.30));
    const uint32_t age = uint32_t((T - kOpenOn) * 1000.0);
    const int a = 255;
    codec::window(c, emp, win, col, x.now, age, a, 0, false);
    auto drawBox = [&](const speech::Speech& sp, double start, double typedSecs, double out) {
        if (T < start - 0.2) return;
        const int boxA = int(255.f * clamp01(float((T - (start - 0.2)) / 0.2)) * (1.f - clamp01(float((T - out) / 0.3))));
        if (boxA <= 0) return;
        const int shown = T < start ? 0 : std::min(sp.chars, int(float(sp.chars) * float((T - start) / typedSecs)));
        codec::speechBox(c, box, "THE EMPYREAN", col, sp, shown, x.now, false, boxA);
    };
    drawBox(sp1, kLine1, kLine1Typed, kBox1Out);
    drawBox(sp2, kLine2, kLine2Typed, 99.0);
    if (shut > 0.f) {  // squeeze the bottom band to a bright line, then nothing
        const int PW = c.pw(), PH = c.ph();
        const int y0 = c.Y(wy - 16), y1 = std::min(PH, c.Y(wy + 124 + 16));
        const float midY = float(y0 + y1) / 2.f;
        std::vector<uint32_t> band(c.pixels() + size_t(y0) * size_t(PW), c.pixels() + size_t(y1) * size_t(PW));
        const float k = std::max(0.004f, 1.f - easeIn(shut * 1.15f));
        uint32_t* p = c.pixels();
        for (int y = y0; y < y1; ++y)
            for (int xx = 0; xx < PW; ++xx) p[y * PW + xx] = 0;
        for (int y = y0; y < y1; ++y) {
            const float sy = midY + (float(y) - midY) / k;
            if (sy < float(y0) || sy >= float(y1)) continue;
            const int r = int(sy) - y0;
            for (int xx = 0; xx < PW; ++xx) {
                const float sx = float(PW) / 2.f + (float(xx) - float(PW) / 2.f) / std::max(0.02f, 1.f - easeIn(clamp01((shut - 0.55f) / 0.45f)));
                if (sx < 0.f || sx >= float(PW)) continue;
                p[y * PW + xx] = band[size_t(r) * size_t(PW) + size_t(sx)];
            }
        }
        if (shut < 1.f) {  // the white line
            const int ly = int(midY);
            const float lw = float(PW) * 0.42f * (1.f - easeIn(clamp01((shut - 0.4f) / 0.6f)));
            const int lineA = int(255.f * clamp01(shut * 3.f) * (1.f - clamp01((shut - 0.85f) / 0.15f)));
            for (int y = ly - 2; y <= ly + 2; ++y)
                for (int xx = int(float(PW) / 2.f - lw); xx < int(float(PW) / 2.f + lw); ++xx)
                    if (y >= 0 && y < PH && xx >= 0 && xx < PW) {
                        const uint32_t v = p[y * PW + xx];
                        const int aa = lineA * (y == ly ? 255 : 120) / 255;
                        p[y * PW + xx] = mix(v, rgb(230, 210, 255), aa);
                    }
        }
    }
}

// ---- 1. The title: the opening of the title screen on the music's clock (its flare on the hit at 17.49), a line under it,
// then the camera dives toward the city lights and a flash: the galaxy.
void shotTitle(Canvas& c, const Ctx& x) {
    static bool made = false;
    if (!made) {
        made = true;
        retro::setTileset(retro::kRetrowave);
        titlebg::prepare();
        titlebg::finish();
    }
    const double T = x.T;
    const int o = int((T - 11.40) * 1000.0);  // ms into the opening: the name flares (6100) on the hit at 17.50
    auto span = [](int t, int from, int len) { return t <= from ? 0.f : t >= from + len ? 1.f : float(t - from) / float(len); };
    const float pan = span(o, 3400, 6000), sky = span(o, 2600, 5400);
    c.setView(0, c.fullWidth());
    titlebg::draw(c, uint32_t(300000 + o), pan, sky);
    {
        CentredView v(c);
        drawTitleOpeningName(c, o);
    }
    // the line under the name, on the hit at 21.49
    {
        const float v = clamp01(float((T - 21.49) / 0.6));
        if (v > 0.f) {
            c.setView(0, c.fullWidth());
            bigText(c, FONT_SMB, float(c.fullWidth()) / 2.f, 92.f, "AN UNOFFICIAL FAN EDITION OF TWILIGHT IMPERIUM", 1.15f, rgb(240, 236, 250),
                    int(235.f * v), rgb(255, 60, 200), 3, 0.7f);
        }
    }
    // the dive: from the fill (27.49) the camera pushes toward the city, faster and faster, into white at the crash
    const double dive0 = 27.47;
    if (T > dive0) {
        const float d = clamp01(float((T - dive0) / (kA1 - dive0)));
        float cxu = 0, cyu = 0;
        titlebg::cityOnScreen(c, pan, cxu, cyu);
        const float k = 1.f + 5.5f * easeIn(d);
        zoomFrame(c, k, c.fX(cxu), c.fY(cyu));
        splitColours(c, int(d * d * 14.f));
        washWhite(c, easeIn(clamp01((d - 0.55f) / 0.45f)) * 0.95f, rgb(255, 240, 255));
    }
}

// ---- 2. The galaxy: one board in four tilesets, a bar of 2 s ... a shot of two bars each, a flash between
void drawMapAt(Canvas& c, MapView& map, const Game& g, float fx, float fy, float size, uint32_t now) {
    c.setView(0, c.fullWidth());
    drawSpaceBackground(c, false);
    map.setViewport(Rect{0, 0, c.fullWidth(), 480});
    map.setDrawArea(Rect{0, 0, c.fullWidth(), 480});
    map.setCamera(fx, fy, size);
    pcolours::setNow(now);
    map.draw(c, g, now);
}
void shotGalaxy(Canvas& c, const Ctx& x) {
    makeGalaxy();
    const Game& g = world().galaxy.game();
    static MapView map;
    static bool init = false;
    if (!init) {
        init = true;
        map.setBorders(true);
        map.setInfoTiles(true);
    }
    const double T = x.T;
    const int part = std::min(3, int((T - kA1) / 4.0));
    const double u = (T - kA1) - 4.0 * part;  // seconds into the part
    const float p = float(u / 4.0);
    const int looks[4] = {retro::kRetrowave, retro::kVoidfall, retro::kHatred, retro::kArtificial};
    retro::setTileset(looks[part]);
    float mx, my;
    systemXY(g, g.mecatol(), mx, my);
    float hx, hy;
    systemXY(g, g.players[2].homeSystem, hx, hy);
    float fx = mx, fy = my, size = 40.f;
    switch (part) {
        case 0:  // the whole board, slowly in toward Mecatol Rex
            size = 27.f + 9.f * smooth(p);
            fx = mx + (1.f - p) * 1.2f;
            fy = my + (1.f - p) * 0.6f;
            break;
        case 1:  // close, gliding over a home system
            size = 78.f + 8.f * p;
            fx = hx + (p - 0.5f) * 2.6f;
            fy = hy - 0.6f + p * 0.8f;
            break;
        case 2:  // between: drifting across the middle
            size = 52.f + 6.f * p;
            fx = mx - 3.f + 6.f * p;
            fy = my + 1.2f - 0.8f * p;
            break;
        default:  // pulling back to the whole galaxy
            size = 64.f - 38.f * smooth(p);
            fx = mx;
            fy = my;
            break;
    }
    drawMapAt(c, map, g, fx, fy, size, x.now);
    vignette(c, 0.55f);
    const char* names[4] = {"RETROWAVE", "VOIDFALL", "COSMIC HATRED", "ARTIFICIAL"};
    tag(c, T, kA1 + 4.0 * part + 0.15, kA1 + 4.0 * part + 3.9, std::string("TILESET: ") + names[part]);
    lowerCaption(c, T, kA1 + 0.05, kA1 + 3.85, "THE THRONE OF MECATOL REX STANDS EMPTY");
    lowerCaption(c, T, kA1 + 4.05, kA1 + 7.85, "OVER SIXTY FACTIONS WILL FIGHT TO CLAIM IT");
    lowerCaption(c, T, kA1 + 8.05, kA1 + 11.85, "PROPHECY OF KINGS  \xC2\xB7  THUNDER'S EDGE  \xC2\xB7  DISCORDANT STARS",
                 "Codex \xC2\xB7 Uncharted Space \xC2\xB7 Blue Reverie \xC2\xB7 Monuments+ \xC2\xB7 Twilight's Fall");
    lowerCaption(c, T, kA1 + 12.05, kA1 + 15.85, "THREE TO EIGHT PLAYERS", "Computer rivals with personalities - and long memories");
    // the cut between parts: a flash and the colours split on the bar
    const double since = u, until = 4.0 - u;
    if (part > 0 && since < 0.12) {
        washWhite(c, float(1.0 - since / 0.12) * 0.55f);
        splitColours(c, int((0.12 - since) * 90.0));
    }
    if (part < 3 && until < 0.06) splitColours(c, int((0.06 - until) * 120.0));
    if (part == 0 && since < 0.35) washWhite(c, float(1.0 - since / 0.35), rgb(255, 240, 255));  // out of the dive's white
}

// ---- 3. Diplomacy: a computer player's offer over the comms codec (the deal screen, as it comes up in a game)
void shotDeal(Canvas& c, const Ctx& x) {
    static Game g;
    static std::unique_ptr<DecisionUI> ui;
    static MapView map;
    if (!ui) {
        g = factionGame("hacan", "sol", 2);
        g.round = 2;
        g.players[0].human = false;
        g.players[1].human = true;
        g.players[0].tradeGoods = 6;
        g.players[1].commodities = 4;
        Deal deal;
        deal.from = 0;
        deal.to = 1;
        deal.give.tg = 2;
        deal.get.comm = 4;
        Promise pr;
        pr.kind = PromiseKind::NoAttack;
        pr.rounds = 2;
        pr.by = 1;
        pr.to = 0;
        deal.promises.push_back(pr);
        Decision d;
        d.player = 1;
        d.kind = DecisionKind::Pick;
        d.tag = Tag::DealResponse;
        d.targetPlayer = 0;
        d.agenda = -1;
        d.deal = encodeDeal(deal);
        d.prompt = playerName(g, 0) + " offers a deal";
        d.options = {{1, "Accept", "The deal is made now."}, {0, "Decline", "No deal."}, {2, "Counter", "Propose different terms."}};
        map.setViewport(Rect{0, 22, 420, 430});
        ui = makeDecisionUI(g, d, map);
    }
    const uint32_t t = uint32_t(x.u * 1000.0) + 1;
    // the cursor steps toward Counter near the end, as a player weighing it
    static int moved = 0;
    if (moved < 1 && x.u > 6.2) {
        Input in;
        in.beginFrame();
        in.handle(Btn::Right, true, t);
        ui->update(in, t);
        ++moved;
    }
    c.setView(0, c.fullWidth());
    c.fillRect(0, 0, c.fullWidth(), 480, rgb(0, 0, 0));
    codec::backdrop(c, x.now, false, 0, 480);
    {
        CentredView v(c);
        ui->draw(c, t);
    }
    c.setView(0, c.fullWidth());
    vignette(c, 0.45f);
    bigCaption(c, x.T, kA2 + 0.05, kA2 + 1.9, "NEGOTIATE");
    if (x.u < 0.25) washWhite(c, float(1.0 - x.u / 0.25) * 0.4f);
}

// ---- 4. ... and betrayal: the red codec, the betrayer's words, the answer (as scene_game draws a betrayal)
void shotBetrayal(Canvas& c, const Ctx& x) {
    static Game g;
    static speech::Speech sp1, sp2;
    static std::string line, reply;
    static bool made = false;
    const int bot = 0, vic = 1;
    if (!made) {
        made = true;
        g = factionGame("mahact", "sol", 3);
        line = speech::pick(g.players[0].faction, g.players[1].faction, speech::Cat::Betray, 77);
        reply = speech::pick(g.players[1].faction, g.players[0].faction, speech::Cat::Betrayed, 78);
        std::printf("trailer: betrayal \"%s\" / \"%s\"\n", line.c_str(), reply.c_str());
    }
    const uint32_t now = x.now;
    const int age = int(x.u * 1000.0) + 300;
    const int a = std::min(255, 60 + age * 195 / 300);
    c.setView(0, c.fullWidth());
    c.fillRect(0, 0, c.fullWidth(), 480, rgb(0, 0, 0));
    codec::backdrop(c, now, true, 0, 480);
    CentredView v(c);
    if (age < 600) c.fillRect(-200, 0, 1040, 480, rgb(255, 60, 40), (600 - age) * 70 / 600);
    const std::string title = "BETRAYAL!";
    const int jit = (now / 110U) % 7U == 0 ? 3 : 1;
    drawTextAligned(c, FONT_XL, -jit, 28, 640, Align::Center, title, rgb(60, 230, 255), a * 140 / 255);
    drawTextAligned(c, FONT_XL, jit, 28, 640, Align::Center, title, rgb(255, 60, 200), a * 140 / 255);
    drawTextAligned(c, FONT_XL, 0, 28, 640, Align::Center, title, rgb(255, 225, 225), a);
    drawTextAligned(c, FONT_SMB, 0, 68, 640, Align::Center, playerName(g, bot) + " was offended!", rgb(255, 200, 150), a);
    const Rect lw{36, 90, 116, 116}, rw{488, 90, 116, 116};
    codec::window(c, g.players[bot].faction, lw, pcol(g, bot), now, uint32_t(age), a, 0, true);
    codec::window(c, g.players[vic].faction, rw, pcol(g, vic), now, uint32_t(std::max(0, age - 150)), a, 1500, true);
    codec::plate(c, g.players[bot].faction, Rect{36, 210, 116, 28}, playerName(g, bot), "Betrayer", pcol(g, bot), a);
    codec::plate(c, g.players[vic].faction, Rect{488, 210, 116, 28}, playerName(g, vic), "Betrayed", pcol(g, vic), a);
    codec::signal(c, 320, 92, "", rgb(255, 90, 80), now, false, true, a);
    {
        const NamedText& b = kBetrayals[int(Betrayal::AttackWeakest)];
        int y = 156;
        for (const std::string& l : wrapText(FONT_XS, std::string("Its scheme: ") + b.name, 300)) {
            drawTextAligned(c, FONT_XS, 170, y, 300, Align::Center, l, rgb(255, 170, 150), a);
            y += 12;
        }
        for (const std::string& l : wrapText(FONT_XS, b.text, 300)) {
            drawTextAligned(c, FONT_XS, 170, y, 300, Align::Center, l, rgb(220, 210, 220), a);
            y += 12;
        }
    }
    const Rect b1{36, 246, 400, 76}, b2{204, 328, 400, 76};
    if (sp1.chars == 0) {
        const Rect a1 = codec::speechArea(b1), a2 = codec::speechArea(b2);
        sp1 = speech::layoutFit(g.players[bot].faction, line, a1.w, a1.h, pcol(g, bot), rgb(240, 232, 236), 5);
        sp2 = speech::layoutFit(g.players[vic].faction, reply, a2.w, a2.h, pcol(g, vic), rgb(240, 232, 236), 9);
    }
    const int start1 = 500, typed1 = age > start1 ? speech::typed(sp1, uint32_t(age - start1)) : 0;
    codec::speechBox(c, b1, upper(playerName(g, bot)), pcol(g, bot), sp1, typed1, now, true, a);
    const int start2 = start1 + sp1.chars * 1000 / 55 + 500;
    if (age > start2 - 300) {
        const int ra = std::min(a, (age - (start2 - 300)) * 255 / 300);
        codec::speechBox(c, b2, upper(playerName(g, vic)), pcol(g, vic), sp2, age > start2 ? speech::typed(sp2, uint32_t(age - start2)) : 0, now,
                         true, ra);
    }
    c.setView(0, c.fullWidth());
    vignette(c, 0.35f);
}

// ---- 5. Expand: close over the board, fleets on the move (the arrows and flashes of a turn)
void shotExpand(Canvas& c, const Ctx& x) {
    makeGalaxy();
    const Game& g = world().galaxy.game();
    static MapView map;
    static std::vector<std::pair<int, int>> moves;
    static bool init = false;
    retro::setTileset(retro::kRetrowave);
    if (!init) {
        init = true;
        map.setBorders(true);
        // moves from systems with ships to a neighbour, for show
        for (size_t s = 0; s < g.systems.size() && moves.size() < 8; ++s) {
            int ships = 0;
            for (int q = 0; q < g.numPlayers; ++q) ships += g.systems[s].space[size_t(q)].ships();
            if (ships < 2 || g.systems[s].home >= 0) continue;
            for (int n : g.systems[s].adj)
                if (n >= 0 && n < int(g.systems.size()) && g.systems[size_t(n)].home < 0) {
                    moves.push_back({int(s), n});
                    break;
                }
        }
    }
    const float p = float(x.u / 4.0);
    float mx, my;
    systemXY(g, g.mecatol(), mx, my);
    const float size = 60.f + 14.f * smooth(p);
    const float fx = mx - 2.2f + 3.2f * p, fy = my + 0.8f - 1.4f * p;
    // the arrows: one new every half beat
    const int k = int(x.u / 0.5);
    static int shown = -1;
    if (k != shown && k < int(moves.size())) {
        shown = k;
        const auto& mv = moves[size_t(k)];
        int owner = 0;
        for (int q = 0; q < g.numPlayers; ++q)
            if (g.systems[size_t(mv.first)].space[size_t(q)].ships() > 0) owner = q;
        map.arrow(mv.first, mv.second, pcol(g, owner), x.now, 1800);
        map.flash(mv.second, rgb(255, 80, 60), x.now, 900, true);
    }
    drawMapAt(c, map, g, fx, fy, size, x.now);
    vignette(c, 0.55f);
    bigCaption(c, x.T, kB + 0.05, kB + 1.7, "EXPAND");
    if (x.u < 0.15) washWhite(c, float(1.0 - x.u / 0.15) * 0.6f);
}

// ---- 6. The Fracture (Thunder's Edge): the map ripples out from Styx, its line over the board
void shotFracture(Canvas& c, const Ctx& x) {
    makeFracture();
    World& w = world();
    if (!w.teOk) {
        c.fillRect(0, 0, c.fullWidth(), 480, rgb(0, 0, 0));
        return;
    }
    const Game& g = w.teAt;
    static MapView map;
    static bool init = false;
    retro::setTileset(retro::kRetrowave);
    if (!init) {
        init = true;
        map.setBorders(true);
        for (size_t q = 0; q < g.systems.size(); ++q)
            if (g.systems[q].fracture) map.flash(int(q), rgb(255, 50, 110), x.now, 3000);
    }
    float sx, sy;
    systemXY(g, w.fractureSys, sx, sy);
    float mx, my;
    systemXY(g, g.mecatol(), mx, my);
    const float p = float(x.u / 4.0);
    const float size = 46.f - 8.f * smooth(p);
    const float fx = sx + (mx - sx) * (0.25f + 0.2f * p), fy = sy + (my - sy) * (0.25f + 0.2f * p);
    drawMapAt(c, map, g, fx, fy, size, x.now);
    float px = 0, py = 0, ps = 0;
    const Rect area{0, 0, c.fullWidth(), 480};
    const uint32_t rt = uint32_t(x.u * 1000.0) + 150;
    if (map.systemAt(g, w.fractureSys, px, py, ps)) ripple::apply(c, area, px, py, rt);
    ripple::drawLine(c, area, w.fractureText, rt, "");
    vignette(c, 0.5f);
    tag(c, x.T, 65.59 + 0.2, 65.59 + 3.9, "THUNDER'S EDGE");
    if (x.u < 0.12) splitColours(c, int((0.12 - x.u) * 90.0));
}

// ---- 7. Twilight's Fall: cards drawn - an ability, a genome, a paradigm - turning over on the beat
void shotTwilight(Canvas& c, const Ctx& x) {
    struct Card {
        tfcards::Kind k;
        tfcards::Face f;
        bool ok = false;
    };
    static Card cards[3];
    static bool made = false;
    if (!made) {
        made = true;
        const int decks[3] = {0, 2, 3}, picks[3] = {3, 1, 2};
        for (int i = 0; i < 3; ++i) cards[i].ok = tfcards::tfFace(decks[i], picks[i], cards[i].k, cards[i].f);
    }
    c.setView(0, c.fullWidth());
    c.fillRect(0, 0, c.fullWidth(), 480, rgb(0, 0, 0));
    codec::backdrop(c, x.now, true, 0, 480);
    c.fillRect(0, 0, c.fullWidth(), 480, rgb(10, 0, 18), 120);
    const int W = c.fullWidth();
    const int cw = 236, ch = 168, gap = 22;
    const int x0 = (W - (3 * cw + 2 * gap)) / 2;
    for (int i = 0; i < 3; ++i) {
        if (!cards[i].ok) continue;
        const double at = 0.15 + 0.5 * i;  // on the beats
        if (x.u < at) continue;
        const int age = int((x.u - at) * 1000.0);
        const float rise = easeOut(float(age) / 500.f);
        const Rect r{x0 + i * (cw + gap), 196 + int(30.f * (1.f - rise)) + (i == 1 ? -14 : 0), cw, ch};
        tfcards::reveal(c, cards[i].k, cards[i].f, r, age, x.now);
    }
    bigText(c, FONT_XL, float(W) / 2.f, 34.f, "TWILIGHT'S FALL", 1.5f * (1.f + 0.03f * float(x.u)), rgb(255, 214, 140),
            int(255.f * window(x.T, 69.59, 73.59, 0.15, 0.3)), rgb(255, 40, 120), 8);
    drawTextAligned(c, FONT_MD, 0, 108, W, Align::Center, "A new way to play: factions spliced together from abilities, genomes and paradigms",
                    rgb(236, 212, 228), int(255.f * window(x.T, 69.9, 73.59, 0.3, 0.3)));
    vignette(c, 0.5f);
    if (x.u < 0.12) washWhite(c, float(1.0 - x.u / 0.12) * 0.5f, rgb(255, 120, 160));
}

// ---- 8. Fog of war: the board as you see it - the mist, the ghosts of fleets last seen
void shotFog(Canvas& c, const Ctx& x) {
    makeGalaxy();
    World& w = world();
    static MapView map;
    static bool init = false;
    retro::setTileset(retro::kRetrowave);
    if (!init) {
        init = true;
        map.setBorders(true);
    }
    const Game& hidden = w.fog.hidden();
    map.setFog(&w.fog);
    const Game& g = w.galaxy.game();
    static int ghost = -1, edge = -1;
    if (ghost < 0) {
        // a glimpse first: seat 0 sees the busiest stretch of the board it can't see now for a moment (a scout passing through),
        // then the board as it is - what it saw stays there as ghosts under the mist, "seen R4", as in a game
        int busiest = -1, most = 0;
        for (size_t s2 = 0; s2 < g.systems.size(); ++s2) {
            if (w.fog.sees(int(s2))) continue;
            int n = 0;
            for (int q = 1; q < g.numPlayers; ++q) n += g.systems[s2].space[size_t(q)].ships();
            if (n > most) {
                most = n;
                busiest = int(s2);
            }
        }
        if (busiest >= 0) {
            Game peek = g;
            peek.systems[size_t(busiest)].space[0].add(UnitType::Destroyer, 1);
            for (int n : g.systems[size_t(busiest)].adj)
                if (n >= 0 && n < int(g.systems.size()) && !w.fog.sees(n)) {
                    int ships = 0;
                    for (int q = 1; q < g.numPlayers; ++q) ships += g.systems[size_t(n)].space[size_t(q)].ships();
                    if (ships > 0) peek.systems[size_t(n)].space[0].add(UnitType::Destroyer, 1);
                }
            w.fog.refresh(peek, 0, 900000001ull);
            w.fog.refresh(g, 0, 900000002ull);
        }
        // the unseen system with the most ghosts, and the seen system nearest it
        int best = -1;
        for (size_t s2 = 0; s2 < g.systems.size(); ++s2) {  // ghost ships first, then any remembered units, then just far away
            if (w.fog.sees(int(s2))) continue;
            const int score = w.fog.ghostShips(int(s2)) * 100 + (w.fog.remembers(int(s2)) ? 50 : 0) +
                              hexDistance(g.systems[s2].pos, g.systems[size_t(g.players[0].homeSystem)].pos);
            if (score > best) {
                best = score;
                ghost = int(s2);
            }
        }
        if (ghost < 0) ghost = g.mecatol();
        int bd = 1 << 20;
        for (size_t s2 = 0; s2 < g.systems.size(); ++s2)
            if (w.fog.sees(int(s2))) {
                const int d = hexDistance(g.systems[s2].pos, g.systems[size_t(ghost)].pos);
                if (d >= 2 && d < bd) {
                    bd = d;
                    edge = int(s2);
                }
            }
        if (edge < 0) edge = g.players[0].homeSystem;
        std::printf("trailer: fog - ghosts in system %d (%d ships), from %d\n", ghost, best, edge);
    }
    float hx, hy, mx, my, cx2, cy2;
    systemXY(g, edge, hx, hy);
    systemXY(g, ghost, mx, my);
    systemXY(g, g.mecatol(), cx2, cy2);
    mx = mx * 0.62f + cx2 * 0.38f;  // (toward the middle: the board, not the space past its edge)
    my = my * 0.62f + cy2 * 0.38f;
    const float p = float(x.u / 3.9);
    const float size = 62.f + 12.f * p;
    const float fx = hx + (mx - hx) * (0.25f + 0.75f * smooth(p)), fy = hy + (my - hy) * (0.25f + 0.75f * smooth(p));
    drawMapAt(c, map, hidden, fx, fy, size, x.now);
    map.setFog(nullptr);
    vignette(c, 0.6f);
    bigCaption(c, x.T, 73.59 + 0.05, 73.59 + 1.7, "FOG OF WAR", 1.9f, rgb(210, 230, 255));
    if (x.u < 0.12) splitColours(c, int((0.12 - x.u) * 90.0));
}

// ---- 9. The war sun: "Technology Discovered. The Age of the War Sun Approaches." (the game's own scene, 3.1 s in)
void shotWarSun(Canvas& c, const Ctx& x) {
    static bool made = false;
    if (!made) {
        made = true;
        warsun::prepare(c);
        warsun::finish();
    }
    const uint32_t t = uint32_t(x.u * 1000.0) + 3140;  // (the line "The Age of the War Sun Approaches." types out by 89.0)
    c.setView(0, c.fullWidth());
    c.fillRect(0, 0, c.fullWidth(), 480, rgb(0, 0, 0));
    warsun::draw(c, t);
    static const int muaat = findFaction("muaat");
    warsun::drawCaption(c, t, muaat, "The Embers of Muaat", rgb(255, 170, 110));
    if (x.u < 0.2) washWhite(c, float(1.0 - x.u / 0.2) * 0.7f);
}

// ---- 10. The Voidfall battlefield: the war, close (the Voidfall title's battle), pushing in
void shotBattlefield(Canvas& c, const Ctx& x) {
    static bool made = false;
    if (!made) {
        made = true;
        retro::setTileset(retro::kVoidfall);
        titlewar::prepare();
    }
    retro::setTileset(retro::kVoidfall);
    c.setView(0, c.fullWidth());
    titlewar::draw(c, x.now, 1.f, 1.f);
    const float p = float(x.u / 4.0);
    zoomFrame(c, 1.f + 0.18f * smooth(p), float(c.pw()) * 0.5f, float(c.ph()) * 0.62f);
    vignette(c, 0.6f);
    bigCaption(c, x.T, 89.49 + 1.95, 89.49 + 3.9, "CONQUER", 2.4f, rgb(255, 210, 150));
    if (x.u < 0.15) splitColours(c, int((0.15 - x.u) * 100.0));
    if (x.u > 3.75) washWhite(c, float((x.u - 3.75) / 0.27), rgb(255, 255, 255));
}

// ---- 11 / 12. The combat: a space battle, then a ground battle, both sides talking
struct Fight {
    battle::SpaceBattle space;
    battle::GroundBattle ground;
    combattalk::Talk talk;
    Game g;
    bool started = false;
};
void drawFightFrame(Canvas& c, Fight& f, bool space, const Ctx& x) {
    const Rect area{0, 0, c.fullWidth(), 430};
    c.setView(0, c.fullWidth());
    c.fillRect(0, 0, c.fullWidth(), 480, rgb(0, 0, 0));
    codec::backdrop(c, x.now, false, 0, 480);
    c.fillRect(0, 0, c.fullWidth(), 480, rgb(0, 0, 0), 110);
    pcolours::setNow(x.now);
    if (space) f.space.draw(c, f.g, area, x.now, std::string());
    else f.ground.draw(c, f.g, area, x.now, std::string());
    f.talk.draw(c, area, 477, x.now);
}
void shotSpace(Canvas& c, const Ctx& x) {
    static Fight f;
    const uint32_t t0 = 400000;
    const uint32_t now = t0 + uint32_t(x.u * 1000.0);
    if (!f.started) {
        f.started = true;
        f.g = factionGame("muaat", "sol", 3);
        int sys = f.g.mecatol();
        for (int16_t pl : f.g.systems[size_t(sys)].planets) {
            f.g.planets[size_t(pl)].units[1].add(UnitType::PDS, 1);
            f.g.planets[size_t(pl)].units[1].add(UnitType::SpaceDock, 1);
        }
        Force a, b;
        a.add(UnitType::WarSun, 2);
        a.add(UnitType::Flagship, 1);
        a.add(UnitType::Dreadnought, 2);
        a.add(UnitType::Carrier, 1);
        a.add(UnitType::Cruiser, 2);
        a.add(UnitType::Destroyer, 2);
        a.add(UnitType::Fighter, 6);
        b.add(UnitType::Flagship, 1);
        b.add(UnitType::Dreadnought, 3);
        b.add(UnitType::Carrier, 2);
        b.add(UnitType::Cruiser, 2);
        b.add(UnitType::Destroyer, 2);
        b.add(UnitType::Fighter, 10);
        f.space.start(f.g, sys, 0, 1, a, b, now, 1.f);
        combattalk::Side sa, sb;
        sa.faction = f.g.players[0].faction;
        sb.faction = f.g.players[1].faction;
        sa.col = pcol(f.g, 0);
        sb.col = pcol(f.g, 1);
        sa.name = upper(playerName(f.g, 0));
        sb.name = upper(playerName(f.g, 1));
        sa.tag = "ATTACKER";
        sb.tag = "DEFENDER";
        sa.line = speech::pick(sa.faction, sb.faction, speech::Cat::Mecatol, 31);
        if (sa.line.empty()) sa.line = speech::pick(sa.faction, sb.faction, speech::Cat::Attack, 31);
        sb.line = speech::pick(sb.faction, sa.faction, speech::Cat::Defend, 37);
        std::printf("trailer: space talk \"%s\" / \"%s\"\n", sa.line.c_str(), sb.line.c_str());
        f.talk.start(sa, sb, now, 99);
    }
    // the dice and the losses, on the bars (kD + 2 k)
    const double u = x.u;
    struct Ev {
        double s;
        int kind;  // 0 roll A, 1 roll B, 2 losses B, 3 losses A
    };
    static const Ev evs[] = {{0.30, 0}, {1.30, 1}, {2.00, 2}, {2.95, 3}, {3.40, 0}, {4.00, 2}, {4.40, 1}, {5.00, 3}, {5.50, 0}, {6.00, 2}, {6.98, 2}};
    static size_t next = 0;
    while (next < sizeof evs / sizeof evs[0] && u >= evs[next].s) {
        const Ev& e = evs[next++];
        switch (e.kind) {
            case 0: f.space.roll(0, {9, 3, 10, 7, 8, 2, 9, 6, 10}, {3, 3, 5, 5, 9, 9, 7, 7, 9}, 6, now, 1300); break;
            case 1: f.space.roll(1, {4, 9, 2, 8, 10, 6}, {5, 5, 9, 9, 7, 7}, 3, now, 1300); break;
            case 2:
                if (next <= 4) {
                    f.space.destroyed(1, UnitType::Fighter, 4, now);
                    f.space.destroyed(1, UnitType::Destroyer, 1, now);
                    f.space.damaged(1, UnitType::Dreadnought, 1, now);
                } else if (next <= 7) {
                    f.space.destroyed(1, UnitType::Carrier, 1, now);
                    f.space.destroyed(1, UnitType::Cruiser, 2, now);
                    f.space.destroyed(1, UnitType::Fighter, 3, now);
                } else if (next <= 10) {
                    f.space.destroyed(1, UnitType::Dreadnought, 2, now);
                    f.space.destroyed(1, UnitType::Destroyer, 1, now);
                } else {
                    f.space.destroyed(1, UnitType::Flagship, 1, now);
                    f.space.destroyed(1, UnitType::Dreadnought, 1, now);
                }
                break;
            case 3:
                if (next <= 5) {
                    f.space.destroyed(0, UnitType::Fighter, 3, now);
                    f.space.damaged(0, UnitType::WarSun, 1, now);
                } else {
                    f.space.destroyed(0, UnitType::Destroyer, 2, now);
                    f.space.damaged(0, UnitType::Flagship, 1, now);
                }
                break;
        }
    }
    Ctx y = x;
    y.now = now;
    drawFightFrame(c, f, true, y);
    vignette(c, 0.4f);
    if (x.u < 0.2) washWhite(c, float(1.0 - x.u / 0.2) * 0.9f);
}
void shotGround(Canvas& c, const Ctx& x) {
    static Fight f;
    const uint32_t t0 = 600000;
    const uint32_t now = t0 + uint32_t(x.u * 1000.0);
    if (!f.started) {
        f.started = true;
        f.g = factionGame("sardakk", "letnev", 3);
        int planet = -1;
        for (size_t p = 0; p < f.g.planets.size(); ++p)
            if (!std::strcmp(kPlanets[size_t(f.g.planets[p].def)].key, "mr")) planet = int(p);
        Force a, b;
        a.add(UnitType::Infantry, 9);
        a.add(UnitType::Mech, 3);
        b.add(UnitType::Infantry, 8);
        b.add(UnitType::Mech, 2);
        b.add(UnitType::PDS, 2);
        b.add(UnitType::SpaceDock, 1);
        f.ground.start(f.g, f.g.planets[size_t(planet)].system, planet, 0, 1, a, b, now, 1.f);
        combattalk::Side sa, sb;
        sa.faction = f.g.players[0].faction;
        sb.faction = f.g.players[1].faction;
        sa.col = pcol(f.g, 0);
        sb.col = pcol(f.g, 1);
        sa.name = upper(playerName(f.g, 0));
        sb.name = upper(playerName(f.g, 1));
        sa.tag = "INVADER";
        sb.tag = "DEFENDER";
        sa.line = speech::pick(sa.faction, sb.faction, speech::Cat::Invade, 41);
        sb.line = speech::pick(sb.faction, sa.faction, speech::Cat::Hold, 43);
        std::printf("trailer: ground talk \"%s\" / \"%s\"\n", sa.line.c_str(), sb.line.c_str());
        f.talk.start(sa, sb, now, 77);
    }
    const double u = x.u;
    struct Ev {
        double s;
        int kind;
    };
    static const Ev evs[] = {{0.30, 0}, {1.30, 1}, {2.00, 2}, {2.95, 3}, {3.45, 0}, {4.00, 2}, {4.45, 1}, {5.00, 3}, {5.45, 0}, {6.00, 2}, {6.95, 2}};
    static size_t next = 0;
    while (next < sizeof evs / sizeof evs[0] && u >= evs[next].s) {
        const Ev& e = evs[next++];
        switch (e.kind) {
            case 0: f.ground.roll(0, {8, 3, 9, 10, 2, 7, 9, 6}, {8, 8, 8, 8, 8, 8, 6, 6}, 5, now, 1300); break;
            case 1: f.ground.roll(1, {4, 9, 8, 2, 10}, {8, 8, 8, 8, 6}, 3, now, 1300); break;
            case 2:
                f.ground.destroyed(1, UnitType::Infantry, next <= 4 ? 3 : 2, now);
                if (next > 7) f.ground.destroyed(1, UnitType::Mech, 1, now);
                break;
            case 3:
                f.ground.destroyed(0, UnitType::Infantry, 2, now);
                if (next > 5) f.ground.damaged(0, UnitType::Mech, 1, now);
                break;
        }
    }
    Ctx y = x;
    y.now = now;
    drawFightFrame(c, f, false, y);
    vignette(c, 0.4f);
    if (x.u < 0.15) splitColours(c, int((0.15 - x.u) * 100.0));
    if (x.u < 0.15) washWhite(c, float(1.0 - x.u / 0.15) * 0.5f);
}

// ---- 13. The end card: the name on the last hit, over the planet; what it is and where it runs; the fine print
void shotEnd(Canvas& c, const Ctx& x) {
    static bool made = false;
    if (!made) {
        made = true;
        retro::setTileset(retro::kRetrowave);
        titlebg::prepare();
        titlebg::finish();
    }
    retro::setTileset(retro::kRetrowave);
    c.setView(0, c.fullWidth());
    titlebg::draw(c, x.now, 1.f, 1.f);
    fadeBlack(c, 0.45f);
    c.setView(0, c.fullWidth());
    const double u = x.u;
    const int W = c.fullWidth();
    // the name, large, flaring white-gold on the hit and settling to gold; its underline grows
    {
        const float fl = 1.f - clamp01(float(u / 1.1));
        const std::string name = "FALLEN IMPERIUM";
        const int letter = 3;
        const float fit = 0.74f * float(W) / float(textWidth(FONT_XL, name) + 14 * letter);
        const float k = std::min(1.9f, fit) * (1.f + 0.012f * float(u));
        bigText(c, FONT_XL, float(W) / 2.f, 118.f, name, k, mix(rgb(255, 214, 120), rgb(255, 252, 240), int(255.f * fl)), 255,
                rgb(255, 60, 200), letter, 1.0f + 1.4f * fl);
        const int half = int(250.f * easeOut(float(u / 0.8)));
        c.fillRect(W / 2 - half, int(118.f + float(FONT_XL.lineHeight) * k * 0.92f), 2 * half, 2, rgb(255, 90, 210), 230);
    }
    const int a1 = int(255.f * clamp01(float((u - 0.7) / 0.6)));
    const int a2 = int(255.f * clamp01(float((u - 1.6) / 0.6)));
    const int a3 = int(255.f * clamp01(float((u - 2.6) / 0.8)));
    bigText(c, FONT_SMB, float(W) / 2.f, 216.f, "AN UNOFFICIAL FAN EDITION OF TWILIGHT IMPERIUM", 1.2f, rgb(240, 236, 250), a1, rgb(255, 60, 200), 3, 0.7f);
    {
        const int bw = 440, bx = (W - bw) / 2, by = 300;
        c.fillRoundRect(bx, by, bw, 34, 8, rgb(10, 6, 24), a2 * 200 / 255);
        c.frameRoundRect(bx, by, bw, 34, 8, rgb(255, 90, 210), 1, a2);
        drawTextAligned(c, FONT_MDB, bx, by + 8, bw, Align::Center, "Windows  \xC2\xB7  Steam Deck  \xC2\xB7  Miyoo Mini Plus", rgb(255, 236, 190), a2);
    }
    drawTextAligned(c, FONT_XS, 0, 420, W, Align::Center,
                    "Music: \"Cohort\" - Embers of the Imperium (unofficial soundtrack) \xC2\xB7 Michael Keane", rgb(170, 160, 200), a3);
    drawTextAligned(c, FONT_XS, 0, 436, W, Align::Center,
                    "An unofficial fan project. Not affiliated with or endorsed by Asmodee or Fantasy Flight Games.", rgb(150, 142, 180), a3);
    vignette(c, 0.4f);
    if (u < 0.25) washWhite(c, float(1.0 - u / 0.25), rgb(255, 245, 255));
    const double fadeFrom = kLast - 1.4;
    if (x.T > fadeFrom) fadeBlack(c, float((x.T - fadeFrom) / 1.4));
}

std::vector<Shot> shots() {
    return {
        {"cold", 0.0, kBoom, shotColdOpen, 683, 384},
        {"title", kBoom, kA1, shotTitle},
        {"galaxy", kA1, kA2, shotGalaxy},
        {"deal", kA2, 53.60, shotDeal},
        {"betrayal", 53.60, kB, shotBetrayal},
        {"expand", kB, 65.59, shotExpand},
        {"fracture", 65.59, 69.59, shotFracture},
        {"twilight", 69.59, 73.59, shotTwilight},
        {"fog", 73.59, kC, shotFog},
        {"warsun", kC, 89.49, shotWarSun},
        {"battlefield", 89.49, kD, shotBattlefield},
        {"space", kD, 101.49, shotSpace},
        {"ground", 101.49, kEnd, shotGround},
        {"end", kEnd, kLast, shotEnd},
    };
}

void savePpmT(const Canvas& c, const std::string& path) {
    imgcache::nextFrame();
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", c.pw(), c.ph());
    std::vector<unsigned char> row(size_t(c.pw()) * 3);
    for (int y = 0; y < c.ph(); ++y) {
        for (int xx = 0; xx < c.pw(); ++xx) {
            const uint32_t p = c.pixels()[y * c.pw() + xx];
            row[size_t(xx) * 3] = uint8_t(p >> 16);
            row[size_t(xx) * 3 + 1] = uint8_t(p >> 8);
            row[size_t(xx) * 3 + 2] = uint8_t(p);
        }
        std::fwrite(row.data(), 1, row.size(), f);
    }
    std::fclose(f);
}

}  // namespace

int trailerRender(const std::string& outDir) {
    {  // the PC picture: 854 x 480 game units at 2.25 = 1922 x 1080 (cropped to 1920 by ffmpeg)
        if (!std::getenv("TI4_SCALE")) Canvas::screenScale() = 2.25f;
        else Canvas::screenScale() = float(std::atof(std::getenv("TI4_SCALE")));
        theme::screenWRef() = std::getenv("TI4_SCREENW") ? std::atoi(std::getenv("TI4_SCREENW")) : 854;
    }
    const float scale = Canvas::screenScale();
    const int W = theme::screenWRef();
    std::set<int> want;
    if (const char* e = std::getenv("TI4_TRAILER_SHOTS")) {
        std::string s = e;
        size_t i = 0;
        while (i < s.size()) {
            const size_t j = s.find(',', i);
            want.insert(std::atoi(s.substr(i, j == std::string::npos ? std::string::npos : j - i).c_str()));
            if (j == std::string::npos) break;
            i = j + 1;
        }
    }
    std::vector<double> stills;
    if (const char* e = std::getenv("TI4_TRAILER_STILLS")) {
        std::string s = e;
        size_t i = 0;
        while (i < s.size()) {
            const size_t j = s.find(',', i);
            stills.push_back(std::atof(s.substr(i, j == std::string::npos ? std::string::npos : j - i).c_str()));
            if (j == std::string::npos) break;
            i = j + 1;
        }
    }
    const std::vector<Shot> list = shots();
    int made = 0;
    for (size_t k = 0; k < list.size(); ++k) {
        if (!want.empty() && !want.count(int(k))) continue;
        const Shot& sh = list[k];
        const int f0 = int(std::lround(sh.from * kFps)), f1 = int(std::lround(sh.to * kFps));
        // stills: only shots that hold one, drawn up to the last still in them
        std::vector<int> stillFrames;
        for (double s : stills) {
            const int fr = int(std::lround(s * kFps));
            if (fr >= f0 && fr < f1) stillFrames.push_back(fr);
        }
        if (!stills.empty() && stillFrames.empty()) continue;
        const int last = stills.empty() ? f1 : *std::max_element(stillFrames.begin(), stillFrames.end()) + 1;
        Canvas c(sh.uw ? sh.uw : W, sh.uh ? sh.uh : 480, sh.uh ? 1080.f / float(sh.uh) : scale);
        FILE* pipe = nullptr;
        char tmp[512], out[512];
        std::snprintf(out, sizeof out, "%s/shot_%02d.mp4", outDir.c_str(), int(k));
        std::snprintf(tmp, sizeof tmp, "%s/shot_%02d.part.mp4", outDir.c_str(), int(k));
        if (stills.empty()) {
            const int cropX = (c.pw() - 1920) / 2;
            char cmd[1400];
            std::snprintf(cmd, sizeof cmd,
                          "ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r %d -i - -vf crop=1920:1080:%d:0 "
                          "-c:v libx264 -crf 17 -preset veryfast -pix_fmt yuv420p -r %d '%s'",
                          c.pw(), c.ph(), kFps, std::max(0, cropX), kFps, tmp);
            pipe = popen(cmd, "w");
            if (!pipe) return 0;
        }
        std::vector<unsigned char> buf(size_t(c.pw()) * size_t(c.ph()) * 3);
        const uint32_t t0 = monotonicMs();
        for (int fr = f0; fr < last; ++fr) {
            Ctx x;
            x.T = double(fr) / kFps;
            x.u = x.T - sh.from;
            x.frame = fr - f0;
            x.now = 100000u + uint32_t(x.T * 1000.0);
            c.resetView();
            c.setClip(Rect{0, 0, c.fullWidth(), c.height()});
            sh.draw(c, x);
            c.resetView();
            if (pipe) {
                const uint32_t* p = c.pixels();
                for (size_t i = 0, n = size_t(c.pw()) * size_t(c.ph()); i < n; ++i) {
                    buf[i * 3] = uint8_t(p[i] >> 16);
                    buf[i * 3 + 1] = uint8_t(p[i] >> 8);
                    buf[i * 3 + 2] = uint8_t(p[i]);
                }
                std::fwrite(buf.data(), 1, buf.size(), pipe);
            }
            if (std::find(stillFrames.begin(), stillFrames.end(), fr) != stillFrames.end()) {
                char nm[64];
                std::snprintf(nm, sizeof nm, "/still_%06d.ppm", int(std::lround(x.T * 1000.0)));
                savePpmT(c, outDir + nm);
                ++made;
            }
        }
        if (pipe) {
            const int rc = pclose(pipe);
            if (rc == 0 && std::rename(tmp, out) == 0) ++made;
            else std::printf("trailer: shot %d - ffmpeg failed (%d)\n", int(k), rc);
        }
        std::printf("trailer: shot %2d %-11s %6.2f - %6.2f s, %d frames, %.1f s\n", int(k), sh.name, sh.from, sh.to, last - f0,
                    double(monotonicMs() - t0) / 1000.0);
        std::fflush(stdout);
    }
    return made;
}
