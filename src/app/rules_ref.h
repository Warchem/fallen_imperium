// The Rules Reference (0.91.49, owner 2026-12-20: "how are you planning to add the rules reference and rulebooks into the game?
// ... a combination of both?"): the Living Rules Reference 2.0 inside the game - every topic with a plain "In short", our own
// "In this game" notes, the official text, and links between topics. Opened from the title screen (the holo-codex, X), from the
// in-game MENU (at the topic of the question you are answering) and from the tutorial's lessons (R1 "Why?").
// The text comes from tools/gen_rules.py (src/app/gen/rules_lrr.inc).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "app/keyboard.h"
#include "core/input.h"
#include "gfx/canvas.h"

class App;
class Scene;
namespace ti {
struct Game;
struct Decision;
}  // namespace ti

namespace rulesref {

struct RuleLine {
    uint8_t kind;  // 0 text, 1 numbered rule, 2 sub-rule (a, b ...), 3 heading, 4 question, 5 answer, 6 a card's name
    const char* num;
    const char* text;  // ("\n": a new line within the paragraph)
};
struct RuleTopic {
    const char* id;     // "58"; "0" Complete Setup, "E" Errata, "F" FAQ; (0.91.51) "TE5", "TF3", "DS12"
    const char* title;  // "Movement"
    uint8_t group;      // 0 .. kGroups - 1
    const char* shortText;
    const char* note;    // "In this game" (nullptr: none)
    const char* update;  // (0.91.51) a newer ruling (Thunder's Edge's) on this older topic (nullptr: none)
    int first, count;  // its lines
    int relFirst, relCount;
};
// groups 0-7 the Living Rules Reference's, 8 Thunder's Edge, 9 Twilight's Fall, 10 Discordant Stars' rules, 11 its factions
constexpr int kGroups = 12;
// (0.91.51) the books: 0 the Living Rules Reference 2.0, 1 Thunder's Edge, 2 Twilight's Fall, 3 Discordant Stars
constexpr int kBooks = 4;
int bookOf(int group);
const char* bookName(int book);
int topicCount();
const RuleTopic& topic(int i);
const RuleLine& line(int i);
int related(const RuleTopic& t, int k);  // a related topic's index
int find(const std::string& id);         // the topic with that number ("58"), -1 none
const char* groupName(int g);            // "Map and movement"
const char* groupTab(int g);             // "Map"
std::string label(int i);                // "Rules 58: Movement" (the lessons' and goal panel's line)
// the topic that explains what the game is asking (-1: none fits)
int contextTopic(const ti::Game& g, const ti::Decision& d);
// topics that mention `query` (in the title first, then "In short", then the text), best first
std::vector<int> search(const std::string& query);

// The reader: the index (sections, A-Z, search) and a topic's page. Laid out for 640 x 480 units.
class Reader {
public:
    // topic -1: the index; otherwise straight at that topic (B then closes it)
    explicit Reader(int topic = -1);
    // false: closed
    bool update(App& app, const Input& in, uint32_t now);
    void draw(Canvas& c, uint32_t now);
    int shownTopic() const { return view_ == kTopic ? topic_ : -1; }
    bool typing() const { return keys_.open; }

private:
    enum View { kIndex, kTopic };
    struct Row {
        uint8_t kind;  // 0 label, 1 in short, 2 in this game, 3 text, 4 heading, 5 gap, 7 a newer ruling, 8 a card's name
        std::string num, text;
        int h = 0, indent = 0;
        uint32_t colour = 0, numColour = 0;
    };
    std::vector<int> list() const;  // the topics in the chosen section
    // (0.91.51) the chosen book's sections: -1 A-Z (the Living Rules Reference's), a group, -2 the search's results
    std::vector<int> sections() const;
    int section() const;
    void openTopic(int t, bool remember);
    void buildRows();
    void scrollText(int d);  // (0.91.77: the wheel over the page / over the list, their scroll bars)
    void scrollList(int d);
    void drawIndex(Canvas& c, uint32_t now);
    void drawTopic(Canvas& c, uint32_t now);
    void drawPc(Canvas& c, uint32_t now);  // (the PC interface: the list at the left, the page beside it)
    void drawPage(Canvas& c, int x0, int w, int top, int bottom, int barX);                         // the page's rows, from textScroll_
    void drawRelated(Canvas& c, const RuleTopic& t, int x, int right, int y, bool active);          // the related topics as chips

    int textW_ = 0;                   // the page's width its rows are wrapped to (0: the usual one)
    int rowsTopic_ = -1, rowsW_ = -1;  // what rows_ holds now
    View view_ = kIndex;
    int book_ = 0, tab_ = 0, sel_ = 0, scroll_ = 0, listShown_ = 12;
    int topic_ = -1, textScroll_ = 0, textShown_ = 0, link_ = 0;
    bool direct_ = false;  // opened at a topic: B closes it (once its history is used up)
    std::vector<int> history_;
    std::string query_;
    std::vector<int> found_;
    kbd::Keyboard keys_;
    std::vector<Row> rows_;
    // (the mouse) a click this frame
    int clickTab_ = -1, clickLink_ = -1, clickBook_ = -1, clickTopic_ = -1;
    bool clickSearch_ = false;
    bool listFree_ = false;  // (0.91.77) the wheel moved the list: it no longer follows the chosen topic (until a key moves that)
};

// the title screen's: the reader as a screen of its own
std::unique_ptr<Scene> makeRulesScene(int topic = -1);

}  // namespace rulesref
