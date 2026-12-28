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
#include <map>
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
namespace online {
class Host;
class Client;
}  // namespace online

class GameSession {
public:
    GameSession();
    ~GameSession();
    static std::string& savePath();  // defaults to "savegame.ti4" in the app folder

    bool startNew(const ti::Setup& s);
    bool loadSaved(std::string* err);
    bool continued() const { return continued_; }  // (0.91.47) loaded from its save (Continue) rather than started new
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
    // (0.91.47, the tutorial) back to the start of this round (the round's first question), every answer since dropped
    bool restartRound();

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
    // (0.91.67, GitHub #32 "Skipping Cutscenes still requires waiting") A pressed on what was held: the game goes on now - the
    // rest of its time on screen (the custodians' 6.5 s, the War Sun scene's 17.5 s) isn't waited out behind a closed scene
    void releaseNow(uint32_t now) {
        holding_ = false;
        if (int32_t(showUntil_ - now) > 0) showUntil_ = now;
    }
    // (the PC interface: "What happened" beside a card someone plays) while the card is on screen the game plays its result out
    // behind it - the computer players answer as they would once it is put away, nothing else moves on - and outcome() has the
    // lines the log is about to get for it. Up to the next card, turn, fight or a person's question; offline games.
    void lookAhead(uint32_t now);
    std::vector<FeedLine> outcome() const;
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

    // (0.91.19) Online play with friends. This computer hosts (host) or joined a host (client); seat = the one seat played at
    // this computer. The host plays every computer player and checks a friend's answer before it counts; every answer that
    // counts goes to every friend with the game's fingerprint after it. A friend's own answers count at once on their
    // computer too (the rules are the same everywhere) and the host's copy confirms them. No undo online, no hot-seat.
    void setOnline(online::Host* host, online::Client* client, int seat);
    // the same, the session keeping the link (the game screen: it closes with the game)
    void ownOnline(std::unique_ptr<online::Host> host, std::unique_ptr<online::Client> client, int seat);
    online::Host* hostLink() const { return host_; }
    online::Client* clientLink() const { return client_; }
    // who plays that seat ("" a computer player, or not known yet); are they connected (the host and computer players: yes)
    std::string onlineName(int seat) const;
    bool onlinePresent(int seat) const;
    // a friend: the host is gone (closed the game, or the connection was lost) - why, else ""
    std::string onlineLost() const;
    void sendChat(const std::string& text);
    // (0.91.35, typed chat) the game's messages, oldest first ("Ana: hello", "You: hi"), the last 60
    const std::vector<std::string>& chatLog() const { return chatLog_; }  // to everyone in the game (and a line in this computer's feed)
    // the latest online lines (joins, drop-outs, chat), newest last, and how many there have been (the screen shows new ones)
    const std::deque<std::string>& onlineNotes() const { return onlineNotes_; }
    int onlineNoteCount() const { return onlineNoteCount_; }
    // every frame, whatever the screen: the connection kept (pings answered, what arrives kept for step())
    void keepAlive(uint32_t now);
    bool online() const { return host_ || client_; }
    bool onlineHost() const { return host_ != nullptr; }
    bool onlineClient() const { return client_ != nullptr; }
    int onlineSeat() const { return onlineSeat_; }
    // the game the host sent (a friend's start, or again after theirs came out different)
    bool loadText(const std::string& text, std::string* err);
    // the game's state as a number: the same on every computer with the same game (the log, units, planets, players)
    uint64_t fingerprint();
    // online: the seat played on another computer that the game waits for (-1: none)
    int waitingForRemote() const;
    // (0.91.27, owner 2026-12-13: "when a player drops offline, they are replaced by a competitive bot until they can reconnect")
    // a friend's seat whose friend dropped out: the host's computer plays it (Competitive) until they are back. The same on every
    // computer (the host's link / the presence the host sends); never this computer's own seat.
    bool onlineHeld(int seat) const;
    // (0.91.27, deals between people) your offer waits for another person's answer: you may take it back (the host decides:
    // the first of their answer and your take-back counts)
    bool canTakeBack() const;
    void takeBack();
    // a friend whose game is being brought up to date by the host (their own answers wait meanwhile)
    bool catchingUp() const { return resyncPending_; }
    int resyncCount() const { return resyncs_; }  // (tests: how often this friend's game was replaced by the host's)

private:
    void onlineAdvance(uint32_t now);  // what arrived: the host's answers (a friend); friends' answers, checked (the host)
    void counted(int index, int seat, const ti::Answer& a);  // an answer that counts here: sent on (host) / to the host (friend)
    void requestResync();
    void noteOnline(const std::string& text);  // a line in the feed (joins, drop-outs, the host's refusals)
    bool botStep(uint32_t stepStart);  // a computer player's answer, once worked out (false: not a bot's turn, or not yet)
    bool isLocal(int p) const { return online() ? p == onlineSeat_ : isHumanSeat(p); }
    bool personAnswers(int p) const { return isHumanSeat(p) && !onlineHeld(p); }  // (0.91.27: not a dropped friend's seat)
    void noteHeldSeats();
    bool takeBackAt(int index, int seat);  // (host) seat's offer, asked about at answer index, taken back - if it still waits
    int takeBackSent_ = -1;  // (friend) the question a take-back was sent for (once)  // (0.91.27) a line when a friend's seat goes to the computer, and when they take it back
    uint8_t heldMask_ = 0;
    std::vector<std::string> chatLog_;  // (0.91.35)
    void logChat(const std::string& line) {
        chatLog_.push_back(line);
        if (chatLog_.size() > 60) chatLog_.erase(chatLog_.begin());
    }
    void absorbEvents();
    void rebuildFeed();
    bool fogHides(const ti::Event& e);  // (0.89.88) an event the seat at the device can't see: not shown, not in the feed
    int viewer() const { return viewer_ >= 0 ? viewer_ : engine_.setup().human; }
    int viewer_ = -1;  // hot-seat: the human seat at the device (-1 = the primary seat)
    std::string path_, league_;

    ti::Engine engine_;
    ti::Rng aiRng_{1};
    std::deque<ti::Event> queue_;
    static bool outcomeEnds(const ti::Event& e);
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
    online::Host* host_ = nullptr;
    online::Client* client_ = nullptr;
    std::unique_ptr<online::Host> ownHost_;
    std::unique_ptr<online::Client> ownClient_;
    std::deque<std::string> onlineNotes_;
    int onlineNoteCount_ = 0;
    int onlineSeat_ = -1;
    std::map<int, std::pair<std::string, uint64_t>> mine_;  // a friend's own answers not yet confirmed: index -> (answer, fingerprint)
    bool resyncPending_ = false;
    int resyncs_ = 0;
    bool continued_ = false;  // (0.91.47) see continued()
    uint64_t logHash_ = 0;
    size_t logHashed_ = 0;
    std::unique_ptr<BotThread> bot_;  // (last: stopped before the engine goes)
};
