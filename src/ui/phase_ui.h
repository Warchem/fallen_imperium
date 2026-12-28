// The PC interface's own questions (the revamp, stage 2): whole windows on the 480-unit layer, as wide as the screen lets them - the
// eight strategy cards, the agenda and its vote (the outcome, then the planets), and "cancel this card with Sabotage?".
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "ui/decision_ui.h"
#include "ui/tf_cards.h"

namespace phaseui {

bool fits(const ti::Game& g, const ti::Decision& d);  // one of these questions?
std::unique_ptr<DecisionUI> make(const ti::Game& g, const ti::Decision& d);

// a card, as large as the box lets it, in its middle (top: at its top); returns where it is
Rect drawFace(Canvas& c, tfcards::Kind k, const tfcards::Face& f, Rect box, uint32_t now, bool top = false, int alpha = 255);

// The vote's window: both of its questions draw it. outcomes: what can be voted for; `at` the one under the cursor / voted for.
struct VoteView {
    int agenda = -1, player = -1;
    struct Outcome {
        int id = 0, votes = 0;
        std::string label, detail;
    };
    std::vector<Outcome> outcomes;
    int at = 0;
    std::string context;  // what was said before you, promises
};
struct VoteLayout {
    Rect list, side, button;  // the room under the outcomes (the planets), the right column's foot, the main button
};
VoteLayout drawVote(Canvas& c, const ti::Game& g, const VoteView& v, uint32_t now, int listRows, const std::string& youCast);
// the outcomes of the vote going on, remembered from its first question
const VoteView& lastVote();
// the main button's words: with the outcome's name when it fits
std::string voteWords(const std::string& verb, const std::string& outcome, int buttonW, const char* key);
std::string outcomeName(const ti::Game& g, int agenda, int outcome);

}  // namespace phaseui
