// Monuments+ for Twilight's Fall (0.89.88; Cacotopos's v3.12 cards, the owner's "TF/King *.jpg" files) - with both modules on, each of
// the 8 kings has a monument (giveMonument: the set "TF" arrives with fixes 46, so older games replay as they were). The cards' own
// words (tools/gen_monuments.py):
//   The Serrated Throne (Ruby Monarch) - "DEPLOY: At the start of a ground combat involving your units, place this unit on that planet,
//       then produce 2 hits against each other player's units on this planet." DEPLOY places from the reinforcements only (Monuments+
//       FAQ), on a planet its card allows (the Monuments event card: "can only be placed on planets ... matching their traits") - the
//       planet of the combat, whoever controls it. Placed on another player's planet by an attacker who then loses: a structure on a
//       planet its owner doesn't control - destroyed (tfmGroundCombatOver; RULES-CHECK).
//   The Starlit Redoubt (Radiant Aur) - "At the start of an action you may allow any players' mechs in this and adjacent systems to gain
//       +1 to their combat rolls until the end of that action." Asked at the start of each tactical action (the actions with combat)
//       whose active system is in or next to its system, when anyone has mechs there; the +1 goes to the chosen players' mechs fighting
//       in this or an adjacent system (RULES-CHECK).
//   Aura Vault (Avarice Rex) - "When you splice, you may place 1 command token from your reinforcements on this card, if able. You may
//       remove a token from this card to cancel a hit in this or an adjacent system." Tokens on the card: Player::monTokens (out of the
//       reinforcements - Rules::reinforcementTokens); the hits cancelled are those against the owner's own units (RULES-CHECK).
//   The Crown of Thorns (Il Sai Lakoe) - "At the start of a ground combat not involving your units in this and adjacent systems, you may
//       produce 1 hit against a player's units in that combat. Units cannot be placed into coexistence in this system." (query
//       coexistBarred: Ambassador / Pacifist / Doctor Carrina refused there)
//   Caracas (Saint of Swords) - "At the start of any tactical action, you may choose any number of destroyers or cruisers in this
//       system. Those units without a capacity gain a capacity value of 1 until the end of this tactical action." Choosing them all
//       costs nothing: all of them, every tactical action (TacticalEffects::caracas*; checkMovePlan, forceCapacity).
//   Halo Cortex (Il Na Viroset) - placed in the space area of a system with a planet its owner controls (kMonSpaceOwned); PRODUCTION 3 and
//       CAPACITY 3 there (productionCapacity, forceCapacity); "1 ship in this system does not count against your fleet limit" (fleetUse).
//   Avatar of Mirrors (El Nen Janovet) - "While this unit is on the game board it is a mech as well as a monument. It can be
//       transported." (query avatarMech / avatarCount: a ground force - carried, committed, fighting with COMBAT 4 x2 and SUSTAIN
//       DAMAGE, taking planets; the Redoubt's +1 counts it as a mech)
//   The Flesh Cathedral (Sickening Lurch) - "Capture all infantry destroyed in this system. You may spend captured infantry as if they
//       were resources when producing units on this planet." (tfCaptureDestroyed; production in its system - RULES-CHECK)
// Action cards (1 of each, only in a Twilight's Fall deck with Monuments+): Dematerialize - "ACTION: Destroy another player's monument.";
// Materialize - "ACTION: Place your monument on the game board, following its printed placement requirements. You cannot place your
// monument on a planet you do not control." (from the reinforcements, or the one on the board taken back - LRR 23.4a).
// Civitas: Monuments+'s Civitas card replaces Twilight's Fall's (data.cpp strategyPrimary / strategySecondary; construction() plays it).
#include <algorithm>
#include <cstring>

#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

namespace {
std::vector<int> inOrNextTf(const Game& g, int sys) {
    std::vector<int> v;
    if (sys < 0) return v;
    v.push_back(sys);
    for (int16_t a : g.systems[size_t(sys)].adj)
        if (std::find(v.begin(), v.end(), int(a)) == v.end()) v.push_back(a);
    return v;
}
bool inListTf(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
bool key(int card, const char* k) { return card >= 0 && card < kActionCardCount && !std::strcmp(kActionCards[card].key, k); }
// the players (and neutral units) with mechs - or the Avatar of Mirrors - in these systems
uint16_t mechPlayersIn(const Game& g, const std::vector<int>& systems) {
    uint16_t m = 0;
    for (int q = 0; q < g.numPlayers; ++q) {
        if (g.players[size_t(q)].eliminated) continue;
        for (int s : systems) {
            const SystemState& sy = g.systems[size_t(s)];
            int n = sy.space[size_t(q)].count(UnitType::Mech) + avatarCount(g, q, sy.space[size_t(q)]);
            for (int16_t x : sy.planets) n += g.planets[size_t(x)].units[size_t(q)].count(UnitType::Mech) + avatarCount(g, q, g.planets[size_t(x)].units[size_t(q)]);
            if (n > 0) {
                m = uint16_t(m | (1u << q));
                break;
            }
        }
    }
    return m;
}
}  // namespace

int Rules::tfmPick(int p, int card, int ask, const std::string& prompt, std::vector<Option> opts, const std::string& context, int sys,
                   int planet, int amount) {
    if (mutedFor_ >= 0 && p != mutedFor_) {  // (as mpick: the "don't" answer)
        for (const Option& o : opts)
            if (o.id == -1 || o.id == 0) return o.id;
    }
    Decision d;
    d.player = p;
    d.kind = DecisionKind::Pick;
    d.tag = Tag::MonumentAbility;
    d.prompt = prompt;
    d.context = context;
    d.options = std::move(opts);
    d.ability = card;
    d.value = ask;
    d.system = sys;
    d.planet = planet;
    d.amount = amount;
    if (curFor_ >= 0) d.targetPlayer = curFor_;
    std::vector<Option> copy = d.options;
    d.validate = [copy](const Answer& a) -> std::string {
        if (a.picks.size() != 1) return "Choose one option.";
        for (const Option& o : copy)
            if (o.id == a.picks[0]) return o.enabled ? "" : "That option isn't available.";
        return "Not one of the options.";
    };
    Answer a = E.ask(std::move(d));
    return a.picks[0];
}

// ------------------------------------------------------------------ the start of a ground combat
void Rules::tfmGroundCombatStart(int att, int def, int planet) {
    if (planet < 0 || planet >= int(G.planets.size())) return;
    const int sys = G.planets[size_t(planet)].system;
    // the units of q that fight there (as groundCombatRun's mask): the hits go to these
    auto fightMask = [&](int q) {
        int m = (1 << int(UnitType::Infantry)) | (1 << int(UnitType::Mech));
        if (q >= 0 && q < G.numPlayers && fightersLand(q, sys)) m |= 1 << int(UnitType::Fighter);
        if (q >= 0 && q < G.numPlayers && helTitans(G, q)) m |= 1 << int(UnitType::PDS);
        if (q >= 0 && q < G.numPlayers && sleepingWorldOn(G, q, planet)) m |= 1 << int(UnitType::Monument);
        return m;
    };
    auto fights = [&](int q) {
        const Force& f = G.planets[size_t(planet)].units[size_t(q)];
        const int m = fightMask(q);
        for (int t = 0; t < kUnitTypes; ++t)
            if (((m >> t) & 1) && f.n[t]) return true;
        return false;
    };
    auto others = [&](int side) {  // the other players (and neutral units) with fighting units on the planet
        std::vector<int> v;
        for (int q = 0; q < kSides; ++q) {
            if (q == side || (q >= G.numPlayers && q != kNeutral) || (q < G.numPlayers && G.players[size_t(q)].eliminated)) continue;
            if (fights(q)) v.push_back(q);
        }
        return v;
    };
    // The Serrated Throne: DEPLOY
    const int throne = monumentIndex("redtf");
    for (int side : {def, att}) {
        if (side < 0 || side >= G.numPlayers || throne < 0 || !monCardHas(G, side, "redtf")) continue;
        if (unitsAvailable(G, side, UnitType::Monument) <= 0 || isDMZ(G, planet) || !monumentFitsPlanetCard(G, throne, planet)) continue;
        if (others(side).empty()) continue;
        curPlanet_ = planet;
        curFor_ = side == att ? def : att;
        const bool go = tfmPick(side, throne, kMonAskRedtf,
                                monName(throne) + ": DEPLOY it on " + planetName(planet) + " - 2 hits against each other player's units there?",
                                {{1, "Deploy it", "Your monument stands on " + planetName(planet) + " from now on."}, {0, "Not now", ""}},
                                kMonuments[throne].text, sys, planet, 2) == 1;
        curPlanet_ = -1;
        curFor_ = -1;
        if (!go) continue;
        placeMonument(side, monumentOptionId(planet, -1));
        say(side, pn(side) + "'s " + monName(throne) + " produces 2 hits against each other player's units on " + planetName(planet) + " (DEPLOY).", sys);
        for (int q : others(side)) assignHits(q, sys, planet, 2, fightMask(q), "The Serrated Throne", side);
    }
    // The Crown of Thorns: a ground combat in or next to its system that its owner isn't part of
    const int crown = monumentIndex("greentf");
    for (int o = 0; o < G.numPlayers && crown >= 0; ++o) {
        if (o == att || o == def || G.players[size_t(o)].eliminated) continue;
        int s = -1;
        if (!monAbilityAt(G, o, "greentf", &s) || !inListTf(inOrNextTf(G, s), sys)) continue;
        std::vector<Option> opts;
        for (int q : {def, att})
            if (q >= 0 && (q < G.numPlayers || q == kNeutral) && fights(q))
                opts.push_back({q, "1 hit against " + pn(q) + "'s units", q == def ? "The defender." : "The attacker."});
        if (opts.empty()) continue;
        opts.push_back({-1, "No hit", ""});
        const int q = tfmPick(o, crown, kMonAskGreentf, monName(crown) + ": produce 1 hit in the ground combat on " + planetName(planet) + "?", opts,
                              kMonuments[crown].text, sys, planet, 1);
        if (q < 0) continue;
        monEvent(o, crown, pn(o) + "'s " + monName(crown) + " produces 1 hit against " + pn(q) + "'s units on " + planetName(planet) + ".", sys);
        assignHits(q, sys, planet, 1, fightMask(q), "The Crown of Thorns", o);
    }
}

// a Serrated Throne its owner deployed on a planet they didn't take: a structure on another player's planet - destroyed
void Rules::tfmGroundCombatOver(int planet) {
    if (planet < 0 || planet >= int(G.planets.size())) return;
    PlanetState& ps = G.planets[size_t(planet)];
    for (int q = 0; q < G.numPlayers; ++q) {
        const int k = ps.units[size_t(q)].count(UnitType::Monument);
        if (!k || !monCardHas(G, q, "redtf") || ps.owner == q || ((ps.coexist >> q) & 1) || groundForcesOn(G, q, planet) > 0) continue;
        const int m = monumentIndex("redtf");
        say(q, pn(q) + "'s " + monName(m) + " stands on " + planetName(planet) + ", a planet they don't control - it is destroyed.", ps.system);
        destroyUnits(q, UnitType::Monument, k, ps.system, planet, ps.owner, "on a planet its owner doesn't control");
    }
}

// ------------------------------------------------------------------ the start of a tactical action
void Rules::tfmTacticalStart(int p, int sys) {
    for (int o = 0; o < G.numPlayers; ++o) {
        if (G.players[size_t(o)].eliminated) continue;
        int s = -1;
        // Caracas: every destroyer / cruiser of its owner in its system that has no capacity (there's nothing to lose by choosing them)
        if (monAbilityAt(G, o, "bluetf", &s)) {
            const Force& f = G.systems[size_t(s)].space[size_t(o)];
            const int dn = unitDef(G, o, UnitType::Destroyer).capacity <= 0 ? f.count(UnitType::Destroyer) : 0;
            const int cn = unitDef(G, o, UnitType::Cruiser).capacity <= 0 ? f.count(UnitType::Cruiser) : 0;
            if (dn + cn > 0) {
                G.fx.caracasOwner = int8_t(o);
                G.fx.caracasSys = int16_t(s);
                G.fx.caracasN[0] = uint8_t(dn);
                G.fx.caracasN[1] = uint8_t(cn);
                if (o == p) {
                    std::string what = dn ? std::to_string(dn) + (dn == 1 ? " destroyer" : " destroyers") : "";
                    if (cn) what += std::string(dn ? " and " : "") + std::to_string(cn) + (cn == 1 ? " cruiser" : " cruisers");
                    say(o, "Caracas: " + pn(o) + "'s " + what + " in " + sysName(s) + " have a capacity of 1 this tactical action.", s);
                }
            }
        }
        // The Starlit Redoubt: whose mechs in and next to its system gain +1 this action (asked when the system activated is one of them:
        // the +1 is for the combats there)
        s = -1;
        if (monAbilityAt(G, o, "orangetf", &s) && inListTf(inOrNextTf(G, s), sys)) {
            const uint16_t present = mechPlayersIn(G, inOrNextTf(G, s));
            if (!present) continue;
            const int card = monumentIndex("orangetf");
            uint16_t mask = 0;
            if (G.players[size_t(o)].human && redoubtQuiet_[o] == G.round) {
                mask = uint16_t(redoubtPref_[o] & present);
            } else {
                std::vector<Option> opts;
                auto add = [&](uint16_t m, const std::string& label, const std::string& detail) {
                    for (const Option& x : opts)
                        if (x.id == int(m)) return;
                    opts.push_back({int(m), label, detail});
                };
                const bool mine = (present >> o) & 1;
                if (mine) add(uint16_t(1u << o), "Your mechs only", "");
                for (int q = 0; q < G.numPlayers; ++q)
                    if (q != o && ((present >> q) & 1))
                        add(uint16_t((mine ? (1u << o) : 0u) | (1u << q)), mine ? "Yours and " + pn(q) + "'s" : pn(q) + "'s mechs", "");
                add(present, "Every player's mechs there", "");
                add(0, "Nobody's", "");
                if (G.players[size_t(o)].human && mine)
                    opts.push_back({0x10000 | int(1u << o), "Your mechs only - the same for the rest of this round", "Not asked again this round."});
                const int c = tfmPick(o, card, kMonAskOrangetf,
                                      monName(card) + ": whose mechs in and next to " + sysName(s) + " gain +1 to their combat rolls this action?", opts,
                                      kMonuments[card].text, s, -1, 0);
                if (c & 0x10000) {
                    redoubtQuiet_[o] = G.round;
                    redoubtPref_[o] = uint16_t(c & 0xFFFF);
                }
                mask = uint16_t(c & 0xFFFF);
            }
            G.fx.redoubtSys = int16_t(s);
            G.fx.redoubtMask = mask;
            if (mask) {
                std::string who;
                for (int q = 0; q < G.numPlayers; ++q)
                    if ((mask >> q) & 1) who += std::string(who.empty() ? "" : ", ") + pn(q);
                monEvent(o, card, monName(card) + ": " + who + " - mechs in and next to " + sysName(s) + " gain +1 to their combat rolls this action.", s);
            }
        }
    }
}

void Rules::tfmCombatMods(int p, int sys, RollMods& m) {
    if (G.fx.redoubtSys < 0 || p < 0 || p >= G.numPlayers || !((G.fx.redoubtMask >> p) & 1)) return;
    if (!inListTf(inOrNextTf(G, G.fx.redoubtSys), sys)) return;
    m.perType[int(UnitType::Mech)] += 1;
    if (avatarMech(G, p)) m.perType[int(UnitType::Monument)] += 1;  // (the Avatar of Mirrors is a mech)
}

// ------------------------------------------------------------------ Aura Vault
void Rules::tfmSpliced(int p) {
    if (p < 0 || p >= G.numPlayers || !monCardHas(G, p, "yellowtf") || reinforcementTokens(p) <= 0) return;
    const int card = monumentIndex("yellowtf");
    Player& pl = G.players[size_t(p)];
    if (!myes(p, card, kMonAskYellowtf, monName(card) + ": place 1 command token from your reinforcements on the card?",
              std::to_string(pl.monTokens) + " on it now. " + kMonuments[card].text))
        return;
    pl.monTokens = int8_t(pl.monTokens + 1);
    monEvent(p, card, pn(p) + " places a command token on " + monName(card) + " (" + std::to_string(pl.monTokens) + " there).");
}

int Rules::tfmCancelHits(int victim, int sys, int planet, int hits, int mask) {
    if (victim < 0 || victim >= G.numPlayers || hits <= 0 || sys < 0) return hits;
    Player& pl = G.players[size_t(victim)];
    int s = -1;
    if (pl.monTokens <= 0 || !monAbilityAt(G, victim, "yellowtf", &s) || !inListTf(inOrNextTf(G, s), sys)) return hits;
    if (maxAbsorbableHits(G, victim, sys, planet, mask) <= 0) return hits;
    const int card = monumentIndex("yellowtf");
    const int most = std::min<int>(pl.monTokens, hits);
    std::vector<Option> opts;
    for (int k = most; k >= 1; --k)
        opts.push_back({k, "Cancel " + std::to_string(k) + (k == 1 ? " hit" : " hits"), std::to_string(k) + (k == 1 ? " token" : " tokens") + " off the card."});
    opts.push_back({0, "Don't cancel", std::to_string(pl.monTokens) + " on the card."});
    const int k = tfmPick(victim, card, kMonAskYellowtfHit,
                          monName(card) + ": " + std::to_string(hits) + (hits == 1 ? " hit" : " hits") + " against your units " +
                              (planet >= 0 ? "on " + planetName(planet) : "in " + sysName(sys)) + " - cancel some?",
                          opts, kMonuments[card].text, sys, planet, hits);
    if (k <= 0) return hits;
    pl.monTokens = int8_t(pl.monTokens - k);
    monEvent(victim, card, pn(victim) + " removes " + std::to_string(k) + (k == 1 ? " token" : " tokens") + " from " + monName(card) + ": " +
                               std::to_string(k) + (k == 1 ? " hit is" : " hits are") + " cancelled.",
             sys);
    return hits - k;
}

// ------------------------------------------------------------------ The Flesh Cathedral
bool Rules::tfmCathedral(int p, int k, int sys) {
    if (k <= 0 || sys < 0) return false;
    for (int b = 0; b < G.numPlayers; ++b) {
        int s = -1;
        if (G.players[size_t(b)].eliminated || !monAbilityAt(G, b, "blacktf", &s) || s != sys) continue;
        const size_t before = G.players[size_t(b)].captured.size();
        capture(b, p, UnitType::Infantry, k, "The Flesh Cathedral");
        return G.players[size_t(b)].captured.size() > before;
    }
    return false;
}

int Rules::tfmCathedralSpend(int p, int sys, int cost) {
    const int n = cathedralInfantry(G, p, sys);
    const int most = std::min(n, cost);
    if (most <= 0) return 0;
    const int least = std::max(0, std::min(most, cost - spendable(G, p, false)));
    const int card = monumentIndex("blacktf");
    int k = least;
    if (most > least) {
        std::vector<Option> opts;
        for (int i = most; i >= least; --i)
            opts.push_back({i, i ? "Spend " + std::to_string(i) + " captured infantry" : "None", i ? std::to_string(i) + " resources less to pay." : ""});
        k = tfmPick(p, card, kMonAskBlacktf, monName(card) + ": spend captured infantry as resources toward this production (" + std::to_string(cost) + ")?",
                    opts, std::to_string(n) + " captured infantry on your faction sheet. " + kMonuments[card].text, sys, -1, cost);
    }
    if (k <= 0) return 0;
    for (int i = 0; i < k; ++i) returnCaptured(p, UnitType::Infantry);
    monEvent(p, card, pn(p) + " spends " + std::to_string(k) + " captured infantry as resources (" + monName(card) + ").", sys);
    return k;
}

// ------------------------------------------------------------------ Dematerialize / Materialize
bool Rules::tfmCardUsable(int p, int card) const {
    if (!monumentsOn() || p < 0 || p >= G.numPlayers) return false;
    if (key(card, "tfm-dematerialize")) {
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != p && !G.players[size_t(q)].eliminated && unitsOnBoard(G, q, UnitType::Monument) > 0) return true;
        return false;
    }
    if (key(card, "tfm-materialize"))
        return playerMonument(G, p) >= 0 && !const_cast<Rules*>(this)->monumentSpots(p, false).empty();  // (monumentSpots only reads)
    return false;
}

bool Rules::tfmResolve(int p, int card) {
    if (key(card, "tfm-dematerialize")) {
        std::vector<Option> opts;  // id: player * 100000 + planet, or + 50000 + system for one in a space area
        for (int q = 0; q < G.numPlayers; ++q) {
            if (q == p || G.players[size_t(q)].eliminated) continue;
            int planet = -1;
            const int s = monumentSystem(G, q, &planet);
            if (s < 0) continue;
            const std::string name = kUnits[G.players[size_t(q)].unit[int(UnitType::Monument)]].name;
            opts.push_back({q * 100000 + (planet >= 0 ? planet : 50000 + s), pn(q) + "'s " + name,
                            planet >= 0 ? "On " + planetName(planet) + "." : "In " + sysName(s) + ".", true, s});
        }
        if (opts.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Dematerialize: destroy whose monument?", opts, actionCardText(card), true);
        const int q = id / 100000, loc = id % 100000;
        const int planet = loc < 50000 ? loc : -1, s = planet >= 0 ? G.planets[size_t(planet)].system : loc - 50000;
        say(p, pn(p) + " destroys " + pn(q) + "'s monument " + (planet >= 0 ? "on " + planetName(planet) : "in " + sysName(s)) + " (Dematerialize).", s);
        destroyUnits(q, UnitType::Monument, 1, s, planet, p, "Dematerialize");
        if (planet < 0) removeExcessCapacity(q, s);  // (the Halo Cortex's capacity is gone)
        return true;
    }
    if (key(card, "tfm-materialize")) {
        std::vector<Option> opts = monumentSpots(p, false);
        if (opts.empty()) return true;
        const int c = pick(p, Tag::MonumentPlace, "Materialize: place your monument where?", opts, actionCardText(card), true);
        placeMonument(p, c);
        return true;
    }
    return false;
}

}  // namespace ti
