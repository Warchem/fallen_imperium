// (0.91.19) The title's look for screens opened from the title in other files (Online game): its backdrop, see-through
// panels and menu, in the tileset's colours (scene_title.cpp).
#pragma once
#include <cstdint>
#include <vector>

#include "gfx/canvas.h"
#include "ui/widgets.h"

void titleScreenBackdrop(Canvas& c, uint32_t now);
void titleScreenPanel(Canvas& c, Rect r, int radius);
void titleScreenMenu(Canvas& c, Rect r, const std::vector<MenuItem>& items, int selected, uint32_t now, int* pick, int rowH = 40);
bool titleScreenAnimated();  // the backdrop moves (the art tilesets)
