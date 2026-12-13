// Twilight's Fall (0.89.0): its 50 action cards (44 kinds), with the cards' own wording (gamedata.inc kTfActionTexts, from AsyncTI4
// action_cards/twilights_fall.json). Only shuffled into Twilight's Fall games (rules_tf.cpp tfSetupDecks), so nothing here reaches
// another game: every new window below is opened only with the mode on. The AI is in ai/ai_tf_cards.cpp.
//
// Where a card does what an older card does, it reuses that code: Spark = Direct Hit, Pax = Parley + 1 destroyed, Hardlight =
// Shields Holding (ground combat too), Vault = Navigation Suite, Command = Flank Speed + asteroid fields, Shatter = Sabotage
// (and the Twilight's Fall genomes the rules code itself exhausts), Magnificence = Airo Shir Aur, Meddle / Meld = Confused Sage's
// moment, Stasis = Troubadour's end of the turn.
#include <algorithm>
#include <cstring>

#include "engine/map.h"
#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

namespace {
bool key(int card, const char* k) { return card >= 0 && card < kActionCardCount && !std::strcmp(kActionCards[card].key, k); }
// the cards that work (all of them: kept as a list so a card can be switched off while it is checked)
const char* const kDone[] = {"tf-transpose", "tf-mutate",  "tf-scarab",  "tf-genophage", "tf-engineer",    "tf-helix",
                             "tf-thieve",    "tf-lash",    "tf-locust",  "tf-spark",     "tf-command",     "tf-shatter",
                             "tf-evolve",    "tf-magnificence", "tf-irradiate", "tf-reverse", "tf-manipulate", "tf-twinning",
                             "tf-meddle",    "tf-hardlight", "tf-meteor", "tf-feint",    "tf-manifest",    "tf-flux",
                             "tf-entangle",  "tf-unravel", "tf-rise",    "tf-atomize",   "tf-trine",       "tf-pax",
                             "tf-ignis",     "tf-coerce",  "tf-stasis",  "tf-tartarus",  "tf-create",      "tf-timestop",
                             "tf-starflare", "tf-vault",   "tf-meld",    "tf-reflect",   "tf-elevate",     "tf-cloak",
                             "tf-converge",  "tf-divinity",
                             "tfm-dematerialize", "tfm-materialize"};  // (0.89.88: Monuments+'s two, rules_monuments_tf.cpp)
bool supernovaSys(const Game& g, int s) { return (g.systems[size_t(s)].d().anomalies & kSupernova) != 0; }
// systems within 2 moves (adjacency) of s, s included
std::vector<int> within2(const Game& g, int s) {
    std::vector<int> out{s};
    for (int16_t a : g.systems[size_t(s)].adj) {
        if (std::find(out.begin(), out.end(), int(a)) == out.end()) out.push_back(a);
        for (int16_t b : g.systems[size_t(a)].adj)
            if (std::find(out.begin(), out.end(), int(b)) == out.end()) out.push_back(b);
    }
    return out;
}
}  // namespace

bool tfCard(int card) { return card >= 0 && card < kActionCardCount && kActionCards[card].source == Source::TwilightsFall; }
bool tfActionCardDone(const char* k) {
    for (const char* d : kDone)
        if (!std::strcmp(d, k)) return true;
    return false;
}

// ------------------------------------------------------------------ helpers the cards share
// another player's (or neutral) units in this system, in space or on its planets
bool Rules::tfOthersIn(int p, int sys) const {
    const SystemState& sy = G.systems[size_t(sys)];
    for (int q = 0; q < kSides; ++q) {
        if (q == p) continue;
        if (!sy.space[size_t(q)].empty()) return true;
        for (int16_t x : sy.planets)
            if (!G.planets[size_t(x)].units[size_t(q)].empty()) return true;
    }
    return false;
}
std::vector<int> Rules::tfNeighboursOf(int p) const {
    std::vector<int> out;
    for (int q = 0; q < G.numPlayers; ++q)
        if (q != p && !G.players[size_t(q)].eliminated && areNeighbours(G, p, q)) out.push_back(q);
    return out;
}

// cancel-on-a-genome (Shatter): the Twilight's Fall genomes the rules code exhausts itself; true = cancelled, no effect
bool Rules::tfShattered(int p, int genome) {
    if (!tfOn()) return false;
    WinCtx w;
    w.w = Win::GenomeExhausted;
    w.a = p;
    w.value = genome;
    if (!cardHas(window(w), "tf-shatter")) return false;
    say(p, std::string("The ") + kTfGenomes[genome].name + " is exhausted without effect (Shatter).");
    return true;
}

// Divinity: "When 1 of your units would be destroyed: It is not destroyed instead." - how many of k survive (0 or 1)
int Rules::tfDivinity(int p, UnitType t, int k, int sys, int planet, int byPlayer) {
    if (!tfOn() || k <= 0 || p < 0 || p >= G.numPlayers || G.players[size_t(p)].actionCards.empty()) return 0;
    WinCtx w;
    w.w = Win::WouldDestroy;
    w.a = p;
    w.b = byPlayer;
    w.sys = sys;
    w.planet = planet;
    w.space = planet < 0;
    w.value = int(t);
    if (!cardHas(window(w), "tf-divinity", p)) return 0;
    say(p, pn(p) + "'s " + unitTypeName(t) + " is not destroyed (Divinity).", sys);
    return 1;
}

// Lash / Atomize: after p's unit(s) of type t were destroyed in sys
void Rules::tfDestroyedWindow(int p, UnitType t, int sys, int planet, int byPlayer) {
    if (!tfOn() || sys < 0 || p < 0 || p >= G.numPlayers || G.players[size_t(p)].actionCards.empty()) return;
    WinCtx w;
    w.w = Win::UnitDestroyed;
    w.a = p;
    w.b = byPlayer;
    w.sys = sys;
    w.planet = planet;
    w.space = planet < 0;
    w.value = int(t);
    window(w);
}

// Trine: "During the SPACE CANNON OFFENSE step of a tactical action" - players whose units up to 2 systems away fire
void Rules::tfCannonStep(int p, int sys) {
    tfTrine_ = 0;
    if (!tfOn()) return;
    WinCtx w;
    w.w = Win::CannonOffenseStep;
    w.active = p;
    w.a = p;
    w.sys = sys;
    window(w);
}

// Converge: "Before you roll dice for SPACE CANNON" (defense: hits on mechs first)
bool Rules::tfConverge(int q, int target, int sys, bool defense) {
    if (!tfOn() || q < 0 || q >= G.numPlayers || G.players[size_t(q)].actionCards.empty()) return false;
    WinCtx w;
    w.w = Win::BeforeCannonRoll;
    w.a = q;
    w.b = target;
    w.sys = sys;
    w.value = defense ? 1 : 0;
    if (!cardHas(window(w), "tf-converge", q)) return false;
    say(q, pn(q) + "'s space cannon hits go to " + (defense ? "mechs" : "non-fighter ships") + " first (Converge).", sys);
    return true;
}

// Feint: "When you announce a retreat: Your units immediately retreat to an eligible system; do not place a command token in
// that system." true = they retreated
bool Rules::tfFeint(int who, int opp, int sys) {
    if (!tfOn() || G.players[size_t(who)].actionCards.empty()) return false;
    const std::vector<int> dest = retreatOptions(who, sys);
    if (dest.empty()) return false;
    WinCtx w;
    w.w = Win::RetreatAnnounced;
    w.a = who;
    w.b = opp;
    w.sys = sys;
    if (!cardHas(window(w), "tf-feint", who)) return false;
    std::vector<Option> opts;
    for (int x : dest) opts.push_back({x, sysName(x), ""});
    const int prev = curCard_;
    curCard_ = findActionCard("tf-feint");
    const int to = opts.size() == 1 ? opts[0].id : pick(who, Tag::RetreatTo, "Feint: retreat to which system?", opts, "", true);
    curCard_ = prev;
    noRetreatToken_ = true;
    doRetreat(who, sys, to);
    noRetreatToken_ = false;
    say(who, pn(who) + " retreats at once, without a command token (Feint).", sys);
    return true;
}

// Meteor: "When you would remove ground forces due to insufficient capacity: Commit those ground forces to a planet in that system
// instead; resolve an invasion on that planet using only those ground forces." true = it happened (the caller works the
// overflow out again)
bool Rules::tfMeteor(int p, int sys, int over) {
    if (!tfOn() || G.players[size_t(p)].actionCards.empty() || over <= 0) return false;
    Force& sp = G.systems[size_t(sys)].space[size_t(p)];
    if (sp.groundForces() <= 0) return false;
    std::vector<Option> planets;
    for (int16_t x : G.systems[size_t(sys)].planets)
        if (!G.planets[size_t(x)].destroyed && !isStation(G, x)) planets.push_back({x, planetName(x), ""});
    if (planets.empty()) return false;
    WinCtx w;
    w.w = Win::CapacityRemove;
    w.a = p;
    w.sys = sys;
    w.value = over;
    if (!cardHas(window(w), "tf-meteor", p)) return false;
    const int prev = curCard_;
    curCard_ = findActionCard("tf-meteor");
    const int x = planets.size() == 1 ? planets[0].id : pick(p, Tag::CardTarget, "Meteor: commit the ground forces to which planet?", planets, "", false, true);
    curCard_ = prev;
    int left = std::min(over, sp.groundForces());
    PlanetState& ps = G.planets[size_t(x)];
    for (UnitType t : {UnitType::Infantry, UnitType::Mech}) {
        const int k = std::min(left, int(sp.count(t)));
        if (k <= 0) continue;
        sp.remove(t, k, false);
        ps.units[size_t(p)].add(t, k);
        left -= k;
    }
    say(p, pn(p) + "'s ground forces without room drop onto " + planetName(x) + " (Meteor).", sys);
    for (int q = 0; q < G.numPlayers; ++q)
        if (q != p && groundForcesOn(G, q, x) > 0 && ps.units[size_t(p)].groundForces() > 0) groundCombat(p, q, x);
    if (ps.units[size_t(p)].groundForces() > 0 && neutralGroundOn(G, x) > 0) groundCombat(p, kNeutral, x);
    bool contested = neutralGroundOn(G, x) > 0;
    for (int q = 0; q < G.numPlayers; ++q)
        if (q != p && groundForcesOn(G, q, x) > 0) contested = true;
    if (ps.units[size_t(p)].groundForces() > 0 && !contested && ps.owner != p) setControl(x, p);
    return true;
}

// Twinning: "After another player resolves the component action of an action card: Immediately resolve that action card as if you
// had played it."
void Rules::tfComponentResolved(int p, int card) {
    if (!tfOn() || tfTwinning_) return;
    WinCtx w;
    w.w = Win::ComponentResolved;
    w.a = p;
    w.value = card;
    const std::vector<Played> played = window(w);
    for (const Played& x : played) {
        if (!key(x.card, "tf-twinning") || !componentCardUsable(x.player, card)) continue;
        say(x.player, pn(x.player) + " resolves " + kActionCards[card].name + " too (Twinning).");
        tfTwinning_ = true;
        const int prev = curCard_;
        curCard_ = card;
        resolveCard(x.player, card, nullptr);
        curCard_ = prev;
        tfTwinning_ = false;
    }
}

// the splice windows (tfSplice): Reverse, Engineer, Manipulate, Thieve - participants: a bit per player
int Rules::tfSpliceWindow(Win wk, int initiator, int deck, uint16_t participants) {
    if (!tfOn()) return 0;
    tfSpliceMask_ = participants;
    WinCtx w;
    w.w = wk;
    w.a = initiator;
    w.value = deck;
    const std::vector<Played> played = window(w);
    tfSpliceMask_ = 0;
    int out = 0;
    for (const Played& x : played) {
        if (key(x.card, "tf-reverse")) out |= 1;
        if (key(x.card, "tf-engineer")) out |= 2;
        if (key(x.card, "tf-manipulate")) out |= 4 | ((x.player & 15) << 8);
        if (key(x.card, "tf-thieve")) out |= 8 | ((x.player & 15) << 12);
    }
    return out;
}

// ------------------------------------------------------------------ when a card can be played
bool Rules::tfCardPlayable(int p, int card, const WinCtx& c) const {
    if (!tfOn()) return false;
    const Player& pl = G.players[size_t(p)];
    auto is = [&](const char* k) { return key(card, k); };
    switch (c.w) {
        case Win::SpliceStart:
            if (is("tf-reverse")) return true;
            if (is("tf-engineer")) return p == c.a;
            return false;
        case Win::SpliceDrawn: return is("tf-manipulate") && !((tfSpliceMask_ >> p) & 1);
        case Win::SpliceEnd: return is("tf-thieve") && !((tfSpliceMask_ >> p) & 1);
        case Win::UnitDestroyed: {
            if (p != c.a || c.sys < 0) return false;
            if (is("tf-atomize")) return isFlagship(UnitType(c.value)) && unitsOnBoard(G, p, UnitType(c.value)) == 0;
            if (!is("tf-lash")) return false;
            const int cost = unitDef(G, p, UnitType(c.value)).cost2;
            const SystemState& s = G.systems[size_t(c.sys)];
            for (int q = 0; q < G.numPlayers; ++q) {
                if (q == p) continue;
                for (int t = 0; t < kUnitTypes; ++t) {
                    if (unitDef(G, q, UnitType(t)).cost2 > cost) continue;
                    if (s.space[size_t(q)].n[t]) return true;
                    for (int16_t x : s.planets)
                        if (G.planets[size_t(x)].units[size_t(q)].n[t]) return true;
                }
            }
            return false;
        }
        case Win::WouldDestroy: return is("tf-divinity") && p == c.a;
        case Win::GenomeExhausted: return is("tf-shatter") && p != c.a;
        case Win::CannonOffenseStep: {
            if (!is("tf-trine")) return false;
            // their space cannon units 2 systems away (not already in range), and someone to shoot at
            const bool targets = p == c.a ? otherShipsIn(G, p, c.sys) : hasShips(G, c.a, c.sys);
            if (!targets) return false;
            for (int s : within2(G, c.sys))
                for (int t = 0; t < kUnitTypes; ++t) {
                    if (unitDef(G, p, UnitType(t)).cannon <= 0) continue;
                    bool here = G.systems[size_t(s)].space[size_t(p)].n[t] > 0;
                    for (int16_t x : G.systems[size_t(s)].planets) here = here || G.planets[size_t(x)].units[size_t(p)].n[t] > 0;
                    if (here && s != c.sys) return true;
                }
            return false;
        }
        case Win::BeforeCannonRoll: {
            if (!is("tf-converge") || p != c.a) return false;
            if (c.value == 0) return c.b >= 0 && c.b < G.numPlayers && G.systems[size_t(c.sys)].space[size_t(c.b)].nonFighterShips() > 0;
            return true;
        }
        case Win::RetreatAnnounced: return is("tf-feint") && p == c.a;
        case Win::CapacityRemove: return is("tf-meteor") && p == c.a;
        case Win::ComponentResolved: return is("tf-twinning") && p != c.a && c.value >= 0 && componentCardUsable(p, c.value);
        case Win::AfterSustain: {  // Spark: their unit cancelled our hit with SUSTAIN DAMAGE
            // (Dawncrusher, Exotrireme, Super-Dreadnought: "This unit cannot be destroyed by \"Spark\" action cards.")
            const bool immune = UnitType(c.value) == UnitType::Dreadnought && c.a >= 0 && c.a < G.numPlayers &&
                                (tfHasUp(G, c.a, tfu::Dawncrusher) || tfHasUp(G, c.a, tfu::Exotrireme) || tfHasUp(G, c.a, tfu::SuperDreadnought));
            return is("tf-spark") && p == c.b && c.a != p && c.a >= 0 && !immune && !immuneToDirectHit(G, c.a, UnitType(c.value));
        }
        case Win::BeforeSpaceHits: return is("tf-hardlight") && p == c.a && c.value > 0;
        case Win::GroundHits: return is("tf-hardlight") && p == c.a && c.value > 0;
        case Win::AfterLanding: return is("tf-pax") && p == c.b;
        case Win::AfterActivate:
            if (p == c.active) return is("tf-command") || is("tf-entangle") || is("tf-vault") || is("tf-cloak");
            if (is("tf-timestop")) return hasUnits(G, p, c.sys) && !pl.passed && pl.tactic > 0;
            return false;
        case Win::TurnStart: return is("tf-stasis") && p != c.a;
        case Win::StrategyStart: return is("tf-tartarus") && G.tf.tartarus < 0;
        case Win::AfterDieRolled: return (is("tf-meddle") || is("tf-meld")) && sageRoll_ && !sageRoll_->dice.empty();
        default: return false;
    }
}

bool Rules::tfComponentUsable(int p, int card) const {
    if (!tfOn()) return false;
    if (card >= 0 && card < kActionCardCount && !std::strncmp(kActionCards[card].key, "tfm-", 4)) return tfmCardUsable(p, card);  // (0.89.88)
    const Player& pl = G.players[size_t(p)];
    auto is = [&](const char* k) { return key(card, k); };
    const TfHand& h = pl.tf;
    if (is("tf-transpose")) {
        if (!h.ab.any()) return false;
        for (int q : tfNeighboursOf(p))
            if (G.players[size_t(q)].tf.ab.any()) return true;
        return false;
    }
    if (is("tf-mutate")) return h.ab.any() && !G.tf.abDeck.empty();
    if (is("tf-scarab")) return h.ab.any() || h.up.any() || h.gen.any() || (G.fixes < 46 && h.par.any());
    if (is("tf-genophage")) {
        for (int q : tfNeighboursOf(p))
            if (G.players[size_t(q)].tf.gen.any()) return true;
        return false;
    }
    if (is("tf-helix") || is("tf-evolve"))
        return !G.tf.abDeck.empty() || !G.tf.upDeck.empty() || !G.tf.genDeck.empty() || (G.fixes < 46 && !G.tf.parDeck.empty());
    if (is("tf-elevate")) return !G.tf.parDeck.empty();
    if (is("tf-irradiate")) return !G.tf.upDeck.empty();
    if (is("tf-locust")) return !tfLocustTargets(p, -1, -1).empty();
    if (is("tf-magnificence")) {
        for (size_t s = 0; s < G.systems.size(); ++s) {
            int u = -1;
            for (int q = 0; q < G.numPlayers; ++q)
                if (hasShips(G, q, int(s))) u = q;
            if (u < 0) continue;
            for (int16_t a : G.systems[s].adj)
                for (int v = 0; v < G.numPlayers; ++v)
                    if (v != u && hasShips(G, v, a) && !G.systems[size_t(a)].isHyperlane()) return true;
        }
        return false;
    }
    if (is("tf-manifest")) {
        for (size_t s = 0; s < G.systems.size(); ++s)
            if (productionCapacity(G, p, int(s)) > 0 && !blockaded(G, p, int(s))) return true;
        return false;
    }
    if (is("tf-flux")) return true;
    if (is("tf-unravel")) {
        for (const Player& q : G.players)
            if (!q.relics.empty()) return true;
        return false;
    }
    if (is("tf-rise")) return unitsAvailable(G, p, UnitType::Infantry) > 0 || unitsAvailable(G, p, UnitType::Fighter) > 0;
    if (is("tf-ignis")) {  // (0.89.1, as AsyncTI4: a non-home system with another player's units)
        if (pl.tactic <= 0) return false;
        for (size_t s = 0; s < G.systems.size(); ++s)
            if (G.systems[s].home < 0 && !G.systems[s].isHyperlane() && !G.systems[s].hasToken(p) && tfOthersIn(p, int(s))) return true;
        return false;
    }
    if (is("tf-coerce")) {
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != p && !G.players[size_t(q)].eliminated && G.players[size_t(q)].tf.ab.any()) return true;
        return false;
    }
    if (is("tf-create")) return true;
    if (is("tf-starflare")) {
        for (size_t s = 0; s < G.systems.size(); ++s)
            if (supernovaSys(G, int(s))) return true;
        return false;
    }
    if (is("tf-reflect")) return pl.tradeGoods > 0;
    return false;
}

// Locust: infantry (planet*16 + owner, 4000*16 + sys*16 + owner for one in a space area) in or next to a system with p's units -
// after a roll: in or next to lastSys, another owner than lastOwner if able
std::vector<int> Rules::tfLocustTargets(int p, int lastSys, int lastOwner) const {
    std::vector<int> zone;
    if (lastSys < 0) {
        for (size_t s = 0; s < G.systems.size(); ++s) {
            if (!hasUnits(G, p, int(s))) continue;
            if (std::find(zone.begin(), zone.end(), int(s)) == zone.end()) zone.push_back(int(s));
            for (int16_t a : G.systems[s].adj)
                if (std::find(zone.begin(), zone.end(), int(a)) == zone.end()) zone.push_back(a);
        }
    } else {
        zone.push_back(lastSys);
        for (int16_t a : G.systems[size_t(lastSys)].adj) zone.push_back(a);
    }
    std::vector<int> all, other;
    for (int s : zone) {
        for (int q = 0; q < G.numPlayers; ++q) {
            if (G.systems[size_t(s)].space[size_t(q)].count(UnitType::Infantry)) {
                const int id = (4000 + s) * 16 + q;
                all.push_back(id);
                if (q != lastOwner) other.push_back(id);
            }
            for (int16_t x : G.systems[size_t(s)].planets)
                if (G.planets[size_t(x)].units[size_t(q)].count(UnitType::Infantry)) {
                    all.push_back(x * 16 + q);
                    if (q != lastOwner) other.push_back(x * 16 + q);
                }
        }
    }
    return lastSys >= 0 && !other.empty() ? other : all;
}

// ------------------------------------------------------------------ what they do
bool Rules::tfResolve(int p, int card, const WinCtx* c) {
    if (!tfCard(card)) return false;
    if (!std::strncmp(kActionCards[card].key, "tfm-", 4)) return tfmResolve(p, card);  // (0.89.88) Dematerialize, Materialize
    Player& pl = G.players[size_t(p)];
    auto is = [&](const char* k) { return key(card, k); };
    const std::string name = kActionCards[card].name;
    const int sys = c ? c->sys : -1;

    // ---- handled where the window was opened (the caller reads the played cards)
    if (is("tf-reverse") || is("tf-engineer") || is("tf-manipulate") || is("tf-thieve") || is("tf-divinity") || is("tf-shatter") ||
        is("tf-converge") || is("tf-feint") || is("tf-meteor") || is("tf-twinning") || is("tf-hardlight") || is("tf-pax"))
        return true;

    // ---- timing cards resolved here
    if (is("tf-lash") && c) {
        const int cost = unitDef(G, p, UnitType(c->value)).cost2;
        const SystemState& s = G.systems[size_t(c->sys)];
        std::vector<Option> opts;
        for (int q = 0; q < G.numPlayers; ++q) {
            if (q == p) continue;
            for (int t = 0; t < kUnitTypes; ++t) {
                if (unitDef(G, q, UnitType(t)).cost2 > cost) continue;
                if (s.space[size_t(q)].n[t])
                    opts.push_back({q * 1000000 + t, pn(q) + "'s " + unitTypeName(UnitType(t)) + " in space", ""});
                for (int16_t x : s.planets)
                    if (G.planets[size_t(x)].units[size_t(q)].n[t])
                        opts.push_back({q * 1000000 + (x + 1) * 16 + t, pn(q) + "'s " + unitTypeName(UnitType(t)) + " on " + planetName(x), ""});
            }
        }
        if (opts.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Lash: destroy which unit?", opts, "A unit in that system that costs as much or less.");
        const int q = id / 1000000, rest = id % 1000000, pl2 = rest / 16 - 1, t = rest % 16;
        destroyUnits(q, UnitType(t), 1, c->sys, pl2, p, "Lash");
        return true;
    }
    if (is("tf-atomize") && c) {
        const UnitType ft = UnitType(c->value);
        pl.purgedUnits[int(ft)] = uint8_t(pl.purgedUnits[int(ft)] + 1);
        say(p, pn(p) + " purges their flagship; every other unit in " + sysName(c->sys) + " is destroyed (Atomize).", c->sys);
        SystemState& s = G.systems[size_t(c->sys)];
        for (int q = 0; q < kSides; ++q) {
            for (int t = 0; t < kUnitTypes; ++t)
                if (s.space[size_t(q)].n[t]) destroyUnits(q, UnitType(t), s.space[size_t(q)].n[t], c->sys, -1, p, "Atomize");
            for (int16_t x : s.planets)
                for (int t = 0; t < kUnitTypes; ++t)
                    if (G.planets[size_t(x)].units[size_t(q)].n[t])
                        destroyUnits(q, UnitType(t), G.planets[size_t(x)].units[size_t(q)].n[t], c->sys, x, p, "Atomize");
        }
        checkEliminations();
        return true;
    }
    if (is("tf-trine")) {
        tfTrine_ = uint8_t(tfTrine_ | (1u << p));
        say(p, pn(p) + "'s space cannon up to 2 systems away can fire at the ships in " + sysName(sys) + " (Trine).", sys);
        return true;
    }
    if (is("tf-spark") && c) {
        destroyUnits(c->a, UnitType(c->value), 1, sys, c->space ? -1 : c->planet, p, "Spark");
        return true;
    }
    if (is("tf-command")) {
        G.fx.flankSpeed = true;
        G.fx.tfAsteroid = true;
        say(p, pn(p) + "'s ships move 1 further and may move through and into asteroid fields this tactical action (Command).", sys);
        return true;
    }
    if (is("tf-entangle")) {
        G.fx.tfEntangle = true;
        computeAdjacency(G);
        say(p, "Systems with alpha, beta or gamma wormholes and gravity rifts are adjacent during this movement (Entangle).", sys);
        return true;
    }
    if (is("tf-vault")) {
        G.fx.navSuite = true;
        say(p, pn(p) + " ignores the effects of anomalies during this movement (Vault).", sys);
        return true;
    }
    if (is("tf-cloak")) {
        G.fx.tfCloak = true;
        G.fx.solarFlare = true;
        say(p, pn(p) + "'s ships may move through other players' ships and can't be hit by space cannon this action (Cloak).", sys);
        return true;
    }
    if (is("tf-timestop") && c) {
        // an action of their own in the middle of the active player's tactical action; afterwards it goes on as it was
        const TacticalEffects fx = G.fx;
        const int8_t act = G.activePlayer;
        const int16_t asys = G.activeSystem;
        const int last = lastActiveSystem_;
        const std::vector<int16_t> pds = activationPDS_;
        const bool ended = turnEnded_;
        say(p, pn(p) + " stops time and performs an action (Timestop).", sys);
        G.activePlayer = int8_t(p);
        G.activeSystem = -1;
        takeTurn(p, true);
        G.fx = fx;
        G.activePlayer = act;
        G.activeSystem = asys;
        lastActiveSystem_ = last;
        activationPDS_ = pds;
        turnEnded_ = ended;
        computeAdjacency(G);
        return true;
    }
    if (is("tf-stasis") && c) {
        tfStasis_ = true;
        say(p, pn(c->a) + "'s turn ends at once (Stasis).");
        return true;
    }
    if (is("tf-tartarus")) {
        std::vector<Option> opts;
        for (int k = 0; k < kStrategyCards; ++k) opts.push_back({k, std::to_string(k + 1) + " " + strategyName(k), strategyPrimary(k)});
        const int k = pick(p, Tag::CardTarget, "Tartarus: which strategy card can't be chosen (unless nothing else is left)?", opts);
        G.tf.tartarus = int8_t(k);
        say(p, std::string(strategyName(k)) + " can't be chosen this strategy phase unless there is no other option (Tartarus).");
        return true;
    }
    if ((is("tf-meddle") || is("tf-meld")) && sageRoll_) {
        RollResult& r = *sageRoll_;
        std::vector<Option> opts;
        for (size_t i = 0; i < r.dice.size(); ++i)
            opts.push_back({int(i), "Die " + std::to_string(i + 1) + ": " + std::to_string(r.dice[i]),
                            r.dice[i] >= r.need[i] ? "a hit" : "a miss (needs " + std::to_string(r.need[i]) + ")"});
        const int i = pick(p, Tag::CardTarget, name + ": which die?", opts, actionCardText(card));
        const bool was = r.dice[size_t(i)] >= r.need[size_t(i)];
        if (is("tf-meddle")) {
            const int ch = pick(p, Tag::CardTarget, "Meddle: add 1 or subtract 1?", {{1, "+1", ""}, {0, "-1", ""}});
            r.dice[size_t(i)] = int8_t(std::max(1, std::min(13, r.dice[size_t(i)] + (ch ? 1 : -1))));
        } else {
            const int a = E.rng().d10(), b = E.rng().d10();
            r.dice[size_t(i)] = int8_t(std::min(10, a + b));
            say(p, "Meld: " + std::to_string(a) + " + " + std::to_string(b) + ".", sys);
        }
        const bool now = r.dice[size_t(i)] >= r.need[size_t(i)];
        if (was != now) r.hits = std::max(0, r.hits + (now ? 1 : -1));
        say(p, pn(p) + " makes a die " + std::to_string(r.dice[size_t(i)]) + " (" + name + ").", sys);
        return true;
    }

    // ---- component actions
    if (is("tf-transpose")) {
        std::vector<Option> who;
        for (int q : tfNeighboursOf(p))
            if (G.players[size_t(q)].tf.ab.any()) who.push_back({q, pn(q), std::to_string(G.players[size_t(q)].tf.ab.count()) + " abilities"});
        if (who.empty() || !pl.tf.ab.any()) return true;
        const int q = who.size() == 1 ? who[0].id : pick(p, Tag::CardTarget, "Transpose: with which neighbor?", who);
        std::vector<Option> mine, theirs;
        for (int a : tfCardsOf(G, p, TfDeck::Ability)) mine.push_back({a, tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
        for (int a : tfCardsOf(G, q, TfDeck::Ability))  // (Bio-Synthetic Synergy: their other abilities can't be taken)
            if (!tfAbility(G, q, tfa::BioSynthetic) || a == tfa::BioSynthetic)
                theirs.push_back(tfHiddenFrom(G, p, TfDeck::Ability, a)  // (Veiled Heart: a face-down card is taken unseen)
                                     ? Option{1000 + a, "A face-down ability card", "Secret: you see it once it is yours."}
                                     : Option{1000 + a, tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
        if (theirs.empty()) return true;
        const int give = pick(p, Tag::CardTarget, "Transpose: give " + pn(q) + " which of your abilities?", mine);
        const int take = pick(p, Tag::CardTarget, "Transpose: take which of " + pn(q) + "'s abilities?", theirs) - 1000;
        tfLose(p, TfDeck::Ability, give, false, "Transpose", true);
        tfLose(q, TfDeck::Ability, take, false, "Transpose", true);
        tfGain(q, TfDeck::Ability, give, "Transpose");
        tfGain(p, TfDeck::Ability, take, "Transpose");
        return true;
    }
    if (is("tf-mutate")) {
        std::vector<Option> mine;
        for (int a : tfCardsOf(G, p, TfDeck::Ability)) mine.push_back({a, tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
        if (mine.empty()) return true;
        const int a = pick(p, Tag::CardTarget, "Mutate: discard which of your abilities?", mine);
        tfLose(p, TfDeck::Ability, a, true, "Mutate");
        const int n = tfDraw(TfDeck::Ability);
        if (n >= 0) tfGain(p, TfDeck::Ability, n, "Mutate");
        return true;
    }
    if (is("tf-scarab")) {
        std::vector<Option> opts;
        int best = 0;
        for (int d = 0; d < (G.fixes >= 46 ? 3 : 4); ++d)  // ("Choose a spliced card you own" - paradigms are not; 0.89.88, fixes 46)
            for (int x : tfCardsOf(G, p, TfDeck(d))) {
                const int o = tfCardOrigin(TfDeck(d), x);
                int n = 0;
                for (int d2 = 0; d2 < 4; ++d2)
                    for (int y : tfCardsOf(G, p, TfDeck(d2)))
                        if (o >= 0 && tfCardOrigin(TfDeck(d2), y) == o) ++n;
                best = std::max(best, n);
                opts.push_back({d * 1000 + x, tfCardLine(TfDeck(d), x),
                                std::to_string(n) + " of your cards come from " + (o >= 0 ? kFactions[o].name : "no faction") + ": " +
                                    std::to_string(2 * n) + " trade goods"});
            }
        if (opts.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Scarab: choose a spliced card you own", opts);
        const int o = tfCardOrigin(TfDeck(id / 1000), id % 1000);
        int n = 0;
        for (int d2 = 0; d2 < 4; ++d2)
            for (int y : tfCardsOf(G, p, TfDeck(d2)))
                if (o >= 0 && tfCardOrigin(TfDeck(d2), y) == o) ++n;
        if (n > 0) gainTG(p, 2 * n);
        say(p, pn(p) + " gains " + std::to_string(2 * n) + " trade goods (Scarab).");
        return true;
    }
    if (is("tf-genophage")) {
        std::vector<Option> opts;
        for (int q : tfNeighboursOf(p))
            for (int x : tfCardsOf(G, q, TfDeck::Genome))
                opts.push_back(tfHiddenFrom(G, p, TfDeck::Genome, x)  // (Veiled Heart)
                                   ? Option{q * 1000 + x, pn(q) + ": a face-down genome card", "Secret."}
                                   : Option{q * 1000 + x, pn(q) + ": " + tfCardLine(TfDeck::Genome, x), kTfGenomes[x].text});
        if (opts.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Genophage: discard which of your neighbors' genomes?", opts);
        tfLose(id / 1000, TfDeck::Genome, id % 1000, true, "Genophage");
        return true;
    }
    if (is("tf-helix") || is("tf-evolve")) {
        std::vector<Option> decks;
        // (0.89.88, fixes 46) "a splice of any type" / "any splice deck": abilities, unit upgrades, genomes - paradigms "are not splice
        // cards and cannot be spliced" (the rules)
        for (int d = 0; d < (G.fixes >= 46 ? 3 : 4); ++d)
            if (!tfDeckOf(G, TfDeck(d)).empty())
                decks.push_back({d, std::string(tfDeckName(TfDeck(d))) + " deck", std::to_string(tfDeckOf(G, TfDeck(d)).size()) + " cards"});
        if (decks.empty()) return true;
        const int d = pick(p, Tag::CardTarget, name + ": which deck?", decks);
        if (is("tf-evolve")) {
            const int x = tfDraw(TfDeck(d));
            if (x >= 0) tfGain(p, TfDeck(d), x, "Evolve");
            return true;
        }
        std::vector<int> all;
        for (int q = 0; q < G.numPlayers; ++q)
            if (!G.players[size_t(q)].eliminated) all.push_back(q);
        tfSplice(TfDeck(d), p, tfSpliceOrder(p, all), 0, "Helix");
        return true;
    }
    if (is("tf-elevate")) {
        const int x = tfDraw(TfDeck::Paradigm);
        if (x >= 0) tfGain(p, TfDeck::Paradigm, x, "Elevate");
        return true;
    }
    if (is("tf-irradiate")) {
        std::vector<Option> types;
        for (int t = 0; t < kUnitTypes; ++t) {
            if (isFlagship(UnitType(t)) || UnitType(t) == UnitType::Flagship2) continue;
            bool any = false;
            for (int16_t x : G.tf.upDeck)
                if (kTfUpgrades[x].type == UnitType(t)) any = true;
            if (any) types.push_back({t, unitTypeName(UnitType(t)), ""});
        }
        if (types.empty()) return true;
        const int t = pick(p, Tag::CardTarget, "Irradiate: which unit type?", types);
        std::vector<int> shown;
        int got = -1;
        for (;;) {
            const int x = tfDraw(TfDeck::Upgrade);
            if (x < 0) break;
            if (kTfUpgrades[x].type == UnitType(t)) {
                got = x;
                break;
            }
            shown.push_back(x);
        }
        for (int x : shown) tfShuffleBack(TfDeck::Upgrade, x);
        if (got >= 0) tfGain(p, TfDeck::Upgrade, got, "Irradiate");
        return true;
    }
    if (is("tf-locust")) {
        int lastSys = -1, lastOwner = -1;
        for (int k = 0; k < 40; ++k) {
            const std::vector<int> ids = tfLocustTargets(p, lastSys, lastOwner);
            if (ids.empty()) break;
            std::vector<Option> opts;
            for (int id : ids) {
                const int loc = id / 16, q = id % 16;
                opts.push_back({id, pn(q) + "'s infantry " + (loc >= 4000 ? "in space in " + sysName(loc - 4000) : "on " + planetName(loc)), ""});
            }
            const int id = pick(p, Tag::CardTarget, k == 0 ? "Locust: choose an infantry" : "Locust: choose the next infantry", opts,
                                "On a 3 or more it is destroyed and the swarm moves on.");
            const int loc = id / 16, q = id % 16;
            const int s = loc >= 4000 ? loc - 4000 : G.planets[size_t(loc)].system;
            const int roll = E.rng().d10();
            say(p, "Locust rolls " + std::to_string(roll) + " against " + pn(q) + "'s infantry.", s);
            if (roll < 3) break;
            destroyUnits(q, UnitType::Infantry, 1, s, loc >= 4000 ? -1 : loc, p, "Locust");
            lastSys = s;
            lastOwner = q;
        }
        return true;
    }
    if (is("tf-magnificence")) {
        std::vector<Option> opts;
        for (size_t s = 0; s < G.systems.size(); ++s) {
            for (int u = 0; u < G.numPlayers; ++u) {
                if (!hasShips(G, u, int(s))) continue;
                for (int16_t a : G.systems[s].adj) {
                    if (G.systems[size_t(a)].isHyperlane()) continue;
                    for (int v = 0; v < G.numPlayers; ++v)
                        if (v != u && hasShips(G, v, a)) {
                            opts.push_back({(int(s) * 1000 + a) * 8 + u, pn(u) + "'s units in " + sysName(int(s)) + " -> " + sysName(a),
                                            pn(v) + " has " + std::to_string(G.systems[size_t(a)].space[size_t(v)].ships()) + " ships there"});
                            break;
                        }
                }
            }
        }
        if (opts.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Magnificence: move which units into which system?", opts);
        const int u = id % 8, s = id / 8 / 1000, to = id / 8 % 1000;
        int v = -1, most = 0;
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != u && G.systems[size_t(to)].space[size_t(q)].ships() > most) most = G.systems[size_t(to)].space[size_t(q)].ships(), v = q;
        if (v < 0) return true;
        Force& src = G.systems[size_t(s)].space[size_t(u)];
        Force& dst = G.systems[size_t(to)].space[size_t(u)];
        for (int t = 0; t < kUnitTypes; ++t) {
            if (isStructure(UnitType(t))) continue;
            dst.n[t] = uint8_t(dst.n[t] + src.n[t]);
            dst.dmg[t] = uint8_t(dst.dmg[t] + src.dmg[t]);
            src.n[t] = src.dmg[t] = 0;
        }
        say(p, pn(u) + "'s units are moved into " + sysName(to) + " (Magnificence).", to);
        checkNexus(to);
        noRetreat_ = true;
        spaceCombat(u, v, to);
        noRetreat_ = false;
        checkFloatingFactories(to);
        for (int q = 0; q < G.numPlayers; ++q) removeExcessCapacity(q, to);
        checkEliminations();
        return true;
    }
    if (is("tf-manifest")) {
        std::vector<Option> opts;
        for (size_t s = 0; s < G.systems.size(); ++s)
            if (productionCapacity(G, p, int(s)) > 0 && !blockaded(G, p, int(s)))
                opts.push_back({int(s), sysName(int(s)), "PRODUCTION " + std::to_string(productionCapacity(G, p, int(s)))});
        if (opts.empty()) return true;
        const int s = pick(p, Tag::CardTarget, "Manifest: produce in which system?", opts, "The units cost 3 less in all.", true);
        tfManifest_ = 3;
        production(p, s, productionCapacity(G, p, s), false);
        tfManifest_ = 0;
        return true;
    }
    if (is("tf-flux")) {
        std::vector<Option> opts;
        for (size_t s = 0; s < G.systems.size(); ++s)
            for (int q = 0; q < G.numPlayers; ++q)
                if (G.systems[s].hasToken(q)) opts.push_back({100000 + q * 1000 + int(s), "Remove " + pn(q) + "'s token from " + sysName(int(s)), ""});
        for (size_t s = 0; s < G.systems.size(); ++s) {
            bool near = hasShips(G, p, int(s));
            for (int16_t a : G.systems[s].adj) near = near || hasShips(G, p, a);
            if (!near || G.systems[s].isHyperlane()) continue;
            for (int q = 0; q < G.numPlayers; ++q)
                if (!G.systems[s].hasToken(q) && !G.players[size_t(q)].eliminated && reinforcementTokens(q) > 0)
                    opts.push_back({200000 + q * 1000 + int(s), "Place " + pn(q) + "'s token in " + sysName(int(s)), ""});
        }
        if (opts.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Flux: remove or place which command token?", opts);
        const int q = id % 100000 / 1000, s = id % 1000;
        if (id >= 200000) {
            placeTokenFromReinforcements(q, s, "Flux");
            say(p, pn(p) + " places " + pn(q) + "'s command token in " + sysName(s) + " (Flux).", s);
        } else {
            G.systems[size_t(s)].tokens = uint16_t(G.systems[size_t(s)].tokens & ~(1u << q));
            say(p, pn(p) + " removes " + pn(q) + "'s command token from " + sysName(s) + " (Flux).", s);
        }
        return true;
    }
    if (is("tf-unravel")) {
        std::vector<Option> opts;
        for (int q = 0; q < G.numPlayers; ++q)
            for (int16_t r : G.players[size_t(q)].relics) opts.push_back({q * 1000 + r, std::string(kRelics[r].name) + " (" + pn(q) + ")", ""});
        if (opts.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Unravel: purge which relic?", opts);
        const int q = id / 1000, r = id % 1000;
        loseRelic(q, r, true);
        say(p, std::string(kRelics[r].name) + " is purged (Unravel).");
        purged(q);
        if (q != p) {
            gainVP(q, 1, "Unravel");
        } else if (fractureOn(G)) {  // (0.91.6, fixes 56, owner: "no fracture appeared" - Twilight's Fall without Thunder's Edge)
            if (!G.fractureIn) fractureEnter(p, false);
            std::vector<Option> spots;
            for (size_t s = 0; s < G.systems.size(); ++s)
                if (hasUnits(G, p, int(s)) && !G.systems[s].fracture && !G.systems[s].ingress) spots.push_back({int(s), sysName(int(s)), ""});
            if (!spots.empty()) {
                const int s = pick(p, Tag::CardTarget, "Unravel: place an ingress token in which system?", spots, "", true);
                G.systems[size_t(s)].ingress = true;
                computeAdjacency(G);
                say(p, pn(p) + " places an ingress token in " + sysName(s) + " (Unravel).", s);
            }
        }
        return true;
    }
    if (is("tf-rise")) {
        std::vector<Option> opts{{0, "1 infantry on each planet you control", ""},
                                 {1, "1 fighter in each system with your ships or space docks and no other players' ships", ""}};
        const int ch = pick(p, Tag::CardTarget, "Rise: place which units?", opts);
        int n = 0;
        if (ch == 0) {
            for (int x : controlledPlanets(G, p)) {
                if (unitsAvailable(G, p, UnitType::Infantry) <= 0) break;
                if (G.fixes >= 46 && isDMZ(G, x)) continue;  // (0.89.88: no units on the Demilitarized Zone)
                addUnits(p, UnitType::Infantry, 1, G.planets[size_t(x)].system, x);
                ++n;
            }
        } else {
            for (size_t s = 0; s < G.systems.size(); ++s) {
                if (unitsAvailable(G, p, UnitType::Fighter) <= 0) break;
                bool dock = G.systems[s].space[size_t(p)].count(UnitType::SpaceDock) > 0;
                for (int16_t x : G.systems[s].planets) dock = dock || G.planets[size_t(x)].units[size_t(p)].count(UnitType::SpaceDock) > 0;
                if ((!hasShips(G, p, int(s)) && !dock) || otherShipsIn(G, p, int(s))) continue;
                addUnits(p, UnitType::Fighter, 1, int(s), -1);
                ++n;
                removeExcessCapacity(p, int(s));
            }
        }
        say(p, pn(p) + " places " + std::to_string(n) + (ch == 0 ? " infantry" : " fighters") + " (Rise).");
        return true;
    }
    if (is("tf-ignis")) {
        std::vector<Option> opts;
        for (size_t s = 0; s < G.systems.size(); ++s) {
            const SystemState& sy = G.systems[s];
            if (sy.home >= 0 || sy.isHyperlane() || sy.offBoard || sy.hasToken(p) || !tfOthersIn(p, int(s))) continue;
            opts.push_back({int(s), sysName(int(s)), ""});
        }
        if (opts.empty() || pl.tactic <= 0) return true;
        const int s = pick(p, Tag::CardTarget, "Ignis: place a token from your tactic pool in which system?", opts, "", true);
        pl.tactic = int8_t(pl.tactic - 1);
        G.systems[size_t(s)].tokens = uint16_t(G.systems[size_t(s)].tokens | (1u << p));
        say(p, pn(p) + " places a command token from their tactic pool in " + sysName(s) + " (Ignis).", s);
        std::vector<Option> units;
        for (int q = 0; q < kSides; ++q) {
            if (q == p) continue;  // (an enemy unit)
            for (int t = 0; t < kUnitTypes; ++t)
                if (G.systems[size_t(s)].space[size_t(q)].n[t])
                    units.push_back({q * 1000000 + t, (q == kNeutral ? std::string("Neutral") : pn(q)) + " " + unitTypeName(UnitType(t)) + " in space", ""});
            for (int16_t x : G.systems[size_t(s)].planets)
                for (int t = 0; t < kUnitTypes; ++t)
                    if (G.planets[size_t(x)].units[size_t(q)].n[t])
                        units.push_back({q * 1000000 + (x + 1) * 16 + t,
                                         (q == kNeutral ? std::string("Neutral") : pn(q)) + " " + unitTypeName(UnitType(t)) + " on " + planetName(x), ""});
        }
        if (units.empty()) return true;
        const int id = pick(p, Tag::CardTarget, "Ignis: destroy which unit?", units);
        const int q = id / 1000000, rest = id % 1000000;
        destroyUnits(q, UnitType(rest % 16), 1, s, rest / 16 - 1, p, "Ignis");
        checkEliminations();
        return true;
    }
    if (is("tf-coerce")) {
        std::vector<Option> who;
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != p && !G.players[size_t(q)].eliminated && G.players[size_t(q)].tf.ab.any())
                who.push_back({q, pn(q), std::to_string(G.players[size_t(q)].tf.ab.count()) + " abilities"});
        if (who.empty()) return true;
        const int q = who.size() == 1 ? who[0].id : pick(p, Tag::CardTarget, "Coerce: which player?", who);
        std::vector<Option> theirs;
        for (int a : tfCardsOf(G, q, TfDeck::Ability))  // (Bio-Synthetic Synergy: their other abilities can't be taken)
            if (!tfAbility(G, q, tfa::BioSynthetic) || a == tfa::BioSynthetic) theirs.push_back({a, tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
        if (theirs.empty()) return true;
        const int prevFor = curFor_;
        curFor_ = p;
        const int a = pick(q, Tag::CardTarget, "Coerce: give " + pn(p) + " which of your abilities?", theirs);
        curFor_ = prevFor;
        tfLose(q, TfDeck::Ability, a, false, "Coerce", true);
        tfGain(p, TfDeck::Ability, a, "Coerce");
        return true;
    }
    if (is("tf-create")) {
        gainRelic(p, "Create");
        return true;
    }
    if (is("tf-starflare")) {
        std::vector<Option> opts;
        for (size_t s = 0; s < G.systems.size(); ++s)
            if (supernovaSys(G, int(s))) opts.push_back({int(s), sysName(int(s)), ""});
        if (opts.empty()) return true;
        const int s = opts.size() == 1 ? opts[0].id : pick(p, Tag::CardTarget, "Starflare: which supernova?", opts, "", true);
        std::vector<int> zone{s};
        for (int16_t a : G.systems[size_t(s)].adj) zone.push_back(a);
        say(p, "A star flares in " + sysName(s) + ": each player destroys 3 of their units there and in each adjacent system (Starflare).", s);
        for (int z : zone)
            for (int q = 0; q < G.numPlayers; ++q)
                if (hasUnits(G, q, z)) tfDestroyPick(q, z, 3, p, "Starflare");
        checkEliminations();
        return true;
    }
    if (is("tf-reflect")) {
        const int n = pl.tradeGoods;
        const int room = std::max(0, commodityCap(G, pl) - pl.commodities);
        std::vector<Option> opts;
        for (int k = 0; k <= std::min(n, room); ++k) {
            const int conv = std::min(n - k, pl.commodities + k);
            opts.push_back({k, "Gain " + std::to_string(k) + " commodities, convert " + std::to_string(conv), ""});
        }
        const int k = pick(p, Tag::CardTarget, "Reflect: for each of your " + std::to_string(n) + " trade goods, gain a commodity or convert one?", opts);
        const int conv = std::min(n - k, pl.commodities + k);
        pl.commodities = int8_t(pl.commodities + k);
        if (k > 0) commodityGained(p, pl.commodities - k);
        pl.commodities = int8_t(pl.commodities - conv);
        if (conv > 0) gainTGNotSupply(p, conv);
        say(p, pn(p) + " gains " + std::to_string(k) + " commodities and converts " + std::to_string(conv) + " to trade goods (Reflect).");
        return true;
    }
    return true;
}

// ------------------------------------------------------------------ unit upgrades and the kings' units with a moment of their own
// Production Biomes: "When this unit uses PRODUCTION, you may spend 1 token from your strategy pool to gain 4 trade goods and choose
// another player to gain 2 trade goods." Lakoe's Roots (Il Sai Lakoe's mech): "When this unit is produced, place it on any planet
// you control."
void Rules::tfProduced(int p, int sys, const int* counts, const std::vector<GfDrop>& drops) {
    Player& pl = G.players[size_t(p)];
    bool dock = G.systems[size_t(sys)].space[size_t(p)].count(UnitType::SpaceDock) > 0;
    for (int16_t x : G.systems[size_t(sys)].planets) dock = dock || G.planets[size_t(x)].units[size_t(p)].count(UnitType::SpaceDock) > 0;
    if (dock && !notProductionAbility_ && tfHasUp(G, p, tfu::ProductionBiomes) && pl.strategy > 0 &&
        tfYes(p, Ab::TfAbility, -1, "Production Biomes: spend 1 strategy token to gain 4 trade goods (another player gains 2)?",
              kTfUpgrades[tfu::ProductionBiomes].text)) {
        if (G.fixes >= 46) spendStrategy(p, 1);  // (0.89.88: a token spent - Stellar Genesis, Peace Accords)
        else pl.strategy = int8_t(pl.strategy - 1);
        gainTG(p, 4);
        std::vector<Option> who;
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != p && !G.players[size_t(q)].eliminated) who.push_back({q, pn(q), std::to_string(G.players[size_t(q)].vp) + " VP"});
        if (!who.empty()) {
            const int prev = curValue_;
            curValue_ = kTfAskGiveTg;
            const int q = who.size() == 1 ? who[0].id : fpick(p, Ab::TfChoice, "Production Biomes: which player gains 2 trade goods?", who);
            curValue_ = prev;
            gainTG(q, 2);
            say(p, pn(p) + " gains 4 trade goods and " + pn(q) + " gains 2 (Production Biomes).", sys);
        }
    }
    // The Sharpened Edge (the red king's mech): "DEPLOY: When your flagship is placed, you may place 1 mech into your flagship's space
    // area." - from fixes 47 also when the flagship is produced (producing places it; before: only The Scarlet Knife's DEPLOY); a
    // mech from the reinforcements only (LRR 30.2)
    if (G.fixes >= 47 && counts[int(UnitType::Flagship)] > 0 && tfKingIs(G, p, "redtf") && unitsAvailable(G, p, UnitType::Mech) > 0 &&
        tfYes(p, Ab::TfAbility, -1, "The Sharpened Edge: place 1 mech into your flagship's space area?", "Your flagship was just produced.")) {
        addUnits(p, UnitType::Mech, 1, sys, -1);
        say(p, pn(p) + " places 1 mech beside the flagship (The Sharpened Edge).", sys);
        removeExcessCapacity(p, sys);
    }
    const int mechs = counts[int(UnitType::Mech)];
    if (mechs > 0 && tfKingIs(G, p, "greentf") && mechAbilities(G)) {
        std::vector<GfDrop> left = drops;  // (0.91.17, pull request #17: the new mechs may stand on more than one planet)
        for (int k = 0; k < mechs; ++k) {
            GfDrop* at = nullptr;
            for (GfDrop& d : left)
                if (d.mech > 0) {
                    at = &d;
                    break;
                }
            int from = -1;  // where the produced mech stands now
            if (at && at->planet >= 0 && G.planets[size_t(at->planet)].units[size_t(p)].count(UnitType::Mech)) from = at->planet;
            std::vector<Option> opts;
            for (int x : controlledPlanets(G, p))
                if (x != from && !G.planets[size_t(x)].destroyed) opts.push_back({x, planetName(x), sysName(G.planets[size_t(x)].system)});
            if (opts.empty()) break;
            opts.push_back({-1, "Leave it where it is", ""});
            const int prev = curValue_;
            curValue_ = kTfAskPlanet;
            const int x = fpick(p, Ab::TfChoice, "Lakoe's Roots: place the new mech on any planet you control?", opts, "", true);
            curValue_ = prev;
            if (x < 0) break;
            Force& src = from >= 0 ? G.planets[size_t(from)].units[size_t(p)] : G.systems[size_t(sys)].space[size_t(p)];
            if (!src.count(UnitType::Mech)) break;
            src.remove(UnitType::Mech, 1, false);
            if (at) --at->mech;
            G.planets[size_t(x)].units[size_t(p)].add(UnitType::Mech, 1);
            say(p, pn(p) + "'s new mech takes root on " + planetName(x) + " (Lakoe's Roots).", G.planets[size_t(x)].system);
        }
    }
}

// Linkship: "When this unit retreats, you may destroy 1 ship in the active system that is damaged or does not have SUSTAIN DAMAGE."
void Rules::tfRetreated(int p, int from, int to) {
    if (!tfHasUp(G, p, tfu::Linkship) || !G.systems[size_t(to)].space[size_t(p)].count(UnitType::Destroyer)) return;
    std::vector<Option> opts;
    for (int q = 0; q < G.numPlayers; ++q) {
        if (q == p) continue;
        const Force& f = G.systems[size_t(from)].space[size_t(q)];
        for (int t : kShipIdx)
            if (f.n[t] && (f.dmg[t] > 0 || !unitSustains(G, q, UnitType(t))))
                opts.push_back({q * 1000 + t, pn(q) + "'s " + unitTypeName(UnitType(t)), f.dmg[t] ? "damaged" : "no SUSTAIN DAMAGE"});
    }
    if (opts.empty()) return;
    opts.push_back({-1, "Don't destroy a ship", ""});
    const int prev = curValue_;
    curValue_ = kTfAskKill;
    const int id = fpick(p, Ab::TfChoice, "Linkship: destroy 1 ship in " + sysName(from) + "?", opts, kTfUpgrades[tfu::Linkship].text);
    curValue_ = prev;
    if (id < 0) return;
    destroyUnits(id / 1000, UnitType(id % 1000), 1, from, -1, p, "Linkship");
}

// Analyzer (El Nen Janovet's mech): "After you win a ground combat in which this unit participated, you may return this unit to your
// reinforcements to draw 1 unit upgrade."
void Rules::tfWonGround(int winner, int sys) {
    const int x = G.groundCombatPlanet;
    if (x < 0 || winner < 0 || winner >= G.numPlayers || !tfKingIs(G, winner, "pinktf") || !mechAbilities(G)) return;
    if (!G.planets[size_t(x)].units[size_t(winner)].count(UnitType::Mech) || G.tf.upDeck.empty()) return;
    if (!tfYes(winner, Ab::TfAbility, -1, "Analyzer: return a mech from " + planetName(x) + " to draw 1 unit upgrade?")) return;
    G.planets[size_t(x)].units[size_t(winner)].remove(UnitType::Mech, 1, false);
    say(winner, pn(winner) + " returns a mech to draw a unit upgrade (Analyzer).", sys);
    const int c = tfDraw(TfDeck::Upgrade);
    if (c >= 0) tfGain(winner, TfDeck::Upgrade, c, "Analyzer");
}

// Guild Agents: "Once per action, after you move an infantry into a system that contains another player's units, you may look at that
// player's action cards and take 1 of them."
void Rules::tfGuildAgents(int p, int sys) {
    if (!tfHasUp(G, p, tfu::GuildAgents) || tfGuildSeq_[p] == G.actionSeq) return;
    if (p != G.activePlayer || !G.systems[size_t(sys)].space[size_t(p)].count(UnitType::Infantry)) return;
    std::vector<Option> who;
    for (int q = 0; q < G.numPlayers; ++q)
        if (q != p && hasUnits(G, q, sys) && !G.players[size_t(q)].actionCards.empty())
            who.push_back({q, pn(q), std::to_string(G.players[size_t(q)].actionCards.size()) + " action cards"});
    if (who.empty()) return;
    who.push_back({-1, "Don't use it", ""});
    const int q = tfAsk(p, Ab::TfAbility, -1, "Guild Agents: look at whose action cards and take 1?", who, kTfUpgrades[tfu::GuildAgents].text);
    if (q < 0) return;
    tfGuildSeq_[p] = G.actionSeq;
    std::vector<Option> cards;
    for (int16_t c : G.players[size_t(q)].actionCards) {
        bool dup = false;
        for (const Option& o : cards) dup = dup || o.id == c;
        if (!dup) cards.push_back({c, kActionCards[c].name, actionCardText(c)});
    }
    const int prev = curValue_;
    curValue_ = kTfAskTakeCard;
    const int c = fpick(p, Ab::TfChoice, "Guild Agents: take which of " + pn(q) + "'s action cards?", cards);
    curValue_ = prev;
    auto& h = G.players[size_t(q)].actionCards;
    auto it = std::find(h.begin(), h.end(), int16_t(c));
    if (it == h.end()) return;
    h.erase(it);
    G.players[size_t(p)].actionCards.push_back(int16_t(c));
    say(p, pn(p) + " looks at " + pn(q) + "'s action cards and takes one (Guild Agents).", sys);
    enforceHandLimit(p);
}

// Triune: the fighters a player could remove for p's card - in or next to a system with p's units
bool Rules::tfTriune(int p, int card) {
    for (int q : windowOrder()) {
        if (q == p || G.players[size_t(q)].eliminated || !tfHasUp(G, q, tfu::Triune)) continue;
        std::vector<int> where;  // systems with q's fighters, in or next to p's units
        int total = 0;
        for (size_t s = 0; s < G.systems.size(); ++s) {
            const int f = G.systems[s].space[size_t(q)].count(UnitType::Fighter);
            if (!f) continue;
            bool near = hasUnits(G, p, int(s));
            for (int16_t a : G.systems[s].adj) near = near || hasUnits(G, p, a);
            if (!near) continue;
            where.push_back(int(s));
            total += f;
        }
        if (total < 3) continue;
        const int shatter = findActionCard("tf-shatter");
        const int prevCard = curCard_, prevFor = curFor_;
        curCard_ = card;
        curFor_ = p;  // (the AI weighs it as a Shatter on that card)
        const int ch = pick(q, Tag::PlayActionCard, std::string("Cancel ") + kActionCards[card].name + " with Triune (remove 3 fighters)?",
                            {{shatter, "Triune", std::string("Remove 3 of your fighters near ") + pn(p) + "'s units to cancel it."},
                             {-1, "Don't cancel it", ""}},
                            std::string(kActionCards[card].name) + ": " + actionCardText(card));
        curCard_ = prevCard;
        curFor_ = prevFor;
        if (ch < 0) continue;
        std::sort(where.begin(), where.end(), [&](int a, int b) {
            return G.systems[size_t(a)].space[size_t(q)].count(UnitType::Fighter) > G.systems[size_t(b)].space[size_t(q)].count(UnitType::Fighter);
        });
        int left = 3;
        const bool was = removing_;
        removing_ = true;
        for (int s : where) {
            const int k = std::min(left, int(G.systems[size_t(s)].space[size_t(q)].count(UnitType::Fighter)));
            if (k > 0) destroyUnits(q, UnitType::Fighter, k, s, -1, -1, "Triune");
            left -= k;
            if (left <= 0) break;
        }
        removing_ = was;
        say(q, pn(q) + " removes 3 fighters to cancel " + kActionCards[card].name + " (Triune).");
        return true;
    }
    return false;
}

// Bone Picked Clean: "... you can spend 1 captured infantry after rolling during combat to reroll this unit's dice." - each captured
// infantry spent rerolls one mech's missed dice
void Rules::tfBoneReroll(int p, int sys, RollResult& r) {
    if (p < 0 || p >= G.numPlayers || !tfKingIs(G, p, "blacktf") || !mechAbilities(G) || r.unit.size() != r.dice.size()) return;
    auto& cap = G.players[size_t(p)].captured;
    const int16_t token = int16_t(15 * 16 + int(UnitType::Infantry));
    for (int pass = 0; pass < 4; ++pass) {
        int miss = -1;
        for (size_t i = 0; i < r.dice.size(); ++i)
            if (r.unit[i] == int(UnitType::Mech) && r.dice[i] < r.need[i]) miss = int(i);
        auto it = std::find(cap.begin(), cap.end(), token);
        if (miss < 0 || it == cap.end()) return;
        if (!tfYes(p, Ab::TfAbility, -1, "Bone Picked Clean: spend 1 captured infantry to reroll a mech's dice?",
                   "Die " + std::to_string(miss + 1) + " rolled " + std::to_string(r.dice[size_t(miss)]) + " (needs " +
                       std::to_string(r.need[size_t(miss)]) + ")."))
            return;
        cap.erase(it);
        // "reroll this unit's dice": (0.89.88, fixes 46) one mech's worth - as many missed mech dice as a mech rolls (it was 1 die)
        int left = G.fixes >= 46 ? std::max(1, int(unitDef(G, p, UnitType::Mech).combatDice)) : 1;
        for (size_t i = 0; i < r.dice.size() && left > 0; ++i) {
            if (r.unit[i] != int(UnitType::Mech) || r.dice[i] >= r.need[i]) continue;
            r.dice[i] = int8_t(E.rng().d10());
            if (r.dice[i] >= r.need[i]) ++r.hits;
            --left;
        }
        say(p, pn(p) + " spends a captured infantry to reroll (Bone Picked Clean).", sys);
    }
}

// Nightbloom: "When this unit moves, you may resolve the production abilities of your units in the system it started in and each system
// it moved through." - the system it started in, then (0.89.1) each one on its way (a shortest way: the move keeps no route)
void Rules::tfNightbloom(int p, int from, int to) {
    if (from < 0) return;
    std::vector<int> where{from};
    for (int s : movePathFor(G, p, from, to, UnitType::Flagship)) where.push_back(s);
    for (int s : where) {
        if (blockaded(G, p, s) || productionCapacity(G, p, s) <= 0) continue;
        if (!tfYes(p, Ab::TfAbility, -1, "Nightbloom: resolve the production of your units in " + sysName(s) + "?",
                   s == from ? "Your flagship moved out of " + sysName(s) + "." : "Your flagship moved through " + sysName(s) + "."))
            continue;
        say(p, pn(p) + "'s units in " + sysName(s) + " produce as Nightbloom passes.", s);
        production(p, s, productionCapacity(G, p, s), false);
    }
}

}  // namespace ti

namespace ti {
// (0.89.1) The Dragon, Freed (Twilight's Fall war sun upgrade): "When this unit uses BOMBARDMENT, it uses it against each planet in its system
// and each adjacent system, even yours, ignoring PLANETARY SHIELD." - firedAt: the planet the war sun bombarded in the bombardment step (the
// others follow, one roll of its dice each); -1 nothing to bombard there: asked first. Each planet's ground forces (the controller's
// first, yours too) take the hits.
void Rules::tfDragonFreed(int p, int sys, int firedAt) {
    if (!tfOn() || !tfHasUp(G, p, tfu::DragonFreed) || G.systems[size_t(sys)].space[size_t(p)].count(UnitType::WarSun) == 0) return;
    if (scarAt(G, sys) && !ignoresScars(G, p)) return;
    auto sideOn = [&](int x) {  // whose ground forces take the hits (the controller's first)
        const int own = G.planets[size_t(x)].owner;
        if (own >= 0 && own < G.numPlayers && groundForcesOn(G, own, x) > 0) return own;
        for (int q = 0; q < G.numPlayers; ++q)
            if (groundForcesOn(G, q, x) > 0) return q;
        return neutralGroundOn(G, x) > 0 ? int(kNeutral) : -1;
    };
    std::vector<int> planets;
    int mine = 0, theirs = 0;
    auto addFrom = [&](int s2) {
        for (int16_t x : G.systems[size_t(s2)].planets) {
            if (x == firedAt || G.planets[size_t(x)].destroyed) continue;
            const int q = sideOn(x);
            if (q < 0) continue;
            planets.push_back(x);
            (q == p ? mine : theirs) += q == kNeutral ? neutralGroundOn(G, x) : groundForcesOn(G, q, x);
        }
    };
    addFrom(sys);
    for (int16_t s2 : G.systems[size_t(sys)].adj) addFrom(s2);
    if (planets.empty()) return;
    if (firedAt < 0) {
        const int prev = curValue_;
        curValue_ = kTfAskDragon;
        const bool go = tfYes(p, Ab::TfChoice, kTfAskDragon, "The Dragon, Freed: bombard every planet in and next to " + sysName(sys) + "?",
                              std::to_string(planets.size()) + " planets with ground forces: " + std::to_string(theirs) + " of other players', " +
                                  std::to_string(mine) + " of yours - the hits fall on yours too.");
        curValue_ = prev;
        if (!go) return;
    }
    say(p, pn(p) + "'s war sun bombards every planet around it (The Dragon, Freed).", sys);
    for (int x : planets) {
        const int q = sideOn(x);
        if (q < 0) continue;
        const int ps = G.planets[size_t(x)].system;
        Force f;
        f.add(UnitType::WarSun, 1);
        RollResult r = rollUnits(p, f, RollKind::Bombard, 0, 0);
        reportRoll(p, ps, "The Dragon, Freed: bombardment of " + planetName(x), r);
        if (q != kNeutral && q != p) afterUnitRoll(p, q, ps, r, "bombardment");
        if (r.hits <= 0) continue;
        const int mask = (1 << int(UnitType::Infantry)) | (1 << int(UnitType::Mech)) | (q != kNeutral && helTitans(G, q) ? (1 << int(UnitType::PDS)) : 0);
        assignHits(q, ps, x, r.hits, mask, "bombardment (The Dragon, Freed)", p);
    }
}
}  // namespace ti
