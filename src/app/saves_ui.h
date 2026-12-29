// The Saved games screen (0.92; Windows / Steam Deck / Linux, the PC interface): from the title (Load game) and over a game (MENU > Saved
// games). The list on the left, what is in the chosen one on the right with its buttons: Load, Save over it (in a game), Rename, Delete.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "app/keyboard.h"
#include "game/saves.h"

class App;
class Canvas;
class GameSession;
class Input;
class Scene;

namespace savesui {

class Panel {
public:
    explicit Panel(GameSession* playing);  // the game it is opened over; nullptr: from the title
    ~Panel();
    bool update(App& app, const Input& in, uint32_t now);  // false: closed
    void draw(Canvas& c, uint32_t now);
    std::unique_ptr<GameSession> takeLoaded();  // a game was loaded: play it (the panel is done)

private:
    enum Act { aLoad, aOver, aRename, aDelete };
    int rows() const { return int(slots_.size()) + first(); }
    int first() const { return playing_ ? 1 : 0; }  // (in a game the first row is "Save this game")
    const saves::Slot* slot() const;                // the chosen one (nullptr: the first row, or nothing)
    std::vector<int> acts() const;
    void reload(const std::string& pick);  // the list read again, that file chosen
    void run(int act);
    void newSave();
    void say(const std::string& s, bool bad = false);
    void choose(int row, bool follow);

    GameSession* playing_;
    std::vector<saves::Slot> slots_;
    std::string suggested_;
    int sel_ = 0, act_ = -1, scroll_ = 0, shown_ = 8;  // act_ -1: the list has the cursor, else the button
    bool free_ = false;                                // (the wheel moved the list)
    int sure_ = -1;                                    // the button that asks "Sure?"
    kbd::Keyboard keys_;
    std::string renaming_;  // the file being renamed ("": a new save)
    std::string note_;
    bool noteBad_ = false;
    int clickRow_ = -1, clickAct_ = -1;
    std::unique_ptr<GameSession> loaded_;
};

}  // namespace savesui

std::unique_ptr<Scene> makeSavesScene();  // from the title
