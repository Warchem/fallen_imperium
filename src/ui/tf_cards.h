// Twilight's Fall cards (0.89.x, owner 2026-11-26 16:03: "We are cleared to using the backings of all the cards that identify the
// type of card in the pdf. So you can draw the genome, the ability, paradigm, edicts, etc, card designs exactly how they look so
// when a player draws the card ingame, you see the card type icon, then it changes to show the card text (like how we have the
// action, expedition cards display)").
// Drawn by the game (no pictures): the backs as printed - each deck's colour, its grid and circuit traces, the striped edge
// bands, its glowing type icon (outlines from the rulebook's card backs, tf_icons.inc) - and the faces in the printed layout
// (white face, black title banner, the deck's edge stripe, the card's words; no character art: genomes and paradigms carry
// their deck's emblem panel where the picture is). Splice cards (abilities, unit upgrades, genomes, paradigms) are landscape,
// edicts and action cards portrait.
// (owner 2026-11-26 16:49: "For standardization, can we do the same on the actual ti4 game cards as well? Specifically the main
// games action cards, relic cards, exploration cards, agenda cards, and secret objectives") - the base game's decks in the same
// family (kinds ActionCard .. Secret, all portrait): each deck's colour in the lit panel and in the edge bands, its own pattern,
// the owner's icon traced (card_icons_base.inc, tools/gen_card_icons.py); faces with a plate under the title (LAW / DIRECTIVE,
// the phase, RELIC, the exploration deck) and a footer (victory points, ATTACH ...). A draft: not drawn by the game yet.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/canvas.h"

namespace tfcards {

enum class Kind {
    Ability, UnitUpgrade, Genome, Paradigm, Edict, Action,                           // Twilight's Fall
    ActionCard, Relic, Cultural, Hazardous, Industrial, Frontier, Agenda, Secret,  // the base game (Prophecy of Kings)
    Stage1, Stage2,                                                                // public objectives (0.89.0)
    Promissory,                                                                    // (0.91.0) promissory notes, while choosing one
    Count
};

bool landscape(Kind k);
const char* kindName(Kind k);   // "ABILITY", "UNIT UPGRADE", ...
uint32_t kindColour(Kind k);    // the deck's colour (purple, plum, orange, magenta, gold, gold)

struct Face {
    std::string title;    // the card's name ("Star Forge")
    std::string sub;      // under it: "Precursor Flagship" / "Abundance" / "Winnu Paradigm" ("" none; edicts print EDICT);
                          // base-game cards: the plate under the title (LAW, STATUS PHASE, RELIC, CULTURAL; "" = the deck's name)
    std::string text;     // the card's words; a leading "ACTION:" (or any "WORD:") is set in bold, and so is anything between
                          // "**" marks ("**After you activate a system:** ..."); '\n' = a new paragraph, "* " at a paragraph's
                          // start = a bullet
    int origin = -1;      // the faction origin (faction index) shown top right, -1 none
    int techColour = -1;  // abilities: the colour it counts as (0 blue, 1 green, 2 red, 3 yellow), -1 none
    std::string stats[3]; // unit upgrades: the changes to combat / move / capacity ("" = none)
    std::string foot;     // base-game portrait cards: the band along the bottom ("1 VICTORY POINT", "ATTACH"; "" none)
};

bool baseGame(Kind k);  // ActionCard .. Secret

// The back, filling r (landscape kinds ~1.4 : 1, portrait ~0.71 : 1). The icon's glow breathes with `now` (ms).
void back(Canvas& c, Kind k, Rect r, uint32_t now, int alpha = 255);
// The face at r's width (its height is faceHeight's: a portrait card with a long text is taller than 1.4 x its width).
void face(Canvas& c, Kind k, const Face& f, Rect r, uint32_t now, int alpha = 255);
int faceHeight(Kind k, const Face& f, int w);
// The face's layout size in its own units (250 x 350 for most portrait cards; taller, then wider, for a long text): a caller
// showing it at the size of the print scales it by the same factor whatever its shape (w = lw * s).
void faceLayout(Kind k, const Face& f, int& lw, int& lh);

// The base game's cards as faces, in the game's own words (0.89.0): an action card, an exploration card, a relic, an agenda, an
// objective (secret or public). False when the card is out of range.
enum class Deck { Action, Explore, Relic, Agenda, Objective };
bool baseFace(Deck d, int card, Kind& k, Face& f);

// The strategy cards (owner 2026-11-26 17:26, the eight Twilight's Fall cards' pictures: "Last graphics to implement for now are the
// strategy cards. You can use the color scheme and style"): the printed shape (the right side cut on a slant), a black title band
// with the name and a large number, PRIMARY / SECONDARY bars with neon streaks in the card's colour, the paper tinted with it,
// star bullets, a faint deck icon behind the words. Laid out at kStrategyW x kStrategyH units and scaled to r (keep r 0.8 : 1).
struct StrategyFace {
    std::string name;                             // "Lux"
    int number = 0;                               // 1 .. 8
    uint32_t colour = 0;                          // the card's colour
    std::vector<std::string> primary, secondary;  // the bullets ("**...**" = bold)
    int mark[2] = {-1, -1};                       // the faint icon (a Kind) behind the primary / the secondary words, -1 none
    bool tf = true;                               // the Twilight's Fall set mark at the bottom; base cards say "ABILITY" for one
};
constexpr int kStrategyW = 256, kStrategyH = 320;
void strategyCard(Canvas& c, const StrategyFace& f, Rect r, int alpha = 255);
// The small landscape strategy card (draft, 0.89.x): laid out at kStrategyMiniW x kStrategyMiniH (the shape of cards::strategy, 0.62 : 1);
// under 70 wide only the shape, the colour and the number.
constexpr int kStrategyMiniW = 200, kStrategyMiniH = 124;
void strategyMini(Canvas& c, const StrategyFace& f, Rect r, int alpha = 255);
// The eight Twilight's Fall strategy cards (Lux 1 .. Aeterna 8), their wording as printed.
StrategyFace tfStrategy(int i);

// (0.89.x) A Twilight's Fall card from the game's data as a face: deck 0 ability, 1 unit upgrade, 2 genome, 3 paradigm, 4 edict,
// 5 action card (kActionCards index). False when out of range.
bool tfFace(int deck, int card, Kind& k, Face& f);

// A card drawn: the back comes in and its icon flares, then it turns over to its face. ageMs from the draw.
constexpr int kRevealMs = 1150;
void reveal(Canvas& c, Kind k, const Face& f, Rect r, int ageMs, uint32_t now);

}  // namespace tfcards
