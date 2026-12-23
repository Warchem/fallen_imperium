// (0.91.61, owner 2026-12-22 23:02 CST "Difficulty level adjustments sound great") Levels that think differently -
// TI4_UITEST_ONLY=levels:
//  1. Easy's mistakes come about as often as set (secrets forgotten ~35%, publics ~8%, a reckless round ~30% from round 2,
//     a bad trade ~40%), and the same answer every time for the same game, round and key; none in round 1's reckless check;
//  2. nobody else makes them: Normal, Hard, Competitive, the A.I., a person's seat, the tutorial's set rounds (1-3);
//  3. the scoring answers: Easy sometimes says no to a secret or public objective it has done, never to the winning point,
//     never outside the status phase;
//  4. (0.91.63) standing: neutral at first, good with a promise between them, hostile once attacked or against a player close
//     to winning; a neutral player's opening backs a demand (our ships and ground forces next door), not an attack; the A.I.
//     level never punishes;
//  5. Hard and up see an opening (against a player they stand badly with): another player's planet with no ground forces and no ships (not at Normal; not once a
//     ground force or a ship is there), their home with no ships (more), a fleet on its own far from home (not with a ship
//     of theirs next to it, not next to their home).
#include <cstdio>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/data.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "engine/rng.h"
#include "engine/state.h"

using namespace ti;

namespace {
int g_wrong = 0, g_cases = 0;
void report(const std::string& what, bool ok, const std::string& detail) {
    ++g_cases;
    if (!ok) ++g_wrong;
    std::printf("levels: %s - %s: %s\n", what.c_str(), detail.c_str(), ok ? "OK" : "WRONG");
}

// a 4-player game at `level`, seat 0 a person, run to round 2's action phase
Game startGame(int level, uint32_t seed) {
    Engine e;
    Setup s;
    s.players = 4;
    s.human = 0;
    s.seed = seed;
    s.draft = 0;
    s.aiLevel = level;
    e.start(s);
    Rng rng(3);
    for (int steps = 0; e.waiting() && steps < 40000; ++steps) {
        const Game& g = e.game();
        if (g.round >= 2 && g.phase == Phase::Action) break;
        if (!e.answer(aiAnswer(g, e.decision(), rng))) break;
    }
    return e.game();
}

int rate(const Game& g, int p, Slip kind, int n) {
    int k = 0;
    for (int i = 0; i < n; ++i) k += aiSlip(g, p, kind, uint32_t(i)) ? 1 : 0;
    return k;
}

std::vector<int> objectivesOfKind(bool secret) {
    std::vector<int> v;
    for (int o = 0; o < kObjectiveCount; ++o)
        if ((kObjectives[o].kind == 3) == secret && kObjectives[o].points == 1) v.push_back(o);
    return v;
}

// how often seat p answers "don't score" to each of these objectives in the status phase
int forgotten(const Game& g, int p, Tag tag, const std::vector<int>& objs) {
    int k = 0;
    Rng rng(5);
    for (int o : objs) {
        Decision d;
        d.player = p;
        d.tag = tag;
        d.options.push_back({o, kObjectives[o].name, ""});
        d.options.push_back({-1, "Don't score", ""});
        AiSeat seat(p);
        const Answer a = aiAnswer(g, d, rng);
        if (!a.picks.empty() && a.picks[0] == -1) ++k;
    }
    return k;
}

void slips() {
    Game g = startGame(0, 4101);
    g.round = 4;
    const int p = 1;
    const int n = 2000;
    const int sec = rate(g, p, Slip::ForgetSecret, n), pub = rate(g, p, Slip::ForgetPublic, n), bad = rate(g, p, Slip::BadTrade, n);
    report("Easy forgets secrets about 35% of the time", sec > n * 30 / 100 && sec < n * 40 / 100, std::to_string(sec) + " of " + std::to_string(n));
    report("Easy forgets publics about 8% of the time", pub > n * 5 / 100 && pub < n * 11 / 100, std::to_string(pub) + " of " + std::to_string(n));
    report("Easy takes a bad trade about 40% of the time", bad > n * 35 / 100 && bad < n * 45 / 100, std::to_string(bad) + " of " + std::to_string(n));
    int reck = 0, same = 0, r1 = 0;
    for (int r = 2; r <= 9; ++r)
        for (int q = 1; q < 4; ++q) {
            g.round = int8_t(r);
            const bool a = aiSlip(g, q, Slip::Reckless), b = aiSlip(g, q, Slip::Reckless);
            reck += a ? 1 : 0;
            same += a == b ? 1 : 0;
        }
    for (int q = 1; q < 4; ++q) {
        g.round = 1;
        r1 += aiSlip(g, q, Slip::Reckless) ? 1 : 0;
    }
    report("Easy has reckless rounds, not every round", reck > 0 && reck < 24, std::to_string(reck) + " of 24 player-rounds");
    report("the same answer every time it is asked", same == 24, std::to_string(same) + " of 24");
    report("never a reckless round 1", r1 == 0, std::to_string(r1));
    g.round = 4;
    report("never for a person's seat", rate(g, 0, Slip::ForgetSecret, 200) == 0 && !aiSlip(g, 0, Slip::Reckless), "seat 0");
    Game t = g;
    t.tutorial = true;
    t.round = 3;
    report("never in the tutorial's set rounds", rate(t, p, Slip::ForgetSecret, 200) == 0, "round 3");
    t.round = 5;
    report("the tutorial after round 3: Easy as usual", rate(t, p, Slip::ForgetSecret, 200) > 0, "round 5");
    Game off = g;
    {
        int other = 0;
        for (int lv = 1; lv <= 4; ++lv) {
            for (int q = 0; q < off.numPlayers; ++q) off.players[size_t(q)].aiLevel = int8_t(lv);
            off.aiLevel = int8_t(lv);
            other += rate(off, p, Slip::ForgetSecret, 200) + rate(off, p, Slip::BadTrade, 200) + (aiSlip(off, p, Slip::Reckless) ? 1 : 0);
        }
        report("no level above Easy makes them", other == 0, std::to_string(other));
    }
}

void scoring() {
    Game g = startGame(0, 4103);
    g.phase = Phase::Status;
    g.round = 4;
    const int p = 2;
    const std::vector<int> secrets = objectivesOfKind(true), publics = objectivesOfKind(false);
    g.players[size_t(p)].vp = 0;
    const int fs = forgotten(g, p, Tag::ScoreSecret, secrets), fp = forgotten(g, p, Tag::ScorePublic, publics);
    report("Easy sometimes doesn't score a secret it has done", fs > 0 && fs < int(secrets.size()),
           std::to_string(fs) + " of " + std::to_string(secrets.size()));
    report("... or a public one", fp > 0 && fp < int(publics.size()), std::to_string(fp) + " of " + std::to_string(publics.size()));
    g.players[size_t(p)].vp = int8_t(g.vpGoal - 1);
    report("never the winning point", forgotten(g, p, Tag::ScoreSecret, secrets) == 0 && forgotten(g, p, Tag::ScorePublic, publics) == 0,
           "at " + std::to_string(g.vpGoal - 1) + " points");
    g.players[size_t(p)].vp = 0;
    g.phase = Phase::Action;
    report("never outside the status phase", forgotten(g, p, Tag::ScoreSecret, secrets) == 0, "action phase");
    g.phase = Phase::Status;
    for (int q = 0; q < g.numPlayers; ++q) g.players[size_t(q)].aiLevel = 2;
    report("Hard always scores", forgotten(g, p, Tag::ScoreSecret, secrets) + forgotten(g, p, Tag::ScorePublic, publics) == 0, "level 2");
}

void openings() {
    Game g = startGame(2, 4107);
    g.round = 4;
    const int p = 1, q = 2;
    for (int x = 0; x < g.numPlayers; ++x)
        for (size_t s = 0; s < g.systems.size(); ++s) g.systems[s].space[size_t(x)] = Force();  // (no ships anywhere)
    // a planet of q's away from home with nobody on it
    int pl = -1;
    for (size_t x = 0; x < g.planets.size() && pl < 0; ++x) {
        const SystemState& ss = g.systems[size_t(g.planets[x].system)];
        if (ss.home < 0 && int(g.planets[x].system) != g.mecatol() && !g.planets[x].destroyed) pl = int(x);
    }
    if (pl < 0) {
        report("a planet for the test", false, "none");
        return;
    }
    for (int x = 0; x < g.numPlayers; ++x) g.planets[size_t(pl)].units[size_t(x)] = Force();
    g.planets[size_t(pl)].owner = int8_t(q);
    for (int x = 0; x < g.numPlayers; ++x) g.players[size_t(x)].vp = 2;
    // (0.91.63) standing: neutral at first - no punishing, but the opening backs a demand once our ships are near
    {
        AiSeat seat(p);
        report("standing: neutral to start with", aiStanding(g, p, q) == Standing::Neutral, std::to_string(int(aiStanding(g, p, q))));
        report("neutral: no attack for an opening", aiPunishPlanet(g, p, pl) == 0.f, "planet");
    }
    {
        Game h = g;
        const int ps = int(h.planets[size_t(pl)].system);
        int nb = -1;
        for (int x : systemsWithin(h, ps, 1))
            if (x != ps && !h.systems[size_t(x)].isHyperlane()) nb = x;
        if (nb >= 0) {
            h.systems[size_t(nb)].space[size_t(p)].add(UnitType::Carrier, 1);
            h.systems[size_t(nb)].space[size_t(p)].add(UnitType::Infantry, 2);
            AiSeat seat(p);
            report("neutral: the opening backs a demand (our carrier next door)", aiOpeningToThreaten(h, p, q) == ps,
                   std::to_string(aiOpeningToThreaten(h, p, q)) + " for " + std::to_string(ps));
            h.planets[size_t(pl)].units[size_t(q)].add(UnitType::Infantry, 2);
            report("... not when they hold it better than we can take it", aiOpeningToThreaten(h, p, q) != ps, "2 infantry against 2");
        }
    }
    {
        Game h = g;
        Promise pr;
        pr.kind = PromiseKind::NoAttack;
        pr.by = int8_t(q);
        pr.to = int8_t(p);
        pr.untilRound = int8_t(h.round + 2);
        h.promises.push_back(pr);
        AiSeat seat(p);
        report("standing: good with a promise between us", aiStanding(h, p, q) == Standing::Good, "no-attack promise");
    }
    {
        Game h = g;
        h.players[size_t(q)].vp = int8_t(h.vpGoal - 2);
        AiSeat seat(p);
        report("standing: hostile to a player close to winning", aiStanding(h, p, q) == Standing::Hostile, "2 points short");
    }
    g.players[size_t(p)].pers.attacks[size_t(q)] = 1;  // they attacked us: hostile from here on
    float v;
    {
        AiSeat seat(p);
        report("standing: hostile once they attacked us", aiStanding(g, p, q) == Standing::Hostile, "attacked");
        v = aiPunishPlanet(g, p, pl);
    }
    report("Hard: a planet with nobody on it is an opening (hostile)", v > 0.f, std::to_string(v));
    {
        Game h = g;
        for (int x = 0; x < h.numPlayers; ++x) h.players[size_t(x)].aiLevel = 4;
        h.aiLevel = 4;
        AiSeat seat(p);
        report("the A.I. level doesn't punish", aiPunishPlanet(h, p, pl) == 0.f, "level 4");
    }
    {
        Game h = g;
        for (int x = 0; x < h.numPlayers; ++x) h.players[size_t(x)].aiLevel = 1;
        AiSeat seat(p);
        report("Normal doesn't look for openings", aiPunishPlanet(h, p, pl) == 0.f, "level 1");
    }
    {
        Game h = g;
        h.planets[size_t(pl)].units[size_t(q)].add(UnitType::Infantry, 1);
        AiSeat seat(p);
        report("one infantry there: no opening", aiPunishPlanet(h, p, pl) == 0.f, "infantry");
    }
    {
        Game h = g;
        h.systems[size_t(h.planets[size_t(pl)].system)].space[size_t(q)].add(UnitType::Destroyer, 1);
        AiSeat seat(p);
        report("a ship of theirs in the system: no opening", aiPunishPlanet(h, p, pl) == 0.f, "destroyer");
    }
    // q's home with no ships: worth more than a planet
    const int hs = g.players[size_t(q)].homeSystem;
    if (hs >= 0 && !g.systems[size_t(hs)].planets.empty()) {
        const int hp = g.systems[size_t(hs)].planets[0];
        Game h = g;
        h.planets[size_t(hp)].owner = int8_t(q);
        h.planets[size_t(hp)].units[size_t(q)] = Force();
        h.planets[size_t(hp)].units[size_t(q)].add(UnitType::Infantry, 2);
        AiSeat seat(p);
        const float hv = aiPunishPlanet(h, p, hp);
        report("Hard: a home with no ships is an opening, bigger", hv > v, std::to_string(hv) + " against " + std::to_string(v));
        h.systems[size_t(hs)].space[size_t(q)].add(UnitType::Cruiser, 1);
        report("... not with a ship of theirs at home", aiPunishPlanet(h, p, hp) == 0.f, "cruiser");
    }
    // a lone fleet of q's far from home
    int far = -1;
    for (size_t s = 0; s < g.systems.size() && far < 0; ++s) {
        if (g.systems[s].isHyperlane() || g.systems[s].home >= 0) continue;
        bool nearHome = false;
        for (int x : systemsWithin(g, int(s), 2)) nearHome = nearHome || x == hs;
        if (!nearHome) far = int(s);
    }
    if (far >= 0 && hs >= 0) {
        Game h = g;
        h.systems[size_t(far)].space[size_t(q)].add(UnitType::Cruiser, 2);
        float fv;
        {
            AiSeat seat(p);
            fv = aiPunishFleet(h, p, far, q, 0.8f);
        }
        report("Hard: a fleet on its own far from home is an opening", fv > 0.f, std::to_string(fv));
        {
            AiSeat seat(p);
            report("... not at poor odds", aiPunishFleet(h, p, far, q, 0.4f) == 0.f, "odds 0.4");
        }
        int nb = -1;
        for (int x : systemsWithin(h, far, 1))
            if (x != far && !h.systems[size_t(x)].isHyperlane()) nb = x;
        if (nb >= 0) {
            h.systems[size_t(nb)].space[size_t(q)].add(UnitType::Destroyer, 1);
            AiSeat seat(p);
            report("... not with a ship of theirs next to it", aiPunishFleet(h, p, far, q, 0.8f) == 0.f, "destroyer next door");
        }
    }
    {
        Game h = g;
        int adj = -1;
        for (int16_t a : h.systems[size_t(hs)].adj)
            if (!h.systems[size_t(a)].isHyperlane()) adj = a;
        if (adj >= 0) {
            h.systems[size_t(adj)].space[size_t(q)].add(UnitType::Cruiser, 2);
            AiSeat seat(p);
            report("... not next to their home", aiPunishFleet(h, p, adj, q, 0.8f) == 0.f, "next to home");
        }
    }
}
}  // namespace

int levelsTest(const std::string& outDir) {
    (void)outDir;
    slips();
    scoring();
    openings();
    std::printf("levels: %d cases, %d wrong\n", g_cases, g_wrong);
    return g_wrong;
}
