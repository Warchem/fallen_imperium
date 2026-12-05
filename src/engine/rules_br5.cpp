// Blue Reverie (0.88.0, TacticBlue's homebrew - module kModBlueReverie): the Uydai Conclave, the last of the five. The cards' exact
// wording (AsyncTI4's data, blue_reverie.json). The plan cards themselves aren't in any source I could reach: built as AsyncTI4 plays
// them (four plans - Tactical Action, Component Action, Strategic Action, Pass; accepting one gains a path token, refusing loses one,
// at most 8). My readings: RULES-CHECK 0.88.0 Q1-Q16 (shipped with the build):
//   Prescience         "At the end of your turn, if you have not passed, place 1 of the plan cards on your faction sheet, face down. At
//                      the start of your turn, reveal and resolve the plan card on your faction sheet, if able" (Player::uydaiPlan;
//                      uydaiTurnEnd / uydaiTurnStart; accepted: Player::uydaiMust - the turn's first action is of that kind,
//                      uydaiFilter in takeTurn; a plan they can't carry out does nothing)
//   The Starlit Path   "At the end of your turn: You may spend 5 path tokens to resolve the secondary ability of any strategy card, or
//                      8 path tokens to do so without spending a command token." (uydaiTurnEnd)
//   Narrow Way         "At any time: You may spend 1 path token to redistribute 1 of your command tokens and move 2 of your infantry on
//                      the game board onto a planet you control." (free option 680 on their turn; uydaiInvaded at an invasion of
//                      their planet, before the ground combat)
//   Harvest (Uikos)    "After a player gains a Path token, place 1 commodity from the supply on this card. When you pass, you may
//                      exhaust this card to gain all commodities on this card" (Game::uikosHarvest; up to the commodity value - LRR 21.2)
//   Garstil (agent)    "When a player draws a card: You may exhaust this card to allow that player to place that card on the bottom of
//                      corresponding deck and draw another card from the top of that deck instead. If that player is another player,
//                      gain 1 commodity." (garstil / garstilHand: action cards, secret objectives, exploration cards, relics)
//   Reides Lupaat      "Once during each of your turns: You may look at the top card of 1 non-objective common deck; you may spend 1
//   (commander)        trade good or 1 commodity to place that card on the bottom of that deck." Unlock: "Lose control of a planet."
//                      (free option 681; Player::uydaiUnlock from setControl)
//   Londor II (hero)   Obsidian Gate, Pathfinder - "After you activate a non-home system: You may purge this card to treat each of your
//                      units as adjacent to the active system until the end of this tactical action." (TacticalEffects::conduit - the
//                      Spatial Conduit's adjacency - and ::londor for their space cannon)
//   Eerie Predictions  "At the start of the status phase: You may look at the top card of any 1 deck; place that card on the top or
//   (note)             bottom of that deck. Then, return this card to the Uydai player." (uydaiStatusStart)
//   Messiah Protocols  "During the action phase, you may exhaust this card and spend any amount of influence to place 1 infantry from
//                      your reinforcements on a number of different planets you control equal to the influence spent." (free option 682)
//   Navigation Relays  "After you activate a system, you may exhaust this card to allow your ships and units they transport to move out
//                      of systems that contain your command tokens during this tactical action." (TacticalEffects::dominusOrb - the
//                      Dominus Orb's effect - and ::uydaiRelays)
//   Desert Sage        "During each round of combat in this system, you may reroll, or force your opponent to reroll, 1 combat die."
//   (flagship)         (uydaiSage after the rolls of each round, space and ground)
//   Fulgurite (mech)   "Apply +1 to this unit's combat rolls for each round of combat that has been resolved this combat."
//   Prescient Warriors (breakthrough) "If you have the Infantry II technology, flip this card and place it on top of Infantry II." -
//                      Death Commandos: "After this unit is destroyed, roll 1 die. If the result is 6 or greater, place that unit on
//                      this card, otherwise destroy up to 1 infantry unit on this planet. At the end of your turn, place each unit that
//                      is on this card on a legendary planet you control." (uydaiUnits, uydaiCommandosDied, uydaiTurnEnd)
//   Hidden Oasis       (Monuments+) "At the start of your turn, if this system contains 1 of your command tokens, you may exhaust this card
//                      to swap a plan card on your faction sheet for any other plan card." (uydaiTurnStart)
#include <algorithm>
#include <cstring>

#include "engine/rules.h"

namespace ti {

namespace {
void uyEvent(Engine& E, int p, const std::string& name, const std::string& text, int sys = -1) {
    Event e;
    e.kind = EventKind::Ability;
    e.player = int8_t(p);
    e.label = name;
    e.text = text;
    if (text.find(name) == std::string::npos) {
        e.text = text.size() && text.back() == '.' ? text.substr(0, text.size() - 1) : text;
        e.text += " (" + name + ").";
    }
    e.system = int16_t(sys);
    E.emit(e);
}
const char* kDeckName[7] = {"action card", "secret objective", "cultural exploration", "hazardous exploration", "industrial exploration",
                            "frontier exploration", "relic"};
std::string tokensWord(int k) { return std::to_string(k) + (k == 1 ? " path token" : " path tokens"); }
bool unusedStrategyCard(const Player& pl) {
    for (int8_t c : pl.cards)
        if (!((pl.cardsUsed >> c) & 1)) return true;
    return false;
}
}  // namespace

// ------------------------------------------------------------------ path tokens (and Harvest)
void Rules::gainPath(int p, int n) {
    Player& pl = G.players[size_t(p)];
    const int before = pl.pathTokens;
    pl.pathTokens = uint8_t(std::min(kPathTokenMax, before + n));
    const int got = pl.pathTokens - before;
    if (got > 0 && uikosPlanet(G) >= 0) G.uikosHarvest = int16_t(G.uikosHarvest + got);  // Harvest: 1 commodity per path token gained
}

// Death Commandos on top of Infantry II (Prescient Warriors) - from refreshUnits, research and the breakthrough's gain
void Rules::uydaiUnits(int p) {
    if (!brUydai(G, p) || !breakthroughIs(G, p, "uydai")) return;
    Player& pl = G.players[size_t(p)];
    const int inf = pl.unit[int(UnitType::Infantry)];
    if (inf < 0 || std::strcmp(kUnits[inf].key, "infantry2") != 0) return;
    const int dc = findUnit("death_commandos3");
    if (dc >= 0) pl.unit[int(UnitType::Infantry)] = int16_t(dc);
}

// ------------------------------------------------------------------ the start of their turn: Hidden Oasis, the plan revealed
bool Rules::uydaiPlanAble(int p, int plan) {
    const Player& pl = G.players[size_t(p)];
    switch (plan) {
        case 1: return pl.tactic > 0;
        case 2: return !componentActionOptions(p).empty() || !factionActionOptions(p, false).empty();
        case 3: return unusedStrategyCard(pl);
        case 4: return !unusedStrategyCard(pl);
        default: return false;
    }
}

int Rules::uydaiChoosePlan(int p, int except, const std::string& why) {
    const Player& pl = G.players[size_t(p)];
    std::vector<Option> o;
    auto add = [&](int k, const std::string& d) {
        if (k != except) o.push_back({k, uydaiPlanName(k), d});
    };
    add(1, "A tactical action.");
    add(2, "A component action.");
    if (unusedStrategyCard(pl)) add(3, "A strategic action.");
    else add(4, "Pass.");
    if (o.empty()) return 0;
    return fpick(p, Ab::UydaiPlan, why, o, "Prescience: at the start of your next turn it is revealed - accept it to gain 1 path token (that "
                                           "is your action then), refuse it to lose 1.");
}

void Rules::uydaiTurnStart(int p) {
    if (!brUydai(G, p)) return;
    Player& pl = G.players[size_t(p)];
    pl.uydaiMust = 0;
    if (pl.uydaiPlan <= 0) return;
    // Hidden Oasis (Monuments+)
    int msys = -1;
    if (monumentsOn() && monCardReady(G, p) && monAbilityAt(G, p, "uydai", &msys) && msys >= 0 && G.systems[size_t(msys)].hasToken(p)) {
        const int card = monumentIndex("uydai");
        if (card >= 0) {
            std::vector<Option> o{{1, "Swap it", std::string("Your plan now: ") + uydaiPlanName(pl.uydaiPlan)}, {0, "Keep it", ""}};
            curValue_ = pl.uydaiPlan;
            const int c = mpick(p, card, kMonAskUydai, "Hidden Oasis: swap your plan card (" + std::string(uydaiPlanName(pl.uydaiPlan)) + ")?", o,
                                kMonuments[card].text);
            curValue_ = 0;
            if (c == 1) {
                const int np = uydaiChoosePlan(p, pl.uydaiPlan, "Hidden Oasis: which plan card instead?");
                if (np > 0) {
                    monExhaust(p, card);
                    pl.uydaiPlan = int8_t(np);
                    monEvent(p, card, pn(p) + " swaps their plan card (" + monName(card) + ").", msys);
                }
            }
        }
    }
    const int plan = pl.uydaiPlan;
    pl.uydaiPlan = 0;
    uyEvent(E, p, "Prescience", pn(p) + " reveals their plan: " + uydaiPlanName(plan) + " (Prescience).");
    if (!uydaiPlanAble(p, plan)) {
        say(p, std::string("Their plan can't be carried out now - nothing happens (") + uydaiPlanName(plan) + ").");
        return;
    }
    std::vector<Option> o{{1, std::string("Accept: ") + uydaiPlanName(plan), "Gain 1 path token; your action this turn is this one."},
                          {0, "Refuse", pl.pathTokens > 0 ? "Lose 1 path token." : "You have no path token to lose."}};
    curValue_ = plan;
    const int c = fpick(p, Ab::UydaiAccept, std::string("Prescience: follow your plan - ") + uydaiPlanName(plan) + "?", o,
                        "You have " + tokensWord(pl.pathTokens) + ".");
    curValue_ = 0;
    if (c == 1) {
        pl.uydaiMust = int8_t(plan);
        gainPath(p, 1);
        uyEvent(E, p, "Prescience", pn(p) + " follows the path: " + uydaiPlanName(plan) + " - " + tokensWord(pl.pathTokens) + " (Prescience).");
    } else {
        if (pl.pathTokens > 0) pl.pathTokens = uint8_t(pl.pathTokens - 1);
        uyEvent(E, p, "Prescience", pn(p) + " refuses the path - " + tokensWord(pl.pathTokens) + " (Prescience).");
    }
}

// the turn's first action must be the accepted plan's kind (free options stay: they aren't actions)
void Rules::uydaiFilter(int p, std::vector<Option>& opts) {
    Player& pl = G.players[size_t(p)];
    if (pl.uydaiMust <= 0) return;
    const int plan = pl.uydaiMust;
    auto isFree = [](int id) { return id == 98 || (id >= 600 && id < 1000); };
    auto fits = [&](int id) {
        switch (plan) {
            case 1: return id == 0;
            case 2: return id >= 1000;
            case 3: return id >= 10 && id < 18;
            case 4: return id == 99;
            default: return true;
        }
    };
    bool any = false;
    for (const Option& o : opts) any = any || (o.enabled && fits(o.id));
    if (!any) {  // (nothing of that kind left - e.g. backed out of the only one: the plan lapses)
        pl.uydaiMust = 0;
        return;
    }
    opts.erase(std::remove_if(opts.begin(), opts.end(), [&](const Option& o) { return !fits(o.id) && !isFree(o.id); }), opts.end());
}

// ------------------------------------------------------------------ the end of their turn
void Rules::uydaiTurnEnd(int p) {
    // Harvest: the controller of Uikos, when they pass
    const int uk = uikosPlanet(G);
    if (uk >= 0 && G.planets[size_t(uk)].owner == p && G.players[size_t(p)].passed && G.uikosHarvest > 0 &&
        !G.planets[size_t(uk)].abilityExhausted) {
        Player& pl = G.players[size_t(p)];
        const int room = commodityCap(G, pl) - pl.commodities;
        if (room > 0) {
            const int k = std::min<int>(room, G.uikosHarvest);
            curValue_ = G.uikosHarvest;
            const bool use = fyes(p, Ab::UydaiHarvest, "Harvest (Uikos): exhaust it to gain the " + std::to_string(G.uikosHarvest) + " commodities on it?",
                                  std::string(legendaryText(G.planets[size_t(uk)].def)) + " (You have room for " + std::to_string(room) + ".)");
            curValue_ = 0;
            if (use) {
                G.planets[size_t(uk)].abilityExhausted = true;
                const int before = pl.commodities;
                pl.commodities = int8_t(pl.commodities + k);
                G.uikosHarvest = 0;  // (all of them leave the card - those past the commodity value go back to the supply)
                commodityGained(p, before);
                uyEvent(E, p, "Harvest", pn(p) + " gains " + std::to_string(k) + " commodities from Uikos (Harvest).", G.planets[size_t(uk)].system);
            }
        }
    }
    if (!brUydai(G, p)) return;
    Player& pl = G.players[size_t(p)];
    pl.uydaiMust = 0;
    // The Starlit Path
    if (pl.pathTokens >= 5) {
        std::vector<Option> o;
        for (int c = 0; c < kStrategyCards; ++c) {
            if (c == 0 || pl.strategy > 0 || scepterCovers(p))  // (fixes 59: the Scepter of Emelpar pays the token)
                o.push_back({c, "5 path tokens: " + std::string(strategyName(c)) + " secondary",
                             std::string(c == 0 ? "" : pl.strategy > 0 ? "Spending a strategy token. " : "The Scepter of Emelpar pays the token. ") +
                                 strategySecondary(c)});
            if (pl.pathTokens >= 8 && c != 0)
                o.push_back({100 + c, "8 path tokens: " + std::string(strategyName(c)) + " secondary, no token", strategySecondary(c)});
        }
        if (!o.empty()) {
            o.push_back({-1, "Don't", ""});
            const int c = fpick(p, Ab::UydaiStarlit, "The Starlit Path: spend path tokens to resolve a strategy card's secondary ability?", o,
                                "You have " + tokensWord(pl.pathTokens) + ": 5 to resolve a secondary ability (with its strategy token), 8 to "
                                "resolve it without one.");
            if (c >= 0) {
                const int card = c % 100, cost = c >= 100 ? 8 : 5;
                pl.pathTokens = uint8_t(pl.pathTokens - cost);
                uyEvent(E, p, "The Starlit Path", pn(p) + " spends " + std::to_string(cost) + " path tokens for the " + strategyName(card) +
                                                      " secondary (The Starlit Path).");
                const bool prevForced = forcedSecondary_, prevGrace = graceFree_;
                forcedSecondary_ = true;
                graceFree_ = c >= 100;
                secondaryAbility(p, card);
                forcedSecondary_ = prevForced;
                graceFree_ = prevGrace;
            }
        }
    }
    // Death Commandos: those on the card come back onto legendary planets they control
    if (pl.infantryOnCard > 0 && !std::strcmp(unitDef(G, p, UnitType::Infantry).key, "death_commandos3")) {
        std::vector<Option> o;
        for (int x : controlledPlanets(G, p))
            if (isLegendaryPlanet(G, x) && !G.planets[size_t(x)].destroyed && !isDMZ(G, x))
                o.push_back({x, planetName(x), std::to_string(G.planets[size_t(x)].units[size_t(p)].count(UnitType::Infantry)) + " infantry there", true,
                             G.planets[size_t(x)].system});
        if (!o.empty()) {
            const int n = pl.infantryOnCard;
            pl.infantryOnCard = 0;
            for (int k = 0; k < n; ++k) {
                const int x = o.size() == 1 ? o[0].id
                                            : fpick(p, Ab::UydaiDeathPlace, "Death Commandos (" + std::to_string(k + 1) + " of " + std::to_string(n) +
                                                                                ") come back: onto which legendary planet?",
                                                    o, "", false, true);
                addUnits(p, UnitType::Infantry, 1, G.planets[size_t(x)].system, x);
            }
            uyEvent(E, p, "Death Commandos", std::to_string(n) + " of " + pn(p) + "'s Death Commandos return to the battle (Death Commandos).");
        }
    }
    // Prescience: the next plan, face down (only they know it)
    if (!pl.passed && !pl.eliminated) {
        const int np = uydaiChoosePlan(p, 0, "Prescience: place which plan card face down for your next turn?");
        if (np > 0) {
            pl.uydaiPlan = int8_t(np);
            uyEvent(E, p, "Prescience", pn(p) + " places a plan card face down on their faction sheet (Prescience).");
        }
    }
}

// ------------------------------------------------------------------ Narrow Way
// "spend 1 path token to redistribute 1 of your command tokens and move 2 of your infantry on the game board onto a planet you
// control" - dest >= 0: that planet (an invasion of it)
bool Rules::uydaiNarrow(int p, int dest) {
    Player& pl = G.players[size_t(p)];
    if (!brUydai(G, p) || pl.pathTokens <= 0) return false;
    if (dest < 0) {
        std::vector<Option> o;
        for (int x : controlledPlanets(G, p))
            if (!G.planets[size_t(x)].destroyed)
                o.push_back({x, planetName(x), std::to_string(G.planets[size_t(x)].units[size_t(p)].groundForces()) + " ground forces there", true,
                             G.planets[size_t(x)].system});
        if (o.empty()) return false;
        o.push_back({-1, "Cancel", ""});
        dest = fpick(p, Ab::UydaiNarrowDest, "Narrow Way: move up to 2 of your infantry onto which planet you control?", o, "", false, true);
        if (dest < 0) return false;
    }
    pl.pathTokens = uint8_t(pl.pathTokens - 1);
    uyEvent(E, p, "Narrow Way", pn(p) + " spends a path token (Narrow Way) - " + tokensWord(pl.pathTokens) + " left.", G.planets[size_t(dest)].system);
    redistributeOne(p, Tag::TokenRedistribute, "Narrow Way");
    int moved = 0;
    for (int k = 0; k < 2; ++k) {
        std::vector<Option> o;
        for (size_t x = 0; x < G.planets.size(); ++x)
            if (int(x) != dest && G.planets[x].units[size_t(p)].count(UnitType::Infantry) > 0)
                o.push_back({int(x), planetName(int(x)), std::to_string(G.planets[x].units[size_t(p)].count(UnitType::Infantry)) + " infantry", true,
                             G.planets[x].system});
        for (size_t s = 0; s < G.systems.size(); ++s)
            if (G.systems[s].space[size_t(p)].count(UnitType::Infantry) > 0)
                o.push_back({10000 + int(s), "Space: " + sysName(int(s)), std::to_string(G.systems[s].space[size_t(p)].count(UnitType::Infantry)) +
                                                                            " infantry aboard ships",
                             true, int(s)});
        if (o.empty()) break;
        o.push_back({-1, "No more", ""});
        const int from = fpick(p, Ab::UydaiNarrowFrom, "Narrow Way: move an infantry (" + std::to_string(k + 1) + " of 2) to " + planetName(dest) + " from where?",
                               o, "", false, true);
        if (from < 0) break;
        Force& f = from >= 10000 ? G.systems[size_t(from - 10000)].space[size_t(p)] : G.planets[size_t(from)].units[size_t(p)];
        f.remove(UnitType::Infantry, 1, true);
        G.planets[size_t(dest)].units[size_t(p)].add(UnitType::Infantry, 1);
        ++moved;
    }
    if (moved) uyEvent(E, p, "Narrow Way", pn(p) + " moves " + std::to_string(moved) + " infantry onto " + planetName(dest) + " (Narrow Way).",
                       G.planets[size_t(dest)].system);
    return true;
}

// an invasion of their planet, before the ground combat (brCombatStart)
void Rules::uydaiInvaded(int def, int att, int planet) {
    if (!brUydai(G, def) || G.players[size_t(def)].pathTokens <= 0 || planet < 0 || G.planets[size_t(planet)].owner != def) return;
    bool any = false;
    for (size_t x = 0; x < G.planets.size() && !any; ++x) any = int(x) != planet && G.planets[x].units[size_t(def)].count(UnitType::Infantry) > 0;
    for (size_t s = 0; s < G.systems.size() && !any; ++s) any = G.systems[s].space[size_t(def)].count(UnitType::Infantry) > 0;
    if (!any) return;
    curFor_ = att;
    curValue_ = planet;
    const bool use = fyes(def, Ab::UydaiNarrow, "Narrow Way: spend a path token to move 2 of your infantry onto " + planetName(planet) + " before the fight?",
                          "You also redistribute 1 of your command tokens. You have " + tokensWord(G.players[size_t(def)].pathTokens) + ".");
    curFor_ = -1;
    curValue_ = 0;
    if (use) uydaiNarrow(def, planet);
}

// ------------------------------------------------------------------ the free options on their turn: Narrow Way, Reides Lupaat, Messiah Protocols
void Rules::uydaiFreeOptions(int p, std::vector<Option>& o) {
    if (!brUydai(G, p) && !commanderUsable(G, p, "uydai")) return;
    const Player& pl = G.players[size_t(p)];
    if (brUydai(G, p) && pl.pathTokens > 0)
        o.push_back({680, "Narrow Way", "Spend 1 path token: redistribute 1 command token and move 2 of your infantry onto a planet you control. "
                                        "Doesn't use your action."});
    if (commanderUsable(G, p, "uydai") && pl.lupaatTurn != int32_t(G.turnCount))
        o.push_back({681, "Reides Lupaat (commander)", "Look at the top card of a deck; 1 trade good or commodity puts it on the bottom. "
                                                       "Doesn't use your action."});
    if (brUydai(G, p) && techReady(p, "dsuydag") && unitsForPlacement(G, p, UnitType::Infantry) > 0 && spendable(G, p, true) > 0 &&
        !controlledPlanets(G, p).empty())
        o.push_back({682, "Messiah Protocols", "Exhaust it: spend influence to place 1 infantry on that many different planets you control. "
                                               "Doesn't use your action."});
}

bool Rules::uydaiFreeAction(int p, int id) {
    Player& pl = G.players[size_t(p)];
    if (id == 680) return uydaiNarrow(p, -1);
    if (id == 681) {
        if (!commanderUsable(G, p, "uydai") || pl.lupaatTurn == int32_t(G.turnCount)) return false;
        std::vector<Option> o;
        if (!G.actionDeck.empty()) o.push_back({0, "Action card deck", ""});
        if (!G.agendaDeck.empty()) o.push_back({1, "Agenda deck", ""});
        for (int t = 0; t < 4; ++t)
            if (!G.exploreDeck[size_t(t)].empty()) o.push_back({2 + t, std::string(exploreTypeName(ExploreType(t))) + " exploration deck", ""});
        if (!G.relicDeck.empty()) o.push_back({6, "Relic deck", ""});
        if (o.empty()) return false;
        o.push_back({-1, "Cancel", ""});
        const int d = fpick(p, Ab::UydaiLupaatDeck, "Reides Lupaat: look at the top card of which deck?", o);
        if (d < 0) return false;
        pl.lupaatTurn = int32_t(G.turnCount);
        std::vector<int16_t>& deck = d == 0 ? G.actionDeck : d == 1 ? G.agendaDeck : d == 6 ? G.relicDeck : G.exploreDeck[size_t(d - 2)];
        const int top = deck.back();
        E.revealed();
        const std::string name = d == 0 ? kActionCards[top].name : d == 1 ? kAgendas[top].name : d == 6 ? kRelics[top].name : kExploreCards[top].name;
        const std::string deckName = d == 0 ? "action card" : d == 1 ? "agenda" : d == 6 ? "relic" : std::string(exploreTypeName(ExploreType(d - 2))) + " exploration";
        uyEvent(E, p, "Reides Lupaat", pn(p) + " looks at the top card of the " + deckName + " deck (Reides Lupaat).");
        std::vector<Option> b;
        if (pl.tradeGoods > 0) b.push_back({1, "Put it on the bottom: 1 trade good", ""});
        if (pl.commodities > 0) b.push_back({2, "Put it on the bottom: 1 commodity", ""});
        b.push_back({0, "Leave it on top", ""});
        const int prevA = curAgenda_;
        if (d == 1) curAgenda_ = top;
        curValue_ = top * 10 + d;
        const int c = b.size() == 1 ? 0 : fpick(p, Ab::UydaiLupaatBottom, "Reides Lupaat: the top card is " + name + ". Put it on the bottom?", b);
        curValue_ = 0;
        curAgenda_ = prevA;
        if (c > 0) {
            if (c == 1) pl.tradeGoods = int8_t(pl.tradeGoods - 1);
            else pl.commodities = int8_t(pl.commodities - 1);
            deck.pop_back();
            deck.insert(deck.begin(), int16_t(top));
            uyEvent(E, p, "Reides Lupaat", pn(p) + " puts it on the bottom of the deck (Reides Lupaat).");
        }
        return true;
    }
    if (id == 682) {
        if (!techReady(p, "dsuydag")) return false;
        const int avail = unitsForPlacement(G, p, UnitType::Infantry);
        const int inf = spendable(G, p, true);
        std::vector<Option> o;
        for (int x : controlledPlanets(G, p))
            if (!G.planets[size_t(x)].destroyed)
                o.push_back({x, planetName(x), std::to_string(G.planets[size_t(x)].units[size_t(p)].groundForces()) + " ground forces there", true,
                             G.planets[size_t(x)].system});
        const int most = std::min({avail, inf, int(o.size())});
        if (most <= 0) return false;
        std::vector<int> picks = fpickMany(p, Ab::UydaiMessiah, "Messiah Protocols: 1 infantry on each of which planets? (1 influence each)", o, 0, most,
                                           "Up to " + std::to_string(most) + ".", true);
        if (picks.empty()) return false;
        if (!pay(p, int(picks.size()), true, "Messiah Protocols", true)) return false;
        exhaustTech(p, "dsuydag");
        for (int x : picks) addUnits(p, UnitType::Infantry, 1, G.planets[size_t(x)].system, x);
        uyEvent(E, p, "Messiah Protocols", pn(p) + " places " + std::to_string(picks.size()) + " infantry on their planets (Messiah Protocols).");
        return true;
    }
    return false;
}

// ------------------------------------------------------------------ Garstil (agent): "When a player draws a card"
// the offer to another player's draw: Yes / No - and for a person "No, and don't ask again this round" (the Blue Reverie debug pass)
bool Rules::garstilOffer(int k, const std::string& prompt) {
    if (!G.players[size_t(k)].human) return fyes(k, Ab::UydaiGarstil, prompt, leaderText(findLeader("uydaiagent")));
    if (mutedFor_ >= 0 && k != mutedFor_) return false;
    const int c = fpick(k, Ab::UydaiGarstil, prompt,
                        {{1, "Yes", ""}, {0, "No", ""}, {2, "No, and don't ask again this round", "You'll be asked again next round."}},
                        leaderText(findLeader("uydaiagent")));
    if (c == 2) garstilQuiet_[k] = int16_t(G.round);
    return c == 1;
}
// kind: 1 secret objective, 2-5 exploration (cultural, hazardous, industrial, frontier), 6 relic; deck = the corresponding deck (top = back)
int Rules::garstil(int q, int kind, std::vector<int16_t>& deck, int card) {
    if (!brOn() || G.phase == Phase::Setup || q < 0 || q >= G.numPlayers || card < 0 || deck.empty()) return card;
    int k = -1;
    for (int u = 0; u < G.numPlayers && k < 0; ++u)
        if (!G.players[size_t(u)].eliminated && canUseAgent(u, "uydai")) k = u;
    if (k < 0) return card;
    const bool open = kind >= 2;  // (exploration cards and relics are shown when drawn; action cards and secret objectives aren't)
    const std::string name = kind == 1 ? kObjectives[card].name : kind == 6 ? kRelics[card].name : kExploreCards[card].name;
    if (k != q) {
        if (garstilQuiet_[k] == G.round) return card;
        curFor_ = q;
        curValue_ = kind * 1000 + (open ? card : 999);
        const bool offer = garstilOffer(k, "Garstil: allow " + pn(q) + " to put the " + kDeckName[kind] + (open ? " " + name : "") +
                                               " they drew on the bottom and draw another? (You gain 1 commodity.)");
        curFor_ = -1;
        curValue_ = 0;
        if (!offer) return card;
        spendAgent(k, "uydai");
        Player& u = G.players[size_t(k)];
        if (u.commodities < commodityCap(G, u)) {
            const int before = u.commodities;
            u.commodities = int8_t(u.commodities + 1);
            commodityGained(k, before);
        }
        agentUsedFor(k, q);
        uyEvent(E, k, "Garstil", pn(k) + " offers " + pn(q) + " another " + kDeckName[kind] + " (Garstil).");
    }
    curFor_ = k;
    curValue_ = kind * 1000 + card;
    const int c = fpick(q, Ab::UydaiGarstilSwap, "Garstil: put " + name + " on the bottom of the deck and draw another?",
                        {{card, "Put it back and draw another", name}, {-1, "Keep it", ""}});
    curFor_ = -1;
    curValue_ = 0;
    if (k == q) {
        if (c < 0) return card;
        spendAgent(k, "uydai");
    }
    if (c < 0) return card;
    deck.insert(deck.begin(), int16_t(card));
    const int next = deck.back();
    deck.pop_back();
    E.revealed();
    uyEvent(E, q, "Garstil", pn(q) + " puts the " + kDeckName[kind] + (open ? " " + name : "") + " on the bottom and draws another (Garstil).");
    return next;
}

// ... the action cards just drawn (the last n of the hand): one of them
void Rules::garstilHand(int q, int n) {
    if (!brOn() || G.phase == Phase::Setup || n <= 0 || G.actionDeck.empty()) return;
    int k = -1;
    for (int u = 0; u < G.numPlayers && k < 0; ++u)
        if (!G.players[size_t(u)].eliminated && canUseAgent(u, "uydai")) k = u;
    if (k < 0) return;
    Player& pl = G.players[size_t(q)];
    if (k != q) {
        if (garstilQuiet_[k] == G.round) return;
        curFor_ = q;
        curValue_ = 999;
        const bool offer = garstilOffer(k, "Garstil: allow " + pn(q) + " to put an action card they drew on the bottom and draw another? "
                                           "(You gain 1 commodity.)");
        curFor_ = -1;
        curValue_ = 0;
        if (!offer) return;
        spendAgent(k, "uydai");
        Player& u = G.players[size_t(k)];
        if (u.commodities < commodityCap(G, u)) {
            const int before = u.commodities;
            u.commodities = int8_t(u.commodities + 1);
            commodityGained(k, before);
        }
        agentUsedFor(k, q);
        uyEvent(E, k, "Garstil", pn(k) + " offers " + pn(q) + " another action card (Garstil).");
    }
    std::vector<Option> o;
    const size_t from = pl.actionCards.size() - size_t(std::min<int>(n, int(pl.actionCards.size())));
    for (size_t i = from; i < pl.actionCards.size(); ++i) o.push_back({int(i), kActionCards[pl.actionCards[i]].name, actionCardText(pl.actionCards[i])});
    o.push_back({-1, "Keep them", ""});
    curFor_ = k;
    curValue_ = 0;
    const int c = fpick(q, Ab::UydaiGarstilSwap, "Garstil: put one of the action cards you drew on the bottom of the deck and draw another?", o);
    curFor_ = -1;
    if (c < 0) return;
    if (k == q) spendAgent(k, "uydai");
    const int16_t card = pl.actionCards[size_t(c)];
    pl.actionCards[size_t(c)] = G.actionDeck.back();
    G.actionDeck.pop_back();
    G.actionDeck.insert(G.actionDeck.begin(), card);
    E.revealed();
    uyEvent(E, q, "Garstil", pn(q) + " puts an action card on the bottom and draws another (Garstil).");
}

// ------------------------------------------------------------------ after a system is activated: Navigation Relays, Londor II
void Rules::uydaiActivated(int p, int sys) {
    if (!brUydai(G, p)) return;
    // the ships a command token holds that could get there
    auto lockedGain = [&]() {
        for (size_t s = 0; s < G.systems.size(); ++s) {
            if (int(s) == sys || !G.systems[s].hasToken(p)) continue;
            const Force& f = G.systems[s].space[size_t(p)];
            for (int t : kShipIdx)
                if (f.n[t] && t != int(UnitType::Fighter) && shipReach(G, p, int(s), sys, UnitType(t), moveBoost(G, p) ? 1 : 0).ok) return true;
        }
        return false;
    };
    if (techReady(p, "dsuydab") && !G.fx.dominusOrb && lockedGain()) {
        curValue_ = sys;
        const bool use = fyes(p, Ab::UydaiRelays, "Exhaust Navigation Relays?", "This tactical action your ships (and what they carry) may move out "
                                                                                "of systems that contain your command tokens.");
        curValue_ = 0;
        if (use) {
            exhaustTech(p, "dsuydab");
            G.fx.dominusOrb = true;
            G.fx.uydaiRelays = int8_t(p);
            uyEvent(E, p, "Navigation Relays", pn(p) + " opens the Navigation Relays: ships may leave systems with their command tokens (Navigation Relays).", sys);
        }
    }
    // Londor II: "After you activate a non-home system"
    if (!heroUnlocked(G, p) || G.systems[size_t(sys)].home >= 0 || G.fx.conduit) return;
    int gain = 0;  // non-fighter ships that can't reach it now but could from an adjacent system (no command token holding them)
    for (size_t s = 0; s < G.systems.size(); ++s) {
        if (int(s) == sys || (G.systems[s].hasToken(p) && !G.fx.dominusOrb)) continue;
        const Force& f = G.systems[s].space[size_t(p)];
        for (int t : kShipIdx)
            if (f.n[t] && t != int(UnitType::Fighter) && moveValue(G, p, int(s), UnitType(t)) > 0 &&
                !shipReach(G, p, int(s), sys, UnitType(t), moveBoost(G, p) ? 1 : 0).ok)
                gain += f.n[t];
    }
    if (gain <= 0) return;
    curValue_ = sys * 100 + std::min(99, gain);
    const bool use = fyes(p, Ab::UydaiHero, "Londor II: purge your hero - every one of your units counts as adjacent to " + sysName(sys) + " this tactical action?",
                          leaderText(findLeader("uydaihero")));
    curValue_ = 0;
    if (!use) return;
    G.fx.conduit = true;
    G.fx.londor = int8_t(p);
    const int i = leaderIndex(G, p, kHero);
    Event e;
    e.kind = EventKind::Leader;
    e.player = int8_t(p);
    e.card = int16_t(i >= 0 ? G.players[size_t(p)].leaders[size_t(i)].leader : 0);
    e.label = "hero";
    e.text = pn(p) + " opens the Obsidian Gate (Londor II, Pathfinder): every unit of theirs is adjacent to " + sysName(sys) + ".";
    E.emit(e);
    purgeHero(p);
}

// ------------------------------------------------------------------ Desert Sage: after the rolls of each round of combat in its system
void Rules::uydaiSage(int att, int def, int sys, RollResult& rA, RollResult& rD) {
    for (int i = 0; i < 2; ++i) {
        const int side = i == 0 ? att : def, opp = i == 0 ? def : att;
        if (side < 0 || side >= G.numPlayers || !brUydai(G, side) || !flagshipAbility(G, side, "uydai") || !flagshipIn(G, side, sys)) continue;
        RollResult& mine = i == 0 ? rA : rD;
        RollResult& theirs = i == 0 ? rD : rA;
        std::vector<Option> o;
        for (size_t d = 0; d < mine.dice.size() && d < mine.need.size(); ++d)
            if (mine.dice[d] < mine.need[d])
                o.push_back({int(d), "Reroll your " + std::string(d < mine.unit.size() ? unitTypeName(UnitType(mine.unit[d])) : "unit") + "'s die (" +
                                         std::to_string(mine.dice[d]) + ")",
                             "It needed " + std::to_string(mine.need[d]) + "."});
        for (size_t d = 0; d < theirs.dice.size() && d < theirs.need.size(); ++d)
            if (theirs.dice[d] >= theirs.need[d])
                o.push_back({100 + int(d), "Make " + pn(opp) + " reroll a hit (" + std::to_string(theirs.dice[d]) + ")",
                             std::string(d < theirs.unit.size() ? unitTypeName(UnitType(theirs.unit[d])) : "unit") + ", needed " + std::to_string(theirs.need[d]) + "."});
        if (o.empty()) continue;
        o.push_back({-1, "Don't", ""});
        curFor_ = opp;
        curValue_ = sys;
        const int c = fpick(side, Ab::UydaiSage, "Desert Sage: reroll 1 of your dice, or make " + pn(opp) + " reroll 1 of theirs?", o,
                            "Once each round of combat in this system.");
        curFor_ = -1;
        curValue_ = 0;
        if (c < 0) continue;
        RollResult& r = c >= 100 ? theirs : mine;
        r.dice[size_t(c % 100)] = int8_t(E.rng().d10());
        recount(r);
        reportRoll(c >= 100 ? opp : side, sys, "Desert Sage reroll", r);
        uyEvent(E, side, "Desert Sage", pn(side) + "'s Desert Sage " + (c >= 100 ? "makes " + pn(opp) + " reroll a die" : std::string("rerolls a die")) + " (Desert Sage).", sys);
    }
}

// Fulgurite (mech): +1 for each round of this combat already resolved (brCombatRoundStart, ground combat)
void Rules::uydaiRoundMods(int att, int def, int round, RollMods* mods) {
    if (!mods || round <= 1 || !mechAbilities(G)) return;
    for (int i = 0; i < 2; ++i) {
        const int side = i == 0 ? att : def;
        if (side < 0 || side >= G.numPlayers || !brUydai(G, side) || std::strcmp(unitDef(G, side, UnitType::Mech).key, "uydai_mech") != 0) continue;
        mods[i].perType[int(UnitType::Mech)] += round - 1;
    }
}

// ------------------------------------------------------------------ Death Commandos: "After this unit is destroyed, roll 1 die"
bool Rules::uydaiCommandosDied(int p, int k, int sys, int planet) {
    if (!brUydai(G, p) || k <= 0 || std::strcmp(unitDef(G, p, UnitType::Infantry).key, "death_commandos3") != 0) return false;
    RollResult r;
    for (int i = 0; i < k; ++i) {
        r.dice.push_back(int8_t(E.rng().d10()));
        r.need.push_back(6);
        r.unit.push_back(int8_t(UnitType::Infantry));
    }
    recount(r);
    reportRoll(p, sys, "Death Commandos (6+ on the card; otherwise 1 infantry on the planet is destroyed)", r);
    Player& pl = G.players[size_t(p)];
    pl.infantryOnCard = int8_t(std::min(120, pl.infantryOnCard + r.hits));
    int misses = k - r.hits;
    while (misses-- > 0 && planet >= 0) {
        std::vector<Option> o;
        for (int q = 0; q < kSides; ++q)
            if (q != p && G.planets[size_t(planet)].units[size_t(q)].count(UnitType::Infantry) > 0)
                o.push_back({q, q == kNeutral ? std::string("Neutral") : pn(q),
                             std::to_string(G.planets[size_t(planet)].units[size_t(q)].count(UnitType::Infantry)) + " infantry there"});
        if (o.empty()) break;
        o.push_back({-1, "None", ""});
        curValue_ = planet;
        const int q = fpick(p, Ab::UydaiDeathKill, "Death Commandos: destroy 1 infantry on " + planetName(planet) + "?", o);
        curValue_ = 0;
        if (q < 0) break;
        uyEvent(E, p, "Death Commandos", pn(p) + "'s Death Commandos take 1 of " + (q == kNeutral ? std::string("the neutral") : pn(q) + "'s") +
                                             " infantry with them (Death Commandos).",
                sys);
        destroyUnits(q, UnitType::Infantry, 1, sys, planet, p, "Death Commandos");
    }
    return true;
}
bool Rules::uydaiDeathWait(int p) const {
    return brUydai(G, p) && !std::strcmp(unitDef(G, p, UnitType::Infantry).key, "death_commandos3");
}

// ------------------------------------------------------------------ Eerie Predictions: the start of the status phase
void Rules::uydaiStatusStart() {
    const int u = playerOfFaction(G, "uydai");
    if (u < 0 || !brUydai(G, u)) return;
    for (int q : initiativeOrder(G)) {
        if (q == u || G.players[size_t(q)].eliminated || !holdsNote(G, q, u, kNoteFaction)) continue;
        std::vector<Option> o;
        auto add = [&](int id, const std::vector<int16_t>& deck, const std::string& name) {
            if (!deck.empty()) o.push_back({id, name, ""});
        };
        add(0, G.actionDeck, "Action card deck");
        add(1, G.agendaDeck, "Agenda deck");
        add(2, G.secretDeck, "Secret objective deck");
        add(3, G.stage1Deck, "Stage I objective deck");
        add(4, G.stage2Deck, "Stage II objective deck");
        for (int t = 0; t < 4; ++t) add(5 + t, G.exploreDeck[size_t(t)], std::string(exploreTypeName(ExploreType(t))) + " exploration deck");
        add(9, G.relicDeck, "Relic deck");
        if (o.empty()) continue;
        o.push_back({-1, "Not now", ""});
        curFor_ = u;
        const int d = fpick(q, Ab::UydaiEerie, "Eerie Predictions: look at the top card of which deck?", o,
                            factionNoteText(G.players[size_t(u)].faction, kNoteFaction));
        curFor_ = -1;
        if (d < 0) continue;
        std::vector<int16_t>& deck = d == 0 ? G.actionDeck : d == 1 ? G.agendaDeck : d == 2 ? G.secretDeck : d == 3 ? G.stage1Deck : d == 4 ? G.stage2Deck
                                     : d == 9 ? G.relicDeck : G.exploreDeck[size_t(d - 5)];
        const int top = deck.back();
        E.revealed();
        const std::string name = d == 0 ? kActionCards[top].name : d == 1 ? kAgendas[top].name : d <= 4 ? kObjectives[top].name : d == 9 ? kRelics[top].name
                                                                                                                                      : kExploreCards[top].name;
        const int prevA = curAgenda_;
        if (d == 1) curAgenda_ = top;
        curValue_ = top * 100 + d;
        const int c = fpick(q, Ab::UydaiEerieTop, "Eerie Predictions: the top card is " + name + ". Leave it on top or put it on the bottom?",
                            {{1, "Leave it on top", ""}, {0, "Put it on the bottom", ""}});
        curValue_ = 0;
        curAgenda_ = prevA;
        if (c == 0) {
            deck.pop_back();
            deck.insert(deck.begin(), int16_t(top));
        }
        uyEvent(E, q, "Eerie Predictions", pn(q) + " looks at the top card of a deck" + (c == 0 ? " and puts it on the bottom" : "") +
                                               "; the note goes back to " + pn(u) + " (Eerie Predictions).");
        returnNote(q, makeNote(u, kNoteFaction));
    }
}

}  // namespace ti
