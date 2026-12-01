// Shared pieces of the battle backdrops (0.43.2, owner: "update the ground and space combat backgrounds in
// the Fracture for all tilesets ... have one unique to Thunder's Edge as well"):
//  - broken space: a net of cracks out from a point of impact (or off both sides of a tear), the shards
//    between them, the cracks drawn glowing and a light running down them;
//  - lightning: a forked bolt (the Fracture's red or Thunder's Edge's blue-white).
// Everything is in tile radii (R) from the middle of the hex, drawn at (cx + x R, cy + y R).
#pragma once
#include <cstdint>
#include <vector>

class Canvas;
struct Rect;

namespace battlefx {

struct Crack {
    float x0, y0, x1, y1;
    float d;  // how far from the break (R) - the light runs out from it
    float w;  // 1 a main crack, less for the rings and branches
};
struct Shard {  // a piece of broken sky between two cracks
    float xs[4], ys[4];
    int tint;  // 0 crimson, 1 obsidian, 2 ember, 3 violet
};

// kind 0: an impact at (ix, iy), `spokes` cracks out from it and rings of chords between them;
// kind 1: a tear - a vertical slit at x = ix from y = iy - len to iy + len, cracks off both sides.
// The net reaches the box xMin..xMax, yMin..yMax.
void crackNet(std::vector<Crack>& cracks, std::vector<Shard>* shards, uint32_t seed, int kind, float ix, float iy, float len, int spokes,
              float xMin, float xMax, float yMin, float yMax);
// The shards, tinted (alpha 0..255 scales them).
void drawShards(Canvas& c, const std::vector<Shard>& v, float cx, float cy, float R, int alpha);
// The cracks: a dark gap, the red glow round it, a hot line inside. glow 0..255.
void drawCracks(Canvas& c, const std::vector<Crack>& v, float cx, float cy, float R, int alpha, int glow = 255);
// The light running down the cracks: waves out from the break (dir 1) or in to it (dir -1), one every
// `period` seconds. strength 0..255.
void drawCrackPulse(Canvas& c, const std::vector<Crack>& v, float cx, float cy, float R, uint32_t now, float period, int dir, int strength);
// A forked bolt from (x0, y0) to (x1, y1) (screen units); width = its core's thickness.
void bolt(Canvas& c, float x0, float y0, float x1, float y1, uint32_t seed, float wiggle, int alpha, float width, bool electric);
// A tear in space: a pointed lens with jagged lips, centred at (x, y) (screen units).
void tear(Canvas& c, float x, float y, float halfW, float halfH, uint32_t seed, uint32_t col, int alpha);
// A band of even width along a polyline of n points (rivers; no overlaps at the joints).
void river(Canvas& c, const float* xs, const float* ys, int n, float w, uint32_t col, int alpha);
// A filled ellipse (screen units).
void ellipse(Canvas& c, float x, float y, float rx, float ry, uint32_t col, int alpha);

// (0.91.5, the plan after 0.90.0, Step 3 part 3) The battles' frame, drawn directly or recorded for the graphics card
// (gfx/drawlist.h): the fight is a layer of its own over the battle area - the backdrop, everything in the fight, Retrowave's
// chunky pixels or the painted tilesets' grade over the hex's box (an effect over what is there), the ripple, and outside the
// hex what was there before. Drawing directly does it all on the canvas's pixels; recording keeps the same steps as layers
// whose replay on a canvas is the very same code (TI4_UITEST_ONLY=drawlist checks the battles pixel for pixel).
struct Stage {
    std::vector<uint32_t> saved;  // (drawn directly) what was under the area
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // the area in real pixels, on the canvas
};
// Opens the fight over `area` (game units; the canvas's clip is set to it). false: the area is off the canvas - draw nothing.
bool stageOpen(Canvas& c, Rect area, Stage& st);
// The backdrop (a canvas made at this canvas's scale for the area), its top left at the area's. key / version: the
// graphics card's copy of it (a new version whenever it is made again).
void stageBackdrop(Canvas& c, Rect area, const Canvas& bg, uint64_t key, uint64_t version);
// The chunky / grade pass over the hex's box: opened before the fight is drawn, closed (once) after it by one of these.
void effectOpen(Canvas& c);
void effectChunky(Canvas& c, Rect box, int factor);  // retro::chunky
void effectGrade(Canvas& c, Rect box, uint32_t grain);  // voidfall::grade
void effectNone(Canvas& c);
// The ripple: rows shifted back and forth by a gravity wave (amp: how far, game units; reach: the wave front's distance from
// its centre row; t: ms in the hour).
struct Ripple {
    bool on = false;
    float amp = 0.f, reach = 0.f, centre = 0.f, t = 0.f;
};
// Closes the fight: the ripple over the area, then outside the hex (centre cx, cy, corner radius R; game units) what was
// there before.
void stageClose(Canvas& c, Rect area, Stage& st, float cx, float cy, float R, const Ripple& rp);
// The ripple's rows on a canvas (real pixels: the area x0..y1, inside the canvas's clip); scale 0: the 640 x 480 picture.
void rippleRows(Canvas& c, int x0, int y0, int x1, int y1, const Ripple& rp, float scale);
int rippleShift(int y, const Ripple& rp, float scale);  // (one real-pixel row's shift)

}  // namespace battlefx
