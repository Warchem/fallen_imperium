// Players' reports on GitHub, checked on the engine (TI4_UITEST_ONLY=issues; 0.80.1).
// Issue #3 "Vuil'raith cannot build with their own captured units": the Vuil'raith with 2 dreadnoughts on the board and 3 of
// their own dreadnoughts captured by The Terror Between (on their faction sheet) produce a dreadnought at home - Amalgamation
// gives one of them back to produce it, so the production must be allowed.
#include <cstdio>
#include <string>
#include <vector>

#include "engine/data.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "engine/state.h"
#include "ai/ai.h"
#include "engine/rng.h"

using namespace ti;

int issueTests(const std::string& outDir) {
    (void)outDir;
    int problems = 0;
    for (int fixes : {34, 35}) {
        Setup s;
        s.players = 3;
        s.human = -1;
        s.autoplay = true;
        s.seed = 77;
        s.draft = 0;
        s.fixes = fixes;
        s.factions = {findFaction("cabal"), findFaction("sol"), findFaction("hacan")};
        Engine e;
        e.start(s);
        Game& g = e.g();
        const int p = 0;
        const int home = g.players[p].homeSystem;
        g.systems[size_t(home)].space[p].add(UnitType::Dreadnought, 2 - g.systems[size_t(home)].space[p].count(UnitType::Dreadnought));
        g.systems[size_t(home)].tokens = uint16_t(g.systems[size_t(home)].tokens | (1u << p));  // (no taking them back off the board)
        for (int i = 0; i < 3; ++i) g.players[p].captured.push_back(int16_t(p * 16 + int(UnitType::Dreadnought)));
        std::vector<int> plan(kUnitTypes + 1, 0);
        plan[int(UnitType::Dreadnought)] = 1;
        plan[kUnitTypes] = -1;
        const std::string err = checkProducePlan(g, p, home, plan, 20, 0, false, g.fixes >= 32);
        std::printf("issue #3 (fixes %d): dreadnoughts on the board %d, captured own %d, in reinforcements %d -> produce 1: %s\n", fixes,
                    unitsOnBoard(g, p, UnitType::Dreadnought), capturedFrom(g, p, UnitType::Dreadnought),
                    unitsAvailable(g, p, UnitType::Dreadnought), err.empty() ? "allowed" : ("refused - " + err).c_str());
        if (fixes >= 35 && !err.empty()) ++problems;
    }
    // (2026-11-25, the owner's tester) "Last Bastion selection of initial tech didn't trigger": a person seated as the Last
    // Bastion in a Thunder's Edge game must be asked for the starting technology (fixed in 0.43.0, fixes >= 2).
    {
        Setup s;
        s.players = 4;
        s.human = 0;
        s.seed = 91;
        s.draft = 0;
        s.modules = kModCodex | kModThundersEdge;
        s.factions = {findFaction("bastion"), findFaction("sol"), findFaction("hacan"), findFaction("xxcha")};
        Engine e;
        e.start(s);
        Rng rng(5);
        bool asked = false;
        for (int step = 0; step < 400 && e.waiting() && !asked; ++step) {
            const Decision& d = e.decision();
            if (d.player == 0 && d.tag == Tag::SetupTech) {
                asked = true;
                std::printf("Last Bastion (person, seat 0): asked \"%s\" with %d options:", d.prompt.c_str(), int(d.options.size()));
                for (const Option& o : d.options) std::printf(" %s;", o.label.c_str());
                std::printf("\n");
                break;
            }
            e.answer(aiAnswer(e.game(), d, rng));
        }
        if (!asked) {
            std::printf("Last Bastion (person, seat 0): NEVER ASKED for the starting technology\n");
            ++problems;
        }
    }
    // (2026-11-25, the owner's tester) "vuil'raith space docks do not have fixed production value of 5 instead they have res plus
    // 5": a Dimensional Tear on Acheron (4 resources) and one built on a non-home planet.
    {
        Setup s;
        s.players = 3;
        s.human = -1;
        s.autoplay = true;
        s.seed = 78;
        s.draft = 0;
        s.factions = {findFaction("cabal"), findFaction("sol"), findFaction("hacan")};
        for (int mods : {0, int(kModCodex | kModThundersEdge), int(kModCodex | kModThundersEdge | kModMonuments)}) {
            s.modules = mods;
            Engine e;
            e.start(s);
            Game& g = e.g();
            const int p = 0;
            const int home = g.players[p].homeSystem;
            std::printf("Vuil'raith (modules %d): %s production at home %d (Acheron resources %d)", mods,
                        unitDef(g, p, UnitType::SpaceDock).name, productionCapacity(g, p, home),
                        planetResources(g, g.systems[size_t(home)].planets[0]));
            if (productionCapacity(g, p, home) != 5) ++problems;
            // (0.91.19, fixes 62, owner 2026-12-13: "up to 9" through Warfare's secondary) one dock in the home system: 5, not 4 + 5;
            // Dimensional Tear II: 7; an older game (fixes 61) as it was
            {
                const int acheron = g.systems[size_t(home)].planets[0];
                const int dt1 = dockProduction(g, p, acheron);
                const int16_t keep = g.players[p].unit[int(UnitType::SpaceDock)];
                for (int u = 0; u < kUnitCount; ++u)
                    if (std::string(kUnits[u].key) == "cabal_spacedock2") g.players[p].unit[int(UnitType::SpaceDock)] = int16_t(u);
                const int dt2 = dockProduction(g, p, acheron);
                g.players[p].unit[int(UnitType::SpaceDock)] = keep;
                const uint8_t f = g.fixes;
                g.fixes = 61;
                const int old61 = dockProduction(g, p, acheron);
                g.fixes = f;
                std::printf("; Warfare's secondary at home: Dimensional Tear I %d, II %d (rules 61: %d)", dt1, dt2, old61);
                if (dt1 != 5 || dt2 != 7 || old61 != planetResources(g, acheron) + 5) ++problems;
            }
            // a planet with resources elsewhere, theirs, with a Dimensional Tear on it
            for (size_t sy = 0; sy < g.systems.size(); ++sy) {
                if (int(sy) == home || g.systems[sy].home >= 0 || g.systems[sy].planets.empty()) continue;
                const int pl = g.systems[sy].planets[0];
                if (planetResources(g, pl) < 2 || g.planets[size_t(pl)].owner >= 0) continue;
                g.planets[size_t(pl)].owner = int8_t(p);
                g.planets[size_t(pl)].units[p].add(UnitType::SpaceDock, 1);
                std::printf("; on %s (resources %d): %d\n", kPlanets[g.planets[size_t(pl)].def].name, planetResources(g, pl),
                            productionCapacity(g, p, int(sy)));
                if (productionCapacity(g, p, int(sy)) != 5) ++problems;
                break;
            }
        }
    }
    // (0.91.15, rules 60, GitHub #22) "The Council Keleres not offered a choice of faction components during setup": a person
    // playing the Keleres with the Mentak in the game (the Xxcha and the Argent free) and no home named in New Game is asked, and
    // gets the home they pick; at rules 59 nobody is asked
    for (int fixes : {60, 59}) {
        Setup s;
        s.players = 4;
        s.human = 0;
        s.seed = 4242;
        s.draft = 0;
        s.fixes = fixes;
        s.factions = {findFaction("keleres"), findFaction("mentak"), findFaction("sol"), findFaction("hacan")};
        Engine e;
        e.start(s);
        Rng rng(7);
        const int xx = findFaction("xxcha"), ar = findFaction("argent");
        bool asked = false, both = false;
        for (int step = 0; step < 60 && e.waiting(); ++step) {
            const Decision& d = e.decision();
            if (d.player == 0 && d.prompt.rfind("The Tribunii", 0) == 0) {
                asked = true;
                bool hx = false, ha = false;
                for (const Option& o : d.options) hx = hx || o.id == xx, ha = ha || o.id == ar;
                both = hx && ha && d.options.size() == 2;
                Answer a;
                a.picks = {xx};
                e.answer(a);
                continue;
            }
            e.answer(aiAnswer(e.game(), d, rng));
        }
        const Game& g = e.game();
        const int t = g.players[0].tribunii;
        const int h = g.players[0].homeSystem;
        const bool home = h >= 0 && &g.systems[size_t(h)].d() == &kSystems[size_t(kFactions[size_t(xx)].homeSystem)];
        std::printf("issue #22 (fixes %d): the Keleres player %s%s; home %s (%s)\n", fixes, asked ? "asked" : "not asked",
                    asked ? (both ? " (the Xxcha or the Argent Flight)" : " (WRONG CHOICES)") : "", t >= 0 ? kFactions[size_t(t)].name : "?",
                    home ? "the Xxcha home system" : "another home system");
        if (fixes >= 60 && !(asked && both && t == xx && home)) ++problems;
        if (fixes < 60 && asked) ++problems;
    }
    std::printf("issues: %d problems\n", problems);
    return problems == 0 ? 1 : 0;
}
