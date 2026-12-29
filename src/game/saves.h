// Named saves (0.92, owner: "named save slots"; Windows / Steam Deck / Linux). A game still saves itself after every answer into its own
// file (savegame.ti4 = Continue; Twilight's Fall: twilights-fall.ti4). A named save is a copy of that file in the folder "saves" beside
// it. Loading one puts the copy in the live file's place and plays on from there: the named save stays as it was.
// The game under Continue is never lost: before a new game or a loaded one takes its place it is kept in the list by itself (the last
// kKeptMost of them), unless a named save already holds the same position.
// Every save file ends with a few lines after its answers ("#game ...") that say what is in it, so the list needn't play a game out to
// show its round and score. The engine stops reading at the last answer: older versions open these files too.
#pragma once
#include <memory>
#include <string>
#include <vector>

class GameSession;

namespace saves {

constexpr int kKeptMost = 3;

struct Seat {
    std::string faction;  // its key
    int vp = 0, color = -1;
    bool you = false;
};
struct Info {
    std::string name;  // "" = no name (the live game, or one kept by itself)
    int round = 0, phase = 0, goal = 0, answers = 0, modules = 0;
    long long when = 0;       // seconds since 1970 (0: an older save, not noted)
    std::vector<Seat> seats;  // in table order (none: an older save)
    const Seat* you() const;
};
struct Slot {
    std::string file;  // its file name in folder()
    Info info;
    bool kept = false;  // kept by itself
};

std::string folder();                                // "<where the live save is>/saves/"
std::string trailer(const GameSession& s);           // the lines after the answers (GameSession::save writes them)
bool read(const std::string& path, Info& out);       // false: no such file, or not a save
std::vector<Slot> list();                            // newest first
bool any();                                          // is there one (quick)
std::string suggest(const GameSession& s);           // a name for a new save: "Vuil'raith round 5"
// A copy of the running game under a name; file "" = a new one, else over that one. false: it couldn't be written.
bool write(GameSession& s, const std::string& name, const std::string& file);
bool rename(const std::string& file, const std::string& name);
bool remove(const std::string& file);
// The live game (Twilight's Fall's / the casual one) is about to be replaced: kept in the list by itself when nothing else holds it.
void keepLive(bool twilight);
// The saved game, ready to play and in the live file's place; nullptr: `err` says why (nothing was changed then).
std::unique_ptr<GameSession> load(const std::string& file, std::string* err);

}  // namespace saves
