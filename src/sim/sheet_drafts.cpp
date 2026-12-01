// The faction overview's screens (0.88.2; drafts 2026-11-25, owner: "for the faction sheet redesign, do a draft first"): a 6-player
// Thunder's Edge game played by the computer to round 4, seen from seat 0 (the Yin Brotherhood, given a Sol Alliance and a Yin
// Ascendant alliance so the play area shows them), driven by button presses like a player (TI4_UITEST_ONLY=sheetdrafts;
// TI4_SCALE=2.25 TI4_SCREENW=854 for 1920 x 1080; TI4_SHEET_CLIP=1 also writes clip_NNNN.ppm, the highlight going round).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "core/input.h"
#include "engine/data.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "engine/rng.h"
#include "engine/state.h"
#include "gfx/canvas.h"
#include "gfx/image_cache.h"
#include "ui/decision_ui.h"
#include "ui/faction_table.h"
#include "ui/map_view.h"
#include "ui/widgets.h"
#include "ui/hits.h"
#include "ui/info_screens.h"
#include "ui/pcolors.h"
#include "ui/retro.h"
#include "ui/theme.h"

using namespace ti;

namespace {
void savePpmS(const Canvas& c, const std::string& path) {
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
// a button press, then a frame drawn (as in the game: the screen lays its items out while drawing)
void press(InfoScreen& s, Btn b, int W = 854) {
    Input in;
    in.beginFrame();
    in.handle(b, true, 100);
    s.update(in);
    in.beginFrame();
    in.handle(b, false, 150);
    s.update(in);
    Canvas c(W, 480, Canvas::screenScale());
    hits::clear();
    s.draw(c, 4000);
}
// (0.88.5) a mouse click as the app makes it: the press is A on what is under the pointer (hits::press), the release a few frames
// later only sets Mouse::click - which used to close the large view the press had just opened
void mouseClick(InfoScreen& s, float x, float y, int W) {
    Canvas c(W, 480, Canvas::screenScale());
    hits::clear();
    s.draw(c, 4000);
    const Btn b = hits::press(x, y);
    Input in;
    in.beginFrame();
    in.mouseState().active = true, in.mouseState().x = x, in.mouseState().y = y, in.mouseState().left = true, in.mouseState().leftPress = true;
    if (b != Btn::None) in.handle(b, true, 100);
    s.update(in);
    for (int f = 0; f < 3; ++f) {
        Input i2;
        i2.beginFrame();
        i2.mouseState().active = true, i2.mouseState().x = x, i2.mouseState().y = y, i2.mouseState().click = f == 0;
        if (f == 0 && b != Btn::None) i2.handle(b, false, 150);
        s.update(i2);
    }
}
}  // namespace

int sheetDraftScreens(const std::string& outDir) {
    const char* se = std::getenv("TI4_SCALE");
    const float scale = se ? std::max(1.f, float(std::atof(se))) : 1.f;
    const char* we = std::getenv("TI4_SCREENW");
    const int W = we ? std::max(640, std::atoi(we)) : 854;
    Canvas::screenScale() = scale;
    theme::screenWRef() = W;

    Setup s;
    s.players = 6;
    s.human = -1;
    s.autoplay = true;
    s.seed = std::getenv("TI4_SHEET_SEED") ? uint64_t(std::atoi(std::getenv("TI4_SHEET_SEED"))) : 4407;
    s.modules = kModCodex | kModThundersEdge;
    s.factions = {findFaction("yin"), findFaction("sol"), findFaction("hacan"), findFaction("letnev"), findFaction("xxcha"),
                  findFaction("naalu")};
    Engine e;
    e.start(s);
    Rng rng(11);
    for (int step = 0; step < 200000 && e.waiting(); ++step) {
        const Game& gg = e.game();
        if (gg.round >= 4 && gg.phase == Phase::Action) break;
        e.answer(aiAnswer(gg, e.decision(), rng));
    }
    Game& g = e.g();
    const int yin = 0, sol = 1, hacan = 2;
    Player& y = g.players[size_t(yin)];
    // the things the screens should show: an exhausted agent, the commander unlocked, the hero still locked, a Sol Alliance, Yin Ascendant
    for (LeaderState& ls : y.leaders) {
        if (ls.leader < 0) continue;
        if (kLeaders[ls.leader].type == kAgent) ls.status = kExhausted;
        if (kLeaders[ls.leader].type == kCommander) ls.status = kReady;
        if (kLeaders[ls.leader].type == kHero) ls.status = kLocked;
    }
    bool hasAlliance = false;
    for (int16_t n : y.notesInPlay) hasAlliance = hasAlliance || (noteType(n) == kNoteAlliance && noteOwner(n) == sol);
    if (!hasAlliance) y.notesInPlay.push_back(makeNote(sol, kNoteAlliance));
    y.breakthrough = true;
    if (y.yinAlliances.empty()) y.yinAlliances.push_back(int8_t(g.players[size_t(hacan)].faction));
    std::printf("sheet drafts: round %d, Yin %d VP, %d techs, %d planets\n", g.round, int(y.vp), int(y.techs.size()),
                int(controlledPlanets(g, yin).size()));

    int n = 0;
    uint32_t now = 5000;
    auto shot = [&](InfoScreen& sc, const char* name) {
        now += 400;
        pcolours::setNow(now);
        Canvas c(W, 480, scale);
        hits::clear();
        sc.draw(c, now);
        savePpmS(c, outDir + "/" + name + ".ppm");
        ++n;
    };
    {  // your table: the units lifted, then the leaders; the leaders open; the units open; the play area open; technology open
        std::unique_ptr<InfoScreen> sc = factable::make(g, yin, -1, factable::kZUnits, false);
        shot(*sc, "overview_1_table_units");
        press(*sc, Btn::Left);
        shot(*sc, "overview_2_table_leaders");
        press(*sc, Btn::A);
        shot(*sc, "overview_3_open_leaders");
        press(*sc, Btn::B);
        press(*sc, Btn::Right);
        press(*sc, Btn::A);
        press(*sc, Btn::Right);
        shot(*sc, "overview_4_open_units");
        press(*sc, Btn::A);  // (0.88.5) the chosen unit, large
        shot(*sc, "overview_4b_look_unit");
        press(*sc, Btn::A);
        press(*sc, Btn::B);
        press(*sc, Btn::Down);
        press(*sc, Btn::A);
        shot(*sc, "overview_5_open_play");
        {  // (0.88.3, owner: "Anything I hover over in the Faction sheet's submenus it opens up automatically") the pointer swept over
           // the whole open area, every 12 units, as a mouse would: pointing chooses a card, it must never open one
            Canvas c0(W, 480, scale);
            hits::clear();
            sc->draw(c0, now);
            for (int y = 0; y < 480; y += 12)
                for (int x = 0; x < W; x += 12) hits::hover(float(x), float(y));
            Input in;
            in.beginFrame();
            sc->update(in);
            shot(*sc, "overview_5b_play_after_sweep");
        }
        press(*sc, Btn::Y);
        shot(*sc, "overview_6_open_tech");
        mouseClick(*sc, 80.f, 160.f, W);  // (0.88.5, owner) a click on the breakthrough: still open once the button is let go
        shot(*sc, "overview_6b_break_clicked");
        press(*sc, Btn::A);
        press(*sc, Btn::Right);
        press(*sc, Btn::A);  // a technology, large
        shot(*sc, "overview_6c_look_tech");
        press(*sc, Btn::Right);  // the next one, still large
        shot(*sc, "overview_6d_look_next");
        press(*sc, Btn::A);
        press(*sc, Btn::Y);
        shot(*sc, "overview_7_open_planets");
        press(*sc, Btn::Y);
        press(*sc, Btn::Y);
        press(*sc, Btn::Y);
        shot(*sc, "overview_8_open_abilities");
        press(*sc, Btn::A);
        shot(*sc, "overview_8b_look_ability");
        press(*sc, Btn::A);
        press(*sc, Btn::Y);
        shot(*sc, "overview_9_open_tokens");
        press(*sc, Btn::R1);
        shot(*sc, "overview_10_sol_tokens");
        press(*sc, Btn::B);
        shot(*sc, "overview_11_sol_table");
    }
    {  // (0.88.2, tester: "showing who can vote") the web before a vote: a 6-player game with the Nekro, to its first agenda;
       // seat 0 asked whether to negotiate. For the picture one player has played a rider (display only: Game::voteWhy).
        Setup s2;
        s2.players = 6;
        s2.human = -1;
        s2.autoplay = true;
        s2.seed = 512;
        s2.modules = kModCodex;
        s2.factions = {findFaction("sol"), findFaction("nekro"), findFaction("hacan"), findFaction("xxcha"), findFaction("letnev"),
                       findFaction("jolnar")};
        Engine e2;
        e2.start(s2);
        Rng rng2(5);
        bool found = false;
        for (int step = 0; step < 400000 && e2.waiting(); ++step) {
            const Game& gg = e2.game();
            const Decision& d = e2.decision();
            if (gg.currentAgenda >= 0 && d.tag == Tag::Negotiate && d.player == 0) {
                found = true;
                break;
            }
            e2.answer(aiAnswer(gg, d, rng2));
            e2.takeEvents();
        }
        if (found) {
            Game& g2 = e2.g();
            if (g2.voteWhy[4] == kVoteFree) g2.voteWhy[4] = kVoteRider;
            MapView map;
            map.setViewport(Rect{0, 22, 420, 430});
            std::unique_ptr<DecisionUI> ui = makeDecisionUI(g2, e2.decision(), map);
            for (Btn b : {Btn::Right, Btn::Right}) {  // onto a player who may not vote
                Input in;
                in.beginFrame();
                in.handle(b, true, 100);
                ui->update(in, 100);
            }
            Canvas c(W, 480, scale);
            hits::clear();
            drawSpaceBackground(c, false);
            map.draw(c, g2, 0);
            ui->draw(c, 0);
            drawHintBar(c, ui->hints());
            savePpmS(c, outDir + "/votes_web.ppm");
            for (int q = 0; q < g2.numPlayers; ++q) std::printf("votes: %s %s\n", playerName(g2, q).c_str(), voteBlock(g2, q).c_str());
            ++n;
        } else {
            std::printf("votes: no vote reached\n");
        }
    }
    // a short clip: the highlight moving round the table (frames clip_NNNN.ppm, 25 a second)
    if (std::getenv("TI4_SHEET_CLIP")) {
        std::unique_ptr<InfoScreen> sc = factable::make(g, yin, -1, factable::kZLeaders, false);
        const Btn route[7] = {Btn::Up, Btn::Right, Btn::Right, Btn::Left, Btn::Left, Btn::Down, Btn::Up};
        int f = 0;
        for (Btn b : route)
            for (int k = 0; k < 22; ++k, ++f) {
                if (k == 0) press(*sc, b);
                const uint32_t t = 9000u + uint32_t(f) * 40u;
                pcolours::setNow(t);
                Canvas c(W, 480, scale);
                hits::clear();
                sc->draw(c, t);
                char buf[64];
                std::snprintf(buf, sizeof buf, "/clip_%04d.ppm", f);
                savePpmS(c, outDir + buf);
            }
    }
    return n;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Fog of war MOCK-UP (owner 2026-11-25 19:21: "How about we make it a Homebrew specific Galactic event? ... how would the fog of war
// look like?"). Not a game feature: a 6-player game played to round 4, seen by seat 0. Three pictures of the same map, the same
// camera - fog_real (everything), fog_hidden (other players' units and command tokens removed from the systems seat 0 can't see),
// fog_mask (the unseen systems in white) - and fog_info.txt (the "last seen" fleet). tools-side, a script mixes them into the
// mock-up (the mist, the edge of what you see, the ghost of the last fleet seen). TI4_UITEST_ONLY=fogmock.
int fogMockScreens(const std::string& outDir) {
    const char* se = std::getenv("TI4_SCALE");
    const float scale = se ? std::max(1.f, float(std::atof(se))) : 1.f;
    const char* we = std::getenv("TI4_SCREENW");
    const int W = we ? std::max(640, std::atoi(we)) : 854;
    Canvas::screenScale() = scale;
    theme::screenWRef() = W;
    Setup s;
    s.players = 6;
    s.human = -1;
    s.autoplay = true;
    s.aiLevel = 3;
    s.seed = std::getenv("TI4_FOG_SEED") ? uint64_t(std::atoi(std::getenv("TI4_FOG_SEED"))) : 9021;
    s.modules = kModCodex;
    s.factions = {findFaction("hacan"), findFaction("sol"), findFaction("letnev"), findFaction("jolnar"), findFaction("sardakk"),
                  findFaction("xxcha")};
    Engine e;
    e.start(s);
    Rng rng(7);
    const int round = std::getenv("TI4_FOG_ROUND") ? std::atoi(std::getenv("TI4_FOG_ROUND")) : 4;
    for (int step = 0; step < 400000 && e.waiting(); ++step) {
        const Game& gg = e.game();
        if (gg.round >= round && gg.phase == Phase::Action && gg.activePlayer == 0) break;
        e.answer(aiAnswer(gg, e.decision(), rng));
        e.takeEvents();
    }
    const Game& g = e.game();
    int me = 0;  // the seat whose home is lowest on the screen (where the game puts you)
    {
        MapView m0;
        m0.setViewport(Rect{0, 0, W, 480});
        m0.fitTo(g, Rect{0, 0, W, 480});
        float best = -1e9f;
        for (int q = 0; q < g.numPlayers; ++q) {
            float x, y, sz;
            if (g.players[size_t(q)].homeSystem >= 0 && m0.systemAt(g, g.players[size_t(q)].homeSystem, x, y, sz) && y > best) best = y, me = q;
        }
    }
    // what seat 0 sees: systems with its units or planets, and every system next to one with its ships or a PDS
    const int ns = int(g.systems.size());
    std::vector<char> seen(size_t(ns), 0);
    for (int i = 0; i < ns; ++i) {
        const SystemState& sy = g.systems[size_t(i)];
        bool here = !sy.space[size_t(me)].empty() || sy.home == me, eyes = !sy.space[size_t(me)].empty();
        for (int16_t x : sy.planets) {
            const PlanetState& ps = g.planets[size_t(x)];
            if (ps.owner == me || !ps.units[size_t(me)].empty()) here = true;
            if (ps.units[size_t(me)].count(UnitType::PDS) > 0) eyes = true;
        }
        if (here) seen[size_t(i)] = 1;
        if (eyes)
            for (int16_t a : sy.adj) seen[size_t(a)] = 1;
    }
    Game fog = g;
    int ghost = -1, ghostShips = 0;
    for (int i = 0; i < ns; ++i) {
        if (seen[size_t(i)]) continue;
        SystemState& sy = fog.systems[size_t(i)];
        int ships = 0;
        for (int q = 0; q < kSides; ++q)
            if (q != me) {
                for (int t = 0; t < kUnitTypes; ++t) ships += g.systems[size_t(i)].space[size_t(q)].n[t];
                sy.space[size_t(q)] = Force{};
                for (int16_t x : sy.planets) fog.planets[size_t(x)].units[size_t(q)] = Force{};
            }
        sy.tokens = uint16_t(sy.tokens & (1u << me));
        bool border = false;  // the "last seen" fleet: the biggest one just past the edge of what seat 0 sees
        for (int16_t a : g.systems[size_t(i)].adj) border = border || seen[size_t(a)];
        if (border && ships > ghostShips && !g.systems[size_t(i)].offBoard) ghost = i, ghostShips = ships;
    }
    int nseen = 0;
    for (char v : seen) nseen += v;
    std::printf("fog mock-up: round %d, seat %d (%s) sees %d of %d systems, last-seen fleet in system %d (%d ships)\n", g.round, me, playerName(g, me).c_str(), nseen, ns, ghost,
                ghostShips);
    int n = 0;
    const int keep = retro::tileset();
    std::string info;
    for (int ts : {retro::kSimplistic, retro::kVoidfall}) {
        retro::setTileset(ts);
        const std::string tag = ts == retro::kSimplistic ? "simple" : "voidfall";
        MapView map;
        map.setViewport(Rect{0, 0, W, 480});
        map.setInfoTiles(false);
        map.fitTo(g, Rect{0, 0, W, 480});
        map.setViewer(me);
        const uint32_t now = 23000;
        pcolours::setNow(now);
        for (int pass = 0; pass < 4; ++pass) {
            Canvas c(W, 480, scale);
            if (pass < 2) {
                drawSpaceBackground(c, false);
                map.draw(c, pass == 0 ? g : fog, now);
            } else {
                c.fillRect(0, 0, W, 480, rgb(0, 0, 0));
                for (int i = 0; i < ns; ++i) {
                    if ((pass == 2) == bool(seen[size_t(i)]) || g.systems[size_t(i)].offBoard) continue;  // (2 the unseen, 3 the seen)
                    float x, y, sz, xs[6], ys[6];
                    if (!map.systemAt(g, i, x, y, sz)) continue;
                    for (int k = 0; k < 6; ++k) {
                        const float a = 3.14159265f / 3.f * float(k);
                        xs[k] = x + sz * std::cos(a);
                        ys[k] = y + sz * std::sin(a);
                    }
                    c.fillPolygon(xs, ys, 6, rgb(255, 255, 255));
                }
            }
            static const char* const kPass[4] = {"real", "hidden", "mask", "seen"};
            savePpmS(c, outDir + "/fog_" + tag + "_" + kPass[pass] + ".ppm");
            ++n;
        }
        float gx = 0, gy = 0, gs = 0;
        if (ghost >= 0) map.systemAt(g, ghost, gx, gy, gs);
        char buf[256];
        std::snprintf(buf, sizeof buf, "%s ghost %.1f %.1f %.1f scale %.4f round %d colour %06x ships %d\n", tag.c_str(), double(gx * scale),
                      double(gy * scale), double(gs * scale), double(scale), int(g.round),
                      unsigned(pcolours::base(g.players[size_t(me)].color) & 0xffffff), ghostShips);
        info += buf;
    }
    retro::setTileset(keep);
    if (FILE* f = std::fopen((outDir + "/fog_info.txt").c_str(), "w")) {
        std::fputs(info.c_str(), f);
        std::fclose(f);
    }
    return n;
}
