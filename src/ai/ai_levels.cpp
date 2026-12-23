// Levels that think differently (0.91.61 - the Improvement Plan's step 6; owner 2026-12-22 23:02 CST "Difficulty level
// adjustments sound great"). The levels used to differ mostly in how much of the planning they do; now they also differ in
// how they play:
//
//  - Easy makes a person's mistakes - at random, but the same every time a game is replayed (prand, never the dice):
//      it forgets to score a secret objective it has done (sometimes a public one) - it scores it a round later if it
//      still can; it has a reckless round now and then: attacks at poor odds and takes its last ships out of its home
//      system; and now and then it takes a bad trade. Never on the point that would win the game, never in the tutorial's
//      set rounds (1-3), never for a person's seat.
//  - Normal plans (game plans at half strength, operations, the objectives it can reach).
//  - Hard and up punish mistakes: a home system left with no ships, planets left with no ground forces and no ships, a
//      fleet out on its own far from home - each is worth more while it lasts (aiPunishPlanet, aiPunishFleet).
//      (0.91.63, owner 2026-12-23 09:46: "they shouldn't just punish players because they have no units ... That creates
//      unoptimized plays sometimes. They should at least threaten it if they aren't in good standing with the other player")
//      - only against a player they stand badly with (aiStanding: Hostile - they attacked us, broke a promise to us, made
//      us pay under a threat, are marked hostile, are our Conquest target, or are close to winning); against one we're on
//      neutral terms with, the opening backs a demand instead (ai_deals.cpp: pay, or we take it - and a refusal makes the
//      attack worth more, as for every demand); one we're on good terms with (promises or notes between us, a friendly
//      personality) is left alone. Never at the A.I. level: it plays only to win, its look-ahead decides.
//  - Competitive also guards against them itself (guard weight, the seat held); the A.I. looks ahead.
//
// Test knobs (TI4_AITUNE): slips (0 = Easy makes none), slipsec / slippub / sliprash / sliptrade (the chances, %),
// punish (0 = off), punishhome / punishplanet / punishfleet (the values, in victory points).
#include <algorithm>
#include <atomic>
#include <cstdint>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/data.h"
#include "engine/deal.h"
#include "engine/personality.h"
#include "engine/query.h"

namespace ti {

namespace {
std::atomic<int> s_slips[int(Slip::Count)];
std::atomic<int> s_punished{0};

bool easySeat(const Game& g, int p) {
    if (p < 0 || p >= g.numPlayers || g.players[size_t(p)].human) return false;
    if (g.tutorial && g.round <= 3) return false;  // (the tutorial's set rounds stay as they are)
    AiSeat seat(p);
    return aiLevelOf(g) == 0;
}
}  // namespace

bool aiSlip(const Game& g, int p, Slip kind, uint32_t key) {
    if (aiTune("slips", 1.f) <= 0.f || !easySeat(g, p)) return false;
    float pct = 0.f;
    switch (kind) {
        case Slip::ForgetSecret: pct = aiTune("slipsec", 35.f); break;
        case Slip::ForgetPublic: pct = aiTune("slippub", 8.f); break;
        case Slip::Reckless: pct = g.round >= 2 ? aiTune("sliprash", 30.f) : 0.f; break;
        case Slip::BadTrade: pct = aiTune("sliptrade", 40.f); break;
        default: break;
    }
    if (pct <= 0.f) return false;
    return prand(g, 0x51u + uint32_t(kind), uint32_t(p), uint32_t(g.round), key, 1000) < uint32_t(pct * 10.f);
}

bool aiWinningPoints(const Game& g, int p, int points) {
    return p >= 0 && p < g.numPlayers && int(g.players[size_t(p)].vp) + points >= g.vpGoal;
}

void aiCountSlip(Slip kind) {
    if (int(kind) >= 0 && int(kind) < int(Slip::Count)) s_slips[int(kind)].fetch_add(1, std::memory_order_relaxed);
}
int aiSlipCount(Slip kind) { return int(kind) >= 0 && int(kind) < int(Slip::Count) ? s_slips[int(kind)].load() : 0; }
void aiCountPunish() { s_punished.fetch_add(1, std::memory_order_relaxed); }
int aiPunishCount() { return s_punished.load(); }

namespace {
bool punishOn(const Game& g) {
    return aiLevelScale(g) >= 0.99f && aiTune("punish", 1.f) > 0.f && !(g.tutorial && g.round <= 3) && !aiIsAI(g);
}
}  // namespace

// (0.91.63) how p stands with q
Standing aiStanding(const Game& g, int p, int q) {
    if (p < 0 || q < 0 || p >= g.numPlayers || q >= g.numPlayers || p == q) return Standing::Neutral;
    const Personality& pe = g.players[size_t(p)].pers;
    if (hostileFlag(g, p, q) || pe.attacks[size_t(q)] > 0 || pe.broke[size_t(q)] > 0 || pe.threats[size_t(q)] > 0) return Standing::Hostile;
    const PlanInfo plan = aiPlan(g, p);
    if (plan.plan == GamePlan::Conquest && plan.target == q) return Standing::Hostile;
    // close to winning, or well ahead: stopping them is playing to win
    const int vq = g.players[size_t(q)].vp;
    int best = 0;
    for (int o = 0; o < g.numPlayers; ++o)
        if (o != q && !g.players[size_t(o)].eliminated) best = std::max(best, int(g.players[size_t(o)].vp));
    if (vq >= g.vpGoal - 2 || vq >= best + 3) return Standing::Hostile;
    const Relation rel = relationOf(g, p, q);
    if (rel == Relation::Promise || rel == Relation::Contract) return Standing::Good;
    const Style& S = aiStyle(g, p);
    if (S.on && S.vs[size_t(q)] < 0.9f) return Standing::Good;
    return Standing::Neutral;
}

// Planet pl of another player, to be taken by p: is it left open? Its owner's home system with none of their ships in it
// (the home planets are what their production, their objectives and their safety rest on), or any planet of theirs with no
// ground forces and none of their ships in the system - a free planet that won't stay free.
float aiPunishPlanet(const Game& g, int p, int pl) {
    if (!punishOn(g) || pl < 0 || pl >= int(g.planets.size())) return 0.f;
    const int o = g.planets[size_t(pl)].owner;
    if (o < 0 || o == p || o >= g.numPlayers || aiStanding(g, p, o) != Standing::Hostile) return 0.f;  // (0.91.63)
    const int sys = int(g.planets[size_t(pl)].system);
    const SystemState& ss = g.systems[size_t(sys)];
    if (ss.space[size_t(o)].nonFighterShips() > 0) return 0.f;  // they guard it
    const int ground = g.planets[size_t(pl)].units[size_t(o)].groundForces();
    const float k = aiTune("punish", 1.f);
    if (ss.home == o && ground <= 2) return kVP * aiTune("punishhome", 0.3f) * k;
    if (ground == 0 && ss.home != o) return kVP * aiTune("punishplanet", 0.1f) * k;
    return 0.f;
}

// A fight with enemy's ships in sys: are they out on their own? No other ship of theirs within one system, and at least
// 3 systems from their home - a fleet that went too far. Worth more the surer the win.
float aiPunishFleet(const Game& g, int p, int sys, int enemy, float odds) {
    if (!punishOn(g) || enemy < 0 || enemy >= g.numPlayers || enemy == p || odds < 0.6f) return 0.f;
    if (aiStanding(g, p, enemy) != Standing::Hostile) return 0.f;  // (0.91.63)
    if (!aiPunishFleetCutOff(g, sys, enemy)) return 0.f;
    return kVP * aiTune("punishfleet", 0.2f) * aiTune("punish", 1.f) * odds;
}

// enemy's ships in sys are out on their own: none of theirs within one system, and more than 2 systems from their home
bool aiPunishFleetCutOff(const Game& g, int sys, int enemy) {
    for (int s : systemsWithin(g, sys, 1))
        if (s != sys && g.systems[size_t(s)].space[size_t(enemy)].nonFighterShips() > 0) return false;
    int home = -1;
    for (size_t s = 0; s < g.systems.size(); ++s)
        if (g.systems[s].home == enemy) home = int(s);
    if (home < 0) return false;
    for (int s : systemsWithin(g, sys, 2))
        if (s == home) return false;
    return true;
}

// (0.91.63) a system of q's that p could threaten over: within one system of p's ships, open (none of q's ships there and
// ground forces of p's near enough to take one of q's planets, or a fleet of q's on its own that p's ships nearby beat) -
// the nearest to p's home; -1 = none. For a demand: "pay, or we take it".
int aiOpeningToThreaten(const Game& g, int p, int q) {
    if (!punishOn(g) || aiTune("punishthreat", 1.f) <= 0.f || p < 0 || q < 0 || p >= g.numPlayers || q >= g.numPlayers) return -1;
    for (int s : threatSystems(g, p, q)) {
        const SystemState& ss = g.systems[size_t(s)];
        int myGf = 0, myShips = 0;
        for (int a : systemsWithin(g, s, 1)) {
            myGf += g.systems[size_t(a)].space[size_t(p)].groundForces();
            myShips += g.systems[size_t(a)].space[size_t(p)].nonFighterShips();
        }
        if (myShips == 0) continue;
        if (ss.space[size_t(q)].nonFighterShips() == 0) {
            for (int16_t pl : ss.planets)
                if (g.planets[size_t(pl)].owner == q && myGf > 0 && myGf >= g.planets[size_t(pl)].units[size_t(q)].groundForces() + 1) return s;
        } else if (aiPunishFleetCutOff(g, s, q)) {
            Force mine;
            for (int a : systemsWithin(g, s, 1))
                for (int t : kShipIdx) mine.n[t] = uint8_t(mine.n[t] + g.systems[size_t(a)].space[size_t(p)].n[t]);
            if (fightOdds(g, p, mine, q, ss.space[size_t(q)], true) >= 0.7f) return s;
        }
    }
    return -1;
}

// (0.91.63) ships within `steps` systems of sys belonging to someone p isn't on good terms with
bool aiRivalNear(const Game& g, int p, int sys, int steps) {
    for (int a : systemsWithin(g, sys, steps))
        for (int o = 0; o < g.numPlayers; ++o)
            if (o != p && g.systems[size_t(a)].space[size_t(o)].nonFighterShips() > 0 && aiStanding(g, p, o) != Standing::Good) return true;
    return false;
}

// (statistics) the system p activates holds an opening of the kinds above
bool aiPunishTarget(const Game& g, int p, int sys) {
    if (!punishOn(g) || sys < 0 || sys >= int(g.systems.size())) return false;
    for (int16_t pl : g.systems[size_t(sys)].planets)
        if (aiPunishPlanet(g, p, pl) > 0.f) return true;
    for (int q = 0; q < g.numPlayers; ++q)
        if (q != p && g.systems[size_t(sys)].space[size_t(q)].nonFighterShips() > 0 && aiPunishFleet(g, p, sys, q, 1.f) > 0.f) return true;
    return false;
}

}  // namespace ti
