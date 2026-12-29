// Named saves - see saves.h.
#include "game/saves.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>

#include "core/log.h"
#include "core/paths.h"
#include "engine/data.h"
#include "engine/state.h"
#include "game/session.h"
#include "platform/platform.h"

namespace saves {

namespace {
const char* const kMark = "#game ";  // the first of the lines after the answers

bool readAll(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}
bool writeAll(const std::string& path, const std::string& text) {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream o(tmp, std::ios::trunc | std::ios::binary);
        if (!o) return false;
        o << text;
        if (!o) return false;
    }
    if (replaceFile(tmp, path)) return true;
    std::remove(tmp.c_str());
    return false;
}
// the game itself: everything before the lines about it
std::string gameOf(const std::string& text) {
    const size_t at = text.find(std::string("\n") + kMark);
    return at == std::string::npos ? text : text.substr(0, at + 1);
}
std::string clean(const std::string& name) {
    std::string s;
    for (char ch : name) s += static_cast<unsigned char>(ch) < 32 ? ' ' : ch;
    while (!s.empty() && s.back() == ' ') s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    return s;
}
bool parse(const std::string& text, Info& out) {
    out = Info();
    if (text.compare(0, 13, "TI4MIYOO-SAVE") != 0) return false;
    std::istringstream in(text);
    std::string line;
    bool answers = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (!answers) {  // the setup, up to "answers N"
            if (line.compare(0, 3, "vp ") == 0) out.goal = std::atoi(line.c_str() + 3);
            else if (line.compare(0, 8, "modules ") == 0) out.modules = std::atoi(line.c_str() + 8);
            else if (line.compare(0, 8, "answers ") == 0) {
                out.answers = std::atoi(line.c_str() + 8);
                answers = true;
                const size_t at = text.find(std::string("\n") + kMark);  // (straight to the lines at the end)
                if (at == std::string::npos) return true;
                in.seekg(std::streamoff(at + 1));
            }
            continue;
        }
        if (line.compare(0, 6, kMark) == 0) {
            std::sscanf(line.c_str() + 6, "%d %d %lld", &out.round, &out.phase, &out.when);
        } else if (line.compare(0, 6, "#name ") == 0) {
            out.name = line.substr(6);
        } else if (line.compare(0, 6, "#seat ") == 0) {
            char key[64] = {};
            Seat s;
            int you = 0;
            if (std::sscanf(line.c_str() + 6, "%63s %d %d %d", key, &s.vp, &s.color, &you) == 4) {
                s.faction = std::strcmp(key, "-") ? key : "";
                s.you = you != 0;
                out.seats.push_back(s);
            }
        }
    }
    return answers;
}
std::string withName(const std::string& text, const std::string& name) {
    std::string t = text;
    const size_t old = t.find("\n#name ");
    if (old != std::string::npos) {
        const size_t end = t.find('\n', old + 1);
        t.erase(old, end == std::string::npos ? std::string::npos : end - old);
    }
    if (!name.empty()) {
        if (t.empty() || t.back() != '\n') t += '\n';
        if (t.find(std::string("\n") + kMark) == std::string::npos) t += std::string(kMark) + "0 0 " + std::to_string((long long)std::time(nullptr)) + "\n";
        t += "#name " + name + "\n";
    }
    return t;
}
std::string freeFile(const char* stem) {
    for (int k = 1; k < 10000; ++k) {
        char f[32];
        std::snprintf(f, sizeof f, "%s-%03d.ti4", stem, k);
        if (!GameSession::fileExists(folder() + f)) return f;
    }
    return std::string(stem) + ".ti4";
}
bool isKept(const std::string& file) { return file.compare(0, 5, "kept-") == 0; }
std::string livePath(bool twilight) { return twilight ? GameSession::twilightPath() : GameSession::savePath(); }
}  // namespace

const Seat* Info::you() const {
    for (const Seat& s : seats)
        if (s.you) return &s;
    return nullptr;
}

std::string folder() {
    const std::string& p = GameSession::savePath();
    const size_t slash = p.find_last_of("/\\");
    const std::string base = slash == std::string::npos ? std::string() : p.substr(0, slash + 1);
#ifdef _WIN32
    return base + "saves\\";
#else
    return base + "saves/";
#endif
}

std::string trailer(const GameSession& s) {
    const ti::Game& g = s.game();
    std::string o = std::string(kMark) + std::to_string(int(g.round)) + " " + std::to_string(int(g.phase)) + " " + std::to_string((long long)std::time(nullptr)) + "\n";
    for (int p = 0; p < g.numPlayers; ++p) {
        const ti::Player& pl = g.players[size_t(p)];
        o += std::string("#seat ") + (pl.faction >= 0 ? ti::kFactions[pl.faction].key : "-") + " " + std::to_string(int(pl.vp)) + " " + std::to_string(int(pl.color)) +
             (p == s.seat() ? " 1\n" : " 0\n");
    }
    return o;
}

bool read(const std::string& path, Info& out) {
    std::string t;
    return readAll(path, t) && parse(t, out);
}

std::vector<Slot> list() {
    std::vector<Slot> v;
    for (const std::string& f : paths::files(folder(), ".ti4")) {
        Slot s;
        s.file = f;
        if (!read(folder() + f, s.info)) continue;
        s.kept = isKept(f);
        v.push_back(s);
    }
    std::stable_sort(v.begin(), v.end(), [](const Slot& a, const Slot& b) { return a.info.when > b.info.when; });
    return v;
}

bool any() { return !paths::files(folder(), ".ti4").empty(); }

std::string suggest(const GameSession& s) {
    const ti::Game& g = s.game();
    const int me = s.seat();
    std::string base = me >= 0 && me < g.numPlayers && g.players[size_t(me)].faction >= 0 ? std::string(ti::factionShortName(g.players[size_t(me)].faction)) : std::string("Game");
    base += " round " + std::to_string(std::max(1, int(g.round)));
    const std::vector<Slot> all = list();
    std::string name = base;
    for (int k = 2; k < 100; ++k) {
        if (std::none_of(all.begin(), all.end(), [&](const Slot& x) { return x.info.name == name; })) break;
        name = base + " - " + std::to_string(k);
    }
    return name;
}

bool write(GameSession& s, const std::string& name, const std::string& file) {
    if (!s.engine().started() || !paths::ensure(folder())) return false;
    std::string n = clean(name);
    if (n.empty()) n = suggest(s);
    const std::string f = file.empty() || isKept(file) ? freeFile("save") : file;
    if (!writeAll(folder() + f, s.engine().saveText() + trailer(s) + "#name " + n + "\n")) {
        LOG("saves: could not write %s%s", folder().c_str(), f.c_str());
        return false;
    }
    LOG("saves: \"%s\" written to %s", n.c_str(), f.c_str());
    return true;
}

bool rename(const std::string& file, const std::string& name) {
    const std::string n = clean(name);
    std::string t;
    if (n.empty() || !readAll(folder() + file, t)) return false;
    if (!isKept(file)) return writeAll(folder() + file, withName(t, n));
    // one kept by itself: with a name it is yours, and stays
    if (!writeAll(folder() + freeFile("save"), withName(t, n))) return false;
    std::remove((folder() + file).c_str());
    return true;
}

bool remove(const std::string& file) { return std::remove((folder() + file).c_str()) == 0; }

void keepLive(bool twilight) {
#if defined(__arm__)
    (void)twilight;  // (the Miyoo has no list to find it in)
#else
    std::string t;
    Info i;
    if (!readAll(livePath(twilight), t) || !parse(t, i)) return;
    if (i.answers <= 0 || (!i.seats.empty() && i.round <= 1 && i.phase <= int(ti::Phase::Strategy))) return;  // (nothing has happened in it yet)
    const std::string game = gameOf(t);
    std::vector<Slot> kept;
    for (const Slot& s : list()) {
        std::string x;
        if (readAll(folder() + s.file, x) && gameOf(x) == game) return;  // (that very position is saved already)
        if (s.kept) kept.push_back(s);
    }
    if (!paths::ensure(folder())) return;
    const std::string f = int(kept.size()) >= kKeptMost ? kept.back().file : freeFile("kept");  // (newest first: the oldest makes room)
    for (size_t k = size_t(kKeptMost); k < kept.size(); ++k) std::remove((folder() + kept[k].file).c_str());
    if (writeAll(folder() + f, withName(t, ""))) LOG("saves: the game under Continue kept as %s", f.c_str());
#endif
}

std::unique_ptr<GameSession> load(const std::string& file, std::string* err) {
    Info i;
    const std::string path = folder() + file;
    if (!read(path, i)) {
        if (err) *err = "the file is gone or damaged";
        return nullptr;
    }
    std::unique_ptr<GameSession> s(new GameSession());
    s->setSavePath(path);
    if (!s->loadSaved(err)) return nullptr;
    const bool tw = (s->game().modules & ti::kModTwilight) != 0;
    keepLive(tw);
    s->setSavePath(tw ? livePath(true) : std::string());
    if (!s->save()) LOG("saves: the loaded game could not be written to the live save");
    LOG("saves: loaded %s", file.c_str());
    return s;
}

}  // namespace saves
