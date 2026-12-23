// Game plans (0.91.57, the Improvement Plan's step 2: "At setup each one picks its road to victory from its faction, its part of
// the map, its personality and a dice roll ... It re-plans when the board changes. Variety comes from different plans, not from
// random mistakes." Owner 2026-12-22: "Lets work on the other AI work").
//
// Five roads to victory:
//   Throne     - Mecatol Rex and the Imperial card: the custodians, a fleet at the centre, Imperial's sure point
//   Scholar    - technology and objectives: Technology, research, structures for the objectives, a guarded home
//   Expansion  - planets: wider, earlier, Construction for docks, exploring - for as long as planets are left to take
//   Conquest   - a chosen neighbour's planets: Warfare, attacks on that player, smaller odds accepted
//   Broker     - trade and politics: Trade and Politics, more deals, votes bought and sold
//
// Each road gets a fit from the faction (its strategy guide's dials), the personality, the board as it stands and a temperament
// rolled once per game (prand: the same game always rolls the same). The best fit is the plan; the board part changes as the
// game goes, so a bot re-plans when its road closes (no free planets left near home: Expansion gives way; someone else dug in on
// Mecatol Rex: Throne gives way) or a new one opens (a weak neighbour: Conquest; the agendas begin: Broker). The plan only turns
// the dials of the bot's style (aiStyle) - the personality and the faction's guide still decide the rest.
// By difficulty: none on Easy, half strength on Normal, full from Hard; the A.I. level picks the best fit with no temperament.
// Test switches: TI4_AITUNE plans=0 (off), TI4_PLANSEATS="024" (only those seats plan - head-to-head tests),
// TI4_PLANFORCE=throne|scholar|expansion|conquest|broker (every planning bot on that road).
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/data.h"
#include "engine/personality.h"
#include "engine/query.h"

namespace ti {

namespace {

bool seatPlans(int p) {
    static const int mask = [] {
        const char* s = std::getenv("TI4_PLANSEATS");
        if (!s) return -1;
        int m = 0;
        for (const char* c = s; *c; ++c)
            if (*c >= '0' && *c <= '7') m |= 1 << (*c - '0');
        return m;
    }();
    return mask < 0 || ((mask >> p) & 1);
}

int forcedPlan() {
    static const int f = [] {
        const char* s = std::getenv("TI4_PLANFORCE");
        if (!s) return -1;
        for (int k = 0; k < int(GamePlan::Count); ++k)
            if (!std::strcmp(s, aiPlanKey(GamePlan(k)))) return k;
        return -1;
    }();
    return f;
}

// what p sees of the board for its plan
struct Board {
    float freeNear = 0.f;      // res + inf of planets nobody owns within 2 of p's home (not Mecatol Rex, not a home)
    int mecOwner = -1;         // who holds Mecatol Rex
    int mecShipsMax = 0;       // the most ships one other player has on it
    int target = -1;           // the neighbour worth taking planets from
    float targetScore = 0.f;   // 0 .. 1.5
    int neighbours = 0;
    bool mecNear = false;      // Mecatol Rex within 3 of p's home
};

int shipsOf(const Game& g, int q) {
    int n = 0;
    for (const SystemState& s : g.systems) n += s.space[size_t(q)].nonFighterShips();
    return n;
}

bool pact(const Game& g, int p, int q) {  // p promised not to attack q (or to let q pass)
    for (const Promise& pr : g.promises)
        if (pr.state == kPromiseActive && pr.by == p && pr.to == q && (pr.kind == PromiseKind::NoAttack || pr.kind == PromiseKind::LetPass))
            return true;
    return false;
}

Board readBoard(const Game& g, int p) {
    Board b;
    const int home = g.players[size_t(p)].homeSystem;
    const int mec = g.mecatol();
    if (home >= 0)
        for (int s : systemsWithin(g, home, 2)) {
            const SystemState& ss = g.systems[size_t(s)];
            if (s == mec || (ss.home >= 0 && ss.home != p)) continue;
            for (int16_t x : ss.planets)
                if (g.planets[size_t(x)].owner < 0 && !g.planets[size_t(x)].destroyed)
                    b.freeNear += float(planetResources(g, x) + planetInfluence(g, x));
        }
    if (mec >= 0) {
        if (home >= 0)
            for (int s : systemsWithin(g, home, 3)) b.mecNear = b.mecNear || s == mec;
        for (int16_t x : g.systems[size_t(mec)].planets) b.mecOwner = g.planets[size_t(x)].owner;
        for (int q = 0; q < g.numPlayers; ++q)
            if (q != p) b.mecShipsMax = std::max(b.mecShipsMax, g.systems[size_t(mec)].space[size_t(q)].nonFighterShips());
    }
    const float mine = float(shipsOf(g, p));
    std::vector<char> nearMe(g.systems.size(), 0);  // within 2 of p's home or of a system where p holds a planet
    for (size_t s = 0; s < g.systems.size(); ++s) {
        bool here = int(s) == home;
        for (int16_t x : g.systems[s].planets) here = here || g.planets[size_t(x)].owner == p;
        if (here)
            for (int z : systemsWithin(g, int(s), 2)) nearMe[size_t(z)] = 1;
    }
    for (int q = 0; q < g.numPlayers; ++q) {
        if (q == p || g.players[size_t(q)].eliminated || !areNeighbours(g, p, q)) continue;
        ++b.neighbours;
        if (pact(g, p, q)) continue;
        float value = 0.f;
        for (size_t s = 0; s < g.systems.size(); ++s) {
            if (!nearMe[s] || g.systems[s].home == q) continue;
            for (int16_t x : g.systems[s].planets)
                if (g.planets[size_t(x)].owner == q) value += float(planetResources(g, x) + planetInfluence(g, x));
        }
        const float ratio = std::max(0.3f, std::min(2.f, (mine + 1.f) / (float(shipsOf(g, q)) + 1.f)));
        float score = std::min(1.2f, value / 6.f * ratio * 0.5f);
        if (g.players[size_t(q)].vp > g.players[size_t(p)].vp) score *= 1.15f;  // (ahead of us: worth slowing)
        if (score > b.targetScore) b.targetScore = score, b.target = q;
    }
    return b;
}

struct Fit {
    float v[int(GamePlan::Count)] = {};
    int target = -1;
};

Fit fitOf(const Game& g, int p) {
    Fit f;
    float mec = 1.f, agg = 1.f, exp = 1.f, deals = 1.f;
    aiGuideDials(g, p, &mec, &agg, &exp, &deals);
    const int a = archNow(g, p);
    auto arch = [&](std::initializer_list<std::pair<Arch, float>> l) {
        for (const auto& e : l)
            if (a == int(e.first)) return e.second;
        return 0.f;
    };
    const Board b = readBoard(g, p);
    const int r = g.round;
    f.target = b.target;
    // Throne: Mecatol Rex and Imperial
    float t = 1.f + (mec - 1.f) * 2.f + arch({{Arch::Warlord, 0.6f}, {Arch::Rusher, 0.8f}, {Arch::Opportunist, 0.4f}, {Arch::Politician, 0.3f}});
    if (b.mecOwner == p) t += 1.f;
    else if (b.mecOwner >= 0 && b.mecShipsMax >= 3) t -= 1.f;  // someone else dug in there
    else if (b.mecOwner < 0) t += 0.6f;                         // the custodians still there: the race is on
    if (b.mecNear) t += 0.3f;                                    // Mecatol Rex within 3 of home
    if (r >= 7) t -= 0.3f;
    f.v[int(GamePlan::Throne)] = t;
    // Scholar: technology and objectives
    // (the late game is won on objectives: from round 3, and more from round 5; more technology, more of it to build on)
    f.v[int(GamePlan::Scholar)] = 1.2f + (1.1f - agg) * 1.5f + arch({{Arch::Turtler, 0.8f}, {Arch::Peacekeeper, 0.5f}, {Arch::Merchant, 0.2f}}) +
                                  (r >= 5 ? 0.5f : r >= 3 ? 0.3f : 0.f) +
                                  std::min(0.5f, 0.1f * float(std::max(0, int(g.players[size_t(p)].techs.size()) - 4)));
    // Expansion: as long as planets are left near home
    float e = 1.f + (exp - 1.f) * 2.f + arch({{Arch::Opportunist, 0.5f}, {Arch::Rusher, 0.3f}, {Arch::Turtler, 0.2f}});
    e += b.freeNear <= 0.f ? -1.f : std::min(1.5f, b.freeNear / 8.f);
    if (r >= 4) e -= 0.5f;
    f.v[int(GamePlan::Expand)] = e;
    // Conquest: a neighbour worth taking planets from
    float c = 0.6f + (agg - 1.f) * 2.f +
              arch({{Arch::Warlord, 1.f}, {Arch::Betrayer, 0.7f}, {Arch::Rusher, 0.6f}, {Arch::Opportunist, 0.3f}, {Arch::Peacekeeper, -0.6f},
                    {Arch::Turtler, -0.4f}});
    c += b.target >= 0 ? b.targetScore : -1.f;
    if (r >= 4) c += 0.3f;
    if (r <= 2) c -= 0.5f;
    f.v[int(GamePlan::Conquest)] = c;
    // Broker: trade and politics
    float k = 0.8f + (deals - 1.f) * 2.f +
              arch({{Arch::Merchant, 1.f}, {Arch::Politician, 1.f}, {Arch::Swindler, 0.5f}, {Arch::Peacekeeper, 0.4f}, {Arch::Warlord, -0.4f}});
    k += std::min(0.4f, float(b.neighbours) * 0.1f) + (g.custodiansRemoved ? 0.3f : 0.f);
    f.v[int(GamePlan::Broker)] = k;
    // the temperament: rolled once per game (a Chaotic rolls again every round, and twice as wide)
    if (!aiIsAISeat(g, p)) {
        const bool chaotic = a == int(Arch::Chaotic);
        for (int i = 0; i < int(GamePlan::Count); ++i)
            f.v[i] += float(prand(g, 0x706C616Eu /* "plan" */, uint32_t(p), uint32_t(i), chaotic ? uint32_t(r) : 0u, 100u)) * 0.012f *
                      (chaotic ? 2.f : 1.f) * aiTune("plandice", 1.f);
    }
    return f;
}

}  // namespace

const char* aiPlanName(GamePlan k) {
    switch (k) {
        case GamePlan::Throne: return "Mecatol Rex and Imperial";
        case GamePlan::Scholar: return "technology and objectives";
        case GamePlan::Expand: return "expansion";
        case GamePlan::Conquest: return "conquest";
        case GamePlan::Broker: return "trade and politics";
        default: break;
    }
    return "none";
}
const char* aiPlanKey(GamePlan k) {
    switch (k) {
        case GamePlan::Throne: return "throne";
        case GamePlan::Scholar: return "scholar";
        case GamePlan::Expand: return "expansion";
        case GamePlan::Conquest: return "conquest";
        case GamePlan::Broker: return "broker";
        default: break;
    }
    return "none";
}

float aiPlanStrength(const Game& g, int p) {
    if (p < 0 || p >= g.numPlayers || g.players[size_t(p)].human || !seatPlans(p) || aiTune("plans", 1.f) <= 0.f || tfOn(g)) return 0.f;
    AiSeat seat(p);
    const int lvl = aiLevelOf(g);
    return lvl <= 0 ? 0.f : lvl == 1 ? 0.5f : 1.f;
}

PlanInfo aiPlan(const Game& g, int p) {
    PlanInfo out;
    if (aiPlanStrength(g, p) <= 0.f) return out;
    // cached per player until the game moves on (as aiStyle)
    static thread_local PlanInfo cache[8];
    static thread_local size_t key[8] = {};
    static thread_local const Game* who[8] = {};
    const size_t k = g.log.size() * 31 + size_t(g.round) * 7 + 1;
    if (who[p] == &g && key[p] == k) return cache[p];
    const Fit f = fitOf(g, p);
    int best = 0;
    for (int i = 1; i < int(GamePlan::Count); ++i)
        if (f.v[i] > f.v[best]) best = i;
    if (forcedPlan() >= 0) best = forcedPlan();
    out.plan = GamePlan(best);
    out.target = out.plan == GamePlan::Conquest ? f.target : -1;
    out.strength = aiPlanStrength(g, p);
    who[p] = &g, key[p] = k, cache[p] = out;
    return out;
}

void aiPlanApply(Style& st, const Game& g, int p) {
    const PlanInfo pl = aiPlan(g, p);
    if (pl.plan == GamePlan::None) return;
    const float s = pl.strength * aiTune("planpow", 1.f);
    switch (pl.plan) {
        case GamePlan::Throne:
            st.mecatol *= 1.f + 0.5f * s;
            st.card[7] += 1.5f * s;
            st.card[0] += 0.5f * s;
            st.stage *= 1.f + 0.2f * s;
            break;
        case GamePlan::Scholar:
            st.research *= 1.f + 0.3f * s;
            st.card[6] += 1.5f * s;
            st.card[3] += 0.5f * s;
            st.aggression *= 1.f - 0.15f * s;
            if (s >= 1.f) st.homeGuard += 1;
            break;
        case GamePlan::Expand:
            st.expansion *= 1.f + 0.4f * s;
            st.explore += 0.5f * s;
            st.pres *= 1.f + 0.2f * s;
            st.card[3] += 1.f * s;
            st.card[0] += 0.5f * s;
            st.farPenalty *= 1.f - 0.3f * s;
            break;
        case GamePlan::Conquest:
            st.aggression *= 1.f + 0.3f * s;
            if (pl.target >= 0 && pl.target < 8) st.vs[pl.target] *= 1.f + 0.5f * s;
            st.minOdds -= 0.05f * s;
            st.card[5] += 1.5f * s;
            st.smallFights *= 1.f + 0.2f * s;
            break;
        case GamePlan::Broker:
            st.card[4] += 1.5f * s;
            st.card[2] += 1.f * s;
            st.dealRate *= 1.f + 0.3f * s;
            st.peaceDeals += 0.3f * s;
            break;
        default: break;
    }
}

}  // namespace ti
