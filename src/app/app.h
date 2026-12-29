// The application shell: main loop, screen stack, settings and diagnostics.
#pragma once
#include <csignal>
#include <cstdint>
#include <deque>
#include <memory>
#include <thread>
#include <string>
#include <vector>

#include "core/input.h"
#include "core/settings.h"
#include "gfx/canvas.h"
#include "gfx/drawlist.h"
#include "platform/platform.h"

#define TI4_VERSION "0.92.01"
#if defined(_WIN32) || defined(TI4_SDL2)
#define TI4_STAGE "Stage 12: PC edition \xC2\xB7 Beta"
#else
#define TI4_STAGE "Beta"  // (0.58.0: the Miyoo build again - same game as the PC edition)
#endif

class App;

class Scene {
public:
    virtual ~Scene() = default;
    virtual void update(App& app, const Input& in, uint32_t now) = 0;
    virtual void draw(App& app, Canvas& c, uint32_t now) = 0;
    virtual bool animating() const { return false; }  // redraw every frame?
    // By default B and MENU leave a screen; the button test needs every key.
    virtual bool wantsAllButtons() const { return false; }
    // 0.58.4 (owner: clicking a tile under the production window built units he didn't want): does a left click on
    // nothing clickable count as A? (Rows, lists and buttons are always clicked as themselves.)
    virtual bool bareClickIsA(float x, float y) const { (void)x; (void)y; return true; }
    // Holding SELECT for 3 s swaps the screen method (rescue for a black screen).
    virtual bool allowsScreenRescue() const { return true; }
    // Keyboard & mouse (0.27.0): WASD moves this screen's map camera (Input::panX/Y);
    // elsewhere WASD works as the D-pad.
    virtual bool wantsPan() const { return false; }
    // ... and only WASD (0.43.0): a screen with a map whose current editor turns values with left / right
    virtual bool keysPan() const { return wantsPan(); }
    // the mouse wheel at (x, y) moves through a list (Up / Down) instead of zooming a map (0.28.2)
    virtual bool wheelScrolls(float x, float y) const { (void)x; (void)y; return !wantsPan(); }
    // The program is closing (window closed, signal): keep anything worth keeping.
    virtual void onQuit() {}
    // Widescreen (0.46.0): true for a screen laid out for the whole width (theme::screenW()).
    // Others are drawn centred at 640 units, their full-width backgrounds and bars
    // stretched to the edges; the mouse stays in whole-screen units (theme::legacyX()).
    virtual bool wide() const { return false; }
};

struct KeyLogEntry {
    Btn btn;
    bool down;
    int raw;
    uint32_t t;
};

class App {
public:
    App(Platform& p, Settings& s);
    ~App();
    int run();

    void push(std::unique_ptr<Scene> s);
    void pop();
    Scene* top() { return stack_.empty() ? nullptr : stack_.back().get(); }  // (tests that drive the screens themselves)
    void quit() { quit_ = true; }
    // Holding SELECT for 3 s on any screen asks main() to switch between the
    // fbdev and SDL screen methods (a rescue if the screen stays black).
    bool switchRequested() const { return switch_; }
    void markDirty() { dirty_ = true; }
    // Set by SIGTERM (e.g. OnionOS shutting down) so we exit cleanly.
    void setStopFlag(volatile std::sig_atomic_t* f) { stopFlag_ = f; }

    Platform& platform() { return platform_; }
    // (0.91.35) a text field is open this frame: the keyboard types into it (asked again every frame while it is; a screen that
    // goes away with one open lets it go by itself)
    void textEntry(bool on) {
        if (on) wantText_ = true;
    }
    Settings& settings() { return settings_; }

    bool flip() const { return flip_; }
    void setFlip(bool f);
    bool rotateOutput() const { return platform_.defaultRotate() != flip_; }

    // (0.91.0) The interface size (Options; setting "ui_size": 0 Auto, 1 Small, 2 Normal, 3 Large, 4 Extra large).
    // Every screen is laid out for 480 units tall and drawn on canvas_, as big as the window allows. A screen that can use
    // more room (the game screen) draws on sizedCanvas() instead: the same real pixels, more units (smaller text and
    // panels, more map), and calls showSized() so that canvas is the one shown - its menus and other screens laid out for
    // 480 units go on canvas_ over a copy of it. Extra large (and a screen too small for more) = no second canvas.
    Canvas& sizedCanvas() { return sizedOn_ ? sized_ : canvas_; }
    bool sizedOn() const { return sizedOn_; }
    void showSized() { showSized_ = true; }
    bool shownSized() const { return shownSized_; }  // the last frame shown was the sized canvas (the mouse is in its units)
    int uiSize() const { return uiSize_; }           // the size in use: 1 Small .. 4 Extra large
    int uiSizeSetting() const;                       // 0 Auto .. 4
    void updateUiSize() { checkSized(); }            // (the Options screen: the setting changed - at once)
    static int uiSizeHeight(int size);                // the units tall each size is laid out for
    // (tests that draw scenes themselves) before a frame: the canvases follow the settings; after it: did the scene draw
    // on the sized canvas (then that is the picture)
    void testFrame() {
        checkScale();
        checkSized();
        showSized_ = false;
    }
    // (0.91.4: also without an interface size - the game screen then drew on canvas_, not on the test's own canvas; the
    // watched-game frames of --uitest had come out black since 0.91.0)
    bool testShowsSized() const { return showSized_; }

    // (0.91.4, the plan after 0.90.0, Step 3 part 2) The map drawn by the graphics card: a canvas with `like`'s units that
    // records what is drawn on it (the background and the map) for the card to draw under this frame's picture, at the
    // window's own pixels; the picture must then be see-through where the map shows (canvas.h). nullptr: not this frame
    // (no card for it, the picture turned round, the setting off) - draw on `like` as before.
    Canvas* mapRecorder(const Canvas& like);
    bool mapRecorded() const { return mapUsed_; }  // (this frame's map went to the card)
    const dl::DrawList& mapList() const { return mapList_; }
    void testMapOff(bool off) { mapOff_ = off; }    // (tests: the same frame with the map on the processor)
    void testMapFrame() { mapUsed_ = pictureUsed_ = false; }  // (tests that draw scenes themselves: a new frame)
    // (0.91.5, Step 3 part 3) The whole picture drawn by the graphics card: a canvas with `like`'s units recording into the
    // map's list (one list for the frame - the map, then everything over it), at the window's own pixels. The frame is then
    // the list alone - the canvases aren't shown. A scene asks for one per canvas it draws on (the game layer, the screens
    // over it laid out for 480 units: the same list). nullptr: not this frame - draw as before.
    Canvas* pictureRecorder(const Canvas& like);
    bool pictureRecorded() const { return pictureUsed_; }
    void dropPicture() {  // (a scene that couldn't get a recorder for each of its canvases: this frame as before)
        mapList_.clear();
        mapUsed_ = pictureUsed_ = false;
    }
    void testPictureOff(bool off) { pictureOff_ = off; }  // (tests: the map alone on the card, the rest on the processor)

    const std::deque<KeyLogEntry>& keyLog() const { return keyLog_; }
    float fps() const { return fps_; }
    float drawMs() const { return drawMs_; }
    float presentMs() const { return presentMs_; }

private:
    void checkScale();
    void checkSized();  // (0.91.0) the interface size's canvas follows canvas_ and the setting
    void mouseAndPan(const KeyEvent& e, uint32_t now);
    std::vector<Btn> injected_;
    Btn leftBtn_ = Btn::None;
    float dragDist_ = 0, wheelAcc_ = 0;
    bool wheelTurned_ = false;  // (0.91.77) a scrolling part moved: what is under the pointer is looked up again after the draw
    bool panHeld_[4] = {}, panAsDpad_[4] = {};
    bool panFast_ = false;                       // (0.72.0) Shift held: the camera goes faster
    bool edging_ = false;                        // (0.72.0) the pointer is at an edge (edge scrolling)
    uint32_t pointerAt_ = 0, keyAt_ = 0;          // (0.72.0) when the mouse last moved / a key or button was last pressed
    void drawPointerLight(const Scene& top);      // (0.72.0) the button under the pointer lights up
    Platform& platform_;
    bool wantText_ = false;  // (0.91.35)
    Settings& settings_;
    Canvas canvas_;
    Canvas sized_{1, 1, 1.f};
    bool sizedOn_ = false, showSized_ = false, shownSized_ = false;
    int uiSize_ = 4;
    Canvas& shownCanvas() { return shownSized_ ? sized_ : canvas_; }
    Input input_;
    std::vector<std::unique_ptr<Scene>> stack_;
    std::vector<std::unique_ptr<Scene>> graveyard_;  // popped scenes, freed after the frame
    std::deque<KeyLogEntry> keyLog_;
    bool quit_ = false, dirty_ = true, flip_ = false, switch_ = false;
    float fps_ = 0, drawMs_ = 0, presentMs_ = 0;
    volatile std::sig_atomic_t* stopFlag_ = nullptr;
    std::thread preload_;  // (0.91.x, Step 2) reads the big pictures ahead (portraits, the comms backgrounds, card backs)
    dl::DrawList mapList_;                // (0.91.4) this frame's map for the graphics card
    std::unique_ptr<Canvas> mapRec_;      // the canvas recording it
    bool mapUsed_ = false, mapOff_ = false;
    std::unique_ptr<Canvas> picRec_[2];  // (0.91.5) the canvases recording the whole picture (the game layer's units, the 480-unit screens')
    bool pictureUsed_ = false, pictureOff_ = false;
};

// Screens
std::unique_ptr<Scene> makeTitleScene();
std::unique_ptr<Scene> makeNewGameScene(bool twilight = false, bool online = false);  // twilight: the Twilight's Fall game mode (0.89.1);
                                                                                     // online: hosting an online game (0.91.19)
std::unique_ptr<Scene> makeOnlineScene();  // (0.91.19) Online game: host, join, your name, how it works
std::unique_ptr<Scene> makeTournamentScene();  // 0.80.0: league mode (scene_league.cpp)
std::unique_ptr<Scene> makeTestsMenuScene();
std::unique_ptr<Scene> makeOptionsScene();
std::unique_ptr<Scene> makeControlsScene();
std::unique_ptr<Scene> makeMusicScene();  // 0.68.0: Options -> Music player
std::unique_ptr<Scene> makeComingSoonScene(const std::string& title, const std::string& sub, const std::vector<std::string>& entries);
std::unique_ptr<Scene> makeButtonTestScene();
std::unique_ptr<Scene> makeDisplayTestScene();
std::unique_ptr<Scene> makeSystemInfoScene(App& app);
