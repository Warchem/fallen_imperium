// The Vuil'raith Dimensional Tear token (owner 2026-12-13, of seven drafts: "The reaching dark matches the theme of the vuilraith.
// Let's do that one for them."): a jagged hole in space round the planet with the space dock - the printed token lies under the
// dock - pale tentacles reaching out of it and drawing back, like those of their home tile.
#pragma once
#include <cstdint>

#include "gfx/canvas.h"

namespace tear {
constexpr float kRadius = 1.75f;  // the tear's radius: the dock's planet's times this
// At (tx, ty), radius r, over f (any canvas: a tile's pixels or the map's units). look: 0 Voidfall (pale flesh), 1 Cosmic Hatred
// (black-red flesh), 2 Artificial (strands of magenta signal). flat: two tones, no suckers (the Simplistic tileset).
void draw(Canvas& f, float tx, float ty, float r, uint32_t now, int look = 0, bool flat = false);
}  // namespace tear
