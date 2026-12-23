// Fog of war checks and screens (0.89.88). TI4_UITEST_ONLY=fog
//   1. the fog changes nothing in the game: the same game with and without it plays the same answers (the logs match);
//   2. what the seat sees: every system out of sight has none of the others' units or command tokens in the hidden copy, the
//      units last seen there in the known copy; the seat's own systems are always in sight;
//   3. the feed and the Log screen leave out what happened out of sight; a save keeps the fog;
//   4. pictures: the game screen, the map in each tileset (zoomed out / in), a ghost system's expanded tile.
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>

#include "ai/ai.h"
#include "app/app.h"
#include "core/input.h"
#include "core/settings.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "game/fog.h"
#include "game/session.h"
#include "gfx/canvas.h"
#include "gfx/drawlist.h"
#include "gfx/image_cache.h"
#include "platform/platform.h"
#include "ui/map_view.h"
#include "ui/pcolors.h"
#include "ui/retro.h"
#include "ui/theme.h"
#include "ui/tile_view.h"
#include "ui/widgets.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);

namespace {
// (0.91.4) the game screen as the app shows it: it draws on the app's canvas (the interface size's), copied here; with the map
// recorded for the graphics card (TI4_FAKEMAP=1) that is laid under it (the fog test's pictures had been black since 0.91.0)
void drawGameF(Scene& scene, App& app, Canvas& c, uint32_t t) {
    app.testFrame();
    app.testMapFrame();
    scene.draw(app, c, t);
    if (app.testShowsSized() && &app.sizedCanvas() != &c && app.sizedCanvas().pw() == c.pw() && app.sizedCanvas().ph() == c.ph())
        c.pxCopy(app.sizedCanvas(), 0, 0);
    if (app.mapRecorded() && app.mapList().w == c.pw() && app.mapList().h == c.ph()) {
        Canvas out(c.fullWidth(), c.height(), c.scale(), c.pw(), c.ph());
        dl::composite(out, app.mapList(), c);
        c.pxCopy(out, 0, 0);
    }
}
void savePpmF(const Canvas& c, const std::string& path) {
    imgcache::nextFrame();
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", c.pw(), c.ph());
    for (int i = 0; i < c.pw() * c.ph(); ++i) {
        const uint32_t p = c.pixels()[i];
        const unsigned char v[3] = {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p)};
        std::fwrite(v, 1, 3, f);
    }
    std::fclose(f);
}
float scaleF() {
    const char* e = std::getenv("TI4_SCALE");
    const float v = e ? float(std::atof(e)) : 1.f;
    Canvas::screenScale() = v > 1.f ? v : 1.f;
    return v > 1.f ? v : 1.f;
}
int widthF() {
    const char* e = std::getenv("TI4_SCREENW");
    const int v = e ? std::max(640, std::min(1200, std::atoi(e))) : 854;
    theme::screenWRef() = v;
    return v;
}
ti::Setup fogSetup(bool fog) {
    ti::Setup s;
    s.players = 6;
    s.human = 0;
    s.aiLevel = 3;
    s.seed = std::getenv("TI4_FOG_SEED") ? uint32_t(std::atoi(std::getenv("TI4_FOG_SEED"))) : 9021u;
    s.modules = ti::kModCodex;
    s.fog = fog ? 1 : 0;
    return s;
}
// plays the session (the person's seat answered by the AI) until round `round`'s first question to the person in the action
// phase; returns the time reached (0: the game ended or got stuck)
uint32_t playTo(GameSession& sp, Scene* scene, App* app, int round, ti::Rng& rng) {
    Input in;
    for (uint32_t t = 1000; t < 1000 + 120u * 60u * 1000u; t += 40) {
        if (sp.over()) return 0;
        if (scene) {
            in.beginFrame();
            in.update(t);
            if (sp.holding()) {
                in.handle(Btn::A, true, t);
                scene->update(*app, in, t);
                in.beginFrame();
                in.update(t + 1);
                in.handle(Btn::A, false, t + 1);
            }
        } else if (sp.holding()) {
            sp.release();
        }
        if (sp.humanToAnswer()) {
            const ti::Game& g = sp.game();
            const ti::Decision& d = sp.engine().decision();
            if (g.round >= round && g.phase == ti::Phase::Action && d.tag == ti::Tag::ActionChoice) return t;
            std::string err;
            if (!sp.submit(ti::aiAnswer(g, d, rng), &err, t)) {
                std::printf("fog: the person's answer was refused: %s\n", err.c_str());
                return 0;
            }
        }
        if (scene) scene->update(*app, in, t);
        else sp.step(t, false);
    }
    return 0;
}
}  // namespace

int fogCheck(const std::string& outDir) {
    using namespace ti;
    const float scale = scaleF();
    const int W = widthF();
    int failed = 0, checks = 0;
    auto check = [&](bool ok, const std::string& what) {
        ++checks;
        if (!ok) ++failed;
        std::printf("fog: %-70s %s\n", what.c_str(), ok ? "ok" : "FAILED");
    };
    if (!std::getenv("TI4_SCREENW")) {  // (0.91.4: the app's canvas the same width as the pictures here)
#ifdef _WIN32
        _putenv_s("TI4_SCREENW", std::to_string(W).c_str());
#else
        setenv("TI4_SCREENW", std::to_string(W).c_str(), 1);
#endif
    }
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 2);
    App app(*plat, settings);
    const int round = std::getenv("TI4_FOG_ROUND") ? std::atoi(std::getenv("TI4_FOG_ROUND")) : 3;
    // 1. the same game without the fog (no screen)
    GameSession::savePath() = outDir + "/fog_plain.ti4";
    GameSession plain;
    plain.startNew(fogSetup(false));
    // (0.91.57) the Codex's Omega names as the game screen sets them for the second game - the log's leader names ("M'aban Ω")
    // follow them, and the first game has no screen to set them
    ti::setCodexTexts(ti::codexOn(plain.game()), plain.game().fixes >= 4);
    Rng r0(5);
    const bool plainOk = playTo(plain, nullptr, nullptr, round, r0) != 0;
    // ... and with it, on the game screen
    GameSession::savePath() = outDir + "/fog_save.ti4";
    std::unique_ptr<GameSession> session(new GameSession());
    session->startNew(fogSetup(true));
    GameSession* sp = session.get();
    std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
    Rng r1(5);
    const uint32_t t = playTo(*sp, scene.get(), &app, round, r1);
    check(plainOk && t != 0, "both games reach round " + std::to_string(round) + "'s action phase");
    if (!plainOk || !t) return 1;
    const Game& g = sp->game();
    check(g.fogOfWar && sp->fogOn(), "the fog is on (Setup::fog 1)");
    if (plain.game().log != g.log)  // (0.91.57) where the two games part: both logs in the output folder
        for (int k = 0; k < 2; ++k)
            if (std::FILE* f = std::fopen((outDir + (k ? "/log_fog.txt" : "/log_plain.txt")).c_str(), "w")) {
                for (const std::string& l : (k ? g : plain.game()).log) std::fprintf(f, "%s\n", l.c_str());
                std::fclose(f);
            }
    check(plain.game().log == g.log && plain.engine().answerCount() == sp->engine().answerCount(),
          "the fog changes nothing: the same answers, the same log (" + std::to_string(g.log.size()) + " lines)");
    // 2. what the seat sees
    const fog::View* fv = sp->fogView();
    check(fv != nullptr, "the fog view is there");
    if (!fv) return 1;
    const int me = sp->human();
    int seen = 0, unseen = 0, ghosts = 0, hiddenUnits = 0, leaks = 0, tokenLeaks = 0, ghostWrong = 0, ownMissing = 0;
    const Game& hid = fv->hidden();
    const Game& kn = fv->known();
    for (size_t i = 0; i < g.systems.size(); ++i) {
        const SystemState& sy = g.systems[i];
        bool mine = !sy.space[size_t(me)].empty();
        for (int16_t x : sy.planets) mine = mine || g.planets[size_t(x)].owner == me || !g.planets[size_t(x)].units[size_t(me)].empty();
        if (mine && !fv->sees(int(i))) ++ownMissing;
        if (fv->sees(int(i))) {
            ++seen;
            continue;
        }
        ++unseen;
        if (fv->remembers(int(i))) ++ghosts;
        for (int q = 0; q < kSides; ++q) {
            if (q == me) continue;
            hiddenUnits += sy.space[size_t(q)].total();
            if (!hid.systems[i].space[size_t(q)].empty()) ++leaks;
            for (int16_t x : sy.planets) {
                hiddenUnits += g.planets[size_t(x)].units[size_t(q)].total();
                if (!hid.planets[size_t(x)].units[size_t(q)].empty()) ++leaks;
            }
        }
        if (hid.systems[i].tokens & ~(1u << me)) ++tokenLeaks;
        if (kn.systems[i].tokens & ~(1u << me)) ++tokenLeaks;
        // the known copy: units only where something was seen
        bool any = false;
        for (int q = 0; q < kSides; ++q)
            if (q != me) any = any || !kn.systems[i].space[size_t(q)].empty();
        if (any && !fv->remembers(int(i))) ++ghostWrong;
    }
    std::printf("fog: round %d, seat %d sees %d of %d systems; %d units out of sight; %d systems remembered with units\n", g.round, me, seen,
                seen + unseen, hiddenUnits, ghosts);
    check(seen > 0 && unseen > 0, "some systems are in sight, some aren't");
    check(ownMissing == 0, "every system with your units or planets is in sight");
    check(leaks == 0, "no other player's unit shows out of sight (hidden copy)");
    check(tokenLeaks == 0, "no other player's command token shows out of sight");
    check(ghostWrong == 0, "the known copy has units only where some were seen");
    check(hiddenUnits > 0, "there is something to hide (other players' units out of sight)");
    // 3. the feed and the log
    check(sp->fogLog().size() < g.log.size(), "the Log screen leaves lines out (" + std::to_string(sp->fogLog().size()) + " of " +
                                                   std::to_string(g.log.size()) + ")");
    sp->save();
    {
        GameSession again;
        std::string err;
        const bool ok = again.loadSaved(&err);
        check(ok && again.game().fogOfWar && again.fogOn() && again.game().log == g.log, "a saved fog game loads with the fog on");
    }
    // 4. pictures
    int shots = 0;
    Canvas c(W, 480, scale);
    drawGameF(*scene, app, c, t);
    savePpmF(c, outDir + "/fog_game.ppm");
    ++shots;
    {  // R2: the map, the cursor moved off your systems (the side panel on a system out of sight)
        Input in;
        uint32_t tt = t + 2000;
        auto tap = [&](Btn b) {
            in.beginFrame();
            in.update(tt);
            in.handle(b, true, tt);
            scene->update(app, in, tt);
            tt += 40;
            in.beginFrame();
            in.update(tt);
            in.handle(b, false, tt);
            scene->update(app, in, tt);
            tt += 200;
        };
        tap(Btn::R2);
        for (int k = 0; k < 3; ++k) tap(Btn::Down);
        for (int k = 0; k < 3; ++k) tap(Btn::Left);
        drawGameF(*scene, app, c, tt);
        savePpmF(c, outDir + "/fog_game_peek.ppm");
        ++shots;
        tap(Btn::A);  // the expanded tile
        drawGameF(*scene, app, c, tt);
        savePpmF(c, outDir + "/fog_game_tile.ppm");
        ++shots;
        tap(Btn::B);
        tap(Btn::R2);
    }
    int ghostSys = -1, ghostN = 0;
    for (size_t i = 0; i < g.systems.size(); ++i)
        if (fv->remembers(int(i)) && fv->ghostShips(int(i)) + 1 > ghostN && !g.systems[i].offBoard) ghostSys = int(i), ghostN = fv->ghostShips(int(i)) + 1;
    const int keep = retro::tileset();
    for (int ts : {retro::kSimplistic, retro::kRetrowave, retro::kVoidfall}) {
        retro::setTileset(ts);
        const std::string tag = ts == retro::kSimplistic ? "simple" : ts == retro::kRetrowave ? "retro" : "voidfall";
        for (int zoom : {-1, 3}) {
            MapView map;
            map.setViewport(Rect{0, 0, W, 480});
            map.setInfoTiles(false);
            if (zoom < 0) {
                map.fitTo(g, Rect{0, 0, W, 480});
            } else {
                map.setZoom(zoom);
                map.setCursor(g, ghostSys >= 0 ? ghostSys : g.players[size_t(me)].homeSystem);
            }
            map.setViewer(me);
            const uint32_t now = 23000;
            pcolours::setNow(now);
            Canvas m(W, 480, scale);
            drawSpaceBackground(m, false);
            map.setFog(fv);
            map.draw(m, fv->hidden(), now);
            savePpmF(m, outDir + "/fog_map_" + tag + (zoom < 0 ? "_all" : "_z3") + ".ppm");
            ++shots;
            if (std::getenv("TI4_FOGBENCH")) {  // (test only) the map's draw time with and without the fog
                double best[2] = {1e9, 1e9};
                for (int rep = 0; rep < 4; ++rep)
                    for (int pass = 0; pass < 2; ++pass) {
                        map.setFog(pass ? fv : nullptr);
                        const uint32_t t0 = monotonicMs();
                        for (int k = 0; k < 30; ++k) map.draw(m, pass ? fv->hidden() : g, now + uint32_t(k) * 100u);
                        best[pass] = std::min(best[pass], double(monotonicMs() - t0) / 30.0);
                    }
                std::printf("fog: bench %s %s: %.2f ms a frame without, %.2f with fog\n", tag.c_str(), zoom < 0 ? "all" : "z3", best[0], best[1]);
            }
        }
    }
    retro::setTileset(keep);
    if (ghostSys >= 0) {
        Canvas m(W, 480, scale);
        m.clear(rgb(6, 8, 16));
        tileview::draw(m, fv->known(), ghostSys, Rect{20, 30, 600, 420}, 23000);
        savePpmF(m, outDir + "/fog_tile_ghost.ppm");
        ++shots;
        std::printf("fog: ghost system %d (%s), last seen round %d, %d ships\n", ghostSys, g.systems[size_t(ghostSys)].d().name,
                    fv->lastSeen(ghostSys), fv->ghostShips(ghostSys));
    }
    std::printf("fog: %d pictures; %d checks, %d failed\n", shots, checks, failed);
    std::remove((outDir + "/fog_plain.ti4").c_str());
    std::remove((outDir + "/fog_save.ti4").c_str());
    return failed;
}
