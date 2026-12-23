// (0.91.19) Online play with friends - see online.h.
#include "net/online.h"

#include "engine/data.h"

#include <algorithm>
#include <chrono>
#include <sstream>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <random>

namespace online {

namespace {
constexpr uint32_t kPingEvery = 5000, kSilentFor = 30000, kHelloWithin = 10000, kConnectWithin = 12000;
constexpr size_t kMaxPeers = 16;

std::string hex64(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%016" PRIx64, v);
    return b;
}
uint64_t unhex64(const std::string& s) { return std::strtoull(s.c_str(), nullptr, 16); }
// (0.91.31) "<faction>:<home>" as the lobby sends a faction choice
online::FactionChoice parseChoice(const std::string& v) {
    online::FactionChoice c;
    const size_t colon = v.find(':');
    c.faction = std::atoi(v.substr(0, colon).c_str());
    c.home = colon == std::string::npos ? -1 : std::atoi(v.substr(colon + 1).c_str());
    if (c.faction < 0 || c.faction >= ti::kFactionCount) c = online::FactionChoice{};
    if (c.home < 0 || c.home >= ti::kFactionCount) c.home = -1;
    return c;
}
int toInt(const std::map<std::string, std::string>& m, const char* k, int def = -1) {
    auto it = m.find(k);
    if (it == m.end() || it->second.empty() || it->second.size() > 11) return def;
    return std::atoi(it->second.c_str());
}
std::string get(const std::map<std::string, std::string>& m, const char* k) {
    auto it = m.find(k);
    return it == m.end() ? std::string() : it->second;
}
}  // namespace

std::string kv(const std::vector<std::pair<std::string, std::string>>& items) {
    std::string s;
    for (const auto& [k, v] : items) {
        s += k;
        s += '=';
        for (char c : v) s += (c == '\n' || c == '\r') ? ' ' : c;
        s += '\n';
    }
    return s;
}

std::map<std::string, std::string> parseKv(const std::string& body) {
    std::map<std::string, std::string> m;
    size_t i = 0;
    while (i < body.size() && m.size() < 256) {
        size_t e = body.find('\n', i);
        if (e == std::string::npos) e = body.size();
        const size_t eq = body.find('=', i);
        if (eq != std::string::npos && eq < e && eq > i && eq - i <= 32) m[body.substr(i, eq - i)] = body.substr(eq + 1, e - eq - 1);
        i = e + 1;
    }
    return m;
}

std::string cleanName(const std::string& s) {
    std::string out;
    for (char c : s)
        if (c >= 32 && c < 127 && out.size() < 24) out += c;
    while (!out.empty() && out.back() == ' ') out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(0, 1);
    return out;
}

static std::string cleanLine(const std::string& s, size_t most) {
    std::string out;
    for (char c : s)
        if (static_cast<unsigned char>(c) >= 32 && c != 127 && out.size() < most) out += c;
    return out;
}

// ------------------------------------------------------------------ the code
static int luhn(const std::string& digits) {  // the check digit that makes digits + it pass the Luhn test
    int sum = 0;
    bool dbl = true;
    for (size_t i = digits.size(); i-- > 0;) {
        int d = digits[i] - '0';
        if (dbl) {
            d *= 2;
            if (d > 9) d -= 9;
        }
        sum += d;
        dbl = !dbl;
    }
    return (10 - sum % 10) % 10;
}

std::string makeCode(const std::string& ipv4, int port, int pin) {
    unsigned a = 0, b = 0, c = 0, d = 0;
    char tail = 0;
    if (std::sscanf(ipv4.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &tail) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return "";
    const uint64_t ip = (uint64_t(a) << 24) | (uint64_t(b) << 16) | (uint64_t(c) << 8) | uint64_t(d);
    const uint64_t n = (ip << 20) | uint64_t(pin % 1000000);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%016" PRIu64, n);
    std::string code = buf;
    code += char('0' + luhn(code));
    if (port != net::kDefaultPort) code += "-" + std::to_string(port);
    return code;
}

bool readCode(const std::string& text, std::string& ipv4, int& port, int& pin) {
    std::string digits, portText;
    bool inPort = false;
    for (char c : text) {
        if (c >= '0' && c <= '9') (inPort ? portText : digits) += c;
        else if (c == '-' && digits.size() == 17) inPort = true;  // (the dashes between the fours are ignored)
        else if (c != ' ' && c != '-') return false;
    }
    if (digits.size() != 17 || luhn(digits.substr(0, 16)) != digits[16] - '0') return false;
    const uint64_t n = std::strtoull(digits.substr(0, 16).c_str(), nullptr, 10);
    pin = int(n & 0xfffff);
    const uint64_t ip = n >> 20;
    if (ip > 0xffffffffull || pin > 999999) return false;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%u.%u.%u.%u", unsigned(ip >> 24), unsigned((ip >> 16) & 255), unsigned((ip >> 8) & 255), unsigned(ip & 255));
    ipv4 = buf;
    port = portText.empty() ? net::kDefaultPort : std::atoi(portText.c_str());
    return port > 0 && port <= 65535;
}

std::string spaced(const std::string& code) {
    std::string out;
    const size_t dash = code.find('-');
    const std::string main = code.substr(0, dash);
    for (size_t i = 0; i < main.size(); ++i) {
        if (i && i % 4 == 0) out += ' ';
        out += main[i];
    }
    if (dash != std::string::npos) out += code.substr(dash);
    return out;
}

int newPin() {
    std::random_device rd;
    const uint64_t t = uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
    std::mt19937_64 g(uint64_t(rd()) ^ (uint64_t(rd()) << 32) ^ t);
    return int(g() % 1000000);
}

// ------------------------------------------------------------------ host
struct Host::Peer {
    std::unique_ptr<net::Conn> conn;
    int seat = -1;
    std::string name;
    uint32_t joined = 0, heard = 0;
};

Host::Host() = default;
Host::~Host() { close(); }

bool Host::open(int port, const std::string& version, std::string* err) {
    version_ = version;
    listener_ = net::Listener::open(port, err);
    if (!listener_) return false;
    pin_ = newPin();
    if (const char* t = std::getenv("TI4_ONLINE_PIN")) pin_ = std::atoi(t) % 1000000;  // (tests: a code known beforehand)
    return true;
}

int Host::port() const { return listener_ ? listener_->port() : 0; }

void Host::setSeats(const std::vector<int>& seats, const std::vector<std::string>& labels, int hostSeat, const std::string& hostLabel) {
    seats_ = seats;
    labels_ = labels;
    hostSeat_ = hostSeat;
    hostLabel_ = hostLabel;
}

bool Host::seatTaken(int seat) const { return names_.count(seat) > 0; }

void Host::openInternet() {
    if (!opener_ && port() > 0) opener_.reset(new upnp::Opener(port()));
}

upnp::Result Host::internet() const {
    if (!opener_) {
        upnp::Result r;
        r.kind = upnp::Result::Kind::None;
        return r;
    }
    return opener_->result();
}

void Host::continueWith(const std::map<int, std::string>& names) {
    continuing_ = true;
    for (const auto& n : names)
        if (std::find(seats_.begin(), seats_.end(), n.first) != seats_.end() && !cleanName(n.second).empty()) names_[n.first] = cleanName(n.second);
}

bool Host::connected(int seat) const {
    for (const auto& p : peers_)
        if (p->seat == seat && p->conn->open()) return true;
    return false;
}

bool Host::allSeated() const {
    for (int s : seats_)
        if (!connected(s)) return false;
    return !seats_.empty();
}

std::string Host::seatName(int seat) const {
    if (seat == hostSeat_ && seat >= 0) return hostName_.empty() ? std::string("The host") : hostName_;
    auto it = names_.find(seat);
    return it == names_.end() ? std::string() : it->second;
}

std::string factionChoiceName(const FactionChoice& c) {
    if (c.faction < 0 || c.faction >= ti::kFactionCount) return "Random faction";
    if (c.faction == ti::findFaction("keleres"))
        return c.home < 0 ? "Keleres (random home)" : std::string("Keleres (") + ti::factionShortName(c.home) + " home)";
    return ti::factionShortName(c.faction);
}

// (0.91.35) the group draft
int DraftState::current() const {
    for (size_t i = 0; i < order.size(); ++i)
        if (i >= picks.size() || picks[i] < 0) return int(i);
    return int(order.size());
}
int DraftState::pickOf(int seat) const {
    for (size_t i = 0; i < order.size() && i < picks.size(); ++i)
        if (order[i] == seat) return picks[i];
    return -1;
}
bool DraftState::canTake(int faction) const {
    if (faction < 0 || std::find(offer.begin(), offer.end(), faction) == offer.end()) return false;
    if (std::find(picks.begin(), picks.end(), faction) != picks.end()) return false;
    const int keleres = ti::findFaction("keleres");
    const int homes[3] = {ti::findFaction("mentak"), ti::findFaction("xxcha"), ti::findFaction("argent")};
    const bool keleresIn = std::find(picks.begin(), picks.end(), keleres) != picks.end();
    int freeHomes = 0;
    bool isHome = false;
    for (int h : homes) {
        if (std::find(picks.begin(), picks.end(), h) == picks.end()) ++freeHomes;
        isHome |= h == faction;
    }
    if (faction == keleres) return freeHomes > 0;
    if (isHome && keleresIn) return freeHomes > 1;
    return true;
}

// (0.91.31) "Seat N - <faction>" from the factions as they stand now (the labels the host's New Game made, before that)
std::string Host::seatLabel(int seat, size_t friendIndex) const {
    if (draft_.on && !started_) {  // (0.91.35) the group draft: the pick once made
        const int f = draft_.pickOf(seat);
        return "Seat " + std::to_string(seat + 1) + " - " + (f >= 0 ? std::string(ti::factionShortName(f)) : std::string("faction draft"));
    }
    if (seat >= 0 && seat < int(facs_.size())) return "Seat " + std::to_string(seat + 1) + " - " + factionChoiceName(facs_[size_t(seat)]);
    if (seat == hostSeat_) return hostLabel_;
    return friendIndex < labels_.size() ? labels_[friendIndex] : "Seat " + std::to_string(seat + 1);
}

std::vector<std::string> Host::lobbyLines() const {
    std::vector<std::string> out;
    out.push_back(seatLabel(hostSeat_, size_t(-1)) + " - " + (hostName_.empty() ? std::string("the host") : hostName_ + " (the host)"));
    for (size_t i = 0; i < seats_.size(); ++i) {
        const int s = seats_[i];
        std::string label = seatLabel(s, i);
        if (ready(s) && !started_) label += " \xE2\x9C\x93";  // (0.91.31: ready)
        if (connected(s)) out.push_back(label + " - " + seatName(s));
        else if (seatTaken(s)) out.push_back(label + " - " + seatName(s) + " (dropped out)");
        else out.push_back(label + " - waiting for a friend");
    }
    return out;
}

void Host::sendLobby() {
    std::vector<std::pair<std::string, std::string>> items;
    const std::vector<std::string> lines = lobbyLines();
    for (size_t i = 0; i < lines.size(); ++i) items.push_back({"line" + std::to_string(i), lines[i]});
    // (who plays each person's seat, and whether they are here: "Waiting for Ana" on the friends' screens)
    if (hostSeat_ >= 0) items.push_back({"name" + std::to_string(hostSeat_), seatName(hostSeat_)}), items.push_back({"on" + std::to_string(hostSeat_), "1"});
    for (const auto& n : names_) {
        items.push_back({"name" + std::to_string(n.first), n.second});
        items.push_back({"on" + std::to_string(n.first), connected(n.first) ? "1" : "0"});
    }
    // (0.91.23) every seat's colour, and the seats people play (a friend not here yet too): their colours can't be picked
    for (size_t i = 0; i < colors_.size(); ++i) items.push_back({"col" + std::to_string(i), std::to_string(colors_[i])});
    for (int s : seats_) items.push_back({"person" + std::to_string(s), "1"});
    if (continuing_) items.push_back({"fixed", "1"});  // (0.91.29)
    // (0.91.31) the factions: every seat's, the choices offered, who is ready
    auto fc = [](const FactionChoice& c) { return std::to_string(c.faction) + ":" + std::to_string(c.home); };
    for (size_t i = 0; i < facs_.size(); ++i) items.push_back({"fac" + std::to_string(i), fc(facs_[i])});
    if (!continuing_ && !facOptions_.empty()) {
        std::string opts;
        for (const FactionChoice& c : facOptions_) opts += (opts.empty() ? "" : ",") + fc(c);
        items.push_back({"fopts", opts});
    }
    for (int s : ready_) items.push_back({"ready" + std::to_string(s), "1"});
    if (draft_.on) {  // (0.91.35) the group draft: the order, the offer, the picks so far
        items.push_back({"fdraft", "1"});
        auto csv = [](const std::vector<int>& v) {
            std::string out;
            for (size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + std::to_string(v[i]);
            return out;
        };
        if (draft_.running) {
            items.push_back({"dorder", csv(draft_.order)});
            items.push_back({"doffer", csv(draft_.offer)});
            items.push_back({"dpicks", csv(draft_.picks)});
        }
    }
    const std::string body = kv(items);
    for (auto& p : peers_)
        if (p->seat >= 0 && p->conn->open()) p->conn->send(kLobby, body);
}

void Host::handle(Peer& p, const net::Message& m, uint32_t now) {
    p.heard = now;
    const auto f = parseKv(m.type == kGame ? std::string() : m.body);
    if (p.seat < 0) {  // only Hello before a seat
        if (m.type != kHello) {
            p.conn->close("bad data");
            return;
        }
        auto refuse = [&](const std::string& why) {
            p.conn->send(kRefuse, kv({{"reason", why}}));
            p.conn->close(why);
        };
        if (toInt(f, "proto") != kProtocol || get(f, "version") != version_) {
            const std::string theirs = get(f, "version").empty() ? "an older one" : cleanLine(get(f, "version"), 16);
            return refuse("This game is version " + version_ + " and yours is " + theirs + ". Both need the same version.");
        }
        if (toInt(f, "pin") != pin_) return refuse("That code is wrong (or the host has started another game).");
        const std::string name = cleanName(get(f, "name")).empty() ? "Friend" : cleanName(get(f, "name"));
        int seat = -1;
        for (int s : seats_)  // a friend coming back gets their own seat back
            if (!connected(s) && seatTaken(s) && seatName(s) == name) {
                seat = s;
                break;
            }
        if (seat < 0)
            for (int s : seats_)
                if (!connected(s) && !seatTaken(s)) {
                    seat = s;
                    break;
                }
        if (seat < 0 && continuing_ && !started_) {  // (0.91.29) a game going on: the names that played it (no guessing who is who)
            std::string list;
            std::vector<std::string> free;
            for (int s : seats_)
                if (!connected(s) && seatTaken(s)) free.push_back(seatName(s));
            for (size_t i = 0; i < free.size(); ++i) list += (i == 0 ? "" : i + 1 == free.size() ? " or " : ", ") + free[i];
            return refuse(free.empty() ? "Every seat in this game has its player already."
                                       : "This game is going on from where it stopped: join with the name you played it with (" + list + ").");
        }
        if (seat < 0 && started_)  // (named differently this time: any seat that lost its player)
            for (int s : seats_)
                if (!connected(s)) {
                    seat = s;
                    break;
                }
        if (seat < 0) return refuse(continuing_ ? "Every seat in this game has its player already." : "The game is full.");
        const bool back = seatTaken(seat);
        p.seat = seat;
        p.name = name;
        names_[seat] = name;
        p.conn->send(kWelcome, kv({{"seat", std::to_string(seat)}, {"version", version_}}));
        if (!started_ || !back) notices_.push_back(name + (back ? " is back." : " joined."));  // (0.91.27: in a game the game says it)
        if (started_ && gameSource_) p.conn->send(kGame, gameSource_());
        sendLobby();
        return;
    }
    switch (m.type) {
        case kAnswer: {
            RemoteAnswer r;
            r.seat = p.seat;
            r.index = toInt(f, "index");
            if (r.index >= 0 && ti::Answer::decode(get(f, "answer"), r.answer) && answers_.size() < 4096) answers_.push_back(r);
            break;
        }
        case kResync:
            resyncs_.push_back(p.seat);
            break;
        case kChat: {
            const std::string text = cleanLine(get(f, "text"), 160);
            if (text.empty()) break;
            chat_.push_back({p.seat, text});
            const std::string body = kv({{"seat", std::to_string(p.seat)}, {"text", text}});
            for (auto& q : peers_)
                if (q.get() != &p && q->seat >= 0 && q->conn->open()) q->conn->send(kChat, body);
            break;
        }
        case kBye:
            p.conn->close("");
            break;
        case kTakeBack: {  // (0.91.27) a friend takes back their offer (the session checks it is theirs and still open)
            RemoteAnswer r;
            r.seat = p.seat;
            r.index = toInt(f, "index");
            if (started_ && r.index >= 0 && takeBacks_.size() < 64) takeBacks_.push_back(r);
            break;
        }
        case kPick:  // (0.91.23) a friend's colour, before the start; (0.91.31) their faction, their Ready
            if (started_) break;
            if (draft_.running) {  // (0.91.35) the group draft: only their pick, on their turn
                if (!f.count("draft") || !draftPick(p.seat, toInt(f, "draft"))) sendLobby();
                break;
            }
            if (f.count("ready")) {
                if (toInt(f, "ready") == 1) ready_.insert(p.seat);
                else ready_.erase(p.seat);
                sendLobby();
            }
            if (f.count("color") && !ready(p.seat)) pickColor(p.seat, toInt(f, "color"));
            if (f.count("faction") && !ready(p.seat)) pickFaction(p.seat, FactionChoice{toInt(f, "faction"), toInt(f, "home")});
            else if (f.count("faction")) sendLobby();
            break;
        default:
            break;  // (Ping, and anything newer: ignored)
    }
}

void Host::setFactions(const std::vector<FactionChoice>& perSeat, const std::vector<FactionChoice>& options) {
    facs_ = perSeat;
    facOptions_ = options;
}

void Host::setDraft(bool on) {
    if (draft_.running || continuing_ || facOptions_.empty()) on = false;
    if (draft_.on == on) return;
    draft_.on = on;
    sendLobby();
}
void Host::beginDraft(const std::vector<int>& order, const std::vector<int>& offer) {
    draft_.on = draft_.running = true;
    draft_.order = order;
    draft_.offer = offer;
    draft_.picks.assign(order.size(), -1);
    sendLobby();
}
bool Host::draftPick(int seat, int faction) {
    const int at = draft_.current();
    if (!draft_.running || at >= int(draft_.order.size()) || draft_.order[size_t(at)] != seat || !draft_.canTake(faction)) return false;
    draft_.picks[size_t(at)] = faction;
    sendLobby();
    return true;
}
void Host::stopDraft() {
    draft_.running = false;
    draft_.order.clear(), draft_.offer.clear(), draft_.picks.clear();
    sendLobby();
}

bool Host::allReady() const {
    for (int s : seats_)
        if (!ready(s)) return false;
    return true;
}

void Host::pickFaction(int seat, FactionChoice c) {
    if (continuing_ || facOptions_.empty() || seat < 0 || seat >= int(facs_.size())) return sendLobby();
    if (c.faction < 0) c = FactionChoice{};
    else if (std::find(facOptions_.begin(), facOptions_.end(), c) == facOptions_.end()) return sendLobby();
    const auto person = [&](int i) { return i == hostSeat_ || std::find(seats_.begin(), seats_.end(), i) != seats_.end(); };
    int swapWith = -1;
    for (size_t i = 0; i < facs_.size() && c.faction >= 0; ++i) {
        if (int(i) == seat) continue;
        const FactionChoice& o = facs_[i];
        if (o.faction == c.faction) {
            if (person(int(i)) || c.home >= 0 || o.home >= 0) return sendLobby();  // (another person's: as it was)
            swapWith = int(i);  // (a computer seat's: it takes the friend's old choice)
        } else if ((c.home >= 0 && o.faction == c.home) || (o.home >= 0 && o.home == c.faction))
            return sendLobby();  // (the Keleres' home and its faction can't both be in the game)
    }
    if (swapWith >= 0) facs_[size_t(swapWith)] = facs_[size_t(seat)];
    facs_[size_t(seat)] = c;
    sendLobby();
}

void Host::pickColor(int seat, int color) {
    if (continuing_) {  // (0.91.29: the game's colours)
        sendLobby();
        return;
    }
    if (seat < 0 || seat >= int(colors_.size()) || color < 0 || color >= ti::kPlayerColours) return;
    if (colors_[size_t(seat)] == color) return;
    for (size_t i = 0; i < colors_.size(); ++i) {
        if (int(i) == seat || colors_[i] != color) continue;
        if (int(i) == hostSeat_ || std::find(seats_.begin(), seats_.end(), int(i)) != seats_.end()) {
            sendLobby();  // (another person's colour: as it was - the friend's screen shows it again)
            return;
        }
        colors_[i] = colors_[size_t(seat)];  // (a computer seat had it: it takes the friend's old one)
    }
    colors_[size_t(seat)] = color;
    sendLobby();
}

void Host::poll(uint32_t now) {
    if (!listener_) return;
    while (std::unique_ptr<net::Conn> c = listener_->accept()) {
        if (peers_.size() >= kMaxPeers) {
            c->close("full");
            continue;
        }
        auto p = std::make_unique<Peer>();
        p->conn = std::move(c);
        p->joined = p->heard = now;
        peers_.push_back(std::move(p));
    }
    const bool ping = int32_t(now - lastPing_) >= int32_t(kPingEvery);
    if (ping) lastPing_ = now;
    bool changed = false;
    for (size_t i = 0; i < peers_.size();) {
        Peer& p = *peers_[i];
        std::vector<net::Message> msgs;
        p.conn->poll(msgs);
        for (const net::Message& m : msgs) {
            if (p.conn->closed()) break;
            handle(p, m, now);
        }
        if (p.conn->open()) {
            if (p.seat < 0 && int32_t(now - p.joined) > int32_t(kHelloWithin)) p.conn->close("no hello");
            else if (int32_t(now - p.heard) > int32_t(kSilentFor)) p.conn->close("silent");
            else if (ping && p.seat >= 0) p.conn->send(kPing, "");
            p.conn->pump();  // (sends what was just queued)
        }
        if (p.conn->closed()) {
            if (p.seat >= 0) {
                if (!started_) notices_.push_back(p.name + " dropped out.");  // (0.91.27: in a game the game says it, with who plays)
                ready_.erase(p.seat);  // (0.91.31: back in the lobby, they say Ready again)
                changed = true;
            }
            peers_.erase(peers_.begin() + long(i));
            continue;
        }
        ++i;
    }
    if (changed) sendLobby();
}

void Host::start() {
    started_ = true;
    if (!gameSource_) return;
    const std::string text = gameSource_();
    for (auto& p : peers_)
        if (p->seat >= 0 && p->conn->open()) p->conn->send(kGame, text);
}

void Host::broadcast(int index, int seat, const ti::Answer& a, uint64_t hash) {
    const std::string body = kv({{"index", std::to_string(index)}, {"seat", std::to_string(seat)}, {"answer", a.encode()}, {"hash", hex64(hash)}});
    for (auto& p : peers_)
        if (p->seat >= 0 && p->conn->open()) p->conn->send(kAnswer, body);
}

void Host::refuse(int seat, int index, const std::string& why) {
    for (auto& p : peers_)
        if (p->seat == seat && p->conn->open()) p->conn->send(kAnswerRefused, kv({{"index", std::to_string(index)}, {"reason", why}}));
}

void Host::sendGame(int seat) {
    if (!gameSource_) return;
    for (auto& p : peers_)
        if (p->seat == seat && p->conn->open()) p->conn->send(kGame, gameSource_());
}

std::vector<RemoteAnswer> Host::takeAnswers() { return std::move(answers_); }
std::vector<int> Host::takeResyncs() { return std::move(resyncs_); }
std::vector<RemoteAnswer> Host::takeTakeBacks() { return std::move(takeBacks_); }
std::vector<ChatLine> Host::takeChat() { return std::move(chat_); }
std::vector<std::string> Host::takeNotices() { return std::move(notices_); }

void Host::chat(int fromSeat, const std::string& text) {
    const std::string t = cleanLine(text, 160);
    if (t.empty()) return;
    const std::string body = kv({{"seat", std::to_string(fromSeat)}, {"text", t}});
    for (auto& p : peers_)
        if (p->seat >= 0 && p->conn->open()) p->conn->send(kChat, body);
}

void Host::close() {
    for (auto& p : peers_)
        if (p->conn->open()) {
            p->conn->send(kBye, kv({{"reason", "The host closed the game."}}));
            p->conn->close("");
        }
    peers_.clear();
    listener_.reset();
}

// ---------------------------------------------------------------- client
Client::Client() = default;
Client::~Client() { close(); }

bool Client::connect(const std::string& host, int port, int pin, const std::string& name, const std::string& version, std::string* err) {
    conn_ = net::Conn::connect(host, port, err);
    if (!conn_) return false;
    pin_ = pin;
    name_ = cleanName(name);
    version_ = version;
    phase_ = Phase::Connecting;
    return true;
}

void Client::poll(uint32_t now) {
    if (!conn_ || phase_ == Phase::Refused || phase_ == Phase::Lost) return;
    if (!lastHeard_) lastHeard_ = now;
    std::vector<net::Message> msgs;
    conn_->poll(msgs);
    if (conn_->open() && !helloSent_) {
        helloSent_ = true;
        conn_->send(kHello, kv({{"proto", std::to_string(kProtocol)}, {"version", version_}, {"pin", std::to_string(pin_)}, {"name", name_}}));
        lastHeard_ = now;
    }
    for (const net::Message& m : msgs) {
        lastHeard_ = now;
        if (m.type == kGame) {
            game_ = m.body;
            haveGame_ = true;
            if (seat_ >= 0) phase_ = Phase::Game;
            continue;
        }
        const auto f = parseKv(m.body);
        switch (m.type) {
            case kWelcome:
                seat_ = toInt(f, "seat");
                if (phase_ == Phase::Connecting) phase_ = haveGame_ ? Phase::Game : Phase::Lobby;
                break;
            case kRefuse:
                phase_ = Phase::Refused;
                reason_ = cleanLine(get(f, "reason"), 200);
                conn_->close("");
                return;
            case kLobby:
                lobby_.clear();
                for (int i = 0; i < 16; ++i) {
                    const std::string k = "line" + std::to_string(i);
                    if (f.count(k)) lobby_.push_back(cleanLine(f.at(k), 80));
                }
                colors_.clear();
                people_.clear();
                facs_.clear();
                facOptions_.clear();
                ready_.clear();
                if (f.count("fopts")) {  // (0.91.31) the faction choices offered
                    std::string all = f.at("fopts"), part;
                    std::stringstream ss(all);
                    while (std::getline(ss, part, ',') && facOptions_.size() < 256) facOptions_.push_back(parseChoice(part));
                }
                lobbySeen_ = true;
                coloursFixed_ = f.count("fixed") > 0;
                {  // (0.91.35) the group draft
                    auto ints = [&](const char* k) {
                        std::vector<int> v;
                        std::stringstream ss(get(f, k));
                        std::string part;
                        while (std::getline(ss, part, ',') && v.size() < 64) v.push_back(std::atoi(part.c_str()));
                        return v;
                    };
                    draft_ = DraftState{};
                    draft_.on = f.count("fdraft") > 0;
                    draft_.running = f.count("dorder") > 0;
                    draft_.order = ints("dorder");
                    draft_.offer = ints("doffer");
                    draft_.picks = ints("dpicks");
                    draft_.picks.resize(draft_.order.size(), -1);
                    for (int& x : draft_.offer)
                        if (x < 0 || x >= ti::kFactionCount) x = 0;
                    for (int& x : draft_.picks)
                        if (x >= ti::kFactionCount) x = -1;
                }
                for (int i = 0; i < 8; ++i) {
                    const std::string k = std::to_string(i);
                    if (f.count("name" + k)) names_[i] = cleanName(f.at("name" + k));
                    if (f.count("on" + k)) present_[i] = f.at("on" + k) == "1";
                    if (f.count("person" + k)) people_.insert(i);
                    if (f.count("fac" + k)) {  // (0.91.31)
                        facs_.resize(std::max(facs_.size(), size_t(i) + 1));
                        facs_[size_t(i)] = parseChoice(f.at("fac" + k));
                    }
                    if (f.count("ready" + k)) ready_.insert(i);
                    if (f.count("col" + k)) {
                        colors_.resize(size_t(i) + 1, -1);
                        colors_[size_t(i)] = std::max(-1, std::min(ti::kPlayerColours - 1, toInt(f, ("col" + k).c_str())));
                    }
                }
                break;
            case kAnswer: {
                HostAnswer h;
                h.index = toInt(f, "index");
                h.seat = toInt(f, "seat");
                h.hash = unhex64(get(f, "hash"));
                if (h.index >= 0 && ti::Answer::decode(get(f, "answer"), h.answer)) answers_.push_back(h);
                break;
            }
            case kAnswerRefused:
                notices_.push_back("The host refused that answer: " + cleanLine(get(f, "reason"), 160));
                break;
            case kChat:
                chat_.push_back({toInt(f, "seat"), cleanLine(get(f, "text"), 160)});
                break;
            case kBye:
                phase_ = Phase::Lost;
                reason_ = cleanLine(get(f, "reason"), 200);
                if (reason_.empty()) reason_ = "The host left.";
                conn_->close("");
                return;
            default:
                break;
        }
    }
    if (conn_->closed()) {
        phase_ = Phase::Lost;
        reason_ = conn_->error().empty() ? "The connection was lost." : conn_->error();
        if (!helloSent_) reason_ = "The host can't be reached. Check the code, and that the host is waiting.";
        return;
    }
    if (!conn_->open()) {
        if (int32_t(now - lastHeard_) > int32_t(kConnectWithin)) {
            conn_->close("");
            phase_ = Phase::Lost;
            reason_ = "The host can't be reached. Check the code, and that the host is waiting.";
        }
        return;
    }
    if (int32_t(now - lastPing_) >= int32_t(kPingEvery)) {
        lastPing_ = now;
        conn_->send(kPing, "");
    }
    if (int32_t(now - lastHeard_) > int32_t(kSilentFor)) {
        conn_->close("");
        phase_ = Phase::Lost;
        reason_ = "The host stopped answering.";
        return;
    }
    conn_->pump();  // (sends what was just queued)
}

bool Client::takeGame(std::string& saveText) {
    if (!haveGame_) return false;
    saveText = std::move(game_);
    game_.clear();
    haveGame_ = false;
    return true;
}

std::vector<HostAnswer> Client::takeAnswers() { return std::move(answers_); }
std::vector<ChatLine> Client::takeChat() { return std::move(chat_); }
std::vector<std::string> Client::takeNotices() { return std::move(notices_); }

void Client::sendAnswer(int index, const ti::Answer& a) {
    if (conn_ && conn_->open()) conn_->send(kAnswer, kv({{"index", std::to_string(index)}, {"answer", a.encode()}}));
}

void Client::requestResync(int index) {
    if (conn_ && conn_->open()) conn_->send(kResync, kv({{"index", std::to_string(index)}}));
}

std::string Client::nameOf(int seat) const {
    auto it = names_.find(seat);
    return it == names_.end() ? std::string() : it->second;
}
bool Client::present(int seat) const {
    auto it = present_.find(seat);
    return it != present_.end() && it->second;
}

void Client::pickFaction(const FactionChoice& c) {
    if (!conn_ || !conn_->open() || phase_ != Phase::Lobby) return;
    conn_->send(kPick, kv({{"faction", std::to_string(c.faction)}, {"home", std::to_string(c.home)}}));
}

void Client::setReady(bool on) {
    if (!conn_ || !conn_->open() || phase_ != Phase::Lobby) return;
    conn_->send(kPick, kv({{"ready", on ? "1" : "0"}}));
}

void Client::draftPick(int faction) {
    if (!conn_ || !conn_->open() || phase_ != Phase::Lobby) return;
    conn_->send(kPick, kv({{"draft", std::to_string(faction)}}));
}

void Client::pickColor(int color) {
    if (!conn_ || !conn_->open() || phase_ != Phase::Lobby) return;
    conn_->send(kPick, kv({{"color", std::to_string(color)}}));
}

void Client::takeBack(int index) {
    if (!conn_ || !conn_->open() || phase_ != Phase::Game) return;
    conn_->send(kTakeBack, kv({{"index", std::to_string(index)}}));
}

void Client::chat(const std::string& text) {
    const std::string t = cleanLine(text, 160);
    if (!t.empty() && conn_ && conn_->open()) conn_->send(kChat, kv({{"text", t}}));
}

void Client::close() {
    if (conn_ && conn_->open()) {
        conn_->send(kBye, kv({{"reason", "left"}}));
        conn_->close("");
    }
}

}  // namespace online
