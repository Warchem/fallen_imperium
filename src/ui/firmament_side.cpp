#include "ui/firmament_side.h"

#include <cstring>

#include "engine/data.h"
#include "engine/query.h"

using namespace ti;

namespace firmside {

bool turned(const Game& g, int p) { return p >= 0 && p < g.numPlayers && isFaction(g, p, "obsidian"); }

bool has(const Game& g, int p) {
    if (p < 0 || p >= g.numPlayers || !(g.modules & kModThundersEdge) || (g.modules & kModTwilight)) return false;
    return (isFaction(g, p, "firmament") || isFaction(g, p, "obsidian")) && findFaction("firmament") >= 0 && findFaction("obsidian") >= 0;
}

void view(const Game& g, int p, Game& out) {
    out = g;
    if (!has(g, p)) return;
    const bool toObs = !turned(g, p);
    Player& pl = out.players[size_t(p)];
    const int from = pl.faction, to = findFaction(toObs ? "obsidian" : "firmament");
    pl.faction = int8_t(to);
    // the technologies' other faces (Planesplitter, Neural Parasite)
    static const char* const kTech[2][2] = {{"planesplitter-firm", "planesplitter-obs"}, {"parasite-firm", "parasite-obs"}};
    for (const auto& f : kTech) {
        const int a = findTech(f[toObs ? 0 : 1]), b = findTech(f[toObs ? 1 : 0]);
        if (a < 0 || b < 0) continue;
        for (auto* v : {&pl.techs, &pl.exhaustedTechs})
            for (int16_t& t : *v)
                if (t == a) t = int16_t(b);
    }
    // the leaders as they lie when the sheet turns: the agent ready, the others still to unlock
    pl.leaders.clear();
    for (int i = 0; i < kLeaderCount; ++i)
        if (kLeaders[i].faction == to) pl.leaders.push_back({int16_t(i), uint8_t(kLeaders[i].type == kAgent ? kReady : kLocked)});
    // the unit cards of their own: flagship, mech (and a monument)
    for (int t = 0; t < kUnitTypes; ++t) {
        const int u = pl.unit[t];
        if (u < 0 || kUnits[u].faction != from) continue;
        for (int v = 0; v < kUnitCount; ++v)
            if (kUnits[v].faction == to && kUnits[v].type == kUnits[u].type && (kUnits[v].upgradeOf >= 0) == (kUnits[u].upgradeOf >= 0)) {
                pl.unit[t] = int16_t(v);
                break;
            }
    }
    // the home system: Cronos and Tallin / Cronos Hollow and Tallin Hollow
    const int home = pl.homeSystem, hs = findSystem(toObs ? "96b" : "96a");
    if (home >= 0 && home < int(out.systems.size()) && hs >= 0 && !std::strcmp(out.systems[size_t(home)].d().key, toObs ? "96a" : "96b")) {
        out.systems[size_t(home)].def = int16_t(hs);
        static const char* const kWorld[2][2] = {{"cronos", "cronoshollow"}, {"tallin", "tallinhollow"}};
        for (int16_t x : out.systems[size_t(home)].planets)
            for (const auto& w : kWorld)
                if (!std::strcmp(kPlanets[out.planets[size_t(x)].def].key, w[toObs ? 0 : 1])) {
                    const int d = findPlanet(w[toObs ? 1 : 0]);
                    if (d >= 0) out.planets[size_t(x)].def = int16_t(d);
                    break;
                }
    }
}

}  // namespace firmside
