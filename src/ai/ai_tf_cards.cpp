// Twilight's Fall (0.89.0): the AI for its action cards (rules_tf_ac.cpp) - when to play them (aiTfPlayValue), what to choose
// while one resolves (aiTfCardTarget) and what a component action card is worth now (aiTfComponentCardValue). Cards that do
// what an older card does borrow its value (ai_cards.cpp playValue through aiTfEquivalent).
#include <algorithm>
#include <cstring>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/data.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

int bestHurl(const Game& g, int p, float* value);  // ai_faction.cpp (Airo Shir Aur = Magnificence)

namespace {
bool key(int card, const char* k) { return card >= 0 && card < kActionCardCount && !std::strcmp(kActionCards[card].key, k); }
bool has(const Decision& d, int id) {
    for (const Option& o : d.options)
        if (o.id == id && o.enabled) return true;
    return false;
}
int first(const Decision& d) {
    for (const Option& o : d.options)
        if (o.enabled) return o.id;
    return d.options.empty() ? -1 : d.options[0].id;
}
Answer one(int id) {
    Answer a;
    a.picks.push_back(id);
    return a;
}
template <class F> int bestBy(const Decision& d, F score) {
    int best = first(d);
    float bv = -1e9f;
    for (const Option& o : d.options) {
        if (!o.enabled) continue;
        const float v = score(o.id);
        if (v > bv) bv = v, best = o.id;
    }
    return best;
}
// how dangerous another player is to p: victory points ahead, a neighbour
float threat(const Game& g, int p, int q) {
    if (q < 0 || q >= g.numPlayers || q == p || g.players[size_t(q)].eliminated) return -10.f;
    return float(g.players[size_t(q)].vp - g.players[size_t(p)].vp) + (areNeighbours(g, p, q) ? 1.5f : 0.f) + 0.1f * float(g.players[size_t(q)].vp);
}
float abValue(const Game& g, int p, int a) { return aiTfCardValue(g, p, TfDeck::Ability, a); }
// (0.89.1) a card as p can see it: another player's face-down card (the Veiled Heart variant) counts as an average one - no peeking
constexpr float kUnseenCard = 1.5f;
float seenAb(const Game& g, int p, int a) { return tfHiddenFrom(g, p, TfDeck::Ability, a) ? kUnseenCard : abValue(g, p, a); }
float seenCard(const Game& g, int p, int owner, TfDeck d, int c) {
    return tfHiddenFrom(g, p, d, c) ? kUnseenCard : aiTfCardValue(g, owner, d, c);
}
float cost(const Game& g, int q, int t) { return q >= 0 && q < g.numPlayers ? 0.5f * float(unitDef(g, q, UnitType(t)).cost2) : 1.f; }
float strength(const Game& g, int q, const Force& f) {
    float s = 0.f;
    for (int t : kShipIdx)
        if (f.n[t]) {
            const UnitDef& u = unitDef(g, q, UnitType(t));
            s += float(f.n[t]) * float(std::max(1, 11 - u.combat)) * float(std::max<int>(1, u.combatDice)) * (u.sustain ? 1.6f : 1.f);
        }
    return s;
}
float unitsCost(const Game& g, int q, int sys) {
    float c = 0.f;
    const SystemState& s = g.systems[size_t(sys)];
    for (int t = 0; t < kUnitTypes; ++t) {
        c += float(s.space[size_t(q)].n[t]) * cost(g, q, t);
        for (int16_t x : s.planets) c += float(g.planets[size_t(x)].units[size_t(q)].n[t]) * cost(g, q, t);
    }
    return c;
}
// Flux: what an option is worth (remove a token: ours where our ships wait; place one: on a rival's fleet)
float fluxValue(const Game& g, int p, int id) {
    const int q = id % 100000 / 1000, s = id % 1000;
    if (id >= 200000) {
        if (q == p) return -5.f;
        return float(g.systems[size_t(s)].space[size_t(q)].nonFighterShips()) * (0.5f + 0.2f * std::max(0.f, threat(g, p, q)));
    }
    if (q == p) return g.systems[size_t(s)].space[size_t(p)].nonFighterShips() > 0 ? 1.2f + 0.3f * float(g.systems[size_t(s)].space[size_t(p)].nonFighterShips()) : 0.2f;
    return -1.f;  // (another player's token gone: it helps them)
}
float ignisTarget(const Game& g, int p, int s) {
    float best = 0.f;
    for (int q = 0; q < g.numPlayers; ++q) {
        if (q == p) continue;
        const float w = 1.f + 0.15f * std::max(0.f, threat(g, p, q));
        for (int t = 0; t < kUnitTypes; ++t) {
            bool here = g.systems[size_t(s)].space[size_t(q)].n[t] > 0;
            for (int16_t x : g.systems[size_t(s)].planets) here = here || g.planets[size_t(x)].units[size_t(q)].n[t] > 0;
            if (here) best = std::max(best, cost(g, q, t) * w + (isStructure(UnitType(t)) ? 1.5f : 0.f));
        }
    }
    return best;
}
float starflareNet(const Game& g, int p, int s) {
    std::vector<int> zone{s};
    for (int16_t a : g.systems[size_t(s)].adj) zone.push_back(a);
    float v = 0.f;
    for (int z : zone)
        for (int q = 0; q < g.numPlayers; ++q) {
            const float c = std::min(3.f, unitsCost(g, q, z));
            v += q == p ? -c * 1.3f : c * 0.4f;
        }
    return v;
}
int scarabBest(const Game& g, int p) {
    int best = 0;
    for (int d = 0; d < 4; ++d)
        for (int x : tfCardsOf(g, p, TfDeck(d))) {
            const int o = tfCardOrigin(TfDeck(d), x);
            int n = 0;
            for (int d2 = 0; d2 < 4; ++d2)
                for (int y : tfCardsOf(g, p, TfDeck(d2)))
                    if (o >= 0 && tfCardOrigin(TfDeck(d2), y) == o) ++n;
            best = std::max(best, n);
        }
    return best;
}
// Magnificence: own fleet into a weaker one (bestHurl), or two rivals into each other
int bestMagnificence(const Game& g, int p, const Decision* d, float* value) {
    int best = -1;
    float bv = 0.f;
    for (size_t s = 0; s < g.systems.size(); ++s)
        for (int u = 0; u < g.numPlayers; ++u) {
            if (!hasShips(g, u, int(s))) continue;
            for (int16_t a : g.systems[s].adj) {
                int v = -1, most = 0;
                for (int q = 0; q < g.numPlayers; ++q)
                    if (q != u && g.systems[size_t(a)].space[size_t(q)].ships() > most) most = g.systems[size_t(a)].space[size_t(q)].ships(), v = q;
                if (v < 0) continue;
                const int id = (int(s) * 1000 + a) * 8 + u;
                if (d && !has(*d, id)) continue;
                float w = 0.f;
                if (u == p) {
                    const float odds = fightOdds(g, p, g.systems[s].space[size_t(p)], v, g.systems[size_t(a)].space[size_t(v)], true);
                    if (odds >= 0.75f) w = odds * (1.f + float(g.systems[size_t(a)].space[size_t(v)].nonFighterShips()));
                } else if (v != p) {
                    const float su = strength(g, u, g.systems[s].space[size_t(u)]), sv = strength(g, v, g.systems[size_t(a)].space[size_t(v)]);
                    w = 0.12f * std::min(su, sv) * (1.f + 0.1f * std::max(0.f, threat(g, p, u) + threat(g, p, v)));
                }
                if (w > bv) bv = w, best = id;
            }
        }
    if (value) *value = bv;
    return best;
}
}  // namespace

// base cards a Twilight's Fall card plays like
const char* aiTfEquivalent(int card) {
    if (key(card, "tf-command")) return "fs";
    if (key(card, "tf-vault")) return "nav_suite";
    if (key(card, "tf-spark")) return "dh";
    if (key(card, "tf-pax")) return "parley";
    return nullptr;
}

// ---------------------------------------------------------------- playing a card in a window
float aiTfPlayValue(const Game& g, const Decision& d, int card) {
    const int p = d.player;
    const Player& me = g.players[size_t(p)];
    const int sys = d.system;
    const Win w = Win(d.window);
    auto is = [&](const char* k) { return key(card, k); };
    // Shatter as a cancel (the Sabotage question: d.card = the card played, targetPlayer = who played it)
    if (is("tf-shatter")) {
        if (w == Win::GenomeExhausted) {
            const int q = d.targetPlayer;
            if (q < 0 || q == p) return 0.f;
            return threat(g, p, q) >= 0.f && aiTfCardValue(g, q, TfDeck::Genome, d.value) >= 2.f ? 1.3f : 0.f;
        }
        const int c = d.card, by = d.targetPlayer;
        if (by == p || by < 0) return 0.f;
        if (key(c, "tf-stasis")) return g.activePlayer == p ? 3.f : 0.f;
        const bool combat = key(c, "tf-hardlight") || key(c, "tf-spark") || key(c, "tf-divinity") || key(c, "tf-feint") ||
                            key(c, "tf-trine") || key(c, "tf-converge") || key(c, "tf-meddle") || key(c, "tf-meld") || key(c, "tf-pax") ||
                            key(c, "tf-lash") || key(c, "tf-atomize");
        if (combat) return g.activeSystem >= 0 && hasUnits(g, p, g.activeSystem) ? 2.f : 0.f;
        if (key(c, "tf-timestop") || key(c, "tf-magnificence") || key(c, "tf-ignis") || key(c, "tf-flux"))
            return g.activeSystem >= 0 && hasUnits(g, p, g.activeSystem) ? 2.f : threat(g, p, by) >= 2.f ? 1.2f : 0.f;
        if (key(c, "tf-coerce") || key(c, "tf-genophage") || key(c, "tf-transpose")) return areNeighbours(g, p, by) || threat(g, p, by) >= 1.f ? 1.6f : 0.f;
        if (key(c, "tf-create") || key(c, "tf-elevate") || key(c, "tf-thieve") || key(c, "tf-manipulate")) return threat(g, p, by) >= 2.f ? 1.3f : 0.f;
        return 0.f;
    }
    if (is("tf-reverse")) {  // only when it gets us an earlier pick
        const int ini = g.tf.spliceBy >= 0 ? g.tf.spliceBy : d.targetPlayer;
        if (ini < 0 || ini == p) return 0.f;
        const int n = g.numPlayers;
        const int right = (ini - p + n) % n, left = (p - ini + n) % n;
        return left < right ? 0.9f : 0.f;
    }
    if (is("tf-engineer")) return 1.4f;
    if (is("tf-manipulate")) return 1.3f;
    if (is("tf-thieve")) return 2.2f;
    if (is("tf-lash")) {
        if (sys < 0) return 0.f;
        const int mine = unitDef(g, p, UnitType(d.value)).cost2;
        float best = 0.f;
        for (int q = 0; q < g.numPlayers; ++q) {
            if (q == p) continue;
            for (int t = 0; t < kUnitTypes; ++t) {
                if (unitDef(g, q, UnitType(t)).cost2 > mine) continue;
                bool here = g.systems[size_t(sys)].space[size_t(q)].n[t] > 0;
                for (int16_t x : g.systems[size_t(sys)].planets) here = here || g.planets[size_t(x)].units[size_t(q)].n[t] > 0;
                if (here) best = std::max(best, cost(g, q, t));
            }
        }
        return best >= 2.f ? 1.2f + 0.3f * best : best >= 1.f ? 0.7f : 0.f;
    }
    if (is("tf-atomize")) {
        if (sys < 0) return 0.f;
        float theirs = 0.f;
        for (int q = 0; q < g.numPlayers; ++q)
            if (q != p) theirs += unitsCost(g, q, sys);
        return theirs - 1.3f * unitsCost(g, p, sys) >= 5.f ? 2.f : 0.f;
    }
    if (is("tf-divinity")) {
        const float c = cost(g, p, d.value);
        return c >= 4.f ? 2.6f : c >= 2.f ? 1.2f : 0.f;
    }
    if (is("tf-trine")) return 1.6f;
    if (is("tf-converge")) {
        if (d.value == 1) return 0.9f;
        const int tgt = d.targetPlayer;
        if (tgt < 0 || tgt >= g.numPlayers || sys < 0) return 0.f;
        const Force& f = g.systems[size_t(sys)].space[size_t(tgt)];
        return f.count(UnitType::Fighter) > 0 && f.nonFighterShips() > 0 ? 1.3f : 0.f;
    }
    if (is("tf-feint")) return 2.f;
    if (is("tf-meteor")) return 1.3f;
    if (is("tf-twinning")) {
        const float v = aiTfComponentCardValue(g, p, d.value);
        return v >= 1.f ? v : 0.f;
    }
    if (is("tf-hardlight")) return d.value >= 1 ? 1.5f + 0.3f * float(std::min(d.value, 2)) : 0.f;
    if (is("tf-entangle")) {
        if (sys < 0 || g.activePlayer != p) return 0.f;
        const bool here = (wormholesOf(g, sys) & (kAlpha | kBeta | kGamma)) != 0 || (g.systems[size_t(sys)].d().anomalies & kRift) != 0;
        if (!here) return 0.f;
        int ships = 0;
        for (size_t s = 0; s < g.systems.size(); ++s) {
            if (int(s) == sys || g.systems[s].hasToken(p)) continue;
            const bool linked = (wormholesOf(g, int(s)) & (kAlpha | kBeta | kGamma)) != 0 || (g.systems[s].d().anomalies & kRift) != 0;
            if (linked) ships += g.systems[s].space[size_t(p)].nonFighterShips();
        }
        return ships >= 2 ? 1.2f + 0.2f * float(std::min(ships, 5)) : 0.f;
    }
    if (is("tf-cloak")) return sys >= 0 && otherShipsIn(g, p, sys) ? 1.6f : 0.f;
    if (is("tf-timestop")) return me.tactic >= 2 ? 1.5f : 0.f;
    if (is("tf-stasis")) {
        const int q = d.targetPlayer;
        if (q < 0 || q == p) return 0.f;
        return threat(g, p, q) >= 1.f || g.players[size_t(q)].vp >= 7 ? 1.8f : 0.f;
    }
    if (is("tf-tartarus")) return 1.2f;
    if (is("tf-meddle") || is("tf-meld")) {
        const int roller = g.sageRoller;
        if (g.sageDice.empty() || roller < 0) return 0.f;
        const bool mine = roller == p;
        for (size_t i = 0; i < g.sageDice.size() && i < g.sageNeed.size(); ++i) {
            const int v = g.sageDice[i], need = g.sageNeed[i];
            if (mine && v < need && (is("tf-meld") || need - v == 1)) return 1.6f;
            if (!mine && is("tf-meddle") && g.sageTarget == p && v >= need && v - need == 0) return 1.6f;
        }
        return 0.f;
    }
    return 0.f;
}

// ---------------------------------------------------------------- choices while a card resolves (Tag::CardTarget)
bool aiTfCardTarget(const Game& g, const Decision& d, Answer& out) {
    const int p = d.player;
    const Player& me = g.players[size_t(p)];
    const int c = d.card;
    auto is = [&](const char* k) { return key(c, k); };
    auto starts = [&](const char* s) { return d.prompt.rfind(s, 0) == 0; };
    if (!tfCard(c)) return false;
    if (is("tfm-dematerialize")) {  // (0.89.88) the most dangerous player's monument
        out = one(bestBy(d, [&](int id) { return threat(g, p, id / 100000); }));
        return true;
    }
    if (is("tf-lash") || is("tf-ignis")) {
        if (starts("Ignis: place")) {
            out = one(bestBy(d, [&](int s) { return ignisTarget(g, p, s); }));
            return true;
        }
        out = one(bestBy(d, [&](int id) {
            const int q = id / 1000000, t = id % 1000000 % 16;
            if (q == p) return -10.f;
            return cost(g, q, t) * (1.f + 0.15f * std::max(0.f, threat(g, p, q))) + (isStructure(UnitType(t)) ? 1.f : 0.f);
        }));
        return true;
    }
    if (is("tf-meteor")) {
        out = one(bestBy(d, [&](int x) {
            int def = 0;
            for (int q = 0; q < g.numPlayers; ++q)
                if (q != p) def += groundForcesOn(g, q, x);
            return float(planetResources(g, x) + planetInfluence(g, x)) - 3.f * float(def) + (g.planets[size_t(x)].owner == p ? -2.f : 0.f);
        }));
        return true;
    }
    // the splice's deck, named in the question's context
    const TfDeck deck = d.context.find("unit upgrade") != std::string::npos ? TfDeck::Upgrade
                        : d.context.find("genome") != std::string::npos      ? TfDeck::Genome
                        : d.context.find("paradigm") != std::string::npos    ? TfDeck::Paradigm
                                                                             : TfDeck::Ability;
    if (is("tf-manipulate")) {  // the card worth least to that player
        const int q = d.targetPlayer >= 0 && d.targetPlayer < g.numPlayers ? d.targetPlayer : p;
        out = one(bestBy(d, [&](int x) { return -aiTfCardValue(g, q, deck, x); }));
        return true;
    }
    if (is("tf-engineer")) {  // discard the cards worth most to the next players
        std::vector<std::pair<float, int>> v;
        for (const Option& o : d.options)
            if (o.enabled) v.push_back({-aiTfCardValue(g, p, deck, o.id), o.id});
        std::sort(v.begin(), v.end());
        Answer a;
        for (int i = 0; i < d.minPick && i < int(v.size()); ++i) a.picks.push_back(v[size_t(i)].second);
        out = a;
        return true;
    }
    if (is("tf-pax")) {
        out = one(bestBy(d, [&](int t) { return cost(g, d.targetPlayer >= 0 ? d.targetPlayer : p, t); }));
        return true;
    }
    if (is("tf-tartarus")) {
        out = one(bestBy(d, [&](int k) {
            float v = 0.f;
            for (int q = 0; q < g.numPlayers; ++q)
                if (q != p && !g.players[size_t(q)].eliminated)
                    v = std::max(v, aiStrategyCardValue(g, q, k) * (1.f + 0.2f * std::max(0.f, threat(g, p, q))));
            return v - 0.6f * aiStrategyCardValue(g, p, k);
        }));
        return true;
    }
    if (is("tf-meddle") || is("tf-meld")) {
        const bool mine = g.sageRoller == p;
        if (starts("Meddle: add")) {
            out = one(mine ? 1 : 0);
            return true;
        }
        out = one(bestBy(d, [&](int i) {
            if (i < 0 || i >= int(g.sageDice.size()) || i >= int(g.sageNeed.size())) return -9.f;
            const int v = g.sageDice[size_t(i)], need = g.sageNeed[size_t(i)];
            if (mine) return v < need ? (is("tf-meld") ? 5.f - float(need - v) * 0.1f : need - v == 1 ? 5.f : 0.f) : -1.f;
            return v >= need ? (v - need == 0 ? 5.f : 0.f) : -1.f;
        }));
        return true;
    }
    if (is("tf-transpose")) {
        if (starts("Transpose: with")) {
            out = one(bestBy(d, [&](int q) {
                float b = 0.f;
                for (int a : tfCardsOf(g, q, TfDeck::Ability)) b = std::max(b, seenAb(g, p, a));
                return b;
            }));
            return true;
        }
        if (starts("Transpose: give")) {
            out = one(bestBy(d, [&](int a) { return -abValue(g, p, a); }));
            return true;
        }
        out = one(bestBy(d, [&](int id) { return seenAb(g, p, id - 1000); }));
        return true;
    }
    if (is("tf-mutate")) {
        out = one(bestBy(d, [&](int a) { return -abValue(g, p, a); }));
        return true;
    }
    if (is("tf-coerce")) {
        if (starts("Coerce: give")) {  // we are the one giving: the ability worth least to us
            out = one(bestBy(d, [&](int a) { return -abValue(g, p, a); }));
            return true;
        }
        out = one(bestBy(d, [&](int q) { return float(g.players[size_t(q)].tf.ab.count()) + 0.3f * threat(g, p, q); }));
        return true;
    }
    if (is("tf-scarab")) {
        out = one(bestBy(d, [&](int id) {
            const int o = tfCardOrigin(TfDeck(id / 1000), id % 1000);
            int n = 0;
            for (int d2 = 0; d2 < 4; ++d2)
                for (int y : tfCardsOf(g, p, TfDeck(d2)))
                    if (o >= 0 && tfCardOrigin(TfDeck(d2), y) == o) ++n;
            return float(n);
        }));
        return true;
    }
    if (is("tf-genophage")) {
        out = one(bestBy(d, [&](int id) { return seenCard(g, p, id / 1000, TfDeck::Genome, id % 1000) + 0.3f * threat(g, p, id / 1000); }));
        return true;
    }
    if (is("tf-helix") || is("tf-evolve")) {
        const int pref[4] = {is("tf-evolve") ? 3 : 0, 0, 1, 2};
        for (int k : pref)
            if (has(d, k)) {
                out = one(k);
                return true;
            }
        out = one(first(d));
        return true;
    }
    if (is("tf-irradiate")) {
        const UnitType order[] = {UnitType::Dreadnought, UnitType::Cruiser, UnitType::Carrier, UnitType::Destroyer, UnitType::Fighter,
                                  UnitType::Infantry, UnitType::Mech, UnitType::WarSun, UnitType::PDS, UnitType::SpaceDock};
        for (UnitType t : order) {
            bool own = false;
            for (int u : tfCardsOf(g, p, TfDeck::Upgrade))
                if (kTfUpgrades[u].type == t) own = true;
            if (!own && has(d, int(t))) {
                out = one(int(t));
                return true;
            }
        }
        out = one(first(d));
        return true;
    }
    if (is("tf-locust")) {
        out = one(bestBy(d, [&](int id) {
            const int q = id % 16;
            return q == p ? -10.f : 1.f + 0.2f * threat(g, p, q);
        }));
        return true;
    }
    if (is("tf-magnificence")) {
        float v = 0.f;
        const int id = bestMagnificence(g, p, &d, &v);
        out = one(id >= 0 && has(d, id) ? id : first(d));
        return true;
    }
    if (is("tf-manifest")) {
        out = one(bestBy(d, [&](int s) { return float(productionCapacity(g, p, s)) + (g.systems[size_t(s)].home == p ? 0.5f : 0.f); }));
        return true;
    }
    if (is("tf-flux")) {
        out = one(bestBy(d, [&](int id) { return fluxValue(g, p, id); }));
        return true;
    }
    if (is("tf-unravel")) {
        if (starts("Unravel: place")) {
            out = one(bestBy(d, [&](int s) { return float(g.systems[size_t(s)].space[size_t(p)].nonFighterShips()); }));
            return true;
        }
        out = one(bestBy(d, [&](int id) { return id / 1000 == p ? 1.f : -1.f - 0.3f * threat(g, p, id / 1000); }));
        return true;
    }
    if (is("tf-rise")) {
        int sysCount = 0;
        for (size_t s = 0; s < g.systems.size(); ++s)
            if (hasShips(g, p, int(s)) && !otherShipsIn(g, p, int(s))) ++sysCount;
        const int planets = int(controlledPlanets(g, p).size());
        out = one(float(planets) >= 0.8f * float(sysCount) ? 0 : 1);
        return true;
    }
    if (is("tf-starflare")) {
        out = one(bestBy(d, [&](int s) { return starflareNet(g, p, s); }));
        return true;
    }
    if (is("tf-reflect")) {
        out = one(bestBy(d, [&](int k) {
            const int n = me.tradeGoods, conv = std::min(n - k, me.commodities + k);
            return float(conv) + 0.6f * float(k - conv);
        }));
        return true;
    }
    if (is("tf-feint")) {
        out = one(bestBy(d, [&](int s) { return g.systems[size_t(s)].home == p ? 10.f : float(g.systems[size_t(s)].space[size_t(p)].ships()); }));
        return true;
    }
    out = one(first(d));
    return true;
}

// ---------------------------------------------------------------- component actions: what one is worth now
float aiTfComponentCardValue(const Game& g, int p, int card) {
    const Player& me = g.players[size_t(p)];
    auto is = [&](const char* k) { return key(card, k); };
    if (!tfCard(card)) return 0.f;
    // (0.89.88) Monuments+'s two: another player's monument destroyed (the more dangerous the player, the better); ours raised
    if (is("tfm-dematerialize")) {
        float best = 0.f;
        for (int q = 0; q < g.numPlayers; ++q)
            if (q != p && !g.players[size_t(q)].eliminated && unitsOnBoard(g, q, UnitType::Monument) > 0)
                best = std::max(best, 0.9f + 0.25f * std::max(0.f, threat(g, p, q)));
        return best;
    }
    if (is("tfm-materialize")) return unitsAvailable(g, p, UnitType::Monument) > 0 ? aiMonumentCardBonus(g, p) : 0.f;
    if (is("tf-transpose")) {
        float worst = 1e9f, best = 0.f;
        for (int a : tfCardsOf(g, p, TfDeck::Ability)) worst = std::min(worst, abValue(g, p, a));
        for (int q = 0; q < g.numPlayers; ++q)
            if (q != p && areNeighbours(g, p, q))
                for (int a : tfCardsOf(g, q, TfDeck::Ability)) best = std::max(best, seenAb(g, p, a));
        return worst < 1e8f && best - worst >= 1.f ? std::min(2.2f, 0.6f + 0.4f * (best - worst)) : 0.f;
    }
    if (is("tf-mutate")) {
        float worst = 1e9f;
        for (int a : tfCardsOf(g, p, TfDeck::Ability)) worst = std::min(worst, abValue(g, p, a));
        return worst < 1.5f ? 1.0f : 0.f;
    }
    if (is("tf-scarab")) return std::min(2.5f, 0.5f * float(scarabBest(g, p)));
    if (is("tf-genophage")) {
        float best = 0.f;
        for (int q = 0; q < g.numPlayers; ++q)
            if (q != p && areNeighbours(g, p, q))
                for (int x : tfCardsOf(g, q, TfDeck::Genome)) best = std::max(best, seenCard(g, p, q, TfDeck::Genome, x));
        return best >= 2.f ? 0.9f : 0.f;
    }
    if (is("tf-helix")) return 0.8f;
    if (is("tf-evolve")) return 1.3f;
    if (is("tf-elevate")) return 1.7f;
    if (is("tf-irradiate")) return int(tfCardsOf(g, p, TfDeck::Upgrade).size()) < 6 ? 1.2f : 0.4f;
    if (is("tf-locust")) {
        int targets = 0;
        for (size_t s = 0; s < g.systems.size(); ++s) {
            if (!hasUnits(g, p, int(s))) continue;
            for (int16_t a : g.systems[s].adj)
                for (int q = 0; q < g.numPlayers; ++q)
                    if (q != p)
                        for (int16_t x : g.systems[size_t(a)].planets) targets += g.planets[size_t(x)].units[size_t(q)].count(UnitType::Infantry);
        }
        return targets >= 2 ? 1.0f : 0.f;
    }
    if (is("tf-magnificence")) {
        float v = 0.f;
        return bestMagnificence(g, p, nullptr, &v) >= 0 && v >= 1.f ? 1.5f : 0.f;
    }
    if (is("tf-manifest")) {
        int cap = 0;
        for (size_t s = 0; s < g.systems.size(); ++s)
            if (!blockaded(g, p, int(s))) cap = std::max(cap, productionCapacity(g, p, int(s)));
        return cap >= 3 && spendable(g, p, false) >= 2 ? 1.6f : 0.f;
    }
    if (is("tf-flux")) {
        float best = 0.f;
        for (size_t s = 0; s < g.systems.size(); ++s)
            if (g.systems[s].hasToken(p) && g.systems[s].space[size_t(p)].nonFighterShips() > 0 && g.systems[s].home != p)
                best = std::max(best, fluxValue(g, p, 100000 + p * 1000 + int(s)));
        return best >= 1.5f ? std::min(2.f, best) : 0.f;
    }
    if (is("tf-unravel")) return 0.f;
    if (is("tf-rise")) return controlledPlanets(g, p).size() >= 4 ? 1.3f : 0.6f;
    if (is("tf-ignis")) {
        if (me.tactic < 2) return 0.f;
        float best = 0.f;
        for (size_t s = 0; s < g.systems.size(); ++s) {
            const SystemState& sy = g.systems[s];
            if (sy.home >= 0 || sy.isHyperlane() || sy.offBoard || sy.hasToken(p)) continue;
            best = std::max(best, ignisTarget(g, p, int(s)));
        }
        return best >= 3.f ? 1.4f : 0.f;
    }
    if (is("tf-coerce")) return 1.8f;
    if (is("tf-create")) return 2.f;
    if (is("tf-starflare")) {
        float best = 0.f;
        for (size_t s = 0; s < g.systems.size(); ++s)
            if (g.systems[s].d().anomalies & kSupernova) best = std::max(best, starflareNet(g, p, int(s)));
        return best >= 1.5f ? 1.f : 0.f;
    }
    if (is("tf-reflect")) return me.tradeGoods >= 2 ? 1.f : 0.f;
    return 0.f;
}

}  // namespace ti
