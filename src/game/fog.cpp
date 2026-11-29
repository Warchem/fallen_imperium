#include "game/fog.h"

namespace fog {

using namespace ti;

std::vector<uint8_t> sight(const Game& g, int me) {
    const int ns = int(g.systems.size());
    std::vector<uint8_t> seen(size_t(ns), 0);
    if (me < 0 || me >= g.numPlayers) {
        seen.assign(size_t(ns), 1);
        return seen;
    }
    for (int i = 0; i < ns; ++i) {
        const SystemState& sy = g.systems[size_t(i)];
        const Force& sp = sy.space[size_t(me)];
        bool here = !sp.empty(), eyes = sp.ships() > 0 || sp.count(UnitType::PDS) > 0;
        for (int16_t x : sy.planets) {
            const PlanetState& ps = g.planets[size_t(x)];
            if (ps.owner == me || !ps.units[size_t(me)].empty()) here = true;
            if (ps.units[size_t(me)].count(UnitType::PDS) > 0) eyes = true;
        }
        if (here) seen[size_t(i)] = 1;
        if (eyes)
            for (int16_t a : sy.adj)
                if (a >= 0 && a < ns) seen[size_t(a)] = 1;
    }
    return seen;
}

void View::reset() {
    viewer_ = -1;
    version_ = built_ = ~0ull;
    src_ = nullptr;
    seen_.clear();
    mem_.clear();
}

void View::refresh(const Game& g, int viewer, uint64_t version) {
    if (viewer != viewer_) {  // (another seat: its own memory - the session keeps one View per seat)
        mem_.clear();
        viewer_ = viewer;
        version_ = ~0ull;
    }
    src_ = &g;
    if (version == version_) return;
    version_ = version;
    seen_ = sight(g, viewer);
    const int ns = int(g.systems.size());
    if (int(mem_.size()) < ns) mem_.resize(size_t(ns));  // (new tiles: the Fracture, tiles added at the board's edge)
    for (int i = 0; i < ns; ++i) {
        if (!seen_[size_t(i)]) continue;
        const SystemState& sy = g.systems[size_t(i)];
        Memory& m = mem_[size_t(i)];
        m.round = int16_t(g.round);
        m.any = false;
        m.ships = 0;
        m.space.assign(size_t(kSides), Force{});
        m.planets.clear();
        for (int q = 0; q < kSides; ++q) {
            if (q == viewer) continue;
            m.space[size_t(q)] = sy.space[size_t(q)];
            if (!sy.space[size_t(q)].empty()) m.any = true;
            m.ships += sy.space[size_t(q)].ships();
        }
        for (int16_t x : sy.planets) {
            Planet pm;
            pm.planet = x;
            pm.units.assign(size_t(kSides), Force{});
            bool some = false;
            for (int q = 0; q < kSides; ++q) {
                if (q == viewer) continue;
                pm.units[size_t(q)] = g.planets[size_t(x)].units[size_t(q)];
                if (!pm.units[size_t(q)].empty()) some = true;
            }
            if (some) {
                m.any = true;
                m.planets.push_back(std::move(pm));
            }
        }
    }
}

int View::lastSeen(int sys) const {
    if (sys < 0 || size_t(sys) >= mem_.size()) return -1;
    return mem_[size_t(sys)].round;
}

bool View::remembers(int sys) const {
    return !sees(sys) && sys >= 0 && size_t(sys) < mem_.size() && mem_[size_t(sys)].any;
}

int View::ghostShips(int sys) const { return remembers(sys) ? mem_[size_t(sys)].ships : 0; }

const Game& View::hidden() const {
    build();
    return hidden_;
}

const Game& View::known() const {
    build();
    return known_;
}

void View::build() const {
    if (!src_ || built_ == version_) return;
    built_ = version_;
    const Game& g = *src_;
    hidden_ = g;
    const int me = viewer_;
    const int ns = std::min(int(g.systems.size()), int(seen_.size()));
    for (int i = 0; i < ns; ++i) {
        if (seen_[size_t(i)]) continue;
        SystemState& sy = hidden_.systems[size_t(i)];
        for (int q = 0; q < kSides; ++q) {
            if (q == me) continue;
            sy.space[size_t(q)] = Force{};
            for (int16_t x : sy.planets) hidden_.planets[size_t(x)].units[size_t(q)] = Force{};
        }
        sy.tokens = uint16_t(me >= 0 ? sy.tokens & (1u << me) : 0);  // (your own command token stays)
    }
    known_ = hidden_;
    for (int i = 0; i < ns && size_t(i) < mem_.size(); ++i) {
        if (seen_[size_t(i)] || !mem_[size_t(i)].any) continue;
        const Memory& m = mem_[size_t(i)];
        SystemState& sy = known_.systems[size_t(i)];
        for (int q = 0; q < kSides && size_t(q) < m.space.size(); ++q)
            if (q != me) sy.space[size_t(q)] = m.space[size_t(q)];
        for (const Planet& pm : m.planets) {
            if (pm.planet < 0 || size_t(pm.planet) >= known_.planets.size()) continue;
            for (int q = 0; q < kSides && size_t(q) < pm.units.size(); ++q)
                if (q != me) known_.planets[size_t(pm.planet)].units[size_t(q)] = pm.units[size_t(q)];
        }
    }
}

}  // namespace fog
