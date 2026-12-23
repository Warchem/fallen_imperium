// The faction overview (0.88.2; owner 2026-11-25: "when a player clicks on the faction button in the game, they get a 1.5 view of
// their player sheet with different areas that can be highlighted for different things" - his layout sketch "Rough Design for
// Faction player sheet": Tech and Planets tabs behind the sheet, Leaders on the left, Units in the middle, the Faction abilities
// on the right, Tokens and token fields as a wing on the right, the Play Area in front; the mech with the units, a trade goods /
// commodities section; 19:21 "I love the draft ... only available for windows and steamdeck builds"; alliances in the play
// area; the breakthrough with the technology cards). The player's table seen at an angle: the flat table is drawn once, then
// projected onto the screen (a homography); the highlighted zone lifts off the table; A opens it flat and readable.
// Replaces the faction sheet and the separate Units / Technology / Planets screens on PC builds (the Miyoo keeps them).
#pragma once

#include <cstdint>
#include <memory>

#include "engine/state.h"

class InfoScreen;

namespace factable {

// (0.91.21, owner 2026-12-13: "have the faction pieces section more visible ... on the main faction sheet") kZPieces: the faction's
// own tokens and cards in the corner under the command sheet - only for factions that have some; A opens them large
enum Zone { kZTech, kZPlanets, kZLeaders, kZUnits, kZAbilities, kZTokens, kZPlay, kZPieces, kZoneCount };

const char* zoneName(int zone);

// Whether this build shows the overview in place of the faction sheet (PC builds: Windows, Steam Deck, the test build).
bool available();

// viewer: who is looking (hidden information stays hidden from other players); start: whose table first (-1: the viewer's);
// zone: the area highlighted; open: that area opened.
std::unique_ptr<InfoScreen> make(const ti::Game& g, int viewer, int start = -1, int zone = kZUnits, bool open = false);

}  // namespace factable
