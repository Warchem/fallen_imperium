// Fog of war (0.89.88; owner 2026-11-26: "a homebrew galactic event", a handicap for the people at the table only - the
// computer players keep seeing everything). Nothing here touches the rules or the save: it works out what one seat sees now,
// remembers what it saw before, and makes the two copies of the game the screens draw:
//   hidden() - the other players' units and command tokens taken out of every system that seat can't see;
//   known()  - the same, with the units last seen there put back (the "ghosts" the map draws faded under the mist).
// Planet control stays known (the control tokens are on the board for everyone), and so do the tiles themselves.
#pragma once
#include <cstdint>
#include <vector>

#include "engine/state.h"

namespace fog {

// The systems `viewer` sees now (1 = in sight): those with any of their units (ships, ground forces, structures) or planets they
// control, and every system next to one with their ships or a PDS of theirs.
std::vector<uint8_t> sight(const ti::Game& g, int viewer);

class View {
public:
    // Brings what the seat sees and remembers up to date (cheap; only when `version` - the session's state counter - changed).
    void refresh(const ti::Game& g, int viewer, uint64_t version);
    void reset();  // a new or a loaded game: nothing remembered
    int viewer() const { return viewer_; }
    bool sees(int sys) const { return sys < 0 || size_t(sys) >= seen_.size() || seen_[size_t(sys)] != 0; }
    int lastSeen(int sys) const;    // the round it was last in sight (-1: never)
    bool remembers(int sys) const;  // other players' units were there when it was last in sight (and it is out of sight now)
    int ghostShips(int sys) const;  // ships among them
    const std::vector<uint8_t>& seen() const { return seen_; }
    // The copies (made when first asked for after a change - the screens ask once a frame).
    const ti::Game& hidden() const;
    const ti::Game& known() const;

private:
    struct Planet {
        int16_t planet = -1;
        std::vector<ti::Force> units;  // [kSides]: everyone's but the viewer's
    };
    struct Memory {
        int16_t round = -1;  // -1: never seen
        bool any = false;    // other players' units were there
        int ships = 0;
        std::vector<ti::Force> space;  // [kSides]
        std::vector<Planet> planets;
    };
    void build() const;
    int viewer_ = -1;
    uint64_t version_ = ~0ull;
    const ti::Game* src_ = nullptr;
    std::vector<uint8_t> seen_;
    std::vector<Memory> mem_;
    mutable uint64_t built_ = ~0ull;
    mutable ti::Game hidden_, known_;
};

}  // namespace fog
