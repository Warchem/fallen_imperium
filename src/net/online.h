// (0.91.19) Online play with friends: what the host's and the friends' computers say to each other (over net::Conn).
//
// Every computer runs the whole game; only answers travel. The host plays every computer player and is the one copy that
// counts: a friend sends the answers of their own seat, the host checks each against the rules and sends every answer that
// counts - people's and computer players' - to everyone, in order, with a fingerprint of the game after it. A friend whose
// game comes out different (it never should) gets the host's whole game again.
//
// Joining: the friend's game sends Hello (protocol, version, the code's PIN, a name); the host answers Welcome (their seat) or
// Refuse (why: wrong code, another version, the game is full). Before the game starts the host sends Lobby lines (who has
// joined); when it starts, Game (the whole saved game: setup and answers). A friend who comes back after dropping out gets
// their seat and the game again.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>

#include "engine/engine.h"
#include "net/upnp.h"
#include "net/net.h"

namespace online {

constexpr int kProtocol = 1;
// (0.91.31, owner 2026-12-14: "Friends picking their own faction in the lobby") a faction choice: the faction (-1 random) and,
// for the Council Keleres, whose home they take (-1 random); its name as the lobby shows it
struct FactionChoice {
    int faction = -1, home = -1;
    bool operator==(const FactionChoice& o) const { return faction == o.faction && home == o.home; }
};
std::string factionChoiceName(const FactionChoice& c);

// (0.91.35, owner 2026-12-15: "a faction draft for the whole group as an option") the host's choice in the lobby: instead of each
// person picking, everyone drafts - players + 3 factions on offer, a random seat first, then round the table (seat 1, 2, ...); the
// last to pick is the speaker. The host picks for the computer seats.
struct DraftState {
    bool on = false;          // the host chose a group draft (the lobby's faction picking is off)
    bool running = false;     // the draft has begun (or is done)
    std::vector<int> order;   // the seats in picking order
    std::vector<int> offer;   // the factions on offer
    std::vector<int> picks;   // per place in `order`: the faction taken (-1 not yet)
    int current() const;      // the place picking now (order.size() when done)
    bool done() const { return running && current() >= int(order.size()); }
    int pickOf(int seat) const;  // the faction that seat took (-1)
    // can `faction` be taken now: on offer, not taken, and the Council Keleres still with a home (one of the Mentak, the Xxcha and
    // the Argent Flight left out of the game - the Keleres can't come after all three, nor the last of them after the Keleres)
    bool canTake(int faction) const;
};

// kPick (0.91.23): a friend's choices in the lobby ("color=<id>"; 0.91.31: "faction=<id>&home=<id>", "ready=0|1"; 0.91.35: "draft=<id>"
// - the faction the friend takes in the group draft), before the start
// kTakeBack (0.91.27): a friend takes back the offer another person is answering ("index=<the question's answer number>")
enum MsgType : uint8_t { kHello = 1, kWelcome, kRefuse, kLobby, kGame, kAnswer, kAnswerRefused, kResync, kChat, kPing, kBye, kPick, kTakeBack };

// "key=value" lines (values: one line, printable)
std::string kv(const std::vector<std::pair<std::string, std::string>>& items);
std::map<std::string, std::string> parseKv(const std::string& body);
std::string cleanName(const std::string& s);  // printable, at most 24 characters

// The invite code: digits only (typed with the number keys, a D-pad or the Steam Deck's keyboard) - the host's IPv4 address,
// the game's PIN and a check digit; the port follows after a dash when it isn't the usual one. 17 digits, shown in fours.
std::string makeCode(const std::string& ipv4, int port, int pin);
bool readCode(const std::string& text, std::string& ipv4, int& port, int& pin);  // spaces and dashes ignored
std::string spaced(const std::string& code);  // "1234 5678 9012 3456 7"
int newPin();                                 // 0 - 999999, from the clock and the system's randomness

struct RemoteAnswer {
    int seat = -1;
    int index = -1;  // the answer's number in the game (Engine::answerCount() before it)
    ti::Answer answer;
};
struct HostAnswer {
    int index = -1;
    int seat = -1;
    ti::Answer answer;
    uint64_t hash = 0;
};
struct ChatLine {
    int seat = -1;
    std::string text;
};

class Host {
public:
    Host();
    ~Host();
    bool open(int port, const std::string& version, std::string* err);
    int port() const;
    int pin() const { return pin_; }
    // the seats friends take, in order, with what the lobby shows for each ("Sol"); the host's own seat and label
    void setSeats(const std::vector<int>& seats, const std::vector<std::string>& labels, int hostSeat, const std::string& hostLabel);
    void setHostName(const std::string& name) { hostName_ = cleanName(name); }  // (the lobby and the friends' screens show it)
    // (0.91.23, owner 2026-12-14: "the host determined player color rather than the actual players") every seat's colour (-1 the
    // next free one at the start), as the host set them up; a friend's pick in the lobby changes theirs - not to another person's
    // colour; a computer seat with it takes the friend's old one. The game starts with colors().
    void setColors(const std::vector<int>& colors) { colors_ = colors; }
    // (0.91.29, "Another night: Continue online game brings the same group back to where they stopped") a saved game goes on:
    // each friend's seat is kept for the name that played it (they get it back by joining with that name; a friend named
    // differently this time takes a seat nobody has come for), and the colours are the game's.
    void continueWith(const std::map<int, std::string>& names);
    // (0.91.31, owner 2026-12-14: "playing across the internet without an app like tailscale") ask the router to open the port
    // for friends over the internet, and find this home's internet address (in the background; kept open while this host is)
    void openInternet();
    upnp::Result internet() const;
    // (0.91.31) every seat's faction as set up (computer seats too), and the choices friends have (empty: none - Twilight's
    // Fall deals its kings); a friend's pick changes theirs (not another person's faction; a computer seat with it takes the
    // friend's old one). Friends say Ready; the host starts once every friend is here and ready.
    void setFactions(const std::vector<FactionChoice>& perSeat, const std::vector<FactionChoice>& options);
    const std::vector<FactionChoice>& factions() const { return facs_; }
    bool ready(int seat) const { return ready_.count(seat) > 0; }
    bool allReady() const;
    bool continuing() const { return continuing_; }
    // (0.91.35) the group draft: the host's choice (before it begins), then the order and the offer the host's screen made, the
    // picks (a friend's comes in kPick; the host's own and the computer seats' through draftPick), or back to the lobby
    void setDraft(bool on);
    void beginDraft(const std::vector<int>& order, const std::vector<int>& offer);
    bool draftPick(int seat, int faction);  // false: not that seat's turn, or the faction can't be taken
    void stopDraft();
    const DraftState& draft() const { return draft_; }
    const std::vector<int>& colors() const { return colors_; }
    const std::vector<int>& seats() const { return seats_; }
    void poll(uint32_t nowMs);

    bool started() const { return started_; }
    bool seatTaken(int seat) const;    // a friend has it (connected now or not)
    bool connected(int seat) const;    // that friend is connected now
    bool allSeated() const;            // every friend's seat is taken and connected
    std::string seatName(int seat) const;
    std::vector<std::string> lobbyLines() const;

    // the game's whole saved text (setup and answers so far), asked for when a friend needs the game: at the start, when they
    // come back, when theirs came out different
    void setGameSource(std::function<std::string()> f) { gameSource_ = std::move(f); }
    void start();  // the game begins: each friend gets it
    void broadcast(int index, int seat, const ti::Answer& a, uint64_t hash);
    void refuse(int seat, int index, const std::string& why);
    void sendGame(int seat);  // that friend's game again (a resync)
    std::vector<RemoteAnswer> takeAnswers();
    std::vector<int> takeResyncs();  // seats that asked for the game again
    std::vector<RemoteAnswer> takeTakeBacks();  // (0.91.27) offers friends took back: seat + the question's index (no answer)
    void chat(int fromSeat, const std::string& text);  // to everyone (the host's own lines too)
    std::vector<ChatLine> takeChat();
    std::vector<std::string> takeNotices();  // "Ana joined", "Ana dropped out" ...
    void close();

private:
    struct Peer;
    void handle(Peer& p, const net::Message& m, uint32_t now);
    void sendLobby();
    std::unique_ptr<net::Listener> listener_;
    std::vector<std::unique_ptr<Peer>> peers_;
    std::vector<int> seats_;
    std::vector<std::string> labels_;
    int hostSeat_ = -1;
    std::string hostLabel_, hostName_, version_;
    std::function<std::string()> gameSource_;
    bool started_ = false;
    int pin_ = 0;
    uint32_t lastPing_ = 0;
    std::vector<RemoteAnswer> answers_;
    std::vector<int> resyncs_;
    std::vector<RemoteAnswer> takeBacks_;
    std::vector<ChatLine> chat_;
    std::vector<std::string> notices_;
    std::map<int, std::string> names_;  // seat -> the friend's name (kept when they drop out)
    std::vector<int> colors_;           // per seat (0.91.23)
    bool continuing_ = false;           // (0.91.29)
    std::unique_ptr<upnp::Opener> opener_;  // (0.91.31)
    std::vector<FactionChoice> facs_, facOptions_;  // (0.91.31)
    std::set<int> ready_;
    DraftState draft_;  // (0.91.35)
    void pickFaction(int seat, FactionChoice c);
    std::string seatLabel(int seat, size_t friendIndex) const;
    void pickColor(int seat, int color);
};

class Client {
public:
    Client();
    ~Client();
    bool connect(const std::string& host, int port, int pin, const std::string& name, const std::string& version, std::string* err);
    void poll(uint32_t nowMs);

    enum class Phase { Connecting, Lobby, Game, Refused, Lost };
    Phase phase() const { return phase_; }
    const std::string& reason() const { return reason_; }  // Refused / Lost: why
    int seat() const { return seat_; }
    const std::vector<std::string>& lobbyLines() const { return lobby_; }
    // who plays each seat played by a person, as the host last said ("" not known), and whether they are connected now
    std::string nameOf(int seat) const;
    bool present(int seat) const;
    // (0.91.23) every seat's colour as the host last said (-1 the next free one; empty: not said yet), and this friend's pick
    const std::vector<int>& colors() const { return colors_; }
    bool presenceKnown() const { return lobbySeen_; }  // (0.91.27) the host has said who is here at least once
    bool coloursFixed() const { return coloursFixed_; }  // (0.91.29) a game going on: the colours are the game's
    bool personAt(int seat) const { return names_.count(seat) > 0 || people_.count(seat) > 0; }  // (a person plays it: their colour can't be taken)
    void pickColor(int color);
    // (0.91.31) every seat's faction as the host said, the choices offered (empty: none), who is ready; my pick and my Ready
    const std::vector<FactionChoice>& factions() const { return facs_; }
    const std::vector<FactionChoice>& factionOptions() const { return facOptions_; }
    bool readyAt(int seat) const { return ready_.count(seat) > 0; }
    void pickFaction(const FactionChoice& c);
    void setReady(bool on);
    const DraftState& draft() const { return draft_; }  // (0.91.35) the group draft as the host last said
    void draftPick(int faction);
    void takeBack(int index);  // (0.91.27) take back my offer that question index asks about
    bool takeGame(std::string& saveText);  // a whole game to load (the start, or again after a resync)
    std::vector<HostAnswer> takeAnswers();
    std::vector<ChatLine> takeChat();
    std::vector<std::string> takeNotices();
    void sendAnswer(int index, const ti::Answer& a);
    void requestResync(int index);
    void chat(const std::string& text);
    void close();

private:
    std::unique_ptr<net::Conn> conn_;
    Phase phase_ = Phase::Connecting;
    std::string reason_, name_, version_, game_;
    int seat_ = -1, pin_ = 0;
    bool haveGame_ = false, helloSent_ = false;
    uint32_t lastPing_ = 0, lastHeard_ = 0;
    std::vector<std::string> lobby_, notices_;
    std::map<int, std::string> names_;
    std::map<int, bool> present_;
    std::vector<int> colors_;
    std::set<int> people_;  // (0.91.23) the seats people play, as the host said
    bool lobbySeen_ = false;
    bool coloursFixed_ = false;
    std::vector<FactionChoice> facs_, facOptions_;  // (0.91.31)
    std::set<int> ready_;
    DraftState draft_;  // (0.91.35)
    std::vector<HostAnswer> answers_;
    std::vector<ChatLine> chat_;
};

}  // namespace online
