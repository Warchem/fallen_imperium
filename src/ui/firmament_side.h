// The Firmament's other side (0.92, owner: "the Firmament player's faction sheet gets a switch to see the Obsidian sheet and pieces,
// and back"). The faction overview draws everything from the game it is given: the other side is a copy of it with that one player
// turned over - the sheet, leaders, flagship and mech, faction technologies, promissory note, home planets. Only ever drawn: the game
// itself, its rules and the computer players never see the copy.
#pragma once
#include "engine/state.h"

namespace firmside {

// p plays the Firmament or the Obsidian (Thunder's Edge), so there is another side to show
bool has(const ti::Game& g, int p);
// is p the Obsidian now
bool turned(const ti::Game& g, int p);
// `out` = g with p's sheet turned over (either way)
void view(const ti::Game& g, int p, ti::Game& out);

}  // namespace firmside
