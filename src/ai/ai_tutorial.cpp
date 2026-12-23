// (0.91.47, owner 2026-12-19, the "3-Player Tutorial" doc - "How the opponents are scripted") The tutorial's computer players:
// Easy bots with a few set moves in rounds 1 to 3, so the lessons that depend on them come on time. Everything else they decide
// themselves; a set move that doesn't fit (the person took the card it wanted, the ships aren't there) falls back to their own
// choice. Only when Game::tutorial (Setup::tutorial) - no other game sees any of this.
//
//   Round 1  The Hacan pick Trade and use it first (lesson 13, following a card), then take Accoen and Jeol Ir next to their home
//            with ONE carrier and an infantry on each planet - a lone carrier between you and them, a fight you can win if you
//            choose it (lessons 20, 21). The Xxcha pick Diplomacy. Both take the planets on their own side.
//   Round 2  The Hacan's main carrier works toward Mecatol Rex (Mellon and Zohbat, then Dal Bootha and Xxehan); nobody moves
//            into or out of the lone carrier's system.
//   Round 3  The Hacan land on Mecatol Rex and remove the custodians - 6 influence, trade goods count (lessons 22, 23). (The doc
//            planned the Xxcha; on the fixed map their carrier is 4 moves from Mecatol Rex and can't arrive before round 4 - the
//            Hacan are 3 moves away.)
//   Always   A safe start: until round 4 no computer player activates a system with your ships, ground forces or planets, or
//            plays an action card (so none lands on you).
#include <algorithm>
#include <deque>
#include <vector>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/data.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "engine/state.h"

namespace ti {

Answer aiAnswer(const Game& g, const Decision& d, Rng& rng);

namespace {

thread_local bool tInside = false;  // (asking the bot's own choice from inside a set move)

bool tutHuman(const Game& g, int q) { return q >= 0 && q < g.numPlayers && g.players[size_t(q)].human; }

// a person has something in this system: ships, ground forces or a planet
bool touchesPerson(const Game& g, int sys) {
    const SystemState& s = g.systems[size_t(sys)];
    for (int q = 0; q < g.numPlayers; ++q) {
        if (!tutHuman(g, q)) continue;
        if (s.space[size_t(q)].total() > 0) return true;
        for (int16_t pl : s.planets)
            if (g.planets[size_t(pl)].owner == q || g.planets[size_t(pl)].units[size_t(q)].total() > 0) return true;
    }
    return false;
}

int seatOf(const Game& g, const char* faction) {
    for (int q = 0; q < g.numPlayers; ++q)
        if (isFaction(g, q, faction)) return q;
    return -1;
}

// moves between systems (adjacency: hyperlanes and wormholes count; the hexes' own distance doesn't on a 3-player map)
std::vector<int> stepsFrom(const Game& g, int from) {
    std::vector<int> d(g.systems.size(), 99);
    if (from < 0) return d;
    std::deque<int> q{from};
    d[size_t(from)] = 0;
    while (!q.empty()) {
        const int a = q.front();
        q.pop_front();
        for (int16_t b : g.systems[size_t(a)].adj)
            if (d[size_t(b)] == 99) d[size_t(b)] = d[size_t(a)] + 1, q.push_back(b);
    }
    return d;
}

// the Hacan's lone carrier: the system next to their home nearest the person, with two planets or more (Accoen, Jeol Ir)
int loneSystem(const Game& g) {
    const int h = seatOf(g, "hacan");
    int person = -1;
    for (int q = 0; q < g.numPlayers; ++q)
        if (tutHuman(g, q)) person = q;
    if (h < 0 || person < 0) return -1;
    const int home = g.players[size_t(h)].homeSystem, theirs = g.players[size_t(person)].homeSystem;
    if (home < 0 || theirs < 0) return -1;
    const std::vector<int> d = stepsFrom(g, theirs);
    int best = -1, bestScore = -1000;
    for (int16_t n : g.systems[size_t(home)].adj) {
        const SystemState& s = g.systems[size_t(n)];
        if (s.planets.size() < 2 || kSystems[s.def].anomalies) continue;
        const int score = int(s.planets.size()) * 10 - d[size_t(n)] * 30;
        if (score > bestScore) bestScore = score, best = n;
    }
    return best;
}

// the Hacan's road to Mecatol Rex: home, then each system on the way (no anomalies), Mecatol Rex last
std::vector<int> mecatolRoad(const Game& g) {
    const int h = seatOf(g, "hacan"), mec = g.mecatol();
    if (h < 0 || mec < 0) return {};
    const int home = g.players[size_t(h)].homeSystem, lone = loneSystem(g);
    std::vector<int> from(g.systems.size(), -2);
    std::deque<int> q{home};
    from[size_t(home)] = -1;
    while (!q.empty()) {
        const int a = q.front();
        q.pop_front();
        if (a == mec) break;
        for (int16_t b : g.systems[size_t(a)].adj) {
            if (from[size_t(b)] != -2 || b == lone || (kSystems[g.systems[size_t(b)].def].anomalies && b != mec)) continue;
            from[size_t(b)] = a;
            q.push_back(b);
        }
    }
    if (from[size_t(mec)] == -2) return {};
    std::vector<int> road;
    for (int x = mec; x >= 0; x = from[size_t(x)]) road.push_back(x);
    std::reverse(road.begin(), road.end());
    return road;  // [home, step 1, step 2, ..., Mecatol Rex]
}

bool valid(const Decision& d, const Answer& a) { return !d.validate || d.validate(a).empty(); }

Answer pick1(int id) {
    Answer a;
    a.picks.push_back(id);
    return a;
}
bool hasOpt(const Decision& d, int id) {
    for (const Option& o : d.options)
        if (o.id == id && o.enabled) return true;
    return false;
}

}  // namespace

bool aiTutorialBot(const Game& g, int p) { return g.tutorial && g.round <= 3 && p >= 0 && p < g.numPlayers && !g.players[size_t(p)].human; }

// may this bot activate the system now? (the safe start; the lone carrier left alone)
bool aiTutorialSystemOk(const Game& g, int p, int sys) {
    if (!aiTutorialBot(g, p)) return true;
    if (touchesPerson(g, sys)) return false;
    if (g.round >= 2 && sys == loneSystem(g)) return false;  // (nobody joins the lone carrier)
    if (sys == g.mecatol() && g.round < 3) return false;    // (Mecatol Rex waits for round 3: one thing at a time)
    return true;
}

// does this move keep the set pieces in place? (rounds 2 and 3: nothing leaves the lone carrier's system)
bool aiTutorialMoveOk(const Game& g, int p, const std::vector<int>& move) {
    if (!aiTutorialBot(g, p) || g.round < 2) return true;
    const int lone = loneSystem(g);
    for (size_t i = 0; i + 3 < move.size(); i += 4)
        if (move[i] == lone) return false;
    return true;
}
void aiTutorialFixMove(const Game& g, int p, std::vector<int>& move) {
    if (!aiTutorialBot(g, p) || g.round < 2) return;
    const int lone = loneSystem(g);
    std::vector<int> kept;
    for (size_t i = 0; i + 3 < move.size(); i += 4)
        if (move[i] != lone) kept.insert(kept.end(), move.begin() + long(i), move.begin() + long(i) + 4);
    move.swap(kept);
}

// a system the script wants this bot to activate now (-1: its own choice)
int aiTutorialWanted(const Game& g, int p) {
    if (!aiTutorialBot(g, p) || !isFaction(g, p, "hacan")) return -1;
    const int home = g.players[size_t(p)].homeSystem, lone = loneSystem(g);
    const std::vector<int> road = mecatolRoad(g);
    if (g.round <= 2 && lone >= 0 && !g.systems[size_t(lone)].hasToken(p) && g.systems[size_t(lone)].space[size_t(p)].total() == 0 &&
        home >= 0 && !g.systems[size_t(home)].hasToken(p) && g.systems[size_t(home)].space[size_t(p)].count(UnitType::Carrier) >= 1)
        return lone;
    // the road: the next system after the furthest one where a Hacan carrier is (home at first), Mecatol Rex not before round 3
    // (aiTutorialSystemOk) - from the system before it, with a carrier there that has (or, from home, can take on) ground forces
    int step = 1;
    for (size_t k = road.size(); k-- > 1;)
        if (g.systems[size_t(road[k])].space[size_t(p)].count(UnitType::Carrier) >= 1) {
            step = int(k) + 1;
            break;
        }
    if (road.size() >= 3 && step < int(road.size())) {
        const int want = road[size_t(step)], from = road[size_t(step - 1)];
        if (want == g.mecatol() && g.custodiansRemoved) return -1;
        if (g.systems[size_t(want)].hasToken(p) || g.systems[size_t(from)].hasToken(p)) return -1;
        const Force& f = g.systems[size_t(from)].space[size_t(p)];
        int gf = f.groundForces();
        if (step == 1)
            for (int16_t pl : g.systems[size_t(from)].planets) gf += g.planets[size_t(pl)].units[size_t(p)].count(UnitType::Infantry);
        if (f.count(UnitType::Carrier) >= 1 && gf >= 1) return want;
    }
    return -1;
}

// the set moves at the level of a question; false = the bot's own choice
bool aiTutorialAnswer(const Game& g, const Decision& d, Rng& rng, Answer& out) {
    const int p = d.player;
    if (tInside || !aiTutorialBot(g, p)) return false;
    const bool hacan = isFaction(g, p, "hacan"), xxcha = isFaction(g, p, "xxcha");
    switch (d.tag) {
        case Tag::StrategyPick:  // round 1, the first pick: the Hacan Trade, the Xxcha Diplomacy
            if (g.round == 1 && g.players[size_t(p)].cards.empty()) {
                const int want = hacan ? 4 : xxcha ? 1 : -1;
                if (want >= 0 && hasOpt(d, want)) {
                    out = pick1(want);
                    return true;
                }
            }
            return false;
        case Tag::ActionChoice: {
            // round 1: the Hacan use Trade first
            if (hacan && g.round == 1 && hasOpt(d, 14)) {
                out = pick1(14);
                return true;
            }
            // no action cards in rounds 1-3 (one could land on you): the bot's own choice, an action card turned into a tactical
            // action (or its turn's end)
            tInside = true;
            Answer own = aiAnswer(g, d, rng);
            tInside = false;
            if (!own.picks.empty() && own.picks[0] >= 1000 && own.picks[0] < 2000) {
                for (int alt : {0, 98, 99})
                    if (hasOpt(d, alt)) {
                        out = pick1(alt);
                        return true;
                    }
            }
            // the set move needs a tactical action: not a pass or an ended turn while it waits
            // (0.91.57: only when that system can be activated now - with you on it (Mecatol Rex taken before round 3) the bot
            // chose a tactical action, found nothing to activate, went back and chose it again, forever: the game froze)
            const int wanted = aiTutorialWanted(g, p);
            if (!own.picks.empty() && (own.picks[0] == 98 || own.picks[0] == 99) && hasOpt(d, 0) && wanted >= 0 &&
                canActivate(g, p, wanted) && aiTutorialSystemOk(g, p, wanted) && g.players[size_t(p)].tactic > 0) {
                out = pick1(0);
                return true;
            }
            out = own;
            return true;
        }
        case Tag::PlayActionCard:  // no action cards in rounds 1-3
            if (hasOpt(d, -1)) {
                out = pick1(-1);
                return true;
            }
            return false;
        case Tag::Movement: {
            if (!hacan) return false;
            const int lone = loneSystem(g), home = g.players[size_t(p)].homeSystem;
            const std::vector<int> road = mecatolRoad(g);
            int from = -1, takeHome = 0;
            if (g.round == 1 && d.system == lone && lone >= 0) from = home, takeHome = 1;  // the lone carrier: 1 infantry
            for (size_t k = 1; k < road.size() && from < 0; ++k)
                if (road[k] == d.system && g.systems[size_t(road[k - 1])].space[size_t(p)].count(UnitType::Carrier) >= 1)
                    from = road[k - 1], takeHome = k == 1 ? 3 : 0;
            if (from < 0 || g.systems[size_t(from)].hasToken(p) || g.systems[size_t(from)].space[size_t(p)].count(UnitType::Carrier) < 1)
                return false;
            Answer a;
            a.data = {from, -1, int(UnitType::Carrier), 1};
            int room = 4;  // (a carrier's capacity)
            const Force& f = g.systems[size_t(from)].space[size_t(p)];
            if (from != home || d.system != lone)
                for (UnitType t : {UnitType::Infantry, UnitType::Mech}) {
                    const int n = std::min(room, int(f.count(t)));
                    if (n > 0) a.data.insert(a.data.end(), {from, -1, int(t), n}), room -= n;
                }
            int want = std::min(room, takeHome);
            for (int16_t pl : g.systems[size_t(from)].planets) {
                if (want <= 0) break;
                const int n = std::min(want, int(g.planets[size_t(pl)].units[size_t(p)].count(UnitType::Infantry)));
                if (n <= 0) continue;
                a.data.insert(a.data.end(), {from, int(pl), int(UnitType::Infantry), n});
                want -= n;
            }
            if (a.data.size() <= 4 || !checkMovePlan(g, p, d.system, a.data, false, true).empty() || !valid(d, a)) return false;
            out = a;
            return true;
        }
        case Tag::LandForces: {
            if (!hacan || d.system < 0) return false;
            const int lone = loneSystem(g);
            const std::vector<int> road = mecatolRoad(g);
            const bool onRoad = std::find(road.begin() + (road.empty() ? 0 : 1), road.end(), d.system) != road.end();
            if (!(g.round == 1 && d.system == lone) && !onRoad) return false;
            const bool mecatol = d.system == g.mecatol();
            int inf = g.systems[size_t(d.system)].space[size_t(p)].count(UnitType::Infantry);
            // the lone carrier's infantry: the planet worth most; on the road: one on each planet, one kept aboard for Mecatol Rex;
            // on Mecatol Rex: all of them
            std::vector<int16_t> pls(g.systems[size_t(d.system)].planets.begin(), g.systems[size_t(d.system)].planets.end());
            std::sort(pls.begin(), pls.end(), [&](int16_t a, int16_t b) {
                return kPlanets[g.planets[size_t(a)].def].res + kPlanets[g.planets[size_t(a)].def].inf >
                       kPlanets[g.planets[size_t(b)].def].res + kPlanets[g.planets[size_t(b)].def].inf;
            });
            Answer a;
            for (int16_t pl : pls) {
                if (g.planets[size_t(pl)].owner == p) continue;
                const int keep = mecatol || d.system == lone ? 0 : 1;
                const int n = mecatol ? inf : std::min(1, inf - keep);
                if (n <= 0) break;
                a.data.insert(a.data.end(), {int(pl), int(UnitType::Infantry), n});
                inf -= n;
            }
            if (mecatol && a.data.empty()) return false;
            if (!valid(d, a)) return false;
            out = a;
            return true;
        }
        default: return false;
    }
}

}  // namespace ti
