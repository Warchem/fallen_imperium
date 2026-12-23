// (0.91.41, GitHub #30 "Mechs default to landing on unexplored hazardous planets": "When commiting units to multiple planets, it
// would be nice if the mechs you land were to default to the hazardous planet ... Note that the mech is landing on Loki (Cultural)
// instead of Ashtroth (Hazardous)") A planet nobody controls is explored when it's taken (LRR 35.1), and 9 of the hazardous deck's
// cards want a mech there (else an infantry is removed). TI4_UITEST_ONLY=hazardmech - systems with a hazardous planet and another
// planet, both nobody's, a carrier with 1 mech and 2 infantry in space; the landing suggestion (the computer's plan, which the
// Land screen shows first):
//  1. lands the mech on the hazardous planet, both planets get ground forces, and the plan is legal;
//  2. with enemy infantry on the other planet, the mech isn't taken from that fight: the plan is the one without the hazardous rule
//     (the AI dial hazmech=0, in a thread of its own) there, and each planet gets as many ground forces as without it;
//  3. a hazardous planet someone already controls isn't explored when taken: the plan is the one without the rule.
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <cstring>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "engine/data.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "engine/rng.h"
#include "engine/rules.h"

namespace {
// (Windows has no setenv; "" there removes the variable)
void hmSetenv(const char* k, const char* v) {
#ifdef _WIN32
    _putenv_s(k, v);
#else
    setenv(k, v, 1);
#endif
}
void hmUnsetenv(const char* k) {
#ifdef _WIN32
    _putenv_s(k, "");
#else
    unsetenv(k);
#endif
}
}  // namespace

int hazardMechTest() {
    using namespace ti;
    int bad = 0;
    auto report = [&](const std::string& what, bool ok, const std::string& detail = "") {
        std::printf("hazardmech: %s%s%s: %s\n", what.c_str(), detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    auto hazardous = [](const Game& g, int pl) {
        const PlanetDef& d = kPlanets[g.planets[size_t(pl)].def];
        return d.trait == Trait::Hazardous || d.trait2 == Trait::Hazardous;
    };
    int scenes = 0, defendedScenes = 0, ownedScenes = 0;
    for (uint64_t seed = 3001; seed < 3031 && scenes < 4; ++seed) {
        Engine e;
        Setup s;
        s.players = 4;
        s.human = -1;
        s.seed = seed;
        s.draft = 0;
        e.start(s);
        Rng rng(seed);
        for (int steps = 0; e.waiting() && steps < 4000; ++steps) {  // (into the game: the first action phase)
            if (e.game().phase == Phase::Action) break;
            if (!e.answer(aiAnswer(e.game(), e.decision(), rng))) break;
        }
        const Game& g0 = e.game();
        const int p = 0;
        for (int sys = 0; sys < int(g0.systems.size()); ++sys) {
            const SystemState& ss = g0.systems[size_t(sys)];
            if (ss.home >= 0 || ss.planets.size() < 2 || ss.custodians) continue;
            int haz = -1, other = -1;
            for (int16_t pl : ss.planets) {
                if (g0.planets[size_t(pl)].owner >= 0 || g0.planets[size_t(pl)].destroyed || isDMZ(g0, pl)) {
                    haz = other = -2;
                    break;
                }
                if (hazardous(g0, pl) && haz == -1) haz = pl;
                else if (!hazardous(g0, pl) && other == -1) other = pl;
            }
            if (haz < 0 || other < 0) continue;
            bool empty = true;
            for (int q = 0; q < kMaxPlayers; ++q) {
                empty &= ss.space[size_t(q)].empty();
                for (int16_t pl : ss.planets) empty &= g0.planets[size_t(pl)].units[size_t(q)].empty();
            }
            if (!empty) continue;
            ++scenes;
            auto plan = [&](const Game& g) {
                Decision d;
                d.player = p;
                d.kind = DecisionKind::Land;
                d.tag = Tag::LandForces;
                d.system = sys;
                d.planet = -1;
                Rng r(1);
                return aiAnswer(g, d, r);
            };
            auto count = [](const Answer& a, int pl, UnitType t) {
                int n = 0;
                for (size_t i = 0; i + 2 < a.data.size(); i += 3)
                    if (a.data[i] == pl && a.data[i + 1] == int(t)) n += a.data[i + 2];
                return n;
            };
            const std::string where = std::string(kPlanets[g0.planets[size_t(haz)].def].name) + " / " + kPlanets[g0.planets[size_t(other)].def].name;
            {  // 1
                Game g = g0;
                g.systems[size_t(sys)].space[p].add(UnitType::Carrier, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Mech, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Infantry, 2);
                const Answer a = plan(g);
                const std::string legal = checkLandPlan(g, p, sys, a.data);
                const int hm = count(a, haz, UnitType::Mech), om = count(a, other, UnitType::Mech);
                const int hi = count(a, haz, UnitType::Infantry), oi = count(a, other, UnitType::Infantry);
                report("1 the mech lands on the hazardous planet (" + where + ")",
                       hm == 1 && om == 0 && hi + hm > 0 && oi + om > 0 && legal.empty(),
                       "hazardous " + std::to_string(hm) + " mech + " + std::to_string(hi) + " inf, other " + std::to_string(om) + " mech + " +
                           std::to_string(oi) + " inf" + (legal.empty() ? "" : " - " + legal));
            }
            // the plans with and without the hazardous rule, each in a thread of its own (the dials and the AI's other per-thread
            // state read afresh, alike for both)
            auto threadPlan = [&](const Game& g, bool rule) {
                Answer out;
                const char* old = std::getenv("TI4_AITUNE");
                const std::string keep = old ? old : "";
                if (!rule) hmSetenv("TI4_AITUNE", (keep.empty() ? std::string("hazmech=0") : "hazmech=0," + keep).c_str());
                std::thread th([&]() { out = plan(g); });
                th.join();
                if (!rule) {
                    if (old) hmSetenv("TI4_AITUNE", keep.c_str());
                    else hmUnsetenv("TI4_AITUNE");
                }
                return out;
            };
            auto basePlan = [&](const Game& g) { return threadPlan(g, false); };
            auto same = [&](const Answer& a, const Answer& b, int pl) {
                return count(a, pl, UnitType::Mech) == count(b, pl, UnitType::Mech) && count(a, pl, UnitType::Infantry) == count(b, pl, UnitType::Infantry);
            };
            auto totals = [&](const Answer& a, const Answer& b) {
                for (int16_t pl : ss.planets)
                    if (count(a, pl, UnitType::Mech) + count(a, pl, UnitType::Infantry) != count(b, pl, UnitType::Mech) + count(b, pl, UnitType::Infantry))
                        return false;
                return true;
            };
            {  // (1b: against the plan without the rule - the same numbers on each planet)
                Game g = g0;
                g.systems[size_t(sys)].space[p].add(UnitType::Carrier, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Mech, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Infantry, 2);
                const Answer a = threadPlan(g, true), b = basePlan(g);
                report("1b each planet gets as many ground forces as without the rule", totals(a, b) && count(a, haz, UnitType::Mech) >= count(b, haz, UnitType::Mech),
                       "with it: hazardous " + std::to_string(count(a, haz, UnitType::Mech)) + " mech + " + std::to_string(count(a, haz, UnitType::Infantry)) +
                           " inf, other " + std::to_string(count(a, other, UnitType::Mech)) + " mech + " + std::to_string(count(a, other, UnitType::Infantry)) + " inf; without it: hazardous " + std::to_string(count(b, haz, UnitType::Mech)) + " mech + " + std::to_string(count(b, haz, UnitType::Infantry)) +
                           " inf, other " + std::to_string(count(b, other, UnitType::Mech)) + " mech + " + std::to_string(count(b, other, UnitType::Infantry)) + " inf");
            }
            if (defendedScenes < 2) {  // 2
                ++defendedScenes;
                Game g = g0;
                g.systems[size_t(sys)].space[p].add(UnitType::Carrier, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Mech, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Infantry, 3);
                g.planets[size_t(other)].units[1].add(UnitType::Infantry, 1);
                const Answer a = threadPlan(g, true), b = basePlan(g);
                report("2 enemy infantry on the other planet: the mech isn't taken from that fight", same(a, b, other) && totals(a, b) && checkLandPlan(g, p, sys, a.data).empty(),
                       "other " + std::to_string(count(a, other, UnitType::Mech)) + " mech + " + std::to_string(count(a, other, UnitType::Infantry)) + " inf (without the rule " +
                           std::to_string(count(b, other, UnitType::Mech)) + " + " + std::to_string(count(b, other, UnitType::Infantry)) + ")");
            }
            if (ownedScenes < 2) {  // 3
                ++ownedScenes;
                Game g = g0;
                g.systems[size_t(sys)].space[p].add(UnitType::Carrier, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Mech, 1);
                g.systems[size_t(sys)].space[p].add(UnitType::Infantry, 2);
                g.planets[size_t(haz)].owner = 2;  // (someone's, no units there: taken without a fight, not explored)
                const Answer a = threadPlan(g, true), b = basePlan(g);
                report("3 a hazardous planet someone controls: the plan without the rule", same(a, b, haz) && same(a, b, other),
                       std::to_string(count(a, haz, UnitType::Mech)) + " mech there");
            }
            break;  // (one system per game)
        }
    }
    report("scenes found", scenes >= 3, std::to_string(scenes) + " systems");
    std::printf("hazardmech: %d wrong\n", bad);
    return bad;
}
