// (0.91.39, fixes 63, GitHub #28 "Pathing through Gravity Rifts": "The game will occasionally plot a course through a gravity rift
// even when you have sufficient movement to make it to a tile through another route. I had grav drive and was only moving a single
// ship 2 tiles away. One path had nothing in the tile, and the other path had a rift.") TI4_UITEST_ONLY=riftroute: a carrier (move
// 1) two systems from the active system, with Gravity Drive, one way through an empty system and one through a gravity rift:
//  - its automatic route is the empty system's, with the +1 (no rift roll); the games before (fixes 62) still go through the rift;
//  - the move plan (the carrier and its fighters) is fine and keeps those routes;
//  - two such carriers: Gravity Drive boosts only one, so the move takes the old routes (both through the rift) as before - it
//    isn't refused;
//  - Vuil'raith-style rifts the ship doesn't roll for, and Crucible, keep the rift (nothing to fear there, the +1 stays free).
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "engine/data.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "engine/rng.h"
#include "engine/rules.h"

int riftRouteTest() {
    using namespace ti;
    int bad = 0;
    auto report = [&](const std::string& what, bool ok, const std::string& detail = "") {
        std::printf("riftroute: %s%s%s: %s\n", what.c_str(), detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    int riftDef = -1;  // an empty gravity rift tile
    for (int k = 0; k < kSystemCount && riftDef < 0; ++k)
        if ((kSystems[k].anomalies & kRift) && kSystems[k].planetCount == 0) riftDef = k;
    report("a gravity rift tile to place", riftDef >= 0);
    if (riftDef < 0) return 1;
    int scenes = 0;
    for (uint64_t seed = 2801; seed < 2861 && scenes < 3; ++seed) {
        Engine e;
        Setup s;
        s.players = 4;
        s.human = -1;
        s.seed = seed;
        s.draft = 0;
        e.start(s);
        Rng rng(seed);
        for (int steps = 0; e.waiting() && steps < 20000; ++steps) {
            const Decision& d = e.decision();
            if (d.kind == DecisionKind::Move && d.system >= 0) break;
            if (!e.answer(aiAnswer(e.game(), d, rng))) break;
        }
        if (!e.waiting() || e.decision().kind != DecisionKind::Move) continue;
        Game g = e.game();
        const int p = e.decision().player, act = e.decision().system;
        if (!g.players[size_t(p)].hasTech(findTech("gd"))) g.players[size_t(p)].techs.push_back(int16_t(findTech("gd")));
        g.fixes = 63;
        auto passable = [&](int x) {  // nothing of anyone else's, no anomaly, not the active system
            if (x == act || g.systems[size_t(x)].isHyperlane() || g.systems[size_t(x)].home >= 0 || anomaliesFor(g, p, x)) return false;
            for (int q = 0; q < kMaxPlayers; ++q)
                if (q != p && !g.systems[size_t(x)].space[size_t(q)].empty()) return false;
            return true;
        };
        // a start two systems away, with two systems between it and the active system: the second becomes a gravity rift - a
        // scene where the carrier (move 1) gets there through the rift without the +1, and only with the +1 the other way
        int from = -1, viaSafe = -1, viaRift = -1;
        Game scene;
        for (size_t x = 0; x < g.systems.size() && from < 0; ++x) {
            if (!passable(int(x)) || g.systems[x].hasToken(p) || adjacentSystems(g, int(x), act)) continue;
            std::vector<int> mids;
            for (size_t m = 0; m < g.systems.size(); ++m)
                if (passable(int(m)) && adjacentSystems(g, int(x), int(m)) && adjacentSystems(g, int(m), act)) mids.push_back(int(m));
            for (size_t a1 = 0; a1 < mids.size() && from < 0; ++a1)
                for (size_t b1 = 0; b1 < mids.size() && from < 0; ++b1) {
                    if (a1 == b1) continue;
                    Game t = g;
                    t.systems[size_t(mids[b1])].def = int16_t(riftDef);
                    t.systems[size_t(x)].space[size_t(p)] = Force();
                    t.systems[size_t(x)].space[size_t(p)].add(UnitType::Carrier, 1);
                    t.systems[size_t(x)].space[size_t(p)].add(UnitType::Fighter, 2);
                    if (moveValue(t, p, int(x), UnitType::Carrier) != 1) continue;
                    Game old = t;
                    old.fixes = 62;
                    const Reach r0 = shipReach(old, p, int(x), act, UnitType::Carrier, moveBonusMax(old, p));
                    if (!r0.ok || !r0.viaRift || r0.needsBonus) continue;  // (the old way: the rift, no +1)
                    if (!shipReach(old, p, int(x), act, UnitType::Carrier, 0).ok) continue;
                    from = int(x), viaSafe = mids[a1], viaRift = mids[b1];
                    scene = t;
                }
        }
        if (from < 0) continue;
        g = scene;
        const int C = int(UnitType::Carrier), F = int(UnitType::Fighter);
        ++scenes;
        const std::string at = "seed " + std::to_string(seed);
        const Reach now = shipReach(g, p, from, act, UnitType::Carrier, moveBonusMax(g, p));
        report("the carrier's way: the empty system with Gravity Drive's +1, no rift roll", now.ok && !now.viaRift && now.needsBonus, at);
        const std::vector<int16_t> stops = flightStops(g, p, from, act, UnitType::Carrier, now.viaRift);
        report("the map's flight doesn't go through the rift", stops.size() == 1 && stops[0] != viaRift,
               stops.empty() ? std::string("no stops") : "via " + std::to_string(stops[0]) + " (the rift " + std::to_string(viaRift) + ", the other " +
                                                            std::to_string(viaSafe) + ")");
        {
            Game old = g;
            old.fixes = 62;
            const Reach was = shipReach(old, p, from, act, UnitType::Carrier, moveBonusMax(old, p));
            report("a game from before (fixes 62) still takes the rift", was.ok && was.viaRift && !was.needsBonus);
        }
        const std::vector<int> one = {from, -1, C, 1, from, -1, F, 2};
        report("the move (the carrier and its 2 fighters) is fine, its routes the new way",
               checkMovePlan(g, p, act, one).empty() && !movePlanOldRoutes(g, p, act, one), checkMovePlan(g, p, act, one));
        {  // two carriers: Gravity Drive boosts one ship - the old routes, as before (not refused)
            Game two = g;
            two.systems[size_t(from)].space[size_t(p)].add(UnitType::Carrier, 1);
            const std::vector<int> both = {from, -1, C, 2, from, -1, F, 2};
            report("two carriers: still allowed, both through the rift as before", checkMovePlan(two, p, act, both).empty() && movePlanOldRoutes(two, p, act, both),
                   checkMovePlan(two, p, act, both));
        }
        {  // Crucible: no roll in a rift this move - the rift way stays (the +1 stays free)
            Game cru = g;
            cru.fx.crucible = true;
            const Reach r = shipReach(cru, p, from, act, UnitType::Carrier, moveBonusMax(cru, p));
            report("with Crucible (no rift roll) the rift way stays, without the +1", r.ok && !r.needsBonus);
        }
    }
    report("scenes tried", scenes >= 2, std::to_string(scenes));
    std::printf("riftroute: %d wrong\n", bad);
    return bad;
}
