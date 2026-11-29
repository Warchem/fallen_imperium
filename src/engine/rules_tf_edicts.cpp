// Twilight's Fall (0.89.0): the ten edicts, resolved by the tyrant in the benediction phase (or the Radiant Aur's flagship, or
// Voice of the Council). "You" = the player resolving it.
#include <algorithm>
#include <cstring>

#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

namespace {
const char* const kTypeWords[3] = {"Abilities", "Unit upgrades", "Genomes"};
}

// p chooses and destroys k of their units in sys (space area and planets; structures too)
void Rules::tfDestroyPick(int p, int sys, int k, int byPlayer, const std::string& why) {
    for (int i = 0; i < k; ++i) {
        std::vector<Option> o;
        for (int ut = 0; ut < kUnitTypes; ++ut) {
            if (G.systems[size_t(sys)].space[size_t(p)].count(UnitType(ut)))
                o.push_back({ut * 1000 + 999, std::string(unitTypeName(UnitType(ut))) + " in space", ""});
            for (int16_t x : G.systems[size_t(sys)].planets)
                if (G.planets[size_t(x)].units[size_t(p)].count(UnitType(ut)))
                    o.push_back({ut * 1000 + int(x) % 999, std::string(unitTypeName(UnitType(ut))) + " on " + planetName(x), ""});
        }
        if (o.empty()) return;
        const int prev = curValue_;
        curValue_ = kTfAskDestroy;
        const int id = o.size() == 1 ? o[0].id
                                     : fpick(p, Ab::TfChoice, why + ": destroy which of your units in " + sysName(sys) + "? (" +
                                                                  std::to_string(i + 1) + " of " + std::to_string(k) + ")",
                                             o);
        curValue_ = prev;
        const UnitType ut = UnitType(id / 1000);
        int planet = -1;
        if (id % 1000 != 999)
            for (int16_t x : G.systems[size_t(sys)].planets)
                if (int(x) % 999 == id % 1000) planet = x;
        destroyUnits(p, ut, 1, sys, planet, byPlayer, why.c_str());
    }
}

void Rules::tfResolveEdict(int t, int e) {
    if (e < 0 || e >= kTfEdictCount) return;
    {
        Event ev;  // the edict shown large (display only)
        ev.kind = EventKind::Ability;
        ev.player = int8_t(t);
        ev.label = kTfEdicts[e].name;
        ev.text = pn(t) + " resolves the edict " + kTfEdicts[e].name + ": " + kTfEdicts[e].text;
        E.emit(ev);
    }
    const int n = G.numPlayers;
    switch (e) {
        case tfe::Splice: {  // "Initiate a splice of any type, including all players."
            std::vector<Option> o;
            for (int d = 0; d < 3; ++d)
                if (!tfDeckOf(G, TfDeck(d)).empty()) o.push_back({d, kTypeWords[d], std::to_string(tfDeckOf(G, TfDeck(d)).size()) + " cards in the deck"});
            if (o.empty()) break;
            const int d = tfAsk(t, Ab::TfChoice, kTfAskLegacyDeck, "Splice: which type?", o, "Every player takes part, you first, then to your right.");
            std::vector<int> all;
            for (int q = 0; q < n; ++q)
                if (!G.players[size_t(q)].eliminated) all.push_back(q);
            tfSplice(TfDeck(d), t, tfSpliceOrder(t, all), 0, "Splice (edict)");
            break;
        }
        case tfe::Bless: {  // gain each; then each other player chooses 1
            gainTokens(t, 1, false, "Bless: 1 command token.");
            drawActionCards(t, 2, "Bless");
            gainTG(t, 3);
            say(t, pn(t) + " gains 3 trade goods (Bless).");
            for (int q : clockwiseFrom(G, (t + 1) % n)) {
                if (q == t || G.players[size_t(q)].eliminated) continue;
                const int c = tfAsk(q, Ab::TfChoice, kTfAskBless, "Bless: gain which?",
                                    {{0, "1 command token", ""}, {1, "2 action cards", ""}, {2, "3 trade goods", ""}});
                if (c == 0) gainTokens(q, 1, false, "Bless: 1 command token.");
                else if (c == 1) drawActionCards(q, 2, "Bless");
                else {
                    gainTG(q, 3);
                    say(q, pn(q) + " gains 3 trade goods (Bless).");
                }
            }
            break;
        }
        case tfe::Execute: {  // "Choose up to 3 planets; destroy half of the infantry on each of those planets, rounded up."
            std::vector<Option> o;
            for (size_t x = 0; x < G.planets.size(); ++x) {
                int inf = 0;
                std::string who;
                for (int q = 0; q < n; ++q)
                    if (const int k = G.planets[x].units[size_t(q)].count(UnitType::Infantry)) {
                        inf += k;
                        who += (who.empty() ? "" : ", ") + pn(q) + " " + std::to_string(k);
                    }
                if (inf > 0) o.push_back({int(x), planetName(int(x)), who});
            }
            if (o.empty()) break;
            const int prev = curValue_;
            curValue_ = kTfAskExecute;
            const std::vector<int> picks = fpickMany(t, Ab::TfChoice, "Execute: choose up to 3 planets", o, 0, std::min(3, int(o.size())),
                                                     "Half of the infantry on each (rounded up) is destroyed.", true);
            curValue_ = prev;
            for (int x : picks) {
                const int sys = G.planets[size_t(x)].system;
                for (int q = 0; q < n; ++q) {
                    const int k = G.planets[size_t(x)].units[size_t(q)].count(UnitType::Infantry);
                    if (k > 0) destroyUnits(q, UnitType::Infantry, (k + 1) / 2, sys, x, t, "Execute");
                }
                say(t, "Execute: half of the infantry on " + planetName(x) + " is destroyed.", sys);
            }
            checkEliminations();
            break;
        }
        case tfe::Convene: {  // "Reveal ability cards equal to the number of players. The speaker chooses 1 of them for you to gain. Then
                              // you choose 1 ability for each other player to gain."
            std::vector<int> pool;
            int players = 0;
            for (int q = 0; q < n; ++q)
                if (!G.players[size_t(q)].eliminated) ++players;
            for (int k = 0; k < players; ++k) {
                const int c = tfDraw(TfDeck::Ability);
                if (c >= 0) pool.push_back(c);
            }
            auto give = [&](int chooser, int to) {
                if (pool.empty()) return;
                std::vector<Option> o;
                for (int c : pool) o.push_back({c, tfCardLine(TfDeck::Ability, c), kTfAbilities[c].text});
                const int prev = curFor_;
                curFor_ = to;
                const int c = pool.size() == 1 ? pool[0]
                                               : tfAsk(chooser, Ab::TfChoice, kTfAskConvene, "Convene: which ability does " + pn(to) + " gain?", o);
                curFor_ = prev;
                pool.erase(std::find(pool.begin(), pool.end(), c));
                tfGain(to, TfDeck::Ability, c, "Convene");
            };
            give(G.speaker, t);
            for (int q : clockwiseFrom(G, (t + 1) % n))
                if (q != t && !G.players[size_t(q)].eliminated) give(t, q);
            for (int c : pool) tfShuffleBack(TfDeck::Ability, c);
            break;
        }
        case tfe::Censure: {  // "Place any player's control token on this card. That player cannot perform transactions during this game round."
            std::vector<Option> o;
            for (int q = 0; q < n; ++q)
                if (!G.players[size_t(q)].eliminated) o.push_back({q, pn(q), q == t ? "You" : ""});
            const int q = tfAsk(t, Ab::TfChoice, kTfAskCensure, "Censure: whose control token goes on the card?", o,
                                "That player cannot perform transactions until the card is discarded at the end of the next status phase.");
            G.tf.censure = int8_t(q);
            G.tf.censureRound = int16_t(G.round);
            say(t, pn(q) + " is censured: no transactions until the end of the next status phase.");
            break;
        }
        case tfe::Foretell: {  // "Look at up to 3 unrevealed public objectives."
            std::string seen;
            int k = 0;
            for (const std::vector<int16_t>* d : {&G.stage1Deck, &G.stage2Deck})
                for (int16_t o : *d) {
                    if (k >= 3) break;
                    seen += (seen.empty() ? "" : "; ") + std::string(kObjectives[o].name);
                    ++k;
                }
            if (!seen.empty()) {
                E.revealed();
                // (only the resolving player sees it: a note for people, nothing the computer players use)
                feedNote(t, "Foretell: the next public objectives are " + seen + ".");
            }
            break;
        }
        case tfe::Artifice: {  // "Draw 1 relic and 1 paradigm; for each point behind the player with the most victory points you are,
                               // you may draw an additional card from either deck. Choose one of each type to keep and shuffle the rest back"
            int best = 0;
            for (int q = 0; q < n; ++q) best = std::max(best, int(G.players[size_t(q)].vp));
            int extra = std::max(0, best - G.players[size_t(t)].vp);
            std::vector<int> relics, pars;
            auto drawRelic = [&]() {
                if (G.relicDeck.empty()) return false;
                relics.push_back(G.relicDeck.back());
                G.relicDeck.pop_back();
                E.revealed();
                return true;
            };
            auto drawPar = [&]() {
                const int c = tfDraw(TfDeck::Paradigm);
                if (c < 0) return false;
                pars.push_back(c);
                return true;
            };
            drawRelic();
            drawPar();
            while (extra > 0) {
                std::vector<Option> o;
                if (!G.relicDeck.empty()) o.push_back({0, "Draw another relic", std::to_string(extra) + " more draws"});
                if (!G.tf.parDeck.empty()) o.push_back({1, "Draw another paradigm", std::to_string(extra) + " more draws"});
                if (o.empty()) break;
                o.push_back({-1, "Stop drawing", ""});
                const int c = tfAsk(t, Ab::TfChoice, kTfAskArtifice, "Artifice: draw an additional card?", o);
                if (c < 0) break;
                if (c == 0) drawRelic();
                else drawPar();
                --extra;
            }
            if (!relics.empty()) {
                int keep = relics[0];
                if (relics.size() > 1) {
                    std::vector<Option> o;
                    for (int r : relics) o.push_back({5000 + r, kRelics[r].name, relicText(r)});
                    keep = tfAsk(t, Ab::TfChoice, kTfAskArtifice, "Artifice: keep which relic?", o) - 5000;
                }
                for (int r : relics)
                    if (r != keep) G.relicDeck.push_back(int16_t(r));
                E.rng().shuffle(G.relicDeck);
                G.relicDeck.push_back(int16_t(keep));  // (gainRelic draws the top card)
                gainRelic(t, "Artifice");
            }
            if (!pars.empty()) {
                int keep = pars[0];
                if (pars.size() > 1) {
                    std::vector<Option> o;
                    for (int c : pars) o.push_back({3000 + c, tfCardLine(TfDeck::Paradigm, c), kTfParadigms[c].text});
                    keep = tfAsk(t, Ab::TfChoice, kTfAskArtifice, "Artifice: keep which paradigm?", o) - 3000;
                }
                for (int c : pars)
                    if (c != keep) tfShuffleBack(TfDeck::Paradigm, c);
                tfGain(t, TfDeck::Paradigm, keep, "Artifice");
            }
            break;
        }
        case tfe::Arise: {  // infantry on each planet you control, or a fighter in each system that contains your ships
            const int c = tfAsk(t, Ab::TfChoice, kTfAskArise, "Arise: place which?",
                                {{0, "1 infantry on each planet you control", ""}, {1, "1 fighter in each system that contains your ships", ""}});
            if (c == 0) {
                for (int x : controlledPlanets(G, t)) {
                    if (unitsForPlacement(G, t, UnitType::Infantry) <= 0) break;
                    if (G.fixes >= 46 && isDMZ(G, x)) continue;  // (0.89.88: no units on the Demilitarized Zone)
                    addUnits(t, UnitType::Infantry, 1, G.planets[size_t(x)].system, x);
                }
                say(t, pn(t) + " places 1 infantry on each planet they control (Arise).");
            } else {
                for (size_t s = 0; s < G.systems.size(); ++s) {
                    if (!hasShips(G, t, int(s))) continue;
                    if (unitsForPlacement(G, t, UnitType::Fighter) <= 0) break;
                    addUnits(t, UnitType::Fighter, 1, int(s), -1);
                    removeExcessCapacity(t, int(s));
                }
                say(t, pn(t) + " places 1 fighter in each system that contains their ships (Arise).");
            }
            break;
        }
        case tfe::Arbitrate: {  // "You may discard any of your spliced cards. For each card you discarded, draw 1 card of that type. Then,
                                // you may allow any other players to do the same."
            auto arbitrate = [&](int q) {
                std::vector<Option> o;
                for (int d = 0; d < 3; ++d)
                    for (int c : tfCardsOf(G, q, TfDeck(d)))
                        o.push_back({d * 1000 + c, std::string(tfDeckName(TfDeck(d))) + ": " + tfCardLine(TfDeck(d), c), tfCardText(TfDeck(d), c)});
                if (o.empty()) return;
                const int prev = curValue_;
                curValue_ = kTfAskArbitrate;
                const std::vector<int> picks = fpickMany(q, Ab::TfChoice, "Arbitrate: discard which of your spliced cards?", o, 0,
                                                         int(o.size()), "For each one you draw 1 card of that type.");
                curValue_ = prev;
                for (int id : picks) {
                    const TfDeck d = TfDeck(id / 1000);
                    tfLose(q, d, id % 1000, true, "Arbitrate");
                    tfGain(q, d, tfDraw(d), "Arbitrate");
                }
            };
            arbitrate(t);
            std::vector<Option> o;
            for (int q = 0; q < n; ++q)
                if (q != t && !G.players[size_t(q)].eliminated) o.push_back({q, pn(q), ""});
            const int prev = curValue_;
            curValue_ = kTfAskArbitrateWho;
            const std::vector<int> who = fpickMany(t, Ab::TfChoice, "Arbitrate: allow which other players to do the same?", o, 0, int(o.size()));
            curValue_ = prev;
            for (int q : clockwiseFrom(G, (t + 1) % n))
                if (std::find(who.begin(), who.end(), q) != who.end()) arbitrate(q);
            break;
        }
        case tfe::LegacyOfIxth: {
            const int roll = E.rng().d10();
            say(t, "Legacy of Ixth: " + pn(t) + " rolls " + std::to_string(roll) + ".");
            if (roll <= 5) {
                const int mec = G.mecatol();
                if (mec >= 0) {
                    for (int q = 0; q < n; ++q) {
                        for (int ut = 0; ut < kUnitTypes; ++ut) {
                            if (const int k = G.systems[size_t(mec)].space[size_t(q)].count(UnitType(ut)))
                                destroyUnits(q, UnitType(ut), k, mec, -1, t, "Legacy of Ixth");
                            for (int16_t x : G.systems[size_t(mec)].planets)
                                if (const int k2 = G.planets[size_t(x)].units[size_t(q)].count(UnitType(ut)))
                                    destroyUnits(q, UnitType(ut), k2, mec, x, t, "Legacy of Ixth");
                        }
                    }
                    for (int16_t a : G.systems[size_t(mec)].adj)
                        for (int q = 0; q < n; ++q)
                            if (hasUnits(G, q, a)) tfDestroyPick(q, a, 3, t, "Legacy of Ixth");
                    say(t, "Legacy of Ixth: every unit in the Mecatol Rex system is destroyed; each player destroys 3 of their units in each "
                           "system next to it.");
                    checkEliminations();
                }
            } else {
                auto drawOne = [&](int q, const std::string& why) {
                    std::vector<Option> o;
                    for (int d = 0; d < 3; ++d)
                        if (!tfDeckOf(G, TfDeck(d)).empty()) o.push_back({d, kTypeWords[d], ""});
                    if (o.empty()) return;
                    const int d = tfAsk(q, Ab::TfChoice, kTfAskLegacyDeck, why + ": draw from which deck?", o);
                    tfGain(q, TfDeck(d), tfDraw(TfDeck(d)), "Legacy of Ixth");
                };
                if (roll <= 9) {
                    for (int q : clockwiseFrom(G, t))
                        if (!G.players[size_t(q)].eliminated) drawOne(q, "Legacy of Ixth");
                } else {
                    drawOne(t, "Legacy of Ixth (1 of 2)");
                    drawOne(t, "Legacy of Ixth (2 of 2)");
                }
            }
            break;
        }
        default: break;
    }
}

}  // namespace ti
