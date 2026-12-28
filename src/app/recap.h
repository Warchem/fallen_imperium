// (0.91.37, owner 2026-12-16: "While you were away" and the end-of-game summary - "make sure the summary recaps only pertain to
// single player games, like twilight's fall, career, and casual") What the engine's chronicle says, in words and numbers, and the
// two screens that show it. Offline games only: the recap when one person plays against computers (not hot-seat), the summary in
// every offline game (hot-seat and watched games too). Never in online games.
#pragma once
#include <string>
#include <vector>

#include "engine/engine.h"
#include "gfx/canvas.h"

namespace recap {

// ---- "Since your last turn" (0.91.47; was "While you were away"): what the others did since your last turn
struct Line {
    std::string text;
    int player = -1;  // whose colour (-1: the table's)
    int rank = 9;     // aimed lines: the most important first (0 a battle you lost ... 9 the rest)
};
struct Block {  // one other player's doings, in order
    int player = -1;
    std::vector<std::string> lines;
};
struct Step {  // the map replay: one stop of the camera
    int system = -1, player = -1;
    std::string caption;
    int flight = -1, flights = 0;  // the chronicle's flights that fly here
    bool hostile = false;
};
struct Recap {
    int from = 0, to = 0;  // the chronicle's entries it tells
    int round = 0;
    std::vector<Line> aimed;  // aimed at you, first
    std::vector<Block> players;
    std::vector<Line> table;  // objectives scored, laws, reveals, eliminations
    std::vector<Step> steps;
    bool concernsYou = false;  // something aimed at you, or anyone scored
    bool empty() const { return aimed.empty() && players.empty() && table.empty(); }
};
// the recap for seat `me` at their latest turn start (empty when they haven't had one)
Recap build(const ti::Game& g, const ti::Chronicle& c, int me);
// the recap's text as rows to draw: (text, colour, kind) - kind 0 a section heading, 1 a player's name, 2 a line
struct Row {
    std::string text;
    uint32_t colour = 0;
    int kind = 2;
    int player = -1;
    bool cont = false;  // the same line going on
};
std::vector<Row> rows(const ti::Game& g, const Recap& r, int width);
// the panel (rows from `scroll`); returns how many rows fit
int drawRecap(Canvas& c, const ti::Game& g, const Recap& r, const std::vector<Row>& rs, int scroll);
// the replay's caption at the top of the map
void drawReplayCaption(Canvas& c, const ti::Game& g, const Recap& r, int step, uint32_t now);

// ---- the end-of-game summary
struct PlayerStats {
    int planets = 0, systems = 0, battlesWon = 0, battlesLost = 0, killed = 0, lost = 0, tg = 0, deals = 0, kept = 0, broken = 0,
        techs = 0, taken = 0;
};
struct Moment {
    std::string title, text;
    int round = 0, player = -1;
};
struct Award {
    std::string title, why;
    std::vector<int> players;
    int value = 0;
};
struct Summary {
    std::vector<std::vector<int>> vp;  // [player][0..rounds]: 0 at the start, then each round's end (the last: the end)
    std::vector<PlayerStats> stats;
    std::vector<Moment> moments;
    std::vector<Award> awards;
    int rounds = 0, leadChanges = 0;
    std::vector<std::string> career;  // a Career game: the place and points, the bonuses, a rival's word (filled by the screen)
};
Summary summarize(const ti::Game& g, const ti::Chronicle& c);
// page 0 the story (points by round, key moments), page 1 the players (numbers, awards); `you` the person's seat (-1 none)
void drawSummary(Canvas& c, const ti::Game& g, const Summary& s, int page, int you);
constexpr int kSummaryPages = 2;

}  // namespace recap
