// "Choose your action" on the PC interface (the revamp of 2026-12, boards HUDTurn / ComponentAction): the turn's choices as buttons
// on the console along the bottom - Tactical action, Strategic, Component action, Pass, then Negotiations - and the component
// actions in a window, grouped by where they come from, the ones that don't use your action first. The same options, answers and
// words as the list it replaces (ListUI, still used on the Miyoo and the 640x480 picture): only where they are shown differs.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ui/decision_ui.h"

namespace turnui {

// Where a component action comes from, for its group ("Action cards", "Relics" ...).
struct Source {
    const char* group;
    const char* icon;   // icons::draw's name, "" none, "faction" the player's emblem
    int order;          // the groups' order in the window
    bool free;          // it doesn't use your action
    std::string name;   // the label without the group's name in front ("Relic: The Codex" -> "The Codex")
};
Source sourceOf(const ti::Option& o);

// The game screen draws the card behind an option (it knows the cards): true when it drew one in the box.
using CardHook = std::function<bool(Canvas&, Rect box, int option, uint32_t now)>;

std::unique_ptr<DecisionUI> make(const ti::Game& g, const ti::Decision& d, CardHook card = nullptr);
bool fits(const ti::Decision& d);  // the turn's own question (not Twilight Mirror's or a short yes / no)

}  // namespace turnui
