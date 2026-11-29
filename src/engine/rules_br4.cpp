// Blue Reverie (0.87.0, TacticBlue's homebrew - module kModBlueReverie): the Qhet Republic. The cards' exact wording (owner
// 2026-11-21: AsyncTI4's data, blue_reverie.json). My readings Q1-Q14 went to the owner 2026-11-24 21:06 CST (RULES-CHECK.txt); built
// with them until he answers:
//   Data Recovery      "Once per action, after 1 or more of your units is destroyed, you may place 1 of the active player's control
//                      tokens on your faction sheet." (Player::qhetTokens; Q1: not when the Qhet are the active player - their own
//                      token would do nothing; any player's action; destroyed, not removed) - qhetUnitsLost from destroyUnits
//   Black Ops          "After you win a combat as the attacker: You may remove 3 of your opponent's control tokens from your faction
//                      sheet to gain 1 command token, draw 2 action cards, or draw 1 secret objective." (qhetWonCombat)
//   Tempest Squads     "While you are the active player, 2 infantry in the active system do not count against your ships' capacity."
//                      (query tempestSquadsFree, in overflowOf: the move's capacity check, the fleet check after it)
//   Commando I / II    "Units cannot use SPACE CANNON against this unit." (cannonDefense) II: "After this unit is destroyed, place the
//                      unit on this card. At the start of your turn, place each unit that is on this card on planets that contain
//                      your space docks." (infantryDestroyed: no roll; qhetCommandosBack at the start of their turn)
//   Battlecruiser II   "If the active system contains another player's units, this unit may move through systems that contain ships
//                      controlled by different other players." (query battlecruiserPass - Q5: not past the ships of the players
//                      whose units are in the active system)
//   Basilisk (mech)    "After you gain control of this planet, you may produce up to 2 infantry on this planet." (qhetControl from
//                      setControl; Q6: each Basilisk there; the usual cost, 1 for up to 2)
//   Khage (flagship)   "Hits produced by this ship cannot be canceled." (qhetUncancellable: assigned first, without SUSTAIN DAMAGE or
//                      cards that cancel hits; Planetary Shield still stops its BOMBARDMENT)
//   Alloy Shipments    "At the start of a round of combat: Choose up to 3 of your units; during this round of combat, hits those units
//                      produce cannot be canceled. After this round of combat, return this card to the Qhet player." (qhetRoundStart /
//                      qhetCombatRoundEnd)
//   Zhroth Khuvad      "After a system is activated: You may exhaust this card to allow the active player to gain 1 non-faction unit
//   (agent)            upgrade technology until the end of this tactical action. At the end of this tactical action, they must return
//                      that card to their technology deck." (qhetActivated; TacticalEffects::khuvad*, back in brEndTactical; the active
//                      player picks it; sellable in Negotiations)
//   Ghaist Asmora      "After you perform an action: If you won a combat during that action, you may perform an additional action."
//   (commander)        Unlock: "Win 2 combats in 1 turn." (Player::qhetWonAction, Game::actionSeq; qhetAsmora in the action phase's
//                      extra-action loop; Q10: any player's turn counts for the unlock)
//   Tvor Khage (hero)  Logistical Supremacy - War Unbound: "ACTION: Place this card near the game board; until the end of this game round,
//                      when you win a combat, if your opponent has a control token on your faction sheet, remove 1 of your command
//                      tokens from the active system, if able. At the end of this game round, purge this card." (qhetAction,
//                      qhetWonCombat, qhetRoundEnd)
//   Duranium Outfitting (breakthrough) "At the start of ground combat, choose 1 of your plastic-piece infantry participating in that
//                      combat; that plastic-piece unit gains SUSTAIN DAMAGE until the end of that combat." (Game::qhetDur*; query
//                      duraniumSustainLeft - any 1 infantry: the game doesn't tell plastic from tokens)
#include <algorithm>
#include <cstring>

#include "engine/rules.h"

namespace ti {

namespace {
void qhEvent(Engine& E, int p, const std::string& name, const std::string& text, int sys = -1) {
    Event e;
    e.kind = EventKind::Ability;
    e.player = int8_t(p);
    e.label = name;
    e.text = text;
    if (text.find(name) == std::string::npos) {  // the ability's name in the line (feed, game log, simulator counts)
        e.text = text.size() && text.back() == '.' ? text.substr(0, text.size() - 1) : text;
        e.text += " (" + name + ").";
    }
    e.system = int16_t(sys);
    E.emit(e);
}
std::string tokensWord(int k) { return std::to_string(k) + (k == 1 ? " control token" : " control tokens"); }
}  // namespace

// ------------------------------------------------------------------ Data Recovery (destroyUnits: their units destroyed, not removed)
void Rules::qhetUnitsLost(int p) {
    if (removing_ || !brQhet(G, p) || G.phase != Phase::Action) return;
    const int a = G.activePlayer;
    if (a < 0 || a >= G.numPlayers || a == p || G.players[size_t(a)].eliminated) return;  // (Q1: not their own token)
    Player& pl = G.players[size_t(p)];
    if (pl.qhetRecover == G.actionSeq) return;  // once per action
    pl.qhetRecover = G.actionSeq;
    pl.qhetTokens[a] = uint8_t(std::min(250, pl.qhetTokens[a] + 1));
    qhEvent(E, p, "Data Recovery", pn(p) + " places 1 of " + pn(a) + "'s control tokens on their faction sheet - " + tokensWord(pl.qhetTokens[a]) +
                                       " of " + pn(a) + "'s now (Data Recovery).");
}

// ------------------------------------------------------------------ Commando II: back at the start of their turn
// "At the start of your turn, place each unit that is on this card on planets that contain your space docks." - one at a time, a planet
// each (as Unholy Abomination II); without a space dock on a planet they stay on the card
bool Rules::qhetCommandosBack(int p) {
    Player& pl = G.players[size_t(p)];
    if (pl.infantryOnCard <= 0 || std::strcmp(unitDef(G, p, UnitType::Infantry).key, "qhet_infantry2") != 0) return false;
    std::vector<Option> opts;
    for (int x : controlledPlanets(G, p))
        if (G.planets[size_t(x)].units[size_t(p)].count(UnitType::SpaceDock) > 0 && !isDMZ(G, x) && !G.planets[size_t(x)].destroyed)
            opts.push_back({x, planetName(x), std::to_string(G.planets[size_t(x)].units[size_t(p)].count(UnitType::Infantry)) + " infantry there", true,
                            G.planets[size_t(x)].system});
    if (opts.empty()) return true;  // (they wait on the card)
    const int n = pl.infantryOnCard;
    pl.infantryOnCard = 0;
    for (int k = 0; k < n; ++k) {
        const int x = opts.size() == 1 ? opts[0].id
                                       : fpick(p, Ab::InfantryReturn, "Commando II: your infantry come back (" + std::to_string(k + 1) + " of " + std::to_string(n) +
                                                                          "): on which planet with your space dock?",
                                               opts, "", false, true);
        addUnits(p, UnitType::Infantry, 1, G.planets[size_t(x)].system, x);
        if (opts.size() > 1 || k == n - 1)
            qhEvent(E, p, "Commando II", (opts.size() == 1 ? std::to_string(n) + " of " + pn(p) + "'s infantry return" : "1 of " + pn(p) + "'s infantry returns") +
                                             " to " + planetName(x) + " (Commando II).",
                    G.planets[size_t(x)].system);
    }
    return true;
}

// ------------------------------------------------------------------ Basilisk: "After you gain control of this planet, you may produce
// up to 2 infantry on this planet." (each Basilisk there - Q6; 1 resource pays for 2, as infantry always cost)
void Rules::qhetControl(int planet, int p) {
    if (planet < 0 || !brQhet(G, p) || G.phase == Phase::Setup || !mechAbilities(G)) return;
    const PlanetState& ps = G.planets[size_t(planet)];
    const int mechs = ps.units[size_t(p)].count(UnitType::Mech);
    for (int i = 0; i < mechs; ++i) {
        if (spendable(G, p, false) <= 0) break;
        std::vector<Option> o{{2, "2 infantry", "1 resource"}, {1, "1 infantry", "1 resource"}, {0, "Don't", ""}};
        curValue_ = planet;
        const int k = fpick(p, Ab::QhetBasilisk, std::string("Basilisk") + (mechs > 1 ? " (" + std::to_string(i + 1) + " of " + std::to_string(mechs) + ")" : "") +
                                                     ": produce up to 2 infantry on " + planetName(planet) + "?",
                            o, "After you gain control of this planet, you may produce up to 2 infantry on this planet.");
        curValue_ = 0;
        if (k <= 0) break;
        if (!pay(p, 1, false, "Basilisk", true)) break;
        addUnits(p, UnitType::Infantry, k, ps.system, planet);
        qhEvent(E, p, "Basilisk", pn(p) + "'s Basilisk produces " + std::to_string(k) + " infantry on " + planetName(planet) + " (Basilisk).", ps.system);
    }
}

// ------------------------------------------------------------------ combats won: Ghaist Asmora's marks, Tvor Khage, Black Ops
void Rules::qhetWonCombat(int winner, int loser, int sys) {
    if (winner < 0 || winner >= G.numPlayers) return;
    Player& w = G.players[size_t(winner)];
    w.qhetWonAction = G.actionSeq;  // ("if you won a combat during that action" - anyone with the commander, the Alliance too)
    if (!brQhet(G, winner)) return;
    if (w.qhetWinTurn != int32_t(G.turnCount)) {  // "Win 2 combats in 1 turn" (Q10: any player's turn)
        w.qhetWinTurn = G.turnCount;
        w.qhetWins = 0;
    }
    if (++w.qhetWins >= 2) w.qhetUnlock = true;
    if (loser < 0 || loser >= G.numPlayers) return;  // (neutral units: no control tokens)
    // Tvor Khage: "when you win a combat, if your opponent has a control token on your faction sheet, remove 1 of your command tokens from
    // the active system, if able" (before Black Ops spends them)
    if (w.qhetHeroRound == G.round && qhetTokensOf(G, winner, loser) > 0 && G.activeSystem >= 0 && G.systems[size_t(G.activeSystem)].hasToken(winner)) {
        G.systems[size_t(G.activeSystem)].tokens &= uint16_t(~(1u << winner));
        qhEvent(E, winner, "Tvor Khage", pn(winner) + " removes their command token from " + sysName(G.activeSystem) + " (Logistical Supremacy - War Unbound).",
                G.activeSystem);
    }
    // Black Ops: "After you win a combat as the attacker" (the active player: the space combat's attacker, the invader)
    if (winner != G.activePlayer || qhetTokensOf(G, winner, loser) < 3) return;
    std::vector<Option> o;
    if (reinforcementTokens(winner) > 0) o.push_back({1, "Gain 1 command token", ""});
    if (!G.actionDeck.empty() || !G.actionDiscard.empty()) o.push_back({2, "Draw 2 action cards", ""});
    if (!G.secretDeck.empty()) o.push_back({3, "Draw 1 secret objective", ""});
    if (o.empty()) return;
    o.push_back({0, "Don't", ""});
    curFor_ = loser;
    const int c = fpick(winner, Ab::QhetBlackOps, "Black Ops: remove 3 of " + pn(loser) + "'s control tokens from your faction sheet?", o,
                        "You hold " + tokensWord(qhetTokensOf(G, winner, loser)) + " of theirs (they go back to " + pn(loser) + ").");
    curFor_ = -1;
    if (c <= 0) return;
    w.qhetTokens[loser] = uint8_t(w.qhetTokens[loser] - 3);
    const std::string got = c == 1 ? "1 command token" : c == 2 ? "2 action cards" : "1 secret objective";
    qhEvent(E, winner, "Black Ops", pn(winner) + " returns 3 of " + pn(loser) + "'s control tokens and gains " + got + " (Black Ops).", sys);
    if (c == 1) gainTokens(winner, 1, false, "Black Ops: gain 1 command token.", "Black Ops: place your new command token");
    else if (c == 2) drawActionCards(winner, 2, "Black Ops");
    else drawSecret(winner);
}

// ------------------------------------------------------------------ Ghaist Asmora: "After you perform an action: If you won a combat
// during that action, you may perform an additional action."
bool Rules::qhetAsmora(int p) {
    if (!brOn() || p < 0 || p >= G.numPlayers || !commanderUsable(G, p, "qhet")) return false;
    const Player& pl = G.players[size_t(p)];
    if (pl.passed || pl.eliminated || pl.qhetWonAction != G.actionSeq || G.actionSeq <= 0) return false;
    if (!fyes(p, Ab::QhetAsmora, "Ghaist Asmora: perform an additional action?", "You won a combat during that action.")) return false;
    qhEvent(E, p, "Ghaist Asmora", pn(p) + " won a combat and performs an additional action (Ghaist Asmora).");
    return true;
}

// ------------------------------------------------------------------ Tvor Khage's ACTION
void Rules::qhetActionOptions(int p, std::vector<Option>& o) {
    if (!brQhet(G, p) || !heroUnlocked(G, p) || G.players[size_t(p)].qhetHeroRound != 0) return;
    o.push_back({6000 + int(Ab::QhetHero), "Tvor Khage (hero)", "Logistical Supremacy - War Unbound: until the end of this game round, when you win a combat "
                                                                 "against a player with a control token on your faction sheet, remove 1 of your command "
                                                                 "tokens from the active system."});
}

bool Rules::qhetAction(int p, Ab ab) {
    if (ab != Ab::QhetHero || !brQhet(G, p) || !heroUnlocked(G, p) || G.players[size_t(p)].qhetHeroRound != 0) return false;
    G.players[size_t(p)].qhetHeroRound = int16_t(G.round);
    const int i = leaderIndex(G, p, kHero);
    Event e;
    e.kind = EventKind::Leader;
    e.player = int8_t(p);
    e.card = int16_t(i >= 0 ? G.players[size_t(p)].leaders[size_t(i)].leader : 0);
    e.label = "hero";
    e.text = pn(p) + " places Tvor Khage near the game board: Logistical Supremacy - War Unbound, until the end of this game round.";
    E.emit(e);
    return true;
}

// "At the end of this game round, purge this card."
void Rules::qhetRoundEnd() {
    for (int p = 0; p < G.numPlayers; ++p) {
        Player& pl = G.players[size_t(p)];
        if (pl.qhetHeroRound == 0 || pl.qhetHeroRound > G.round) continue;
        pl.qhetHeroRound = 0;
        if (heroUnlocked(G, p)) purgeHero(p);
    }
}

// ------------------------------------------------------------------ Zhroth Khuvad: "After a system is activated"
std::vector<Option> Rules::qhetKhuvadTechs(int q) const {
    std::vector<Option> o;
    if (q < 0 || q >= G.numPlayers) return o;
    for (int t = 0; t < kTechCount; ++t) {
        const TechDef& d = kTechs[size_t(t)];
        if (!d.unitUpgrade || d.faction >= 0 || !techAvailableToResearch(G, q, t)) continue;
        o.push_back({t, d.name, techSummary(t)});
    }
    return o;
}

void Rules::qhetActivated(int p, int sys) {
    if (!brOn() || p < 0 || p >= G.numPlayers || G.fx.khuvadPlayer >= 0) return;
    const std::vector<Option> techs = qhetKhuvadTechs(p);
    if (techs.empty()) return;
    for (int k = 0; k < G.numPlayers; ++k) {
        if (G.players[size_t(k)].eliminated || !canUseAgent(k, "qhet")) continue;
        // (fixes 45, the Blue Reverie debug pass) a person asked for another player's activation may say "not again this round"
        const bool quiet = G.fixes >= 45 && k != p && G.players[size_t(k)].human;
        if (quiet && (khuvadQuiet_[k] == G.round || (mutedFor_ >= 0 && k != mutedFor_))) continue;  // (muted: fyes's "No")
        curFor_ = p;
        curValue_ = sys;
        std::vector<Option> yn{{1, "Yes", ""}, {0, "No", ""}};
        if (quiet) yn.push_back({2, "No, and don't ask again this round", "You'll be asked again next round."});
        const int c = fpick(k, Ab::QhetKhuvad, k == p ? "Zhroth Khuvad: gain 1 non-faction unit upgrade technology for this tactical action?"
                                                      : "Zhroth Khuvad: allow " + pn(p) + " to gain 1 non-faction unit upgrade technology for this tactical action?",
                            yn, leaderText(findLeader("qhetagent")));
        curFor_ = -1;
        curValue_ = 0;
        if (c == 2) khuvadQuiet_[k] = int16_t(G.round);
        if (c != 1) continue;
        spendAgent(k, "qhet");
        std::vector<Option> o = techs;
        curFor_ = k;
        const int t = fpick(p, Ab::QhetKhuvadTech, "Zhroth Khuvad: gain which unit upgrade until the end of this tactical action?", o,
                            "At the end of this tactical action, you return it to your technology deck.");
        curFor_ = -1;
        if (t < 0) return;
        G.players[size_t(p)].techs.push_back(int16_t(t));
        refreshUnits(p);  // (the upgraded unit card)
        G.fx.khuvadPlayer = int8_t(p);
        G.fx.khuvadTech = int16_t(t);
        qhEvent(E, k, "Zhroth Khuvad", pn(p) + " gains " + kTechs[size_t(t)].name + " until the end of this tactical action (Zhroth Khuvad).", sys);
        if (k != p) agentUsedFor(k, p);  // (a deal's "use your agent for me" kept)
        return;
    }
}

// the end of the tactical action (brEndTactical): "they must return that card to their technology deck"
void Rules::qhetEndTactical() {
    const int p = G.fx.khuvadPlayer, t = G.fx.khuvadTech;
    if (p < 0 || t < 0) return;
    Player& pl = G.players[size_t(p)];
    auto it = std::find(pl.techs.begin(), pl.techs.end(), int16_t(t));
    if (it == pl.techs.end()) return;
    pl.techs.erase(it);
    auto ex = std::find(pl.exhaustedTechs.begin(), pl.exhaustedTechs.end(), int16_t(t));
    if (ex != pl.exhaustedTechs.end()) pl.exhaustedTechs.erase(ex);
    refreshUnits(p);
    qhEvent(E, p, "Zhroth Khuvad", pn(p) + " returns " + kTechs[size_t(t)].name + " to their technology deck (Zhroth Khuvad).");
}

// ------------------------------------------------------------------ hits that cannot be canceled: the Khage, Alloy Shipments' units
int Rules::qhetUncancellable(int shooter, const RollResult& r, RollKind kind) const {
    if (!brOn() || shooter < 0 || shooter >= G.numPlayers || r.hits <= 0) return 0;
    int n = 0;
    const bool khage = flagshipAbility(G, shooter, "qhet");
    const bool alloy = alloySide_ == shooter;
    if (!khage && !alloy) return 0;
    int seen[kUnitTypes] = {};
    for (size_t i = 0; i < r.dice.size() && i < r.unit.size(); ++i) {
        const int t = r.unit[i];
        if (t < 0 || t >= kUnitTypes) continue;
        const int k = seen[t]++;
        if (r.dice[i] < r.need[i]) continue;
        if (khage && UnitType(t) == UnitType::Flagship) {
            ++n;
            continue;
        }
        if (alloy && kind == RollKind::Combat) {  // the first dice of each type belong to the chosen units
            const int per = std::max(1, int(unitDef(G, shooter, UnitType(t)).combatDice));
            if (k < alloyUnits_[t] * per) ++n;
        }
    }
    return std::min(n, r.hits);
}

// Alloy Shipments: "At the start of a round of combat" (brCombatRoundStart) - its holder, in a combat they fight
void Rules::qhetRoundStart(int att, int def, int sys, int planet) {
    alloySide_ = -1;
    for (int& a : alloyUnits_) a = 0;
    int qhet = -1;
    for (int q = 0; q < G.numPlayers; ++q)
        if (brQhet(G, q)) qhet = q;
    if (qhet < 0) return;
    for (int side : {att, def}) {
        if (side < 0 || side >= G.numPlayers || side == qhet || !holdsNote(G, side, qhet, kNoteFaction)) continue;
        const Force& f = planet >= 0 ? G.planets[size_t(planet)].units[size_t(side)] : G.systems[size_t(sys)].space[size_t(side)];
        std::vector<Option> units;
        for (int t = 0; t < kUnitTypes; ++t) {
            if (!f.n[t] || unitDef(G, side, UnitType(t)).combat <= 0) continue;
            if (planet >= 0 ? !(isGroundForce(UnitType(t))) : !isShip(UnitType(t))) continue;
            for (int i = 0; i < f.n[t] && i < 3; ++i)
                units.push_back({t * 8 + i, unitLabel(G, side, UnitType(t)), "combat " + std::to_string(unitDef(G, side, UnitType(t)).combat) +
                                                                               (unitDef(G, side, UnitType(t)).combatDice > 1 ? " (x" + std::to_string(unitDef(G, side, UnitType(t)).combatDice) + ")" : "")});
        }
        if (units.empty()) continue;
        curFor_ = side == att ? def : att;
        const bool use = fyes(side, Ab::QhetAlloy, "Play " + pn(qhet) + "'s Alloy Shipments?",
                              "Choose up to 3 of your units; during this round of combat, hits those units produce cannot be canceled. After this round, "
                              "the card goes back to " + pn(qhet) + ".");
        curFor_ = -1;
        if (!use) continue;
        std::vector<int> picks = units.size() <= 3 ? std::vector<int>() : fpickMany(side, Ab::QhetAlloyUnits, "Alloy Shipments: choose up to 3 of your units", units, 1, 3, "", true);
        if (units.size() <= 3)
            for (const Option& o : units) picks.push_back(o.id);
        if (picks.empty()) continue;
        for (int id : picks) ++alloyUnits_[id / 8];
        alloySide_ = side;
        alloyQhet_ = qhet;
        qhEvent(E, side, "Alloy Shipments", pn(side) + " plays " + pn(qhet) + "'s Alloy Shipments: the hits of " + std::to_string(picks.size()) +
                                                 (picks.size() == 1 ? " unit" : " units") + " cannot be canceled this round (Alloy Shipments).",
                sys);
        return;  // (one card)
    }
}

// "After this round of combat, return this card to the Qhet player." (the end of each combat round)
void Rules::qhetCombatRoundEnd() {
    if (alloySide_ < 0) return;
    const int side = alloySide_, qhet = alloyQhet_;
    alloySide_ = -1;
    for (int& a : alloyUnits_) a = 0;
    if (side >= 0 && qhet >= 0 && holdsNote(G, side, qhet, kNoteFaction)) returnNote(side, makeNote(qhet, kNoteFaction));
}

// ------------------------------------------------------------------ Duranium Outfitting: "At the start of ground combat"
void Rules::qhetGroundStart(int att, int def, int planet) {
    G.qhetDurPlanet = -1;
    G.qhetDurPlayer = -1;
    if (!breakthroughsOn(G) || planet < 0) return;
    for (int side : {att, def}) {
        if (side < 0 || side >= G.numPlayers || !breakthroughIs(G, side, "qhet")) continue;
        const Force& f = G.planets[size_t(planet)].units[size_t(side)];
        if (f.count(UnitType::Infantry) <= 0) continue;
        G.qhetDurPlanet = int16_t(planet);
        G.qhetDurPlayer = int8_t(side);
        G.qhetDurDmg0 = f.dmg[int(UnitType::Infantry)];
        qhEvent(E, side, "Duranium Outfitting", "1 of " + pn(side) + "'s infantry on " + planetName(planet) + " gains SUSTAIN DAMAGE for this combat (Duranium Outfitting).",
                G.planets[size_t(planet)].system);
        return;
    }
}

// ... "until the end of that combat": the infantry is whole again (it has no damaged side)
void Rules::qhetGroundEnd(int planet) {
    if (G.qhetDurPlanet < 0 || G.qhetDurPlanet != planet) return;
    const int p = G.qhetDurPlayer;
    if (p >= 0 && p < G.numPlayers) {
        Force& f = G.planets[size_t(planet)].units[size_t(p)];
        f.dmg[int(UnitType::Infantry)] = uint8_t(std::min<int>(f.dmg[int(UnitType::Infantry)], G.qhetDurDmg0));
    }
    G.qhetDurPlanet = -1;
    G.qhetDurPlayer = -1;
}

// ------------------------------------------------------------------ Sacred Pools (Monuments+): "When 1 or more of your infantry would be
// destroyed, you may exhaust this card to place those units on this planet instead." (Q13: not those on its own planet - they'd stay
// where they are; not units removed)
int Rules::qhetPools(int p, int k, int sys, int planet) {
    int msys = -1, here = -1;
    if (!monumentsOn() || k <= 0 || G.phase == Phase::Setup || p < 0 || p >= G.numPlayers || !monCardReady(G, p) ||
        !monAbilityAt(G, p, "qhet", &msys, &here) || here < 0 || here == planet || G.planets[size_t(here)].owner != p ||
        G.planets[size_t(here)].destroyed)
        return 0;
    const int card = monumentIndex("qhet");
    if (card < 0) return 0;
    std::vector<Option> o{{1, "Place them on " + planetName(here), std::to_string(k) + " infantry"}, {0, "No - they are destroyed", ""}};
    curValue_ = k;
    const int c = mpick(p, card, kMonAskQhet,
                        std::to_string(k) + (k == 1 ? " of your infantry" : " of your infantry") + " would be destroyed " +
                            (planet >= 0 ? "on " + planetName(planet) : "in " + sysName(sys)) + ": exhaust " + monName(card) + " to place " +
                            (k == 1 ? "it" : "them") + " on " + planetName(here) + " instead?",
                        o, kMonuments[card].text);
    curValue_ = 0;
    if (c != 1) return 0;
    monExhaust(p, card);
    Force& f = planet >= 0 ? G.planets[size_t(planet)].units[size_t(p)] : G.systems[size_t(sys)].space[size_t(p)];
    f.remove(UnitType::Infantry, k, true);
    G.planets[size_t(here)].units[size_t(p)].add(UnitType::Infantry, k);
    monEvent(p, card, pn(p) + " places " + std::to_string(k) + " infantry on " + planetName(here) + " instead (" + monName(card) + ").", msys);
    return k;
}

}  // namespace ti
