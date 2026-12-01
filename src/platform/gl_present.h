// (0.91.3, the plan after 0.90.0, Step 3 part 1: the final picture on the graphics card) One OpenGL path for the
// Windows and the Steam Deck / Linux builds: each frame the game's picture goes to the graphics card as a texture
// and is drawn into the window there - pixel for pixel when it was made for the window, at a whole-number
// enlargement with sharp square pixels, otherwise enlarged with a sharp bicubic filter (Catmull-Rom) instead of
// the processor's nearest-pixel copy. The swap waits for the screen's refresh (no tearing).
//
// The backends make the context (WGL on Windows, SDL2 on Linux) and hand over a function to look the GL
// functions up; nothing here includes a GL header or links a GL library. OpenGL 3.3 core is asked for; anything
// less - or a failure here - and the backend keeps its old way of showing the picture (DirectX / GDI on
// Windows, SDL's renderer on Linux).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace dl {
struct DrawList;
}

namespace glp {

using GetProc = void* (*)(const char* name);

class Presenter {
public:
    Presenter();
    ~Presenter();
    Presenter(const Presenter&) = delete;
    Presenter& operator=(const Presenter&) = delete;

    // With the GL context current. false (why says it) if this context can't show the picture.
    bool init(GetProc get, std::string& why);
    bool ready() const;
    // The picture (rows of 0x00RRGGBB, w x h pixels) into the drawable (dw x dh pixels) at (x, y) from the
    // top left, destW x destH pixels; black around it. false: a GL error - the backend should stop using GL.
    bool draw(const uint32_t* px, int w, int h, int dw, int dh, int x, int y, int destW, int destH);
    // The same picture again (a window repaint) - nothing is uploaded.
    bool redraw(int dw, int dh);
    void shutdown();  // with the context still current
    // "OpenGL <version> - <renderer> (<vendor>)" for the log and the system information screen
    const std::string& info() const;
    // (tests) how the last picture was filtered: 0 pixel for pixel, 1 whole-number enlargement, 2 bicubic
    int lastMode() const;

    // (0.91.4, Step 3 part 2) the game screen's map drawn by the card under the picture (gl_draw.h). After init(), with
    // the context current; false (why) - the map stays the processor's and nothing else changes.
    bool initMap(GetProc get, std::string& why);
    bool mapReady() const;
    // the map for the next draw(): drawn over the picture's rect, the picture laid over it through its transparency byte
    // (canvas.h). nullptr (or after one draw): the picture alone, as before. (0.91.5) whole: the list is the whole picture -
    // draw() then uploads nothing and draws no picture over it.
    void setUnderlay(const dl::DrawList* l, bool whole = false);
    std::string mapStats() const;
    // (tests: TI4_UITEST_ONLY=glcheck) the list alone drawn into the drawable's top left on black, its l.w x l.h pixels
    // read back (0x00RRGGBB, top row first); dw x dh = the drawable (at least the list's size)
    bool testMap(const dl::DrawList& l, int dw, int dh, std::vector<uint32_t>& out);

private:
    bool paint(int dw, int dh, const dl::DrawList* under);
    struct Impl;
    Impl* impl_;
};

}  // namespace glp
