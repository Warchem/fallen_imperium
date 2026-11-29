// Twilight's Fall (0.89.0): the ability cards' hooks that have no faction ability or technology to borrow from (or whose words
// differ from them). The cards that are word for word a faction's ability go through tfab() / facAb() where the faction's code
// is; those that are a technology's words through ownsTechKey (tf.cpp kTechAlias); those that are a commander's through
// commanderUsable (tfAbilityOfCommander).
#include <algorithm>
#include <cstring>

#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

bool Rules::tfCaged(int p, const char* heroKey) const {
    if (!tfParadigmHeld(p, heroKey)) return false;
    const_cast<Rules*>(this)->tfHeroFirst(p, findLeader(heroKey));  // (the hero code finds it as "the" hero: leaderIndex)
    return true;
}

// The hero entry of a paradigm first among p's leaders (the hero code uses leaderIndex(.., kHero))
void Rules::tfHeroFirst(int p, int leader) {
    auto& ls = G.players[size_t(p)].leaders;
    for (size_t i = 0; i < ls.size(); ++i)
        if (ls[i].leader == leader) {
            std::rotate(ls.begin(), ls.begin() + long(i), ls.begin() + long(i) + 1);
            return;
        }
}

// Paradigms <-> hero entries: a paradigm with a hero's ability has a hero entry (kReady) while it is held face up; a hero entry the
// hero code purged takes its paradigm with it (called before every question)
void Rules::tfLeaderSync() {
    for (int p = 0; p < G.numPlayers; ++p) {
        auto& ls = G.players[size_t(p)].leaders;
        for (size_t i = 0; i < ls.size();) {
            const int x = tfParadigmOfLeader(ls[i].leader);
            if (ls[i].status == kPurged && x >= 0) {
                G.players[size_t(p)].tf.par.clr(x);
                G.players[size_t(p)].tf.parHidden.clr(x);
                ls.erase(ls.begin() + long(i));
                continue;
            }
            ++i;
        }
        for (int x = 0; x < kTfParadigmCount; ++x) {
            const int l = kTfParadigms[x].leader;
            if (kLeaders[l].faction < 0 || !tfHasParadigm(G, p, x)) continue;
            bool have = false;
            for (const LeaderState& s : ls) have = have || s.leader == l;
            if (!have) ls.push_back(LeaderState{int16_t(l), kReady});
        }
        for (size_t i = 0; i < ls.size();) {  // (a paradigm gone some other way: its entry goes)
            const int x = tfParadigmOfLeader(ls[i].leader);
            if (x >= 0 && !G.players[size_t(p)].tf.par.has(x)) {
                ls.erase(ls.begin() + long(i));
                continue;
            }
            ++i;
        }
    }
}

int Rules::tfOwnerOf(int ab) const {
    for (int q = 0; q < G.numPlayers; ++q)
        if (!G.players[size_t(q)].eliminated && tfHasAb(G, q, ab)) return q;
    return -1;
}

// Inheritance Systems: "During the status phase: Draw 1 additional action card and gain 1 additional command token."
int Rules::tfStatusTokens(int p) const { return tfAbility(G, p, tfa::InheritanceSystems) ? 1 : 0; }

void Rules::tfGainedControl(int planet, int p, int old) {
    (void)old;
    const int sys = G.planets[size_t(planet)].system;
    // Liberate (Last Bastion origin): "When you gain control of a planet: Ready that planet if it contains a number of your infantry
    // equal to or greater than that planet's resource value; otherwise, place 1 infantry on that planet."
    if (tfAbility(G, p, tfa::Liberate)) {
        const int inf = G.planets[size_t(planet)].units[size_t(p)].count(UnitType::Infantry);
        if (inf >= planetResources(G, planet)) {
            if (G.planets[size_t(planet)].exhausted) {
                G.planets[size_t(planet)].exhausted = false;
                say(p, pn(p) + " readies " + planetName(planet) + " (Liberate).", sys);
            }
        } else if (unitsForPlacement(G, p, UnitType::Infantry) > 0) {
            addUnits(p, UnitType::Infantry, 1, sys, planet);
            say(p, pn(p) + " places 1 infantry on " + planetName(planet) + " (Liberate).", sys);
        }
    }
}

void Rules::tfAfterMove(int p, int sys) {
    const int n = G.numPlayers;
    tfGuildAgents(p, sys);
    // Stymie (Arborec origin): "After another player moves ships into a system that contains 1 or more of your units: You may place
    // 1 command token from that player's reinforcements in any non-home system."
    for (int q : clockwiseFrom(G, (p + 1) % n)) {
        if (q == p || !tfAbility(G, q, tfa::Stymie) || !hasUnits(G, q, sys) || reinforcementTokens(p) <= 0) continue;
        std::vector<Option> opts;
        for (size_t s = 0; s < G.systems.size(); ++s) {
            const SystemState& sy = G.systems[s];
            if (sy.home >= 0 || sy.hasToken(p) || sy.isHyperlane() || sy.offBoard) continue;
            const int ships = sy.space[size_t(p)].ships();
            opts.push_back({int(s), sysName(int(s)), ships ? std::to_string(ships) + " of their ships" : ""});
        }
        if (opts.empty()) continue;
        opts.push_back({-1, "Don't use Stymie", ""});
        const int prev = curFor_;
        curFor_ = p;
        const int s = tfAsk(q, Ab::Stymie, tfa::Stymie, "Stymie: put one of " + pn(p) + "'s command tokens in which system?", opts,
                            kTfAbilities[tfa::Stymie].text);
        curFor_ = prev;
        if (s < 0) continue;
        G.systems[size_t(s)].tokens |= uint16_t(1u << p);
        say(q, pn(q) + " uses Stymie: a command token of " + pn(p) + " goes to " + sysName(s) + ".", s);
    }
}

// A unit of p destroyed: Amalgamation ("Capture your opponent's non-structure units that are destroyed during combat") and the
// Vortexer ("Capture other players' infantry and fighters that are destroyed or removed in this unit's system or an adjacent system")
void Rules::tfCaptureDestroyed(int p, UnitType t, int k, int sys, int planet) {
    if (p < 0 || p >= G.numPlayers) return;
    // (0.89.88) The Flesh Cathedral (the Sickening Lurch's monument): "Capture all infantry destroyed in this system."
    if (t == UnitType::Infantry && !removing_ && monumentsOn() && tfmCathedral(p, k, sys)) return;
    const bool combat = (inSpaceCombat_ && planet < 0 && sys == combatSys_) || (inGroundCombat_ && planet >= 0 && planet == G.groundCombatPlanet);
    for (int c = 0; c < G.numPlayers; ++c) {
        if (c == p || G.players[size_t(c)].eliminated || !tfAbility(G, c, tfa::Amalgamation) || !combat) continue;
        if (G.fixes >= 46 && isStructure(t)) break;  // (0.89.88) "Capture your opponent's non-structure units"
        if ((combatSide_[0] == c || combatSide_[1] == c) && (combatSide_[0] == p || combatSide_[1] == p)) {
            capture(c, p, t, k, "Amalgamation");
            return;
        }
    }
    if ((t == UnitType::Infantry || t == UnitType::Fighter) && sys >= 0)
        for (int c = 0; c < G.numPlayers; ++c) {
            if (c == p || G.players[size_t(c)].eliminated || !tfHasUp(G, c, tfu::Vortexer)) continue;
            bool near = G.systems[size_t(sys)].space[size_t(c)].count(UnitType::Carrier) > 0;
            for (int16_t a : G.systems[size_t(sys)].adj)
                if (G.systems[size_t(a)].space[size_t(c)].count(UnitType::Carrier)) near = true;
            if (near) {
                capture(c, p, t, k, "Vortexer");
                return;
            }
        }
}

// Planesplitter: "+2 to the result of each of your units' combat rolls in The Fracture"; Starlancer XI (Il Na Viroset mech): "For each
// anomaly this unit is in or adjacent to, apply +1 to this unit's combat rolls"
void Rules::tfCombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m) {
    (void)opp;
    (void)planet;
    (void)space;
    if (p < 0 || p >= G.numPlayers || sys < 0) return;
    if (tfAbility(G, p, tfa::Planesplitter) && G.systems[size_t(sys)].fracture) m.all(2);
    if (monumentsOn()) tfmCombatMods(p, sys, m);  // (0.89.88) The Starlit Redoubt
    const int k = tfKingOf(G, p);
    // (0.89.1) Colada (the Saint of Swords' mech): "While this unit is being transported, choose 1 unit in its system that has a capacity
    // value to roll 1 additional die on its combat rolls." - each transported mech: the best ship with capacity
    if (space && k >= 0 && !std::strcmp(kTfKings[k].key, "bluetf") && mechAbilities(G)) {
        const Force& f = G.systems[size_t(sys)].space[size_t(p)];
        const int mechs = f.count(UnitType::Mech);
        int best = -1;
        for (int t : kShipIdx)
            if (f.n[t] && unitDef(G, p, UnitType(t)).capacity > 0 &&
                (best < 0 || unitDef(G, p, UnitType(t)).combat < unitDef(G, p, UnitType(best)).combat))
                best = t;
        if (mechs > 0 && best >= 0) m.extraDice[best] += mechs;
    }
    if (k >= 0 && !std::strcmp(kTfKings[k].key, "purpletf")) {
        int an = tileAnomalies(G, sys) ? 1 : 0;
        for (int16_t a : G.systems[size_t(sys)].adj)
            if (tileAnomalies(G, a)) ++an;
        m.perType[int(UnitType::Mech)] += an;
    }
}

// Supercharge: "Before making a combat roll: Choose 1 of your units and apply +2 to the results of its combat roll." (asked each
// round; the options best first - the unit whose dice gain the most). Starlancer II (Radiant Aur mech): "At the start of each round
// of ground combat, you may spend 1 token from your strategy pool to repair all of your mechs."
void Rules::tfCombatRoundStart(int att, int def, int sys, int planet, bool space, RollMods mods[2]) {
    const int side[2] = {att, def};
    for (int i = 0; i < 2; ++i) {
        const int p = side[i];
        if (p < 0 || p >= G.numPlayers) continue;
        const Force& f = space || planet < 0 ? G.systems[size_t(sys)].space[size_t(p)] : G.planets[size_t(planet)].units[size_t(p)];
        if (tfAbility(G, p, tfa::Supercharge) && mods[i].oneType < 0) {
            std::vector<std::pair<int, int>> v;  // (gain, type)
            for (int t = 0; t < kUnitTypes; ++t) {
                if (!f.n[t]) continue;
                const UnitDef& u = unitDef(G, p, UnitType(t));
                if (u.combat <= 0) continue;
                v.push_back({std::max(1, int(u.combatDice)) * std::max(0, std::min(2, int(u.combat) - 1)) * 10 + u.combatDice, t});
            }
            std::sort(v.begin(), v.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first > b.first; });
            if (!v.empty()) {
                int t = v[0].second;
                if (v.size() > 1) {
                    std::vector<Option> o;
                    for (const auto& x : v) o.push_back({x.second, unitTypeName(UnitType(x.second)), "+2 to its combat roll this round"});
                    t = tfAsk(p, Ab::TfAbility, tfa::Supercharge, "Supercharge: which of your units gets +2 this combat round?", o);
                }
                mods[i].oneType = t;
                mods[i].oneBonus = 2;
            }
        }
        const int k = tfKingOf(G, p);
        if (!space && planet >= 0 && k >= 0 && !std::strcmp(kTfKings[k].key, "orangetf") && f.dmg[int(UnitType::Mech)] > 0 &&
            G.players[size_t(p)].strategy > 0 &&
            tfYes(p, Ab::TfAbility, -1, "Starlancer II: spend 1 token from your strategy pool to repair all of your mechs?")) {
            spendStrategy(p, 1);
            for (Force* fo : {&G.planets[size_t(planet)].units[size_t(p)], &G.systems[size_t(sys)].space[size_t(p)]})
                fo->dmg[int(UnitType::Mech)] = 0;
            say(p, pn(p) + " repairs their mechs (Starlancer II).", sys);
        }
    }
}

}  // namespace ti
