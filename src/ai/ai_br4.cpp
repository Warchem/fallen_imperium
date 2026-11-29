// Computer players and the Qhet Republic (0.87.0): Ab::Qhet* (rules_br4.cpp). Called from aiFactionAnswer before aiBrAnswer.
// Rules of thumb; the engine checks every answer.
//   Black Ops          a secret objective while they hold fewer than 3 and the game has rounds left; a command token when the
//                      tactic pool runs low; else 2 action cards
//   Basilisk           2 infantry whenever a resource is free
//   Zhroth Khuvad      on themselves when a unit upgrade changes this tactical action (a fight, production, a carrier or
//                      dreadnought 2 systems away); on another player only when it was promised to them in a deal
//   Khuvad's upgrade   (any active player) the upgrade worth most here: the units of that type in and next to the system
//   Ghaist Asmora      always (an action for free)
//   Tvor Khage         when they hold control tokens of players whose units are within 2 systems of their fleets, early in
//                      the action phase, with tactic tokens left
//   Alloy Shipments    (its holder) against units that SUSTAIN DAMAGE or a hand of action cards; the 3 units most likely to hit
#include <algorithm>
#include <cstring>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/query.h"
#include "engine/rules.h"

namespace ti {

namespace {
Answer one(int id) {
    Answer a;
    a.picks.push_back(id);
    return a;
}
bool has(const Decision& d, int id) {
    for (const Option& o : d.options)
        if (o.enabled && o.id == id) return true;
    return false;
}
int dist(const Game& g, int a, int b) {
    if (a < 0 || b < 0) return 9;
    return hexDistance(g.systems[size_t(a)].pos, g.systems[size_t(b)].pos);
}
// the generic unit type a unit upgrade technology upgrades (-1 none)
int upgradedType(int t) {
    for (int u = 0; u < kUnitCount; ++u)
        if (kUnits[size_t(u)].tech == t && kUnits[size_t(u)].faction < 0) return int(kUnits[size_t(u)].type);
    return -1;
}
int unitsNear(const Game& g, int q, int sys, UnitType t, int maxDist, int minDist = 0) {
    int n = 0;
    for (size_t s = 0; s < g.systems.size(); ++s) {
        const int d = dist(g, int(s), sys);
        if (d > maxDist || d < minDist || g.systems[s].offBoard) continue;
        if (int(s) != sys && g.systems[s].hasToken(q) && isShip(t)) continue;  // (those ships can't move)
        n += g.systems[s].space[size_t(q)].n[int(t)];
        for (int16_t x : g.systems[s].planets) n += g.planets[size_t(x)].units[size_t(q)].n[int(t)];
    }
    return n;
}
// Zhroth Khuvad's upgrade t for the active player q in the active system sys
float khuvadValue(const Game& g, int q, int sys, int t) {
    const int ut = upgradedType(t);
    if (ut < 0 || sys < 0) return 0.f;
    const UnitType type = UnitType(ut);
    int enemyShips = 0, enemyGround = 0, enemyFighters = 0;
    for (int o = 0; o < kSides; ++o) {
        if (o == q) continue;
        enemyShips += g.systems[size_t(sys)].space[size_t(o)].nonFighterShips();
        enemyFighters += g.systems[size_t(sys)].space[size_t(o)].count(UnitType::Fighter);
        for (int16_t x : g.systems[size_t(sys)].planets) enemyGround += g.planets[size_t(x)].units[size_t(o)].groundForces();
    }
    const bool fight = enemyShips + enemyFighters > 0;
    bool dock = false;
    for (int16_t x : g.systems[size_t(sys)].planets)
        if (g.planets[size_t(x)].units[size_t(q)].count(UnitType::SpaceDock)) dock = true;
    const int near1 = unitsNear(g, q, sys, type, 1);
    float v = 0.f;
    switch (type) {
        case UnitType::Dreadnought: v = (fight ? 0.9f : 0.f) * float(near1) + 0.6f * float(unitsNear(g, q, sys, type, 2, 2)); break;
        case UnitType::Carrier: v = (fight ? 0.2f : 0.f) * float(near1) + 0.6f * float(unitsNear(g, q, sys, type, 2, 2)); break;
        case UnitType::Cruiser: v = (fight ? 0.7f : 0.f) * float(near1); break;
        case UnitType::Destroyer: v = (fight ? 0.5f + (enemyFighters >= 3 ? 0.6f : 0.f) : 0.f) * float(near1); break;
        case UnitType::Fighter: v = (fight ? 0.3f : 0.1f) * float(near1); break;
        case UnitType::Infantry: v = (enemyGround > 0 ? 0.45f : 0.05f) * float(near1); break;
        case UnitType::PDS: v = (fight ? 0.25f : 0.f) * float(unitsNear(g, q, sys, type, 0)); break;
        case UnitType::SpaceDock: v = dock ? 1.6f : 0.f; break;
        case UnitType::WarSun: v = dock && spendable(g, q, false) >= 12 && unitsAvailable(g, q, UnitType::WarSun) > 0 ? 4.f : 0.f; break;
        default: break;
    }
    return v;
}
float bestKhuvad(const Game& g, int q, int sys) {
    float best = 0.f;
    for (int t = 0; t < kTechCount; ++t) {
        const TechDef& d = kTechs[size_t(t)];
        if (!d.unitUpgrade || d.faction >= 0 || !techAvailableToResearch(g, q, t)) continue;
        best = std::max(best, khuvadValue(g, q, sys, t));
    }
    return best;
}
}  // namespace

bool aiQhetComponentValue(const Game& g, int p, int ab, float& v) {
    if (Ab(ab) != Ab::QhetHero) return false;
    v = 0.f;
    const Player& me = g.players[size_t(p)];
    if (!brQhet(g, p) || me.tactic < 2 || g.round < 2) return true;
    // the players whose tokens we hold, with units within 2 systems of our fleets
    float w = 0.f;
    for (int q = 0; q < g.numPlayers; ++q) {
        if (q == p || qhetTokensOf(g, p, q) <= 0 || g.players[size_t(q)].eliminated) continue;
        bool close = false;
        for (size_t s = 0; s < g.systems.size() && !close; ++s) {
            if (g.systems[s].space[size_t(p)].nonFighterShips() < 2) continue;
            for (size_t o = 0; o < g.systems.size() && !close; ++o)
                if (dist(g, int(s), int(o)) <= 2 && (g.systems[o].space[size_t(q)].ships() > 0 || [&] {
                        for (int16_t x : g.systems[o].planets)
                            if (g.planets[size_t(x)].owner == q) return true;
                        return false;
                    }()))
                    close = true;
        }
        if (close) w += 1.f + 0.3f * float(std::min(4, qhetTokensOf(g, p, q)));
    }
    int passed = 0;
    for (const Player& o : g.players) passed += o.passed ? 1 : 0;
    if (w >= 2.f && passed * 2 < g.numPlayers) v = 0.6f + 0.3f * w;
    return true;
}

bool aiQhetAnswer(const Game& g, const Decision& d, Answer& out) {
    const Ab ab = Ab(d.ability);
    if (int(ab) < int(Ab::QhetBlackOps) || int(ab) > int(Ab::QhetAlloyUnits)) return false;
    const int p = d.player;
    const Player& me = g.players[size_t(p)];
    switch (ab) {
        case Ab::QhetBlackOps: {
            int secrets = int(me.secrets.size());
            for (int16_t o : me.scored)
                if (o >= 0 && kObjectives[size_t(o)].kind == 3) ++secrets;
            if (has(d, 3) && secrets < 3 && g.round <= 7) out = one(3);
            else if (has(d, 1) && me.tactic <= 1) out = one(1);
            else if (has(d, 2)) out = one(2);
            else if (has(d, 1)) out = one(1);
            else if (has(d, 3)) out = one(3);
            else out = one(0);
            return true;
        }
        case Ab::QhetBasilisk: {
            out = one(has(d, 2) && g.round <= 8 ? 2 : has(d, 1) ? 1 : 0);
            return true;
        }
        case Ab::QhetKhuvad: {
            const int a = d.targetPlayer >= 0 ? d.targetPlayer : (g.activePlayer >= 0 ? g.activePlayer : p);
            const int sys = d.value >= 0 ? d.value : g.activeSystem;
            bool use;
            if (a == p) use = bestKhuvad(g, p, sys) >= 1.4f;
            else use = aiAgentPromisedTo(g, p) == a;  // (a deal's "use your agent for me")
            out = one(use ? 1 : 0);
            return true;
        }
        case Ab::QhetKhuvadTech: {
            const int sys = g.activeSystem;
            int best = -1;
            float bv = -1.f;
            for (const Option& o : d.options) {
                if (!o.enabled || o.id < 0) continue;
                const float v = khuvadValue(g, p, sys, o.id);
                if (v > bv) bv = v, best = o.id;
            }
            if (best < 0)
                for (const Option& o : d.options)
                    if (o.enabled) {
                        best = o.id;
                        break;
                    }
            out = one(best);
            return true;
        }
        case Ab::QhetAsmora: out = one(1); return true;
        case Ab::QhetAlloy: {
            const int opp = d.targetPlayer;
            bool worth = false;
            if (opp >= 0 && opp < g.numPlayers) {
                worth = g.players[size_t(opp)].cards.size() >= 2;
                for (int t = 0; t < kUnitTypes && !worth; ++t)
                    if (unitSustains(g, opp, UnitType(t))) {
                        int n = 0;
                        const int sys = g.activeSystem;
                        if (sys >= 0) {
                            n += g.systems[size_t(sys)].space[size_t(opp)].n[t] - g.systems[size_t(sys)].space[size_t(opp)].dmg[t];
                            for (int16_t x : g.systems[size_t(sys)].planets)
                                n += g.planets[size_t(x)].units[size_t(opp)].n[t] - g.planets[size_t(x)].units[size_t(opp)].dmg[t];
                        }
                        if (n > 0) worth = true;
                    }
            }
            out = one(worth ? 1 : 0);
            return true;
        }
        case Ab::QhetAlloyUnits: {
            std::vector<std::pair<float, int>> s;
            for (const Option& o : d.options) {
                if (!o.enabled || o.id < 0) continue;
                const UnitDef& u = unitDef(g, p, UnitType(o.id / 8));
                s.push_back({float(std::max<int>(1, u.combatDice)) * float(std::max(0, 11 - int(u.combat))), o.id});
            }
            std::sort(s.begin(), s.end(), [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first; });
            Answer a;
            for (size_t i = 0; i < s.size() && i < 3; ++i) a.picks.push_back(s[i].second);
            out = a;
            return true;
        }
        default: break;
    }
    out = one(1);
    return true;
}

}  // namespace ti
