// Twilight's Fall (0.89.0): ability and unit upgrade cards with effects of their own (part 2) - units destroyed, activations, the start
// of a turn, the status phase, scoring - and the kings' own units that act at those moments.
#include <algorithm>
#include <cstring>

#include "engine/map.h"
#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

namespace {
bool kingIs(const Game& g, int p, const char* key) {
    const int k = tfKingOf(g, p);
    return k >= 0 && !std::strcmp(kTfKings[k].key, key);
}
}  // namespace

// ------------------------------------------------------------------ a unit destroyed
void Rules::tfUnitDestroyed(int p, UnitType t, int k, int sys, int planet, int byPlayer) {
    (void)planet;
    (void)byPlayer;
    if (p < 0 || p >= G.numPlayers || k <= 0) return;
    TfHand& h = G.players[size_t(p)].tf;
    // Yin Clone: "After this unit is destroyed or removed, place the unit on this card."
    if (t == UnitType::Infantry && tfHasUp(G, p, tfu::YinClone)) {
        h.clones = int8_t(std::min(99, h.clones + k));
        say(p, std::to_string(k) + " infantry of " + pn(p) + " go onto the Yin Clone card.", sys);
        return;
    }
    if (removing_) return;
    // Spec Ops Training: "After 1 of your ground forces is destroyed: Roll 1 die. If the result is 5 or greater, place the unit on this card."
    if ((t == UnitType::Infantry || t == UnitType::Mech) && tfAbility(G, p, tfa::SpecOps)) {
        int saved = 0;
        for (int i = 0; i < k; ++i)
            if (E.rng().d10() >= 5) ++saved;
        if (saved) {
            if (t == UnitType::Infantry) h.specOps = int8_t(h.specOps + saved);
            else h.specOpsMech = int8_t(h.specOpsMech + saved);
            say(p, std::to_string(saved) + " " + unitTypeName(t, saved > 1) + " of " + pn(p) + " go onto the Spec Ops Training card.", sys);
        }
    }
    if (inSpaceCombat_ || inGroundCombat_) tfValiant(p, t, sys, planet);
    // the singularity tokens: "Once per combat, after 1 of your opponent's units is destroyed"
    if (inSpaceCombat_ || inGroundCombat_)
        for (int s : {combatSide_[0], combatSide_[1]})
            if (s >= 0 && s < G.numPlayers && s != p && (combatSide_[0] == p || combatSide_[1] == p)) tfSingularity(s, p);
}

// Singularity X / Y / Z (Nekro origin): "You may place the token on one of your opponent's abilities. While that token is on a card, this
// card gains that card's text. You cannot place a singularity token on a card that already has one."
void Rules::tfSingularity(int owner, int victim) {
    for (int k = 0; k < 3; ++k) {
        if (!tfHasAb(G, owner, tfa::SingularityX + k) || ((tfSingUsed_ >> k) & 1)) continue;
        std::vector<Option> o;
        const bool shield = tfAbility(G, victim, tfa::BioSynthetic);  // "cannot have singularity tokens placed on them"
        for (int a : tfCardsOf(G, victim, TfDeck::Ability, true)) {
            if (a == tfa::Telepathic || (shield && a != tfa::BioSynthetic)) continue;  // (Telepathic: "This card cannot have a singularity token")
            if (a >= tfa::SingularityX && a <= tfa::SingularityZ) continue;
            bool taken = false;
            for (int j = 0; j < 3; ++j) taken = taken || G.tf.singularity[j] == a;
            if (!taken) o.push_back({a, tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
        }
        if (o.empty()) return;
        o.push_back({-1, "Leave the token where it is", G.tf.singularity[k] >= 0 ? std::string("Now on ") + kTfAbilities[G.tf.singularity[k]].name : ""});
        const int prev = curFor_;
        curFor_ = victim;
        const int a = tfAsk(owner, Ab::TfAbility, tfa::SingularityX + k,
                            std::string(kTfAbilities[tfa::SingularityX + k].name) + ": place the token on which of " + pn(victim) + "'s abilities?", o,
                            "Your card gains that card's text while the token is on it.");
        curFor_ = prev;
        tfSingUsed_ = uint8_t(tfSingUsed_ | (1 << k));
        if (a < 0) continue;
        G.tf.singularity[k] = int16_t(a);
        G.tf.singOwner[k] = int8_t(victim);
        say(owner, pn(owner) + " places the " + kTfAbilities[tfa::SingularityX + k].name + " token on " + pn(victim) + "'s " + kTfAbilities[a].name + ".");
        return;  // (one token per opponent's unit destroyed)
    }
}

// ------------------------------------------------------------------ after p activates a system
void Rules::tfAfterActivate(int p, int sys) {
    // Awaken (Titans origin): "After you activate a system that contains 1 or more of your infantry, you may replace 1 of those infantry
    // with a PDS from your reinforcements."
    if (tfAbility(G, p, tfa::Awaken) && unitsForPlacement(G, p, UnitType::PDS) > 0) {
        std::vector<Option> o;
        for (int16_t x : G.systems[size_t(sys)].planets)
            if (G.planets[size_t(x)].owner == p && G.planets[size_t(x)].units[size_t(p)].count(UnitType::Infantry) &&
                G.planets[size_t(x)].units[size_t(p)].count(UnitType::PDS) < 2)
                o.push_back({x, planetName(x), ""});
        if (!o.empty()) {
            o.push_back({-1, "Don't", ""});
            const int x = tfAsk(p, Ab::TfAbility, tfa::Awaken, "Awaken: replace 1 of your infantry with a PDS on which planet?", o,
                                kTfAbilities[tfa::Awaken].text);
            if (x >= 0) {
                G.planets[size_t(x)].units[size_t(p)].remove(UnitType::Infantry, 1, false);
                addUnits(p, UnitType::PDS, 1, sys, x);
                say(p, pn(p) + " replaces an infantry with a PDS on " + planetName(x) + " (Awaken).", sys);
            }
        }
    }
    // Courier Transport (Ral Nel origin): "After you activate a system: You may move your structures from adjacent systems that do not
    // contain your command tokens onto planets you control in the active system."
    if (tfAbility(G, p, tfa::CourierTransport)) {
        std::vector<int> mine;
        for (int16_t x : G.systems[size_t(sys)].planets)
            if (G.planets[size_t(x)].owner == p) mine.push_back(x);
        for (int guard = 0; guard < 8 && !mine.empty(); ++guard) {
            std::vector<Option> o;
            for (int16_t a : G.systems[size_t(sys)].adj) {
                if (G.systems[size_t(a)].hasToken(p)) continue;
                for (int16_t x : G.systems[size_t(a)].planets)
                    for (UnitType t : {UnitType::PDS, UnitType::SpaceDock})
                        if (G.planets[size_t(x)].units[size_t(p)].count(t)) o.push_back({x * 16 + int(t), std::string(unitTypeName(t)) + " on " + planetName(x), ""});
            }
            if (o.empty()) break;
            o.push_back({-1, "Done", ""});
            const int id = tfAsk(p, Ab::TfChoice, kTfAskMove, "Courier Transport: move which structure into " + sysName(sys) + "?", o,
                                 kTfAbilities[tfa::CourierTransport].text);
            if (id < 0) break;
            const int from = id / 16;
            const UnitType t = UnitType(id % 16);
            std::vector<Option> d;
            for (int x : mine)
                if (t == UnitType::PDS ? G.planets[size_t(x)].units[size_t(p)].count(UnitType::PDS) < 2
                                       : !G.planets[size_t(x)].units[size_t(p)].count(UnitType::SpaceDock))
                    d.push_back({x, planetName(x), ""});
            if (d.empty()) break;
            const int to = d.size() == 1 ? d[0].id : tfAsk(p, Ab::TfChoice, kTfAskPlanet, "Courier Transport: onto which planet?", d);
            G.planets[size_t(from)].units[size_t(p)].remove(t, 1, false);
            G.planets[size_t(to)].units[size_t(p)].add(t, 1);
            say(p, pn(p) + " moves a " + unitTypeName(t) + " from " + planetName(from) + " to " + planetName(to) + " (Courier Transport).", sys);
        }
    }
    // Survival Instinct (Ral Nel origin): "After a player activates a system that contains your ships: You may move up to 2 of your
    // ships into the active system from adjacent systems that do not contain your command tokens."
    for (int q = 0; q < G.numPlayers; ++q) {
        if (q == p || G.players[size_t(q)].eliminated || !tfAbility(G, q, tfa::SurvivalInstinct) || !hasShips(G, q, sys)) continue;
        for (int moved = 0; moved < 2;) {
            std::vector<Option> o;
            for (int16_t a : G.systems[size_t(sys)].adj) {
                if (G.systems[size_t(a)].hasToken(q)) continue;
                for (int t : kShipIdx)
                    if (G.systems[size_t(a)].space[size_t(q)].n[t] && UnitType(t) != UnitType::Fighter)
                        o.push_back({int(a) * 64 + t, std::string(unitTypeName(UnitType(t))) + " from " + sysName(a), ""});
            }
            if (o.empty()) break;
            o.push_back({-1, "Done", ""});
            const int prev = curFor_;
            curFor_ = p;
            const int id = tfAsk(q, Ab::TfChoice, kTfAskMove, "Survival Instinct: move a ship into " + sysName(sys) + "? (" +
                                                              std::to_string(moved + 1) + " of 2)",
                                 o, kTfAbilities[tfa::SurvivalInstinct].text);
            curFor_ = prev;
            if (id < 0) break;
            const int from = id / 64;
            const UnitType t = UnitType(id % 64);
            Force& src = G.systems[size_t(from)].space[size_t(q)];
            const bool dmg = src.dmg[int(t)] > 0;
            src.remove(t, 1, dmg);
            G.systems[size_t(sys)].space[size_t(q)].add(t, 1);
            if (dmg) G.systems[size_t(sys)].space[size_t(q)].dmg[int(t)]++;
            say(q, pn(q) + " moves a " + unitTypeName(t) + " into " + sysName(sys) + " (Survival Instinct).", sys);
            ++moved;
        }
    }
}

// ------------------------------------------------------------------ the start of p's turn
void Rules::tfStartOfTurn(int p) {
    Player& pl = G.players[size_t(p)];
    TfHand& h = pl.tf;
    // Spec Ops Training: "At the start of your next turn, place each unit that is on this card on a planet you control in your home system."
    if ((h.specOps > 0 || h.specOpsMech > 0) && pl.homeSystem >= 0) {
        int to = -1;
        for (int16_t x : G.systems[size_t(pl.homeSystem)].planets)
            if (G.planets[size_t(x)].owner == p) to = x;
        if (to >= 0) {
            if (h.specOps > 0) addUnits(p, UnitType::Infantry, h.specOps, pl.homeSystem, to);
            if (h.specOpsMech > 0) addUnits(p, UnitType::Mech, std::min(int(h.specOpsMech), unitsForPlacement(G, p, UnitType::Mech)), pl.homeSystem, to);
            say(p, pn(p) + "'s units on the Spec Ops Training card return to " + planetName(to) + ".", pl.homeSystem);
            h.specOps = h.specOpsMech = 0;
        }
    }
    // Ahk Syl Fier (cruiser): "At the start of your turn, you may place or move a Creuss wormhole token into this system."
    if (tfHasUp(G, p, tfu::AhkSylFier)) {
        std::vector<Option> o;
        static const char* const kTok[3] = {"alpha", "beta", "gamma"};
        for (size_t s = 0; s < G.systems.size(); ++s) {
            if (!G.systems[s].space[size_t(p)].count(UnitType::Cruiser)) continue;
            for (int k = 0; k < 3; ++k)
                if (G.creussTokens[size_t(k)] != int16_t(s))
                    o.push_back({k * 1000 + int(s), std::string("The ") + kTok[k] + " token to " + sysName(int(s)),
                                 G.creussTokens[size_t(k)] >= 0 ? "Now in " + sysName(G.creussTokens[size_t(k)]) : "Not on the board yet"});
        }
        if (!o.empty()) {
            o.push_back({-1, "Don't", ""});
            const int id = tfAsk(p, Ab::TfChoice, kTfAskWormhole, "Ahk Syl Fier: place or move a Creuss wormhole token into a system with your cruiser?", o,
                                 kTfUpgrades[tfu::AhkSylFier].text);
            if (id >= 0) {
                G.creussTokens[size_t(id / 1000)] = int16_t(id % 1000);
                computeAdjacency(G);
                say(p, pn(p) + " puts the Creuss " + kTok[id / 1000] + " wormhole in " + sysName(id % 1000) + " (Ahk Syl Fier).", id % 1000);
            }
        }
    }
    // The Vortexer (carrier): "At the start of your turn, you may spend captured infantry or fighters to place equivalent units from
    // your reinforcements in this system."
    if (tfHasUp(G, p, tfu::Vortexer)) {
        auto tokens = [&](UnitType t) {
            int n = 0;
            for (int16_t c : pl.captured)
                if (c / 16 == 15 && UnitType(c % 16) == t) ++n;
            return n;
        };
        for (size_t s = 0; s < G.systems.size(); ++s) {
            if (!G.systems[s].space[size_t(p)].count(UnitType::Carrier)) continue;
            for (UnitType t : {UnitType::Infantry, UnitType::Fighter}) {
                const int n = std::min(tokens(t), unitsForPlacement(G, p, t));
                if (n <= 0) continue;
                if (!tfYes(p, Ab::TfAbility, -1, "Vortexer: spend " + std::to_string(n) + " captured " + unitTypeName(t, n > 1) +
                                                     " to place as many of yours in " + sysName(int(s)) + "?"))
                    continue;
                int left = n;
                for (size_t i = 0; i < pl.captured.size() && left > 0;)
                    if (pl.captured[i] / 16 == 15 && UnitType(pl.captured[i] % 16) == t) {
                        pl.captured.erase(pl.captured.begin() + long(i));
                        --left;
                    } else {
                        ++i;
                    }
                addUnits(p, t, n, int(s), -1);
                removeExcessCapacity(p, int(s));
                say(p, pn(p) + " places " + std::to_string(n) + " " + unitTypeName(t, n > 1) + " in " + sysName(int(s)) + " (Vortexer).", int(s));
            }
        }
    }
    // The Scarlet Knife (Ruby Monarch flagship): "DEPLOY: At the start of your turn, you may discard 1 of your abilities or genomes to place
    // this unit from your reinforcements into a system that contains your ships." The Sharpened Edge (mech): "DEPLOY: When your flagship
    // is placed, you may place 1 mech into your flagship's space area."
    // (fixes 47, LRR 30.2: "A player can only resolve a deploy ability to place a unit that is in their reinforcements" - before, a
    // flagship already on the board counted, and nothing was placed after the card was discarded)
    auto deployable = [&](UnitType t) { return G.fixes >= 47 ? unitsAvailable(G, p, t) : unitsForPlacement(G, p, t); };
    if (kingIs(G, p, "redtf") && deployable(UnitType::Flagship) > 0) {
        std::vector<Option> o;
        for (int a : tfCardsOf(G, p, TfDeck::Ability, true)) o.push_back({a, std::string("Discard ") + tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
        for (int x : tfCardsOf(G, p, TfDeck::Genome, true)) o.push_back({2000 + x, std::string("Discard ") + tfCardLine(TfDeck::Genome, x), kTfGenomes[x].text});
        bool ships = false;
        for (size_t s = 0; s < G.systems.size(); ++s) ships = ships || hasShips(G, p, int(s));
        if (!o.empty() && ships) {
            o.push_back({-1, "Don't place it", ""});
            const int id = tfAsk(p, Ab::TfChoice, kTfAskScarletKnife, "The Scarlet Knife: discard an ability or genome to place your flagship?", o,
                                 "It goes into a system that contains your ships.");
            if (id >= 0) {
                std::vector<Option> where;
                for (size_t s = 0; s < G.systems.size(); ++s)
                    if (hasShips(G, p, int(s))) where.push_back({int(s), sysName(int(s)), ""});
                const int s = where.size() == 1 ? where[0].id : tfAsk(p, Ab::TfChoice, kTfAskSystem, "The Scarlet Knife: into which system?", where);
                tfLose(p, id >= 2000 ? TfDeck::Genome : TfDeck::Ability, id % 1000, true, "The Scarlet Knife");
                addUnits(p, UnitType::Flagship, 1, s, -1);
                say(p, pn(p) + " places The Scarlet Knife in " + sysName(s) + ".", s);
                if (deployable(UnitType::Mech) > 0 &&
                    tfYes(p, Ab::TfAbility, -1, "The Sharpened Edge: place 1 mech into your flagship's space area?"))
                    addUnits(p, UnitType::Mech, 1, s, -1);
                removeExcessCapacity(p, s);
                enforceFleetIn(p, s);
            }
        }
    }
}

// ------------------------------------------------------------------ the start of the status phase
void Rules::tfStatusStart() {
    for (int p : initiativeOrder(G)) {
        Player& pl = G.players[size_t(p)];
        if (pl.eliminated) continue;
        // Yin Clone: "At the start of the status phase, place each unit that is on this card on a planet you control."
        if (pl.tf.clones > 0) {
            std::vector<Option> o;
            for (int x : controlledPlanets(G, p))
                if (!isDMZ(G, x)) o.push_back({x, planetName(x), ""});
            if (!o.empty()) {
                const int x = o.size() == 1 ? o[0].id : tfAsk(p, Ab::TfChoice, kTfAskPlanet, "Yin Clone: put your infantry from the card on which planet?", o);
                const int n = std::min(int(pl.tf.clones), unitsForPlacement(G, p, UnitType::Infantry));
                if (n > 0) addUnits(p, UnitType::Infantry, n, G.planets[size_t(x)].system, x);
                say(p, pn(p) + " puts " + std::to_string(n) + " infantry from the Yin Clone card on " + planetName(x) + ".");
            }
            pl.tf.clones = 0;
        }
        // Genetic Research (Deepwrought origin): "Choose a technology color and gain trade goods equal to the number of abilities you own
        // that have that technology color."
        if (tfAbility(G, p, tfa::GeneticResearch)) {
            static const char* const kCol[4] = {"Blue", "Green", "Red", "Yellow"};
            std::vector<std::pair<int, int>> v;
            for (int c = 0; c < 4; ++c) v.push_back({tfTechCount(G, p, TechColor(c)), c});
            std::stable_sort(v.begin(), v.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first > b.first; });
            std::vector<Option> o;
            for (const auto& x : v) o.push_back({x.second, kCol[x.second], std::to_string(x.first) + " trade goods"});
            const int c = tfAsk(p, Ab::TfChoice, kTfAskGenetic, "Genetic Research: which technology colour?", o);
            const int n = tfTechCount(G, p, TechColor(c));
            if (n > 0) {
                gainTG(p, n);
                say(p, pn(p) + " gains " + std::to_string(n) + " trade goods (Genetic Research).");
            }
        }
        // Radical Advancement (Deepwrought origin): "You may choose to replace 1 of your abilities; if you do, reveal abilities from the
        // deck until you reveal another ability with the same technology color and gain it; shuffle the replaced ability and the other
        // revealed cards back into the deck."
        if (tfAbility(G, p, tfa::RadicalAdvancement)) {
            std::vector<Option> o;
            for (int a : tfCardsOf(G, p, TfDeck::Ability, true)) o.push_back({a, tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
            o.push_back({-1, "Keep them all", ""});
            const int a = tfAsk(p, Ab::TfChoice, kTfAskRadical, "Radical Advancement: replace one of your abilities?", o,
                                "Abilities are revealed from the deck until one of the same colour comes up; you gain it.");
            if (a >= 0) {
                const TechColor col = kTfAbilities[a].color;
                std::vector<int> shown;
                int got = -1;
                while (got < 0) {
                    const int c = tfDraw(TfDeck::Ability);
                    if (c < 0) break;
                    if (kTfAbilities[c].color == col) got = c;
                    else shown.push_back(c);
                }
                if (got >= 0) {
                    tfLose(p, TfDeck::Ability, a, false, "Radical Advancement");
                    tfGain(p, TfDeck::Ability, got, "Radical Advancement");
                    shown.push_back(a);
                }
                for (int c : shown) G.tf.abDeck.push_back(int16_t(c));
                E.rng().shuffle(G.tf.abDeck);
            }
        }
    }
}

// Yin Ascendant (Yin origin): "When you score an objective: Draw 1 genome, ability, or unit upgrade."
void Rules::tfScored(int p, int obj) {
    (void)obj;
    if (!tfAbility(G, p, tfa::YinAscendant)) return;
    std::vector<Option> o;
    for (int d = 0; d < 3; ++d)
        if (!tfDeckOf(G, TfDeck(d)).empty()) o.push_back({d, std::string("Draw 1 ") + tfDeckName(TfDeck(d)), ""});
    if (o.empty()) return;
    const int d = tfAsk(p, Ab::TfChoice, kTfAskDeck, "Yin Ascendant: draw from which deck?", o);
    tfGain(p, TfDeck(d), tfDraw(TfDeck(d)), "Yin Ascendant");
}

// ------------------------------------------------------------------ the genomes with no agent to borrow from
// Experimental Genome (Jol-Nar origin): "When a player spends resources: You may exhaust this card to allow that player to remove any
// number of their infantry from the game board. For each unit removed, reduce the resources spent by 1." Before fixes 47 it was offered
// for the genome's owner's own payments only; from 47 (owner, 0.89.88: the cards' text first) for ANY player's - the holder decides to
// exhaust it, the spender how many of their infantry go. A computer player never lets another player pay less (it isn't asked), and a
// person may say "not again this round".
int Rules::tfExperimental(int p, int amount, const std::string& why) {
    int inf = 0;
    for (size_t x = 0; x < G.planets.size(); ++x) inf += G.planets[x].units[size_t(p)].count(UnitType::Infantry);
    for (size_t s = 0; s < G.systems.size(); ++s) inf += G.systems[s].space[size_t(p)].count(UnitType::Infantry);
    const int most = std::min(inf, amount);
    if (most <= 0) return 0;
    int k = 0;
    if (tfGenomeReadyIdx(p, tfg::Experimental)) {  // your own card: one question, how many (0 = don't use it)
        std::vector<Option> o;
        for (int n = 0; n <= most; ++n) o.push_back({n, n == 0 ? std::string("Don't use it") : "Remove " + std::to_string(n) + " infantry", ""});
        k = tfAsk(p, Ab::TfGenome, tfg::Experimental, "Experimental Genome: remove infantry to pay less for " + why + "?", o,
                  std::to_string(amount) + " resources to pay; each infantry removed pays 1.");
        if (k <= 0) return 0;
        tfExhaustGenomeIdx(p, tfg::Experimental);
        if (tfShattered(p, tfg::Experimental)) return 0;
    } else {
        if (G.fixes < 47) return 0;
        int h = -1;
        for (int q : initiativeOrder(G))
            if (q != p && tfGenomeReadyIdx(q, tfg::Experimental)) h = q;
        if (h < 0 || !G.players[size_t(h)].human || experimentalQuiet_[h] == G.round + 1) return 0;
        const int prevFor = curFor_;
        curFor_ = p;
        const int yes = tfAsk(h, Ab::TfGenome, tfg::Experimental, "Experimental Genome: let " + pn(p) + " remove infantry to pay less for " + why + "?",
                              {{1, "Yes - exhaust it", ""}, {0, "No", ""}, {2, "No - and don't ask again this round", ""}},
                              pn(p) + " is spending " + std::to_string(amount) + " resources; they would choose how many of their infantry to remove.");
        curFor_ = prevFor;
        if (yes == 2) experimentalQuiet_[h] = G.round + 1;
        if (yes != 1) return 0;
        tfExhaustGenomeIdx(h, tfg::Experimental);
        if (tfShattered(h, tfg::Experimental)) return 0;
        say(h, pn(h) + " lets " + pn(p) + " remove infantry to pay less (Experimental Genome).");
        std::vector<Option> o;
        for (int n = 0; n <= most; ++n) o.push_back({n, n == 0 ? std::string("Remove none") : "Remove " + std::to_string(n) + " infantry", ""});
        const int prev = curValue_;
        curValue_ = kTfAskInfantryPay;
        k = fpick(p, Ab::TfChoice, pn(h) + "'s Experimental Genome: remove infantry to pay less for " + why + "?", o,
                  std::to_string(amount) + " resources to pay; each infantry removed pays 1.");
        curValue_ = prev;
        if (k <= 0) return 0;
    }
    int left = k;
    // the infantry farthest from anything that matters: those in space, then the planets with the most infantry
    for (size_t s = 0; s < G.systems.size() && left > 0; ++s) {
        const int n = std::min(left, int(G.systems[s].space[size_t(p)].count(UnitType::Infantry)));
        if (n > 0) {
            G.systems[s].space[size_t(p)].remove(UnitType::Infantry, n, false);
            left -= n;
        }
    }
    while (left > 0) {
        int best = -1;
        for (size_t x = 0; x < G.planets.size(); ++x)
            if (G.planets[x].units[size_t(p)].count(UnitType::Infantry) &&
                (best < 0 || G.planets[x].units[size_t(p)].count(UnitType::Infantry) > G.planets[size_t(best)].units[size_t(p)].count(UnitType::Infantry)))
                best = int(x);
        if (best < 0) break;
        G.planets[size_t(best)].units[size_t(p)].remove(UnitType::Infantry, 1, false);
        --left;
    }
    say(p, pn(p) + " removes " + std::to_string(k) + " infantry: " + std::to_string(k) + " resources less (Experimental Genome).");
    return k;
}

// Valiant Genome (Last Bastion origin): "After a player's unit is destroyed during combat: You may exhaust this card to roll 1 die. If the
// result is equal to or greater than that unit's combat value, their opponent must choose and destroy 1 of their units." Before fixes 47
// only for the holder's own units, the opponent's unit the cheapest; from 47 (the cards' text first) after ANY player's unit (not for
// the opponent who would lose a unit), and the opponent chooses. A person outside the battle may say "not again in this battle".
void Rules::tfValiant(int p, UnitType t, int sys, int planet) {
    const int opp = combatSide_[0] == p ? combatSide_[1] : combatSide_[1] == p ? combatSide_[0] : -1;
    if (opp < 0 || opp >= kSides) return;
    const int cv = unitDef(G, p, t).combat;
    if (cv <= 0) return;
    int h = -1;
    if (tfGenomeReadyIdx(p, tfg::Valiant)) h = p;
    else if (G.fixes >= 47)
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != p && q != opp && !G.players[size_t(q)].eliminated && tfGenomeReadyIdx(q, tfg::Valiant)) h = q;
    if (h < 0) return;
    const int quietKey = G.round * 4096 + sys + 1;
    if (h != p && valiantQuiet_[h] == quietKey) return;
    bool yes;
    const std::string context = "On a " + std::to_string(cv) + " or more " + pn(opp) + " destroys 1 of their units here.";
    if (h == p) {
        yes = tfYes(p, Ab::TfGenome, tfg::Valiant, std::string("Valiant Genome: roll for your destroyed ") + unitTypeName(t) + "?", context);
    } else {
        const int prevFor = curFor_;
        curFor_ = opp;  // (the player who would lose a unit - the AI weighs them)
        const int c = tfAsk(h, Ab::TfGenome, tfg::Valiant, "Valiant Genome: roll for " + pn(p) + "'s destroyed " + unitTypeName(t) + "?",
                            {{1, "Yes - exhaust it and roll", ""}, {0, "No", ""}, {2, "No - and don't ask again in this battle", ""}}, context);
        curFor_ = prevFor;
        if (c == 2) valiantQuiet_[h] = quietKey;
        yes = c == 1;
    }
    if (!yes) return;
    tfExhaustGenomeIdx(h, tfg::Valiant);
    if (tfShattered(h, tfg::Valiant)) return;
    const int roll = E.rng().d10();
    say(h, pn(h) + " rolls " + std::to_string(roll) + " (Valiant Genome, " + std::to_string(cv) + " needed).", sys);
    if (roll < cv) return;
    Force& f = planet >= 0 ? G.planets[size_t(planet)].units[size_t(opp)] : G.systems[size_t(sys)].space[size_t(opp)];
    int pickT = -1;
    if (G.fixes >= 47 && opp < G.numPlayers) {  // "their opponent must choose"
        std::vector<Option> o;
        for (int k = 0; k < kUnitTypes; ++k)
            if (f.n[k]) o.push_back({k * 1000 + (planet >= 0 ? planet % 999 : 999), unitTypeName(UnitType(k)), ""});
        if (o.size() == 1) pickT = o[0].id / 1000;
        else if (!o.empty()) pickT = tfAsk(opp, Ab::TfChoice, kTfAskDestroy, "Valiant Genome: choose 1 of your units here to destroy", o, "") / 1000;
    } else {
        for (int k = 0; k < kUnitTypes; ++k)  // (the opponent chooses: the cheapest)
            if (f.n[k] && (pickT < 0 || unitDef(G, opp, UnitType(k)).cost2 < unitDef(G, opp, UnitType(pickT)).cost2)) pickT = k;
    }
    if (pickT < 0) return;
    destroyUnits(opp, UnitType(pickT), 1, sys, planet, h, "Valiant Genome");
}

// Hyper Genome (Mentak origin): "At any time: You may exhaust this card and choose another player; that player gives you 1 trade good,
// if able, then you each draw 1 action card." (a free choice on your turn - Ab::TfGenome)
void Rules::tfHyper(int p) {
    std::vector<Option> o;
    for (int q = 0; q < G.numPlayers; ++q)
        if (q != p && !G.players[size_t(q)].eliminated)
            o.push_back({q, pn(q), std::to_string(G.players[size_t(q)].tradeGoods) + " trade goods"});
    if (o.empty()) return;
    o.push_back({-1, "Cancel", ""});
    const int q = tfAsk(p, Ab::TfGenome, tfg::Hyper, "Hyper Genome: choose a player", o, kTfGenomes[tfg::Hyper].text);
    if (q < 0) return;
    tfExhaustGenomeIdx(p, tfg::Hyper);
    if (tfShattered(p, tfg::Hyper)) return;
    if (G.players[size_t(q)].tradeGoods > 0) {
        G.players[size_t(q)].tradeGoods = int8_t(G.players[size_t(q)].tradeGoods - 1);
        tgFromPlayer_ = true;
        gainTG(p, 1);
        tgFromPlayer_ = false;
    }
    drawActionCards(p, 1, "Hyper Genome");
    drawActionCards(q, 1, "Hyper Genome");
    say(p, pn(p) + " and " + pn(q) + " each draw an action card (Hyper Genome).");
}

}  // namespace ti
