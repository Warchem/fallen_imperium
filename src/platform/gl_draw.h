// (0.91.4, the plan after 0.90.0, Step 3 part 2) The recorded map (gfx/drawlist.h) drawn by the graphics card.
//
// One shader does every piece: filled rectangles and polygons, anti-aliased circles, rings, lines and rounded
// rectangles worked out per pixel the way the canvas does, letters and pictures from a texture atlas (exact texel for
// texel at 1:1), Retrowave's art enlarged with sharp edges between its pixels, Voidfall's tiles through their masks.
// Pieces go into one vertex buffer and are drawn in as few calls as the textures allow; each keeps its own clip.
// Pictures stay on the card under their key and are uploaded again only when their version changes.
//
// Like gl_present, it looks the GL functions up through the backend's GetProc and includes no GL header.
#pragma once
#include <cstdint>
#include <string>

namespace dl {
struct DrawList;
}

namespace glp {

using GetProc = void* (*)(const char* name);

class MapRenderer {
public:
    MapRenderer();
    ~MapRenderer();
    MapRenderer(const MapRenderer&) = delete;
    MapRenderer& operator=(const MapRenderer&) = delete;

    // With the GL context current. false (why says it) if this context can't draw the map.
    bool init(GetProc get, std::string& why);
    bool ready() const;
    // The list into the bound framebuffer (dw x dh pixels): its real pixel (0, 0) at (x, y) from the drawable's top left,
    // its w x h pixels over destW x destH. Leaves blending on (premultiplied). false: a GL error.
    bool draw(const dl::DrawList& l, int dw, int dh, int x, int y, int destW, int destH);
    // The same pieces again (a window repaint): nothing uploaded.
    bool redraw(int dw, int dh);
    void shutdown();  // with the context still current
    // "N pieces in M calls, K pictures uploaded (B KB)" for the last frame (logs / tests)
    std::string stats() const;

private:
    struct Impl;
    Impl* impl_;
};

}  // namespace glp
