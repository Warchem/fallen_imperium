#include "game/session.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <mutex>
#include <sstream>
#include <thread>

#include "ai/ai.h"
#include "engine/deal.h"
#include "engine/query.h"
#include "game/saves.h"
#include "audio/audio.h"
#include "core/log.h"
#include "net/online.h"
#include "platform/platform.h"

using ti::EventKind;

// (0.91.x, the plan after 0.90.0, Step 2) The computer players think on a core of their own: one job at a time - a bot's answer
// to the question waiting - while the screen goes on drawing. The game itself isn't changed while a job runs (step() waits for
// it before answering; anything else that changes the game - an answer of yours, undo, a load, a new game - stops it first),
// so the job reads the game as it stands. The rules and the bots keep their caches per thread (thread_local).
class BotThread {
public:
    BotThread() : t_([this] { loop(); }) {}
    ~BotThread() {
        {
            std::lock_guard<std::mutex> l(m_);
            quit_ = true;
            cancel_ = true;
        }
        cv_.notify_all();
        t_.join();
    }
    bool busy() const {
        std::lock_guard<std::mutex> l(m_);
        return has_ && !done_;
    }
    bool idle() const {
        std::lock_guard<std::mutex> l(m_);
        return !has_;
    }
    void start(std::function<ti::Answer()> fn) {
        {
            std::lock_guard<std::mutex> l(m_);
            job_ = std::move(fn);
            has_ = true;
            done_ = false;
            cancel_ = false;
        }
        cv_.notify_all();
    }
    // the answer, once it is there (waits up to ms; -1 = until it is) - the job is then over
    bool take(int ms, ti::Answer& out) {
        std::unique_lock<std::mutex> l(m_);
        if (!has_) return false;
        auto ready = [this] { return done_; };
        if (ms < 0) cv_.wait(l, ready);
        else if (!cv_.wait_for(l, std::chrono::milliseconds(ms), ready)) return false;
        out = result_;
        has_ = done_ = false;
        return true;
    }
    // calls the job off (a look-ahead stops at its next check) and waits until the thread is free
    void stop() {
        std::unique_lock<std::mutex> l(m_);
        if (!has_) return;
        cancel_ = true;
        cv_.wait(l, [this] { return done_; });
        has_ = done_ = false;
    }
    const std::atomic<bool>& cancelled() const { return cancel_; }

private:
    void loop() {
        std::unique_lock<std::mutex> l(m_);
        while (true) {
            cv_.wait(l, [this] { return quit_ || (has_ && !done_ && job_); });
            if (quit_) return;
            std::function<ti::Answer()> fn = std::move(job_);
            job_ = nullptr;
            l.unlock();
            ti::Answer a = fn();
            l.lock();
            result_ = std::move(a);
            done_ = true;
            cv_.notify_all();
        }
    }
    mutable std::mutex m_;
    std::condition_variable cv_;
    std::function<ti::Answer()> job_;
    ti::Answer result_;
    bool has_ = false, done_ = false, quit_ = false;
    std::atomic<bool> cancel_{false};
    std::thread t_;  // (last: started once everything above is ready)
};

GameSession::GameSession() : bot_(new BotThread()) {}
GameSession::~GameSession() {
    bot_.reset();  // (the thread is stopped while the engine is still there)
    if (host_)
        for (int q = 0; q < ti::kMaxPlayers; ++q) ti::aiSetSeatLevel(q, -1);  // (0.91.27: the next game plays its own levels)
    if (ownHost_) ownHost_->close();    // (0.91.19) the friends are told the game closed
    if (ownClient_) ownClient_->close();
}

bool GameSession::botBusy() const { return bot_ && !bot_->idle(); }

void GameSession::stopBot() {
    if (bot_) bot_->stop();
    botFor_ = -1;
    thinkingSeat_ = -1;
}

std::string& GameSession::savePath() {
    static std::string path = "savegame.ti4";
    return path;
}

bool GameSession::startNew(const ti::Setup& s) {
    stopBot();
    feed_.clear();
    queue_.clear();
    viewer_ = -1;
    for (fog::View& v : fogs_) v.reset();
    fogLog_.clear();
    fogCombat_ = 0;
    ++version_;
    aiRng_.reseed(s.seed ^ 0xA11CEu);
    engine_.start(s);
    absorbEvents();
    LOG("session: new game, %d players, seed %u, crash='%s'", s.players, s.seed, engine_.crashMessage().c_str());
    save();
    return engine_.crashMessage().empty();
}

bool GameSession::saveExists() { return fileExists(savePath()); }
std::string GameSession::twilightPath() {
    const std::string& p = savePath();
    const size_t slash = p.find_last_of("/\\");
    return (slash == std::string::npos ? std::string() : p.substr(0, slash + 1)) + "twilights-fall.ti4";
}
void GameSession::moveOldTwilightSave() {
    if (fileExists(twilightPath())) return;
    std::ifstream in(savePath());
    if (!in) return;
    int modules = 0;
    std::string line;
    for (int i = 0; i < 400 && std::getline(in, line); ++i) {  // (the setup lines come first, then "answers N")
        if (line.compare(0, 8, "modules ") == 0) modules = std::atoi(line.c_str() + 8);
        if (line.compare(0, 8, "answers ") == 0) break;
    }
    in.close();
    if (!(modules & ti::kModTwilight)) return;
    if (replaceFile(savePath(), twilightPath())) LOG("session: the Twilight's Fall game in %s moved to its own slot %s", savePath().c_str(), twilightPath().c_str());
}
bool GameSession::fileExists(const std::string& path) {
    std::ifstream in(path);
    return in.good();
}

void GameSession::rebuildFeed() {
    feed_.clear();
    if (fogOn()) {  // (0.89.88) fog of war: the log would tell what the fog hides - the feed starts empty
        FeedLine f;
        f.text = "Fog of war: you see what your units see.";
        f.kind = EventKind::Note;
        feed_.push_back(f);
        return;
    }
    const auto& log = engine_.game().log;
    for (size_t i = log.size() > 40 ? log.size() - 40 : 0; i < log.size(); ++i) {
        FeedLine f;
        f.text = log[i];
        for (char& ch : f.text)
            if (ch == '\n') ch = ' ';  // (0.81.0: Absol's card texts have line breaks - one feed line)
        feed_.push_back(f);
    }
}

bool GameSession::loadSaved(std::string* err) {
    stopBot();
    std::ifstream in(path());
    if (!in) {
        if (err) *err = "no saved game";
        return false;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    continued_ = loadText(ss.str(), err);  // (0.91.47: "Since your last turn" opens once when you continue)
    return continued_;
}

bool GameSession::loadText(const std::string& text, std::string* err) {
    stopBot();
    queue_.clear();
    viewer_ = online() ? onlineSeat_ : -1;
    for (fog::View& v : fogs_) v.reset();  // (0.89.88: nothing remembered from before the load)
    fogLog_.clear();
    fogCombat_ = 0;
    ++version_;
    bool ok = engine_.loadText(text, err);
    // AI randomness continues from a fresh seed; AI choices are already in the log.
    aiRng_.reseed(engine_.setup().seed ^ uint32_t(engine_.answerCount()) ^ 0x5EEDu);
    engine_.takeEvents();
    rebuildFeed();
    logHash_ = 0;
    logHashed_ = 0;
    mine_.clear();
    resyncPending_ = false;
    LOG("session: loaded save (%d answers): %s", engine_.answerCount(), ok ? "ok" : (err ? err->c_str() : "?"));
    return ok;
}

bool GameSession::save() {
    if (!engine_.started()) return false;
    std::string tmp = path() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc | std::ios::binary);
        if (!out) return false;
        out << engine_.saveText() << saves::trailer(*this);  // (0.92: and what is in it, for the list of saved games)
        if (!out) return false;
    }
    if (!replaceFile(tmp, path())) {
        LOG("session: could not replace %s", path().c_str());
        return false;
    }
    unsavedAnswers_ = 0;
    return true;
}

void GameSession::deleteSave() { std::remove(path().c_str()); }

// (0.91.11, owner 2026-12-05: "it appears immediately, then disappears") the end-of-turn step switched off in Options: the
// question is answered "End turn" by itself once the last step has been shown - it is never the person's to answer, so it is
// never put on the screen (it used to show while the last event was on screen, then go)
bool GameSession::endTurnByItself() const {
    return !endTurnStep_ && engine_.waiting() && engine_.decision().tag == ti::Tag::EndTurn && isLocal(engine_.decision().player);
}

bool GameSession::humanToAnswer() const {
    return engine_.waiting() && engine_.decision().player == human() && human() >= 0 && queue_.empty() && !holding_ && !endTurnByItself() &&
           !(client_ && resyncPending_);
}

int GameSession::passTo() const {
    if (online() || !engine_.waiting() || !queue_.empty() || holding_ || endTurnByItself()) return -1;
    const int p = engine_.decision().player;
    return isHumanSeat(p) && p != human() ? p : -1;
}

int GameSession::undoDepth() const {
    if (!humanToAnswer() || online()) return 0;  // (0.91.19: no undo online - the others have seen the answer)
    if (engine_.canUndo()) return 1;
    return engine_.undoDepth([this](int q) { return q >= 0 && !isHumanSeat(q); });  // back past the bots' answers
}

bool GameSession::canUndo() const { return undoDepth() > 0; }

bool GameSession::undo() {
    stopBot();
    const int n = undoDepth();
    if (n <= 0) return false;
    bool ok = engine_.undoSteps(n);
    ++version_;
    queue_.clear();
    engine_.takeEvents();
    // (0.91.0) the end-of-turn step answered by itself (switched off in Options): back past it too, or it would be answered again
    // at once and the undo would seem to do nothing
    for (int k = 0; k < 4 && ok && !endTurnStep_ && engine_.waiting() && engine_.decision().tag == ti::Tag::EndTurn &&
                    isHumanSeat(engine_.decision().player);
         ++k) {
        const int m = engine_.canUndo() ? 1 : engine_.undoDepth([this](int q) { return q >= 0 && !isHumanSeat(q); });
        if (m <= 0 || !engine_.undoSteps(m)) break;
        engine_.takeEvents();
    }
    fogCombat_ = 0;
    if (!fogOn()) rebuildFeed();  // (0.89.88: in a fog game the feed stays as it was - the log would tell too much)
    FeedLine f;
    f.text = "Undone: back one step.";
    f.kind = EventKind::Warning;
    feed_.push_back(f);
    save();
    return ok;
}

bool GameSession::restartRound() {  // (0.91.47)
    if (online()) return false;
    stopBot();
    const int at = engine_.roundStart(engine_.game().round);
    if (at < 0 || at >= engine_.answerCount()) return false;
    const bool ok = engine_.rewindTo(at);
    ++version_;
    queue_.clear();
    engine_.takeEvents();
    fogCombat_ = 0;
    if (!fogOn()) rebuildFeed();
    FeedLine f;
    f.text = "Back to the start of round " + std::to_string(engine_.game().round) + ".";
    f.kind = ti::EventKind::Warning;
    feed_.push_back(f);
    save();
    return ok;
}

void GameSession::absorbEvents() {
    ++version_;
    for (ti::Event& e : engine_.takeEvents()) queue_.push_back(std::move(e));
}

// ---- fog of war (0.89.88)
bool GameSession::fogOn() const {
    const ti::Game& g = engine_.game();
    return g.fogOfWar && human() >= 0 && human() < ti::kMaxPlayers && !engine_.finished() && !g.draft.active;
}

const fog::View* GameSession::fogView() {
    const int h = human();
    if (h < 0 || h >= ti::kMaxPlayers || !fogOn()) return nullptr;
    fog::View& v = fogs_[size_t(h)];
    v.refresh(engine_.game(), h, version_);
    return &v;
}

// What the seat at the device can't see: whatever happens in a system out of its sight that doesn't involve it - the
// activation, the moves into it, the landings, production, a combat there (all of it, dice and losses too), the lines about
// it. The rest is shown as always: turns, strategy cards, action cards, scoring, agendas, deals, planets changing hands
// (control is known), and anything the seat itself takes part in.
bool GameSession::fogHides(const ti::Event& e) {
    if (!fogOn()) {
        fogCombat_ = 0;
        return false;
    }
    const fog::View* v = fogView();
    const ti::Game& g = engine_.game();
    const int me = human();
    const bool mine = e.player == me || e.other == me;
    int sys = e.system;
    if (sys < 0 && e.planet >= 0 && e.planet < int(g.planets.size())) sys = g.planets[size_t(e.planet)].system;
    const bool unseen = sys >= 0 && sys < int(g.systems.size()) && !v->sees(sys);
    switch (e.kind) {
        case EventKind::CombatStart: {
            const bool hide = !mine && unseen;
            fogCombat_ = hide ? 1 : 2;
            return hide;
        }
        case EventKind::CombatEnd: {
            const bool hide = fogCombat_ == 1 || (fogCombat_ == 0 && !mine && unseen);
            fogCombat_ = 0;
            return hide;
        }
        case EventKind::Dice:
        case EventKind::Destroyed:
        case EventKind::Damaged:
        case EventKind::Retreat:
            if (fogCombat_) return fogCombat_ == 1;
            return !mine && unseen;
        case EventKind::TurnEnd:
        case EventKind::Phase: fogCombat_ = 0; return false;
        case EventKind::Activate:
        case EventKind::Move:
        case EventKind::Land:
        case EventKind::Produce:
        case EventKind::Log:
        case EventKind::Note:
        case EventKind::Warning: return !mine && unseen;
        case EventKind::Explore: return !mine && unseen && e.planet < 0;  // (a frontier: a planet explored is one gained - known)
        case EventKind::Ability:  // (the moments that change the whole board are for everyone)
            return !mine && unseen && e.label != "The Fracture" && e.label != "Puppets of the Blade" && e.tfCard < 0;
        default: return false;
    }
}

// How long each kind of event stays on screen at "Normal" speed (ms).
float GameSession::speedFactor() const {
    static const float kSpeed[4] = {1.6f, 1.0f, 0.45f, 0.0f};
    return kSpeed[speed_ < 0 ? 0 : speed_ > 3 ? 3 : speed_];
}

uint32_t GameSession::durationOf(const ti::Event& e) const {
    static const float kSpeed[4] = {1.6f, 1.0f, 0.45f, 0.0f};
    if (skipCombat_) return 0;  // START: the rest of the combat at once
    uint32_t ms = 250;
    switch (e.kind) {
        case EventKind::TurnStart: ms = 700; break;
        case EventKind::TurnEnd: ms = 1100; break;
        case EventKind::RoundEnd: ms = 1800; break;
        case EventKind::Phase: ms = 1200; break;
        case EventKind::StrategyPick: ms = 900; break;
        case EventKind::ActionChosen: ms = e.card == ti::kActionPass ? 300 : 2000; break;
        case EventKind::Activate: ms = e.hostile ? 2000 : 1400; break;
        case EventKind::Move: {  // (0.91.7) the fleets fly there: a little longer for a longer way
            size_t legs = 1;
            for (const ti::Event::Flight& f : e.flights) legs = std::max(legs, f.via.size() + 1);
            ms = 1100 + 300 * uint32_t(std::min<size_t>(legs - 1, 4));
            break;
        }
        case EventKind::Land: ms = 800; break;
        case EventKind::Produce: ms = 900; break;
        case EventKind::Secondary: ms = 1000; break;
        case EventKind::CombatStart: ms = 1600; break;
        case EventKind::Dice: ms = 1600; break;  // 0.22.0: the dice roll for about a second (owner)
        case EventKind::Damaged: ms = 500; break;
        case EventKind::Destroyed: ms = 600; break;
        case EventKind::CombatEnd: ms = 1500; break;
        case EventKind::Retreat: ms = 1200; break;
        case EventKind::Control: ms = 700; break;
        case EventKind::Research: ms = 1000; break;
        case EventKind::Score: ms = 1800; break;
        case EventKind::Eliminated: ms = 2500; break;
        case EventKind::Warning: ms = 800; break;
        case EventKind::Log: ms = e.system >= 0 ? 450 : 250; break;
        case EventKind::ActionCard: ms = 1800; break;
        case EventKind::Agenda: ms = 2600; break;
        case EventKind::Vote: ms = 900; break;
        case EventKind::AgendaResult: ms = 2600; break;
        case EventKind::Explore: ms = 2200; break;
        case EventKind::Relic: ms = 2600; break;
        case EventKind::Leader: ms = 2200; break;
        case EventKind::Ability: ms = 1800; break;
        case EventKind::AgendaPeek: ms = 3500; break;
        case EventKind::Reveal: ms = 5000; break;
        case EventKind::Betrayal: ms = 4500; break;
        case EventKind::TilePlaced: ms = 900; break;
        case EventKind::ObjectiveScored: ms = e.count >= 0 && ti::kObjectives[e.count].kind == 3 ? 2400 : 0; break;
        case EventKind::RelicUsed: ms = 2200; break;
        case EventKind::MonumentPlaced: ms = 3200; break;  // (0.82.0 Monuments+: its card)
        case EventKind::ComponentUsed: ms = 2200; break;
        case EventKind::Planetfall: ms = 6500; break;
        case EventKind::WarSunAge: ms = 17500; break;  // 0.73.0: the War Sun scene (timed: the whole of it)
        case EventKind::CardDrawn: ms = 0; break;
        case EventKind::ObjectiveRevealed: ms = 1500; break;
        case EventKind::Note: ms = e.system >= 0 ? 600 : 450; break;
        case EventKind::Deal: {
            // DealEventType (0.58.4: a broken promise is the betrayal codec - time to read both lines when timed)
            static const uint32_t kMs[6] = {1800, 2400, 1300, 7000, 1500, 1800};
            ms = e.card >= 0 && e.card < 6 ? kMs[e.card] : 1500;
            break;
        }
    }
    // The player's own choices need less time on screen (combat dice keep full time).
    if (isLocal(e.player) &&
        (e.kind == EventKind::Activate || e.kind == EventKind::ActionChosen || e.kind == EventKind::Move ||
         e.kind == EventKind::Land || e.kind == EventKind::Produce || e.kind == EventKind::StrategyPick || e.kind == EventKind::Secondary || e.kind == EventKind::Research ||
         e.kind == EventKind::TilePlaced))
        ms /= 2;
    float k = kSpeed[speed_ < 0 ? 0 : speed_ > 3 ? 3 : speed_];
    if (e.kind == EventKind::WarSunAge && speed_ != 3) k = 1.f;  // (0.73.0: the scene has its own length at every speed but Instant)
    if (e.kind == EventKind::Ability && e.label == "The Fracture" && speed_ != 3) {  // (0.73.5: the map ripples out from Styx)
        ms = 3400;
        k = 1.f;
    }
    // (0.73.8: the Firmament becomes the Obsidian - the screams, then the ripple from their home)
    if (e.kind == EventKind::Ability && e.label == "Puppets of the Blade" && e.text.find("cast off their mask") != std::string::npos &&
        speed_ != 3) {
        ms = audio::kGalaxyScreamsMs + 3400;
        k = 1.f;
    }
    if (hurry_) k *= 0.15f;
    return uint32_t(float(ms) * k);
}

bool GameSession::outcomeEnds(const ti::Event& e) {
    using K = ti::EventKind;
    switch (e.kind) {
        case K::TurnStart: case K::TurnEnd: case K::Phase: case K::ActionCard: case K::CombatStart: case K::ActionChosen: case K::Explore:
        case K::Relic: case K::RelicUsed: case K::ComponentUsed: case K::Leader: case K::Agenda: case K::AgendaResult: case K::Reveal:
        case K::Betrayal: case K::Planetfall: case K::WarSunAge: case K::ObjectiveScored: case K::ObjectiveRevealed: case K::Eliminated:
        // (UI preview 5: nor anything else that isn't the card's doing - somebody's deal, the votes, the next activation - and never how
        // a fight goes on: a leader used in a battle told you who wins it before you had seen it)
        case K::Deal: case K::Vote: case K::Activate: case K::CombatEnd: case K::Secondary: case K::StrategyPick: case K::RoundEnd:
            return true;
        case K::Dice:
            for (const char* roll : {"Combat round", "Ground combat round", "Anti-fighter barrage", "Space cannon", "Bombardment"})
                if (e.label.compare(0, std::strlen(roll), roll) == 0) return true;
            return false;
        default: break;
    }
    for (const char* part : {"(space combat", "(ground combat", " announces a retreat.", " abstains."})
        if (e.text.find(part) != std::string::npos) return true;
    return false;
}

void GameSession::lookAhead(uint32_t now) {
    (void)now;
    using K = ti::EventKind;
    if (!holding_ || online() || (heldKind_ != K::ActionCard && heldKind_ != K::RelicUsed && heldKind_ != K::ComponentUsed && heldKind_ != K::Leader)) return;
    const uint32_t start = monotonicMs();
    for (int guard = 0; guard < 60; ++guard) {
        if (std::any_of(queue_.begin(), queue_.end(), [](const ti::Event& e) { return outcomeEnds(e); })) return;
        if (!botStep(start)) return;  // (a person's question, or more next frame)
    }
}

std::vector<FeedLine> GameSession::outcome() const {
    std::vector<FeedLine> out;
    if (fogOn()) return out;  // (fog of war: what you may see is worked out as each line is shown - nothing ahead of it)
    for (const ti::Event& e : queue_) {
        if (outcomeEnds(e)) break;
        // (these can be what the card does - then they come first; after that they belong to what follows it)
        if (!out.empty() && (e.kind == ti::EventKind::Move || e.kind == ti::EventKind::Land || e.kind == ti::EventKind::Damaged ||
                             e.text.find(" may not vote on this agenda.") != std::string::npos))
            break;
        if (e.text.empty() || e.kind == ti::EventKind::Dice || e.kind == ti::EventKind::Warning || e.kind == ti::EventKind::CardDrawn ||
            e.kind == ti::EventKind::AgendaPeek)
            continue;  // (nothing private: what the log says to everyone)
        FeedLine f;
        f.text = e.text;
        for (char& ch : f.text)
            if (ch == '\n') ch = ' ';
        f.player = e.player;
        f.kind = e.kind;
        f.system = e.system;
        out.push_back(f);
        if (out.size() >= 6) break;
    }
    return out;
}

std::vector<ti::Event> GameSession::step(uint32_t now, bool hurry) {
    std::vector<ti::Event> started;
    hurry_ = hurry;
    const uint32_t stepStart = monotonicMs();  // (0.91.x: how long this frame has waited for the bots)
    if (online()) {
        // (0.91.19) online, the game goes on whatever this screen is still showing: what arrived counts at once, and the host's
        // computer players answer without waiting for the host's screen (each person catches up at their own speed)
        onlineAdvance(now);
        for (int guard = 0; guard < 400 && host_ && botStep(stepStart); ++guard) onlineAdvance(now);
    }
    for (int guard = 0; guard < 400; ++guard) {
        if (holding_) break;                        // a card waits for the player to press A
        if (int32_t(now - showUntil_) < 0) break;  // still showing the previous event
        if (!queue_.empty()) {
            ti::Event e = std::move(queue_.front());
            queue_.pop_front();
            if (fogHides(e)) continue;  // (0.89.88) out of sight: no time, no line, nothing on the screen
            showUntil_ = now + durationOf(e);
            // Combats (0.22.0): note who fights; after a space combat the screen waits for A so
            // the aftermath can be seen (MENU > Cards: all, only yours, or timed), unless skipped.
            if (e.kind == ti::EventKind::CombatStart) {
                inCombat_ = true;
                combatSpace_ = e.space;
                combatSides_[0] = e.player;
                combatSides_[1] = e.other;
            } else if (e.kind == ti::EventKind::CombatEnd || e.kind == ti::EventKind::TurnEnd || e.kind == ti::EventKind::Phase) {
                const bool mine = isLocal(combatSides_[0]) || isLocal(combatSides_[1]);
                if (e.kind == ti::EventKind::CombatEnd && inCombat_ && !skipCombat_ && speed_ != 3 &&
                    (cardPause_ == 0 || (cardPause_ == 1 && mine))) {
                    holding_ = true;
                    heldKind_ = e.kind;
                }
                inCombat_ = false;
                skipCombat_ = false;
            }
            // Cards wait on screen for A (MENU > Cards): exploration, relics, agenda peeks and,
            // since 0.16.0 (owner), action cards, secret objectives scored, relics and component
            // actions used; agendas and their rulings, the reveal and betrayals unless "timed".
            // secret objectives, and public ones too since 0.28.0 (owner)
            const bool secret = e.kind == ti::EventKind::ObjectiveScored && e.count >= 0;
            const bool card = e.kind == ti::EventKind::Explore || e.kind == ti::EventKind::Relic || e.kind == ti::EventKind::AgendaPeek ||
                              e.kind == ti::EventKind::ActionCard || e.kind == ti::EventKind::RelicUsed ||
                              e.kind == ti::EventKind::MonumentPlaced ||  // (0.82.0: owner - bots' ones follow the "Cards" setting too)
                              e.kind == ti::EventKind::ComponentUsed || secret ||
                              // (0.82.0, owner 2026-11-22 M18) a monument's bonus a person gets without a question (Sector KVD-14's
                              // trade goods, Palatine Obelisk's votes): its card, large, for that person
                              (e.kind == ti::EventKind::Ability && e.unit == int8_t(ti::UnitType::Monument) && e.count > 0 && isLocal(e.player)) ||
                              // 0.28.0 (owner): leaders shown large when used, to read them
                              (e.kind == ti::EventKind::Leader && e.card >= 0 && e.label.find("unlocked") == std::string::npos);
            // 0.29.0 (owner): your own new action cards (only the drawing player sees them), new public objectives
            const bool drawnMine = (e.kind == ti::EventKind::CardDrawn && e.player == human() && e.count >= 0) ||
                                   // (0.89.1) Twilight's Fall: a spliced card you gain (or reveal), large - your own only
                                   (e.kind == ti::EventKind::Ability && e.tfCard >= 0 && e.player >= 0 && e.player == human());
            // (0.91.67, GitHub #33 "Playing the spy action card") an action card taken from a hand (Spy): a line in the log for the
            // taker and for the one it was taken from, naming the card - nobody else's log has it
            const bool taken = e.kind == ti::EventKind::CardDrawn && e.card == 2 && e.count >= 0 && e.count < ti::kActionCardCount;
            if (taken && e.player >= 0 && e.other >= 0 && (e.player == human() || e.other == human())) {
                const std::string card = ti::kActionCards[e.count].name;
                e.text = e.player == human() ? "You take " + card + " from " + ti::playerName(engine_.game(), e.other) + " (Spy)."
                                             : ti::playerName(engine_.game(), e.player) + " takes " + card + " from you (Spy).";
            }
            if (e.kind == ti::EventKind::CardDrawn && !drawnMine && !(taken && e.other == human() && e.other >= 0)) {
                started.push_back(std::move(e));  // someone else's card stays hidden: nothing to show
                continue;
            }
            // 0.57.0: a promise broken to or by a person shows the betrayal codec - it waits like a betrayal
            // 0.58.4 (owner, L4: "do betrayal codecs for bot-to-bot betrayals as well"): every broken promise
            const bool brokenMine = e.kind == ti::EventKind::Deal && e.card == 3 /* kDealBroken */;
            const bool table = e.kind == ti::EventKind::Reveal || e.kind == ti::EventKind::Betrayal || e.kind == ti::EventKind::Agenda ||
                               e.kind == ti::EventKind::AgendaResult || e.kind == ti::EventKind::Planetfall ||
                               e.kind == ti::EventKind::WarSunAge || brokenMine;
            if (speed_ != 3 && ((card && (cardPause_ == 0 || (cardPause_ == 1 && isLocal(e.player)))) ||
                                (table && cardPause_ != 2) || (drawnMine && cardPause_ != 2) ||
                                (e.kind == ti::EventKind::ObjectiveRevealed && cardPause_ != 2))) {
                holding_ = true;
                heldKind_ = e.kind;
            }
            if (!e.text.empty()) {
                FeedLine f;
                f.text = e.text;
                for (char& ch : f.text)
                    if (ch == '\n') ch = ' ';  // (0.81.0: Absol's card texts have line breaks - one feed line)
                f.player = e.player;
                f.kind = e.kind;
                f.time = now;
                f.system = e.system;
                feed_.push_back(f);
                while (feed_.size() > 300) feed_.pop_front();
                if (fogOn()) {  // (0.89.88: the Log screen of a fog game)
                    fogLog_.push_back(f.text);
                    while (fogLog_.size() > 6000) fogLog_.pop_front();
                }
            }
            started.push_back(std::move(e));
            continue;
        }
        // (0.91.0) the end-of-turn step switched off in Options: "End turn", answered for the person
        if (engine_.waiting() && isLocal(engine_.decision().player) && engine_.decision().tag == ti::Tag::EndTurn && !endTurnStep_ &&
            !(client_ && resyncPending_)) {
            ti::Answer a;
            a.picks = {1};
            const int index = engine_.answerCount(), seat = engine_.decision().player;
            if (engine_.answer(a)) {
                ++unsavedAnswers_;
                absorbEvents();
                counted(index, seat, a);
                continue;
            }
        }
        if (!engine_.waiting() || personAnswers(engine_.decision().player) || client_) {  // a person answers (hot-seat: any of them)
            if (engine_.waiting())
                logx::crumb("round %d, your question (tag %d): %.120s", engine_.game().round, int(engine_.decision().tag),
                            engine_.decision().prompt.c_str());
            break;
        }
        if (!botStep(stepStart)) break;  // (more next frame)
    }
    if (engine_.finished() && unsavedAnswers_ > 0) save();
    return started;
}

bool GameSession::submit(const ti::Answer& a, std::string* err, uint32_t now) {
    (void)now;
    stopBot();  // (0.91.x: nothing thinks about a game that is about to change)
    if (client_ && resyncPending_) {
        if (err) *err = "Catching up with the host's game - a moment.";
        return false;
    }
    const int index = engine_.answerCount(), seat = engine_.waiting() ? engine_.decision().player : -1;
    if (!engine_.answer(a, err)) return false;
    absorbEvents();
    ++unsavedAnswers_;
    counted(index, seat, a);
    save();
    return true;
}

// ---- (0.91.19) a computer player's turn
bool GameSession::botStep(uint32_t stepStart) {
    if (client_ || !engine_.waiting() || personAnswers(engine_.decision().player)) return false;
    // The computer players act.
    const ti::Decision& d = engine_.decision();
    logx::crumb("round %d, answer %d, bot %d (tag %d): %.120s", engine_.game().round, engine_.answerCount(), d.player,
                int(d.tag), d.prompt.c_str());
    // (0.91.x) worked out on the bot thread while the screen goes on; (0.74.0) an A.I. seat plays its options out there
    // (the look-ahead) - all at once now, on its own core
    if (botFor_ != engine_.answerCount()) {
        if (bot_ && !bot_->idle()) bot_->stop();  // (an old job: the game moved on)
        (void)engine_.game().mecatol();  // (filled in here first: the screen and the bot both ask it)
        botFor_ = engine_.answerCount();
        thinkingSeat_ = -1;
        BotThread* bt = bot_.get();
        bot_->start([this, bt] {
            std::unique_ptr<ti::AiThinkJob> job(new ti::AiThinkJob());
            if (job->begin(engine_, aiRng_)) {
                thinkingSeat_ = engine_.decision().player;
                if (!job->run(&bt->cancelled())) return ti::Answer();  // (called off: thrown away)
                thinkingSeat_ = -1;
                return job->answer();
            }
            return ti::aiAnswer(engine_.game(), engine_.decision(), aiRng_);
        });
    }
    ti::Answer a;
    {
        int wait = botWaitMs_;
        if (wait >= 0) wait = std::max(0, wait - int(monotonicMs() - stepStart));  // (this frame's share for the bots)
        if (!bot_->take(wait, a)) return false;  // more next frame
        botFor_ = -1;
        thinkingSeat_ = -1;
    }
    if (personAnswers(d.player)) return false;  // (0.91.27) the friend came back while it thought: their question again
    const int index = engine_.answerCount(), seat = d.player;
    static const bool trace = std::getenv("TI4_BOTTRACE") != nullptr;  // (debugging: every bot answer)
    if (trace) LOG("bot answer %d: seat %d tag %d \"%s\" -> %s", index, seat, int(d.tag), d.prompt.c_str(), a.encode().c_str());
    std::string err;
    if (!engine_.answer(a, &err)) {
        LOG("session: AI answer rejected (%s): %s", d.prompt.c_str(), err.c_str());
        ti::Answer f;
        if (d.kind == ti::DecisionKind::Pick) {
            for (const ti::Option& o : d.options)
                if (o.enabled && int(f.picks.size()) < std::max(1, d.minPick)) f.picks.push_back(o.id);
        } else if (d.kind == ti::DecisionKind::Produce) {
            f.data.assign(ti::kUnitTypes + 1, 0);
            f.data[ti::kUnitTypes] = -1;
        } else if (d.kind == ti::DecisionKind::Tokens) {
            const ti::Player& p = engine_.game().players[d.player];
            f.data = {p.tactic + d.newTokens, p.fleet, p.strategy};
        }
        if (!engine_.answer(f, &err)) {
            LOG("session: fallback rejected too: %s", err.c_str());
            return false;
        }
        a = f;
    }
    ++unsavedAnswers_;
    absorbEvents();
    counted(index, seat, a);
    if (unsavedAnswers_ > 120) save();
    return true;
}

// ---- (0.91.19) online play with friends
void GameSession::setOnline(online::Host* host, online::Client* client, int seat) {
    host_ = host;
    client_ = client;
    onlineSeat_ = seat;
    heldMask_ = 0;
    // (0.91.27) the host's computer plays a dropped friend's seat at Competitive (its own setting, never the game's: only the host
    // answers for them, and its answers travel like a person's)
    for (int q = 0; q < ti::kMaxPlayers; ++q) ti::aiSetSeatLevel(q, host && q != seat && isHumanSeat(q) ? ti::kAiLevelCompetitive : -1);
    viewer_ = seat;
    mine_.clear();
    resyncPending_ = false;
    logHash_ = 0;
    logHashed_ = 0;
}

void GameSession::ownOnline(std::unique_ptr<online::Host> host, std::unique_ptr<online::Client> client, int seat) {
    ownHost_ = std::move(host);
    ownClient_ = std::move(client);
    setOnline(ownHost_.get(), ownClient_.get(), seat);
}

std::string GameSession::onlineName(int seat) const {
    if (seat < 0 || !online()) return std::string();
    if (seat == onlineSeat_) return "You";
    if (host_) return isHumanSeat(seat) ? host_->seatName(seat) : std::string();
    return isHumanSeat(seat) ? client_->nameOf(seat) : std::string();
}

bool GameSession::onlinePresent(int seat) const {
    if (!online() || seat == onlineSeat_ || !isHumanSeat(seat)) return true;
    if (host_) return host_->connected(seat);
    return client_->phase() == online::Client::Phase::Game && client_->present(seat);
}

std::string GameSession::onlineLost() const {
    if (!client_) return std::string();
    const online::Client::Phase ph = client_->phase();
    if (ph != online::Client::Phase::Lost && ph != online::Client::Phase::Refused) return std::string();
    return client_->reason().empty() ? std::string("The connection to the host was lost.") : client_->reason();
}

void GameSession::sendChat(const std::string& text) {
    if (host_) host_->chat(onlineSeat_, text);
    else if (client_) client_->chat(text);
    else return;
    noteOnline("You: " + text);
    logChat("You: " + text);
}

void GameSession::keepAlive(uint32_t now) {
    if (!online()) return;
    // (whatever the screen shows - the menu, a card waiting for A - the game goes on: what arrived counts, the host's computer
    // players answer, and the connection is kept)
    const uint32_t start = monotonicMs();
    onlineAdvance(now);
    for (int guard = 0; guard < 400 && host_ && botStep(start); ++guard) onlineAdvance(now);
}

int GameSession::waitingForRemote() const {
    if (!online() || !engine_.waiting()) return -1;
    const int p = engine_.decision().player;
    return p != onlineSeat_ && personAnswers(p) ? p : -1;
}

bool GameSession::canTakeBack() const {
    if (!online() || !engine_.waiting() || (client_ && resyncPending_)) return false;
    const ti::Decision& d = engine_.decision();
    return d.tag == ti::Tag::DealResponse && d.targetPlayer == onlineSeat_ && d.player != onlineSeat_ && personAnswers(d.player) &&
           takeBackSent_ != engine_.answerCount();
}

void GameSession::takeBack() {
    if (!canTakeBack()) return;
    if (host_) {
        takeBackAt(engine_.answerCount(), onlineSeat_);
        return;
    }
    takeBackSent_ = engine_.answerCount();
    client_->takeBack(engine_.answerCount());  // (the host answers for them; it comes back as the host's answer)
    noteOnline("You take back your offer...");
}

bool GameSession::takeBackAt(int index, int seat) {
    if (!host_ || !engine_.waiting() || index != engine_.answerCount()) return false;  // (answered meanwhile: too late)
    const ti::Decision& d = engine_.decision();
    if (d.tag != ti::Tag::DealResponse || d.targetPlayer != seat || d.player == seat) return false;
    stopBot();
    ti::Answer a;
    a.picks = {0};
    a.data = {ti::kDealTakeBack};
    const int who = d.player;
    std::string err;
    if (!engine_.answer(a, &err)) return false;
    ++unsavedAnswers_;
    absorbEvents();
    counted(index, who, a);
    return true;
}

bool GameSession::onlineHeld(int seat) const {
    if (!online() || seat < 0 || seat == onlineSeat_ || !isHumanSeat(seat)) return false;
    if (host_) return !host_->connected(seat);
    return client_->phase() == online::Client::Phase::Game && client_->presenceKnown() && !client_->present(seat);
}

void GameSession::noteHeldSeats() {
    if (client_ && client_->phase() != online::Client::Phase::Game) return;  // (our own link is down: nothing to tell)
    uint8_t now = 0;
    for (int q = 0; q < engine_.game().numPlayers && q < 8; ++q)
        if (onlineHeld(q)) now = uint8_t(now | (1u << q));
    if (now == heldMask_) return;
    for (int q = 0; q < engine_.game().numPlayers && q < 8; ++q) {
        const bool was = (heldMask_ >> q) & 1, is = (now >> q) & 1;
        if (was == is) continue;
        std::string name = onlineName(q);
        if (name.empty()) name = "A friend";
        const std::string who = name + " (" + ti::playerName(engine_.game(), q) + ")";
        noteOnline(is ? who + " dropped out: a Competitive computer player plays for them until they're back."
                      : who + " is back and plays their seat again.");
    }
    heldMask_ = now;
}

namespace {
inline uint64_t fnvBytes(uint64_t h, const void* p, size_t n) {
    const unsigned char* c = static_cast<const unsigned char*>(p);
    for (size_t i = 0; i < n; ++i) h = (h ^ c[i]) * 1099511628211ull;
    return h;
}
template <class T>
inline uint64_t fnvInt(uint64_t h, T v) {
    const int64_t x = int64_t(v);  // (a fixed size and order on every computer)
    unsigned char b[8];
    for (int i = 0; i < 8; ++i) b[i] = static_cast<unsigned char>((uint64_t(x) >> (8 * i)) & 0xff);
    return fnvBytes(h, b, 8);
}
}  // namespace

uint64_t GameSession::fingerprint() {
    const ti::Game& g = engine_.game();
    if (g.log.size() < logHashed_) logHash_ = 0, logHashed_ = 0;  // (a new game, a load: from the start)
    if (!logHashed_ && !logHash_) logHash_ = 1469598103934665603ull;
    for (; logHashed_ < g.log.size(); ++logHashed_) {
        const std::string& l = g.log[logHashed_];
        logHash_ = fnvBytes(logHash_, l.data(), l.size());
        logHash_ = fnvBytes(logHash_, "\n", 1);
    }
    uint64_t h = fnvInt(1469598103934665603ull, engine_.answerCount());
    h = fnvInt(h, g.round);
    h = fnvInt(h, int(g.phase));
    for (const ti::Player& p : g.players) {
        h = fnvInt(h, p.vp);
        h = fnvInt(h, p.tradeGoods);
        h = fnvInt(h, p.commodities);
        h = fnvInt(h, p.tactic);
        h = fnvInt(h, p.fleet);
        h = fnvInt(h, p.strategy);
        h = fnvInt(h, p.techs.size());
        for (int16_t t : p.techs) h = fnvInt(h, t);
        h = fnvInt(h, p.actionCards.size());
        h = fnvInt(h, p.secrets.size());
    }
    for (const ti::PlanetState& pl : g.planets) {
        h = fnvInt(h, pl.owner);
        h = fnvInt(h, pl.exhausted);
        for (const ti::Force& f : pl.units) h = fnvBytes(fnvBytes(h, f.n, sizeof f.n), f.dmg, sizeof f.dmg);
    }
    for (const ti::SystemState& sy : g.systems)
        for (const ti::Force& f : sy.space) h = fnvBytes(fnvBytes(h, f.n, sizeof f.n), f.dmg, sizeof f.dmg);
    return h ^ (logHash_ * 0x9E3779B97F4A7C15ull);
}

void GameSession::noteOnline(const std::string& text) {
    FeedLine f;
    f.text = text;
    f.kind = EventKind::Warning;
    feed_.push_back(f);
    while (feed_.size() > 300) feed_.pop_front();
    onlineNotes_.push_back(text);
    while (onlineNotes_.size() > 6) onlineNotes_.pop_front();
    ++onlineNoteCount_;
}

void GameSession::requestResync() {
    if (!client_ || resyncPending_) return;
    resyncPending_ = true;
    ++resyncs_;
    LOG("session: online - this game came out different from the host's at answer %d: asking for the host's", engine_.answerCount());
    client_->requestResync(engine_.answerCount());
}

void GameSession::counted(int index, int seat, const ti::Answer& a) {
    if (host_) host_->broadcast(index, seat, a, fingerprint());
    else if (client_ && seat == onlineSeat_) {
        mine_[index] = {a.encode(), fingerprint()};
        client_->sendAnswer(index, a);
    }
}

void GameSession::onlineAdvance(uint32_t now) {
    if (host_) {
        host_->poll(now);
        for (const std::string& n : host_->takeNotices()) noteOnline(n);
        noteHeldSeats();
        for (const online::ChatLine& c : host_->takeChat()) {
            noteOnline(host_->seatName(c.seat) + ": " + c.text);
            logChat(host_->seatName(c.seat) + ": " + c.text);
        }
        for (int seat : host_->takeResyncs()) host_->sendGame(seat);
        for (const online::RemoteAnswer& t : host_->takeTakeBacks()) takeBackAt(t.index, t.seat);
        for (const online::RemoteAnswer& r : host_->takeAnswers()) {
            if (r.index != engine_.answerCount() || !engine_.waiting() || engine_.decision().player != r.seat) {
                // out of step: theirs went on differently (or the answer came twice) - their game again, from here
                host_->refuse(r.seat, r.index, "out of step with the host's game");
                host_->sendGame(r.seat);
                continue;
            }
            if (engine_.decision().tag == ti::Tag::DealResponse && r.answer.data.size() == 1 && r.answer.data[0] == ti::kDealTakeBack) {
                host_->refuse(r.seat, r.index, "only the one who made the offer can take it back");  // (0.91.27)
                host_->sendGame(r.seat);
                continue;
            }
            stopBot();
            std::string err;
            if (!engine_.answer(r.answer, &err)) {
                host_->refuse(r.seat, r.index, err);
                host_->sendGame(r.seat);
                continue;
            }
            ++unsavedAnswers_;
            absorbEvents();
            counted(r.index, r.seat, r.answer);
        }
        return;
    }
    if (!client_) return;
    client_->poll(now);
    for (const std::string& n : client_->takeNotices()) noteOnline(n);
    noteHeldSeats();
    for (const online::ChatLine& c : client_->takeChat()) {
        const std::string who = client_->nameOf(c.seat);
        noteOnline((who.empty() ? std::string("Someone") : who) + ": " + c.text);
        logChat((who.empty() ? std::string("Someone") : who) + ": " + c.text);
    }
    std::string text;
    if (client_->takeGame(text)) {
        std::string err;
        if (!loadText(text, &err)) noteOnline("The host's game could not be read here (" + err + ").");
        else save();
    }
    for (const online::HostAnswer& h : client_->takeAnswers()) {
        if (resyncPending_) continue;  // (the host's whole game is on its way)
        const int count = engine_.answerCount();
        if (h.index < count) {  // one of ours: the host's copy confirms it
            auto it = mine_.find(h.index);
            if (it == mine_.end() || it->second.first != h.answer.encode() || it->second.second != h.hash) {
                requestResync();
                continue;
            }
            mine_.erase(mine_.begin(), std::next(it));
            continue;
        }
        if (h.index > count || !engine_.waiting()) {
            requestResync();
            continue;
        }
        stopBot();
        std::string err;
        if (!engine_.answer(h.answer, &err)) {
            requestResync();
            continue;
        }
        ++unsavedAnswers_;
        absorbEvents();
        if (fingerprint() != h.hash) requestResync();
        if (unsavedAnswers_ > 120) save();
    }
}
