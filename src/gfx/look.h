// The PC interface's look (the revamp of 2026-12, owner: "a PC strategy-game layout": metal frames, hologram windows, the letters
// Oxanium and Barlow Semi Condensed). In use on a sharp picture - every Windows / Steam Deck screen size but "Original 640x480";
// the Miyoo and the 640x480 picture keep the screens they were made with.
#pragma once

namespace look {

bool pc();

// While one of these lives, things are drawn the way they were: the game's own cards, dice, tiles and the map - the owner: "we
// already have our cards ... use the current design we have in place". Per thread.
struct Classic {
    Classic();
    ~Classic();
    Classic(const Classic&) = delete;
    Classic& operator=(const Classic&) = delete;
};

}  // namespace look
