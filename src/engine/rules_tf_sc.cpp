// Twilight's Fall (0.89.0): the eight strategy cards (Lux .. Aeterna), the benediction phase and the edicts.
// The cards' words: kTfStrategy (gen_data.py; Calamitas' secondary as printed on the owner's card).
#include <algorithm>
#include <cstring>

#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

std::vector<int> Rules::tfSpliceOrder(int initiator, const std::vector<int>& participants) const {
    // "the player initiating the splice ... chooses one of the cards to keep. Then, the next player to their right that is
    // participating" - to the right = counter-clockwise (seat - 1)
    std::vector<int> out;
    const int n = G.numPlayers;
    for (int i = 0; i < n; ++i) {
        const int q = ((initiator - i) % n + n) % n;
        if (std::find(participants.begin(), participants.end(), q) != participants.end()) out.push_back(q);
    }
    return out;
}

// ------------------------------------------------------------------ the strategic action
void Rules::tfStrategicAction(int p, int card) {
    const int prev = strategicPlayer_;
    strategicPlayer_ = p;
    std::vector<int> joined{p};
    const bool splice = card == 1 || card == 5 || card == 6;
    int magusExtra = 0;
    if (card == 6) {  // Magus: "You may spend 3 resources and 3 influence to add 1 additional ability to the pool"
        Player& pl = G.players[size_t(p)];
        (void)pl;
        if (spendable(G, p, false) >= 3 && spendable(G, p, true) >= 3 &&
            tfYes(p, Ab::TfChoice, kTfAskMagusExtra, "Magus: spend 3 resources and 3 influence for 1 more ability in the splice?",
                  "After each player has chosen, it passes back to you and you take an additional ability.")) {
            if (pay(p, 3, false, "Magus", true) && pay(p, 3, true, "Magus", true)) magusExtra = 1;
        }
    }
    if (!splice) tfPrimary(p, card);
    for (int q : clockwiseFrom(G, (p + 1) % G.numPlayers)) {
        if (q == p || G.players[size_t(q)].eliminated) continue;
        if (tfSecondary(q, card, p) && splice) joined.push_back(q);
    }
    if (splice) {
        const TfDeck d = card == 1 ? TfDeck::Genome : card == 5 ? TfDeck::Upgrade : TfDeck::Ability;
        std::vector<int> order = tfSpliceOrder(p, joined);
        // (secondary participants who chose Calamitas' home PRODUCTION instead are not in `joined`)
        if (magusExtra) order.push_back(p);
        const std::vector<bool> got = tfSplice(d, p, order, 0, strategyName(card));
        for (size_t i = 0; i < order.size(); ++i)
            if (!got[i] && order[i] != p) {  // not enough cards: the costs come back (the strategy token)
                Player& q = G.players[size_t(order[i])];
                q.strategy = int8_t(q.strategy + 1);
                say(order[i], pn(order[i]) + " gets no card from the splice: the command token comes back.");
            }
        tfPrimary(p, card);  // the card's other clause (Noctis: ready planets; Calamitas: production)
    }
    strategicPlayer_ = prev;
}

void Rules::tfPrimary(int p, int card) {
    switch (card) {
        case 0: leadership(p, true); break;  // Lux = Leadership's words
        case 1: readyPlanets(p, 2); break;   // Noctis: "Ready up to 2 planets."
        case 2: tfTyrannus(p); break;
        case 3: construction(p, true); break;  // Civitas = Thunder's Edge's Construction (construction() plays it in this mode)
        case 4: trade(p, true); break;          // Amicus = Trade's words
        case 5: {                               // Calamitas: "Resolve the PRODUCTION abilities of your units in 1 system."
            std::vector<Option> opts;
            for (size_t s = 0; s < G.systems.size(); ++s)
                if (productionCapacity(G, p, int(s)) > 0) opts.push_back({int(s), sysName(int(s)), std::to_string(productionCapacity(G, p, int(s))) + " production"});
            if (opts.empty()) break;
            opts.push_back({-1, "Don't produce", ""});
            const int s = tfAsk(p, Ab::TfChoice, kTfAskCalamitasSys, "Calamitas: resolve the PRODUCTION abilities of your units in which system?", opts);
            if (s >= 0) production(p, s, productionCapacity(G, p, s), false);
            break;
        }
        case 6: break;  // Magus: the splice only
        case 7: tfAeterna(p, true); break;
    }
}

// The secondary ability: q spends a token from the strategy pool (Lux: no token). Splice cards: true = q joins the splice.
bool Rules::tfSecondary(int q, int card, int initiator) {
    Player& pl = G.players[size_t(q)];
    if (card == 0) {  // Lux: "Spend any amount of influence to gain 1 command token for every 3 influence spent."
        leadership(q, false);
        return false;
    }
    if (pl.strategy <= 0) return false;
    switch (card) {  // only when it could do something
        case 1:
            if (G.tf.genDeck.empty()) return false;
            break;
        case 3: {
            bool any = false;
            for (int x : controlledPlanets(G, q))
                if (unitsPlaceable(G, q, UnitType::PDS) > 0 || unitsPlaceable(G, q, UnitType::SpaceDock) > 0) any = true;
            if (!any) return false;
            break;
        }
        case 4:
            if (pl.commodities >= commodityCap(G, pl)) return false;
            if ((G.extras & 8) && ((tradeChosen_ >> q) & 1)) return false;
            break;
        case 5:
            if (spendable(G, q, false) < 4) return false;
            break;
        case 6:
            if (G.tf.abDeck.empty() || (spendable(G, q, false) < 3 && spendable(G, q, true) < 3)) return false;
            break;
        case 7:
            if (G.secretDeck.empty() && G.tf.parDeck.empty()) return false;
            break;
        default: break;
    }
    if (!tfYes(q, Ab::TfJoin, card, std::string("Use the secondary ability of ") + strategyName(card) + "?", strategySecondary(card)))
        return false;
    int kind = 0;  // Calamitas: 0 the splice, 1 home production; Magus: 0 resources, 1 influence
    if (card == 5) {
        kind = tfAsk(q, Ab::TfChoice, kTfAskCalamitas2, "Calamitas: spend 1 token and 4 resources to...",
                     {{0, "Participate in the unit upgrade splice", ""}, {1, "Use the PRODUCTION abilities in your home system", ""}});
        if (!pay(q, 4, false, "Calamitas", true)) return false;
    }
    if (card == 6) {
        std::vector<Option> o;
        if (spendable(G, q, false) >= 3) o.push_back({0, "Spend 3 resources", ""});
        if (spendable(G, q, true) >= 3) o.push_back({1, "Spend 3 influence", ""});
        kind = o.size() == 1 ? o[0].id : tfAsk(q, Ab::TfChoice, kTfAskMagus2, "Magus: pay with...", o);
        if (!pay(q, 3, kind == 1, "Magus", true)) return false;
    }
    // (0.91.6, fixes 56, owner: "The scepter relic didn't trigger when I spent a strategy token") the Scepter of Emelpar: a token
    // from the reinforcements instead, as with the base game's secondaries (rules_strategy.cpp)
    if (G.fixes < 56 || !scepter(q)) spendStrategy(q, 1);
    {
        Event e;
        e.kind = EventKind::Secondary;
        e.player = int8_t(q);
        e.card = int16_t(card);
        e.text = pn(q) + " uses the secondary ability of " + strategyName(card) + ".";
        E.emit(e);
    }
    (void)initiator;
    switch (card) {
        case 1: return true;  // Noctis: "participate in the genome splice"
        case 2: drawActionCards(q, 2, "Tyrannus"); return false;
        case 3: construction(q, false); return false;
        case 4: trade(q, false); return false;
        case 5:
            if (kind == 0) return true;
            if (pl.homeSystem >= 0) production(q, pl.homeSystem, productionCapacity(G, q, pl.homeSystem), false);
            return false;
        case 6: return true;
        case 7: tfAeterna(q, false); return false;
        default: return false;
    }
}

// Tyrannus: the speaker token, the benediction token (the tyrant), 2 action cards
void Rules::tfTyrannus(int p) {
    std::vector<Option> opts;
    for (int q = 0; q < G.numPlayers; ++q)
        if (q != G.speaker && !G.players[size_t(q)].eliminated) opts.push_back({q, pn(q), q == p ? "You" : ""});
    if (!opts.empty()) {
        const int s = tfAsk(p, Ab::TfChoice, kTfAskSpeaker, "Tyrannus: who gains the speaker token?", opts,
                            "Choose a player other than the speaker. The speaker picks strategy cards first.");
        G.speaker = int8_t(s);
        say(p, pn(s) + " is now the speaker (Tyrannus).");
    }
    opts.clear();
    for (int q = 0; q < G.numPlayers; ++q)
        if (q != G.speaker && q != G.tf.tyrant && !G.players[size_t(q)].eliminated) opts.push_back({q, pn(q), q == p ? "You" : ""});
    if (!opts.empty()) {
        const int t = tfAsk(p, Ab::TfChoice, kTfAskBenediction, "Tyrannus: who gains the benediction token?", opts,
                            "Choose a player other than the speaker or the tyrant. The tyrant resolves an edict in the benediction phase.");
        G.tf.tyrant = int8_t(t);
        say(p, pn(t) + " gains the benediction token and is the tyrant (Tyrannus).");
    }
    drawActionCards(p, 2, "Tyrannus");
}

// Aeterna. Primary: score 1 public objective if able, otherwise draw 1 paradigm; 1 VP for Mecatol Rex, otherwise a secret.
// Secondary: a secret objective or a paradigm.
void Rules::tfAeterna(int p, bool primary) {
    if (!primary) {
        std::vector<Option> o;
        if (!G.secretDeck.empty()) o.push_back({0, "Draw 1 secret objective", ""});
        if (!G.tf.parDeck.empty()) o.push_back({1, "Draw 1 paradigm", ""});
        if (o.empty()) return;
        const int c = o.size() == 1 ? o[0].id : tfAsk(p, Ab::TfChoice, kTfAskAeterna2, "Aeterna: draw a secret objective or a paradigm?", o);
        if (c == 0) drawSecret(p);
        else tfGain(p, TfDeck::Paradigm, tfDraw(TfDeck::Paradigm), "Aeterna");
        return;
    }
    std::vector<int> can = scorablePublic(p);
    if (!can.empty()) {
        std::vector<Option> opts;
        for (int o : can)
            opts.push_back({o, std::string(kObjectives[o].name) + " (" + std::to_string(kObjectives[o].points) + " VP)", objectiveSummary(o)});
        opts.push_back({-1, "Don't score now", ""});
        for (int again = 0; again < 8; ++again) {
            const int o = pick(p, Tag::ImperialScore, "Aeterna: score a public objective now?", opts);
            if (o < 0 || scoreObjective(p, o)) break;
        }
    } else {
        tfGain(p, TfDeck::Paradigm, tfDraw(TfDeck::Paradigm), "Aeterna");
    }
    const int mec = G.mecatol();
    bool hasMecatol = false;
    if (mec >= 0)
        for (int16_t x : G.systems[size_t(mec)].planets)
            if (G.planets[size_t(x)].owner == p) hasMecatol = true;
    if (hasMecatol) gainVP(p, 1, "Aeterna: controls Mecatol Rex");
    else drawSecret(p);
}

// =================================================================== the benediction phase
// "There is no agenda phase in Twilight's Fall; it is replaced by the benediction phase. The benediction phase occurs even if
// Mecatol Rex is not yet controlled by a player, and is directed by the tyrant ... The tyrant draws three edict cards and chooses
// one to resolve. Unless otherwise specified, all three cards are then shuffled back into the edict deck. If there is no tyrant,
// the benediction phase is skipped."
void Rules::tfBenediction() {
    G.phase = Phase::Agenda;
    const int t = G.tf.tyrant;
    if (t < 0 || G.players[size_t(t)].eliminated) {
        E.log(-1, "Benediction phase: there is no tyrant - the phase is skipped.", EventKind::Phase);
    } else {
        E.log(-1, "Benediction phase: " + pn(t) + " (the tyrant) draws 3 edicts.", EventKind::Phase);
        std::vector<int> drawn;
        for (int k = 0; k < 3 && !G.tf.edictDeck.empty(); ++k) {
            drawn.push_back(G.tf.edictDeck.back());
            G.tf.edictDeck.pop_back();
        }
        E.revealed();
        if (!drawn.empty()) {
            std::vector<Option> opts;
            for (int e : drawn) opts.push_back({e, kTfEdicts[e].name, kTfEdicts[e].text});
            const int e = tfAsk(t, Ab::TfEdictPick, 0, "Benediction: resolve which edict?", opts, "The others are shuffled back into the edict deck.");
            for (int x : drawn)
                if (x != e) G.tf.edictDeck.push_back(int16_t(x));
            tfResolveEdict(t, e);
            if (e != tfe::Censure || G.tf.censure < 0) G.tf.edictDeck.push_back(int16_t(e));
            E.rng().shuffle(G.tf.edictDeck);
        }
    }
    // Airo Shir Rex (Radiant Aur flagship): "At the end of the edict phase, if this unit is on the game board, draw and resolve 1 edict."
    for (int q = 0; q < G.numPlayers; ++q) {
        const int k = tfKingOf(G, q);
        if (k < 0 || std::strcmp(kTfKings[k].key, "orangetf") != 0 || G.players[size_t(q)].eliminated) continue;
        if (unitsOnBoard(G, q, UnitType::Flagship) <= 0 || G.tf.edictDeck.empty()) continue;
        const int e = G.tf.edictDeck.back();
        G.tf.edictDeck.pop_back();
        E.revealed();
        say(q, pn(q) + " draws and resolves " + kTfEdicts[e].name + " (Airo Shir Rex).");
        tfResolveEdict(q, e);
        if (e != tfe::Censure || G.tf.censure < 0) G.tf.edictDeck.push_back(int16_t(e));
        E.rng().shuffle(G.tf.edictDeck);
    }
}

void Rules::tfStatusPhase() {
    for (int p = 0; p < G.numPlayers; ++p) {
        for (int g = 0; g < kTfGenomeCount; ++g) tfReadyGenome(p, g);
        G.players[size_t(p)].tf.abExhausted = TfBits{};
    }
    tfPoison();  // Poison of the Nefishh: "At the end of the status phase"
    // Censure: "Discard this card at the end of the status phase" (T4: the status phase after the benediction it was resolved in)
    if (G.tf.censure >= 0 && G.tf.censureRound < G.round) {
        say(G.tf.censure, "Censure is discarded: " + pn(G.tf.censure) + " may perform transactions again.");
        G.tf.censure = -1;
        G.tf.edictDeck.push_back(int16_t(tfe::Censure));
        E.rng().shuffle(G.tf.edictDeck);
    }
}

}  // namespace ti
