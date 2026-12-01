// Twilight's Fall (0.89.0, docs/design/twilights_fall.md): setup (the starting draft, Determine King, the inaugural splice), splicing
// and the cards a player owns. Rulebook "Twilight's Fall" pages 6-11 (docs/owner/tf); the card words from AsyncTI4 (gen_data.py).
//
// Readings (RULES-CHECK 0.89.0):
//  T1 Seats stay where the New Game screen put them: the priority numbers choose the speaker (the lowest), not the seating order.
//  T2 Home systems are chosen before the galaxy is built (the choice doesn't depend on the board; the speaker first, clockwise).
//  T3 The inaugural splice's "final decisions": each card kept (2 abilities, 1 unit upgrade, 1 genome) may be a faction
//     technology instead (Wavelength / Antimatter, each once).
//  T4 Censure: the card stays until the end of the NEXT status phase (it is resolved after this round's status phase).
#include <algorithm>
#include <cstring>
#include <stdexcept>

#include "engine/map.h"
#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

namespace {
const char* kFacTechName[2] = {"Wavelength", "Antimatter"};
}

bool Rules::tfab(int p, const char* factionKey, int ab) const {
    if (tfOn()) return tfAbility(G, p, ab);
    return fac(p, factionKey);
}

int Rules::tfAsk(int p, Ab ab, int value, const std::string& prompt, std::vector<Option> opts, const std::string& context) {
    const int prev = curValue_;
    curValue_ = value;
    const int r = fpick(p, ab, prompt, std::move(opts), context);
    curValue_ = prev;
    return r;
}
bool Rules::tfYes(int p, Ab ab, int value, const std::string& prompt, const std::string& context) {
    return tfAsk(p, ab, value, prompt, {{1, "Yes", ""}, {0, "No", ""}}, context) == 1;
}

std::string Rules::tfCardLine(TfDeck d, int c) const {
    std::string s = tfCardName(d, c);
    const int o = tfCardOrigin(d, c);
    if (o >= 0) s += std::string(" (") + factionShortName(o) + ")";
    return s;
}

// =================================================================== setup
// Steps 1-6: the starting draft. Fills homeFaction (the faction whose home system each seat uses) and each player's tf.home /
// tf.start; sets the speaker (the lowest priority number revealed).
void Rules::tfStartingDraft(std::vector<int>& homeFaction) {
    const int n = G.numPlayers;
    std::vector<int> deck = tfReferenceDeck(G.modules, G.extras);
    E.rng().shuffle(deck);
    std::vector<std::vector<int>> hands(static_cast<size_t>(n)), kept(static_cast<size_t>(n));
    for (int p = 0; p < n; ++p)
        for (int k = 0; k < 3 && !deck.empty(); ++k) {
            hands[size_t(p)].push_back(deck.back());
            deck.pop_back();
        }
    E.log(-1, "Twilight's Fall: the starting draft - three faction reference cards each, kept one at a time and passed to the left.",
          EventKind::Phase);
    for (int r = 0; r < 3; ++r) {
        for (int p = 0; p < n; ++p) {
            std::vector<int>& h = hands[size_t(p)];
            if (h.empty()) continue;
            int c = h[0];
            if (h.size() > 1) {
                std::vector<Option> opts;
                for (int f : h)
                    opts.push_back({f, kFactions[f].name, "Priority " + std::to_string(tfPriority(f)) + ". Its home system and starting units."});
                c = tfAsk(p, Ab::TfDraftKeep, r, "Starting draft: keep which faction card?", opts,
                          "You keep one card and pass the rest to the left. Your three cards decide the speaker (the lowest priority "
                          "number revealed), your home system and your starting units.");
            }
            kept[size_t(p)].push_back(c);
            h.erase(std::find(h.begin(), h.end(), c));
        }
        std::vector<std::vector<int>> next(static_cast<size_t>(n));
        for (int p = 0; p < n; ++p) next[size_t((p + 1) % n)] = hands[size_t(p)];
        hands.swap(next);
    }
    // Determine seating order: each reveals one; the lowest priority number is the speaker (T1: the seats stay)
    std::vector<int> shown(size_t(n), -1);
    for (int p = 0; p < n; ++p) {
        std::vector<Option> opts;
        for (int f : kept[size_t(p)]) opts.push_back({f, kFactions[f].name, "Priority " + std::to_string(tfPriority(f))});
        shown[size_t(p)] = tfAsk(p, Ab::TfPriority, 0, "Reveal which faction card? (the lowest priority number is the speaker)", opts,
                                 "The other two stay face down: one gives your home system, the last your starting units.");
    }
    int sp = 0;
    for (int p = 1; p < n; ++p)
        if (tfPriority(shown[size_t(p)]) < tfPriority(shown[size_t(sp)])) sp = p;
    G.speaker = int8_t(sp);
    for (int p = 0; p < n; ++p)
        E.log(p, pn(p) + " reveals " + kFactions[shown[size_t(p)]].name + " (priority " + std::to_string(tfPriority(shown[size_t(p)])) + ").");
    E.log(sp, pn(sp) + " has the lowest priority number and is the speaker.");
    // Home systems: the speaker first, clockwise (T2: before the galaxy is built)
    homeFaction.assign(size_t(n), -1);
    const int keleres = findFaction("keleres");
    for (int p : fromSpeaker(G)) {
        std::vector<int> rest;
        for (int f : kept[size_t(p)])
            if (f != shown[size_t(p)]) rest.push_back(f);
        std::vector<Option> opts;
        for (int f : rest) {
            const int other = rest[0] == f ? rest[1] : rest[0];
            opts.push_back({f, std::string(kFactions[f].name) + " home", std::string("Starting units: ") + kFactions[other].name + "."});
        }
        const int h = tfAsk(p, Ab::TfHome, 0, "Use which faction's home system?", opts,
                            "The other card gives your starting units (placed in this home system).");
        Player& pl = G.players[size_t(p)];
        pl.tf.start = int8_t(rest[0] == h ? rest[1] : rest[0]);
        int home = h;
        if (h == keleres) {  // "they instead draw a random unused faction card from the deck and use that faction's home system"
            while (!deck.empty() && deck.back() == keleres) deck.pop_back();
            if (!deck.empty()) {
                home = deck.back();
                deck.pop_back();
            }
            E.log(p, pn(p) + " chose the Council Keleres: a random unused faction card gives " + kFactions[home].name + "'s home system.");
        }
        pl.tf.home = int8_t(home);
        homeFaction[size_t(p)] = home;
        if (!std::strcmp(kFactions[home].key, "ghost")) pl.tf.echo = 1;      // Echo of Sacrifice (Creuss: the gate)
        if (!std::strcmp(kFactions[home].key, "crimson")) pl.tf.echo = 0;    // Echo of Divergence (Crimson: The Sorrow)
        E.log(p, pn(p) + " takes " + kFactions[home].name + "'s home system and " + kFactions[pl.tf.start].name + "'s starting units.");
    }
}

// Step 4: Determine King - from the speaker's right, counter-clockwise; each king's colour is its own
void Rules::tfDetermineKings() {
    const int n = G.numPlayers;
    std::vector<bool> used(static_cast<size_t>(kTfKingCount), false);
    static const int kColour[kTfKingCount] = {0, 6, 3, 2, 1, 4, 7, 5};  // red, orange, yellow, green, blue, purple, pink, black
    const Setup& s = E.setup();
    for (int i = 0; i < n; ++i) {
        const int p = ((G.speaker - 1 - i) % n + n) % n;
        int k = -1;
        // a king asked for on the New Game screen (Setup::factions: a king's faction index)
        if (p < int(s.factions.size()))
            for (int j = 0; j < kTfKingCount; ++j)
                if (!used[size_t(j)] && kTfKings[j].faction == s.factions[size_t(p)]) k = j;
        if (k < 0) {
            std::vector<Option> opts;
            for (int j = 0; j < kTfKingCount; ++j)
                if (!used[size_t(j)])
                    opts.push_back({j, kFactions[kTfKings[j].faction].name,
                                    std::string(kUnits[kFactions[kTfKings[j].faction].units[0]].name) + " / " +
                                        kUnits[kFactions[kTfKings[j].faction].units[1]].name});
            k = tfAsk(p, Ab::TfKing, 0, "Determine King: which Mahact king will you be?", opts,
                      "Each king has its own flagship and mech, and its colour.");
        }
        used[size_t(k)] = true;
        Player& pl = G.players[size_t(p)];
        E.log(p, pn(p) + " is " + kFactions[kTfKings[k].faction].name + ".");
        pl.faction = int8_t(kTfKings[k].faction);
        pl.color = int8_t(kColour[k]);
        pl.name = factionShortName(pl.faction);
    }
}

// Step 5: the king's units, the home system and the starting units of the last faction card
void Rules::tfSetupFaction(int p) {
    Player& pl = G.players[size_t(p)];
    const FactionDef& f = kFactions[pl.faction];
    for (int t = 0; t < kUnitTypes; ++t) pl.unit[t] = int16_t(genericUnit(UnitType(t)));
    for (int u : f.units)
        if (u >= 0 && kUnits[u].upgradeOf < 0) pl.unit[int(kUnits[u].type)] = int16_t(u);
    giveMonument(p);  // (0.89.88) Monuments+: the king's monument (fixes 46 - giveMonument)
    for (size_t i = 0; i < G.systems.size(); ++i)
        if (G.systems[i].home == p) pl.homeSystem = int16_t(i);
    SystemState& home = G.systems[size_t(pl.homeSystem)];
    for (int16_t x : home.planets) {
        G.planets[size_t(x)].owner = int8_t(p);
        G.planets[size_t(x)].exhausted = false;
    }
    if (pl.tf.start >= 0 && !home.planets.empty()) {
        const FactionDef& st = kFactions[pl.tf.start];
        // the starting units' planets: the slot on that faction's own home where it has one here, else the first planet
        // (space docks: the planet with the most resources unless the start faction's slot fits)
        int best = home.planets[0];
        for (int16_t x : home.planets)
            if (kPlanets[G.planets[size_t(x)].def].res > kPlanets[G.planets[size_t(best)].def].res) best = x;
        for (int i = 0; i < st.fleetCount; ++i) {
            const StartUnit& su = st.fleet[i];
            const bool ground = su.type == UnitType::Infantry || su.type == UnitType::Mech || su.type == UnitType::PDS ||
                                su.type == UnitType::SpaceDock;
            int planet = -1;
            if (ground && !(su.type == UnitType::SpaceDock && pl.u(UnitType::SpaceDock).spaceOnly)) {
                if (su.planet >= 0 && su.planet < int(home.planets.size())) planet = home.planets[size_t(su.planet)];
                else planet = su.type == UnitType::SpaceDock ? best : home.planets[0];
            }
            addUnits(p, su.type, su.count, pl.homeSystem, planet);
        }
    }
    pl.tactic = 3;
    pl.fleet = 3;
    pl.strategy = 2;
}

// Steps 8-10: the Twilight's Fall decks (abilities, unit upgrades, genomes, paradigms, edicts, action cards)
void Rules::tfSetupDecks() {
    G.tf = Game::TfState{};
    G.tf.veiled = (E.setup().tf & 1) != 0;
    for (int a = 0; a < kTfAbilityCount; ++a) {
        if (a == tfa::Planesplitter && !fractureOn(G)) continue;  // (puts The Fracture into play)
        G.tf.abDeck.push_back(int16_t(a));
    }
    for (int u = 0; u < kTfUpgradeCount; ++u) G.tf.upDeck.push_back(int16_t(u));
    for (int x = 0; x < kTfGenomeCount; ++x) G.tf.genDeck.push_back(int16_t(x));
    for (int x = 0; x < kTfParadigmCount; ++x) G.tf.parDeck.push_back(int16_t(x));
    for (int x = 0; x < kTfEdictCount; ++x) G.tf.edictDeck.push_back(int16_t(x));
    E.rng().shuffle(G.tf.abDeck);
    E.rng().shuffle(G.tf.upDeck);
    E.rng().shuffle(G.tf.genDeck);
    E.rng().shuffle(G.tf.parDeck);
    E.rng().shuffle(G.tf.edictDeck);
}

// =================================================================== the cards a player owns
int Rules::tfDraw(TfDeck d) {
    std::vector<int16_t>& deck = tfDeckOf(G, d);
    if (deck.empty()) return -1;
    const int c = deck.back();
    deck.pop_back();
    E.revealed();
    return c;
}

void Rules::tfShuffleBack(TfDeck d, int c) {
    if (c < 0) return;
    std::vector<int16_t>& deck = tfDeckOf(G, d);
    deck.push_back(int16_t(c));
    E.rng().shuffle(deck);
}

bool Rules::tfOwnsAny(int p, TfDeck d, int c) const {
    const TfHand& h = G.players[size_t(p)].tf;
    switch (d) {
        case TfDeck::Ability: return h.ab.has(c);
        case TfDeck::Upgrade: return h.up.has(c);
        case TfDeck::Genome: return h.gen.has(c);
        case TfDeck::Paradigm: break;
    }
    return h.par.has(c);
}

// The unit definitions from the unit upgrade cards (the slot's card; mechs keep the king's own - their cards add to it)
void Rules::tfApplyUpgrades(int p) {
    Player& pl = G.players[size_t(p)];
    const FactionDef& f = kFactions[pl.faction];
    for (int t = 0; t < kUnitTypes; ++t) pl.unit[t] = int16_t(genericUnit(UnitType(t)));
    for (int u : f.units)
        if (u >= 0 && kUnits[u].upgradeOf < 0) pl.unit[int(kUnits[u].type)] = int16_t(u);
    for (int u = 0; u < kTfUpgradeCount; ++u) {
        if (!pl.tf.up.has(u) || pl.tf.upHidden.has(u)) continue;
        const UnitType t = kTfUpgrades[u].type;
        if (t == UnitType::Mech || t == UnitType::Flagship) continue;  // (modifiers: unitDef)
        pl.unit[int(t)] = kTfUpgrades[u].unit;
    }
    giveMonument(p);  // (0.89.88: the king's monument, with Monuments+ - fixes 46)
}

// Gain a card (face down in the Veiled Heart variant). Unit upgrades: a second card for a slot - keep one (mechs: any number).
// Returns false if the card was not kept.
bool Rules::tfGain(int p, TfDeck d, int c, const std::string& why) {
    if (c < 0 || p < 0) return false;
    Player& pl = G.players[size_t(p)];
    TfHand& h = pl.tf;
    const bool hide = G.tf.veiled && G.phase != Phase::GameOver;
    switch (d) {
        case TfDeck::Ability:
            h.ab.set(c);
            h.abHidden.put(c, hide);
            break;
        case TfDeck::Upgrade: {
            const UnitType t = kTfUpgrades[c].type;
            if (t != UnitType::Mech)
                for (int o = 0; o < kTfUpgradeCount; ++o) {
                    if (o == c || !h.up.has(o) || kTfUpgrades[o].type != t) continue;
                    const int keep = tfAsk(p, Ab::TfUpgradeSlot, int(t),
                                           std::string("Two unit upgrades for your ") + unitTypeName(t) + ": keep which?",
                                           {{c, kTfUpgrades[c].name, kTfUpgrades[c].text}, {o, kTfUpgrades[o].name, kTfUpgrades[o].text}},
                                           "The other is discarded (shuffled back into the unit upgrade deck).");
                    const int drop = keep == c ? o : c;
                    if (drop == o) {
                        h.up.clr(o);
                        h.upHidden.clr(o);
                        tfShuffleBack(TfDeck::Upgrade, o);
                        if (hide) say(p, pn(p) + " discards a unit upgrade for another.");  // (Veiled Heart: secret)
                        else say(p, pn(p) + " discards " + kTfUpgrades[o].name + " for " + kTfUpgrades[c].name + ".");
                    } else {
                        tfShuffleBack(TfDeck::Upgrade, c);
                        if (hide) say(p, pn(p) + " keeps a unit upgrade it had (the new one is discarded).");
                        else say(p, pn(p) + " keeps " + kTfUpgrades[o].name + " (" + kTfUpgrades[c].name + " is discarded).");
                        tfApplyUpgrades(p);
                        return false;
                    }
                }
            h.up.set(c);
            h.upHidden.put(c, hide);
            tfApplyUpgrades(p);
            tfFloatingCheck(p);
            break;
        }
        case TfDeck::Genome:
            h.gen.set(c);
            h.genHidden.put(c, hide);
            h.genExhausted.clr(c);
            break;
        case TfDeck::Paradigm:
            h.par.set(c);
            h.parHidden.put(c, hide);
            break;
    }
    Event e;
    e.kind = EventKind::Ability;
    e.player = int8_t(p);
    e.label = hide ? std::string("A ") + tfDeckName(d) + " card" : std::string(tfCardName(d, c));
    e.text = hide ? pn(p) + " gains a " + tfDeckName(d) + " card face down (" + why + ")."
                  : pn(p) + " gains " + tfCardLine(d, c) + " (" + why + ").";
    e.tfCard = int16_t(int(d) * 1000 + c);  // (0.89.1: shown large to the player who gains it - face down or not)
    E.emit(e);
    if (!hide) tfGained(p, d, c);
    if (d == TfDeck::Paradigm) tfLeaderSync();
    return true;
}

bool Rules::tfHasHidden(int p) const {
    if (!G.tf.veiled || p < 0 || p >= G.numPlayers) return false;
    const TfHand& h = G.players[size_t(p)].tf;
    for (int i = 0; i < kTfAbilityCount; ++i)
        if (h.ab.has(i) && h.abHidden.has(i)) return true;
    for (int i = 0; i < kTfUpgradeCount; ++i)
        if (h.up.has(i) && h.upHidden.has(i)) return true;
    for (int i = 0; i < kTfGenomeCount; ++i)
        if (h.gen.has(i) && h.genHidden.has(i)) return true;
    for (int i = 0; i < kTfParadigmCount; ++i)
        if (h.par.has(i) && h.parHidden.has(i)) return true;
    return false;
}

// The Veiled Heart variant (rulebook p.11): "Facedown cards are not public information, and their effects are not active. Players can
// choose to reveal facedown cards at any time; when they do, its effect immediately becomes active." Asked at the start of each combat
// the player is in and of the strategy phase, and offered on their turn (action list 7101 - doesn't use the action).
bool Rules::tfReveal(int p, const std::string& when) {
    if (!tfHasHidden(p) || G.players[size_t(p)].eliminated) return false;
    TfHand& h = G.players[size_t(p)].tf;
    std::vector<Option> o;
    for (TfDeck d : {TfDeck::Ability, TfDeck::Upgrade, TfDeck::Genome, TfDeck::Paradigm}) {
        const TfBits* own = &h.ab;
        const TfBits* hid = &h.abHidden;
        int n = kTfAbilityCount;
        if (d == TfDeck::Upgrade) own = &h.up, hid = &h.upHidden, n = kTfUpgradeCount;
        if (d == TfDeck::Genome) own = &h.gen, hid = &h.genHidden, n = kTfGenomeCount;
        if (d == TfDeck::Paradigm) own = &h.par, hid = &h.parHidden, n = kTfParadigmCount;
        for (int c = 0; c < n; ++c)
            if (own->has(c) && hid->has(c)) {
                std::string detail = tfCardText(d, c);
                if (d == TfDeck::Upgrade) detail = std::string(unitTypeName(kTfUpgrades[c].type)) + ". " + detail;
                o.push_back({int(d) * 1000 + c, std::string(tfDeckName(d)) + ": " + tfCardLine(d, c), detail});
            }
    }
    if (o.empty()) return false;
    const int prevValue = curValue_;
    curValue_ = -1;  // (the options are deck * 1000 + card)
    const std::vector<int> picks =
        fpickMany(p, Ab::TfReveal, "Veiled Heart: reveal face-down cards (" + when + ")?", o, 0, int(o.size()),
                  "A face-down card is secret and has no effect. Revealed, its effect becomes active at once. Choose none to keep "
                  "them hidden.");
    curValue_ = prevValue;
    if (picks.empty()) return false;
    bool upgrades = false, paradigms = false;
    std::string names;
    for (int id : picks) {
        const TfDeck d = TfDeck(id / 1000);
        const int c = id % 1000;
        switch (d) {
            case TfDeck::Ability: h.abHidden.clr(c); break;
            case TfDeck::Upgrade: h.upHidden.clr(c), upgrades = true; break;
            case TfDeck::Genome: h.genHidden.clr(c); break;
            case TfDeck::Paradigm: h.parHidden.clr(c), paradigms = true; break;
        }
        if (!names.empty()) names += ", ";
        names += tfCardName(d, c);
        Event e;
        e.kind = EventKind::Ability;
        e.player = int8_t(p);
        e.label = tfCardName(d, c);
        e.text = pn(p) + " reveals " + tfCardLine(d, c) + " (Veiled Heart).";
        e.tfCard = int16_t(int(d) * 1000 + c);
        e.count = 1;  // (revealed, not gained)
        E.emit(e);
    }
    if (upgrades) {
        tfApplyUpgrades(p);
        tfFloatingCheck(p);
    }
    if (paradigms) tfLeaderSync();
    for (int id : picks) tfGained(p, TfDeck(id / 1000), id % 1000);
    return true;
}

// Lose a card (toDeck: shuffled back - discarded splice cards go back into their decks; purged ones don't)
void Rules::tfLose(int p, TfDeck d, int c, bool toDeck, const std::string& why, bool handedOver) {
    if (c < 0 || p < 0 || !tfOwnsAny(p, d, c)) return;
    TfHand& h = G.players[size_t(p)].tf;
    switch (d) {
        case TfDeck::Ability:
            h.ab.clr(c);
            h.abHidden.clr(c);
            h.abExhausted.clr(c);
            for (int k = 0; k < 3; ++k)  // a singularity token on it goes back near the board
                if (G.tf.singularity[k] == c && G.tf.singOwner[k] == p) G.tf.singularity[k] = -1, G.tf.singOwner[k] = -1;
            break;
        case TfDeck::Upgrade:
            h.up.clr(c);
            h.upHidden.clr(c);
            tfApplyUpgrades(p);
            break;
        case TfDeck::Genome:
            h.gen.clr(c);
            h.genHidden.clr(c);
            h.genExhausted.clr(c);
            break;
        case TfDeck::Paradigm:
            h.par.clr(c);
            h.parHidden.clr(c);
            toDeck = false;  // (paradigms can't be discarded: they are purged)
            break;
    }
    if (handedOver) toDeck = false;
    if (toDeck) tfShuffleBack(d, c);
    if (!handedOver) say(p, pn(p) + (toDeck ? " discards " : " purges ") + tfCardLine(d, c) + (why.empty() ? "." : " (" + why + ")."));
    else say(p, pn(p) + " hands over " + tfCardLine(d, c) + (why.empty() ? "." : " (" + why + ")."));
    if (d == TfDeck::Paradigm) tfLeaderSync();
}

// The king's faction technologies (no prerequisites, no colour, never lost)
void Rules::tfFactionTech(int p, int which) {
    Player& pl = G.players[size_t(p)];
    if (which < 0 || which > 1 || (pl.tf.techs >> which) & 1) return;
    pl.tf.techs = uint8_t(pl.tf.techs | (1 << which));
    Event e;
    e.kind = EventKind::Ability;
    e.player = int8_t(p);
    e.label = kFacTechName[which];
    e.text = pn(p) + " gains " + kFacTechName[which] + " (faction technology): " + kTfFactionTechText[which];
    E.emit(e);
}

// "Gain / research a technology" in Twilight's Fall: one of the king's faction technologies, else 2 command tokens
void Rules::tfGainTechnology(int p, const std::string& why) {
    Player& pl = G.players[size_t(p)];
    if ((pl.tf.techs & 3) == 3) {
        gainTokens(p, 2, false, why + ": both faction technologies owned - 2 command tokens instead.");
        return;
    }
    int which = (pl.tf.techs & 1) ? 1 : 0;
    if (!(pl.tf.techs & 3)) {
        which = tfAsk(p, Ab::TfChoice, kTfAskFacTech, why + ": gain which faction technology?",
                      {{0, kFacTechName[0], kTfFactionTechText[0]}, {1, kFacTechName[1], kTfFactionTechText[1]}},
                      "There are no technologies in Twilight's Fall: you take one of your faction technologies instead.");
    }
    tfFactionTech(p, which);
}

// =================================================================== splicing
// The initiator draws (participants + 1 + extra) cards, picks first, then the next participant to the right (counter-clockwise)
// and so on. Leftovers are shuffled back. Instead of a card, a player may take one of their faction technologies. (Magus: the
// initiator's extra pick at the end - the participants list may name the initiator again.) Returns per participant whether
// they got a card or a faction technology (false: not enough cards - their costs are refunded by the caller).
std::vector<bool> Rules::tfSplice(TfDeck d, int initiator, std::vector<int> order, int extraCards, const std::string& why) {
    std::vector<bool> got(order.size(), false);
    if (order.empty()) return got;
    G.tf.spliceBy = int8_t(initiator);
    uint16_t inSplice = 0;
    for (int q : order) inSplice = uint16_t(inSplice | (1u << q));
    // (0.89.0) action cards: Reverse ("When a splice begins: Reverse the order the spliced cards are passed"), Engineer ("When you draw
    // cards for a splice that you initiated: Add 2 additional cards ...; after you choose your card, choose and discard 2 of the
    // spliced cards before passing them")
    const int sw = tfSpliceWindow(Win::SpliceStart, initiator, int(d), inSplice);
    if ((sw & 1) && order.size() > 2) {
        const bool magus = order.back() == initiator && order.size() > 2;  // (the Magus extra pick stays last)
        std::reverse(order.begin() + 1, order.end() - (magus ? 1 : 0));
        say(initiator, "The splice is passed the other way (Reverse).");
    }
    const bool engineer = (sw & 2) != 0;
    if (engineer) {
        extraCards += 2;
        say(initiator, pn(initiator) + " adds 2 cards to the splice (Engineer).");
    }
    // Research Genome (Deepwrought origin): "When a player initiates a splice: You may exhaust this card to add 3 additional cards to that
    // splice." (for a splice its owner takes part in)
    for (int q : order)
        if (tfGenomeReadyIdx(q, tfg::Research) &&
            tfYes(q, Ab::TfGenome, tfg::Research, "Research Genome: add 3 more cards to this splice?", kTfGenomes[tfg::Research].text)) {
            tfExhaustGenomeIdx(q, tfg::Research);
            if (tfShattered(q, tfg::Research)) break;
            extraCards += 3;
            say(q, pn(q) + " adds 3 cards to the splice (Research Genome).");
            break;
        }
    int want = int(order.size()) + 1 + extraCards;
    std::vector<int> pool;
    for (int k = 0; k < want; ++k) {
        const int c = tfDraw(d);
        if (c < 0) break;
        pool.push_back(c);
    }
    E.log(initiator, pn(initiator) + " initiates " + (d == TfDeck::Ability ? "an " : "a ") + tfDeckName(d) + " splice (" + why +
                         "): " + std::to_string(pool.size()) + " cards for " + std::to_string(order.size()) + " picks.");
    // Manipulate: "After cards are drawn for a splice you are not participating in: Take the cards and choose which card each
    // participating player will take."
    const int mw = tfSpliceWindow(Win::SpliceDrawn, initiator, int(d), inSplice);
    const int manipulator = (mw & 4) ? (mw >> 8) & 15 : -1;
    for (size_t i = 0; i < order.size(); ++i) {
        const int q = order[i];
        if (G.players[size_t(q)].eliminated) continue;
        if (manipulator >= 0) {
            if (pool.empty()) break;
            std::vector<Option> mo;
            for (int c : pool) mo.push_back({c, tfCardLine(d, c), tfCardText(d, c)});
            const int prevCard = curCard_, prevFor = curFor_;
            curCard_ = findActionCard("tf-manipulate");
            curFor_ = q;
            const int c = pick(manipulator, Tag::CardTarget, "Manipulate: which card does " + pn(q) + " take?", mo,
                               std::string("You choose each player's card from this ") + tfDeckName(d) + " splice.");
            curCard_ = prevCard;
            curFor_ = prevFor;
            pool.erase(std::find(pool.begin(), pool.end(), c));
            tfGain(q, d, c, "splice (Manipulate)");
            got[i] = true;
            tfSpliced(q);
            continue;
        }
        std::vector<Option> opts;
        for (int c : pool) {
            Option o{c, tfCardLine(d, c), tfCardText(d, c)};
            if (d == TfDeck::Upgrade) o.detail = std::string(unitTypeName(kTfUpgrades[c].type)) + ". " + o.detail;
            if (d == TfDeck::Genome) o.detail = std::string(kTfGenomes[c].window) + " " + o.detail;
            opts.push_back(o);
        }
        const uint8_t ft = G.players[size_t(q)].tf.techs;
        for (int k = 0; k < 2; ++k)
            if (!((ft >> k) & 1)) opts.push_back({1000 + k, std::string(kFacTechName[k]) + " (faction technology)", kTfFactionTechText[k]});
        if (opts.empty()) break;
        if (pool.empty() && ft == 3) break;
        const int c = tfAsk(q, Ab::TfSplicePick, int(d), std::string("Splice: choose ") + (d == TfDeck::Ability ? "an " : "a ") +
                                                           tfDeckName(d) + " card",
                            opts, std::to_string(pool.size()) + " cards left in the splice. Instead of a card you may gain one of your "
                                                                 "faction technologies.");
        if (c >= 1000) {
            tfFactionTech(q, c - 1000);
            got[i] = true;
            continue;
        }
        pool.erase(std::find(pool.begin(), pool.end(), c));
        tfGain(q, d, c, "splice");
        got[i] = true;
        tfSpliced(q);
        if (engineer && i == 0 && q == initiator && pool.size() > order.size() - 1) {  // Engineer: discard 2 before passing them on
            const int drop = std::min<int>(2, int(pool.size()) - int(order.size() - 1));
            std::vector<Option> eo;
            for (int x : pool) eo.push_back({x, tfCardLine(d, x), tfCardText(d, x)});
            const int prevCard = curCard_;
            curCard_ = findActionCard("tf-engineer");
            const std::vector<int> out = pickMany(q, Tag::CardTarget, "Engineer: discard which 2 of the spliced cards?", eo, drop, drop,
                                                  std::string("From this ") + tfDeckName(d) + " splice, before the cards are passed on.");
            curCard_ = prevCard;
            for (int x : out) {
                pool.erase(std::find(pool.begin(), pool.end(), x));
                tfShuffleBack(d, x);
            }
        }
    }
    // Thieve: "When a splice ends, if you did not participate: Take all of the remaining spliced cards."
    if (!pool.empty()) {
        const int tw = tfSpliceWindow(Win::SpliceEnd, initiator, int(d), inSplice);
        if (tw & 8) {
            const int thief = (tw >> 12) & 15;
            for (int c : pool) tfGain(thief, d, c, "Thieve");
            say(thief, pn(thief) + " takes the " + std::to_string(pool.size()) + " cards left in the splice (Thieve).");
            pool.clear();
        }
    }
    for (int c : pool) tfShuffleBack(d, c);
    G.tf.spliceBy = -1;
    return got;
}

// Step 13: the inaugural splice - hands of 3 abilities, 2 unit upgrades and 2 genomes passed to the right, one card kept at a
// time (at most 3 / 2 / 2); then each keeps 2 abilities, 1 unit upgrade and 1 genome (T3: or faction technologies instead)
void Rules::tfInauguralSplice() {
    const int n = G.numPlayers;
    E.log(-1, "The inaugural splice: 3 abilities, 2 unit upgrades and 2 genomes each, passed to the right.", EventKind::Phase);
    std::vector<std::vector<std::pair<TfDeck, int>>> hands(static_cast<size_t>(n));
    for (int p = 0; p < n; ++p) {
        for (int k = 0; k < 3; ++k) hands[size_t(p)].push_back({TfDeck::Ability, tfDraw(TfDeck::Ability)});
        for (int k = 0; k < 2; ++k) hands[size_t(p)].push_back({TfDeck::Upgrade, tfDraw(TfDeck::Upgrade)});
        for (int k = 0; k < 2; ++k) hands[size_t(p)].push_back({TfDeck::Genome, tfDraw(TfDeck::Genome)});
    }
    for (auto& h : hands)
        h.erase(std::remove_if(h.begin(), h.end(), [](const std::pair<TfDeck, int>& x) { return x.second < 0; }), h.end());
    static const int kMax[3] = {3, 2, 2};
    std::vector<std::array<std::vector<int>, 3>> drafted(static_cast<size_t>(n));
    for (int pass = 0; pass < 7 * n + 7; ++pass) {
        bool any = false, progress = false;
        for (int p = 0; p < n; ++p) {
            std::vector<std::pair<TfDeck, int>>& h = hands[size_t(p)];
            std::vector<Option> opts;
            for (const auto& x : h)
                if (int(drafted[size_t(p)][size_t(int(x.first))].size()) < kMax[int(x.first)]) {
                    Option o{int(x.first) * 1000 + x.second, std::string(tfDeckName(x.first)) + ": " + tfCardLine(x.first, x.second),
                             tfCardText(x.first, x.second)};
                    opts.push_back(o);
                }
            if (!h.empty()) any = true;
            if (opts.empty()) continue;
            int id = opts[0].id;
            if (opts.size() > 1)
                id = tfAsk(p, Ab::TfSplicePick, -1, "Inaugural splice: keep which card?", opts,
                           "You keep one card and pass the rest to the right, until you hold 3 abilities, 2 unit upgrades and 2 genomes. "
                           "Then you choose 2 abilities, 1 unit upgrade and 1 genome to start with.");
            const TfDeck d = TfDeck(id / 1000);
            const int c = id % 1000;
            drafted[size_t(p)][size_t(int(d))].push_back(c);
            h.erase(std::find(h.begin(), h.end(), std::make_pair(d, c)));
            progress = true;
        }
        if (!any || !progress) break;
        std::vector<std::vector<std::pair<TfDeck, int>>> next(static_cast<size_t>(n));
        for (int p = 0; p < n; ++p) next[size_t((p - 1 + n) % n)] = hands[size_t(p)];  // to the right
        hands.swap(next);
    }
    for (auto& h : hands)
        for (const auto& x : h) tfShuffleBack(x.first, x.second);
    // final decisions
    static const int kKeep[3] = {2, 1, 1};
    for (int p = 0; p < n; ++p)
        for (int t = 0; t < 3; ++t) {
            const TfDeck d = TfDeck(t);
            std::vector<int>& mine = drafted[size_t(p)][size_t(t)];
            std::vector<Option> opts;
            for (int c : mine) opts.push_back({c, tfCardLine(d, c), tfCardText(d, c)});
            for (int k = 0; k < 2; ++k)
                if (!((G.players[size_t(p)].tf.techs >> k) & 1))
                    opts.push_back({1000 + k, std::string(kFacTechName[k]) + " (faction technology instead)", kTfFactionTechText[k]});
            const int keep = std::min(kKeep[t], int(opts.size()));
            std::vector<int> picks;
            if (keep > 0) {
                const int prev = curValue_;
                curValue_ = t;
                picks = fpickMany(p, Ab::TfSpliceKeep, std::string("Inaugural splice: keep ") + std::to_string(keep) + " " +
                                                         tfDeckName(d) + (keep > 1 ? " cards" : " card"),
                                  opts, keep, keep, "The others are shuffled back into their deck.");
                curValue_ = prev;
            }
            for (int c : picks)
                if (c >= 1000) tfFactionTech(p, c - 1000);
                else tfGain(p, d, c, "inaugural splice");
            for (int c : mine)
                if (std::find(picks.begin(), picks.end(), c) == picks.end()) tfShuffleBack(d, c);
        }
}

// ------------------------------------------------------------------ hooks after a card is gained / spliced
void Rules::tfGained(int p, TfDeck d, int c) {
    // (0.89.1) The Dragon, Freed: "While you own this card, you can only have 1 war sun." - owned (face up) with more on the board: the
    // others go back to the reinforcements (you keep the one you choose)
    // (0.89.2: a war sun another player has captured counts too - it isn't in the reinforcements)
    if (d == TfDeck::Upgrade && c == tfu::DragonFreed && unitsOnBoard(G, p, UnitType::WarSun) + capturedFrom(G, p, UnitType::WarSun) > 1) {
        const int allowed = std::max(0, 1 - capturedFrom(G, p, UnitType::WarSun));
        std::vector<Option> o;
        for (size_t s = 0; s < G.systems.size(); ++s)
            if (G.systems[s].space[size_t(p)].count(UnitType::WarSun) > 0) o.push_back({int(s), sysName(int(s)), ""});
        const int keep = o.empty() || allowed == 0 ? -1
                         : o.size() == 1 ? o[0].id
                                         : tfAsk(p, Ab::TfAbility, -1, "The Dragon, Freed: you may only have 1 war sun - keep which?", o,
                                                 "The others go back to your reinforcements.");
        int gone = 0;
        removing_ = true;
        for (size_t s = 0; s < G.systems.size(); ++s) {
            Force& f = G.systems[s].space[size_t(p)];
            const int k = f.count(UnitType::WarSun) - (int(s) == keep ? 1 : 0);
            if (k <= 0) continue;
            f.remove(UnitType::WarSun, k, false);
            gone += k;
            removeExcessCapacity(p, int(s));
        }
        removing_ = false;
        if (gone) say(p, pn(p) + " returns " + std::to_string(gone) + " war sun" + (gone > 1 ? "s" : "") + " to the reinforcements (The Dragon, Freed).");
    }
    if (d == TfDeck::Ability && c == tfa::Planesplitter && !G.fractureIn && fractureOn(G))
        fractureEnter(p, "Planesplitter");  // "When you gain this card, put The Fracture into play."
}

// "When you splice": the Avarice Rex's flagship (Scintillia) and mech (Delver); the Sickening Lurch's mech (Bone Picked Clean)
void Rules::tfSpliced(int p) {
    Player& pl = G.players[size_t(p)];
    if (monumentsOn()) tfmSpliced(p);  // (0.89.88) Aura Vault (the Avarice Rex's monument): a command token onto the card
    const int king = tfKingOf(G, p);
    if (king < 0) return;
    if (!std::strcmp(kTfKings[king].key, "yellowtf")) {
        const int cap = commodityCap(G, pl);
        if (unitsOnBoard(G, p, UnitType::Flagship) > 0) {
            std::vector<Option> o;
            if (pl.commodities < cap) o.push_back({0, "Gain 2 commodities", ""});
            if (pl.commodities > 0) o.push_back({1, "Convert up to 2 commodities to trade goods", ""});
            const int c = o.empty() ? -1 : o.size() == 1 ? o[0].id : tfAsk(p, Ab::TfChoice, kTfAskScintillia, "Scintillia: when you splice", o);
            if (c == 0) pl.commodities = int8_t(std::min(cap, pl.commodities + 2));
            if (c == 1) {
                const int k = std::min(2, int(pl.commodities));
                pl.commodities = int8_t(pl.commodities - k);
                gainTGNotSupply(p, k);
            }
            if (c >= 0) say(p, pn(p) + (c == 0 ? " gains 2 commodities" : " converts commodities to trade goods") + " (Scintillia).");
        }
        for (int m = unitsOnBoard(G, p, UnitType::Mech); m > 0; --m) {  // Delver: each mech
            std::vector<Option> o;
            if (pl.commodities < cap) o.push_back({0, "Gain 1 commodity", ""});
            if (pl.commodities > 0) o.push_back({1, "Convert 1 commodity to a trade good", ""});
            if (o.empty()) break;
            const int c = o.size() == 1 ? o[0].id : tfAsk(p, Ab::TfChoice, kTfAskDelver, "Delver (mech): when you splice", o);
            if (c == 0) pl.commodities = int8_t(pl.commodities + 1);
            else {
                pl.commodities = int8_t(pl.commodities - 1);
                gainTGNotSupply(p, 1);
            }
        }
    }
    if (!std::strcmp(kTfKings[king].key, "blacktf") && unitsOnBoard(G, p, UnitType::Mech) > 0) tfBonePicked(p);
}

}  // namespace ti

namespace ti {

// =================================================================== the whole setup (Setup::modules & kModTwilight)
// Rulebook p. 6-7: the Complete Setup of the rules reference with steps 1-6 replaced by the starting draft, step 4 Determine
// King, steps 8-11 changed and step 13 the inaugural splice.
void Rules::tfSetupGame() {
    const Setup& s = E.setup();
    const int n = G.numPlayers;
    G.events = 0;  // (no galactic events)
    for (int i = 0; i < n; ++i) {
        Player& p = G.players[size_t(i)];
        p.faction = -1;
        p.color = int8_t(i);
        p.human = s.isHuman(i) && !s.autoplay;
        if (i < int(s.levels.size()) && s.levels[size_t(i)] >= 0) p.aiLevel = int8_t(std::min(int(kAiLevelAI), s.levels[size_t(i)]));
    }
    setupPersonalities();
    std::vector<int> homeFaction;
    tfStartingDraft(homeFaction);
    tfDetermineKings();  // (before the board: the galaxy setup's questions need each player's faction - the order changes nothing)
    std::string err;
    if (s.draft) {
        galaxyDraft(homeFaction);
    } else if (s.mapSeed) {
        Rng mr(uint32_t(s.mapSeed * 2654435761u + uint32_t(n)));
        if (!buildGalaxy(G, mr, homeFaction, &err, true)) throw std::runtime_error(err);
    } else if (!buildGalaxy(G, E.rng(), homeFaction, &err, false, nullptr, s.unbalanced != 0)) {
        throw std::runtime_error(err);
    }
    for (int p = 0; p < n; ++p) tfSetupFaction(p);
    if (fractureOn(G)) tePlacement(G);  // (0.91.6, fixes 56: Twilight's Fall without Thunder's Edge too - the Fracture's place)

    // objectives (step 12): the usual decks, without the secrets that need agendas or promissory notes
    std::vector<int16_t> s1, s2, sec;
    for (int o = 0; o < kObjectiveCount; ++o) {
        if (!objectiveImplemented(o)) continue;
        if (kObjectives[o].source == Source::Monuments && !(G.modules & kModMonuments)) continue;
        const char* k = kObjectives[o].key;
        if (!std::strcmp(k, "baf") || !std::strcmp(k, "dp") || !std::strcmp(k, "dtd") || !std::strcmp(k, "sb")) continue;
        if (kObjectives[o].kind == 1) s1.push_back(int16_t(o));
        else if (kObjectives[o].kind == 2) s2.push_back(int16_t(o));
        else sec.push_back(int16_t(o));
    }
    E.rng().shuffle(s1);
    E.rng().shuffle(s2);
    E.rng().shuffle(sec);
    G.stage1Rest.assign(s1.begin() + 5, s1.end());
    G.stage2Rest.assign(s2.begin() + 5, s2.end());
    s1.resize(5);
    s2.resize(5);
    G.stage1Deck = s1;
    G.stage2Deck = s2;
    G.secretDeck = sec;

    // step 8: the Twilight's Fall action cards and the edicts (no standard action cards or agendas); no promissory notes
    for (int c = 0; c < kActionCardCount; ++c) {
        if (kActionCards[c].source != Source::TwilightsFall || !actionCardImplemented(c)) continue;
        // (0.89.88) Monuments+'s two Twilight's Fall cards (Dematerialize, Materialize): only with the module (and fixes 46)
        if (!std::strncmp(kActionCards[c].key, "tfm-", 4) && (!(G.modules & kModMonuments) || G.fixes < 46)) continue;
        for (int k = 0; k < kActionCards[c].count; ++k) G.actionDeck.push_back(int16_t(c));
    }
    E.rng().shuffle(G.actionDeck);
    tfSetupDecks();
    setupExploration();
    {  // (relics the mode leaves out)
        std::vector<int16_t>& rd = G.relicDeck;
        rd.erase(std::remove_if(rd.begin(), rd.end(),
                                [](int16_t r) {
                                    const char* k = kRelics[r].key;
                                    return !std::strcmp(k, "mawofworlds") || !std::strcmp(k, "prophetstears") || !std::strcmp(k, "quantumcore");
                                }),
                 rd.end());
    }
    E.log(-1, "The galaxy is set. " + pn(G.speaker) + " is the speaker.", EventKind::Phase);
    revealObjective();
    revealObjective();
    for (int p : fromSpeaker(G)) {
        if (G.secretDeck.size() < 2) break;
        int a = G.secretDeck.back();
        G.secretDeck.pop_back();
        int b = G.secretDeck.back();
        G.secretDeck.pop_back();
        E.revealed();
        int keep = pick(p, Tag::SetupSecret, "Keep which secret objective?",
                        {{a, kObjectives[a].name, objectiveSummary(a)}, {b, kObjectives[b].name, objectiveSummary(b)}},
                        "The other one goes back into the deck.");
        G.players[size_t(p)].secrets.push_back(int16_t(keep));
        G.secretDeck.push_back(int16_t(keep == a ? b : a));
    }
    E.rng().shuffle(G.secretDeck);
    tfInauguralSplice();
}

}  // namespace ti

namespace ti {

// Floating Factories gained: the space docks on planets go to their space areas; lost: those in space go onto a planet there
// (or are removed when there is none of the player's)
void Rules::tfFloatingCheck(int p) {
    const bool floating = unitDef(G, p, UnitType::SpaceDock).spaceOnly;
    for (size_t s = 0; s < G.systems.size(); ++s) {
        SystemState& sy = G.systems[s];
        if (floating) {
            for (int16_t x : sy.planets) {
                Force& f = G.planets[size_t(x)].units[size_t(p)];
                const int k = f.count(UnitType::SpaceDock);
                if (k <= 0) continue;
                f.n[int(UnitType::SpaceDock)] = 0;
                sy.space[size_t(p)].n[int(UnitType::SpaceDock)] = int8_t(sy.space[size_t(p)].n[int(UnitType::SpaceDock)] + k);
            }
        } else if (const int k = sy.space[size_t(p)].count(UnitType::SpaceDock)) {
            int to = -1;
            for (int16_t x : sy.planets)
                if (G.planets[size_t(x)].owner == p && !G.planets[size_t(x)].units[size_t(p)].count(UnitType::SpaceDock)) to = x;
            sy.space[size_t(p)].n[int(UnitType::SpaceDock)] = 0;
            if (to >= 0) G.planets[size_t(to)].units[size_t(p)].n[int(UnitType::SpaceDock)] = 1;
            (void)k;
        }
    }
}

// Bone Picked Clean (Sickening Lurch mech): "When you splice, capture 1 infantry from the reinforcements of any player with adjacent
// units" - each mech (as AsyncTI4 plays it), a token on the sheet
void Rules::tfBonePicked(int p) {
    int mechs = 0;
    for (size_t s = 0; s < G.systems.size(); ++s) {
        int here = 0;
        for (int16_t x : G.systems[s].planets) here += G.planets[size_t(x)].units[size_t(p)].count(UnitType::Mech);
        if (!here) continue;
        bool other = false;
        for (int q = 0; q < G.numPlayers && !other; ++q) {
            if (q == p) continue;
            if (hasUnits(G, q, int(s))) other = true;
            for (int16_t a : G.systems[s].adj)
                if (hasUnits(G, q, a)) other = true;
        }
        if (other) mechs += here;
    }
    for (int k = 0; k < mechs; ++k) G.players[size_t(p)].captured.push_back(int16_t(15 * 16 + int(UnitType::Infantry)));
    if (mechs > 0) say(p, pn(p) + " captures " + std::to_string(mechs) + " infantry (Bone Picked Clean).");
}

// ------------------------------------------------------------------ genomes (agents) and paradigms (heroes)
bool Rules::tfGenomeReady(int p, const char* factionKey, int nth) const { return tfGenomeReadyIdx(p, tfGenomeOfFaction(factionKey, nth)); }

bool Rules::tfGenomeReadyIdx(int p, int g) const {
    if (p < 0 || p >= G.numPlayers || G.players[size_t(p)].eliminated || g < 0) return false;
    const TfHand& h = G.players[size_t(p)].tf;
    if (tfHasGenome(G, p, g)) return !h.genExhausted.has(g);
    // Clever Genome (Yssaril origin): "This card has the ability of each other player's genomes, even if those genomes are exhausted."
    if (tfHasGenome(G, p, tfg::Clever) && !h.genExhausted.has(tfg::Clever))
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != p && tfHasGenome(G, q, g)) return true;
    return false;
}

// (0.89.1, T5) every genome can be Shattered: "When a player exhausts a genome ...: That genome is exhausted without effect"
bool Rules::tfExhaustGenome(int p, const char* factionKey, int nth) {
    const int g = tfGenomeOfFaction(factionKey, nth);
    if (g < 0) return true;
    const int used = tfHasGenome(G, p, g) ? g : tfg::Clever;
    tfExhaustGenomeIdx(p, g);
    return !tfShattered(p, used);
}

void Rules::tfExhaustGenomeIdx(int p, int g) {
    if (g < 0) return;
    TfHand& h = G.players[size_t(p)].tf;
    const int used = tfHasGenome(G, p, g) ? g : tfg::Clever;
    h.genExhausted.set(used);
    if (used == tfg::Clever) say(p, pn(p) + " uses the Clever Genome as the " + kTfGenomes[g].name + ".");
    tfGenomeExhausted(p, used);
}

// a genome readies: the Investment Genome pays out ("When this card readies, gain the trade goods on this card")
void Rules::tfReadyGenome(int p, int g) {
    TfHand& h = G.players[size_t(p)].tf;
    if (!h.genExhausted.has(g)) return;
    h.genExhausted.clr(g);
    Player& pl = G.players[size_t(p)];
    if (g == tfg::Investment && pl.agentTG > 0) {
        const int n = pl.agentTG;
        pl.agentTG = 0;
        say(p, pn(p) + " collects " + std::to_string(n) + " trade good" + (n > 1 ? "s" : "") + " from the Investment Genome.");
        artunoPay_ = true;
        gainTG(p, n);
        artunoPay_ = false;
    }
}

// Temporal Command Suite: "After any player's genome becomes exhausted: You may spend 3 influence to ready that genome; if you ready
// another player's genome, you may perform a transaction with that player."
void Rules::tfGenomeExhausted(int p, int g) {
    for (int n : clockwiseFrom(G, p)) {
        if (G.players[size_t(n)].eliminated || !tfAbility(G, n, tfa::Tcs) || spendable(G, n, true) < 3) continue;
        const int prevFor = curFor_;
        curFor_ = p;
        const bool use = tfYes(n, Ab::TemporalCommand, tfa::Tcs,
                               "Temporal Command Suite: spend 3 influence to ready " + (n == p ? std::string("your ") : pn(p) + "'s ") +
                                   kTfGenomes[g].name + "?",
                               n == p ? "" : "Then you may perform a transaction with " + pn(p) + ".");
        curFor_ = prevFor;
        if (!use || !pay(n, 3, true, "Temporal Command Suite", true)) continue;
        say(n, pn(n) + " readies " + (n == p ? "their " : pn(p) + "'s ") + kTfGenomes[g].name + " (Temporal Command Suite).");
        tfReadyGenome(p, g);
        if (n != p && canOffer(G, n, p)) {
            const uint64_t bits = (uint64_t(1) << (n * 8 + p)) | (uint64_t(1) << (p * 8 + n));
            G.tradeAnyway |= bits;
            negotiate(n, p);
            G.tradeAnyway &= ~bits;
        }
        return;
    }
}

bool Rules::tfParadigmHeld(int p, const char* heroKey) const {
    const int l = findLeader(heroKey);
    const int x = l >= 0 ? tfParadigmOfLeader(l) : -1;
    return x >= 0 && tfHasParadigm(G, p, x);
}

void Rules::tfPurgeParadigm(int p, const char* heroKey) {
    const int l = findLeader(heroKey);
    const int x = l >= 0 ? tfParadigmOfLeader(l) : -1;
    if (x >= 0) tfLose(p, TfDeck::Paradigm, x, false, "used");
}

}  // namespace ti
