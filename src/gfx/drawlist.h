// (0.91.4, the plan after 0.90.0, Step 3 part 2: the map on the graphics card) A recorded frame layer.
//
// A Canvas made with a DrawList records what is drawn on it - every shape, every letter, every picture, the tilesets'
// animated art - instead of setting pixels. The list is in the canvas's real pixels, with the clip each piece was
// drawn under. Two things read it:
//  - the graphics card (platform/gl_draw.cpp) draws it at the window's own resolution under the interface, and
//  - replay() below draws it on an ordinary canvas through the very same code the canvas would have used, so a map
//    recorded and replayed is pixel for pixel the map drawn directly (TI4_UITEST_ONLY=drawlist checks that).
// Pictures are named by a key and a version: the graphics card keeps its own copy and uploads a picture only when it
// hasn't seen that key with that version. The data pointers are only good for the frame the list was recorded in.
#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

class Canvas;
struct Image;

namespace dl {

struct Tex {
    enum Fmt : uint8_t {
        Argb,     // uint32_t 0xAARRGGBB premultiplied (the game's Image)
        Xrgb,     // uint32_t 0x00RRGGBB opaque (a canvas's pixels)
        Alpha8,   // uint8_t coverage (letters, masks)
        Index16,  // uint16_t palette indices, 0 = clear (Retrowave's composed art); pal = the colours
        Trgb,     // uint32_t a canvas's own pixels: 0xTTRRGGBB premultiplied, TT = transparency (canvas.h)
        Index8,   // (0.91.5) uint8_t palette indices, every one opaque (Mobius's cards); pal = the colours
    };
    uint64_t key = 0, version = 0;
    int w = 0, h = 0, stride = 0;  // stride in elements
    Fmt fmt = Argb;
    const void* data = nullptr;
    const uint32_t* pal = nullptr;
};

enum class Op : uint8_t {
    Fill,        // i: x0 y0 x1 y1 (a rectangle, [x0, x1) x [y0, y1)); color, alpha
    Gradient,    // i: x0 y0 x1 y1; color top, color2 bottom (canvas verticalGradient)
    RoundFill,   // i: x y w h r
    RoundFrame,  // i: x y w h r t
    Line,        // f: x0 y0 x1 y1 thick
    Circle,      // f: cx cy r
    Ring,        // f: cx cy r thick
    Polygon,     // i: first point (pts index of x), count
    Pixel,       // i: x y
    Blit,        // tex; i: x y; mode 0 picture, 1 tint (color), 2 shade (color), 3 shade mirrored
    Glyph,       // tex (Alpha8); i: x y; color, alpha (each coverage value scaled by alpha)
    Art,         // tex (Index16): Retrowave art; f: x0 y0 scale; mode 1 smooth enlargement; cpu() draws it on a canvas
    Masked,      // tex (Xrgb frame) + tex2 (Alpha8 mask): Voidfall's tiles; f: dest x y w h, src x y w h; cpu() draws it
    Copy,        // tex (Trgb, a canvas's own pixels kept in the list): i: x y - copied as they are
    Island,      // tex (Trgb, kept in the list): i: x y - laid over what is there (pieces drawn on the processor: animated
                 // colours, whose shimmer works on the pixels)
    // (0.91.5, Step 3 part 3) LAYERS: the pieces between a LayerBegin and its LayerEnd are drawn on a picture of their own
    // (the card: an off-screen texture, clear to start with), and the LayerEnd lays it back with an effect - the passes the
    // battles make over their own pixels (Retrowave's chunky pixels, Voidfall's grade, the ripple, the hex they are cut to).
    // Drawn back on a canvas (replay) a layer is what the code did directly: the pieces drawn in place, then the effect in
    // place through cpu(), and what was under the layer put back outside the hex.
    // (0.91.5) pictures enlarged / squeezed by the card:
    Scaled,      // tex (Index8): a picture's rows i[4]..i[5] (of its h) enlarged to i[2] x i[3] real pixels with sharp edges between its
                 // pixels (art_card.cpp's scaled), its top left at i[0], i[1]; mode 1 dimmed (exhausted); alpha; cpu() draws it
    Stretch,     // tex (Argb): the picture stretched to i[2] x i[3] (nearest pixel, canvas pxStretch) at i[0], i[1], its colours x
                 // i[4] / 256; alpha; mode 1: f[0] / f[1] as wide / tall, blended across (the Twilight's Fall cards' turn)
    LayerBegin,  // i: x0 y0 x1 y1 (its rectangle, real pixels); mode 1: a picture of its own (clear to start with, laid over
                 // what is under it at the end - the pieces must cover what its effect reads, as a battle's backdrop does),
                 // 0: in place (the effect works on what is there, the pieces before the layer too; inside a mode 1 layer)
    LayerEnd,    // mode: the effect (LayerFx); i[4] 1: cut to the hex f[0..2] (centre x y, corner radius R, real pixels -
                 // mode 1 layers); the effect's own numbers in the rest (see LayerFx); tex: its table (chunky / grade);
                 // cpu: the effect on a canvas
    // (0.91.8, Step 4 part 2) a light: f: cx cy r (real pixels); color; i[0] strength (0..255), i[1] lift (x / 256 of each
    // channel added - lit things brighten), i[2] add (a glow over the dark) - Canvas::pxLight
    Light,
};

// (0.91.5) what a LayerEnd does to its layer
enum LayerFx : uint8_t {
    kFxNone = 0,
    kFxChunky = 1,  // i: x0 y0 x1 y1 (the blocks' area, clipped), f[3] block size: each block's average (a block of one colour
                    // kept), dithered, nearest palette colour (tex: 1024 x 32 table, x = g5 << 5 | b5, y = r5)
    kFxGrade = 2,   // i: x0 y0 x1 y1; f[3] period of the print lines, f[4] the look (voidfall.h), i[5] the grain's frame;
                    // tex: 256 x 1 table (r g b)
    kFxRipple = 3,  // i: x0 y0 x1 y1 (rows shifted inside x0..x1); f[3] amplitude, f[4] the wave's reach, f[5] its centre (game
                    // units), f[6] the time (ms in the hour), f[7] the canvas's scale (0: the 640 x 480 picture)
};
// (a mode 1 layer's end, kFxNone or kFxRipple, cut to the hex: tex = its rows worked out by the processor for the card - a
// picture (rows of the layer) x 3: row 0 each row's shift, 1 where the hex starts, 2 where it ends (real pixels), each
// value + 32768 in the red (high byte) and green (low byte) channels)

struct Cmd {
    Op op = Op::Fill;
    uint8_t mode = 0;
    int tex = -1, tex2 = -1;
    int clip[4] = {0, 0, 0, 0};  // x0 y0 x1 y1, real pixels
    uint32_t color = 0, color2 = 0;
    int alpha = 255;
    int i[6] = {0, 0, 0, 0, 0, 0};
    float f[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    const void* src = nullptr;                   // the object behind an Art / Masked piece (cpu)
    void (*cpu)(Canvas&, const Cmd&) = nullptr;  // draws an Art / Masked piece on a canvas (replay)
};

struct DrawList {
    DrawList();
    ~DrawList();
    DrawList(const DrawList&) = delete;
    DrawList& operator=(const DrawList&) = delete;
    int w = 0, h = 0;  // the real pixels it was recorded for
    std::vector<Cmd> cmds;
    std::vector<Tex> texs;
    std::vector<float> pts;                    // polygon points: x, y, x, y, ...
    std::vector<std::vector<uint32_t>> owned;  // pixels the list keeps (Copy)
    std::unordered_map<uint64_t, int> texOf;   // key -> texs index (one entry per picture per frame)
    // the game's pictures (Image) the list reads: their pixels -> the texs that point at them (a picture let go before the
    // list is done leaves a copy here - Image's destructor; see image.h)
    std::unordered_map<const void*, std::vector<int>> keep;
    void clear();
    int addTex(const Tex& t);
    int addImage(const Image& img);  // addTex(imageTex(img)), kept alive as above
    // (pixels the list keeps: islands, copies) a key that stays the same from frame to frame for the n-th such picture of
    // this size at this place - the card keeps one texture for it and fills it again - and a version that never repeats
    uint64_t ownedKey(int x, int y, int w, int h, uint64_t tag) const;
    static uint64_t nextVersion();
    int ownedCount = 0;
    // (0.91.5) something asked a recording canvas for its pixels (code that works on them, unaware of the list): what it
    // drew is missing from the list - the frame should be drawn the old way
    bool tainted = false;
};

// A key for a picture of the game (an Image): where it is and a sample of its pixels.
Tex imageTex(const Image& img);

// Draws the list on an ordinary canvas of the same real size, as drawing directly would have.
void replay(Canvas& c, const DrawList& l);
// Pieces [from, to) moved by (dx, dy) real pixels (an island: the pieces of one element on a small canvas of its own).
void replayRange(Canvas& c, const DrawList& l, size_t from, size_t to, int dx, int dy);
// What the graphics card shows, on the processor (tests): the list drawn on `out` (black first), then `picture` (the same
// real size) laid over it through its transparency byte.
void composite(Canvas& out, const DrawList& l, const Canvas& picture);
// A small canvas's pixels (with its transparency) laid over the list's picture at real pixel (x, y), clipped to clip.
void addIsland(DrawList& l, const Canvas& island, int x, int y, const int clip[4]);

}  // namespace dl
