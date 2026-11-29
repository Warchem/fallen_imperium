#pragma once
// Mobius's cards (0.89.93, owner 2026-11-28: "lets do the pixel art from Mobius (the tester) card art ... the same treatment that
// the monuments+ art had"; 23:16: "Please do! These are awesome."): the public objectives and relics as animated pixel cards -
// his frame and his picture (tools/gen_card_anim.py -> assets/cards/<obj|relic>_<key>.png: 64 frames side by side, 100 ms each;
// back_1 / back_2 = his stage I / II backs, still) - with the words drawn sharp on top by the game, in English (his cards are in
// Spanish). Objectives: shown when first revealed (the Objectives screen keeps its designs - owner). Relics: when gained / used,
// and in every play area (Your cards, the play-area cells and window, the PC faction table).

#include <cstdint>

#include "gfx/canvas.h"

namespace artcard {

enum class Kind { Objective, Relic };

constexpr int kH = 200, kFrames = 64;
constexpr int kObjW = 132, kRelicW = 144;
inline int cardW(Kind k) { return k == Kind::Relic ? kRelicW : kObjW; }

// Whether the card has a picture (its file is there). index = kObjectives / kRelics index.
bool has(Kind k, int index);

// The largest card (its own proportions) that fits in box, centred.
Rect fit(Kind k, Rect box);

// The card in r (use fit()). words: 2 = title + text (the text left out, false returned, if it doesn't fit), 1 = the title only,
// 0 = the picture only. dim = exhausted (darker).
bool draw(Canvas& c, Kind k, int index, Rect r, uint32_t now, int alpha = 255, int words = 2, bool dim = false);

// Only the card's picture (the part above the gold line), filling box (cut to fit) - for small spots: play-area cells, chips.
void picture(Canvas& c, Kind k, int index, Rect box, uint32_t now, int alpha = 255, bool dim = false);

// Mobius's objective back (stage 1 or 2), still; false if missing.
bool back(Canvas& c, int stage, Rect r, int alpha = 255);

// The reveal: the back comes in, a light crosses it, it turns over, the face (words fading in). backFn draws the back in a rect;
// age in ms. kRevealMs: when the face is flat.
constexpr int kRevealMs = 1150;
void reveal(Canvas& c, Kind k, int index, Rect r, int age, uint32_t now, void (*backFn)(Canvas&, Rect, int alpha, void* ctx), void* ctx);

// Test: whether the card's words (2 title + text, 1 the title) fit on a card of width w (game units) at the canvas's scale.
bool textFits(Canvas& c, Kind k, int index, int w, int words = 2);

}  // namespace artcard
