// Computer players and the Uydai Conclave (0.88.0): Ab::Uydai* (rules_br5.cpp). Called from aiFactionAnswer before the Qhet's.
// Rules of thumb; the engine checks every answer.
//   Prescience         plan a strategic action while a strategy card is unplayed, then tactical actions while 2+ tactic tokens are
//                      left, else pass; accept the plan when it can be carried out (a pass only with at most 1 tactic token left)
//   Hidden Oasis       swap a plan that no longer fits (a pass with tactic tokens left, a tactical action without any)
//   The Starlit Path   8 tokens: a free secondary (Technology when it can pay, else Warfare at home, Construction, Trade, Leadership);
//                      5 tokens with a strategy token only for Technology with plenty to spend
//   Narrow Way         at an invasion of their planet when the invaders are at least as many as the defenders
//   Garstil            on their own draws: a weak action card or exploration card goes back; for others only when promised
//   Reides Lupaat      the agenda deck once the custodians are gone: an agenda they'd vote against goes under
//   Londor II          when 3+ more non-fighter ships can join an attack on enemy units or Mecatol Rex
//   Navigation Relays  whenever asked (only asked when it frees ships for this move)
//   Desert Sage        make the opponent reroll a hit, else reroll their own miss
//   Messiah Protocols  spare influence (2+) on the planets with the fewest ground forces
//   Eerie Predictions  (any holder) the agenda deck: an agenda they'd vote against goes under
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
bool unusedCard(const Player& pl) {
    for (int8_t c : pl.cards)
        if (!((pl.cardsUsed >> c) & 1)) return true;
    return false;
}
// the plan they expect to follow next turn
int expectedPlan(const Game& g, int p, int except) {
    const Player& pl = g.players[size_t(p)];
    if (except != 3 && unusedCard(pl)) return 3;
    if (except != 1 && pl.tactic >= 2) return 1;
    if (except != 4 && !unusedCard(pl) && pl.tactic <= 1) return 4;
    if (except != 1 && pl.tactic >= 1) return 1;
    return except != 4 ? 4 : 1;
}
bool planFits(const Game& g, int p, int plan) {
    const Player& pl = g.players[size_t(p)];
    switch (plan) {
        case 1: return pl.tactic > 0;
        case 3: return unusedCard(pl);
        case 4: return !unusedCard(pl) && pl.tactic <= 1;
        default: return false;
    }
}
// the secondary worth most to them now (-1 none) - Starlit Path
int bestSecondary(const Game& g, int p, bool freeOfToken) {
    const Player& pl = g.players[size_t(p)];
    const int res = spendable(g, p, false), inf = spendable(g, p, true);
    if (aiUydaiNeedsDock(g, p)) return 3;  // their first space dock
    if (res >= 4) {
        for (int t = 0; t < kTechCount; ++t)
            if (canResearchNow(g, p, t)) return 6;
    }
    if (res >= 3 && productionCapacity(g, p, pl.homeSystem) > 0) return 5;
    for (int x : controlledPlanets(g, p)) {
        const Force& f = g.planets[size_t(x)].units[size_t(p)];
        if (x != -1 && f.count(UnitType::PDS) < 2 && unitsForPlacement(g, p, UnitType::PDS) > 0) return 3;
    }
    if (pl.commodities + 2 <= commodityCap(g, pl)) return 4;
    if (inf >= 3 || freeOfToken) return 0;
    return -1;
}
}  // namespace

// (0.88.0) the Uydai start with no space dock (3 carriers, 4 fighters, 5 infantry - AsyncTI4's data): until one stands they
// produce nothing - Construction (primary, secondary or the Starlit Path's) comes first
bool aiUydaiNeedsDock(const Game& g, int p) {
    return brUydai(g, p) && unitsOnBoard(g, p, UnitType::SpaceDock) == 0 && unitsAvailable(g, p, UnitType::SpaceDock) > 0 &&
           !controlledPlanets(g, p).empty();
}

// the free options on their turn: 680 Narrow Way, 681 Reides Lupaat, 682 Messiah Protocols
float aiUydaiFreeValue(const Game& g, int p, int id) {
    const Player& pl = g.players[size_t(p)];
    if (id == 681)  // the agenda deck, once the custodians are gone, with something to pay for the bottom
        return g.custodiansRemoved && !g.agendaDeck.empty() && (pl.tradeGoods > 0 || pl.commodities > 0) && g.round >= 2 ? 0.6f : 0.f;
    if (id == 682) {
        const int spare = aiFreeSpend(g, p, true);
        return spare >= 2 && g.round >= 2 ? 0.55f + 0.05f * float(std::min(4, spare)) : 0.f;
    }
    return 0.f;  // (Narrow Way: kept for the invasions of their planets)
}

int aiUydaiMonument(const Game& g, int p) {  // Hidden Oasis: 1 swap, 0 keep
    const Player& pl = g.players[size_t(p)];
    return pl.uydaiPlan > 0 && !planFits(g, p, pl.uydaiPlan) ? 1 : 0;
}

bool aiUydaiAnswer(const Game& g, const Decision& d, Answer& out) {
    const Ab ab = Ab(d.ability);
    if (int(ab) < int(Ab::UydaiPlan) || int(ab) > int(Ab::UydaiHarvest)) return false;
    const int p = d.player;
    const Player& me = g.players[size_t(p)];
    switch (ab) {
        case Ab::UydaiPlan: {
            int except = 0;
            for (int k = 1; k <= 4; ++k)
                if (!has(d, k) && (k != 3 || unusedCard(me)) && (k != 4 || !unusedCard(me))) except = k;
            int pl = expectedPlan(g, p, except);
            if (!has(d, pl))
                for (const Option& o : d.options)
                    if (o.enabled) {
                        pl = o.id;
                        break;
                    }
            out = one(pl);
            return true;
        }
        case Ab::UydaiAccept: out = one(planFits(g, p, d.value) || (d.value == 1 && me.tactic > 0) ? 1 : 0); return true;
        case Ab::UydaiOasis: out = one(aiUydaiMonument(g, p)); return true;
        case Ab::UydaiStarlit: {
            int pick = -1;
            if (me.pathTokens >= 8 || (me.pathTokens >= 5 && g.round >= 7)) {
                const int c = bestSecondary(g, p, true);
                if (c > 0 && has(d, 100 + c)) pick = 100 + c;
                else if (c == 0 && has(d, 0)) pick = 0;
            }
            if (pick < 0 && me.pathTokens >= 5 && me.strategy >= 2 && spendable(g, p, false) >= 6 && has(d, 6) && bestSecondary(g, p, false) == 6)
                pick = 6;
            if (pick < 0 && aiUydaiNeedsDock(g, p)) pick = has(d, 103) ? 103 : has(d, 3) ? 3 : -1;  // their first space dock
            out = one(pick);
            return true;
        }
        case Ab::UydaiNarrow: {
            const int planet = d.value, att = d.targetPlayer;
            bool use = false;
            if (planet >= 0 && att >= 0 && att < kSides) {
                const int a = g.planets[size_t(planet)].units[size_t(att)].groundForces();
                const int m = g.planets[size_t(planet)].units[size_t(p)].groundForces();
                use = a >= m;
            }
            out = one(use ? 1 : 0);
            return true;
        }
        case Ab::UydaiNarrowDest: {  // (their own turn: the planet with the fewest ground forces next to an enemy - first otherwise)
            int best = -1, bn = 1 << 20;
            for (const Option& o : d.options) {
                if (!o.enabled || o.id < 0) continue;
                const int n = g.planets[size_t(o.id)].units[size_t(p)].groundForces();
                if (n < bn) bn = n, best = o.id;
            }
            out = one(best);
            return true;
        }
        case Ab::UydaiNarrowFrom: {  // the place with the most infantry (aboard ships first)
            int best = -1, bn = 0;
            for (const Option& o : d.options) {
                if (!o.enabled || o.id < 0) continue;
                const int n = o.id >= 10000 ? g.systems[size_t(o.id - 10000)].space[size_t(p)].count(UnitType::Infantry) + 1
                                            : g.planets[size_t(o.id)].units[size_t(p)].count(UnitType::Infantry);
                if (n > bn) bn = n, best = o.id;
            }
            out = one(best);
            return true;
        }
        case Ab::UydaiGarstil: out = one(aiAgentPromisedTo(g, p) == d.targetPlayer ? 1 : 0); return true;
        case Ab::UydaiGarstilSwap: {
            const int kind = d.value / 1000, card = d.value % 1000;
            int pick = -1;
            if (d.value == 0) {  // action cards just drawn: options = hand positions
                float worst = 0.3f;
                for (const Option& o : d.options)
                    if (o.enabled && o.id >= 0 && size_t(o.id) < me.actionCards.size()) {
                        const float v = aiCardKeepValue(me.actionCards[size_t(o.id)]);
                        if (v < worst) worst = v, pick = o.id;
                    }
            } else if (kind >= 2 && kind <= 5 && card < 999 && aiExploreCardValue(card) < 0.f) {
                pick = card;
            }
            out = one(pick >= 0 && has(d, pick) ? pick : -1);
            return true;
        }
        case Ab::UydaiLupaatDeck: out = one(has(d, 1) ? 1 : -1); return true;
        case Ab::UydaiLupaatBottom: {
            int pick = 0;
            if (d.agenda >= 0) {
                float conf = 0.f;
                const int o = aiPredictOutcome(g, d.agenda, &conf);
                if (aiOutcomeValue(g, p, d.agenda, o) < -0.5f) pick = has(d, 2) ? 2 : has(d, 1) ? 1 : 0;
            }
            out = one(pick);
            return true;
        }
        case Ab::UydaiHero: {
            const int sys = d.value / 100, gain = d.value % 100;
            bool target = sys >= 0 && sys == g.mecatol();
            for (int q = 0; q < kSides && sys >= 0 && !target; ++q) {
                if (q == p) continue;
                if (g.systems[size_t(sys)].space[size_t(q)].ships() > 0) target = true;
                for (int16_t x : g.systems[size_t(sys)].planets) target = target || g.planets[size_t(x)].units[size_t(q)].groundForces() > 0;
            }
            out = one(gain >= 3 && target ? 1 : 0);
            return true;
        }
        case Ab::UydaiRelays: out = one(1); return true;
        case Ab::UydaiSage: {
            int pick = -1;
            for (const Option& o : d.options)
                if (o.enabled && o.id >= 100) {
                    pick = o.id;
                    break;
                }
            if (pick < 0)
                for (const Option& o : d.options)
                    if (o.enabled && o.id >= 0 && o.id < 100) {
                        pick = o.id;
                        break;
                    }
            out = one(pick);
            return true;
        }
        case Ab::UydaiMessiah: {
            std::vector<std::pair<int, int>> s;
            for (const Option& o : d.options)
                if (o.enabled && o.id >= 0) s.push_back({g.planets[size_t(o.id)].units[size_t(p)].groundForces(), o.id});
            std::sort(s.begin(), s.end());
            const int n = std::min<int>({d.maxPick, std::max(1, aiFreeSpend(g, p, true)), int(s.size())});
            Answer a;
            for (int i = 0; i < n; ++i) a.picks.push_back(s[size_t(i)].second);
            out = a;
            return true;
        }
        case Ab::UydaiEerie: out = one(has(d, 1) && g.custodiansRemoved ? 1 : -1); return true;
        case Ab::UydaiEerieTop: {
            int pick = 1;
            if (d.agenda >= 0) {
                float conf = 0.f;
                const int o = aiPredictOutcome(g, d.agenda, &conf);
                if (aiOutcomeValue(g, p, d.agenda, o) < -0.5f) pick = 0;
            }
            out = one(pick);
            return true;
        }
        case Ab::UydaiDeathKill: {
            int pick = -1;
            for (const Option& o : d.options)
                if (o.enabled && o.id >= 0 && o.id < g.numPlayers) {
                    pick = o.id;
                    break;
                }
            if (pick < 0)
                for (const Option& o : d.options)
                    if (o.enabled && o.id >= 0) {
                        pick = o.id;
                        break;
                    }
            out = one(pick);
            return true;
        }
        case Ab::UydaiDeathPlace: {
            int best = -1, bn = 1 << 20;
            for (const Option& o : d.options) {
                if (!o.enabled || o.id < 0) continue;
                const int n = g.planets[size_t(o.id)].units[size_t(p)].groundForces();
                if (n < bn) bn = n, best = o.id;
            }
            out = one(best);
            return true;
        }
        case Ab::UydaiHarvest: out = one(1); return true;
        default: break;
    }
    out = one(1);
    return true;
}

}  // namespace ti
