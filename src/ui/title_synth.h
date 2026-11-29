// The Artificial title backdrop (0.88.0) - the owner's own scene for the tileset (2026-11-25 15:06): "screen title name appears
// with the usual pan down. The pan down shows the retro planet (that's in the picture) with the movable grid. It has a gradient like
// the retro sunset. You see the backend (where the thrusters are) of a ti4 dreadnought flying to the sunset (but it stays
// stationary. The illusion is it's flying but the grid is moving). It is racing a ti4 cruiser. Planets are flying by. Have the same
// pixel aesthetic of the hi-def retrowave main menu." (references: F-Zero's chase view, a striped vaporwave sun over wireframe
// mountains, a ringed planet over a neon grid; docs/owner/art/artificial)
//
// Drawn by the game in game units: a ringed planet setting on the horizon in a sunset's colours (its lower half cut by the drifting
// stripes of a synth sun), wireframe mountains, a neon grid racing towards us with a lit track down its middle, the dreadnought seen
// from behind (lit engines, its shadow on the grid) and the cruiser racing it - overtaking, falling back, drafting - while planets
// rush past on both sides. A 36 s loop. Pixelated at the end like the Retrowave title.
#pragma once
#include <cstdint>

class Canvas;

namespace titlesynth {
// The whole canvas: pan 0 = the night sky (the horizon below the screen), 1 = the race; sky 0 = black.
void draw(Canvas& c, uint32_t now, float pan, float sky);
// Screen tests: the scene at a given time into its loop (ms), regardless of the clock.
void drawAt(Canvas& c, uint32_t cycleMs, float pan, float sky);
// The New Game screen's backdrop: the same sunset in high definition (not pixelated), the grid drifting at a quarter of the speed,
// the two ships far ahead cruising into it.
void drawCalm(Canvas& c, uint32_t now);
}  // namespace titlesynth
