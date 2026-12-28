// Full-screen reference screens opened from the in-game menu: the faction
// sheet (command tokens, leaders...), technology cards, planet cards and unit
// cards. They only read the game state.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/input.h"
#include "engine/state.h"
#include "gfx/canvas.h"

class InfoScreen {
public:
    virtual ~InfoScreen() = default;
    // Returns false when the screen should close.
    virtual bool update(const Input& in) = 0;
    virtual void draw(Canvas& c, uint32_t now) = 0;
    // (0.88.2) laid out for the whole screen width (the faction overview) - else drawn centred, 640 units wide
    virtual bool wide() const { return false; }
};

// start: the player shown first (-1: you); objectivesPage: open on secrets + technology (X toggles).
std::unique_ptr<InfoScreen> makeFactionSheet(const ti::Game& g, int human, int start = -1, bool objectivesPage = false);
std::unique_ptr<InfoScreen> makeTechScreen(const ti::Game& g, int human);
// 0.28.0: choosing research from the technology cards. pick() returns the tech
// confirmed (A on the opened card) or -2; B / MENU are left to the caller.
class ResearchPick {
public:
    virtual ~ResearchPick() = default;
    virtual int pick(const Input& in) = 0;
    virtual void paint(Canvas& c, uint32_t now) = 0;
    virtual bool detailOpen() const = 0;
    virtual void setSkip(bool) {}  // the question can be declined (X)
};
std::unique_ptr<ResearchPick> makeResearchPick(const ti::Game& g, int player, const std::vector<int>& techs,
                                               const std::vector<std::string>& notes, const std::string& prompt);
std::unique_ptr<InfoScreen> makePlanetScreen(const ti::Game& g, int human);
std::unique_ptr<InfoScreen> makeUnitScreen(const ti::Game& g, int human);
std::unique_ptr<InfoScreen> makeHandScreen(const ti::Game& g, int human);  // action cards + promissory notes
std::unique_ptr<InfoScreen> makeLawScreen(const ti::Game& g, int human);   // laws in play, all agendas
std::unique_ptr<InfoScreen> makeMonumentScreen(const ti::Game& g, int human);  // (0.82.0) every player's monument (Monuments+)

// (0.88.2) shared with the faction overview (ui/faction_table.cpp): the faction's own pieces in one line (label + value,
// empty label: nothing to show; `viewer` decides what is face down) and what it holds from galactic events.
void factionSpecialLine(const ti::Game& g, int p, int viewer, std::string& label, std::string& value);
// (0.90.02) a player's captured units, one line per player they came from ("Radiant Aur: 1 dreadnought", "Tokens: 2 infantry")
std::vector<std::string> capturedLines(const ti::Game& g, int p, bool shortNames);
std::string factionEventsLine(const ti::Game& g, int p);

// (0.89.93, owner: Twilight's Fall "Before we draft kings, if I go to the negotiations web and click on a person, the game crashes";
// "The same crash occurs when clicking on a blank faction overview button") whether every player has a faction yet - in Twilight's
// Fall the factions (the kings) come at the end of the starting draft. Until then the faction screens (sheet / overview, units,
// technology, planets, monuments, play areas) open as a short note instead.
bool factionsChosen(const ti::Game& g);
std::unique_ptr<InfoScreen> makeNotYetScreen(const ti::Game& g);

// Colours shared with the game screen.
uint32_t strategyCardColor(int card);
uint32_t techColor(int tech);
