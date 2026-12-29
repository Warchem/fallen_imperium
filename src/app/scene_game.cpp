// The main game screen: galaxy map, side panel (system details / players /
// combat), event feed, the current decision, announcements of what the
// computer players do, and the in-game menu with the reference screens.
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <chrono>
#include <memory>

#include "app/app.h"
#include "app/keyboard.h"
#include "app/recap.h"
#include "app/rules_ref.h"
#include "app/saves_ui.h"
#include "audio/audio.h"
#include "core/log.h"
#include "engine/query.h"
#include "game/habits.h"
#include "game/league_run.h"
#include "game/leagues.h"
#include "game/session.h"
#include "game/tutorial.h"
#include "ai/ai.h"
#include "engine/rng.h"
#include "gfx/drawlist.h"
#include "gfx/font.h"
#include "engine/deal.h"
#include "engine/personality.h"
#include "ui/deal_ui.h"
#include "ui/draft_ui.h"
#include "engine/tf.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/phase_ui.h"
#include "ui/turn_ui.h"
#include "ui/play_area.h"
#include "ui/decision_ui.h"
#include "ui/cards.h"
#include "ui/codec.h"
#include "ui/combat_talk.h"
#include "ui/speech.h"
#include "ui/dice.h"
#include "ui/icons.h"
#include "ui/faction_table.h"
#include "ui/info_screens.h"
#include "ui/map_view.h"
#include "ui/ground_battle.h"
#include "ui/space_battle.h"
#include "ui/tile_view.h"
#include "ui/theme.h"
#include "ui/transition.h"
#include "ui/warsun_scene.h"
#include "ui/monument_card.h"
#include "ui/fracture_ripple.h"
#include "ui/widgets.h"
#include "ui/pcolors.h"
#include "ui/tf_cards.h"
#include "ui/art_card.h"
#include "ui/title_classic.h"

using namespace ti;

// (test only, TI4_FTSPLIT=1 with TI4_UITEST_ONLY=frametimes) where a game frame's time goes: 0 background, 1 map, 2 combat tile,
// 3 side panel, 4 feed + question, 5 upper layer
double g_ftSplit[8];
std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);  // (below; 0.92: a loaded game takes this one's place)

namespace {
struct FtLap {
    bool on;
    std::chrono::steady_clock::time_point t;
    FtLap() : on(std::getenv("TI4_FTSPLIT") != nullptr) { if (on) t = std::chrono::steady_clock::now(); }
    void lap(int k) {
        if (!on) return;
        const auto n = std::chrono::steady_clock::now();
        g_ftSplit[k] += std::chrono::duration<double, std::milli>(n - t).count();
        t = n;
    }
};
}  // namespace
namespace {

constexpr int kMapW = 420;  // (the 640-wide layout's; the menu overlay keeps it)
// Widescreen (0.46.0): the screen's width; the side panel keeps its 220 units at the
// right edge and the map gets the rest (420 on a 640 screen)
// (0.91.0, the interface size) the layout in use: the sized canvas's units, or the screens' own 480-unit canvas while a menu
// or another screen laid out for it is over the game (gameLayoutW / H, ui/decision_ui)
int W() { return gameLayoutW() > 0 ? gameLayoutW() : theme::screenW(); }
int H() { return gameLayoutH(); }
int mapW() { return W() - 220; }
constexpr int kSideAlpha = 150;  // 0.20.0 (owner): the side panel is see-through, the map runs on under it
// (the PC interface revamp) the top bar and the bar along the bottom are taller where there is room (the drafts' 52 and 76 of 900)
bool pcHud() { return look::pc(); }
int topH() { return look::pc() && H() >= 540 ? 30 : 22; }
int hintY() { return H() - gameBarH(); }  // the hint bar's top (452 on the 480-unit screen)
const char* kSpeedNames[4] = {"Slow", "Normal", "Fast", "Instant"};
// "Music: 6 ||||||...." - a volume as a number and a little bar
std::string volumeLabel(const char* what, int v) {
    std::string bar;
    for (int i = 0; i < 10; ++i) bar += i < v ? "\xE2\x80\xA2" : "\xC2\xB7";
    return std::string(what) + ": " + (v == 0 ? std::string("Off") : std::to_string(v)) + "  " + bar;
}
const char* kCardPauseNames[3] = {"wait for A", "yours wait for A", "timed"};
const Rect kWebArea{4, 70, 414, 352};  // the faction web in the menu

uint32_t pcolor(const Game& g, int p) {
    return p == kNeutral ? theme::neutral : p >= 0 && p < g.numPlayers ? pcolours::base(g.players[p].color) : theme::text;
}

const char* phaseName(Phase ph) {
    switch (ph) {
        case Phase::Setup: return "Setup";
        case Phase::Strategy: return "Strategy phase";
        case Phase::Action: return "Action phase";
        case Phase::Status: return "Status phase";
        case Phase::Agenda: return "Agenda phase";
        case Phase::GameOver: return "Game over";
    }
    return "";
}

std::string forceText(const Force& f) {
    std::string s;
    for (int t = 0; t < kUnitTypes; ++t) {
        if (!f.n[t]) continue;
        if (!s.empty()) s += ", ";
        s += std::to_string(f.n[t]) + " " + unitTypeName(UnitType(t), f.n[t] > 1);
        if (f.dmg[t]) s += " (" + std::to_string(f.dmg[t]) + " dmg)";
    }
    return s;
}

std::string systemName(const Game& g, int s) {
    if (s < 0 || s >= int(g.systems.size())) return "";
    const SystemState& sy = g.systems[s];
    if (sy.home >= 0) return playerName(g, sy.home) + " home";
    const SystemDef& d = sy.d();
    if (d.planetCount == 0) return std::string(d.name) + " (" + d.key + ")";
    return d.name;
}

int fadeAlpha(uint32_t now, uint32_t start, uint32_t until, int inMs = 150, int outMs = 250) {
    int age = int(now - start), left = int(until - now);
    if (left <= 0) return 0;
    int a = 255;
    if (age < inMs) a = age * 255 / inMs;
    if (left < outMs) a = std::min(a, left * 255 / outMs);
    return std::max(0, std::min(255, a));
}

class GameScene : public Scene {
public:
    GameSession* session() { return session_.get(); }  // (tests)
    // (0.91.37 tests) the recap's screens: 0 none, 1 the recap, 2 the replay, 3 the summary, 4 the game-over panel; -1 when this
    // game has no recap (hot-seat, watched, online)
    // (tests, 0.91.41) the big card on screen now (10 = the ambitions reveal, 20 = planetfall ...), -1 none
    int cardShown() const { return session_->holding() || int32_t(lastNow_ - card_.until) < 0 ? card_.kind : -1; }
    int testSubmit(App& app, const ti::Answer& a, uint32_t now) { return submitChecked(app, a, now); }  // (tests, 0.91.47)
    int tutorialState(int what) const {  // (tests, 0.91.45: see tutorialStateOfGameScene)
        switch (what) {
            case 0: return lesson_;
            case 1: return int(lessonsSeen_);
            case 2: return lessonsOff_ ? 1 : 0;
            case 3: return overlay_ == Overlay::Lessons ? 1 + lessonRead_ : 0;
            case 4: return lessonAskOff_ ? 1 : 0;
            case 5: return tutorial_ ? 1 : 0;
            case 6: return guidedKind_;        // (0.91.47) the guided step on screen (-1 none)
            case 7: return mistakeOpen_ ? 1 : 0;
            case 8: return handoverOpen_ ? 1 : 0;
            case 9: return int(guidedDone_);
            case 10: return overlay_ == Overlay::Rules && rules_ ? 2 + rules_->shownTopic() : 0;  // (0.91.49) 1 its index, 2 + topic
            case 11: return overlay_ == Overlay::Menu ? 1 : 0;
            case 12: {  // the menu row's item (menuIds)
                const std::vector<int> ids = menuIds();
                return menuSel_ >= 0 && menuSel_ < int(ids.size()) ? ids[size_t(menuSel_)] : -1;
            }
            default: return -1;
        }
    }
    int recapState(const recap::Recap** r, const recap::Summary** sum, int* step, int* page) const {
        if (r) *r = &recap_;
        if (sum) *sum = &summary_;
        if (step) *step = replayStep_;
        if (page) *page = summaryPage_;
        const int st = overlay_ == Overlay::Recap ? 1 : overlay_ == Overlay::Replay ? 2 : overlay_ == Overlay::Summary ? 3
                       : overlay_ == Overlay::GameOver ? 4 : 0;
        return st == 0 && !recapAvailable() ? -1 : st;
    }
    bool openTileForTest(int sys) {
        if (!session_ || sys < 0 || sys >= int(session_->game().systems.size())) return false;
        map_.setCursor(session_->game(), sys);
        expanded_ = sys;
        legendCard_ = -1;
        return true;
    }
    explicit GameScene(std::unique_ptr<GameSession> s) : session_(std::move(s)) {
        ti::setCodexTexts(ti::codexOn(session_->game()), session_->game().fixes >= 4);  // 0.31.0: the Omega wording
        // (0.80.11) the rival commanders at the table: a Career game's rivals, or the ones you seated in a Casual Game
        for (const std::string& id : session_->engine().setup().commanders) {
            const league::RivalDef* r = id.empty() ? nullptr : league::rival(id);
            leagueNames_.push_back(r ? r->name : "");
        }
        if (leagueNames_.empty() && !session_->league().empty()) leagueNames_ = leaguerun::seatNames(session_->league());  // (0.80.0 saves)
        ti::setThundersEdgeTexts(ti::teXxchaHero(session_->game()), ti::teNaalu(session_->game()));  // 0.57.1: TE's Xxekir Grom; Z'eu
        ti::setWormholeGeneratorOriginal(!ti::codexOn(session_->game()) && session_->game().fixes >= 13);
        ti::setMagmusReactorOriginal(ti::magmusOriginal(session_->game()));
        ti::setStrategyTexts((session_->game().modules & ti::kModThundersEdge) != 0, (session_->game().modules & ti::kModMonuments) != 0,
                             (session_->game().modules & ti::kModTwilight) != 0);  // 0.43.3: TE's Construction / Warfare
        ti::setMonumentsTexts((session_->game().modules & ti::kModMonuments) != 0);  // (0.82.0) Monuments to the Ages Omega (monoliths)
        tutorial_ = session_->engine().setup().tutorial != 0 && session_->human() >= 0;  // (0.91.45) the lessons
        intro_ = transition::pending;  // 0.28.0: the game-start transition continues here
        transition::pending = false;
        layoutMap();
        const Game& g = session_->game();
        int h = session_->seat();
        if (h >= 0 && h < g.numPlayers && g.players[h].homeSystem >= 0) map_.setCursor(g, g.players[h].homeSystem);
        else map_.setCursor(g, std::max(0, g.mecatol()));
    }

    ~GameScene() override {  // (0.91.0: other screens lay out on the 480-unit screen again)
        gameLayoutW() = 0;
        gameLayoutH() = 480;
    }
    bool animating() const override { return true; }
    bool allowsScreenRescue() const override { return false; }
    bool wide() const override { return true; }  // widescreen (0.46.0): the map and panels use the whole width
    // the map stops above the event feed so nothing important hides under it
    // (widescreen: again whenever the screen's width changes - a window made wider or narrower)
    int layoutW_ = 0, layoutH_ = 0;
    bool draftView_ = false;
    int draftZoom_ = 1;
    void layoutMap() {
        if (layoutW_ == W() && layoutH_ == H()) return;
        layoutW_ = W();
        layoutH_ = H();
        draftView_ = false;  // (the galaxy fitted again)
        map_.setViewport(Rect{0, topH(), mapW(), hintY() - topH() - 64});
        map_.setDrawArea(Rect{0, topH(), W(), (pcHud() ? H() : hintY()) - topH()});  // under the see-through side panel and feed (and beside the console)
    }
    // Keyboard & mouse (0.27.0): WASD moves the camera while the map is on screen.
    // 0.28.2 (owner): the wheel over the decision panel (strategy cards, lists) moves through it
    // 0.58.4: while your question's list / row editor has the input (uiFocus_, set by the last update), a click on
    // nothing clickable - a map tile, a gap in the panel - does nothing instead of answering it.
    bool bareClickIsA(float x, float y) const override {
        if (hits::onPanel(x, y)) return false;  // (0.61.2, owner: a click on a menu's background does nothing - not the map under it)
        return !(uiFocus_ && ui_ && !ui_->bareClickConfirms());
    }
    // 0.61.2 (owner's document: "Can we make it so no interactions can be done on the background of a menu while playing the game?"):
    // this frame's left click landed on the interface (a panel, a row, a button) - not for the map underneath
    static bool clickOnUi(const Input& in) {
        const Mouse& m = in.mouse();
        return m.active && m.leftPress && hits::overUi(m.x, m.y);
    }
    bool wheelScrolls(float x, float y) const override {
        if (pop_.on && !pop_.min) {  // 0.47.0: the wheel scrolls the screen in the window, beside it zooms the map
            const Rect r = popRect();
            return x >= float(r.x) && x < float(r.x + r.w) && y >= float(r.y) && y < float(r.y + r.h);
        }
        if (!wantsPan()) return true;
        if (!ui_ || peek_) return false;
        if (ui_->fullScreen()) return true;  // the research cards
        if (ui_->mapMode()) return false;
        // 0.29.0: the decision panel itself (move / land / pay lists ...) and the right side (0.58.4: the wheel menus')
        const Rect d = ui_->area();
        const bool inPanel = x >= float(d.x) && x < float(d.x + d.w) && y >= float(d.y) && y < float(d.y + d.h);
        return inPanel || (x >= float(mapW()) && y >= float(topH()) && y < float(hintY()));
    }
    bool wantsPan() const override {
        return !info_ && overlay_ == Overlay::None && expanded_ < 0 && session_ && session_->passTo() < 0;
    }
    bool keysPan() const override {  // 0.43.0 (owner, P12): in an editor of quantities WASD work as the arrows
        if (ui_ && !peek_ && ui_->stepsWithKeys() && session_ && session_->humanToAnswer()) return false;
        return wantsPan();
    }
    void onQuit() override {
        if (session_ && session_->engine().started() && !session_->engine().finished()) session_->save();
    }

    void update(App& app, const Input& in, uint32_t now) override {
        uiFocus_ = false;
        if (session_->online()) {  // (0.91.19) online: the game goes on and the link stays open, whatever this screen shows
            session_->keepAlive(now);
            if (session_->onlineNoteCount() != notesSeen_) {  // joins, drop-outs, messages: shown for a moment (all in the feed)
                notesSeen_ = session_->onlineNoteCount();
                if (!session_->onlineNotes().empty()) {
                    toast(session_->onlineNotes().back(), now, theme::cyan);
                    toastUntil_ = now + 5000;
                }
            }
        }
        setLayout(app.sizedCanvas());  // (0.91.0: the game layer's units - the interface size)
        if (intro_) {  // the flood draws back, GAME START!, then the music returns (0.28.0)
            if (!introStart_) introStart_ = now;
            const uint32_t t = now - introStart_;
            if (t >= transition::kReveal && !introSound_) {
                introSound_ = true;
                audio::play(audio::Sfx::GameStart);
                audio::musicTo(audio::gameMusicTrack(), 100, 900);  // 0.30.0: Action or Infiltration, at random (0.68.0: the playlist)
            }
            if (t >= transition::kReveal + transition::kBanner) intro_ = false;
            return;
        }
        // 0.30.0: a game continued from the title (no flood) changes to the game's music too
        if (audio::musicTrack() == audio::kTrackTitle) audio::musicTo(audio::gameMusicTrack(), 1200, 2000);
        speed_ = std::max(0, std::min(3, app.settings().getInt("ai_speed", 1)));
        if (tutorial_ && !app.platform().headless()) speed_ = std::min(speed_, 1);  // (0.91.47) the tutorial: no hurry
        session_->setSpeed(speed_);
        cardPause_ = std::max(0, std::min(2, app.settings().getInt("card_pause", 0)));
        if (tutorial_ && !app.platform().headless()) cardPause_ = 0;  // (every card waits for A)
        session_->setCardPause(cardPause_);
        session_->setEndTurnStep(app.settings().getInt("end_turn_step", 1) != 0);  // (0.91.0, Options)
        // (0.91.37) the turn summary; (0.91.47, owner 2026-12-19) "Since your last turn": opens by itself only when you continue a
        // saved game by default (Options: Never / When you continue / When it concerns you / Every turn; a new setting, so a choice
        // made with the old X key doesn't carry over) - never in the tests (headless) unless they set it, so the older screen tests
        // see the screens they were written for
        recapMode_ = std::max(0, std::min(3, app.settings().getInt("turn_summary", app.platform().headless() ? 0 : 1)));
        if (!recapContinueChecked_) {  // a game continued from its save: once, at your first question
            recapContinueChecked_ = true;
            recapOnContinue_ = session_->continued() && recapMode_ >= 1 && recapAvailable();
        }
        // (0.91.x) the bots think on their own core: each frame waits a few ms for an answer, then draws on (the tests wait for
        // every answer, so they play out the same each time)
        {
            static const int testWait = std::getenv("TI4_BOTWAIT") ? std::atoi(std::getenv("TI4_BOTWAIT")) : -1;  // (test only)
            session_->setBotWait(app.platform().headless() ? testWait : speed_ == 3 ? 12 : 6);
        }
        map_.setBorders(app.settings().getInt("map_borders", 1) != 0);
        map_.setInfoTiles(app.settings().getInt("info_tiles", 1) != 0);
        mapSounds_ = app.settings().getInt("map_sounds", 1) != 0;
        const Game& g = session_->game();
        lastNow_ = now;
        {  // (0.46.2: the Galactic Events pop-up shows the text of the event under the mouse)
            const Mouse& m = in.mouse();
            hoverX_ = m.active ? m.x : -1.f;
            hoverY_ = m.active ? m.y : -1.f;
            if (m.active) mouseSeen_ = true;  // (0.47.0: the button panel shows once a mouse is in use)
        }
        if (eventsOpen_ && (info_ || overlay_ != Overlay::None || !g.events)) eventsOpen_ = false;
        if (dragBarAndPop(app, in)) return;
        if (eventsOpen_ && (in.pressed(Btn::B) || in.pressed(Btn::Menu))) {
            eventsOpen_ = false;
            audio::play(audio::Sfx::Back);
            return;
        }

        if (session_->holding() && !heldVisible_ && !info_ && overlay_ == Overlay::None && !intro_) {
            if (!heldHiddenSince_) heldHiddenSince_ = now;
            if (now - heldHiddenSince_ > 800) {
                LOG("game: released a held %d that wasn't on screen", int(session_->heldKind()));
                session_->release();
                heldHiddenSince_ = 0;
            }
        } else {
            heldHiddenSince_ = 0;
        }
        if (pop_.on && !pop_.min && !info_ && overlay_ == Overlay::None) pop_.on = false;  // (closed by the screen inside)
        if (pop_.on && pop_.min && session_->passTo() >= 0) closePop();  // (0.61.2: a folded one too)
        if (pop_.on && session_->passTo() >= 0) {  // (hot-seat: the next person doesn't see the last one's screens)
            info_.reset();
            overlay_ = Overlay::None;
            pop_.on = false;
        }
        if (pop_.on && !pop_.min) {
            updatePop(app, in, now);
            return;
        }
        if (info_) {
            if (in.pressed(Btn::Sheet) || !info_->update(in)) {  // (F closes the faction overview it opened)
                info_.reset();
                if (fromMenu_) overlay_ = Overlay::Menu;  // 0.29.0 (owner): back to the game menu it came from
                fromMenu_ = false;
            }
            return;
        }
        if (overlay_ != Overlay::None) {
            const Overlay before = overlay_;
            if ((overlay_ == Overlay::Rules && in.pressed(Btn::Rules)) || (overlay_ == Overlay::Menu && menuWeb_ && in.pressed(Btn::Nego))) {
                overlay_ = rulesBack_ != Overlay::None && overlay_ == Overlay::Rules ? rulesBack_ : Overlay::None;  // (the same key closes it)
                menuWeb_ = false;
                audio::play(audio::Sfx::Back);
                return;
            }
            updateOverlay(app, in);
            if (fromMenu_ && before != Overlay::Menu && overlay_ == Overlay::None) overlay_ = Overlay::Menu;
            if ((overlay_ == Overlay::Menu || overlay_ == Overlay::None) && !info_) fromMenu_ = false;
            return;
        }
        if (pcHud()) {  // the pinned objectives: their setting, and a click on them (or X on your turn) opens all of them
            if (!pinLoaded_) pinLoaded_ = true, pinned_ = app.settings().getInt("pin_objectives", W() >= 900 ? 1 : 0) != 0;  // (a small screen: unpinned until asked)
            if (pinWanted_ >= 0) {
                pinned_ = pinWanted_ != 0;
                pinWanted_ = -1;
                app.settings().setInt("pin_objectives", pinned_ ? 1 : 0);
                app.settings().save();
                audio::play(audio::Sfx::Toggle);
            }
            const bool xTurn = ui_ && ui_->ownsConsole() && !ui_->backAvailable() && !peek_ && in.pressed(Btn::X) && lesson_ <= 0 && !session_->holding();
            if ((objWanted_ || xTurn) && session_->passTo() < 0) {
                objWanted_ = false;
                overlay_ = Overlay::Objectives;
                audio::play(audio::Sfx::Confirm);
                return;
            }
            objWanted_ = false;
        }
        if (screenKeys(in)) return;  // (the PC interface revamp) N, F, F1 and their buttons
        if (lessonUpdate(app, in, now)) return;  // (0.91.45) a tutorial lesson card: the game waits for A
        if (guardUpdate(app, in, now)) return;   // (0.91.47) the mistake check, the hand-over card
        if (wantsPan()) {
            mouseMap(in, now);
            // a click on a play area opens it (0.43.4) - also while a question is open (it isn't a choice)
            const Mouse& m = in.mouse();
            const Rect vp = map_.viewport();
            if (!legacyShown_ && m.leftPress && in.pressed(Btn::A) && !clickOnUi(in) && expanded_ < 0 && session_->passTo() < 0 && !g.draft.active && m.x >= float(vp.x) &&
                m.x < float(vp.x + vp.w) && m.y >= float(vp.y) && m.y < float(vp.y + vp.h) && !(ui_ && ui_->fullScreen())) {
                const int what = map_.hitTest(g, m.x, m.y);
                if (what >= MapView::kPlayBase && what < MapView::kDecorBase) {
                    map_.pointAt(g, what);
                    openAtCursor(g);
                    if (info_) return;
                }
            }
        }
        if (recapOnContinue_ && !recapDue_ && session_->humanToAnswer() && !session_->presenting(now)) {  // (0.91.47)
            recapDue_ = now + 600;
            recapAnswers_ = session_->engine().answerCount();
        }
        // (0.91.37) "Since your last turn": a moment after "Your turn", once nothing else is being shown
        if (recapDue_ && int32_t(now - recapDue_) >= 0 && !session_->over() && !session_->holding() && !session_->presenting(now) &&
            session_->passTo() < 0) {
            recapDue_ = 0;
            // (not once the turn is under way: an answer given since "Your turn" - the menu has it)
            const bool opened = session_->engine().answerCount() == recapAnswers_ && openRecap(false);
            recapOnContinue_ = false;  // (once: shown or not, the continued game's catch-up is done)
            if (opened) return;
        }
        if (session_->over() && !session_->presenting(now)) {
            if (overlay_ != Overlay::GameOver) {  // (0.54.0) the bots remember how the people played (0.91.45: not the tutorial)
                if (!tutorial_) habits::record(app.settings(), session_->game(), session_->engine().setup());
                // (0.80.0) a league game: its places, points and bonuses go into the league (once; its save is deleted)
                if (!session_->league().empty() && !leagueRecorded_) leagueRecorded_ = leaguerun::recordGame(*session_);
                // (0.70.0) the victory fanfare: when you (a person at the table) win, or when watching
                const int w = session_->game().winner;
                bool anyHuman = false;
                for (int q = 0; q < session_->game().numPlayers; ++q) anyHuman |= session_->isHumanSeat(q);
                if (w >= 0 && (session_->isHumanSeat(w) || !anyHuman)) audio::play(audio::Sfx::Victory, 0.75f);
            }
            overlay_ = Overlay::GameOver;
            return;
        }
        // Hot-seat (0.19.0): another person's seat is to answer - hand the device over first
        if (const int q = session_->passTo(); q >= 0) {
            if (in.pressed(Btn::A)) {
                session_->takeSeat(q);
                ui_.reset();
                uiId_ = -1;
                peek_ = false;
                const int home = g.players[size_t(q)].homeSystem;
                if (home >= 0) map_.setCursor(g, home);
            }
            return;
        }
        if (in.pressed(Btn::Menu)) {
            overlay_ = Overlay::Menu;
            menuSel_ = 0;
            menuWeb_ = false;
            webMsg_.clear();
            return;
        }
        if (in.pressed(Btn::L2)) tab_ = (tab_ + 1) % 2;

        // An exploration or relic card waits on screen until A is pressed (the
        // press is used up here so it can't also answer the next question).
        if (session_->holding()) {
            if (pcHud()) session_->lookAhead(now);  // (what the card does, for "What happened" beside it)
            if (cardAside()) {  // (the map in full view: as Tab does anywhere else)
                if (expanded_ >= 0) {
                    updateExpanded(in, now);
                    return;
                }
                browseMap(in, now);
                if (in.pressed(Btn::X)) overlay_ = Overlay::Objectives;  // (0.91.77)
                else if (in.pressed(Btn::R2) || in.pressed(Btn::B)) aside_ = false;
                else if (in.pressed(Btn::A) && !clickOnUi(in)) openAtCursor(g);
                return;
            }
            if (cardStaged()) {  // (the card has the screen: nothing to look at behind it)
                if (in.pressed(Btn::R2)) {
                    aside_ = true;
                    asideCard_ = card_.start;
                    return;
                }
            } else {
                browseMap(in, now);
            }
            if (in.pressed(Btn::A)) {
                session_->releaseNow(now);  // (0.91.67, GitHub #32: and no wait for the rest of its time)
                card_.until = now;
                if (combat_.ended) combat_.closeAt = now + 350;  // the aftermath was admired: on with the game
            }
            return;
        }

        // Let the game run: present what happened, let the computer players act.
        bool answering = session_->humanToAnswer();
        bool hurry = !answering && in.held(Btn::A) && expanded_ < 0 && !peek_;
        for (const Event& e : session_->step(now, hurry)) present(e, now);
        answering = session_->humanToAnswer();

        if (answering && pendingPartner_ >= 0) {  // an offer started from the menu's web
            int q = pendingPartner_;
            pendingPartner_ = -1;
            const Decision& d = session_->engine().decision();
            if (d.tag == Tag::Negotiate)
                for (const Option& o : d.options)
                    if (o.id == q && o.enabled) {
                        Answer a;
                        a.picks = {q};
                        std::string err;
                        if (session_->submit(a, &err, now)) {
                            ui_.reset();
                            return;
                        }
                    }
        }
        // The expanded tile (0.20.0): D-pad = the next tile, B = back to the map.
        if (expanded_ >= 0 && answering && (!ui_ || uiId_ != session_->engine().answerCount())) expanded_ = -1;  // your turn
        if (expanded_ >= 0) {
            updateExpanded(in, now);
            return;
        }
        if (answering) {
            int id = session_->engine().answerCount();
            if (app.platform().headless()) {  // (test only: TI4_SKIPTO=<Tag>[,n] the computer answers for you until the n-th such question)
                static const char* skip = std::getenv("TI4_SKIPTO");
                static int skipLeft = skip ? (std::strchr(skip, ',') ? std::atoi(std::strchr(skip, ',') + 1) : 1) : 0;
                static int skipId = -1;
                const Decision& sd = session_->engine().decision();
                if (skipLeft > 0 && skipId != id) {
                    skipId = id;
                    static const char* text = std::getenv("TI4_SKIPTEXT");
                    if (int(sd.tag) == std::atoi(skip) && (!text || sd.prompt.find(text) != std::string::npos)) --skipLeft;
                    if (skipLeft > 0) {
                        Rng rng(uint32_t(id) + 1u);
                        std::string err;
                        if (!session_->submit(aiAnswer(g, sd, rng), &err, now)) LOG("skipto: %s", err.c_str());
                        ui_.reset();
                        uiId_ = -1;
                        return;
                    }
                }
            }
            if (!ui_ || uiId_ != id) {
                ui_ = pcHud() && turnui::fits(session_->engine().decision()) && guidedOff()
                          ? turnui::make(g, session_->engine().decision(),
                                         [this](Canvas& cc, Rect box, int option, uint32_t t) { return drawActionCard(cc, box, option, t); })
                      : pcHud() && phaseui::fits(g, session_->engine().decision()) ? phaseui::make(g, session_->engine().decision())
                                                                                   : makeDecisionUI(g, session_->engine().decision(), map_);
                uiId_ = id;
                peek_ = false;
                const Decision& d = session_->engine().decision();
                if (d.system >= 0) map_.setCursor(g, d.system);
                lessonsForDecision(g, d);  // (0.91.45) the lessons this question brings: shown before it takes a press
                setGuided(g, d);           // (0.91.47) a first-time step: its goal
                if (lessonsActive() && !lessonQueue_.empty()) return;
            }
            ui_->ageError(now);
            if (peek_) {
                browseMap(in, now);
                if (in.pressed(Btn::X)) overlay_ = Overlay::Objectives;  // (0.91.77: here too)
                else if (in.pressed(Btn::A) && !clickOnUi(in)) openAtCursor(g);  // the tile, large / a faction's info (0.20.0)
                else if (in.pressed(Btn::R2) || in.pressed(Btn::B)) peek_ = false;
                return;
            }
            if (in.pressed(Btn::R2) && !ui_->mapMode()) {
                peek_ = true;
                return;
            }
            // B is back AND undo (owner, 0.19.0): inside a question it backs out (clears, skips,
            // returns to the list...); with nothing left to back out of it undoes your last step.
            if (in.pressed(Btn::B) && !ui_->backAvailable()) {
                if (session_->canUndo()) {
                    session_->undo();
                    ui_.reset();
                    uiId_ = -1;
                    combat_.open = false;
                    battle_.clear();
                    ground_.clear();
                    toast("Went back.", now, theme::cyan);
                } else {
                    toast("Can't go back: the last step is final (dice, a revealed card or another player's turn).", now,
                          theme::red);
                }
                return;
            }
            if (in.pressed(Btn::Select)) {  // the players' sheets, as while watching
                overlay_ = Overlay::Players;
                return;
            }
            uiFocus_ = true;
            if (guidedKind_ >= 0 && in.pressed(Btn::Y)) {  // (0.91.47) Show me: the tutorial does the step
                std::string err;
                if (session_->submit(guidedAnswer_, &err, now)) {
                    markGuided(app, guidedKind_);
                    toast("Done for you: " + guidedText_, now, theme::cyan);
                    guidedKind_ = -1;
                    ui_.reset();
                } else {
                    ui_->setError(err);
                }
                return;
            }
            if (ui_->update(in, now)) submitChecked(app, ui_->answer(), now);  // (0.91.47: the tutorial's goal and mistake checks)
            return;
        }
        ui_.reset();
        // (0.91.27, deals between people) your offer waits for a friend's answer: START takes it back
        if (in.pressed(Btn::Start) && session_->canTakeBack()) {
            session_->takeBack();
            toast("You take back your offer.", now, theme::cyan);
            return;
        }
        // START skips the rest of a combat (0.22.0, owner)
        if (in.pressed(Btn::Start) && combat_.open && !combat_.fireOnly && !combat_.ended) {
            session_->skipCombat();
            combat_.open = false;
            battle_.clear();
            ground_.clear();
            toast("Combat skipped.", now, theme::cyan);
            return;
        }
        // Browsing the map while the computer players act. R2: the map view, where A opens a tile.
        if (peek_) {
            browseMap(in, now);
            if (in.pressed(Btn::X)) overlay_ = Overlay::Objectives;
            else if (in.pressed(Btn::A) && !clickOnUi(in)) openAtCursor(g);
            else if (in.pressed(Btn::R2) || in.pressed(Btn::B)) peek_ = false;
            return;
        }
        if (in.pressed(Btn::A) && !clickOnUi(in) && map_.infoPlayer() >= 0) {  // A on a faction's info tiles: its sheet
            openAtCursor(g);
            return;
        }
        if (in.pressed(Btn::R2)) {
            peek_ = true;
            return;
        }
        browseMap(in, now);
        if (in.pressed(Btn::Select)) overlay_ = Overlay::Players;
        if (in.pressed(Btn::X)) overlay_ = Overlay::Objectives;
        if (in.pressed(Btn::Y)) {
            overlay_ = Overlay::Log;
            logScroll_ = 0;
        }
    }

    // (0.91.0, the interface size) The game screen draws on the app's sized canvas (more units over the same real pixels when
    // a smaller size is chosen; the very canvas c at Extra large). What is laid out for the 480-unit screen - the menus and
    // screens over the game, a full-screen question, the cut scenes, the expanded tile, the hand-over screen, the game-start
    // reveal - goes on c, over a copy of the game layer: the map stays as it was under them.
    void draw(App& app, Canvas& c0, uint32_t now) override {
        Canvas& s0 = app.sizedCanvas();
        const bool sized = &s0 != &c0;
        popK_ = sized ? kPopK * c0.scale() / s0.scale() : kPopK;  // (the window keeps its size on the screen)
        legacyCanvas_ = &c0;
        inLegacy_ = false;
        legacyK_ = 1.f;
        // (0.91.5, the plan after 0.90.0, Step 3 part 3) the whole frame drawn by the graphics card: the game layer and the
        // screens over it recorded into the map's list (App::pictureRecorder) - unless this frame has something the card
        // can't draw (pictureOnCard)
        Canvas* rs = pictureOnCard(now) ? app.pictureRecorder(s0) : nullptr;
        Canvas* rc = rs && sized ? app.pictureRecorder(c0) : rs;
        if (rs && !rc) {
            app.dropPicture();
            rs = nullptr;
        }
        Canvas& s = rs ? *rs : s0;
        Canvas& c = rs ? *rc : c0;
        setLayout(s);
        Canvas* out = drawGame(app, s, c, now);
        if (intro_) transition::drawReveal(toLegacy(s, c, out), introStart_ ? now - introStart_ : 0);
        if (out == &s && sized) app.showSized();
        legacyShown_ = sized && out == &c;
        setLayout(s);  // (the mouse and the next update: the game layer's units)
    }
    // (0.91.5) whether this frame can be drawn by the graphics card: not while the map's own pixels are worked on (the
    // Fracture's crimson and ripple), nor in the moments drawn on the processor's pixels (the War Sun scene)
    bool pictureOnCard(uint32_t now) const {
        if (crimsonOf(now) > 0.f || (mapFx_.on(now) && now - mapFx_.start >= mapFx_.rippleAt)) return false;
        const bool shown = session_->holding() || int32_t(now - card_.until) < 0;
        if (shown && card_.kind == 22) return false;  // (the War Sun scene)
        return true;
    }
    // the layout's size in units (W(), H(), mapW(), hintY() and the question panel follow it)
    static void setLayout(const Canvas& c) {
        gameLayoutW() = c.fullWidth();
        gameLayoutH() = c.height();
    }
    // the switch to the 480-unit canvas: the game layer drawn so far copied under what comes next; the rows and buttons
    // registered on the game layer move into its units (the mouse comes in the shown canvas's units)
    Canvas& toLegacy(Canvas& s, Canvas& c, Canvas*& out) {
        if (out == &c) return c;
        c.resetView();
        c.resetClip();
        c.pxCopy(s, 0, 0);
        hits::rescale(s.scale() / c.scale());
        legacyK_ = s.scale() / c.scale();  // (0.91.45: the lesson's gold ring follows)
        setLayout(c);
        out = &c;
        inLegacy_ = true;
        return c;
    }
    bool inLegacy_ = false;  // (this frame's upper layer is on the 480-unit canvas: the game layer's own buttons stay off it)
    float popK_ = 0.75f;
    Canvas* legacyCanvas_ = nullptr;
    bool legacyShown_ = false;  // (0.91.0) the last frame showed the 480-unit canvas: the mouse is in its units
    bool fromMenu_ = false;  // the open screen / overlay was opened from the game menu (0.29.0)
    // 0.29.0 (owner: "the game sometimes hangs until I press A"): a card or combat end held for A
    // that nothing on screen shows (e.g. a combat whose tile isn't drawn) is let go after a moment.
    bool heldVisible_ = false;
    uint32_t heldHiddenSince_ = 0;
    uint32_t waitSince_ = 0;  // (owner 2026-11-16) when the game started waiting on a held screen in the agenda phase
    bool intro_ = false, introSound_ = false;
    uint32_t introStart_ = 0;
    // 0.73.0: the War Sun scene - its art is made while the game goes on (a background thread, once per screen size), its
    // sounds are played as their moments come (wsCues_: bit per sound), the music dips under it
    bool wsPrepared_ = false, wsOn_ = false;
    uint32_t wsCues_ = 0;
    // The map's moments: 0.73.5 the Fracture appears (the map ripples out from Styx, its line along the top); 0.73.8 the
    // Firmament becomes the Obsidian (the space behind the map turns crimson while a galaxy screams, the screams cut off as
    // a distorted tear rips out from their home, the words, the crimson drains away)
    struct MapMoment {
        uint32_t start = 0;     // 0: none
        int sys = -1;           // the ripple's epicentre
        uint32_t rippleAt = 0;  // ms after start that the ripple (and its sound and words) begins
        bool crimson = false;   // the space behind the map turns crimson first, and back after
        audio::Sfx tear = audio::Sfx::FractureTear;
        bool tore = false;      // its sound has been played
        std::string text, sub;
        uint32_t length() const { return rippleAt + ripple::kLength; }
        bool on(uint32_t now) const { return start && now - start < length(); }
    } mapFx_;
    static constexpr uint32_t kCrimsonBack = 2600, kCrimsonFade = 1400;  // (after the ripple begins: the crimson drains away)
    // how crimson the space behind the map is (0..1)
    float crimsonOf(uint32_t now) const {
        if (!mapFx_.crimson || !mapFx_.start) return 0.f;
        const uint32_t t = now - mapFx_.start;
        if (t < mapFx_.rippleAt) {
            const float u = float(t) / float(std::max(1u, mapFx_.rippleAt));
            return u * u * (3.f - 2.f * u);
        }
        const uint32_t r = t - mapFx_.rippleAt;
        if (r < kCrimsonBack) return 1.f;
        if (r < kCrimsonBack + kCrimsonFade) return 1.f - float(r - kCrimsonBack) / float(kCrimsonFade);
        return 0.f;
    }
    // (0.91.0) whether this frame shows something laid out for the 480-unit screen over the game (see draw())
    bool legacyFrame(uint32_t now) const {
        if ((overlay_ != Overlay::None || info_) && !(pop_.on && !pop_.min)) return true;
        if (expanded_ >= 0 || session_->passTo() >= 0 || intro_) return true;
        if (ui_ && !peek_ && (ui_->centred() || ui_->fullScreen())) return true;
        const bool combatHold = session_->holding() && session_->heldKind() == EventKind::CombatEnd;
        const bool shown = (session_->holding() && !combatHold) || int32_t(now - card_.until) < 0;
        const int k = card_.kind;
        return shown && (k == 10 || k == 11 || k == 20 || k == 21 || k == 22 || k == 30);  // (the cut scenes)
    }
    // returns the canvas the frame ended on: s (the game layer and all) or lc (something laid out for 480 units over it)
    Canvas* drawGame(App& app, Canvas& s, Canvas& lc, uint32_t now) {
        Canvas* out = &s;
        const bool legacy = &s != &lc && legacyFrame(now);
        Canvas& c = s;
        // (0.89.88) fog of war: the screens draw what the seat at the device knows - the other players' units and command
        // tokens out of the systems it can't see, the units it last saw there put back; the map the same with them as ghosts
        const fog::View* fv = session_->fogView();
        const Game& g = fv ? fv->known() : session_->game();
        if (!wsPrepared_ && !g.warSunAge && !app.platform().headless()) {  // (the tests make it when they need it)
            warsun::prepare(lc);  // (its scene is laid out for 480 units)
            wsPrepared_ = true;
        }
        {  // (test only: TI4_WARSUN_SHOW=MS shows the scene MS after the game screen opens, as if the event had come)
            static bool forced = false;
            static uint32_t opened = 0;
            const char* show = std::getenv("TI4_WARSUN_SHOW");
            if (show && !opened) opened = now ? now : 1u;
            if (!forced && show && now - opened >= uint32_t(std::atoi(show)) && warsun::ready(lc)) {
                forced = true;
                cardBanner(22, -1, session_->seat(), "", "", now, warsun::kLength);
                wsCues_ = 0;
            }
        }
        FtLap ft;
        layoutMap();
        // (0.91.4, the plan after 0.90.0, Step 3 part 2) the background and the map drawn by the graphics card under this
        // canvas, at the window's own pixels (App::mapRecorder) - this canvas see-through until the interface goes over it.
        // Not while something works on the map's own pixels: the Fracture's crimson and ripple. (The fog's mist is worked on
        // each fogged tile's own small canvas: map_fog.cpp.)
        const float crimson = crimsonOf(now);
        const bool mapRipple = mapFx_.on(now) && now - mapFx_.start >= mapFx_.rippleAt;
        // (0.91.5: the whole frame recorded - the map goes into the same list first)
        Canvas* gm = c.recording() ? &c : crimson <= 0.f && !mapRipple ? app.mapRecorder(s) : nullptr;
        if (gm) {
            if (gm != &c) c.clear(kTransparent);
            drawSpaceBackground(*gm, false);
        } else {
            drawSpaceBackground(c, false);
            if (crimson > 0.f) ripple::crimson(c, crimson, now - mapFx_.start);  // (0.73.8) behind the map
        }
        ft.lap(0);
        // (a system activated out of your sight isn't marked)
        map_.setActiveSystem(fv && !fv->sees(g.activeSystem) && g.activePlayer != session_->human() ? -1 : g.activeSystem);
        map_.setViewer(session_->seat());
        {  // Caled's line (0.84.0): while the human picks a system to activate, or is asked to use a superweapon in a combat
            int from = -1, to = -1;
            const int me = session_->seat();
            if (me >= 0 && session_->humanToAnswer() && !peek_ && swCardReady(g, me, kSwCaled)) {
                const Decision& d = session_->engine().decision();
                if (d.player == me && d.tag == Tag::Activate) from = superweaponSystem(g, kSwCaled);
                if (d.player == me && d.tag == Tag::Faction && (d.ability == int(Ab::BrSuperweapon) || d.ability == int(Ab::BrCaledFire)) &&
                    g.activeSystem >= 0) {
                    from = superweaponSystem(g, kSwCaled);
                    to = g.activeSystem;
                }
            }
            map_.setCaled(from, to);
        }
        map_.setFog(fv);
        map_.draw(gm ? *gm : c, fv ? fv->hidden() : g, now);
        map_.setFog(nullptr);
        ft.lap(1);
        if (mapFx_.on(now) && now - mapFx_.start >= mapFx_.rippleAt) {  // (0.73.5) the map bends as the ripple goes out over it
            if (!mapFx_.tore) {  // (its sound comes with it: the Obsidian's after the screams)
                mapFx_.tore = true;
                audio::play(mapFx_.tear, 1.f);
                if (mapFx_.crimson && mapFx_.sys >= 0) map_.flash(mapFx_.sys, rgb(255, 40, 70), now, 3000, true);
            }
            float fx, fy, fs;
            if (map_.systemAt(g, mapFx_.sys, fx, fy, fs)) ripple::apply(c, map_.drawArea(), fx, fy, now - mapFx_.start - mapFx_.rippleAt);
        }
        drawTopBar(c, g, now);
        const bool combatHold = session_->holding() && session_->heldKind() == EventKind::CombatEnd;
        if (combat_.open && combat_.ended && !combatHold && int32_t(now - combat_.closeAt) >= 0) {
            combat_.open = false;
            battle_.clear();
            ground_.clear();
        }
        // 0.30.0 (owner: Skilled Retreat's "pick a system" was hidden behind the battle): a question
        // answered on the map puts the battle away so the map shows
        const bool mapPick = ui_ && !peek_ && ui_->mapMode();
        const bool tileShown = combat_.open && (combat_.space || ground_.active()) && !combat_.fireOnly && combat_.sys >= 0 && expanded_ < 0 &&
                               !mapPick && !cardAside();  // (a card put aside in a battle: the map itself)
        if (tileShown) {  // (0.91.5, Step 3 part 3) the fight drawn by the graphics card too, over the map, when it can be
            const bool onCard = gm && ((combat_.space && battle_.active() && battle_.system() == combat_.sys && battle_.recordable()) ||
                                       (!combat_.space && ground_.active() && ground_.planet() == combat_.planet));
            drawCombatTile(onCard ? *gm : c, g, now, combatHold);
        }
        heldVisible_ = combatHold && tileShown;
        ft.lap(2);
        bool agendaPanel = g.currentAgenda >= 0 || int32_t(now - agendaResultUntil_) < 0;  // (also Executive Order)
        // (0.73.5) while the Fracture's ripple runs, the side panel steps aside: the whole map, Styx too, is in sight
        const bool rippling = mapFx_.start && now - mapFx_.start < mapFx_.length() - 250 && !(combat_.open && !combat_.fireOnly);
        // (0.89.92, the tester: "During splice the text overlay in the left is rendered over the card, move the card itself to the right
        // so we can see them both side by side") a splice question: the card to the right of the question, the question narrower on a
        // 4:3 screen to make room for it
        const bool spliceSide = !rippling && !combat_.open && ui_ && !peek_ && tfSpliceQuestion(ui_->decision()) && !(agendaPanel && tab_ == 0) &&
                                ui_->decision().tag != Tag::StrategyPick && leaderInPrompt(ui_->decision()) < 0;
        // (0.91.0) the card behind the highlighted choice, beside the question the same way
        tfcards::Kind choiceKind = tfcards::Kind::ActionCard;
        tfcards::Face choiceFace;
        // (in the agenda phase the votes stay on the right: L2 swaps them for the card)
        const bool choiceHere = !(ui_ && ui_->besideNothing()) && !spliceSide && !rippling && !combat_.open && ui_ && !peek_ && !ui_->fullScreen() && !ui_->mapMode() &&
                                ui_->decision().tag != Tag::StrategyPick &&
                                choiceCard(g, ui_->decision(), ui_->highlightedValue(), choiceKind, choiceFace);
        const bool choiceSide = choiceHere && !(agendaPanel && tab_ == 0);
        decisionPanelWidth() = spliceSide || choiceSide ? spliceListW() : 410;
        // (0.91.0) a card beside the question: the feed stops short of it (its backing covered the card's foot)
        feedRight_ = mapW();
        if (spliceSide || choiceSide) {
            const Rect q = decisionPanelRect();
            feedRight_ = std::min(mapW(), q.x + q.w + 2);
        }
        if (!rippling && !cardOnStage()) {
            TextHalo halo;  // the side panel is see-through: keep its text clear of the map under it
            if (combat_.open) drawCombatPanel(c, g, now);
            else if (agendaPanel && tab_ == 0 && !peek_) drawAgendaPanel(c, g);
            else if (ui_ && !peek_ && ui_->decision().tag == Tag::StrategyPick) drawStrategyPreview(c, g, ui_->highlightedValue());
            else if (ui_ && !peek_ && leaderInPrompt(ui_->decision()) >= 0) drawLeaderPreview(c, g, leaderInPrompt(ui_->decision()));
            else if (ui_ && !peek_ && tfFactionChoice(ui_->decision())) {  // (0.89.1) the starting draft: the factions with their home tiles
                drawTfFactionChoice(c, ui_->decision(), ui_->highlightedValue(), now, ui_->area());
            }
            else if (spliceSide) {  // (0.89.0) a splice: the card (0.89.92: beside the question, over the side panel)
                const auto dc = tfPreviewCard(ui_->decision(), ui_->highlightedValue());
                if (dc.first >= 0) drawTfCardPreview(c, dc.first, dc.second, now);
            }
            else if (choiceSide) drawCardBeside(c, choiceKind, choiceFace, now);  // (0.91.0)
            else if (ui_ && !peek_ && ui_->decision().tag == Tag::MonumentAbility && ui_->decision().ability >= 0 &&
                     ui_->decision().ability < kMonumentCount)
                drawMonumentPreview(c, ui_->decision().ability, now);  // (0.82.0) the monument card whose ability is asked about
            else if (pcHud() && !g.draft.active) {  // (the PC interface: everyone in order, the system under the cursor below; L2: all of it)
                if (tab_ == 0) {
                    const int all = hintY() - underStripRight() - 6;
                    const int oh = drawOutliner(c, g, all * 58 / 100);
                    sideTop_ = underStripRight() + oh + 8;
                } else {
                    sideTop_ = 0;
                }
                drawSystemPanel(c, g);
                sideTop_ = 0;
            }
            else if (tab_ == 0) drawSystemPanel(c, g);
            else drawPlayersPanel(c, g);
        }
        ft.lap(3);
        // (0.91.27) online, a question answered elsewhere (the host's game came instead) is no longer shown
        bool showUi = ui_ && !peek_ && !(session_->online() && uiId_ != session_->engine().answerCount()) &&
                      overlay_ != Overlay::Replay;  // (0.91.37: the replay has the map to itself)
        // (0.71.0) the combat reactions: over the feed, while the fight is on screen (or has just closed - the last words
        // finish over the map); a fight skipped with START or a question answered on the map puts them away
        if (talk_.active(now) && (session_->skippingCombat() || speed_ == 3 || mapPick || expanded_ >= 0)) talk_.clear();
        const bool talking = talk_.active(now) && (tileShown || !combat_.open);
        if (pcHud() && showUi && ui_->ownsConsole()) feedRight_ = std::max(200, consoleRect().x + (consoleRect().w - std::min(620, consoleRect().w - 60)) / 2 - 10);  // (left of the turn's prompt)
        const bool stage = cardOnStage();
        if (pcHud() && !stage) drawPinned(c, g, showUi);
        else pinNoRoom_ = true;
        if (stage) feedRight_ = 0;
        else if (!talking && pcHud()) drawFeedPc(c, now, showUi && !ui_->ownsConsole());
        else if (!talking) drawFeed(c, now, showUi);
        if (talking) {
            if (!stage) talk_.draw(c, Rect{0, topH(), mapW(), hintY() - topH() - 64}, hintY() - 4, now);
            const int v = talk_.voiceDue(now);
            if (v >= 0 && !quietSounds()) audio::play(voiceOf(g, v == 0 ? talkPa_ : talkPb_), 0.75f);
            if (v >= 0 && std::getenv("TI4_TALKLOG"))  // (test only: the voices' times, for the preview clips' sound track)
                std::fprintf(stderr, "combattalk voice %d %s at %u\n", v, kFactions[g.players[size_t(v == 0 ? talkPa_ : talkPb_)].faction].key,
                             unsigned(now));
        }
        const bool uiLegacy = showUi && legacy && (ui_->centred() || ui_->fullScreen());
        if (!uiLegacy) drawQuestion(c, showUi, now);
        ft.lap(4);
        if (legacy) {  // (0.91.0) the rest on the 480-unit canvas, over the game layer
            Canvas& l = toLegacy(s, lc, out);
            if (uiLegacy) drawQuestion(l, showUi, now);
            drawUpperLayer(app, l, g, now, combatHold, choiceHere, agendaPanel);
        } else {
            drawUpperLayer(app, c, g, now, combatHold, choiceHere, agendaPanel);
        }
        ft.lap(5);
        return out;
    }
    void drawQuestion(Canvas& c, bool showUi, uint32_t now) {
        if (showUi && ui_->centred()) {  // (widescreen: the research cards, deals etc. are laid out for 640, centred)
            CentredView v(c);
            ui_->draw(c, now);
        } else if (showUi) {
            ui_->draw(c, now);
        }
    }
    // the banners, the held cards and cut scenes, the hints, the button panel and the menus and screens over the game
    void drawUpperLayer(App& app, Canvas& c, const Game& g, uint32_t now, bool combatHold, bool choiceHere, bool agendaPanel) {
        drawCentreBanner(c, now);
        if (mapFx_.on(now) && now - mapFx_.start >= mapFx_.rippleAt)
            ripple::drawLine(c, map_.drawArea(), mapFx_.text, now - mapFx_.start - mapFx_.rippleAt, mapFx_.sub);
        const bool holding = session_->holding() && !combatHold &&
                             (card_.kind == 3 || card_.kind == 4 || card_.kind == 5 || card_.kind == 8 || card_.kind == 10 ||
                              card_.kind == 11 || card_.kind >= 12);
        if (holding) heldVisible_ = true;
        const bool warSunShown = card_.kind == 22 && (holding || int32_t(now - card_.until) < 0);
        if (!warSunShown && wsOn_) warSunEnd();  // (skipped or over: its sounds stop, the music comes back)
        if (warSunShown) drawWarSun(c, g, now, holding);
        else if (card_.kind == 20 && (holding || int32_t(now - card_.until) < 0)) drawPlanetfall(c, g, now, holding);
        else if (card_.kind == 30 && (holding || int32_t(now - card_.until) < 0)) drawMonumentCard(c, now, holding);
        else if (card_.kind == 10 && (holding || int32_t(now - card_.until) < 0)) {
            CentredView v(c);  // (widescreen: laid out for 640, centred; the dimming covers the width)
            drawReveal(c, g, now, holding);
        } else if ((card_.kind == 11 || card_.kind == 21) && (holding || int32_t(now - card_.until) < 0)) {
            CentredView v(c);
            drawBetrayal(c, g, now, holding);
        }
        else if (holding && !cardAside()) drawHeldCard(c, g, now);
        else if (holding) {}  // (put aside: the map)
        else drawCardBanner(c, g, now);
        drawToast(c, now);
        drawThinking(c, g, now);
        drawOnline(c, g, now);
        std::vector<std::pair<std::string, std::string>> hints;
        if (holding || combatHold) {
            hints = {{"A", "Continue"}, {"D-PAD", "Look"}, {"L2", "Panel"}, {"MENU", "Menu"}};
            if (cardAside()) drawTextShadow(c, FONT_MDB, besidePinned(), underStrip(), keyText("Looking at the map - press R2 to go back to the card"), theme::cyan);
        } else if (peek_) {
            hints = {{"D-PAD", "Look"}, {"L1/R1", "Zoom"}, {"L2", "Panel"}, {"R2", "Back to decision"}};
            drawTextShadow(c, FONT_MDB, besidePinned(), underStrip(), keyText("Looking at the map - press R2 to return"), theme::cyan);  // (under the screen buttons)
        } else if (ui_) {
            hints = ui_->hints();
            if (choiceHere && agendaPanel) hints.push_back({"L2", tab_ == 0 ? "Card" : "Votes"});  // (0.91.0)
            if (!ui_->mapMode()) hints.push_back({"R2", "View map"});
            if (!ui_->backAvailable() && session_->canUndo()) hints.push_back({"B", "Undo"});  // (owner 2026-11-15: it undoes your last step)
            hints.push_back({"MENU", "Menu"});
        } else if (session_->canTakeBack()) {  // (0.91.27) waiting for a friend's answer to your offer
            hints = {{"START", "Take the offer back"}, {"D-PAD", "Look"}, {"R2", "View map"}, {"Y", "Log"}, {"SELECT", "Players"}, {"MENU", "Menu"}};
        } else if (combat_.open && !combat_.fireOnly && !combat_.ended) {
            hints = {{"START", "Skip combat"}, {"A", "Hold: faster"}, {"D-PAD", "Look"}, {"R2", "View map"}, {"L2", "Panel"}, {"MENU", "Menu"}};
        } else {  // (0.91.45, owner 2026-12-19: "add the Tab button in the bottom of the screen for view map ... its causing confusion")
            hints = {{"D-PAD", "Look"}, {"R2", "View map"}, {"X", "Goals"}, {"Y", "Log"}, {"SELECT", "Players"}, {"L2", "Panel"},
                     {"A", "Hold: faster"}, {"MENU", "Menu"}};
        }
        if (pop_.on && !pop_.min) hints = {{"B", "Close the window"}, {"WHEEL", "Zoom the map beside it"}};  // (0.47.0: keys go to the window)
        if (guidedKind_ >= 0 && ui_ && overlay_ == Overlay::None) {  // (0.91.47) a guided step: Y is Show me
            hints.erase(std::remove_if(hints.begin(), hints.end(), [](const std::pair<std::string, std::string>& h) { return h.first == "Y"; }),
                        hints.end());
            hints.insert(hints.begin(), {"Y", "Show me"});
        }
        if (mistakeOpen_) hints = {{"A", "Go back"}, {"X", "Do it anyway"}};
        else if (handoverOpen_) hints = {{"A", "Keep playing"}, {"B", "Back to the menu"}};
        if (lesson_ > 0 && overlay_ == Overlay::None && !info_)  // (0.91.45) a tutorial lesson card
            hints = lessonAskOff_ ? std::vector<std::pair<std::string, std::string>>{{"A", "Yes, turn the lessons off"}, {"B", "No, keep them"}}
                                  : std::vector<std::pair<std::string, std::string>>{{"A", "Got it"}, {"X", "Lessons off"}};
        if (lesson_ > 0 && overlay_ == Overlay::None && !info_ && !lessonAskOff_ && tutorial::lessonRule(lesson_))
            hints.push_back({"R1", "Why?"});  // (0.91.49) the rule it comes from
        if (const int q = session_->passTo(); q >= 0 && overlay_ == Overlay::None && !info_) {
            CentredView v(c);  // (widescreen: laid out for 640, centred)
            drawPassScreen(c, g, q);
            return;
        }
        if (expanded_ >= 0 && overlay_ == Overlay::None && !info_) {
            CentredView v(c);
            drawExpandedTile(c, g, now);
            drawWaitPrompt(c, g, now);
            return;
        }
        const char* openWhat = map_.playPlayer() >= 0 ? "Cards in play" : map_.infoPlayer() >= 0 ? (factable::available() ? "Faction overview" : "Faction sheet")
                                                                                                    : "Open the tile";
        if (cardAside()) hints = {{"D-PAD", "Look"}, {"A", openWhat}, {"L1/R1", "Zoom"}, {"X", "Objectives"}, {"L2", "Panel"}, {"R2", "Back to the card"}};
        else if (peek_ && !ui_) hints = {{"D-PAD", "Look"}, {"A", openWhat}, {"L1/R1", "Zoom"}, {"X", "Objectives"}, {"R2", "Back"}};
        else if (peek_) hints = {{"D-PAD", "Look"}, {"A", openWhat}, {"L1/R1", "Zoom"}, {"X", "Objectives"}, {"R2", "Back to decision"}};
        else if (!ui_ && !holding && !combatHold && map_.infoPlayer() >= 0 && !hints.empty() && hints.back().first == "MENU")
            hints.insert(hints.begin() + 1, {"A", openWhat});  // (watching: A on the info tiles / play area opens them)
        if (!warSunShown && pcHud() && !inLegacy_ && overlay_ == Overlay::None && !info_) drawConsole(c, hints, now);
        else if (!warSunShown) {
            if (pcHud() && inLegacy_ && ui_ && !peek_ && overlay_ == Overlay::None && !info_ && keyboardKeys() && negotiable() && c.width() >= 740)
                hints.insert(hints.end() - (hints.empty() ? 0 : 1), {"KEY-NEGO", "Negotiations"});
            drawHintBar(c, hints);
        }  // (0.73.0: the War Sun scene has its Continue in its lower bar)
        barShown_ = false;
        stripShown_ = false;
        if (pop_.on && !pop_.min && (info_ || overlay_ != Overlay::None)) {  // (0.47.0: the screen in its window, the buttons still there)
            drawPop(app, c, g, now);
            return;
        }
        // 0.58.4 (owner: "the screens pop-up doesn't hide when the codecs or mecatol rex custodian animation plays"):
        // no button panel over the planetfall, the reveal, the betrayal codecs or a full-screen question (the
        // negotiation codecs, research, the expedition)
        const bool cutscene = (card_.kind == 20 || card_.kind == 10 || card_.kind == 11 || card_.kind == 21 || card_.kind == 22) &&
                              (holding || int32_t(now - card_.until) < 0);
        const bool fullUi = ui_ && !peek_ && (ui_->centred() || ui_->fullScreen()) && session_->humanToAnswer();
        // (0.91.0: not over a screen laid out for 480 units on the interface size's canvas - their places are in the game layer's
        // units: a cut scene, a full-screen question or the game-start reveal covers them)
        if (overlay_ == Overlay::None && !info_ && !inLegacy_) {
            if (!cutscene && !fullUi) {
                if (strip_.on) drawStrip(c, now);
                else drawBar(app, c);
            }
            drawWaypointButton(c);  // (0.56.0)
            drawEvents(c, g);  // (0.46.2: on top of everything on the map)
            if (pop_.on && pop_.min && !cutscene && !fullUi) drawPopStrip(c);  // (0.61.2: the folded window)
        }
        if (overlay_ == Overlay::None && !info_ && tutorial_) {  // (0.91.47) the goal panel, the mistake check, the hand-over
            if (ui_) drawGoal(c, g, now);
            drawGuards(c);
        }
        if (lesson_ > 0 && overlay_ == Overlay::None && !info_) drawLesson(c, g, now);  // (0.91.45) over everything in the game
        if (info_ && info_->wide()) hits::clear();  // (0.91.77: it covers everything - the console and side column under it caught the clicks)
        else if (overlay_ != Overlay::None || info_) hits::cover();
        if (info_ && info_->wide()) {  // (0.88.2) the faction overview uses the whole width
            info_->draw(c, now);
            CentredView v(c);
            drawWaitPrompt(c, g, now);
            return;
        }
        CentredView v(c);  // (widescreen: the menus and screens over the map are laid out for 640, centred)
        if (overlay_ != Overlay::None) drawOverlay(app, c, g);
        if (info_) info_->draw(c, now);
        drawWaitPrompt(c, g, now);
    }

    // (owner 2026-11-16 21:16, the tester's "the bots stopped responding" and his own agenda-phase hang: a promise to vote for him broken,
    // nothing moved until Space) In the agenda phase, while the game waits for A on a held screen (a ruling, a broken promise, a card),
    // a bar on top of everything - menus, the expanded tile, other screens - says so; after 4 seconds without a press it flashes.
    // (owner 21:39: "make the banner smaller and more subtle") a small dark tag in the top bar, where "... is deciding" would
    // be (the game is waiting for you, not for them); after 4 s its rim and text glow softly up and down. Only a full-screen
    // info screen covers the top bar - then the tag sits on that screen's top edge.
    bool waitingInAgenda(const Game& g) const {
        return session_->holding() && !cardAside() && (g.phase == Phase::Agenda || g.currentAgenda >= 0) && session_->passTo() < 0;
    }
    bool waitCovered() const { return info_ || overlay_ != Overlay::None || expanded_ >= 0 || (pop_.on && !pop_.min); }
    std::string waitText() const {
        return waitCovered() ? keyText("Waiting for you: B to close, then A") : keyText("Waiting for you: press A");
    }
    void drawWaitTag(Canvas& c, int left, int right, uint32_t now) {
        if (!waitSince_) waitSince_ = now;
        const uint32_t age = now - waitSince_;
        const bool covered = waitCovered();
        const std::string text = waitText();
        const int bw = std::min(std::max(40, right - left), textWidth(FONT_XS, text) + 16), bh = 15;
        const int bx = left + (right - left - bw) / 2, by = (topH() - bh) / 2 - 1;
        float glow = 0.f;  // 0 .. 1, a 1.6 s rise and fall
        if (age > 4000) {
            const uint32_t t = (age - 4000) % 1600U;
            glow = float(t < 800U ? t : 1600U - t) / 800.f;
        }
        auto mixc = [](uint32_t a, uint32_t b, float f) {
            auto ch = [&](int s) { return int(float((a >> s) & 255U) * (1.f - f) + float((b >> s) & 255U) * f); };
            return rgb(ch(16), ch(8), ch(0));
        };
        c.fillRoundRect(bx, by, bw, bh, 5, rgb(14, 16, 26), 230);
        c.frameRoundRect(bx, by, bw, bh, 5, mixc(rgb(80, 86, 110), rgb(235, 200, 120), glow), 1, 230);
        drawTextAligned(c, FONT_XS, bx, by + 2, bw, Align::Center, fitText(FONT_XS, text, bw - 8), mixc(rgb(165, 172, 192), rgb(250, 228, 170), glow), 240);
        if (!covered) hits::addButton(Rect{bx, by, bw, bh}, Btn::A);
    }
    // (drawn last: only when a full-screen info screen covers the top bar)
    void drawWaitPrompt(Canvas& c, const Game& g, uint32_t now) {
        if (!waitingInAgenda(g)) {
            waitSince_ = 0;
            return;
        }
        if (info_) drawWaitTag(c, 200, 440, now);
    }

    // A space combat played out on the system's tile, over the map (0.20.0, owner).
    void drawCombatTile(Canvas& c, const Game& g, uint32_t now, bool hold) {
        const Rect area{0, topH(), mapW(), hintY() - topH() - 64};
        if (combat_.space && battle_.active() && battle_.system() == combat_.sys) {  // 0.22.0: the animated fight
            c.fillRect(area.x, area.y, area.w, area.h, rgb(4, 6, 12), 170);
            battle_.draw(c, g, area, now, hold ? keyText("A: Continue") : std::string());
            return;
        }
        if (!combat_.space && ground_.active() && ground_.planet() == combat_.planet) {  // 0.23.0: on the planet
            c.fillRect(area.x, area.y, area.w, area.h, rgb(4, 6, 12), 170);
            ground_.draw(c, g, area, now, hold ? keyText("A: Continue") : std::string());
            return;
        }
        if (!combat_.space) return;
        tileview::CombatShow cs;
        cs.attacker = combat_.pa;
        cs.defender = combat_.pb;
        cs.a = combat_.a;
        cs.b = combat_.b;
        for (const Roll& r : combat_.rolls) cs.rolls.push_back({r.player, r.dice, r.need, r.hits, r.time});
        cs.losses = combat_.losses;
        cs.ended = combat_.ended;
        cs.winner = combat_.winner;
        cs.result = combat_.ended ? (combat_.winner >= 0 ? playerName(g, combat_.winner) + " wins" : std::string("No winner")) : "";
        c.fillRect(area.x, area.y, area.w, area.h, rgb(4, 6, 12), 200);
        tileview::draw(c, g, combat_.sys, area, now, &cs);
    }

    // The expanded tile (0.20.0): the system under the cursor drawn large.
    void drawExpandedTile(Canvas& c, const Game& g, uint32_t now) {
        c.fillRect(0, topH(), 640, hintY() - topH(), rgb(6, 8, 16), 250);
        const int s = expanded_;
        if (const decor::Tile* t = map_.decorAt(g, s)) {  // a Thunder's Edge placeholder (0.24.0)
            drawTextShadow(c, FONT_LG, 12, topH() + 4, decor::name(*t), t->kind == decor::ThundersEdge ? rgb(230, 200, 120) : rgb(255, 120, 170));
            drawText(c, FONT_XS, 14, topH() + 30, decor::subtitle(g, *t), t->kind != decor::ThundersEdge && g.fractureIn ? theme::green : theme::dim);
            const Rect area{20, topH() + 46, 600, hintY() - topH() - 50};
            float R = std::min(float(area.w) / 2.f, float(area.h) / 1.7320508f) - 4.f;
            if (t->kind == decor::ThundersEdge) R *= 0.7f;  // (room for the winglets round it)
            decor::paint(c, *t, float(area.x + area.w / 2), float(area.y + area.h / 2), R, now, true);
            if (t->kind == decor::ThundersEdge) {  // 0.43.0 (owner, P14): the six expedition slices as winglets
                uint32_t claim[6] = {};
                int fac[6] = {-1, -1, -1, -1, -1, -1};  // (the tester, 2026-11-14: the faction icons, as when joining)
                int per[kMaxPlayers] = {}, open = 0;
                for (int k = 0; k < 6; ++k) {
                    const int q = g.expedition[size_t(k)];
                    if (q >= 0 && q < g.numPlayers) {
                        claim[k] = pcolor(g, q);
                        fac[k] = g.players[size_t(q)].faction;
                        ++per[q];
                    } else {
                        ++open;
                    }
                }
                decor::drawWinglets(c, float(area.x + area.w / 2), float(area.y + area.h / 2), R, claim, now, -1, fac);
                // who joined, on the right (the tester: "which expeditions are already done, by whom and how many remaining")
                int y = topH() + 8;
                for (int q = 0; q < g.numPlayers; ++q) {
                    if (!per[q]) continue;
                    drawTextAligned(c, FONT_XS, 400, y, 232, Align::Right,
                                    fitText(FONT_XS, playerName(g, q) + ": " + std::to_string(per[q]) + (per[q] == 1 ? " slice" : " slices"), 232),
                                    pcolours::readable(pcolor(g, q)));
                    y += 13;
                }
                drawTextAligned(c, FONT_XS, 400, y, 232, Align::Right, std::to_string(open) + (open == 1 ? " slice left" : " slices left"), theme::dim);
            }
            drawHintBar(c, {{"D-PAD", "Next tile"}, {"B", "Back to the map"}});
            return;
        }
        if (s < 0 || s >= int(g.systems.size())) return;
        const SystemState& sy = g.systems[size_t(s)];
        const SystemDef& d = sy.d();
        drawTextShadow(c, FONT_LG, 12, topH() + 4, systemName(g, s), sy.home >= 0 ? pcolor(g, sy.home) : theme::gold);
        std::string kind = std::string("Tile ") + d.key;
        if (d.anomalies & kAsteroid) kind += " \xC2\xB7 asteroid field";
        if (d.anomalies & kNebula) kind += " \xC2\xB7 nebula";
        if (d.anomalies & kSupernova) kind += " \xC2\xB7 supernova";
        if (d.anomalies & kRift) kind += " \xC2\xB7 gravity rift";
        if (sy.frontier) kind += " \xC2\xB7 frontier token";
        if (s == g.mecatol() && sy.custodians && !g.custodiansRemoved) kind += " \xC2\xB7 custodians token (6 influence)";
        drawText(c, FONT_XS, 14, topH() + 30, kind, theme::dim);
        // a short list of who is here, on the right
        int y = topH() + 8;
        for (int q = 0; q < g.numPlayers; ++q) {
            int ships = sy.space[size_t(q)].ships(), ground = 0;
            for (int16_t x : sy.planets) ground += g.planets[size_t(x)].units[size_t(q)].groundForces();
            if (!ships && !ground && !sy.hasToken(q)) continue;
            std::string t = playerName(g, q) + ": " + std::to_string(ships) + (ships == 1 ? " ship" : " ships");
            if (ground) t += ", " + std::to_string(ground) + " on planets";
            if (sy.hasToken(q)) t += ", token";
            drawTextAligned(c, FONT_XS, 400, y, 232, Align::Right, fitText(FONT_XS, t, 232), pcolours::readable(pcolor(g, q)));
            y += 13;
        }
        tileview::draw(c, g, s, Rect{20, topH() + 46, 600, hintY() - topH() - 50}, now);
        if (const fog::View* fv = session_->fogView(); fv && !fv->sees(s)) {  // (0.89.88) out of sight (over the tile's corner)
            const int seen = fv->lastSeen(s);
            const std::string t = seen < 0 ? "Fog of war: not seen yet" : fv->remembers(s) ? "Fog of war: as seen in round " + std::to_string(seen)
                                                                                              : "Fog of war: seen in round " + std::to_string(seen) + ", empty";
            drawTextShadow(c, FONT_XS, 14, topH() + 43, t, rgb(160, 190, 240));
        }
        // (0.91.25, GitHub #25) the tile's legendary planet ability cards: a tag in the corner, X reads the card
        const std::vector<int> legends = legendsIn(g, s);
        if (!legends.empty()) {
            int ty = hintY() - 26 - 18 * (int(legends.size()) - 1);
            for (int x : legends) {
                const PlanetState& ps = g.planets[size_t(x)];
                icons::draw(c, "legendary_complete", 12, ty - 2, 18);
                std::string t = std::string(legendaryName(ps.def)) + " (" + kPlanets[ps.def].name + ")";
                drawTextShadow(c, FONT_XS, 34, ty + 2, fitText(FONT_XS, t, 260), rgb(214, 180, 255));
                ty += 18;
            }
        }
        if (legendCard_ >= 0 && legendCard_ < int(legends.size())) {
            drawLegendCard(c, g, legends[size_t(legendCard_)], now);
            drawHintBar(c, {{"X", legends.size() > 1 ? "Next card" : "Put it away"}, {"B", "Back to the tile"}});
            return;
        }
        if (!legends.empty()) drawHintBar(c, {{"D-PAD", "Next tile"}, {"X", "Legendary card"}, {"B", "Back to the map"}});
        else drawHintBar(c, {{"D-PAD", "Next tile"}, {"B", "Back to the map"}});
    }

    // (0.91.25, GitHub #25) the planets of system s with a legendary planet ability card (their own text), in tile order
    static std::vector<int> legendsIn(const Game& g, int s) {
        std::vector<int> out;
        if (s < 0 || s >= int(g.systems.size())) return out;
        for (int16_t x : g.systems[size_t(s)].planets) {
            const PlanetState& ps = g.planets[size_t(x)];
            if (ps.destroyed) continue;
            const char* n = legendaryName(ps.def);
            const char* t = legendaryText(ps.def);
            if (n && *n && t && *t) out.push_back(int(x));
        }
        return out;
    }

    // a legendary planet ability card, large, over the tile: whoever controls the planet has it (ready / exhausted)
    void drawLegendCard(Canvas& c, const Game& g, int x, uint32_t now) {
        (void)now;
        const PlanetState& ps = g.planets[size_t(x)];
        const uint32_t frame = rgb(196, 150, 255);
        const int w = 400, px = (640 - w) / 2;
        const std::vector<std::string> lines = wrapText(FONT_SM, legendaryText(ps.def), w - 44);
        const int h = 108 + int(lines.size()) * 17;
        const int py = topH() + 46 + std::max(0, (hintY() - topH() - 50 - h) / 2);
        c.fillRect(0, topH(), 640, hintY() - topH(), rgb(0, 0, 0), 120);
        c.fillRoundRect(px, py, w, h, 12, rgb(18, 14, 30), 248);
        c.frameRoundRect(px, py, w, h, 12, frame, 2);
        c.frameRoundRect(px + 5, py + 5, w - 10, h - 10, 9, rgb(90, 66, 130), 1);
        if (!icons::draw(c, "legendary_complete", px + w - 58, py + 12, 42)) c.ring(float(px + w - 37), float(py + 33), 18.f, 2.f, frame);
        drawText(c, FONT_LG, px + 22, py + 16, fitText(FONT_LG, legendaryName(ps.def), w - 96), theme::text);
        drawText(c, FONT_XS, px + 22, py + 44, std::string("Legendary planet ability card \xC2\xB7 ") + kPlanets[ps.def].name, frame);
        int y = py + 66;
        for (const std::string& l : lines) {
            drawText(c, FONT_SM, px + 22, y, l, theme::text);
            y += 17;
        }
        std::string who;
        uint32_t wc = theme::dim;
        if (ps.owner >= 0 && ps.owner < g.numPlayers) {
            who = playerName(g, ps.owner) + " controls " + kPlanets[ps.def].name + " and has this card" + (ps.abilityExhausted ? " (exhausted)." : " (ready).");
            wc = pcolours::readable(pcolor(g, ps.owner));
        } else
            who = "Nobody controls " + std::string(kPlanets[ps.def].name) + " yet: whoever gains it gains this card.";
        drawText(c, FONT_XS, px + 22, py + h - 26, fitText(FONT_XS, who, w - 44), wc);
    }

    // Hot-seat: covers the screen (hidden cards, secrets) until the next person takes the device.
    void drawPassScreen(Canvas& c, const Game& g, int q) {
        c.fillRect(0, 0, 640, 480, rgb(4, 6, 12), 245);
        const uint32_t pc = pcolor(g, q);
        Rect r{120, 120, 400, 200};
        c.fillRoundRect(r.x, r.y, r.w, r.h, 14, rgb(14, 18, 30));
        c.frameRoundRect(r.x, r.y, r.w, r.h, 14, pc, 3);
        c.fillCircle(float(r.x + r.w / 2), float(r.y + 58), 34.f, rgb(10, 14, 26));
        c.ring(float(r.x + r.w / 2), float(r.y + 58), 34.f, 3.f, pc);
        drawFactionIcon(c, g.players[size_t(q)].faction, r.x + r.w / 2 - 26, r.y + 32, 52);
        drawTextAligned(c, FONT_LG, r.x, r.y + 104, r.w, Align::Center, "Pass to " + playerName(g, q), pc);
        drawTextAligned(c, FONT_SM, r.x, r.y + 140, r.w, Align::Center, "Their turn to decide. Hand them the device,", theme::text);
        drawTextAligned(c, FONT_SM, r.x, r.y + 158, r.w, Align::Center, keyText("then press A."), theme::text);
        drawHintBar(c, {{"A", "I'm " + playerName(g, q)}});
    }

private:
    enum class Overlay { None, Menu, Players, Objectives, Log, GameOver, Chat, Recap, Replay, Summary, Lessons, Rules, Saves };  // (0.91.37: Recap ..
                                                                                                              // Summary; 0.91.45: Lessons)

    void browseMap(const Input& in, uint32_t now) {
        const Game& g = session_->game();
        bool moved = false;
        if (in.pressed(Btn::Up)) moved |= map_.moveCursor(g, 0);
        if (in.pressed(Btn::Right)) moved |= map_.moveCursor(g, 1);
        if (in.pressed(Btn::Down)) moved |= map_.moveCursor(g, 2);
        if (in.pressed(Btn::Left)) moved |= map_.moveCursor(g, 3);
        if (moved) lastCursorMove_ = now;
        if (int z = in.zoom()) map_.setZoom(map_.zoom() + z, true);  // L1 / R1, mouse wheel (0.91.8: gliding)
    }

    // the expanded tile's keys
    void updateExpanded(const Input& in, uint32_t now) {
        const Game& g = session_->game();
        // (0.91.25, GitHub #25: "Not possible to view what a legendary planet's action card does before a player has taken the
        // planet") X shows the tile's legendary planet ability card (again: the next one, then none); B / A put it away first
        const std::vector<int> legends = legendsIn(g, expanded_);
        if (legendCard_ >= int(legends.size())) legendCard_ = -1;
        if (in.pressed(Btn::X) && !legends.empty()) {
            legendCard_ = legendCard_ + 1 < int(legends.size()) ? legendCard_ + 1 : -1;
            return;
        }
        if (legendCard_ >= 0) {
            if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::R2)) legendCard_ = -1;
            return;
        }
        const int was = expanded_;
        browseMap(in, now);
        if (map_.cursor() < MapView::kInfoBase || map_.cursor() >= MapView::kDecorBase) expanded_ = map_.cursor();
        else map_.setCursor(g, expanded_);  // the tile view skips the info tiles
        if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::R2)) expanded_ = -1;
        if (expanded_ != was) legendCard_ = -1;
    }

    // The camera and the mouse on the map (0.27.0, owner: Hearts of Iron / Total War style):
    // WASD and a right-button drag move the camera, the wheel zooms smoothly around the
    // mouse, pointing at a tile puts the cursor there without moving the camera.
    void mouseMap(const Input& in, uint32_t now) {
        // (0.91.0: while a screen laid out for 480 units is shown the mouse isn't in the map's units - it leaves the map alone)
        const bool mouseOk = !legacyShown_;
        const Game& g = session_->game();
        const Mouse& m = in.mouse();
        const float dt = lastMouseTick_ ? float(std::min<uint32_t>(60u, now - lastMouseTick_)) / 1000.f : 0.016f;
        lastMouseTick_ = now;
        const bool look = !cardOnStage();  // (a card has the screen: the mouse and the camera keys leave the map alone)
        if (look && (in.panX() != 0.f || in.panY() != 0.f)) map_.pan(g, -in.panX() * 560.f * dt, -in.panY() * 560.f * dt);
        if (look && mouseOk && m.dragging && (m.dragX != 0.f || m.dragY != 0.f)) map_.pan(g, m.dragX, m.dragY);
        // (0.61.2) not through a panel, row or button drawn over the map
        const bool overMap = look && mouseOk && m.active && m.x >= 0.f && m.x < float(mapW()) && m.y >= float(topH()) && m.y < float(hintY()) && !hits::overUi(m.x, m.y);
        if (m.wheel != 0.f && overMap && !wheelScrolls(m.x, m.y)) map_.zoomBy(g, m.wheel, m.x, m.y);
        // pointing only inside the viewport: tiles under the see-through panel / feed would move the camera (0.28.0)
        const Rect vp = map_.viewport();
        const bool inView = m.x >= float(vp.x) && m.x < float(vp.x + vp.w) && m.y >= float(vp.y) && m.y < float(vp.y + vp.h);
        if (m.moved && overMap && inView && !m.dragging && !(ui_ && ui_->fullScreen())) {  // (0.61.2: not under a full-screen question)
            int what = -1;
            if (g.draft.active) what = -1;  // the draft screen points at its own spaces
            else what = map_.hitTest(g, m.x, m.y);
            if (what >= 0 && what != map_.cursor()) {
                map_.pointAt(g, what);
                lastCursorMove_ = now;
            }
        }
        if (pcHud() && g.draft.active != draftView_) {  // (the galaxy setup: the whole galaxy, as big as it goes)
            draftView_ = g.draft.active;
            if (draftView_) {
                map_.fitDraft(g, galaxyDraftArea());
            } else {
                map_.endDraftView(draftZoom_);
                if (session_->seat() >= 0 && g.players[size_t(session_->seat())].homeSystem >= 0) map_.setCursor(g, g.players[size_t(session_->seat())].homeSystem);
            }
        }
        map_.tick(g, now);
    }

    // (0.88.2) a player's faction sheet: the faction overview on PC builds (owner: Windows and Steam Deck only), the old sheet on the Miyoo
    static std::unique_ptr<InfoScreen> factionScreen(const Game& g, int viewer, int start) {
        if (factable::available()) return factable::make(g, viewer, start);
        return makeFactionSheet(g, viewer, start);
    }

    // A in the map view: the tile under the cursor, large; on a faction's info tiles, its faction sheet.
    void openAtCursor(const Game& g) {
        if (const int q = map_.playPlayer(); q >= 0 && q < g.numPlayers && !playarea::of(g, q, session_->seat()).empty()) {
            info_ = makePlayAreaScreen(g, session_->seat(), q);  // the play area: its cards large (0.43.4)
            return;
        }
        const int p = map_.infoPlayer();
        if (p >= 0 && p < g.numPlayers) {
            info_ = factionScreen(g, session_->seat(), p);
            return;
        }
        if (map_.cursor() >= 0 && map_.cursor() < int(g.systems.size())) expanded_ = map_.cursor();
        if (map_.decorAt(g, map_.cursor())) expanded_ = map_.cursor();  // the Thunder's Edge placeholders
        legendCard_ = -1;
    }

    void follow(int sys, uint32_t now) {
        if (sys < 0) return;
        if (lastCursorMove_ != 0 && int32_t(now - lastCursorMove_) < 3000) return;  // the player is looking around
        map_.setCursor(session_->game(), sys);
    }

    void toast(const std::string& text, uint32_t now, uint32_t color) {
        toast_ = text;
        toastColor_ = color;
        toastStart_ = now;
        toastUntil_ = now + 2600;
    }

    // ------------------------------------------------------------- presenting events
    void banner(const std::string& title, const std::string& sub, uint32_t color, uint32_t now, uint32_t ms, bool big) {
        if (ms == 0) return;
        centre_.title = title;
        centre_.sub = sub;
        centre_.color = color;
        centre_.start = now;
        centre_.until = now + ms;
        centre_.big = big;
        centre_.faction = -1;
        centre_.slide = 0;
        centre_.caption.clear();
    }
    // A turn banner with the faction's label (drawn: cards::factionLabel).
    void turnBanner(const Game& g, int p, const std::string& title, const std::string& caption, uint32_t color, uint32_t now,
                    uint32_t ms, bool big, int slide) {
        banner(title, "", color, now, ms, big);
        if (ms == 0 || p < 0 || p >= g.numPlayers) return;
        const int f = g.players[p].faction;
        if (f < 0) return;
        centre_.faction = f;
        centre_.labelColour = pcolours::readable(pcolor(g, p));
        centre_.slide = slide;
        centre_.caption = caption;
    }

    void cardBanner(int kind, int card, int player, const std::string& title, const std::string& sub, uint32_t now,
                    uint32_t ms) {
        if (ms == 0) return;
        card_.kind = kind;
        card_.card = card;
        card_.player = player;
        card_.title = title;
        card_.sub = sub;
        card_.text.clear();
        card_.other = -1;
        card_.start = now;
        card_.until = now + ms;
        card_.speaker = -1;
        card_.line.clear();
        card_.reply.clear();
        card_.laid = false;
        card_.said1 = card_.said2 = false;
        card_.sp = speech::Speech();
        card_.sp2 = speech::Speech();
    }

    std::string nextPlayerName() const {
        const Game& g = session_->game();
        if (g.phase != Phase::Action || g.activePlayer < 0) return "";
        std::vector<int> order = initiativeOrder(g);
        auto it = std::find(order.begin(), order.end(), int(g.activePlayer));
        if (it == order.end()) return "";
        size_t i = size_t(it - order.begin());
        for (size_t k = 1; k <= order.size(); ++k) {
            int q = order[(i + k) % order.size()];
            if (q == g.activePlayer) break;
            if (!g.players[q].passed && !g.players[q].eliminated) return q == session_->human() ? "you" : playerName(g, q);
        }
        return "";
    }

    // 0.70.0 (owner 2026-11-19: "Go ahead and start it for version 0.70.0"): the moments that were silent get the sounds he
    // approved (audio/grim2.inc); the comms codec's sounds and the factions' voices play where their screens show them
    // (drawBetrayal, the deal card, ui/deal_ui.cpp). Under the Sounds volume; none while A hurries the game, a combat is
    // skipped or at Instant speed (present() isn't called then). `gap`: the same sound no sooner than that (ms).
    bool quietSounds() const { return session_->hurrying() || session_->skippingCombat(); }
    void sfx(audio::Sfx s, float gain, uint32_t now, uint32_t gap = 300) {
        if (s == audio::Sfx::Count || quietSounds()) return;
        uint32_t& last = lastSfx_[size_t(s)];
        if (last != 0 && now - last < gap) return;
        last = now ? now : 1;
        static const bool logIt = std::getenv("TI4_MAPSOUNDS") != nullptr;  // (test only) each one in ti4.log
        if (logIt) LOG("moment sound: %s", audio::sfxName(s));
        audio::play(s, gain);
    }
    audio::Sfx voiceOf(const Game& g, int p) const {
        return p >= 0 && p < g.numPlayers ? audio::voiceSound(g.players[size_t(p)].faction) : audio::Sfx::Count;
    }
    void momentSound(const Event& e, const Game& g, uint32_t now) {
        using audio::Sfx;
        switch (e.kind) {
            case EventKind::TurnStart:
                if (session_->isHumanSeat(e.player)) sfx(Sfx::TurnYours, 0.7f, now);
                break;
            case EventKind::Phase:  // "--- Round N ---": round 1 has the game-start sound
                if (e.text.rfind("--- Round ", 0) == 0 && std::atoi(e.text.c_str() + 10) >= 2) sfx(Sfx::RoundNew, 0.7f, now);
                break;
            case EventKind::StrategyPick: sfx(Sfx::StrategyPick, 0.6f, now); break;
            case EventKind::ActionCard: sfx(Sfx::ActionCard, 0.65f, now); break;
            case EventKind::Research: sfx(Sfx::TechResearch, 0.6f, now); break;
            case EventKind::ObjectiveScored:
                if (e.count >= 0) sfx(kObjectives[e.count].kind == 3 ? Sfx::ObjectiveSecret : Sfx::ObjectivePublic, 0.7f, now);
                break;
            case EventKind::Control:  // taken from another player (the engine says whom: Event::other)
                if (e.other >= 0 && e.other < g.numPlayers && e.other != e.player) sfx(Sfx::PlanetTaken, 0.65f, now, 1200);
                break;
            case EventKind::Agenda: sfx(Sfx::AgendaReveal, 0.65f, now); break;
            case EventKind::AgendaResult: sfx(Sfx::AgendaResult, 0.65f, now); break;
            case EventKind::Dice: sfx(Sfx::DiceRoll, 0.5f, now, 500); break;
            case EventKind::Relic: sfx(Sfx::RelicGained, 0.65f, now); break;
            case EventKind::Leader:  // a hero unleashed: a warning to everyone
                if (e.card >= 0 && kLeaders[e.card].type == kHero && e.label.find("unlocked") == std::string::npos) sfx(Sfx::HeroWarning, 0.7f, now);
                break;
            case EventKind::Betrayal: sfx(e.card == int(Betrayal::Kingslay) ? Sfx::Kingslay : Sfx::BetrayalSting, 0.75f, now); break;
            case EventKind::Deal: {
                if (e.card == kDealBroken) {  // the red codec's alarm
                    sfx(Sfx::CodecAlert, 0.7f, now);
                    break;
                }
                const bool yielded = e.card == kDealMade && e.text.find("If not, ") != std::string::npos;
                // a person who has just answered in the codec heard that already; an offer to a person rings in its own screen
                const int answered = e.card == kDealMade ? e.other : e.player;
                if ((e.card == kDealMade || e.card == kDealDeclined) && !yielded && session_->isHumanSeat(answered)) break;
                if (e.card == kDealOffered && session_->isHumanSeat(e.other)) break;
                // a computer player speaks on the card (its voice comes in at 250 ms): the sting stays under it
                const int spk = e.card == kDealMade ? e.other : e.player;
                const bool talks = spk >= 0 && spk < g.numPlayers && !g.players[size_t(spk)].human;
                const float k = talks ? 0.6f : 1.f;
                switch (e.card) {
                    case kDealOffered: sfx(Sfx::CodecOpen, 0.55f, now); break;  // (the ringing call is for offers to you)
                    case kDealMade: sfx(Sfx::DealMade, 0.65f * k, now); break;
                    case kDealDeclined: sfx(Sfx::DealRefused, 0.65f * k, now); break;
                    case kDealCountered: sfx(Sfx::CodecCounter, 0.6f * k, now); break;
                    case kDealFailed: sfx(Sfx::CodecClose, 0.6f, now); break;
                    default: break;
                }
                break;
            }
            default: break;
        }
    }

    // 0.69.0 (owner 2026-11-19: "Go ahead and add these"): the map sounds - the siren as a system with another player's
    // units is activated, a landing on another player's planet, each faction's sound as its ships move. Not at Instant
    // speed (present() isn't called), not while A hurries the game or a combat is skipped; at Fast a sound only when the
    // last began 0.9 s before (Normal / Slow: 0.25 s), so they don't pile up. Panned by where the system is on the board.
    void mapSound(audio::Sfx s, int sys, float gain, uint32_t now) {
        if (!mapSounds_ || s == audio::Sfx::Count || session_->hurrying() || session_->skippingCombat()) return;
        const uint32_t gap = speed_ >= 2 ? 900 : 250;
        if (lastMapSound_ != 0 && now - lastMapSound_ < gap) return;
        float pan = 0.f;
        const Game& g = session_->game();
        if (sys >= 0 && size_t(sys) < g.systems.size() && !g.systems[size_t(sys)].offBoard) {
            float x = 0.f, y = 0.f;
            hexToPixel(g.systems[size_t(sys)].pos, 1.f, x, y);
            pan = std::max(-1.f, std::min(1.f, x / 6.f)) * 0.45f;
        }
        static const bool logIt = std::getenv("TI4_MAPSOUNDS") != nullptr;  // (test only) each map sound in ti4.log
        if (logIt) LOG("map sound: %s (system %d, pan %.2f)", audio::sfxName(s), sys, double(pan));
        audio::play(s, gain, pan);
        lastMapSound_ = now ? now : 1;
    }

    void present(const Event& e, uint32_t now) {
        const Game& g = session_->game();
        lessonsForEvent(g, e);  // (0.91.45) the tutorial's lessons
        if (tutorial_ && !handoverSeen_ && e.kind == EventKind::Phase && e.text == "--- Round 4 ---") {  // (0.91.47) the hand-over
            handoverSeen_ = true;
            handoverDue_ = true;
        }
        // (0.91.37) your turn: "Since your last turn" opens a moment after the "Your turn" banner (one person playing offline) -
        // (0.91.47) when the setting says so at every turn (2, 3), or the first time after continuing a game
        if (e.kind == EventKind::TurnStart && e.player >= 0 && e.player == session_->human() && recapAvailable() &&
            (recapMode_ >= 2 || recapOnContinue_)) {
            recapDue_ = now + (session_->speed() == 3 ? 250 : 1500);
            recapAnswers_ = session_->engine().answerCount();
        }
        logx::crumb("showing event %d (player %d, system %d, card %d): %.100s", int(e.kind), e.player, e.system, e.card, e.text.c_str());
        // 0.30.0: an event held for A is shown even when it has no time of its own (your drawn action
        // cards, public objectives scored) - before, it was skipped and the watchdog let it go unseen
        const uint32_t d = session_->holding() ? std::max<uint32_t>(session_->durationOf(e), 1500) : session_->durationOf(e);
        // (0.70.0) the moment's sound - also for the events with no time of their own (a public objective scored, timed cards)
        if (session_->speed() != 3) momentSound(e, g, now);
        if (d == 0) return;  // "Instant" speed: no announcements
        const uint32_t fx = d * 13 / 10;
        const int me = session_->human();
        const uint32_t pc = pcolor(g, e.player);
        switch (e.kind) {
            case EventKind::TurnStart:
                if (e.player == me) turnBanner(g, e.player, "Your turn", "YOUR TURN", theme::cyan, now, std::max<uint32_t>(fx, 1100), true, 1);
                else turnBanner(g, e.player, playerName(g, e.player) + "'s turn", "TURN BEGINS", pc, now, fx, false, 1);
                break;
            case EventKind::TurnEnd: {
                bool passed = e.text.find("passes") != std::string::npos;
                std::string who = e.player == me ? "You" : playerName(g, e.player);
                std::string t = who + (passed ? (e.player == me ? " pass" : " passes") : (e.player == me ? " end your turn" : " ends turn"));
                turnBanner(g, e.player, t, passed ? (e.player == me ? "YOU PASS" : "PASSES") : "TURN ENDS", pc, now, fx, false, 2);
                break;
            }
            case EventKind::RoundEnd: banner(e.text, "", theme::gold, now, fx, true); break;
            case EventKind::Phase: {
                std::string t = e.text, sub;
                if (t.rfind("--- ", 0) == 0) t = t.substr(4, t.size() > 8 ? t.size() - 8 : 0);
                if (t.rfind("New public objective: ", 0) == 0) {
                    sub = t.substr(22);
                    size_t dash = sub.find(" - ");
                    if (dash != std::string::npos) sub = sub.substr(0, dash);
                    t = "New public objective";
                }
                if (t.size() > 70) {
                    sub = t;
                    t = "";
                }
                banner(t, sub, theme::gold, now, fx, t.size() < 24 && sub.empty());
                break;
            }
            case EventKind::StrategyPick:
                cardBanner(0, e.card, e.player, strategyName(e.card), e.player == me ? "You take it" : playerName(g, e.player) + " takes it",
                           now, fx);
                break;
            case EventKind::ActionChosen:
                if (e.card >= 0 && e.card < kStrategyCards)
                    cardBanner(0, e.card, e.player, strategyName(e.card),
                               (e.player == me ? std::string("You play") : playerName(g, e.player) + " plays") + " it", now, fx);
                break;
            case EventKind::Activate:
                cardBanner(1, -1, e.player, "Tactical action", "activates " + systemName(g, e.system), now, fx);
                if (e.hostile) mapSound(audio::Sfx::Siren, e.system, 0.7f, now);  // (0.69.0) the air-raid siren
                map_.flash(e.system, e.hostile ? rgb(255, 40, 40) : pc, now, e.hostile ? std::max<uint32_t>(fx, 2000) : fx,
                           e.hostile);
                follow(e.system, now);
                break;
            case EventKind::Move:
                // (0.91.7, Step 4) the fleets fly there along their routes (an arrow for a move without them)
                if (!e.flights.empty())
                    for (const Event::Flight& fl : e.flights) map_.fly(g, e.player >= 0 ? e.player : kNeutral, fl.from, fl.to, fl.via, fl.units, now, d * 85 / 100);
                else
                    for (int16_t f : e.from) map_.arrow(f, e.system, pc, now, fx);
                if (e.player >= 0 && e.player < int(g.players.size()))  // (0.69.0) the faction's own sound on the move
                    mapSound(audio::moveSound(g.players[size_t(e.player)].faction), e.system, 0.6f, now);
                map_.flash(e.system, pc, now, fx);
                follow(e.system, now);
                break;
            case EventKind::Land:
                // (0.69.0, owner: boots when only infantry land, drop pods when mechs do) an invasion of another player's
                // planet: defended -> drop pods (mechs among them) or boots; nobody defending it -> the landing burn.
                // One sound per invasion of a system (a landing on several planets is one event each).
                if (e.hostile && !(e.system == lastLandSys_ && e.player == lastLandPlayer_ && now - lastLandAt_ < 3000)) {
                    const bool mechs = e.unit == int8_t(UnitType::Mech);
                    mapSound(e.count > 0 ? (mechs ? audio::Sfx::LandPods : audio::Sfx::LandBoots) : audio::Sfx::LandBurn, e.system, 0.7f,
                             now);
                    lastLandSys_ = e.system, lastLandPlayer_ = e.player, lastLandAt_ = now;
                }
                map_.flash(e.system, pc, now, fx);
                break;
            case EventKind::Control: map_.flash(e.system, pc, now, fx); break;
            case EventKind::ObjectiveScored:  // an objective scored, shown large until A (owner, 0.16.0; publics 0.28.0)
                if (session_->holding() && e.count >= 0)
                    cardBanner(12, e.count, e.player, kObjectives[e.count].name,
                               e.player == me ? std::string("You score it") : playerName(g, e.player) + " scores it", now, fx);
                break;
            case EventKind::CardDrawn:  // 0.29.0: your new action card, large (only the drawer's own); 0.89.x: a new secret objective too
                if (session_->holding() && e.count >= 0) {
                    if (e.card == 1) cardBanner(19, e.count, e.player, kObjectives[e.count].name, "New in your hand", now, fx);
                    else cardBanner(17, e.count, e.player, kActionCards[e.count].name, "New in your hand", now, fx);
                }
                break;
            case EventKind::ObjectiveRevealed:  // 0.29.0: a new public objective, large
                if (session_->holding() && e.count >= 0) cardBanner(18, e.count, -1, kObjectives[e.count].name, "Revealed", now, fx);
                break;
            case EventKind::MonumentPlaced:  // (0.82.0 Monuments+) the monument's card, large (held per the "Cards" setting)
                {
                std::string line = e.label;  // (your own: "You placed your monument on ...")
                const size_t k = line.find(" placed their monument");
                if (e.player == me && k != std::string::npos) line = "You placed your monument" + line.substr(k + 22);
                cardBanner(30, e.count, e.player, playerName(g, e.player), line, now, std::max<uint32_t>(fx, 2600));
            }
                audio::play(audio::Sfx::Thud, 0.8f);
                break;
            case EventKind::RelicUsed:
                cardBanner(session_->holding() ? 13 : 5, e.card, e.player, kRelics[e.card].name,
                           (e.player == me ? std::string("You ") : playerName(g, e.player) + " ") + e.label + " it", now,
                           std::max<uint32_t>(fx, 1800));
                break;
            case EventKind::ComponentUsed: {
                const size_t nl = e.label.find('\n');
                std::string name = e.label.substr(0, nl);
                for (const char* pre : {"Relic fragments: ", "Technology: ", "Faction: "})
                    if (name.compare(0, std::strlen(pre), pre) == 0) name = name.substr(std::strlen(pre));
                cardBanner(session_->holding() ? 15 : 7, -1, e.player, name,
                           e.player == me ? std::string("You use it") : playerName(g, e.player) + " uses it", now, std::max<uint32_t>(fx, 1800));
                card_.text = nl == std::string::npos ? std::string() : e.label.substr(nl + 1);
                break;
            }
            case EventKind::TilePlaced:  // galaxy setup: the new tile lights up in the player's colour
                audio::play(audio::Sfx::Thud, 0.9f);  // 0.28.0 (owner): a thud as it lands
                map_.flash(e.system, pc, now, fx * 2);
                follow(e.system, now);
                break;
            case EventKind::Produce:
                map_.flash(e.system, theme::green, now, fx);
                follow(e.system, now);
                break;
            case EventKind::Secondary:
                cardBanner(0, e.card, e.player, strategyName(e.card),
                           (e.player == me ? std::string("You follow") : playerName(g, e.player) + " follows"), now, fx);
                break;
            case EventKind::Research: {
                std::string tech = e.text;
                size_t k = tech.find(" researches ");
                if (k != std::string::npos) tech = tech.substr(k + 12);
                else if ((k = tech.find(" gains ")) != std::string::npos) tech = tech.substr(k + 7);
                if (!tech.empty() && tech.back() == '.') tech.pop_back();
                int techId = -1;
                for (int t = 0; t < kTechCount; ++t)
                    if (tech == kTechs[t].name) techId = t;
                cardBanner(2, techId, e.player, tech, e.player == me ? "You research it" : playerName(g, e.player) + " researches",
                           now, fx);
                break;
            }
            case EventKind::CombatStart: {
                // (draft) the same fight announced again (Kuuasi re-announces a space combat round) is not a new fight
                const bool sameFight = combat_.open && !combat_.ended && combat_.sys == e.system && combat_.pa == e.player &&
                                       combat_.pb == e.other && combat_.space == e.space;
                combat_ = Combat();
                combat_.open = true;
                combat_.space = e.space;
                combat_.sys = e.system;
                combat_.planet = e.planet;
                combat_.pa = e.player;
                combat_.pb = e.other;
                combat_.a = e.a;
                combat_.b = e.b;
                combat_.title = e.space ? "Space combat" : "Ground combat";
                combat_.where = e.space ? systemName(g, e.system) : std::string(kPlanets[g.planets[e.planet].def].name);
                battle_.clear();
                ground_.clear();
                if (e.space) battle_.start(g, e.system, e.player, e.other, e.a, e.b, now, session_->speedFactor());
                else if (e.planet >= 0) ground_.start(g, e.system, e.planet, e.player, e.other, e.a, e.b, now, session_->speedFactor());
                // 0.71.0 combat reactions (owner 2026-11-19): the two sides' portraits outside the battle hex, the attacker's
                // words, then the defender's; no waiting - they talk as the fight starts; one fight in three
                if (talk_.active(now) && (talkPa_ != e.player || talkPb_ != e.other)) talk_.clear();
                if (!sameFight && talkOn() && speed_ != 3 && !session_->skippingCombat() && e.player >= 0 && e.player < g.numPlayers &&
                    e.other >= 0 && e.other < g.numPlayers && talkFights_++ % talkEvery() == 0) {
                    combattalk::Side sa, sb;
                    sa.faction = g.players[size_t(e.player)].faction;
                    sb.faction = g.players[size_t(e.other)].faction;
                    sa.col = pcolor(g, e.player);
                    sb.col = pcolor(g, e.other);
                    sa.name = upperName(g, e.player);
                    sb.name = upperName(g, e.other);
                    sa.tag = std::string(e.space ? "ATTACKER" : "INVADER") + (session_->isHumanSeat(e.player) ? " (YOU)" : "");
                    sb.tag = std::string("DEFENDER") + (session_->isHumanSeat(e.other) ? " (YOU)" : "");
                    const uint32_t seed = speech::seedOf(g.seed, uint32_t(g.round) * 977U + uint32_t(e.system), uint32_t(e.player) * 16U + uint32_t(e.other),
                                                         talkFights_);
                    sa.line = combattalk::chooseLine(g, e.player, e.other, true, e.space, e.system, e.text, seed, talkMem_);
                    sb.line = combattalk::chooseLine(g, e.other, e.player, false, e.space, e.system, e.text, seed >> 5, talkMem_);
                    talk_.start(sa, sb, now, seed);
                    if (std::getenv("TI4_TALKLOG"))
                        std::fprintf(stderr, "combattalk %s r%d sys %d%s%s%s\n  %s: %s\n  %s: %s\n", e.space ? "space" : "ground", g.round, e.system,
                                     e.system == g.mecatol() ? " MECATOL" : "", g.systems[size_t(e.system)].home == e.other ? " HOME" : "",
                                     combattalk::foughtBefore(g, e.player, e.other, e.text) ? " REMATCH" : "", sa.name.c_str(), sa.line.c_str(),
                                     sb.name.c_str(), sb.line.c_str());
                    talkSys_ = e.system;
                    talkPa_ = e.player;
                    talkPb_ = e.other;
                }
                map_.flash(e.system, rgb(255, 40, 40), now, fx, true);
                follow(e.system, now);
                break;
            }
            case EventKind::Dice: {
                if (!combat_.open || combat_.ended) {
                    combat_ = Combat();
                    combat_.open = true;
                    combat_.fireOnly = true;
                    combat_.sys = e.system;
                    // "Space cannon at Sol" -> title "Space cannon", where "Sol's ships in <system>"
                    std::string l = e.label, target;
                    for (const char* cut : {" (", " at ", " of "}) {
                        size_t sp = l.find(cut);
                        if (sp == std::string::npos) continue;
                        if (std::strcmp(cut, " (") != 0) target = l.substr(sp + std::strlen(cut));
                        l = l.substr(0, sp);
                    }
                    combat_.title = l;
                    combat_.where = (target.empty() ? "" : target + " \xC2\xB7 ") + systemName(g, e.system);
                    combat_.ended = true;
                }
                Roll r;
                r.player = e.player;
                r.label = e.label;
                r.dice = e.dice;
                r.need = e.need;
                r.hits = e.hits;
                r.time = now;
                combat_.rolls.push_back(r);
                if (combat_.rolls.size() > 4) combat_.rolls.erase(combat_.rolls.begin());
                if (battle_.active() && e.system == battle_.system() && !combat_.fireOnly) battle_.roll(e.player, e.dice, e.need, e.hits, now, d);
                if (ground_.active() && e.system == combat_.sys && !combat_.fireOnly) ground_.roll(e.player, e.dice, e.need, e.hits, now, d);
                if (combat_.fireOnly) combat_.closeAt = now + d + 1800;
                break;
            }
            case EventKind::Damaged:
            case EventKind::Destroyed: {
                map_.flash(e.system, rgb(255, 60, 40), now, fx);
                if (combat_.open && !combat_.fireOnly && e.system == combat_.sys && e.unit >= 0 &&
                    (combat_.space ? e.planet < 0 : e.planet == combat_.planet)) {
                    Force* f = e.player == combat_.pa ? &combat_.a : e.player == combat_.pb ? &combat_.b : nullptr;
                    if (battle_.active() && combat_.space) {
                        if (e.kind == EventKind::Damaged) battle_.damaged(e.player, UnitType(e.unit), e.count, now);
                        else battle_.destroyed(e.player, UnitType(e.unit), e.count, now);
                    }
                    if (ground_.active() && !combat_.space) {
                        if (e.kind == EventKind::Damaged) ground_.damaged(e.player, UnitType(e.unit), e.count, now);
                        else ground_.destroyed(e.player, UnitType(e.unit), e.count, now);
                    }
                    if (f) {
                        if (e.kind == EventKind::Damaged) f->dmg[e.unit] = uint8_t(f->dmg[e.unit] + e.count);
                        else f->remove(UnitType(e.unit), e.count, true);
                        if (e.kind == EventKind::Destroyed) combat_.losses.push_back({e.player, e.unit, e.count, now});
                    }
                    combat_.lastLoss = e.text;
                }
                break;
            }
            case EventKind::CombatEnd:
                if (combat_.open) {
                    combat_.ended = true;
                    combat_.winner = e.player;
                    combat_.result = e.text;
                    combat_.closeAt = now + d + 1500;
                    const std::string won = e.player >= 0 ? (e.player == me ? std::string("You win!") : playerName(g, e.player) + " wins")
                                                          : std::string("No winner");
                    battle_.end(e.player, won, now);
                    ground_.end(e.player, won, now);
                }
                break;
            case EventKind::Retreat:
                if (!e.flights.empty())  // (0.91.7) the survivors fly off
                    for (const Event::Flight& fl : e.flights) map_.fly(g, e.player, fl.from, fl.to, fl.via, fl.units, now, d * 85 / 100);
                else if (!e.from.empty())
                    map_.arrow(e.system, e.from[0], pc, now, fx);
                if (combat_.open) combat_.lastLoss = e.text;
                if (battle_.involves(e.player)) battle_.retreat(e.player, now);
                break;
            case EventKind::Score:
                banner(e.player == me ? "You score!" : playerName(g, e.player) + " scores", e.text, theme::gold, now, fx, false);
                break;
            case EventKind::Eliminated: banner(e.text, "", theme::red, now, fx, false); break;
            case EventKind::Warning: toast(e.text, now, rgb(255, 200, 120)); break;
            case EventKind::ActionCard:
                cardBanner(3, e.card, e.player, kActionCards[e.card].name,
                           e.player == me ? "You play it" : playerName(g, e.player) + " plays it", now, std::max<uint32_t>(fx, 1200));
                break;
            case EventKind::Agenda:
                agendaResult_.clear();
                if (session_->holding()) {  // shown large until A (owner, 0.16.0)
                    cardBanner(8, e.card, -1, kAgendas[e.card].name, "Agenda phase: up for a vote", now, std::max<uint32_t>(fx, 2500));
                    break;
                }
                banner(std::string("Agenda: ") + kAgendas[e.card].name, kAgendas[e.card].law ? "A law - it stays in play if passed" : "A directive - a one-time effect",
                       rgb(130, 170, 255), now, fx, false);
                break;
            case EventKind::Vote: break;
            case EventKind::AgendaResult:
                agendaResult_ = e.text;
                agendaResultUntil_ = now + fx + 2500;
                if (session_->holding()) {  // the ruling, until A (owner, 0.16.0)
                    const size_t k = e.text.find(": ");
                    cardBanner(14, e.card, e.player, kAgendas[e.card].name,
                               e.player >= 0 ? (e.player == me ? std::string("You are elected") : playerName(g, e.player) + " is elected") : "",
                               now, std::max<uint32_t>(fx, 2600));
                    card_.text = k == std::string::npos ? e.text : e.text.substr(k + 2);
                    break;
                }
                banner(kAgendas[e.card].name, e.text.substr(e.text.find(": ") + 2), rgb(130, 170, 255), now, fx, false);
                break;
            case EventKind::Explore: {
                std::string where = e.planet >= 0 ? std::string(kPlanets[g.planets[e.planet].def].name) : systemName(g, e.system);
                cardBanner(4, e.card, e.player, kExploreCards[e.card].name,
                           (e.player == me ? std::string("You explore ") : playerName(g, e.player) + " explores ") + where, now,
                           std::max<uint32_t>(fx, 1500));
                map_.flash(e.system, rgb(150, 200, 230), now, fx);
                follow(e.system, now);
                break;
            }
            case EventKind::Relic:
                cardBanner(5, e.card, e.player, kRelics[e.card].name,
                           e.player == me ? std::string("You gain it") : playerName(g, e.player) + " gains it", now,
                           std::max<uint32_t>(fx, 2000));
                break;
            case EventKind::Leader: {
                static const char* kType[3] = {"agent", "commander", "hero"};
                // (0.89.88) Twilight's Fall: the leader code is a genome's / paradigm's - its card, in its name
                if (tfOn(g)) {
                    const int gi = tfGenomeOfLeader(e.card), pi = tfParadigmOfLeader(e.card);
                    if (gi >= 0 || pi >= 0) {
                        const TfDeck d = gi >= 0 ? TfDeck::Genome : TfDeck::Paradigm;
                        const int x = gi >= 0 ? gi : pi;
                        std::string who = e.player == me ? std::string("Your ") : playerName(g, e.player) + "'s ";
                        cardBanner(session_->holding() ? 33 : 32, int(d) * 1000 + x, e.player, tfCardName(d, x),
                                   who + (gi >= 0 ? "genome is used" : "paradigm is used"), now, std::max<uint32_t>(fx, 1800));
                        break;
                    }
                }
                const LeaderDef& L = kLeaders[e.card];
                std::string who = e.player == me ? std::string("Your ") : playerName(g, e.player) + "'s ";
                bool unlock = e.label.find("unlocked") != std::string::npos;
                cardBanner(session_->holding() && !unlock ? 16 : 6, e.card, e.player, L.name,
                           who + kType[L.type] + (unlock ? " is unlocked" : " is used"), now, std::max<uint32_t>(fx, 1800));
                break;
            }
            case EventKind::AgendaPeek:
                cardBanner(8, e.card, e.player, kAgendas[e.card].name, e.label, now, std::max<uint32_t>(fx, 2500));
                break;
            case EventKind::Ability:
                if (e.label == "The Fracture") {  // (0.73.5, owner) the Fracture appears: the map ripples out from Styx
                    mapFx_ = MapMoment();
                    mapFx_.start = now ? now : 1u;
                    mapFx_.sys = e.system;
                    if (mapFx_.sys < 0 || mapFx_.sys >= int(g.systems.size()))  // (an event from before 0.73.5 has no system)
                        for (size_t q = 0; q < g.systems.size(); ++q)
                            if (!std::strcmp(kSystems[g.systems[q].def].key, "fracture4")) mapFx_.sys = int(q);
                    mapFx_.text = e.text;
                    card_.until = now;  // (the banner and the dice before it - the roll that woke it - make way: the map is the show)
                    if (combat_.open && combat_.fireOnly) combat_.open = false;
                    for (size_t q = 0; q < g.systems.size(); ++q)
                        if (g.systems[q].fracture) map_.flash(int(q), rgb(255, 50, 110), now, 3000);
                    break;
                }
                // (0.73.8, owner) the Firmament becomes the Obsidian: the space behind the map turns crimson as a galaxy screams,
                // the screams cut off as a distorted tear ripples out from their home, the words; then the crimson drains away
                if (e.label == "Puppets of the Blade" && e.text.find("cast off their mask") != std::string::npos) {
                    mapFx_ = MapMoment();
                    mapFx_.start = now ? now : 1u;
                    mapFx_.sys = e.system >= 0 && e.system < int(g.systems.size())
                                     ? int(e.system)
                                     : (e.player >= 0 && e.player < g.numPlayers ? int(g.players[size_t(e.player)].homeSystem) : -1);
                    mapFx_.rippleAt = audio::kGalaxyScreamsMs;  // (the screams cut off as it begins)
                    mapFx_.crimson = true;
                    mapFx_.tear = audio::Sfx::ObsidianTear;
                    mapFx_.text = e.text;
                    mapFx_.sub = "A trillion voices cried out across the stars - and then the galaxy fell silent.";
                    card_.until = now;
                    if (combat_.open && combat_.fireOnly) combat_.open = false;
                    audio::play(audio::Sfx::GalaxyScreams, 1.f);
                    break;
                }
                // (0.89.1) Twilight's Fall: a card you gain (or reveal) - large until A, as a new action card
                if (e.tfCard >= 0 && e.player == me && session_->holding()) {
                    const TfDeck d = TfDeck(e.tfCard / 1000);
                    cardBanner(31, e.tfCard, e.player, tfCardName(d, e.tfCard % 1000),
                               e.count == 1 ? std::string("You reveal it") : "New on your faction sheet", now, fx);
                    audio::play(audio::Sfx::Toggle, 0.6f);
                    break;
                }
                // (0.82.0, owner M18) a monument's bonus you get without a question: its card, large ("A: Continue")
                if (e.unit == int8_t(UnitType::Monument) && e.count > 0 && e.card >= 0 && e.card < kMonumentCount && e.player == me) {
                    const std::string what = e.count == 1 ? "you gain " + std::to_string(e.hits) + (e.hits == 1 ? " trade good" : " trade goods")
                                                          : "you cast " + std::to_string(e.hits) + (e.hits == 1 ? " more vote" : " more votes");
                    cardBanner(30, e.card, e.player, playerName(g, e.player), e.label + ": " + what, now, std::max<uint32_t>(fx, 2600));
                    if (e.system >= 0) map_.flash(e.system, pc, now, fx);
                    audio::play(audio::Sfx::Toggle, 0.6f);
                    break;
                }
                cardBanner(7, -1, e.player, e.label, e.player == me ? std::string("You use it") : playerName(g, e.player) + " uses it", now,
                           std::max<uint32_t>(fx, 1400));
                card_.text = e.text;
                if (e.system >= 0) map_.flash(e.system, pc, now, fx);
                break;
            case EventKind::Deal: {
                // 0.57.0: a promise broken to or by a person - the betrayal codec (waits for A like a betrayal);
                // 0.58.4 (owner, L4): between computer players too
                const bool mineBroken = e.card == kDealBroken && (session_->isHumanSeat(e.player) || session_->isHumanSeat(e.other));
                const bool brokenMine = e.card == kDealBroken && session_->speed() != 3;  // (Instant: the old banner)
                // (owner 2026-11-15) a demand paid under a threat ("If not, X attacks ..." in the terms): the one who
                // gave in speaks a grudging line, under "DEMAND PAID" (kHead 6)
                const bool yielded = e.card == kDealMade && e.text.find("If not, ") != std::string::npos;
                cardBanner(brokenMine ? 21 : 9, yielded ? 6 : e.card, e.player, "", "", now, std::max<uint32_t>(fx, brokenMine ? 4500 : 1500));
                card_.other = e.other;
                std::string t = e.text;
                size_t k = t.find(" make a deal. ");
                if (k != std::string::npos) t = t.substr(k + 14);
                else if ((k = t.find(": ")) != std::string::npos && e.card != kDealBroken) t = t.substr(k + 2);
                if (yielded && e.other >= 0 && e.other < g.numPlayers && e.player >= 0 && e.player < g.numPlayers)
                    t = playerName(g, e.other) + " gives in to " + playerName(g, e.player) + "'s demand. " + t;
                card_.text = t;
                // the comms strip (0.57.0): who speaks and what they say - display only, chosen by a hash
                int spk = -1, lis = -1;
                speech::Cat cat = speech::Cat::Offer;
                switch (e.card) {
                    case kDealOffered: spk = e.player, lis = e.other, cat = speech::Cat::Offer; break;
                    case kDealMade: spk = e.other, lis = e.player, cat = yielded ? speech::Cat::Yield : speech::Cat::Accept; break;  // (the one who said yes)
                    case kDealDeclined: spk = e.player, lis = e.other, cat = speech::Cat::Decline; break;
                    case kDealCountered: spk = e.player, lis = e.other, cat = speech::Cat::Counter; break;
                    case kDealBroken: spk = e.player, lis = e.other, cat = speech::Cat::Betray; break;
                    default: break;
                }
                card_.seed = speech::seedOf(e.text, uint32_t(g.round) * 131U + g.seed);
                if (spk >= 0 && spk < g.numPlayers && lis >= 0 && lis < g.numPlayers) {
                    if (brokenMine || !g.players[spk].human) {
                        card_.speaker = spk;
                        card_.line = speech::pick(g.players[spk].faction, g.players[lis].faction, cat, card_.seed);
                        // (0.91.55, deal memory) a decline or counter its memory decided: it says why
                        if ((e.card == kDealDeclined || e.card == kDealCountered) && !e.label.empty()) card_.line = e.label;
                    }
                    if (brokenMine) {
                        card_.reply = speech::pick(g.players[lis].faction, g.players[spk].faction, speech::Cat::Betrayed, card_.seed >> 3);
                        stretchForExchange();
                    }
                }
                // 0.58.4 (owner: "I can't read the bot text fast enough when it's talking to another player during
                // its action"): a bot's line on the deal card gets time to type out and be read, and the game waits
                if (!brokenMine && !card_.line.empty() && card_.kind == 9) {
                    const uint32_t chars = uint32_t(card_.line.size());
                    const float k = std::max(0.6f, session_->speedFactor());
                    const uint32_t need = 250U + chars * 1000U / 80U + uint32_t(float(1400U + chars * 22U) * k);
                    if (int32_t(card_.start + need - card_.until) > 0) card_.until = card_.start + need;
                    session_->extendShow(card_.until);
                }
                if (mineBroken && !brokenMine)
                    banner(e.player == me ? std::string("You break a promise") : playerName(g, e.player) + " breaks a promise to you",
                           e.text.substr(std::min(e.text.size(), e.text.find('(') == std::string::npos ? e.text.size() : e.text.find('('))),
                           theme::red, now, fx, false);
                break;
            }
            case EventKind::Reveal:
                cardBanner(10, -1, -1, "", "", now, std::max<uint32_t>(fx, 5000));
                break;
            case EventKind::Planetfall:  // 0.24.0: the custodians token is gone - the Council is summoned
                cardBanner(20, -1, e.player, "", "", now, std::max<uint32_t>(fx, 6500));
                break;
            case EventKind::WarSunAge:  // 0.73.0: the first war sun technology of the game - the War Sun scene
                cardBanner(22, -1, e.player, "", "", now, std::max<uint32_t>(fx, warsun::kLength));
                wsCues_ = 0;
                break;
            case EventKind::Betrayal: {
                cardBanner(11, e.card, e.player, e.label, "", now, std::max<uint32_t>(fx, 4500));
                card_.other = e.other;
                size_t k = e.text.find("! ");
                card_.text = k == std::string::npos ? e.text : e.text.substr(k + 2);
                if (e.player >= 0 && e.player < g.numPlayers && e.other >= 0 && e.other < g.numPlayers) {  // 0.57.0: the exchange
                    card_.seed = speech::seedOf(e.text, uint32_t(g.round) * 131U + g.seed);
                    card_.speaker = e.player;
                    card_.line = speech::pick(g.players[e.player].faction, g.players[e.other].faction, speech::Cat::Betray, card_.seed);
                    card_.reply = speech::pick(g.players[e.other].faction, g.players[e.player].faction, speech::Cat::Betrayed, card_.seed >> 3);
                    stretchForExchange();
                }
                if (e.system >= 0) map_.flash(e.system, theme::red, now, 2400, true);
                break;
            }
            case EventKind::Log: break;
            case EventKind::Note:  // 0.29.0: feed lines outside the game log
                if (e.system >= 0) map_.flash(e.system, pc, now, fx);
                break;
        }
    }

    // ------------------------------------------------------------- banners
    void drawCentreBanner(Canvas& c, uint32_t now) {
        if (centre_.until == 0 || int32_t(now - centre_.until) >= 0) return;
        int a = fadeAlpha(now, centre_.start, centre_.until);
        if (a <= 0) return;
        if (centre_.faction >= 0 && drawLabelBanner(c, now, a)) return;
        // the biggest font the title fits in (long titles wrap onto two lines)
        const FontData* tf = centre_.big ? &FONT_XL : &FONT_LG;
        if (textWidth(*tf, centre_.title) > mapW() - 24) tf = &FONT_LG;
        std::vector<std::string> titleLines;
        if (!centre_.title.empty()) {
            if (textWidth(*tf, centre_.title) > mapW() - 24) tf = &FONT_MDB;
            titleLines = wrapText(*tf, centre_.title, mapW() - 24);
            if (titleLines.size() > 2) titleLines.resize(2);
        }
        std::vector<std::string> subLines = wrapText(FONT_SM, centre_.sub, mapW() - 40);
        if (subLines.size() > 3) subLines.resize(3);
        int h = int(titleLines.size()) * (tf->lineHeight + 4) + (titleLines.empty() ? 0 : 2) + int(subLines.size()) * 16 + 18;
        int y = topH() + (hintY() - topH() - 64) / 2 - h / 2;
        c.fillRect(0, y, mapW(), h, rgb(4, 6, 14), a * 215 / 255);
        c.hline(0, mapW() - 1, y, centre_.color, a);
        c.hline(0, mapW() - 1, y + h - 1, centre_.color, a);
        // a light sweep across the band while it appears
        int age = int(now - centre_.start);
        if (age < 500) {
            int sx = age * (mapW() + 120) / 500 - 60;
            c.fillRect(std::max(0, sx - 30), y + 1, 60, h - 2, centre_.color, 40);
        }
        int ty = y + 9;
        for (const std::string& l : titleLines) {
            drawTextAligned(c, *tf, 0, ty, mapW(), Align::Center, l, centre_.color, a);
            ty += tf->lineHeight + 4;
        }
        if (!titleLines.empty()) ty += 2;
        for (const std::string& l : subLines) {
            drawTextAligned(c, FONT_SM, 0, ty, mapW(), Align::Center, l, theme::text, a);
            ty += 16;
        }
    }

    // Turn begins / ends: the faction's label slides in from the left (begins)
    // or out to the right (ends), with a caption in the player's colour.
    bool drawLabelBanner(Canvas& c, uint32_t now, int a) {
        struct {
            int w, h;
        } lab{300, 50}, *label = &lab;
        const int h = label->h + 38;
        const int y = topH() + (hintY() - topH() - 64) / 2 - h / 2;
        c.fillRect(0, y, mapW(), h, rgb(4, 6, 14), a * 215 / 255);
        c.hline(0, mapW() - 1, y, centre_.color, a);
        c.hline(0, mapW() - 1, y + h - 1, centre_.color, a);
        const int age = int(now - centre_.start), life = std::max(1, int(centre_.until - centre_.start));
        const int home = (mapW() - label->w) / 2;
        int x = home;
        if (centre_.slide == 1) {  // ease in from the left over 280 ms
            float t = std::min(1.f, float(age) / std::min(280.f, life * 0.45f));
            t = 1.f - (1.f - t) * (1.f - t) * (1.f - t);
            x = int(-float(label->w) + (home + label->w) * t);
        } else if (centre_.slide == 2) {  // hold, then slip away to the right
            float start = life * 0.6f;
            if (age > start) {
                float t = std::min(1.f, (age - start) / std::max(1.f, life - start));
                x = home + int((mapW() - home) * t * t);
            }
        }
        c.setClip(Rect{0, y + 1, mapW(), h - 2});
        cards::factionLabel(c, centre_.faction, centre_.labelColour, x, y + 6, label->w, label->h, a);
        c.resetClip();
        // a light sweep across the band while it appears
        if (age < 500) {
            int sx = age * (mapW() + 120) / 500 - 60;
            c.fillRect(std::max(0, sx - 30), y + 1, 60, h - 2, centre_.color, 30);
        }
        drawTextAligned(c, FONT_MDB, 0, y + label->h + 10, mapW(), Align::Center, centre_.caption, centre_.color, a);
        return true;
    }

    // The icon for a card banner's header (exploration decks, relics).
    static const char* cardIcon(int kind, int card) {
        if (kind == 5) return "relic";
        if (kind == 4 && card >= 0) {
            static const char* k[4] = {"cultural", "hazardous", "industrial", "frontier"};
            return k[int(kExploreCards[card].type) & 3];
        }
        return nullptr;
    }
    // The same icon at both ends of a 26-pixel header bar.
    static void headerIcons(Canvas& c, Rect r, const char* name, int a, int size = 20) {
        if (!name) return;
        icons::draw(c, name, r.x + 8, r.y + 7, size, a);
        icons::draw(c, name, r.x + r.w - 8 - size, r.y + 7, size, a);
    }

    void drawCardBanner(Canvas& c, const Game& g, uint32_t now) {
        if (card_.until == 0 || int32_t(now - card_.until) >= 0) return;
        // (0.60.0) the cards shown large until A (12-18: a scored objective, a relic used, a ruling, a component action, a leader, a
        // drawn card, a revealed objective) have no small banner - once A let them go, the leftover time showed a ruling as a
        // "TECHNOLOGY" card with the agenda's name
        if ((card_.kind >= 12 && card_.kind <= 19) || card_.kind == 30) return;  // (19: a secret objective drawn, 0.89.x)
        // an offer to you: the negotiation screen shows all of it, so the small card isn't laid over its Counter button
        if (card_.kind == 9 && (card_.card == 0 || card_.card == 5) && ui_ && !peek_ && session_->humanToAnswer() &&
            session_->engine().decision().tag == Tag::DealResponse)
            return;
        int a = fadeAlpha(now, card_.start, card_.until, 120, 300);
        if (a <= 0) return;
        int age = int(now - card_.start);
        int slide = age < 200 ? (200 - age) * 220 / 200 : 0;
        const int dy = H() - 480 - (gameBarH() - 28);  // (0.91.0: in the lower right however tall the screen is)
        // (the PC interface, board HUDWatch) who does what: a banner across the top of the map; a strategy card or a technology
        // still shows its card over the side as well. The deals keep their own box (someone is talking).
        if (pcHud() && card_.kind <= 8) {
            const int x0 = pinRect_.w > 0 ? pinRect_.x + pinRect_.w + 8 : 0;
            const bool asked = ui_ && !peek_ && !ui_->ownsConsole() && !ui_->mapMode();  // (a question's window: its title stays clear)
            if (!asked) drawCardBand(c, g, Rect{x0, underStrip() + 2, mapW() - x0, kBandH}, a);
            if (card_.kind != 0 && !(card_.kind == 2 && card_.card >= 0)) return;
        }
        Rect r{mapW() + 10 + slide, 300 + dy, 204, 142};
        const bool talk = card_.kind == 9 && card_.speaker >= 0 && card_.speaker < g.numPlayers && !card_.line.empty();
        if (talk) r = Rect{mapW() + 10 + slide, 262 + dy, 204, 180};  // (0.57.0: the comms strip - portrait and words)
        bool blinkOn = age < 2000 ? ((age / 250) % 2 == 0) : true;
        static const uint32_t kDeckCol[4] = {rgb(80, 130, 220), rgb(210, 80, 70), rgb(80, 180, 100), rgb(150, 130, 190)};
        uint32_t base = card_.kind == 0 ? strategyCardColor(card_.card)
                        : card_.kind == 2 ? (card_.card >= 0 ? techColor(card_.card) : rgb(70, 160, 220))
                        : card_.kind == 3 ? rgb(210, 70, 60)
                        : card_.kind == 4 ? kDeckCol[int(kExploreCards[card_.card].type)]
                        : card_.kind == 5 ? rgb(200, 160, 60)
                        : card_.kind == 6 ? rgb(170, 120, 220)
                        : card_.kind == 8 ? agendaColor(card_.card)
                        : card_.kind == 9 ? dealColor(card_.card)
                                          : pcolor(g, card_.player);
        // strategy and technology cards on the owner's templates
        if (card_.kind == 0 || (card_.kind == 2 && card_.card >= 0)) {
            const int cw = card_.kind == 0 ? 200 : 196;
            const int ch = card_.kind == 0 ? cards::strategyHeight(cw) : cw * 494 / 759;
            const int cx = r.x + (r.w - cw) / 2, cy = r.y + 2;
            c.fillRoundRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 12, rgb(0, 0, 0), a * 150 / 255);
            if (blinkOn && age < 2000) c.fillRoundRect(cx - 4, cy - 4, cw + 8, ch + 8, 10, shade(base, 1.2f), a * 90 / 255);
            if (card_.kind == 0) cards::strategy(c, card_.card, cx, cy, cw, a);
            else cards::tech(c, card_.card, Rect{cx, cy, cw, ch}, a);
            uint32_t who = card_.player >= 0 ? pcolours::readable(pcolor(g, card_.player)) : theme::text;
            c.fillRoundRect(r.x, cy + ch + 2, r.w, 18, 6, rgb(6, 8, 16), a * 230 / 255);
            drawTextAligned(c, FONT_SM, r.x, cy + ch + 3, r.w, Align::Center, fitText(FONT_SM, card_.sub, r.w - 8), who, a);
            return;
        }
        c.fillRoundRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 12, rgb(0, 0, 0), a * 150 / 255);
        c.fillRoundRect(r.x, r.y, r.w, r.h, 10, shade(base, 0.28f), a);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 10, blinkOn ? shade(base, 1.35f) : shade(base, 0.7f), blinkOn ? 4 : 2, a);
        if (card_.kind == 0) {
            // strategy card: number in a circle, name, who
            c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 34, 8, shade(base, 0.75f), a);
            c.fillCircle(float(r.x + 26), float(r.y + 21), 14.f, rgb(10, 12, 20), a);
            c.ring(float(r.x + 26), float(r.y + 21), 14.f, 2.f, shade(base, 1.4f), a);
            drawTextAligned(c, FONT_LG, r.x + 12, r.y + 9, 28, Align::Center, std::to_string(card_.card + 1), theme::text, a);
            drawText(c, FONT_XS, r.x + 48, r.y + 13, "STRATEGY CARD", rgb(20, 20, 20), a);
            drawTextAligned(c, FONT_LG, r.x, r.y + 52, r.w, Align::Center, fitText(FONT_LG, card_.title, r.w - 16), theme::text, a);
        } else if (card_.kind == 1) {
            cards::commandToken(c, g.players[card_.player].faction, base, r.x + r.w / 2, r.y + 40, 62, a);
            drawTextAligned(c, FONT_MDB, r.x, r.y + 76, r.w, Align::Center, "TACTICAL ACTION", theme::text, a);
        } else if (card_.kind == 4 || card_.kind == 5) {
            std::string head = card_.kind == 5 ? "RELIC"
                                               : std::string(exploreTypeName(kExploreCards[card_.card].type)) + " exploration";
            for (char& ch : head) ch = char(std::toupper(static_cast<unsigned char>(ch)));
            c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 26, 8, shade(base, 0.7f), a);
            drawTextAligned(c, FONT_SMB, r.x, r.y + 9, r.w, Align::Center, head, theme::text, a);
            headerIcons(c, r, cardIcon(card_.kind, card_.card), a);
            auto lines = wrapText(FONT_MDB, card_.title, r.w - 16);
            int y = r.y + 36;
            for (size_t k = 0; k < lines.size() && k < 2; ++k) {
                drawTextAligned(c, FONT_MDB, r.x, y, r.w, Align::Center, lines[k], theme::text, a);
                y += 19;
            }
            auto text = wrapText(FONT_XS, card_.kind == 5 ? relicText(card_.card) : exploreText(card_.card), r.w - 16);
            for (size_t k = 0; k < text.size() && k < 3; ++k) {
                drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, text[k], rgb(225, 220, 205), a);
                y += 12;
            }
        } else if (card_.kind == 6 || card_.kind == 7 || card_.kind == 32) {
            static const char* kType[3] = {"AGENT", "COMMANDER", "HERO"};
            std::string head = card_.kind == 6    ? std::string("LEADER \xC2\xB7 ") + kType[kLeaders[card_.card].type]
                               : card_.kind == 32 ? std::string(card_.card / 1000 == int(TfDeck::Genome) ? "GENOME" : "PARADIGM")
                                                  : "FACTION ABILITY";
            c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 26, 8, shade(base, 0.7f), a);
            drawTextAligned(c, FONT_SMB, r.x, r.y + 9, r.w, Align::Center, head, theme::text, a);
            if (card_.player >= 0) {
                drawFactionIcon(c, g.players[card_.player].faction, r.x + 8, r.y + 7, 20, a);
                drawFactionIcon(c, g.players[card_.player].faction, r.x + r.w - 28, r.y + 7, 20, a);
            }
            auto lines = wrapText(FONT_MDB, card_.title, r.w - 16);
            int y = r.y + 36;
            for (size_t k = 0; k < lines.size() && k < 2; ++k) {
                drawTextAligned(c, FONT_MDB, r.x, y, r.w, Align::Center, lines[k], theme::text, a);
                y += 19;
            }
            std::string body = card_.kind == 6    ? std::string(leaderText(card_.card))
                               : card_.kind == 32 ? std::string(tfCardText(TfDeck(card_.card / 1000), card_.card % 1000))
                                                  : card_.text;
            auto text = wrapText(FONT_XS, body, r.w - 16);
            for (size_t k = 0; k < text.size() && k < 3; ++k) {
                drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, text[k], rgb(225, 215, 235), a);
                y += 12;
            }
        } else if (card_.kind == 8) {
            c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 26, 8, shade(base, 0.7f), a);
            drawTextAligned(c, FONT_SMB, r.x, r.y + 9, r.w, Align::Center, kAgendas[card_.card].law ? "AGENDA \xC2\xB7 LAW" : "AGENDA \xC2\xB7 DIRECTIVE",
                            theme::text, a);
            headerIcons(c, r, "agenda", a);
            auto lines = wrapText(FONT_MDB, card_.title, r.w - 16);
            int y = r.y + 36;
            for (size_t k = 0; k < lines.size() && k < 2; ++k) {
                drawTextAligned(c, FONT_MDB, r.x, y, r.w, Align::Center, lines[k], theme::text, a);
                y += 19;
            }
            auto text = wrapText(FONT_XS, agendaText(card_.card, false), r.w - 16);
            for (size_t k = 0; k < text.size() && k < 3; ++k) {
                drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, text[k], rgb(205, 215, 240), a);
                y += 12;
            }
        } else if (card_.kind == 9) {
            static const char* kHead[7] = {"OFFER", "DEAL MADE", "DECLINED", "PROMISE BROKEN", "NO DEAL", "COUNTER-OFFER", "DEMAND PAID"};
            int type = std::max(0, std::min(6, card_.card));
            c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 26, 8, shade(base, 0.7f), a);
            drawTextAligned(c, FONT_SMB, r.x, r.y + 9, r.w, Align::Center, kHead[type], theme::text, a);
            headerIcons(c, r, "promissory", a, 18);
            if (talk) {  // 0.57.0: the speaker on the comms - portrait, words typing out, then what happened
                const int spk = card_.speaker;
                const Rect pw{r.x + 6, r.y + 34, 60, 60};
                codec::window(c, g.players[spk].faction, pw, pcolor(g, spk), now, uint32_t(age), a, 700);
                if (!card_.laid) {
                    card_.laid = true;
                    card_.sp = speech::layoutFit(g.players[spk].faction, card_.line, r.w - 80, 84, pcolor(g, spk), rgb(226, 230, 244), card_.seed);
                }
                // (0.58.4: typed at 80 a second - the banner now lasts until it can be read)
                const int shownChars = age > 250 ? speech::typed(card_.sp, uint32_t(age - 250) * 80U / 55U) : 0;
                if (age > 250 && !card_.said1) {  // (0.70.0) the speaker's voice as the words start (softer between two bots)
                    card_.said1 = true;
                    const bool yours = session_->isHumanSeat(card_.player) || session_->isHumanSeat(card_.other);
                    if (!quietSounds()) audio::play(voiceOf(g, spk), yours ? 0.8f : 0.6f);
                }
                speech::draw(c, card_.sp, r.x + 72, r.y + 34, shownChars, now, a);
                int y = r.y + 34 + std::max(62, card_.sp.height + 4);
                for (const std::string& l : wrapText(FONT_XS, card_.text, r.w - 14)) {
                    if (y + 12 > r.y + r.h - 4) break;
                    drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, l, rgb(190, 198, 216), a);
                    y += 12;
                }
                return;
            }
            // the two players, joined by a line in the colour of what happened
            const float ly = float(r.y + 52), x0 = float(r.x + 46), x1 = float(r.x + r.w - 46);
            c.line(x0, ly, x1, ly, shade(base, 1.4f), 6.f, a / 5);
            c.line(x0, ly, x1, ly, shade(base, 1.4f), 2.5f, a);
            for (int k = 0; k < 2; ++k) {
                int p = k == 0 ? card_.player : card_.other;
                if (p < 0 || p >= g.numPlayers) continue;
                float x = k == 0 ? x0 : x1;
                c.fillCircle(x, ly, 16.f, rgb(10, 14, 26), a);
                c.ring(x, ly, 16.f, 2.5f, pcolor(g, p), a);
                drawFactionIcon(c, g.players[p].faction, int(x) - 12, int(ly) - 12, 24, a);
            }
            auto text = wrapText(FONT_XS, card_.text, r.w - 14);
            int y = r.y + 74;
            for (size_t k = 0; k < text.size() && k < 5; ++k) {
                std::string l = text[k];
                if (k == 4 && text.size() > 5) l = fitText(FONT_XS, l + " ...", r.w - 14);
                drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, l, rgb(220, 226, 238), a);
                y += 12;
            }
        } else if (card_.kind == 3) {
            c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 26, 8, rgb(150, 40, 35), a);
            drawTextAligned(c, FONT_SMB, r.x, r.y + 9, r.w, Align::Center, "ACTION CARD", theme::text, a);
            headerIcons(c, r, "action_card", a);
            auto lines = wrapText(FONT_MDB, card_.title, r.w - 16);
            int y = r.y + 36;
            for (size_t k = 0; k < lines.size() && k < 2; ++k) {
                drawTextAligned(c, FONT_MDB, r.x, y, r.w, Align::Center, lines[k], theme::text, a);
                y += 19;
            }
            auto text = wrapText(FONT_XS, actionCardText(card_.card), r.w - 16);
            for (size_t k = 0; k < text.size() && k < 3; ++k) {
                drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, text[k], rgb(230, 200, 195), a);
                y += 12;
            }
        } else {
            c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 26, 8, shade(base, 0.7f), a);
            drawTextAligned(c, FONT_SMB, r.x, r.y + 9, r.w, Align::Center, "TECHNOLOGY", theme::text, a);
            if (card_.card >= 0 && card_.card < kTechCount && !kTechs[card_.card].unitUpgrade && kTechs[card_.card].color != TechColor::None) {
                drawSkipIcon(c, kTechs[card_.card].color, r.x + 8, r.y + 7, 20, a);
                drawSkipIcon(c, kTechs[card_.card].color, r.x + r.w - 28, r.y + 7, 20, a);
            }
            auto lines = wrapText(FONT_MDB, card_.title, r.w - 16);
            int y = r.y + 42;
            for (size_t k = 0; k < lines.size() && k < 2; ++k) {
                drawTextAligned(c, FONT_MDB, r.x, y, r.w, Align::Center, lines[k], theme::text, a);
                y += 19;
            }
        }
        uint32_t who = card_.player >= 0 ? pcolours::readable(pcolor(g, card_.player)) : theme::text;
        auto sub = wrapText(FONT_SM, card_.sub, r.w - 16);
        int y = r.y + r.h - 8 - int(std::min<size_t>(2, sub.size())) * 16;
        for (size_t k = 0; k < sub.size() && k < 2; ++k) {
            drawTextAligned(c, FONT_SM, r.x, y, r.w, Align::Center, sub[k], who, a);
            y += 16;
        }
    }

    // A computer player turns on someone (owner, RULES-CHECK 0.12.0 #4): who was offended, by whom, and what it
    // will do; and (0.57.0) a promise broken to or by a person. Waits for A like the reveal. 0.57.0: the betrayal
    // codec - the red channel, both portraits, the betrayer's words, then the victim's answer.
    void drawBetrayal(Canvas& c, const Game& g, uint32_t now, bool holding) {
        const int age = int(now - card_.start);
        const int a = holding ? std::min(255, 60 + age * 195 / 300) : fadeAlpha(now, card_.start, card_.until, 300, 400);
        if (a <= 0) return;
        const int bot = card_.player, t = card_.other;
        if (bot < 0 || bot >= g.numPlayers || t < 0 || t >= g.numPlayers) return;
        const bool broken = card_.kind == 21;
        const bool kingslay = !broken && card_.card == int(Betrayal::Kingslay);  // 0.19.0: Mecatol Rex held too long
        codec::backdrop(c, now, true, topH(), hintY());
        if (age < 600) c.fillRect(0, topH(), 640, hintY() - topH(), rgb(255, 60, 40), (600 - age) * 70 / 600);  // a flash as it lands
        // the title, glitching in the red channel
        const std::string title = kingslay ? "KINGSLAY!" : broken ? "PROMISE BROKEN" : "BETRAYAL!";
        const int jit = (now / 110U) % 7U == 0 ? 3 : 1;
        drawTextAligned(c, FONT_XL, -jit, 28, 640, Align::Center, title, rgb(60, 230, 255), a * 140 / 255);
        drawTextAligned(c, FONT_XL, jit, 28, 640, Align::Center, title, rgb(255, 60, 200), a * 140 / 255);
        drawTextAligned(c, FONT_XL, 0, 28, 640, Align::Center, title, rgb(255, 225, 225), a);
        const std::string sub = kingslay ? playerName(g, t) + " has sat on the throne too long!"
                                : broken ? playerName(g, bot) + " breaks a promise to " + playerName(g, t)
                                         : playerName(g, bot) + " was offended!";
        drawTextAligned(c, FONT_SMB, 0, 68, 640, Align::Center, fitText(FONT_SMB, sub, 600), rgb(255, 200, 150), a);
        // the two windows
        const Rect lw{36, 90, 116, 116}, rw{488, 90, 116, 116};
        codec::window(c, g.players[bot].faction, lw, pcolor(g, bot), now, uint32_t(age), a, 0, true);
        codec::window(c, g.players[t].faction, rw, pcolor(g, t), now, uint32_t(std::max(0, age - 150)), a, 1500, true);
        auto who = [&](int q) { return playerName(g, q) + (session_->isHumanSeat(q) ? " (you)" : ""); };
        codec::plate(c, g.players[bot].faction, Rect{36, 210, 116, 28}, who(bot), kingslay ? "Marches on Mecatol" : "Betrayer", pcolor(g, bot), a);
        codec::plate(c, g.players[t].faction, Rect{488, 210, 116, 28}, who(t), kingslay ? "On the throne" : "Betrayed", pcolor(g, t), a);
        // the broken channel and what it is about
        codec::signal(c, 320, 92, "", rgb(255, 90, 80), now, false, true, a);
        {
            std::string what = broken ? card_.text : kingslay ? std::string("Its objective: take Mecatol Rex") : "Its scheme: " + card_.title;
            if (broken) {  // "X breaks a promise to Y (the promise): how." -> the promise and how
                const size_t o = what.find('(');
                if (o != std::string::npos) what = "Promise broken: " + what.substr(o + 1);
                const size_t cpar = what.find(')');
                if (cpar != std::string::npos) what.erase(cpar, 1);
            }
            auto wrap3 = [](const std::string& x) {
                std::vector<std::string> v = wrapText(FONT_XS, x, 300);
                if (v.size() > 3) {
                    v.resize(3);
                    v[2] = fitText(FONT_XS, v[2] + " ...", 300);
                }
                return v;
            };
            int y = 156;
            for (const std::string& l : wrap3(what)) {
                drawTextAligned(c, FONT_XS, 170, y, 300, Align::Center, l, rgb(255, 170, 150), a);
                y += 12;
            }
            if (!broken)
                for (const std::string& l : wrap3(card_.text)) {
                    drawTextAligned(c, FONT_XS, 170, y, 300, Align::Center, l, rgb(220, 210, 220), a);
                    y += 12;
                }
        }
        // the exchange: the betrayer speaks, then the victim answers
        const Rect b1{36, 246, 400, 76}, b2{204, 328, 400, 76};
        if (!card_.laid) {
            card_.laid = true;
            const Rect a1 = codec::speechArea(b1), a2 = codec::speechArea(b2);
            if (!card_.line.empty())
                card_.sp = speech::layoutFit(g.players[bot].faction, card_.line, a1.w, a1.h, pcolor(g, bot), rgb(240, 232, 236), card_.seed);
            if (!card_.reply.empty())
                card_.sp2 = speech::layoutFit(g.players[t].faction, card_.reply, a2.w, a2.h, pcolor(g, t), rgb(240, 232, 236), card_.seed >> 3);
        }
        const int start1 = 600, typed1 = age > start1 ? speech::typed(card_.sp, uint32_t(age - start1)) : 0;
        if (!card_.line.empty()) codec::speechBox(c, b1, upperName(g, bot), pcolor(g, bot), card_.sp, typed1, now, true, a);
        const int start2 = start1 + card_.sp.chars * 1000 / 55 + int(speech::replyPause(card_.sp.chars));  // (0.89.92: time to read it)
        // (0.70.0) each speaker's voice as their words start
        if (age > start1 && !card_.said1) {
            card_.said1 = true;
            if (!card_.line.empty() && !quietSounds()) audio::play(voiceOf(g, bot), 0.8f);
        }
        if (age > start2 && !card_.said2) {
            card_.said2 = true;
            if (!card_.reply.empty() && !quietSounds()) audio::play(voiceOf(g, t), 0.8f);
        }
        if (!card_.reply.empty() && age > start2 - 300) {
            const int ra = std::min(a, (age - (start2 - 300)) * 255 / 300);
            codec::speechBox(c, b2, upperName(g, t), pcolor(g, t), card_.sp2, age > start2 ? speech::typed(card_.sp2, uint32_t(age - start2)) : 0,
                             now, true, ra);
        }
        if (holding) {
            int bw = 130, bx = (640 - bw) / 2, by = 410;
            const int pulse = 160 + int(95 * (0.5f + 0.5f * std::sin(float(age) / 180.f)));
            c.fillRoundRect(bx, by, bw, 24, 8, rgb(110, 30, 30), a);
            c.frameRoundRect(bx, by, bw, 24, 8, rgb(255, 130, 110), 1, std::min(a, pulse));
            continueKey(c, bx, by, bw, a);
        }
    }

    // 0.57.0: a timed betrayal codec (Cards: timed) stays up until both lines have typed out and can be read
    void stretchForExchange() {
        const uint32_t need = 600U + uint32_t(card_.line.size() + 40U) * 1000U / 55U + 500U + uint32_t(card_.reply.size()) * 1000U / 55U + 1800U;
        if (int32_t(card_.start + need - card_.until) > 0) card_.until = card_.start + need;
    }

    static std::string upperName(const Game& g, int p) {
        std::string s = playerName(g, p);
        for (char& ch : s) ch = char(std::toupper((unsigned char)ch));
        return s;
    }

    // End of round 3: "Our Enemies' Ambitions have been Revealed!" - every computer player's archetype.
    // Mecatol Rex planetfall (0.24.0, owner's picture): the night side of Mecatol Rex,
    // its capital a web of golden light; a band of light falls onto Mecatol City,
    // and once it lands: "The Council Has Been Summoned!" - waits for A.
    // (widescreen, 0.46.0: as wide as the screen, Mecatol City in the middle)
    static const Canvas& planetfallScene(float scale, int w) {
        static std::unique_ptr<Canvas> bg;
        if (bg && bg->scale() == scale && bg->width() == w) return *bg;
        bg = std::make_unique<Canvas>(w, 480, scale);  // (0.27.0: at the screen's real size)
        Canvas& b = *bg;
        Canvas sky(w, 480, scale);
        sky.verticalGradient(0, 0, w, 480, rgb(2, 3, 12), rgb(10, 22, 58));
        const float fw = float(w), mid = fw / 2.f;
        uint32_t s = 12345u;
        auto rnd = [&](float lo, float hi) {
            s = s * 1664525u + 1013904223u;
            return lo + (hi - lo) * float((s >> 8) % 10000) / 10000.f;
        };
        for (int i = 0; i < 420; ++i) {
            const int v = int(rnd(60, 230));
            sky.pixel(int(rnd(0, fw)), int(rnd(0, 330)), rgb(v, v, std::min(255, v + 30)), int(rnd(90, 255)));
        }
        // the planet: a huge disc, its horizon across the middle
        const float pcx = mid, pcy = 1305.f, pr = 1000.f;
        // the atmosphere's glow over the horizon, kept apart so nothing on the ground spills into it
        for (int k = 64; k >= 4; k -= 3)  // a soft glow, brighter toward the ground
            sky.fillCircle(pcx, pcy, pr + float(k), mix(rgb(30, 90, 230), rgb(140, 200, 255), 255 - k * 4), 10 + (64 - k) / 4);
        sky.fillCircle(pcx, pcy, pr + 3.f, rgb(190, 225, 255), 190);
        sky.fillCircle(pcx, pcy, pr + 1.f, rgb(235, 245, 255), 230);
        b = sky;
        b.fillCircle(pcx, pcy, pr, rgb(30, 24, 18));
        for (int i = 0; i < 160; ++i) {  // dark and pale land
            const float x = rnd(0, fw), y = rnd(300, 480);
            b.fillCircle(x, y, rnd(8, 40), i % 2 ? rgb(44, 34, 24) : rgb(16, 12, 10), 90);
        }
        // Mecatol City and the web of light around it (seen at a slant)
        const float ccx = mid, ccy = 405.f;
        for (int k = 1; k <= 7; ++k) {  // ring roads
            const float rx = 34.f * float(k) * (1.f + 0.12f * float(k)), ry = rx * 0.3f;
            float lx = 0, ly = 0;
            for (int i = 0; i <= 72; ++i) {
                const float a = 2 * 3.14159265f * float(i) / 72.f;
                const float x = ccx + std::cos(a) * rx, y = ccy + std::sin(a) * ry;
                if (i) b.line(lx, ly, x, y, rgb(255, 196, 110), 1.f, std::max(40, 150 - k * 14));
                lx = x;
                ly = y;
            }
        }
        for (int i = 0; i < 20; ++i) {  // the great avenues out from the centre
            const float a = 2 * 3.14159265f * float(i) / 20.f + 0.05f;
            b.line(ccx, ccy, ccx + std::cos(a) * 640.f, ccy + std::sin(a) * 200.f, rgb(255, 200, 120), 1.f, 120);
        }
        for (int i = 0; i < 14; ++i) {  // winding roads further out
            float x = rnd(0, fw), y = rnd(320, 480);
            for (int k = 0; k < 6; ++k) {
                const float nx = x + rnd(-40, 40), ny = y + rnd(-10, 10);
                b.line(x, y, nx, ny, rgb(230, 170, 90), 1.f, 90);
                x = nx;
                y = ny;
            }
        }
        for (int i = 0; i < 2600; ++i) {  // city lights, thickest at the centre
            const float q = rnd(0, 1), a = rnd(0, 2 * 3.14159265f), d = q * std::sqrt(q) * 330.f;  // (no powf: Miyoo glibc)
            const float x = ccx + std::cos(a) * d * 1.6f, y = ccy + std::sin(a) * d * 0.42f;
            b.pixel(int(x), int(y), i % 5 ? rgb(255, 200, 120) : rgb(255, 245, 210), int(rnd(90, 255)));
        }
        for (int i = 0; i < 9; ++i) {  // lit district hubs
            const float a = rnd(0, 2 * 3.14159265f), d = rnd(80, 300);
            const float x = ccx + std::cos(a) * d * 1.5f, y = ccy + std::sin(a) * d * 0.35f;
            b.fillCircle(x, y, 3.f, rgb(255, 240, 200), 220);
            b.fillCircle(x, y, 9.f, rgb(255, 210, 140), 50);
        }
        b.fillCircle(ccx, ccy, 26.f, rgb(255, 220, 150), 60);
        b.fillCircle(ccx, ccy, 9.f, rgb(255, 250, 230), 230);
        // the sky above the horizon again (the roads stop at the planet's edge), then the bright rim
        uint32_t* px = b.pixels();
        const uint32_t* sp = sky.pixels();
        const int W = b.pw(), H = b.ph();
        for (int x = 0; x < W; ++x) {
            const float dx = (float(x) + 0.5f) / scale - pcx;
            const int top = int((pcy - std::sqrt(std::max(0.f, pr * pr - dx * dx))) * scale);
            for (int y = 0; y < std::min(H, top); ++y) px[size_t(y) * size_t(W) + size_t(x)] = sp[size_t(y) * size_t(W) + size_t(x)];
        }
        return *bg;
    }

    // 0.73.0 (owner 2026-11-19): the War Sun scene, the whole screen. Its clock waits while its art is still being made; its
    // sounds come at their moments; who found it along the bottom, Continue beside it once the words are up (A skips it any time).
    void drawWarSun(Canvas& c, const Game& g, uint32_t now, bool holding) {
        if (!warsun::ready(c)) {  // (still being made: black, and the clock waits)
            card_.start = now;
            card_.until = now + warsun::kLength;
            warsun::draw(c, 0);
            return;
        }
        if (!wsOn_) {
            wsOn_ = true;
            audio::duckMusicTo(0.25f);
        }
        const uint32_t t = now - card_.start;
        const struct {
            uint32_t at;
            audio::Sfx s;
            float pan;
        } cues[] = {{warsun::kShipA, audio::Sfx::ShipPassA, -0.5f}, {warsun::kShipB, audio::Sfx::ShipPassB, 0.5f},
                    {warsun::kPanStart, audio::Sfx::WarSunDrums, 0.f}};
        for (int i = 0; i < 3; ++i)
            if (!(wsCues_ & (1u << i)) && t >= cues[i].at) {
                wsCues_ |= 1u << i;
                if (t < cues[i].at + 400) audio::play(cues[i].s, 1.f, cues[i].pan);  // (not long after: a menu was open)
            }
        warsun::draw(c, t);
        const int p = card_.player;
        if (p >= 0 && p < g.numPlayers) {
            const std::string who = p == session_->human() ? std::string("You discovered war sun technology")
                                                           : playerName(g, p) + " discovered war sun technology";
            warsun::drawCaption(c, t, g.players[size_t(p)].faction, who, mix(pcolours::readable(pcolor(g, p)), rgb(255, 255, 255), 110));
        }
        if (holding && t >= warsun::kContinueAt) {
            const int a = std::min(255, int(t - warsun::kContinueAt) * 255 / 400);
            const int bw = 120, bx = c.fullWidth() - bw - 10, by = c.height() - warsun::barHeight(t) + 1;
            continueKey(c, bx, by, bw, a);
        }
    }
    void warSunEnd() {
        wsOn_ = false;
        audio::stopSound(audio::Sfx::ShipPassA, 300);
        audio::stopSound(audio::Sfx::ShipPassB, 300);
        audio::stopSound(audio::Sfx::WarSunDrums, 600);
        audio::duckMusicTo(1.f);
    }

    void drawPlanetfall(Canvas& c, const Game& g, uint32_t now, bool holding) {
        const int t = int(now - card_.start);
        const int a = holding ? std::min(255, t * 255 / 500) : fadeAlpha(now, card_.start, card_.until, 500, 500);
        if (a <= 0) return;
        const Canvas& bg = planetfallScene(c.scale(), c.fullWidth());
        const size_t n = std::min(size_t(bg.pw()) * size_t(bg.ph()), size_t(c.pw()) * size_t(c.ph()));
        if (c.recording()) {  // (0.91.5) the graphics card: its copy of the scene laid over the frame (faded in)
            dl::Tex t;
            t.key = uint64_t(uintptr_t(&bg)) * 0x9E3779B97F4A7C15ull ^ 0x706661ull;
            t.version = uint64_t(Canvas::scaleGeneration()) << 32 | uint64_t(uint32_t(bg.pw()));
            t.w = t.stride = bg.pw();
            t.h = int(std::min(size_t(bg.ph()), n / size_t(std::max(1, bg.pw()))));
            t.fmt = dl::Tex::Xrgb;
            t.data = bg.pixels();
            dl::Cmd& k = c.record(int(dl::Op::Copy));
            k.clip[0] = k.clip[1] = 0, k.clip[2] = c.pw(), k.clip[3] = c.ph();
            k.tex = c.recorder()->addTex(t);
            k.alpha = a;
        } else if (a >= 255) std::copy(bg.pixels(), bg.pixels() + n, c.pixels());
        else {
            uint32_t* px = c.pixels();
            const uint32_t* bp = bg.pixels();
            for (size_t i = 0; i < n; ++i) px[i] = mix(px[i], bp[i], a);
        }
        CentredView view(c);  // (widescreen: the landing and the banner over the city in the middle)
        const float ccx = 320.f, ccy = 405.f;
        const int fallStart = 600, impact = 2300;
        // the band of light: a ship coming down
        if (t >= fallStart && t < impact + 80) {
            const float k = std::min(1.f, float(t - fallStart) / float(impact - fallStart));
            const float e = k * k;  // speeding up
            auto at = [&](float q, float& x, float& y) {
                x = 520.f + (ccx - 520.f) * q + std::sin(q * 3.14159265f) * 30.f;
                y = -30.f + (ccy + 30.f) * q;
            };
            float hx, hy;
            at(e, hx, hy);
            for (int i = 1; i <= 14; ++i) {  // the trail
                const float q0 = std::max(0.f, e - 0.03f * float(i)), q1 = std::max(0.f, e - 0.03f * float(i - 1));
                float x0, y0, x1, y1;
                at(q0, x0, y0);
                at(q1, x1, y1);
                const int ta = 230 - i * 15;
                c.line(x0, y0, x1, y1, rgb(120, 190, 255), 9.f - float(i) * 0.5f, ta / 4);
                c.line(x0, y0, x1, y1, rgb(230, 245, 255), std::max(1.f, 4.f - float(i) * 0.25f), ta);
            }
            c.fillCircle(hx, hy, 16.f, rgb(140, 200, 255), 70);
            c.fillCircle(hx, hy, 6.f, rgb(255, 255, 255), 255);
        }
        // the landing: a flash, a shock ring across the city, the lights flaring out along the avenues
        if (t >= impact) {
            const float k = float(t - impact);
            if (k < 600.f) c.fillCircle(ccx, ccy, 10.f + k * 0.3f, rgb(255, 255, 240), int(255.f * (1.f - k / 600.f)));
            for (int r = 0; r < 2; ++r) {
                const float q = (k - float(r) * 250.f) / 1500.f;
                if (q <= 0.f || q >= 1.f) continue;
                const float rx = 30.f + 420.f * q, ry = rx * 0.3f;
                float lx = 0, ly = 0;
                for (int i = 0; i <= 64; ++i) {
                    const float ang = 2 * 3.14159265f * float(i) / 64.f;
                    const float x = ccx + std::cos(ang) * rx, y = ccy + std::sin(ang) * ry;
                    if (i) c.line(lx, ly, x, y, rgb(255, 230, 170), 2.5f, int(220.f * (1.f - q)));
                    lx = x;
                    ly = y;
                }
            }
            for (int i = 0; i < 20; ++i) {  // light running out along the avenues
                const float ang = 2 * 3.14159265f * float(i) / 20.f + 0.05f;
                const float q = std::fmod(k / 1400.f + float(i % 4) * 0.25f, 1.f);
                c.fillCircle(ccx + std::cos(ang) * 640.f * q, ccy + std::sin(ang) * 200.f * q, 2.5f, rgb(255, 245, 210), int(230.f * (1.f - q)));
            }
            const float glow = 0.6f + 0.4f * std::sin(k / 300.f);
            c.fillCircle(ccx, ccy, 30.f, rgb(255, 220, 150), int(70 * glow));
            c.fillCircle(ccx, ccy, 11.f, rgb(255, 255, 240), 240);
        }
        // the banner
        if (t >= impact + 250) {
            const int ba = std::min(255, (t - impact - 250) * 255 / 400) * a / 255;
            const Rect r{40, 46, 560, 92};
            c.fillRoundRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 12, rgb(0, 0, 0), ba * 150 / 255);
            c.fillRoundRect(r.x, r.y, r.w, r.h, 10, rgb(20, 16, 10), ba * 230 / 255);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 10, theme::gold, 2, ba);
            drawTextAligned(c, FONT_LG, r.x, r.y + 12, r.w, Align::Center, "The Council Has Been Summoned!", rgb(255, 214, 120), ba);
            const int p = card_.player;
            std::string who = p >= 0 && p < g.numPlayers ? (p == session_->human() ? std::string("You remove") : playerName(g, p) + " removes") : "";
            if (!who.empty()) {
                drawFactionIcon(c, g.players[size_t(p)].faction, r.x + 16, r.y + 46, 30, ba);
                drawTextAligned(c, FONT_SM, r.x + 40, r.y + 44, r.w - 50, Align::Center,
                                who + " the custodians token from Mecatol Rex: 1 victory point.", p >= 0 ? pcolours::readable(pcolor(g, p)) : theme::text, ba);
                drawTextAligned(c, FONT_XS, r.x + 40, r.y + 64, r.w - 50, Align::Center, "From now on, every round ends with an agenda phase.",
                                theme::dim, ba);
            }
        }
        if (holding && t >= impact + 600) {
            const int pulse = 170 + int(85 * (0.5f + 0.5f * std::sin(float(t) / 260.f)));
            const std::string ct = keyText("A: Continue");
            const int bw = textWidth(FONT_SMB, ct) + 30, bx = 320 - bw / 2, by = 150;
            c.fillRoundRect(bx, by, bw, 24, 8, rgb(30, 24, 10), 230);
            c.frameRoundRect(bx, by, bw, 24, 8, theme::gold, 1, pulse);
            drawTextAligned(c, FONT_SMB, bx, by + 4, bw, Align::Center, ct, theme::text);
        }
    }

    void drawReveal(Canvas& c, const Game& g, uint32_t now, bool holding) {
        const int age = int(now - card_.start);
        const int a = holding ? std::min(255, 60 + age * 195 / 300) : fadeAlpha(now, card_.start, card_.until, 300, 400);
        if (a <= 0) return;
        std::vector<int> bots;
        for (int q = 0; q < g.numPlayers; ++q)
            if (isBot(g, q)) bots.push_back(q);
        const int rowH = bots.size() > 6 ? 40 : 46;
        const int h = 62 + int(bots.size()) * rowH + (holding ? 40 : 14);
        Rect r{12, topH() + std::max(4, (hintY() - topH() - h) / 2), 616, h};
        c.fillRect(0, topH(), 640, hintY() - topH(), rgb(0, 0, 0), a * 150 / 255);
        c.fillRoundRect(r.x - 4, r.y - 4, r.w + 8, r.h + 8, 14, rgb(0, 0, 0), a * 170 / 255);
        c.fillRoundRect(r.x, r.y, r.w, r.h, 12, rgb(28, 10, 14), a);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 12, rgb(220, 70, 60), 3, a);
        if (age < 700) {  // a red sweep while it appears
            int sx = r.x + age * (r.w + 160) / 700 - 80;
            c.fillRect(std::max(r.x, sx - 40), r.y + 3, 80, 46, rgb(255, 120, 90), a * 60 / 255);
        }
        drawTextAligned(c, FONT_LG, r.x, r.y + 12, r.w, Align::Center, "Our Enemies' Ambitions have been Revealed!", rgb(255, 214, 120), a);
        drawTextAligned(c, FONT_XS, r.x, r.y + 40, r.w, Align::Center,
                        keyText("Their deeper plans and grudges stay hidden. MENU > Negotiations shows each one's attitude to you."), theme::dim, a);
        int y = r.y + 58;
        for (int q : bots) {
            const Player& pl = g.players[q];
            const ArchDef& d = kArchetypes[pl.pers.arch];
            c.fillCircle(float(r.x + 30), float(y + rowH / 2), 17.f, rgb(10, 14, 26), a);
            c.ring(float(r.x + 30), float(y + rowH / 2), 17.f, 2.5f, pcolor(g, q), a);
            drawFactionIcon(c, pl.faction, r.x + 17, y + rowH / 2 - 13, 26, a);
            // (0.91.41, owner) a rival commander by name, the faction under it
            const bool cmd = q < int(leagueNames_.size()) && !leagueNames_[size_t(q)].empty();
            const std::string who = cmd ? leagueNames_[size_t(q)] : playerName(g, q);
            drawText(c, FONT_MDB, r.x + 56, y + 5, fitText(FONT_MDB, who + (q == session_->seat() ? " (your seat)" : ""), 206),
                     pcolours::readable(pcolor(g, q)), a);
            drawText(c, FONT_XS, r.x + 56, y + 24, fitText(FONT_XS, kFactions[pl.faction].name, 200), theme::faint, a);
            drawText(c, FONT_LG, r.x + 270, y + 4, d.name, theme::text, a);
            drawText(c, FONT_XS, r.x + 270, y + 28, fitText(FONT_XS, d.blurb, r.w - 280), rgb(240, 200, 190), a);
            y += rowH;
        }
        if (holding) {
            int pulse = 170 + int(85 * (0.5f + 0.5f * std::sin(float(age) / 260.f)));
            int bw = 130, bx = r.x + (r.w - bw) / 2, by = r.y + r.h - 32;
            c.fillRoundRect(bx, by, bw, 24, 8, rgb(110, 30, 30), a);
            c.frameRoundRect(bx, by, bw, 24, 8, rgb(255, 130, 110), 1, std::min(a, pulse));
            continueKey(c, bx, by, bw, a);
        }
    }

    static uint32_t dealColor(int type) {
        switch (type) {
            case kDealMade: return rgb(60, 165, 95);
            case kDealBroken: return rgb(200, 60, 60);
            case 6: return rgb(196, 120, 50);  // a demand paid under a threat (owner 2026-11-15)
            case kDealDeclined:
            case kDealFailed: return rgb(105, 110, 128);
            default: return rgb(50, 140, 195);
        }
    }
    // A drawn exploration / relic card, large and complete, until A is pressed.
    static uint32_t agendaColor(int a) { return a >= 0 && kAgendas[a].law ? rgb(70, 120, 220) : rgb(120, 120, 165); }

    // An exploration card first shows its deck's back, which wipes away to reveal it.
    // (0.33.1, owner) An action card that is played does the same with the action card back.
    static constexpr int kExploreReveal = 650;
    static bool revealed(int kind) { return kind == 4 || kind == 3; }
    bool drawExploreReveal(Canvas& c, uint32_t now) {
        const int age = int(now - card_.start);
        if (!revealed(card_.kind) || card_.card < 0 || age >= kExploreReveal) return false;
        const bool action = card_.kind == 3;
        const int w = 150, h = action ? 238 : 225;
        const Rect r{(mapW() - w) / 2, topH() + (H() - 120 - h) / 2 + 10, w, h};
        c.fillRect(0, topH(), mapW(), H() - topH() - gameBarH(), rgb(0, 0, 0), std::min(110, age * 110 / 200));
        const int deck = action ? 0 : int(kExploreCards[card_.card].type) & 3;
        const int a = std::min(255, 60 + age * 195 / 180);
        // after a moment the back narrows to a line from both sides (a flip)
        const int flipAt = 380;
        int cw = w;
        if (age > flipAt) cw = std::max(0, w - (age - flipAt) * w / (kExploreReveal - flipAt));
        if (cw <= 0) return true;
        const Rect old = c.clip();
        c.setClip(Rect{r.x + (w - cw) / 2, r.y - 8, cw, h + 16});
        if (action) cards::actionBack(c, r, a);
        else cards::exploreBack(c, deck, r, a);
        c.setClip(old);
        return true;
    }

    // The key and "Continue" inside a held card's button - the key named for the controls in use
    // (0.29.0: it always said "A", also with keyboard & mouse); a click on it presses A.
    // (0.82.0 Monuments+) a monument placed: its card over the dimmed map, the line above it says who placed it where
    void drawMonumentCard(Canvas& c, uint32_t now, bool holding) {
        const int age = int(now - card_.start);
        const int a = std::min(255, 40 + age * 215 / 220);
        c.fillRect(0, 0, c.width(), c.height(), rgb(2, 4, 10), std::min(240, a));  // (the whole width, the top bar too: nothing shows through)
        CentredView view(c);
        drawTextAligned(c, FONT_MDB, 0, 24, 640, Align::Center, card_.sub + ".", theme::text, a);
        const int slide = age < 220 ? (220 - age) * 40 / 220 : 0;
        monumentcard::draw(c, card_.card, Rect{33, 48 + slide, 574, 372}, now);
        if (holding) {
            const int bw = 140, bx = (640 - bw) / 2, by = 428;
            const uint32_t fr = card_.card >= 0 && card_.card < kMonumentCount
                                    ? rgb(int(kMonuments[card_.card].frame >> 16) & 255, int(kMonuments[card_.card].frame >> 8) & 255, int(kMonuments[card_.card].frame) & 255)
                                    : theme::border;
            const int pulse = 170 + int(85 * (0.5f + 0.5f * std::sin(float(age) / 260.f)));
            c.fillRoundRect(bx, by, bw, 24, 8, shade(fr, 0.45f), a);
            c.frameRoundRect(bx, by, bw, 24, 8, shade(fr, 1.3f), 1, std::min(a, pulse));
            continueKey(c, bx, by, bw, a);
        }
    }

    static void continueKey(Canvas& c, int bx, int by, int bw, int a) {
        const std::string key = keyLabel("A");
        const int kw = std::max(18, textWidth(FONT_SMB, key) + 8);
        const int tw = textWidth(FONT_SMB, "Continue");
        const int x0 = bx + (bw - (kw + 6 + tw)) / 2;
        c.fillRoundRect(x0, by + 3, kw, 18, 9, theme::text, a);
        drawTextAligned(c, FONT_SMB, x0, by + 4, kw, Align::Center, key, rgb(20, 20, 30), a);
        drawText(c, FONT_SMB, x0 + kw + 6, by + 4, "Continue", theme::text, a);
        hits::addButton(Rect{bx, by, bw, 24}, Btn::A);
    }
    // (0.89.0, owner 2026-11-26 17:26: "Go ahead and add them all in") action cards, exploration cards, relics, agendas and
    // objectives shown large in the new card style (ui/tf_cards): a card just drawn, revealed or played from a hand comes in as its
    // back - the deck's icon flaring - and turns over; a relic used or a public objective scored shows its face. Above it who and
    // what; under it what kind of card it is, then Continue. False: not one of these (the old panel draws it).
    // (0.89.93) the reveal of one of Mobius's cards: its back turns over (his stage I / II back for objectives, the relic deck's back
    // for relics), the animated card with its words, what kind of card it is, Continue
    struct ArtBack {
        int stage;
        uint32_t now;
    };
    static void artBackFn(Canvas& c, Rect r, int alpha, void* ctx) {
        const ArtBack* b = static_cast<const ArtBack*>(ctx);
        if (b->stage > 0) {
            if (!artcard::back(c, b->stage, r, alpha)) cards::objectiveBack(c, b->stage, r, alpha);
        } else {
            tfcards::back(c, tfcards::Kind::Relic, r, b->now, alpha);
        }
    }
    // ---- (the PC interface, boards CardPlayed / Explore) a card shown large: whose it is across the top, the card itself with its
    // words, and beside it what happened - in the log's words - with Continue. Never "what it does": the card says that.
    struct CardSide {
        Rect band, box;
        int cardX = 0;  // where the card's middle goes
        std::vector<FeedLine> lines;
        int underH = 0;  // the room that what happened takes under the card
    };
    // (owner 2026-12-24: "centralize the card and find a better placement for the continue bar" - his choice, draft A) a card that waits
    // for you has the whole screen: its middle on the screen's middle, what happened under it, nothing of the map's texts behind it,
    // and Continue is the gold button in the middle of the console. Tab puts it aside to look at the map ("As long as the player can
    // still tab to see the map") and brings it back; the game waits meanwhile.
    bool cardStaged() const {
        const int k = card_.kind;
        return pcHud() && session_->holding() && session_->heldKind() != EventKind::CombatEnd &&
               (k == 3 || k == 4 || k == 5 || k == 8 || (k >= 12 && k != 20 && k != 21 && k != 22 && k != 30));
    }
    bool cardAside() const { return aside_ && asideCard_ == card_.start && cardStaged(); }  // (this card only: the next one shows)
    bool cardOnStage() const { return cardStaged() && !cardAside(); }
    bool aside_ = false;
    uint32_t asideCard_ = 0;
    void drawStage(Canvas& c, const CardSide& s, const Rect& card, uint32_t base, int a) {
        c.fillRect(0, topH(), W(), H() - topH(), rgb(3, 7, 14), 242 * a / 255);  // (beside the console too)
        for (int k = 0; k < 10; ++k)  // (the card's own colour, a soft light behind it)
            c.fillCircle(float(s.cardX), float(card.y + card.h / 2), float(card.h) * (0.95f - 0.06f * float(k)), base, 5 * a / 255);
    }
    static constexpr int kBandH = 46;
    const char* cardVerb() const {
        switch (card_.kind) {
            case 0: return "strategic action";
            case 1: return "tactical action";
            case 2: return "new technology";
            case 6: case 32: return card_.kind == 6 && card_.card >= 0 ? (kLeaders[card_.card].type == 0 ? "agent" : kLeaders[card_.card].type == 1 ? "commander" : "hero") : "uses a card";
            case 7: return "faction ability";
            case 3: return "plays an action card";
            case 4: return "explores";
            case 5: return "gains a relic";
            case 13: return "uses a relic";
            case 15: return "component action";
            case 16: return "uses a leader";
            case 17: return "a new action card";
            case 8: return "The next agenda";
            case 14: return "The ruling";
            case 12: return "scores an objective";
            case 18: return "A new public objective";
            case 19: return "a new secret objective";
            case 31: return "gains a card";
            case 33: return "uses a card";
            default: return "";
        }
    }
    const char* cardVerbIcon() const {
        switch (card_.kind) {
            case 3: case 17: return "action_card";
            case 4: case 5: return cardIcon(card_.kind, card_.card);
            case 13: return "relic";
            case 8: case 14: return "agenda";
            case 12: case 19: return "secret";
            case 18: return kObjectives[card_.card].kind == 2 ? "public2" : "public1";
            default: return nullptr;
        }
    }
    CardSide cardSide(int cardW) const {
        CardSide s;
        s.band = Rect{0, underStrip() + 2, W(), kBandH};
        s.cardX = W() / 2;
        const bool outcome = card_.kind == 3 || card_.kind == 13 || card_.kind == 15 || card_.kind == 16 || card_.kind == 33;
        if (outcome) s.lines = session_->outcome();
        if (s.lines.empty()) return s;
        int need = cardW + 6;  // (as wide as the card, or as its longest line)
        for (const FeedLine& l : s.lines) need = std::max(need, richWidth(FONT_SM, l.text) + 32);
        const int bw = std::min({need, 520, W() - 40});
        s.box = Rect{(W() - bw) / 2, 0, bw, 0};
        int n = 0;
        for (const FeedLine& l : s.lines) n += richWidth(FONT_SM, l.text) > bw - 28 ? 2 : 1;
        s.underH = 26 + n * (FONT_SM.lineHeight + 1) + int(s.lines.size()) * 3 + 8 + 8;
        return s;
    }
    void drawCardBand(Canvas& c, const Game& g, const Rect& b, int a) {
        const int p = card_.player;
        const bool someone = p >= 0 && p < g.numPlayers;
        const uint32_t col = someone ? pcolor(g, p) : holo::tint();
        for (int k = 0; k < 10; ++k) {  // (dark in the middle, fading out at both ends)
            const int x0 = b.x + b.w * k / 10, x1 = b.x + b.w * (k + 1) / 10;
            c.fillRect(x0, b.y, x1 - x0, b.h, rgb(6, 12, 22), (k == 0 || k == 9 ? 120 : 236) * a / 255);
        }
        c.fillRect(b.x, b.y, b.w, 2, col, a);
        c.fillRect(b.x, b.y + b.h - 2, b.w, 2, col, a);
        int x = b.x + 34;
        if (someone) {
            std::string name = playerName(g, p);
            const int nw = capsWidth(FONT_CAPB, name, 1.2f), pw = nw + 58;
            const float fx = float(x), fy = float(b.y + 6), fw = float(pw), fh = float(b.h - 12);
            const float xs[4] = {fx + 10, fx + fw, fx + fw - 10, fx}, ys[4] = {fy, fy, fy + fh, fy + fh};
            c.fillPolygon(xs, ys, 4, shade(col, 0.62f), a);
            drawFactionIcon(c, g.players[size_t(p)].faction, x + 14, b.y + b.h / 2 - 13, 26, a);
            drawCaps(c, FONT_CAPB, x + 46, b.y + (b.h - FONT_CAPB.lineHeight) / 2, name, rgb(255, 255, 255), 1.2f, a);
            x += pw + 14;
        }
        if (const char* ic = cardVerbIcon()) {
            icons::draw(c, ic, x, b.y + b.h / 2 - 10, 20, a);
            x += 28;
        }
        if (someone && card_.kind == 1) {  // (the command token being placed)
            cards::commandToken(c, g.players[size_t(p)].faction, col, x + 13, b.y + b.h / 2, 26, a);
            x += 34;
        }
        drawCaps(c, FONT_MDB, x, b.y + 5, cardVerb(), theme::text, 1.4f, a);
        if (card_.kind == 1 || card_.kind == 7) {  // (the sentence alone: "activates Lisis / Velnor")
            const std::string t = card_.kind == 1 ? card_.sub : card_.title + (card_.text.empty() ? "" : " \xC2\xB7 " + card_.text);
            drawText(c, FONT_SM, x, b.y + 24, fitText(FONT_SM, t, b.x + b.w - x - 12), someone ? pcolours::readable(col) : theme::dim, a);
            return;
        }
        const std::string sub = card_.title + (someone && card_.sub.find(" plays it") == std::string::npos && card_.sub.find("You play it") == std::string::npos && !card_.sub.empty()
                                                   ? " \xC2\xB7 " + card_.sub : !someone && !card_.sub.empty() ? " \xC2\xB7 " + card_.sub : "");
        drawText(c, FONT_SM, x, b.y + 24, fitText(FONT_SM, sub, b.x + b.w - x - 12), someone ? pcolours::readable(col) : theme::dim, a);
    }
    // a line of the log with the game's pictures in it: "4 trade goods" -> 4 and the trade good
    static int richWidth(const FontData& f, const std::string& s) {  // (on one line, as drawRich sets it: word by word, pictures and all)
        int w = 0;
        Canvas none(1, 1, 1.f);
        drawRich(none, f, 0, 0, 1 << 20, s, 0, 0, &w);
        return w;
    }
    static int drawRich(Canvas& c, const FontData& f, int x, int y, int w, const std::string& s, uint32_t col, int a, int* wide = nullptr) {
        static const std::pair<const char*, const char*> kPics[] = {{"trade goods", "trade_good"}, {"trade good", "trade_good"},
                                                                    {"commodities", "commodity"}, {"commodity", "commodity"},
                                                                    {"action cards", "action_card"}, {"action card", "action_card"}};
        int cx = x, lines = 1;
        const int sp = std::max(3, textWidth(f, " "));
        size_t i = 0;
        while (i < s.size()) {
            while (i < s.size() && s[i] == ' ') ++i;
            if (i >= s.size()) break;
            const char* pic = nullptr;
            size_t len = 0;
            for (const auto& p : kPics)  // (after a number only: "4 trade goods")
                if (s.compare(i, std::strlen(p.first), p.first) == 0 && i >= 2 && std::isdigit(static_cast<unsigned char>(s[i - 2]))) {
                    pic = p.second, len = std::strlen(p.first);
                    break;
                }
            std::string word;
            if (!pic) {
                len = s.find(' ', i);
                len = (len == std::string::npos ? s.size() : len) - i;
                word = s.substr(i, len);
            }
            const int ww = pic ? 14 : textWidth(f, word);
            if (cx + ww > x + w && cx > x) cx = x, y += f.lineHeight + 1, ++lines;
            if (pic) icons::draw(c, pic, cx, y + (f.lineHeight - 13) / 2, 13, a);
            else if (a > 0) drawText(c, f, cx, y, word, col, a);
            if (wide) *wide = std::max(*wide, cx + ww - x);
            cx += ww + sp;
            i += len;
        }
        return lines;
    }
    // what kind of card it is, at the right of the band; what happened, under the card (foot = its lower edge)
    void drawCardBox(Canvas& c, const CardSide& s, int foot, const std::string& kindLine, uint32_t base, int a) {
        const std::vector<std::string> kl = wrapText(FONT_XS, kindLine, 250);
        int ky = s.band.y + (s.band.h - int(kl.size()) * 13) / 2;
        for (const std::string& l : kl) {
            drawTextAligned(c, FONT_XS, s.band.x, ky, s.band.w - 34, Align::Right, l, mix(base, rgb(255, 255, 255), 150), a);
            ky += 13;
        }
        if (s.lines.empty()) return;
        const Rect b = s.box;
        int n = 0;
        for (const FeedLine& l : s.lines) n += drawRich(c, FONT_SM, 0, 0, b.w - 28, l.text, 0, 0);
        const int lh = FONT_SM.lineHeight + 1, h = 26 + n * lh + int(s.lines.size()) * 3 + 8, y = foot + 8;
        holo::glass(c, Rect{b.x, y, b.w, h}, 1, holo::trim(), 250);
        const char* what = "What happened";
        drawCaps(c, FONT_CAP, b.x + (b.w - capsWidth(FONT_CAP, what, 1.5f)) / 2, y + 7, what, rgb(255, 211, 107), 1.5f, a);
        int ly = y + 25;
        for (const FeedLine& l : s.lines) {
            const int tw = richWidth(FONT_SM, l.text);
            const int x = tw < b.w - 28 ? b.x + (b.w - tw) / 2 : b.x + 14;
            ly += drawRich(c, FONT_SM, x, ly, b.x + b.w - 14 - x + 4, l.text, rgb(255, 224, 138), a) * lh + 3;
        }
    }

    void drawArtDeckCard(Canvas& c, const Game& g, uint32_t now, artcard::Kind k, const std::string& kindLine, bool turn) {
        if (pcHud()) {
            const int age = int(now - card_.start), a = std::min(255, 40 + age * 215 / 220);
            const int top = underStrip() + 2 + kBandH + 10;
            Rect r = artcard::fit(k, Rect{12, top, W() - 24, hintY() - top - 12 - cardSide(200).underH});
            const CardSide side = cardSide(r.w);
            r.x = side.cardX - r.w / 2;
            drawStage(c, side, r, k == artcard::Kind::Relic ? rgb(220, 190, 60) : rgb(90, 160, 240), a);
            drawCardBand(c, g, side.band, a);
            c.fillRoundRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 6, rgb(0, 0, 0), std::min(200, a));
            ArtBack b{k == artcard::Kind::Objective ? kObjectives[card_.card].kind : 0, now};
            if (turn) artcard::reveal(c, k, card_.card, r, age, now, &artBackFn, &b);
            else artcard::draw(c, k, card_.card, r, now, a, 2);
            const int la = std::max(0, std::min(255, (age - (turn ? artcard::kRevealMs - 150 : 120)) * 255 / 300));
            const uint32_t base = k == artcard::Kind::Relic ? rgb(220, 190, 60) : kObjectives[card_.card].kind == 2 ? rgb(90, 160, 240) : rgb(240, 150, 50);
            if (la > 0) drawCardBox(c, side, r.y + r.h, kindLine, base, la);
            hits::addButton(r, Btn::A);
            return;
        }
        const int age = int(now - card_.start);
        const int a = std::min(255, 40 + age * 215 / 220);
        c.fillRect(0, topH(), mapW(), H() - topH() - gameBarH(), rgb(0, 0, 0), std::min(150, age * 150 / 220));
        int top = topH() + 6;
        const int room = H() - 28 - top - 22 - 46;
        Rect r = artcard::fit(k, Rect{12, top + 22, mapW() - 24, room});
        {  // (0.91.0: on a taller layout the whole block in the middle of the room)
            const int lines = int(wrapText(FONT_XS, kindLine, mapW() - 40).size());
            const int dy = std::max(0, (H() - 28 - top - (22 + r.h + 5 + lines * 13 + 3 + 24)) / 2);
            top += dy;
            r.y += dy;
        }
        const uint32_t who = card_.player >= 0 ? pcolours::readable(pcolor(g, card_.player)) : theme::text;
        {
            TextHalo halo;
            drawTextAligned(c, FONT_SMB, 0, top, mapW(), Align::Center, card_.sub, who, a);
        }
        // a dark rim round the card
        c.fillRoundRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 6, rgb(0, 0, 0), std::min(200, a));
        ArtBack b{k == artcard::Kind::Objective ? kObjectives[card_.card].kind : 0, now};
        if (turn) artcard::reveal(c, k, card_.card, r, age, now, &artBackFn, &b);
        else {
            const int dy = age < 220 ? (220 - age) * 24 / 220 : 0;
            artcard::draw(c, k, card_.card, Rect{r.x, r.y + dy, r.w, r.h}, now, a, 2);
        }
        const int faceAt = turn ? artcard::kRevealMs - 150 : 120;
        const int la = std::max(0, std::min(255, (age - faceAt) * 255 / 300));
        const uint32_t base = k == artcard::Kind::Relic ? rgb(220, 190, 60) : kObjectives[card_.card].kind == 2 ? rgb(90, 160, 240) : rgb(240, 150, 50);
        int y = r.y + r.h + 5;
        {
            TextHalo halo;
            for (const std::string& l : wrapText(FONT_XS, kindLine, mapW() - 40)) {
                drawTextAligned(c, FONT_XS, 0, y, mapW(), Align::Center, l, mix(base, rgb(255, 255, 255), 120), la);
                y += 13;
            }
        }
        const int cx = mapW() / 2;
        const int pulse = 170 + int(85 * (0.5f + 0.5f * std::sin(float(age) / 260.f)));
        const int bw = 130, bx = cx - bw / 2, by = std::min(H() - 28 - 26, y + 3);
        c.fillRoundRect(bx, by, bw, 24, 8, shade(base, 0.4f), la);
        c.frameRoundRect(bx, by, bw, 24, 8, shade(base, 1.2f), 1, std::min(la, pulse));
        continueKey(c, bx, by, bw, la);
    }
    bool drawDeckCard(Canvas& c, const Game& g, uint32_t now) {
        const int kind = card_.kind;
        tfcards::Kind k = tfcards::Kind::ActionCard;
        tfcards::Face f;
        bool turn = true;
        std::string kindLine;
        switch (kind) {
            case 3:
            case 17:
                if (!tfcards::baseFace(tfcards::Deck::Action, card_.card, k, f)) return false;
                kindLine = kind == 17 ? keyText("Action card - new in your hand (MENU > Your cards).") : std::string("Action card - discarded once it is played.");
                break;
            case 4:
                if (!tfcards::baseFace(tfcards::Deck::Explore, card_.card, k, f)) return false;
                switch (kExploreCards[card_.card].kind) {
                    case ExploreKind::Attach: kindLine = "Attachment - it stays on the planet."; break;
                    case ExploreKind::Fragment: kindLine = "Relic fragment - kept in the play area."; break;
                    case ExploreKind::Token: kindLine = "Token - placed on the board."; break;
                    default: kindLine = std::string(exploreTypeName(kExploreCards[card_.card].type)) + " exploration."; break;
                }
                break;
            case 5:
            case 13:
                if (!tfcards::baseFace(tfcards::Deck::Relic, card_.card, k, f)) return false;
                turn = kind == 5;
                kindLine = keyText("Relic - kept in the play area (MENU > Your cards > Relics).");
                break;
            case 8:
                if (!tfcards::baseFace(tfcards::Deck::Agenda, card_.card, k, f)) return false;
                kindLine = kAgendas[card_.card].law ? "Law - if it passes, it stays in play." : "Directive - a one-time effect.";
                break;
            case 33: {  // (0.89.88) a Twilight's Fall genome / paradigm used (the leader code's moment)
                const int d = card_.card / 1000, x = card_.card % 1000;
                if (!tfcards::tfFace(d, x, k, f)) return false;
                kindLine = d == int(TfDeck::Genome) ? "Genome - exhausted until the status phase." : "Paradigm - used.";
                turn = false;  // (face up on the sheet already)
                break;
            }
            case 31: {  // (0.89.1) a Twilight's Fall card gained
                const int d = card_.card / 1000, x = card_.card % 1000;
                if (!tfcards::tfFace(d, x, k, f)) return false;
                static const char* const kWhat[4] = {"Ability", "Unit upgrade", "Genome", "Paradigm"};
                const bool hidden = card_.player >= 0 && card_.player < g.numPlayers && g.tf.veiled &&
                                    ((d == 0 && g.players[size_t(card_.player)].tf.abHidden.has(x)) ||
                                     (d == 1 && g.players[size_t(card_.player)].tf.upHidden.has(x)) ||
                                     (d == 2 && g.players[size_t(card_.player)].tf.genHidden.has(x)) ||
                                     (d == 3 && g.players[size_t(card_.player)].tf.parHidden.has(x)));
                kindLine = std::string(kWhat[d & 3]) + (hidden ? " - face down: secret, no effect until you reveal it." : keyText(" - on your faction sheet (MENU > Faction sheet)."));
                break;
            }
            case 12:
            case 18:
            case 19: {
                if (!tfcards::baseFace(tfcards::Deck::Objective, card_.card, k, f)) return false;
                const int ok = kObjectives[card_.card].kind, pts = kObjectives[card_.card].points;
                turn = kind != 12 || ok == 3;  // (a public objective scored is already face up)
                kindLine = std::string(ok == 3 ? "Secret objective" : ok == 2 ? "Public objective, stage II" : "Public objective, stage I") + " - " +
                           std::to_string(pts) + (pts == 1 ? " victory point" : " victory points") +
                           (kind == 18 ? ", newly revealed." : kind == 19 ? keyText(", new in your hand (MENU > Objectives).") : ".");
                break;
            }
            default: return false;
        }
        // (0.89.93) Mobius's cards: a public objective first revealed, a relic gained or used - his animated pixel card
        if ((kind == 18 && kObjectives[card_.card].kind != 3 && artcard::has(artcard::Kind::Objective, card_.card)) ||
            ((kind == 5 || kind == 13) && artcard::has(artcard::Kind::Relic, card_.card))) {
            drawArtDeckCard(c, g, now, kind == 18 ? artcard::Kind::Objective : artcard::Kind::Relic, kindLine, turn);
            return true;
        }
        const int age = int(now - card_.start);
        const int a = std::min(255, 40 + age * 215 / 220);
        if (!pcHud()) c.fillRect(0, topH(), mapW(), H() - topH() - gameBarH(), rgb(0, 0, 0), std::min(150, age * 150 / 220));
        if (pcHud()) {  // (whose card it is above, what happened beside it)
            const int top = underStrip() + 2 + kBandH + 10, room = hintY() - top - 12 - cardSide(200).underH;
            int w = std::min(tfcards::landscape(k) ? 400 : 290, mapW() - 24), h = tfcards::faceHeight(k, f, w);
            while (h > room && w > 140) h = tfcards::faceHeight(k, f, w -= 6);
            const CardSide side = cardSide(w);
            const Rect r{side.cardX - w / 2, top + (room - h) / 2, w, h};
            drawStage(c, side, r, tfcards::kindColour(k), a);
            drawCardBand(c, g, side.band, a);
            if (turn) tfcards::reveal(c, k, f, r, age, now);
            else tfcards::face(c, k, f, Rect{r.x, r.y + (age < 220 ? (220 - age) * 24 / 220 : 0), r.w, r.h}, now, a);
            const int la = std::max(0, std::min(255, (age - (turn ? tfcards::kRevealMs - 150 : 120)) * 255 / 300));
            if (la > 0) drawCardBox(c, side, r.y + r.h, kindLine, tfcards::kindColour(k), la);
            hits::addButton(r, Btn::A);
            return true;
        }
        // the card: as large as fits between the line above it and the two under it (a long agenda makes a taller card)
        int top = topH() + 6;
        const int room = H() - 28 - top - 22 - 46;
        int lw = 250, lh = 350;
        tfcards::faceLayout(k, f, lw, lh);
        const float capW = 228.f * float(H()) / 480.f;  // (0.91.0: on a taller layout the card keeps its share of the screen)
        const float s = std::min({capW / 250.f, float(room) / float(lh), float(mapW() - 24) / float(lw)});
        const int w = int(float(lw) * s), h = tfcards::faceHeight(k, f, w);
        const int cx = mapW() / 2;
        {  // (... and the whole block - who, the card, its kind, Continue - in the middle of the room)
            const int lines = int(wrapText(FONT_XS, kindLine, mapW() - 40).size());
            const int block = 22 + h + 5 + lines * 13 + 3 + 24;
            top += std::max(0, (H() - 28 - top - block) / 2);
        }
        const Rect r{cx - w / 2, top + 22, w, h};
        const uint32_t who = card_.player >= 0 ? pcolours::readable(pcolor(g, card_.player)) : theme::text;
        {
            TextHalo halo;
            drawTextAligned(c, FONT_SMB, 0, top, mapW(), Align::Center, card_.sub, who, a);
        }
        if (turn) tfcards::reveal(c, k, f, r, age, now);
        else tfcards::face(c, k, f, Rect{r.x, r.y + (age < 220 ? (220 - age) * 24 / 220 : 0), r.w, r.h}, now, a);
        // under it, once the face is up: what kind of card, and Continue
        const int faceAt = turn ? tfcards::kRevealMs - 150 : 120;
        const int la = std::max(0, std::min(255, (age - faceAt) * 255 / 300));
        const uint32_t base = tfcards::kindColour(k);
        int y = r.y + r.h + 5;
        {
            TextHalo halo;
            for (const std::string& l : wrapText(FONT_XS, kindLine, mapW() - 40)) {
                drawTextAligned(c, FONT_XS, 0, y, mapW(), Align::Center, l, mix(base, rgb(255, 255, 255), 120), la);
                y += 13;
            }
        }
        const int pulse = 170 + int(85 * (0.5f + 0.5f * std::sin(float(age) / 260.f)));
        const int bw = 130, bx = cx - bw / 2, by = std::min(H() - 28 - 26, y + 3);
        c.fillRoundRect(bx, by, bw, 24, 8, shade(base, 0.4f), la);
        c.frameRoundRect(bx, by, bw, 24, 8, shade(base, 1.2f), 1, std::min(la, pulse));
        continueKey(c, bx, by, bw, la);
        return true;
    }

    void drawHeldCard(Canvas& c, const Game& g, uint32_t now) {
        if (drawDeckCard(c, g, now)) return;  // (0.89.0: the cards in the new style)
        static const uint32_t kDeckCol[4] = {rgb(80, 130, 220), rgb(210, 80, 70), rgb(80, 180, 100), rgb(150, 130, 190)};
        // kinds: 3 action card, 4 exploration, 5 relic gained, 8 agenda, 12 secret objective
        // scored, 13 relic used, 14 agenda ruling, 15 component action (0.16.0: owner - cards
        // shown large when used, until A)
        const int kind = card_.kind;
        const bool relic = kind == 5 || kind == 13;
        const bool agenda = kind == 8;
        const bool ruling = kind == 14, action = kind == 3 || kind == 17, secret = kind == 12 || kind == 18 || kind == 19, comp = kind == 15,
                   leader = kind == 16;
        if (drawExploreReveal(c, now)) return;
        const uint32_t base = agenda || ruling ? agendaColor(card_.card)
                              : relic          ? rgb(200, 160, 60)
                              : action         ? rgb(210, 70, 60)
                              : secret         ? (kObjectives[card_.card].kind == 3   ? rgb(200, 60, 80)
                                                  : kObjectives[card_.card].kind == 2 ? rgb(70, 120, 220)
                                                                                      : rgb(215, 165, 55))
                              : comp           ? rgb(70, 150, 210)
                              : leader         ? (kLeaders[card_.card].type == 0   ? rgb(90, 170, 120)
                                                  : kLeaders[card_.card].type == 1 ? rgb(90, 140, 210)
                                                                                   : rgb(200, 150, 60))
                                               : kDeckCol[int(kExploreCards[card_.card].type)];
        const int age = int(now - card_.start) - (revealed(kind) ? kExploreReveal : 0);
        const int a = std::min(255, 60 + age * 195 / 200);
        int w = agenda || ruling || comp ? 380 : 360;
        std::vector<std::string> textLines;
        // (0.81.0: Absol's Agendas carry long texts - a wider card and a smaller font when the text wouldn't fit)
        const FontData* tf = &FONT_MD;
        auto wrapAll = [&]() {
        textLines.clear();
        if (ruling || comp) {
            textLines = wrapText(*tf, card_.text, w - 36);
        } else if (action) {
            textLines = wrapText(*tf, actionCardText(card_.card), w - 36);
        } else if (secret) {
            textLines = wrapText(*tf, objectiveSummary(card_.card), w - 36);
        } else if (leader) {
            textLines = wrapText(*tf, leaderText(card_.card), w - 36);
        } else if (agenda) {
            const bool fa = kAgendas[card_.card].elect == Elect::ForAgainst;
            textLines = wrapText(*tf, std::string(fa ? "For: " : "") + agendaText(card_.card, false), w - 36);
            if (fa) {
                textLines.push_back("");
                for (const std::string& l : wrapText(*tf, std::string("Against: ") + agendaText(card_.card, true), w - 36))
                    textLines.push_back(l);
            }
        } else {
            textLines = wrapText(*tf, relic ? relicText(card_.card) : exploreText(card_.card), w - 36);
        }
        };
        wrapAll();
        if (agenda || ruling) {  // the text's room: the screen minus the card's frame, title, notes and button
            const int budget = H() - topH() - gameBarH() - 16 - 175 - (card_.title.size() > 28 ? 26 : 0);
            auto fits = [&]() { return int(textLines.size()) * (tf->lineHeight + 2) <= budget; };
            if (!fits()) {
                w = std::max(w, std::min(470, mapW() - 16));
                wrapAll();
            }
            if (!fits()) {
                tf = &FONT_SM;
                wrapAll();
            }
            if (!fits()) {
                tf = &FONT_XS;
                wrapAll();
            }
        }
        auto titleLines = wrapText(FONT_LG, card_.title, w - 32);
        auto subLines = wrapText(FONT_SMB, card_.sub, w - 32);
        std::string kindLine;
        if (ruling) {
            const bool rejected = card_.text.compare(0, 13, "Against wins.") == 0 || card_.text.find("Deadly Plot") != std::string::npos;
            kindLine = !kAgendas[card_.card].law ? "Directive - resolved now."
                       : rejected                ? "The law does not pass."
                                                 : keyText("Law - it stays in play (MENU > Laws).");
        } else if (action) {
            kindLine = kind == 17 ? keyText("Action card - new in your hand (MENU > Your cards).") : std::string("Action card - discarded once it is played.");
        } else if (secret) {
            const int pts = kObjectives[card_.card].points;
            const int ok = kObjectives[card_.card].kind;
            kindLine = std::string(ok == 3 ? "Secret objective" : ok == 2 ? "Public objective, stage II" : "Public objective, stage I") +
                       " - " + std::to_string(pts) + (pts == 1 ? " victory point" : " victory points") +
                       (kind == 18 ? ", newly revealed." : kind == 19 ? keyText(", new in your hand (MENU > Objectives).") : ".");
        } else if (comp) {
            kindLine = "Component action - it takes the player's action for this turn.";
        } else if (leader) {
            const int lt = kLeaders[card_.card].type;
            kindLine = lt == 0 ? "Agent - exhausted until the status phase readies it."
                       : lt == 1 ? "Commander - always on once unlocked."
                                 : "Hero - purged once it has been used.";
        } else if (agenda) {
            kindLine = kAgendas[card_.card].law ? "Law - if it passes, it stays in play." : "Directive - a one-time effect.";
        } else if (!relic) {
            switch (kExploreCards[card_.card].kind) {
                case ExploreKind::Attach: kindLine = "Attachment - it stays on the planet."; break;
                case ExploreKind::Fragment: kindLine = "Relic fragment - kept in the play area."; break;
                case ExploreKind::Token: kindLine = "Token - placed on the board."; break;
                default: break;
            }
        } else {
            kindLine = keyText("Relic - kept in the play area (MENU > Your cards > Relics).");
        }
        auto kindLines = wrapText(FONT_XS, kindLine, w - 32);
        int h = 12 + 30 + 10 + int(titleLines.size()) * 26 + 8 + int(textLines.size()) * (tf->lineHeight + 2) + 10 +
                int(kindLines.size()) * 14 + 8 + int(subLines.size()) * 17 + 34;
        if (pcHud()) {  // (the PC interface: the same as the cards - whose it is above, the words on a plate, what happened beside it)
            const CardSide side = cardSide(w);
            const int lh = tf->lineHeight + 2, ph = 48 + (leader ? 52 : 0) + int(titleLines.size()) * 24 + int(textLines.size()) * lh + 22;
            const int top = side.band.y + side.band.h + 10, room = hintY() - top - 12 - side.underH;
            const Rect p{side.cardX - w / 2, top + std::max(0, (room - ph) / 2), w, std::min(ph, room)};
            drawStage(c, side, p, base, a);
            drawCardBand(c, g, side.band, a);
            holo::glass(c, p, 1, base, 250);
            c.fillRect(p.x + 1, p.y + 1, p.w - 2, 24, shade(base, 0.6f), a);
            std::string what = agenda ? std::string("Agenda \xC2\xB7 ") + (kAgendas[card_.card].law ? "law" : "directive")
                               : ruling ? "Agenda ruling" : relic ? "Relic" : action ? "Action card" : secret ? "Objective" : comp ? "Component action"
                               : leader ? (kLeaders[card_.card].type == 0 ? "Agent" : kLeaders[card_.card].type == 1 ? "Commander" : "Hero") : "Exploration";
            drawCaps(c, FONT_CAPB, p.x + (p.w - capsWidth(FONT_CAPB, what, 1.6f)) / 2, p.y + 5, what, theme::text, 1.6f, a);
            int y = p.y + 38;
            if (leader && kLeaders[card_.card].faction >= 0) {
                drawFactionIcon(c, kLeaders[card_.card].faction, p.x + p.w / 2 - 22, y - 4, 44, a);
                y += 50;
            }
            for (const std::string& l : titleLines) {
                drawTextAligned(c, FONT_LG, p.x, y, p.w, Align::Center, l, theme::text, a);
                y += 24;
            }
            y += 6;
            for (const std::string& l : textLines) {
                if (y + tf->lineHeight > p.y + p.h - 4) break;
                drawTextAligned(c, *tf, p.x, y, p.w, Align::Center, l, rgb(214, 224, 236), a);
                y += lh;
            }
            drawCardBox(c, side, p.y + p.h, kindLine, base, a);
            hits::addButton(p, Btn::A);
            return;
        }
        Rect r{(mapW() - w) / 2, topH() + std::max(8, (H() - 120 - h) / 2), w, h};
        c.fillRect(0, topH(), mapW(), H() - topH() - gameBarH(), rgb(0, 0, 0), a * 110 / 255);
        c.fillRoundRect(r.x - 4, r.y - 4, r.w + 8, r.h + 8, 14, rgb(0, 0, 0), a * 160 / 255);
        c.fillRoundRect(r.x, r.y, r.w, r.h, 12, shade(base, 0.25f), a);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 12, shade(base, 1.3f), 3, a);
        std::string head = agenda   ? std::string("Agenda \xC2\xB7 ") + (kAgendas[card_.card].law ? "law" : "directive")
                           : ruling ? "Agenda ruling"
                           : relic  ? "RELIC"
                           : action ? "Action card"
                           : secret ? (kObjectives[card_.card].kind == 3 ? "Secret objective" : "Public objective")
                           : comp   ? "Component action"
                           : leader ? (kLeaders[card_.card].type == 0 ? "Agent" : kLeaders[card_.card].type == 1 ? "Commander" : "Hero")
                                    : std::string(exploreTypeName(kExploreCards[card_.card].type)) + " exploration";
        for (char& ch : head) ch = char(std::toupper(static_cast<unsigned char>(ch)));
        c.fillRoundRect(r.x + 6, r.y + 6, r.w - 12, 30, 9, shade(base, 0.7f), a);
        drawTextAligned(c, FONT_MDB, r.x, r.y + 12, r.w, Align::Center, head, theme::text, a);
        if (const char* ic = agenda || ruling ? "agenda" : action ? "action_card" : secret ? "secret" : relic ? "relic"
                             : leader                                                       ? nullptr
                                                                                  : cardIcon(card_.kind, card_.card)) {
            icons::draw(c, ic, r.x + 12, r.y + 9, 24, a);
            icons::draw(c, ic, r.x + r.w - 36, r.y + 9, 24, a);
        }
        int y = r.y + 12 + 30 + 10;
        for (const std::string& l : titleLines) {
            drawTextAligned(c, FONT_LG, r.x, y, r.w, Align::Center, l, theme::text, a);
            y += 26;
        }
        y += 8;
        for (const std::string& l : textLines) {
            drawTextAligned(c, *tf, r.x, y, r.w, Align::Center, l, rgb(232, 226, 210), a);
            y += tf->lineHeight + 2;
        }
        y += 10;
        for (const std::string& l : kindLines) {
            drawTextAligned(c, FONT_XS, r.x, y, r.w, Align::Center, l, shade(base, 1.5f), a);
            y += 14;
        }
        y += 8;
        uint32_t who = card_.player >= 0 ? pcolours::readable(pcolor(g, card_.player)) : theme::text;
        for (const std::string& l : subLines) {
            drawTextAligned(c, FONT_SMB, r.x, y, r.w, Align::Center, l, who, a);
            y += 17;
        }
        // "A  Continue" button, gently pulsing
        int pulse = 170 + int(85 * (0.5f + 0.5f * std::sin(float(age) / 260.f)));
        int bw = 130, bx = r.x + (r.w - bw) / 2, by = r.y + r.h - 32;
        c.fillRoundRect(bx, by, bw, 24, 8, shade(base, 0.55f), a);
        c.frameRoundRect(bx, by, bw, 24, 8, shade(base, 1.4f), 1, std::min(a, pulse));
        continueKey(c, bx, by, bw, a);
    }

    // (0.74.0) an A.I. seat playing its options out: a small marker under the top bar, centred over the map
    void drawThinking(Canvas& c, const Game& g, uint32_t now) {
        const int q = session_->thinking();
        if (q < 0 || q >= g.numPlayers) {
            thinkSince_ = 0;
            return;
        }
        if (thinkSince_ == 0) thinkSince_ = now;
        const int age = int(now - thinkSince_);
        if (age < 250) return;  // (a quick choice shows nothing)
        const int a = std::min(255, (age - 250) * 255 / 200);
        const std::string text = playerName(g, q) + " (A.I.) is thinking";
        const int tw = textWidth(FONT_SM, text) + 47, x = (mapW() - tw) / 2, y = underStrip();
        c.fillRoundRect(x, y, tw, 20, 10, rgb(10, 14, 26), a * 225 / 255);
        c.frameRoundRect(x, y, tw, 20, 10, pcolor(g, q), 1, a);
        c.fillCircle(float(x + 12), float(y + 10), 4.f, pcolor(g, q), a);
        drawText(c, FONT_SM, x + 22, y + 3, text, theme::text, a);
        for (int k = 0; k < 3; ++k) {  // the dots
            const int on = (int(now / 300) % 4) > k ? 255 : 70;
            c.fillCircle(float(x + tw - 14 + k * 5 - 5), float(y + 14), 1.5f, theme::text, a * on / 255);
        }
    }
    uint32_t thinkSince_ = 0;

    // (0.91.19) online: whose answer the game waits for (a friend, the host, a computer player on the host's computer), or the
    // host lost - the game can't go on here then
    void drawOnline(Canvas& c, const Game& g, uint32_t now) {
        if (!session_->online()) return;
        const std::string lost = session_->onlineLost();
        if (!lost.empty() && !session_->over()) {
            const int w = std::min(460, c.width() - 20), x = (c.width() - w) / 2, y = underStrip() + 2;
            const std::vector<std::string> lines = wrapText(FONT_SM, lost, w - 28);
            const std::vector<std::string> how =
                wrapText(FONT_XS, keyText("MENU > Leave the game. While the host keeps the game open, join again with the same code - a computer "
                                          "player plays your seat until you're back."), w - 28);
            const int h = 44 + int(lines.size()) * 15 + 8 + int(how.size()) * 13 + 10;
            c.fillRoundRect(x, y, w, h, 10, rgb(30, 8, 12), 235);
            c.frameRoundRect(x, y, w, h, 10, theme::red, 2);
            drawTextAligned(c, FONT_MDB, x, y + 10, w, Align::Center, "Disconnected from the host", theme::red);
            int ly = y + 34;
            for (const std::string& l : lines) {
                drawTextAligned(c, FONT_SM, x, ly, w, Align::Center, l, theme::text);
                ly += 15;
            }
            ly += 8;
            for (const std::string& l : how) {
                drawTextAligned(c, FONT_XS, x, ly, w, Align::Center, l, theme::dim);
                ly += 13;
            }
            return;
        }
        std::string text;
        uint32_t col = theme::cyan;
        const ti::Engine& e = session_->engine();
        const int q = session_->waitingForRemote();
        const int dp = e.waiting() ? e.decision().player : -1;
        auto nameOf = [&](int seat) {
            std::string n = session_->onlineName(seat);
            return n.empty() ? std::string("a friend") : n;
        };
        if (session_->catchingUp()) text = "Catching up with the host's game";
        else if (dp >= 0 && session_->onlineHeld(dp)) {  // (0.91.27) a dropped friend's seat: the host's computer plays it
            text = nameOf(dp) + " dropped out \xC2\xB7 the computer plays " + playerName(g, dp) + " until they're back";
            col = pcolor(g, dp);
        } else if (q >= 0) {
            std::string name = session_->onlineName(q);
            if (name.empty()) name = "a friend";
            text = "Waiting for " + name + " (" + playerName(g, q) + ")" + (session_->onlinePresent(q) ? "" : " to reconnect");
            if (session_->canTakeBack()) text = name + " (" + playerName(g, q) + ") is considering your offer";  // (0.91.27)
            col = pcolor(g, q);
        } else if (session_->onlineClient() && e.waiting() && e.decision().player >= 0 && e.decision().player != session_->onlineSeat() &&
                   !session_->isHumanSeat(e.decision().player)) {
            text = playerName(g, e.decision().player) + " (A.I.) is playing on the host's computer";
            col = pcolor(g, e.decision().player);
        }
        if (text.empty()) {
            remoteSince_ = 0;
            // (0.91.27) "Every screen marks the seat as played by the computer until they return": a quiet line while any is
            if (session_->humanToAnswer() || dp == session_->onlineSeat()) return;  // (your own question's panel is up there)
            std::string held;
            for (int s = 0; s < g.numPlayers; ++s)
                if (session_->onlineHeld(s)) held += std::string(held.empty() ? "" : ", ") + nameOf(s) + " (" + playerName(g, s) + ")";
            if (held.empty()) return;
            held = "Computer playing for " + held;
            const int tw = std::min(mapW() - 20, textWidth(FONT_XS, held) + 24), x = (mapW() - tw) / 2, y = underStrip();
            c.fillRoundRect(x, y, tw, 16, 8, rgb(10, 14, 26), 200);
            c.frameRoundRect(x, y, tw, 16, 8, rgb(240, 180, 80), 1, 200);
            drawTextAligned(c, FONT_XS, x, y + 2, tw, Align::Center, fitText(FONT_XS, held, tw - 12), rgb(240, 180, 80));
            return;
        }
        if (remoteSince_ == 0) remoteSince_ = now;
        const int age = int(now - remoteSince_);
        if (age < 600) return;  // (a quick answer shows nothing)
        const int a = std::min(255, (age - 600) * 255 / 200);
        const int tw = textWidth(FONT_SM, text) + 47, x = (mapW() - tw) / 2, y = underStrip();
        c.fillRoundRect(x, y, tw, 20, 10, rgb(10, 14, 26), a * 225 / 255);
        c.frameRoundRect(x, y, tw, 20, 10, col, 1, a);
        c.fillCircle(float(x + 12), float(y + 10), 4.f, col, a);
        drawText(c, FONT_SM, x + 22, y + 3, text, theme::text, a);
        for (int k = 0; k < 3; ++k) {
            const int on = (int(now / 300) % 4) > k ? 255 : 70;
            c.fillCircle(float(x + tw - 14 + k * 5 - 5), float(y + 14), 1.5f, theme::text, a * on / 255);
        }
    }
    uint32_t remoteSince_ = 0;
    int notesSeen_ = 0;
    // (0.91.19) the quick messages (MENU > Chat; 0.91.35 typed messages first): no typing needed on a controller or the Steam Deck
    static const std::vector<std::string>& quickMessages() {
        static const std::vector<std::string> m = {"Good luck, have fun!", "Your turn!", "One moment, please.", "Back in a minute.",
                                                   "Let's make a deal.", "No deal, sorry.", "Well played!", "Good game!"};
        return m;
    }
    int chatSel_ = 0;  // (0.91.35: 0 = type a message, then the quick ones)
    kbd::Keyboard chatKeys_;  // (0.91.35) typed chat - always there in an online game

    void drawToast(Canvas& c, uint32_t now) {
        if (toastUntil_ == 0 || int32_t(now - toastUntil_) >= 0) return;
        int a = fadeAlpha(now, toastStart_, toastUntil_);
        auto lines = wrapText(FONT_SM, toast_, 380);
        int h = int(lines.size()) * 16 + 10;
        int y = hintY() - 70 - h;
        c.fillRoundRect(20, y, 390, h, 8, rgb(10, 14, 26), a * 235 / 255);
        c.frameRoundRect(20, y, 390, h, 8, toastColor_, 2, a);
        int ty = y + 5;
        for (const std::string& l : lines) {
            drawText(c, FONT_SM, 30, ty, l, toastColor_, a);
            ty += 16;
        }
    }

    // ------------------------------------------------------------- panels
    // ---- the PC interface's bars and lists (the revamp of 2026-12, boards HUDWatch / HUDTurn)
    // how far down something shown in the middle of the map's top starts: under the row of screen buttons while it is there
    int underStrip() const { return pcHud() && strip_.on ? strip_.y + strip_.h + 5 : topH() + 6; }
    void drawTopBarPc(Canvas& c, const Game& g, uint32_t now) {
        const int th = topH();
        holo::metal(c, Rect{0, 0, W(), th});
        hits::addPanel(Rect{0, 0, W(), th});
        const bool tall = th >= 30;
        const int ty = (th - FONT_SM.lineHeight) / 2, cy = th / 2;
        // the right end: the menu, the points, then what you have
        int x = W() - 8;
        {
            const int kw = holo::keyWidth("MENU"), mw = textWidth(FONT_SM, "Menu");
            const int x0 = x - mw - 6 - kw;
            holo::key(c, x0, cy - 7, "MENU");
            drawText(c, FONT_SM, x0 + kw + 6, ty, "Menu", theme::dim);
            hits::addButton(Rect{x0 - 4, 2, mw + kw + 14, th - 5}, Btn::Menu);
            x = x0 - 14;
        }
        const int rightEnd = x;
        int rightStart = x;
        const int h = session_->seat();
        // the left end: where the game is, whose turn, who is next
        const std::string where = g.draft.active ? "Galaxy setup \xC2\xB7 tile " + std::to_string(std::min<int>(g.draft.placed + 1, g.draft.total)) + " of " +
                                                       std::to_string(g.draft.total)
                                                 : "Round " + std::to_string(g.round) + " \xC2\xB7 " + phaseName(g.phase);
        const int lw = capsWidth(FONT_CAPB, where, 1.2f);
        drawCaps(c, FONT_CAPB, 10, (th - FONT_CAPB.lineHeight) / 2, where, holo::trim(), 1.2f);
        std::string mid;
        uint32_t midCol = holo::tintText();
        if (session_->humanToAnswer()) {
            mid = g.activePlayer == session_->human() ? "Your turn" : "Your decision";
        } else if (g.activePlayer >= 0) {
            mid = playerName(g, g.activePlayer) + "'s turn";
            midCol = pcolours::readable(pcolor(g, g.activePlayer));
        } else if (session_->engine().waiting()) {
            mid = playerName(g, session_->engine().decision().player) + " is deciding";
            midCol = pcolours::readable(pcolor(g, session_->engine().decision().player));
        }
        const bool waiting = waitingInAgenda(g);
        if (!waiting) waitSince_ = 0;
        const std::string next = nextPlayerName();
        const int leftNeed = 10 + lw + 14 + (waiting ? textWidth(FONT_XS, waitText()) + 26 : textWidth(FONT_SM, mid));
        const int nextW = next.empty() ? 0 : textWidth(FONT_SM, " \xC2\xB7 next: " + next);
        if (h >= 0 && h < g.numPlayers) {
            const Player& p = g.players[h];
            // the points
            const std::string vp = std::to_string(p.vp) + " / " + std::to_string(g.vpGoal) + " VP";
            const int vw = textWidth(FONT_MDB, vp);
            x -= vw;
            drawText(c, FONT_MDB, x, (th - FONT_MDB.lineHeight) / 2, vp, holo::trim());
            pointsRect_ = Rect{x - 4, 2, vw + 8, th - 4};
            x -= tall ? 14 : 10;
            // each thing: its picture, its number, a word where there is room
            struct Stat {
                int kind;  // 0-2 command tokens (tactic, fleet, strategy), 3 trade goods, 4 commodities, 5 action cards
                std::string n;
                const char* word;
            };
            const Stat stats[6] = {{0, std::to_string(p.tactic), "tactic"},
                                   {1, std::to_string(p.fleet), "fleet"},
                                   {2, std::to_string(p.strategy), "strategy"},
                                   {3, std::to_string(p.tradeGoods), ""},
                                   {4, std::to_string(p.commodities) + "/" + std::to_string(commodityValue(g, p)), ""},
                                   {5, std::to_string(p.actionCards.size()), ""}};
            const int pic = tall ? 18 : 15, gap = tall ? 11 : 8;
            auto width = [&](bool words) {
                int w = 0;
                for (const Stat& s : stats) w += pic + 4 + textWidth(FONT_SMB, s.n) + (words && *s.word ? textWidth(FONT_XS, s.word) + 4 : 0) + gap;
                return w;
            };
            const std::string name = playerName(g, h);
            const int em = tall ? 22 : 17, nameW = em + 6 + textWidth(FONT_SMB, name) + 16;
            const int room = x - leftNeed - 16;
            const bool words = width(true) + nameW + nextW <= room, showName = width(words) + nameW <= room;
            const int tokenEnd = x;
            int tokenStart = x;
            for (int k = 5; k >= 0; --k) {
                const Stat& s = stats[k];
                if (words && *s.word) {
                    x -= textWidth(FONT_XS, s.word);
                    drawText(c, FONT_XS, x, (th - FONT_XS.lineHeight) / 2 + 1, s.word, theme::dim);
                    x -= 4;
                }
                x -= textWidth(FONT_SMB, s.n);
                drawText(c, FONT_SMB, x, (th - FONT_SMB.lineHeight) / 2, s.n, theme::text);
                x -= 4 + pic;
                if (s.kind <= 2) cards::commandToken(c, p.faction, pcolor(g, h), x + pic / 2, cy, pic, 255, s.kind == 1);
                else if (s.kind == 3) icons::draw(c, "trade_good", x + 1, cy - (pic - 2) / 2, pic - 2);
                else if (s.kind == 4) icons::draw(c, "commodity", x + 1, cy - (pic - 2) / 2, pic - 2);
                else icons::draw(c, "action_card", x + 1, cy - (pic - 2) / 2, pic - 2);
                x -= gap;
                if (k == 3) tokenStart = x;
            }
            (void)tokenEnd;
            tokensRect_ = Rect{x + gap - 3, 2, tokenStart - x - gap + 6, th - 4};
            if (showName) {
                c.vline(x + gap / 2 - 1, 6, th - 8, theme::border);
                x -= textWidth(FONT_SMB, name) + 6;
                drawText(c, FONT_SMB, x, (th - FONT_SMB.lineHeight) / 2, name, theme::text);
                x -= em + 5;
                drawFactionIcon(c, p.faction, x, cy - em / 2, em);
                x -= 8;
            }
            rightStart = x;
        } else {
            pointsRect_ = tokensRect_ = Rect{};
            rightStart = rightEnd;
        }
        const int mx = 10 + lw + 14;
        int leftEnd = mx;
        if (!waiting) {
            const std::string shown = fitText(FONT_SM, mid, std::max(40, rightStart - mx - 10));
            leftEnd = mx + drawText(c, FONT_SM, mx, ty, shown, midCol);
            if (!next.empty() && leftEnd + nextW < rightStart - 8)
                leftEnd += drawText(c, FONT_SM, leftEnd, ty, " \xC2\xB7 next: " + next, theme::dim);
        } else if (!info_) {
            drawWaitTag(c, mx - 6, rightStart - 6, now);
        }
        // the row of screen buttons under the bar (once a mouse is used)
        strip_ = Strip{};
        if (mouseSeen_ || pop_.on) layoutStrip(0, W(), kBarBtns + 1 + (monBtn() ? 1 : 0) + (g.events ? 1 : 0));
        eventsBtn_ = Rect{};
        if (strip_.on && g.events) eventsBtn_ = strip_.btn(strip_.n - 1);
        else if (g.events && !waiting) {  // (a controller: the events' button in the bar)
            const std::string label = "Galactic Events";
            const int bw = textWidth(FONT_SM, label) + 18;
            if (rightStart - leftEnd >= bw + 20) {
                eventsBtn_ = Rect{leftEnd + (rightStart - leftEnd - bw) / 2, 3, bw, th - 8};
                holo::button(c, eventsBtn_, label, "", eventsOpen_ ? holo::Btn_::On : holo::Btn_::Plain);
            }
        }
        decisionPanelTop() = underStrip();
    }

    // Everyone in turn order: colour, emblem, strategy card, name, what they are doing, what they have, points. Returns its height.
    int drawOutliner(Canvas& c, const Game& g, int maxH) {
        const std::vector<int> order = initiativeOrder(g);
        const int n = int(order.size());
        const Rect r0{mapW() + 4, underStripRight(), W() - mapW() - 8, 0};
        const int capH = H() >= 540 ? holo::kCapH : 18;
        const int rowH = std::max(22, std::min(39, (maxH - capH) / std::max(1, n)));
        const bool three = rowH >= 36, two = rowH >= 25;
        const Rect r{r0.x, r0.y, r0.w, capH + rowH * n + 2};
        holo::caption(c, Rect{r.x, r.y, r.w, capH}, g.phase == Phase::Strategy ? "Turn order" : "Initiative", "VP");
        holo::glass(c, Rect{r.x, r.y + capH, r.w, r.h - capH}, 0, 0, 205);
        const fog::View* fv = session_->fogView();
        (void)fv;
        int y = r.y + capH + 1;
        for (int q : order) {
            const Player& pl = g.players[size_t(q)];
            const uint32_t col = pcolor(g, q);
            const Rect row{r.x + 1, y, r.w - 2, rowH - 1};
            const bool active = q == g.activePlayer;
            if (active) holo::row(c, row);
            else c.hline(row.x + 6, row.x + row.w - 6, y + rowH - 1, holo::tint(), 34);
            c.fillRect(row.x, y, 4, rowH - 1, col);
            const int a = pl.passed || pl.eliminated ? 130 : 255;
            const int em = std::min(three ? 22 : 18, rowH - 6);
            drawFactionIcon(c, pl.faction, row.x + 8, y + (rowH - em) / 2, em, a);
            int x = row.x + 8 + em + 5;
            // the strategy cards: small, side by side (two in a small game)
            const int cw = three ? 26 : 22;
            int shown = 0;
            for (int8_t cd : pl.cards) {
                if (shown == 2) break;
                const bool used = (pl.cardsUsed >> cd) & 1;
                const int w = pl.cards.size() > 1 ? cw - 5 : cw, ch = cards::strategyHeight(w);
                cards::strategy(c, cd, x, y + (rowH - ch) / 2, w, used || pl.passed ? 120 : 255);
                x += w + 3;
                ++shown;
            }
            if (!shown) x += cw + 3;
            x += 2;
            const int right = row.x + row.w - 8;
            const std::string vp = std::to_string(pl.vp);
            drawTextAligned(c, FONT_MDB, right - 40, y + (rowH - FONT_MDB.lineHeight) / 2, 40, Align::Right, vp, theme::text, a);
            const int room = right - textWidth(FONT_MDB, vp) - 6 - x;
            const std::string name = playerName(g, q) + (q == session_->seat() ? " \xC2\xB7 you" : "");
            const bool tyrant = tfOn(g) && q == g.tf.tyrant;
            const std::string shownName = fitText(FONT_SMB, name, room - (tyrant ? 26 : q == g.speaker ? 12 : 0));
            const int ny = three ? y + 1 : two ? y : y + (rowH - FONT_SMB.lineHeight) / 2;
            int nx = x + drawText(c, FONT_SMB, x, ny, shownName, pl.passed ? theme::dim : active ? rgb(255, 255, 255) : pcolours::readable(col));
            if (q == g.speaker) nx += 4 + drawText(c, FONT_XS, nx + 4, ny + 1, "\xE2\x98\x85", holo::trim());
            if (tyrant) drawTyrantToken(c, float(nx + 14), float(ny + 1), 22.f, a, 0);
            if (q < int(leagueNames_.size()) && !leagueNames_[size_t(q)].empty() && right - 40 - nx > 40)  // (a rival commander)
                drawText(c, FONT_XS, nx + 6, ny + 2, fitText(FONT_XS, leagueNames_[size_t(q)], x + room - nx - 6), theme::dim);
            if (!two) {
                y += rowH;
                continue;
            }
            // what they are doing
            std::string doing;
            for (int8_t cd : pl.cards)
                if (int(doing.size()) < 24) doing += (doing.empty() ? "" : ", ") + std::to_string(cd + 1) + " " + strategyName(cd);
            const char* state = pl.eliminated ? "eliminated" : pl.passed ? "passed" : active ? (q == session_->seat() ? "your turn" : "taking a turn")
                                : playerName(g, q) == nextPlayerName() ? "next" : q == g.speaker ? "speaker" : "";
            if (*state) doing += (doing.empty() ? "" : " \xC2\xB7 ") + std::string(state);
            if (three) drawText(c, FONT_XS, x, y + 14, fitText(FONT_XS, doing.empty() ? "-" : doing, room), theme::dim, a);
            // what they have
            const int sy = three ? y + 25 : y + 13;
            int sx = x;
            auto stat = [&](const char* icon, const std::string& v) {
                icons::draw(c, icon, sx, sy + 1, 10, a);
                sx += 13;
                sx += drawText(c, FONT_XS, sx, sy - 1, v, theme::dim, a) + 8;
            };
            stat("trade_good", std::to_string(pl.tradeGoods));
            stat("commodity", std::to_string(pl.commodities) + "/" + std::to_string(commodityValue(g, pl)));
            stat("action_card", std::to_string(pl.actionCards.size()));
            y += rowH;
        }
        return r.h;
    }
    int underStripRight() const { return topH() + 6; }  // (the right column starts under the bar: the screen buttons are in the middle)

    // The public objectives pinned at the map's left (board HUDTurn: "Go ahead and add the text"): each one's card, name, words,
    // points and who has scored it. The Objectives button pins and unpins them, X opens all of them.
    // the card itself, small: drawn at the size its words fit (60 x 90), shrunk as a picture, kept
    static constexpr int kMiniW = 30, kMiniH = 45;
    std::map<int, std::unique_ptr<Canvas>> mini_;
    int miniGen_ = -1;
    void miniObjective(Canvas& c, int o, int x, int y) {
        const int gen = Canvas::scaleGeneration() * 64 + int(c.scale() * 8.f);
        if (gen != miniGen_) mini_.clear(), miniGen_ = gen;
        std::unique_ptr<Canvas>& m = mini_[o];
        if (!m) {
            const int pw = c.S(kMiniW), ph = c.S(kMiniH), k = 3;
            Canvas big(60, 90, float(pw * k) / 60.f, pw * k, ph * k);
            big.clear(mix(rgb(6, 12, 22), holo::tint(), 16));
            cards::objective(big, o, Rect{0, 0, 60, 90});
            m = std::make_unique<Canvas>(kMiniW, kMiniH, float(pw) / float(kMiniW), pw, ph);
            for (int j = 0; j < ph; ++j)
                for (int i = 0; i < pw; ++i) {
                    int r = 0, g = 0, b = 0;
                    for (int v = 0; v < k; ++v)
                        for (int u = 0; u < k; ++u) {
                            const uint32_t q = big.pixels()[size_t(j * k + v) * size_t(pw * k) + size_t(i * k + u)];
                            r += int((q >> 16) & 255), g += int((q >> 8) & 255), b += int(q & 255);
                        }
                    m->pixels()[size_t(j) * size_t(pw) + size_t(i)] = rgb(r / (k * k), g / (k * k), b / (k * k));
                }
        }
        c.pxCopy(*m, c.X(x), c.Y(y));
    }
    Rect pinRect_{};
    int besidePinned() const { return pinRect_.w > 0 ? pinRect_.x + pinRect_.w + 10 : 10; }  // (0.91.77: a line at the top left, clear of them)
    void drawPinned(Canvas& c, const Game& g, bool showUi) {
        pinRect_ = Rect{};
        // (0.91.77, owner: "I can't access the objectives menu when I'm "Tab to view map" on other players' turns") the map view shows them too;
        // where they have no room, their button opens the full screen (it only pinned them, and nothing was seen)
        pinNoRoom_ = g.draft.active || g.phase == Phase::Setup || pop_.on || (session_->holding() && !cardAside()) || combat_.open || expanded_ >= 0 ||
                     (showUi && !(ui_->ownsConsole() && !ui_->backAvailable()));  // (a question's own panel is there)
        if (!pinned_ || pinNoRoom_) return;
        std::vector<ObjSlot> v;
        for (int row = 0; row < 2; ++row)
            for (const ObjSlot& s : objectiveRow(g, row))
                if (s.objective >= 0) v.push_back(s);
        if (v.empty()) return;
        const int w = 264, x = 6, y0 = topH() + 8, room = hintY() - 92 - y0 - holo::kCapH - 20;
        const bool big = int(v.size()) * 50 <= room;
        const int rowH = big ? 50 : 34, n = std::min<int>(int(v.size()), std::max(1, room / rowH));
        const Rect r{x, y0, w, holo::kCapH + n * rowH + 20};
        pinRect_ = r;
        holo::caption(c, Rect{r.x, r.y, r.w, holo::kCapH}, "Public objectives", "", 0, 18);
        holo::glass(c, Rect{r.x, r.y + holo::kCapH, r.w, r.h - holo::kCapH}, 0, 0, 226);
        hits::addBlock(r);
        const Rect cross{r.x + r.w - 20, r.y + 3, 16, 16};
        c.line(float(cross.x + 4), float(cross.y + 4), float(cross.x + 12), float(cross.y + 12), theme::dim, 1.6f);
        c.line(float(cross.x + 12), float(cross.y + 4), float(cross.x + 4), float(cross.y + 12), theme::dim, 1.6f);
        hits::addAction(cross, [this] { pinWanted_ = 0; });
        const int me = session_->seat();
        int y = r.y + holo::kCapH + 3;
        for (int i = 0; i < n; ++i) {
            const ObjSlot& s = v[size_t(i)];
            const ObjectiveDef& o = kObjectives[s.objective];
            int tx = r.x + 10;
            if (big) {
                miniObjective(c, s.objective, tx, y + 1);
                tx += kMiniW + 7;
            }
            const int tw = r.x + r.w - 10 - tx;
            const bool mine = me >= 0 && hasScored(g, me, s.objective);
            const std::string vp = std::to_string(o.points) + " VP";
            const int vw = textWidth(FONT_SMB, vp);
            drawText(c, FONT_SMB, r.x + r.w - 10 - vw, y, vp, holo::trim());
            const bool ready = big && me >= 0 && !mine && meetsObjective(g, me, s.objective);  // READY when you could now, before the points
            const int rw = ready ? capsWidth(FONT_CAP, "ready", 1.f) + 8 : 0;
            if (ready) drawCaps(c, FONT_CAP, r.x + r.w - 10 - vw - rw, y + 1, "ready", rgb(123, 224, 143), 1.f);
            drawText(c, FONT_SMB, tx, y, fitText(FONT_SMB, o.name, tw - vw - rw - 6), mine ? theme::dim : theme::text);
            const std::vector<std::string> lines = wrapText(FONT_XS, objectiveSummary(s.objective), tw);
            const int maxLines = big ? 2 : 1;
            for (int k = 0; k < std::min<int>(maxLines, int(lines.size())); ++k)
                drawText(c, FONT_XS, tx, y + 14 + k * 12, k == maxLines - 1 && int(lines.size()) > maxLines ? fitText(FONT_XS, lines[size_t(k)] + " ...", tw) : lines[size_t(k)],
                         rgb(201, 213, 226));
            // who has scored it
            const int dy = big ? y + 42 : y + 7;
            int dx = big ? tx + 4 : r.x + r.w - 16 - vw;
            for (int q = 0; q < g.numPlayers; ++q)
                if (hasScored(g, q, s.objective)) {
                    c.fillCircle(float(dx), float(dy), 3.2f, pcolor(g, q));
                    dx += big ? 9 : -9;
                }
            if (i + 1 < n) holo::rule(c, r.x + 8, r.x + r.w - 8, y + rowH - 3, 40);
            hits::addAction(Rect{r.x + 4, y - 1, r.w - 8, rowH - 2}, [this] { objWanted_ = true; });
            y += rowH;
        }
        const int kw = holo::key(c, r.x + 10, r.y + r.h - 17, "X");
        const int left = int(v.size()) - n;
        drawText(c, FONT_XS, r.x + 16 + kw, r.y + r.h - 17, left > 0 ? "all the objectives (" + std::to_string(left) + " more)" : "the full objectives, secrets too", theme::dim);
        hits::addAction(Rect{r.x + 6, r.y + r.h - 19, 200, 18}, [this] { objWanted_ = true; });
    }
    bool pinned_ = true, objWanted_ = false;
    bool pinLoaded_ = false, pinNoRoom_ = false;
    int pinWanted_ = -1;  // 0 unpin, 1 pin (the next update keeps the setting)

    // The game's last lines, bottom left.
    void drawFeedPc(Canvas& c, uint32_t now, bool withDecision) {
        const auto& feed = session_->feed();
        if (feed.empty()) return;
        const Game& g = session_->game();
        const int n = std::min<int>(withDecision ? 3 : 4, int(feed.size()));
        const int fw = std::min(feedRight_ > 0 ? std::max(200, feedRight_) : mapW(), 420);
        feedRight_ = 0;
        const int h = n * 14 + (withDecision ? 6 : 20), y0 = hintY() - h - 4;
        // a dark plate that fades out to the right, a lit line down its left side
        for (int k = 0; k < 8; ++k) c.fillRect(6 + fw * k / 8, y0, fw * (k + 1) / 8 - fw * k / 8, h, rgb(4, 8, 14), k < 5 ? 190 : 190 - (k - 4) * 45);
        c.fillRect(6, y0, 2, h, holo::tint(), 170);
        int y = y0 + 3;
        if (!withDecision) {
            const int lw = holo::label(c, 14, y - 1, "Game log", true);
            const int kw = holo::key(c, 14 + lw + 10, y, "Y");
            const int tw = drawText(c, FONT_XS, 14 + lw + 15 + kw, y, "full log", theme::dim);
            hits::addButton(Rect{12, y0, lw + kw + tw + 24, 17}, Btn::Y);
            y += 16;
        }
        for (int i = int(feed.size()) - n; i < int(feed.size()); ++i) {
            const FeedLine& f = feed[size_t(i)];
            uint32_t col = f.player >= 0 ? pcolours::readable(pcolor(g, f.player)) : holo::trim();
            if (f.kind == EventKind::Dice) col = rgb(200, 205, 220);
            if (f.kind == EventKind::Warning) col = rgb(255, 200, 120);
            const bool fresh = i == int(feed.size()) - 1 && int(now - f.time) < 400;
            drawText(c, FONT_XS, 14, y, fitText(FONT_XS, f.text, fw - 18), col, fresh ? 255 : 225);
            y += 14;
        }
    }

    // The console along the bottom: what you can press now, as buttons (the turn's actions draw it themselves).
    void drawConsole(Canvas& c, const std::vector<std::pair<std::string, std::string>>& hints, uint32_t now) {
        if (ui_ && !peek_ && ui_->ownsConsole() && session_->humanToAnswer() && !session_->holding() && lesson_ <= 0 && !mistakeOpen_ && !handoverOpen_) {
            ui_->drawConsole(c, consoleRect(), session_->canUndo(), now);
            return;
        }
        static const std::pair<const char*, Btn> kBtns[] = {{"A", Btn::A},   {"B", Btn::B},   {"X", Btn::X},         {"Y", Btn::Y},
                                                            {"L1", Btn::L1}, {"R1", Btn::R1}, {"L2", Btn::L2},       {"R2", Btn::R2},
                                                            {"START", Btn::Start}, {"SELECT", Btn::Select}, {"MENU", Btn::Menu}};
        if (cardOnStage() && lesson_ <= 0 && !mistakeOpen_ && !handoverOpen_ && !(pop_.on && !pop_.min)) {  // (a card is up: Continue, and the map)
            const char* map = "View the map";
            const int bh = std::min(28, gameBarH() - 6), bw = 210, mh = std::min(24, gameBarH() - 8);
            const int mw = holo::keyWidth("R2") + 6 + textWidth(FONT_SM, map) + 14;
            const int need = std::min(W() - 8, std::max(W() * 60 / 100, bw + 2 * (mw + 40)));
            const Rect r{(W() - need) / 2, hintY(), need, gameBarH()};
            holo::console(c, r);
            const Rect b{(W() - bw) / 2, r.y + (r.h - bh) / 2 + 1, bw, bh}, m{b.x + b.w + 10, r.y + (r.h - mh) / 2 + 1, mw, mh};
            holo::button(c, b, "Continue", "A", holo::Btn_::Primary, true);
            hits::addButton(b, Btn::A);
            holo::button(c, m, "", "", holo::Btn_::Plain);
            const int kw = holo::key(c, m.x + 7, m.y + (mh - 14) / 2, "R2");
            drawText(c, FONT_SM, m.x + 13 + kw, m.y + (mh - FONT_SM.lineHeight) / 2, map, rgb(226, 236, 246));
            hits::addButton(m, Btn::R2);
            return;
        }
        // (the menu is in the top bar; watching, the log's key is beside the log)
        std::vector<std::pair<std::string, std::string>> h = hints;
        h.erase(std::remove_if(h.begin(), h.end(), [](const std::pair<std::string, std::string>& p) { return p.first == "MENU"; }), h.end());
        const bool nego = keyboardKeys() && !session_->holding() && !(ui_ && ui_->centred()) && negotiable();
        const int bh = std::min(24, gameBarH() - 8), pad = 7;
        const FontData* f = &FONT_SM;
        auto widthOf = [&](const std::pair<std::string, std::string>& p) { return holo::keyWidth(p.first) + 6 + textWidth(*f, p.second) + 2 * pad; };
        int gap = 6;
        auto total = [&]() {
            int w = 0;
            for (const auto& p : h) w += widthOf(p) + gap;
            if (nego) w += holo::keyWidth("KEY-NEGO") + 6 + textWidth(*f, "Negotiations") + 2 * pad + gap;
            return w - gap;
        };
        if (total() > W() - 60) f = &FONT_XS, gap = 4;
        const int need = std::min(W() - 8, std::max(W() * 60 / 100, total() + 56));
        const Rect r{(W() - need) / 2, hintY(), need, gameBarH()};
        holo::console(c, r);
        int x = r.x + (r.w - total()) / 2;
        const int y = r.y + (r.h - bh) / 2 + 1;
        auto one = [&](const std::string& key, const std::string& text, bool on) {
            const int w = holo::keyWidth(key) + 6 + textWidth(*f, text) + 2 * pad;
            holo::button(c, Rect{x, y, w, bh}, "", "", on ? holo::Btn_::On : holo::Btn_::Plain);
            const int kw = holo::key(c, x + pad, y + (bh - 14) / 2, key);
            drawText(c, *f, x + pad + kw + 6, y + (bh - f->lineHeight) / 2, text, rgb(226, 236, 246));
            x += w + gap;
            return Rect{x - w - gap, y, w, bh};
        };
        for (const auto& p : h) {
            const Rect b = one(p.first, p.second, false);
            for (const auto& kb : kBtns)
                if (p.first == kb.first) hits::addButton(b, kb.second);
        }
        if (nego) hits::addAction(one("KEY-NEGO", "Negotiations", true), [this] { openNegotiations(); });
    }
    // N: Negotiations, F: the faction overview, F1: the Rules Reference (or their buttons)
    bool screenKeys(const Input& in) {
        const bool nego = in.pressed(Btn::Nego) || negoWanted_, sheet = in.pressed(Btn::Sheet), rules = in.pressed(Btn::Rules) || rulesWanted_;
        const bool clicked = negoWanted_ || rulesWanted_;
        negoWanted_ = rulesWanted_ = false;
        if ((!nego && !sheet && !rules) || session_->passTo() >= 0 || lesson_ > 0) return false;
        const Game& g = session_->game();
        if (!clicked) audio::play(audio::Sfx::Confirm);
        if (rules) {
            openRules(session_->humanToAnswer() ? rulesref::contextTopic(g, session_->engine().decision()) : -1, Overlay::None);
            fromMenu_ = false;
            return true;
        }
        if (sheet) {
            info_ = factable::available() ? factable::make(g, session_->seat(), -1, factable::kZUnits, false) : makeFactionSheet(g, session_->seat());
            fromMenu_ = false;
            return true;
        }
        if (!negotiable()) return false;
        if (!factionsChosen(g)) {  // (Twilight's Fall before the kings: nobody to negotiate with yet)
            info_ = makeNotYetScreen(g);
            return true;
        }
        if (webSel_ < 0 || webSel_ >= g.numPlayers || webSel_ == session_->seat()) webSel_ = firstWebPick();
        overlay_ = Overlay::Menu;  // (the web, everyone's promises and deals; an offer where the game lets you make one now)
        menuSel_ = 1;
        menuWeb_ = webDirect_ = true;
        webMsg_.clear();
        fromMenu_ = false;
        return true;
    }
    // Negotiations [N]: straight to the faction web when the game lets you deal now, else the web in the menu (who, what was agreed)
    bool negotiable() const {
        return session_ && !session_->over() && session_->seat() >= 0 && !session_->game().draft.active && session_->game().phase != Phase::Setup;
    }
    void openNegotiations() {
        audio::play(audio::Sfx::Confirm);
        negoWanted_ = true;  // (opened by the next update)
    }
    bool negoWanted_ = false, rulesWanted_ = false;

    void drawTopBar(Canvas& c, const Game& g, uint32_t now) {
        if (pcHud()) {
            drawTopBarPc(c, g, now);
            return;
        }
        decisionPanelTop() = 26;
        c.fillRect(0, 0, W(), topH(), rgb(5, 8, 16), 235);
        c.hline(0, W() - 1, topH() - 1, theme::border);
        std::string left = g.draft.active ? "Galaxy setup \xC2\xB7 tile " + std::to_string(std::min<int>(g.draft.placed + 1, g.draft.total)) + " of " +
                                                std::to_string(g.draft.total)
                                          : "Round " + std::to_string(g.round) + " \xC2\xB7 " + phaseName(g.phase);
        int lw = drawText(c, FONT_SMB, 8, 4, left, theme::gold);
        std::string mid;
        uint32_t midCol = theme::text;
        if (session_->humanToAnswer()) {
            mid = g.activePlayer == session_->human() ? "Your turn" : "Your decision";
            midCol = theme::cyan;
        } else if (g.activePlayer >= 0) {
            mid = playerName(g, g.activePlayer) + "'s turn";
            midCol = pcolours::readable(pcolor(g, g.activePlayer));
        } else if (session_->engine().waiting()) {
            mid = playerName(g, session_->engine().decision().player) + " is deciding";
            midCol = pcolours::readable(pcolor(g, session_->engine().decision().player));
        }
        const bool waiting = waitingInAgenda(g);  // (owner 2026-11-16: the tag below takes this place)
        if (!waiting) waitSince_ = 0;
        int mx = 8 + lw + 16;
        int leftEnd = mx;
        if (!waiting) {
            int mw = drawText(c, FONT_SM, mx, 4, fitText(FONT_SM, mid, 150), midCol);
            std::string next = nextPlayerName();
            leftEnd = mx + mw;
            if (!next.empty()) leftEnd = mx + mw + 8 + drawText(c, FONT_XS, mx + mw + 8, 6, fitText(FONT_XS, "next: " + next, 100), theme::faint);
        }
        int rightStart = W();
        int h = session_->seat();
        if (h >= 0 && h < g.numPlayers) {
            const Player& p = g.players[h];
            char buf[96], tail[48];
            std::snprintf(buf, sizeof buf, "Tactic %d \xC2\xB7 Fleet %d \xC2\xB7 Strat %d \xC2\xB7 ", p.tactic, p.fleet, p.strategy);
            std::snprintf(tail, sizeof tail, "%d \xC2\xB7 %d VP", p.tradeGoods, p.vp);
            if (icons::available()) {
                int tw = textWidth(FONT_SM, tail), x = W() - 8 - tw;
                drawText(c, FONT_SM, x, 4, tail, pcolours::readable(pcolor(g, h)));
                icons::draw(c, "trade_good", x - 16, 3, 14);
                drawTextAligned(c, FONT_SM, 0, 4, x - 18, Align::Right, buf, pcolours::readable(pcolor(g, h)));
                rightStart = x - 18 - textWidth(FONT_SM, buf);
                pointsRect_ = Rect{x - 20, 2, W() - 4 - (x - 20), topH() - 4};  // (0.91.45: for the lessons' gold ring)
                tokensRect_ = Rect{rightStart - 4, 2, x - 18 - rightStart - 4, topH() - 4};
            } else {
                drawTextAligned(c, FONT_SM, 0, 4, W() - 8, Align::Right, std::string(buf) + "TG " + tail, pcolours::readable(pcolor(g, h)));
                rightStart = W() - 8 - textWidth(FONT_SM, std::string(buf) + "TG " + tail);
                pointsRect_ = tokensRect_ = Rect{rightStart - 4, 2, W() - 4 - (rightStart - 4), topH() - 4};
            }
        }
        // the screen buttons (0.67.0): in the free middle, right of the agenda's "Waiting for you" tag; Galactic Events the last
        const int waitW = waiting ? textWidth(FONT_XS, waitText()) + 26 : 0;
        strip_ = Strip{};
        // (0.82.0) Monuments+ games: a Monuments button (kMonBtn) after the nine, Galactic Events still the last
        if (mouseSeen_ || pop_.on) layoutStrip(leftEnd + 12 + waitW, rightStart - 12, kBarBtns + (monBtn() ? 1 : 0) + (g.events ? 1 : 0));
        // Galactic Events (0.46.2, owner): a button in the free part of the bar while events are in play
        eventsBtn_ = Rect{};
        if (strip_.on && g.events) eventsBtn_ = strip_.btn(strip_.n - 1);
        if (waiting) {
            if (!info_) drawWaitTag(c, leftEnd, strip_.on ? strip_.x - 8 : rightStart - 10, now);
        } else if (g.events && !strip_.on) {
            const std::string label = "Galactic Events";
            const int bw = textWidth(FONT_SM, label) + 18, gap = rightStart - leftEnd;
            if (gap >= bw + 24) {
                const int bx = leftEnd + (gap - bw) / 2;
                eventsBtn_ = Rect{bx, 2, bw, topH() - 5};
                const bool hot = eventsOpen_ || (hoverX_ >= float(bx) && hoverX_ < float(bx + bw) && hoverY_ >= 0.f && hoverY_ < float(topH()));
                drawPanel(c, eventsBtn_, hot ? rgb(40, 34, 70) : rgb(20, 18, 40), hot ? theme::gold : rgb(150, 110, 210), 5, 235);
                drawTextAligned(c, FONT_SM, bx, 4, bw, Align::Center, label, hot ? theme::gold : rgb(215, 190, 255));
            }
        }
    }

    // ---- The map button layout (0.47.0, owner): a panel of buttons on the map for the game-menu screens - drag it by
    // its strip, fold it with "-" - and each screen opens as a pop-up window over the map, dragged by its title, closed
    // with x / B / Esc / a right click. The map beside the window still zooms (wheel) and moves (right-drag); clicks
    // beside it do nothing, keys go to the screen inside. Where the panel sits and whether it's folded is remembered.
    // The panel shows once a mouse is used (a controller player keeps the game menu as before).
    static constexpr float kPopK = 0.75f;  // the window shows the 640x480 screen at 75%
    static constexpr int kPopBar = 16;     // its title strip
    static constexpr int kBarW = 96, kBarGrip = 14, kBarBtnH = 18, kBarBtns = 9;
    struct Pop {
        bool on = false;
        int which = -1;
        float x = -1.f, y = -1.f;  // top left (game units); -1: not placed yet
        bool drag = false;
        float gx = 0.f, gy = 0.f;  // where it was grabbed
        // 0.61.2 (owner's document: "Add a minimize option for popout screens"): folded to its title strip - the screen waits in
        // stash (info / overlay) while the game goes on as if no window were open
        bool min = false;
        std::unique_ptr<InfoScreen> stash;
        int stashOverlay = 0;
        float wx = 0.f, wy = 0.f;  // where the open window was (the folded strip docks under the button panel)
    } pop_;
    float barX_ = -1.f, barY_ = -1.f, barGX_ = 0.f, barGY_ = 0.f;
    bool barDrag_ = false, barMin_ = false, barLoaded_ = false, barShown_ = false, mouseSeen_ = false;
    std::unique_ptr<Canvas> popCanvas_;
    // (0.82.0) the game menu's items in row order: 0..17 (cases in updateOverlay), 18 = Monuments after Laws in Monuments+ games
    // (0.92) named saves: casual games and Twilight's Fall on this computer (a league, the tutorial and an online game keep their own save)
    bool savesAvailable() const { return pcHud() && session_ && !session_->online() && !tutorial_ && session_->league().empty(); }
    std::vector<int> menuIds() const {
        std::vector<int> v;
        for (int i = 0; i < 18; ++i) {
            // (0.88.2, owner: "it would be redundant to keep those options like technology and breakthroughs, or units on there since
            // its all incased in this overview") on PC builds the Faction overview holds Units, Technology and Planets
            if (factable::available() && i >= 6 && i <= 8) continue;
            v.push_back(i);
            if (i == 0 && session_ && session_->online()) v.push_back(19);  // (0.91.19) Chat, after Resume
            if (i == 0 && tutorial_) v.push_back(21);  // (0.91.45) Lessons, after Resume
            if (i == 3 && session_ && (session_->game().modules & kModMonuments)) v.push_back(18);
            if (i == 10 && recapAvailable()) v.push_back(20);  // (0.91.37) Since your last turn, after Game log
            if (i == 10) v.push_back(22);                      // (0.91.49) the Rules Reference, after those
            if (i == 10 && savesAvailable()) v.push_back(23);  // (0.92) Saved games
        }
        return v;
    }
    static const char* barName(int i) {
        static const char* const kNames[kBarBtns] = {"Objectives", "Laws",    "Your cards", "Faction sheet", "Units",
                                                     "Technology", "Planets", "Players",    "Game log"};
        if (i == 3 && factable::available()) return "Faction overview";  // (0.88.2: Units / Technology / Planets open its areas)
        return kNames[i];
    }
    // ---- The screen buttons in the top banner (0.67.0, owner 2026-11-19 - Placements, Draft C: players liked the SCREENS panel
    // "but see it as in the way"; "Draft C looks great, and ... would benefit with having a 1.3 or 1 second delay tooltip for the
    // buttons. The tooltip would just give the name of that function", the screens still opening in their pop-out windows). The
    // panel's nine buttons as pictures in the banner's free middle - Galactic Events a tenth while events are in play, the
    // agenda's "Waiting for you" tag left of them. drawTopBar lays them out (strip_), drawStrip draws them where the panel was
    // drawn (the same rules: once a mouse is used, not over the cut scenes); with no room in the banner (4:3, the original
    // 640x480 picture) the floating panel comes back.
    struct Strip {
        bool on = false;
        int x = 0, bw = 0, gap = 0, n = 0;
        int y = 2, h = 0;  // (h 0: the top bar's own height)
        Rect btn(int i) const { return Rect{x + i * (bw + gap), y, bw, h ? h : topH() - 5}; }
    } strip_;
    bool stripShown_ = false;
    int stripHover_ = -1;
    uint32_t stripHoverSince_ = 0;
    static constexpr uint32_t kStripTipMs = 1000;  // the name after 1 s pointing at a button
    static constexpr int kMonBtn = 9;  // (0.82.0) the Monuments button / pop-up (Monuments+ games), right after the nine
    bool monBtn() const { return session_ && (session_->game().modules & kModMonuments) != 0; }
    bool eventsSlot(int i) const { return session_ && session_->game().events && i == strip_.n - 1; }
    // (the PC interface: the Rules Reference after the nine and the Monuments)
    bool rulesSlot(int i) const { return pcHud() && i == kBarBtns + (monBtn() ? 1 : 0); }
    const char* stripName(int i) const { return eventsSlot(i) ? "Galactic Events" : rulesSlot(i) ? "Rules Reference" : i < kBarBtns ? barName(i) : "Monuments"; }
    bool hotRect(const Rect& b) const {
        return hoverX_ >= float(b.x) && hoverX_ < float(b.x + b.w) && hoverY_ >= float(b.y) && hoverY_ < float(b.y + b.h);
    }
    // where the buttons go this frame: n buttons in [l, r], 21 units wide, else 19 or 17 - or none
    void layoutStrip(int l, int r, int n) {
        strip_ = Strip{};
        if (pcHud()) {  // (the PC interface: a row of its own under the top bar, in the middle of the screen)
            const int bw = H() >= 540 ? 25 : 21, h = H() >= 540 ? 23 : 19, gap = 3, w = n * bw + (n - 1) * gap;
            strip_.on = true, strip_.x = std::max((W() - w) / 2, std::min(276, mapW() - w - 4)), strip_.bw = bw, strip_.gap = gap, strip_.n = n;
            strip_.y = topH() + 5;
            strip_.h = h;
            return;
        }
        for (int k = 0; k < 3 && !strip_.on; ++k) {
            const int bw = topH() - 1 - 2 * k, gap = k == 0 ? 3 : 2, w = n * bw + (n - 1) * gap;
            if (w <= r - l) {
                strip_ = Strip();
                strip_.on = true, strip_.x = l + (r - l - w) / 2, strip_.bw = bw, strip_.gap = gap, strip_.n = n;
            }
        }
    }
    // a small picture for each screen, centred on (cx, cy), about s units across
    void drawScreenIcon(Canvas& c, int i, int cx, int cy, int s, uint32_t col) {
        const int h = s / 2;
        switch (i) {
            case 0: icons::draw(c, "public1", cx - h, cy - h, s); break;                    // Objectives
            case 1: icons::draw(c, "agenda", cx - h, cy - h, s, 255, col); break;           // Laws
            case 2: icons::draw(c, "action_card", cx - h, cy - h, s, 255, col); break;      // Your cards
            case 3: {                                                                        // Faction sheet: your emblem
                const int seat = session_ ? session_->seat() : -1;
                if (seat >= 0 && seat < session_->game().numPlayers)
                    drawFactionIcon(c, session_->game().players[size_t(seat)].faction, cx - h, cy - h, s);
                else {  // (watching: a plain crest)
                    float xs[5] = {float(cx - h + 2), float(cx + h - 2), float(cx + h - 2), float(cx), float(cx - h + 2)};
                    float ys[5] = {float(cy - h + 2), float(cy - h + 2), float(cy + 1), float(cy + h - 1), float(cy + 1)};
                    c.fillPolygon(xs, ys, 5, col);
                }
                break;
            }
            case 4: icons::drawUnitArt(c, "unit/dreadnought", float(cx), float(cy), s + 2, s - 2, col); break;  // Units
            case 5: icons::draw(c, "cybernetic", cx - h, cy - h, s); break;                 // Technology
            case 6:                                                                          // Planets: a world with a ring
                c.fillCircle(float(cx) + 0.5f, float(cy) + 0.5f, float(s) * 0.3f, rgb(90, 150, 210));
                c.ring(float(cx) + 0.5f, float(cy) + 0.5f, float(s) * 0.45f, 1.2f, col);
                break;
            case 7:                                                                          // Players: three discs
                for (int k = 0; k < 3; ++k)
                    c.fillCircle(float(cx - h + 3 + k * (s - 6) / 2) + 0.5f, float(cy) + 0.5f, float(s) * 0.17f,
                                 k == 0 ? rgb(220, 80, 80) : k == 1 ? rgb(90, 200, 120) : rgb(90, 140, 230));
                break;
            case 8:                                                                          // Game log: lines of text
                for (int k = 0; k < 3; ++k) c.fillRect(cx - h + 2, cy - h + 3 + k * (s - 5) / 2, s - 4 - (k == 2 ? s / 3 : 0), 2, col);
                break;
            case kMonBtn: monumentcard::temple(c, float(cx), float(cy) - 0.5f, float(s) * 0.62f, col); break;  // (0.82.0) Monuments: the temple
            default: {                                                                       // Galactic Events: a burst
                float xs[8], ys[8];
                for (int k = 0; k < 8; ++k) {
                    const float a = float(k) * 0.785398f, rr = float(s) * (k % 2 ? 0.16f : 0.5f);
                    xs[k] = float(cx) + 0.5f + rr * std::cos(a);
                    ys[k] = float(cy) + 0.5f + rr * std::sin(a);
                }
                c.fillPolygon(xs, ys, 8, col == theme::gold ? theme::gold : rgb(200, 160, 255));
                break;
            }
        }
    }
    void drawStrip(Canvas& c, uint32_t now) {
        stripShown_ = true;
        int hover = -1;
        for (int i = 0; i < strip_.n; ++i) {
            const Rect b = strip_.btn(i);
            const bool events = eventsSlot(i);
            const bool hot = hotRect(b), open = events ? eventsOpen_ : pcHud() && i == 0 && !pop_.on ? pinned_ : pop_.on && pop_.which == i;
            if (hot) hover = i;
            if (pcHud())
                holo::button(c, b, "", "", open ? holo::Btn_::On : holo::Btn_::Plain);
            else
            drawPanel(c, b, open ? rgb(60, 48, 20) : hot ? rgb(34, 46, 80) : rgb(20, 26, 46),
                      open || hot ? theme::gold : events ? rgb(150, 110, 210) : theme::border, 4, 240);
            const uint32_t ink = open || hot ? theme::gold : theme::text;
            const int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
            if (rulesSlot(i)) {  // (an open book)
                c.line(float(cx), float(cy - 4), float(cx), float(cy + 5), ink, 1.f);
                for (int s = -1; s <= 1; s += 2) {
                    c.line(float(cx), float(cy - 4), float(cx + 7 * s), float(cy - 5), ink, 1.f);
                    c.line(float(cx), float(cy + 5), float(cx + 7 * s), float(cy + 4), ink, 1.f);
                    c.line(float(cx + 7 * s), float(cy - 5), float(cx + 7 * s), float(cy + 4), ink, 1.f);
                }
                hits::addAction(b, [this] { rulesWanted_ = true; });
                continue;
            }
            drawScreenIcon(c, events ? -1 : i, cx, cy, b.h - 5, ink);
            if (pcHud() && i == 0)
                hits::addAction(b, [this] {  // (Objectives: pinned on the map - or the full screen)
                    if (pinNoRoom_) objWanted_ = true;
                    else pinWanted_ = pinned_ ? 0 : 1;
                });
            else if (!events) hits::addAction(b, [this, i] { togglePop(i); });  // (Galactic Events: drawEvents, eventsBtn_)
        }
        if (hover != stripHover_) {
            stripHover_ = hover;
            stripHoverSince_ = now;
        }
        if (hover < 0 || now - stripHoverSince_ < kStripTipMs) return;
        // the name, under the button
        const Rect b = strip_.btn(hover);
        const int nw = textWidth(FONT_XS, stripName(hover)) + 12;
        const Rect tag{std::max(2, std::min(W() - nw - 2, b.x + b.w / 2 - nw / 2)), pcHud() ? b.y + b.h + 2 : topH() + 2, nw, 15};
        drawPanel(c, tag, rgb(12, 16, 30), theme::gold, 4, 240);
        drawTextAligned(c, FONT_XS, tag.x, tag.y + 1, tag.w, Align::Center, stripName(hover), theme::gold);
    }
    int popW() const { return int(640.f * popK_ + 0.5f); }
    int popH() const { return kPopBar + int(480.f * popK_ + 0.5f); }
    Rect popRect() const { return pop_.min ? Rect{int(pop_.x), int(pop_.y), kPopMinW, kPopBar} : Rect{int(pop_.x), int(pop_.y), popW(), popH()}; }
    static constexpr int kPopMinW = 200;  // (0.61.2) the folded window's width
    // 0.61.2: fold the window to its strip (the screen kept aside) / open it again
    void minimizePop() {
        if (!pop_.on || pop_.min) return;
        pop_.stash = std::move(info_);
        pop_.stashOverlay = int(overlay_);
        overlay_ = Overlay::None;
        pop_.min = true;
        pop_.wx = pop_.x;
        pop_.wy = pop_.y;
        if (barShown_) {  // (out of the way: under the SCREENS panel)
            const Rect b = barRect();
            pop_.x = float(b.x + b.w - kPopMinW);
            pop_.y = float(b.y + b.h + 6);
        } else if (stripShown_) {  // (0.67.0: the buttons are in the banner - out of the way at the map's top right)
            pop_.x = float(mapW() - kPopMinW - 6);
            pop_.y = float(topH() + 6);
        }
        clampPop();
        audio::play(audio::Sfx::Toggle);
    }
    void restorePop() {
        if (!pop_.on || !pop_.min) return;
        info_ = std::move(pop_.stash);
        overlay_ = Overlay(pop_.stashOverlay);
        pop_.min = false;
        pop_.x = pop_.wx;
        pop_.y = pop_.wy;
        fromMenu_ = false;
        eventsOpen_ = false;
        clampPop();
        audio::play(audio::Sfx::Toggle);
    }
    void closePop() {
        if (pop_.min) {
            pop_.stash.reset();
            pop_.min = false;
        } else {
            info_.reset();
            overlay_ = Overlay::None;
        }
        pop_.on = false;
    }
    Rect barRect() const { return Rect{int(barX_), int(barY_), kBarW, barMin_ ? kBarGrip : kBarGrip + kBarBtns * (kBarBtnH + 2) + 3}; }
    void clampPop() {
        const Rect r = popRect();  // (0.61.2: the folded strip's own size)
        pop_.x = std::max(0.f, std::min(float(W() - r.w), pop_.x));
        pop_.y = std::max(float(topH()), std::min(float(hintY() - r.h), pop_.y));
    }
    void clampBar() {
        const Rect r = barRect();
        barX_ = std::max(0.f, std::min(float(W() - r.w), barX_));
        barY_ = std::max(float(topH()), std::min(float(hintY() - r.h), barY_));
    }
    void saveBar(App& app) {
        app.settings().setInt("bar_x", int(barX_));
        app.settings().setInt("bar_y", int(barY_));
        app.settings().setInt("bar_min", barMin_ ? 1 : 0);
        app.settings().save();
    }
    // Opens screen i in the window (or closes the window when it shows i already).
    void togglePop(int i) {
        const Game& g = session_->game();
        const int h = session_->seat();
        const bool same = pop_.on && pop_.which == i;
        if (same && pop_.min) {  // (0.61.2: its button opens the folded window again)
            restorePop();
            return;
        }
        pop_.stash.reset();
        pop_.min = false;
        info_.reset();
        overlay_ = Overlay::None;
        fromMenu_ = false;
        eventsOpen_ = false;
        pop_.on = false;
        if (same) {
            audio::play(audio::Sfx::Back);
            return;
        }
        if (factable::available() && i >= 3 && i <= 6) {  // (0.88.2) the faction overview: full screen, opened at that area
            static const int kZone[4] = {factable::kZUnits, factable::kZUnits, factable::kZTech, factable::kZPlanets};
            info_ = factable::make(g, h, -1, kZone[i - 3], i != 3);
            audio::play(audio::Sfx::Confirm);
            return;
        }
        switch (i) {
            case 0: overlay_ = Overlay::Objectives; break;
            case 1: info_ = makeLawScreen(g, h); break;
            case 2: info_ = makeHandScreen(g, h); break;
            case 3: info_ = makeFactionSheet(g, h); break;
            case 4: info_ = makeUnitScreen(g, h); break;
            case 5: info_ = makeTechScreen(g, h); break;
            case 6: info_ = makePlanetScreen(g, h); break;
            case 7: overlay_ = Overlay::Players; break;
            case kMonBtn: info_ = makeMonumentScreen(g, h); break;  // (0.82.0)
            default:
                overlay_ = Overlay::Log;
                logScroll_ = 0;
                break;
        }
        pop_.on = true;
        pop_.which = i;
        if (pop_.x < 0.f) {  // first time: over the middle of the map, left of the panel where there's room
            int x = (mapW() - popW()) / 2;
            if (barShown_) x = std::min(x, int(barX_) - popW() - 6);
            pop_.x = float(std::max(0, x));
            pop_.y = float(topH() + 6);
        }
        clampPop();
        audio::play(audio::Sfx::Confirm);
    }
    // Dragging the panel or the window (before anything else sees the mouse). True: the mouse is busy dragging.
    bool dragBarAndPop(App& app, const Input& in) {
        const Mouse& m = in.mouse();
        if (barDrag_) {
            if (m.left) {
                barX_ = m.x - barGX_;
                barY_ = m.y - barGY_;
                clampBar();
            } else {
                barDrag_ = false;
                saveBar(app);
            }
            return true;
        }
        if (pop_.drag) {
            if (m.left) {
                pop_.x = m.x - pop_.gx;
                pop_.y = m.y - pop_.gy;
                clampPop();
            } else {
                pop_.drag = false;
            }
            return true;
        }
        if (!m.leftPress) return false;
        if (pop_.on) {
            const Rect r = popRect();
            if (m.x >= float(r.x) && m.x < float(r.x + r.w - 38) && m.y >= float(r.y) && m.y < float(r.y + kPopBar)) {  // (x and _ / =)
                pop_.drag = true;
                pop_.gx = m.x - pop_.x;
                pop_.gy = m.y - pop_.y;
                return true;
            }
        }
        if (barShown_) {
            const Rect r = barRect();
            if (m.x >= float(r.x) && m.x < float(r.x + r.w - 16) && m.y >= float(r.y) && m.y < float(r.y + kBarGrip)) {
                barDrag_ = true;
                barGX_ = m.x - barX_;
                barGY_ = m.y - barY_;
                return true;
            }
        }
        return false;
    }
    // The screen in the window gets the keys, and the mouse moved into its own 640x480; beside the window the
    // mouse moves the map.
    void updatePop(App& app, const Input& in, uint32_t now) {
        const Mouse& m = in.mouse();
        const Rect r = popRect();
        const Rect br = barRect();
        const bool onBar = barShown_ && m.x >= float(br.x) && m.x < float(br.x + br.w) && m.y >= float(br.y) && m.y < float(br.y + br.h);
        const bool inside = m.active && !onBar && m.x >= float(r.x) && m.x < float(r.x + r.w) && m.y >= float(r.y) && m.y < float(r.y + r.h);
        if (!inside && !onBar) mouseMap(in, now);
        Input li = in;
        Mouse& lm = li.mouseState();
        if (!inside) {  // (a click beside the window isn't for the screen in it - but the hint bar's buttons are)
            lm.leftPress = false;
            lm.click = false;
        }
        // (info screens take legacyX off the mouse: they are usually drawn centred on a wide screen)
        lm.x = (m.x - float(r.x)) / popK_ + float(theme::legacyX());
        lm.y = (m.y - float(r.y + kPopBar)) / popK_;
        lm.dragX /= popK_;
        lm.dragY /= popK_;
        if (!inside) lm.wheel = 0.f;
        if (info_) {
            if (!info_->update(li)) {
                info_.reset();
                pop_.on = false;
            }
        } else {
            updateOverlay(app, li);
            if (overlay_ == Overlay::None && !info_) pop_.on = false;
        }
    }
    void drawBar(App& app, Canvas& c) {
        if (!mouseSeen_ && !pop_.on) return;  // (a controller-only player has the game menu)
        if (!barLoaded_) {
            barLoaded_ = true;
            barX_ = float(app.settings().getInt("bar_x", -1));
            barY_ = float(app.settings().getInt("bar_y", -1));
            barMin_ = app.settings().getInt("bar_min", W() <= 640 ? 1 : 0) != 0;  // (folded on a 4:3 screen at first)
            if (barX_ < 0.f || barY_ < 0.f) {
                barX_ = float(mapW() - kBarW - 6);
                barY_ = float(topH() + 6);
            }
        }
        clampBar();
        barShown_ = true;
        const Rect r = barRect();
        drawPanel(c, r, rgb(10, 14, 28), theme::border, 5, 232);
        hits::addBlock(r);  // (a click on the panel itself isn't for the map)
        // the grip: drag it; "-" folds the panel, "+" opens it
        c.fillRect(r.x + 2, r.y + 2, r.w - 4, kBarGrip - 3, rgb(30, 40, 72), 230);
        for (int k = 0; k < 3; ++k) c.fillRect(r.x + 6 + k * 4, r.y + 5, 2, 5, theme::dim);
        drawText(c, FONT_XS, r.x + 20, r.y + 2, "SCREENS", theme::dim);
        const Rect fold{r.x + r.w - 16, r.y + 1, 15, kBarGrip - 2};
        const bool foldHot = hoverX_ >= float(fold.x) && hoverX_ < float(fold.x + fold.w) && hoverY_ >= float(fold.y) && hoverY_ < float(fold.y + fold.h);
        drawTextAligned(c, FONT_SMB, fold.x, fold.y - 2, fold.w, Align::Center, barMin_ ? "+" : "-", foldHot ? theme::gold : theme::text);
        hits::addAction(fold, [this, &app] {
            barMin_ = !barMin_;
            clampBar();
            saveBar(app);
            audio::play(audio::Sfx::Toggle);
        });
        if (barMin_) return;
        for (int i = 0; i < kBarBtns; ++i) {
            const Rect b{r.x + 3, r.y + kBarGrip + 2 + i * (kBarBtnH + 2), r.w - 6, kBarBtnH};
            const bool hot = hoverX_ >= float(b.x) && hoverX_ < float(b.x + b.w) && hoverY_ >= float(b.y) && hoverY_ < float(b.y + b.h);
            const bool open = pop_.on && pop_.which == i;
            drawPanel(c, b, open ? rgb(60, 48, 20) : hot ? rgb(34, 46, 80) : rgb(20, 26, 46), open || hot ? theme::gold : theme::border, 4, 240);
            drawTextAligned(c, FONT_SM, b.x, b.y + 2, b.w, Align::Center, barName(i), open || hot ? theme::gold : theme::text);
            hits::addAction(b, [this, i] { togglePop(i); });
        }
    }
    // (0.61.2) the strip's two buttons: "_" folds the window (a folded one: "=" opens it again), "x" closes it
    void popButtons(Canvas& c, const Rect& r) {
        const Rect x{r.x + r.w - 18, r.y + 1, 16, kPopBar - 2};
        const Rect mn{r.x + r.w - 36, r.y + 1, 16, kPopBar - 2};
        auto hot = [&](const Rect& b) { return hoverX_ >= float(b.x) && hoverX_ < float(b.x + b.w) && hoverY_ >= float(b.y) && hoverY_ < float(b.y + b.h); };
        if (hot(x)) c.fillRect(x.x, x.y, x.w, x.h, rgb(140, 40, 40), 220);
        drawTextAligned(c, FONT_SMB, x.x, x.y - 1, x.w, Align::Center, "x", hot(x) ? theme::text : theme::dim);
        if (hot(mn)) c.fillRect(mn.x, mn.y, mn.w, mn.h, rgb(50, 70, 120), 220);
        const uint32_t mc = hot(mn) ? theme::text : theme::dim;
        if (pop_.min) {  // a little window: open it again
            c.frameRect(mn.x + 4, mn.y + 3, 8, 7, mc, 1);
            c.fillRect(mn.x + 4, mn.y + 3, 8, 2, mc);
        } else {
            c.fillRect(mn.x + 4, mn.y + kPopBar - 7, 8, 2, mc);  // a bar at the bottom: fold it
        }
        hits::addAction(x, [this] {
            closePop();
            audio::play(audio::Sfx::Back);
        });
        hits::addAction(mn, [this] {
            if (pop_.min) restorePop();
            else minimizePop();
        });
    }
    // (0.61.2) the folded window: just its strip, on top of the map; the game goes on underneath
    void drawPopStrip(Canvas& c) {
        clampPop();
        const Rect r = popRect();
        c.fillRect(r.x + 3, r.y + 4, r.w, r.h, rgb(0, 0, 0), 110);
        drawPanel(c, Rect{r.x - 2, r.y - 2, r.w + 4, r.h + 4}, rgb(14, 18, 32), pcHud() ? holo::tint() : rgb(150, 120, 60), 5, 255);
        if (pcHud()) holo::metal(c, Rect{r.x, r.y, r.w, kPopBar}, pop_.drag ? holo::trim() : 0);
        else c.fillRect(r.x, r.y, r.w, kPopBar, pop_.drag ? rgb(50, 60, 100) : rgb(32, 40, 72), 255);
        for (int k = 0; k < 3; ++k) c.fillRect(r.x + 6 + k * 4, r.y + 5, 2, 6, theme::dim);
        drawText(c, FONT_SMB, r.x + 22, r.y + 1, fitText(FONT_SMB, pop_.which >= 0 ? (pop_.which < kBarBtns ? barName(pop_.which) : "Monuments") : "", r.w - 64), theme::gold);
        hits::addBlock(r);
        popButtons(c, r);
    }
    // The window: its title strip (drag it, x closes), the screen drawn at 75% into a canvas of its own and copied in.
    void drawPop(App& app, Canvas& c, const Game& g, uint32_t now) {
        hits::addBackdrop(Rect{0, 0, W(), hintY()}, [] {});  // (clicks beside the window do nothing; the hint bar still works)
        clampPop();
        const Rect r = popRect();
        c.fillRect(r.x + 5, r.y + 6, r.w, r.h, rgb(0, 0, 0), 120);  // a shadow
        drawPanel(c, Rect{r.x - 2, r.y - 2, r.w + 4, r.h + 4}, rgb(14, 18, 32), pcHud() ? holo::tint() : rgb(150, 120, 60), 6, 255);
        if (pcHud()) holo::metal(c, Rect{r.x, r.y, r.w, kPopBar}, pop_.drag ? holo::trim() : 0);
        else c.fillRect(r.x, r.y, r.w, kPopBar, pop_.drag ? rgb(50, 60, 100) : rgb(32, 40, 72), 255);
        for (int k = 0; k < 3; ++k) c.fillRect(r.x + 6 + k * 4, r.y + 5, 2, 6, theme::dim);
        drawText(c, FONT_SMB, r.x + 22, r.y + 1, pop_.which >= 0 ? (pop_.which < kBarBtns ? barName(pop_.which) : "Monuments") : "", theme::gold);
        drawTextAligned(c, FONT_XS, r.x, r.y + 3, r.w - 44, Align::Right, "drag to move", theme::faint);
        hits::addBlock(Rect{r.x, r.y, r.w, r.h});
        popButtons(c, r);
        // the screen itself
        const float s = c.scale() * popK_;
        if (!popCanvas_ || std::fabs(popCanvas_->scale() - s) > 1e-4f) popCanvas_ = std::make_unique<Canvas>(640, 480, s);
        Canvas& pc = *popCanvas_;
        pc.resetClip();
        pc.clear(rgb(6, 9, 18));
        const int ox = hits::origin(), oy = hits::originY();
        const float ok = hits::scale();
        hits::origin() = r.x;
        hits::originY() = r.y + kPopBar;
        hits::scale() = popK_;
        holo::embedded() = true;
        if (info_) info_->draw(pc, now);
        else drawOverlay(app, pc, g);
        holo::embedded() = false;
        hits::origin() = ox;
        hits::originY() = oy;
        hits::scale() = ok;
        c.pxCopy(pc, c.X(r.x), c.Y(r.y + kPopBar));
        if (strip_.on) drawStrip(c, now);
        else drawBar(app, c);  // (the buttons stay on top, to switch screens)
    }

    // Waypoint Mode (0.56.0, owner: "a button option on the bottom right of the screen (before the right window, but
    // above the game log) ... a cross-hair as its icon, with a tooltip that says Waypoint Mode"): shown while you move
    // ships; a click (or X) switches the move editor to picking the route on the map and back.
    Rect wpBtn_{};
    void drawWaypointButton(Canvas& c) {
        wpBtn_ = Rect{};
        if (!ui_ || peek_ || !ui_->waypointsAvailable() || !session_->humanToAnswer()) return;
        constexpr int kB = 26;
        const int feedTop = hintY() - (3 * 14 + 6) - 2;  // (the game log's top while a question is on screen)
        wpBtn_ = Rect{mapW() - kB - 6, feedTop - kB - 6, kB, kB};
        // a 4:3 screen: the move list covers the map's width - the button sits at its corner, over the gap to the log
        const Rect dp = decisionPanelRect();
        if (wpBtn_.x < dp.x + dp.w + 4) wpBtn_.y = (dp.y + dp.h + feedTop) / 2 - kB / 2;
        const Rect& b = wpBtn_;
        const bool on = ui_->waypointsOn();
        const bool hot = hoverX_ >= float(b.x) && hoverX_ < float(b.x + b.w) && hoverY_ >= float(b.y) && hoverY_ < float(b.y + b.h);
        drawPanel(c, b, on ? rgb(60, 48, 20) : hot ? rgb(34, 46, 80) : rgb(16, 22, 40), on || hot ? theme::gold : rgb(110, 150, 200), 6, 235);
        // the cross-hair: a ring, four ticks through it, a dot in the middle
        const float cx = float(b.x) + float(b.w) / 2.f, cy = float(b.y) + float(b.h) / 2.f, r = float(kB) * 0.28f;
        const uint32_t col = on || hot ? theme::gold : rgb(200, 220, 245);
        for (int k = 0; k < 32; ++k) {
            const float a0 = float(k) / 32.f * 6.2831853f, a1 = float(k + 1) / 32.f * 6.2831853f;
            c.line(cx + std::cos(a0) * r, cy + std::sin(a0) * r, cx + std::cos(a1) * r, cy + std::sin(a1) * r, col, 1.6f, 255);
        }
        const float in = r * 0.45f, out = r * 1.45f;
        c.line(cx - out, cy, cx - in, cy, col, 1.6f, 255);
        c.line(cx + in, cy, cx + out, cy, col, 1.6f, 255);
        c.line(cx, cy - out, cx, cy - in, col, 1.6f, 255);
        c.line(cx, cy + in, cx, cy + out, col, 1.6f, 255);
        c.fillCircle(cx, cy, 1.6f, col, 255);
        hits::addAction(b, [this] {
            if (!ui_) return;
            ui_->toggleWaypoints();
            audio::play(audio::Sfx::Toggle);
        });
        if (hot) {  // the tooltip, to the left of the button
            const std::string tip = "Waypoint Mode";
            const int tw = textWidth(FONT_SMB, tip) + 16, th = 20;
            const Rect t{b.x - tw - 6, b.y + (b.h - th) / 2, tw, th};
            drawPanel(c, t, rgb(14, 12, 30), theme::gold, 5, 245);
            drawTextAligned(c, FONT_SMB, t.x, t.y + 3, t.w, Align::Center, tip, theme::gold);
        }
    }

    // The Galactic Events pop-up (0.46.2, owner): the events in play, each one's text when the mouse is over it;
    // a click outside (or B / Esc) closes it. Its clicks are registered last so they sit on top.
    bool eventsOpen_ = false;
    Rect eventsBtn_{};
    float hoverX_ = -1.f, hoverY_ = -1.f;
    void drawEvents(Canvas& c, const Game& g) {
        if (!g.events || eventsBtn_.w <= 0) return;
        if (!eventsOpen_) {
            hits::addAction(eventsBtn_, [this] {
                eventsOpen_ = true;
                audio::play(audio::Sfx::Confirm);
            });
            return;
        }
        std::vector<int> evs;
        for (int e = 0; e < kEventCount; ++e)
            if (eventOn(g, e)) evs.push_back(e);
        const int rowH = 20, pw = 250, ph = 26 + rowH * int(evs.size()) + 6;
        const int px = std::max(4, std::min(W() - pw - 4, eventsBtn_.x + eventsBtn_.w / 2 - pw / 2)), py = pcHud() ? eventsBtn_.y + eventsBtn_.h + 2 : topH() + 2;
        hits::addBackdrop(Rect{0, 0, W(), H()}, [this] { eventsOpen_ = false; });  // (a click elsewhere closes it)
        hits::addAction(eventsBtn_, [this] { eventsOpen_ = false; });
        const Rect panel{px, py, pw, ph};
        drawPanel(c, panel, rgb(12, 10, 26), rgb(150, 110, 210), 8, 245);
        hits::addBlock(panel);
        drawText(c, FONT_SMB, px + 10, py + 6, "Galactic events in this game", theme::gold);
        int over = -1;
        for (size_t i = 0; i < evs.size(); ++i) {
            const Rect row{px + 6, py + 26 + rowH * int(i), pw - 12, rowH};
            const bool hot = hoverX_ >= float(row.x) && hoverX_ < float(row.x + row.w) && hoverY_ >= float(row.y) && hoverY_ < float(row.y + row.h);
            if (hot) {
                over = evs[i];
                c.fillRect(row.x, row.y, row.w, row.h, rgb(60, 44, 100), 200);
            }
            drawText(c, FONT_SM, row.x + 6, row.y + 3, fitText(FONT_SM, galacticEvent(evs[i]).name, row.w - 12), hot ? theme::gold : theme::text);
            hits::addBlock(row);
        }
        if (over < 0) {
            drawTextAligned(c, FONT_XS, px, py + ph + 2, pw, Align::Center, "Point at an event to read it", theme::faint);
            return;
        }
        // the tooltip: beside the pop-up where there is room, else under it
        const int tw = 340;  // (0.61.0: the cards' own texts - the smaller font when long)
        const bool small = std::strlen(galacticEvent(over).text) > 420;
        const FontData& tf = small ? FONT_XS : FONT_SM;
        const int lh = small ? 13 : 15;
        const std::vector<std::string> lines = wrapText(tf, galacticEvent(over).text, tw - 20);
        const int th = 28 + lh * int(lines.size()) + 8;
        int tx = px + pw + 6, ty = py;
        if (tx + tw > W() - 4) tx = px - tw - 6;
        if (tx < 4) {
            tx = std::max(4, std::min(W() - tw - 4, px));
            ty = py + ph + 6;
        }
        ty = std::max(4, std::min(ty, c.height() - th - 4));  // (0.61.0: kept on the screen)
        drawPanel(c, Rect{tx, ty, tw, th}, rgb(14, 12, 30), theme::gold, 8, 250);
        drawText(c, FONT_SMB, tx + 10, ty + 6, fitText(FONT_SMB, galacticEvent(over).name, tw - 20), theme::gold);
        for (size_t i = 0; i < lines.size(); ++i) drawText(c, tf, tx + 10, ty + 26 + lh * int(i), lines[i], theme::text);
    }

    // Choosing a strategy card: the highlighted card and both its abilities.
    // 0.29.0 (owner): when a question is about using a leader, its card is shown beside it to read first.
    // (0.89.1, owner's T2: "make sure it's a home tile selection next to the name of the faction") the starting draft's questions - keep
    // a faction card, reveal one for its priority, use one's home system: each faction drawn over the map with its home system's tile
    static bool tfFactionChoice(const Decision& d) {
        return d.tag == Tag::Faction && (d.ability == int(Ab::TfHome) || d.ability == int(Ab::TfDraftKeep) ||
                                          d.ability == int(Ab::TfPriority) || d.ability == int(Ab::TfKing));
    }
    void drawTfFactionChoice(Canvas& c, const Decision& d, int highlighted, uint32_t now, Rect avoid) {
        (void)avoid;
        const bool king = d.ability == int(Ab::TfKing);  // (Determine King: option = kTfKings index)
        std::vector<int> fs;
        for (const Option& o : d.options) {
            const int f = king ? (o.id >= 0 && o.id < kTfKingCount ? kTfKings[o.id].faction : -1) : o.id;
            if (f >= 0 && f < kFactionCount) fs.push_back(f);
        }
        if (fs.empty()) return;
        if (king && highlighted >= 0 && highlighted < kTfKingCount) highlighted = kTfKings[highlighted].faction;
        // in the side panel, beside the question's list: one card per faction - its home system's tile next to its name
        const Rect P{mapW() + 6, topH() + 4, W() - mapW() - 10, hintY() - topH() - 8};
        drawPanel(c, P, theme::panel, theme::border, 8, kSideAlpha + 40);
        const char* head = king ? "MAHACT KINGS" : d.ability == int(Ab::TfHome) ? "HOME SYSTEMS" : d.ability == int(Ab::TfPriority) ? "PRIORITY" : "FACTION CARDS";
        drawTextAligned(c, FONT_SMB, P.x, P.y + 5, P.w, Align::Center, head, theme::gold);
        if (king) {
            drawTfKingChoice(c, fs, highlighted, P, now);
            return;
        }
        const int n = int(fs.size()), gap = 5, top = P.y + 24;
        const int ch = std::min(150, (P.h - 30 - gap * (n - 1)) / std::max(1, n));
        for (int i = 0; i < n; ++i) {
            const int f = fs[size_t(i)];
            const Rect r{P.x + 5, top + i * (ch + gap), P.w - 10, ch};
            const bool sel = f == highlighted;
            c.fillRoundRect(r.x, r.y, r.w, r.h, 8, sel ? theme::panelHi : rgb(12, 16, 30), 240);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 8, sel ? theme::gold : theme::border, sel ? 2 : 1);
            // the tile on the left
            const int home = kFactions[f].homeSystem;
            const float ts = std::min({30.f, float(ch) * 0.27f, float(r.w) * 0.18f});
            if (home >= 0) MapView::drawTile(c, home, float(r.x) + ts + 5.f, float(r.y) + ts + 6.f, ts, now);
            // the name, the priority number
            const int tx = r.x + int(ts * 2.f) + 10, tw = r.x + r.w - tx - 4;
            int ty = r.y + 4;
            if (icons::available()) drawFactionIcon(c, f, r.x + r.w - 22, r.y + 4, 18);
            for (const std::string& l : wrapText(FONT_SMB, kFactions[f].name, tw - 20)) {
                drawText(c, FONT_SMB, tx, ty, l, sel ? theme::text : rgb(200, 206, 220));
                ty += 14;
                if (ty > r.y + 32) break;  // (up to 3 lines, as before)
            }
            const int pr = tfPriority(f);
            int prY = -1;  // (0.89.96) the priority line (the home's total goes at its right when there's no room under the planets)
            if (pr > 0) {
                drawText(c, FONT_XS, tx, ty + 1, "Priority " + std::to_string(pr), theme::gold);
                prY = ty;
                ty += 13;
            }
            // (0.89.92, the tester: "When drafting a home system it would help massively to see the influence and resource of each
            // planet") the home planets beside the tile, each with its resources and influence (and its specialty), and their total
            ty += 2;
            if (home >= 0) {
                const int np = std::min(3, int(kSystems[home].planetCount));
                int tr = 0, ti = 0;
                for (int k = 0; k < int(kSystems[home].planetCount); ++k) {
                    tr += kPlanets[kSystems[home].planets[k]].res;
                    ti += kPlanets[kSystems[home].planets[k]].inf;
                }
                // (a 3-planet home under a 2-line name or a fleet on two rows: tighter rows, and the total only if the starting units
                // still fit under it)
                int fleetOf = f;
                if (d.ability == int(Ab::TfHome))
                    for (const Option& o : d.options)
                        if (o.id != f && o.id >= 0 && o.id < kFactionCount) fleetOf = o.id;
                const int fleetH = 13 + 20 * startFleetRows(fleetOf, r.w - 8) + 2;
                // (0.89.96, the tester: "TF first draft total is only calculated for the top system") every home shows its total: under
                // the planets (tighter rows if need be), or - no room there (a two-line name and a two-row fleet) - at the right of the
                // priority line
                const int room = r.y + r.h - 3 - fleetH;
                const bool tight = np > 2 || ty + np * 15 + 14 > room;
                const int step = tight ? 13 : 15, totalH = tight ? 13 : 14;
                const bool total = ty + np * step + totalH <= room || prY < 0;
                const int px = tx, pw = r.x + r.w - 5 - tx;
                for (int k = 0; k < np; ++k) {
                    const PlanetDef& pd = kPlanets[kSystems[home].planets[k]];
                    const int iy = ty + step / 2;
                    const bool sk = pd.skip != TechColor::None, sk2 = sk && pd.skip2 != TechColor::None;  // (0.91.15, GitHub #21)
                    drawText(c, FONT_XS, px, ty + (step - 11) / 2, fitText(FONT_XS, pd.name, pw - (sk2 ? 64 : sk ? 52 : 38)), sel ? theme::text : rgb(196, 202, 218));
                    if (sk) drawSkipIcon(c, pd.skip, px + pw - 50, iy - 6, 12);
                    if (sk2) drawSkipIcon(c, pd.skip2, px + pw - 62, iy - 6, 12);
                    drawResourceIcon(c, px + pw - 27, iy, step, pd.res, FONT_XS, false);
                    drawResourceIcon(c, px + pw - 9, iy, step, pd.inf, FONT_XS, true);
                    ty += step;
                }
                if (np > 0) {  // the home's total, under the planets' numbers (or on the priority line)
                    const int y0 = total ? ty : prY;
                    if (total) c.fillRect(px + pw - 37, y0 + 1, 37, 1, theme::border);
                    drawTextAligned(c, FONT_XS, px, y0 + 2, pw - 40, Align::Right, "total", theme::faint);
                    drawTextAligned(c, FONT_SMB, px + pw - 37, y0 + 1, 18, Align::Center, std::to_string(tr), theme::resource);
                    drawTextAligned(c, FONT_SMB, px + pw - 19, y0 + 1, 18, Align::Center, std::to_string(ti), theme::influence);
                    if (total) ty += totalH;
                }
            }
            // (0.89.2, owner T2) the starting units under it: this card's own - or, choosing the home system, the other card's (they
            // are placed in this home)
            int fleetOf = f;
            if (d.ability == int(Ab::TfHome))
                for (const Option& o : d.options)
                    if (o.id != f && o.id >= 0 && o.id < kFactionCount) fleetOf = o.id;
            const int yy = std::max(ty + 3, r.y + int(ts * 2.f) + 10);
            if (yy + 13 + 18 > r.y + r.h) continue;  // (no room: a very short card)
            const std::string lab = fleetOf == f ? std::string("Starting units") : std::string("Starting units (") + kFactions[fleetOf].name + ")";
            drawText(c, FONT_XS, r.x + 6, yy, fitText(FONT_XS, lab, r.w - 12), fleetOf == f ? theme::dim : theme::gold);
            drawStartFleet(c, fleetOf, Rect{r.x + 4, yy + 13, r.w - 8, r.y + r.h - yy - 15}, pcolor(session_->game(), d.player));
        }
    }
    // (0.89.92) a king's commodity value: the commodity icon with the number beside it
    void drawCommodities(Canvas& c, int x, int y, int value, bool bright) {
        const bool icon = icons::available() && icons::draw(c, "commodity", x, y, 14);
        drawText(c, FONT_SMB, x + (icon ? 16 : 0), y, std::to_string(value), bright ? theme::gold : rgb(200, 190, 150));
    }
    // (0.89.92, the tester: "Include flagship and king rules when drafting kings") Determine King: the king under the cursor in full -
    // commodities, flagship and mech with their numbers and abilities, as on the kings' sheet - the others one line each
    void drawTfKingChoice(Canvas& c, const std::vector<int>& fs, int highlighted, const Rect& P, uint32_t now) {
        (void)now;
        const int n = int(fs.size()), gap = 3, top = P.y + 24, rowH = 22;
        const int bigH = P.y + P.h - 5 - top - (n - 1) * (rowH + gap);
        int y = top;
        for (int i = 0; i < n; ++i) {
            const int f = fs[size_t(i)];
            const bool sel = f == highlighted || (highlighted < 0 && i == 0);
            const Rect r{P.x + 5, y, P.w - 10, sel ? bigH : rowH};
            c.fillRoundRect(r.x, r.y, r.w, r.h, 7, sel ? theme::panelHi : rgb(12, 16, 30), 240);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 7, sel ? theme::gold : theme::border, sel ? 2 : 1);
            const FactionDef& fd = kFactions[f];
            if (!sel) {
                if (icons::available()) drawFactionIcon(c, f, r.x + 4, r.y + 3, 16);
                drawText(c, FONT_SMB, r.x + 26, r.y + 4, fitText(FONT_SMB, fd.name, r.w - 56), rgb(200, 206, 220));
                drawCommodities(c, r.x + r.w - 26, r.y + 3, fd.commodities, false);
                y += rowH + gap;
                continue;
            }
            // the king in full
            if (icons::available()) drawFactionIcon(c, f, r.x + 5, r.y + 5, 30);
            int ty = r.y + 4;
            int nameLines = 0;
            for (const std::string& l : wrapText(FONT_SMB, fd.name, r.w - 48)) {
                if (++nameLines > 2) break;
                drawText(c, FONT_SMB, r.x + 42, ty, l, theme::text);
                ty += 14;
            }
            drawText(c, FONT_XS, r.x + 42, ty + 2, "Commodities", theme::gold);
            drawCommodities(c, r.x + 42 + textWidth(FONT_XS, "Commodities") + 4, ty, fd.commodities, true);
            ty = std::max(ty + 16, r.y + 40);
            const int x = r.x + 7, w = r.w - 14, bottom = r.y + r.h - 4;
            const UnitDef* fl = nullptr;
            const UnitDef* me = nullptr;
            for (int16_t u : fd.units)
                if (u >= 0) {
                    if (kUnits[u].type == UnitType::Flagship) fl = &kUnits[u];
                    if (kUnits[u].type == UnitType::Mech) me = &kUnits[u];
                }
            auto unit = [&](const char* what, const UnitDef* u, int maxLines) {
                if (!u || ty > bottom - 24) return;
                const int lw = drawText(c, FONT_XS, x, ty, what, theme::gold);
                drawText(c, FONT_XS, x + lw + 5, ty, fitText(FONT_XS, u->name, w - lw - 5), theme::text);
                ty += 12;
                std::string st;
                if (u->cost2 > 0) st += "cost " + std::to_string(u->cost2 / 2);
                if (u->combat > 0) st += std::string(st.empty() ? "" : ", ") + "combat " + std::to_string(u->combat) + (u->combatDice > 1 ? "x" + std::to_string(u->combatDice) : "");
                if (u->move > 0) st += ", move " + std::to_string(u->move);
                if (u->capacity > 0) st += ", capacity " + std::to_string(u->capacity);
                if (u->sustain) st += ", sustain damage";
                for (const std::string& l : wrapText(FONT_XS, st, w)) {  // (the numbers: two lines if need be)
                    drawText(c, FONT_XS, x, ty, l, theme::cyan);
                    ty += 11;
                }
                ty += 1;
                if (const char* ab = tfKingUnitText(u->key)) {
                    const int room = std::max(1, (bottom - ty) / 11);
                    std::vector<std::string> ls = wrapText(FONT_XS, ab, w);
                    const int keep = std::min(maxLines, room);
                    if (int(ls.size()) > keep) {
                        ls.resize(size_t(keep));
                        ls.back() = fitText(FONT_XS, ls.back() + " ...", w);
                    }
                    for (const std::string& l : ls) {
                        drawText(c, FONT_XS, x, ty, l, rgb(196, 202, 218));
                        ty += 11;
                    }
                }
                ty += 5;
            };
            // the mech gets what the flagship leaves (both fit on every screen size so far)
            int flagLines = 7;
            if (fl)
                if (const char* ab = tfKingUnitText(fl->key)) flagLines = std::min(7, int(wrapText(FONT_XS, ab, w).size()));
            unit("FLAGSHIP", fl, flagLines);
            unit("MECH", me, 7);
            y += bigH + gap;
        }
    }
    // (0.89.2) a faction's starting units as unit pictures with their counts (ships first, then the ground forces and structures),
    // wrapped to the box
    // (0.89.92) how many rows drawStartFleet takes for a faction in that width
    static int startFleetRows(int faction, int w) {
        if (faction < 0 || faction >= kFactionCount) return 1;
        const FactionDef& fd = kFactions[faction];
        bool seen[kUnitTypes] = {};
        int kinds = 0;
        for (int i = 0; i < fd.fleetCount; ++i)
            if (fd.fleet[i].count > 0 && !seen[int(fd.fleet[i].type)]) seen[int(fd.fleet[i].type)] = true, ++kinds;
        return kinds && w / kinds < 30 ? 2 : 1;
    }
    void drawStartFleet(Canvas& c, int faction, Rect box, uint32_t col) {
        static const char* const kArt[] = {"unit/carrier", "unit/cruiser", "unit/destroyer", "unit/dreadnought", "unit/flagship", "unit/warsun",
                                           "unit/fighter", "unit/infantry", "unit/mech", "unit/pds", "unit/spacedock"};
        static const UnitType kOrder[] = {UnitType::Flagship, UnitType::WarSun, UnitType::Dreadnought, UnitType::Carrier, UnitType::Cruiser,
                                          UnitType::Destroyer, UnitType::Fighter, UnitType::Mech, UnitType::Infantry, UnitType::PDS, UnitType::SpaceDock};
        auto art = [&](UnitType t) -> const char* {
            switch (t) {
                case UnitType::Carrier: return kArt[0];
                case UnitType::Cruiser: return kArt[1];
                case UnitType::Destroyer: return kArt[2];
                case UnitType::Dreadnought: return kArt[3];
                case UnitType::Flagship:
                case UnitType::Flagship2: return kArt[4];
                case UnitType::WarSun: return kArt[5];
                case UnitType::Fighter: return kArt[6];
                case UnitType::Infantry: return kArt[7];
                case UnitType::Mech: return kArt[8];
                case UnitType::PDS: return kArt[9];
                case UnitType::SpaceDock: return kArt[10];
                default: return nullptr;
            }
        };
        const FactionDef& fd = kFactions[faction];
        int counts[kUnitTypes] = {};
        for (int i = 0; i < fd.fleetCount; ++i) counts[int(fd.fleet[i].type)] += fd.fleet[i].count;
        int kinds = 0;
        for (UnitType t : kOrder) kinds += counts[int(t)] > 0;
        if (!kinds) return;
        // one row when it fits (narrower cells first), else two
        const int perRow = box.w / kinds >= 30 ? kinds : (kinds + 1) / 2;
        const int cellW = std::min(44, box.w / std::max(1, perRow)), cellH = 20;
        const int iw = cellW - 15;
        int x = box.x, y = box.y, inRow = 0;
        for (UnitType t : kOrder) {
            const int n = counts[int(t)];
            if (n <= 0) continue;
            if (inRow == perRow) {
                x = box.x;
                y += cellH;
                inRow = 0;
            }
            const char* a = art(t);
            const bool big = t == UnitType::WarSun || t == UnitType::Dreadnought || t == UnitType::Flagship || t == UnitType::Carrier;
            if (!a || !icons::drawUnitArt(c, a, float(x + iw / 2 + 1), float(y + cellH / 2), big ? iw + 2 : iw - 1, big ? 14 : 13, col))
                drawTextAligned(c, FONT_XS, x, y + 4, iw, Align::Center, unitTypeShort(t), col);
            drawText(c, FONT_XS, x + iw + 2, y + 5, "x" + std::to_string(n), theme::text);
            x += cellW;
            ++inRow;
        }
    }
    // (0.89.0) Twilight's Fall: the card a splice question's highlighted option is (deck, card), {-1, -1} none
    // (0.91.0, the plan after 0.90.0 Step 1: "A picture of the card whenever you choose between cards ... Built once as a shared
    // feature") the card behind the highlighted choice of a question that chooses between cards: action cards (to play, to
    // discard, in the action list), objectives (to keep, score, discard), relics (in the action list), promissory notes (to give,
    // to play). False: no card (yes / no questions and the rest stay as they are; splices and research have their own).
    static bool choiceCard(const Game& g, const Decision& d, int id, tfcards::Kind& k, tfcards::Face& f) {
        f = tfcards::Face();
        if (id < 0) return false;
        auto action = [&](int c) {
            if (c < 0 || c >= kActionCardCount) return false;
            if (kActionCards[c].source == Source::TwilightsFall) return tfcards::tfFace(5, c, k, f);
            return tfcards::baseFace(tfcards::Deck::Action, c, k, f);
        };
        auto note = [&](int n) {
            if (n < 0) return false;
            k = tfcards::Kind::Promissory;
            f.title = noteNameOf(g, n);
            f.text = noteTextOf(g, n);
            const int owner = noteOwner(n);
            if (owner >= 0 && owner < g.numPlayers) {
                f.origin = g.players[size_t(owner)].faction;
                f.sub = "FROM " + std::string(owner == d.player ? "YOU" : factionShortName(g.players[size_t(owner)].faction));
                for (char& ch : f.sub) ch = char(std::toupper(static_cast<unsigned char>(ch)));
            }
            return !f.title.empty();
        };
        switch (d.tag) {
            case Tag::PlayActionCard:
            case Tag::DiscardActionCard: return action(id);
            case Tag::SetupSecret:
            case Tag::ScoreSecret:
            case Tag::ScorePublic:
            case Tag::DiscardSecret:
            case Tag::ImperialScore: return id < kObjectiveCount && tfcards::baseFace(tfcards::Deck::Objective, id, k, f);
            case Tag::GiveNote:
            case Tag::PlayNote:
            case Tag::AbsolNote: return note(id);
            case Tag::ActionChoice:  // the action list: an action card's or a relic's component action
                if (id >= 1000 && id < 2000) return action(id - 1000);
                if (id >= 4000 && id < 5000) return tfcards::baseFace(tfcards::Deck::Relic, id - 4000, k, f);
                return false;
            default: return false;
        }
    }
    static std::pair<int, int> tfPreviewCard(const Decision& d, int id) {
        if (d.tag != Tag::Faction || id < 0) return {-1, -1};
        if (d.ability != int(Ab::TfSplicePick) && d.ability != int(Ab::TfSpliceKeep) && d.ability != int(Ab::TfReveal)) return {-1, -1};
        if (d.value >= 0 && d.value < 4) return id < 1000 ? std::make_pair(d.value, id) : std::make_pair(-1, -1);
        if (id >= 1000 * 4) return {-1, -1};  // (the inaugural splice: deck * 1000 + card)
        return {id / 1000, id % 1000};
    }
    static bool tfSpliceQuestion(const Decision& d) {
        return d.tag == Tag::Faction &&
               (d.ability == int(Ab::TfSplicePick) || d.ability == int(Ab::TfSpliceKeep) || d.ability == int(Ab::TfReveal));
    }
    // (0.89.92) the question's width beside the card: 410 when the card still gets 400 (widescreen), else down to 280
    int spliceListW() const { return std::max(280, std::min(410, W() - 26 - 400)); }
    // ... drawn large, as it looks when it is spliced (0.89.92: to the right of the question, side by side - it was in the middle of
    // the map, under the question)
    void drawTfCardPreview(Canvas& c, int deck, int card, uint32_t now) {
        tfcards::Kind k;
        tfcards::Face f;
        if (!tfcards::tfFace(deck, card, k, f)) return;
        drawCardBeside(c, k, f, now);
    }
    // a card beside the question (0.89.92 for splices; 0.91.0 every choice between cards): as large as the room to the right of it
    void drawCardBeside(Canvas& c, tfcards::Kind k, const tfcards::Face& f, uint32_t now) {
        const Rect q = decisionPanelRect();
        const int x0 = q.x + q.w + 10, x1 = W() - 8;
        const int w = std::min(400 + std::max(0, H() - 480), x1 - x0);  // (0.91.0: larger where the screen has room)
        int h = tfcards::faceHeight(k, f, w);
        const int room = hintY() - topH() - 16;
        int ww = w;
        while (h > room && ww > 200) h = tfcards::faceHeight(k, f, ww -= 10);  // (a tall card: narrower, so all of it shows)
        const Rect r{x0 + (x1 - x0 - ww) / 2, std::max(topH() + 8, (hintY() + topH() - h) / 2), ww, h};
        c.fillRoundRect(r.x - 6, r.y - 6, r.w + 12, r.h + 12, 12, rgb(0, 0, 0), 150);
        tfcards::face(c, k, f, r, now);
    }
    // (the PC interface: the component-action window) the card behind an option of the turn's question, as large as the box lets it
    bool drawActionCard(Canvas& c, Rect box, int option, uint32_t now) {
        const Game& g = session_->game();
        Decision d;
        d.tag = Tag::ActionChoice;
        d.player = int8_t(session_->seat());
        tfcards::Kind k = tfcards::Kind::ActionCard;
        tfcards::Face f;
        if (option >= 2000 && option < 3000 && option - 2000 < kTechCount) {
            const int h = std::min(box.h, box.w * 5 / 8);
            cards::tech(c, option - 2000, Rect{box.x, box.y + (box.h - h) / 2, box.w, h});
            return true;
        }
        if (option >= 4000 && option < 5000 && artcard::has(artcard::Kind::Relic, option - 4000)) {  // (Mobius's relic, its words on it)
            artcard::draw(c, artcard::Kind::Relic, option - 4000, artcard::fit(artcard::Kind::Relic, box), now);
            return true;
        }
        if (!choiceCard(g, d, option, k, f)) return false;
        int w = box.w, h = tfcards::faceHeight(k, f, w);
        while (h > box.h && w > 90) h = tfcards::faceHeight(k, f, w -= 6);
        tfcards::face(c, k, f, Rect{box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, w, h}, now);
        return true;
    }
    bool guidedOff() const { return true; }
    int leaderInPrompt(const Decision& d) const {
        if (d.prompt == leaderPromptKey_) return leaderPromptHit_;
        leaderPromptKey_ = d.prompt;
        leaderPromptHit_ = -1;
        const std::string text = d.prompt + " " + d.context;
        size_t bestLen = 0;
        for (int i = 0; i < kLeaderCount; ++i) {
            const std::string n = plainName(kLeaders[i].name);  // (0.43.3: prompts may name it without the Omega sign)
            if (n.size() > 3 && n.size() > bestLen && text.find(n) != std::string::npos) {
                leaderPromptHit_ = i;
                bestLen = n.size();
            }
        }
        return leaderPromptHit_;
    }
    mutable std::string leaderPromptKey_;
    mutable int leaderPromptHit_ = -1;
    void drawLeaderPreview(Canvas& c, const Game& g, int leader) {
        (void)g;
        const Rect r{mapW() + 6, topH() + 4, W() - mapW() - 10, hintY() - topH() - 8};
        drawPanel(c, r, theme::panel, theme::border, 8, kSideAlpha + 40);
        const LeaderDef& L = kLeaders[leader];
        static const char* kType[3] = {"AGENT", "COMMANDER", "HERO"};
        const uint32_t base = L.type == 0 ? rgb(90, 170, 120) : L.type == 1 ? rgb(90, 140, 210) : rgb(200, 150, 60);
        c.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, 24, 6, shade(base, 0.6f));
        drawTextAligned(c, FONT_MDB, r.x, r.y + 8, r.w, Align::Center, kType[L.type < 0 || L.type > 2 ? 0 : L.type], theme::text);
        int y = r.y + 36;
        if (L.faction >= 0) {
            drawFactionIcon(c, L.faction, r.x + 8, y, 28);
        }
        for (const std::string& l : wrapText(FONT_LG, L.name, r.w - 50)) {
            drawText(c, FONT_LG, r.x + 42, y - 2, l, theme::gold);
            y += 18;
        }
        if (L.faction >= 0) {  // (under the name, however many lines it takes)
            drawText(c, FONT_XS, r.x + 42, y - 1, factionShortName(L.faction), theme::dim);
            y += 14;
        }
        y = std::max(y, r.y + 72) + 6;
        for (const std::string& l : wrapText(FONT_MD, leaderText(leader), r.w - 16)) {
            if (y > r.y + r.h - 20) break;
            drawText(c, FONT_MD, r.x + 8, y, l, theme::text);
            y += 16;
        }
        drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 16, r.w, Align::Center, "Read it, then answer on the left.", theme::faint);
    }
    // (0.82.0 Monuments+) a monument ability's question: its card in the side panel - the moving picture, the name, the text
    void drawMonumentPreview(Canvas& c, int card, uint32_t now) {
        const Rect r{mapW() + 6, topH() + 4, W() - mapW() - 10, hintY() - topH() - 8};
        drawPanel(c, r, theme::panel, theme::border, 8, kSideAlpha + 40);
        const MonumentDef& m = kMonuments[card];
        const int aw = r.w - 8, ah = std::min(150, aw * 3 / 4);
        monumentcard::art(c, card, Rect{r.x + 4, r.y + 4, aw, ah}, now, true, 0.45f);
        int y = r.y + 12 + ah;
        const int u = unitByKey(m.unit);
        for (const std::string& l : wrapText(FONT_LG, u >= 0 ? kUnits[u].name : m.subtitle, r.w - 16)) {
            drawText(c, FONT_LG, r.x + 8, y, l, theme::gold);
            y += 20;
        }
        drawText(c, FONT_XS, r.x + 8, y + 2, m.subtitle, theme::dim);
        y += 18;
        if (*m.stats) {
            for (const std::string& l : wrapText(FONT_SMB, m.stats, r.w - 16)) {
                drawText(c, FONT_SMB, r.x + 8, y, l, theme::cyan);
                y += 14;
            }
            y += 2;
        }
        std::string text = m.text;
        size_t from = 0;
        while (from <= text.size()) {
            const size_t nl = text.find('\n', from);
            const std::string para = text.substr(from, nl == std::string::npos ? std::string::npos : nl - from);
            for (const std::string& l : wrapText(FONT_SM, para, r.w - 16)) {
                if (y > r.y + r.h - 32) break;
                drawText(c, FONT_SM, r.x + 8, y, l, theme::text);
                y += 14;
            }
            y += 4;
            if (nl == std::string::npos) break;
            from = nl + 1;
        }
        drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 16, r.w, Align::Center, "Read it, then answer on the left.", theme::faint);
    }
    void drawStrategyPreview(Canvas& c, const Game& g, int card) {
        const Rect r{mapW() + 6, topH() + 4, W() - mapW() - 10, hintY() - topH() - 8};
        drawPanel(c, r, theme::panel, theme::border, 8, kSideAlpha);
        if (card < 0 || card >= kStrategyCards) return;
        const int cw = r.w - 8;
        cards::strategy(c, card, r.x + 4, r.y + 4, cw);
        int y = r.y + 8 + cards::strategyHeight(cw);
        const int x = r.x + 8, w = r.w - 16;
        if (g.cardTradeGoods[card]) {
            drawText(c, FONT_SMB, x, y, "+" + std::to_string(g.cardTradeGoods[card]) + " trade goods on this card", theme::gold);
            y += 17;
        }
        drawText(c, FONT_SMB, x, y, "Primary", strategyCardColor(card));
        y += 15;
        for (const std::string& l : wrapText(FONT_XS, strategyPrimary(card), w)) {
            drawText(c, FONT_XS, x, y, l, theme::text);
            y += 13;
        }
        y += 6;
        drawText(c, FONT_SMB, x, y, "Secondary", strategyCardColor(card));
        y += 15;
        for (const std::string& l : wrapText(FONT_XS, strategySecondary(card), w)) {
            if (y + 13 > r.y + r.h) break;
            drawText(c, FONT_XS, x, y, l, theme::dim);
            y += 13;
        }
    }

    int sideTop_ = 0;  // (the PC interface: the system card starts here, under the players; 0 the whole side)
    void drawSystemPanel(Canvas& c, const Game& g) {
        const int top = sideTop_ > 0 ? sideTop_ : topH() + 4;
        const Rect p{mapW() + 4, top, W() - mapW() - 8, hintY() - top - 4};
        if (p.h < 60) return;
        if (pcHud()) holo::glass(c, p, 0, 0, 205);
        else drawPanel(c, p, theme::panel, theme::border, 8, kSideAlpha);
        if (const int q = map_.infoPlayer(); q >= 0 && q < g.numPlayers) {  // on a faction's info tiles
            const Player& pl = g.players[size_t(q)];
            int x = p.x + 8, w = p.w - 16, y = p.y + 6;
            drawFactionIcon(c, pl.faction, x, y, 26);
            drawText(c, FONT_MDB, x + 32, y + 4, fitText(FONT_MDB, playerName(g, q) + (q == session_->seat() ? " (you)" : ""), w - 32),
                     pcolours::readable(pcolor(g, q)));
            y += 32;
            auto row = [&](const std::string& a, const std::string& b) {
                drawText(c, FONT_SM, x, y, a, theme::dim);
                drawTextAligned(c, FONT_SMB, x, y, w, Align::Right, b, theme::text);
                y += 17;
            };
            row("Victory points", std::to_string(pl.vp) + " / " + std::to_string(g.vpGoal));
            row("Command tokens", std::to_string(pl.tactic) + " / " + std::to_string(pl.fleet) + " / " + std::to_string(pl.strategy));
            row("Trade goods", std::to_string(pl.tradeGoods));
            row("Commodities", std::to_string(pl.commodities) + " / " + std::to_string(commodityValue(g, pl)));
            row("Action cards", std::to_string(pl.actionCards.size()));
            row("Secret objectives", std::to_string(pl.secrets.size()) + " held");
            row("Technology", std::to_string(pl.techs.size()));
            std::string cards;
            for (int8_t cd : pl.cards) cards += (cards.empty() ? "" : ", ") + std::to_string(cd + 1) + " " + strategyName(cd);
            row("Strategy", cards.empty() ? "-" : fitText(FONT_SMB, cards, w - 70));
            // the play area (0.43.0): what this player has in play, a small card and a line each
            const std::vector<playarea::Item> items = playarea::of(g, q, session_->seat());
            if (!items.empty()) {
                y += 4;
                drawText(c, FONT_SMB, x, y, "In play", theme::gold);
                y += 16;
                for (const playarea::Item& it : items) {
                    if (y > p.y + p.h - 44) {
                        drawText(c, FONT_XS, x, y, "...", theme::dim);
                        y += 13;
                        break;
                    }
                    playarea::drawCard(c, it, x, y, 16, 20, 255, lastNow_);
                    drawText(c, FONT_XS, x + 22, y, fitText(FONT_XS, it.name, w - 22), it.glow ? rgb(140, 225, 255) : theme::text);
                    drawText(c, FONT_XS, x + 22, y + 10, fitText(FONT_XS, it.detail, w - 22), theme::dim);
                    y += 23;
                }
            }
            y += 8;
            for (const std::string& l : wrapText(FONT_XS, keyText("A: faction sheet, secrets and technology."), w)) {
                drawText(c, FONT_XS, x, y, l, theme::faint);
                y += 13;
            }
            return;
        }
        int s = map_.cursor();
        if (const decor::Tile* t = map_.decorAt(g, s)) {  // a Thunder's Edge placeholder (0.24.0)
            int x = p.x + 8, w = p.w - 16, y = p.y + 6;
            drawText(c, FONT_MDB, x, y, fitText(FONT_MDB, decor::name(*t), w), t->kind == decor::ThundersEdge ? rgb(230, 200, 120) : rgb(255, 120, 170));
            y += 22;
            for (const std::string& l : wrapText(FONT_SMB, decor::subtitle(g, *t), w)) {  // 0.44.3: what it is in this game
                drawText(c, FONT_SMB, x, y, l, t->kind == decor::ThundersEdge ? rgb(230, 200, 120) : rgb(255, 140, 150));
                y += 16;
            }
            y += 2;
            for (const std::string& l : wrapText(FONT_XS, decor::about(g, *t), w)) {
                drawText(c, FONT_XS, x, y, l, theme::dim);
                y += 13;
            }
            for (const std::string& l : wrapText(FONT_XS, keyText("A: the tile, large."), w)) {
                drawText(c, FONT_XS, x, y + 4, l, theme::faint);
                y += 13;
            }
            return;
        }
        if (s < 0 || s >= int(g.systems.size())) return;
        const SystemState& sy = g.systems[s];
        const SystemDef& d = sy.d();
        int x = p.x + 8, w = p.w - 16, y = p.y + 6;
        std::string title = sy.home >= 0 ? playerName(g, sy.home) + " home" : d.name;
        drawText(c, FONT_MDB, x, y, fitText(FONT_MDB, title, w), sy.home >= 0 ? pcolours::readable(pcolor(g, sy.home)) : theme::gold);
        y += 19;
        if (const fog::View* fv = session_->fogView(); fv && !fv->sees(s)) {  // (0.89.88) out of sight
            const int seen = fv->lastSeen(s);
            const std::string t = seen < 0 ? "Fog of war: not seen yet" : fv->remembers(s) ? "Fog of war: units as last seen, round " + std::to_string(seen)
                                                                                            : "Fog of war: last seen in round " + std::to_string(seen);
            for (const std::string& l : wrapText(FONT_XS, t, w)) {
                drawText(c, FONT_XS, x, y, l, rgb(160, 190, 240));
                y += 13;
            }
        }
        std::string kind = std::string("Tile ") + d.key;
        if (d.anomalies & kAsteroid) kind += " \xC2\xB7 asteroid field";
        if (d.anomalies & kNebula) kind += " \xC2\xB7 nebula";
        if (d.anomalies & kSupernova) kind += " \xC2\xB7 supernova";
        if (d.anomalies & kRift) kind += " \xC2\xB7 gravity rift";
        uint8_t wh = wormholesOf(g, s);
        if (wh & kAlpha) kind += " \xC2\xB7 \xCE\xB1 wormhole";
        if (wh & kBeta) kind += " \xC2\xB7 \xCE\xB2 wormhole";
        if (wh & kGamma) kind += " \xC2\xB7 \xCE\xB3 wormhole";
        if (wh & kDelta) kind += " \xC2\xB7 \xCE\xB4 wormhole";
        if (s == g.nexus) kind += sy.nexusActive ? " \xC2\xB7 wormhole nexus (active)" : " \xC2\xB7 wormhole nexus (inactive: gamma only)";
        if (s == g.ionStorm) kind += " \xC2\xB7 ion storm token (flips when used)";
        if (sy.frontier) kind += " \xC2\xB7 frontier token (Dark Energy Tap / Exploration Probe explore it)";
        for (const std::string& l : wrapText(FONT_XS, kind, w)) {
            drawText(c, FONT_XS, x, y, l, theme::dim);
            y += 13;
        }
        // 0.43.0 (owner): what the anomaly does, in red (as the viewer sees it - Veldyr home nebula, scars...)
        {
            const uint8_t an = anomaliesFor(g, session_->seat(), s);
            std::string rule;
            if (an & kAsteroid) rule += "Asteroid field: ships can't move into or through it (Antimass Deflectors let them). ";
            if (an & kNebula) rule += "Nebula: ships move in only when it is the active system; ships leaving it move 1; the defender gets +1 on combat rolls. ";
            if (an & kSupernova) rule += "Supernova: ships can't move into or through it. ";
            if ((an & kRift) || dimensionalTear(g, s))
                rule += "Gravity rift: ships moving out of or through it get +1 move; each rolls as it leaves - on 1 to 3 it is removed from the board, with what it carries. ";
            if (scarAt(g, s)) rule += "Entropic scar: no unit abilities in it or against units in it (space cannon, barrage, bombardment, sustain damage, production...). ";
            if (sy.fracture) rule += "The Fracture (active - in play): reached through the ingress and egress points. ";
            for (const std::string& l : wrapText(FONT_XS, rule, w)) {
                drawText(c, FONT_XS, x, y, l, rgb(240, 90, 80));
                y += 13;
            }
        }
        if (sy.custodians) {
            drawText(c, FONT_XS, x, y, "Custodians token: 6 influence to remove", rgb(240, 220, 150));
            y += 13;
        }
        if (std::find(g.dsGlory.begin(), g.dsGlory.end(), int16_t(s)) != g.dsGlory.end()) {  // Discordant Stars (0.39.0)
            drawText(c, FONT_XS, x, y, "Glory token: natural 10s in combat here make 1 more hit", rgb(240, 160, 120));
            y += 13;
        }
        y += 3;
        for (int16_t pl : sy.planets) {
            const PlanetState& ps = g.planets[pl];
            const PlanetDef& pd = kPlanets[ps.def];
            c.hline(x, x + w, y, theme::border);
            y += 3;
            // name, then trait / specialty / legendary icons, then resources and influence
            std::vector<std::string> marks;
            const std::vector<Trait> traits = traitsOf(g, pl);  // (owner 2026-11-13: as they are now - Terraform gives all three)
            for (Trait tr : traits) {  // (Thunder's Edge: some have two)
                if (tr == Trait::Cultural) marks.push_back("cultural");
                if (tr == Trait::Hazardous) marks.push_back("hazardous");
                if (tr == Trait::Industrial) marks.push_back("industrial");
            }
            static const char* kSkip[4] = {"propulsion", "biotic", "warfare", "cybernetic"};
            for (int sc = 0; sc < 4; ++sc)
                if ((planetSkips(g, pl) >> sc) & 1) marks.push_back(kSkip[sc]);
            if (pd.skip2 != TechColor::None && pd.skip2 == pd.skip) marks.push_back(kSkip[int(pd.skip2) & 3]);
            if (isLegendaryPlanet(g, pl)) marks.push_back("legendary_complete");
            int markW = icons::available() ? int(marks.size()) * 15 : 0;
            int nw = drawText(c, FONT_SMB, x, y, fitText(FONT_SMB, pd.name, w - 50 - markW), ps.exhausted ? theme::dim : theme::text);
            if (markW)
                for (size_t k = 0; k < marks.size(); ++k) icons::draw(c, marks[k], x + nw + 4 + int(k) * 15, y + 1, 14, ps.exhausted ? 150 : 255);
            drawResourceIcon(c, x + w - 32, y + 7, 19, planetResources(g, pl), FONT_XS, false);
            drawResourceIcon(c, x + w - 9, y + 7, 19, planetInfluence(g, pl), FONT_XS, true);
            y += 16;
            std::string sub;
            if (ps.owner >= 0) sub = playerName(g, ps.owner) + (ps.exhausted ? " (exhausted)" : "");
            else sub = "Unclaimed";
            for (size_t k = 0; k < traits.size(); ++k) sub += std::string(k ? "/" : " \xC2\xB7 ") + traitName(traits[k]);
            if (pd.flags & kPlanetStation) sub += " \xC2\xB7 space station";
            for (int sc = 0; sc < 4; ++sc)
                if ((planetSkips(g, pl) >> sc) & 1)
                    sub += std::string(" \xC2\xB7 ") + (pd.skip == TechColor(sc) && pd.skip2 == TechColor(sc) ? "2 " : "") + colorName(TechColor(sc)) + " skip";
            if (isLegendaryPlanet(g, pl)) sub += " \xC2\xB7 legendary";
            if (ps.sleeper) sub += " \xC2\xB7 sleeper token";  // (Titans: Terragenesis / Awaken)
            int sx = x;
            if (ps.owner >= 0) {  // the owner's control token
                cards::controlToken(c, g.players[ps.owner].faction, pcolor(g, ps.owner), x + 6, y + 6, 12);
                sx += 15;
            }
            drawText(c, FONT_XS, sx, y, fitText(FONT_XS, sub, w - (sx - x)), ps.owner >= 0 ? pcolours::readable(pcolor(g, ps.owner)) : theme::faint);
            y += 13;
            bool branch = false, trap = false;  // Branch Offices (Veldyr), Traps (Li-Zho) - Discordant Stars 0.42.0
            for (int16_t b : g.dsBranch) branch = branch || b == pl;
            for (int16_t t : g.dsTrap) trap = trap || t == pl;
            if (!ps.attachments.empty() || pl == g.dsBasePlanet || pl == g.dsKeyPlanet || branch || trap || ps.terraform || ps.ulHero || ps.nanoForge ||
                std::find(g.dsCores.begin(), g.dsCores.end(), pl) != g.dsCores.end()) {
                std::string at;
                for (int16_t a : ps.attachments) at += (at.empty() ? "" : ", ") + std::string(kExploreCards[a].name);
                if (ps.terraform) at += std::string(at.empty() ? "" : ", ") + "Terraform (+1/+1, all three traits)";  // (Titans note)
                if (ps.ulHero) at += std::string(at.empty() ? "" : ", ") + "Ul the Progenitor (+3/+3, Space Cannon 5 x3)";
                if (ps.nanoForge) at += std::string(at.empty() ? "" : ", ") + "Nano-Forge (+2/+2, a legendary planet)";  // (Codex II relic)
                for (int k = 0; k < 4; ++k)
                    if (g.dsBranch[k] == pl) {
                        const int vd = playerOfFaction(g, "veldyr");
                        at += (at.empty() ? "" : ", ") + std::string(vd >= 0 ? factionNoteName(g.players[size_t(vd)].faction, kNoteFaction + k) : "Branch Office");
                    }
                const int lz = playerOfFaction(g, "lizho");
                for (int k = 0; k < 5; ++k)  // (face down: the Li-Zho player sees which)
                    if (g.dsTrap[k] == pl) at += (at.empty() ? "" : ", ") + (lz >= 0 && g.players[size_t(lz)].human ? std::string("Trap: ") + trapName(k) : std::string("a Trap (face down)"));
                if (std::find(g.dsCores.begin(), g.dsCores.end(), pl) != g.dsCores.end()) at += (at.empty() ? "" : ", ") + std::string("Core token");
                if (pl == g.dsBasePlanet) at += (at.empty() ? "" : ", ") + std::string("Gledge Base");
                if (pl == g.dsKeyPlanet) at += (at.empty() ? "" : ", ") + std::string("Encryption Key");
                for (const std::string& l : wrapText(FONT_XS, "Attached: " + at, w)) {
                    drawText(c, FONT_XS, x, y, l, theme::gold);
                    y += 13;
                }
            }
            for (int q = 0; q < kSides; ++q) {  // (0.45.0: neutral units too - the Fracture's guards)
                if ((q >= g.numPlayers && q != kNeutral) || ps.units[q].empty()) continue;
                for (const std::string& l : wrapText(FONT_XS, (q == kNeutral ? "Neutral: " : "") + forceText(ps.units[q]), w - 6)) {
                    drawText(c, FONT_XS, x + 6, y, l, pcolours::readable(pcolor(g, q)));
                    y += 13;
                }
            }
            if (y > p.y + p.h - 40) break;
        }
        bool header = false;
        for (int q = 0; q < kSides; ++q) {  // (0.45.0, tester: neutral ships too - the Fracture's guards weren't shown)
            if ((q >= g.numPlayers && q != kNeutral) || sy.space[q].empty()) continue;
            if (!header) {
                c.hline(x, x + w, y + 1, theme::border);
                y += 4;
                drawText(c, FONT_SMB, x, y, "In space", theme::cyan);
                y += 15;
                header = true;
            }
            drawText(c, FONT_XS, x, y, playerName(g, q) + ":", pcolours::readable(pcolor(g, q)));
            y += 13;
            for (const std::string& l : wrapText(FONT_XS, forceText(sy.space[q]), w - 6)) {
                if (y > p.y + p.h - 14) break;
                drawText(c, FONT_XS, x + 6, y, l, theme::text);
                y += 13;
            }
        }
        std::string tok;
        for (int q = 0; q < g.numPlayers; ++q)
            if (sy.hasToken(q)) tok += (tok.empty() ? "" : ", ") + playerName(g, q);
        if (!tok.empty() && y < p.y + p.h - 14)
            drawText(c, FONT_XS, x, p.y + p.h - 15, fitText(FONT_XS, "Activated by: " + tok, w), theme::dim);
    }

    void drawPlayersPanel(Canvas& c, const Game& g) {
        const Rect p{mapW() + 4, topH() + 4, W() - mapW() - 8, hintY() - topH() - 8};
        drawPanel(c, p, theme::panel, theme::border, 8, kSideAlpha);
        int x = p.x + 8, w = p.w - 16, y = p.y + 6;
        drawText(c, FONT_MDB, x, y, "Players", theme::gold);
        drawTextAligned(c, FONT_XS, x, y + 4, w, Align::Right, "turn order", theme::faint);
        y += 22;
        std::vector<int> order = initiativeOrder(g);
        int rowH = std::min(48, (p.h - 30) / std::max(1, g.numPlayers));
        for (int q : order) {
            const Player& pl = g.players[q];
            if (q == g.activePlayer) c.fillRoundRect(x - 4, y - 1, w + 8, rowH - 3, 5, theme::panelHi);
            c.fillRect(x, y + 2, 4, rowH - 6, pcolor(g, q));
            const int is = icons::available() ? 15 : 0;
            if (is) drawFactionIcon(c, pl.faction, x + 7, y, is, pl.passed ? 140 : 255);
            std::string name = playerName(g, q) + (q == session_->human() ? " (you)" : "") + (q == g.speaker ? " \xE2\x98\x85" : "");
            const int nx = x + 8 + (is ? is + 3 : 0);
            const std::string shownName = fitText(FONT_SMB, name, w - 50 - (is ? is + 3 : 0));
            drawText(c, FONT_SMB, nx, y, shownName, pl.passed ? theme::dim : pcolours::readable(pcolor(g, q)));
            const bool tyrant = tfOn(g) && q == g.tf.tyrant;  // (0.89.0) Twilight's Fall: the tyrant token after the name
            if (tyrant) drawTyrantToken(c, float(nx + textWidth(FONT_SMB, shownName) + 14), float(y + 1), 22.f, pl.passed ? 140 : 255, 0);
            if (q < int(leagueNames_.size()) && !leagueNames_[size_t(q)].empty()) {  // (0.80.11) the rival commander in that seat
                const int cx = nx + textWidth(FONT_SMB, shownName) + 6 + (tyrant ? 26 : 0), room = x + w - 50 - cx;
                if (room > 30) drawText(c, FONT_XS, cx, y + 3, fitText(FONT_XS, leagueNames_[size_t(q)], room), theme::dim);
            }
            drawTextAligned(c, FONT_SMB, x, y, w, Align::Right, std::to_string(pl.vp) + " VP", theme::gold);
            std::string cards;
            for (int8_t cd : pl.cards) {
                bool used = (pl.cardsUsed >> cd) & 1;
                cards += std::string(cards.empty() ? "" : " ") + std::to_string(cd + 1) + strategyName(cd)[0] + (used ? "\xE2\x9C\x93" : "");
            }
            if (pl.passed) cards += " passed";
            char buf[96];
            std::snprintf(buf, sizeof buf, "T%d F%d S%d  TG%d  AC%zu  %zu planets", pl.tactic, pl.fleet, pl.strategy, pl.tradeGoods,
                          pl.actionCards.size(), controlledPlanets(g, q).size());
            if (rowH >= 40) {
                drawText(c, FONT_XS, x + 8, y + 15, fitText(FONT_XS, cards.empty() ? "-" : cards, w - 8), theme::dim);
                drawText(c, FONT_XS, x + 8, y + 28, fitText(FONT_XS, buf, w - 8), theme::faint);
            } else {
                drawText(c, FONT_XS, x + 8, y + 15, fitText(FONT_XS, cards + "  " + buf, w - 8), theme::dim);
            }
            y += rowH;
        }
    }

    // Side panel showing a fight as it happens: both sides, dice, result.
    // (the PC interface, boards Combat and Ground combat) the fight at the side: who, what is left, each roll with its dice, the button
    void drawCombatPc(Canvas& c, const Game& g, uint32_t now) {
        const Rect p{mapW() + 4, topH() + 12, W() - mapW() - 10, hintY() - topH() - 20};
        const uint32_t red = rgb(232, 90, 78);
        const Rect in = holo::window(c, p, combat_.title, combat_.where, red);
        hits::addBlock(p);
        const int x = in.x + 11, w = in.w - 22;
        int y = in.y + 9;
        if (!combat_.fireOnly) {
            auto side = [&](int pl, const Force& f, const char* role) {
                if (pl >= 0 && pl < g.numPlayers) drawFactionIcon(c, g.players[size_t(pl)].faction, x, y, 18);
                drawTextAligned(c, FONT_XS, x, y + 3, w, Align::Right, role, theme::dim);
                drawText(c, FONT_MDB, x + 23, y, fitText(FONT_MDB, playerName(g, pl), w - 78), pcolours::readable(pcolor(g, pl)));
                y += 20;
                std::string t = forceText(f);
                if (t.empty()) t = combat_.space ? "no ships left" : "no ground forces left";
                int n = 0;
                for (const std::string& l : wrapText(FONT_SM, t, w)) {
                    if (n++ >= 3) break;
                    drawText(c, FONT_SM, x, y, l, f.empty() ? theme::faint : theme::text);
                    y += 15;
                }
            };
            side(combat_.pa, combat_.a, "attacker");
            drawTextAligned(c, FONT_SMB, x, y + 1, w, Align::Center, "VS", holo::tintText());
            y += 19;
            side(combat_.pb, combat_.b, "defender");
            y += 5;
            holo::rule(c, x, x + w, y);
            y += 8;
        }
        const bool held = session_->holding() && session_->heldKind() == EventKind::CombatEnd;
        std::vector<std::string> result = combat_.ended ? wrapText(FONT_XS, combat_.result, w - 8) : std::vector<std::string>();
        if (result.size() > 2) result.resize(2);
        const int resultH = combat_.ended && !combat_.fireOnly ? 33 + 13 * std::max(1, int(result.size())) : 0, btnH = combat_.fireOnly ? 0 : 40;
        const int foot = p.y + p.h - 8 - btnH - resultH;
        // the rolls, newest last: who rolled for what, the dice, the hits
        const int size = 26, per = std::max(1, (w - 42) / (size + 2));
        auto heightOf = [&](const Roll& r) { return 18 + std::max(1, (std::min<int>(int(r.dice.size()), per * 2) + per - 1) / per) * (size + 3) + 6; };
        int first = int(combat_.rolls.size()), room = foot - y;
        while (first > 0 && room - heightOf(combat_.rolls[size_t(first - 1)]) >= 0) room -= heightOf(combat_.rolls[size_t(--first)]);
        if (first == int(combat_.rolls.size()) && first > 0) --first;
        for (size_t i = size_t(first); i < combat_.rolls.size(); ++i) {
            const Roll& r = combat_.rolls[i];
            const std::string head = playerName(g, r.player) + " \xC2\xB7 " + r.label;
            if (capsWidth(FONT_CAP, head, 1.2f) <= w) drawCaps(c, FONT_CAP, x, y, head, pcolours::readable(pcolor(g, r.player)), 1.2f);
            else drawText(c, FONT_XS, x, y, fitText(FONT_XS, head, w), pcolours::readable(pcolor(g, r.player)));
            y += 17;
            dice::Timing tm;
            tm.start = r.time;
            tm.roll = 450;
            const int shown = std::min<int>(int(r.dice.size()), per * 2);
            for (int k = 0; k < shown; ++k) {
                const int nd = r.need[size_t(k)];  // (negative = a 1-3 roll)
                const bool hit = nd < 0 ? r.dice[size_t(k)] <= -nd : r.dice[size_t(k)] >= nd;
                dice::drawD10(c, float(x + k % per * (size + 2) + size / 2), float(y + k / per * (size + 3) + size / 2), float(size), r.dice[size_t(k)], hit,
                              tm.spin(now, k, int(r.dice.size())), -1);
            }
            if (r.dice.empty()) drawText(c, FONT_XS, x, y + 6, "no dice", theme::faint);
            if (int(r.dice.size()) > shown) drawText(c, FONT_XS, x + w - 42, y + size + 8, "+" + std::to_string(int(r.dice.size()) - shown), theme::dim);
            drawTextAligned(c, FONT_MDB, x, y + 4, w, Align::Right, std::to_string(r.hits) + (r.hits == 1 ? " hit" : " hits"), r.hits ? rgb(92, 220, 116) : theme::dim);
            y += std::max(1, (shown + per - 1) / per) * (size + 3) + 7;
        }
        if (!combat_.lastLoss.empty() && y < foot - 15)
            for (const std::string& l : wrapText(FONT_XS, combat_.lastLoss, w)) {
                if (y > foot - 13) break;
                drawText(c, FONT_XS, x, y, l, theme::dim);
                y += 13;
            }
        if (resultH) {
            const Rect r{x - 3, foot + 2, w + 6, resultH - 6};
            const uint32_t wc = combat_.winner >= 0 ? pcolor(g, combat_.winner) : theme::dim;
            holo::glass(c, r, 1, wc, 250, false);
            c.fillRect(r.x, r.y, 4, r.h, wc);
            const std::string t = combat_.winner >= 0 ? (combat_.winner == session_->human() ? "You win!" : playerName(g, combat_.winner) + " wins") : "No winner";
            drawTextAligned(c, FONT_MDB, r.x, r.y + 3, r.w, Align::Center, fitText(FONT_MDB, t, w), theme::text);
            for (size_t k = 0; k < result.size(); ++k) drawTextAligned(c, FONT_XS, r.x, r.y + 23 + int(k) * 13, r.w, Align::Center, result[k], theme::dim);
        }
        if (btnH) {
            const Rect b{x - 1, p.y + p.h - 40, w + 2, 32};
            if (held) {
                holo::button(c, b, "Continue", "A", holo::Btn_::Primary, true);
                hits::addButton(b, Btn::A);
            } else if (!combat_.ended && !(ui_ && !peek_)) {
                holo::button(c, b, "Skip the combat", "START");
                hits::addButton(b, Btn::Start);
            }
        }
    }
    void drawCombatPanel(Canvas& c, const Game& g, uint32_t now) {
        if (pcHud()) {
            drawCombatPc(c, g, now);
            return;
        }
        const Rect p{mapW() + 4, topH() + 4, W() - mapW() - 8, hintY() - topH() - 8};
        drawPanel(c, p, rgb(26, 14, 18), rgb(150, 50, 50), 8, kSideAlpha + 30);
        int x = p.x + 8, w = p.w - 16, y = p.y + 6;
        std::string title = combat_.title;
        for (char& ch : title) ch = char(std::toupper(static_cast<unsigned char>(ch)));
        drawText(c, FONT_MDB, x, y, fitText(FONT_MDB, title, w), rgb(255, 110, 100));
        y += 19;
        drawText(c, FONT_XS, x, y, fitText(FONT_XS, combat_.where, w), theme::dim);
        y += 16;
        if (!combat_.fireOnly) {
            auto side = [&](int pl, const Force& f, const char* role) {
                c.fillRoundRect(x - 2, y, w + 4, 2, 1, pcolor(g, pl));
                y += 4;
                int ix = icons::available() ? 18 : 0;
                if (ix && pl >= 0 && pl < g.numPlayers) drawFactionIcon(c, g.players[pl].faction, x, y - 1, 16);
                drawText(c, FONT_SMB, x + ix, y, fitText(FONT_SMB, playerName(g, pl), w - 60 - ix), pcolours::readable(pcolor(g, pl)));
                drawTextAligned(c, FONT_XS, x, y + 2, w, Align::Right, role, theme::faint);
                y += 16;
                std::string t = forceText(f);
                if (t.empty()) t = combat_.space ? "no ships left" : "no ground forces left";
                int n = 0;
                for (const std::string& l : wrapText(FONT_XS, t, w - 4)) {
                    if (n++ >= 4) break;
                    drawText(c, FONT_XS, x + 4, y, l, f.empty() ? theme::faint : theme::text);
                    y += 13;
                }
                y += 4;
            };
            side(combat_.pa, combat_.a, "attacker");
            drawTextAligned(c, FONT_SMB, x, y - 2, w, Align::Center, "vs", rgb(255, 110, 100));
            y += 12;
            side(combat_.pb, combat_.b, "defender");
        }
        c.hline(x, x + w, y, rgb(90, 40, 40));
        y += 5;
        // dice, newest last
        int resultH = combat_.ended && !combat_.fireOnly ? 40 : 0;
        int room = p.y + p.h - 6 - resultH - y;
        int per = 40;
        int first = std::max(0, int(combat_.rolls.size()) - std::max(1, room / per));
        for (size_t i = size_t(first); i < combat_.rolls.size(); ++i) {
            const Roll& r = combat_.rolls[i];
            drawText(c, FONT_XS, x, y, fitText(FONT_XS, playerName(g, r.player) + " \xC2\xB7 " + r.label, w), pcolours::readable(pcolor(g, r.player)));
            y += 14;
            int dx = x;
            dice::Timing tm;  // (0.22.0: little ten-sided dice that tumble for a moment)
            tm.start = r.time;
            tm.roll = 450;
            for (size_t k = 0; k < r.dice.size(); ++k) {
                if (dx + 18 > x + w - 34) break;
                const int nd = r.need[k];  // (0.91.15: negative = a 1-3 roll, ti::dieHit)
                bool hit = nd < 0 ? r.dice[k] <= -nd : r.dice[k] >= nd;
                dice::drawD10(c, float(dx + 9), float(y + 10), 21.f, r.dice[k], hit, tm.spin(now, int(k), int(r.dice.size())), -1);
                dx += 20;
            }
            if (r.dice.empty()) drawText(c, FONT_XS, dx, y + 3, "no dice", theme::faint);
            drawTextAligned(c, FONT_SMB, x, y + 1, w, Align::Right,
                            std::to_string(r.hits) + (r.hits == 1 ? " hit" : " hits"), r.hits ? rgb(255, 140, 120) : theme::faint);
            y += 24;
        }
        if (!combat_.lastLoss.empty() && y < p.y + p.h - resultH - 16) {
            drawText(c, FONT_XS, x, y, fitText(FONT_XS, combat_.lastLoss, w), theme::dim);
        }
        if (resultH) {
            int ry = p.y + p.h - resultH - 4;
            uint32_t wc = combat_.winner >= 0 ? pcolor(g, combat_.winner) : theme::dim;
            c.fillRoundRect(x - 2, ry, w + 4, resultH, 6, shade(wc, 0.3f));
            c.frameRoundRect(x - 2, ry, w + 4, resultH, 6, wc, 2);
            std::string t = combat_.winner >= 0 ? (combat_.winner == session_->human() ? "You win!" : playerName(g, combat_.winner) + " wins")
                                                 : "No winner";
            drawTextAligned(c, FONT_MDB, x, ry + 3, w, Align::Center, fitText(FONT_MDB, t, w), theme::text);
            drawTextAligned(c, FONT_XS, x, ry + 23, w, Align::Center, fitText(FONT_XS, combat_.result, w - 4), theme::dim);
        }
    }

    // Side panel during the agenda phase: the agenda, its outcomes and the votes so far.
    void drawAgendaPanel(Canvas& c, const Game& g) {
        const Rect p{mapW() + 4, topH() + 4, W() - mapW() - 8, hintY() - topH() - 8};
        drawPanel(c, p, rgb(14, 20, 40), rgb(80, 120, 210), 8, kSideAlpha + 30);
        int x = p.x + 8, w = p.w - 16, y = p.y + 6;
        int a = g.currentAgenda;
        drawText(c, FONT_MDB, x, y, "AGENDA", rgb(140, 180, 255));
        y += 19;
        if (a < 0) {
            for (const std::string& l : wrapText(FONT_SM, agendaResult_, w)) {
                drawText(c, FONT_SM, x, y, l, theme::text);
                y += 15;
            }
            return;
        }
        int shown = a;
        bool hidden = false;
        if (!std::strcmp(kAgendas[a].key, "covert") && g.covertAgenda >= 0) {
            if (g.speaker == session_->human()) shown = g.covertAgenda;
            else hidden = true;
        }
        for (const std::string& l : wrapText(FONT_SMB, kAgendas[shown].name, w)) {
            drawText(c, FONT_SMB, x, y, l, theme::text);
            y += 15;
        }
        drawText(c, FONT_XS, x, y, kAgendas[shown].law ? "Law" : "Directive", theme::dim);
        y += 15;
        // votes so far (counted first: the card text may use the room the vote list doesn't need)
        std::vector<std::pair<int, int>> tally;  // outcome, votes
        int voters = 0;
        for (int q = 0; q < g.numPlayers && q < int(g.votedFor.size()); ++q) {
            if (g.votedFor[q] == kNoVote) continue;
            ++voters;
            bool found = false;
            for (auto& t : tally)
                if (t.first == g.votedFor[q]) {
                    t.second += g.voteCount[q];
                    found = true;
                }
            if (!found) tally.push_back({g.votedFor[q], g.voteCount[q]});
        }
        auto para = [&](const std::string& head, const std::string& text, uint32_t col, int maxLines) {
            std::vector<std::string> ls = wrapText(FONT_XS, head + text, w);
            if (int(ls.size()) > maxLines) {  // cut: say so with an ellipsis on the last line shown
                ls.resize(std::max(1, maxLines));
                std::string& last = ls.back();
                while (!last.empty() && textWidth(FONT_XS, last + "\xE2\x80\xA6") > w) last.pop_back();
                while (!last.empty() && last.back() == ' ') last.pop_back();
                last += "\xE2\x80\xA6";
            }
            for (const std::string& l : ls) {
                drawText(c, FONT_XS, x, y, l, col);
                y += 12;
            }
            y += 3;
        };
        if (hidden) {
            para("", "Covert Legislation: only the speaker knows what is being voted on.", theme::gold, 5);
        } else {
            bool fa = kAgendas[shown].elect == Elect::ForAgainst;
            std::string forText = std::string(fa ? "For: " : "") + agendaText(shown, false);
            std::string againstText = fa ? std::string("Against: ") + agendaText(shown, true) : std::string();
            int nf = int(wrapText(FONT_XS, forText, w).size());
            int na = fa ? int(wrapText(FONT_XS, againstText, w).size()) : 0;
            int reserve = 5 + 16 + 15 * std::max<int>(1, int(tally.size())) + 4 + 12 * voters + 6 +
                          (agendaResult_.empty() ? 0 : 50);
            int room = std::max(10, (p.y + p.h - y - reserve - (fa ? 6 : 3)) / 12);  // lines for both parts
            int la = na, lf = nf;
            if (nf + na > room) {
                la = fa ? std::min(na, std::max(3, room / 3)) : 0;
                lf = std::max(5, room - la);
            }
            para("", forText, rgb(200, 210, 230), lf);
            if (fa) para("", againstText, rgb(200, 210, 230), la);
        }
        c.hline(x, x + w, y, rgb(60, 80, 130));
        y += 5;
        drawText(c, FONT_SMB, x, y, "Votes", theme::gold);
        y += 16;
        if (tally.empty()) {
            drawText(c, FONT_XS, x, y, "None yet", theme::faint);
            y += 13;
        }
        int elect = int(kAgendas[shown].elect);
        auto outcomeLabel = [&](int o) -> std::string {
            if (hidden && kAgendas[g.covertAgenda].elect == Elect::ForAgainst) return o == 0 ? "For" : "Against";
            switch (Elect(elect)) {
                case Elect::ForAgainst: return o == 0 ? "For" : "Against";
                case Elect::Player: return playerName(g, o);
                case Elect::Planet:
                case Elect::NonHome:
                case Elect::NonHomePlanet: return kPlanets[g.planets[o].def].name;
                case Elect::UnitUpgrade: return o >= 0 && o < kTechCount ? kTechs[o].name : std::to_string(o);
                case Elect::Law: return kAgendas[o].name;
                case Elect::ScoredSecret: return kObjectives[o].name;
                case Elect::StrategyCard: return strategyName(o);
                default: return std::to_string(o);
            }
        };
        for (auto& t : tally) {
            drawText(c, FONT_SM, x + 4, y, fitText(FONT_SM, outcomeLabel(t.first), w - 50), theme::text);
            drawTextAligned(c, FONT_SMB, x, y, w, Align::Right, std::to_string(t.second), theme::gold);
            y += 15;
        }
        y += 4;
        for (int q = 0; q < g.numPlayers && q < int(g.votedFor.size()); ++q) {
            if (y > p.y + p.h - 30) break;
            if (g.votedFor[q] == kNoVote) continue;
            drawText(c, FONT_XS, x, y,
                     fitText(FONT_XS, playerName(g, q) + ": " + std::to_string(g.voteCount[q]) + " for " + outcomeLabel(g.votedFor[q]), w),
                     pcolours::readable(pcolor(g, q)));
            y += 12;
        }
        if (!agendaResult_.empty()) {
            int ry = p.y + p.h - 48;
            c.fillRoundRect(x - 2, ry, w + 4, 44, 6, rgb(30, 45, 80));
            auto lines = wrapText(FONT_XS, agendaResult_, w - 6);
            int yy = ry + 3;
            for (size_t i = 0; i < lines.size() && i < 3; ++i) {
                drawText(c, FONT_XS, x + 2, yy, lines[i], theme::text);
                yy += 13;
            }
        }
    }

    void drawFeed(Canvas& c, uint32_t now, bool withDecision) {
        const auto& feed = session_->feed();
        if (feed.empty()) return;
        const Game& g = session_->game();
        int n = std::min<int>(withDecision ? 3 : 4, int(feed.size()));
        int h = n * 14 + 6;
        int y0 = hintY() - h - 2;
        const int fw = feedRight_ > 0 ? std::max(200, feedRight_) : mapW();
        feedRight_ = 0;  // (set again by the next frame's layout)
        c.fillRect(0, y0, fw, h + 2, rgb(4, 6, 12), 175);
        int y = y0 + 3;
        for (int i = int(feed.size()) - n; i < int(feed.size()); ++i) {
            const FeedLine& f = feed[i];
            uint32_t col = f.player >= 0 ? pcolours::readable(pcolor(g, f.player)) : theme::gold;
            if (f.kind == EventKind::Dice) col = rgb(200, 205, 220);
            if (f.kind == EventKind::Warning) col = rgb(255, 200, 120);
            int age = int(now - f.time);
            int alpha = (i == int(feed.size()) - 1 && age < 400) ? 255 : 215;
            drawText(c, FONT_XS, 6, y, fitText(FONT_XS, f.text, fw - 12), col, alpha);
            y += 14;
        }
    }

    // ------------------------------------------------------------- overlays
    void updateOverlay(App& app, const Input& in) {
        const Game& g = session_->game();
        if (sheetWanted_ >= 0) {  // (the players' table: a faction clicked)
            info_ = factionScreen(g, session_->seat(), sheetWanted_);
            sheetWanted_ = -1;
            overlay_ = Overlay::None;
            return;
        }
        switch (overlay_) {
            case Overlay::Menu: {
                if (menuWeb_) {
                    updateMenuWeb(in);
                    break;
                }
                // (0.82.0) the rows -> the items (menuIds: "Monuments" after "Laws" in Monuments+ games)
                const std::vector<int> ids = menuIds();
                const int n = int(ids.size());
                if (menuSel_ >= n) menuSel_ = 0;
                if (in.pressed(Btn::Up)) menuSel_ = (menuSel_ + n - 1) % n;
                if (in.pressed(Btn::Down)) menuSel_ = (menuSel_ + 1) % n;
                const int mid = ids[size_t(menuSel_)];
                if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) overlay_ = Overlay::None;
                if (mid == 11 && (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::A))) {
                    int sp = (speed_ + (in.pressed(Btn::Left) ? 3 : 1)) % 4;
                    app.settings().setInt("ai_speed", sp);
                    app.settings().save();
                    speed_ = sp;
                    return;
                }
                if (mid == 12 && (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::A))) {
                    int m = (cardPause_ + (in.pressed(Btn::Left) ? 2 : 1)) % 3;
                    app.settings().setInt("card_pause", m);
                    app.settings().save();
                    cardPause_ = m;
                    session_->setCardPause(m);
                    return;
                }
                if (mid == 13 && (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::A))) {
                    const bool on = !map_.borders();
                    app.settings().setInt("map_borders", on ? 1 : 0);
                    app.settings().save();
                    map_.setBorders(on);
                    return;
                }
                if (mid == 14 && (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::A))) {
                    const bool on = app.settings().getInt("info_tiles", 1) == 0;
                    app.settings().setInt("info_tiles", on ? 1 : 0);
                    app.settings().save();
                    map_.setInfoTiles(on);
                    return;
                }
                if ((mid == 15 || mid == 16) && (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::A))) {
                    const bool music = mid == 15;
                    int v = music ? audio::musicVolume() : audio::soundVolume();
                    v = in.pressed(Btn::Left) ? std::max(0, v - 1) : in.pressed(Btn::Right) ? std::min(10, v + 1) : (v + 1) % 11;
                    if (music) audio::setMusicVolume(v);
                    else audio::setSoundVolume(v);
                    app.settings().setInt(music ? "music_vol" : "sound_vol", v);
                    app.settings().save();
                    if (!in.pressed(Btn::A)) audio::play(audio::Sfx::Toggle);
                    return;
                }
                if (in.pressed(Btn::A)) {
                    int h = session_->seat();
                    fromMenu_ = (mid >= 2 && mid <= 10) || mid == 18;  // the screens opened from here come back here
                    switch (mid) {
                        case 0: overlay_ = Overlay::None; break;
                        case 1:
                            if (!factionsChosen(g)) {  // (0.89.93: Twilight's Fall before the kings - nobody to negotiate with yet)
                                overlay_ = Overlay::None;
                                info_ = makeNotYetScreen(g);
                                fromMenu_ = true;
                                break;
                            }
                            menuWeb_ = true, webDirect_ = false;
                            if (webSel_ < 0 || webSel_ >= g.numPlayers || webSel_ == h) webSel_ = firstWebPick();
                            break;
                        case 2: overlay_ = Overlay::Objectives; break;
                        case 3:
                            overlay_ = Overlay::None;
                            info_ = makeLawScreen(g, h);
                            break;
                        case 4:
                            overlay_ = Overlay::None;
                            info_ = makeHandScreen(g, h);
                            break;
                        case 5:
                            overlay_ = Overlay::None;
                            info_ = factionScreen(g, h, -1);
                            break;
                        case 6:
                            overlay_ = Overlay::None;
                            info_ = makeUnitScreen(g, h);
                            break;
                        case 7:
                            overlay_ = Overlay::None;
                            info_ = makeTechScreen(g, h);
                            break;
                        case 8:
                            overlay_ = Overlay::None;
                            info_ = makePlanetScreen(g, h);
                            break;
                        case 9: overlay_ = Overlay::Players; break;
                        case 10:
                            overlay_ = Overlay::Log;
                            logScroll_ = 0;
                            break;
                        case 18:  // (0.82.0) Monuments+
                            overlay_ = Overlay::None;
                            info_ = makeMonumentScreen(g, h);
                            break;
                        case 17:
                            session_->save();
                            if (!session_->online() && !tutorial_)  // (0.91.19: an online game has other people in it - not your habits alone;
                                                                     // 0.91.45: the tutorial teaches - it doesn't count)
                                habits::record(app.settings(), session_->game(), session_->engine().setup());  // (0.54.0; counted again later replaces it)
                            app.pop();
                            break;
                        case 19:  // (0.91.19) a quick message
                            overlay_ = Overlay::Chat;
                            chatSel_ = 0;
                            break;
                        case 20:  // (0.91.37)
                            openRecap(true);
                            break;
                        case 21:  // (0.91.45) the tutorial's lessons, to read again
                            overlay_ = Overlay::Lessons;
                            lessonsSel_ = std::max(0, lessonsMet() - 1);
                            lessonRead_ = 0;
                            fromMenu_ = true;
                            break;
                        case 22:  // (0.91.49) the Rules Reference: at the topic of the question you are answering, else its index
                            openRules(session_->humanToAnswer() ? rulesref::contextTopic(g, session_->engine().decision()) : -1,
                                      Overlay::None);
                            fromMenu_ = true;
                            break;
                        case 23:  // (0.92)
                            saves_.reset(new savesui::Panel(session_.get()));
                            overlay_ = Overlay::Saves;
                            break;
                    }
                }
                break;
            }
            case Overlay::Saves:  // (0.92)
                if (!saves_ || !saves_->update(app, in, lastNow_)) {
                    std::unique_ptr<GameSession> other = saves_ ? saves_->takeLoaded() : nullptr;
                    saves_.reset();
                    overlay_ = Overlay::Menu;
                    if (other) {  // another game: this one was kept in the list
                        app.pop();
                        app.push(makeGameScene(std::move(other)));
                    }
                }
                break;
            case Overlay::Rules:  // (0.91.49)
                if (!rules_ || !rules_->update(app, in, lastNow_)) {
                    rules_.reset();
                    overlay_ = rulesBack_;
                    rulesBack_ = Overlay::None;
                }
                break;
            case Overlay::Lessons: {  // (0.91.45) MENU > Lessons: read one again; X turns them off / on for this game
                if (lessonRead_ > 0) {
                    if (in.pressed(Btn::R1) && tutorial::lessonRule(lessonRead_)) {  // (0.91.49) Why? - the rule it comes from
                        openRules(rulesref::find(tutorial::lessonRule(lessonRead_)), Overlay::Lessons);
                        break;
                    }
                    if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Menu)) {
                        lessonRead_ = 0;
                        audio::play(audio::Sfx::Back);
                    }
                    break;
                }
                const int n = tutorial::kLessons, half = n / 2;
                if (in.pressed(Btn::Up)) lessonsSel_ = (lessonsSel_ + n - 1) % n;
                if (in.pressed(Btn::Down)) lessonsSel_ = (lessonsSel_ + 1) % n;
                if (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::L1) || in.pressed(Btn::R1))
                    lessonsSel_ = (lessonsSel_ + half) % n;  // (the other column)
                if (pcHud() && !restartAsk_ && in.pressed(Btn::A)) {  // (the words are beside the list: A opens the rule behind them)
                    if (lessonSeen(lessonsSel_ + 1) && tutorial::lessonRule(lessonsSel_ + 1))
                        openRules(rulesref::find(tutorial::lessonRule(lessonsSel_ + 1)), Overlay::Lessons);
                    break;
                }
                if (in.pressed(Btn::A) && !pcHud()) {
                    if (lessonSeen(lessonsSel_ + 1)) {
                        lessonRead_ = lessonsSel_ + 1;
                        lessonAt_ = lastNow_;
                        audio::play(audio::Sfx::Confirm);
                    } else {
                        audio::play(audio::Sfx::Back);
                    }
                }
                if (restartAsk_) {  // (0.91.47) "Restart this round?"
                    if (in.pressed(Btn::A)) {
                        restartAsk_ = false;
                        if (session_->restartRound()) {
                            ui_.reset();
                            uiId_ = -1;
                            guidedKind_ = -1;
                            combat_.open = false;
                            battle_.clear();
                            ground_.clear();
                            overlay_ = Overlay::None;
                            fromMenu_ = false;
                            toast("Back to the start of round " + std::to_string(session_->game().round) + ".", lastNow_, theme::cyan);
                        } else {
                            toast("This round can't be restarted.", lastNow_, theme::red);
                        }
                    } else if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
                        restartAsk_ = false;
                    }
                    break;
                }
                if (in.pressed(Btn::X)) {
                    lessonsOff_ = !lessonsOff_;
                    app.settings().setInt(tutorial::kOffKey, lessonsOff_ ? 1 : 0);
                    app.settings().save();
                    audio::play(audio::Sfx::Toggle);
                }
                if (in.pressed(Btn::Start) && session_->engine().roundStart(session_->game().round) >= 0) {
                    restartAsk_ = true;
                    audio::play(audio::Sfx::Toggle);
                }
                if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) overlay_ = Overlay::None;
                break;
            }
            case Overlay::Log: {
                int total = session_->fogOn() ? int(session_->fogLog().size()) : int(session_->game().log.size());  // (0.89.88)
                if (pcHud()) total = std::max(total, logTotal_);
                if (in.pressed(Btn::Up)) logScroll_ = std::min(total, logScroll_ + 1);
                if (in.pressed(Btn::Down)) logScroll_ = std::max(0, logScroll_ - 1);
                if (in.pressed(Btn::L1) || in.pressed(Btn::Left)) logScroll_ = std::min(total, logScroll_ + 20);
                if (in.pressed(Btn::R1) || in.pressed(Btn::Right)) logScroll_ = std::max(0, logScroll_ - 20);
                if (pcHud() && in.pressed(Btn::X)) logTab_ = (logTab_ + 1) % 6, logScroll_ = 0;  // (the next list)
                if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Y) || in.pressed(Btn::Menu)) overlay_ = Overlay::None;
                break;
            }
            case Overlay::Chat: {
                // (0.91.35, owner 2026-12-15: typed chat "a feature and not an option for multiplayer play") type a message - the
                // on-screen keyboard, or a real keyboard straight in - or send a quick one
                if (chatKeys_.open) {
                    app.textEntry(true);
                    const int r = chatKeys_.update(in);
                    if (r > 0 && !chatKeys_.text.empty()) {
                        session_->sendChat(chatKeys_.text);
                        chatKeys_.text.clear();
                        overlay_ = Overlay::None;
                    }
                    break;
                }
                const int n = int(quickMessages().size()) + 1;
                if (in.pressed(Btn::Up)) chatSel_ = (chatSel_ + n - 1) % n;
                if (in.pressed(Btn::Down)) chatSel_ = (chatSel_ + 1) % n;
                if (in.pressed(Btn::A)) {
                    if (chatSel_ == 0) chatKeys_.begin(kbd::Keyboard::Chat, "");
                    else {
                        session_->sendChat(quickMessages()[size_t(chatSel_ - 1)]);
                        overlay_ = Overlay::None;
                    }
                } else if (in.pressed(Btn::B) || in.pressed(Btn::Menu))
                    overlay_ = Overlay::Menu;
                break;
            }
            case Overlay::GameOver:
                if (in.pressed(Btn::A) && summaryAvailable()) {  // (0.91.37) the game's story first
                    openSummary();
                    break;
                }
                if (in.pressed(Btn::A) || in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
                    session_->deleteSave();
                    app.pop();
                }
                break;
            case Overlay::Summary:  // (0.91.37)
                if (in.pressed(Btn::Left) || in.pressed(Btn::L1)) summaryPage_ = (summaryPage_ + recap::kSummaryPages - 1) % recap::kSummaryPages;
                if (in.pressed(Btn::Right) || in.pressed(Btn::R1) || in.pressed(Btn::X)) summaryPage_ = (summaryPage_ + 1) % recap::kSummaryPages;
                if (in.pressed(Btn::B)) overlay_ = Overlay::GameOver;
                else if (in.pressed(Btn::A) || in.pressed(Btn::Menu) || in.pressed(Btn::Start)) {
                    session_->deleteSave();
                    app.pop();
                }
                break;
            case Overlay::Recap: {  // (0.91.37)
                const int total = int(recapRows_.size());
                const int maxScroll = std::max(0, total - std::max(1, recapShown_));
                if (in.pressed(Btn::Down)) recapScroll_ = std::min(maxScroll, recapScroll_ + 1);
                if (in.pressed(Btn::Up)) recapScroll_ = std::max(0, recapScroll_ - 1);
                if (in.pressed(Btn::R1) || in.pressed(Btn::Right)) recapScroll_ = std::min(maxScroll, recapScroll_ + 8);
                if (in.pressed(Btn::L1) || in.pressed(Btn::Left)) recapScroll_ = std::max(0, recapScroll_ - 8);
                if (const float w = in.mouse().wheel; w != 0.f) recapScroll_ = std::max(0, std::min(maxScroll, recapScroll_ - int(w * 3.f)));
                // (0.91.47: X no longer changes when it opens by itself - it was too easy to press without noticing; Options has it)
                if (in.pressed(Btn::A) && !recap_.steps.empty()) startReplay(lastNow_);
                else if (in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.pressed(Btn::Start) || in.pressed(Btn::A)) overlay_ = Overlay::None;
                break;
            }
            case Overlay::Replay:  // (0.91.37) A: the next stop at once; B: back to the recap
                map_.tick(g, lastNow_);  // (the camera glides to each stop)
                if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
                    endReplay();
                    overlay_ = Overlay::Recap;
                } else if (in.pressed(Btn::A) || int32_t(lastNow_ - replayNext_) >= 0) {
                    replayGo(replayStep_ + 1, lastNow_);
                }
                break;
            case Overlay::Objectives:
                updateObjectives(g, in);
                // (A doesn't close it: the chosen card is already shown in full below)
                if (in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.pressed(Btn::X)) overlay_ = Overlay::None;
                break;
            default:
                if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Menu) || in.pressed(Btn::Select) ||
                    in.pressed(Btn::X))
                    overlay_ = Overlay::None;
                break;
        }
    }

    int sheetWanted_ = -1;  // (a click on a faction in the players' table: its sheet)
    // everyone at the table, a row each (board Players)
    void drawPlayersPc(Canvas& c, const Game& g) {
        const Rect in = holo::page(c, "Players", tfOn(g) ? "in turn order \xC2\xB7 \xE2\x98\x85 speaker \xC2\xB7 gold crown: the tyrant" : "in turn order \xC2\xB7 \xE2\x98\x85 speaker", 850);
        const int x0 = in.x + 14, w = in.w - 28;
        const bool wide = w >= 700;
        // the columns' middles, as shares of the width right of the names
        const int nameW = wide ? 210 : 168, rx = x0 + nameW, rw = w - nameW;
        static const float at[9] = {0.04f, 0.15f, 0.34f, 0.49f, 0.565f, 0.645f, 0.745f, 0.87f, 0.965f};
        auto cx = [&](int k) { return rx + int(float(rw) * at[k]); };
        int y = in.y + 10;
        drawCaps(c, FONT_CAP, x0 + 4, y, "Faction", holo::tintText(), 1.2f);
        auto head = [&](int k, const std::string& t) { drawCaps(c, FONT_CAP, cx(k) - capsWidth(FONT_CAP, t, wide ? 1.2f : 0.3f) / 2, y, t, holo::tintText(), wide ? 1.2f : 0.3f); };
        head(0, "VP");
        head(1, wide ? "Strategy" : "Card");
        head(2, wide ? "Tactic / fleet / strat" : "T / F / S");
        icons::draw(c, "trade_good", cx(3) - 7, y - 1, 14);
        icons::draw(c, "commodity", cx(4) - 7, y - 1, 14);
        icons::draw(c, "action_card", cx(5) - 7, y - 1, 14);
        head(6, "Planets");
        drawResourceIcon(c, cx(7) - 10, y + 6, 15, -1, FONT_XS, false);
        drawResourceIcon(c, cx(7) + 10, y + 6, 15, -1, FONT_XS, true);
        icons::draw(c, "propulsion", cx(8) - 7, y - 1, 14);
        y += 19;
        const std::vector<int> order = initiativeOrder(g);
        const int rh = std::min(50, (in.y + in.h - 8 - y) / std::max(1, int(order.size())));
        const bool arch = archetypesRevealed(g);
        for (int q : order) {
            const Player& pl = g.players[size_t(q)];
            const Rect r{x0 - 4, y, w + 8, rh - 3};
            const bool me = q == session_->human();
            if (me) holo::glass(c, r, 1, 0, 230, false);
            holo::rule(c, x0, x0 + w, y + rh - 2, 40);
            c.fillRect(r.x, r.y + 1, 4, r.h - 2, pcolor(g, q));
            hits::addAction(r, [this, q]() { sheetWanted_ = q; });
            const int mid = r.y + r.h / 2, ty = mid - 8;
            drawFactionIcon(c, pl.faction, x0 + 5, mid - 13, 26);
            const bool tyrant = tfOn(g) && q == g.tf.tyrant;
            const std::string name = fitText(FONT_SMB, playerName(g, q) + (me ? " (you)" : "") + (q == g.speaker ? " \xE2\x98\x85" : ""), nameW - 44 - (tyrant ? 26 : 0));
            const bool cmd = q < int(leagueNames_.size()) && !leagueNames_[size_t(q)].empty();
            std::string sub = pl.faction >= 0 && pl.faction < kFactionCount ? kFactions[pl.faction].name : "no faction yet";
            if (arch && isBot(g, q)) sub = archName(g, q) + (wide ? " \xC2\xB7 " + sub : std::string());
            if (cmd) sub = leagueNames_[size_t(q)] + (arch && isBot(g, q) ? " \xC2\xB7 " + archName(g, q) : std::string());
            drawText(c, FONT_SMB, x0 + 38, mid - 15, name, pcolours::readable(pcolor(g, q)));
            if (tyrant) drawTyrantToken(c, float(x0 + 38 + textWidth(FONT_SMB, name) + 14), float(mid - 14), 22.f, 255, 0);
            drawText(c, FONT_XS, x0 + 38, mid + 1, fitText(FONT_XS, sub, nameW - 42), cmd ? holo::trim() : theme::dim);
            auto num = [&](int k, const std::string& t, const FontData& f, uint32_t col) { drawTextAligned(c, f, cx(k) - 40, ty, 80, Align::Center, t, col); };
            num(0, std::to_string(pl.vp), FONT_MDB, holo::trim());
            // the strategy cards themselves (faded once played)
            const int n = int(pl.cards.size()), cw = n > 1 ? 30 : 36;
            if (!n) num(1, "-", FONT_SM, theme::faint);
            for (int k = 0; k < n; ++k)
                cards::strategy(c, pl.cards[size_t(k)], cx(1) - n * (cw + 3) / 2 + k * (cw + 3), mid - cards::strategyHeight(cw) / 2 - (pl.passed ? 5 : 0), cw, 255);
            if (pl.passed) drawTextAligned(c, FONT_XS, cx(1) - 40, mid + 8, 80, Align::Center, "passed", theme::faint);
            {  // command tokens in the player's colour, the fleet's ship side up
                const int vals[3] = {pl.tactic, pl.fleet, pl.strategy};
                const int sp = wide ? 42 : 34;
                for (int k = 0; k < 3; ++k) {
                    const int px = cx(2) + (k - 1) * sp - 9;
                    cards::commandToken(c, pl.faction, pcolor(g, q), px, mid, wide ? 22 : 17, 255, k == 1);
                    drawText(c, FONT_SMB, px + (wide ? 14 : 11), ty + 1, std::to_string(vals[k]), theme::text);
                }
            }
            num(3, std::to_string(pl.tradeGoods), FONT_SMB, theme::text);
            num(4, std::to_string(pl.commodities), FONT_SMB, theme::text);
            num(5, std::to_string(pl.actionCards.size()), FONT_SMB, theme::text);
            {  // planets, and how many of each kind
                int tr[3] = {0, 0, 0};
                const std::vector<int> mine = controlledPlanets(g, q);
                for (int p : mine)
                    for (Trait t : traitsOf(g, p)) tr[t == Trait::Cultural ? 0 : t == Trait::Industrial ? 1 : 2] += t == Trait::Cultural || t == Trait::Industrial || t == Trait::Hazardous ? 1 : 0;
                if (!wide) num(6, std::to_string(mine.size()), FONT_SMB, theme::text);
                else {
                    int px = cx(6) - 38;
                    px += drawText(c, FONT_SMB, px, ty, std::to_string(mine.size()), theme::text) + 6;
                    static const Trait kT[3] = {Trait::Cultural, Trait::Industrial, Trait::Hazardous};
                    for (int k = 0; k < 3; ++k) {
                        drawTraitIcon(c, kT[k], px, mid - 6, 12);
                        px += 12 + drawText(c, FONT_XS, px + 13, mid - 6, std::to_string(tr[k]), theme::dim) + 4;
                    }
                }
            }
            {
                const std::string a = std::to_string(spendable(g, q, false, false)), b = std::to_string(spendable(g, q, true, false));
                const int aw = textWidth(FONT_SMB, a), sw = textWidth(FONT_SMB, " / ");
                drawText(c, FONT_SMB, cx(7) - aw - sw / 2, ty, a, rgb(238, 206, 90));
                drawText(c, FONT_SMB, cx(7) - sw / 2, ty, " / ", theme::faint);
                drawText(c, FONT_SMB, cx(7) + sw / 2, ty, b, rgb(120, 200, 250));
            }
            num(8, std::to_string(pl.techs.size()), FONT_SMB, theme::text);
            y += rh;
        }
    }

    // the whole game's log with its lists (board Game log)
    int logTab_ = 0, logShown_ = 0, logTotal_ = 0;
    std::vector<int> logLines(const Game& g) const {
        std::vector<int> v;
        const int me = session_->seat();
        const std::string mine = me >= 0 ? playerName(g, me) : std::string("?");
        auto has = [](const std::string& s, std::initializer_list<const char*> words) {
            for (const char* w : words)
                if (s.find(w) != std::string::npos) return true;
            return false;
        };
        int head = -1;
        for (int i = 0; i < int(g.log.size()); ++i) {
            const std::string& l = g.log[size_t(i)];
            if (l.rfind("---", 0) == 0 || phaseLine(l)) {  // (a heading only when something of the list follows)
                if (logTab_ == 0) v.push_back(i);
                else if (l.rfind("---", 0) == 0) head = i;
                continue;
            }
            bool ok = logTab_ == 0;
            if (logTab_ == 1) ok = l.find(mine) != std::string::npos;
            if (logTab_ == 2) ok = has(l, {" hit", "ombat", "destroy", "loses ", "etreat", "ombard", "nvade", "nvasion", "lands ", "anti-fighter", "annon"});
            if (logTab_ == 3) ok = has(l, {" deal", "offer", "romise", "commodit", "trade agreement", "Trade Agreement", "ceasefire", "Ceasefire"});
            if (logTab_ == 4) ok = has(l, {" vote", "bstain", "genda", " law", "speaker", "elected", "predict"});
            if (logTab_ == 5) ok = has(l, {"victory point", "scores", "objective"});
            if (!ok) continue;
            if (head >= 0) v.push_back(head), head = -1;
            v.push_back(i);
        }
        return v;
    }
    // the rows of the open list: a round's heading, a line in its player's colour, the rest of a long line
    struct LogRow {
        std::string text;
        uint32_t colour;
        int kind;  // 0 heading, 1 line, 2 the same line going on
    };
    std::vector<LogRow> logRows_;
    std::string logKey_;
    const std::vector<LogRow>& logRows(const Game& g, int width) {
        const std::string key = std::to_string(g.log.size()) + "/" + std::to_string(logTab_) + "/" + std::to_string(width) + "/" + (g.log.empty() ? "" : g.log.back());
        if (key == logKey_) return logRows_;
        logKey_ = key;
        logRows_.clear();
        for (int i : logLines(g)) {
            const std::string& l = g.log[size_t(i)];
            if (l.rfind("---", 0) == 0) {
                const size_t a = l.find_first_not_of("- "), b = l.find_last_not_of("- ");
                logRows_.push_back(LogRow{a == std::string::npos ? l : l.substr(a, b - a + 1), 0, 0});
                continue;
            }
            uint32_t col = theme::text;
            if (phaseLine(l)) col = theme::dim;
            else
                for (int q = 0; q < g.numPlayers; ++q) {  // (whose name it starts with)
                    const std::string nm = playerName(g, q);
                    if (l.compare(0, nm.size(), nm) == 0) {
                        col = pcolours::readable(pcolor(g, q));
                        break;
                    }
                }
            int kind = 1;
            for (const std::string& t : wrapText(FONT_SM, l, width - 12)) logRows_.push_back(LogRow{t, col, kind}), kind = 2;
        }
        return logRows_;
    }
    static bool phaseLine(const std::string& l) { return l.size() > 6 && l.compare(l.size() - 6, 6, " phase") == 0; }
    void drawLogPc(Canvas& c, const Game& g) {
        const Rect in = holo::page(c, "Game log", "the whole game, newest at the bottom", 780);
        static const char* const kTabs[6] = {"Everything", "Yours", "Combat", "Deals and promises", "Votes", "Scoring"};
        const int n = 6;
        float gap = in.w >= 700 ? 1.2f : 0.f;
        int x = in.x + 12;
        for (int i = 0; i < n; ++i) {
            const int w = capsWidth(FONT_CAP, kTabs[i], gap) + (in.w >= 700 ? 20 : 12);
            const Rect r{x, in.y + 9, w, 21};
            holo::button(c, r, "", "", i == logTab_ ? holo::Btn_::On : holo::Btn_::Plain);
            drawCaps(c, FONT_CAP, x + (w - capsWidth(FONT_CAP, kTabs[i], gap)) / 2, r.y + (21 - FONT_CAP.lineHeight) / 2, kTabs[i], i == logTab_ ? theme::text : theme::dim, gap);
            hits::addAction(r, [this, i]() { logTab_ = i, logScroll_ = 0; });
            x += w + 5;
        }
        const int lh = 16, top = in.y + 38, shown = std::max(1, (in.y + in.h - 6 - top) / lh);
        const std::vector<LogRow>& rows = logRows(g, in.w - 44);
        const int total = int(rows.size());
        logShown_ = shown;
        logTotal_ = total;
        logScroll_ = std::max(0, std::min(logScroll_, std::max(0, total - shown)));
        const int end = total - logScroll_, start = std::max(0, end - shown);
        int y = top;
        for (int k = start; k < end; ++k, y += lh) {
            const LogRow& r = rows[size_t(k)];
            if (r.kind == 0) holo::label(c, in.x + 14, y + 2, r.text);
            else drawText(c, FONT_SM, in.x + (r.kind == 2 ? 26 : 14), y, r.text, r.colour);
        }
        if (!total) drawTextAligned(c, FONT_SM, in.x, top + 40, in.w, Align::Center, "Nothing of this kind yet.", theme::dim);
        if (total > shown)
            drawScrollBar(c, Rect{in.x + in.w - 10, top, 4, shown * lh}, start, shown, total, [this](int dir) { logScroll_ = std::max(0, logScroll_ - dir * std::max(1, logShown_ - 2)); });
    }

    // what the others did since your last turn (board Since your last turn): what was aimed at you on the left, the rest on the right
    void drawRecapPc(Canvas& c, const Game& g) {
        const Rect in = holo::page(c, "Since your last turn", recap_.round > 0 ? "round " + std::to_string(recap_.round) : std::string("the game has just begun"), 830);
        const int foot = 24, gap = 24, colW = (in.w - 28 - gap) / 2;
        std::vector<recap::Row> all = recap::rows(g, recap_, colW - 12), left, right;
        size_t k = 0;
        if (!all.empty() && all[0].kind == 0 && !recap_.aimed.empty()) {
            left.push_back(all[k++]);
            while (k < all.size() && all[k].kind == 2) left.push_back(all[k++]);
        }
        right.assign(all.begin() + long(k), all.end());
        recapRows_ = right;
        const int top = in.y + 10, bottom = in.y + in.h - foot;
        auto rowH = [](const recap::Row& w) { return w.kind == 0 ? 20 : w.kind == 1 ? 23 : 16; };
        auto column = [&](const std::vector<recap::Row>& rows, int from, int x) {
            int y = top, shown = 0;
            for (size_t i = size_t(from); i < rows.size(); ++i) {
                const recap::Row& r = rows[i];
                if (y + rowH(r) > bottom) break;
                if (r.kind == 0) {
                    drawCaps(c, FONT_CAP, x, y + 2, r.text, r.colour, 1.5f);
                } else if (r.kind == 1) {
                    if (r.player >= 0 && r.player < g.numPlayers) drawFactionIcon(c, g.players[size_t(r.player)].faction, x, y + 3, 17);
                    drawText(c, FONT_SMB, x + 23, y + 4, r.text, r.colour);
                } else {
                    const uint32_t mark = r.player >= 0 ? pcolor(g, r.player) : holo::tint();
                    const bool more = i + 1 < rows.size() && rows[i + 1].cont && y + 32 <= bottom;
                    c.fillRect(x, r.cont ? y : y + 1, 3, more ? 16 : 13, mark, r.player >= 0 ? 255 : 110);
                    drawText(c, FONT_SM, x + 10, y, r.text, theme::text);
                }
                y += rowH(r);
                ++shown;
            }
            return shown;
        };
        const int lx = in.x + 14, rx = lx + colW + gap;
        if (left.empty()) {
            holo::label(c, lx, top + 2, "Aimed at you");
            drawText(c, FONT_SM, lx, top + 22, "Nothing was aimed at you.", theme::dim);
        } else {
            column(left, 0, lx);
        }
        c.vline(lx + colW + gap / 2, top, bottom, theme::border, 160);
        recapScroll_ = std::max(0, std::min(recapScroll_, int(right.size()) - 1));
        recapShown_ = column(right, recapScroll_, rx);
        if (right.empty()) drawText(c, FONT_SM, rx, top + 4, "Nothing else happened that you missed.", theme::dim);
        if (recapShown_ < int(right.size())) drawScrollBar(c, Rect{in.x + in.w - 9, top, 4, bottom - top}, recapScroll_, std::max(1, recapShown_), int(right.size()));
        static const char* const kModes[4] = {"never", "when you continue a game", "when it concerns you", "every turn"};
        drawText(c, FONT_XS, lx, in.y + in.h - 18, std::string("Opens by itself: ") + kModes[std::max(0, std::min(3, recapMode_))] + " (Options > Game)", theme::faint);
    }

    // the end (board Game over): the winner's emblem, the name in the title's colours, the standings
    void drawGameOverPc(Canvas& c, const Game& g) {
        const int W = c.width(), w = g.winner;
        c.fillRect(0, 24, W, 456, rgb(0, 0, 0), 165);
        hits::addBlock(Rect{0, 0, W, 452});
        const float cx = float(W) / 2.f;
        const uint32_t wc = w >= 0 ? pcolor(g, w) : holo::trim();
        const float pulse = 0.5f + 0.5f * std::sin(float(lastNow_ % 3000U) / 3000.f * 6.2831853f);
        for (int k = 6; k >= 1; --k) c.fillCircle(cx, 76.f, 32.f + float(k) * (3.f + pulse), k > 3 ? wc : holo::trim(), 16);
        c.fillCircle(cx, 76.f, 33.f, rgb(6, 9, 16));
        c.ring(cx, 76.f, 33.f, 2.f, holo::trim());
        if (w >= 0) drawFactionIcon(c, g.players[size_t(w)].faction, int(cx) - 25, 51, 50);
        const std::string title = w >= 0 ? (w == session_->human() ? "Victory" : playerName(g, w) + " wins") : "Game over";
        const int tw = capsWidth(FONT_XL, title, 3.f);
        holo::gradient(c, FONT_XL, int(cx) - tw / 2, 114, title, 3.f, 5, 22);
        drawTextAligned(c, FONT_SM, 0, 150, W, Align::Center, "Round " + std::to_string(g.round) + (w >= 0 ? " \xC2\xB7 " + std::to_string(g.players[size_t(w)].vp) + " victory points" : ""), theme::dim);
        std::vector<int> order;
        for (int q = 0; q < g.numPlayers; ++q) order.push_back(q);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return g.players[size_t(a)].vp > g.players[size_t(b)].vp; });
        const int n = int(order.size()), rh = std::min(32, 222 / std::max(1, n)), h = holo::kCapH + n * rh + 10, bw = 460;
        const Rect in = holo::window(c, Rect{(W - bw) / 2, 176, bw, h}, "Final standings", "victory points");
        int y = in.y + 5, place = 0;
        for (int q : order) {
            const Rect r{in.x + 8, y, in.w - 16, rh - 2};
            const bool won = q == w;
            if (won) c.fillRect(r.x, r.y, r.w, r.h, holo::trim(), 46);
            c.fillRect(r.x, r.y, 4, r.h, pcolor(g, q));
            const int ty = r.y + (r.h - FONT_MDB.lineHeight) / 2;
            drawTextAligned(c, FONT_SMB, r.x + 8, ty + 2, 22, Align::Center, std::to_string(++place), theme::dim);
            drawFactionIcon(c, g.players[size_t(q)].faction, r.x + 38, r.y + r.h / 2 - 11, 22);
            int x = r.x + 68;
            x += drawText(c, FONT_MDB, x, ty, playerName(g, q) + (q == session_->human() ? " (you)" : ""), won ? theme::text : pcolours::readable(pcolor(g, q))) + 8;
            std::string note = q < int(leagueNames_.size()) ? leagueNames_[size_t(q)] : std::string();
            if (won) note += std::string(note.empty() ? "" : " \xC2\xB7 ") + "winner";
            if (!note.empty()) drawText(c, FONT_XS, x, ty + 5, fitText(FONT_XS, note, r.x + r.w - 50 - x), theme::dim);
            drawTextAligned(c, FONT_MDB, r.x, ty, r.w - 14, Align::Right, std::to_string(g.players[size_t(q)].vp), won ? holo::trim() : theme::text);
            y += rh;
        }
    }

    // the game menu (board Game menu): the screens on the left, the quick settings on the right, Save and quit
    void drawMenuPc(Canvas& c, const std::vector<MenuItem>& items, const std::vector<int>& ids) {
        const int n = int(items.size());
        int nl = 0, nr = 0;
        auto setting = [](int id) { return id >= 11 && id <= 16; };
        for (int id : ids)
            if (setting(id)) ++nr;
            else if (id != 17) ++nl;
        const int rh = nl > 13 ? 21 : 24, w = 564, h = holo::kCapH + 34 + std::max(nl * rh, nr * 24 + 96) + 34;
        const Rect in = holo::window(c, Rect{(640 - w) / 2, std::max(32, 236 - h / 2), w, h}, "Game menu", session_->online() ? "" : "the computer players wait while this is open");
        hits::addBlock(Rect{-200, 0, 1200, 452});
        const int lw = 262, lx = in.x + 14, rx = lx + lw + 24, rw = in.x + in.w - 14 - rx;
        holo::label(c, lx, in.y + 9, "The game", true);
        holo::label(c, rx, in.y + 9, "Quick settings", true);
        int ly = in.y + 28, ry = in.y + 28;
        for (int i = 0; i < n; ++i) {
            const int id = ids[size_t(i)];
            const bool sel = i == menuSel_;
            if (id == 17) {
                const Rect b{rx, in.y + in.h - 68, rw, 34};
                holo::button(c, b, items[size_t(i)].label, sel ? "A" : "", sel ? holo::Btn_::Primary : holo::Btn_::On, true);
                hits::add(b, [this, i]() { menuSel_ = i; });
                continue;
            }
            if (setting(id)) {
                const Rect r{rx, ry, rw, 23};
                if (sel) holo::row(c, r);
                hits::add(r, [this, i]() { menuSel_ = i; });
                const std::string& l = items[size_t(i)].label;
                const size_t colon = l.find(": ");
                const std::string name = l.substr(0, colon), val = colon == std::string::npos ? "" : l.substr(colon + 2);
                drawText(c, FONT_SM, r.x + 8, r.y + 3, name, sel ? theme::text : rgb(200, 210, 222));
                if (id >= 15) {  // (a volume: its bar)
                    const int v = id == 15 ? audio::musicVolume() : audio::soundVolume();
                    for (int k = 0; k < 10; ++k) c.fillRect(r.x + r.w - 8 - (10 - k) * 8, r.y + 7, 6, 9, k < v ? holo::tint() : theme::border, k < v ? 255 : 150);
                    drawTextAligned(c, FONT_SMB, r.x, r.y + 3, r.w - 96, Align::Right, v ? std::to_string(v) : std::string("Off"), theme::text);
                } else {
                    drawTextAligned(c, FONT_SMB, r.x, r.y + 3, r.w - 8, Align::Right, sel ? "\xE2\x97\x80 " + val + " \xE2\x96\xB6" : val, holo::tintText());
                }
                ry += 24;
                continue;
            }
            const Rect r{lx, ly, lw, rh - 1};
            if (sel) holo::row(c, r);
            hits::add(r, [this, i]() { menuSel_ = i; });
            const std::string& t = items[size_t(i)].label;
            const float gap = capsWidth(FONT_CAPB, t, 1.4f) > lw - 50 ? 0.5f : 1.4f;
            drawCaps(c, FONT_CAPB, r.x + 10, r.y + (r.h - FONT_CAPB.lineHeight) / 2, t, sel ? theme::text : rgb(200, 210, 222), gap);
            const char* key = id == 0 ? "MENU" : id == 1 ? "KEY-NEGO" : id == 2 ? "X" : id == 5 ? "KEY-SHEET" : id == 9 ? "SELECT" : id == 10 ? "Y" : id == 22 ? "KEY-RULES" : nullptr;
            if (key && (std::strncmp(key, "KEY-", 4) || keyboardKeys())) drawTextAligned(c, FONT_XS, r.x, r.y + (r.h - FONT_XS.lineHeight) / 2, r.w - 9, Align::Right, keyLabel(key), holo::tintText());
            ly += rh;
        }
        const std::vector<std::string> lines = wrapText(FONT_XS, items[size_t(menuSel_)].detail, in.w - 28);
        if (!lines.empty()) drawTextAligned(c, FONT_XS, in.x, in.y + in.h - 21, in.w, Align::Center, fitText(FONT_XS, lines[0] + (lines.size() > 1 ? " " + lines[1] : ""), in.w - 20), theme::dim);
        drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Open"}, {"\xE2\x97\x80\xE2\x96\xB6", "Change"}, {"B", "Back to the game"}});
    }

    // (the PC interface) the screens laid out for the whole width of the 480-unit layer; true when it drew the open one
    bool drawOverlayPc(Canvas& c, const Game& g) {
        if (!pcHud()) return false;
        if (overlay_ != Overlay::Objectives && overlay_ != Overlay::Players && overlay_ != Overlay::Log && overlay_ != Overlay::Recap && overlay_ != Overlay::GameOver && overlay_ != Overlay::Summary && overlay_ != Overlay::Lessons) return false;
        if (overlay_ == Overlay::Log && session_->fogOn()) return false;
        const int ox = c.viewX(), vw = c.width(), oh = hits::origin();
        const Rect clip = c.clip();
        if (!holo::embedded()) {
            c.setView(0, c.fullWidth());
            c.resetClip();
            hits::origin() = 0;
        }
        std::vector<std::pair<std::string, std::string>> hints;
        switch (overlay_) {
            case Overlay::Objectives:
                drawObjectivesPc(c, g);
                hints = {{"D-PAD", "Choose a card"}, {"B", "Back"}};
                break;
            case Overlay::Players:
                drawPlayersPc(c, g);
                hints = {{"B", "Back"}};
                break;
            case Overlay::Log:
                drawLogPc(c, g);
                hints = {{"\xE2\x86\x91\xE2\x86\x93", "Scroll"}, {"L1/R1", "Page"}, {"X", "Next list"}, {"B", "Back"}};
                break;
            case Overlay::Lessons:
                drawLessonsPc(c);
                if (restartAsk_) hints = {{"A", "Restart the round"}, {"B", "No"}};
                else {
                    hints = {{"D-PAD", "Choose"}};
                    if (lessonSeen(lessonsSel_ + 1) && tutorial::lessonRule(lessonsSel_ + 1)) hints.push_back({"A", "Why? (its rule)"});
                    hints.push_back({"X", lessonsOff_ ? "Lessons on" : "Lessons off"});
                    hints.push_back({"START", "Restart round"});
                    hints.push_back({"B", "Back"});
                }
                break;
            case Overlay::Recap:
                drawRecapPc(c, g);
                if (!recap_.steps.empty()) hints.push_back({"A", "Replay on the map"});
                if (recapShown_ < int(recapRows_.size())) hints.push_back({"\xE2\x86\x91\xE2\x86\x93", "Scroll"});
                hints.push_back({"B", "To the game"});
                break;
            case Overlay::GameOver:
                drawGameOverPc(c, g);
                hints = {{"A", summaryAvailable() ? "The game's story" : session_->league().empty() ? "Back to the title" : "The league results"}, {"MENU", "Leave"}};
                break;
            case Overlay::Summary:
                recap::drawSummary(c, g, summary_, summaryPage_, session_->human());
                hints = {{"\xE2\x97\x80\xE2\x96\xB6", summaryPage_ == 0 ? "The players" : "The story"}, {"A", "Done"}};
                break;
            default: break;
        }
        drawHintBar(c, hints);
        if (!holo::embedded()) {
            c.setView(ox, vw);
            c.setClip(clip);
            hits::origin() = oh;
        }
        return true;
    }

    void drawOverlay(App&, Canvas& c, const Game& g) {
        if (drawOverlayPc(c, g)) return;
        if (overlay_ == Overlay::Replay) {  // (0.91.37) the map stays in full view: only the caption over it
            recap::drawReplayCaption(c, g, recap_, replayStep_, lastNow_);
            return;
        }
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 150);
        switch (overlay_) {
            case Overlay::Recap: {
                recapShown_ = recap::drawRecap(c, g, recap_, recapRows_, recapScroll_);
                static const char* const kModes[4] = {"never", "when you continue a game", "when it concerns you", "every turn"};
                drawTextAligned(c, FONT_XS, 48, 422, 544, Align::Center,
                                std::string("Opens by itself: ") + kModes[std::max(0, std::min(3, recapMode_))] + " (Options > Game)",
                                theme::faint);
                break;
            }
            case Overlay::Summary: recap::drawSummary(c, g, summary_, summaryPage_, session_->human()); break;
            case Overlay::Menu: drawMenuOverlay(c, g, lastNow_); break;
            case Overlay::Players: drawPlayersOverlay(c, g); break;
            case Overlay::Objectives: drawObjectivesOverlay(c, g); break;
            case Overlay::Log: drawLogOverlay(c, g); break;
            case Overlay::Lessons: drawLessonsOverlay(c); break;  // (0.91.45)
            case Overlay::Rules:  // (0.91.49)
                if (rules_) rules_->draw(c, lastNow_);
                break;
            case Overlay::Saves:  // (0.92)
                if (saves_) saves_->draw(c, lastNow_);
                break;
            case Overlay::GameOver: drawGameOver(c, g); break;
            case Overlay::Chat: drawChatOverlay(c, lastNow_); break;
            default: break;
        }
    }

    void drawChatOverlay(Canvas& c, uint32_t now) {  // (0.91.19; 0.91.35: typed messages, and the talk so far)
        const std::vector<std::string>& m = quickMessages();
        const std::vector<std::string>& log = session_->chatLog();
        const int histN = 6;
        const bool pc = pcHud();
        Rect r{130, pc ? 34 : 24, 380, 54 + histN * 15 + 14 + int(m.size() + 1) * 24 - (pc ? 14 : 0)};
        if (pc) {
            holo::window(c, r, "Chat", "everyone in the game sees it");
            r.y -= 14;  // (the rest as before, under a lower head)
        } else {
            drawPanel(c, r, theme::panel, theme::gold, 10);
            drawTextAligned(c, FONT_MDB, r.x, r.y + 8, r.w, Align::Center, "Chat", theme::gold);
            drawTextAligned(c, FONT_XS, r.x, r.y + 28, r.w, Align::Center, "Everyone in the game sees it", theme::faint);
        }
        // the talk so far (the last few)
        const Rect h{r.x + 10, r.y + 44, r.w - 20, histN * 15 + 8};
        if (pc) c.fillRect(h.x, h.y, h.w, h.h, rgb(5, 9, 15), 190), c.frameRect(h.x, h.y, h.w, h.h, theme::border, 1);
        else c.fillRoundRect(h.x, h.y, h.w, h.h, 6, rgb(8, 10, 18), 220);
        if (log.empty()) drawTextAligned(c, FONT_XS, h.x, h.y + h.h / 2 - 6, h.w, Align::Center, "No messages yet", theme::faint);
        int ly = h.y + 4;
        for (size_t i = log.size() > size_t(histN) ? log.size() - size_t(histN) : 0; i < log.size(); ++i) {
            const bool mine = log[i].rfind("You: ", 0) == 0;
            drawText(c, FONT_XS, h.x + 6, ly, fitText(FONT_XS, log[i], h.w - 12), mine ? theme::dim : theme::text);
            ly += 15;
        }
        int y = h.y + h.h + 10;
        for (size_t i = 0; i <= m.size(); ++i) {
            const bool sel = int(i) == chatSel_;
            hits::add(Rect{r.x + 8, y - 3, r.w - 16, 22}, [this, i]() { chatSel_ = int(i); });
            if (sel && pc) holo::row(c, Rect{r.x + 8, y - 3, r.w - 16, 22});
            else if (sel) c.fillRoundRect(r.x + 8, y - 3, r.w - 16, 22, 6, theme::panelHi);
            if (i == 0) drawText(c, FONT_SMB, r.x + 22, y, "Type a message...", sel ? theme::gold : rgb(200, 170, 90));
            else drawText(c, FONT_SMB, r.x + 22, y, m[i - 1], sel ? theme::text : theme::dim);
            y += 24;
        }
        drawHintBar(c, {{"A", chatSel_ == 0 ? "Type" : "Send"}, {"B", "Back"}});
        if (chatKeys_.open) chatKeys_.draw(c, now, "Type a message", "Everyone in the game sees it \xC2\xB7 a keyboard types straight in; Enter sends");
    }

    // ------------------------------------------------------------- menu + negotiations web
    std::vector<bool> webAllowed() const {
        const Game& g = session_->game();
        std::vector<bool> v(size_t(g.numPlayers), false);
        for (int q = 0; q < g.numPlayers; ++q) v[size_t(q)] = q != session_->seat() && !g.players[q].eliminated;
        return v;
    }
    int firstWebPick() const {
        const Game& g = session_->game();
        FactionWeb w = factionWebLayout(g, webArea(), session_->seat());
        std::vector<bool> ok = webAllowed();
        int best = -1;
        float bd = 1e9f;
        const int me = session_->seat();
        for (int q = 0; q < g.numPlayers; ++q)
            if (ok[size_t(q)]) {
                float d = std::fabs(w.x[q] - w.cx) + std::fabs(w.y[q] - (w.cy + 250)) +
                          (me >= 0 && transactionAllowed(g, me, q) ? 0.f : me >= 0 && areNeighbours(g, me, q) ? 500.f : 2000.f);
                if (d < bd) {
                    bd = d;
                    best = q;
                }
            }
        return best;
    }
    // Can the player start an offer to q from the menu right now? (why not, if not)
    bool offerFromMenu(int q, std::string* why) const {
        const Game& g = session_->game();
        const int me = session_->human();
        auto no = [&](const std::string& w) {
            if (why) *why = w;
            return false;
        };
        if (me < 0) return no("You're watching this game.");
        if (q < 0 || q == me) return no("");
        if (!session_->humanToAnswer()) return no("Wait for your turn: the other players are acting.");
        const Decision& d = session_->engine().decision();
        if (d.player != me) return no("Wait for your turn.");
        if (d.tag == Tag::Negotiate) {
            for (const Option& o : d.options)
                if (o.id == q && o.enabled) return true;
            return no("No more offers to " + playerName(g, q) + " this " + (g.phase == Phase::Agenda ? "agenda." : "turn."));
        }
        if (d.tag == Tag::ActionChoice || d.tag == Tag::EndTurn) {  // (0.91.11: the end-of-turn step's "Negotiate first" too)
            bool neg = false;
            for (const Option& o : d.options)
                if (o.id == 650 && o.enabled) neg = true;
            if (neg && canOffer(g, me, q)) return true;
            if (neg) return no("No more offers to " + playerName(g, q) + " this turn.");
        }
        return no("You can make offers when choosing your action, before your turn ends, or before a vote.");
    }
    void updateMenuWeb(const Input& in) {
        const Game& g = session_->game();
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            menuWeb_ = false;
            if (webDirect_) overlay_ = Overlay::None;  // (opened with its own key or button: back to the game, not to the menu)
            webDirect_ = false;
            return;
        }
        int dx = 0, dy = 0;
        if (in.pressed(Btn::Left)) dx = -1;
        if (in.pressed(Btn::Right)) dx = 1;
        if (in.pressed(Btn::Up)) dy = -1;
        if (in.pressed(Btn::Down)) dy = 1;
        if (dx || dy) webSel_ = webStep(factionWebLayout(g, webArea(), session_->seat()), webSel_, dx, dy, webAllowed());
        if (in.pressed(Btn::A)) {
            std::string why;
            if (!offerFromMenu(webSel_, &why)) {
                webMsg_ = why;
                return;
            }
            const Decision& d = session_->engine().decision();
            Answer a;
            std::string err;
            if (d.tag == Tag::Negotiate) {
                a.picks = {webSel_};
            } else {
                a.picks = {650};
                pendingPartner_ = webSel_;
            }
            if (session_->submit(a, &err, lastNow_)) {
                ui_.reset();
                overlay_ = Overlay::None;
                menuWeb_ = false;
            } else {
                pendingPartner_ = -1;
                webMsg_ = err;
            }
        }
    }

    static Rect webArea() { return pcHud() ? negotiationsWebArea() : kWebArea; }
    void drawMenuOverlay(Canvas& c, const Game& g, uint32_t now) {
        if (pcHud() && menuWeb_) {  // (board Negotiations) a window of its own over the map
            const FactionWeb w = factionWebLayout(g, webArea(), session_->seat());
            const std::vector<bool> ok = webAllowed();
            std::string why;
            const bool can = offerFromMenu(webSel_, &why);
            hits::addBlock(Rect{-200, 0, 1200, 452});
            drawNegotiationsPc(c, g, w, session_->seat(), webSel_, &ok, now, "Negotiations", "deals don't use your action", can,
                               !webMsg_.empty() ? webMsg_ : can ? std::string() : why, !webMsg_.empty());
            for (int q = 0; q < w.n && factionsChosen(g); ++q)
                if (q != session_->seat() && q < int(ok.size()) && ok[size_t(q)])
                    hits::add(Rect{int(w.x[q]) - 27, int(w.y[q]) - 27, 54, 54}, [this, q]() {
                        if (webSel_ != q) webMsg_.clear();
                        webSel_ = q;
                    });
            drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Make an offer"}, {"B", "Back"}});
            return;
        }
        // the negotiations web takes the map's place; the side panel and hint bar are covered too
        const bool plain = pcHud() && !menuWeb_;  // (the PC interface: the menu is a window of its own)
        if (!plain) {
        c.fillRect(0, topH(), 640, 480 - topH(), rgb(5, 8, 16));
        c.vline(kMapW + 1, topH(), hintY() - 1, theme::border);
        drawText(c, FONT_LG, 12, topH() + 6, "Negotiations", menuWeb_ ? theme::gold : theme::dim);
        drawTextAligned(c, FONT_XS, 0, topH() + 14, kMapW - 12, Align::Right,
                        menuWeb_ ? "choose a faction" : "Negotiations (right) to choose a faction", theme::faint);
        FactionWeb w = factionWebLayout(g, webArea(), session_->seat());
        std::vector<bool> ok = webAllowed();
        drawFactionWeb(c, g, w, session_->seat(), menuWeb_ ? webSel_ : -1, now, &ok);
        for (int q = 0; q < w.n && factionsChosen(g); ++q)  // the mouse (0.28.0): point at a faction, click to make an offer
            if (q != session_->seat() && q < int(ok.size()) && ok[size_t(q)]) {
                const Rect r{int(w.x[q]) - 26, int(w.y[q]) - 26, 52, 52};
                // 0.32.1 (owner): passing over the web while the menu list has the focus moved the focus to
                // Negotiations - now only a click does that; once there, pointing picks and a click offers
                if (menuWeb_) hits::add(r, [this, q]() { webSel_ = q; });
                else hits::addAction(
                    r,
                    [this, q]() {
                        menuWeb_ = true, webDirect_ = false;
                        webSel_ = q;
                        webMsg_.clear();
                    },
                    hits::Light::Round);
            }
        drawWebLegend(c, 12, hintY() - 20, topH() + 34);
        }
        const Rect right{kMapW + 6, topH() + 2, 640 - kMapW - 10, hintY() - topH() - 6};
        if (menuWeb_) {
            Rect pr = right;
            pr.h -= 62;
            drawRelationsPanel(c, g, pr, session_->seat(), webSel_);
            std::string why;
            bool can = offerFromMenu(webSel_, &why);
            Rect b{right.x, right.y + right.h - 56, right.w, 56};
            drawPanel(c, b, can ? rgb(20, 44, 30) : theme::panel, can ? theme::green : theme::border, 8);
            drawTextAligned(c, FONT_MDB, b.x, b.y + 6, b.w, Align::Center, "Make an offer", can ? theme::text : theme::faint);
            std::string sub = !webMsg_.empty() ? webMsg_ : can ? keyText("Press A") : why;
            auto lines = wrapText(FONT_XS, sub, b.w - 12);
            int yy = b.y + 26;
            for (size_t k = 0; k < lines.size() && k < 2; ++k) {
                drawTextAligned(c, FONT_XS, b.x, yy, b.w, Align::Center, lines[k], webMsg_.empty() ? theme::dim : rgb(255, 200, 150));
                yy += 12;
            }
            drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Make an offer"}, {"B", "Back"}});
            return;
        }
        if (!plain) {
            drawPanel(c, right, theme::panel, theme::gold, 10);
            drawTextAligned(c, FONT_MDB, right.x, right.y + 6, right.w, Align::Center, "Game menu", theme::gold);
        }
        std::string speed = std::string("AI speed: ") + kSpeedNames[std::max(0, std::min(3, speed_))];
        // (0.26.0, owner: Negotiations, Objectives, Laws, Your cards, Faction sheet, Units,
        // Technology, Planets, Players from the top; the cases in updateOverlay follow)
        std::vector<MenuItem> items = {{"Resume", "Back to the game"},
                                       {"Negotiations", "Choose a faction on the web: deals, promises, offers"},
                                       {"Objectives", "Public and secret objectives"},
                                       {"Laws", "Laws in play and every agenda"},
                                       {"Your cards", "Action cards and promissory notes in your hand"},
                                       factable::available()
                                           ? MenuItem{"Faction overview", "Your table: leaders, units, technology, planets, tokens and play area - and everyone else's"}
                                           : MenuItem{"Faction sheet", "Command tokens, trade goods, leaders, abilities"},
                                       {"Units", "Unit cards: costs, stats and abilities"},
                                       breakthroughsOn(g) ? MenuItem{"Technology & Breakthroughs", "Your technology and breakthrough cards, and what you can research"}
                                                          : MenuItem{"Technology", "Your technology cards and what you can research"},
                                       {"Planets", "Your planet cards"},
                                       {"Players", "Everyone's victory points, cards and tokens"},
                                       {"Game log", "Everything that has happened"},
                                       {speed, "\xE2\x97\x80 \xE2\x96\xB6 how fast the computer plays"},
                                       {keyText(std::string("Cards: ") + kCardPauseNames[std::max(0, std::min(2, cardPause_))]),
                                        keyText("\xE2\x97\x80 \xE2\x96\xB6 cards and the end of a space combat wait for A, or show briefly")},
                                       {std::string("Borders: ") + (map_.borders() ? "On" : "Off"),
                                        "\xE2\x97\x80 \xE2\x96\xB6 coloured borders around each player's territory on the map"},
                                       {std::string("Info tiles: ") + (map_.infoTiles() ? "On" : "Off"),
                                        "\xE2\x97\x80 \xE2\x96\xB6 each faction's tokens, trade goods, cards and secrets beside its home"},
                                       // 0.27.0: sound
                                       {volumeLabel("Music", audio::musicVolume()), "\xE2\x97\x80 \xE2\x96\xB6 music volume (0 = off)"},
                                       {volumeLabel("Sounds", audio::soundVolume()), "\xE2\x97\x80 \xE2\x96\xB6 sound effects volume (0 = off)"},
                                       // (0.89.91) where it continues: casual games from the title, leagues from Career,
                                       // Twilight's Fall from Campaigns - each kind keeps its own save
                                       session_->onlineHost()     ? MenuItem{"Leave the game", "The game ends for everyone"}
                                       : session_->onlineClient() ? MenuItem{"Leave the game", "Join again with the same code while the host keeps the game open"}
                                       : tutorial_ ? MenuItem{"Save and quit", "Continue later from the Tutorial star on the title screen"}
                                       : MenuItem{"Save and quit", !session_->league().empty()                       ? "Continue later from Career, in its league"
                                                                   : (session_->game().modules & ti::kModTwilight) ? "Continue later from Campaigns > Twilight's Fall"
                                                                                                                   : "Continue later from the title screen"},
                                       // (0.82.0) id 18, shown after Laws in Monuments+ games (menuIds)
                                       {"Monuments", "Every player's monument: where it stands, and its card"},
                                       // (0.91.19) id 19, online games: after Resume
                                       {"Chat", "Type a message to everyone in the game, or send a quick one"},
                                       // (0.91.37) id 20, one person playing offline: after Game log
                                       {"Since your last turn", "What the others did since your last turn - and a replay on the map"},
                                       // (0.91.45) id 21, the tutorial: after Resume
                                       {"Lessons", "Every lesson you have met so far, to read again"},
                                       // (0.91.49) id 22, after Game log
                                       {"Rules Reference", "Every rule in short and in full - it opens at the question you are answering"},
                                       // (0.92) id 23, after the Rules Reference
                                       {"Saved games", "Save this game under a name, or load another one"}};
        {  // the rows in menuIds order
            std::vector<MenuItem> rows;
            for (int id : menuIds()) rows.push_back(items[size_t(id)]);
            items = rows;
        }
        if (menuSel_ >= int(items.size())) menuSel_ = 0;
        if (plain) {
            drawMenuPc(c, items, menuIds());
            return;
        }
        const int pitch = items.size() > 20 ? 17 : items.size() > 19 ? 18 : items.size() > 18 ? 19 : 20;  // (19 rows fit at 19 units; 20 at 18; 21 at 17)
        int y = right.y + 28;
        for (size_t i = 0; i < items.size(); ++i) {
            bool sel = int(i) == menuSel_;
            hits::add(Rect{right.x + 6, y - 2, right.w - 12, pitch - 1}, [this, i]() { menuSel_ = int(i); });  // the mouse (0.27.0)
            if (sel) c.fillRoundRect(right.x + 6, y - 2, right.w - 12, pitch - 1, 6, theme::panelHi);
            drawText(c, FONT_SMB, right.x + 14, y, fitText(FONT_SMB, items[i].label, right.w - 24), sel ? theme::text : theme::dim);
            y += pitch;
        }
        auto lines = wrapText(FONT_XS, items[size_t(menuSel_)].detail, right.w - 16);
        int yy = right.y + right.h - 30;
        for (size_t k = 0; k < lines.size() && k < 2; ++k) {
            drawTextAligned(c, FONT_XS, right.x, yy, right.w, Align::Center, lines[k], theme::faint);
            yy += 12;
        }
        drawHintBar(c, {{"A", "Select"}, {"B", "Back"}});
    }

    void drawPlayersOverlay(Canvas& c, const Game& g) {
        Rect r{10, 10, 620, 432};
        drawPanel(c, r, theme::panel, theme::gold, 12);
        drawText(c, FONT_LG, r.x + 14, r.y + 10, "Players", theme::gold);
        drawTextAligned(c, FONT_XS, r.x, r.y + 16, r.w - 14, Align::Right, tfOn(g) ? "in turn order \xC2\xB7 \xE2\x98\x85 = speaker \xC2\xB7 gold crown = tyrant" : "in turn order \xC2\xB7 \xE2\x98\x85 = speaker", theme::faint);
        const char* heads[] = {"Faction", "VP", "Strategy", "Tokens T/F/S", "TG", "Comm", "Action", "Planets", "Res/Inf", "Techs"};
        int cols[] = {r.x + 14, r.x + 168, r.x + 198, r.x + 262, r.x + 342, r.x + 372, r.x + 412, r.x + 455, r.x + 510, r.x + 575};
        int y = r.y + 44;
        for (int i = 0; i < 10; ++i) {
            const char* ic = i == 4 ? "trade_good" : i == 5 ? "commodity" : i == 6 ? "action_card" : nullptr;
            if (ic && icons::draw(c, ic, cols[i], y - 2, 14)) continue;
            drawText(c, FONT_XS, cols[i], y, heads[i], theme::dim);
        }
        y += 18;
        for (int q : initiativeOrder(g)) {
            const Player& pl = g.players[q];
            c.fillRect(r.x + 6, y + 2, 4, 30, pcolor(g, q));
            const int fx = icons::available() ? 30 : 0;
            if (fx) drawFactionIcon(c, pl.faction, cols[0], y + 1, 26);
            std::string name = playerName(g, q) + (q == session_->human() ? " (you)" : "") + (q == g.speaker ? " \xE2\x98\x85" : "");
            const bool tyrant = tfOn(g) && q == g.tf.tyrant;  // (0.89.0) the tyrant token after the name
            const std::string shown = fitText(FONT_SMB, name, 150 - fx - (tyrant ? 26 : 0));
            drawText(c, FONT_SMB, cols[0] + fx, y, shown, pcolours::readable(pcolor(g, q)));
            if (tyrant) drawTyrantToken(c, float(cols[0] + fx + textWidth(FONT_SMB, shown) + 14), float(y + 1), 22.f, 255, 0);
            std::string sub = pl.faction >= 0 && pl.faction < kFactionCount ? kFactions[pl.faction].name : "no faction yet";  // (0.89.93: TF draft)
            if (archetypesRevealed(g) && isBot(g, q)) sub = archName(g, q) + " \xC2\xB7 " + sub;  // after round 3
            const bool cmd = q < int(leagueNames_.size()) && !leagueNames_[size_t(q)].empty();
            if (cmd) sub = leagueNames_[size_t(q)];  // (0.80.11) the rival commander in that seat
            drawText(c, FONT_XS, cols[0] + fx, y + 16, fitText(FONT_XS, sub, 150 - fx),
                     cmd ? theme::gold : archetypesRevealed(g) && isBot(g, q) ? rgb(230, 190, 120) : theme::faint);
            if (cmd && archetypesRevealed(g) && isBot(g, q))  // (0.91.41, owner) after round 3 a rival's personality, under their name
                drawText(c, FONT_XS, cols[0] + fx, y + 28, fitText(FONT_XS, archName(g, q), 150 - fx), rgb(230, 190, 120));
            drawText(c, FONT_SMB, cols[1], y + 6, std::to_string(pl.vp), theme::gold);
            std::string cards;
            for (int8_t cd : pl.cards) cards += std::string(cards.empty() ? "" : ",") + std::to_string(cd + 1);
            drawText(c, FONT_SM, cols[2], y + 6, cards.empty() ? "-" : cards + (pl.passed ? " (p)" : ""), theme::text);
            drawText(c, FONT_SM, cols[3], y + 6,
                     std::to_string(pl.tactic) + "/" + std::to_string(pl.fleet) + "/" + std::to_string(pl.strategy), theme::text);
            drawText(c, FONT_SM, cols[4], y + 6, std::to_string(pl.tradeGoods), theme::text);
            drawText(c, FONT_SM, cols[5], y + 6, std::to_string(pl.commodities), theme::text);
            drawText(c, FONT_SM, cols[6], y + 6, std::to_string(pl.actionCards.size()), theme::text);
            drawText(c, FONT_SM, cols[7], y + 6, std::to_string(controlledPlanets(g, q).size()), theme::text);
            drawText(c, FONT_SM, cols[8], y + 6,
                     std::to_string(spendable(g, q, false, false)) + "/" + std::to_string(spendable(g, q, true, false)), theme::text);
            drawText(c, FONT_SM, cols[9], y + 6, std::to_string(pl.techs.size()), theme::text);
            y += std::min(46, 360 / std::max(1, g.numPlayers));
        }
        drawHintBar(c, {{"B", "Back"}});
    }

    // The objectives board: stage I and stage II rows (face down until
    // revealed), your secrets held and scored, and the chosen card in full.
    struct ObjSlot {
        int objective = -1;  // -1 = face down / empty
        int kind = 1;        // 1 stage I, 2 stage II, 3 secret
        bool scoredSecret = false;
        int special = 0;     // 0.43.0: 1 Oracle AI (only you see it), 2 a Tnelis contract (Turra Sveyar), 3 another's scored secret
        int owner = -1;      // ... whose
    };
    // 0.43.0: the secrets other players have scored (they are public) - the secrets block shows them 6 at a time (Y)
    std::vector<std::pair<int, int>> othersSecrets(const Game& g) const {
        std::vector<std::pair<int, int>> v;  // (objective, player)
        for (int q = 0; q < g.numPlayers; ++q) {
            if (q == session_->seat()) continue;
            for (int16_t o : g.players[size_t(q)].scored)
                if (scoredAsSecret(g, q, o)) v.push_back({o, q});
        }
        return v;
    }
    // (0.91.11) a secret objective that sits in the public rows: one Classified Document Leaks made public, or a Tnelis contract
    static bool publicSecret(const Game& g, const ObjSlot& s) {
        if (s.objective < 0 || s.kind != 3 || s.scoredSecret) return false;
        return s.special == 2 || std::find(g.publicObjectives.begin(), g.publicObjectives.end(), int16_t(s.objective)) != g.publicObjectives.end();
    }
    std::vector<ObjSlot> objectiveRow(const Game& g, int row) const {
        std::vector<ObjSlot> v;
        const int h = session_->seat();
        if (row < 2) {
            const int kind = row + 1;
            for (int16_t o : g.publicObjectives)
                if (kObjectives[o].kind == kind || (kind == 2 && kObjectives[o].kind == 3)) v.push_back({o, kObjectives[o].kind, false});
            int shown = 0;
            for (const ObjSlot& s : v) shown += s.kind == kind ? 1 : 0;
            for (int k = shown; k < 5 && int(v.size()) < 6; ++k) v.push_back({-1, kind, false});
            // Oracle AI (Augurs, 0.43.0): the next objective of this stage, face up for its player (and Read the Fates)
            for (int q = 0; q < g.numPlayers; ++q) {
                const int o = g.players[size_t(q)].dsSheet;
                if (o < 0 || kObjectives[o].kind != kind || !(g.modules & kModDiscordant) || !isFaction(g, q, "augers")) continue;
                bool sees = h == q;
                if (h >= 0 && h < g.numPlayers) {
                    const auto& nip = g.players[size_t(h)].notesInPlay;
                    sees = sees || std::find(nip.begin(), nip.end(), int16_t(makeNote(q, kNoteFaction))) != nip.end();
                }
                if (!sees) continue;
                for (ObjSlot& s : v)
                    if (s.objective < 0 && s.kind == kind) {
                        s.objective = o, s.special = 1, s.owner = q;
                        break;
                    }
            }
            // Turra Sveyar (Tnelis hero, 0.43.0): a secret bought as a contract, scored like a public objective
            if (row == 1)
                for (int q = 0; q < g.numPlayers; ++q) {
                    const int o = g.players[size_t(q)].dsPubSecret;
                    if (o < 0 || o >= kObjectiveCount || !(g.modules & kModDiscordant)) continue;
                    ObjSlot s{o, 3, false, 2, q};
                    if (int(v.size()) < 6) v.push_back(s);
                    else
                        for (ObjSlot& t : v)
                            if (t.objective < 0) {
                                t = s;
                                break;
                            }
                }
        } else if (othersView_) {  // the secrets other players have scored, a page of 6
            const auto all = othersSecrets(g);
            for (int k = 0; k < 3; ++k) {
                const size_t i = size_t(objPage_ * 6 + (row - 2) * 3 + k);
                if (i < all.size()) v.push_back({all[i].first, 3, true, 3, all[i].second});
                else v.push_back({-1, 3, true});
            }
        } else if (h >= 0) {
            const Player& pl = g.players[h];
            if (row == 2) {
                for (int16_t o : pl.secrets) v.push_back({o, 3, false});
            } else {
                for (int16_t o : pl.scored)
                    if (kObjectives[o].kind == 3) v.push_back({o, 3, true});
            }
            while (v.size() < 3) v.push_back({-1, 3, row == 3});
        }
        if (v.size() > 6) v.resize(6);
        return v;
    }
    // Board positions: columns 0-5 publics (rows 0 / 1), 6-8 secrets (held / scored).
    ObjSlot objectiveAt(const Game& g, int col, int row) const {
        auto v = objectiveRow(g, col < 6 ? row : row + 2);
        int k = col < 6 ? col : col - 6;
        return k < int(v.size()) ? v[k] : ObjSlot{-1, col < 6 ? row + 1 : 3, col >= 6 && row == 1};
    }
    // ---- the PC interface (the approved board): the race along the top, both stages, your secrets and everyone's scored ones, the
    // chosen card large on the right
    struct ObjCell {
        ObjSlot s;
        Rect r;
    };
    std::vector<ObjCell> objCells_;
    int objSel_ = 0;
    void drawObjCell(Canvas& c, const Game& g, const ObjSlot& s, Rect r, bool sel) {
        const int h = session_->seat();
        if (s.objective >= 0) cards::objectiveFull(c, s.objective, r);
        else if (s.kind == 3) {
            c.frameRect(r.x, r.y, r.w, r.h, theme::border, 1, 150);
            drawTextAligned(c, FONT_XS, r.x, r.y + r.h / 2 - 7, r.w, Align::Center, "empty", theme::faint);
        } else cards::objectiveBack(c, s.kind, r);
        if (sel) c.frameRect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, mix(holo::tint(), rgb(255, 255, 255), 110), 2);
        // under it: who has scored it, or what it is
        const int uy = r.y + r.h + 3;
        std::string word;
        uint32_t wc = theme::dim;
        if (s.special == 1) word = "Oracle AI", wc = rgb(140, 225, 255);
        else if (s.special == 2) word = "contract", wc = pcolours::readable(pcolor(g, s.owner));
        else if (s.scoredSecret) word = "scored", wc = theme::green;
        else if (h >= 0 && s.objective >= 0 && s.special != 3 && !hasScored(g, h, s.objective) && meetsObjective(g, h, s.objective)) word = "READY", wc = rgb(123, 224, 143);
        else if (s.kind == 3 && s.objective >= 0 && s.special != 3 && !publicSecret(g, s)) word = "held";
        int dots = 0;
        if (s.objective >= 0 && s.special != 3 && !s.scoredSecret && (s.kind != 3 || publicSecret(g, s)))
            for (int q = 0; q < g.numPlayers; ++q) dots += hasScored(g, q, s.objective) ? 1 : 0;
        const int ww = word.empty() ? 0 : textWidth(FONT_XS, word), dw = dots * 8;
        int x = r.x + (r.w - ww - dw - (ww && dw ? 5 : 0)) / 2;
        for (int q = 0; q < g.numPlayers && dots; ++q)
            if (hasScored(g, q, s.objective)) c.fillCircle(float(x + 4), float(uy + 5), 3.2f, pcolor(g, q)), x += 8;
        if (ww) drawText(c, FONT_XS, x + (dw ? 5 : 0), uy - 1, word, wc);
        if (s.special == 3 && s.owner >= 0) {  // (whose scored secret)
            drawFactionIcon(c, g.players[size_t(s.owner)].faction, r.x, uy - 1, 13);
            drawText(c, FONT_XS, r.x + 16, uy - 1, fitText(FONT_XS, playerName(g, s.owner), r.w - 12), pcolours::readable(pcolor(g, s.owner)));
        }
    }
    void drawObjectivesPc(Canvas& c, const Game& g) {
        const Rect in = holo::page(c, "Objectives", "scored in the status phase: one public and one secret each round", 860);
        const int me = session_->seat(), sw = in.w >= 780 ? 236 : in.w >= 700 ? 214 : 190;
        const Rect side{in.x + in.w - sw - 10, in.y + 8, sw, in.h - 16};
        const int x0 = in.x + 14, w = side.x - 16 - x0;
        int y = in.y + 8;
        // the race: a disc for each player on the line to the goal
        holo::label(c, x0, y, "Victory points \xC2\xB7 first to " + std::to_string(g.vpGoal), true);
        const int goal = std::max(1, int(g.vpGoal)), ly = y + 27;
        const float step = float(w - 24) / float(goal), lx = float(x0 + 8);
        c.fillRect(x0 + 8, ly, w - 24, 2, theme::border);
        for (int v = 0; v <= goal; ++v) {
            const float px = lx + step * float(v);
            c.fillRect(int(px), ly - 3, 1, 8, v == goal ? holo::trim() : theme::dim, 180);
            drawTextAligned(c, FONT_XS, int(px) - 12, ly + 10, 24, Align::Center, std::to_string(v), v == goal ? holo::trim() : theme::dim);
        }
        for (int v = 0; v <= goal; ++v) {
            std::vector<int> at;
            for (int q = 0; q < g.numPlayers; ++q)
                if (!g.players[size_t(q)].eliminated && std::max(0, std::min(goal, int(g.players[size_t(q)].vp))) == v) at.push_back(q);
            const int n = int(at.size());
            const float gap = n > 1 ? std::min(12.f, (step - 10.f) / float(n - 1) + 4.f) : 0.f;
            for (int k = 0; k < n; ++k) {
                const int q = at[size_t(k)];
                const float px = lx + step * float(v) + (float(k) - float(n - 1) / 2.f) * gap, py = float(ly) + 1.f;
                c.fillCircle(px, py, 7.6f, rgb(8, 12, 20));
                c.fillCircle(px, py, 6.6f, shade(pcolor(g, q), q == me ? 0.75f : 0.5f));
                c.ring(px, py, 6.8f, q == me ? 2.2f : 1.4f, q == me ? rgb(255, 255, 255) : pcolor(g, q));
                drawFactionIcon(c, g.players[size_t(q)].faction, int(px - 4.5f), int(py - 4.5f), 9);
            }
        }
        y += 52;
        // the rows
        const int lab = 15, under = 15, ch = std::min(96, (in.y + in.h - 6 - y) / 3 - lab - under), cw = ch * 2 / 3, gap = std::min(10, (w - 6 * cw) / 6);
        std::vector<ObjCell> cells;
        auto row = [&](const std::vector<ObjSlot>& v, int x, int ry, int room) {
            const int n = int(v.size());
            const int adv = n > 1 ? std::min(cw + gap, (room - cw) / (n - 1)) : cw + gap;
            for (int k = 0; k < n; ++k) cells.push_back({v[size_t(k)], Rect{x + k * adv, ry + lab, cw, ch}});
            return x + (n ? (n - 1) * adv + cw : 0);
        };
        static const char* const kRow[2] = {"Stage I \xC2\xB7 1 point", "Stage II \xC2\xB7 2 points"};
        for (int k = 0; k < 2; ++k) {
            drawCaps(c, FONT_CAP, x0, y, kRow[k], k ? rgb(110, 178, 255) : rgb(240, 165, 80), 1.4f);
            row(objectiveRow(g, k), x0, y, w);
            y += lab + ch + under;
        }
        {
            std::vector<ObjSlot> mine, theirs;
            if (me >= 0 && !othersView_)
                for (int k = 2; k < 4; ++k)
                    for (const ObjSlot& s : objectiveRow(g, k))
                        if (s.objective >= 0) mine.push_back(s);
            if (me >= 0 && !othersView_ && mine.empty()) mine.push_back(ObjSlot{-1, 3, false});
            for (const auto& p : othersSecrets(g)) theirs.push_back(ObjSlot{p.first, 3, false, 3, p.second});
            int x = x0;
            if (!mine.empty()) {
                const int room = theirs.empty() ? w : std::max(w / 3, std::min(w * 2 / 3, int(mine.size()) * (cw + gap)));
                drawCaps(c, FONT_CAP, x, y, "Your secrets", rgb(244, 120, 108), 1.4f);
                x = std::max(row(mine, x, y, room), x0 + capsWidth(FONT_CAP, "Your secrets", 1.4f)) + 22;
            }
            drawCaps(c, FONT_CAP, x, y, "Others' scored secrets", rgb(244, 120, 108), 1.4f);
            if (theirs.empty()) drawText(c, FONT_XS, x, y + lab + 6, "none yet - they are public once scored", theme::faint);
            else row(theirs, x, y, x0 + w - x);
        }
        objCells_ = cells;
        const int n = int(cells.size());
        objSel_ = n ? std::max(0, std::min(n - 1, objSel_)) : 0;
        for (int i = 0; i < n; ++i) {
            if (i == objSel_) continue;
            drawObjCell(c, g, cells[size_t(i)].s, cells[size_t(i)].r, false);
            hits::addAction(cells[size_t(i)].r, [this, i]() { objSel_ = i; }, hits::Light::None);
        }
        c.vline(side.x - 8, side.y, side.y + side.h, theme::border, 160);
        if (!n) return;
        const ObjSlot s = cells[size_t(objSel_)].s;
        drawObjCell(c, g, s, cells[size_t(objSel_)].r, true);
        // the chosen card, large, and what it means for you
        int sy = side.y;
        const Rect box{side.x, side.y, side.w, side.h * 58 / 100};
        const int tw = side.w;
        auto words = [&](const FontData& f, const std::string& t, uint32_t col, int after) {
            for (const std::string& l : wrapText(f, t, tw)) {
                if (sy + f.lineHeight > side.y + side.h) return;
                drawText(c, f, side.x, sy, l, col);
                sy += f.lineHeight;
            }
            sy += after;
        };
        if (s.objective >= 0) {
            const ObjectiveDef& d = kObjectives[s.objective];
            bool wordsOn = true;
            if (artcard::has(artcard::Kind::Objective, s.objective)) {
                Rect r = artcard::fit(artcard::Kind::Objective, box);
                wordsOn = artcard::draw(c, artcard::Kind::Objective, s.objective, r, lastNow_, 255, 2);
            } else {
                const int bw = std::min(side.w, box.h * 2 / 3);
                cards::objective(c, s.objective, Rect{side.x + (side.w - bw) / 2, side.y, bw, bw * 3 / 2});
            }
            (void)wordsOn;
            sy = box.y + box.h + 9;
            words(FONT_MDB, d.name, theme::text, 1);
            words(FONT_SM, objectiveSummary(s.objective), rgb(212, 222, 234), 3);
            std::string kind = d.kind == 1 ? "Stage I" : d.kind == 2 ? "Stage II" : "Secret";
            kind += " \xC2\xB7 " + std::to_string(d.points) + (d.points == 1 ? " point" : " points") + (d.phase == ObjPhase::Action ? " \xC2\xB7 scores the moment it happens" : "");
            words(FONT_XS, kind, d.kind == 1 ? rgb(240, 165, 80) : d.kind == 2 ? rgb(110, 178, 255) : rgb(244, 120, 108), 2);
            if (me >= 0 && s.special != 3 && s.special != 1) {
                if (hasScored(g, me, s.objective)) words(FONT_SMB, "You have scored this.", theme::green, 2);
                else if (meetsObjective(g, me, s.objective)) words(FONT_SMB, d.phase == ObjPhase::Action ? "You can score this now." : "You qualify: score it in the status phase.", rgb(123, 224, 143), 2);
                else words(FONT_SM, "You don't qualify yet.", theme::dim, 2);
            }
            if (s.special == 1) words(FONT_XS, "Oracle AI: the next objective of this stage - only you can see it.", rgb(140, 225, 255), 2);
            else if (s.special == 2 && s.owner >= 0) words(FONT_XS, playerName(g, s.owner) + " holds it as a contract (Turra Sveyar): scored like a public objective.", theme::dim, 2);
            else if (s.special == 3 && s.owner >= 0 && me >= 0 && meetsObjective(g, me, s.objective) && (isFaction(g, me, "firmament") || isFaction(g, me, "obsidian")))
                words(FONT_XS, "You meet it too: Plots Within Plots can score it for you.", theme::cyan, 2);
            if (d.kind != 3 || s.scoredSecret || publicSecret(g, s)) {
                std::string who;
                for (int q = 0; q < g.numPlayers; ++q)
                    if (hasScored(g, q, s.objective)) who += (who.empty() ? "" : ", ") + playerName(g, q);
                words(FONT_XS, "Scored by: " + (who.empty() ? std::string("nobody yet") : who), theme::dim, 0);
            }
        } else if (s.kind == 3) {
            words(FONT_MDB, "No secret objective", theme::dim, 4);
            words(FONT_SM, "You can hold up to 3 and score up to 3. You draw one in each status phase.", theme::dim, 0);
        } else {
            const int bw = std::min(side.w, box.h * 2 / 3);
            cards::objectiveBack(c, s.kind, Rect{side.x + (side.w - bw) / 2, side.y, bw, bw * 3 / 2});
            sy = box.y + box.h + 9;
            words(FONT_MDB, s.kind == 1 ? "Stage I - not revealed yet" : "Stage II - not revealed yet", theme::text, 4);
            words(FONT_SM, "One more is revealed at the end of each status phase: the stage I cards first, then the stage II cards.", theme::dim, 0);
        }
    }

    void updateObjectives(const Game& g, const Input& in) {
        if (pcHud()) {
            std::vector<Rect> at;
            for (const ObjCell& k : objCells_) at.push_back(k.r);
            const int dx = in.pressed(Btn::Right) ? 1 : in.pressed(Btn::Left) ? -1 : 0, dy = dx ? 0 : in.pressed(Btn::Down) ? 1 : in.pressed(Btn::Up) ? -1 : 0;
            if (dx || dy) {
                const int k = holo::nearest(at, objSel_, dx, dy);
                if (k >= 0) objSel_ = k;
            }
            return;
        }
        auto width = [&](int row, bool secrets) { return int(objectiveRow(g, secrets ? row + 2 : row).size()); };
        if (in.pressed(Btn::Y)) {  // 0.43.0: your secrets <-> the secrets the others have scored
            othersView_ = !othersView_;
            objPage_ = 0;
        }
        if (othersView_) {
            const int pages = std::max(1, (int(othersSecrets(g).size()) + 5) / 6);
            if (in.pressed(Btn::L1)) objPage_ = (objPage_ + pages - 1) % pages;
            if (in.pressed(Btn::R1)) objPage_ = (objPage_ + 1) % pages;
        }
        int& col = objCol_;
        int& row = objRow_;
        const bool sec = col >= 6;
        if (in.pressed(Btn::Up) || in.pressed(Btn::Down)) row = 1 - row;
        if (in.pressed(Btn::Right)) {
            if (!sec && col + 1 < width(row, false)) ++col;
            else if (!sec && (session_->seat() >= 0 || othersView_)) col = 6;
            else if (sec && col - 6 + 1 < 3) ++col;
        }
        if (in.pressed(Btn::Left)) {
            if (sec && col > 6) --col;
            else if (sec) col = width(row, false) - 1;
            else if (col > 0) --col;
        }
        // keep the cursor on a card of its row - judged by where it is now (the old
        // test used the column from before the move, which pulled the cursor straight
        // back out of the secrets: they could be seen but never chosen)
        if (col < 6 && col >= width(row, false)) col = std::max(0, width(row, false) - 1);
        if (col >= 6 && ((session_->seat() < 0 && !othersView_) || col > 8)) col = std::max(0, width(row, false) - 1);
    }

    void drawObjectivesOverlay(Canvas& c, const Game& g) {
        Rect r{10, 10, 620, 432};
        drawPanel(c, r, theme::panel, theme::gold, 12);
        drawText(c, FONT_LG, r.x + 14, r.y + 8, "Objectives", theme::gold);
        drawTextAligned(c, FONT_SM, r.x, r.y + 12, r.w - 14, Align::Right,
                        "First to " + std::to_string(g.vpGoal) + " victory points wins", theme::dim);
        const int h = session_->seat();
        const int CW = 60, CH = 90, gap = 6, x0 = r.x + 14, sx0 = r.x + 418;
        const int rowY[2] = {r.y + 50, r.y + 166};
        static const char* rowName[2] = {"STAGE I", "STAGE II"};
        const uint32_t pulse = mix(theme::goldDim, theme::gold, int((0.5f + 0.5f * std::sin(float(lastNow_ % 1500) / 1500.f * 6.2831853f)) * 255));
        auto drawSlot = [&](const ObjSlot& s, Rect cr, bool selected) {
            if (s.objective >= 0) cards::objective(c, s.objective, cr);
            else if (s.kind == 3) {
                c.fillRoundRect(cr.x, cr.y, cr.w, cr.h, 6, rgb(16, 18, 30));
                c.frameRoundRect(cr.x, cr.y, cr.w, cr.h, 6, theme::border, 1);
            } else cards::objectiveBack(c, s.kind, cr);
            // who scored it: a dot each (0.91.11, GitHub #10: a secret made public - Classified Document Leaks - or a Tnelis contract too)
            if (s.objective >= 0 && !s.scoredSecret && (s.kind != 3 || publicSecret(g, s))) {
                int n = 0;
                for (int q = 0; q < g.numPlayers; ++q) n += hasScored(g, q, s.objective) ? 1 : 0;
                int dx = cr.x + cr.w / 2 - n * 4 + 4;
                for (int q = 0; q < g.numPlayers; ++q)
                    if (hasScored(g, q, s.objective)) {
                        c.fillCircle(float(dx), float(cr.y + cr.h + 6), 3.5f, pcolor(g, q));
                        dx += 8;
                    }
            }
            if (s.scoredSecret && s.objective >= 0) {
                c.fillRoundRect(cr.x + 4, cr.y + cr.h - 18, cr.w - 8, 14, 5, rgb(30, 110, 60));
                drawTextAligned(c, FONT_XS, cr.x, cr.y + cr.h - 17, cr.w, Align::Center, "SCORED", theme::text);
            }
            if (h >= 0 && s.objective >= 0 && !s.scoredSecret && !hasScored(g, h, s.objective) && meetsObjective(g, h, s.objective)) {
                c.fillRoundRect(cr.x + 4, cr.y + 3, cr.w - 8, 13, 5, rgb(20, 110, 130));
                drawTextAligned(c, FONT_XS, cr.x, cr.y + 3, cr.w, Align::Center, "READY", theme::text);
            }
            if (s.special == 1) {  // Oracle AI: a glowing aura - only you see this card
                const float k = 0.5f + 0.5f * std::sin(float(lastNow_ % 1600u) / 1600.f * 6.2831853f);
                for (int i = 4; i >= 1; --i)
                    c.frameRoundRect(cr.x - i, cr.y - i, cr.w + 2 * i, cr.h + 2 * i, 6 + i, rgb(120, 220, 255), 1, int(255 * (0.3f + 0.4f * k) / float(i)));
                c.fillRoundRect(cr.x + 3, cr.y + cr.h - 17, cr.w - 6, 13, 5, rgb(20, 90, 130));
                drawTextAligned(c, FONT_XS, cr.x, cr.y + cr.h - 16, cr.w, Align::Center, "ORACLE", theme::text);
            } else if (s.special == 2) {  // a Tnelis contract
                c.fillRoundRect(cr.x + 3, cr.y + cr.h - 17, cr.w - 6, 13, 5, pcolor(g, s.owner));
                drawTextAligned(c, FONT_XS, cr.x, cr.y + cr.h - 16, cr.w, Align::Center, "CONTRACT", theme::text);
            } else if (s.special == 3 && s.owner >= 0) {  // whose scored secret
                drawFactionIcon(c, g.players[size_t(s.owner)].faction, cr.x + cr.w - 17, cr.y + 3, 14);
                c.fillRect(cr.x + 4, cr.y + cr.h - 2, cr.w - 8, 2, pcolor(g, s.owner));
            }
            if (selected) c.frameRoundRect(cr.x - 3, cr.y - 3, cr.w + 6, cr.h + 6, 7, pulse, 2);
        };
        for (int row = 0; row < 2; ++row) {
            drawText(c, FONT_XS, x0, rowY[row] - 14, rowName[row], row == 0 ? rgb(240, 160, 70) : rgb(110, 170, 255));
            auto v = objectiveRow(g, row);
            for (size_t k = 0; k < v.size(); ++k)
            {
                hits::add(Rect{x0 + int(k) * (CW + gap), rowY[row], CW, CH}, [this, k, row]() {  // the mouse (0.28.0)
                    objCol_ = int(k);
                    objRow_ = row;
                });
                drawSlot(v[k], Rect{x0 + int(k) * (CW + gap), rowY[row], CW, CH}, objCol_ == int(k) && objRow_ == row);
            }
        }
        if (h >= 0 || othersView_) {
            static const char* secName[2] = {"YOUR SECRETS", "SECRETS SCORED"};
            const int pages = std::max(1, (int(othersSecrets(g).size()) + 5) / 6);
            for (int row = 0; row < 2; ++row) {
                if (othersView_)
                    drawText(c, FONT_XS, sx0, rowY[row] - 14,
                             row == 0 ? "SCORED BY OTHERS" + (pages > 1 ? " " + std::to_string(objPage_ + 1) + "/" + std::to_string(pages) : std::string()) : "",
                             rgb(240, 110, 100));
                else drawText(c, FONT_XS, sx0, rowY[row] - 14, secName[row], rgb(240, 110, 100));
                auto v = objectiveRow(g, row + 2);
                for (size_t k = 0; k < v.size() && k < 3; ++k)
                {
                    hits::add(Rect{sx0 + int(k) * (CW + gap), rowY[row], CW, CH}, [this, k, row]() {
                        objCol_ = 6 + int(k);
                        objRow_ = row;
                    });
                    drawSlot(v[k], Rect{sx0 + int(k) * (CW + gap), rowY[row], CW, CH}, objCol_ == 6 + int(k) && objRow_ == row);
                }
            }
        }
        // the chosen card, large, and what it means for you
        const int dy = r.y + 276;
        c.hline(r.x + 12, r.x + r.w - 12, dy - 6, theme::border);
        const ObjSlot s = objectiveAt(g, objCol_, objRow_);
        Rect big{x0, dy, 100, 150};
        int tx = x0 + 114, tw = r.x + r.w - 14 - tx, y = dy + 2;
        if (s.objective >= 0) {
            const ObjectiveDef& d = kObjectives[s.objective];
            cards::objective(c, s.objective, big);
            drawText(c, FONT_MDB, tx, y, fitText(FONT_MDB, d.name, tw), theme::text);
            y += 22;
            std::string kind = d.kind == 1 ? "Stage I public objective" : d.kind == 2 ? "Stage II public objective" : "Secret objective";
            kind += " \xC2\xB7 " + std::to_string(d.points) + (d.points == 1 ? " victory point" : " victory points");
            kind += d.phase == ObjPhase::Action ? " \xC2\xB7 scores the moment it happens" : " \xC2\xB7 scored in the status phase";
            drawText(c, FONT_XS, tx, y, fitText(FONT_XS, kind, tw), d.kind == 1 ? rgb(240, 160, 70) : d.kind == 2 ? rgb(110, 170, 255) : rgb(240, 110, 100));
            y += 17;
            for (const std::string& l : wrapText(FONT_SM, objectiveSummary(s.objective), tw)) {
                if (y > dy + 92) break;
                drawText(c, FONT_SM, tx, y, l, theme::text);
                y += 16;
            }
            y = std::max(y + 4, dy + 100);
            if (s.special == 1) {
                drawText(c, FONT_XS, tx, y, fitText(FONT_XS, "Oracle AI: the next " + std::string(d.kind == 1 ? "stage I" : "stage II") +
                                                          " objective to be revealed - only you can see it.", tw), rgb(140, 225, 255));
                y += 15;
            } else if (s.special == 2 && s.owner >= 0) {
                drawText(c, FONT_XS, tx, y, fitText(FONT_XS, playerName(g, s.owner) + " holds it as a contract (Turra Sveyar): scored like a public objective.", tw),
                         theme::dim);
                y += 15;
            } else if (s.special == 3 && s.owner >= 0 && h >= 0 && meetsObjective(g, h, s.objective) &&
                       (isFaction(g, h, "firmament") || isFaction(g, h, "obsidian"))) {
                drawText(c, FONT_XS, tx, y, fitText(FONT_XS, "You meet it too: Plots Within Plots can score it for you.", tw), theme::cyan);
                y += 15;
            }
            if (d.kind != 3 || s.scoredSecret || publicSecret(g, s)) {
                std::string who;
                for (int q = 0; q < g.numPlayers; ++q)
                    if (hasScored(g, q, s.objective)) who += (who.empty() ? "" : ", ") + playerName(g, q);
                drawText(c, FONT_XS, tx, y, fitText(FONT_XS, "Scored by: " + (who.empty() ? std::string("nobody yet") : who), tw), theme::dim);
                y += 15;
            }
            if (h >= 0 && s.special != 3 && s.special != 1) {
                std::string st;
                uint32_t col = theme::dim;
                if (hasScored(g, h, s.objective)) st = "You have scored this.", col = theme::green;
                else if (meetsObjective(g, h, s.objective))
                    st = d.phase == ObjPhase::Action ? "You can score this now." : "You qualify: you can score it in the status phase.", col = theme::cyan;
                else st = "You don't qualify yet.";
                drawText(c, FONT_SMB, tx, y, fitText(FONT_SMB, st, tw), col);
            }
        } else if (s.kind == 3) {
            c.fillRoundRect(big.x, big.y, big.w, big.h, 8, rgb(16, 18, 30));
            c.frameRoundRect(big.x, big.y, big.w, big.h, 8, theme::border, 1);
            drawText(c, FONT_MDB, tx, y, s.scoredSecret ? "No scored secret here" : "No secret objective here", theme::dim);
            drawWrappedLines(c, FONT_SM, tx, y + 24, tw,
                             othersView_ && objCol_ >= 6 ? "Secrets the other players score are shown here (scored secrets are public)."
                                                         : "You can hold up to 3 secret objectives and score up to 3. You draw one in each status phase.",
                             theme::dim);
        } else {
            cards::objectiveBack(c, s.kind, big);
            drawText(c, FONT_MDB, tx, y, s.kind == 1 ? "Stage I - not revealed yet" : "Stage II - not revealed yet", theme::text);
            drawWrappedLines(c, FONT_SM, tx, y + 24, tw,
                             "One more public objective is revealed at the end of each status phase: the five stage I cards first, then the stage II cards (2 victory points each).",
                             theme::dim);
        }
        if (othersView_) drawHintBar(c, {{"D-PAD", "Choose a card"}, {"Y", "Your secrets"}, {"L1/R1", "Page"}, {"B", "Back"}});
        else drawHintBar(c, {{"D-PAD", "Choose a card"}, {"Y", "Others' secrets"}, {"B", "Back"}});
    }
    void drawWrappedLines(Canvas& c, const FontData& f, int x, int y, int w, const std::string& s, uint32_t col) {
        for (const std::string& l : wrapText(f, s, w)) {
            drawText(c, f, x, y, l, col);
            y += f.lineHeight;
        }
    }

    void drawLogOverlay(Canvas& c, const Game& g) {
        Rect r{10, 10, 620, 432};
        drawPanel(c, r, theme::panel, theme::gold, 12);
        drawText(c, FONT_LG, r.x + 14, r.y + 10, "Game log", theme::gold);
        const int lineH = 15, maxLines = (r.h - 50) / lineH;
        // (0.89.88) fog of war: only what you were shown
        const bool fogged = session_->fogOn();
        const auto& flog = session_->fogLog();
        const int count = fogged ? int(flog.size()) : int(g.log.size());
        if (fogged) drawTextAligned(c, FONT_XS, r.x, r.y + 16, r.w - 14, Align::Right, "Fog of war: what you saw", rgb(160, 190, 240));
        int end = count - logScroll_;
        int start = std::max(0, end - maxLines);
        int y = r.y + 42;
        for (int i = start; i < end; ++i) {
            const std::string& l = fogged ? flog[size_t(i)] : g.log[size_t(i)];
            uint32_t col = theme::text;
            if (l.rfind("---", 0) == 0) col = theme::gold;
            else if (l.find("victory point") != std::string::npos) col = theme::green;
            else if (l.find(": ") != std::string::npos && l.find(" hit") != std::string::npos) col = theme::dim;
            drawText(c, FONT_XS, r.x + 14, y, fitText(FONT_XS, l, r.w - 28), col);
            y += lineH;
        }
        const int total = count;  // (0.81.1, owner) a slim scroll bar
        drawScrollBar(c, Rect{r.x + r.w - 9, r.y + 42, 4, maxLines * lineH - 2}, start, maxLines, total, [this, total, maxLines](int dir) {
            logScroll_ = std::max(0, std::min(std::max(0, total - maxLines), logScroll_ - dir * maxLines));
        });
        drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Scroll"}, {"L1/R1", "Page"}, {"B", "Back"}});
    }

    void drawGameOver(Canvas& c, const Game& g) {
        Rect r{110, 70, 420, 330};
        drawPanel(c, r, theme::panel, theme::gold, 12);
        int w = g.winner;
        std::string title = w >= 0 ? (w == session_->human() ? "Victory!" : playerName(g, w) + " wins") : "Game over";
        drawTextAligned(c, FONT_XL, r.x, r.y + 14, r.w, Align::Center, title, theme::gold);
        std::vector<int> order;
        for (int q = 0; q < g.numPlayers; ++q) order.push_back(q);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return g.players[a].vp > g.players[b].vp; });
        int y = r.y + 70;
        for (int q : order) {
            drawFactionIcon(c, g.players[q].faction, r.x + 14, y - 1, 22);
            drawText(c, FONT_MDB, r.x + 42, y, playerName(g, q) + (q == session_->human() ? " (you)" : ""), pcolours::readable(pcolor(g, q)));
            if (q < int(leagueNames_.size()) && !leagueNames_[size_t(q)].empty())  // (0.80.0) the league's rival commander in that seat
                drawText(c, FONT_XS, r.x + 42 + textWidth(FONT_MDB, playerName(g, q)) + 8, y + 5, leagueNames_[size_t(q)], theme::dim);
            drawTextAligned(c, FONT_MDB, r.x, y, r.w - 40, Align::Right, std::to_string(g.players[q].vp) + " VP", theme::text);
            y += 26;
        }
        drawTextAligned(c, FONT_SM, r.x, r.y + r.h - 26, r.w, Align::Center,
                        "Round " + std::to_string(g.round) +
                            keyText(summaryAvailable() ? " \xC2\xB7 press A for the game's story"  // (0.91.37)
                                    : session_->league().empty() ? " \xC2\xB7 press A to return to the title" : " \xC2\xB7 press A for the league results"),
                        theme::dim);
    }

    // ------------------------------------------------------------- (0.91.45) the tutorial's lessons
    // (owner 2026-12-19, the "3-Player Tutorial" doc) 24 lesson cards, each the first time its moment happens in the tutorial game:
    // a small card over the real screen, the part it talks about ringed in gold and the rest dimmed; the game waits for A. X turns
    // them off for this game (after a yes); MENU > Lessons reads them again. Seen ones are kept in the settings (tutorial_seen) -
    // the Tutorial star clears them when it starts a new tutorial game.
    bool lessonsActive() const { return tutorial_ && !lessonsOff_; }
    bool lessonSeen(int n) const { return n >= 1 && n <= tutorial::kLessons && ((lessonsSeen_ >> (n - 1)) & 1U); }
    void lessonDue(int n) {
        if (!lessonsActive() || lessonSeen(n) || n == lesson_) return;
        if (std::find(lessonQueue_.begin(), lessonQueue_.end(), n) != lessonQueue_.end()) return;
        lessonQueue_.push_back(n);
    }
    // the system next to your home with planets nobody owns (two or more, a hazardous one first) - New Albion and Starpoint
    int lessonTarget(const Game& g) const {
        const int me = session_->seat();
        if (me < 0 || me >= g.numPlayers || g.players[size_t(me)].homeSystem < 0) return -1;
        int best = -1, bestScore = -1;
        for (int16_t n : g.systems[size_t(g.players[size_t(me)].homeSystem)].adj) {
            const SystemState& ss = g.systems[size_t(n)];
            int free = 0, haz = 0;
            for (int16_t pl : ss.planets) {
                if (g.planets[size_t(pl)].owner >= 0) continue;
                ++free;
                const PlanetDef& d = kPlanets[g.planets[size_t(pl)].def];
                if (d.trait == Trait::Hazardous || d.trait2 == Trait::Hazardous) haz = 1;
            }
            const int score = free >= 2 ? 10 + haz : free;
            if (free > 0 && score > bestScore) best = n, bestScore = score;
        }
        return best;
    }
    int lessonSystem(const Game& g, tutorial::Ring r) const {
        const int me = session_->seat();
        switch (r) {
            case tutorial::Ring::Home: return me >= 0 && me < g.numPlayers ? g.players[size_t(me)].homeSystem : -1;
            case tutorial::Ring::Target: return lessonTarget(g);
            case tutorial::Ring::Mecatol: return g.mecatol();
            default: return -1;
        }
    }
    // the lessons a question of yours brings (the first time each comes up)
    void lessonsForDecision(const Game& g, const Decision& d) {
        if (!lessonsActive()) return;
        const int me = session_->seat();
        switch (d.tag) {
            case Tag::SetupSecret: lessonDue(2); break;
            case Tag::StrategyPick: lessonDue(3); lessonDue(4); break;
            case Tag::ActionChoice:
                lessonDue(5);
                lessonDue(6);
                for (const Option& o : d.options)
                    if (o.id == 99 && o.enabled && lessonSeen(6)) lessonDue(14);  // (not on the very first turn: one thing at a time)
                break;
            case Tag::Activate: lessonDue(7); break;
            case Tag::Movement: lessonDue(8); break;
            case Tag::LandForces: lessonDue(9); break;
            case Tag::Production: lessonDue(11); break;
            case Tag::SecondaryUse: lessonDue(13); break;
            case Tag::ScorePublic: case Tag::ScoreSecret:  // (the status phase's scoring - not Imperial's at once)
                if (g.phase == Phase::Status) lessonDue(15);
                break;
            case Tag::TokenGain: case Tag::TokenRedistribute:  // (the status phase's - not Leadership's tokens)
                if (g.phase == Phase::Status) lessonDue(16);
                break;
            case Tag::DealOffer: case Tag::DealResponse: lessonDue(18); break;
            case Tag::Research: lessonDue(19); break;
            case Tag::Bombard: lessonDue(21); break;
            case Tag::VoteOutcome: case Tag::VotePlanets: lessonDue(23); break;
            default: break;
        }
        // your first action card (drawn in the status phase - or however it came): the first question you see holding one
        if (me >= 0 && me < g.numPlayers && !g.players[size_t(me)].actionCards.empty() && g.round >= 2) lessonDue(17);
    }
    // the lessons something that happens brings
    void lessonsForEvent(const Game& g, const Event& e) {
        if (!lessonsActive()) return;
        const int me = session_->seat();
        switch (e.kind) {
            case EventKind::Explore: if (e.player == me) lessonDue(10); break;
            case EventKind::ActionChosen: if (e.player == me && e.card >= 0 && e.card < 8) lessonDue(12); break;
            case EventKind::CardDrawn: if (e.player == me && e.card != 1 && e.count >= 0) lessonDue(17); break;
            case EventKind::CombatStart:
                if (e.player == me || e.other == me) lessonDue(e.space ? 20 : 21);
                break;
            case EventKind::Planetfall: lessonDue(22); break;
            case EventKind::Reveal: lessonDue(24); break;
            case EventKind::Phase:  // the status phase starts: scoring (also when you have nothing to score - the lesson asks "can you?")
                if (e.text == "Status phase") lessonDue(15);
                break;
            default: break;
        }
        (void)g;
    }
    // the card on screen takes the buttons; true while one is open (the game waits)
    bool lessonUpdate(App& app, const Input& in, uint32_t now) {
        if (!tutorial_) return false;
        if (whyClick_ >= 0) {  // (0.91.49) "Why?" on the goal panel, clicked
            openRules(whyClick_, Overlay::None);
            whyClick_ = -1;
            return true;
        }
        if (!lessonsLoaded_) {
            lessonsLoaded_ = true;
            lessonsSeen_ = uint32_t(app.settings().getInt(tutorial::kSeenKey, 0));
            lessonsOff_ = app.settings().getInt(tutorial::kOffKey, 0) != 0;
            guidedDone_ = uint32_t(app.settings().getInt("tutorial_guided", 0));  // (0.91.47)
            handoverSeen_ = app.settings().getInt("tutorial_handover", 0) != 0;
            if (!handoverSeen_ && session_->game().round >= 4) handoverDue_ = true;  // (a game saved past it before 0.91.47)
            lessonDue(1);  // the game opens
        }
        if (lesson_ == 0) {
            if (!lessonsActive()) {
                lessonQueue_.clear();
                return false;
            }
            while (!lessonQueue_.empty() && lessonSeen(lessonQueue_.front())) lessonQueue_.pop_front();
            if (lessonQueue_.empty() || session_->passTo() >= 0 || session_->over()) return false;
            lesson_ = lessonQueue_.front();
            lessonQueue_.pop_front();
            lessonAskOff_ = false;
            lessonAt_ = now;
            lessonsSeen_ |= 1U << (lesson_ - 1);
            app.settings().setInt(tutorial::kSeenKey, int(lessonsSeen_));
            app.settings().save();
            LOG("tutorial: lesson %d", lesson_);
            const int sys = lessonSystem(session_->game(), tutorial::lesson(lesson_).ring);
            if (sys >= 0) map_.lookAt(session_->game(), sys);
            if (!quietSounds()) audio::play(audio::Sfx::TurnYours, 0.6f);
            return true;  // (this frame's press was for whatever came before)
        }
        if (lessonAskOff_) {
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
                lessonsOff_ = true;
                app.settings().setInt(tutorial::kOffKey, 1);
                app.settings().save();
                lesson_ = 0;
                lessonQueue_.clear();
                audio::play(audio::Sfx::Confirm);
                toast(keyText("Lessons off. MENU > Lessons has the ones you have met."), now, theme::cyan);
            } else if (in.pressed(Btn::B) || in.pressed(Btn::X) || in.pressed(Btn::Menu)) {
                lessonAskOff_ = false;
                audio::play(audio::Sfx::Back);
            }
            return true;
        }
        if (in.pressed(Btn::A) || in.pressed(Btn::Start) || in.pressed(Btn::B)) {
            lesson_ = 0;
            lessonClosedAt_ = now;
            audio::play(audio::Sfx::Confirm);
            return true;
        }
        if (in.pressed(Btn::X)) {
            lessonAskOff_ = true;
            audio::play(audio::Sfx::Toggle);
        }
        if (in.pressed(Btn::R1) && tutorial::lessonRule(lesson_)) {  // (0.91.49) Why? - the rule it comes from (the card stays)
            openRules(rulesref::find(tutorial::lessonRule(lesson_)), Overlay::None);
            audio::play(audio::Sfx::Confirm);
        }
        return true;
    }
    // (0.91.49) the Rules Reference over the game, at a topic (-1 its index); `back`: the window to go back to when it closes
    void openRules(int topic, Overlay back) {
        rules_.reset(new rulesref::Reader(topic));
        rulesBack_ = back;
        overlay_ = Overlay::Rules;
    }
    // where the lit part of the screen is now (in this canvas's units), or w = 0 for none
    Rect lessonRing(const Game& g, tutorial::Ring r) const {
        auto scaled = [this](Rect q) {
            if (!inLegacy_ || legacyK_ == 1.f) return q;
            return Rect{int(float(q.x) * legacyK_), int(float(q.y) * legacyK_), int(float(q.w) * legacyK_ + 0.5f), int(float(q.h) * legacyK_ + 0.5f)};
        };
        switch (r) {
            case tutorial::Ring::Points: return pointsRect_.w > 0 ? scaled(pointsRect_) : Rect{};
            case tutorial::Ring::Tokens: return tokensRect_.w > 0 ? scaled(tokensRect_) : Rect{};
            case tutorial::Ring::Panel:
                if (!ui_ || peek_ || ui_->centred() || ui_->fullScreen() || ui_->mapMode()) return Rect{};
                return scaled(ui_->area());
            case tutorial::Ring::Home: case tutorial::Ring::Target: case tutorial::Ring::Mecatol: {
                const int sys = lessonSystem(g, r);
                float x, y, s;
                if (sys < 0 || !map_.systemAt(g, sys, x, y, s)) return Rect{};
                const int rx = int(s + 6.f), ry = int(s * 0.87f + 6.f);
                return scaled(Rect{int(x) - rx, int(y) - ry, rx * 2, ry * 2});
            }
            default: return Rect{};
        }
    }
    // the card (n), at (x, y), w wide; returns its height. reading: MENU > Lessons (no Lessons off button)
    int lessonCardHeight(int n, int w) const {
        const tutorial::Lesson& L = tutorial::lesson(n);
        if (pcHud()) return holo::kCapH + 8 + 21 + int(wrapText(FONT_SM, keyText(L.text), w - 28).size()) * 16 + 10 + (lessonAskOff_ ? 16 : 0) + 28 + 10;
        return 14 + 12 + 20 + int(wrapText(FONT_SM, keyText(L.text), w - 28).size()) * FONT_SM.lineHeight + 12 + 22 + 12 +
               (tutorial::lessonRule(n) ? 16 : 0);
    }
    void drawLessonCard(Canvas& c, int n, int x, int y, int w, bool reading, uint32_t now) {
        const tutorial::Lesson& L = tutorial::lesson(n);
        const std::vector<std::string> lines = wrapText(FONT_SM, keyText(L.text), w - 28);
        const int h = lessonCardHeight(n, w);
        if (pcHud()) {  // (the PC interface, board Tutorial) a hologram's window, its buttons along the foot
            const float glow = 0.5f + 0.5f * std::sin(float(now % 2400U) / 2400.f * 6.2831853f);
            c.fillRect(x + 4, y + 5, w, h, rgb(0, 0, 0), 120);
            const Rect in = holo::window(c, Rect{x, y, w, h}, "Lesson " + std::to_string(n) + " of " + std::to_string(tutorial::kLessons),
                                         n <= 16 ? "the basics" : n <= 21 ? "dealing and fighting" : "politics", holo::trim());
            c.frameRect(x - 2, y - 2, w + 4, h + 4, holo::trim(), 1, int(70.f + 90.f * glow));
            int yy = in.y + 8;
            drawText(c, FONT_MDB, x + 14, yy, fitText(FONT_MDB, L.title, w - 28), holo::trim());
            yy += 21;
            for (const std::string& line : lines) drawText(c, FONT_SM, x + 14, yy, line, theme::text), yy += 16;
            yy += 10;
            const bool askOff = !reading && lessonAskOff_;
            if (askOff) drawText(c, FONT_XS, x + 14, yy - 6, "Turn the lessons off for this game?", holo::trim()), yy += 16;
            hits::addButton(Rect{x, y, w, h}, reading ? Btn::B : Btn::A);  // (a click on the card: Got it)
            int bx = x + 12;
            auto put = [&](const std::string& label, const char* key, Btn b, holo::Btn_ look, int bw) {
                const Rect r{bx, yy, bw, 28};
                holo::button(c, r, label, key, look);
                hits::addButton(r, b);
                bx += bw + 7;
            };
            const char* rule = askOff ? nullptr : tutorial::lessonRule(n);
            const std::string why = rule ? rulesref::label(rulesref::find(rule)) : std::string();
            const int mainW = askOff ? 150 : 104, offW = reading ? 0 : askOff ? 130 : 108;
            put(reading ? "Back" : askOff ? "Yes, turn them off" : "Got it", reading ? "B" : "A", reading ? Btn::B : Btn::A, holo::Btn_::Primary, mainW);
            if (!reading) put(askOff ? "No, keep them" : "Lessons off", askOff ? "B" : "X", askOff ? Btn::B : Btn::X, holo::Btn_::Plain, offW);
            if (rule) {
                const int room = x + w - 12 - bx;
                const std::string full = "Why? " + why;
                put(holo::buttonWidth(full, "R1") <= room ? full : "Why?", "R1", Btn::R1, holo::Btn_::Plain, room);
            }
            return;
        }
        // the game's own panel, a gold rim with a soft pulse, pixel corner ticks (the retrowave frames)
        const float pulse = 0.5f + 0.5f * std::sin(float(now % 2400U) / 2400.f * 6.2831853f);
        c.fillRoundRect(x + 3, y + 4, w, h, 8, rgb(0, 0, 0), 120);
        drawPanel(c, Rect{x, y, w, h}, rgb(14, 18, 34), theme::gold, 8, 248);
        c.frameRoundRect(x - 2, y - 2, w + 4, h + 4, 10, theme::gold, 1, int(60.f + 70.f * pulse));
        for (int k = 0; k < 4; ++k) {
            const int cx = k % 2 ? x + w - 9 : x + 5, cy = k / 2 ? y + h - 9 : y + 5;
            c.fillRect(cx, cy, 4, 4, theme::cyan, 200);
        }
        int yy = y + 12;
        char head[40];
        std::snprintf(head, sizeof head, "LESSON %d OF %d", n, tutorial::kLessons);
        drawText(c, FONT_XS, x + 14, yy, head, theme::cyan);
        drawTextAligned(c, FONT_XS, x, yy, w - 14, Align::Right, n <= 16 ? "THE BASICS" : n <= 21 ? "DEALING AND FIGHTING" : "POLITICS", theme::faint);
        yy += 12;
        drawText(c, FONT_MDB, x + 14, yy, fitText(FONT_MDB, L.title, w - 28), theme::gold);
        yy += 20;
        for (const std::string& line : lines) {
            drawText(c, FONT_SM, x + 14, yy, line, theme::text);
            yy += FONT_SM.lineHeight;
        }
        Rect whyBtn{};
        if (const char* rule = tutorial::lessonRule(n)) {  // (0.91.49) the rule it comes from: R1 Why? opens it
            yy += 4;
            const int rb = drawButtonBadge(c, x + 14, yy - 1, "R1");
            const int tw = drawText(c, FONT_XS, x + 20 + rb, yy + 2, "Why?", theme::cyan);
            drawText(c, FONT_XS, x + 28 + rb + tw, yy + 2, fitText(FONT_XS, rulesref::label(rulesref::find(rule)), w - 56 - rb - tw), theme::dim);
            whyBtn = Rect{x + 10, yy - 3, w - 20, 18};
            yy += 12;
        }
        yy += 12;
        // the buttons: A Got it (a click on the card does it too), X Lessons off
        int bx = x + 14;
        const bool askOff = !reading && lessonAskOff_;
        const char* aText = reading ? "Back" : askOff ? "Yes, turn them off" : "Got it";
        int bw = drawButtonBadge(c, bx, yy, reading ? "B" : "A", true);
        bx += bw + 6 + drawText(c, FONT_SM, bx + bw + 6, yy + 2, aText, theme::text) + 18;
        Rect offBtn{};
        if (!reading) {
            const char* xText = askOff ? "No, keep them" : "Lessons off";
            const int b0 = bx;
            bw = drawButtonBadge(c, bx, yy, askOff ? "B" : "X");
            bx += bw + 6 + drawText(c, FONT_SM, bx + bw + 6, yy + 2, xText, theme::dim);
            offBtn = Rect{b0 - 2, yy - 2, bx - b0 + 4, 22};
        }
        if (askOff) drawTextAligned(c, FONT_XS, x, yy - 13, w - 14, Align::Right, "Turn the lessons off for this game?", theme::gold);
        hits::addButton(Rect{x, y, w, h}, reading ? Btn::B : Btn::A);
        if (offBtn.w > 0) hits::addButton(offBtn, askOff ? Btn::B : Btn::X);
        if (whyBtn.w > 0 && !askOff) hits::addButton(whyBtn, Btn::R1);
    }
    // the card over the game: the lit part ringed, the rest dimmed, the card where it hides the least of the lit part
    void drawLesson(Canvas& c, const Game& g, uint32_t now) {
        if (lesson_ <= 0) return;
        const tutorial::Lesson& L = tutorial::lesson(lesson_);
        const Rect ring = lessonRing(g, L.ring);
        const int sw = W(), sh = hintY();  // (the hint bar stays bright: it names the card's buttons)
        const int dimA = 120;
        if (ring.w > 0) {  // everything but the ring
            const int x0 = std::max(0, ring.x), y0 = std::max(0, ring.y), x1 = std::min(sw, ring.x + ring.w), y1 = std::min(sh, ring.y + ring.h);
            c.fillRect(0, 0, sw, y0, rgb(4, 6, 14), dimA);
            c.fillRect(0, y1, sw, sh - y1, rgb(4, 6, 14), dimA);
            c.fillRect(0, y0, x0, y1 - y0, rgb(4, 6, 14), dimA);
            c.fillRect(x1, y0, sw - x1, y1 - y0, rgb(4, 6, 14), dimA);
            const float pulse = 0.5f + 0.5f * std::sin(float(now % 1600U) / 1600.f * 6.2831853f);
            const bool hex = L.ring == tutorial::Ring::Home || L.ring == tutorial::Ring::Target || L.ring == tutorial::Ring::Mecatol;
            if (hex) {  // a gold hex around the system (flat-topped, as the map's)
                const float cx = float(ring.x) + float(ring.w) / 2.f, cy = float(ring.y) + float(ring.h) / 2.f, s = float(ring.w) / 2.f - 2.f;
                for (int k = 0; k < 6; ++k) {
                    const float a0 = 1.0471976f * float(k), a1 = 1.0471976f * float(k + 1);
                    c.line(cx + s * std::cos(a0), cy + s * std::sin(a0), cx + s * std::cos(a1), cy + s * std::sin(a1), theme::gold, 3.f, int(170.f + 85.f * pulse));
                    c.line(cx + (s + 4.f) * std::cos(a0), cy + (s + 4.f) * std::sin(a0), cx + (s + 4.f) * std::cos(a1), cy + (s + 4.f) * std::sin(a1),
                           theme::goldDim, 1.f, int(90.f + 90.f * pulse));
                }
            } else {
                c.frameRoundRect(ring.x - 1, ring.y - 1, ring.w + 2, ring.h + 2, 6, theme::gold, 2, int(170.f + 85.f * pulse));
                c.frameRoundRect(ring.x - 4, ring.y - 4, ring.w + 8, ring.h + 8, 8, theme::goldDim, 1, int(80.f + 90.f * pulse));
            }
        } else {
            c.fillRect(0, 0, sw, sh, rgb(4, 6, 14), 70);
        }
        // the card: at the foot (over the feed), above the feed or under the top bar; in the middle, on the right or on the left -
        // wherever it covers the least of the ring (of the question panel, its upper part: the title and the rows the lesson is about)
        const int w = std::min(372, sw - 24);
        const int h = lessonCardHeight(lesson_, w);
        const int top = topH() + 8;
        const int ys[3] = {std::max(top, hintY() - h - 6), std::max(top, hintY() - 70 - h), top};
        const int xs[3] = {(sw - w) / 2, std::max(8, sw - w - 8), 12};
        Rect keep = ring;
        if (L.ring == tutorial::Ring::Panel && keep.w > 0) keep.h = keep.h * 3 / 5;
        int bx = xs[0], by = ys[0], bestCover = 1 << 30;
        for (int yi = 0; yi < 3; ++yi)
            for (int xi = 0; xi < 3; ++xi) {
                const int cx = xs[xi], cy = ys[yi];
                int cover = 0;
                if (keep.w > 0) {
                    const int ox = std::max(0, std::min(cx + w, keep.x + keep.w) - std::max(cx, keep.x));
                    const int oy = std::max(0, std::min(cy + h, keep.y + keep.h) - std::max(cy, keep.y));
                    cover = ox * oy;
                }
                cover = cover * 4 + xi * 50 + yi * 10;  // (ties: the middle, then low)
                if (cover < bestCover) bestCover = cover, bx = cx, by = cy;
            }
        const uint32_t age = now - lessonAt_;
        const int rise = age < 180U ? int((180U - age) / 12U) : 0;  // (it slides up a little as it opens)
        drawLessonCard(c, lesson_, bx, by + rise, w, false, now);
    }
    int lessonsMet() const {  // the last lesson met (0 none)
        int last = 0;
        for (int k = 1; k <= tutorial::kLessons; ++k)
            if (lessonSeen(k)) last = k;
        return last;
    }
    // (the PC interface, board Tutorial) the lessons in two columns, the chosen one's words beside them
    void drawLessonsPc(Canvas& c) {
        int met = 0;
        for (int k = 1; k <= tutorial::kLessons; ++k) met += lessonSeen(k) ? 1 : 0;
        const Rect in = holo::page(c, "Lessons", std::to_string(met) + " of " + std::to_string(tutorial::kLessons) + " met" + (lessonsOff_ ? " \xC2\xB7 lessons are off for this game" : ""));
        const int half = tutorial::kLessons / 2, gap = 8, colW = std::min(232, (in.w * 6 / 10 - 24) / 2), rowH = std::min(28, (in.h - 20) / half), y0 = in.y + 10;
        for (int k = 0; k < tutorial::kLessons; ++k) {
            const Rect r{in.x + 10 + k / half * (colW + gap), y0 + k % half * rowH, colW, rowH - 3};
            const bool seen = lessonSeen(k + 1), sel = k == lessonsSel_;
            if (sel) holo::row(c, r);
            const int ty = r.y + (r.h - FONT_SM.lineHeight) / 2;
            drawTextAligned(c, FONT_SMB, r.x + 4, ty, 20, Align::Right, std::to_string(k + 1), seen ? holo::tintText() : theme::faint);
            drawText(c, FONT_SM, r.x + 34, ty, fitText(FONT_SM, tutorial::lesson(k + 1).title, r.w - 40), seen ? theme::text : theme::faint);
            hits::add(r, [this, k]() { lessonsSel_ = k; });
        }
        const int n = lessonsSel_ + 1, x = in.x + 10 + 2 * colW + gap + 16, w = in.x + in.w - 14 - x;
        c.vline(x - 9, in.y + 10, in.y + in.h - 10, theme::border);
        const tutorial::Lesson& L = tutorial::lesson(n);
        int y = in.y + 14;
        holo::label(c, x, y, "Lesson " + std::to_string(n) + (n <= 16 ? " \xC2\xB7 the basics" : n <= 21 ? " \xC2\xB7 dealing and fighting" : " \xC2\xB7 politics"), true);
        y += 18;
        for (const std::string& l : wrapText(FONT_MDB, L.title, w)) drawText(c, FONT_MDB, x, y, l, holo::trim()), y += 19;
        y += 4;
        const bool seen = lessonSeen(n);
        for (const std::string& l : wrapText(FONT_SM, seen ? keyText(L.text) : std::string("Still to come. It comes up when: ") + L.when, w)) {
            drawText(c, FONT_SM, x, y, l, seen ? theme::text : theme::dim);
            y += 17;
        }
        const char* rule = seen ? tutorial::lessonRule(n) : nullptr;
        if (rule) {
            const Rect b{x, y + 10, std::min(w, 250), 28};
            holo::button(c, b, fitText(FONT_SM, "Why? " + rulesref::label(rulesref::find(rule)), b.w - holo::keyWidth("A") - 24), "A", holo::Btn_::On);
            if (!restartAsk_) hits::addButton(b, Btn::A);
        }
        const bool stack = w < 270;  // (4:3: one over the other)
        const Rect off{x, in.y + in.h - (stack ? 74 : 40), stack ? w : (w - 8) / 2, 28}, again{stack ? x : off.x + off.w + 8, in.y + in.h - 40, stack ? w : w - 8 - off.w, 28};
        const bool can = session_->engine().roundStart(session_->game().round) >= 0;
        holo::button(c, off, lessonsOff_ ? "Lessons on" : "Lessons off", "X");
        holo::button(c, again, "Restart round", "START", can ? holo::Btn_::Plain : holo::Btn_::Off);
        if (restartAsk_) {
            const int bw = 400, bh = 124;
            c.fillRect(0, 24, c.width(), 428, rgb(4, 6, 14), 150);
            hits::addBlock(Rect{0, 0, c.width(), 480});
            const Rect q{(c.width() - bw) / 2, 170, bw, bh};
            const Rect qi = holo::window(c, q, "Restart round " + std::to_string(int(session_->game().round)) + "?", "", holo::trim());
            drawTextAligned(c, FONT_SM, qi.x, qi.y + 12, qi.w, Align::Center, "Every move since the round began is undone,", theme::text);
            drawTextAligned(c, FONT_SM, qi.x, qi.y + 29, qi.w, Align::Center, "yours and the others'.", theme::text);
            const Rect no{q.x + 14, q.y + q.h - 38, 120, 28}, yes{no.x + no.w + 8, no.y, bw - 36 - no.w, 28};
            holo::button(c, no, "No", "B");
            holo::button(c, yes, "Restart the round", "A", holo::Btn_::Primary, true);
            hits::addButton(no, Btn::B);
            hits::addButton(yes, Btn::A);
        } else {
            hits::addButton(off, Btn::X);
            if (can) hits::addButton(again, Btn::Start);
        }
    }
    // MENU > Lessons (laid out for 640 x 480, centred): two columns of 12, the ones still to come greyed out
    void drawLessonsOverlay(Canvas& c) {
        const uint32_t now = lastNow_;
        c.fillRect(0, 0, 640, 480, rgb(4, 6, 14), 150);
        const Rect r{20, 30, 600, 414};
        drawPanel(c, r, theme::panel, theme::gold, 10);
        hits::addBlock(r);
        drawTextAligned(c, FONT_LG, r.x, r.y + 8, r.w, Align::Center, "Lessons", theme::gold);
        int met = 0;
        for (int k = 1; k <= tutorial::kLessons; ++k) met += lessonSeen(k) ? 1 : 0;
        char sub[96];
        std::snprintf(sub, sizeof sub, "%d of %d met%s", met, tutorial::kLessons, lessonsOff_ ? " \xC2\xB7 lessons are off for this game" : "");
        drawTextAligned(c, FONT_XS, r.x, r.y + 34, r.w, Align::Center, sub, lessonsOff_ ? theme::gold : theme::dim);
        const int half = tutorial::kLessons / 2, rowH = 24, colW = 280, y0 = r.y + 54;
        for (int k = 0; k < tutorial::kLessons; ++k) {
            const int col = k / half, row = k % half;
            const Rect rr{r.x + 14 + col * (colW + 12), y0 + row * rowH, colW, rowH - 2};
            const bool seen = lessonSeen(k + 1), sel = k == lessonsSel_;
            if (sel) c.fillRoundRect(rr.x, rr.y, rr.w, rr.h, 5, theme::panelHi, 255);
            if (sel) c.frameRoundRect(rr.x, rr.y, rr.w, rr.h, 5, theme::gold, 1, 220);
            char num[8];
            std::snprintf(num, sizeof num, "%d", k + 1);
            drawTextAligned(c, FONT_SMB, rr.x + 2, rr.y + 4, 24, Align::Right, num, seen ? theme::cyan : theme::faint);
            drawText(c, FONT_SM, rr.x + 34, rr.y + 4, fitText(FONT_SM, tutorial::lesson(k + 1).title, rr.w - 40), seen ? theme::text : theme::faint);
            hits::add(rr, [this, k]() { lessonsSel_ = k; });
        }
        // the chosen one: what it says (met) or when it comes (still to come)
        const tutorial::Lesson& L = tutorial::lesson(lessonsSel_ + 1);
        const int fy = y0 + half * rowH + 6;
        c.fillRect(r.x + 14, fy - 3, r.w - 28, 1, theme::faint, 160);
        if (lessonSeen(lessonsSel_ + 1)) {
            const std::vector<std::string> lines = wrapText(FONT_XS, keyText(L.text), r.w - 28);
            int yy = fy + 2;
            for (size_t i = 0; i < lines.size() && i < 3; ++i, yy += FONT_XS.lineHeight) drawText(c, FONT_XS, r.x + 14, yy, lines[i], theme::dim);
        } else {
            drawText(c, FONT_XS, r.x + 14, fy + 2, std::string("Still to come. It comes up when: ") + L.when, theme::faint);
        }
        if (lessonRead_ > 0) {  // reading one again: the card itself, over the list
            c.fillRect(0, 0, 640, 480, rgb(4, 6, 14), 140);
            c.fillRect(0, 452, 640, 28, rgb(5, 8, 16), 255);
            const int w = 372, h = lessonCardHeight(lessonRead_, w);
            drawLessonCard(c, lessonRead_, (640 - w) / 2, std::max(40, (452 - h) / 2), w, true, now);
            if (tutorial::lessonRule(lessonRead_)) drawHintBar(c, {{"R1", "Why?"}, {"B", "Back"}});  // (0.91.49)
            else drawHintBar(c, {{"B", "Back"}});
            return;
        }
        if (restartAsk_) {  // (0.91.47)
            const Rect q{120, 170, 400, 110};
            drawPanel(c, q, theme::panel, theme::gold, 10, 252);
            hits::addBlock(q);
            char buf[64];
            std::snprintf(buf, sizeof buf, "Restart round %d?", int(session_->game().round));
            drawTextAligned(c, FONT_MDB, q.x, q.y + 14, q.w, Align::Center, buf, theme::gold);
            drawTextAligned(c, FONT_SM, q.x, q.y + 42, q.w, Align::Center, "Every move since the round began is undone,", theme::text);
            drawTextAligned(c, FONT_SM, q.x, q.y + 58, q.w, Align::Center, "yours and the others'.", theme::text);
            c.fillRect(0, 452, 640, 28, rgb(5, 8, 16), 255);
            drawHintBar(c, {{"A", "Restart the round"}, {"B", "No"}});
            return;
        }
        drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Read again"}, {"X", lessonsOff_ ? "Lessons on" : "Lessons off"},
                        {"START", "Restart round"}, {"B", "Back"}});
    }

    // ------------------------------------------------------------- (0.91.47) the tutorial's guardrails
    // (the doc's "Keeping the player on the path") Guided steps: the first time you pick strategy cards, activate a system, move,
    // land and produce, the tutorial sets one clear goal (a panel above the bar) and the answer must meet it - a confirm that
    // doesn't says why and the screen stays as it was; Y (Show me) does the step for you. Firm the first time each thing happens,
    // only the usual suggestions after that (settings "tutorial_guided", a bit each). A goal that can't be met right now (the
    // ships aren't there) isn't set - the step waits for a time it can be. Mistake checks: before a choice that would hurt a
    // beginner, a short card says why; A goes back, X does it anyway. The hand-over card at the start of round 4.
    enum Guided { kGStrategy1 = 0, kGActivate, kGMove, kGLand, kGProduce, kGStrategy2, kGuidedKinds };
    bool guidedDone(int k) const { return (guidedDone_ >> k) & 1U; }
    void markGuided(App& app, int k) {
        guidedDone_ |= 1U << k;
        app.settings().setInt("tutorial_guided", int(guidedDone_));
        app.settings().save();
    }
    static int arriving(const Answer& a, UnitType t) {  // a move answer's units of this type
        int n = 0;
        for (size_t i = 0; i + 3 < a.data.size(); i += 4)
            if (a.data[i + 2] == int(t)) n += a.data[i + 3];
        return n;
    }
    std::string sysLabel(const Game& g, int sys) const {
        std::string s;
        for (size_t i = 0; i < g.systems[size_t(sys)].planets.size(); ++i)
            s += (i == 0 ? "" : i + 1 == g.systems[size_t(sys)].planets.size() ? " and " : ", ") +
                 std::string(kPlanets[g.planets[size_t(g.systems[size_t(sys)].planets[i])].def].name);
        return s.empty() ? std::string(kSystems[g.systems[size_t(sys)].def].name) : s;
    }
    // the goal for this question, if it is a first-time step and the goal can be met now (guidedKind_ = -1: none)
    void setGuided(const Game& g, const Decision& d) {
        guidedKind_ = -1;
        guidedText_.clear();
        guidedAnswer_ = Answer();
        if (!tutorial_ || lessonsOff_) return;
        const int me = session_->seat();
        if (me < 0 || d.player != me) return;
        auto ok = [&](const Answer& a) { return !d.validate || d.validate(a).empty(); };
        auto opt = [&](int id) {
            for (const Option& o : d.options)
                if (o.id == id && o.enabled) return true;
            return false;
        };
        int kind = -1;
        Answer a;
        std::string text;
        switch (d.tag) {
            case Tag::StrategyPick: {
                const bool second = !g.players[size_t(me)].cards.empty();
                kind = second ? kGStrategy2 : kGStrategy1;
                // Leadership first (you go first, and command tokens), Technology second (a new technology this round)
                static const int kWant[2][3] = {{0, 6, 7}, {6, 0, 7}};
                for (int c : kWant[second ? 1 : 0])
                    if (opt(c)) {
                        a.picks = {c};
                        text = c == 0 ? "Pick Leadership: you go first this round, and it gains you command tokens."
                             : c == 6 ? "Pick Technology: you research a new technology this round."
                                      : "Pick Imperial: it scores an objective at once, and draws you a secret objective.";
                        break;
                    }
                break;
            }
            case Tag::Activate: {
                const int t = lessonTarget(g);
                if (t >= 0 && opt(t)) {
                    kind = kGActivate;
                    a.picks = {t};
                    text = "Activate " + sysLabel(g, t) + ", ringed in gold next to your home.";
                }
                break;
            }
            case Tag::Movement: {
                const int home = g.players[size_t(me)].homeSystem;
                if (home < 0 || d.system < 0 || d.system == home || g.systems[size_t(home)].space[size_t(me)].count(UnitType::Carrier) < 1) break;
                int open = 0;
                for (int16_t pl : g.systems[size_t(d.system)].planets) open += g.planets[size_t(pl)].owner < 0 ? 1 : 0;
                const int want = std::max(1, std::min(2, open));
                a.data = {home, -1, int(UnitType::Carrier), 1};
                int need = want;
                for (int16_t pl : g.systems[size_t(home)].planets) {
                    const int n = std::min(need, int(g.planets[size_t(pl)].units[size_t(me)].count(UnitType::Infantry)));
                    if (n > 0) a.data.insert(a.data.end(), {home, int(pl), int(UnitType::Infantry), n}), need -= n;
                }
                if (need > 0) break;
                kind = kGMove;
                guidedWant_ = want;
                text = "Move a carrier with " + std::to_string(want) + (want == 1 ? " infantry" : " infantry") + " aboard from " +
                       sysLabel(g, home) + " into " + sysLabel(g, d.system) + ".";
                break;
            }
            case Tag::LandForces: {
                if (d.system < 0) break;
                int inf = g.systems[size_t(d.system)].space[size_t(me)].count(UnitType::Infantry);
                std::string names;
                int n = 0;
                for (int16_t pl : g.systems[size_t(d.system)].planets) {
                    if (inf <= 0 || g.planets[size_t(pl)].owner >= 0 || (g.systems[size_t(d.system)].custodians && !g.custodiansRemoved)) continue;
                    a.data.insert(a.data.end(), {int(pl), int(UnitType::Infantry), 1});
                    names += std::string(n ? " and one on " : "") + kPlanets[g.planets[size_t(pl)].def].name;
                    --inf, ++n;
                }
                if (n == 0) break;
                kind = kGLand;
                guidedWant_ = n;
                text = "Land one infantry on " + names + ".";
                break;
            }
            case Tag::Production: {
                if (d.kind != DecisionKind::Produce) break;
                Rng rng(uint64_t(session_->engine().answerCount()) * 31u + 7u);
                a = aiAnswer(g, d, rng);
                int units = 0;
                for (int t = 0; t < kUnitTypes && t < int(a.data.size()); ++t) units += a.data[size_t(t)];
                if (units <= 0) break;
                kind = kGProduce;
                text = "Build at least one unit: infantry to take more planets, or a ship for your fleet.";
                break;
            }
            default: break;
        }
        if (kind < 0 || guidedDone(kind) || text.empty() || !ok(a)) return;
        guidedKind_ = kind;
        guidedText_ = text;
        guidedAnswer_ = a;
    }
    bool guidedMet(const Game& g, const Decision& d, const Answer& a) const {
        switch (guidedKind_) {
            case kGStrategy1: case kGStrategy2: case kGActivate:
                return !a.picks.empty() && !guidedAnswer_.picks.empty() && a.picks[0] == guidedAnswer_.picks[0];
            case kGMove: return arriving(a, UnitType::Carrier) >= 1 && arriving(a, UnitType::Infantry) >= guidedWant_;
            case kGLand: {
                int covered = 0;
                for (int16_t pl : g.systems[size_t(d.system)].planets) {
                    if (g.planets[size_t(pl)].owner >= 0) continue;
                    for (size_t i = 0; i + 2 < a.data.size(); i += 3)
                        if (a.data[i] == pl && a.data[i + 2] > 0) {
                            ++covered;
                            break;
                        }
                }
                return covered >= guidedWant_;
            }
            case kGProduce: {
                int units = 0;
                for (int t = 0; t < kUnitTypes && t < int(a.data.size()); ++t) units += a.data[size_t(t)];
                return units >= 1;
            }
            default: return true;
        }
    }
    // the person's answer, through the tutorial's checks: 0 = the goal isn't met (the screen says why), 1 = a mistake card asks
    // first, 2 = given, -1 = the rules refused it (the screen says why)
    int submitChecked(App& app, const Answer& a, uint32_t now) {
        const Game& g = session_->game();
        const Decision& dq = session_->engine().decision();
        if (guidedKind_ >= 0 && !guidedMet(g, dq, a)) {  // the goal first, the first time
            if (ui_) ui_->setError(pcHud() ? "Not yet - see the goal (" + keyLabel("Y") + ": Show me)." : keyText("Not yet - the goal is in the gold panel (Y: Show me)."));
            audio::play(audio::Sfx::Back);
            return 0;
        }
        if (const std::string m = mistakeIn(g, dq, a); !m.empty()) {  // a beginner's mistake: ask first
            mistakeOpen_ = true;
            mistakeText_ = m;
            mistakeAnswer_ = a;
            mistakeGuided_ = guidedKind_;
            audio::play(audio::Sfx::Toggle);
            return 1;
        }
        std::string err;
        if (!session_->submit(a, &err, now)) {
            if (ui_) ui_->setError(err);
            return -1;
        }
        if (guidedKind_ >= 0) markGuided(app, guidedKind_);
        guidedKind_ = -1;
        ui_.reset();
        return 2;
    }
    // a beginner's mistake in this answer? (empty: none)
    std::string mistakeIn(const Game& g, const Decision& d, const Answer& a) const {
        if (!tutorial_) return {};
        const int me = session_->seat();
        if (me < 0 || d.player != me) return {};
        if (d.kind == DecisionKind::Move && d.tag == Tag::Movement) {  // leaving home without a ship
            const int home = g.players[size_t(me)].homeSystem;
            if (home >= 0 && d.system != home) {
                const Force& f = g.systems[size_t(home)].space[size_t(me)];
                int leaving = 0;
                for (size_t i = 0; i + 3 < a.data.size(); i += 4)
                    if (a.data[i] == home && a.data[i + 1] < 0 && isShip(UnitType(a.data[i + 2])) && a.data[i + 2] != int(UnitType::Fighter))
                        leaving += a.data[i + 3];
                if (f.nonFighterShips() > 0 && leaving >= f.nonFighterShips())
                    return "Every ship would leave your home system, with nothing to guard it. Nobody attacks you before round 4 here, "
                           "but in a real game an empty home invites trouble.";
            }
        }
        if (d.tag == Tag::ActionChoice && !a.picks.empty() && a.picks[0] == 99) {  // passing with an objective to score now
            for (int16_t o : g.publicObjectives)
                if (kObjectives[o].phase == ObjPhase::Action && meetsObjective(g, me, o) &&
                    std::find(g.players[size_t(me)].scored.begin(), g.players[size_t(me)].scored.end(), o) == g.players[size_t(me)].scored.end())
                    return std::string("You meet ") + kObjectives[o].name + keyText(", which is scored in the action phase - score it before you "
                                   "pass (MENU > Objectives).");
            for (int16_t o : g.players[size_t(me)].secrets)
                if (kObjectives[o].phase == ObjPhase::Action && meetsObjective(g, me, o))
                    return std::string("You meet your secret objective ") + kObjectives[o].name + ", scored in the action phase - "
                           "score it before you pass.";
        }
        if (d.kind == DecisionKind::Produce && a.data.size() >= size_t(kUnitTypes)) {  // all of it on fighters
            int fighters = 0, other = 0;
            for (int t = 0; t < kUnitTypes; ++t) (t == int(UnitType::Fighter) ? fighters : other) += a.data[size_t(t)];
            if (fighters >= 4 && other == 0)
                return "Only fighters: they can't take planets, and they need carriers to go anywhere. Infantry or a ship would "
                       "do more for you now.";
        }
        return {};
    }
    // the mistake card and the hand-over card take the buttons while open; true = this frame's input was theirs
    bool guardUpdate(App& app, const Input& in, uint32_t now) {
        if (!tutorial_) return false;
        if (mistakeOpen_) {
            if (in.pressed(Btn::A) || in.pressed(Btn::B)) {  // back to the screen as it was
                mistakeOpen_ = false;
                audio::play(audio::Sfx::Back);
            } else if (in.pressed(Btn::X)) {  // do it anyway
                mistakeOpen_ = false;
                std::string err;
                if (session_->submit(mistakeAnswer_, &err, now)) {
                    if (mistakeGuided_ >= 0) markGuided(app, mistakeGuided_);
                    ui_.reset();
                } else if (ui_) {
                    ui_->setError(err);
                }
                audio::play(audio::Sfx::Confirm);
            }
            return true;
        }
        if (handoverOpen_) {
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {  // keep playing
                handoverOpen_ = false;
                audio::play(audio::Sfx::Confirm);
                toast(keyText("The game goes on to 10 points. MENU > Lessons has every lesson."), now, theme::cyan);
            } else if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {  // back to the menu: saved in its own slot
                handoverOpen_ = false;
                session_->save();
                audio::play(audio::Sfx::Back);
                app.pop();
            }
            return true;
        }
        if (handoverDue_ && lesson_ == 0 && lessonQueue_.empty() && session_->passTo() < 0 && !session_->presenting(now)) {
            handoverDue_ = false;
            handoverOpen_ = true;
            app.settings().setInt("tutorial_handover", 1);
            app.settings().save();
            return true;
        }
        return false;
    }
    // (the PC interface) a question over the whole screen: a gold line in the place of its caption, so nothing of it is covered (the
    // box used to lie over the "Take" button); otherwise a window above the bar, right
    void drawGoalPc(Canvas& c, const Game& g) {
        const int why = session_->humanToAnswer() ? rulesref::contextTopic(g, session_->engine().decision()) : -1;
        const std::string show = "Show me";
        const int showW = holo::buttonWidth(show, "Y"), whyW = why >= 0 ? holo::buttonWidth("Why?", "") : 0;
        auto buttons = [&](int right, int y, int h) {  // Show me, Why?: right-aligned
            const Rect s{right - showW, y, showW, h};
            holo::button(c, s, show, "Y", holo::Btn_::On);
            hits::addButton(s, Btn::Y);
            if (why >= 0) {
                const Rect q{s.x - whyW - 6, y, whyW, h};
                holo::button(c, q, "Why?", "");
                hits::addAction(q, [this, why]() { whyClick_ = why; });
            }
        };
        if (ui_ && !peek_ && (ui_->fullScreen() || ui_->centred())) {
            const int w = std::min(W() - 12, 1056), x = (W() - w) / 2, y = topH() + 3, h = 27;
            c.fillRect(x, y, w, h, rgb(9, 15, 24), 252);
            c.fillRect(x, y, w, h, holo::trim(), 26);
            c.frameRect(x, y, w, h, holo::trim(), 1);
            const int lw = holo::label(c, x + 10, y + 9, "Goal"), right = x + w - 6 - showW - (why >= 0 ? whyW + 6 : 0);
            drawText(c, FONT_SM, x + 20 + lw, y + 6, fitText(FONT_SM, guidedText_, right - x - 30 - lw), theme::text);
            buttons(x + w - 4, y + 3, h - 6);
            return;
        }
        const int w = std::min(320, W() - 24);
        const std::vector<std::string> lines = wrapText(FONT_SM, guidedText_, w - 24);
        const int h = holo::kCapH + 8 + int(lines.size()) * 16 + 8 + 24 + 8, x = W() - w - 6, y = hintY() - h - 8;
        const Rect in = holo::window(c, Rect{x, y, w, h}, "Goal", "your first time", holo::trim());
        int yy = in.y + 8;
        for (const std::string& l : lines) drawText(c, FONT_SM, x + 12, yy, l, theme::text), yy += 16;
        buttons(x + w - 10, yy + 8, 24);
    }
    void drawGoal(Canvas& c, const Game& g, uint32_t now) {  // the guided step's goal, above the bar (right of the question panel)
        if (guidedKind_ < 0 || guidedText_.empty() || lesson_ > 0 || mistakeOpen_ || handoverOpen_) return;
        if (guidedKind_ == kGActivate) {  // the system to activate, ringed in gold on the map
            const Rect r = lessonRing(g, tutorial::Ring::Target);
            if (r.w > 0) {
                const float pulse = 0.5f + 0.5f * std::sin(float(now % 1600U) / 1600.f * 6.2831853f);
                const float cx = float(r.x) + float(r.w) / 2.f, cy = float(r.y) + float(r.h) / 2.f, s = float(r.w) / 2.f - 2.f;
                for (int k = 0; k < 6; ++k) {
                    const float a0 = 1.0471976f * float(k), a1 = 1.0471976f * float(k + 1);
                    c.line(cx + s * std::cos(a0), cy + s * std::sin(a0), cx + s * std::cos(a1), cy + s * std::sin(a1), theme::gold, 3.f,
                           int(150.f + 100.f * pulse));
                }
            }
        }
        if (pcHud()) return drawGoalPc(c, g);
        const int w = std::min(300, W() - 24);
        const std::vector<std::string> lines = wrapText(FONT_SM, guidedText_, w - 20);
        const int why = session_->humanToAnswer() ? rulesref::contextTopic(g, session_->engine().decision()) : -1;  // (0.91.49)
        const int h = 26 + int(lines.size()) * FONT_SM.lineHeight + 22 + (why >= 0 ? 15 : 0);
        const int x = W() - w - 10, y = hintY() - h - 8;
        drawPanel(c, Rect{x, y, w, h}, rgb(14, 18, 34), theme::gold, 8, 245);
        drawText(c, FONT_XS, x + 10, y + 8, "GOAL", theme::gold);
        drawTextAligned(c, FONT_XS, x, y + 8, w - 10, Align::Right, "Your first time: the tutorial guides you", theme::faint);
        int yy = y + 22;
        for (const std::string& l : lines) {
            drawText(c, FONT_SM, x + 10, yy, l, theme::text);
            yy += FONT_SM.lineHeight;
        }
        const int bw = drawButtonBadge(c, x + 10, yy + 2, "Y");
        drawText(c, FONT_XS, x + 16 + bw, yy + 5, "Show me: the tutorial does it for you", theme::dim);
        hits::addButton(Rect{x + 6, yy, w - 12, 20}, Btn::Y);
        if (why >= 0) {  // (0.91.49) the rule behind it: MENU > Rules Reference opens there (or a click here)
            yy += 21;
            const int tw = drawText(c, FONT_XS, x + 10, yy, "Why?", theme::cyan);
            drawText(c, FONT_XS, x + 16 + tw, yy, fitText(FONT_XS, rulesref::label(why) + keyText(" \xC2\xB7 MENU > Rules Reference"), w - 30 - tw),
                     theme::faint);
            hits::addAction(Rect{x + 6, yy - 2, w - 12, 15}, [this, why]() { whyClick_ = why; });
        }
    }
    // a small modal card (the mistake check, the hand-over), centred
    void drawGuardCard(Canvas& c, const char* head, const char* title, const std::string& text, const char* aKey, const char* aText,
                       const char* bKey, const char* bText) {
        c.fillRect(0, 0, W(), hintY(), rgb(4, 6, 14), 120);
        const int w = std::min(400, W() - 24);
        const std::vector<std::string> lines = wrapText(FONT_SM, keyText(text), w - 28);
        const int h = 14 + 12 + 20 + int(lines.size()) * FONT_SM.lineHeight + 12 + 22 + 12;
        const int x = (W() - w) / 2, y = std::max(topH() + 8, (hintY() - h) / 2);
        drawPanel(c, Rect{x, y, w, h}, rgb(14, 18, 34), theme::gold, 8, 248);
        int yy = y + 12;
        drawText(c, FONT_XS, x + 14, yy, head, theme::cyan);
        yy += 12;
        drawText(c, FONT_MDB, x + 14, yy, title, theme::gold);
        yy += 20;
        for (const std::string& l : lines) {
            drawText(c, FONT_SM, x + 14, yy, l, theme::text);
            yy += FONT_SM.lineHeight;
        }
        yy += 12;
        int bx = x + 14;
        int bw = drawButtonBadge(c, bx, yy, aKey, true);
        const int a0 = bx;
        bx += bw + 6 + drawText(c, FONT_SM, bx + bw + 6, yy + 2, aText, theme::text) + 18;
        hits::addButton(Rect{a0 - 2, yy - 2, bx - a0 - 14, 22}, aKey[0] == 'X' ? Btn::X : Btn::A);
        const int b0 = bx;
        bw = drawButtonBadge(c, bx, yy, bKey);
        bx += bw + 6 + drawText(c, FONT_SM, bx + bw + 6, yy + 2, bText, theme::dim);
        hits::addButton(Rect{b0 - 2, yy - 2, bx - b0 + 4, 22}, bKey[0] == 'X' ? Btn::X : Btn::B);
    }
    void drawGuards(Canvas& c) {
        if (mistakeOpen_)
            drawGuardCard(c, "BEFORE YOU DO THAT", "Are you sure?", mistakeText_, "A", "Go back", "X", "Do it anyway");
        else if (handoverOpen_)
            drawGuardCard(c, "THE TUTORIAL IS DONE", "You know how to play",
                          "Strategy cards, moving, building, fighting, scoring and voting: that's the whole game. The rest is "
                          "choices. Keep playing to 10 points, or stop here - your tutorial game stays saved in its own slot.",
                          "A", "Keep playing", "B", "Back to the menu");
    }

    // ------------------------------------------------------------- (0.91.37) the recap and the summary
    // "While you were away" (owner: "make sure the summary recaps only pertain to single player games, like twilight's fall,
    // career, and casual"): one person at the table playing offline - not hot-seat, not watching, not online
    bool recapAvailable() const {
        if (!session_ || session_->online() || session_->human() < 0) return false;
        int people = 0;
        for (int q = 0; q < session_->game().numPlayers; ++q) people += session_->isHumanSeat(q) ? 1 : 0;
        return people == 1;
    }
    // the end-of-game summary: every offline game (hot-seat and watched ones too)
    bool summaryAvailable() const { return session_ && !session_->online(); }
    // asked: from the game menu (shown even when nothing concerns you); not asked: by itself at your turn, as the setting says
    bool openRecap(bool asked) {
        const Game& g = session_->game();
        recap_ = recap::build(g, session_->engine().chronicle(), session_->human());
        const bool wanted = recapOnContinue_ || recapMode_ == 3 || (recapMode_ == 2 && recap_.concernsYou);  // (0.91.47)
        if (!asked && (recap_.empty() || !wanted)) return false;
        recapRows_ = recap::rows(g, recap_, 500);
        recapScroll_ = 0;
        recapShown_ = 0;
        overlay_ = Overlay::Recap;
        fromMenu_ = false;
        return true;
    }
    void startReplay(uint32_t now) {
        overlay_ = Overlay::Replay;
        replayGo(0, now);
    }
    // the replay's stop k: the camera goes there, the fleets fly in, the system flashes; the next a moment later
    void replayGo(int k, uint32_t now) {
        const Game& g = session_->game();
        if (k < 0 || k >= int(recap_.steps.size())) {
            endReplay();
            overlay_ = Overlay::None;  // (0.91.75: on with the game - back to the recap, A started it again: the turn never came)
            return;
        }
        if (replayStep_ < 0) replayFreeCam_ = map_.freeCamera();
        replayStep_ = k;
        const recap::Step& st = recap_.steps[size_t(k)];
        const ti::Chronicle& ch = session_->engine().chronicle();
        uint32_t ms = 1300;
        if (st.system >= 0 && st.system < int(g.systems.size())) map_.lookAt(g, st.system);
        for (int f = 0; f < st.flights && st.flight >= 0 && st.flight + f < int(ch.flights.size()); ++f) {
            const Event::Flight& fl = ch.flights[size_t(st.flight + f)];
            map_.fly(g, st.player >= 0 ? st.player : kNeutral, fl.from, fl.to, fl.via, fl.units, now, 1300);
            ms = 1900;
        }
        if (st.system >= 0) map_.flash(st.system, st.hostile ? rgb(255, 60, 60) : pcolor(g, st.player), now, ms, st.hostile);
        replayNext_ = now + ms;
    }
    void endReplay() {  // the camera as it was before the replay
        if (replayStep_ >= 0 && !replayFreeCam_) map_.followCursor();
        replayStep_ = -1;
    }
    void openSummary() {
        const Game& g = session_->game();
        summary_ = recap::summarize(g, session_->engine().chronicle());
        if (!session_->league().empty()) {  // a Career game: where it left you in the league
            leaguerun::Outcome o;
            if (leaguerun::peekOutcome(o)) {
                for (const leaguerun::Row& r : o.rows)
                    if (r.you) {
                        const int at = r.place + 1;  // (GitHub #47: Row::place counts from 0 - a win read "0th", a second place "1st")
                        const char* th = at == 1 ? "st" : at == 2 ? "nd" : at == 3 ? "rd" : "th";
                        summary_.career.push_back("Career: you placed " + std::to_string(at) + th + " - +" + std::to_string(r.total) +
                                                  " league points (" + std::to_string(r.placePts) + " for the place, " +
                                                  std::to_string(r.bonusPts) + " bonus)");
                    }
                if (!o.newCommanders.empty()) {
                    std::string t = "Beaten for the first time:";
                    for (size_t k = 0; k < o.newCommanders.size(); ++k) {
                        const league::RivalDef* rd = league::rival(o.newCommanders[k]);
                        t += std::string(k ? "," : "") + " " + (rd ? rd->name : o.newCommanders[k].c_str());
                    }
                    summary_.career.push_back(t + " - now in Casual games");
                } else if (!o.speaker.empty() && !o.quote.empty()) {
                    summary_.career.push_back(o.speaker + ": \"" + o.quote + "\"");
                }
            }
        }
        summaryPage_ = 0;
        overlay_ = Overlay::Summary;
    }
    recap::Recap recap_;
    std::vector<recap::Row> recapRows_;
    int recapScroll_ = 0, recapShown_ = 0, recapMode_ = 1;  // (0.91.47, setting "turn_summary") 0 never, 1 when you continue a
                                                             // game, 2 when it concerns you, 3 every turn
    bool recapOnContinue_ = false, recapContinueChecked_ = false;  // (0.91.47) a continued game's catch-up, once
    uint32_t recapDue_ = 0;                                  // when it opens by itself (after "Your turn")
    int recapAnswers_ = -1;                                  // ... if no answer has been given since then
    int replayStep_ = -1;
    uint32_t replayNext_ = 0;
    bool replayFreeCam_ = false;  // the camera was free before the replay
    recap::Summary summary_;
    int summaryPage_ = 0;
    // (0.91.45) the tutorial: its lessons (see lessonUpdate)
    bool tutorial_ = false;
    bool lessonsLoaded_ = false, lessonsOff_ = false, lessonAskOff_ = false;
    uint32_t lessonsSeen_ = 0;  // bit per lesson (n - 1)
    std::deque<int> lessonQueue_;
    int lesson_ = 0;            // the card on screen (1 .. 24), 0 none
    uint32_t lessonAt_ = 0, lessonClosedAt_ = 0;
    int lessonsSel_ = 0, lessonRead_ = 0;  // MENU > Lessons: the row, the one being read again (0 the list)
    std::unique_ptr<savesui::Panel> saves_;  // (0.92) the Saved games screen over the game
    std::unique_ptr<rulesref::Reader> rules_;  // (0.91.49) the Rules Reference over the game, the window to go back to
    Overlay rulesBack_ = Overlay::None;
    mutable int whyClick_ = -1;  // ("Why?" on the goal panel, clicked: its topic)
    Rect pointsRect_, tokensRect_;  // the top bar's victory points / command tokens (game layer units, for the gold ring)
    // (0.91.47) the guardrails: guided steps, the mistake check, the hand-over (see setGuided)
    uint32_t guidedDone_ = 0;
    int guidedKind_ = -1, guidedWant_ = 0, mistakeGuided_ = -1;
    std::string guidedText_, mistakeText_;
    Answer guidedAnswer_, mistakeAnswer_;
    bool mistakeOpen_ = false, handoverDue_ = false, handoverOpen_ = false, handoverSeen_ = false, restartAsk_ = false;
    float legacyK_ = 1.f;           // game layer units -> this frame's 480-unit canvas

    // ------------------------------------------------------------- state
    int objCol_ = 0, objRow_ = 0;  // objectives board cursor
    bool leagueRecorded_ = false;  // (0.80.0) this league game's result is in the league
    std::vector<std::string> leagueNames_;  // the rival commanders at the seats (Career games; 0.80.11: Casual games too)
    bool othersView_ = false;      // 0.43.0: the secrets block shows the others' scored secrets (Y)
    int objPage_ = 0;
    struct Banner {
        std::string title, sub;
        uint32_t color = 0, start = 0, until = 0;
        bool big = false;
        int faction = -1;  // turn banners: the faction's label (owner's art) slides in / out
        int slide = 0;     // 1 slides in (turn begins), 2 slides out (turn ends / passes)
        uint32_t labelColour = 0;
        std::string caption;
    };
    struct CardBanner {
        int kind = 0;  // 0 strategy card, 1 command token, 2 technology, 3 action card, 4 exploration, 5 relic, 6 leader, 7 faction ability, 8 agenda, 9 deal
                       // (... 21 a promise broken to or by a person: the betrayal codec, 0.57.0)
        int card = -1, player = -1, other = -1;
        std::string title, sub, text;
        uint32_t start = 0, until = 0;
        // 0.57.0: what the speaking faction says (deal banners: the comms strip; betrayals: the two-line exchange)
        int speaker = -1;
        std::string line, reply;
        uint32_t seed = 0;
        bool laid = false;
        bool said1 = false, said2 = false;  // (0.70.0) the speakers' voices have started
        speech::Speech sp, sp2;
    };
    struct Roll {
        int player = -1;
        std::string label;
        std::vector<int8_t> dice, need;
        int hits = 0;
        uint32_t time = 0;
    };
    struct Combat {
        bool open = false, space = true, fireOnly = false, ended = false;
        int sys = -1, planet = -1, pa = -1, pb = -1, winner = -1;
        Force a, b;
        std::vector<Roll> rolls;
        std::vector<tileview::CombatShow::Loss> losses;  // for the explosions on the tile
        std::string title, where, result, lastLoss;
        uint32_t closeAt = 0;
    };

    std::unique_ptr<GameSession> session_;
    MapView map_;
    std::unique_ptr<DecisionUI> ui_;
    std::unique_ptr<InfoScreen> info_;
    int uiId_ = -1;
    Overlay overlay_ = Overlay::None;
    bool peek_ = false;
    bool uiFocus_ = false;  // 0.58.4: the decision editor took the input last frame (see bareClickIsA)
    uint32_t lastMouseTick_ = 0;
    int expanded_ = -1;  // the expanded tile on screen (0.20.0), -1 = none
    int legendCard_ = -1;  // (0.91.25) its legendary planet card shown (the tile's n-th), -1 = none
    int feedRight_ = 0;  // (0.91.0) where the feed's backing ends (mapW, or short of a card beside the question)
    int menuSel_ = 0, tab_ = 0, speed_ = 1, logScroll_ = 0, cardPause_ = 0;
    bool menuWeb_ = false;         // the menu's focus is on the faction web
    bool webDirect_ = false;       // ... opened with N or the Negotiations button (Back returns to the game)
    int webSel_ = -1;              // faction chosen on the web
    int pendingPartner_ = -1;      // chosen on the web: answer "Negotiate with whom?" with it
    std::string webMsg_;
    uint32_t lastNow_ = 0;
    uint32_t lastCursorMove_ = 0;
    bool mapSounds_ = true;              // (0.69.0) setting "map_sounds"
    std::array<uint32_t, size_t(audio::Sfx::Count)> lastSfx_{};  // (0.70.0) when each moment sound last started
    uint32_t lastMapSound_ = 0;         // when the last map sound started
    int lastLandSys_ = -1, lastLandPlayer_ = -1;  // the landing heard last (one sound per invasion of a system)
    uint32_t lastLandAt_ = 0;
    Banner centre_;
    CardBanner card_;
    Combat combat_;
    battle::SpaceBattle battle_;  // 0.22.0: the space combat played out on the tile
    battle::GroundBattle ground_;  // 0.23.0: the ground combat on the planet's surface
    // 0.71.0 combat reactions: the two sides' portraits outside the battle hex, the attacker's words, then the defender's
    combattalk::Talk talk_;
    combattalk::Memory talkMem_;  // the lines said so far this session (the same line comes back as late as possible)
    int talkSys_ = -1, talkPa_ = -1, talkPb_ = -1;
    unsigned talkFights_ = 0;  // fights seen: the first, then every third, has the talk
    static bool talkOn() {  // (test only: TI4_COMBAT_TALK=0 switches them off)
        static const bool on = !(std::getenv("TI4_COMBAT_TALK") && std::atoi(std::getenv("TI4_COMBAT_TALK")) == 0);
        return on;
    }
    static unsigned talkEvery() {  // (test only: TI4_TALK_EVERY=1 - every fight, for the preview clips)
        static const unsigned n = std::getenv("TI4_TALK_EVERY") ? unsigned(std::max(1, std::atoi(std::getenv("TI4_TALK_EVERY")))) : 3U;
        return n;
    }
    std::string toast_;
    uint32_t toastColor_ = 0, toastStart_ = 0, toastUntil_ = 0;
    std::string agendaResult_;
    uint32_t agendaResultUntil_ = 0;
};

}  // namespace

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session) {
    titleclassic::release();  // (0.91.65: the Classic title's pictures aren't needed in a game - the Miyoo's memory)
    return std::unique_ptr<Scene>(new GameScene(std::move(session)));
}
// (tests, 0.91.25: open system sys's close-up on a game screen, as A on the map does)
bool openTileOfGameScene(Scene* s, int sys) {
    GameScene* g = dynamic_cast<GameScene*>(s);
    return g && g->openTileForTest(sys);
}
// (0.91.37 tests) see GameScene::recapState
int recapStateOfGameScene(Scene* s, const recap::Recap** r, const recap::Summary** sum, int* step, int* page) {
    GameScene* g = dynamic_cast<GameScene*>(s);
    return g ? g->recapState(r, sum, step, page) : -2;
}
// (tests, 0.91.41) the big card the game screen shows now, -1 none (-2 another screen)
int cardShownOfGameScene(Scene* s) {
    GameScene* g = dynamic_cast<GameScene*>(s);
    return g ? g->cardShown() : -2;
}
// (tests, 0.91.45) the tutorial's lessons: what 0 = the card on screen (0 none), 1 = the lessons seen (a bit each), 2 = lessons off,
// 3 = MENU > Lessons open (1 + the one being read again; 0 closed), 4 = "Turn the lessons off?" asked, 5 = a tutorial game;
// -2 for another screen
int tutorialStateOfGameScene(Scene* s, int what) {
    GameScene* g = dynamic_cast<GameScene*>(s);
    return g ? g->tutorialState(what) : -2;
}
// (tests, 0.91.47) an answer given as the screen gives it: through the tutorial's goal and mistake checks (see submitChecked)
int tutorialSubmitOfGameScene(Scene* s, App& app, const ti::Answer& a, uint32_t now) {
    GameScene* g = dynamic_cast<GameScene*>(s);
    return g ? g->testSubmit(app, a, now) : -2;
}
// (tests: the game a game screen shows; nullptr for another screen)
GameSession* sessionOfGameScene(Scene* s) {
    GameScene* g = dynamic_cast<GameScene*>(s);
    return g ? g->session() : nullptr;
}
