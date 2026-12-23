// SDL2 backend for the Linux desktop / Steam Deck build (owner, 2026-10-24:
// a one-off build to play on his Steam Deck) and the macOS build. Only compiled
// with TI4_SDL2. SDL2 is opened at runtime (libSDL2-2.0.so.0 - SteamOS has it;
// on macOS libSDL2-2.0.0.dylib from the app's Frameworks folder or Homebrew), so
// the program has no build-time dependency on it.
//
// The picture (0.27.0): Picture = Sharp draws at the screen's resolution (4:3,
// shown pixel for pixel - 1067x800 on the Deck); Original draws 640x480 and
// scales it up, as before.
// Controls:
//   Steam Deck / gamepad: D-pad or left stick, A B X Y, L1 / R1 (bumpers),
//     L2 / R2 (triggers), View = START, Menu = MENU, stick clicks (L3 / R3)
//     = SELECT, right stick = the map camera.
//   Keyboard & mouse (as the Windows version, 0.27.0): WASD moves the map
//     camera (Controls = Controller: WASD is the D-pad), arrows = D-pad, Space
//     A, Backspace B, Esc = the game menu, Tab = view the map, X, V = Y, Q / E =
//     L1 / R1, Z / C = L2 / R2, Enter START, R SELECT, F11 full screen.
//   Mouse / touch screen: point, left click (tap) = A, right drag = camera,
//     right click = B, wheel = smooth zoom.
#ifdef TI4_SDL2
#include <dlfcn.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <SDL2/SDL.h>

#include "app/app.h"
#include "core/keymap.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/settings.h"
#include "platform/gl_present.h"
#include "platform/platform.h"

namespace {

struct Api {
    int (*Init)(Uint32);
    void (*Quit)();
    const char* (*GetError)();
    SDL_bool (*SetHint)(const char*, const char*);
    int (*GetDesktopDisplayMode)(int, SDL_DisplayMode*);
    SDL_Window* (*CreateWindow)(const char*, int, int, int, int, Uint32);
    void (*DestroyWindow)(SDL_Window*);
    int (*SetWindowFullscreen)(SDL_Window*, Uint32);
    Uint32 (*GetWindowFlags)(SDL_Window*);
    SDL_Renderer* (*CreateRenderer)(SDL_Window*, int, Uint32);
    void (*DestroyRenderer)(SDL_Renderer*);
    int (*RenderSetLogicalSize)(SDL_Renderer*, int, int);
    int (*SetRenderDrawColor)(SDL_Renderer*, Uint8, Uint8, Uint8, Uint8);
    int (*RenderClear)(SDL_Renderer*);
    int (*RenderCopy)(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_Rect*);
    void (*RenderPresent)(SDL_Renderer*);
    SDL_Texture* (*CreateTexture)(SDL_Renderer*, Uint32, int, int, int);
    void (*DestroyTexture)(SDL_Texture*);
    int (*UpdateTexture)(SDL_Texture*, const SDL_Rect*, const void*, int);
    int (*PollEvent)(SDL_Event*);
    int (*NumJoysticks)();
    SDL_bool (*IsGameController)(int);
    SDL_GameController* (*GameControllerOpen)(int);
    const char* (*GameControllerName)(SDL_GameController*);
    const char* (*GetKeyName)(SDL_Keycode);
    int (*ShowCursor)(int);
    int (*GetRendererOutputSize)(SDL_Renderer*, int*, int*);
    void (*GetWindowSize)(SDL_Window*, int*, int*);
    void (*GetVersion)(SDL_version*);
    void (*SetWindowSize)(SDL_Window*, int, int);
    void (*SetWindowPosition)(SDL_Window*, int, int);
    // (0.91.3, Step 3) the picture on the graphics card through OpenGL
    int (*GL_SetAttribute)(SDL_GLattr, int);
    void (*GL_ResetAttributes)();
    SDL_GLContext (*GL_CreateContext)(SDL_Window*);
    void (*GL_DeleteContext)(SDL_GLContext);
    int (*GL_MakeCurrent)(SDL_Window*, SDL_GLContext);
    int (*GL_SetSwapInterval)(int);
    void (*GL_SwapWindow)(SDL_Window*);
    void* (*GL_GetProcAddress)(const char*);
    void (*GL_GetDrawableSize)(SDL_Window*, int*, int*);
    void (*StartTextInput)();  // (0.91.35) typed chat
    void (*StopTextInput)();
};
void* (*g_glProc)(const char*) = nullptr;  // (for glp::Presenter's look-ups)
void* glProc(const char* name) { return g_glProc ? g_glProc(name) : nullptr; }

// Raw codes in KeyEvent: keyboard = SDL keycode, pad buttons and axes above these.
constexpr int kRawPad = 0x20000, kRawAxis = 0x21000;

// (0.72.0) SDL's key codes -> the portable keys of the key bindings (core/keymap)
int portableKey(SDL_Keycode k) {
    using namespace keymap;
    if (k >= SDLK_a && k <= SDLK_z) return 'A' + int(k - SDLK_a);
    if (k >= SDLK_0 && k <= SDLK_9) return '0' + int(k - SDLK_0);
    if (k >= SDLK_F1 && k <= SDLK_F12) return KF1 + int(k - SDLK_F1);
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9) return KNum0 + 1 + int(k - SDLK_KP_1);
    switch (k) {
        case SDLK_KP_0: return KNum0;
        case SDLK_SPACE: return KSpace;
        case SDLK_BACKSPACE: return KBackspace;
        case SDLK_TAB: return KTab;
        case SDLK_RETURN: return KEnter;
        case SDLK_KP_ENTER: return KNumEnter;
        case SDLK_ESCAPE: return KEsc;
        case SDLK_UP: return KUp;
        case SDLK_DOWN: return KDown;
        case SDLK_LEFT: return KLeft;
        case SDLK_RIGHT: return KRight;
        case SDLK_LSHIFT: case SDLK_RSHIFT: return KShift;
        case SDLK_LCTRL: case SDLK_RCTRL: return KCtrl;
        case SDLK_LALT: case SDLK_RALT: return KAlt;
        case SDLK_INSERT: return KInsert;
        case SDLK_DELETE: return KDelete;
        case SDLK_HOME: return KHome;
        case SDLK_END: return KEnd;
        case SDLK_PAGEUP: return KPageUp;
        case SDLK_PAGEDOWN: return KPageDown;
        case SDLK_CAPSLOCK: return KCapsLock;
        case SDLK_KP_PLUS: return KNumAdd;
        case SDLK_KP_MINUS: return KNumSub;
        case SDLK_KP_MULTIPLY: return KNumMul;
        case SDLK_KP_DIVIDE: return KNumDiv;
        case SDLK_KP_PERIOD: return KNumDot;
        case SDLK_MINUS: case SDLK_EQUALS: case SDLK_LEFTBRACKET: case SDLK_RIGHTBRACKET: case SDLK_SEMICOLON: case SDLK_QUOTE:
        case SDLK_COMMA: case SDLK_PERIOD: case SDLK_SLASH: case SDLK_BACKSLASH: case SDLK_BACKQUOTE:
            return int(k);  // (their characters)
        default: return KNone;
    }
}

// keys -> buttons, the camera (-10 - direction) or its speed-up (-20): the key bindings (0.72.0; the defaults are the old
// fixed keys - WASD the camera, arrows the cursor, Space A, Backspace B, X, V Y, Q / E, Z, Tab / C, Enter START, R SELECT,
// Esc MENU, Shift faster)
int mapKey(SDL_Keycode k, bool controller) {
    const int r = keymap::route(portableKey(k), controller);
    return r == -1 ? int(Btn::None) : r;
}

Btn mapPad(int b) {
    switch (b) {
        case SDL_CONTROLLER_BUTTON_A: return Btn::A;
        case SDL_CONTROLLER_BUTTON_B: return Btn::B;
        case SDL_CONTROLLER_BUTTON_X: return Btn::X;
        case SDL_CONTROLLER_BUTTON_Y: return Btn::Y;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return Btn::L1;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Btn::R1;
        case SDL_CONTROLLER_BUTTON_BACK: return Btn::Start;    // Deck "View"
        case SDL_CONTROLLER_BUTTON_START: return Btn::Menu;    // Deck "Menu"
        case SDL_CONTROLLER_BUTTON_LEFTSTICK:
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return Btn::Select;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return Btn::Up;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return Btn::Down;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return Btn::Left;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return Btn::Right;
        default: return Btn::None;
    }
}

}  // namespace

void* openSdl2Library(const char** which) {
    static void* lib = nullptr;
    static const char* name = nullptr;
    if (!lib) {
#ifdef __APPLE__
        // the app's own copy first, then Homebrew's (Apple Silicon, then Intel), then the system's search
        static const char* libs[] = {"@executable_path/../Frameworks/libSDL2-2.0.0.dylib", "@executable_path/libSDL2-2.0.0.dylib",
                                     "/opt/homebrew/lib/libSDL2-2.0.0.dylib", "/usr/local/lib/libSDL2-2.0.0.dylib",
                                     "libSDL2-2.0.0.dylib", "SDL2.framework/SDL2"};
#else
        static const char* libs[] = {"libSDL2-2.0.so.0", "./lib/libSDL2-2.0.so.0", "libSDL2.so"};
#endif
        for (const char* l : libs)
            if ((lib = dlopen(l, RTLD_NOW | RTLD_LOCAL)) != nullptr) {
                name = l;
                break;
            }
    }
    if (which) *which = name;
    return lib;
}

namespace {

class Sdl2Platform : public Platform {
public:
    const char* name() const override { return "sdl2"; }

    bool init() override {
        const char* which = nullptr;
        if ((lib_ = openSdl2Library(&which)) != nullptr) LOG("sdl2: loaded %s", which);
        if (!lib_) {
            LOG("sdl2: can't load SDL2 (%s)", dlerror());
            return false;
        }
        bool ok = true;
        auto sym = [&](auto& fn, const char* name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(dlsym(lib_, name));
            if (!fn) {
                LOG("sdl2: missing %s", name);
                ok = false;
            }
        };
        sym(api_.Init, "SDL_Init");
        sym(api_.Quit, "SDL_Quit");
        sym(api_.GetError, "SDL_GetError");
        sym(api_.SetHint, "SDL_SetHint");
        sym(api_.GetDesktopDisplayMode, "SDL_GetDesktopDisplayMode");
        sym(api_.CreateWindow, "SDL_CreateWindow");
        sym(api_.DestroyWindow, "SDL_DestroyWindow");
        sym(api_.SetWindowFullscreen, "SDL_SetWindowFullscreen");
        sym(api_.GetWindowFlags, "SDL_GetWindowFlags");
        sym(api_.CreateRenderer, "SDL_CreateRenderer");
        sym(api_.DestroyRenderer, "SDL_DestroyRenderer");
        sym(api_.RenderSetLogicalSize, "SDL_RenderSetLogicalSize");
        sym(api_.SetRenderDrawColor, "SDL_SetRenderDrawColor");
        sym(api_.RenderClear, "SDL_RenderClear");
        sym(api_.RenderCopy, "SDL_RenderCopy");
        sym(api_.RenderPresent, "SDL_RenderPresent");
        sym(api_.CreateTexture, "SDL_CreateTexture");
        sym(api_.DestroyTexture, "SDL_DestroyTexture");
        sym(api_.UpdateTexture, "SDL_UpdateTexture");
        sym(api_.PollEvent, "SDL_PollEvent");
        sym(api_.NumJoysticks, "SDL_NumJoysticks");
        sym(api_.IsGameController, "SDL_IsGameController");
        sym(api_.GameControllerOpen, "SDL_GameControllerOpen");
        sym(api_.GameControllerName, "SDL_GameControllerName");
        sym(api_.GetKeyName, "SDL_GetKeyName");
        sym(api_.ShowCursor, "SDL_ShowCursor");
        sym(api_.GetRendererOutputSize, "SDL_GetRendererOutputSize");
        sym(api_.GetWindowSize, "SDL_GetWindowSize");
        sym(api_.GetVersion, "SDL_GetVersion");
        sym(api_.SetWindowSize, "SDL_SetWindowSize");
        sym(api_.SetWindowPosition, "SDL_SetWindowPosition");
        if (!ok) return false;
        // (0.91.3) OpenGL - optional: without it the picture goes through SDL's renderer as before
        auto opt = [&](auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(dlsym(lib_, name)); };
        opt(api_.StartTextInput, "SDL_StartTextInput");  // (0.91.35)
        opt(api_.StopTextInput, "SDL_StopTextInput");
        opt(api_.GL_SetAttribute, "SDL_GL_SetAttribute");
        opt(api_.GL_ResetAttributes, "SDL_GL_ResetAttributes");
        opt(api_.GL_CreateContext, "SDL_GL_CreateContext");
        opt(api_.GL_DeleteContext, "SDL_GL_DeleteContext");
        opt(api_.GL_MakeCurrent, "SDL_GL_MakeCurrent");
        opt(api_.GL_SetSwapInterval, "SDL_GL_SetSwapInterval");
        opt(api_.GL_SwapWindow, "SDL_GL_SwapWindow");
        opt(api_.GL_GetProcAddress, "SDL_GL_GetProcAddress");
        opt(api_.GL_GetDrawableSize, "SDL_GL_GetDrawableSize");

        if (api_.Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
            LOG("sdl2: SDL_Init failed: %s", api_.GetError());
            return false;
        }
        inited_ = true;
        api_.SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");  // smooth scaling (not blocky)
        // Full screen on small displays (the Steam Deck is 1280x800); otherwise the
        // biggest whole-number size that fits.
        SDL_DisplayMode mode{};
        int dw = 1280, dh = 800;
        if (api_.GetDesktopDisplayMode(0, &mode) == 0) {
            dw = mode.w;
            dh = mode.h;
        }
        int scale = 1;
        for (int s = 4; s >= 1; --s)
            if (kW * s <= dw - 40 && kH * s <= dh - 80) {
                scale = s;
                break;
            }
        // (0.27.0: full screen to start with - the Options screen / F11 make it a window)
        const bool full = !std::getenv("TI4_WINDOWED");
        dispW_ = dw;
        dispH_ = dh;
        winW_ = kW * scale;
        winH_ = kH * scale;
        // widescreen (0.46.0): a window the display's shape (the picture follows the window)
        if (dh > 0 && dw * 3 > dh * 4) winW_ = std::min(dw - 40, winH_ * dw / dh);
        std::string title = std::string("Fallen Imperium ") + TI4_VERSION;
        // (full screen: the window is made screen-sized too, for desktops without a window manager)
        Uint32 flags = SDL_WINDOW_RESIZABLE | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
#ifdef __APPLE__
        // (macOS) the Retina screen's real pixels for the sharp picture - else the window is drawn at half the size and
        // enlarged; toGame() maps the mouse from window points to those pixels
        flags |= SDL_WINDOW_ALLOW_HIGHDPI;
#endif
        // (0.91.3, the plan after 0.90.0 Step 3) OpenGL 3.3 first: the picture is scaled on the graphics card; TI4_RENDERER=sdl (or
        // the settings line renderer=sdl, read at the next start) keeps SDL's renderer
        const char* pick = std::getenv("TI4_RENDERER");
        if (glWanted(pick) && glInit(title, full ? dw : winW_, full ? dh : winH_, flags)) {
            LOG("sdl2: display %dx%d, window %dx%d%s - %s", dw, dh, winW_, winH_, full ? " (full screen)" : "", glp_.info().c_str());
            finishInit(dw, dh);
            return true;
        }
        win_ = api_.CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, full ? dw : winW_,
                                 full ? dh : winH_, flags);
        if (!win_) {
            LOG("sdl2: SDL_CreateWindow failed: %s", api_.GetError());
            return false;
        }
        // (0.32.1, owner: tearing) present in step with the screen's refresh
        ren_ = api_.CreateRenderer(win_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        vsync_ = ren_ != nullptr;
        if (!ren_) ren_ = api_.CreateRenderer(win_, -1, SDL_RENDERER_ACCELERATED);
        if (!ren_) ren_ = api_.CreateRenderer(win_, -1, SDL_RENDERER_SOFTWARE);
        LOG("sdl2: renderer%s", vsync_ ? " with vsync" : " without vsync");
        if (!ren_) {
            LOG("sdl2: SDL_CreateRenderer failed: %s", api_.GetError());
            return false;
        }
        // (0.27.0: no logical size - present() works out where the picture goes, so a
        // sharp picture lands pixel for pixel and the mouse can be mapped back)
        LOG("sdl2: display %dx%d, window %dx%d%s", dw, dh, winW_, winH_, full ? " (full screen)" : "");
        finishInit(dw, dh);
        return true;
    }
    void finishInit(int dw, int dh) {
        SDL_version v{};
        api_.GetVersion(&v);
        preciseWheel_ = v.major > 2 || (v.major == 2 && (v.minor > 0 || v.patch >= 18));
#ifdef __APPLE__
        deck_ = std::getenv("SteamDeck") != nullptr;  // (a Mac's 1280x800 screen is a laptop's, not a handheld's)
#else
        deck_ = std::getenv("SteamDeck") != nullptr || (dw == 1280 && dh == 800);
#endif
        for (int i = 0; i < api_.NumJoysticks(); ++i) openPad(i);
    }

    // ---- (0.91.3) OpenGL presentation: a 3.3 core context on the window, the picture as a texture (glp::Presenter), swapped in
    // step with the screen. Any failure: the window is made again for SDL's renderer.
    static bool glWanted(const char* pick) {
        if (pick && !std::strcmp(pick, "sdl")) return false;
        if (pick && !std::strcmp(pick, "gl")) return true;
        // (the settings file isn't read yet at this point: the line "renderer=sdl" is looked for in it directly)
        if (FILE* f = std::fopen(paths::user("settings.cfg").c_str(), "r")) {
            char line[256];
            bool sdl = false;
            while (std::fgets(line, sizeof line, f))
                if (!std::strncmp(line, "renderer=sdl", 12)) sdl = true;
            std::fclose(f);
            if (sdl) return false;
        }
        return true;
    }
    bool glInit(const std::string& title, int w, int h, Uint32 flags) {
        if (!api_.GL_SetAttribute || !api_.GL_CreateContext || !api_.GL_DeleteContext || !api_.GL_MakeCurrent || !api_.GL_SwapWindow ||
            !api_.GL_GetProcAddress || !api_.GL_GetDrawableSize) {
            LOG("sdl2: this SDL has no OpenGL functions - SDL's renderer");
            return false;
        }
        api_.GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        api_.GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        api_.GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        api_.GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        api_.GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        api_.GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
        win_ = api_.CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags | SDL_WINDOW_OPENGL);
        if (!win_) {
            LOG("sdl2: no OpenGL window (%s) - SDL's renderer", api_.GetError());
            if (api_.GL_ResetAttributes) api_.GL_ResetAttributes();
            return false;
        }
        std::string why;
        ctx_ = api_.GL_CreateContext(win_);
        if (!ctx_) why = std::string("no OpenGL 3.3 context: ") + api_.GetError();
        else if (api_.GL_MakeCurrent(win_, ctx_) != 0) why = std::string("MakeCurrent: ") + api_.GetError();
        else {
            g_glProc = api_.GL_GetProcAddress;
            if (glp_.init(&glProc, why)) {
                vsync_ = api_.GL_SetSwapInterval && api_.GL_SetSwapInterval(1) == 0;
                LOG("sdl2: OpenGL presentation%s - %s", vsync_ ? " with vsync" : " without vsync", glp_.info().c_str());
                std::string mwhy;  // (0.91.4) the map on the card
                if (glp_.initMap(&glProc, mwhy)) LOG("sdl2: the map is drawn by the graphics card");
                else LOG("sdl2: the map stays on the processor (%s)", mwhy.c_str());
                return true;
            }
        }
        LOG("sdl2: OpenGL presentation off (%s) - SDL's renderer", why.c_str());
        glDrop();
        api_.DestroyWindow(win_);
        win_ = nullptr;
        if (api_.GL_ResetAttributes) api_.GL_ResetAttributes();
        return false;
    }
    void glDrop() {
        if (ctx_) {
            glp_.shutdown();
            api_.GL_MakeCurrent(win_, nullptr);
            api_.GL_DeleteContext(ctx_);
        }
        ctx_ = nullptr;
    }
    // the drawable's size in real pixels (the OpenGL path or SDL's renderer)
    void outputSize(int& w, int& h) const {
        w = kW;
        h = kH;
        if (ctx_) api_.GL_GetDrawableSize(win_, &w, &h);
        else if (ren_) api_.GetRendererOutputSize(ren_, &w, &h);
    }
    // (0.91.3) a picture made for this window goes pixel for pixel; else as big as fits, keeping its shape
    // (0.91.4: "made for this window" = it fills it across or down, to a few pixels - a picture smaller than the window
    // because of the scale's cap, on a 4K screen, is enlarged to fill it, not shown small in the middle)
    SDL_Rect placeFor(int w, int h, int ow, int oh) const {
        int dw, dh;
        if (w > kW && w <= ow && h <= oh && (ow - w <= 4 || oh - h <= 4)) {
            dw = w;
            dh = h;
        } else {
            dw = ow;
            dh = int(int64_t(ow) * h / std::max(1, w));
            if (dh > oh) {
                dh = oh;
                dw = int(int64_t(oh) * w / std::max(1, h));
            }
        }
        return SDL_Rect{(ow - dw) / 2, (oh - dh) / 2, dw, dh};
    }

    // (0.91.4) the map on the graphics card
    bool mapLayer(int pw, int ph, int& destW, int& destH) override {
        if (!ctx_ || !glp_.mapReady()) return false;
        int ow = kW, oh = kH;
        outputSize(ow, oh);
        const SDL_Rect d = placeFor(pw, ph, ow, oh);
        destW = d.w;
        destH = d.h;
        return d.w > 0 && d.h > 0;
    }
    void setMapLayer(const dl::DrawList* l, bool whole) override {
        mapLayer_ = l;
        wholeLayer_ = l && whole;
    }
    bool testMapPixels(const dl::DrawList& l, std::vector<uint32_t>& out) override {
        if (!ctx_) return false;
        int ow = kW, oh = kH;
        outputSize(ow, oh);
        return glp_.testMap(l, ow, oh, out);
    }

    void shutdown() override {
        glDrop();
        if (tex_) api_.DestroyTexture(tex_);
        if (ren_) api_.DestroyRenderer(ren_);
        if (win_) api_.DestroyWindow(win_);
        tex_ = nullptr;
        ren_ = nullptr;
        win_ = nullptr;
        if (inited_) api_.Quit();
        inited_ = false;
        // the library stays loaded (unloading SDL at exit can crash some drivers)
    }

    void textEntry(bool on) override {
        if (on == textOn_) return;
        textOn_ = on;
        keyMapped_.clear();  // (keys held across the change: let go as they were pressed)
        if (on && api_.StartTextInput) api_.StartTextInput();
        if (!on && api_.StopTextInput) api_.StopTextInput();
    }

    void poll(std::vector<KeyEvent>& out, bool& quit) override {
        SDL_Event e;
        while (api_.PollEvent(&e)) {
            switch (e.type) {
                case SDL_QUIT: quit = true; break;
                case SDL_TEXTINPUT:  // (0.91.35) typed into an open text field
                    if (textOn_)
                        for (const char* t = e.text.text; *t; ++t)
                            if (static_cast<unsigned char>(*t) >= 32 && static_cast<unsigned char>(*t) < 127)
                                out.push_back({Btn::None, true, kRawText, float(static_cast<unsigned char>(*t)), 0});
                    break;
                case SDL_KEYDOWN:
                case SDL_KEYUP: {
                    if (e.key.repeat && !(textOn_ && e.key.keysym.sym == SDLK_BACKSPACE)) break;  // the game repeats by itself
                    const SDL_Keycode k = e.key.keysym.sym;
                    const bool down = e.type == SDL_KEYDOWN;
                    bool fsKey = k == SDLK_F11 || (k == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT));
#ifdef __APPLE__
                    // (macOS: F11 shows the desktop - Cmd+Ctrl+F, the system's own full-screen keys, and Cmd+Enter too)
                    fsKey = fsKey || (k == SDLK_f && (e.key.keysym.mod & KMOD_GUI) && (e.key.keysym.mod & KMOD_CTRL)) ||
                            (k == SDLK_RETURN && (e.key.keysym.mod & KMOD_GUI));
#endif
                    if (textOn_ && !(down && fsKey)) {
                        // (0.91.35) a text field: the text comes as SDL_TEXTINPUT; these keys still work it
                        Btn b = Btn::None;
                        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) b = Btn::Start;
                        else if (k == SDLK_BACKSPACE) b = Btn::B;
                        else if (k == SDLK_ESCAPE) b = Btn::Menu;
                        else if (k == SDLK_UP) b = Btn::Up;
                        else if (k == SDLK_DOWN) b = Btn::Down;
                        else if (k == SDLK_LEFT) b = Btn::Left;
                        else if (k == SDLK_RIGHT) b = Btn::Right;
                        if (e.key.repeat && b == Btn::B) {  // (holding Backspace deletes on)
                            press(out, b, false, int(k));
                            press(out, b, true, int(k));
                            break;
                        }
                        const int m = down ? int(b) : (keyMapped_.count(k) ? keyMapped_[k] : int(b));
                        if (down) keyMapped_[k] = m;
                        if (Btn(m) != Btn::None) press(out, Btn(m), down, int(k));
                        break;
                    }
                    if (down && fsKey) {
                        fullscreenKey();
                        break;
                    }
                    if (down && k >= SDLK_0 && k <= SDLK_9) out.push_back({Btn::None, true, kRawDigit0 + int(k - SDLK_0)});  // (0.63.0) digits
                    if (down && k >= SDLK_KP_1 && k <= SDLK_KP_9) out.push_back({Btn::None, true, kRawDigit0 + 1 + int(k - SDLK_KP_1)});
                    if (down && k == SDLK_KP_0) out.push_back({Btn::None, true, kRawDigit0});
                    if (down) keymap::noteKey(portableKey(k));  // (0.72.0: "press a key" in the key bindings)
                    const int m = down ? mapKey(k, controller_) : (keyMapped_.count(k) ? keyMapped_[k] : mapKey(k, controller_));
                    if (down) keyMapped_[k] = m;
                    if (m == -20) out.push_back({Btn::None, down, kRawPanFast, 0, 0});  // (0.72.0) the camera's speed-up
                    else if (m <= -10) out.push_back({Btn::None, down, kRawPanUp + (-10 - m), 0, 0});  // the camera
                    else press(out, Btn(m), down, int(k));
                    break;
                }
                case SDL_MOUSEMOTION: {
                    float x, y;
                    toGame(e.motion.x, e.motion.y, x, y);
                    out.push_back({Btn::None, false, kRawMouseMove, x, y});
                    break;
                }
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP: {
                    const bool down = e.type == SDL_MOUSEBUTTONDOWN;
                    float x, y;
                    toGame(e.button.x, e.button.y, x, y);
                    if (e.button.button == SDL_BUTTON_LEFT) out.push_back({Btn::None, down, kRawMouseLeft, x, y});
                    else if (e.button.button == SDL_BUTTON_RIGHT) out.push_back({Btn::None, down, kRawMouseRight, x, y});
                    break;
                }
                case SDL_MOUSEWHEEL: {
                    float y = preciseWheel_ && e.wheel.preciseY != 0.f ? e.wheel.preciseY : float(e.wheel.y);
                    if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) y = -y;
                    out.push_back({Btn::None, true, kRawWheel, std::max(-3.f, std::min(3.f, y)), 0});
                    break;
                }
                case SDL_WINDOWEVENT:  // (0.72.0) the pointer left the window / the focus went elsewhere: no edge scrolling
                    if (e.window.event == SDL_WINDOWEVENT_LEAVE || e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
                        out.push_back({Btn::None, false, kRawMouseLeave, 0, 0});
                    break;
                case SDL_CONTROLLERDEVICEADDED: openPad(e.cdevice.which); break;
                case SDL_CONTROLLERBUTTONDOWN:
                case SDL_CONTROLLERBUTTONUP:
                    press(out, mapPad(e.cbutton.button), e.type == SDL_CONTROLLERBUTTONDOWN, kRawPad + e.cbutton.button);
                    break;
                case SDL_CONTROLLERAXISMOTION: axis(out, e.caxis.axis, e.caxis.value); break;
                default: break;
            }
        }
    }

    // (0.91.3) TI4_PRESENTBENCH=1: the time present() takes, in the log every 300 frames
    struct Bench {
        Bench(double* tot, int* n) : tot_(tot), n_(n), on_(std::getenv("TI4_PRESENTBENCH") != nullptr), t0_(std::chrono::steady_clock::now()) {}
        ~Bench() {
            if (!on_) return;
            *tot_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0_).count();
            if (++*n_ == 300) {
                LOG("present: %.2f ms a frame (300 frames)", *tot_ / 300.0);
                *tot_ = 0;
                *n_ = 0;
            }
        }
        double* tot_;
        int* n_;
        bool on_;
        std::chrono::steady_clock::time_point t0_;
    };
    double benchMs_ = 0;
    int benchN_ = 0;
    void present(const Canvas& c, bool rotate180) override {
        Bench bench(&benchMs_, &benchN_);
        if (ctx_) {  // (0.91.3) on the graphics card
            const int w = c.pw(), h = c.ph();
            const uint32_t* src = c.pixels();
            if (rotate180) {
                const size_t n = size_t(w) * size_t(h);
                frame_.resize(n);
                for (size_t i = 0; i < n; ++i) frame_[i] = src[n - 1 - i];
                src = frame_.data();
            }
            int ow = kW, oh = kH;
            outputSize(ow, oh);
            unitsW_ = c.fullWidth();
            unitsH_ = c.height();
            dest_ = placeFor(w, h, ow, oh);
            glp_.setUnderlay(rotate180 ? nullptr : mapLayer_, !rotate180 && wholeLayer_);  // (0.91.4; 0.91.5: or the whole picture)
            mapLayer_ = nullptr;
            wholeLayer_ = false;
            if (glp_.draw(src, w, h, ow, oh, dest_.x, dest_.y, dest_.w, dest_.h)) {
                api_.GL_SwapWindow(win_);
                return;
            }
            LOG("sdl2: OpenGL error - SDL's renderer from here on");
            glDrop();
            ren_ = api_.CreateRenderer(win_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
            vsync_ = ren_ != nullptr;
            if (!ren_) ren_ = api_.CreateRenderer(win_, -1, SDL_RENDERER_SOFTWARE);
            tex_ = nullptr;
            tw_ = th_ = 0;
        }
        if (!ren_) return;
        const int w = c.pw(), h = c.ph();
        if (!tex_ || w != tw_ || h != th_) {  // the picture's size changed (0.27.0)
            if (tex_) api_.DestroyTexture(tex_);
            tex_ = api_.CreateTexture(ren_, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, w, h);
            if (!tex_) {
                LOG("sdl2: SDL_CreateTexture failed: %s", api_.GetError());
                return;
            }
            tw_ = w;
            th_ = h;
            frame_.assign(size_t(w) * size_t(h), 0);
        }
        const uint32_t* src = c.pixels();
        const size_t n = size_t(w) * size_t(h);
        if (rotate180) {
            for (size_t i = 0; i < n; ++i) frame_[i] = src[n - 1 - i];
            api_.UpdateTexture(tex_, nullptr, frame_.data(), w * 4);
        } else {
            api_.UpdateTexture(tex_, nullptr, src, w * 4);
        }
        // where it goes: pixel for pixel when it was made for this screen, else as big as fits
        // (keeping the picture's shape: 4:3, or wider on a widescreen, 0.46.0)
        int ow = kW, oh = kH;
        outputSize(ow, oh);
        unitsW_ = c.fullWidth();
        unitsH_ = c.height();  // (0.91.0: the interface size - not always 480 units tall)
        dest_ = placeFor(w, h, ow, oh);
        api_.SetRenderDrawColor(ren_, 0, 0, 0, 255);
        api_.RenderClear(ren_);
        api_.RenderCopy(ren_, tex_, nullptr, &dest_);
        api_.RenderPresent(ren_);
    }

    float desiredScale() const override {
        if (!sharp_ || (!ren_ && !ctx_)) return 1.f;
        int ow = kW, oh = kH;
        outputSize(ow, oh);
        if (ow < kW / 2 || oh < kH / 2) return 1.f;
        float s = std::min(float(ow) / float(kW), float(oh) / float(kH));
        return std::max(1.f, std::min(maxScale(), std::floor(s * 100.f) / 100.f));
    }
    // (0.91.3) how sharp the game draws at most - the rest of a bigger screen is enlarged on the graphics card
    // (0.91.4) with the map on the graphics card the processor keeps up with a 4K picture: up to 4.5 (2160 / 480)
    float maxScale() const { return ctx_ ? (mapOnCard() ? kMaxScaleGlMap : kMaxScaleGl) : 3.f; }
    bool mapOnCard() const { return ctx_ && glp_.mapReady() && !(settings_ && settings_->getInt("map_gpu", 1) == 0); }

    // widescreen (0.46.0): the window's shape at 480 units tall (4:3 and narrower: 640)
    int desiredWidth() const override {
        if (!wide_ || (!ren_ && !ctx_)) return kW;
        int ow = kW, oh = kH;
        outputSize(ow, oh);
        if (ow < kW / 2 || oh < kH / 2) return kW;
        return std::max(kW, std::min(kMaxW, int(float(kH) * float(ow) / float(oh))));
    }

    bool handheld() const override { return deck_; }

    void configure(Settings& st) override {
        settings_ = &st;
        if (st.get("controls").empty()) st.setInt("controls", deck_ ? 1 : 0);  // the Deck: its own buttons
        if (st.get("fullscreen").empty()) st.setInt("fullscreen", 1);  // full screen to start with (0.27.0)
        sharp_ = st.getInt("screen", 1) == 1;
        wide_ = sharp_ && st.getInt("wide", 1) == 1;  // (0.46.0; the Original picture stays 640x480)
        controller_ = st.getInt("controls", 0) == 1;
        setKeyboardKeys(!controller_);
        setDeckKeys(controller_);
        keymap::load(st);  // (0.72.0) the key bindings
        const bool full = st.getInt("fullscreen", 1) == 1;
        if (full != fullscreen()) toggleFullscreen();
        LOG("sdl2: picture %s%s, controls %s", sharp_ ? "sharp" : "original", wide_ ? " widescreen" : " 4:3",
            controller_ ? "controller" : "keyboard & mouse");
    }

    bool defaultRotate() const override { return false; }
    bool screenRescue() const override { return false; }

    std::string rawKeyName(int raw) const override {
        if (raw == kRawWheelUp) return "Mouse wheel up";
        if (raw == kRawWheelDown) return "Mouse wheel down";
        if (raw == kRawMouseLeft) return "Left mouse button / tap";
        if (raw == kRawMouseRight) return "Right mouse button";
        if (raw == kRawWheel) return "Mouse wheel";
        if (raw >= kRawPanUp && raw <= kRawPanRight) return "Camera (WASD / right stick)";
        if (raw == kRawPanFast) return "Shift (camera faster)";
        if (raw >= kRawAxis) return raw - kRawAxis < 4 ? "Left stick" : "Trigger";
        if (raw >= kRawPad) {
            static const char* names[15] = {"Pad A", "Pad B", "Pad X", "Pad Y", "Pad View", "Pad Guide", "Pad Menu", "Left stick click",
                                            "Right stick click", "Pad L1", "Pad R1", "Pad up", "Pad down", "Pad left", "Pad right"};
            const int b = raw - kRawPad;
            return b >= 0 && b < 15 ? names[b] : "Pad button";
        }
        const char* k = api_.GetKeyName ? api_.GetKeyName(SDL_Keycode(raw)) : nullptr;
        return k && *k ? std::string("key ") + k : "key";
    }

    std::string describe() const override {
        char buf[768];
        std::snprintf(buf, sizeof buf,
                      "Backend: SDL2 (%s)%s\n"
                      "Picture: %s\n"
                      "Map: %s\n"
                      "Pad: A B X Y, L1/R1, L2/R2, View START, Menu MENU, stick click SELECT\n"
                      "Keys: WASD camera, arrows, Space A, Backspace B, Esc menu, Tab map, Q/E, Z/C, Enter START, R SELECT\n"
                      "Pads found: %d",
#ifdef __APPLE__
                      "macOS",
#else
                      "Linux / Steam Deck",
#endif
                      fullscreen() ? " - full screen" : "", ctx_ ? glp_.info().c_str() : "SDL renderer",
                      mapOnCard() ? ("graphics card - " + glp_.mapStats()).c_str() : "processor", pads_);
        return buf;
    }

    uint32_t ticks() override { return monotonicMs(); }

    void waitFrame(uint32_t start, bool idle) override {
        const uint32_t budget = idle ? 33 : vsync_ ? 8 : 16;  // (vsync: the present already waited)
        const uint32_t spent = monotonicMs() - start;
        if (spent < budget) sleepMs(budget - spent);
    }

private:
    static constexpr int kW = 640, kH = 480;
    static constexpr int kMaxW = 1120;  // ~21:9; anything wider gets bars at the sides
    static constexpr float kMaxScaleGl = 3.f;  // (0.91.3: see desiredScale)
    static constexpr float kMaxScaleGlMap = 4.5f;  // (0.91.4: the map on the card - see maxScale)
    bool vsync_ = false;
    SDL_GLContext ctx_ = nullptr;  // (0.91.3) the OpenGL presentation's context
    glp::Presenter glp_;
    const dl::DrawList* mapLayer_ = nullptr;  // (0.91.4) for the next present()
    bool wholeLayer_ = false;                 // (0.91.5) it is the whole picture

    bool fullscreen() const { return win_ && (api_.GetWindowFlags(win_) & SDL_WINDOW_FULLSCREEN); }

    // window coordinates -> game units (through the window / pixel ratio and where the picture is)
    void toGame(int wx, int wy, float& x, float& y) const {
        int ww = 1, wh = 1, ow = 1, oh = 1;
        api_.GetWindowSize(win_, &ww, &wh);
        outputSize(ow, oh);
        const float px = float(wx) * float(ow) / float(std::max(1, ww)), py = float(wy) * float(oh) / float(std::max(1, wh));
        x = dest_.w > 0 ? (px - float(dest_.x)) * float(unitsW_) / float(dest_.w) : px;
        y = dest_.h > 0 ? (py - float(dest_.y)) * float(unitsH_) / float(dest_.h) : py;
    }

    void toggleFullscreen() {
        if (!win_) return;
        if (fullscreen()) {
            api_.SetWindowFullscreen(win_, 0);
            api_.SetWindowSize(win_, winW_, winH_);
            api_.SetWindowPosition(win_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        } else {
            // (the window is made screen-sized too, for desktops without a window manager)
            api_.SetWindowPosition(win_, 0, 0);
            api_.SetWindowSize(win_, dispW_, dispH_);
            api_.SetWindowFullscreen(win_, SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
        LOG("sdl2: full screen %s", fullscreen() ? "on" : "off");
    }
    void fullscreenKey() {
        toggleFullscreen();
        if (settings_) {
            settings_->setInt("fullscreen", fullscreen() ? 1 : 0);
            settings_->save();
        }
    }

    void openPad(int index) {
        if (!api_.IsGameController(index)) return;
        if (SDL_GameController* p = api_.GameControllerOpen(index)) {
            ++pads_;
            LOG("sdl2: controller %s", api_.GameControllerName(p) ? api_.GameControllerName(p) : "?");
        }
    }

    // Several inputs can mean the same button (keyboard + pad + stick): it goes
    // down with the first and up with the last.
    void press(std::vector<KeyEvent>& out, Btn b, bool down, int raw) {
        if (b == Btn::None) {
            out.push_back({Btn::None, down, raw});
            return;
        }
        std::vector<int>& src = sources_[int(b)];
        auto it = std::find(src.begin(), src.end(), raw);
        if (down) {
            if (it != src.end()) return;
            src.push_back(raw);
            if (src.size() == 1) out.push_back({b, true, raw});
        } else {
            if (it == src.end()) return;
            src.erase(it);
            if (src.empty()) out.push_back({b, false, raw});
        }
    }

    // Left stick = D-pad (with a dead zone and hysteresis); triggers = L2 / R2.
    void axis(std::vector<KeyEvent>& out, int a, int v) {
        auto set = [&](Btn b, bool on, int raw) { press(out, b, on, raw); };
        const int on = 16000, off = 9000;
        if (a == SDL_CONTROLLER_AXIS_LEFTX || a == SDL_CONTROLLER_AXIS_LEFTY) {
            const bool x = a == SDL_CONTROLLER_AXIS_LEFTX;
            const Btn neg = x ? Btn::Left : Btn::Up, pos = x ? Btn::Right : Btn::Down;
            const int rn = kRawAxis + (x ? 0 : 2), rp = rn + 1;
            bool& n = stick_[x ? 0 : 2];
            bool& p = stick_[x ? 1 : 3];
            if (!n && v < -on) set(neg, n = true, rn);
            else if (n && v > -off) set(neg, n = false, rn);
            if (!p && v > on) set(pos, p = true, rp);
            else if (p && v < off) set(pos, p = false, rp);
        } else if (a == SDL_CONTROLLER_AXIS_RIGHTX || a == SDL_CONTROLLER_AXIS_RIGHTY) {  // the camera (0.27.0)
            const bool x = a == SDL_CONTROLLER_AXIS_RIGHTX;
            const int rn = x ? kRawPanLeft : kRawPanUp, rp = x ? kRawPanRight : kRawPanDown;
            bool& n = rstick_[x ? 0 : 2];
            bool& p = rstick_[x ? 1 : 3];
            if (!n && v < -on) out.push_back({Btn::None, n = true, rn, 0, 0});
            else if (n && v > -off) out.push_back({Btn::None, n = false, rn, 0, 0});
            if (!p && v > on) out.push_back({Btn::None, p = true, rp, 0, 0});
            else if (p && v < off) out.push_back({Btn::None, p = false, rp, 0, 0});
        } else if (a == SDL_CONTROLLER_AXIS_TRIGGERLEFT || a == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
            const bool left = a == SDL_CONTROLLER_AXIS_TRIGGERLEFT;
            bool& t = trig_[left ? 0 : 1];
            const int raw = kRawAxis + (left ? 4 : 5);
            if (!t && v > on) set(left ? Btn::L2 : Btn::R2, t = true, raw);
            else if (t && v < off) set(left ? Btn::L2 : Btn::R2, t = false, raw);
        }
    }

    void* lib_ = nullptr;
    Api api_{};
    bool inited_ = false;
    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    SDL_Texture* tex_ = nullptr;
    std::vector<uint32_t> frame_;
    std::vector<int> sources_[kBtnCount];
    bool stick_[4] = {}, trig_[2] = {}, rstick_[4] = {};
    int pads_ = 0;
    int tw_ = 0, th_ = 0;
    SDL_Rect dest_{0, 0, kW, kH};
    bool sharp_ = true, controller_ = false, preciseWheel_ = false, deck_ = false, wide_ = true;
    int unitsW_ = kW;  // the presented picture's width in game units (widescreen)
    int unitsH_ = kH;  // ... and height (0.91.0: the interface size)
    std::map<SDL_Keycode, int> keyMapped_;
    bool textOn_ = false;  // (0.91.35) a text field open
    int dispW_ = 1280, dispH_ = 800, winW_ = kW, winH_ = kH;
    Settings* settings_ = nullptr;
};

}  // namespace

std::unique_ptr<Platform> makeSdl2Platform() { return std::unique_ptr<Platform>(new Sdl2Platform()); }

#endif  // TI4_SDL2
