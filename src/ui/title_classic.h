// The Classic title backdrop (0.91.65, owner 2026-12-23: the draft "the throne at dawn" - "It looks great! ... go ahead and
// implement", with the Credits / Tutorial / Rules corners as on the other titles).
//
// The printed tiles' blue nebula behind the title (title_sky, painted from the scans - tools/gen_classic_pack.py); Mecatol Rex
// rising huge under the menu, painted from its tile (title_mr), turning slowly, the dawn line across it and its cities glowing
// gold on the night side (title_mr_e); round it the cyan half-rings the printed tiles draw round their planets, turning the two
// ways; stars twinkling. The pictures come from classic-*.dat (the Classic tileset's pack); without it the title falls back to
// the Simplistic sky.
#pragma once
#include <cstdint>

class Canvas;

namespace titleclassic {
// The whole canvas: pan 0 = the sky (Mecatol Rex below the screen), 1 = in place; sky 0 = black, 1 = the full sky.
void draw(Canvas& c, uint32_t now, float pan, float sky);
// the pack's pictures were found (false: the caller draws the Simplistic sky)
bool ready();
// a game starts: let go of the pictures and tables (about 6 MB at 640 x 480; made again when the title comes back)
void release();
}  // namespace titleclassic
