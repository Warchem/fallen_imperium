// The Cosmic Hatred title backdrop (0.88.0, owner 2026-11-25 13:56): "the scene shows the title, and pans down as usual. It
// centers to a rather ordinary but detailed space station that's rotating on its axis. After some time as it rotates, you notice
// something is wrong: the other side of the space station is breached. As the exposed breach appears more and more, the cosmic
// background and the space station shifts; the space station is pure black, the cosmic background is a blood red. The breach has a
// mass of pure black tentacles writhing from it. Pure black silhouettes of Eldritch lovecraftian horrors start appearing from all
// sides of the screen, approaching the station. As they approach the station, almost near it, reality flickers back. The station
// looks fine, with reality looking normal."
//
// Drawn by the game in game units (sharp at every size): a ring station turning on its axis (seen from a little above), its hub,
// spokes, solar wings and lights. The scene runs in cycles of two turns (48 s): in the first all is well (now and then a single
// frame of the other reality slips through); in the second the breach on the ring's far side turns towards us - the more of it
// shows, the redder the sky and the blacker the station; tentacles come out of it, the horrors close in from every edge, and when
// they are almost there reality stutters back. The breach is gone again for the next turn.
#pragma once
#include <cstdint>

class Canvas;

namespace titlehate {
// The whole canvas: pan 0 = the starry sky (the station below the screen), 1 = the station in the middle; sky 0 = black.
void draw(Canvas& c, uint32_t now, float pan, float sky);
// Screen tests: the scene at a given time into its cycle (ms), regardless of the clock.
void drawAt(Canvas& c, uint32_t cycleMs, float pan, float sky);
// (0.88.1) The New Game screen's backdrop: the station's first turn on a loop, sharp (not pixelated) - all well but for single
// frames of the other reality.
void drawCalm(Canvas& c, uint32_t now);
}  // namespace titlehate
