// The tutorial (0.91.45, owner 2026-12-19 - "Fallen Imperium - 3-Player Tutorial" doc): a real 3-player game that teaches as it
// goes. The Federation of Sol (you) against the Emirates of Hacan and the Xxcha Kingdom, Easy computer players, on a fixed map
// with fixed first objectives, so every lesson can be planned and tested. 24 lesson cards come up the first time their moment
// happens (the game screen: scene_game.cpp); this file holds the game's setup, its own save slot and the lessons' words.
#pragma once

#include <cstdint>
#include <string>

#include "engine/engine.h"

namespace tutorial {

// The fixed game. Map seed 20 and game seed 544 were found by a search (docs/drafts/0.91.45/tutorial_search.cpp): next to
// Sol's home, New Albion and Starpoint (two planets nobody owns, Starpoint hazardous), an empty system and Rigel's three planets;
// no anomalies next to the home; a clean road to Mecatol Rex through Tequ'ran and Torkan. You are the speaker. The first two
// stage I objectives are Lead From the Front and Sway the Council (both scored by spending, so round 1 can score).
constexpr uint32_t kMapSeed = 20;
constexpr uint32_t kSeed = 544;
ti::Setup setup();

// Its own save next to savegame.ti4 ("tutorial.ti4"), so it never replaces the Continue game
std::string savePath();
bool saved();

// The lessons: 24 cards, in order. Each names what it lights up (Ring) - the game screen works out where that is.
enum class Ring : uint8_t {
    None,      // nothing lit (the card on screen speaks for itself)
    Points,    // the victory points in the top bar
    Tokens,    // Tactic, Fleet and Strat in the top bar
    Panel,     // the question panel (the choices)
    Home,      // your home system
    Target,    // the system next to your home with two planets nobody owns (New Albion / Starpoint)
    Mecatol,   // Mecatol Rex
};
struct Lesson {
    const char* title;
    const char* text;  // pad button names (X, MENU...) are turned into the player's own by keyText()
    Ring ring;
    const char* when;  // when it comes up (MENU > Lessons, for the ones not met yet)
};
constexpr int kLessons = 24;
const Lesson& lesson(int n);  // n = 1..24
// (0.91.49) the Rules Reference topic it comes from ("58"), nullptr for none - R1 "Why?" on its card opens it
const char* lessonRule(int n);
// lessons seen, a bit per lesson (bit n-1), kept in the settings for the tutorial game being played ("tutorial_seen"); a new
// tutorial game starts with none. "tutorial_off": X on a card turned the lessons off for this game.
constexpr const char* kSeenKey = "tutorial_seen";
constexpr const char* kOffKey = "tutorial_off";
// "tutorial_opened": the Tutorial star has been opened once (it glows brighter until then)
constexpr const char* kOpenedKey = "tutorial_opened";

}  // namespace tutorial
