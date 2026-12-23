// TI4_UITEST_ONLY=tear: the Vuil'raith's Dimensional Tear ("Reaching Dark", owner's pick 2026-12-13) in every tileset - a
// Vuil'raith space dock put in an ordinary two-planet system next to their home: the tile close up and the map round it
// (tear_<tileset>_close.ppm / _map.ppm), and a check that the tear shows: the close-up against the same game without the dock
// must differ over a good part of the tile, not just the dock's mark. TI4_TEARFRAMES=n: n frames of each close-up (24 a second).
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

#include "ai/ai.h"
#include "engine/data.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "gfx/canvas.h"
#include "gfx/image_cache.h"
#include "ui/map_view.h"
#include "ui/retro.h"
#include "ui/theme.h"

namespace {
float scaleOf() {  // TI4_SCALE (as uitest.cpp)
    const char* v = std::getenv("TI4_SCALE");
    return v ? float(std::atof(v)) : 1.f;
}
void saveCrop(const Canvas& c, float x, float y, float w, float h, const std::string& path) {
    imgcache::nextFrame();
    const float k = float(c.pw()) / float(c.width());
    const int x0 = std::max(0, int(x * k)), y0 = std::max(0, int(y * k));
    const int x1 = std::min(c.pw(), int((x + w) * k)), y1 = std::min(c.ph(), int((y + h) * k));
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", x1 - x0, y1 - y0);
    std::vector<unsigned char> row(size_t(x1 - x0) * 3);
    for (int yy = y0; yy < y1; ++yy) {
        for (int xx = x0; xx < x1; ++xx) {
            const uint32_t v = c.pixels()[size_t(yy) * size_t(c.pw()) + size_t(xx)];
            row[size_t(xx - x0) * 3] = (unsigned char)((v >> 16) & 255);
            row[size_t(xx - x0) * 3 + 1] = (unsigned char)((v >> 8) & 255);
            row[size_t(xx - x0) * 3 + 2] = (unsigned char)(v & 255);
        }
        std::fwrite(row.data(), 1, row.size(), f);
    }
    std::fclose(f);
}
}  // namespace

int tearScreens(const std::string& outDir) {
    using namespace ti;
    Engine e;
    Setup s;
    s.players = 6;
    s.human = -1;
    s.seed = 4471;
    s.factions = {findFaction("cabal"), -1, -1, -1, -1, -1};
    e.start(s);
    Rng rng(9);
    for (int steps = 0; e.waiting() && steps < 60000 && !(e.game().round >= 2 && e.game().phase == Phase::Action); ++steps)
        if (!e.answer(aiAnswer(e.game(), e.decision(), rng))) break;
    Game g = e.game();
    const int cb = playerOfFaction(g, "cabal");
    if (cb < 0) return -1;
    int sys = -1;
    const int home = g.players[size_t(cb)].homeSystem;
    for (int16_t a : g.systems[size_t(home)].adj)
        if (sys < 0 && g.systems[size_t(a)].planets.size() == 2 && g.systems[size_t(a)].home < 0 && !g.systems[size_t(a)].d().anomalies) sys = a;
    for (size_t i = 0; i < g.systems.size() && sys < 0; ++i)
        if (g.systems[i].planets.size() == 2 && g.systems[i].home < 0 && !g.systems[i].d().anomalies && !g.systems[i].offBoard) sys = int(i);
    if (sys < 0) return -1;
    for (int q = 0; q < g.numPlayers; ++q) g.systems[size_t(sys)].space[size_t(q)] = {};
    const int pl = g.systems[size_t(sys)].planets[0];
    for (int q = 0; q < g.numPlayers; ++q) g.planets[size_t(pl)].units[size_t(q)] = {};
    g.planets[size_t(pl)].owner = int8_t(cb);
    Game bare = g;  // (the same, without the dock: no tear)
    g.planets[size_t(pl)].units[size_t(cb)].add(UnitType::SpaceDock, 1);
    const int frames = std::getenv("TI4_TEARFRAMES") ? std::atoi(std::getenv("TI4_TEARFRAMES")) : 0;
#ifdef _WIN32
    if (frames > 0) _mkdir((outDir + "/frames").c_str());
#else
    if (frames > 0) mkdir((outDir + "/frames").c_str(), 0755);
#endif
    static const char* kTag[retro::kTilesets] = {"simple", "retro", "voidfall", "hatred", "artificial", "classic"};
    int bad = 0, drawn = 0;
    for (int art = 0; art < retro::kTilesets; ++art) {
        if (!retro::tilesetAvailable(art)) continue;
        retro::setTileset(art);
        for (int zoom : {3, 1}) {
            auto render = [&](const Game& gg, Canvas& c, uint32_t until) {
                MapView map;
                map.setViewport(Rect{0, 0, 640, 480});
                map.setZoom(zoom);
                map.setCursor(gg, sys);
                map.pointAt(gg, home);
                for (uint32_t now = 4000; now <= until; now += 40) {  // (Voidfall builds a few tiles a frame)
                    c.clear(rgb(6, 8, 16));
                    map.draw(c, gg, now);
                }
                float x = 0, y = 0, size = 0;
                map.systemAt(gg, sys, x, y, size);
                return std::array<float, 3>{x, y, size};
            };
            Canvas c(640, 480, scaleOf()), b(640, 480, scaleOf());
            const std::array<float, 3> at = render(g, c, 6200);
            render(bare, b, 6200);
            const float x = at[0], y = at[1], size = at[2];
            const float w = std::min(640.f, size * (zoom == 3 ? 2.5f : 6.4f)), h = std::min(480.f, size * (zoom == 3 ? 2.2f : 4.6f));
            saveCrop(c, x - w / 2.f, y - h / 2.f, w, h, outDir + "/tear_" + kTag[art] + (zoom == 3 ? "_close" : "_map") + ".ppm");
            ++drawn;
            if (zoom == 3) {  // the tear shows: pixels that differ within the tile against the game without the dock
                const float k = float(c.pw()) / float(c.width());
                int differ = 0, all = 0;
                for (int yy = int((y - size) * k); yy < int((y + size) * k); ++yy)
                    for (int xx = int((x - size) * k); xx < int((x + size) * k); ++xx) {
                        if (xx < 0 || yy < 0 || xx >= c.pw() || yy >= c.ph()) continue;
                        ++all;
                        const uint32_t p = c.pixels()[size_t(yy) * size_t(c.pw()) + size_t(xx)], q = b.pixels()[size_t(yy) * size_t(c.pw()) + size_t(xx)];
                        int d = 0;
                        for (int sh = 0; sh < 24; sh += 8) d = std::max(d, std::abs(int((p >> sh) & 255) - int((q >> sh) & 255)));
                        differ += d > 40;
                    }
                const double share = all ? 100.0 * differ / all : 0.0;
                std::printf("tear: %-10s the tear changes %.1f%% of its tile%s\n", kTag[art], share, share < 2.0 ? "  WRONG (too little)" : "");
                if (share < 2.0) ++bad;  // (without the tear: the dock's mark alone, well under 1%)
                for (int f = 0; f < frames; ++f) {
                    MapView map;
                    map.setViewport(Rect{0, 0, 640, 480});
                    map.setZoom(zoom);
                    map.setCursor(g, sys);
                    map.pointAt(g, home);
                    for (uint32_t now = 4000; now <= 6200; now += 400) map.draw(c, g, now);
                    const uint32_t now = 6200u + uint32_t(f) * 1000u / 24u;
                    c.clear(rgb(6, 8, 16));
                    map.draw(c, g, now);
                    char name[96];
                    std::snprintf(name, sizeof name, "/frames/tear_%s_%03d.ppm", kTag[art], f);
                    saveCrop(c, x - w / 2.f, y - h / 2.f, w, h, outDir + name);
                }
            }
        }
    }
    std::printf("tear: %d pictures, %d wrong\n", drawn, bad);
    return bad;
}
