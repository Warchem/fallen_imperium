#include "game/tutorial.h"

#include "engine/data.h"
#include "engine/personality.h"
#include "engine/state.h"
#include "game/session.h"

namespace tutorial {

ti::Setup setup() {
    ti::Setup s;
    s.players = 3;
    s.human = 0;
    s.seed = kSeed;
    s.vpGoal = 10;
    s.humanColor = -1;
    s.aiLevel = 0;               // Easy
    s.trade = 1 | 4 | 8;         // community X-1 trades (no round-1 free refills: the plain rules)
    s.draft = 0;
    s.mapSeed = kMapSeed;
    s.layout = 0;
    s.unbalanced = 0;
    s.modules = ti::kModCodex;   // base game, Prophecy of Kings and Codex - nothing else
    s.events = 0;
    s.fog = 0;
    s.extras = 1 | 2 | 4 | 8 | 16 | 32 | 64;  // as a Casual game, with Mecatol Rex "Calm" (bots take it only when left open)
    s.speaker = 0;               // you pick strategy cards first
    s.factions = {ti::findFaction("sol"), ti::findFaction("hacan"), ti::findFaction("xxcha")};
    s.colors = {-1, -1, -1};
    s.levels = {-1, 0, 0};
    s.archetypes = {-1, int(ti::Arch::Merchant), int(ti::Arch::Peacekeeper)};
    s.tribunii = {-1, -1, -1};
    s.tutorial = 1;
    return s;
}

std::string savePath() {
    const std::string& p = GameSession::savePath();
    const size_t slash = p.find_last_of("/\\");
    return (slash == std::string::npos ? std::string() : p.substr(0, slash + 1)) + "tutorial.ti4";
}
bool saved() { return GameSession::fileExists(savePath()); }

// The words (0.91.47: checked against the Living Rules Reference 2.0 - 3.4a, 20.5a, 27, 47.3, 61.6, 84.1c, 90.8, 90.14). No line may
// start with a lone "A" or "B": keyText() would make it a key name.
static const Lesson kLessonTable[kLessons] = {
    // Round 1: the basics
    {"Welcome, Admiral",
     "You lead the Federation of Sol. The first to 10 victory points wins, and most points come from objectives: X shows them at "
     "any time.",
     Ring::Points, "The game opens"},
    {"Secret objectives",
     "Secret objectives are goals only you can see. Keep the one that looks easier; you can score one each round, at the end of "
     "the round.",
     Ring::Panel, "You keep a secret objective"},
    {"The galaxy",
     "Each hex is a system. Planets give resources, to build, and influence, for command tokens and votes. The planets in your "
     "home system are yours from the start.",
     Ring::Home, "Your first look at the map"},
    {"Strategy cards",
     "Every round starts with each player picking strategy cards; with three players you pick two. Your lowest number is your "
     "place in the turn order. Each card has a strong ability for you and a smaller one the others can follow.",
     Ring::Panel, "Your first strategy card pick"},
    {"Command tokens",
     "Command tokens are your orders. Tactic tokens activate systems, fleet tokens set how many ships can share a system, "
     "strategy tokens let you follow other players' cards.",
     Ring::Tokens, "The action phase starts"},
    {"Your turn",
     "Each turn you take one action: activate a system, use a strategy card, use a card or ability, or pass. Turns go round until "
     "everyone has passed.",
     Ring::Panel, "Your first turn"},
    {"Activating a system",
     "The system gets one of your command tokens, and your ships can move into it. Activate New Albion and Starpoint, the "
     "system next to your home with two planets nobody holds.",
     Ring::Target, "You pick a system to activate"},
    {"Moving ships",
     "Ships move as many systems as their move value. Carriers carry infantry and fighters, up to their capacity: take your "
     "carriers from home with infantry aboard.",
     Ring::Panel, "Your first move"},
    {"Landing",
     "Choose how many infantry land on each planet. Any planet nobody holds is yours without a fight.",
     Ring::Panel, "Your first landing"},
    {"Exploring",
     "When you take a planet nobody controlled, it is explored: a card from its type's deck, cultural, hazardous or industrial. "
     "Some cards ask for ground forces or a mech on the planet.",
     Ring::None, "Your first exploration"},
    {"Production",
     "Your space dock builds units. You pay with resources by exhausting planets, and the dock builds up to its production "
     "value.",
     Ring::Panel, "Your first production"},
    {"Your strategy card",
     "The primary ability is yours alone. After you use it, the others may follow with its secondary ability; most secondaries "
     "cost them a strategy token.",
     Ring::Panel, "You use your strategy card"},
    {"Following a card",
     "You may use this card's secondary ability, or let it go. Most cost 1 strategy token; Leadership's costs none.",
     Ring::Panel, "An opponent uses a strategy card"},
    {"Passing",
     "You can pass once you have used both your strategy cards. Passing ends your turns this round; the others may go on.",
     Ring::Panel, "You may pass for the first time"},
    {"Scoring",
     "At the end of each round you may score one public and one secret objective you meet. Lead From the Front asks you to "
     "spend 3 tokens from your tactic or strategy pools: can you?",
     Ring::Panel, "The status phase: scoring"},
    {"New command tokens",
     "Every round you gain 2 command tokens (Sol gains 3) and may move tokens between the three pools.",
     Ring::Panel, "The status phase: new tokens"},
    // Round 2: dealing and fighting
    {"Action cards",
     "Action cards are surprises you play at the moment they name. You draw one every status phase; MENU > Your cards shows "
     "them.",
     Ring::None, "You hold your first action card"},
    {"Deals",
     "Players trade commodities, trade goods and promissory notes. Trade goods spend like resources or influence. Every deal is "
     "a promise: breaking it makes enemies.",
     Ring::Panel, "Your first trade offer"},
    {"Technology",
     "Technologies upgrade your empire. The coloured dots are prerequisites: you need that many technologies of those colours "
     "first. A planet with a technology specialty can stand in for one.",
     Ring::None, "Your first technology"},
    {"Space combat",
     "Each ship rolls its dice; a roll at or above its combat value is a hit. Each hit destroys a ship, unless it can sustain "
     "damage. The battle goes on until one side is gone or retreats.",
     Ring::None, "Your first space combat"},
    {"Invasion",
     "Ships may bombard first, then your ground forces land and fight the same way. Win and the planet is yours.",
     Ring::None, "Your first invasion of a defended planet"},
    // Round 3: politics
    {"Mecatol Rex",
     "Someone paid 6 influence to remove the custodians and gained a point. From now on, every round ends with an agenda phase "
     "where everyone votes.",
     Ring::Mecatol, "The custodians leave Mecatol Rex"},
    {"Voting",
     "Vote by exhausting planets for their influence; trade goods can't vote. Laws change the rules for good, directives happen "
     "once. You may abstain.",
     Ring::Panel, "Your first vote"},
    {"Ambitions revealed",
     "Now you know your opponents' personalities: the Merchant trades, the Peacekeeper wants calm. MENU > Negotiations shows "
     "how each one feels about you.",
     Ring::None, "Our Enemies' Ambitions are revealed"},
};

const Lesson& lesson(int n) {
    if (n < 1) n = 1;
    if (n > kLessons) n = kLessons;
    return kLessonTable[n - 1];
}
const char* lessonRule(int n) {  // (0.91.49) the Rules Reference topic each lesson comes from (LRR 2.0 numbers)
    static const char* const kRules[kLessons] = {"98", "61", "64", "83", "20", "3",  "89", "58", "25", "35", "67", "82",
                                                 "82", "3",  "61", "81", "2",  "28", "90", "78", "49", "27", "8",  nullptr};
    return n >= 1 && n <= kLessons ? kRules[n - 1] : nullptr;
}

}  // namespace tutorial
