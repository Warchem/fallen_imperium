// The rules of the game, written as plain procedures that run inside the
// engine's coroutine. Whenever a player has to choose, the code calls one of
// the ask helpers, which pauses the game until an answer arrives.
//
// Plan encodings used in Answer::data:
//   Move:    groups of 4 ints  [fromSystem, location(-1 space / planet), unitType, count]
//            (fighters / ground forces may come from any system a moving ship
//             with capacity starts in or passes through)
//   Produce: 11 counts (one per UnitType), then the planet for ground forces (-1 = space)
//   Hits:    pairs [unitType, mode]   mode 0 = destroy, 1 = sustain damage
//   Land:    groups of 3 ints  [planet, unitType, count]   (landing, or bombardment targets)
//   Tokens:  [tactic, fleet, strategy] totals after the change
//   Pay:     picks = planets to exhaust, number = trade goods
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "engine/deal.h"
#include "engine/engine.h"
#include "engine/tf.h"
#include "engine/query.h"

namespace ti {

struct GameOverSignal {};

// Timing windows in which action cards (and similar abilities) can be played.
enum class Win : uint8_t {
    None,
    StrategyStart,        // Summit, Manipulate Investments
    PickStrategy,         // Public Disgrace (a = picker, value = card)
    AfterActivate,        // Flank Speed ... (active) / Counterstroke, Decoy, Forward Supply Base (others)
    StrategicAction,      // Coup d'Etat (a = active player, value = card)
    AfterAction,          // Master Plan
    AfterMove,            // Experimental Battlestation
    BeforeCannonHits,     // Maneuvering Jets (a = victim, b = shooter, value = hits)
    AfterUnitRoll,        // Scramble Frequency (a = roller, value = roll kind)
    CombatStart,          // Reveal Prototype (a = attacker, b = defender)
    CombatRoundStart,     // Morale Boost, Skilled Retreat, Emergency Repairs, Fighter Prototype
    CombatRoundEnd,       // Emergency Repairs
    BeforeAFB,            // Waylay (a = roller)
    AnnounceRetreats,     // Rout (b = defender)
    AfterRetreat,         // Intercept (a = retreating player)
    BeforeSpaceHits,      // Shields Holding (a = victim, value = hits)
    AfterSustain,         // Direct Hit (b = shooter), Reflective Shielding (a = owner)
    ShipDestroyed,        // Courageous to the End (a = owner, b = opponent, value = unit type)
    WonSpaceCombat,       // Salvage (a = winner, b = loser)
    InvasionStart,        // Blitz, Disable (active) / Bunker (defenders)
    AfterLanding,         // Parley, Ghost Squad (a = lander, b = planet owner)
    AfterGroundRoll,      // Fire Team (a = roller)
    GainControl,          // Infiltrate (a = new owner, b = old owner)
    LoseControl,          // Reparations (a = new owner, b = old owner)
    Production,           // War Machine (a = producer)
    ReturnStrategyCards,  // Political Stability
    AgendaStart,          // Ancient Burial Sites
    AgendaRevealed,       // Veto, Diplomatic Pressure ("when revealed")
    AfterAgendaRevealed,  // riders, Assassinate Representative, Hack Election, Insider Information
    AfterSpeakerVotes,    // Bribery
    AfterCastVotes,       // Distinguished Councilor (a = voter)
    Elected,              // Confusing / Confounding Legal Text (a = elected player)
    OutcomeResolve,       // Deadly Plot
    Pass,                 // (0.33.0, Uncharted Space) AI Augury, Arbitrage (a = the player passing)
    TradeAgreement,       // Escape Clause (a = the note's owner, b = its holder)
    Research,             // Forbidden Knowledge (a = researcher)
    StatusStart,          // Bounty Contracts
    GroundHits,           // Carapace Plating (a = the side being hit, b = the roller, value = hits)
    InfantryKilled,       // Contagion (a = the killer, b = the loser, planet)
    MechKilled,           // Safety Overrides (a = the mech's owner, b = the opponent, planet)
    BeforeAbilityRoll,    // Classified Weapons (a = roller, value = dice)
    AfterDieRolled,       // Confused Sage (a = roller, b = their target; Game::sage* hold the dice)
    Purged,               // Aggressive Broker (a = the player who purged something)
    NoteResolved,         // Renegotiation (a = the note's owner, b = the player who used it)
    // Thunder's Edge (0.34.0)
    AfterTransaction,     // Lie in Wait (a, b = the two players)
    TurnStart,            // Extreme Duress (a = the player whose turn starts)
    TurnEnd,              // Puppets on a String, Crisis (a = the player whose turn ended)
    LastShipLost,         // Crash Landing (a = the player who lost their last ship in the active system)
    DealNegotiation,      // Black Market Dealings (a = the player making an offer, b = the other player)
    // Twilight's Fall (0.89.0, rules_tf_ac.cpp) - opened only in Twilight's Fall games
    SpliceStart,          // Reverse, Engineer (a = the initiator, value = the deck)
    SpliceDrawn,          // Manipulate (players not in the splice)
    SpliceEnd,            // Thieve (players not in the splice)
    UnitDestroyed,        // Lash, Atomize (a = the owner, b = the destroyer, value = unit type)
    WouldDestroy,         // Divinity (a = the owner, value = unit type)
    GenomeExhausted,      // Shatter (a = the genome's owner, value = the genome)
    CannonOffenseStep,    // Trine (a = the active player)
    BeforeCannonRoll,     // Converge (a = the shooter, b = the target, value 0 offense / 1 defense)
    RetreatAnnounced,     // Feint (a = the retreating player)
    CapacityRemove,       // Meteor (a = the player, value = units over capacity)
    ComponentResolved,    // Twinning (a = the player, value = the action card)
    Count
};

struct WinCtx {
    Win w = Win::None;
    int active = -1;          // active player (or the player whose event it is)
    int sys = -1, planet = -1;
    int a = -1, b = -1;       // players involved (see Win)
    int value = 0;
    bool space = true;        // space or ground combat
    bool first = false;       // first combat round
    std::string note;         // (0.91.11) said with the "play a card?" question instead of the moment's general words
};

struct Played {
    int player;
    int card;
};
bool usCard(int card);  // an Uncharted Space action card (0.33.0)
bool teCard(int card);  // a Thunder's Edge action card (0.34.0)
bool tfCard(int card);  // a Twilight's Fall action card (0.89.0)
bool monCard(int card);  // a Monuments+ action card (0.82.0)
bool teRelicReady(int r);  // a relic that goes into the deck (Thunder's Edge ones wait for their parts)

// Combat roll adjustments from faction abilities, leaders and notes.
struct RollMods {
    int perType[kUnitTypes] = {};    // added to the result of each die of that unit type
    int extraDice[kUnitTypes] = {};  // extra dice for one unit of that type (agents)
    int oneType = -1, oneBonus = 0;  // Gravleash Maneuvers (Letnev breakthrough): +X to one ship's dice
    bool flagshipBonus = false;      // J.N.S. Hylarim: its natural 9s and 10s make 2 extra hits
    int useAfb = 0;                  // (0.84.0) Ciphus Gault: these unit types roll their ANTI-FIGHTER BARRAGE instead of combat
    bool valor = false;              // Valor (Kjalengard, Discordant Stars): each natural 10 makes 1 extra hit
    void all(int v) {
        for (int& x : perType) x += v;
    }
};

// One player's space cannon against ships in a system during the space cannon offense step (Rules::cannonGuns).
struct CannonGuns {
    Force guns;        // units that fire (their own Space Cannon values)
    RollMods galv;     // Galvanize: their extra dice
    int ul = 0;        // Ul the Progenitor's dice (Space Cannon 5)
    int starfall = 0;  // Starfall Gunnery's dice (Space Cannon 8)
    int dhonraz = 0;   // Dhonraz Installations' dice (Space Cannon 5)
    std::vector<std::pair<int, int>> br;  // (0.83.0) Kohi / Modular Designs (Atokera): (dice, value)
    bool empty() const { return guns.empty() && !ul && !starfall && !dhonraz && br.empty(); }
};

struct LandSpec {
    int typeMask = 0;          // unit types that may be assigned (0 = ground forces; Matriarch: + fighters)
    std::vector<int> targets;  // allowed planets (empty = every planet in the system)
    int mustLand = -1;         // planet that must receive at least 1 unit (custodians)
    bool bombard = false;
    std::vector<int> commits;  // (fixes 66) planet, infantry, ...: at least so many infantry must land there (Impactor I)
};

// Waypoints (0.56.0, owner): a move plan may carry the route the player chose for the ships moving out of a system -
// one tuple per stop, in order: {kWaypointTuple, from system, stop system, 0}. Plans without them (the AI's, every
// older save's) are as before; the ships with a route roll for each gravity rift they leave on it.
constexpr int kWaypointTuple = -50;
std::map<int, std::vector<int>> moveRoutes(const std::vector<int>& plan);  // from -> its stops in order
std::vector<int> moveUnitsOnly(const std::vector<int>& plan);              // the plan without its route tuples

// Validators shared with the UI and AI (return "" if the plan is legal).
// fleetStrict (0.58.5): refuse a move that puts more ships in the active system than the fleet pool allows - the rule
// before fixes 22, and the bots' own planning since (the game allows it from fixes 22; the extra ships are removed
// right after the move - fixes 22 alone waited for a combat there)
std::string checkMovePlan(const Game& g, int p, int active, const std::vector<int>& data, bool allowStrand = false, bool fleetStrict = false);
// (0.91.39, fixes 63, GitHub #28) whether this move's automatic routes are the old way (a gravity rift before the +move), because
// the rift-free ways with the +move fall short for the other ships
bool movePlanOldRoutes(const Game& g, int p, int active, const std::vector<int>& data, bool allowStrand = false);
std::string strandWarning(const Game& g, int p, int active, const std::vector<int>& data);
// 0.58.5: a legal move that takes the active system over the fleet pool - what happens then ("" when it doesn't)
std::string fleetOverWarning(const Game& g, int p, int active, const std::vector<int>& data);
// (0.91.2, fixes 54 - R1, LRR 58.4e) can a ship in the active system fly out and back in to pick up units on the way?
bool roundTripPickup(const Game& g, int p, int act, bool toLand = false);
// 0.58.5: will a combat (space or ground) happen in the active system after this player's move?
bool combatAhead(const Game& g, int p, int sys);
// fleetStrict (0.45.0): keep within the fleet pool even where the rules allow going over (the bots' own planning)
// reclaim (0.61.1, fixes 32 - LRR 23.4a): the counts may go past the reinforcements by the units the player could take back off the
// board (the production question itself; the bots' plans and "must produce" checks stay within the reinforcements)
std::string checkProducePlan(const Game& g, int p, int sys, const std::vector<int>& data, int capacityLimit, int typeMask = 0,
                             bool fleetStrict = false, bool reclaim = false);
// (0.91.15, fixes 60, GitHub #16) the production answer's ground-force planet (data[kUnitTypes]) may be this: split the new
// ground forces between the planets whose units produce (LRR: "on planets that contain a unit that used its Production
// ability") - a question per planet after paying. (0.91.17: replaced by pull request #17's split on the production screen - the
// [planet, infantry, mech] groups after the planet, query.h producedGroundForces; this one is kept only so the games at rules
// level 60 that used it replay the same, and is refused at any other level)
constexpr int kProduceSplit = -2;
std::vector<int> producePlanets(const Game& g, int p, int sys);  // the planets (not space) produced ground forces may go to
// Tag::ReclaimUnit option ids (0.61.1): a unit of the type asked for, in a system's space area (planet -1) or on a planet, damaged or not
inline int reclaimId(int sys, int planet, bool damaged) { return ((sys * 4096) + (planet + 1)) * 2 + (damaged ? 1 : 0); }
inline void reclaimDecode(int id, int& sys, int& planet, bool& damaged) {
    damaged = (id & 1) != 0;
    id >>= 1;
    sys = id / 4096;
    planet = id % 4096 - 1;
}
std::string checkHits(const Game& g, int p, int sys, int planet, int hits, int mask, const std::vector<int>& data,
                      bool noSustain = false);
std::string checkLandPlan(const Game& g, int p, int sys, const std::vector<int>& data, const LandSpec& spec = LandSpec());
std::string checkPayment(const Game& g, int p, const Decision& d, const Answer& a);
constexpr int kTdSpace = 1 << 20;  // Transit Diodes option ids (0.44.5): ground forces in a space area
int maxAbsorbableHits(const Game& g, int p, int sys, int planet, int mask, bool noSustain = false);

int galvanizedOnBoard(const Game& g, int p);  // Last Bastion (rules_factions6.cpp)
int egeiroBonus(const Game& g, int p);         // The Egeiro: non-home systems with our planets
int coexistPlanets(const Game& g, int p);      // planets where p's units coexist (Oceanbound)

// (0.89.0) Twilight's Fall: what a Tf* question asks (Decision::value), for the computer players and the screens
enum TfAskKind {
    kTfAskFacTech = 1,   // which faction technology (option 0 Wavelength, 1 Antimatter)
    kTfAskScintillia,    // Scintillia (Avarice Rex flagship): 0 gain 2 commodities, 1 convert
    kTfAskDelver,        // Delver (Avarice Rex mech): 0 gain 1 commodity, 1 convert
    kTfAskSpeaker,       // Tyrannus: who gains the speaker token (option = player)
    kTfAskBenediction,   // Tyrannus: who gains the benediction token (option = player)
    kTfAskCivitas,       // Civitas: 0 place a structure, 1 a space dock's PRODUCTION
    kTfAskCalamitasSys,  // Calamitas: the system whose units produce (option = system)
    kTfAskMagusExtra,    // Magus: 1 pay 3 resources and 3 influence for the extra ability, 0 don't
    kTfAskCalamitas2,    // Calamitas secondary: 0 the splice, 1 home system PRODUCTION
    kTfAskMagus2,        // Magus secondary: 0 pay with resources, 1 with influence
    kTfAskAeterna2,      // Aeterna secondary: 0 a secret objective, 1 a paradigm
    kTfAskBless,         // Bless: 0 command token, 1 two action cards, 2 three trade goods
    kTfAskExecute,       // Execute: planets (option = planet)
    kTfAskConvene,       // Convene: which revealed ability for that player (targetPlayer)
    kTfAskCensure,       // Censure: whose control token (option = player)
    kTfAskArtifice,      // Artifice: 1 draw another, 0 stop; then keep which (option = TfDeck * 1000 + card, relics 5000 + relic)
    kTfAskArise,         // Arise: 0 infantry on each planet, 1 fighters in each system with ships
    kTfAskArbitrate,     // Arbitrate: discard which spliced cards (option = TfDeck * 1000 + card)
    kTfAskArbitrateWho,  // Arbitrate: allow which other players (option = player)
    kTfAskLegacyDeck,    // Legacy of Ixth: draw from which deck (option = TfDeck)
    kTfAskDragon,        // (0.89.1) The Dragon, Freed: 1 bombard every planet in and next to the system (Decision::system), 0 don't
    kTfAskAmbassador,    // (0.89.1) Ambassador: 1 coexist with the planet's units instead of fighting (targetPlayer = them), 0 fight
    kTfAskMorphwing,     // (0.89.1) Morphwing: how many landed fighters become infantry (option = that number)
    kTfAskForetell,      // Foretell: (information only)
    kTfAskDestroy,       // destroy which of your units (option = unit type * 1000 + planet % 999, 999 = space)
    kTfAskScarletKnife,  // The Scarlet Knife: discard which ability / genome to place it (TfDeck * 1000 + card, -1 none)
    kTfAskSystem,        // a system for an ability (option = system, -1 none)
    kTfAskPlanet,        // a planet for an ability (option = planet, -1 none)
    kTfAskRadical,       // Radical Advancement: replace which ability (-1 none)
    kTfAskGenetic,       // Genetic Research: which technology colour (option = TechColor)
    kTfAskDeck,          // draw from which splice deck (option = TfDeck)
    kTfAskMove,          // move which unit (option = system * 64 + unit type, -1 done)
    kTfAskWormhole,      // Ahk Syl Fier: which Creuss wormhole token where (option = token * 1000 + system, -1 none)
    kTfAskPurge,         // purge which player's ability (option = player * 1000 + ability, -1 none)
    kTfAskSearch,        // gain which card from the decks (option = TfDeck * 1000 + card)
    kTfAskClaim,         // claim which of another player's abilities (option = player * 1000 + ability, -1 none)
    kTfAskKill,          // destroy which of another player's units (option = player * 1000 + unit type, -1 none)
    kTfAskTakeCard,      // take which action card (option = kActionCards index)
    kTfAskGiveTg,        // give trade goods to which player (option = player)
    kTfAskInfantryPay,   // (0.89.89) another player's Experimental Genome: how many of your infantry to remove (option = that number)
};

class Rules {
public:
    explicit Rules(Engine& e) : E(e), G(e.g()) {}
    void playGame();

private:
    Engine& E;
    Game& G;
    int turnSystemsMoved_ = 0;
    bool turnEnded_ = false;     // Coup d'Etat / Minister of Peace ended the active player's turn
    bool combatDraw_ = false;    // Skilled Retreat ended the space combat
    bool inSpaceCombat_ = false;
    int bunkerOwner_ = -1;       // Bunker: bombardment against this player's planets gets -4
    uint8_t notesHeld_ = 0;      // whose notes the active player held when the tactical action began
    // (fixes 31, the secret objectives' pass) LRR 61.7 "only one objective during or after each combat": the action-phase
    // secrets a combat fulfils wait for its end (player, objective), where each player scores one of theirs
    int combatDepth_ = 0;
    std::vector<std::pair<int, int>> combatSecrets_;
    bool blitz_ = false;         // Blitz: non-fighter ships get bombardment 6
    bool disabled_ = false;      // Disable: enemy PDS lose shield and cannon
    int warMachine_ = 0;         // War Machine played this production
    std::vector<int> predictions_[kMaxPlayers];  // riders: (card, outcome) pairs per player
    int curCard_ = -1;           // action card being resolved (copied into decisions)
    int curAgenda_ = -1;         // agenda being resolved (copied into decisions)
    uint8_t silenced_ = 0;       // Political Secret: can't vote or play action cards this agenda
    uint8_t cannotVote_ = 0;     // Assassinate Representative / riders: can't vote on this agenda
    int lastVoter_ = -1;         // Hack Election
    bool readyOnly3_ = false;    // Checks and Balances (Against)
    int miscountLaw_ = -1;       // (fixes 30) Miscount Disclosed: the law voted on again, still in play until the revote resolves
    bool optionalResearch_ = false;  // (fixes 30) "may research" (Wormhole Research, Ixthian Artifact): Don't research is offered
    bool piUsed_[kMaxPlayers] = {};  // Predictive Intelligence votes this agenda
    bool freeSecondary_ = false; // Galactic Crisis Pact
    // ---- (0.81.0) Absol's Agendas (rules_absol.cpp) ----
    int absolTopOverride_ = -1;  // Committee Formation (Absol): its owner "cast the most votes" for the outcome it chose
    int absolMiscount_ = -1;     // Miscount Disclosed (Absol): this player casts 1 more vote per player on the law voted again
    bool absolSkip_ = false;     // Pax Magnifica, Bellum Gloriosum (Against): straight to the Ready Planets step
    // Absol rulebook 8.14b / 8.16a: a player who could not vote or had no votes did not abstain and is not a voting player.
    // absolAble_: bit per player who was asked to vote in the last voting step; absolAbleCur_: the one for the outcome being resolved.
    uint16_t absolAble_ = 0, absolAbleCur_ = 0;
    bool absolCrisisReinf_ = false;  // Galactic Crisis Pact (Absol): tokens the secondary places come from the reinforcements
    uint8_t absolNoPolitics_ = 0;    // Representative Government (Against): these players can't choose Politics this strategy phase
    bool absolNoFaction_ = false;    // researchStep: non-faction technologies only (Research Grant Reallocation)
    int maxPrereqs_ = -1;            // researchStep: at most this many prerequisites (Wormhole Research)
    std::vector<int16_t> emergencyCards_;  // Emergency Sessions in the common play area this agenda phase
    bool tgOnly_ = false;            // pay(): trade goods only (Discretionary Spending)
    std::vector<int> retreatedFrom_;  // players who retreated out of the current combat

    struct RollResult {
        int hits = 0;
        std::vector<int8_t> dice, need;
        std::vector<int8_t> unit;   // unit type that rolled each die (-1 = extra die)
        std::vector<int8_t> bonus9; // extra hits when this die shows a natural 9 or 10 (J.N.S. Hylarim)
        bool valor = false;         // Valor (Kjalengard): each natural 10 makes 1 more hit
    };
    enum class RollKind { Combat, AFB, Bombard, Cannon, Rift, Ability };  // (Rift / Ability: fixes 28, the Myko-Mentori review - Omen dice only)
    void recount(RollResult& r) const;

    // ---- action cards (rules_actions.cpp) ----
    std::vector<Played> window(const WinCtx& c);
    bool cardPlayable(int p, int card, const WinCtx& c) const;
    bool playActionCard(int p, int card, const WinCtx* c);  // false if it was cancelled
    void resolveCard(int p, int card, const WinCtx* c);
    void drawActionCards(int p, int n, const std::string& why);
    void discardActionCard(int p, int card, bool played);
    void discardAllActionCards(int p, const std::string& why);
    void enforceHandLimit(int p);
    bool cardHas(const std::vector<Played>& v, const char* key, int player = -1) const;
    std::vector<Option> componentActionOptions(int p);
    bool componentAction(int p, int option);  // false if cancelled (no action used)
    bool componentCardUsable(int p, int card) const;
    // Uncharted Space action cards (0.33.0, rules_uncharted.cpp)
    bool usCardPlayable(int p, int card, const WinCtx& c) const;
    bool usComponentUsable(int p, int card) const;
    bool usResolve(int p, int card, const WinCtx* c);
    std::vector<int> rigsPlanets(int p) const;
    void passWindow(int p);
    bool mustVote_ = false;  // Special Session: nobody may abstain on this agenda
    void confusedSage(int roller, int other, int sys, RollResult& r);  // after dice: +3 / -3 on one of them
    int classifiedWeapons(int p, int sys, int dice);                  // +4 for unit ability rolls (0 if not played)
    bool classified_ = false;                                         // ... and those hits can't be cancelled
    void purged(int p);                                               // Aggressive Broker
    bool fkReady(int p) const;                                        // Forbidden Knowledge in hand, playable
    std::vector<int> starpathSystems() const;                         // Abyssal Starpaths: systems without planets
    RollResult* sageRoll_ = nullptr;
    void bountyWindow();                                              // Bounty Contracts at the start of the status phase
    std::vector<std::pair<int, int>> bounty_;                         // (player, public objective)
    bool quietNoteReturn_ = false;                                    // a note going back without being used
    void startOfTurn(int p);
    std::vector<int> windowOrder() const;
    // tech component actions / abilities
    bool slingRelay(int p);
    void transitDiodes(int p);  // (0.44.5, fixes 9)
    void bioStims(int p);

    // ---- agendas (rules_agenda.cpp) ----
    void resolveAgenda(int index);
    void runAgenda(int a, bool miscount);
    int revealAgenda();
    bool agendaRevealable(int a) const;
    std::vector<Option> agendaOutcomes(int a) const;
    std::string outcomeName(int a, int outcome) const;
    void resolveOutcome(int a, int outcome, const std::vector<int>& votedFor, const std::vector<int>& votes);
    void addLaw(int a, int owner, int target);
    void discardLaw(int lawIndex, const std::string& why);
    void liftLaw(int agenda);  // a law taken out of play without going to the discard pile (Miscount Disclosed)
    bool gainableTech(int p, int t) const;  // "gain any technology" lists (Research Grant Reallocation, Maw of Worlds)
    void politicsPeek(int p);
    void applyPendingEffects();
    void agendaSecrets(int p);
    void votingStep(int a, std::vector<int>& votedFor, std::vector<int>& votes, uint8_t cannotVote, int lastVoter);
    void secondaryForFree(int p, int card);

    // ---- exploration and relics (rules_explore.cpp) ----
    int curExplore_ = -1;        // exploration card being resolved (copied into decisions)
    int curRelic_ = -1;          // relic being used (copied into decisions)
    void setupExploration();
    int drawExplore(int type);
    void explorePlanet(int p, int planet);
    void exploreFrontier(int p, int sys);
    void resolveExplore(int p, int card, int sys, int planet);
    void afterGainControl(int planet, int p, int old);
    void gainRelic(int p, const std::string& why);
    void takeRelic(int p, int relic);       // put a specific relic in p's play area (with its "when gained")
    void loseRelic(int p, int relic, bool purge);
    bool relicReady(int p, const char* key) const;
    bool holdsRelic(int p, const char* key) const;
    void exhaustRelic(int p, const char* key);
    void checkNexus(int sys);
    void legendaryAbilities(int p);
    std::vector<Option> legendaryChoices(int p, int x);  // (the Free Systems review) what planet x's end-of-turn ability offers p
    bool legendaryResolve(int p, int x, int c);          // ... resolves choice c for p; false = backed out (nothing spent)
    void cordoEndOfTurn(int p);                          // (fixes 28) Cordo Haved at the end of a turn
    int cordoUser(int p, const std::string& what);       // ... who lends it to p now (p itself, a person asked, a promise), -1
    bool cordoLegendary(int x, int p);                   // ... planet x's legendary card can be copied for p (anyone's; p's only if exhausted)
    void cordoSpend(int user, int p);                    // ... exhausted (and a promise kept)
    bool passAbility(int p, int x, bool cordo, const std::function<void()>& spend);  // Faunus / Ordinian / Garbozia / Industrex
    // Uncharted Space legendary planets (0.33.0)
    std::vector<int> echoSystems(int p) const;
    std::vector<int> prismPurgeable(int p) const;
    std::vector<int> prismTargets(int p, int from) const;
    std::vector<Option> domnaShips(int p) const;
    std::vector<int> domnaDestinations(int p, int from) const;
    void tarrockPredict(int agenda);
    void tarrockCheck(int outcome);
    std::vector<std::pair<int, int>> tarrockPicks_;
    // Thunder's Edge (0.34.0, rules_te.cpp)
    void stationControl(int sys);  // the only player with ships in a system takes its space stations
    std::vector<int16_t> salvageOf(int p) const;  // action cards on the Salvage Yard p controls
    bool takeSalvage(int p, int card);            // ... one of them, taken off to be played
    void teEndOfTurn(int p);                      // The Acropolis, The Galactic Council
    void tePass(int p);                           // Maxis Central Control, Dok 'N Pic's Salvage Yard, Aeurex Mechanica
    void tempestaWindow(int p, int sys);          // Ionian Fuel Refinery, after activating
    bool stationConvert(int p);    // exhaust a space station: commodities -> trade goods
    // Thunder's Edge action cards and neutral units (0.34.0, rules_te2.cpp)
    bool teCardPlayable(int p, int card, const WinCtx& c) const;
    bool teComponentUsable(int p, int card) const;
    bool teResolve(int p, int card, const WinCtx* c);
    void placeNeutral(UnitType t, int k, int sys, int planet, const std::string& why);
    std::vector<int> pirateSystems() const;           // non-home systems without any player's ships
    std::vector<int> mercenaryPlanets() const;        // non-home planets without units
    std::vector<int> strategizeCards(int p, bool primary) const;  // readied or unchosen strategy cards worth it
    std::vector<std::pair<int, int>> rescueShips(int p, int sys) const;  // (system, unit type) that may come
    void teTurnStart(int p);                          // Extreme Duress window
    bool teTurnEnd(int p);                            // Puppets on a String, Crisis (true: the next turn is skipped)
    void teTransaction(int a, int b);                 // Lie in Wait
    void lastShipLost(int p, int sys);                // Crash Landing
    void duressCheck(int p, bool strategic);          // Extreme Duress: the duressed player's next action
    void coexistCleanup();                            // coexisting units left alone take the planet
    void coexistStructures();                         // LRR 63.4 / 79.4 for coexisting structures (fixes 25)
    void troAgent(int p, int sys);                    // T'ro (Sardakk agent), at the end of a tactical action
    void engageCoexisting(int p, int sys, const std::vector<int>& skip);  // 0.44.2: end a coexistence with the units there
    bool skipNext_ = false;                           // Crisis: the next player's turn is skipped
    // Thunder's Edge relics (0.34.0, rules_te3.cpp)
    void teTakeRelic(int p, int r);                   // Book of Latvinia
    void teRelicOptions(int p, std::vector<Option>& opts) const;
    bool teRelicAction(int p, int r);
    std::vector<int> circletSystems(int p) const;
    void heartOfIxth(int roller, int other, int sys, RollResult& r);
    void neuraloop(int obj);
    // Thunder's Edge part 3 (0.34.0, rules_te4.cpp / rules_breakthroughs.cpp)
    void gainBreakthrough(int p, const std::string& why);
    void btGained(int p);                             // "when you gain this card"
    std::vector<int> expeditionSlices(int p) const;   // slices p could pay for now
    void teExpedition(int p);                         // end of the turn: commit to the expedition?
    std::vector<int> teSpots() const;                 // where Thunder's Edge may be placed
    void completeExpedition(int last);
    std::vector<int> ingressCandidates(TechColor c) const;
    void fractureEnter(int p, bool byBreakthrough);
    void relicIcon(int planet, int p);
    // breakthrough abilities (rules_breakthroughs.cpp)
    void btOptions(int p, std::vector<Option>& opts) const;  // their component actions (6000 + Ab)
    bool btAction(int p, int ab);
    std::vector<Option> saarTargets(int p) const;     // Deorbit Barrage: planets in reach
    void btControl(int planet, int p);                // Fealty Uplink
    void btWonCombat(int winner, int loser, int sys); // N'orr Supremacy
    void btProduced(int p, int sys, const int counts[kUnitTypes]);  // Auto-Factories
    void btTurnStart(int p);                          // Thunder's Paradox
    int btCombatBonus(int p, int opp, int sys, bool space);  // Imperator
    void btActivated(int p, int sys);                 // Imperator's move
    int btLetnevBonus(int p, int sys);                // Gravleash Maneuvers: X
    // Thunder's Edge factions (rules_factions6.cpp, 0.35.0)
    // kind (fixes 27, the Last Bastion review): 0 any unit but structures; 1 a unit that took part in the combat (space: ships;
    // a planet: its ground forces); 2 Dame Briar - any unit but a space dock (a PDS is a unit: 1 more space cannon die)
    bool galvanize(int p, int sys, int planet, const std::string& why, int chooser = -1, int kind = 0);
    bool galvanizeInfantry(int p, int sys);
    void liberate(int planet, int p);
    void combatEnded6(int att, int def, int sys, int planet);  // end of any combat (Phoenix Standard, ...)
    void galvanizedLost(int p, UnitType t, int n, int sys, int planet);
    void dameBriar(int victim, int sys);
    void proximaTargeting(int att, int def, int planet);
    int proximaCancel(int q, int sys, int planet, int hits);
    int duranium(int p, Force& f, const Force& before);
    void alastorChoice(int p, int sys);                    // The Alastor: Nekro ground forces in space fight as ships
    bool nekroMalleon(int p);                              // (fixes 27) Nekro Malleon on any player
    bool splicerReady(int p, int o, int sys) const;        // Dimensional Splicer can fire now
    void dimensionalSplicer(int p, int o, int sys, bool beforeCannon = false);  // (beforeCannon: the context says so)
    void zgravFlip(int p, int sys);
    void wormholeGeneratorStatus();  // the original Wormhole Generator (no Codex): start of the status phase
    void nexusTokensBack();
    bool takeEmptyPlanet(int p, int x);
    int adjFlagshipZ_ = 0;
    uint16_t sleeperAsked_ = 0;
    std::vector<int16_t> activationPDS_;       // (fixes 34) planets with the active player's PDS when the system was activated
    std::vector<int16_t> activationSleepers_;  // (0.45.0) sleeper planets in the system when it was activated  // (0.44.9) players the Titans asked for a sleeper this turn
    std::vector<Option> sleeperAskSpots(int p) const;
    bool sleeperAsk(int p);  // Slumberstate Computing: ask another player for a sleeper on their planet  // (0.44.9) where Valefar Z copies of Hil Colish were when adjacency was last computed  // (0.44.9) "coexisting" infantry on an empty planet take it          // Creuss tokens leave a Wormhole Nexus that became active                        // Z-Grav Eidolon / Eidolon Maximum: mechs fight as ships  // Duranium Armor's repair (the type repaired, -1 none)  // Proxima Targeting VI: 1 bombardment hit less per galvanized unit
    void theIcon(int p, int sys, const int counts[kUnitTypes]);
    void survivalInstinct(int active, int sys);
    void miniaturizationEnd(int p);
    void nanoLink(int p, int sys);
    void ralnelRetreat(int p, int opp, int sys, int to);
    void alarum(int att, int def, int planet);
    bool directorNel();                       // true = the Ral Nel are no longer passed
    bool dataSkimmer(int discarder, int card);  // true = the card went onto Data Skimmer
    void skimmerPass(int p);
    std::vector<Option> factionActionOptions6(int p);
    bool factionAction6(int p, Ab ab);
    void startCoexisting(int p, int planet);
    void oceanLimit(int p);
    bool coexistInstead(int invader, int q, int planet, int skipWho = -1);  // Research Team / Viper EX-23: true = no combat
    bool carrina(int researcher);
    bool carrinaSpare(int researcher, int tech);  // (fixes 27) Doctor Carrina when a specialty planet would do instead
    void carryAlong(int p, int from, int to);     // (fixes 27) a ship moved by an ability takes its fighters / ground forces
    void ojz(int p, int opp, int sys, int notTo); // Watchful Ojz (fixes 27: at the retreat's declaration)
    void carrinaInfantry(int d, int researcher);
    void oceanCheck();                            // (fixes 27) Oceanbound's limit "any time" (before every question)
    int aello(int researcher, int cost);
    void statusStart6();
    void scarStatusStart();  // 0.43.4 (tester): entropic scars at the start of the status phase
    void statusEnd6();
    void eanautic(int active, int sys);
    std::vector<Option> factionActionOptions7(int p);
    bool factionAction7(int p, Ab ab);
    void placeBreach(int p, int sys, bool active);
    void flipBreach(int p, int sys);
    void incursion(int p, int sys);
    void sundered(int p, int sys);
    void sunderedCheck();  // (fixes 24: before every question - "move or are placed into your home system")
    bool breachPlaceable(int sys) const;  // (fixes 24: the 7 breach tokens - a free one, or an inactive one to move)
    void crimsonCombatEnd(int att, int def, int sys);
    void breachStatus();
    void subatomicSplicer(int p, UnitType t, int k);
    void phantomProduced(int p, int sys, const int counts[kUnitTypes]);
    void phantomProducedOne(int p, int sys, UnitType t, int k);  // (fixes 24: productions outside productionCore)
    void phantomCombat(int att, int def, int sys);
    std::vector<int> ravinPlayers() const;  // Ahk Ravin (fixes 24): players with ships in 2+ systems
    Force ravinCargo(int q, int sys, int type);
    bool ahkRavin(int p);
    int revenant(int p, int sys);  // (returns the mechs in space before it, -1 if none came)
    std::vector<Option> factionActionOptions8(int p);
    bool factionAction8(int p, Ab ab);
    // the Firmament / the Obsidian (rules_factions7.cpp)
    bool placePlot(int p, int victim, const std::string& why);   // a facedown plot card with victim's token
    void plotsWithinPlots(int p, const char* actionKey);         // score other players' secrets (nullptr: status phase)
    void blackOps(int receiver, int note);                       // Black Ops received: purged
    void becomeObsidian(int p);                                  // Puppets of the Blade
    void siphon(int q, int gained, bool mic = true);             // the puppet gained commodities (+ fixes 28: micGained)
    void extractCopy(int q, int tech);                           // the puppet gained a technology
    void firmamentGained(int p, int tech);                       // Planesplitter: the Fracture comes
    int assail(int p, int opp) const;                            // +1 to rolls against the puppet
    void heavensEye(int att, int def, int sys);                  // repair at the end of a combat round
    void myruVos(int p, int sys);                                // no space cannon against the moving ships
    void myruVos25(int p, int sys);                              // ... fixes 25 (exact card: see rules_factions7.cpp)
    int16_t myruQuiet_[kMaxPlayers] = {};                        // Myru Vos for another player (fixes 25): "don't ask again this round"
    int16_t vosQuiet_[kMaxPlayers] = {};                         // Vos Hollow as a bystander (fixes 25): the same
    void vosHollow(int att, int def, int sys, const Force& beforeA, const Force& beforeD);
    void reapingWon(int att, int def, int sys, int planet);      // a combat won against a puppet
    void reapingWin(int w, int l, int sys);                      // ... fixes 25: the combat's own winner (combatWon)
    void firmamentStatusStart();
    void firmamentStatusEnd();
    void obsidianTurnStart(int p);                               // Neural Parasite (Obsidian)
    void planesplitter(int p);                                   // after a strategic action (Obsidian)
    void malevolency(int p);                                     // end of a tactical action: pass it on
    bool enervate(int q, int card);                              // true: the Leadership primary was used
    bool enervateFree(int q, int card) const;                    // no command token for the secondary
    void commodityGained(int p, int before);                     // fixes 25: Siphon for a commodity gain outside replenished()
    void sowingBank(int p);                                      // The Sowing: trade goods onto the card
    // Discordant Stars (rules_ds.cpp, 0.37.0)
    void dsStartingTechs(int p);
    void dsCombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void dsCombatRoundStart(int att, int def, int sys, int planet, bool space);
    void dsSpaceCombatStart(int att, int def, int sys);
    int dsAfbDice(int side, int sys) const;                 // Projection of Power, Trade Port
    bool dsCargoRaiders(int who, int opp, int sys);         // true = the retreat is off
    bool dsCantRetreat(int who, int opp, int sys) const;    // (Raider cruisers)
    int dsRestrictedHits(int shooter, int victim, int sys, const RollResult& r) const;
    int dsUncancellable(int shooter, int victim, int sys, const RollResult& r) const;
    void dsShipsLost(int victim, int opp, int sys, const Force& before);
    int dsCancelHits(int victim, int opp, int sys, int planet, int hits);
    int dsLorena(int victim, int sys, int hits, bool barrage);  // (fixes 28) Queen Lorena - also the anti-fighter barrage's hits
    void cannonDefense(int p, int sys, int pl, bool matriarch);  // space cannon defense against p's ground forces committed to pl
    void dsWonCombat(int winner, int loser, int sys, bool space);
    void dsGroundCombatStart(int att, int def, int planet);
    void dsGroundCombatOver(int att, int def, int planet, int winner);
    int dsDrawWinner(int att, int def) const;               // Subversive (Kyro): -1 = nobody
    int dsSaveUnits(int p, UnitType t, int k, int sys, int planet, int byPlayer);
    void dsUnitsDestroyed(int p, UnitType t, int k, int sys, int planet, int byPlayer);
    void dsControl(int planet, int p, int old);
    void dsActivated(int p, int sys);
    void dsEndTactical(int p, int sys);
    void dsTurnStart(int p);
    void dsTurnEnd(int p);
    void dsExplored(int p, int planet);
    int dsRedraw(int p, int type, int c);                   // Vassa Hagi: another exploration card
    bool dsRelicGained(int p, int r);                       // A New Edifice: true = purged instead
    void dsFragmentsPurged(int p, int n);
    void dsAfterPolitics(int p);
    void dsStatusStart();
    void dsStrategyStart();
    void dsAgendaRevealed(int a);
    void dsAfterVoting(std::vector<int>& voted, std::vector<int>& counts);
    void dsAgendaResolved(int outcome, const std::vector<int>& voted);
    bool dsZealous(int q);                                  // Warfare secondary as the primary
    void dsOptions(int p, std::vector<Option>& o);
    bool dsAction(int p, Ab ab);
    void dsInvade(int p, int planet);
    bool dsProduceOne(int p, int sys, int discount, const std::string& why);
    int dsBlockRetreat_[kSides] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};  // Lost Cause: no retreat to this system
    int dsRerolls_[2] = {0, 0};      // ATS Armaments: misses to reroll this round
    int dsDiscount_ = 0;             // production cost reduction for the next single production (Moult, Brood Pod)
    uint32_t dsOncePerCombat_ = 0;   // Deliverance Engine, Queen Lorena (bit per player); Exodus Engineering (bit 15, fixes 8: 16)
    uint16_t dsProjection_ = 0;      // Projection of Power: a ship with Anti-Fighter Barrage 6 (bit per player)
    int dsShipsAtStart_[kSides] = {};  // non-fighter ships at the start of the space combat (Moult)
    int dsRiderGuess_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // Kyro Rider predictions
    int combatRound_ = 0;
    // Discordant Stars batch 2 (rules_ds2.cpp, 0.38.0)
    void ds2CombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void dsBombardDice(int p, int sys, RollResult& r, int mod, const Force& shooters);
    void dsBombardHits(int p, int q, int sys, int pl, RollResult& r);
    void dsBombardBefore(int p, int sys, int pl, const Force& shooters);  // (fixes 29) Hyperkinetic Ordnance before the roll
    int worldCrackerDice(int side, int sys) const;  // (fixes 29) World-Cracker: its unit ability rolls too (bombardment, barrage)
    void dsInvasionStart(int p, int sys);
    void dsGroundRollers(int att, int def, int planet, Force& fa, Force& fd);
    int dsCannonDice(int q, int p, int sys) const;
    void dsCannonLimit(int q, int p, Force& guns) const;
    int dsAbilityMod(int p) const;
    void dsSpaceRoundEnd(int att, int def, int sys);
    void dsResearched(int p, int t);
    bool docksIn2(int p, int sys) const;
    void dsSpecialtyUsed(int p, const std::vector<int>& planets);
    int dsWaivers(int p, int t, bool use);
    void dsSecretDrawn(int p);
    void dsSecretScored(int scorer, int obj);
    void dsPassed(int p);
    void dsStrategySpent(int p);
    bool dsStoneEmbrace(int p);
    void dsDockPlaced(int p, int planet);
    void dsAfterMovement(int p, int sys, bool destroyerMoved, const Force* moved = nullptr);
    void dsAfterProduction(int p, int sys);
    void ds2TurnEnd(int p);
    void dsAgendaPhaseStart();
    void ds2Options(int p, std::vector<Option>& o);
    bool ds2Action(int p, Ab ab);
    void dsAfterComponent(int p);
    void ds2Activated(int p, int sys);
    bool dsConstructionPrimary(int q);
    int dsUdosh(int payer, int amount);
    void dsResolvePlanet(int p, int planet);
    int dsAfbDice5(int side, int sys) const;
    int dsAfbBombard_ = -1;            // Davish S'Norri: the ship type whose barrage bombards this invasion
    std::vector<int> dsSlingPlanets_;  // Meteor Slings: planets with infantry thrown down this invasion
    int dsTypeMask_ = 0;               // Obsessive Designs: production limited to these unit types
    bool dsDrawing_ = false;
    // Discordant Stars batch 3 (rules_ds3.cpp, 0.39.0)
    void ds3CombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void ds3SpaceCombatStart(int att, int def, int sys);
    void ds3GroundCombatStart(int att, int def, int planet);
    void dsAfterCombatRolls(int att, int def, int sys, int planet, RollResult& rA, RollResult& rD);
    void ds3SpaceRoundEnd(int att, int def, int sys);
    void dsGroundRoundEnd(int att, int def, int planet);
    void ds3WonCombat(int winner, int loser, int sys, bool space);
    int ds3SaveUnits(int p, UnitType t, int k, int sys, int byPlayer);
    void ds3UnitsDestroyed(int p, UnitType t, int k, int sys, int planet, int byPlayer);
    void ds3Activated(int p, int sys);
    void ds3EndTactical(int p, int sys);
    void ds3TurnStart(int p);
    void ds3TurnEnd(int p);
    void ds3Explored(int p, int planet);
    void dsFrontierExplored(int p, int sys);
    int dsExploreDeck(int p, int planet, int type);  // Deep Mining (-2: a trade good instead), Black Markets
    int dsRelicDraw(int p, int r);                    // Data Leak, Underground Market
    void dsObjectiveRevealed();                       // Oracle AI
    bool dsPsychographics(int p);                     // true = a second public objective was scored
    void ds3StatusStart();
    void ds3AgendaRevealed();
    void ds3AgendaResolved(int outcome, const std::vector<int>& voted);
    void ds3AfterVoting(std::vector<int>& voted, std::vector<int>& counts);
    void ds3Passed(int p);
    void ds3Researched(int p, int t);
    void ds3Options(int p, std::vector<Option>& o);
    bool ds3Action(int p, Ab ab);
    int dsProductionBonus(int p, int sys, int capacity);  // Durran, Merged Replicators
    int dsPrivateer(int p, const int counts[], int cost);  // the part of the cost paid with influence
    bool dsBlackmail(int p, int card);                     // Blackmail Programs: true = the turn ends
    void dsUnitRolled(int roller, int target, int sys, RollResult& r, const char* what);  // Wayfinder, Orion Platform
    void ds3AfterMovement(int p, int sys, bool flagshipMoved);
    void dsLanded(int p, int sys, const std::vector<int>& landed);
    void ds3Fragments(int p);
    void fragmentGained(int p);  // (fixes 28, the Bentor review) Ancient Blueprints the moment a relic fragment is gained
    void nobin28(int p, int sys);  // (fixes 28, the Celdauri review) George Nobin at the end of any player's tactical action
    void kkavras28(int p);         // (fixes 28, the Cheiran review) Operator Kkavras at the end of any player's turn
    bool thakt28(int p);           // (fixes 28, the Cheiran review) Thakt Clqua: a place for each unit
    int lithodaxAfbDice(int side, int sys) const;  // (fixes 28) Lithodax: 1 more ANTI-FIGHTER BARRAGE die beside a structure
    void autoneticAfter(int p);     // (fixes 28, the Cymiae review) Autonetic Memory's card from the discard pile after the draw
    void cyberneticMadness(int p);  // (fixes 28) Cybernetic Madness: discard 1 after taking cards from the discard pile
    void skhot28(int p);            // (fixes 28) Skhot Unit X-12 for any player's discard
    void jgin28(int p, int sys, const std::vector<int>& landed);  // (fixes 28, the Dih-Mohn review) Jgin Faru for any player's invasion
    void salGavda28(int p);  // (fixes 28, the Florzen review) Sal Gavda: same-system planets, any player's turn
    void ds3AttachNotes(int p, const char* only = nullptr);
    void dsGlory(int p, int sys, bool moveOnly, const std::string& why);
    std::vector<int> ds3Explored_;  // Secret Maps: planets the Bentor explored this tactical action
    uint16_t ds3Vassal_ = 0;        // Vassalage: players who played it in this combat (bit per player)
    int ds3Agendas_ = 0;            // agendas revealed in this agenda phase (Quaxdol Junitas)
    int onlyUpgradeTypes_ = 0;      // Glory: research only unit upgrades of these unit types (bit per type)
    bool researchDry_ = false;      // 0.43.4: researchStep only says whether anything could be researched
    int dsCostCap_ = 0;             // Maximus: combined cost limit of this production
    // Discordant Stars batch 4 (rules_ds4.cpp, 0.40.0)
    void ds4Setup(int p);
    void ds4CombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void ds4SpaceCombatStart(int att, int def, int sys);
    void ds4AfterCombatRolls(int att, int def, int sys, int planet, RollResult& rA, RollResult& rD);
    void ds4GroundRoundStart(int att, int def, int planet);
    void ds4GroundRoundEnd(int att, int def, int planet);
    void ds4WonCombat(int winner, int loser, int sys, bool space);
    void ds4ShipsLost(int victim, int opp, int sys, const Force& before);
    void ds4UnitsDestroyed(int p, UnitType t, int k, int sys, int planet, int byPlayer);
    void ds4Activated(int p, int sys);
    void ds4EndTactical(int p, int sys);
    void ds4TurnStart(int p);
    void ds4Explored(int p, int planet);
    int dsFrontierRedraw(int p, int c);  // Voidsailors
    void ds4StatusStart();
    void ds4AfterVoting(std::vector<int>& voted, std::vector<int>& counts);
    int dsVoteBonus(int p, const std::vector<int>& spent);  // Control (Olradin policy)
    void ds4Passed(int p);
    void ds4Control(int planet, int p, int old);
    void ds4Landed(int p, int sys, const std::vector<int>& landed);
    void ds4AfterMovement(int p, int sys);
    void ds4Produced(int p, int sys, const Force& made);
    void ds4Walik28(int p, int sys, const Force& made);  // (fixes 28) Walik for any player, any produced unit
    bool dsDiscarded(int p, int card, bool played);    // Cybernetic Madness (true = purged), Skhot Unit X-12
    int dsAutonetic(int p, int n);                     // Autonetic Memory: cards still to draw
    void dsSecondaryDone(int q, int card);             // Fine Print
    void dsSustained(int victim, int attacker, int sys, int planet, int t);  // Krovoz Strike Teams
    void ds4PlanetsExhausted(int p, const std::vector<int>& planets);
    bool dsRetreatCapture(int p, int sys);             // Nightingale V
    void ds4UnitRolled(int roller, int target, int sys, RollResult& r, const char* what);
    bool dsEradica(int p, int sys) const;              // Eradica: removed instead of destroyed
    // (fixes 29, the Nivyn review) Voidwake Missiles (the unit's whole roll), the Voidflare Warden (which mech), Suldhan Wraeg before
    // the unit ability is used (any player's unit; rolls, Sustain Damage, Planetary Shield)
    void voidwake29(int side, int sys, int planet, RollResult& r);
    void warden29(int nv, int p, int sys);
    void salSparrow29(int p, int sys);  // (fixes 29, the Nokar review) Sal Sparrow after any player's movement
    void baggil29(int p, const std::vector<int>& planets);  // (fixes 29, the Olradin review) Baggil Wildpaw for any player
    int threatAt29(int p, int sys) const;
    int wraeg29(int owner, int ben, int sys, std::vector<std::pair<int, int>> cands, int kind, const char* ability);
    void wraegRoll29(int owner, int ben, int sys, Force& units, RollKind kind, RollMods* mods);
    bool wraegShield29(int owner, int ben, int sys, int planet);
    void ds4Options(int p, std::vector<Option>& o);
    bool ds4Action(int p, Ab ab);
    void dsReturnCaptured(int p, UnitType t, int k, int sys, int planet);
    Force ds4StartForce_;                              // Shrouded Skirmishers: the Kollecc ships here at the activation
    Force ds4StartAll_[kSides];                        // (fixes 28) every side's ships here at the activation (a defender's Skirmishers)
    bool acCancelled_ = false;  // playActionCard: the card being discarded was cancelled (Cybernetic Madness doesn't purge it)
    // Discordant Stars batch 5 (rules_ds5.cpp, 0.41.0)
    void ds5CombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void ds5SpaceCombatStart(int att, int def, int sys);
    void ds5GroundCombatStart(int att, int def, int planet);
    void ds5AfterCombatRolls(int att, int def, int sys, int planet, RollResult& rA, RollResult& rD);
    void skarvald28(int act, RollResult& r, int sys);  // (fixes 28) Skarvald & Torvar for any active player
    void ds5RoundEnd(int att, int def, int sys, bool space);
    void ds5UnitsDestroyed(int p, UnitType t, int k, int sys, int planet, int byPlayer);
    void ds5WonCombat(int winner, int loser, int sys, bool space);
    void ds5GroundCombatOver(int att, int def, int planet, int winner);
    void ds5Activated(int p, int sys);
    void ds5AfterMovement(int p, int sys);
    void ds5EndTactical(int p, int sys);
    void ds5Produced(int p, int sys, const Force& made);
    int ds5ProductionBonus(int p, int sys);              // Industry Secrets
    void ds5Control(int planet, int p, int old);
    void ds5Explored(int p, int planet);
    void ds5TurnStart(int p);
    void ds5TurnEnd(int p);
    void ds5Passed(int p);
    void ds5StatusStart();
    void ds5StrategyStart();                              // Prescient Memories: the Omen dice
    void ds5AgendaRevealed(int a);
    void ds5AgendaResolved(int outcome, const std::vector<int>& voted);
    int ds5VoteBonus(int p, const std::vector<int>& spent);  // Envoy Network
    int ds5CancelHits(int victim, int opp, int sys, int planet, int hits);
    void dsAfterPrimary(int p, int card);                 // Grace (Edyn)
    void dsReplenished(int p, bool replenish = true, int gained = 1);         // Military Industrial Complex (Axis)
    void militaryIndustrial(int p);                                           // its Axis Orders bought with commodities
    void micGained(int p, int gained);                                        // (fixes 28) after any other commodity gain
    void dsOmen(int p, RollKind kind, RollResult& r, const char* what = nullptr);  // Divination, Lactarius Indigo (Myko-Mentori)
    void omen28(int p, RollKind kind, RollResult& r, const char* what);  // (fixes 28) both before the roll, one die each
    int amanita(int victim, int sys, int hits, bool barrage);  // Amanita Muscaria (Myko-Mentori commander)
    int mykoRoll(int p, int sys, int dice, int need, int unit, const char* what);  // (fixes 28) a Myko-Mentori ability roll: hits
    void dsAfterRoll(int p, RollKind kind, RollResult& r);  // 0.43.0: Lactarius Indigo and Gift of Insight on any roll
    bool dsKadryn(int p, int scorable);                   // Kadryn (Edyn commander): a secret instead of a public
    void dsSoulCaged(int p, int leader);                  // Soul Cage: another player's hero attached instead of purged
    int cageHolder(const char* heroKey) const;            // (fixes 28) the Myko-Mentori whose Soul Cage holds that hero (-1)
    bool caged(int p, const char* heroKey) const {
        if (tfOn()) return tfCaged(p, heroKey);  // (0.89.0) Twilight's Fall: the paradigm with that hero's ability
        return p >= 0 && cageHolder(heroKey) == p;
    }
    bool phantomGoing_ = false;                           // (fixes 28) the Phantom's ships are on their way out (Soul Cage)
    void dsRetreatExtra(int p, int sys, std::vector<int>& out) const;  // Nokar Navigator, Jack Hallard, Freelance Outfit
    int dsDiplomats(int p, int amount, bool influence, const std::string& why, int& planet);  // Diplomats (Free Systems)
    void ds5Options(int p, std::vector<Option>& o);
    bool ds5Action(int p, Ab ab);
    void ds5Hero(int p, int nth, const std::string& text);  // purge hero nth (the Ghemina have two) + feed line
    void ghemSync();                                      // The Lady & The Lord: keep track of the Lady
    void extraAction(int q);                              // Allant: 1 action out of turn
    int dsEdynGuess_ = -1;                                // Radiance / Unity Algorithm: the Edyn's prediction
    bool dsUnityStaked_ = false;                          // (fixes 28) this agenda's Edyn prediction is the phase's Unity Algorithm one
    int dsUnityGuess_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // 0.44.6: Unity Algorithm copies' predictions
    int dsPredictionOf(int p) const;  // (the AI votes for it)
    int dsEdynRider_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // Edyn Rider predictions
    int dsRetreating_ = -1;                               // who announced a retreat this round (Jack Hallard)
    int dsDiscount2_ = 0;                                 // Industry Secrets: 1 cheaper this production
    uint8_t dsOncePerAction_ = 0;                         // bit 0 Rally to the Cause, bit 1 Diplomats
    bool inDiplomats_ = false;
    bool graceFree_ = false;                              // Grace: this secondary costs no command token
    int ladyCount_ = 0;                                   // flagships in the Lady's system at the activation
    int qarnyxRound_ = -1;                                // Psyclobea Qarnyx: once per round of space combat
    // Discordant Stars batch 6 (rules_ds6.cpp / rules_ds7.cpp, 0.42.0)
    void dsBranchReceived(int p, int note);
    int dsSolis(int p, int amount, int& planet);          // Solis Morden: research paid with influence
    void ds6CombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void ds6SpaceCombatStart(int att, int def, int sys);
    void ds6SpaceRoundEnd(int att, int def, int sys);
    void ds6Activated(int p, int sys);
    void ds6EndTactical(int p, int sys);
    void ds6Landed(int p, int sys, const std::vector<int>& landed);
    void ds6Control(int planet, int p, int old);
    void ds6TurnStart(int p);
    void ds6TurnEnd(int p);
    bool ds6FeintAvailable(int p) const;  // Feint (fixes 28): free option 646
    bool ds6RevealFeint(int p);
    void ds6StatusStart();
    void ds6Options(int p, std::vector<Option>& o);
    bool ds6Action(int p, Ab ab);
    void ds7Options(int p, std::vector<Option>& o);
    bool ds7Action(int p, Ab ab);
    void ghotiSync();                                     // Mobile Command: the Ghoti home follows their flagship
    void mirvedaBlockade();                               // Gauss Cannons blockaded are destroyed
    void ds7CombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void ds7SpaceRoundEnd(int att, int def, int sys);
    void ds7InvasionStart(int p, int sys);
    void ds7Landed(int p, int sys, const std::vector<int>& landed);
    void ds7Activated(int p, int sys);
    void ds7AfterMovement(int p, int sys, int movedInfantry = 0);
    bool wrathShielded(int q, int sys, int x) const;  // (fixes 28) Wrath Machina: no bombardment through Planetary Shield  // (fixes 28: Assault Machina - the infantry that moved)
    void ds7EndTactical(int p, int sys);
    void ds7Produced(int p, int sys, const Force& made);
    int ds7ProductionBonus(int p, int sys);
    void ds7TurnStart(int p);
    // Blue Reverie (rules_br.cpp, 0.83.0): the Atokera Legacy
    bool brOn() const { return (G.modules & kModBlueReverie) != 0; }
    int livingMetals_ = 0;        // Living Metals: 1 while an agenda outcome resolves, 2 while an action card's ACTION does
    int livingMetalsSaid_ = -1;   // (the log size when it was last said - one line per effect)
    int brGuess_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // Ordagka predictions on the current agenda
    bool livingMetalsBlocks(int p, const char* what);
    void brAfterMovement(int p, int sys);  // Modular Designs
    std::vector<std::pair<int, int>> brExtraDice(int p, int sys, int planet, RollKind kind) const;  // Kohi / Modular Designs
    void brAgendaRevealed(int a);           // Ordagka
    void brAfterVoting(const std::vector<int>& votedFor, const std::vector<int>& votes);  // Ordagka's unlock
    void brOutcomeResolved(int a, int outcome, const std::vector<int>& votedFor, const std::vector<int>* guessed);  // Mirrorshard II, Ordagka
    int brMagruda(int p, const std::vector<int>& spent);  // Magruda: votes it adds
    void brInvasionStart(int p, int sys);   // Kapoko Vui, Tri-Weave Shielding
    bool kapokoShips(int p, int sys) const; // Kapoko Vui: p's ships commit / fight as ground forces this action
    void brEndTactical(int p, int sys);     // Kapoko Vui's ships back to space
    bool panoplyOn(int p) const;            // Panoply Animus (breakthrough)
    void brGroundRoundEnd(int att, int def, int planet);  // Obelisk's repair
    // Blue Reverie (rules_br2.cpp, 0.84.0): the Belkosea Allied States
    uint16_t brSpike_ = 0;   // Spike: these players' fighters' barrage hits any ship this combat
    uint16_t brNoAsk_ = 0;   // "Not during this combat" (the superweapon question)
    int brSortie_ = -1;      // Mercenary Sortie: the holder who played it in this combat (back after the first round)
    void brSuperweaponLost(int planet, const char* why);  // Arrogance: purged with its card
    void brExhaustSw(int p, int k);                       // (S.O.L.G. Industries Group readies)
    std::vector<int> brClassifiedPlanets(int p) const;
    void brActionOptions(int p, std::vector<Option>& o);  // Classified Developments
    bool brAction(int p, Ab ab);
    bool brSwUsable(int p, int k, int att, int def, int sys, bool mon = false) const;
    bool brUseSw(int p, int k, int att, int def, int sys, bool mon = false);
    std::vector<Option> brSynchronyTargets(int p) const;
    bool brSynchrony(int p);
    std::vector<int> brTrinityPlanets(int p) const;
    bool brTrinityReady(int p) const;
    bool brTrinity(int p, int onlyPlanet);
    void brFreeOptions(int p, std::vector<Option>& o);    // their turn: options 660-668 (no action used)
    bool brFreeAction(int p, int id);
    void brAnyTime(int side, int att, int def, int sys, int planet);
    void brCaledWindow(int sys);  // (0.88.0, fixes 45) Caled once a system is active: after the activation and after movement
    void brCombatStart(int att, int def, int sys, int planet);  // Spike, Mercenary Sortie
    void brSortieBack();
    void brCombatRoundStart(int att, int def, int sys, int planet, int round, RollMods* mods);  // "at any time", Ascendancy, Ciphus Gault
    int brAfbOnlyHits(int shooter, const RollResult& r, const RollMods& m) const;
    int brSpikeHits(int side, const RollResult& r) const;
    bool brSpikeOn(int side) const;
    void brCombatEnd(int att, int def, int sys, int planet);   // Spike readies after a loss
    void brWardog(int p, const RollResult& r, int sys);
    bool wyvernsLand(int p, int sys) const;
    void brActivated(int p, int sys);                         // Razalka Gris
    bool brArmageddonHas(int p, int k, int* home) const;      // Armageddon Project (Monuments+)
    void brArmageddonLost(int k);
    void brArmageddonOptions(int p, std::vector<Option>& o);
    void brArmageddonCombatOptions(int p, int att, int def, int sys, std::vector<Option>& o);
    bool brArmageddonUse(int p, int att, int def, int sys);
    void brArmageddonStrategyEnd();
    // Blue Reverie (rules_br3.cpp, 0.85.0): the Pharad'n Order
    void pharSetupTombs();                                 // Ancient Empire (setup)
    void pharControl(int planet, int p);                   // ... a tomb opened (setControl)
    void pharInfantryLost(int p, int k, int sys, int planet);  // Immortal: captured (destroyUnits); Sacrotitan
    void pharRemoved(int p, int k);                        // Immortal: taken off the board without destroyUnits
    int pharPlace(int p, int k);                           // Mark of Pharad'n (addUnits): captured infantry returned for those placed
    void pharScored(int p);                                // Dark Purpose
    void pharTurnStart(int p);                             // Immortal II DEPLOY
    void pharPassed(int p);                                // Death Binding
    void pharFreeOptions(int p, std::vector<Option>& o);   // their turn: Nokash 670, Hidden Vaults 671 (no action used)
    std::vector<Option> pharNokashTargets() const;
    bool pharFreeAction(int p, int id);
    void pharExplored(int p, int planet);                  // Hidden Vaults: produce 1 infantry
    std::vector<int> pharAvhkanPlanets(int p) const;
    void pharActionOptions(int p, std::vector<Option>& o); // Avhkan's unlocking ACTION
    bool pharAction(int p, Ab ab);
    void pharGroundStart(int att, int def, int planet);    // Avhkan
    void pharActivated(int p, int sys);                    // Reality-Field Impactor
    void pharLanded(int p, int sys, std::vector<int>& landed);  // Black Pyramid DEPLOY, Pharad'n the Immortal
    // Blue Reverie (rules_br4.cpp, 0.87.0): the Qhet Republic
    void qhetUnitsLost(int p);                             // Data Recovery (destroyUnits)
    bool qhetCommandosBack(int p);                         // Commando II: back at the start of their turn
    void qhetControl(int planet, int p);                   // Basilisk (setControl)
    void qhetWonCombat(int winner, int loser, int sys);    // Ghaist Asmora's mark, Tvor Khage, Black Ops
    bool qhetAsmora(int p);                                // Ghaist Asmora: an additional action
    void qhetActionOptions(int p, std::vector<Option>& o); // Tvor Khage's ACTION
    bool qhetAction(int p, Ab ab);
    void qhetRoundEnd();                                   // Tvor Khage purged
    std::vector<Option> qhetKhuvadTechs(int q) const;
    void qhetActivated(int p, int sys);                    // Zhroth Khuvad
    void qhetEndTactical();                                // ... the technology back
    int qhetUncancellable(int shooter, const RollResult& r, RollKind kind) const;  // Khage, Alloy Shipments
    void qhetRoundStart(int att, int def, int sys, int planet);  // Alloy Shipments
    void qhetCombatRoundEnd();
    void qhetGroundStart(int att, int def, int planet);    // Duranium Outfitting
    void qhetGroundEnd(int planet);
    int qhetPools(int p, int k, int sys, int planet);      // Sacred Pools (Monuments+): infantry saved (destroyUnits)
    // Blue Reverie (rules_br5.cpp, 0.88.0): the Uydai Conclave
    void gainPath(int p, int n);                           // path tokens (at most 8) - Harvest's commodities
    void uydaiUnits(int p);                                // Death Commandos on top of Infantry II (Prescient Warriors)
    bool uydaiPlanAble(int p, int plan);
    int uydaiChoosePlan(int p, int except, const std::string& why);
    void uydaiTurnStart(int p);                            // Hidden Oasis, the plan revealed
    void uydaiFilter(int p, std::vector<Option>& opts);    // the accepted plan: the turn's first action
    void uydaiTurnEnd(int p);                              // Harvest, The Starlit Path, Death Commandos back, the next plan
    bool uydaiNarrow(int p, int dest);                     // Narrow Way
    void uydaiInvaded(int def, int att, int planet);       // ... at an invasion of their planet
    void uydaiFreeOptions(int p, std::vector<Option>& o);  // 680 Narrow Way, 681 Reides Lupaat, 682 Messiah Protocols
    bool uydaiFreeAction(int p, int id);
    int garstil(int q, int kind, std::vector<int16_t>& deck, int card);  // Garstil (agent): a card drawn
    void garstilHand(int q, int n);                        // ... action cards drawn
    bool garstilOffer(int k, const std::string& prompt);  // (0.88.0) Garstil offered to another player's draw (a person: "not again this round")
    void uydaiActivated(int p, int sys);                   // Navigation Relays, Londor II
    void uydaiSage(int att, int def, int sys, RollResult& rA, RollResult& rD);  // Desert Sage
    void uydaiRoundMods(int att, int def, int round, RollMods* mods);         // Fulgurite
    bool uydaiCommandosDied(int p, int k, int sys, int planet);               // Death Commandos
    bool uydaiDeathWait(int p) const;                      // ... they come back at the end of the turn, not the start
    void uydaiStatusStart();                               // Eerie Predictions
    int alloySide_ = -1, alloyQhet_ = -1;                  // Alloy Shipments this round of combat: its player, the Qhet
    int alloyUnits_[kUnitTypes] = {};                      // ... the chosen units per type
    bool hitsNoSustain_ = false;                           // the next assignHitsCore: hits that cannot be canceled (no SUSTAIN DAMAGE)
    void ds7StatusStart();
    void ds7Researched(int p, int t);
    int ds7VoteBonus(int p, const std::vector<int>& spent);
    int dsGhotiPlanet(int p, int amount, bool influence, const std::string& why);
    bool inParallel_ = false, inLogic_ = false, inGhoti_ = false, inSolis_ = false;
    int onlyColours_ = 0;                                 // Logic Machina: research only these colours (bit per colour)
    int dsGrid_ = -1;                                     // Interference Grid: this player rolls 1 lower this combat
    struct Hired {
        int buyer = -1, sys = -1;
        int n[kUnitTypes] = {};
    } hired_;                                             // Hired Guns: the Nokar ships fighting for the active player
    struct HireCtx {                                      // 0.43.0 (D110): Hired Guns negotiated as a deal
        int nokar = -1, buyer = -1, sys = -1, max = 0, agreed = 0;
    } hireCtx_;
    const Deal* prefill_ = nullptr;                       // an offer that starts filled in (Hired Guns)
    void hiredGunsDeal(int nk, int p, int sys);
    // galactic events (rules_events.cpp, 0.36.0)
    void setupEvents();
    void minorFactions();
    void wildsGuard(bool setup);
    void eventOptions(int p, std::vector<Option>& o);
    bool eventAction(int p, Ab ab);
    bool darkEnergyExplore(int p);
    void eventDestroyed(int p, UnitType t, int k, int byPlayer);
    void eventControl(int planet, int p, int old);
    void orthodoxyCheck(int p);
    void voidMoved(int p, int sys, bool moved);
    void eventsStatusEnd();
    void eventsRoundEnd();
    void eventsStatusStart();
    bool monumentInstead(int p, int planet);  // Monuments to the Ages: 5 trade goods for a monument
    void monumentPoints();                    // each player's points from the monuments they hold
    void weirdWormholes(int p, int sys, const std::vector<std::pair<int, int>>& ships);
    std::vector<Option> factionActionOptions9(int p);
    bool factionAction9(int p, Ab ab);
    // part 3 (the rest)
    int avernusPlanet() const;                        // Stellar Genesis (Muaat): the Avernus planet (-1: not in play)
    void avernusCarry(int p, int sys, int avSys, int wsBefore);  // a war sun takes Avernus along
    bool avernusThrough_ = false;  // (fixes 26) a war sun of the mover went through Avernus's system (set by movement)
    void yinAscendant(int p);                         // gain a random unused faction's Alliance ability
    bool slumberstate(int p, int planet);             // Titans: coexist instead of a Coalescence ground combat
    void btStatusDraws();                             // Slumberstate Computing: action cards for coexisting pairs
    void wingTransferEnd(int p, int sys);             // Argent: ships move among the Wing Transfer systems
    void voidTether(int p, int sys);                  // Empyrean: place or move a Void Tether
    void voidTetherAllow(int p, int sys);             // (fixes 26) a person playing the Empyrean may let p cross tethers
    void tetherCannonAllow(int q, int p, int sys);    // (fixes 26) ... and q's space cannon fire across one
    void custodiaTokens(int scorer);                  // Custodian's Favour: Imperial's Mecatol point gives 2 tokens
    void eidolonLost(int p);                          // Eidolon Maximum destroyed: the card flips back
    bool forcedSecondary_ = false;                    // Strategize: the secondary without the yes / no question
    // Uncharted Space exploration cards and relics (0.33.0, rules_uncharted2.cpp)
    bool usExplore(int p, int card, int sys, int planet);  // its Instant cards (true if it was one)
    bool redistributeOne(int p, Tag tag, const std::string& why);
    void planetsExhausted(int p, const std::vector<int>& planets);  // Arcane Citadel
    int placeNewSystem(int p, int def, Tag tag, const std::string& why);
    bool starChartAction(int p);
    bool azdelsKey(int p);
    std::vector<int> throneSecrets(int p) const;
    bool forgottenThrone(int p);
    void e6g0(int p);
    void eyeOfVogul(int p, int sys);
    void twilightMirror();
    bool fragmentAction(int p, int type);
    bool relicAction(int p, int relic);
    bool enigmaticAction(int p);
    void psychoarchaeology(int p);
    void afterTactical(int p, int sys);
    void scanlink(int p, int sys);
    void destroyPlanet(int planet, int by, const char* how = "the Stellar Converter");
    void ionStormUsed(int sys);
    void statusRelics();
    void mawOfWorlds();
    bool scepter(int p);                    // Scepter of Emelpar: spend from reinforcements instead?
    bool scepterCovers(int p) const;        // (fixes 59) ... it can pay the strategy-pool token when the pool is empty
    bool prophetsTears(int p, bool needPrereq);
    void purgeFragments(int p, int count, int type, const std::string& why);

    // ---- factions, leaders, faction notes (rules_factions.cpp) ----
    int curAbility_ = 0;          // Ab being resolved (copied into decisions)
    size_t unlockLogSize_ = size_t(-1);  // checkUnlocks: game log length at the last check
    int unlockRound_ = -1;
    bool inGroundCombat_ = false;
    bool removing_ = false;       // units are being removed, not destroyed (no "when destroyed" effects)
    // The fleet pool at all times (0.46.1, fixes 15): fleetStateCheck runs before every question
    int fleetHold_ = 0;                    // ships are moving: the check waits for the end of the move
    int fleetDeferSys_ = -1;               // 0.58.5 (fixes 22): the active system's fleet pool waits for its combat and invasion
    bool inFleetCheck_ = false;
    bool inSunderedCheck_ = false;
    uint64_t sunderedSig_[8] = {};  // (what other players have in each Crimson home after the last check)
    bool fleetDirty_ = false;              // a ship was placed in a space area since the last check
    size_t fleetLogSize_ = size_t(-1);     // game log length at the last check
    void fleetStateCheck();
    bool byHits_ = false;
    bool dsEndTurnNow_ = false;
    // Discordant Stars breakthroughs (0.43.0, rules_dsbt.cpp)
    int16_t dsLendQuiet_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // Arms Brokerage: "don't ask again this round"
    int16_t nomadQuiet_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};   // Thunder's Paradox (0.44.4): the same
    int16_t florzenQuiet_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1}; // Reverie Implants (0.44.4): the same
    int sabotaged_ = -1;  // 0.44.6: while a Sabotage is played - player * 1000 + the card it would cancel
    int16_t zhrgarQuiet_[kMaxPlayers] = {};  // 0.44.6: Zhrgar Stimulants - no more questions about others' rolls this round
    bool mustProduce_ = false;  // 0.44.5: the next production must make at least 1 unit if it can (Contractual Obligations)
    bool notProductionAbility_ = false;  // 0.44.5: the next production comes from another ability than PRODUCTION (no Sarween / AIDA)
    int groveNoCommit_ = -1, groveTurn_ = -1;  // Mended Grove (0.44.4): the planet whose slung infantry can't be committed this action
    // High Security Vault (Vaden, 0.44.4 fixes 8): true = the Vaden's vault keeps it (asks a human Vaden)
    bool vaultShut(int victim, int taker, const std::string& what) {
        return G.fixes >= 8 && (G.modules & kModDiscordant) && breakthroughsOn(G) && dsbtVault(victim, taker, what);
    }
    bool groveBlocks(int p, int planet) const {
        return G.fixes >= 8 && planet == groveNoCommit_ && groveTurn_ == G.turnCount && dsbtOn(p, "khrask");
    }
    bool dsbtOn(int p, const char* key) const;
    bool dsbtReady(int p, const char* key) const;
    void dsbtGained(int p);
    void dsbtUnits(int p);
    void dsbtTurnStart(int q);
    void dsbtTurnEnd(int p);
    void dsbtReplenished(int p);
    bool dsbtExploreCard(int p, int planet, int c);
    void dsbtTechExhausted(int p);
    void dsbtWonCombat(int winner, int loser, int sys, bool space);
    void dsbtControl(int planet, int p);
    void dsbtPass(int p);
    void dsbtPurged(int q);
    void dsbtOptions(int p, std::vector<Option>& o) const;
    bool dsbtAction(int p, int ab);
    bool dsbtLanefirExplore(int p);
    void dsbtTribune(int p, RollResult& r);
    void dsbtTribuneBombard(int p, int sys, const RollResult& r);  // (fixes 28) a damaged Tribune's bombardment hit repairs it
    // batch 2
    void exploreFrontierDeck(int p, int sys);         // the frontier deck there, token or not
    bool dsbtExploreInstead(int p, int planet);       // Historian Conclave: the frontier deck instead (true = done)
    int dsbtMuseum(int p, int type);                  // The Collector's Museum: a card from the discard pile (-1 = none)
    void dsbtSpentStrategy(int p);                    // Galactic Movement
    void dsbtEndTactical(int p, int sys);             // Professional Intrigue
    void dsbtCoexistEnded(int owner, int by);         // Professional Intrigue / Hidden Hardpoints
    bool dsbtGroundRoundEnd(int att, int def, int planet);  // Hidden Hardpoints (true = the combat ends), Dreamwalkers
    void dsbtPolicy(int p);                           // Insurrectionist Networking
    void dsbtAfterMovement(int p, int sys);           // Gravitic Disruption
    void dsbtSpaceCombatStart(int att, int def, int sys);  // Mirage Craft
    void dsbtInfantryDied(int owner, int planet, int k);   // Dreamwalkers: captured
    bool dsbtSlingsCoexist(int p, int planet, int n);  // Mended Grove
    void dsGaleChoose(int p, int sys);                  // (fixes 28) Splintering Gale: the up to 2 ships, at the start of the combat
    void ds3Merkismathr(int att, int def, int sys);     // (fixes 28) Merkismathr Asvand at the start of any combat
    bool dsSlingsAt(int p) const;                       // (fixes 28) p's bombardment may target undefended planets (Meteor Slings)
    // batch 3
    void dsbtShipsLost(int victim, int opp, int sys, const Force& before);  // Exodus Engineering
    bool dsbtQuickRetreat(int who, int sys);           // Raiding Parties: the retreat at once (true = done)
    void dsbtCombatDice(int p, RollResult& r);        // Raiding Parties (roll twice), Awakened Planetoids (planets fight)
    void dsbtTurnEndCheiran(int p);                   // Matriphagy
    bool dsbtVault(int victim, int taker, const std::string& what);  // High Security Vault: true = blocked
    bool dsFreeProd_ = false;                         // Matriphagy: the next production costs nothing
    int e6g0Quiet_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // 0.43.0 (U9): "don't ask again this turn" (turnCount)
    int brikkClause_ = -1;        // 0.43.0 (D17): Brikk Strain - the one clause of the primary a non-Kyro player resolves
    bool brikkOk(int k) const { return brikkClause_ < 0 || brikkClause_ == k; }   // 0.43.0 (D12): Troubadour - "then you may end your turn" (no action, not passed)         // 0.43.0: units are being destroyed by assigned hits (Silence of Stars needs them)
    bool noRetreatToken_ = false; // Skilled Retreat under Wild, Wild Galaxy
    bool shval_ = false;          // Sh'val: skip to committing ground forces
    struct GhomUnit {             // (fixes 25) a ground force G'hom Sek'kus brought in, and where from
        int16_t planet;
        int8_t type;
        bool damaged;
    };
    std::vector<GhomUnit> ghomBrought_;
    int ghomBefore_[2] = {0, 0};  // infantry / mechs in the active system's space before G'hom Sek'kus
    bool warfareTac_ = false;     // Thunder's Edge Warfare: this tactical action places no token, any system
    bool zeu_ = false;            // Z'eu Omega (Codex): this tactical action places no command token, homes excluded
    bool activated_ = false;      // 0.43.3: the last tacticalAction activated a system (it wasn't backed out of)
    int tekklar_[kSides] = {};  // Tekklar Legion modifier for the current ground combat
    bool warFunding_[2] = {};        // War Funding played this space combat round (attacker, defender)
    int fpick(int p, Ab ab, const std::string& prompt, std::vector<Option> opts, const std::string& context = "",
              bool onMap = false, bool onPlanets = false);
    std::vector<int> fpickMany(int p, Ab ab, const std::string& prompt, std::vector<Option> opts, int minPick, int maxPick,
                               const std::string& context = "", bool onPlanets = false);
    bool fyes(int p, Ab ab, const std::string& prompt, const std::string& context = "");
    bool fac(int p, const char* key) const { return isFaction(G, p, key); }
    void factionSetup(int p);
    void checkUnlocks();
    void exhaustAgent(int p, int nth = 0);
    void purgeHero(int p);
    std::vector<Option> xxchaHeroSpots(int p) const;  // (0.57.1) Thunder's Edge Xxekir Grom: "PDS on X" (id 2x) / "Mech on X" (2x+1)
    void readyLeaders();
    std::vector<Option> factionActionOptions(int p, bool freeOnly);  // component actions (6000+) / free options (700+)
    bool factionAction(int p, int option);   // false if cancelled
    void statusFactions();                   // end of the status phase (Genesis)
    void roundEndFactions();                 // end of the round (Darktalon Treilla)
    void startOfTurnFactions(int p);         // Military Support, infantry coming back
    bool afterActivation(int p, int sys);    // E-Res Siphons, Nullification Field, Spatial Conduit; true = turn ended
    void endOfTacticalFactions(int p, int sys);  // T'ro
    bool shvalCheck(int p, int sys);         // Sh'val Harbinger
    void ghomSekkus(int p, int sys);         // move ground forces in before landing
    void afterDiplomacy(int p);              // Peace Accords
    void endOfStrategyPhase();               // Quantum Datahub Node
    bool quashCheck(int agenda);             // Quash / Political Favor: true = discard and reveal another
    int extraVotes(int p, int outcome);      // Gila the Silvertongue
    bool cancelActionCard(int player, int card);  // Instinct Training
    bool harruhgFree(int p);                 // Hacan hero: units free this production
    int sucaban(int p, int cost);            // Doctor Sucaban: reduced research cost
    void researchAgreement(int p, int tech);
    void infantryDestroyed(int p, int k);    // Infantry II: roll to come back
    RollMods combatMods(int p, int opp, int sys, int planet, bool space);
    void combatRoundStartFactions(int att, int def, int sys, int planet, bool space, RollMods mods[2], bool munitions[2]);
    void afterCombatRolls(int att, int def, int sys, RollResult& rA, RollResult& rD, bool munitions[2]);
    void afterSpaceRound(int att, int def, int sys);  // Exotrireme II
    void groundCombatStartFactions(int att, int def, int planet);
    void sustained(int victim, int attacker, int sys, int planet, int t);  // after a unit uses Sustain Damage
    void afterUnitAbilityRoll(int roller, int sys, RollResult& r);        // Agnlan Oln
    // batch 2 (rules_factions2.cpp)
    uint16_t destroyedShipTypes_ = 0;  // ship types destroyed in the current space combat (Salvage Operations)
    int combatSys_ = -1;               // system of the current space combat
    int ipswitch_ = -1;                // player using Ipswitch, Loose Cannon in the current space combat
    void gainTG(int p, int n);         // every trade good gain goes through here (Pillage)
    void gainTGNotSupply(int p, int n);  // (fixes 28) commodities turned into trade goods / another player's: no Artuno
    bool convertTG_ = false;
    bool canUseAgent(int who, const char* factionKey) const;  // own agent ready, or Ssruu (Yssaril)
    bool spendAgent(int who, const char* factionKey);  // (0.89.1) false: Twilight's Fall - the genome was exhausted without effect (Shatter)
    void mitosis();                          // start of the status phase
    void bioplasmosis();                     // end of the status phase
    void oracle();                           // end of the status phase (Naalu hero)
    int extraStatusTokens(int p);            // Cybernetic Enhancements
    void telepathic();                       // end of the strategy phase: Naalu "0" token, Gift of Prescience
    void afterMoveFactions(int p, int sys);  // Stymie, Foresight
    bool assimilate(int planet, int p, int old);  // L1Z1X: true = the structures became p's
    void harrow(int att, int def, int planet);
    void spaceCombatStart2(int att, int def, int sys);  // Ipswitch, Ambush, Impulse Core
    void devotion(int att, int def, int sys);
    void spaceCombatEnded(int att, int def, int sys, int winner);  // Salvage Operations, S'ula Mentarion
    void groundCombatStart2(int att, int def, int planet);         // Indoctrination, Greyfire Mutagen
    void yinSpinner(int p, int sys);
    void unitDestroyedFactions(int p, UnitType t, int k, int sys, int planet);  // Van Hauge, Brother Milor, Ipswitch
    int restrictedHits(int p, int sys, const RollResult& r) const;  // [0.0.1]: hits that must go to non-fighters
    void afterActivation2(int p, int sys);   // Neuroglaive, So Ata, Dirzuga Rophal, Duha Menaimon, I48S
    void startOfTurn2(int p);                // Spy Net
    void agendaRevealed2(int agenda);        // Z'eu
    bool fightersLand(int p, int sys) const; // Matriarch: fighters take part in this invasion
    void returnLandedFighters(int p, int sys);
    void dannelInvade(int p, const std::vector<int>& planets);
    std::vector<Option> factionActionOptions2(int p);
    bool factionAction2(int p, Ab ab);
    // batch 3 (rules_factions3.cpp)
    int strategicPlayer_ = -1;        // player resolving the current strategic action (Acquiescence)
    // (0.91.10, rules 58) what pay() spent while payLogOn_ (planets exhausted, trade goods) - Twilight's Fall splices give the costs
    // back to a player who gets no card ("players who are unable to choose a card have their command tokens and other costs
    // refunded"); per player: what their secondary (or Magus' extra ability) cost
    bool payLogOn_ = false;
    std::vector<int> payLogPlanets_;
    int payLogTg_ = 0;
    struct TfPaid {
        std::vector<int> planets;
        int tg = 0;
    };
    TfPaid tfPaid_[8];
    bool mathis_ = false;             // (fixes 26, the Winnu review) Mathis Mathinus' secondaries: not a strategic action
    int jaeToken_ = -1;               // (fixes 26) Jae Mir Kan paid this secondary with this player's token from the board
    bool alastor_[kSides] = {};  // The Alastor: Nekro's ground forces in space fight in this space combat
    // (fixes 27, the Nekro review - owner 2026-11-14) The Alastor: "choose any number of your ground forces in this system" -
    // those chosen on the system's planets fight from the space area meanwhile (they never count for capacity and go back to
    // their planets after the combat or a retreat), the space area's own left out wait aside (alastorAside_)
    struct AlastorFrom {
        int8_t player = -1;
        int16_t planet = -1;
        uint8_t n[2] = {};  // infantry, mechs
    };
    std::vector<AlastorFrom> alastorFrom_;
    Force alastorAside_[kSides];
    uint8_t alastorOwn_[kSides][2] = {};  // the space area's own ground forces fighting (infantry, mechs)
    int alastorSys_ = -1;
    void alastorReturn(int p);                       // they go back (idempotent)
    void alastorChoice27(int p, int sys);
    int alastorMask(int p) const;                    // the ground forces fighting as ships, as a unit mask (fixes 27)
    bool shipsOrAlastor(int p, int sys) const;       // ships - or ground forces fighting as ships (fixes 27)
    int alastorFromPlanets(int p, int ti) const;     // of them in the space area now, from the planets (ti 0 infantry, 1 mechs)
    bool singularityUsed_ = false;    // Technological Singularity asked in this combat
    int combatSide_[2] = {-1, -1};    // the two players of the current combat
    int singularitySys_ = -1;         // (fixes 27) the system of the space combat from its very start (nekroCombatStart)
    int nekroGuess_ = -1;             // Galactic Threat: predicted outcome of the current agenda (-1 = none)
    int nekroRound_ = -1;             // round of the last Galactic Threat prediction (once per agenda phase)
    int maxUnitCost_ = 0;             // Umbat: produced units must cost at most this (0 = no limit)
    void spendStrategy(int p, int n = 1);  // spend strategy tokens (Magmus gives trade goods)
    void refreshUnits(int p);              // unit cards from technologies (Valefar Assimilator)
    void secondFlagship(int p);            // (0.52.0) the Ghemina's Lady: a unit of her own
    bool moveCreussToken(int p, Ab ab, int intoSys, bool optional);
    void afterActivation3(int p, int sys);  // Icarus Drive, Taivra, Mendosa, Aetherstream, Aetherpassage
    void afterMove3(int p, int sys, int wormholeCarriers, bool warSunMoved);  // Sai Seravus, Ba'al, Acamar, Xuange, Voidwatch
    void startOfTurn3(int p);               // Creuss Iff, Chaos Mapping
    void gainedControl3(int planet, int p, int old);  // Scavenge, Scavenger Zeta
    void endOfTactical3(int p, int sys);    // Reclamation, Reclaimer
    void spaceCombatStart3(int att, int def, int sys);   // Alastor, Dimensional Splicer, Antivirus
    void nekroCombatStart(int att, int def, int sys);    // (fixes 27) Singularity's sides + Antivirus, before any kill
    void groundCombatStart3(int att, int def, int planet);  // Antivirus
    void singularity(int victim, int sys, int planet);  // Technological Singularity
    void dynamo(int owner, int sys, int planet, int t, int unitOwner = -1);  // (fixes 26: any player's unit)
    void acamar(int p, int sys);  // (fixes 26) Acamar (Empyrean agent) after any player's move into a system without planets
    bool watcher(int player, int card);
    void combatMods3(int p, int opp, int sys, int planet, bool space, RollMods& m);
    int productionDiscount3(int p, int sys);  // Berekar Berekon, Hegemonic Trade Policy
    void afterProduction3(int p, int sys, const Force& made);  // Rowl Sarrig
    bool raghsCall(int lander, int planet);
    bool propagation(int p, int resourceCost);
    bool gainTechFrom(int p, const std::vector<int>& from, const std::string& why);
    void nekroPredict(int agenda);
    void nekroResolve(int agenda, int outcome, const std::vector<int>& votedFor);
    void bloodPact(std::vector<int>& votedFor, std::vector<int>& votes);
    std::vector<Option> factionActionOptions3(int p);
    bool factionAction3(int p, Ab ab);
    // batch 4 (rules_factions4.cpp)
    bool heshPrit_ = false;           // Hesh and Prit: secondaries paid with tokens from reinforcements
    bool zgrav_[kSides] = {};    // Z-Grav Eidolon: the Naaz-Rokha mechs in space fight as ships in this combat
    int cavalry_[2] = {-1, -1};       // The Cavalry: ship type with the Nomad flagship's values (attacker, defender)
    bool cavalrySustain_[2] = {};     // The Cavalry: that ship can still absorb a hit
    int lastActiveSystem_ = -1;       // system activated in the current turn (Field Marshal Mercer)
    bool ilNa_ = false;               // Il Na Viroset: the active system already held the active player's token
    std::vector<int> awakened_;       // planets where Awaken put Hel-Titans this tactical action (Coalescence)
    bool noRetreat_ = false;          // Airo Shir Aur: nobody can retreat from this combat
    int curValue_ = 0;                // extra number copied into decisions (Decision::value) for the AI
    bool spotPick_ = false;           // (0.61.2) the next pick's options are board-edge spaces (Decision::onSpots)
    int curFor_ = -1;                 // an agent used for another player (deal): Decision::targetPlayer
    bool tgFromPlayer_ = false;       // 0.43.0: these trade goods come from another player (deal, loan), not the supply
    bool artunoPay_ = false;          // Artuno's trade goods are being paid out (not from the supply)
    bool canUseNomadAgent(int who, int nth) const;  // 0 Mercer, 1 Thundarian, 2 Artuno (or Ssruu)
    bool spendNomadAgent(int who, int nth);
    void readyAgent(int p, int index);              // ready an exhausted agent (Artuno pays out)
    void capture(int by, int owner, UnitType t, int k, const char* why);
    bool returnCaptured(int p, UnitType t, bool preferOwn = false);  // give back 1 captured unit of that type (fixes 35: own first)
    void capturedBlockade();                        // LRR 17.2c: blockaded docks give captured units back
    bool cannotCaptureFrom(int by, int owner) const;  // LRR 17.6
    int abilityDice(int p, int sys, bool plasma = true);  // extra unit-ability dice: Plasma Scoring, Trrakan Aun Zulok, Ambuscade
    void addDice(RollResult& r, int count, int need, int unit = -1);
    void raidFormation(int p, int o, int sys, int excess);
    void strikeWingAlpha(int p, int o, int sys, const RollResult& r);
    int ulCannonDice(int q, int sys) const;         // Ul the Progenitor: Elysium's Space Cannon 5 (x3)
    int zeal(int p) const;                          // extra votes (Argent)
    int geneticRecombination(int voter, int agenda);  // forced outcome, or kNoVote
    void futureSight(int outcome, const std::vector<int>& votedFor, const std::vector<int>* preds);
    void edictWon(int winner, int loser);
    bool afterActivation4(int p, int sys);          // Starlancer, Awaken, Ouranos, Crucible; true = turn ended
    void endOfTactical4(int p, int sys);            // Il Na Viroset, captured units and blockades
    void coalescence(int p, int sys);               // ground combat where Awaken put Hel-Titans
    void endOfTurn4(int p);                         // Garv and Gunn, Field Marshal Mercer
    void strategyStart4();                          // Scepter of Dominion
    bool jaeMirKan(int q, bool ask);                // Mahact agent pays the secondary's token
    void explored4(int p, int planet);              // Terragenesis, Pre-Fab Arcologies
    int distantSuns(int p, int planet, int type, int first);  // second card to choose from: the card kept
    void gainedControl4(int planet, int p, int old);  // Dart and Tai
    void unitDestroyed4(int p, UnitType t, int k, int sys, int planet);  // Devour, The Terror Between, Reanimator, Crimson Legionnaire
    void combatMods4(int p, int opp, int sys, int planet, bool space, RollMods& m);  // Arvicon Rex, Visz El Vir, Z-Grav
    void combatRoundStart4(int att, int def, int sys, int planet, bool space, RollMods mods[2]);  // Supercharge
    bool thundarian(int att, int def, int sys, int hitsA, int hitsD);
    int spaceHitsCancel(int victim, int side, int sys, int hits, int attacker = -1);  // Quantum Manipulator, The Cavalry
    int quantumManipulator(int victim, int sys, int hits, bool afb);  // (fixes 26: also against anti-fighter barrage)
    void mercer26(int p, int sys);  // (fixes 26) Field Marshal Mercer at the end of any player's turn
    void garvGunn27(int p);         // (fixes 27) Garv and Gunn at the end of any player's turn
    void mendosa27(int p, int sys);  // (fixes 27) Captain Mendosa when any player activates a system
    int sucaban27(int p, int cost);  // (fixes 27) Doctor Sucaban for any player's research; a person picks the infantry
    void dameBriar27(int victim, int sys);  // (fixes 27) Dame Briar when any player's unit is destroyed
    void rowlSarrig27(int p, int sys, int fighters, int inf);  // (fixes 27) Rowl Sarrig: each new unit at any dock
    void floatingSweep();            // (fixes 27) every blockaded floating factory destroyed (end of a turn)
    int tellurian27(int victim, int sys, int planet, int hits, int mask);  // (fixes 27) Tellurian for any player's units
    void zeuTE(int who, int sys);    // (fixes 27) Z'eu (Thunder's Edge): a command token placed - back to the reinforcements
    void iconoclastTE(int gainer);   // (fixes 27) Iconoclast (Thunder's Edge): a mech when another player gains a relic
    void foresightPickup(int q, int from, int to);  // (fixes 27) Foresight: ground forces along
    bool absoluteSynergyReady(int p) const;  // (fixes 27) Absolute Synergy offered without using the action (option 645)
    void cavalryDice(int side, int p, RollResult& r, RollKind kind);
    void spaceCombatStart4(int att, int def, int sys);  // Z-Grav Eidolon, The Cavalry
    void spaceCombatEnd4(int att, int def, int sys);
    int tellurian(int victim, int sys, int planet, int hits, int mask);
    void afterProduction4(int p, int sys, const Force& made, const std::vector<GfDrop>& drops);  // Trilossa Aun Mirik, Tungstantus
    int amalgamation(int p, int sys, const int counts[kUnitTypes]);  // resources saved
    bool riftmeld(int p, int tech);
    void replenished4(int p);                       // The Stillness of Stars
    bool hecatoncheires(int p, int planet);         // a mech and an infantry instead of a PDS
    std::vector<Option> notesToGive(int from, int to) const;  // Hubris: nobody gives Mahact their Alliance
    std::vector<Option> factionActionOptions4(int p);
    bool factionAction4(int p, Ab ab);

    // batch 5: the Council Keleres (rules_keleres.cpp, 0.21.0)
    bool asnUsed_ = false;            // Agency Supply Network used in the current action
    bool inAsn_ = false;              // ... and its extra production is running
    int execVoter_ = -1;              // Executive Order: the Keleres vote as speaker (trade goods and resources count)
    int odlynn_ = -1, odlynnGuess_ = -1;  // Odlynn Myrr used on the current agenda: by whom, and the prediction
    int odlynnUser_ = -1;  // (0.82.0) who predicted with Odlynn Myrr on this agenda (odlynn_ is cleared after the votes)
    int riderGuess_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // Keleres Rider predictions on the current agenda
    int16_t lawsOrderQuiet_[kMaxPlayers] = {};  // Law's Order: a human said "don't ask again" this round
    int16_t xanderQuiet_[kMaxPlayers] = {};     // Xander when not needed (fixes 27): the same
    int16_t carrinaQuiet_[kMaxPlayers] = {};    // Doctor Carrina when not needed (fixes 27): the same
    bool carrinaNo_ = false;                    // (fixes 27) the Deepwrought said no: the researcher picks again
    int16_t peaceQuiet_[kMaxPlayers] = {};
    int16_t caledQuiet_[kMaxPlayers] = {};      // (0.88.0) Caled outside a combat: "Not this round" (the round)
    int16_t razalkaQuiet_[kMaxPlayers] = {};    // (0.88.0, fixes 45) Razalka Gris / Magruda / Zhroth Khuvad / Garstil offered to a person for any
    int16_t magrudaQuiet_[kMaxPlayers] = {};    // player: "don't ask again this round" (the round)
    int16_t khuvadQuiet_[kMaxPlayers] = {};
    int16_t garstilQuiet_[kMaxPlayers] = {};      // Minister of Peace: the same (0.28.0)
    int8_t warSunAgeBy_ = -1;                    // 0.73.0: the first war sun technology was just gained by this player (scene to show)
    int16_t icarusQuiet_[kMaxPlayers] = {};     // Icarus Drive (fixes 24): the same
    int16_t taivraQuiet_[kMaxPlayers] = {};     // Emissary Taivra for another player (fixes 24): the same
    int16_t acamarQuiet_[kMaxPlayers] = {};     // Acamar for another player (fixes 26): the same
    int16_t mercerQuiet_[kMaxPlayers] = {};     // Field Marshal Mercer for another player (fixes 26): the same
    int16_t thundarianQuiet_[kMaxPlayers] = {}; // The Thundarian in another player's combat (fixes 26): the same
    int16_t tetherQuiet_[kMaxPlayers] = {};     // Void Tether "allow it?" (fixes 26): the same
    int16_t trilossaQuiet_[kMaxPlayers] = {};   // Trilossa Aun Mirik for another player (fixes 26): the same
    int16_t garvQuiet_[kMaxPlayers] = {};       // Garv and Gunn for another player (fixes 27): the same
    int16_t mendosaQuiet_[kMaxPlayers] = {};    // Captain Mendosa for another player (fixes 27): the same
    int16_t sucabanQuiet_[kMaxPlayers] = {};    // Doctor Sucaban for another player's research (fixes 27): the same
    int16_t briarQuiet_[kMaxPlayers] = {};      // Dame Briar for another player's units (fixes 27): the same
    int16_t clodhoQuiet_[kMaxPlayers] = {};     // Clodho for another player's exploration (fixes 28, the Augurs review): the same
    int16_t nobinQuiet_[kMaxPlayers] = {};      // George Nobin for another player's tactical action (fixes 28, the Celdauri review): the same
    int16_t kkavrasQuiet_[kMaxPlayers] = {};    // Operator Kkavras for another player's turn (fixes 28, the Cheiran review): the same
    int16_t skhotQuiet_[kMaxPlayers] = {};      // Skhot Unit X-12 for another player's discard (fixes 28, the Cymiae review): the same
    int16_t jginQuiet_[kMaxPlayers] = {};       // Jgin Faru for another player's invasion (fixes 28, the Dih-Mohn review): the same
    int16_t salQuiet_[kMaxPlayers] = {};        // Sal Gavda for another player's turn (fixes 28, the Florzen review): the same
    int16_t cordoQuiet_[kMaxPlayers] = {};      // Cordo Haved for another player's turn (fixes 28, the Free Systems review): the same
    int16_t skarvaldQuiet_[kMaxPlayers] = {};   // Skarvald & Torvar for another player's hits (fixes 28, the Ghemina review): the same
    int16_t bececeQuiet_[kMaxPlayers] = {};     // Becece for another player's production (fixes 28, the Ghoti review): the same
    int16_t durranQuiet_[kMaxPlayers] = {};     // Durran for another player's production (fixes 28, the Gledge review): the same
    int16_t udoshQuiet_[kMaxPlayers] = {};      // Udosh B'rtul for another player's influence (fixes 28, the Khrask review): the same
    int16_t merkQuiet_[kMaxPlayers] = {};       // Merkismathr Asvand at other players' combats (fixes 28, the Kjalengard review): the same
    int16_t dustQuiet_[kMaxPlayers] = {};       // Captain Dust at other players' turns (fixes 28, the Kollecc review): the same
    int16_t omniQuiet_[kMaxPlayers] = {};       // Omniscience Field at others' activations (fixes 28, the Kolume review): the same
    int16_t lucreiaQuiet_[kMaxPlayers] = {};    // Queen Lucreia at others' ground combats (fixes 28, the Kortali review): the same
    int16_t toxQuiet_[kMaxPlayers] = {};        // Tox at others' lost / drawn ground combats (fixes 28, the Kyro review): the same
    int16_t vassaQuiet_[kMaxPlayers] = {};      // Vassa Hagi at others' explorations (fixes 28, the Lanefir review): the same
    int16_t vasraQuiet_[kMaxPlayers] = {};      // Vasra Ivo at the end of others' turns (fixes 28, the Li-Zho review): the same
    int16_t logicQuiet_[kMaxPlayers] = {};      // Logic Machina after others' unit upgrades (fixes 28, the Mirveda review): the same
    int16_t walikQuiet_[kMaxPlayers] = {};      // Walik at others' production (fixes 28, the Mortheus review): the same
    int16_t lactQuiet_[kMaxPlayers] = {};       // Lactarius Indigo before others' rolls (fixes 28, the Myko-Mentori review): the same
    int16_t omenQuiet_[kMaxPlayers] = {};       // Divination before a person's own rolls (fixes 28): "roll as usual" for the round
    int16_t wraegQuiet_[kMaxPlayers] = {};      // Suldhan Wraeg before others' unit abilities (fixes 29, the Nivyn review): the same
    int16_t wardenQuiet_[kMaxPlayers] = {};     // the Voidflare Warden at activations (fixes 29): the same
    int16_t sparrowQuiet_[kMaxPlayers] = {};        // Sal Sparrow after others' movement (fixes 29, the Nokar review): the same
    int16_t davishQuiet_[kMaxPlayers] = {};     // Davish S'Norri at others' invasions (fixes 29, the Tnelis review): the same
    int16_t rondQuiet_[kMaxPlayers] = {};       // Rond Bri'ay after others' production (fixes 29, the Roh'Dhna review): the same
    int16_t yudriQuiet_[kMaxPlayers] = {};      // Yudri Sukhov at others' turns (fixes 29, the Vaden review): the same
    int16_t yvinQuiet_[kMaxPlayers] = {};       // Yvin Korduul when others gain planets (fixes 29, the Vaylerian review): the same
    int16_t solisQuiet_[kMaxPlayers] = {};      // Solis Morden at others' research (fixes 29, the Veldyr review): the same
    int16_t priestessQuiet_[kMaxPlayers] = {};  // Priestess Tuh after others' research (fixes 29, the Zealots review): the same
    int16_t zelianAQuiet_[kMaxPlayers] = {};    // Zelian A at others' invasions (fixes 29, the Zelian review): the same
    bool hyperPending_ = false;                 // (fixes 29) Hyperkinetic Ordnance played on the coming bombardment roll
    std::vector<std::pair<int, int>> impactorCommit_;  // (fixes 29) Impactor I: planet, infantry that bombarded it (they must commit)
    bool noFavor_ = false;                      // (fixes 29, the Zealots review) dsWaivers: Favor of Rhodun already weighed apart
    int16_t baggilQuiet_[kMaxPlayers] = {};     // Baggil Wildpaw after others' planets are exhausted (fixes 29, the Olradin review): the same
    int8_t insurgentTurn_ = -1;                 // (fixes 29) Insurrectionist Networking: the Olradin resolved a policy ability this turn
    bool insurgentAsk_ = false;                 //   ... and it is asked now (the end of their turn)
    bool captureAnyway_ = false;                // (fixes 28) Dreamwalkers: captures even while blockaded
    uint32_t ds3Fought_[kMaxPlayers] = {};      // (fixes 28, the Kjalengard review) the unit types each side fought this combat with (Glory)
    bool autoneticLater_[kMaxPlayers] = {};     // (fixes 28) Autonetic Memory chose the discard pile: after the draw
    int16_t tellurianQuiet_[kMaxPlayers] = {};  // Tellurian for another player's units (fixes 27): the same
    int16_t zeuQuiet_[kMaxPlayers] = {};        // Z'eu (Thunder's Edge) on another player's token (fixes 27): the same
    bool zeuBusy_ = false;
    int mutedFor_ = -1;  // (fixes 27, Xxekir Grom of Prophecy of Kings) only this player resolves abilities - the others are
                         // not asked (faction questions declined, no action cards)
    void wingTransfer(int p, int sys);          // Wing Transfer (Argent breakthrough): the tokens (fixes 26: right after activation)
    void emissaryTaivra(int p, int sys);        // Emissary Taivra (fixes 24): after p activated sys
    void icarusDrive(int c, int p, int sys);    // Icarus Drive (fixes 24): after p activated sys
    int16_t schemeQuiet_[kMaxPlayers] = {};     // (0.44.9) Deepgloom Executable's Scheming: "don't ask again this round"
    int stallNoTurn_[kMaxPlayers] = {-1, -1, -1, -1, -1, -1, -1, -1};  // (fixes 27) the Yssaril refused Stall Tactics this turn
    int16_t schemeAsked_[kMaxPlayers] = {};     // (0.44.9) ... a bot asked the Yssaril this round already
    void sharedScheming(int p);                 // Deepgloom Executable: another player borrows Scheming
    uint32_t tradeChosen_ = 0;                  // players the Trade primary refreshed this time (0.29.0)
    bool lastComponent_ = false;      // the action just taken was a component action (Suffi An)
    bool inXander_ = false;           // a payment with commodities as trade goods is running
    void councilPatronage();
    void lawsOrder(int active);
    bool artemirisToll(int p, int sys);
    int omniopiaresToll(int p, int planet) const;
    void agencySupply(int p, int sys = -1);
    bool slingRelayCan(int p, int s) const;  // (0.44.7)
    void emberColossus(int p, int s);        // (0.44.8)
    std::vector<int> pilgrimSystems_;  // 0.44.7: Pilgrimage Beacons - systems of specialty planets exhausted this action
    void pilgrimage(int p);
    void eresSiphons(int p, int sys);
    void neuroglaive(int p, int sys);
    void magenActivation(int sys);  // Magen Defense Grid (Codex): infantry with each structure in an activated system
    void contractualProduce(int q);
    bool executiveOrder(int p);
    void keleresAgendaRevealed(int agenda);
    void keleresAfterVoting();
    void keleresAgendaResolved(int outcome);
    void kuuasiHero(int att, int def, int sys);
    void suffiAnUnlock(int p, int card);
    bool suffiAnExtra(int p);
    int xanderOffer(int payer, int amount, bool influence, bool mixed);
    bool payCore(int p, int amount, bool influence, const std::string& why, bool optional, int extraInfluence, int tradeGoodsToo, bool mixed);
    void productionCore(int p, int sys, int capacityLimit, bool viaWarfare, bool shipsOnly);
    std::vector<Option> factionActionOptions5(int p);
    bool factionAction5(int p, Ab ab);

    // ---- negotiations (rules_deals.cpp) ----
    bool dealInProgress_ = false;  // components are changing hands (Pillage waits until the deal is done)
    void resetDealCounters();
    void markHostile(int a, int b);
    void clearHostile(int a, int b);
    std::vector<Option> negotiationPartners(int p) const;
    bool canNegotiate(int p) const;
    int dealFlagsFor(int p, int q) const;
    bool askDeal(int p, int q, Tag tag, const Deal* base, Deal& out);
    int askResponse(int q, const Deal& deal, bool allowCounter);
    void recordDeal(const Deal& d, int result);
    void negotiate(int p, int partner);
    void negotiateWith(int p, int q);  // (negotiate, after Black Market Dealings may have been played)
    void finishDeal(const Deal& d, int r, bool original);
    void takenBack(const Deal& d);  // (0.91.27, online) the sender took the offer back before it was answered
    void refusedEffects(const Deal& d);
    bool executeDeal(const Deal& d);
    void breakPromise(Promise& p, const std::string& how);
    void keepPromise(Promise& p);
    void promiseActivate(int p, int sys);
    void promiseCombat(int att, int def, int sys);
    void promiseVote(int p, int agenda, int outcome, int votes);
    void promiseEndOfTurn(int p);
    void promiseUsedAgent(int owner, int beneficiary);
    // Who may use this faction's agent for player b: b itself (own agent or
    // Ssruu), else a player who promised b its agent in a deal; -1 = no one.
    int agentUser(int b, const char* factionKey) const;
    // Before / after asking 'user' about an agent for 'b' (marks the question
    // and the promise as kept).
    void agentFor(int user, int b) { curFor_ = user != b ? b : -1; }
    void agentDone(int user, int b);
    void agentUsedFor(int owner, int q);  // (fixes 28) an agent used on another player: a promise to them kept
    void promiseRoundEnd();
    void loansDue();
    void agendaNegotiations(const std::vector<int>& order);
    void pillageCheck(int p);  // Pillage (Mentak) after p gains trade goods or resolves a transaction

    // ---- personalities (rules_personality.cpp, 0.12.0) ----
    void setupPersonalities();
    void bfChange(int bot, int toward, float amount);    // raw change (locked while a betrayal is armed / active)
    void bfEvent(int bot, int toward, float weight);     // + archetype gain x weight
    void bfEveryone(int toward, float weight);           // every other bot
    void persTurnStart(int p);
    void persEndOfTurn(int p);
    void kingslayEndOfTurn(int p);
    void persRoundEnd();
    void persActivate(int p, int sys);
    void persMoveNear(int p, int sys);
    void persCombatStart(int att, int def, int sys, int planet);
    void persSpaceCombatEnd(int att, int def, int sys);
    void persControl(int planet, int oldOwner, int p);
    void persDealRefused(const Deal& d);
    void persDealMade(const Deal& d);
    void persCeasefire(int owner, int holder);  // (0.91.55) holder played owner's Ceasefire against them (deal memory)
    void persOffered(const Deal& d);
    void persPromise(const Promise& p, bool kept);
    void persLoanUnpaid(int by, int to);
    void persVotes();
    void giveBetrayal(int bot, int target);
    void announceBetrayal(int bot, int target, int kind, int arg);  // kind = Betrayal
    void betrayalDone(int bot, bool completed);
    int persShips_[2] = {0, 0};  // non-fighter ships at the start of the current space combat (Scavenger)
    int persCombatKey_ = -1;     // the last attack counted (one grudge per attack)

    // ---- Absol's Agendas (rules_absol.cpp, 0.81.0) ----
    bool absolOn() const { return (G.modules & kModAbsol) != 0; }
    bool sciencesMinister(int p) const {  // Minister of Sciences (PoK or Absol's): no resources for the Technology card's research
        if (lawOwner(G, "minister_sciences") == p) return true;
        const Law* l = absolLaw(G, "absol_minssci");
        return l && l->owner == p;
    }
    // the player who cast the most votes for outcome o (ties: the speaker decides; exclude = "the other player"), -1 none
    int absolTop(int a, int o, const std::vector<int>& votedFor, const std::vector<int>& votes, int exclude = -1);
    // the players who voted for o, most votes first (ties: voting order)
    std::vector<int> absolVotersByMost(int o, const std::vector<int>& votedFor, const std::vector<int>& votes) const;
    bool absolAbstained(int q, const std::vector<int>& votedFor, const std::vector<int>& votes) const;
    bool absolVoting(int q, const std::vector<int>& votedFor) const;
    void absolEmergencyDone();  // an Emergency Session's extra agenda is over: discard that copy
    bool absolPoliticalSecretUsable(int p) const;              // holds another player's Political Secret whose owner has a ready planet
    int absolPoliticalSecret(int p, bool exec, bool absolGov);  // plays them while casting votes: the votes gained  // a voting player (8.16a): could vote, or voted
    // p gives 1 promissory note from their hand (their choice) to `to` / to one of `to` (their choice); false if they can't
    bool absolGiveNote(int p, int to, const std::string& why);
    bool absolGiveNoteToOneOf(int p, const std::vector<int>& to, const std::string& why);
    void absolLockCard(int card, const std::string& why);  // "Exhaust the <card> strategy card": nobody may choose it next round
    void absolResolve(int a, int o, const std::vector<int>& votedFor, const std::vector<int>& votes);
    void absolLawOutcome(int a, int o, const std::vector<int>& votedFor, const std::vector<int>& votes);
    void absolDirectiveOutcome(int a, int o, const std::vector<int>& votedFor, const std::vector<int>& votes);
    void absolLawLeaves(const Law& l, bool discarded);  // a law discarded (or taken out of play by Miscount Disclosed)
    bool absolRevealSkip(int a);             // an Emergency Session revealed: set aside, another agenda is revealed
    int absolRevealFromBottom();             // reveal from the bottom of the deck until a law (the others are shuffled back)
    void absolAgendaPhaseStart();            // Judicial Abolishment (For)
    void absolAgendaPhaseEnd();              // Emergency Sessions are discarded
    void absolPending(const PendingEffect& pe, int q);  // effects at the start of the next strategy phase
    bool absolCardLocked(int p, int card) const;        // the strategy card can't be chosen by p now
    bool absolChecksKeep(int p, int card);              // Checks and Balances (For): a token holder keeps the card
    void absolStrategyEnd();                 // Imperial Arbiter, Affirmation of Divine Right
    bool absolMinisterFree(int p, int card) const;      // the Ministers: a secondary without a command token
    bool absolActivated(int p, int sys);     // Articles of War / Minister of Peace (Absol); true = the turn ends
    void absolTurnStart(int p);              // Enforced Travel Ban / Nexus Sovereignty: ignore them this turn?
    void absolTurnEnd(int p);
    void absolAfterTactical(int p, int sys); // Minister of Exploration (Absol)
    void absolOptions(int p, std::vector<Option>& opts);  // Minister of War (Absol): component action 3020
    bool absolMinisterWar(int p);
    void absolProduced(int p, int sys, const int counts[kUnitTypes]);  // Prophecy of Ixth (Absol)
    void absolPdsPlaced(int p, int planet);  // Homeland Defense Act (For): one more PDS
    bool absolExplorePay(int p, int planet); // Preservation of Historical Sites (For): influence to explore; false = no exploring
    void absolSpeakerTaken(int q);           // Term Limits: a token for the new speaker
    bool absolCanBeSpeaker(int q) const;     // Political Censure / Term Limits
    void absolSetSpeaker(int q, const std::string& why);  // the speaker token goes to q (if q may take it)
    bool absolScoreInstead(int p, int obj);  // Minister of Antiquities (Absol): a relic instead of the public objective
    void absolStatusDraws(std::vector<int>& draws);       // Minister of Policy (Absol): the draw step
    void absolSecretDiscarded(int p, int obj);            // Search Warrant (Absol): a token holder may take it
    void absolControlChanged(int planet, int oldOwner, int newOwner);  // Ixthian Artifact (Against)
    void absolStatusEnd();                   // Minister of War readies
    void absolMovedThrough(int p);                         // Wormhole Reconstruction (For): a commodity for the token holders
    bool absolViaWormhole_ = false;                        // (this movement: a ship came through a wormhole)
    void absolSpending(int p);                             // Discretionary Spending (For): one player's purchases
    void ixthianFails();                                   // Ixthian Artifact rolled low (PoK and Absol)

    // ---- promissory notes (rules_notes.cpp) ----
    void giveNote(int from, int to, int note);
    void returnNote(int holder, int note);
    void receiveNote(int p, int note);
    bool playNoteWindow(int holder, int type, int owner, const std::string& prompt);
    void supportForTheThroneCheck(int p, int sys);
    void tradeAgreement(int owner);
    bool ceasefire(int active, int sys);

    // ---- helpers (rules_common.cpp) ----
    std::string pn(int p) const { return playerName(G, p); }
    // 0.30.0: a feed line kept out of the game log (EventKind::Note), so old saves replay unchanged
    void feedNote(int player, const std::string& text);
    std::string sysName(int s) const;
    std::string planetName(int pl) const;
    void say(int p, const std::string& text, int sys = -1);
    void event(EventKind kind, int p, const std::string& text, int sys = -1, int planet = -1);
    // (0.69.0, display only - the map sounds) ground forces of p landed on pl: the event also says whether it is an
    // invasion (hostile: another player's planet or units there; other = that player), whether the landing is defended
    // (count 1: their ground forces are on a planet it goes to) and unit = Mech when mechs come down (else t). `sum`
    // gives the last two for the whole landing in the system (bit 0 defended, bit 1 mechs); -1 = this planet alone.
    void landEvent(int p, int sys, int pl, UnitType t, int sum, const std::string& text);
    bool defendedAgainst(int p, int pl) const;  // another player's ground forces are on pl (not coexisting)
    int pick(int p, Tag tag, const std::string& prompt, std::vector<Option> opts, const std::string& context = "",
             bool onMap = false, bool onPlanets = false);
    std::vector<int> pickMany(int p, Tag tag, const std::string& prompt, std::vector<Option> opts, int minPick,
                              int maxPick, const std::string& context = "", bool onPlanets = false);
    bool yesNo(int p, Tag tag, const std::string& prompt, const std::string& context = "");
    // Pay a cost. Returns false if the player can't (or, when optional, won't) pay.
    // mixed: each planet may pay its resources or its influence (Freelancers).
    bool pay(int p, int amount, bool influence, const std::string& why, bool optional, int extraInfluence = 0,
             int tradeGoodsToo = 0, bool mixed = false);
    void gainVP(int p, int n, const std::string& why);
    void loseVP(int p, int n, const std::string& why);
    void gainTokens(int p, int n, bool redistribute, const std::string& why, const std::string& prompt = "");
    int tokensInPools(int p) const;
    int tokensOnBoard(int p) const;
    int reinforcementTokens(int p) const;
    void placeTokenFromReinforcements(int p, int sys, const std::string& why);
    void chooseRemovals(int p, int sys, int count, int mask, const std::string& why);
    void checkEliminations();
    void eliminate(int p);
    void addUnits(int p, UnitType t, int k, int sys, int planet);
    void destroyUnits(int p, UnitType t, int k, int sys, int planet, int byPlayer, const char* how);
    void setControl(int planet, int p);
    void researchTech(int p, int tech, bool researched = true);
    void warSunAgeCheck();  // 0.73.0: the War Sun scene (display only), after the research is announced
    void exhaustTech(int p, const char* key);
    bool techReady(int p, const char* key) const;
    bool owns(int p, const char* key) const;
    void checkWin();
    void removeExcessCapacity(int p, int sys);
    // 0.61.1 (fixes 32, LRR 23.4a): take one of p's units of type t back off the board (a system without their command token) so it can
    // be placed in destSys at once - the player picks which (optional: may decline). True when one went back to the reinforcements.
    bool reclaimUnit(int p, UnitType t, int destSys, bool optional);
    void reclaimForPlacement(int p, const int* counts, int destSys);  // ... as many as the counts go past the reinforcements
    int piecesFree(int p, UnitType t) const;   // (0.61.2, fixes 33) pieces in the box (not on the board, captured or on a card)
    bool pieceFor(int p, UnitType t, int sys);  // (fixes 33) a piece for a swap - from the box, or taken back off the board
    void enforceFleetLimit(int p);  // remove ships beyond the fleet pool
    void enforceFleetIn(int p, int sys);

    // ---- setup and rounds (rules_round.cpp) ----
    void setupGame();
    void galaxyDraft(const std::vector<int>& factionBySeat);  // setup: players place the dealt system tiles
    void relicUsedEvent(int p, int relic, bool purge);         // EventKind::RelicUsed
    void setupFaction(int p);
    void keleresStartingTechs(int p);
    void strategyPhase();
    void actionPhase();
    bool takeTurn(int p, bool secondAction, bool mayPass = false);  // mayPass: an extra action in their own turn (0.46.1)
    void endTurnStep(int p);  // (fixes 53) a person's turn ends when they say so
    void endOfTurn(int p);
    void statusPhase();
    void agendaPhase();
    void revealObjective();

    // ---- tactical action (rules_tactical.cpp) ----
    void tacticalAction(int p);
    void movement(int p, int sys);
    void spaceCannonOffense(int p, int sys);
    CannonGuns cannonGuns(int q, int p, int sys) const;  // q's space cannon offense in p's tactical action (fixes 25: Myru Vos asks too)
    // 0.44.5 (fixes 9): Graviton Laser System / Antimass Deflectors with every space cannon shot at ships
    bool askGraviton(int q, int target, int sys);
    void cannonHits(int target, int sys, int hits, int mask, bool gls, const std::string& why, int q);
    int antimass(int q, int target) const;
    void invasion(int p, int sys);
    void production(int p, int sys, int capacityLimit, bool viaWarfare, bool shipsOnly = false);
    void integratedEconomy(int p, int planet);
    void checkFloatingFactories(int sys);
    void endTactical();

    // ---- combat (rules_combat.cpp) ----
    void crownOfThalnos(int p, int sys, int planet, RollResult& r);
    RollResult rollUnits(int p, const Force& f, RollKind kind, int modifier, int extraDice, int fighterBonus = 0,
                         const RollMods* mods = nullptr);
    void rerollDice(int p, RollResult& r, bool allDice);
    void afterUnitRoll(int roller, int target, int sys, RollResult& r, const char* what);
    void reportRoll(int p, int sys, const std::string& what, const RollResult& r, bool low = false);  // (low: the dice under need are the hits - 0.91.15)
    void neutralHits(int sys, int planet, int hits, int mask, const std::string& why, int attacker);  // Thunder's Edge
    void assignHits(int victim, int sys, int planet, int hits, int mask, const std::string& why, int attacker);
    void assignHitsCore(int victim, int sys, int planet, int hits, int mask, const std::string& why, int attacker);
    void spaceCombat(int attacker, int defender, int sys);   // (fixes 31: the LRR 61.7 bookkeeping round the two below)
    void groundCombat(int attacker, int defender, int planet);
    void spaceCombatRun(int attacker, int defender, int sys);
    void groundCombatRun(int attacker, int defender, int planet);
    void combatSecretsFlush(size_t mark);
    std::vector<int> retreatOptions(int p, int sys) const;
    void doRetreat(int p, int from, int to);
    void retreatCargo(int p, int from);  // (0.54.0) ground forces from the planets go along
    void combatWon(int winner, int loser, int sys, bool space);
    void combatStart(int attacker, int defender, int sys, int planet);
    void bombardment(int p, int sys);
    void spendTokensForObjective(int p, int count, const std::string& why);

    // ---- Twilight's Fall (rules_tf*.cpp, 0.89.0; docs/design/twilights_fall.md) ----
    bool tfOn() const { return (G.modules & kModTwilight) != 0; }
    bool tfab(int p, const char* factionKey, int ab) const;  // an ability: in Twilight's Fall its card (kTfAbilities), else the faction's
    int tfAsk(int p, Ab ab, int value, const std::string& prompt, std::vector<Option> opts, const std::string& context = "");
    bool tfYes(int p, Ab ab, int value, const std::string& prompt, const std::string& context = "");
    std::string tfCardLine(TfDeck d, int c) const;
    void tfSetupGame();
    void tfStartingDraft(std::vector<int>& homeFaction);
    void tfDetermineKings();
    void tfSetupFaction(int p);
    void tfSetupDecks();
    void tfInauguralSplice();
    int tfDraw(TfDeck d);
    void tfShuffleBack(TfDeck d, int c);
    bool tfOwnsAny(int p, TfDeck d, int c) const;
    void tfApplyUpgrades(int p);
    void tfFloatingCheck(int p);  // Floating Factories gained / lost: the space docks move
    bool tfGain(int p, TfDeck d, int c, const std::string& why);
    bool tfReveal(int p, const std::string& when);  // the Veiled Heart variant: reveal face-down cards (true if any were revealed)
    bool tfHasHidden(int p) const;
    void tfLose(int p, TfDeck d, int c, bool toDeck, const std::string& why, bool handedOver = false);  // handedOver: to another player
    void tfGained(int p, TfDeck d, int c);
    void tfSpliced(int p);
    void tfBonePicked(int p);
    void tfFactionTech(int p, int which);
    void tfGainTechnology(int p, const std::string& why);
    std::vector<bool> tfSplice(TfDeck d, int initiator, std::vector<int> order, int extraCards, const std::string& why);
    std::vector<int> tfSpliceOrder(int initiator, const std::vector<int>& participants) const;  // the initiator, then to the right
    // strategy cards (rules_tf_sc.cpp)
    void tfStrategicAction(int p, int card);
    void tfPrimary(int p, int card);
    bool tfSecondary(int q, int card, int initiator);  // true = q used it (splice cards: q participates)
    void tfTyrannus(int p);
    void tfCivitas(int p, bool primary);
    void tfCalamitasProduction(int p, int sys);
    void tfAeterna(int p, bool primary);
    // the benediction phase and the edicts
    void tfBenediction();
    void tfResolveEdict(int tyrant, int edict);
    void tfDestroyPick(int p, int sys, int k, int byPlayer, const std::string& why);
    void tfStatusPhase();      // genomes and exhausted abilities ready; Censure goes at the end of the status phase
    bool tfCensured(int p) const { return tfOn() && G.tf.censure == p; }
    // genomes (agents) and paradigms (heroes)
    bool tfGenomeReady(int p, const char* factionKey, int nth = 0) const;  // the genome with that faction's agent's ability
    bool tfExhaustGenome(int p, const char* factionKey, int nth = 0);  // false: Shatter cancelled its effect
    bool tfGenomeReadyIdx(int p, int g) const;  // (also the Clever Genome)
    void tfExhaustGenomeIdx(int p, int g);
    void tfReadyGenome(int p, int g);
    void tfGenomeExhausted(int p, int g);  // Temporal Command Suite
    int tfExperimental(int p, int amount, const std::string& why);  // Experimental Genome: infantry removed, the resources spent less
    bool tfExperimentalBusy_ = false;
    void tfValiant(int p, UnitType t, int sys, int planet);          // Valiant Genome
    void tfHyper(int p);                                            // Hyper Genome
    void tfTurnOptions(int p, std::vector<Option>& opts);           // the action list: paradigms' ACTIONs, the Hyper Genome
    bool tfParadigmAction(int p, int x);                            // a paradigm's ACTION (false: cancelled)
    void tfPoison();                                                // Poison of the Nefishh (end of the status phase)
    void tfPrimaryStandalone(int p, int card);                      // a strategy card's primary outside a strategic action
    void tfSecondaryStandalone(int q, int card);
    bool& tfFreeProduction_ = G.tf.freeProduction;                  // Sanction of the Quieron: this PRODUCTION costs nothing
    bool tfParadigmHeld(int p, const char* heroKey) const;
    void tfPurgeParadigm(int p, const char* heroKey);
    bool tfCaged(int p, const char* heroKey) const;  // p holds that hero's paradigm (remembers it: purgeHero purges it)
    void tfHeroFirst(int p, int leader);
    void tfLeaderSync();
    int tfOwnerOf(int ab) const;                     // the player who owns this ability card (-1 none)
    int tfStatusTokens(int p) const;                 // command tokens more in the status phase (Inheritance Systems)
    void tfGainedControl(int planet, int p, int old);  // after p gains control of planet (Liberate, ...)
    void tfAfterMove(int p, int sys);                // after p moves ships into sys (Stymie, Overwatch, ...)
    void tfCaptureDestroyed(int p, UnitType t, int k, int sys, int planet);  // Amalgamation, Vortexer
    void tfCombatMods(int p, int opp, int sys, int planet, bool space, RollMods& m);
    void tfUnitDestroyed(int p, UnitType t, int k, int sys, int planet, int byPlayer);
    void tfAfterActivate(int p, int sys);
    void tfStartOfTurn(int p);
    void tfStatusStart();
    void tfScored(int p, int obj);
    void tfSingularity(int owner, int victim);  // place a singularity token (once per combat)
    uint8_t tfSingUsed_ = 0;                    // ... used this combat (bit per token)
    void tfCombatRoundStart(int att, int def, int sys, int planet, bool space, RollMods mods[2]);
    // action cards (rules_tf_ac.cpp)
    bool tfCardPlayable(int p, int card, const WinCtx& c) const;
    bool tfComponentUsable(int p, int card) const;
    bool tfResolve(int p, int card, const WinCtx* c);
    std::vector<int> tfNeighboursOf(int p) const;
    bool tfOthersIn(int p, int sys) const;  // another player's (or neutral) units there
    std::vector<int> tfLocustTargets(int p, int lastSys, int lastOwner) const;
    bool tfShattered(int p, int genome);                                    // Shatter on a genome: true = no effect
    int tfDivinity(int p, UnitType t, int k, int sys, int planet, int byPlayer);  // Divinity: units saved (0 / 1)
    void tfDestroyedWindow(int p, UnitType t, int sys, int planet, int byPlayer);  // Lash, Atomize
    void tfCannonStep(int p, int sys);                                      // Trine
    bool tfConverge(int q, int target, int sys, bool defense);
    bool tfFeint(int who, int opp, int sys);
    bool tfMeteor(int p, int sys, int over);
    void tfComponentResolved(int p, int card);                              // Twinning
    void tfProduced(int p, int sys, const int* counts, const std::vector<GfDrop>& drops);      // Production Biomes, Lakoe's Roots
    void tfRetreated(int p, int from, int to);                              // Linkship
    void tfWonGround(int winner, int sys);                                  // Analyzer
    void tfGuildAgents(int p, int sys);                                     // Guild Agents (after a move)
    bool tfTriune(int p, int card);  // Triune: another player cancels p's card (true)
    void tfBoneReroll(int p, int sys, RollResult& r);  // Bone Picked Clean: reroll a mech's dice
    void tfNightbloom(int p, int from, int to);  // Nightbloom: production where it started and on its way
    void tfDragonFreed(int p, int sys, int firedAt);  // The Dragon, Freed: bombardment of every planet in and next to its system
    int32_t tfGuildSeq_[kMaxPlayers] = {};                                  // ... once per action
    int tfSpliceWindow(Win w, int initiator, int deck, uint16_t participants);  // bits: 1 Reverse, 2 Engineer, 4 Manipulate, 8 Thieve
    uint8_t tfTrine_ = 0;         // Trine: these players' space cannon reach 2 systems this step
    int tfManifest_ = 0;          // Manifest: this production costs 3 less
    bool tfStasis_ = false;       // Stasis: the turn starting now ends at once
    uint16_t tfSpliceMask_ = 0;   // the players in the splice whose window is open
    bool tfTwinning_ = false;

    // ---- strategy cards (rules_strategy.cpp) ----
    void strategicAction(int p, int card);
    void primaryAbility(int p, int card);
    void secondaryAbility(int p, int card);
    void leadership(int p, bool primary);
    void leadershipCore(int p, bool primary);
    void diplomacy(int p, bool primary);
    void politics(int p, bool primary);
    void construction(int p, bool primary);
    void trade(int p, bool primary);
    bool tradeX1(int p, std::vector<int>& done);  // 0.17.0: the community X-1 (Setup::trade bit 3); true = the offer was asked
    void replenished(int p, int gained = 0);  // gained: how many commodities (Siphon)
    void warfare(int p, bool primary);
    void technology(int p, bool primary);
    void imperial(int p, bool primary);
    bool researchStep(int p, int resourceCost, const std::string& why, int exclude = -1);
    bool specialistCompounds(int p, int cost);        // Jol-Nar breakthrough (Thunder's Edge)
    int onlyColour_ = -1;
    bool onlyGeneric_ = false;   // researchStep: generic technologies only (Visionaria Select)
    bool inTriad_ = false;
    bool inCustodia_ = false;
    bool inOcean_ = false;                            // pay(): The Triad already offered                             // researchStep: only this colour (Specialist Compounds)
    void readyPlanets(int p, int n);
    // allowMonument (0.82.0): Monuments+'s Construction primary - the player's monument is one of the structures
    void placeStructure(int p, int sys, bool allowDock, bool allowPds, bool optional, const std::string& prompt = "", bool allowMonument = false);

    // ---- Monuments+ (rules_monuments.cpp, 0.82.0) ----
    bool monumentsOn() const { return (G.modules & kModMonuments) != 0; }
    // coexistence (Thunder's Edge; 0.82.0: Monuments+ brings it too - Flaah Orbitals, Nefishh Projector)
    bool coexistOn() const { return (G.modules & (kModThundersEdge | kModMonuments | kModTwilight)) != 0; }  // (0.89.0: Twilight's Fall)
    void giveMonument(int p);                                                      // their monument unit (setup / refreshUnits)
    std::vector<Option> monumentSpots(int p, bool reinforcementsOnly, int onlySys = -1);  // where it may go now (option ids)
    void placeMonument(int p, int id);                                             // at a monumentSpots() option
    void monumentLine(int p);                                                      // Construction: "If your monument is not on the board, you may place it."
    // the monuments' abilities (rules_monuments2.cpp). Questions: Tag::MonumentAbility, Decision::ability = the card (kMonuments
    // index), Decision::value = MonAsk (below)
    int mpick(int p, int card, int ask, const std::string& prompt, std::vector<Option> opts, const std::string& context = "",
              bool onMap = false, bool onPlanets = false);
    std::vector<int> mpickMany(int p, int card, int ask, const std::string& prompt, std::vector<Option> opts, int minPick, int maxPick,
                               const std::string& context = "", bool onMap = false);
    bool myes(int p, int card, int ask, const std::string& prompt, const std::string& context = "");
    void monEvent(int p, int card, const std::string& text, int sys = -1, int notice = 0, int amount = 0);  // the ability's banner and feed line
    std::string monName(int card) const;                                     // the monument unit's name ("Flaah Orbitals")
    void monExhaust(int p, int card);                                        // exhaust the monument card
    std::vector<Option> monActionOptions(int p);  // component actions on monument cards: 3100 + card (Argent, Titans, Yin)
    bool monAction(int p, int card);
    void monTurnStart(int p);        // L1Z1X, Nomad, Saar (their turn); Mentak (anyone's)
    void monTurnEnd(int p);          // N'orr: another structure instead; the Panopticon
    void monPassed(int p);           // Arborec: an infantry on a planet in or next to the system
    void monActivated(int p, int sys);  // Creuss: hits in the systems with wormholes next to it
    void monStatusStart();           // Mahact: a command token from the system into the fleet pool
    void monAgendaStart();           // Winnu: the vault
    void monAgendaResolved(int outcome, const std::vector<int>& voted, const std::vector<int>& counts, const std::vector<int>* guessed);  // Jol-Nar, Xxcha
    // every outcome each player predicted on the agenda being resolved: riders, Keleres / Kyro / Edyn Riders, Council Black Site
    // (Tarrock), Galactic Threat, Odlynn Myrr, Radiance, Unity Algorithm (0.82.0, owner: "check if other cards allow predictions")
    void allPredictions(std::vector<int> out[kMaxPlayers], const std::vector<int>* preds) const;
    std::string monVoteHint(int p) const;  // Palatine Obelisk / Glory Furnace: what exhausting the monument's planet adds to a vote
    // (0.82.0) Monuments+'s cards (rules_monuments3.cpp): Festival, Rebel Bombing, Renovation; Cathedral of Ixth, Minister of Culture
    std::vector<Option> festivalPlanets(int p) const;
    std::vector<Option> rebelTargets(int p) const;
    std::vector<int> renovationTypes(int p, int planet, int sys, UnitType out) const;
    std::vector<Option> renovationChoices(int p) const;
    bool monComponentUsable(int p, int card) const;
    bool monResolve(int p, int card, const WinCtx* c);
    void monLawResolve(int a, int o);
    void cathedralCheck();  // the Cathedral of Ixth's points follow the monuments on its planet (before every question)
    void monLawEntered();            // Keleres: a command token onto the card
    int monVotes(int p, const std::vector<int>& spent);  // Letnev, Muaat: votes added when the monument's planet votes
    void monActionCardPlayed(int p);  // Yssaril
    int monInfantryPlaced(int p, int planet, int k);  // Sol: how many of them go to the Cenotaph's planet instead (placed there)
    bool monDeploy(int p, int planet);  // Vuil'raith: DEPLOY when p gains control of a planet with structures
    void monStructureDestroyed(int byPlayer, int owner);  // Nekro: "M" / "Z" onto the owner's monument card
    void monPlaced(int p);           // N'orr: "When you place your monument" - 3 infantry / fighters
    void panopticonCheck();          // Empyrean: a blockaded Panopticon is destroyed
    bool monCommandToken(int p, int sys, bool activation);  // Keleres: the token from the card instead (true = used)
    bool monCoexist(int p, int q, int planet);  // Naalu: the committed infantry coexist instead (true = no combat)
    int monSolCommit(int p, int planet);  // Sol: committed infantry to the Cenotaph's planet instead (how many)
    void freeportTrade(int from, int to, const std::vector<int>& units);  // Hacan: units given in a deal (system * 16 + type)
    bool monCaptureStructures_ = false;  // (She Consumes Worlds: structures captured "as if it were a non-fighter ship")
    int monSolBusy_ = 0;                  // (the Cenotaph's own placement doesn't ask again)
    int curPlanet_ = -1;                  // (0.82.0) a planet the question is about, copied into Decision::planet (for the AI)
    // (0.82.1) Thunder's Edge's monuments (rules_monuments4.cpp)
    void monStationPlace(int p, int sys);             // Seraph Data Center: its station card into the system it stands in
    void monStationRemove(int p);                     // ... out of play
    void monStationLost(int planet, int old, int by); // "When you lose control of this station, destroy it and produce 2 hits"
    void monSync();                                   // stations follow their monuments; a Pelagion that left its planet is noted
    void monCheckpoint();                             // monSync, then the Pelagion's space combats (safe points only)
    bool pelagionBlocks(int p, int sys) const;        // The Pelagion: p's ships don't trigger space combat there
    void pelagionCombats(int sys, int owner);
    void monBreachActive(int by, int sys);            // Veils of Lost Creuss: a breach became active
    void monActivatedTE(int p, int sys);              // Epiphany (control tokens), Epiphany Hollow (puppets' infantry)
    bool epiphanySkip(int p);                         // research: a token off the Epiphany skips a prerequisite
    void epiphanyPlot(int p);                         // ... or a non-Firmament token onto a plot card
    std::vector<int> linkhubDestinations(int s) const;
    void monTacticalEnd(int p, int sys);              // Sor Tek Linkhub: move a structure in a space area
    std::vector<std::pair<int, int>> pelagionPending_;  // (system, the Pelagion's owner) - removed, combats to resolve
    bool pelagionNoCombat_ = false;                   // (this tactical action's space combat didn't happen: the Pelagion)
    // (0.82.2) Discordant Stars' monuments, batch 1 (rules_monuments5.cpp)
    int monProductionDiscount(int p, int sys) const;  // Zha'Ren Foundry: 2 cheaper in its system
    void monProduced(int p, int sys, const Force& made);  // Anvil of Atlas: 1 trade good for non-fighter ships produced there
    void monActivatedDS(int p, int sys);              // Jatta's Palace, Nightfall Fortress
    void monAfterDiplomacy(int p);                    // Diplomatic Enclave: its planet readied
    bool adoCitadel(int side, int other, int sys, int round) const;  // Ado Citadel: side doesn't roll in round 1 there
    int perditionHits(int q, int sys, const RollResult& r) const;    // Perdition Array: space cannon hits that can't be canceled
    bool twilightThroneReady(int p, int* planet = nullptr) const;
    void twilightThrone(int p);                       // Twilight Throne: a mech on its planet, free (option 647)
    void monGroundCombatStart(int att, int def, int planet);  // ... offered at the start of a ground combat there
    void monUnitsDestroyed(int p, UnitType t, int k, int sys);  // Queen's Rest: a roll owed for each unit lost there
    void queenResolve();
    struct QueenRoll {
        int p, sys, t;
    };
    std::vector<QueenRoll> queenPending_;
    bool queenBusy_ = false;
    // (0.82.3) Discordant Stars' monuments, batch 2 (rules_monuments6.cpp)
    void monPendingResolve();                         // Queen's Rest rolls, Gravelord's Keep fighters (safe points)
    void monOmenUsed();                               // Gravelord's Keep: an omen die was used - a free fighter owed
    void keepResolve();
    void monActivatedDS2(int p, int sys);             // Flotilla Cyclotron: +1 move to the ships in its system
    void monReplenished(int p);                       // Bounty Brokerage: 1 of their commodities
    void coveTake(int p, int sys, int k, int overBefore);  // Corsairs' Cove: k fighters just produced onto the card instead
    void monTurnStartDS(int p);                       // Corsairs' Cove (fighters off the card), Dawnstar HQ (a coexisting unit)
    bool mirrorforgeAction(int p, int card, int sys);  // Mirrorforge: pull ships next to it into its system, then a space combat
    bool conclaveExplore(int p, int planet);          // AI Conclave: this planet explored instead (true = done)
    void dawnstar(int loser, int winner, int planet);  // Dawnstar HQ: lost the ground combat there - destroy every unit there
    void hoardMark();                                 // Aylor Raider Hoard: trade goods spent during a space combat
    void hoardCheck(int sys);
    void monAfterLeadership(int p);                   // Independence Tower: promissory notes revealed for command tokens
    void relayCommit(int p, int sys);                 // Hyperlane Relay: ground forces from its planet to dock planets here
    int keepPending_ = 0;
    int hoardTg_[kMaxPlayers] = {}, hoardGain_[kMaxPlayers] = {};
    int tgGained_[kMaxPlayers] = {};                  // trade goods gained so far (gainTG) - the Hoard's bookkeeping
    // (0.82.4) Discordant Stars' monuments, batch 3 (rules_monuments7.cpp)
    void monAfterMovement(int active, int sys);       // Shades' Den: captured units from the sheet into its system
    void monExploredDS(int p, int planet);            // Tucc Academy: DEPLOY into coexistence on a planet another player explored
    void monCombatWon(int winner, int loser, int sys);  // Krotas Bannerhall: a command token each
    void libraryUse(int p, int missing[4]);           // Forbidden Library: 1 prerequisite of a colour near it
    void kyroResolve();                               // Kyro Reliquary: destroyed - onto a planet of theirs near it, a relic
    std::vector<std::pair<int, int>> kyroPending_;    // (player, system it was destroyed in)
    void monPassedDS(int p);                          // Wonell's Bastion: a chain of space cannon systems, then a shot
    void monTurnStartDS3(int p);                      // Verdant Halo: laws blank for 1 player this turn
    void rhodunFlip(int p);                           // the Rhodun's card: Vault of New Phrad <-> Reliquat Unleashed
    bool rhodunCanFlipBack(int p) const;              // ... "Flip this card at any time" (free option 648)
    void monActivatedDS3(int p, int sys);             // ... the Vault flips when its system is activated
    void rhodunCombatStart(int a, int b, int sys);    // ... back to the Vault at a combat it helps in
    // (0.89.88) Twilight's Fall's monuments (rules_monuments_tf.cpp; the kings get their cards with fixes 46 - giveMonument)
    void tfmGroundCombatStart(int att, int def, int planet);  // The Serrated Throne (DEPLOY + 2 hits), The Crown of Thorns (1 hit)
    void tfmGroundCombatOver(int planet);                     // ... a Serrated Throne on a planet its owner didn't take is destroyed
    void tfmTacticalStart(int p, int sys);                    // The Starlit Redoubt (whose mechs get +1), Caracas (capacity 1)
    void tfmCombatMods(int p, int sys, RollMods& m);          // ... the Redoubt's +1 to the mechs allowed
    void tfmSpliced(int p);                                   // Aura Vault: a command token from the reinforcements onto the card
    int tfmCancelHits(int victim, int sys, int planet, int hits, int mask);  // ... tokens off the card cancel hits (the hits left)
    bool tfmCathedral(int p, int k, int sys);                 // The Flesh Cathedral: infantry destroyed in its system are captured
    int tfmCathedralSpend(int p, int sys, int cost);          // ... captured infantry spent as resources producing there (how many)
    bool tfmCardUsable(int p, int card) const;                // Dematerialize, Materialize (the Twilight's Fall deck, with Monuments+)
    bool tfmResolve(int p, int card);
    int tfmPick(int p, int card, int ask, const std::string& prompt, std::vector<Option> opts, const std::string& context, int sys, int planet,
                int amount);  // (a Tag::MonumentAbility question that also names the system / planet / amount, for the AI)
    int valiantQuiet_[kMaxPlayers] = {};       // (0.89.89) a person's "not again in this battle" for the Valiant Genome (round * 4096 + system + 1)
    int experimentalQuiet_[kMaxPlayers] = {};  // (0.89.89) ... "not again this round" for the Experimental Genome (round + 1)
    int redoubtQuiet_[kMaxPlayers] = {};   // (the Starlit Redoubt: a person's "same for the rest of this round" - the round, and the
    uint16_t redoubtPref_[kMaxPlayers] = {};  //  players they allow then)

    // ---- objectives (rules_objectives.cpp) ----
    void scoringStep();
    bool scoreObjective(int p, int obj);  // handles spending; returns true if scored
    bool payObjectiveCost(int p, int obj);  // what scoring it costs (discards, spending); false = can't
    std::vector<int> scorablePublic(int p) const;
    std::vector<int> scorableSecrets(int p, ObjPhase phase) const;
    void actionSecret(int p, const char* key);  // score an action-phase secret now, if held
    void drawSecret(int p);
};

}  // namespace ti
