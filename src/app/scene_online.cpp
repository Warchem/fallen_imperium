// (0.91.19) Online game: host a game for friends on other computers, join a friend's, your name, how it works.
//
// The host sets the game up on the New Game screen (online mode: seats can be a friend's), then waits in the lobby with the
// invite codes until every friend has joined; the game starts on every computer at once. A friend types the host's code (the
// number keys, or the pad on the screen with a controller or the Steam Deck), waits in the host's lobby, and their game starts
// when the host's does. Nothing needs typing but digits and a name, so a controller is enough.
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <memory>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/league_ui.h"
#include "app/title_ui.h"
#include "audio/audio.h"
#include "core/log.h"
#include "engine/data.h"
#include "engine/query.h"
#include "engine/rng.h"
#include "game/session.h"
#include "gfx/font.h"
#include "net/net.h"
#include "net/online.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/menu_page.h"
#include "ui/icons.h"
#include "app/keyboard.h"
#include "ui/pcolors.h"
#include "game/profile.h"
#include "ui/theme.h"
#include "ui/widgets.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);

namespace {
using kbd::Keyboard;
using kbd::codeShown;

// ---------------------------------------------------------------- your name, where online games are saved
std::string defaultName() {
    const char* v = std::getenv("USERNAME");  // (Windows)
    if (!v || !*v) v = std::getenv("USER");    // (Linux; the Steam Deck's is "deck")
    std::string n;
    for (const char* p = v ? v : ""; *p && n.size() < 16; ++p)
        if (std::isalnum(static_cast<unsigned char>(*p)) || *p == ' ' || *p == '-' || *p == '.') n += *p;
    if (n.empty() || n == "deck" || n == "root" || n == "user" || n == "User") return "Commander";
    n[0] = char(std::toupper(static_cast<unsigned char>(n[0])));
    return n;
}
std::string myName(App& app) {
    const std::string n = online::cleanName(app.settings().get("online_name"));
    return n.empty() ? defaultName() : n;
}
std::string onlineSavePath(const char* file) {  // next to savegame.ti4
    const std::string& p = GameSession::savePath();
    const size_t slash = p.find_last_of("/\\");
    return (slash == std::string::npos ? std::string() : p.substr(0, slash + 1)) + file;
}
// (0.91.29, "Continue online game") who played which seat in the host's online game: online-host.people beside its save, a
// line "<seat> <name>" per friend, written when the game starts (the engine's save has no names)
const char* kHostSave = "online-host.ti4";
const char* kHostPeople = "online-host.people";
void savePeople(const std::map<int, std::string>& names) {
    std::ofstream out(onlineSavePath(kHostPeople), std::ios::trunc);
    for (const auto& n : names) out << n.first << ' ' << n.second << '\n';
}
std::map<int, std::string> loadPeople() {
    std::map<int, std::string> names;
    std::ifstream in(onlineSavePath(kHostPeople));
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        int seat = -1;
        std::string name;
        ls >> seat;
        std::getline(ls, name);
        name = online::cleanName(name);
        if (seat >= 0 && seat < 8 && !name.empty()) names[seat] = name;
    }
    return names;
}
std::string namesList(const std::map<int, std::string>& names) {
    std::vector<std::string> v;
    for (const auto& n : names) v.push_back(n.second);
    std::string out;
    for (size_t i = 0; i < v.size(); ++i) out += (i == 0 ? "" : i + 1 == v.size() ? " and " : ", ") + v[i];
    return out;
}

// what kind of network an address is on (the lobby says which code is for which friends)
std::string whereLabel(const std::string& ip) {
    unsigned a = 0, b = 0;
    std::sscanf(ip.c_str(), "%u.%u", &a, &b);
    if (a == 100 && b >= 64 && b <= 127) return "Tailscale";
    if (a == 26) return "Radmin VPN";
    if (a == 25) return "Hamachi";
    if (a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168)) return "Local network (or ZeroTier)";
    return "This computer's own internet address";
}
// the digits typed so far as a code is shown: "3377 7002 5971 8442 1-27400"
// (0.91.43) the faction guide's summary, difficulty and style (as the New Game window shows them), for the join screen's window
namespace {
struct GuideBlurb {
    const char* key;
    const char* difficulty;
    const char* tags;
    const char* text;
};
#include "app/gen/faction_blurbs.inc"
const GuideBlurb* onlineBlurbOf(int f) {
    if (f < 0) return nullptr;
    for (const GuideBlurb& b : kGuideBlurbs)
        if (!std::strcmp(b.key, ti::kFactions[f].key)) return &b;
    return nullptr;
}
}  // namespace
// (0.91.23) a colour as the lobby shows it: a disc in the colour (its finish over it) and its name; -1: "Auto"
void colourChip(Canvas& c, int x, int y, int colour, int maxW) {
    if (colour >= 0) {
        pcolours::Finish fin(c, pcolours::around(float(x + 7), float(y + 7), 8.f, 8.f), colour, uint32_t(colour) * 7u);
        c.fillCircle(float(x + 7), float(y + 7), 6.5f, pcolours::base(colour));
    } else
        c.ring(float(x + 7), float(y + 7), 6.f, 1.5f, theme::dim, 220);
    drawText(c, FONT_SM, x + 18, y, fitText(FONT_SM, colour >= 0 ? pcolours::info(colour).brief : "Auto", maxW - 18), theme::text);
}

// a few wrapped lines, centred
int drawLines(Canvas& c, const FontData& f, int x, int y, int w, const std::string& text, uint32_t colour, int lineH) {
    for (const std::string& l : wrapText(f, text, w)) {
        drawTextAligned(c, f, x, y, w, Align::Center, l, colour);
        y += lineH;
    }
    return y;
}

// ---------------------------------------------------------------- How it works
class OnlineHelpScene : public Scene {
public:
    void update(App& app, const Input& in, uint32_t) override {
        if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Menu)) app.pop();
    }
    bool animating() const override { return titleScreenAnimated(); }
    void draw(App&, Canvas& c, uint32_t now) override {
        titleScreenBackdrop(c, now);
        std::unique_ptr<menupage::Page> pg;
        Rect r{40, 50, 560, 384};
        if (holo::on()) {
            pg.reset(new menupage::Page(c, "Online game \xC2\xB7 How it works"));
            const Rect in = pg->panel(720);
            r = Rect{in.x - 14, in.y - 10, in.w + 28, in.h + 20};
        } else {
            drawTextAligned(c, FONT_LG, 0, 18, 640, Align::Center, "Playing online", theme::gold);
            titleScreenPanel(c, r, 12);
        }
        struct Para {
            const char* head;
            const char* text;
        };
        static const Para kParas[] = {
            {"Experimental", "One player hosts on their computer and up to seven friends join. Windows, Linux and Steam Deck play "
                             "together; everyone needs the same version."},
            {"At home", "On the same network nothing needs setting up: the host picks Host a game, the friends Join a game and type "
                        "the code on the host's screen. The first time, Windows may ask to let the game use the network: allow it on "
                        "private networks."},
            {"Over the internet", "The host's router is asked to open the way (UPnP). If it can't, open TCP port 27360 in its settings - "
                                  "or everyone uses Tailscale or ZeroTier."},
            // (0.91.35, owner 2026-12-15: "a faction draft for the whole group as an option")
            {"Factions", "Friends pick their own faction and colour in the lobby - or the host presses X there for a faction draft: "
                         "everyone takes turns picking from players + 3."},
            {"Playing", "Each person answers their own questions. A deal to a friend waits for them (START takes it back). "
                        "MENU > Chat to type to everyone or send a quick message. No undo online."},
            {"Dropping out", "If a friend's connection drops, a computer player plays their seat until they Join a game again with the "
                             "same code and name. If the host leaves, the game stops for everyone."},
            {"Another night", "The host picks Continue online game: the game goes on where it stopped. Friends Join a game with the new "
                              "code and the name they played with."},
        };
        int y = r.y + (pg ? 7 : 12);
        for (const Para& p : kParas) {
            if (pg) holo::label(c, r.x + 18, y + 1, p.head);
            else drawText(c, FONT_SMB, r.x + 18, y, p.head, theme::gold);
            y += pg ? 14 : 16;
            for (const std::string& l : wrapText(FONT_SM, keyText(p.text), r.w - 36)) {
                drawText(c, FONT_SM, r.x + 18, y, l, theme::text);
                y += 15;
            }
            y += 5;
        }
        if (pg) pg->hints({{"B", "Back"}});
        else drawHintBar(c, {{"B", "Back"}});
    }
};

// ---------------------------------------------------------------- the host's lobby
// (0.91.31, owner 2026-12-14: "Friends picking their own faction in the lobby") the factions a friend can pick, by name: those the
// game could deal with its modules (as the engine's own pool), the Council Keleres with each home; none with Twilight's Fall
std::vector<online::FactionChoice> factionOptions(const ti::Setup& s) {
    using namespace ti;
    std::vector<online::FactionChoice> out;
    if (s.modules & kModTwilight) return out;
    std::vector<int> fs;
    for (int f = 0; f < kFactionCount; ++f) {
        const Source src = kFactions[f].source;
        if (src == Source::ThundersEdge && (!(s.modules & kModThundersEdge) || !std::strcmp(kFactions[f].key, "obsidian"))) continue;
        if (src == Source::Discordant && (!(s.modules & kModDiscordant) || !factionInPool(f, s.dsLevel))) continue;
        if (src == Source::BlueReverie && (!(s.modules & kModBlueReverie) || !brInPool(f, s.brLevel, s.brMask))) continue;
        if (src == Source::TwilightsFall) continue;
        fs.push_back(f);
    }
    std::sort(fs.begin(), fs.end(), [](int a, int b) { return std::strcmp(factionShortName(a), factionShortName(b)) < 0; });
    const int keleres = findFaction("keleres");
    for (int f : fs) {
        out.push_back({f, -1});
        if (f == keleres)
            for (const char* k : {"mentak", "xxcha", "argent"}) out.push_back({f, findFaction(k)});
    }
    return out;
}

// (0.91.23) every seat's colour as the game will give them (the engine's own rule: the picks, then the next free classic colour in
// seat order), so the lobby shows real colours and a friend's pick can swap with a computer seat's
std::vector<int> seatColours(const ti::Setup& s) {
    const int n = s.players;
    std::vector<int> col(size_t(n), -1);
    std::vector<bool> taken(size_t(ti::kPlayerColours), false);
    for (int i = 0; i < n && i < int(s.colors.size()); ++i) {
        const int c = s.colors[size_t(i)];
        if (c >= 0 && c < ti::kPlayerColours && !taken[size_t(c)]) col[size_t(i)] = c, taken[size_t(c)] = true;
    }
    if (s.human >= 0 && s.human < n && col[size_t(s.human)] < 0 && s.humanColor >= 0 && s.humanColor < ti::kPlayerColours &&
        !taken[size_t(s.humanColor)])
        col[size_t(s.human)] = s.humanColor, taken[size_t(s.humanColor)] = true;
    for (int i = 0, next = 0; i < n; ++i) {
        if (col[size_t(i)] >= 0) continue;
        while (next < 8 && taken[size_t(next)]) ++next;
        col[size_t(i)] = next < 8 ? next : 0;
        if (next < 8) taken[size_t(next)] = true;
    }
    return col;
}

// (0.91.35, owner 2026-12-15: "a faction draft for the whole group as an option") the group draft on the League's draft screen
// what each seat is called there: the person's name, or "Computer 1", "Computer 2" ... in seat order
std::vector<std::string> draftNames(int players, const std::function<bool(int)>& person, const std::function<std::string(int)>& nameOf) {
    std::vector<std::string> out;
    int bots = 0;
    for (int q = 0; q < players; ++q) {
        const std::string n = person(q) ? nameOf(q) : std::string();
        out.push_back(!n.empty() ? n : person(q) ? "Seat " + std::to_string(q + 1) : "Computer " + std::to_string(++bots));
    }
    return out;
}
leagueui::DraftView draftView(const online::DraftState& d, int me, const std::vector<std::string>& names, int sel) {
    leagueui::DraftView v;
    v.title = "Faction draft";
    v.subtitle = "A random seat picks first, then round the table; the last to pick is the speaker";
    v.offerNote = "players + 3, at random";
    for (size_t i = 0; i < d.order.size(); ++i) {
        leagueui::DraftSeat st;
        const int q = d.order[i];
        st.you = q == me;
        st.name = q >= 0 && q < int(names.size()) ? names[size_t(q)] : "Seat " + std::to_string(q + 1);
        st.faction = i < d.picks.size() ? d.picks[i] : -1;
        v.order.push_back(st);
    }
    v.current = d.current();
    v.done = d.done();
    v.offer = d.offer;
    v.sel = sel;
    for (int f : d.offer)
        if (std::find(d.picks.begin(), d.picks.end(), f) == d.picks.end() && !d.canTake(f)) v.blocked.push_back(f);
    return v;
}
// the highlight over the offer (3, 4 or 5 across, as the screen lays it out), past the factions already taken
int draftMove(const online::DraftState& d, int sel, const Input& in) {
    const int m = int(d.offer.size());
    if (!m) return 0;
    auto free = [&](int i) { return std::find(d.picks.begin(), d.picks.end(), d.offer[size_t(i)]) == d.picks.end(); };
    const int cols = m <= 9 ? 3 : m <= 16 ? 4 : 5;
    int s = std::max(0, std::min(m - 1, sel)), dir = 0;
    if (in.pressed(Btn::Right)) s = (s + 1) % m, dir = 1;
    if (in.pressed(Btn::Left)) s = (s + m - 1) % m, dir = -1;
    if (in.pressed(Btn::Down)) s = s + cols < m ? s + cols : s % cols, dir = 1;
    if (in.pressed(Btn::Up)) s = s - cols >= 0 ? s - cols : std::min(m - 1, (m - 1) / cols * cols + s % cols), dir = -1;
    if (dir) audio::play(audio::Sfx::Toggle);
    if (free(s)) return s;
    for (int k = 1; k < m; ++k) {
        const int i = ((s + (dir < 0 ? -k : k)) % m + m) % m;
        if (free(i)) return i;
    }
    return s;
}

class HostLobbyScene : public Scene {
public:
    HostLobbyScene(const ti::Setup& s, std::vector<int> friends, std::vector<std::string> labels, std::string hostLabel)
        : setup_(s), friends_(std::move(friends)), labels_(std::move(labels)), hostLabel_(std::move(hostLabel)) {}
    // (0.91.29) a saved online game goes on: its seats, its colours, the names that played them
    HostLobbyScene(std::unique_ptr<GameSession> saved, std::map<int, std::string> names)
        : saved_(std::move(saved)), people_(std::move(names)), goingOn_(true) {
        const ti::Game& g = saved_->game();
        setup_ = saved_->engine().setup();
        auto label = [&](int seat) { return "Seat " + std::to_string(seat + 1) + " - " + ti::playerName(g, seat); };
        hostLabel_ = label(setup_.human);
        for (int q = 0; q < setup_.players; ++q)
            if (q != setup_.human && setup_.isHuman(q)) friends_.push_back(q), labels_.push_back(label(q));
    }

    void update(App& app, const Input& in, uint32_t now) override {
        if (!opened_) open(app);
        if (host_) {
            host_->poll(now);
            for (const std::string& n : host_->takeNotices()) {
                notes_.push_back(n);
                if (notes_.size() > 4) notes_.erase(notes_.begin());
            }
            host_->takeChat();
        }
        if (host_ && host_->draft().running) {  // (0.91.35) the group draft
            updateDraft(app, in, now);
            return;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            host_.reset();  // (the friends are told the game closed)
            app.pop();
            return;
        }
        // (0.91.35) X: a faction draft for the whole group, or each person picks their own (remembered for next time)
        if (host_ && draftable_ && (in.pressed(Btn::X) || draftClick_)) {
            host_->setDraft(!host_->draft().on);
            app.settings().set("online_fdraft", host_->draft().on ? "1" : "0");
            app.settings().save();
            audio::play(audio::Sfx::Toggle);
        }
        draftClick_ = false;
        // (0.91.29) a game going on can start without everyone: the computer plays for them until they join
        if ((in.pressed(Btn::A) || in.pressed(Btn::Start)) && host_ && ((host_->allSeated() && host_->allReady()) || saved_)) {
            if (host_->draft().on && !saved_) beginDraft();
            else start(app);
        }
    }
    bool animating() const override { return true; }
    // (0.91.35, the onlinedraft test) the group draft as the host has it, and the host's seat
    const online::DraftState* testDraft(int* hostSeat) const {
        if (hostSeat) *hostSeat = setup_.human;
        return host_ ? &host_->draft() : nullptr;
    }

    void draw(App&, Canvas& c, uint32_t now) override {
        if (host_ && host_->draft().running) {  // (0.91.35) the group draft
            drawDraftScreen(c, now);
            return;
        }
        titleScreenBackdrop(c, now);
        if (host_ && holo::on()) {
            drawLobbyPc(c, now);
            return;
        }
        if (holo::on()) menupage::Page pg(c, "Online game \xC2\xB7 Your lobby", "Back", 31);
        else drawTextAligned(c, FONT_LG, 0, 16, 640, Align::Center, saved_ ? "Continue your online game" : "Invite your friends", theme::gold);
        if (!host_) {
            const Rect r{80, 120, 480, 150};
            titleScreenPanel(c, r, 12);
            drawTextAligned(c, FONT_MDB, r.x, r.y + 16, r.w, Align::Center, "The game can't be opened to friends", theme::red);
            drawLines(c, FONT_SM, r.x + 20, r.y + 46, r.w - 40, error_, theme::text, 16);
            drawHintBar(c, {{"B", "Back"}});
            return;
        }
        const std::vector<Shown> shown = shownCodes(now);
        const Rect top{40, 44, 560, 40 + int(shown.size()) * 40};
        titleScreenPanel(c, top, 12);
        drawTextAligned(c, FONT_SM, top.x, top.y + 10, top.w, Align::Center,
                        "Your friends choose Online game > Join a game and type this code:", theme::text);
        int y = top.y + 32;
        if (codes_.empty())
            drawTextAligned(c, FONT_SM, top.x, y + 48, top.w, Align::Center, "No network found on this computer. Is it connected?", theme::red);
        for (const Shown& sh : shown) {
            if (sh.code) drawTextAligned(c, FONT_LG, top.x, y, top.w, Align::Center, online::spaced(sh.big), sh.bigCol);
            else drawTextAligned(c, FONT_MDB, top.x, y + 4, top.w, Align::Center, sh.big, sh.bigCol);
            drawTextAligned(c, FONT_XS, top.x, y + 24, top.w, Align::Center, fitText(FONT_XS, sh.small, top.w - 16), sh.smallCol);
            y += 40;
        }
        // the seats
        const int rows = 1 + int(friends_.size());
        const int rowH = rows >= 6 ? 20 : 24;  // (0.91.31: a big game's seats closer together, under the internet code)
        const Rect mid{100, top.y + top.h + 10, 440, 34 + rows * rowH};
        titleScreenPanel(c, mid, 12);
        drawTextAligned(c, FONT_SMB, mid.x, mid.y + 8, mid.w, Align::Center,
                        saved_ ? "Round " + std::to_string(saved_->game().round) + " \xC2\xB7 friends join with the same name as last time"
                        : host_->draft().on ? std::string("Seats played by people \xC2\xB7 a faction draft for everyone at the start")
                                            : std::string("Seats played by people \xC2\xB7 friends pick their faction and colour"),
                        theme::dim);
        y = mid.y + 30;
        auto row = [&](int seat, const std::string& label, const std::string& who, uint32_t dot, uint32_t whoCol) {
            c.fillCircle(float(mid.x + 18), float(y + 8), 5.f, dot);
            drawText(c, FONT_SMB, mid.x + 30, y, fitText(FONT_SMB, label, 168), theme::text);
            drawText(c, FONT_SM, mid.x + 204, y + 1, fitText(FONT_SM, who, 138), whoCol);
            const std::vector<int>& cols = host_->colors();  // (0.91.23) the colour each person plays
            if (seat >= 0 && seat < int(cols.size())) colourChip(c, mid.x + 348, y + 1, cols[size_t(seat)], 84);
            y += rowH;
        };
        // (0.91.31) the factions as they stand (friends pick theirs), and who is ready
        auto liveLabel = [&](int seat, const std::string& fallback) {
            const std::vector<online::FactionChoice>& fc = host_->factions();
            if (host_->draft().on && seat >= 0) return "Seat " + std::to_string(seat + 1) + " - faction draft";  // (0.91.35)
            return seat >= 0 && seat < int(fc.size()) ? "Seat " + std::to_string(seat + 1) + " - " + online::factionChoiceName(fc[size_t(seat)]) : fallback;
        };
        row(setup_.human, liveLabel(setup_.human, hostLabel_), name_ + " (you, the host)", theme::green, theme::text);
        int waiting = 0, choosing = 0;
        for (size_t i = 0; i < friends_.size(); ++i) {
            const int s = friends_[i];
            const std::string lab = liveLabel(s, labels_[i]);
            const bool rdy = saved_ || host_->ready(s);
            if (host_->connected(s) && !rdy) ++choosing;
            if (host_->connected(s)) row(s, lab, host_->seatName(s) + (rdy ? " \xE2\x9C\x93" : " - choosing"), rdy ? theme::green : rgb(240, 200, 90),
                                         rdy ? theme::text : theme::dim);
            else if (host_->seatTaken(s) && saved_ && !host_->started())  // (0.91.29: kept for the name that played it)
                row(s, lab, host_->seatName(s) + " - not here yet", rgb(90, 96, 112), theme::faint), ++waiting;
            else if (host_->seatTaken(s)) row(s, lab, host_->seatName(s) + " (dropped out)", rgb(240, 180, 80), rgb(240, 180, 80)), ++waiting;
            else {
                const int dots = int(now / 400) % 4;
                row(s, lab, "waiting for a friend" + std::string(size_t(dots), '.'), rgb(90, 96, 112), theme::faint);
                ++waiting;
            }
        }
        y = mid.y + mid.h + 12;
        if (waiting == 0 && choosing > 0)  // (0.91.31) friends pick their faction and colour, then say Ready
            drawTextAligned(c, FONT_SM, 0, y + 2, 640, Align::Center,
                            choosing == 1 ? "Everyone is here: 1 friend is still choosing (faction, colour, then Ready)"
                                          : "Everyone is here: " + std::to_string(choosing) + " friends are still choosing (faction, colour, then Ready)",
                            theme::dim);
        else if (waiting == 0) drawTextAligned(c, FONT_MDB, 0, y, 640, Align::Center, keyText(saved_ ? "Everyone is here: press A to go on" : "Everyone is ready: press A to start"), theme::green);
        else if (saved_)
            drawTextAligned(c, FONT_SM, 0, y + 2, 640, Align::Center,
                            keyText("A goes on now: the computer plays for anyone not here until they join"), theme::dim);
        else
            drawTextAligned(c, FONT_SM, 0, y + 2, 640, Align::Center,
                            waiting == 1 ? "Waiting for 1 friend" : "Waiting for " + std::to_string(waiting) + " friends", theme::dim);
        y += 24;
        for (const std::string& n : notes_) {
            drawTextAligned(c, FONT_XS, 0, y, 640, Align::Center, n, theme::cyan);
            y += 13;
        }
        if (!error_.empty()) drawTextAligned(c, FONT_SM, 0, y + 4, 640, Align::Center, error_, theme::red);
        std::vector<std::pair<std::string, std::string>> hints;
        if ((waiting == 0 && choosing == 0) || saved_)
            hints.push_back({"A", saved_ ? "Go on with the game" : host_->draft().on ? "Start the draft" : "Start the game"});
        if (draftable_) {  // (0.91.35)
            hints.push_back({"X", host_->draft().on ? "Faction draft: on" : "Faction draft: off"});
        }
        hints.push_back({"B", "Cancel"});
        drawHintBar(c, hints);
        if (draftable_) {  // the line under the seats says it too, and a click on it switches
            const std::string t = host_->draft().on ? "Factions: a draft for the whole group when the game starts (X: each picks their own)"
                                                    : "Factions: each person picks their own (X: a draft for the whole group)";
            const int w = textWidth(FONT_XS, t) + 16;
            const Rect b{320 - w / 2, mid.y + mid.h - 1, w, 14};
            drawTextAligned(c, FONT_XS, b.x, b.y, b.w, Align::Center, t, host_->draft().on ? theme::gold : theme::faint);
            hits::addAction(b, [this] { draftClick_ = true; });  // (0.91.43: a click only - pointing at it switched it, owner's video)
        }
    }

    // the codes: (0.91.31) over the internet first - the router asked to open the way - then the home networks'
    struct Shown {
        std::string big, small;
        uint32_t bigCol, smallCol;
        bool code;
    };
    std::vector<Shown> shownCodes(uint32_t now) const {
        std::vector<Shown> shown;
        const upnp::Result inet = host_->internet();
        const std::string fwd = "TCP port " + std::to_string(inet.externalPort > 0 ? inet.externalPort : host_->port());
        switch (inet.kind) {
            case upnp::Result::Kind::Working:
                shown.push_back({"Over the internet: asking your router" + std::string(size_t(now / 400 % 4), '.'),
                                 "Friends at home can join already with the code below", theme::dim, theme::faint, false});
                break;
            case upnp::Result::Kind::Opened:
                shown.push_back({online::makeCode(inet.publicIp, inet.externalPort, host_->pin()),
                                 "Over the internet - your router opened the way by itself (" + fwd + ")", theme::gold, theme::green, true});
                break;
            case upnp::Result::Kind::ByHand:
                shown.push_back({online::makeCode(inet.publicIp, inet.externalPort, host_->pin()),
                                 "Over the internet - once " + fwd + " is open to " + (inet.localIp.empty() ? std::string("this computer") : inet.localIp) +
                                     " in your router's settings",
                                 theme::gold, rgb(240, 180, 80), true});
                break;
            case upnp::Result::Kind::SharedAddress:
                shown.push_back({"Not reachable over the internet", "Your provider shares this address with other homes: friends far away use Tailscale or ZeroTier",
                                 rgb(240, 180, 80), theme::faint, false});
                break;
            default:
                shown.push_back({"No internet address found", "Friends far away: Tailscale or ZeroTier (How it works)", theme::dim, theme::faint, false});
                break;
        }
        for (const auto& code : codes_)
            if (!(inet.kind == upnp::Result::Kind::Opened || inet.kind == upnp::Result::Kind::ByHand) ||
                code.second != online::makeCode(inet.publicIp, inet.externalPort, host_->pin()))
                shown.push_back({code.second, code.first, theme::gold, theme::faint, true});
        if (shown.size() > 3 && friends_.size() >= 4) shown.resize(3);  // (room for the seats of a big game)
        return shown;
    }
    // (the PC interface, board Online game: your lobby) the codes and how it works at the left, every seat at the right, Start in the
    // console
    void drawLobbyPc(Canvas& c, uint32_t now) {
        menupage::Page pg(c, saved_ ? "Online game \xC2\xB7 Go on" : "Online game \xC2\xB7 Your lobby", "Close the lobby");
        const int W = pg.W, gap = 10, x0 = pg.in.x, w = pg.in.w, lw = (w - gap) * 53 / 100;
        const Rect L{x0, pg.in.y, lw, pg.in.h}, R{x0 + lw + gap, pg.in.y, w - lw - gap, pg.in.h};
        // ---- the codes
        const std::vector<Shown> shown = shownCodes(now);
        const int rowC = 47, ch = 48 + int(shown.size()) * rowC + (codes_.empty() ? 20 : 0);
        const Rect C{L.x, L.y, L.w, ch};
        holo::glass(c, C, 1, 0, 232);
        holo::label(c, C.x + 14, C.y + 10, "Invite code", true);
        const std::string say = "Friends choose Online game > Join a game and type this code:";
        drawText(c, FONT_SM, C.x + 14, C.y + 24, textWidth(FONT_SM, say) <= C.w - 28 ? say : "Friends join with this code (Join a game):", theme::text);
        int y = C.y + 45;
        for (const Shown& sh : shown) {
            const std::string code = sh.code ? online::spaced(sh.big) : sh.big;
            const FontData& f = !sh.code ? (textWidth(FONT_MDB, code + "...") <= C.w - 28 ? FONT_MDB : FONT_SMB) : textWidth(FONT_LG, code) <= C.w - 28 ? FONT_LG : FONT_MDB;
            drawText(c, f, C.x + 14, y + (sh.code ? 0 : 4), fitText(f, code, C.w - 28), sh.code ? theme::text : sh.bigCol);
            c.fillCircle(float(C.x) + 18.f, float(y) + 31.f, 3.f, sh.smallCol == theme::faint ? (sh.code ? holo::tint() : theme::dim) : sh.smallCol);
            menupage::words(c, FONT_XS, C.x + 27, y + 24, C.w - 41, sh.small, sh.smallCol == theme::faint ? theme::dim : sh.smallCol, 1);
            y += rowC;
        }
        if (codes_.empty()) drawText(c, FONT_SM, C.x + 14, y, "No network found on this computer. Is it connected?", theme::red);
        // ---- what happens, and how it works
        const Rect H{L.x, C.y + C.h + gap, L.w, L.y + L.h - C.y - C.h - gap};
        holo::glass(c, H, 0, 0, 232);
        int hy = H.y + 10;
        const int hb = H.y + H.h - 8;
        if (!notes_.empty() && H.h > 50) {
            holo::label(c, H.x + 14, hy, "In the lobby");
            hy += 16;
            for (const std::string& n : notes_)
                if (hy + 14 <= hb) drawText(c, FONT_XS, H.x + 14, hy, fitText(FONT_XS, n, H.w - 28), holo::tintText()), hy += 14;
            hy += 6;
        }
        if (hy + 34 <= hb) {
            holo::label(c, H.x + 14, hy, "How it works");
            hy += 17;
            const std::string how[] = {saved_ ? "Friends join with the same name as last time; the computer plays for anyone not here until they join."
                                       : host_->draft().on ? "When you start, everyone drafts: a random seat picks first, then round the table."
                                                           : "Friends pick their own faction and colour here, then say Ready.",
                                       "If a friend drops out, a computer player keeps their seat until they join again with the same code and name.",
                                       "Friends at home use the same code. Far away and it won't connect? Tailscale or ZeroTier.",
                                       "Another night: Continue online game, and friends join with the new code."};
            for (const std::string& s : how) {
                const int need = int(wrapText(FONT_SM, s, H.w - 38).size()) * 16;
                if (hy + need > hb) break;
                c.fillRect(H.x + 14, hy + 2, 3, 13, holo::tint(), 150);
                hy = menupage::words(c, FONT_SM, H.x + 24, hy, H.w - 38, s, rgb(200, 212, 226), 0, 16) + 6;
            }
        }
        // ---- the seats
        holo::glass(c, R, 1, 0, 232);
        holo::label(c, R.x + 14, R.y + 10, "Seats", true);
        drawTextAligned(c, FONT_XS, R.x, R.y + 9, R.w - 12, Align::Right,
                        saved_ ? "round " + std::to_string(saved_->game().round) : std::to_string(setup_.players) + " players \xC2\xB7 " + std::to_string(setup_.vpGoal) + " points", theme::dim);
        const int n = setup_.players, foot = draftable_ ? 40 : 6, rh = std::min(48, (R.h - 28 - foot) / std::max(1, n));
        const std::vector<int>& cols = host_->colors();
        const std::vector<online::FactionChoice>& fc = host_->factions();
        int waiting = 0, choosing = 0;
        for (int q = 0; q < n; ++q) {
            const Rect r{R.x + 8, R.y + 26 + q * rh, R.w - 16, rh - 3};
            const bool host = q == setup_.human, pal = isFriend(q);
            const int col = q < int(cols.size()) ? cols[size_t(q)] : -1;
            if (host) holo::row(c, r, false);
            holo::rule(c, r.x, r.x + r.w, r.y + r.h + 1, 30);
            c.fillRect(r.x, r.y, 4, r.h, col >= 0 ? pcolours::base(col) : theme::border);
            std::string who = host ? name_ + " (you, the host)" : pal ? "" : "Computer", state;
            uint32_t sc = theme::faint;
            if (host) state = "READY", sc = theme::green;
            else if (pal) {
                const bool rdy = saved_ || host_->ready(q);
                if (host_->connected(q)) who = host_->seatName(q), state = rdy ? "READY" : "PICKING", sc = rdy ? theme::green : holo::trim(), choosing += !rdy;
                else if (host_->seatTaken(q) && saved_ && !host_->started()) who = host_->seatName(q), state = "NOT HERE YET", ++waiting;
                else if (host_->seatTaken(q)) who = host_->seatName(q), state = "DROPPED OUT", sc = rgb(240, 180, 80), ++waiting;
                else who = "Waiting for a friend" + std::string(size_t(now / 400U % 4U), '.'), state = "WAITING", ++waiting;
            }
            std::string fac = host_->draft().on ? "faction draft" : q < int(fc.size()) ? online::factionChoiceName(fc[size_t(q)]) : "";
            const int f = !host_->draft().on && q < int(fc.size()) ? fc[size_t(q)].faction : -1;
            const int is = std::min(24, r.h - 6), ix = r.x + 11, iy = r.y + (r.h - is) / 2;
            if (f >= 0) drawFactionIcon(c, f, ix, iy, is);
            else {
                c.ring(float(ix) + float(is) / 2.f, float(iy) + float(is) / 2.f, float(is) / 2.f - 2.f, 1.2f, theme::border);
                drawTextAligned(c, FONT_SMB, ix, iy + (is - FONT_SMB.lineHeight) / 2, is, Align::Center, "?", theme::dim);
            }
            const int tx = ix + is + 8, sw = state.empty() ? 0 : capsWidth(FONT_CAP, state, 1.f) + 10, tw = r.x + r.w - 8 - sw - tx;
            const bool two = rh >= 34;
            const int ty = r.y + (r.h - (two ? 31 : 16)) / 2;
            drawText(c, FONT_SMB, tx, ty, fitText(FONT_SMB, who, tw), host || pal ? theme::text : theme::dim);
            if (two) drawText(c, FONT_XS, tx, ty + 16, fitText(FONT_XS, "Seat " + std::to_string(q + 1) + (fac.empty() ? "" : " \xC2\xB7 " + fac) + (col >= 0 ? std::string(" \xC2\xB7 ") + pcolours::info(col).brief : ""), tw), theme::dim);
            if (sw) drawCaps(c, FONT_CAP, r.x + r.w - sw, r.y + (r.h - FONT_CAP.lineHeight) / 2, state, sc, 1.f);
        }
        if (draftable_) {
            const Rect b{R.x + 10, R.y + R.h - 36, R.w - 20, 26};
            holo::button(c, b, host_->draft().on ? "Faction draft for everyone: on" : "Faction draft for everyone: off", "X", host_->draft().on ? holo::Btn_::On : holo::Btn_::Plain);
            hits::addAction(b, [this] { draftClick_ = true; });
        }
        // ---- the console: how far it is, and Start
        const bool go = (waiting == 0 && choosing == 0) || saved_;
        const Rect b{x0 + w - 196, c.height() - 37, 196, 30};
        holo::button(c, b, saved_ ? "Go on" : host_->draft().on ? "Start the draft" : "Start the game", "A", go ? holo::Btn_::Primary : holo::Btn_::Off, true);
        if (go) hits::addButton(b, Btn::A);
        std::string s;
        uint32_t col = theme::dim;
        if (!error_.empty()) s = error_, col = theme::red;
        else if (waiting) s = waiting == 1 ? "Waiting for 1 friend" : "Waiting for " + std::to_string(waiting) + " friends", col = holo::trim();
        else if (choosing) s = choosing == 1 ? "Everyone is here: 1 friend is still choosing" : "Everyone is here: " + std::to_string(choosing) + " friends are still choosing", col = holo::trim();
        else s = "Everyone is ready", col = theme::green;
        drawTextAligned(c, FONT_SMB, 0, c.height() - 28, W, Align::Center, fitText(FONT_SMB, s, W - 2 * 210), col);
        {
            const int bx = x0 + 4, kw = holo::keyWidth("B");
            holo::key(c, bx, c.height() - 28, "B");
            const int tw = drawText(c, FONT_SM, bx + kw + 6, c.height() - 29, "Cancel", theme::dim);
            hits::addButton(Rect{bx - 4, c.height() - 34, kw + tw + 14, 26}, Btn::B);
        }
    }

private:
    // (0.91.35) the group draft: a random seat first, then round the table; players + 3 factions from the game's pool
    void beginDraft() {
        const int n = setup_.players;
        ti::Rng r(uint64_t(setup_.seed) ^ 0xD4AF7ull);
        const int first = int(r.below(uint32_t(n)));
        std::vector<int> order, pool;
        for (int k = 0; k < n; ++k) order.push_back((first + k) % n);
        const int keleres = ti::findFaction("keleres");
        for (const online::FactionChoice& fc : factionOptions(setup_))  // (the Keleres as New Game deals them: Extra rules)
            if (fc.home < 0 && (fc.faction != keleres || (setup_.extras & 2))) pool.push_back(fc.faction);
        r.shuffle(pool);
        pool.resize(std::min(pool.size(), size_t(n + 3)));
        std::sort(pool.begin(), pool.end(), [](int a, int b) { return std::strcmp(ti::factionShortName(a), ti::factionShortName(b)) < 0; });
        host_->beginDraft(order, pool);
        draftSel_ = draftMove(host_->draft(), 0, Input());
        botDue_ = 0;
        LOG("online: the faction draft begins (%d players, seat %d first)", n, first + 1);
    }
    bool isFriend(int seat) const { return std::find(friends_.begin(), friends_.end(), seat) != friends_.end(); }
    void updateDraft(App& app, const Input& in, uint32_t now) {
        const online::DraftState& d = host_->draft();
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {  // back to the lobby
            host_->stopDraft();
            notes_.push_back("The draft was stopped.");
            if (notes_.size() > 4) notes_.erase(notes_.begin());
            return;
        }
        draftSel_ = draftMove(d, draftSel_, in);
        if (d.done()) {
            bool all = true;  // (a friend who dropped out during the draft: the computer plays for them until they join again)
            for (int s : friends_) all &= host_->seatTaken(s);
            if ((in.pressed(Btn::A) || in.pressed(Btn::Start)) && all) start(app);
            return;
        }
        const int seat = d.order[size_t(d.current())];
        if (seat == setup_.human) {  // the host's own pick
            if (in.pressed(Btn::A) && draftSel_ >= 0 && draftSel_ < int(d.offer.size()))
                audio::play(host_->draftPick(seat, d.offer[size_t(draftSel_)]) ? audio::Sfx::Confirm : audio::Sfx::Back);
            return;
        }
        if (isFriend(seat)) {  // a friend picks on their own screen; one who dropped out: A lets the computer pick for them
            if (host_->connected(seat) || !in.pressed(Btn::A)) return;
        } else {  // a computer seat: a moment to watch (A hurries it)
            if (!botDue_) botDue_ = now + 700;
            if (in.pressed(Btn::A) || in.held(Btn::A)) botDue_ = std::min(botDue_, now + 120);
            if (int32_t(now - botDue_) < 0) return;
        }
        std::vector<int> left;
        for (int f : d.offer)
            if (d.canTake(f)) left.push_back(f);
        if (left.empty()) return;
        ti::Rng r(uint64_t(setup_.seed) * 977u + uint64_t(d.current()) * 7919u);
        host_->draftPick(seat, left[size_t(r.below(uint32_t(left.size())))]);
        audio::play(audio::Sfx::Toggle);
        botDue_ = 0;
        draftSel_ = draftMove(host_->draft(), draftSel_, Input());
    }
    void drawDraftScreen(Canvas& c, uint32_t now) {
        const online::DraftState& d = host_->draft();
        const std::vector<std::string> names = draftNames(
            setup_.players, [&](int q) { return q == setup_.human || isFriend(q); },
            [&](int q) { return q == setup_.human ? name_ : host_->seatName(q); });
        leagueui::DraftView v = draftView(d, setup_.human, names, draftSel_);
        if (d.done()) {
            bool all = true;
            for (int s : friends_) all &= host_->seatTaken(s);
            v.subtitle = "Everyone has picked \xC2\xB7 " + names[size_t(d.order.back())] + " is the speaker";
            v.hints = {{"A", all ? "Start the game" : "Waiting for everyone"}, {"B", "Stop the draft"}};
        } else {
            const int seat = d.order[size_t(d.current())];
            if (seat == setup_.human) v.hints = {{"D-PAD", "Choose"}, {"A", "Take it"}, {"B", "Stop the draft"}};
            else if (isFriend(seat) && host_->connected(seat)) v.hints = {{"D-PAD", "Look"}, {"B", "Stop the draft"}};
            else if (isFriend(seat)) {
                v.subtitle = names[size_t(seat)] + " dropped out: wait for them to join again, or let the computer pick";
                v.hints = {{"A", "Computer picks for " + names[size_t(seat)]}, {"B", "Stop the draft"}};
            } else v.hints = {{"A", "Hurry"}, {"B", "Stop the draft"}};
        }
        leagueui::drawBackdrop(c, now);
        leagueui::setPickTarget(&draftSel_);
        leagueui::drawDraft(c, v, now);
        leagueui::setPickTarget(nullptr);
    }
    void open(App& app) {
        opened_ = true;
        name_ = myName(app);
        std::unique_ptr<online::Host> h(new online::Host());
        std::string err;
        int port = 0;
        const char* tp = std::getenv("TI4_ONLINE_PORT");  // (tests)
        const int firstPort = tp ? std::atoi(tp) : net::kDefaultPort;
        for (int p = firstPort; p < firstPort + 10 && !port; ++p)  // (another game hosting here already: the next)
            if (h->open(p, TI4_VERSION, &err)) port = p;
        if (!port) {
            error_ = "Nothing can connect to this computer: " + err;
            LOG("online: hosting failed: %s", err.c_str());
            return;
        }
        h->setSeats(friends_, labels_, setup_.human, hostLabel_);
        h->setHostName(name_);
        h->openInternet();  // (0.91.31: the router asked to open the way for friends over the internet - in the background)
        h->setColors(seatColours(setup_));  // (0.91.23) every seat's colour; friends pick theirs in the lobby
        {  // (0.91.31) every seat's faction as set up, and the choices friends have
            std::vector<online::FactionChoice> per(size_t(setup_.players));
            for (int q = 0; q < setup_.players; ++q) {
                if (q < int(setup_.factions.size())) per[size_t(q)].faction = setup_.factions[size_t(q)];
                if (q < int(setup_.tribunii.size())) per[size_t(q)].home = setup_.tribunii[size_t(q)];
                if (saved_) per[size_t(q)] = online::FactionChoice{saved_->game().players[size_t(q)].faction, -1};
            }
            h->setFactions(per, saved_ ? std::vector<online::FactionChoice>() : factionOptions(setup_));
        }
        draftable_ = !saved_ && !factionOptions(setup_).empty();  // (0.91.35: not Twilight's Fall - it deals its kings)
        if (draftable_ && app.settings().get("online_fdraft") == "1") h->setDraft(true);
        if (saved_) {  // (0.91.29) the game's own colours, and each seat kept for the name that played it
            std::vector<int> cols;
            for (const ti::Player& pl : saved_->game().players) cols.push_back(pl.color);
            h->setColors(cols);
            h->continueWith(people_);
        }
        for (const std::string& ip : net::localAddresses()) {
            const std::string code = online::makeCode(ip, port, h->pin());
            if (!code.empty() && codes_.size() < 4) codes_.push_back({whereLabel(ip) + " - " + ip, code});
        }
        // (a virtual LAN app's code first: that is the one friends far away need)
        std::stable_sort(codes_.begin(), codes_.end(), [](const auto& a, const auto& b) {
            return (a.first.rfind("Local", 0) == 0 ? 1 : 0) < (b.first.rfind("Local", 0) == 0 ? 1 : 0);
        });
        LOG("online: hosting on port %d, %d friends' seats, %d addresses", port, int(friends_.size()), int(codes_.size()));
        host_ = std::move(h);
    }
    void start(App& app) {
        std::unique_ptr<GameSession> gs;
        if (saved_) {  // (0.91.29) the saved game goes on, with whoever is here
            gs = std::move(saved_);
        } else {
            setup_.colors = host_->colors();  // (0.91.23: the friends' own colours)
            const std::vector<online::FactionChoice>& fc = host_->factions();  // (0.91.31: and factions)
            setup_.factions.resize(size_t(setup_.players), -1);
            setup_.tribunii.resize(size_t(setup_.players), -1);
            for (int q = 0; q < setup_.players && q < int(fc.size()); ++q) {
                setup_.factions[size_t(q)] = fc[size_t(q)].faction;
                setup_.tribunii[size_t(q)] = fc[size_t(q)].home;
            }
            const online::DraftState& d = host_->draft();
            if (d.done()) {  // (0.91.35) the group draft's picks; the last to pick is the speaker (a Keleres player picks a home in the game)
                for (int q = 0; q < setup_.players; ++q) {
                    setup_.factions[size_t(q)] = d.pickOf(q);
                    setup_.tribunii[size_t(q)] = -1;
                }
                setup_.speaker = d.order.back();
            }
            gs.reset(new GameSession());
            gs->setSavePath(onlineSavePath(kHostSave));
            if (!gs->startNew(setup_)) {
                error_ = "The game could not start: " + gs->engine().crashMessage();
                return;
            }
        }
        std::map<int, std::string> names;  // (0.91.29) who played which seat, for another night
        for (int s : friends_)
            if (host_->seatTaken(s)) names[s] = host_->seatName(s);
        savePeople(names);
        GameSession* raw = gs.get();
        host_->setGameSource([raw] { return raw->engine().saveText(); });
        const bool goingOn = goingOn_;
        gs->ownOnline(std::move(host_), nullptr, setup_.human);
        if (goingOn) {
            std::string err;
            raw->loadSaved(&err);  // (again, now online: this computer sees the game as the host's seat)
        }
        raw->hostLink()->start();
        LOG("online: the game %s (%d players, %d answers)", goingOn ? "goes on" : "starts", setup_.players, raw->engine().answerCount());
        app.pop();  // this lobby
        if (!goingOn) app.pop();  // the New Game screen it came from
        app.push(makeGameScene(std::move(gs)));
    }

    ti::Setup setup_;
    std::unique_ptr<GameSession> saved_;  // (0.91.29) a saved online game to go on with, until it starts
    std::map<int, std::string> people_;   // ...and who played its seats
    bool goingOn_ = false;
    std::vector<int> friends_;
    std::vector<std::string> labels_;
    std::string hostLabel_, name_, error_;
    std::unique_ptr<online::Host> host_;
    std::vector<std::pair<std::string, std::string>> codes_;  // (where, the code)
    std::vector<std::string> notes_;
    bool opened_ = false;
    bool draftable_ = false, draftClick_ = false;  // (0.91.35)
    int draftSel_ = 0;
    uint32_t botDue_ = 0;
};

// ---------------------------------------------------------------- joining a friend's game
class JoinScene : public Scene {
public:
    void update(App& app, const Input& in, uint32_t now) override {
        if (first_) {
            first_ = false;
            name_ = myName(app);
            code_ = app.settings().get("online_code");
            for (char& ch : code_)
                if (ch < '0' || ch > '9') ch = 0;
            code_.erase(std::remove(code_.begin(), code_.end(), char(0)), code_.end());
            sel_ = code_.empty() ? 0 : 2;
        }
        if (keys_.open) {
            app.textEntry(true);  // (0.91.35: a real keyboard types too)
            const int r = keys_.update(in);
            if (r > 0) {
                if (keys_.kind == Keyboard::Code) code_ = keys_.text;
                else if (!keys_.text.empty()) {
                    name_ = online::cleanName(keys_.text);
                    app.settings().set("online_name", name_);
                    app.settings().save();
                }
                if (keys_.kind == Keyboard::Code) sel_ = 2;
            }
            return;
        }
        if (client_) {
            client_->poll(now);
            const online::Client::Phase ph = client_->phase();
            if (ph == online::Client::Phase::Refused || ph == online::Client::Phase::Lost) {
                error_ = client_->reason();
                client_.reset();
                return;
            }
            std::string text;
            if (ph == online::Client::Phase::Game && client_->takeGame(text)) {
                begin(app, text);
                return;
            }
            // (0.91.35) the group draft: look over the offer; on your turn A takes the highlighted faction
            if (ph == online::Client::Phase::Lobby && client_->draft().running) {
                const online::DraftState& d = client_->draft();
                draftSel_ = draftMove(d, draftSel_, in);
                const int at = d.current();
                if (!d.done() && d.order[size_t(at)] == client_->seat() && in.pressed(Btn::A) && draftSel_ >= 0 && draftSel_ < int(d.offer.size())) {
                    const int f = d.offer[size_t(draftSel_)];
                    if (d.canTake(f)) client_->draftPick(f);
                    audio::play(d.canTake(f) ? audio::Sfx::Confirm : audio::Sfx::Back);
                }
            }
            // (0.91.31) the lobby: Up / Down - faction or colour; Left / Right - change it; A - Ready (and back)
            else if (ph == online::Client::Phase::Lobby && pickWin_ >= 0) {  // (0.91.43) the faction or colour window
                updatePickWin(in);
                nudge_ = 0;
                nudgeRow_ = -1;
                readyClick_ = false;
                return;
            } else if (ph == online::Client::Phase::Lobby) {
                // (0.91.43) three rows: faction, colour, Ready. Left / Right - the next one; A - a window with them all (on Ready: Ready);
                // START - Ready from anywhere
                const bool canFaction = !client_->factionOptions().empty() && !client_->draft().on;  // (0.91.35: or the draft)
                const bool fixed = client_->coloursFixed();
                const int me = client_->seat();
                const bool ready = client_->readyAt(me);
                const int top = canFaction ? 0 : 1;
                if (ready || fixed) lobbyRow_ = 2;
                else {
                    if (in.pressed(Btn::Up)) lobbyRow_ = std::max(top, lobbyRow_ - 1);
                    if (in.pressed(Btn::Down)) lobbyRow_ = std::min(2, lobbyRow_ + 1);
                    lobbyRow_ = std::max(top, lobbyRow_);
                }
                if (nudgeRow_ >= 0) lobbyRow_ = nudgeRow_;
                const int step = nudge_ ? nudge_ : lobbyRow_ < 2 ? (in.pressed(Btn::Right) ? 1 : in.pressed(Btn::Left) ? -1 : 0) : 0;
                if (step && !ready && !fixed) {
                    if (lobbyRow_ == 0) pickFaction(step);
                    else pickColour(step);
                }
                if (in.pressed(Btn::A) && lobbyRow_ < 2 && !ready && !fixed) openPickWin(lobbyRow_);
                else if ((readyClick_ || in.pressed(Btn::Start) || (in.pressed(Btn::A) && lobbyRow_ == 2)) && !fixed) client_->setReady(!ready);
            }
            nudge_ = 0;
            nudgeRow_ = -1;
            readyClick_ = false;
            if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
                client_.reset();  // (the host is told)
                status_.clear();
            }
            return;
        }
        if (!in.typed().empty()) {  // (the number keys: straight into the code)
            keys_.begin(Keyboard::Code, code_);
            keys_.update(in);
            return;
        }
        const int n = 3;
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            app.pop();
            return;
        }
        if (in.pressed(Btn::Start)) sel_ = 2;
        if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
            error_.clear();
            if (sel_ == 0) keys_.begin(Keyboard::Code, code_);
            else if (sel_ == 1) keys_.begin(Keyboard::Name, name_);
            else connect(app, now);
        }
    }
    bool animating() const override { return true; }

    void draw(App&, Canvas& c, uint32_t now) override {
        if (client_ && client_->phase() == online::Client::Phase::Lobby && client_->draft().running) {  // (0.91.35) the group draft
            const online::DraftState& d = client_->draft();
            const int players = int(d.order.size());
            const std::vector<std::string> names = draftNames(
                players, [&](int q) { return client_->personAt(q) || !client_->nameOf(q).empty(); }, [&](int q) { return client_->nameOf(q); });
            leagueui::DraftView v = draftView(d, client_->seat(), names, draftSel_);
            if (d.done()) {
                v.subtitle = "Everyone has picked \xC2\xB7 waiting for the host to start the game";
                v.hints = {{"B", "Leave"}};
            } else if (d.order[size_t(d.current())] == client_->seat()) v.hints = {{"D-PAD", "Choose"}, {"A", "Take it"}, {"B", "Leave"}};
            else v.hints = {{"D-PAD", "Look"}, {"B", "Leave"}};
            leagueui::drawBackdrop(c, now);
            leagueui::setPickTarget(&draftSel_);
            leagueui::drawDraft(c, v, now);
            leagueui::setPickTarget(nullptr);
            return;
        }
        titleScreenBackdrop(c, now);
        const bool lobbyNow = client_ && client_->phase() == online::Client::Phase::Lobby;  // (0.91.31: then the lobby takes the screen)
        if (lobbyNow && holo::on()) {
            drawLobbyPc(c, now);
            if (pickWin_ >= 0) drawPickWin(c, now);
            return;
        }
        if (holo::on()) menupage::Page pg(c, lobbyNow ? "Online game \xC2\xB7 The lobby" : "Online game \xC2\xB7 Join a game", "Back", 31);
        else drawTextAligned(c, FONT_LG, 0, 30, 640, Align::Center, "Join a game", theme::gold);
        if (!lobbyNow) drawTextAligned(c, FONT_SM, 0, 62, 640, Align::Center, "Type the code your host's screen shows.", theme::dim);
        const Rect r{120, 92, 400, 3 * 46 + 16};
        if (!lobbyNow && holo::on()) {  // (board Join a game) the code and the name in their boxes, Join under them
            const Rect p{r.x, r.y - 4, r.w, 176};
            holo::glass(c, p, 1, 0, 232);
            auto box = [&](int i, int by, const char* label, const std::string& v, const char* empty, const FontData& f) {
                const Rect b{p.x + 18, by, p.w - 36, 30};
                holo::label(c, b.x, by - 15, label, true);
                c.fillRect(b.x, b.y, b.w, b.h, rgb(5, 10, 18), 235);
                c.frameRect(b.x, b.y, b.w, b.h, !client_ && sel_ == i ? holo::tint() : theme::border, !client_ && sel_ == i ? 2 : 1);
                drawText(c, v.empty() ? FONT_SM : f, b.x + 10, b.y + (b.h - (v.empty() ? FONT_SM : f).lineHeight) / 2, fitText(v.empty() ? FONT_SM : f, v.empty() ? empty : v, b.w - 20), v.empty() ? theme::dim : theme::text);
                if (!client_) hits::add(b, [this, i] { sel_ = i; });
            };
            box(0, p.y + 24, "Code from your host", code_.empty() ? "" : codeShown(code_), keyText("Press A, or type the numbers").c_str(), FONT_MDB);
            box(1, p.y + 78, "Your name - what the others see", name_, "", FONT_MDB);
            const Rect j{p.x + 18, p.y + 128, p.w - 36, 32};
            holo::button(c, j, client_ ? "Connecting" : "Join", !client_ && sel_ == 2 ? "A" : "", client_ ? holo::Btn_::Off : holo::Btn_::Primary, true);
            if (!client_ && sel_ == 2) c.frameRect(j.x - 3, j.y - 3, j.w + 6, j.h + 6, holo::tint(), 1);
            if (!client_) hits::add(j, [this] { sel_ = 2; });
        } else if (!lobbyNow) {
            titleScreenPanel(c, r, 12);
            const std::vector<MenuItem> items = {
                {"Invite code", code_.empty() ? keyText("A: type it (or use the number keys)") : codeShown(code_)},
                {"Your name", name_ + "  \xC2\xB7  what the others see"},
                {"Join", client_ ? "Connecting..." : "Connect to the host"}};
            titleScreenMenu(c, Rect{r.x + 12, r.y + 10, r.w - 24, 3 * 46}, items, client_ ? -1 : sel_, now, client_ ? nullptr : &sel_, 46);
        }
        int y = r.y + r.h + 18;
        if (client_) {
            const bool inLobby = client_->phase() == online::Client::Phase::Lobby;
            const Rect s = inLobby ? Rect{90, 70, 460, 360} : Rect{120, y, 400, 150};  // (0.91.31: the lobby over the code - it's done)
            titleScreenPanel(c, s, 12);
            const online::Client::Phase ph = client_->phase();
            if (ph == online::Client::Phase::Connecting)
                drawTextAligned(c, FONT_MDB, s.x, s.y + 16, s.w, Align::Center, "Connecting to " + where_ + std::string(size_t(now / 400 % 4), '.'),
                                theme::cyan);
            else {
                // (0.91.31) your faction and colour: yours to pick while you wait, then Ready
                const int me = client_->seat();
                const bool fixed = client_->coloursFixed();  // (0.91.29: a game going on keeps its seats and colours)
                const bool ready = client_->readyAt(me);
                const bool drafting = client_->draft().on;  // (0.91.35) the factions: a draft for everyone when the host starts
                const bool canFaction = !client_->factionOptions().empty() && !fixed && !drafting;
                drawTextAligned(c, FONT_MDB, s.x, s.y + 8, s.w, Align::Center,
                                fixed ? "You're in! Waiting for the host to go on."
                                : ready ? "Ready! Waiting for the host to start."
                                : drafting ? "You're in! Pick your colour." : "You're in! Pick your faction and colour.",
                                ready || fixed ? theme::green : theme::gold);
                // (0.91.43, owner 2026-12-19: "the faction menu and color menu does not appear for the player joining") pointing at a
                // row selects it, a click (or A) opens its window; the arrows and Ready take a click only (pointing at them pressed them)
                auto rowAt = [&](int row, int y0, const std::string& label, const std::function<int(int, int)>& value) {
                    const bool on = !ready && !fixed && lobbyRow_ == row;
                    const int lw = 96;
                    if (on && holo::on()) holo::row(c, Rect{s.x + 40, y0 - 3, s.w - 80, 20});
                    else if (on) c.fillRoundRect(s.x + 40, y0 - 3, s.w - 80, 20, 6, rgb(60, 50, 20), 160);
                    drawText(c, FONT_SM, s.x + 52, y0, label, on ? theme::gold : theme::dim);
                    const int x0 = s.x + 52 + lw;
                    const int w = value(x0 + 18, y0);
                    if (!ready && !fixed && (row == 1 || canFaction)) {
                        if (pickWin_ < 0) hits::add(Rect{s.x + 40, y0 - 3, s.w - 80, 20}, [this, row]() { lobbyRow_ = row; });
                        drawText(c, FONT_SMB, x0 + 2, y0, "\xE2\x97\x80", on ? theme::gold : theme::faint);
                        drawText(c, FONT_SMB, x0 + 22 + w, y0, "\xE2\x96\xB6", on ? theme::gold : theme::faint);
                        if (pickWin_ < 0) {
                            hits::addAction(Rect{x0, y0 - 3, 18, 20}, [this, row]() { nudge_ = -1, nudgeRow_ = row; }, hits::Light::Round);
                            hits::addAction(Rect{x0 + 18 + w, y0 - 3, 20, 20}, [this, row]() { nudge_ = 1, nudgeRow_ = row; }, hits::Light::Round);
                        }
                    }
                };
                const std::vector<online::FactionChoice>& facs = client_->factions();
                const online::FactionChoice mine = me >= 0 && me < int(facs.size()) ? facs[size_t(me)] : online::FactionChoice{};
                rowAt(0, s.y + 34, "Your faction", [&](int x, int y0) {
                    const std::string n = fitText(FONT_SMB, drafting ? std::string("Drafted when the game starts") : online::factionChoiceName(mine), 200);
                    drawText(c, FONT_SMB, x, y0, n, mine.faction >= 0 && !drafting ? theme::text : drafting ? theme::gold : theme::dim);
                    return textWidth(FONT_SMB, n);
                });
                const std::vector<int>& cols = client_->colors();
                const int col = me >= 0 && me < int(cols.size()) ? cols[size_t(me)] : -1;
                rowAt(1, s.y + 56, "Your colour", [&](int x, int y0) {
                    const int nw = 18 + std::min(120, textWidth(FONT_SM, col >= 0 ? pcolours::info(col).brief : "Auto"));
                    colourChip(c, x, y0, col, nw);
                    return nw;
                });
                if (!fixed) {  // the Ready button (0.91.43: the third row - A on it, START anywhere, or a click)
                    const Rect b{s.x + s.w / 2 - 70, s.y + 80, 140, 24};
                    const bool on = lobbyRow_ == 2 || ready;
                    if (holo::on()) {
                        holo::button(c, b, ready ? "Ready \xE2\x9C\x93" : "Ready?", "", ready ? holo::Btn_::Good : holo::Btn_::Primary);
                        if (on) c.frameRect(b.x - 2, b.y - 2, b.w + 4, b.h + 4, holo::tint(), 1);
                    } else {
                    c.fillRoundRect(b.x, b.y, b.w, b.h, 8, ready ? rgb(30, 70, 40) : rgb(70, 56, 20), 230);
                    c.frameRoundRect(b.x, b.y, b.w, b.h, 8, ready ? theme::green : theme::gold, on ? 2 : 1);
                    }
                    if (!holo::on()) drawTextAligned(c, FONT_SMB, b.x, b.y + 4, b.w, Align::Center, ready ? "Ready \xE2\x9C\x93" : "Ready?", ready ? theme::green : theme::gold);
                    if (pickWin_ < 0) hits::addAction(b, [this]() { readyClick_ = true; });
                }
                int ly = s.y + (fixed ? 84 : 112);
                for (const std::string& l : client_->lobbyLines()) {
                    drawTextAligned(c, FONT_SM, s.x, ly, s.w, Align::Center, fitText(FONT_SM, l, s.w - 20), theme::text);
                    ly += 16;
                    if (ly > s.y + s.h - 16) break;
                }
            }
            if (client_->phase() == online::Client::Phase::Lobby && pickWin_ >= 0) drawPickWin(c, now);  // (0.91.43) its own hint bar
            else if (client_->phase() == online::Client::Phase::Lobby && !client_->coloursFixed()) {
                if (client_->readyAt(client_->seat())) drawHintBar(c, {{"A", "Not ready"}, {"B", "Cancel"}});
                else if (lobbyRow_ == 2) drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Ready"}, {"B", "Cancel"}});
                else drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", lobbyRow_ == 0 ? "All factions" : "All colours"},
                                     {"\xE2\x97\x80\xE2\x96\xB6", "Next"}, {"START", "Ready"}, {"B", "Cancel"}});
            } else drawHintBar(c, {{"B", "Cancel"}});
        } else {
            if (!error_.empty()) drawLines(c, FONT_SM, 100, y, 440, error_, theme::red, 16);
            drawHintBar(c, {{"A", sel_ == 2 ? "Join" : "Change"}, {"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"B", "Back"}});
        }
        if (keys_.open) {
            if (keys_.kind == Keyboard::Code)
                keys_.draw(c, now, "Invite code", "17 digits; if the host's code ends with a dash and more digits, type those too");
            else keys_.draw(c, now, "Your name", "What the other players see");
        }
    }

private:
    // (the PC interface) the friend's lobby: their own faction, colour and Ready at the left, every seat at the right - as the host's
    void drawLobbyPc(Canvas& c, uint32_t now) {
        menupage::Page pg(c, "Online game \xC2\xB7 The lobby", "Leave");
        const int gap = 10, x0 = pg.in.x, w = pg.in.w, lw = (w - gap) * 50 / 100;
        const Rect L{x0, pg.in.y, lw, pg.in.h}, R{x0 + lw + gap, pg.in.y, w - lw - gap, pg.in.h};
        const int me = client_->seat();
        const bool fixed = client_->coloursFixed(), ready = client_->readyAt(me), drafting = client_->draft().on, open = pickWin_ < 0;
        const bool canFaction = !client_->factionOptions().empty() && !fixed && !drafting;
        const std::vector<online::FactionChoice>& facs = client_->factions();
        const std::vector<int>& cols = client_->colors();
        const online::FactionChoice mine = me >= 0 && me < int(facs.size()) ? facs[size_t(me)] : online::FactionChoice{};
        const int col = me >= 0 && me < int(cols.size()) ? cols[size_t(me)] : -1;
        // ---- your seat
        const Rect Y{L.x, L.y, L.w, fixed ? 160 : 214};
        holo::glass(c, Y, 1, 0, 232);
        holo::label(c, Y.x + 14, Y.y + 10, me >= 0 ? "Your seat \xC2\xB7 " + std::to_string(me + 1) : "Your seat", true);
        const std::string say = fixed ? "You're in! Waiting for the host to go on." : ready ? "Ready! Waiting for the host to start." : drafting ? "You're in! Pick your colour." : "You're in! Pick your faction and colour.";
        const FontData& sf = textWidth(FONT_MDB, say) <= Y.w - 28 ? FONT_MDB : FONT_SMB;
        drawText(c, sf, Y.x + 14, Y.y + 26, fitText(sf, say, Y.w - 28), ready || fixed ? theme::green : theme::text);
        auto rowAt = [&](int row, int y, const char* label, const std::string& value, bool can, const std::function<void(int, int)>& sign) {
            const Rect r{Y.x + 10, y, Y.w - 20, 48};
            const bool on = !ready && !fixed && lobbyRow_ == row;
            if (on) holo::row(c, r);
            else c.fillRect(r.x, r.y, r.w, r.h, rgb(5, 10, 18), 150), c.frameRect(r.x, r.y, r.w, r.h, theme::border, 1);
            if (can && open) hits::add(r, [this, row]() { lobbyRow_ = row; });
            sign(r.x + 34, r.y + 24);
            drawText(c, FONT_XS, r.x + 60, r.y + 7, label, theme::dim);
            const int vw = r.w - (can ? 90 : 70);
            const FontData& vf = textWidth(FONT_MDB, value) <= vw ? FONT_MDB : FONT_SMB;
            drawText(c, vf, r.x + 60, r.y + 21, fitText(vf, value, vw), theme::text);
            if (!can) return;
            const Rect a{r.x, r.y, 20, r.h}, b{r.x + r.w - 26, r.y, 26, r.h};
            drawText(c, FONT_SMB, a.x + 7, r.y + 16, "\xE2\x97\x80", on ? holo::tintText() : theme::faint);
            drawText(c, FONT_SMB, b.x + 8, r.y + 16, "\xE2\x96\xB6", on ? holo::tintText() : theme::faint);
            if (!open) return;
            hits::addAction(a, [this, row]() { nudge_ = -1, nudgeRow_ = row; }, hits::Light::Round);
            hits::addAction(b, [this, row]() { nudge_ = 1, nudgeRow_ = row; }, hits::Light::Round);
        };
        rowAt(0, Y.y + 50, "Faction", drafting ? std::string("Drafted when the game starts") : online::factionChoiceName(mine), canFaction && !ready, [&](int cx, int cy) {
            if (mine.faction >= 0 && !drafting) drawFactionIcon(c, mine.faction, cx - 15, cy - 15, 30);
            else drawTextAligned(c, FONT_LG, cx - 15, cy - FONT_LG.lineHeight / 2, 30, Align::Center, "?", theme::dim);
        });
        rowAt(1, Y.y + 103, "Colour", col >= 0 ? std::string(pcolours::info(col).name) : std::string("Auto"), !ready && !fixed, [&](int cx, int cy) {
            if (col < 0) return;
            pcolours::Finish fin(c, pcolours::around(float(cx), float(cy), 12.f, 12.f), col, uint32_t(col) * 7u);
            c.fillCircle(float(cx), float(cy), 11.f, pcolours::base(col));
        });
        if (!fixed) {  // Ready: A on it, START anywhere, or a click
            const Rect b{Y.x + 10, Y.y + Y.h - 44, Y.w - 20, 32};
            const bool on = lobbyRow_ == 2 || ready;
            holo::button(c, b, ready ? "Ready \xE2\x9C\x93" : "Ready", ready || on ? "A" : "START", ready ? holo::Btn_::Good : holo::Btn_::Primary, !ready);
            if (on) c.frameRect(b.x - 3, b.y - 3, b.w + 6, b.h + 6, holo::tint(), 1);
            if (open) hits::addAction(b, [this]() { readyClick_ = true; });
        }
        const Rect H{L.x, Y.y + Y.h + gap, L.w, L.y + L.h - Y.y - Y.h - gap};
        if (H.h > 40) {
            holo::glass(c, H, 0, 0, 232);
            holo::label(c, H.x + 14, H.y + 10, "How it works");
            int hy = H.y + 27;
            const std::string how[] = {fixed ? "This game goes on where it stopped: your seat and colour are the ones you had." : drafting ? "When the host starts, everyone drafts: a random seat picks first, then round the table."
                                                                                                                                        : "The host starts the game when every friend is ready.",
                                       "If you drop out, a computer player keeps your seat until you join again with the same code and name.",
                                       "In the game: Chat is in the game menu."};
            for (const std::string& s : how) {
                const int need = int(wrapText(FONT_SM, s, H.w - 38).size()) * 16;
                if (hy + need > H.y + H.h - 6) break;
                c.fillRect(H.x + 14, hy + 2, 3, 13, holo::tint(), 150);
                hy = menupage::words(c, FONT_SM, H.x + 24, hy, H.w - 38, s, rgb(200, 212, 226), 0, 16) + 6;
            }
        }
        // ---- the seats
        holo::glass(c, R, 1, 0, 232);
        holo::label(c, R.x + 14, R.y + 10, "Seats", true);
        const int n = int(cols.size());
        if (!n) {  // (the host's list hasn't come yet: its lines)
            int y = R.y + 32;
            for (const std::string& l : client_->lobbyLines()) drawText(c, FONT_SM, R.x + 14, y, fitText(FONT_SM, l, R.w - 28), theme::text), y += 18;
        } else {
            drawTextAligned(c, FONT_XS, R.x, R.y + 9, R.w - 12, Align::Right, std::to_string(n) + " players", theme::dim);
        }
        const int rh = std::min(48, (R.h - 34) / std::max(1, n));
        for (int q = 0; q < n; ++q) {
            const Rect r{R.x + 8, R.y + 26 + q * rh, R.w - 16, rh - 3};
            const bool person = client_->personAt(q), you = q == me;
            if (you) holo::row(c, r, false);
            holo::rule(c, r.x, r.x + r.w, r.y + r.h + 1, 30);
            const int qc = cols[size_t(q)];
            c.fillRect(r.x, r.y, 4, r.h, qc >= 0 ? pcolours::base(qc) : theme::border);
            // (the host's own line says so; it is always ready)
            const std::string seatWord = "Seat " + std::to_string(q + 1) + " ";
            bool host = false;
            for (const std::string& l : client_->lobbyLines()) host |= l.compare(0, seatWord.size(), seatWord) == 0 && l.find("(the host)") != std::string::npos;
            const std::string nm = client_->nameOf(q);
            const std::string who = person ? (nm.empty() ? "Waiting for a friend" : nm + (you ? " (you)" : host ? " (the host)" : "")) : "Computer";
            const bool rdy = host || client_->readyAt(q);
            const std::string state = !person ? "" : nm.empty() || (!client_->present(q) && !host && !you) ? "NOT HERE" : rdy ? "READY" : fixed ? "" : "PICKING";
            const uint32_t sc = state == "READY" ? theme::green : state == "PICKING" ? holo::trim() : theme::faint;
            const online::FactionChoice f = q < int(facs.size()) ? facs[size_t(q)] : online::FactionChoice{};
            const int is = std::min(24, r.h - 6), ix = r.x + 11, iy = r.y + (r.h - is) / 2;
            if (f.faction >= 0 && !drafting) drawFactionIcon(c, f.faction, ix, iy, is);
            else {
                c.ring(float(ix) + float(is) / 2.f, float(iy) + float(is) / 2.f, float(is) / 2.f - 2.f, 1.2f, theme::border);
                drawTextAligned(c, FONT_SMB, ix, iy + (is - FONT_SMB.lineHeight) / 2, is, Align::Center, "?", theme::dim);
            }
            const int tx = ix + is + 8, sw = state.empty() ? 0 : capsWidth(FONT_CAP, state, 1.f) + 10, tw = r.x + r.w - 8 - sw - tx;
            const bool two = rh >= 34;
            const int ty = r.y + (r.h - (two ? 31 : 16)) / 2;
            drawText(c, FONT_SMB, tx, ty, fitText(FONT_SMB, who, tw), person ? theme::text : theme::dim);
            if (two) drawText(c, FONT_XS, tx, ty + 16, fitText(FONT_XS, "Seat " + std::to_string(q + 1) + " \xC2\xB7 " + (drafting ? std::string("faction draft") : online::factionChoiceName(f)) + (qc >= 0 ? std::string(" \xC2\xB7 ") + pcolours::info(qc).brief : ""), tw), theme::dim);
            if (sw) drawCaps(c, FONT_CAP, r.x + r.w - sw, r.y + (r.h - FONT_CAP.lineHeight) / 2, state, sc, 1.f);
        }
        (void)now;
        if (!open) return;
        if (fixed) pg.hints({{"B", "Leave"}});
        else if (ready) pg.hints({{"A", "Not ready"}, {"B", "Leave"}});
        else if (lobbyRow_ == 2) pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Ready"}, {"B", "Leave"}});
        else pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", lobbyRow_ == 0 ? "All factions" : "All colours"}, {"\xE2\x97\x80\xE2\x96\xB6", "Next"}, {"START", "Ready"}, {"B", "Leave"}});
    }
    void connect(App& app, uint32_t now) {
        std::string text = code_.substr(0, std::min<size_t>(17, code_.size()));
        if (code_.size() > 17) text += "-" + code_.substr(17);
        std::string ip;
        int port = 0, pin = 0;
        if (!online::readCode(text, ip, port, pin)) {
            error_ = code_.size() < 17 ? "The code has 17 digits (and the host's may add a dash and a few more)."
                                       : "That code isn't right - check it against the host's screen.";
            return;
        }
        app.settings().set("online_code", code_);
        app.settings().save();
        std::unique_ptr<online::Client> cl(new online::Client());
        std::string err;
        if (!cl->connect(ip, port, pin, name_, TI4_VERSION, &err)) {
            error_ = "Can't connect: " + err;
            return;
        }
        where_ = ip;
        client_ = std::move(cl);
        client_->poll(now);
        LOG("online: joining %s:%d", ip.c_str(), port);
    }
    void begin(App& app, const std::string& text) {
        std::unique_ptr<GameSession> gs(new GameSession());
        gs->setSavePath(onlineSavePath("online-join.ti4"));
        const int seat = client_->seat();
        gs->ownOnline(nullptr, std::move(client_), seat);
        std::string err;
        if (!gs->loadText(text, &err)) {
            error_ = "The host's game could not be read here: " + err;
            LOG("online: the host's game could not be read: %s", err.c_str());
            return;
        }
        gs->save();
        LOG("online: joined, seat %d", seat);
        app.pop();
        app.push(makeGameScene(std::move(gs)));
    }

    // (0.91.23) the next colour this way that no other person plays (a computer seat's is fine: it swaps); the host decides
    // (0.91.31) the next faction this way that no other person plays (a computer seat's is fine: it swaps; the Council Keleres'
    // homes can't be in play twice); Random first. The host decides.
    // (0.91.43) may I take this faction? No other person plays it (a computer seat's swaps), and the Council Keleres' homes can't be
    // in play twice. why: who has it. The host decides in the end.
    bool factionFree(const online::FactionChoice& c, std::string* why = nullptr) const {
        const std::vector<online::FactionChoice>& facs = client_->factions();
        const int me = client_->seat();
        for (size_t i = 0; i < facs.size() && c.faction >= 0; ++i) {
            if (int(i) == me) continue;
            const online::FactionChoice& o = facs[i];
            const bool same = o.faction == c.faction && (client_->personAt(int(i)) || c.home >= 0 || o.home >= 0);
            const bool home = (c.home >= 0 && o.faction == c.home) || (o.home >= 0 && o.home == c.faction);
            if (same || home) {
                if (why) {
                    const std::string who = client_->personAt(int(i)) && !client_->nameOf(int(i)).empty() ? client_->nameOf(int(i))
                                                                                                        : "seat " + std::to_string(i + 1);
                    *why = same ? "Taken by " + who + "." : "Its home system is already in play (" + who + ").";
                }
                return false;
            }
        }
        return true;
    }
    // (0.91.43) may I take this colour? Earned on this computer, and no other person plays it (a computer seat's swaps)
    bool colourFree(int c, std::string* why = nullptr) const {
        if (!profile::colourUnlocked(c)) {
            if (why) {
                const std::string src = profile::colourSource(c);
                *why = src.empty() ? std::string("Locked: not earned on this computer yet.") : "Locked: " + src + " to earn it.";
            }
            return false;
        }
        const std::vector<int>& cols = client_->colors();
        const int me = client_->seat();
        for (size_t i = 0; i < cols.size(); ++i)
            if (int(i) != me && cols[i] == c && client_->personAt(int(i))) {
                if (why) *why = "Taken by " + (client_->nameOf(int(i)).empty() ? "seat " + std::to_string(i + 1) : client_->nameOf(int(i))) + ".";
                return false;
            }
        return true;
    }

    // (0.91.23) the next colour this way that no other person plays (a computer seat's is fine: it swaps); the host decides
    // (0.91.31) the next faction this way that no other person plays (a computer seat's is fine: it swaps; the Council Keleres'
    // homes can't be in play twice); Random first. The host decides.
    void pickFaction(int step) {
        const std::vector<online::FactionChoice>& opts = client_->factionOptions();
        const std::vector<online::FactionChoice>& facs = client_->factions();
        const int me = client_->seat();
        if (opts.empty() || me < 0 || me >= int(facs.size())) return;
        const int n = int(opts.size()) + 1;
        int pos = 0;
        for (int k = 0; k < int(opts.size()); ++k)
            if (opts[size_t(k)] == facs[size_t(me)]) pos = k + 1;
        for (int tries = 0; tries < n; ++tries) {
            pos = ((pos + step) % n + n) % n;
            const online::FactionChoice c = pos == 0 ? online::FactionChoice{} : opts[size_t(pos - 1)];
            if (factionFree(c)) {
                client_->pickFaction(c);
                return;
            }
        }
    }

    void pickColour(int step) {
        if (client_->coloursFixed()) return;
        const std::vector<int>& cols = client_->colors();
        const int me = client_->seat();
        if (me < 0 || me >= int(cols.size())) return;
        constexpr int kPos = pcolours::kCount;  // (the lobby's colours are all real ones: no Auto)
        int c = std::max(0, cols[size_t(me)]);
        for (int tries = 0; tries < kPos; ++tries) {
            c = ((c + step) % kPos + kPos) % kPos;
            if (colourFree(c)) {
                client_->pickColor(c);
                return;
            }
        }
    }

    // ---- (0.91.43, owner 2026-12-19) the faction and colour windows on the join screen, as New Game has them for the host:
    // every faction the host offers (Random first) or every colour, the taken ones greyed with who has them, a line about the
    // highlighted one. D-pad / pointing chooses, A or a click takes it, B goes back.
    static constexpr int kFacCols = 8, kFacW = 74, kFacH = 62, kFacRows = 5;
    static constexpr int kColCols = 6, kColW = 96, kColH = 56, kColRows = 4;
    int winCount() const { return pickWin_ == 0 ? int(client_->factionOptions().size()) + 1 : pcolours::kCount; }
    online::FactionChoice winFaction(int i) const {
        const std::vector<online::FactionChoice>& opts = client_->factionOptions();
        return i <= 0 || i > int(opts.size()) ? online::FactionChoice{} : opts[size_t(i - 1)];
    }
    void openPickWin(int row) {
        pickWin_ = row;
        winMsg_.clear();
        winTop_ = 0;
        winSel_ = 0;
        winFree_ = false;
        const int me = client_->seat();
        if (row == 0) {
            const std::vector<online::FactionChoice>& opts = client_->factionOptions();
            const std::vector<online::FactionChoice>& facs = client_->factions();
            if (me >= 0 && me < int(facs.size()))
                for (size_t k = 0; k < opts.size(); ++k)
                    if (opts[k] == facs[size_t(me)]) winSel_ = int(k) + 1;
        } else {
            const std::vector<int>& cols = client_->colors();
            if (me >= 0 && me < int(cols.size()) && cols[size_t(me)] >= 0) winSel_ = cols[size_t(me)];
        }
    }
    void updatePickWin(const Input& in) {
        const bool fac = pickWin_ == 0;
        if (client_->readyAt(client_->seat()) || client_->coloursFixed() || (fac && (client_->draft().on || client_->factionOptions().empty()))) {
            pickWin_ = -1;  // (the host changed things meanwhile)
            return;
        }
        const int cols = fac ? kFacCols : kColCols, vis = fac ? kFacRows : kColRows, n = winCount();
        const int rows = (n + cols - 1) / cols;
        int sel = std::min(winSel_, n - 1);
        if (in.pressed(Btn::Left)) sel = std::max(0, sel - 1);
        if (in.pressed(Btn::Right)) sel = std::min(n - 1, sel + 1);
        if (in.pressed(Btn::Up) && sel >= cols) sel -= cols;
        if (in.pressed(Btn::Down) && sel / cols < rows - 1) sel = std::min(n - 1, sel + cols);
        if (in.pressed(Btn::L1)) sel = std::max(0, sel - cols * vis);
        if (in.pressed(Btn::R1)) sel = std::min(n - 1, sel + cols * vis);
        if (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::Up) || in.pressed(Btn::Down) || in.pressed(Btn::L1) ||
            in.pressed(Btn::R1))
            winFree_ = false;  // (the view follows the keys again)
        if (sel != winSel_) {
            winSel_ = sel;
            winMsg_.clear();
        }
        if (in.mouse().wheel != 0.f) {  // the wheel scrolls; the pointer chooses
            winTop_ += in.mouse().wheel > 0.f ? -1 : 1;
            winFree_ = true;
        }
        if (!winFree_) {
            const int r = winSel_ / cols;
            if (r < winTop_) winTop_ = r;
            if (r >= winTop_ + vis) winTop_ = r - vis + 1;
        }
        winTop_ = std::max(0, std::min(std::max(0, rows - vis), winTop_));
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            pickWin_ = -1;
            return;
        }
        if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
            std::string why;
            if (fac) {
                const online::FactionChoice c = winFaction(winSel_);
                if (factionFree(c, &why)) {
                    client_->pickFaction(c);
                    pickWin_ = -1;
                } else
                    winMsg_ = why;
            } else if (colourFree(winSel_, &why)) {
                client_->pickColor(winSel_);
                pickWin_ = -1;
            } else
                winMsg_ = why;
        }
    }
    void drawPickWin(Canvas& c, uint32_t now) {
        const bool fac = pickWin_ == 0;
        const int cols = fac ? kFacCols : kColCols, cw = fac ? kFacW : kColW, ch = fac ? kFacH : kColH, vis = fac ? kFacRows : kColRows;
        const int n = winCount(), rows = (n + cols - 1) / cols;
        const int sel = std::min(winSel_, n - 1);
        c.fillRect(0, 0, 640, 480, rgb(4, 6, 12), 235);
        const Rect r{8, 8, 624, 436};
        drawPanel(c, r, rgb(12, 16, 28), theme::gold, 12);
        hits::addBlock(r);
        drawTextAligned(c, FONT_LG, r.x, r.y + 6, r.w, Align::Center, fac ? "Choose your faction" : "Choose your colour", theme::gold);
        const Rect area{r.x + (r.w - cols * cw) / 2, r.y + 38, cols * cw, vis * ch};
        const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
        for (int i = winTop_ * cols; i < n && i < (winTop_ + vis) * cols; ++i) {
            const int x = area.x + (i % cols) * cw, y = area.y + (i / cols - winTop_) * ch;
            const Rect cr{x + 2, y + 2, cw - 4, ch - 4};
            const bool on = i == sel;
            const bool ok = fac ? factionFree(winFaction(i)) : colourFree(i);
            hits::add(cr, [this, i]() {
                if (winSel_ != i) winMsg_.clear();
                winSel_ = i;
            });
            c.fillRoundRect(cr.x, cr.y, cr.w, cr.h, 6, on ? rgb(34, 44, 72) : rgb(20, 26, 42), 235);
            if (on) c.frameRoundRect(cr.x, cr.y, cr.w, cr.h, 6, mix(theme::goldDim, theme::gold, int(pulse * 255)), 2);
            if (fac) {
                const online::FactionChoice fc = winFaction(i);
                const int is = 32, ix = cr.x + (cr.w - is) / 2, iy = cr.y + 3;
                if (fc.faction >= 0) drawFactionIcon(c, fc.faction, ix, iy, is, ok ? 255 : 90);
                else drawTextAligned(c, FONT_LG, cr.x, iy + 6, cr.w, Align::Center, "?", theme::dim);
                std::string nm = i == 0 ? std::string("Random") : online::factionChoiceName(fc);
                if (nm.compare(0, 9, "Keleres (") == 0) nm = fc.home >= 0 ? std::string("Keleres/ ") + ti::factionShortName(fc.home) : std::string("Keleres");  // (two lines)
                const std::vector<std::string> lines = wrapText(FONT_XS, nm, cr.w - 4);
                for (size_t k = 0; k < lines.size() && k < 2; ++k)
                    drawTextAligned(c, FONT_XS, cr.x, cr.y + 37 + int(k) * 10, cr.w, Align::Center, lines[k], ok ? theme::text : theme::faint);
            } else {
                const float cx = float(cr.x) + float(cr.w) / 2.f, cy = float(cr.y) + 19.f;
                {
                    pcolours::Finish fin(c, pcolours::around(cx, cy, 15.f, 15.f), i, uint32_t(i) * 7u);
                    c.fillCircle(cx, cy, 14.f, pcolours::base(i));
                }
                if (!ok) c.fillCircle(cx, cy, 15.f, rgb(12, 16, 28), 170);
                drawTextAligned(c, FONT_XS, cr.x, cr.y + 38, cr.w, Align::Center, fitText(FONT_XS, pcolours::info(i).brief, cr.w - 4),
                                ok ? theme::text : theme::faint);
            }
        }
        if (rows > vis)
            drawScrollBar(c, Rect{area.x + area.w + 4, area.y, 4, area.h}, winTop_ * ch, area.h, rows * ch, [this, rows, vis](int dir) {
                winTop_ = std::max(0, std::min(rows - vis, winTop_ + dir * vis));
                winFree_ = true;
            });
        // the highlighted one, with a line about it
        const int dy = r.y + r.h - 84;
        c.fillRoundRect(r.x + 12, dy, r.w - 24, 74, 8, rgb(18, 24, 40));
        std::string why;
        const int tx = r.x + 86, tw = r.w - 110;
        if (fac) {
            const online::FactionChoice fc = winFaction(sel);
            const bool ok = factionFree(fc, &why);
            if (fc.faction >= 0) drawFactionIcon(c, fc.faction, r.x + 20, dy + 9, 56);
            else drawTextAligned(c, FONT_XL, r.x + 20, dy + 18, 56, Align::Center, "?", theme::dim);
            const std::string name = sel == 0 ? std::string("Random") : fc.home >= 0 ? online::factionChoiceName(fc) : std::string(ti::kFactions[fc.faction].name);
            drawText(c, FONT_MDB, tx, dy + 6, fitText(FONT_MDB, name, tw - 120), theme::gold);
            const GuideBlurb* gb = onlineBlurbOf(fc.faction);
            if (gb) {  // its difficulty, a coloured word at the right of the name line
                const char* d = gb->difficulty;
                const bool beg = !std::strncmp(d, "BEG", 3), inter = !std::strncmp(d, "INT", 3), adv = !std::strncmp(d, "ADV", 3);
                const char* word = beg ? "Beginner-friendly" : inter ? "Intermediate" : adv ? "Advanced" : "Expert";
                const uint32_t col = beg ? rgb(120, 210, 130) : inter ? theme::gold : adv ? rgb(240, 150, 70) : rgb(235, 90, 90);
                drawTextAligned(c, FONT_XS, r.x + r.w - 200, dy + 9, 178, Align::Right, word, col);
            }
            const std::string text = !winMsg_.empty() ? winMsg_ : !ok ? why : sel == 0 ? "A faction picked at random when the game starts."
                                                                          : gb ? std::string(gb->text) : std::string();
            // (0.91.67, GitHub #34: the summaries are whole now) three lines, or four in the small font
            const FitWrap fw = fitWrap({&FONT_SM, &FONT_XS}, text, tw, 47, -2);
            const bool small = fw.font == &FONT_XS;
            int ly = dy + (small ? 25 : 27);
            for (size_t k = 0; k < fw.lines.size() && k < (small ? 4u : 3u); ++k) {
                drawText(c, *fw.font, tx, ly, fw.lines[k], !winMsg_.empty() || !ok ? rgb(240, 150, 110) : theme::dim);
                ly += small ? 11 : 15;
            }
        } else {
            const bool ok = colourFree(sel, &why);
            {
                pcolours::Finish fin(c, pcolours::around(float(r.x + 48), float(dy + 37), 27.f, 27.f), sel, uint32_t(sel) * 7u);
                c.fillCircle(float(r.x + 48), float(dy + 37), 26.f, pcolours::base(sel));
            }
            drawText(c, FONT_MDB, tx, dy + 6, pcolours::info(sel).name, theme::gold);
            const std::string look = sel < pcolours::kClassic ? std::string("One of the classic colours.") : std::string(pcolours::info(sel).look) + ".";
            const std::string text = !winMsg_.empty() ? winMsg_ : !ok ? why : look;
            int ly = dy + 27;
            for (const std::string& l : wrapText(FONT_SM, text, tw)) {
                if (ly > dy + 60) break;
                drawText(c, FONT_SM, tx, ly, l, !winMsg_.empty() || !ok ? rgb(240, 150, 110) : theme::dim);
                ly += 15;
            }
        }
        if (fac) drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Take it"}, {"L1/R1", "Page"}, {"B", "Back"}});
        else drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Take it"}, {"B", "Back"}});
    }

    Keyboard keys_;
    std::unique_ptr<online::Client> client_;
    std::string code_, name_, error_, status_, where_;
    int nudge_ = 0;  // (a click on the colour's arrows)
    int nudgeRow_ = -1, lobbyRow_ = 0;  // (0.91.31) which lobby row: 0 faction, 1 colour (0.91.43: 2 Ready)
    int pickWin_ = -1, winSel_ = 0, winTop_ = 0;  // (0.91.43) the open window (0 faction, 1 colour), its highlight, its first row
    bool winFree_ = false;                         // (the wheel moved the view: it no longer follows the highlight)
    std::string winMsg_;                           // (why the highlighted one can't be taken)
    bool readyClick_ = false;
    int draftSel_ = 0;  // (0.91.35) the highlighted faction in the group draft

public:
    int testSeat() const { return client_ ? client_->seat() : -1; }  // (0.91.35, the onlinedraft test)
    int testWindow() const { return pickWin_; }                         // (0.91.43, the onlineui test)
    bool testReady() const { return client_ && client_->readyAt(client_->seat()); }
    int testFaction() const {
        if (!client_) return -2;
        const std::vector<online::FactionChoice>& f = client_->factions();
        const int me = client_->seat();
        return me >= 0 && me < int(f.size()) ? f[size_t(me)].faction : -2;
    }
    int testColour() const {
        if (!client_) return -2;
        const std::vector<int>& cols = client_->colors();
        const int me = client_->seat();
        return me >= 0 && me < int(cols.size()) ? cols[size_t(me)] : -2;
    }
    int sel_ = 0;
    bool first_ = true;
};

// ---------------------------------------------------------------- Online game (from the title)
class OnlineScene : public Scene {
public:
    void update(App& app, const Input& in, uint32_t now) override {
        if (name_.empty()) name_ = myName(app);
        if (keys_.open) {
            app.textEntry(true);  // (0.91.35: a real keyboard types too)
            if (keys_.update(in) > 0 && !keys_.text.empty()) {
                name_ = online::cleanName(keys_.text);
                app.settings().set("online_name", name_);
                app.settings().save();
            }
            return;
        }
        // (0.91.29) the host's last online game, if it was saved and not finished: "Continue online game" first
        if (int32_t(now - checked_) > 1000 || !checkedOnce_) {
            checkedOnce_ = true;
            checked_ = now;
            const bool had = hasSaved_;
            hasSaved_ = bool(std::ifstream(onlineSavePath(kHostSave))) && !finishedSave_;
            if (hasSaved_ && !had) people_ = loadPeople();
        }
        const std::vector<int> acts = actions();
        const int n = int(acts.size());
        sel_ = std::min(sel_, n - 1);
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n, error_.clear();
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n, error_.clear();
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            app.pop();
            return;
        }
        if (in.pressed(Btn::A)) switch (acts[size_t(sel_)]) {
                case kHost: app.push(makeNewGameScene(false, true)); break;
                case kContinue: goOn(app); break;
                case kJoin: app.push(std::unique_ptr<Scene>(new JoinScene())); break;
                case kName: keys_.begin(Keyboard::Name, name_); break;
                case kHelp: app.push(std::unique_ptr<Scene>(new OnlineHelpScene())); break;
                case kBack: app.pop(); break;
            }
    }
    bool animating() const override { return true; }
    void draw(App&, Canvas& c, uint32_t now) override {
        titleScreenBackdrop(c, now);
        if (!holo::on()) {
            drawTextAligned(c, FONT_XL, 0, 34, 640, Align::Center, "Online game", theme::gold);
            drawTextAligned(c, FONT_SM, 0, 80, 640, Align::Center, "Experimental \xC2\xB7 Windows, Linux and Steam Deck play together", theme::dim);
        }
        std::vector<MenuItem> items;
        for (int a : actions()) switch (a) {
                case kContinue:
                    items.push_back({"Continue online game", people_.empty() ? std::string("Your last online game, where you stopped")
                                                                             : "With " + namesList(people_) + ", where you stopped"});
                    break;
                case kHost: items.push_back({"Host a game", "Set it up; your friends join with your code"}); break;
                case kJoin: items.push_back({"Join a game", "Type the code your host shows you"}); break;
                case kName: items.push_back({"Your name: " + name_, "What the other players see"}); break;
                case kHelp: items.push_back({"How it works", "At home, or over the internet"}); break;
                default: items.push_back({"Back", ""}); break;
            }
        const int n = int(items.size());
        if (holo::on()) {  // (the PC interface) what to do at the left, how it works beside it
            {
                menupage::Page pg(c, "Online game", "Back to menu");
                const int gap = 12, w = std::min(790, pg.in.w), lw = (w - gap) * 48 / 100, x = (pg.W - w) / 2, h = std::min(360, pg.in.h), y = pg.in.y + (pg.in.h - h) / 2;
                const Rect L{x, y, lw, h}, R{x + lw + gap, y, w - lw - gap, h};
                holo::glass(c, L, 1, 0, 230);
                holo::label(c, L.x + 16, L.y + 11, "Play with friends", true);
                const int rh = std::min(52, (h - 84) / n);
                for (int i = 0; i < n; ++i) {
                    const Rect r{L.x + 10, L.y + 30 + i * rh, L.w - 20, rh - 5};
                    const bool sel = i == sel_;
                    if (sel) holo::row(c, r);
                    else holo::rule(c, r.x, r.x + r.w, r.y + r.h + 2, 30);
                    if (!keys_.open) hits::add(r, [this, i] { sel_ = i; });
                    const MenuItem& it = items[size_t(i)];
                    const int th = it.detail.empty() ? 18 : 33, ty = r.y + (r.h - th) / 2;
                    drawText(c, FONT_MDB, r.x + 12, ty, fitText(FONT_MDB, it.label, r.w - 24), sel ? theme::text : rgb(205, 214, 226));
                    if (!it.detail.empty()) drawText(c, FONT_XS, r.x + 12, ty + 19, fitText(FONT_XS, it.detail, r.w - 24), theme::dim);
                }
                if (!error_.empty()) menupage::words(c, FONT_SM, L.x + 16, L.y + h - 52, L.w - 32, error_, theme::red, 2);
                drawText(c, FONT_XS, L.x + 16, L.y + h - 20, fitText(FONT_XS, "Version " TI4_VERSION " \xC2\xB7 everyone needs the same version", L.w - 32), theme::dim);
                holo::glass(c, R, 0, 0, 230);
                holo::label(c, R.x + 16, R.y + 11, "How it works");
                drawTextAligned(c, FONT_XS, R.x, R.y + 10, R.w - 16, Align::Right, "experimental", holo::trim());
                static const char* const kHow[] = {"One player hosts; up to seven friends join. Windows, Linux and Steam Deck play together.",
                                                   "The host's screen shows a code. The friends choose Join a game and type it.",
                                                   "Friends pick their own faction and colour in the lobby - or everyone drafts.",
                                                   "If a friend's connection drops, a computer player keeps their seat until they join again with the same code and name.",
                                                   "Another night: Continue online game, and the friends join with the new code."};
                int ty = R.y + 34;
                for (const char* s : kHow) {
                    c.fillRect(R.x + 16, ty + 2, 3, 13, holo::tint(), 150);
                    ty = menupage::words(c, FONT_SM, R.x + 27, ty, R.w - 43, s, rgb(205, 214, 226), 0, 16) + 9;
                }
                pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Open"}, {"B", "Back"}});
            }
            if (keys_.open) keys_.draw(c, now, "Your name", "What the other players see");
            return;
        }
        const Rect menu{150, 116 - (n - 5) * 10, 340, n * 40};
        titleScreenPanel(c, Rect{menu.x - 14, menu.y - 12, menu.w + 28, menu.h + 18}, 12);
        titleScreenMenu(c, menu, items, sel_, now, &sel_);
        if (!error_.empty()) drawTextAligned(c, FONT_SM, 0, menu.y + menu.h + 14, 640, Align::Center, error_, theme::red);
        drawTextAligned(c, FONT_XS, 0, 350 + (n - 5) * 30, 640, Align::Center, "Version " TI4_VERSION " \xC2\xB7 everyone needs the same version", theme::faint);
        drawHintBar(c, {{"A", "Open"}, {"B", "Back"}});
        if (keys_.open) keys_.draw(c, now, "Your name", "What the other players see");
    }

private:
    enum { kContinue, kHost, kJoin, kName, kHelp, kBack };
    std::vector<int> actions() const {
        std::vector<int> v;
        if (hasSaved_) v.push_back(kContinue);
        for (int a : {int(kHost), int(kJoin), int(kName), int(kHelp), int(kBack)}) v.push_back(a);
        return v;
    }
    // the saved game, loaded (its answers played again), into the host's lobby
    void goOn(App& app) {
        std::unique_ptr<GameSession> gs(new GameSession());
        gs->setSavePath(onlineSavePath(kHostSave));
        std::string err;
        if (!gs->loadSaved(&err)) {
            error_ = "The saved online game could not be read: " + err;
            return;
        }
        if (gs->engine().finished() || !gs->engine().waiting()) {
            error_ = "That game is over.";
            finishedSave_ = true;
            hasSaved_ = false;
            return;
        }
        LOG("online: going on with the saved game (%d answers, round %d)", gs->engine().answerCount(), gs->game().round);
        app.push(std::unique_ptr<Scene>(new HostLobbyScene(std::move(gs), people_)));
    }

    Keyboard keys_;
    std::string name_, error_;
    std::map<int, std::string> people_;
    bool hasSaved_ = false, checkedOnce_ = false, finishedSave_ = false;
    uint32_t checked_ = 0;
    int sel_ = 0;
};

}  // namespace

std::unique_ptr<Scene> makeOnlineScene() { return std::unique_ptr<Scene>(new OnlineScene()); }
std::unique_ptr<Scene> makeJoinScene() { return std::unique_ptr<Scene>(new JoinScene()); }  // (the onlineui test's second screen)
// (0.91.35, the onlinedraft test) the host lobby's group draft (nullptr: not the lobby), the friend's seat on a Join screen
const online::DraftState* draftOfHostLobby(Scene* s, int* hostSeat) {
    const HostLobbyScene* h = dynamic_cast<const HostLobbyScene*>(s);
    return h ? h->testDraft(hostSeat) : nullptr;
}
int seatOfJoinScene(Scene* s) {
    const JoinScene* j = dynamic_cast<const JoinScene*>(s);
    return j ? j->testSeat() : -1;
}
// (0.91.43, the onlineui test) what: 0 the open window (-1 none, 0 faction, 1 colour), 1 Ready, 2 my faction, 3 my colour
int joinSceneTest(Scene* s, int what) {
    const JoinScene* j = dynamic_cast<const JoinScene*>(s);
    if (!j) return -9;
    return what == 0 ? j->testWindow() : what == 1 ? int(j->testReady()) : what == 2 ? j->testFaction() : j->testColour();
}
std::unique_ptr<Scene> makeHostLobbyScene(const ti::Setup& s, const std::vector<int>& friendSeats, const std::vector<std::string>& labels,
                                          const std::string& hostLabel) {
    return std::unique_ptr<Scene>(new HostLobbyScene(s, friendSeats, labels, hostLabel));
}
