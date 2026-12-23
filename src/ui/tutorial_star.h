// The Tutorial star on the title screen (0.91.45, owner 2026-12-19: version B of the 0.91.43 draft, "the pulsar beacon"): a
// neutron star spinning as a pulsar in the top-right corner - the mirror of the Credits black hole in the top-left. A white-hot
// core with a twinkling cross, a dithered cyan and magenta haze, two beams sweeping round like a lighthouse that flash when they
// face you, a ring of neon dust, and the Sol, Hacan and Xxcha emblems orbiting on a tilted path (behind the star, then in front).
// Drawn on its own grid of chunky pixels in real screen pixels: about 0.9 units each on a PC screen (the draft's 720 x 540
// layer), one unit on the Miyoo's 640 x 480 - so it stays crisp at every size.
#pragma once

#include <cstdint>

class Canvas;

namespace tutstar {

// (cx, cy) in the canvas's units. hover: the mouse is on it (a cyan glow, everything at full strength). attract: it hasn't been
// opened yet - a soft glow comes and goes. fade < 255 while the title's menu fades in.
void draw(Canvas& c, float cx, float cy, uint32_t now, bool hover, bool attract, int fade = 255);

}  // namespace tutstar
