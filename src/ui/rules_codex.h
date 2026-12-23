// The Rules on the title screen (0.91.49, owner 2026-12-20: version A of the draft, "the holo-codex"): an open tome in the
// bottom-left corner, under the Credits black hole and opposite the Tutorial star's corner. Its pages turn now and then; a
// hologram rises from it - a turning wireframe hex (the galaxy, Mecatol Rex a gold dot at its heart) in a dithered cone with
// scan lines, and sparks drifting up. Drawn on its own grid of chunky pixels like the star (about 0.9 units each on a PC screen,
// one unit on the Miyoo's 640 x 480).
#pragma once

#include <cstdint>

class Canvas;

namespace rulescodex {

// (cx, cy) in the canvas's units: the middle of the book's spine. hover: the mouse is on it (a gold glow, the hex turns faster).
// small: the reader's own header (half the size, no glow). fade < 255 while the title's menu fades in.
void draw(Canvas& c, float cx, float cy, uint32_t now, bool hover, int fade = 255, bool small = false);

}  // namespace rulescodex
