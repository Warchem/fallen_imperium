// The PC interface's title-side screens (boards Options, Campaigns, Online game, Rules Codex ...): the Command deck's frame round
// the sky - the game's name, where you are, Back - and the keys along its foot. A Page draws the frame and gives the canvas its
// whole width (coordinates from the left edge of the screen, the mouse too) until it goes out of scope.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "gfx/canvas.h"
#include "gfx/font.h"

namespace menupage {

constexpr int kTop = 34, kFoot = 44;  // the bars' heights

class Page {
public:
    // crumb: where you are ("Options"); back: the word beside the Back key ("" = no Back at the top)
    Page(Canvas& c, const std::string& crumb, const std::string& back = "Back", int foot = kFoot);
    ~Page();
    Page(const Page&) = delete;
    Page& operator=(const Page&) = delete;
    int W = 0;
    Rect in{};  // the opening, a little inside its frame
    // a window of glass in the middle of the opening, w wide at most; returns its inside
    Rect panel(int w, int h = 0);
    // the keys, in the middle of the foot (a click presses them); rightRoom: kept free at the right for a button
    void hints(const std::vector<std::pair<std::string, std::string>>& h, int rightRoom = 0);

private:
    Canvas& c_;
    int ox_, vw_, oh_, foot_;
    Rect clip_;
};

// Tabs in a row (On = the open one); a click calls pick(i). Returns the x after the last one.
int tabs(Canvas& c, int x, int y, const std::vector<std::string>& names, int sel, const std::function<void(int)>& pick, bool focus = false);
// A tick box, 14 units
void tick(Canvas& c, int x, int y, bool on, bool enabled = true);
// Words wrapped into w, at most `lines` rows (0 = all); returns the y under them
int words(Canvas& c, const FontData& f, int x, int y, int w, const std::string& text, uint32_t col, int lines = 0, int lineH = 0);

}  // namespace menupage
