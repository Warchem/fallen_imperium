// A game in progress as seen by the app: owns the rules engine, lets the AI
// players act at a watchable pace, and saves the game automatically.
//
// Everything the engine reports (moves, combat dice, scores...) goes into a
// queue and is "presented" one event at a time, each for a set duration, so
// the player can follow what the computer players are doing. The engine only
// moves on when the queue is empty.
#pragma once
#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "ai/ai.h"

#include "engine/engine.h"
#include "game/fog.h"

struct FeedLine {
    std::string text;
    int player = -1;
    ti::EventKind kind = ti::EventKind::Log;
    uint32_t time = 0;
    int system = -1;
};

class BotThread;  // (0.91.x) the computer players think on a core of their own (session.cpp)

class GameSession {
public:
    GameSession();
    ~GameSession();
    static std::string& savePath();  // defaults to "savegame.ti4" in the app folder

    bool startNew(const ti::Setup& s);
    bool loadSaved(std::string* err);
    static bool saveExists();
    static bool fileExists(const std::string& path);
    // (0.89.91, owner: "a separate continue for Twilight's Fall ... saved games for casual games, leagues, and campaigns") Twilight's
    // Fall keeps its own save next to savegame.ti4 (casual games; leagues have theirs, league-<id>.ti4), continued from
    // Campaigns > Twilight's Fall
    static std::string twilightPath();
    static bool twilightSaved() { return fileExists(twilightPath()); }
    // a Twilight's Fall game saved in savegame.ti4 before it had its own slot (0.89.1 - 0.89.90) moves there (at start)
    static void moveOldTwilightSave();
    // League mode (0.80.0): a league game keeps its own save file (its own slot) and says which league it belongs to
    void setSavePath(const std::string& p) { path_ = p; }
    const std::string& path() const { return path_.empty() ? savePath() : path_; }
    void setLeague(const std::string& id) { league_ = id; }
    const std::string& league() const { return league_; }
    bool save();
    void deleteSave();

    ti::Engine& engine() { return engine_; }
    const ti::Game& game() const { return engine_.game(); }
    // The seat the player answers for (-1: none - an all-computer game, or watching).
    // Hot-seat (0.19.0): the human seat now at the device (see passTo / takeSeat).
    int human() const { return engine_.setup().autoplay ? -1 : viewer(); }
    // The player's seat (whose view the screen shows), also when the computer plays it (watching).
    int seat() const { return viewer(); }
    // Is this seat played by a person (one of possibly several, hot-seat)?
    int undoDepth() const;  // answers an undo drops (0 = can't)
    bool isHumanSeat(int p) const { return !engine_.setup().autoplay && engine_.setup().isHuman(p); }
    // Hot-seat: a decision waits for another person's seat - show "Pass to ..." first
    // (returns that seat, or -1); takeSeat() hands the device over.
    int passTo() const;
    void takeSeat(int p) { viewer_ = p; }
    bool watching() const { return engine_.setup().autoplay && engine_.setup().human >= 0; }
    // A decision is waiting for the human and everything before it has been shown.
    bool humanToAnswer() const;
    bool endTurnByItself() const;  // (0.91.11) the end-of-turn step is off: its question is answered by itself, never shown
    bool over() const { return engine_.finished() && queue_.empty(); }

    // Presents queued events and lets AI players act. Returns the events whose
    // presentation started during this call (the screen reacts to them).
    std::vector<ti::Event> step(uint32_t now, bool hurry);
    bool submit(const ti::Answer& a, std::string* err, uint32_t now);
    bool canUndo() const;
    bool undo();

    // 0 slow, 1 normal, 2 fast, 3 instant
    void setSpeed(int speed) { speed_ = speed; }
    int speed() const { return speed_; }
    // Exploration and relic cards: 0 = every one waits for A, 1 = only the
    // human's own, 2 = shown for a set time like everything else.
    void setCardPause(int mode) { cardPause_ = mode; }
    // (0.91.0) Options "End-of-turn step": off = a person's "End your turn?" is answered "End turn" by itself (recorded like any
    // answer, so the game replays the same with the switch either way)
    void setEndTurnStep(bool on) { endTurnStep_ = on; }
    bool endTurnStep() const { return endTurnStep_; }
    // A card is on screen waiting for the player to press A (release()).
    bool holding() const { return holding_; }
    ti::EventKind heldKind() const { return heldKind_; }  // what kind of card is held
    void release() { holding_ = false; }
    const std::deque<FeedLine>& feed() const { return feed_; }
    bool presenting(uint32_t now) const { return holding_ || !queue_.empty() || int32_t(now - showUntil_) < 0; }
    // How long an event stays on screen at the current speed (ms).
    uint32_t durationOf(const ti::Event& e) const;
    // The speed setting as a time factor (1.6 slow, 1 normal, 0.45 fast, 0 instant).
    float speedFactor() const;
    // 0.58.4: the screen needs the event it is showing for longer (a bot's spoken line to read) - not while A
    // hurries the game along.
    void extendShow(uint32_t until) {
        if (!hurry_ && int32_t(until - showUntil_) > 0) showUntil_ = until;
    }
    // START during a combat (0.22.0): the rest of it is shown at once.
    void skipCombat() {
        if (inCombat_) skipCombat_ = true;
    }
    bool skippingCombat() const { return skipCombat_; }
    bool hurrying() const { return hurry_; }  // (0.69.0) A held: the events fly by
    // (0.74.0) An A.I. seat is playing its options out (the look-ahead): which seat, or -1
    int thinking() const { return thinkingSeat_.load(); }
    // (0.91.x) the computer players' answers are worked out on another core while the screen goes on. How long step() waits
    // for one each frame before drawing goes on (ms; the tests: -1 = until it is there, so they play out the same every time)
    void setBotWait(int ms) { botWaitMs_ = ms; }
    bool botBusy() const;
    // (0.89.88) Fog of war (New Game > Game options): on for this game, a person at the device, the game not over
    bool fogOn() const;
    // what the seat at the device sees and remembers (nullptr: no fog) - brought up to date when asked
    const fog::View* fogView();
    // the game log as that seat saw it (the Log screen in a fog game: only what was shown)
    const std::deque<std::string>& fogLog() const { return fogLog_; }
    // a counter that moves on with every change to the game (an answer, an undo, a load)
    uint64_t version() const { return version_; }

private:
    void absorbEvents();
    void rebuildFeed();
    bool fogHides(const ti::Event& e);  // (0.89.88) an event the seat at the device can't see: not shown, not in the feed
    int viewer() const { return viewer_ >= 0 ? viewer_ : engine_.setup().human; }
    int viewer_ = -1;  // hot-seat: the human seat at the device (-1 = the primary seat)
    std::string path_, league_;

    ti::Engine engine_;
    ti::Rng aiRng_{1};
    std::deque<ti::Event> queue_;
    std::deque<FeedLine> feed_;
    uint32_t showUntil_ = 0;
    bool hurry_ = false;
    int speed_ = 1;
    int cardPause_ = 0;
    bool endTurnStep_ = true;
    bool holding_ = false;
    ti::EventKind heldKind_ = ti::EventKind::Log;
    // a combat being shown: after it the screen waits for A (like the cards), unless skipped
    bool inCombat_ = false, combatSpace_ = false, skipCombat_ = false;
    int combatSides_[2] = {-1, -1};
    int unsavedAnswers_ = 0;
    // (0.91.x) a bot's answer being worked out on the bot thread: for which answer count (-1 none); the A.I.'s look-ahead
    // (0.74.0) runs there too, all at once; the seat that thinks (for the screen)
    void stopBot();  // wait for (or call off) the answer being worked out: before anything changes the game
    int botFor_ = -1;
    int botWaitMs_ = -1;  // (the game screen sets a few ms; -1 by default: sessions driven by tests wait for every answer)
    std::atomic<int> thinkingSeat_{-1};
    // (0.89.88) fog of war: one memory per seat (hot-seat: each person their own), the state counter, a combat out of sight
    // (1) or in sight (2) - all its dice and losses go the same way - and the log as the seat saw it
    uint64_t version_ = 1;
    fog::View fogs_[ti::kMaxPlayers];
    int fogCombat_ = 0;
    std::deque<std::string> fogLog_;
    std::unique_ptr<BotThread> bot_;  // (last: stopped before the engine goes)
};
