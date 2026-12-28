// The PC interface's pieces (the revamp of 2026-12): the Command deck's metal bars and frame, and windows of hologram glass lit in
// the tileset's colour (owner: "the frame stays; the light follows the tileset"). Used while look::pc() - a sharp picture on
// Windows / the Steam Deck; the shared widgets (widgets.h) draw themselves with these, so every screen follows.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/canvas.h"
#include "gfx/font.h"
#include "gfx/look.h"

namespace holo {

struct Palette {
    uint32_t tint;   // the hologram's light
    uint32_t trim;   // titles, the main button
    uint32_t metal;  // the frame
};
const Palette& palette();  // (the tileset in use)
// Every screen's own colours (theme.h: panels, borders, the light) set to the palette, or to the old ones off a sharp picture.
// The app calls it before each frame.
void refresh();

inline bool on() { return look::pc(); }

uint32_t tint();
uint32_t trim();
uint32_t tintText();  // the tint, light enough to read

constexpr int kCapH = 22;  // a window's caption

// Glass: a dark pane lit from the top in the tint, fine scan lines over it, a thin edge (edge 0: the tint). bright 0..2: how much
// light is in it. Takes the mouse from the map under it when `panel`.
void glass(Canvas& c, Rect r, int bright = 0, uint32_t edge = 0, int alpha = 236, bool panel = true);
// Metal: a bar (a caption, the top bar) with a lit line along its lower edge.
void metal(Canvas& c, Rect r, uint32_t line = 0, int alpha = 255);
// The caption: metal, the title in spaced capitals, `sub` small at the right. Returns where the sub starts (for buttons left of it).
int caption(Canvas& c, Rect r, const std::string& title, const std::string& sub = "", uint32_t line = 0, int rightPad = 0);
// The projector above a window: a small metal bar with a lit slit.
void emitter(Canvas& c, Rect window);
// A whole window: the projector, the caption, the glass. Returns the room inside (below the caption, no padding).
Rect window(Canvas& c, Rect r, const std::string& title, const std::string& sub = "", uint32_t line = 0, bool withEmitter = true);
// A whole page over the game on the 480-unit layer: everything behind it dimmed (and out of the mouse's reach), a window as wide as the
// screen lets it (up to maxW), between the top bar and the hint bar. Returns the room inside.
Rect page(Canvas& c, const std::string& title, const std::string& sub = "", int maxW = 860, Rect* at = nullptr);
// the rect nearest to rects[at] in a direction (dx, dy): left / right stay in the row; -1 none (screens of cards)
int nearest(const std::vector<Rect>& rects, int at, int dx, int dy);
// Words in the title's colours (the owner's gradient: #ee5011 at the top to #fad41f), in capitals.
void gradient(Canvas& c, const FontData& f, int x, int y, const std::string& s, float gap, int top, int span);
bool& embedded();  // (the screen is being drawn inside a pop-up window: the page is the whole of its canvas)
// The bar along the bottom: metal, its upper corners cut.
void console(Canvas& c, Rect r);
// The deck's frame round a full screen (title, menus): metal along the edges, a lit line round the opening. top / bottom = the
// bars' heights in units; the opening's corners are cut.
void deck(Canvas& c, int top, int bottom, int side = 12);

// Key badges. The label is a pad name ("A", "START") - keyLabel() turns it into the key bound to it.
int keyWidth(const std::string& label);
int key(Canvas& c, int x, int y, const std::string& label, bool onTrim = false);  // 14 high; returns its width

enum class Btn_ { Plain, On, Primary, Off, Good, Bad };
// A button: its label, then its key. Primary: the trim's colour, two corners cut. (No mouse area: the caller registers it.)
void button(Canvas& c, Rect r, const std::string& label, const std::string& keyName, Btn_ state = Btn_::Plain, bool caps = false);
int buttonWidth(const std::string& label, const std::string& keyName, bool caps = false);

// The row under the cursor / a chosen one.
void row(Canvas& c, Rect r, bool strong = true, int alpha = 255);
// A section label (spaced capitals in the trim's colour; light: in the tint). Returns its width.
int label(Canvas& c, int x, int y, const std::string& s, bool light = false);
void rule(Canvas& c, int x0, int x1, int y, int alpha = 50);  // a thin line in the tint

}  // namespace holo
