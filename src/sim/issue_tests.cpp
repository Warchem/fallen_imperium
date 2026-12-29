// Players' reports on GitHub, checked on the engine (TI4_UITEST_ONLY=issues; 0.80.1).
// Issue #3 "Vuil'raith cannot build with their own captured units": the Vuil'raith with 2 dreadnoughts on the board and 3 of
// their own dreadnoughts captured by The Terror Between (on their faction sheet) produce a dreadnought at home - Amalgamation
// gives one of them back to produce it, so the production must be allowed.
#include <cstdio>
#include <string>
#include <vector>

#include "engine/data.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "engine/state.h"
#include "ai/ai.h"
#include "engine/rng.h"
#include "ai/ai_internal.h"
#include <cstdlib>
#include <memory>
#include "app/app.h"
#include "app/recap.h"
#include "core/input.h"
#include "core/settings.h"
#include "game/session.h"
#include "gfx/canvas.h"
#include "platform/platform.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/retro.h"
#include "ui/turn_ui.h"
#include "ui/faction_pieces.h"
#include "ui/firmament_side.h"
#include "ui/monument_card.h"
#include "engine/breakthroughs.h"
#include "ui/breakthrough_card.h"
#include "game/saves.h"
#include "core/paths.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <set>

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
bool openTileOfGameScene(Scene* s, int sys);  // app/scene_game.cpp
int recapStateOfGameScene(Scene* s, const recap::Recap** r, const recap::Summary** sum, int* step, int* page);

using namespace ti;

// (0.91.73) one tactical action of seat 0 in a real game: played up to its first turn of round 1 (or 2), `setup` changes the table, then it
// activates `target` and `drive` answers what it wants to (false: the computer's answer)
namespace {
struct TurnRun {
    bool ready = false, over = false;
    std::string refused;
    std::vector<std::string> log;
};
template <class SetupFn, class DriveFn>
TurnRun runTurn(ti::Engine& e, const ti::Setup& s, SetupFn setup, DriveFn drive) {
    using namespace ti;
    TurnRun r;
    e.start(s);
    Rng rng(11);
    int target = -1;
    bool acted = false;
    for (int step = 0; step < 20000 && e.waiting() && !r.over; ++step) {
        const Decision d = e.decision();
        Answer a = aiAnswer(e.game(), d, rng);
        if (!acted) {
            if (e.game().phase == Phase::Action && d.player == 0 && d.tag == Tag::ActionChoice) {
                target = setup(e.g());
                if (target < 0) return r;
                r.ready = acted = true;
                e.takeEvents();
                a = Answer{};
                a.picks = {0};
            }
        } else if (d.tag == Tag::Activate) {
            a = Answer{};
            a.picks = {target};
        } else {
            Answer b;
            if (drive(e.game(), d, b)) a = b;
        }
        std::string why;
        if (!e.answer(a, &why)) {
            r.refused = d.prompt + " [" + why + "] " + d.context;
            for (const std::string& l : r.log) r.refused += "\n    " + l;
            return r;
        }
        for (const Event& ev : e.takeEvents()) {
            if (!acted) continue;
            if (ev.kind == EventKind::TurnEnd && ev.player == 0) r.over = true;
            if (!ev.text.empty()) r.log.push_back(ev.text);
        }
    }
    return r;
}
void clearSystem(ti::Game& g, int s) {
    for (int q = 0; q < g.numPlayers; ++q) {
        g.systems[size_t(s)].space[size_t(q)] = {};
        for (int16_t x : g.systems[size_t(s)].planets) g.planets[size_t(x)].units[size_t(q)] = {};
    }
    g.systems[size_t(s)].tokens = 0;
}
bool plain(const ti::Game& g, int s) {
    const ti::SystemState& sy = g.systems[size_t(s)];
    return sy.home < 0 && !sy.isHyperlane() && !sy.offBoard && !sy.fracture && !sy.d().anomalies && !sy.d().wormholes && !sy.custodians;
}
}  // namespace

// GitHub #42 #43 #45 #48 #50 (0.91.73, rules 66)
int issues66() {
    using namespace ti;
    int problems = 0;
    auto check = [&](const std::string& what, bool ok) {
        std::printf("rules 66: %s: %s\n", what.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++problems;
    };
    // ---- #48: Foresight takes a mech along
    for (int fixes : {66, 65}) {
        Setup s;
        s.players = 4;
        s.human = -1;
        s.seed = 77;
        s.draft = 0;
        s.fixes = fixes;
        s.factions = {findFaction("sol"), findFaction("naalu"), findFaction("hacan"), findFaction("letnev")};
        Engine e;
        int at = -1, from = -1, dest = -1, pl = -1;
        bool offered = false;
        const TurnRun r = runTurn(e, s,
            [&](Game& g) {
                for (size_t x = 0; x < g.systems.size() && at < 0; ++x) {
                    if (!plain(g, int(x)) || g.systems[x].planets.empty()) continue;
                    from = dest = -1;
                    for (int16_t n : g.systems[x].adj) {
                        if (!plain(g, n)) continue;
                        if (from < 0) from = n;
                        else if (dest < 0) dest = n;
                    }
                    if (dest >= 0) at = int(x);
                }
                if (at < 0) return -1;
                for (int x : {at, from, dest}) clearSystem(g, x);
                pl = g.systems[size_t(at)].planets[0];
                g.planets[size_t(pl)].owner = 1;
                g.planets[size_t(pl)].units[1].add(UnitType::Mech, 1);
                g.planets[size_t(pl)].units[1].add(UnitType::Infantry, 1);
                g.systems[size_t(at)].space[1].add(UnitType::Carrier, 1);
                g.systems[size_t(from)].space[0].add(UnitType::Cruiser, 2);
                g.players[1].strategy = 3;
                g.players[1].actionCards.clear();
                return at;
            },
            [&](const Game& g, const Decision& d, Answer& a) {
                if (d.tag == Tag::Movement) {
                    a.data = {from, -1, int(UnitType::Cruiser), 2};
                    return true;
                }
                if (d.prompt.rfind("Foresight: spend", 0) == 0) {
                    a.picks = {dest};
                    return true;
                }
                if (d.prompt.rfind("Foresight: take", 0) == 0) {
                    offered = true;
                    for (const Option& o : d.options)
                        if (o.label.find("ech") != std::string::npos) a.picks.push_back(o.id);
                    (void)g;
                    return true;
                }
                return false;
            });
        const Game& g = e.game();
        const int there = dest >= 0 ? g.systems[size_t(dest)].space[1].count(UnitType::Mech) : -1;
        const int left = pl >= 0 ? g.planets[size_t(pl)].units[1].count(UnitType::Mech) : -1;
        if (!r.refused.empty()) std::printf("  refused: %s\n", r.refused.c_str());
        check("#48 Foresight and a mech (rules " + std::to_string(fixes) + "): offered " + std::to_string(offered) + ", with the ships " +
                  std::to_string(there) + ", left on the planet " + std::to_string(left),
              r.ready && offered && (fixes >= 66 ? there == 1 && left == 0 : there == 0));
    }
    // ---- #50: Impactor I infantry land where they bombarded
    for (int fixes : {66, 65}) {
        Setup s;
        s.players = 4;
        s.human = -1;
        s.seed = 78;
        s.draft = 0;
        s.fixes = fixes;
        s.modules |= kModDiscordant;
        s.factions = {findFaction("zelian"), findFaction("sol"), findFaction("hacan"), findFaction("letnev")};
        Engine e;
        int at = -1, from = -1, pa = -1, pb = -1;
        bool landed = false, refusedElse = false, botOk = false, told = false;
        const TurnRun r = runTurn(e, s,
            [&](Game& g) {
                for (size_t x = 0; x < g.systems.size() && at < 0; ++x) {
                    if (!plain(g, int(x)) || g.systems[x].planets.size() != 2) continue;
                    from = -1;
                    for (int16_t n : g.systems[x].adj)
                        if (from < 0 && plain(g, n)) from = n;
                    if (from >= 0) at = int(x);
                }
                if (at < 0) return -1;
                clearSystem(g, at);
                clearSystem(g, from);
                pa = g.systems[size_t(at)].planets[0];
                pb = g.systems[size_t(at)].planets[1];
                for (int x : {pa, pb}) {
                    g.planets[size_t(x)].owner = 1;
                    g.planets[size_t(x)].units[1].add(UnitType::Infantry, 4);
                }
                g.systems[size_t(from)].space[0].add(UnitType::Carrier, 1);
                g.systems[size_t(from)].space[0].add(UnitType::Infantry, 4);
                for (Player& q : g.players) q.actionCards.clear();
                return at;
            },
            [&](const Game& g, const Decision& d, Answer& a) {
                const int inf = int(UnitType::Infantry);
                if (d.tag == Tag::Movement) {
                    a.data = {from, -1, int(UnitType::Carrier), 1, from, -1, inf, 4};
                    return true;
                }
                if (d.tag == Tag::BombardPlan) {
                    a.data = {pa, inf, 2};
                    return true;
                }
                if (d.tag == Tag::LandForces) {
                    landed = true;
                    told = d.commits.size() == 2 && d.commits[0] == pa && d.commits[1] == 2 && d.context.find("Impactor I") != std::string::npos;
                    const int n = g.systems[size_t(at)].space[0].count(UnitType::Infantry);  // (their agent may have used one)
                    Answer x;
                    x.data = {pb, inf, n};
                    refusedElse = d.validate && !d.validate(x).empty();
                    Rng rr(3);
                    botOk = d.validate && d.validate(aiAnswer(g, d, rr)).empty();
                    if (fixes >= 66) a.data = {pa, inf, 2, pb, inf, n - 2};
                    else a = x;
                    return true;
                }
                return false;
            });
        if (!r.refused.empty()) std::printf("  refused: %s\n", r.refused.c_str());
        check("#50 Impactor I (rules " + std::to_string(fixes) + "): told " + std::to_string(told) + ", landing all of them on the other planet " +
                  (refusedElse ? "refused" : "allowed") + ", the bots' plan " + (botOk ? "fits" : "doesn't fit"),
              r.ready && landed && botOk && r.refused.empty() && (fixes >= 66 ? told && refusedElse : !refusedElse && !told));
    }
    // ---- #43: the Eye of Vogul next to the Ionian Fuel Refinery
    for (int fixes : {66, 65}) {
        Setup s;
        s.players = 6;
        s.human = -1;
        s.seed = 79;
        s.draft = 0;
        s.fixes = fixes;
        Engine e;
        bool found = false;
        std::string eyeAndBoost, twoBoosts, mixed, tooMany;
        int rolled = 0;
        const TurnRun r = runTurn(e, s,
            [&](Game& g) {
                // cruisers (move 2) three systems away: from two such systems into one empty system
                g.players[0].techs.clear();
                for (auto& q : g.players) q.actionCards.clear();
                const int cr = int(UnitType::Cruiser);
                for (size_t t = 0; t < g.systems.size() && !found; ++t) {
                    if (!plain(g, int(t)) || g.systems[t].hasToken(0) || otherShipsIn(g, 0, int(t))) continue;
                    std::vector<int> far;
                    for (size_t f = 0; f < g.systems.size(); ++f)
                        if (plain(g, int(f)) && !g.systems[f].hasToken(0) && !otherShipsIn(g, 0, int(f)) && hexDistance(g.systems[f].pos, g.systems[t].pos) == 3) far.push_back(int(f));
                    if (far.size() < 2) continue;
                    const int keepS = g.activeSystem, keepP = g.activePlayer;
                    const auto keepFx = g.fx;
                    g.activeSystem = int16_t(t);
                    g.activePlayer = 0;
                    g.fx.tempesta = true;
                    g.players[0].fleet = 8;
                    const int A = far[0], B = far[1];
                    const auto sa = g.systems[size_t(A)].space[0], sb = g.systems[size_t(B)].space[0];
                    g.systems[size_t(A)].space[0].add(UnitType::Cruiser, 3);
                    g.systems[size_t(B)].space[0].add(UnitType::Cruiser, 1);
                    const Reach ra = shipReach(g, 0, A, int(t), UnitType::Cruiser, 1), rb = shipReach(g, 0, B, int(t), UnitType::Cruiser, 1);
                    if (ra.ok && ra.needsBonus && rb.ok && rb.needsBonus) {
                        g.fx.vogul = {int16_t(A * 16 + cr), int16_t(A * 16 + cr)};
                        eyeAndBoost = checkMovePlan(g, 0, int(t), {A, -1, cr, 2, B, -1, cr, 1});  // two by the Eye, one with the refinery
                        mixed = checkMovePlan(g, 0, int(t), {A, -1, cr, 3});                      // two by the Eye, a third of them with it
                        tooMany = checkMovePlan(g, 0, int(t), {A, -1, cr, 3, B, -1, cr, 1});      // two without a boost of their own
                        g.fx.vogul.clear();
                        twoBoosts = checkMovePlan(g, 0, int(t), {A, -1, cr, 2, B, -1, cr, 1});
                        found = true;
                    }
                    g.systems[size_t(A)].space[0] = sa;
                    g.systems[size_t(B)].space[0] = sb;
                    g.fx = keepFx;
                    g.activeSystem = int16_t(keepS);
                    g.activePlayer = int8_t(keepP);
                }
                return -1;
            },
            [&](const Game&, const Decision&, Answer&) { return false; });
        (void)r;
        (void)rolled;
        std::printf("  rules %d: Eye 2 + refinery 1: \"%s\"; Eye 2 + 1 of the same: \"%s\"; one too many: \"%s\"; without the Eye: \"%s\"\n", fixes,
                    eyeAndBoost.c_str(), mixed.c_str(), tooMany.c_str(), twoBoosts.c_str());
        check("#43 the Eye of Vogul and the Ionian Fuel Refinery (rules " + std::to_string(fixes) + ")",
              found && !tooMany.empty() && !twoBoosts.empty() && (fixes >= 66 ? eyeAndBoost.empty() && mixed.empty() : !eyeAndBoost.empty()));
    }
    // ... and played: the relic, two ships by the Eye, a third of the same kind with the refinery
    for (int fixes : {66, 65}) {
        Setup s;
        s.players = 6;
        s.human = -1;
        s.seed = 79;
        s.draft = 0;
        s.fixes = fixes;
        s.modules |= kModUncharted | kModThundersEdge;
        Engine e;
        int from = -1, at = -1, arrived = -1;
        bool used = false;
        const TurnRun r = runTurn(e, s,
            [&](Game& g) {
                g.players[0].techs.clear();
                g.players[0].fleet = 8;
                g.players[0].relics.push_back(int16_t(findRelic("eye_of_vogul")));
                for (auto& q : g.players) q.actionCards.clear();
                for (size_t t = 0; t < g.systems.size() && at < 0; ++t)
                    for (size_t f = 0; f < g.systems.size() && at < 0; ++f) {
                        if (!plain(g, int(t)) || !plain(g, int(f)) || g.systems[t].hasToken(0) || g.systems[f].hasToken(0)) continue;
                        if (hexDistance(g.systems[f].pos, g.systems[t].pos) != 3 || otherShipsIn(g, 0, int(f)) || otherShipsIn(g, 0, int(t))) continue;
                        g.systems[f].space[0].add(UnitType::Cruiser, 3);
                        const Reach ra = shipReach(g, 0, int(f), int(t), UnitType::Cruiser, 1);
                        if (ra.ok && ra.needsBonus) at = int(t), from = int(f);
                        else g.systems[f].space[0].remove(UnitType::Cruiser, 3);
                    }
                return at;
            },
            [&](const Game& g, const Decision& d, Answer& a) {
                if (d.prompt.rfind("Purge the Eye of Vogul", 0) == 0) {
                    a.picks = {1};
                    return used = true;
                }
                if (d.prompt.rfind("Eye of Vogul: which", 0) == 0) {
                    for (const Option& o : d.options)
                        if (o.id % 4096 == from * 16 + int(UnitType::Cruiser)) a.picks.push_back(o.id);
                    return true;
                }
                if (d.tag == Tag::Movement) {
                    e.g().fx.tempesta = true;  // (the refinery: one ship)
                    a.data = {from, -1, int(UnitType::Cruiser), 3};
                    if (d.validate && !d.validate(a).empty()) a.data = {from, -1, int(UnitType::Cruiser), 2};
                    if (d.validate && !d.validate(a).empty()) a.data.clear();
                    (void)g;
                    return true;
                }
                return false;
            });
        arrived = at >= 0 ? e.game().systems[size_t(at)].space[0].count(UnitType::Cruiser) : -1;
        if (!r.refused.empty()) std::printf("  refused: %s\n", r.refused.c_str());
        check("#43 played (rules " + std::to_string(fixes) + "): " + std::to_string(arrived) + " of 3 cruisers arrive",
              r.ready && used && r.refused.empty() && (fixes >= 66 ? arrived == 3 : arrived < 3));
    }
    // ---- #45: Thunder's Edge leaves a frontier token where it lands
    for (int fixes : {66, 65}) {
        int placed = 0, withToken = 0, kept = 0;
        for (uint32_t seed = 1; seed <= 14 && withToken < 2; ++seed) {
            Setup s;
            s.players = 6;
            s.human = -1;
            s.seed = 900 + seed;
            s.draft = 0;
            s.fixes = fixes;
            s.modules |= kModThundersEdge;
            Engine e;
            e.start(s);
            Rng rng(seed);
            std::vector<char> before;
            for (int step = 0; step < 60000 && e.waiting() && e.game().round <= 5; ++step) {
                before.clear();
                for (const SystemState& sy : e.game().systems) before.push_back(sy.frontier);
                if (!e.answer(aiAnswer(e.game(), e.decision(), rng))) break;
                const int te = e.game().teSystem;
                if (te < 0) continue;
                ++placed;
                if (before[size_t(te)]) {
                    ++withToken;
                    kept += e.game().systems[size_t(te)].frontier;
                }
                break;
            }
        }
        check("#45 Thunder's Edge (rules " + std::to_string(fixes) + "): placed " + std::to_string(placed) + " times, " + std::to_string(withToken) +
                  " on a frontier token, kept " + std::to_string(kept),
              withToken > 0 && kept == (fixes >= 66 ? withToken : 0));
    }
    // ---- #42: extra votes only when they change who wins; Ancient Burial Sites only at someone with cultural planets
    {
        Setup s;
        s.players = 4;
        s.human = -1;
        s.seed = 80;
        s.draft = 0;
        Engine e;
        e.start(s);
        Rng rng(5);
        for (int step = 0; step < 60000 && e.waiting() && !(e.game().phase == Phase::Action && e.game().round >= 2); ++step)
            if (!e.answer(aiAnswer(e.game(), e.decision(), rng))) break;
        Game g = e.game();
        int elect = -1;
        for (int a = 0; a < kAgendaCount; ++a)
            if (std::string(kAgendas[a].key) == "warrant") elect = a;
        g.phase = Phase::Agenda;
        g.currentAgenda = int16_t(elect);
        g.speaker = 3;
        g.votedFor.assign(size_t(g.numPlayers), kNoVote);
        g.voteCount.assign(size_t(g.numPlayers), 0);
        auto vote = [&](int q, int who, int n) { g.votedFor[size_t(q)] = who, g.voteCount[size_t(q)] = n; };
        int need = 0;
        vote(0, 1, 12), vote(1, 1, 6), vote(2, 2, 7), vote(3, 1, 2);  // (their screenshot: 7 for itself against 20)
        g.players[2].tradeGoods = 3;
        const float lost = aiExtraVotesWorth(g, 2, 3, true, &need);
        const int lostNeed = need;
        vote(0, 0, 9), vote(1, 1, 2), vote(3, kNoVote, 0);  // 7 against 9: 3 more win it
        g.players[2].tradeGoods = 6;
        const float win = aiExtraVotesWorth(g, 2, 6, true, &need);
        const int winNeed = need;
        vote(0, 0, 4);  // 7 against 4: it wins anyway
        const float safe = aiExtraVotesWorth(g, 2, 6, true, &need);
        check("#42 more votes: out of reach " + std::to_string(lost) + " (" + std::to_string(lostNeed) + "), 3 short " + std::to_string(win) + " (" +
                  std::to_string(winNeed) + "), already winning " + std::to_string(safe),
              elect >= 0 && lost == 0.f && lostNeed == 0 && win > 0.f && winNeed == 3 && safe == 0.f);
        // Distinguished Councilor: the last to vote, 7 against 11 (5 more win it), against 20 (they don't)
        g.votedFor.assign(size_t(g.numPlayers), kNoVote);
        vote(0, 0, 11), vote(1, 1, 2), vote(3, 3, 7);
        const float d1 = aiExtraVotesWorth(g, 3, 5, false, &need);
        vote(0, 0, 20);
        const float d2 = aiExtraVotesWorth(g, 3, 5, false, &need);
        check("#42 Distinguished Councilor: 7 against 11 " + std::to_string(d1) + ", against 20 " + std::to_string(d2), d1 > 0.4f && d2 == 0.f);
        // the card questions themselves
        Decision c;
        c.player = 0;
        c.kind = DecisionKind::Pick;
        c.tag = Tag::PlayActionCard;
        c.window = int(Win::AgendaStart);
        c.options = {{findActionCard("abs"), "Ancient Burial Sites", ""}, {-1, "Don't", ""}};
        for (size_t x = 0; x < g.planets.size(); ++x)
            if (hasTraitOf(g, int(x), Trait::Cultural)) g.planets[x].owner = -1;
        const Answer no = aiAnswer(g, c, rng);
        std::vector<int> cul;
        for (size_t x = 0; x < g.planets.size() && cul.size() < 3; ++x)
            if (hasTraitOf(g, int(x), Trait::Cultural) && planetInfluence(g, int(x)) >= 1) cul.push_back(int(x));
        for (int x : cul) g.planets[size_t(x)].owner = 2, g.planets[size_t(x)].exhausted = false;
        g.players[1].vp = 9;  // (the leader: they have no cultural planet)
        const Answer yes = aiAnswer(g, c, rng);
        Decision t = c;
        t.tag = Tag::CardTarget;
        t.card = findActionCard("abs");
        t.options = {{0, "0", ""}, {1, "1", ""}, {2, "2", ""}, {3, "3", ""}};
        const Answer who = aiAnswer(g, t, rng);
        check("#42 Ancient Burial Sites: nobody has cultural planets - " + std::string(no.picks.size() && no.picks[0] < 0 ? "kept" : "PLAYED") +
                  "; player 2 has " + std::to_string(cul.size()) + " - " + (yes.picks.size() && yes.picks[0] >= 0 ? "played" : "KEPT") + " at player " +
                  std::to_string(who.picks.empty() ? -1 : who.picks[0]),
              no.picks.size() && no.picks[0] < 0 && yes.picks.size() && yes.picks[0] >= 0 && who.picks.size() && who.picks[0] == 2);
    }
    return problems;
}

// TI4_ISSUESHOTS=1 (with TI4_SCALE, TI4_SCREENW, TI4_VOIDFALL_PC=1, TI4_TILESET): the questions the fixes changed on the real game screen -
// issue_land.ppm (Impactor I), issue_move.ppm (the Eye of Vogul), issue_te.ppm (Thunder's Edge next to a frontier token)
void issueShots(const std::string& outDir) {
    using namespace ti;
    const float scale = std::getenv("TI4_SCALE") ? float(std::atof(std::getenv("TI4_SCALE"))) : 1.f;
    const int W = std::getenv("TI4_SCREENW") ? std::atoi(std::getenv("TI4_SCREENW")) : 640;
    const int tiles = std::getenv("TI4_TILESET") ? std::atoi(std::getenv("TI4_TILESET")) : 5;
    const char* onlyKind = std::getenv("TI4_ISSUEKIND");  // (3: Captain Mendosa next to Gravity Drive)
    for (int kind = 0; kind < 4; ++kind) {
        if (onlyKind && std::atoi(onlyKind) != kind) continue;
        std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
        Settings settings;
        settings.setInt("ai_speed", 2);
        settings.setInt("card_pause", 0);
        settings.setInt("tileset", tiles);
        App app(*plat, settings);
        retro::setTileset(tiles);
        GameSession::savePath() = outDir + "/issueshots.ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        Setup s;
        s.players = kind == 1 ? 6 : 4;
        s.human = 0;
        s.seed = kind == 1 ? 79 : 78;
        s.draft = 0;
        s.modules |= kModDiscordant | kModUncharted | kModThundersEdge;
        s.factions = {findFaction("zelian"), findFaction("sol"), findFaction("hacan"), findFaction("letnev")};
        if (kind == 1) s.factions.push_back(-1), s.factions.push_back(-1);
        if (kind == 3) s.factions[0] = findFaction("saar");
        if (!session->startNew(s)) return;
        GameSession* sp = session.get();
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        Input in;
        Canvas c(W, 480, scale);
        Rng rng(33);
        uint32_t t = 1000;
        int at = -1, from = -1, pa = -1, settle = -1;
        const int inf = int(UnitType::Infantry), cr = int(UnitType::Cruiser);
        for (int guard = 0; guard < 60000; ++guard) {
            in.beginFrame();
            in.update(t);
            const bool nudge = settle < 0 && guard % 12 == 0;  // (cards that wait, the letter, the opening: as a person would)
            if (nudge && !sp->humanToAnswer()) in.handle(Btn::A, true, t);
            scene->update(app, in, t);
            if (settle >= 0 || guard % 8 == 0) scene->draw(app, c, t);
            in.beginFrame();
            in.handle(Btn::A, false, t + 1);
            t += 33;
            if (settle >= 0) {
                if (++settle < 120) continue;
                const Canvas& pic = app.sizedCanvas();  // (the game layer's own canvas)
                const std::string path = outDir + (kind == 0 ? "/issue_land.ppm" : kind == 1 ? "/issue_move.ppm" : kind == 2 ? "/issue_te.ppm" : "/issue_mendosa.ppm");
                if (FILE* fp = std::fopen(path.c_str(), "wb")) {
                    std::fprintf(fp, "P6\n%d %d\n255\n", pic.pw(), pic.ph());
                    for (int i = 0; i < pic.pw() * pic.ph(); ++i) {
                        const uint32_t v = pic.pixels()[i];
                        const unsigned char b[3] = {(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v};
                        std::fwrite(b, 1, 3, fp);
                    }
                    std::fclose(fp);
                    std::printf("issueshots: %s\n", path.c_str());
                }
                break;
            }
            if (!sp->humanToAnswer()) continue;
            const Decision d = sp->engine().decision();
            if (d.player != 0) continue;
            Answer a = aiAnswer(sp->game(), d, rng);
            if (at < 0 && d.tag == Tag::ActionChoice && sp->game().phase == Phase::Action) {
                Game& g = sp->engine().g();
                for (auto& q : g.players) q.actionCards.clear();
                for (size_t x = 0; x < g.systems.size() && at < 0; ++x)
                    for (size_t f = 0; f < g.systems.size() && at < 0; ++f) {
                        if (!plain(g, int(x)) || !plain(g, int(f)) || x == f || hexDistance(g.systems[f].pos, g.systems[x].pos) != (kind == 1 ? 3 : kind == 3 ? 2 : 1)) continue;
                        if (g.systems[x].hasToken(0) || g.systems[f].hasToken(0)) continue;
                        if (kind == 0 && g.systems[x].planets.size() != 2) continue;
                        if (kind == 2 && !g.systems[x].planets.empty()) continue;
                        if (kind == 1 && (otherShipsIn(g, 0, int(x)) || otherShipsIn(g, 0, int(f)))) continue;
                        at = int(x), from = int(f);
                    }
                if (at < 0) return;
                clearSystem(g, at);
                clearSystem(g, from);
                if (kind == 0) {
                    pa = g.systems[size_t(at)].planets[0];
                    for (int16_t x : g.systems[size_t(at)].planets) g.planets[size_t(x)].owner = 1, g.planets[size_t(x)].units[1].add(UnitType::Infantry, 4);
                    g.systems[size_t(from)].space[0].add(UnitType::Carrier, 1);
                    g.systems[size_t(from)].space[0].add(UnitType::Infantry, 4);
                } else if (kind == 3) {  // the flagship and a carrier, both 1 short; a cruiser is the fastest
                    g.players[0].techs.push_back(int16_t(findTech("gd")));
                    g.players[0].fleet = 8;
                    for (SystemState& sy : g.systems)
                        for (int u : kShipIdx) sy.space[0].n[u] = sy.space[0].dmg[u] = 0;
                    g.systems[size_t(from)].space[0].add(UnitType::Flagship, 1);
                    g.systems[size_t(from)].space[0].add(UnitType::Infantry, 2);
                    for (size_t f = 0; f < g.systems.size(); ++f)
                        if (plain(g, int(f)) && int(f) != from && hexDistance(g.systems[f].pos, g.systems[size_t(at)].pos) == 2 && !otherShipsIn(g, 0, int(f))) {
                            g.systems[f].space[0].add(UnitType::Carrier, 1);
                            g.systems[f].space[0].add(UnitType::Cruiser, 1);
                            break;
                        }
                } else if (kind == 1) {
                    g.players[0].relics.push_back(int16_t(findRelic("eye_of_vogul")));
                    g.players[0].fleet = 8;
                    g.systems[size_t(from)].space[0].add(UnitType::Cruiser, 3);
                } else {
                    PlanetState ps;
                    ps.def = int16_t(findPlanet("thundersedge"));
                    ps.system = int16_t(at);
                    g.systems[size_t(at)].planets.push_back(int16_t(g.planets.size()));
                    g.planets.push_back(ps);
                    g.systems[size_t(at)].frontier = true;
                    g.teSystem = int16_t(at);
                    openTileOfGameScene(scene.get(), at);
                    settle = 0;
                    continue;
                }
                a = Answer{};
                a.picks = {0};
            } else if (at >= 0 && d.tag == Tag::Activate) {
                a = Answer{};
                a.picks = {at};
            } else if (d.prompt.rfind("Purge the Eye of Vogul", 0) == 0) {
                a = Answer{};
                a.picks = {1};
            } else if (d.prompt.rfind("Eye of Vogul: which", 0) == 0) {
                a = Answer{};
                for (const Option& o : d.options)
                    if (o.id % 4096 == from * 16 + cr) a.picks.push_back(o.id);
            } else if (at >= 0 && kind == 3 && d.tag == Tag::Faction && d.ability == int(Ab::SaarAgent)) {
                a = Answer{};
                a.picks = {1};
            } else if (at >= 0 && d.tag == Tag::Movement) {
                if (kind == 1 || kind == 3) {
                    if (kind == 1) sp->engine().g().fx.tempesta = true;
                    settle = 0;
                    continue;
                }
                a = Answer{};
                a.data = {from, -1, int(UnitType::Carrier), 1, from, -1, inf, 4};
            } else if (at >= 0 && kind == 0 && d.tag == Tag::BombardPlan) {
                a = Answer{};
                a.data = {pa, inf, 2};
            } else if (at >= 0 && kind == 0 && d.tag == Tag::LandForces) {
                settle = 0;
                continue;
            }
            std::string why;
            if (!sp->submit(a, &why, t)) {
                std::printf("issueshots: refused %s [%s]\n", d.prompt.c_str(), why.c_str());
                return;
            }
        }
    }
}

// TI4_STALLME=1: the person IS the Yssaril, everyone else has passed: Stall Tactics, then their own next turn at once - it must take an action
// and Pass (with the end-of-turn step on and off: TI4_STALLEND=0)
int stallMine(const std::string& outDir) {
    using namespace ti;
    const float scale = std::getenv("TI4_SCALE") ? float(std::atof(std::getenv("TI4_SCALE"))) : 1.f;
    const int W = std::getenv("TI4_SCREENW") ? std::atoi(std::getenv("TI4_SCREENW")) : 640;
    int bad = 0;
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", std::getenv("TI4_STALLSPEED") ? std::atoi(std::getenv("TI4_STALLSPEED")) : 1);
    settings.setInt("end_turn_step", std::getenv("TI4_STALLEND") ? std::atoi(std::getenv("TI4_STALLEND")) : 1);
    if (std::getenv("TI4_STALLCARDS")) settings.setInt("card_pause", std::atoi(std::getenv("TI4_STALLCARDS")));
    App app(*plat, settings);
    GameSession::savePath() = outDir + "/stall.ti4";
    std::unique_ptr<GameSession> session(new GameSession());
    Setup s;
    s.players = 4;
    s.human = 0;
    s.seed = 78;
    s.draft = 0;
    s.modules |= kModThundersEdge;
    // (TI4_STALLME=2: the person is the Saar and borrows the Yssaril's Stall Tactics - Deepgloom Executable)
    const bool borrowed = std::string(std::getenv("TI4_STALLME")) == "2";
    s.factions = {findFaction(borrowed ? "saar" : "yssaril"), findFaction(borrowed ? "yssaril" : "sol"), findFaction("hacan"), findFaction("letnev")};
    if (!session->startNew(s)) return 1;
    GameSession* sp = session.get();
    std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
    Input in;
    Canvas c(W, 480, scale);
    Rng rng(33);
    uint32_t t = 1000;
    int count = 0;
    auto frames = [&](int n, bool nudge) {
        for (int k = 0; k < n; ++k) {
            in.beginFrame();
            in.update(t);
            if (nudge && ++count % 15 == 0 && !sp->humanToAnswer()) in.handle(Btn::A, true, t);
            scene->update(app, in, t);
            if (k % 3 == 0) scene->draw(app, c, t);
            in.beginFrame();
            in.handle(Btn::A, false, t + 1);
            t += 33;
        }
    };
    auto press = [&](Btn b) {
        in.beginFrame();
        in.handle(b, true, t);
        scene->update(app, in, t);
        scene->draw(app, c, t);
        t += 33;
        in.beginFrame();
        in.handle(b, false, t);
        scene->update(app, in, t);
        t += 33;
    };
    bool set = false;
    int stalls = 0;
    std::string trail;
    for (int guard = 0; guard < 20000; ++guard) {
        frames(4, true);
        if (!sp->humanToAnswer()) continue;
        const Decision d = sp->engine().decision();
        Game& g = sp->engine().g();
        if (!set && d.tag == Tag::ActionChoice && g.phase == Phase::Action) {
            set = true;
            for (int q = 1; q < 4; ++q) g.players[size_t(q)].passed = true;
            Player& y = g.players[0];
            y.actionCards.clear();
            for (int k = 0; k < 6; ++k) y.actionCards.push_back(int16_t(k * 3));
            y.tactic = 3;
            if (borrowed) g.players[1].breakthrough = 1;
            for (int8_t cd : y.cards) y.cardsUsed |= uint8_t(1u << cd);  // (so that Pass is there too)
            Answer first;  // (this question was asked before: its tactical action, then the turns that count)
            first.picks = {0};
            std::string w;
            if (!sp->submit(first, &w, t)) return 1;
            continue;
        }
        std::string why;
        if (!set) {
            if (!sp->submit(aiAnswer(sp->game(), d, rng), &why, t)) return 1;
            continue;
        }
        trail += " > " + d.prompt;
        if (d.tag == Tag::ActionChoice) {
            std::string opts;
            int stall = -1, pass = -1, tactical = -1;
            for (const Option& o : d.options) {
                opts += (opts.empty() ? "" : ", ") + o.label + (o.enabled ? "" : " (off)");
                if (o.label.find("Stall Tactics") != std::string::npos) stall = o.id;
                if (o.id == 99) pass = o.id;
                if (o.id == 0) tactical = o.id;
            }
            std::printf("stallmine: turn %d after %d stalls: %s\n", int(g.players[0].turns), stalls, opts.c_str());
            if (stalls >= 3 || stall < 0) {
                // by the buttons: the turn has to take Pass
                frames(60, false);
                const int n0 = sp->engine().answerCount();
                if (tactical < 0 || pass < 0) ++bad, std::printf("stallmine: WRONG - no tactical action / no Pass\n");
                for (int k = 0; k < 12; ++k) {
                    press(Btn::Right);
                    press(Btn::A);
                    if (sp->engine().answerCount() > n0) break;
                    press(Btn::B);
                }
                const bool moved = sp->engine().answerCount() > n0;
                std::printf("stallmine: the buttons %s\n", moved ? "work" : "do NOTHING");
                bad += moved ? 0 : 1;
                break;
            }
            Answer a;
            a.picks = {stall};
            if (!sp->submit(a, &why, t)) {
                std::printf("stallmine: refused: %s\n", why.c_str());
                return 1;
            }
            ++stalls;
            continue;
        }
        Answer a = aiAnswer(sp->game(), d, rng);
        std::string o;
        for (const Option& op : d.options) o += " [" + op.label + (op.enabled ? "" : " off") + "]";
        if (stalls > 0) std::printf("stallmine:   asked \"%s\"%s\n", d.prompt.c_str(), d.options.size() < 9 ? o.c_str() : " ...");
        if (!sp->submit(a, &why, t)) return 1;
    }
    std::printf("stallmine: %d stalls, %d wrong;%s\n", stalls, bad, trail.c_str());
    return bad;
}

// (0.91.75, the tester: "After yssaril plays stall tactics it triggers a new turn for me (everybody else passed) but does not allow me to play
// actions or to pass" - not found: 40 games, 242 turns after a stall, all fine) TI4_STALLWIDE=n: n different games (every expansion) on the real screen: the Saar (a person) and the Yssaril keep each other's round going;
// on every turn of the person after a stall the buttons must bring an answer, and nothing may stand still for a minute
int stallWide(const std::string& outDir, int n) {
    using namespace ti;
    int bad = 0, turns = 0, after = 0;
    const int from = std::getenv("TI4_STALLFROM") ? std::atoi(std::getenv("TI4_STALLFROM")) : 0;
    for (int k = from; k < from + n; ++k) {
        std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
        Settings settings;
        settings.setInt("ai_speed", k % 4);
        settings.setInt("card_pause", (k / 4) % 3);
        settings.setInt("turn_summary", (k / 2) % 4);
        settings.setInt("end_turn_step", k % 3 != 0);
        App app(*plat, settings);
        GameSession::savePath() = outDir + "/stallwide.ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        Setup s;
        s.players = 3 + k % 4;
        s.human = 0;
        s.seed = uint32_t(9100 + k);
        s.draft = 0;
        s.modules = k % 2 ? 63u : (s.modules | kModThundersEdge);
        s.factions = {k % 5 == 4 ? -1 : findFaction("saar"), findFaction("yssaril")};
        while (int(s.factions.size()) < s.players) s.factions.push_back(-1);
        if (!session->startNew(s)) return 1;
        GameSession* sp = session.get();
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        Input in;
        Canvas c(854, 480, 1.f);
        Rng rng(uint32_t(k) + 3u);
        uint32_t t = 1000, idle = 0;
        int count = 0, last = -1, mine = 0;
        auto frame = [&](int press) {
            in.beginFrame();
            in.update(t);
            if (press >= 0) in.handle(Btn(press), true, t);
            scene->update(app, in, t);
            if (++count % 5 == 0 || press >= 0) scene->draw(app, c, t);
            in.beginFrame();
            if (press >= 0) in.handle(Btn(press), false, t + 1);
            t += 33;
        };
        for (int guard = 0; guard < 60000 && mine < 14 && !sp->over(); ++guard) {
            frame(guard % 10 == 0 && !sp->humanToAnswer() ? int(Btn::A) : -1);
            if (sp->engine().answerCount() != last) last = sp->engine().answerCount(), idle = t;
            if (t - idle > 90000) {
                std::printf("stallwide: game %d STANDS STILL: waits for %d \"%s\" holding %d presenting %d\n", k, sp->engine().decision().player,
                            sp->engine().decision().prompt.c_str(), sp->holding(), sp->presenting(t));
                ++bad;
                break;
            }
            if (!sp->humanToAnswer()) continue;
            const Decision d = sp->engine().decision();
            Game& g = sp->engine().g();
            if (d.tag == Tag::ActionChoice && g.phase == Phase::Action && g.round >= 1) {
                ++turns, ++mine;
                bool stalled = false;
                const auto& fd = sp->feed();
                for (size_t i = fd.size() > 6 ? fd.size() - 6 : 0; i < fd.size(); ++i) stalled = stalled || fd[i].text.find("stalls (Stall Tactics)") != std::string::npos;
                after += stalled;
                for (int q = 2; q < s.players; ++q) g.players[size_t(q)].passed = true;
                Player& y = g.players[1];
                while (y.actionCards.size() < 9) y.actionCards.push_back(int16_t((mine * 7 + int(y.actionCards.size()) * 5) % 40));
                y.tactic = 0;
                for (int8_t cd : y.cards) y.cardsUsed |= uint8_t(1u << cd);
                for (int w = 0; w < 75; ++w) frame(-1);  // (2.5 s: the recap opens by itself)
                const int n0 = sp->engine().answerCount();
                int presses = 0;
                for (; presses < 24 && sp->engine().answerCount() == n0; ++presses) frame(int(presses % 4 == 0 ? Btn::A : presses % 4 == 3 ? Btn::Down : Btn::B)), frame(-1);  // (B twice: out of the recap's replay)
                if (sp->engine().answerCount() == n0 && sp->engine().waiting()) {
                    std::string o;
                    for (const Option& op : d.options) o += " [" + op.label + (op.enabled ? "" : " off") + "]";
                    const recap::Recap* rc = nullptr;
                    const recap::Summary* su = nullptr;
                    int st = 0, pg = 0;
                    const int rs = recapStateOfGameScene(scene.get(), &rc, &su, &st, &pg);
                    std::printf("stallwide: game %d (%s) round %d turn %d: the buttons do NOTHING (recap %d):%s\n", k, stalled ? "after a stall" : "no stall", g.round,
                                int(g.players[0].turns), rs, o.c_str());
                    ++bad;
                    break;
                }
                continue;
            }
            std::string why;
            Answer a = aiAnswer(sp->game(), d, rng);
            if (d.tag == Tag::ActivateConfirm) a = Answer{}, a.picks = {1};
            if (!sp->submit(a, &why, t)) {
                std::printf("stallwide: game %d refused %s [%s]\n", k, d.prompt.c_str(), why.c_str());
                break;
            }
        }
    }
    std::printf("stallwide: %d games, %d turns (%d right after a stall), %d wrong\n", n, turns, after, bad);
    return bad;
}

// (0.91.75, rules 67; the tester: "Captain Mendosa does not work properly, ships that do not reach a place like flagship cannot be chosen to
// receive the extra movement") Captain Mendosa next to Gravity Drive, his carrier's pick-ups, and nothing for free
int issues67() {
    using namespace ti;
    int problems = 0;
    auto check = [&](const std::string& what, bool ok) {
        std::printf("rules 67: %s: %s\n", what.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++problems;
    };
    for (int fixes : {67, 66}) {
        Setup s;
        s.players = 4;
        s.human = -1;
        s.seed = 81;
        s.draft = 0;
        s.fixes = fixes;
        s.factions = {findFaction("saar"), findFaction("sol"), findFaction("hacan"), findFaction("letnev")};
        Engine e;
        bool done = false;
        runTurn(e, s,
            [&](Game& g) {
                Player& me = g.players[0];
                me.techs.clear();
                me.techs.push_back(int16_t(findTech("gd")));
                me.fleet = 12;
                for (auto& q : g.players) q.actionCards.clear();
                for (size_t x = 0; x < g.systems.size(); ++x) g.systems[x].space[0] = {};
                const int fl = int(UnitType::Flagship), ca = int(UnitType::Carrier), cr = int(UnitType::Cruiser), dr = int(UnitType::Dreadnought), inf = int(UnitType::Infantry);
                for (size_t t = 0; t < g.systems.size() && !done; ++t) {
                    if (!plain(g, int(t)) || otherShipsIn(g, 0, int(t))) continue;
                    // two systems 2 moves away (move 1: one short), a third 2 away, and the one between
                    std::vector<int> two;
                    for (size_t f = 0; f < g.systems.size(); ++f)
                        if (plain(g, int(f)) && !otherShipsIn(g, 0, int(f)) && !g.systems[f].hasToken(0) && hexDistance(g.systems[f].pos, g.systems[t].pos) == 2) two.push_back(int(f));
                    if (two.size() < 3) continue;
                    g.activeSystem = int16_t(t);
                    g.activePlayer = 0;
                    const int A = two[0], B = two[1], C = two[2];
                    g.systems[size_t(A)].space[0].add(UnitType::Flagship, 1);
                    g.systems[size_t(B)].space[0].add(UnitType::Carrier, 1);
                    g.systems[size_t(C)].space[0].add(UnitType::Dreadnought, 1);
                    g.systems[size_t(C)].space[0].add(UnitType::Cruiser, 1);  // (move 2: the fastest)
                    int mid = -1;  // where the carrier passes: an infantry waits in space there
                    for (int16_t n : g.systems[size_t(B)].adj)
                        for (int16_t m : g.systems[t].adj)
                            if (n == m && plain(g, n) && !otherShipsIn(g, 0, n)) mid = n;
                    const Reach ra = shipReach(g, 0, A, int(t), UnitType::Flagship, 1), rb = shipReach(g, 0, B, int(t), UnitType::Carrier, 1),
                                rc = shipReach(g, 0, C, int(t), UnitType::Dreadnought, 1);
                    if (mid < 0 || maxShipMove(g) != 2 || !(ra.ok && ra.needsBonus && rb.ok && rb.needsBonus && rc.ok && rc.needsBonus)) {
                        for (int x : {A, B, C}) g.systems[size_t(x)].space[0] = {};
                        continue;
                    }
                    auto plan = [&](const std::vector<int>& d) { return checkMovePlan(g, 0, int(t), d); };
                    const std::string one = plan({A, -1, fl, 1}), both = plan({A, -1, fl, 1, B, -1, ca, 1});
                    g.fx.mendosa = true;
                    const std::string bothM = plan({A, -1, fl, 1, B, -1, ca, 1}), three = plan({A, -1, fl, 1, B, -1, ca, 1, C, -1, dr, 1});
                    me.techs.clear();
                    g.systems[size_t(mid)].space[0].add(UnitType::Infantry, 1);
                    const std::string pick = plan({B, -1, ca, 1, mid, -1, inf, 1}), flag = plan({A, -1, fl, 1}), two2 = plan({A, -1, fl, 1, B, -1, ca, 1});
                    std::printf("  rules %d: Gravity Drive: flagship \"%s\", + carrier \"%s\"; with Mendosa too: both \"%s\", three \"%s\"\n", fixes, one.c_str(), both.c_str(),
                                bothM.c_str(), three.c_str());
                    std::printf("  rules %d: only Mendosa: flagship \"%s\", + carrier \"%s\"; the carrier with an infantry on its way \"%s\"\n", fixes, flag.c_str(), two2.c_str(),
                                pick.c_str());
                    check("Gravity Drive brings the flagship, Mendosa the carrier (rules " + std::to_string(fixes) + ")",
                          one.empty() && !both.empty() && !three.empty() && (fixes >= 67 ? bothM.empty() : !bothM.empty()));
                    check("Mendosa alone: the flagship, not two ships; his carrier picks up on its way (rules " + std::to_string(fixes) + ")",
                          flag.empty() && !two2.empty() && (fixes >= 67 ? pick.empty() : !pick.empty()));
                    (void)cr;
                    done = true;
                }
                return -1;
            },
            [&](const Game&, const Decision&, Answer&) { return false; });
        check("the table for it was found (rules " + std::to_string(fixes) + ")", done);
    }
    // GitHub #51: every list of planets says what each is worth
    {
        int lists = 0, silent = 0, revolution = 0;
        for (uint32_t seed = 1; seed <= 6; ++seed) {
            Setup s;
            s.players = 5;
            s.human = -1;
            s.seed = 700 + seed;
            s.draft = 0;
            Engine e;
            e.start(s);
            Rng rng(seed);
            for (int step = 0; step < 60000 && e.waiting(); ++step) {
                const Decision d = e.decision();
                if (d.onPlanets) {
                    ++lists;
                    for (const Option& o : d.options)
                        if (o.id >= 0 && o.detail.empty()) ++silent;
                    if (d.prompt.find("Anti-Intellectual Revolution: exhaust") == 0) ++revolution;
                }
                if (!e.answer(aiAnswer(e.game(), d, rng))) break;
            }
        }
        check("#51 " + std::to_string(lists) + " lists of planets, " + std::to_string(silent) + " planets without their values (Anti-Intellectual Revolution " +
                  std::to_string(revolution) + " times)", lists > 0 && silent == 0);
    }
    return problems;
}

// (0.91.77, owner: "component actions, when clicked on, closes immediately when I move the mouse away from the component action button") the
// turn's row of buttons with the mouse: the window opens with a click, stays open wherever the pointer goes, and a click on another button works
int turnMouse() {
    using namespace ti;
    int bad = 0, tried = 0;
    Setup s;
    s.players = 4;
    s.human = 0;
    s.seed = 78;
    s.draft = 0;
    s.modules |= kModThundersEdge;
    Engine e;
    e.start(s);
    Rng rng(9);
    for (int step = 0; step < 30000 && e.waiting() && tried < 5; ++step) {
        const Decision d = e.decision();
        int comps = 0;
        for (const Option& o : d.options) comps += o.id >= 1000 && o.enabled;
        if (d.player == 0 && d.tag == Tag::ActionChoice && comps > 0 && turnui::fits(d)) {
            std::unique_ptr<DecisionUI> ui = turnui::make(e.game(), d, {});
            Canvas c(1068, 600, 1.f);
            const Rect r{100, 560, 868, 40};
            auto draw = [&] {
                hits::clear();
                ui->draw(c, 1000);
                ui->drawConsole(c, r, false, 1000);
            };
            auto click = [&](int x) {  // a click as the app makes it: what is under it, then A if it asks for it
                const Btn b = hits::any(float(x), 581.f) ? hits::press(float(x), 581.f) : Btn::None;
                Input in;
                in.beginFrame();
                if (b != Btn::None) in.handle(b, true, 1000);
                const bool done = ui->update(in, 1000);
                draw();
                return done;
            };
            draw();
            int at = -1;
            for (int x = r.x; x < r.x + r.w / 2 && at < 0; x += 6) {  // the button that opens the window
                std::unique_ptr<DecisionUI> fresh = turnui::make(e.game(), d, {});
                ui.swap(fresh);
                draw();
                if (!click(x) && ui->backAvailable() && ui->area().h > 100) at = x;
            }
            ++tried;
            if (at < 0) {
                ++bad;
                std::printf("turnmouse: WRONG - no click opens the component actions\n");
                continue;
            }
            bool stays = true, works = false;
            for (int x = r.x; x < r.x + r.w; x += 5) {
                hits::hover(float(x), 581.f);
                Input in;
                in.beginFrame();
                ui->update(in, 1000);
                draw();
                stays = stays && ui->backAvailable();
            }
            for (int x = r.x; x < at && !works; x += 6) works = click(x) || !ui->backAvailable();  // (Tactical action, left of it)
            if (!stays || !works) {
                ++bad;
                std::printf("turnmouse: WRONG - pointing %s it, another button %s\n", stays ? "keeps" : "CLOSES", works ? "works" : "does NOTHING");
            }
        }
        if (!e.answer(aiAnswer(e.game(), d, rng))) break;
    }
    hits::clear();
    // a screen over the game: what was under it takes no click
    hits::addAction(Rect{10, 10, 50, 50}, [&] { ++bad; });
    hits::cover();
    if (hits::any(20.f, 20.f) || !hits::onPanel(20.f, 20.f)) ++bad;
    hits::clear();
    std::printf("turnmouse: %d turns, %d wrong\n", tried, bad);
    return tried ? bad : 1;
}

// (0.92) the Firmament's other side: a real game played until they are the Obsidian; the view of the other side before that is what they
// become, the view back is what they were, and another player's face-down plots stay face down in it
int firmamentSides(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto wrong = [&](const char* what) {
        ++bad;
        std::printf("firmament: WRONG - %s\n", what);
    };
    Setup s;
    s.players = 6;
    s.human = 0;
    s.seed = 1300u;
    s.modules = kModCodex | kModThundersEdge;
    s.factions = {findFaction("firmament"), findFaction("hacan"), findFaction("sol"), findFaction("deepwrought"), findFaction("crimson"), findFaction("bastion")};
    Engine e;
    e.start(s);
    Rng rng(5);
    std::unique_ptr<Game> before;
    std::string beforeText;
    for (int step = 0; e.waiting() && step < 90000; ++step) {
        const Game& g = e.game();
        if (isFaction(g, 0, "obsidian")) break;
        if (g.phase == Phase::Action && e.decision().player == 0 && e.decision().tag == Tag::ActionChoice && g.players[0].plotsIn) {
            before.reset(new Game(g));
            beforeText = e.saveText();
        }
        if (!e.answer(aiAnswer(g, e.decision(), rng))) break;
    }
    if (!before || !isFaction(e.game(), 0, "obsidian")) {
        std::printf("firmament: the game never came to the Obsidian\n");
        return 1;
    }
    auto write = [&](const char* f, const std::string& t) { std::ofstream(outDir + "/" + f, std::ios::binary) << t; };
    write("firmament_before.ti4", beforeText);
    const Game& now = e.game();
    Game a, b, back;
    firmside::view(*before, 0, a);
    firmside::view(a, 0, back);
    firmside::view(now, 0, b);
    if (!firmside::has(*before, 0) || firmside::has(*before, 1) || firmside::turned(*before, 0) || !firmside::turned(a, 0)) wrong("who has another side");
    const Player &pa = a.players[0], &pn = now.players[0], &pf = before->players[0], &pk = back.players[0];
    if (pa.faction != pn.faction || b.players[0].faction != pf.faction || pk.faction != pf.faction) wrong("the faction");
    auto same = [](const Player& x, const Player& y) {
        std::set<int> l, m;
        for (const LeaderState& q : x.leaders) l.insert(q.leader);
        for (const LeaderState& q : y.leaders) m.insert(q.leader);
        return l == m && x.unit[int(UnitType::Mech)] == y.unit[int(UnitType::Mech)] && x.unit[int(UnitType::Flagship)] == y.unit[int(UnitType::Flagship)];
    };
    if (!same(pa, pn)) wrong("the Obsidian's leaders and units before they turn");
    if (!same(pk, pf) || !same(b.players[0], pf)) wrong("the Firmament's leaders and units");
    if (pa.vp != pf.vp || pa.techs.size() != pf.techs.size() || pa.plotsIn != pf.plotsIn) wrong("something else changed");
    const int home = pf.homeSystem;
    if (home < 0 || a.systems[size_t(home)].def != now.systems[size_t(home)].def || back.systems[size_t(home)].def != before->systems[size_t(home)].def) wrong("the home system");
    for (int16_t x : before->systems[size_t(home)].planets)
        if (a.planets[size_t(x)].def != now.planets[size_t(x)].def || back.planets[size_t(x)].def != before->planets[size_t(x)].def) wrong("the home planets");
    int hidden = 0, mine = 0;
    for (const auto& gr : pieces::of(a, 0, 1, true))
        for (const auto& pc : gr.pieces) {
            hidden += pc.hidden;
            if (!pc.hidden || pc.name != "A face-down plot") wrong("another player can read a plot");
        }
    for (const auto& gr : pieces::of(a, 0, 0, true))
        for (const auto& pc : gr.pieces) mine += !pc.hidden;
    if (!hidden || !mine) wrong("the plots aren't there");
    std::printf("firmament: turned in round %d, %d plots face down for the others, %d wrong\n", int(now.round), hidden, bad);
    return bad;
}

// (0.92) named saves: written, listed, renamed, saved over, loaded (the game under Continue kept by itself), deleted
int namedSaves(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto check = [&](bool ok, const char* what) {
        if (ok) return;
        ++bad;
        std::printf("saves: WRONG - %s\n", what);
    };
    const std::string was = GameSession::savePath();
    GameSession::savePath() = outDir + "/savestest/savegame.ti4";
    paths::ensure(outDir + "/savestest");
    for (const std::string& f : paths::files(saves::folder(), ".ti4")) saves::remove(f);
    std::remove(GameSession::savePath().c_str());
    std::remove(GameSession::twilightPath().c_str());
    check(!saves::any() && saves::list().empty(), "an empty list");
    auto play = [&](GameSession& gs, uint32_t seed, int answers, int modules) {
        Setup s;
        s.players = 4;
        s.human = 0;
        s.seed = seed;
        s.modules |= modules;
        if (!(modules & kModTwilight)) s.factions = {findFaction("sol"), -1, -1, -1};
        gs.startNew(s);
        Rng rng(3);
        for (int k = 0; k < answers && gs.engine().waiting(); ++k) gs.engine().answer(aiAnswer(gs.game(), gs.engine().decision(), rng));
        gs.save();
    };
    GameSession a;
    play(a, 41, 260, 0);
    const std::string textA = a.engine().saveText();
    saves::Info live;
    check(saves::read(GameSession::savePath(), live) && live.you() && live.you()->faction == "sol" && live.round == a.game().round && live.answers == a.engine().answerCount() &&
              int(live.seats.size()) == 4 && live.goal == a.game().vpGoal,
          "what the live save says about itself");
    {  // the engine reads the file with the lines after the answers
        Engine e;
        std::ifstream in(GameSession::savePath());
        std::string t((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()), err;
        check(e.loadText(t, &err) && e.saveText() == textA, "the engine reads it");
    }
    check(saves::write(a, "Big war", ""), "writing");
    std::vector<saves::Slot> l = saves::list();
    check(l.size() == 1 && l[0].info.name == "Big war" && !l[0].kept, "the list");
    saves::keepLive(false);
    check(saves::list().size() == 1, "the same position isn't kept twice");
    if (l.size() == 1) {
        check(saves::rename(l[0].file, "Bigger war") && saves::list()[0].info.name == "Bigger war", "renaming");
        // the game goes on, then the named save is loaded: the later game is kept by itself
        Rng rng(8);
        for (int k = 0; k < 60 && a.engine().waiting(); ++k) a.engine().answer(aiAnswer(a.game(), a.engine().decision(), rng));
        a.save();
        const std::string later = a.engine().saveText();
        std::string err;
        std::unique_ptr<GameSession> b = saves::load(l[0].file, &err);
        check(b && b->engine().saveText() == textA, "loading");
        check(b && b->path() == GameSession::savePath() && b->continued(), "it plays on in the live save");
        l = saves::list();
        check(l.size() == 2 && std::count_if(l.begin(), l.end(), [](const saves::Slot& x) { return x.kept; }) == 1, "the game it replaced is kept");
        for (const saves::Slot& x : l)
            if (x.kept) {
                GameSession k;
                k.setSavePath(saves::folder() + x.file);
                check(k.loadSaved(&err) && k.engine().saveText() == later, "the kept game is the later one");
                check(saves::rename(x.file, "Kept war"), "naming a kept one");
            }
        l = saves::list();
        check(l.size() == 2 && std::none_of(l.begin(), l.end(), [](const saves::Slot& x) { return x.kept; }), "a kept one with a name is yours");
        for (const saves::Slot& x : l)
            if (x.info.name == "Bigger war") check(saves::write(a, "Bigger war", x.file) && saves::list().size() == 2, "saving over");
    }
    // more games than are kept: the oldest go, the named ones stay
    for (uint32_t k = 0; k < 5; ++k) {
        GameSession g;
        saves::keepLive(false);
        play(g, 100 + k, 200 + int(k), 0);
    }
    saves::keepLive(false);
    l = saves::list();
    check(std::count_if(l.begin(), l.end(), [](const saves::Slot& x) { return x.kept; }) == saves::kKeptMost, "how many are kept");
    check(std::count_if(l.begin(), l.end(), [](const saves::Slot& x) { return !x.kept; }) == 2, "the named ones stay");
    // a save without the lines (an earlier version), and a damaged file
    std::ofstream(saves::folder() + "save-900.ti4", std::ios::binary) << textA;
    std::ofstream(saves::folder() + "save-901.ti4", std::ios::binary) << "nonsense";
    l = saves::list();
    check(std::count_if(l.begin(), l.end(), [](const saves::Slot& x) { return x.file == "save-900.ti4" && x.info.seats.empty(); }) == 1, "an earlier version's save");
    check(std::none_of(l.begin(), l.end(), [](const saves::Slot& x) { return x.file == "save-901.ti4"; }), "a damaged file isn't listed");
    std::string err;
    check(!saves::load("save-901.ti4", &err) && !err.empty(), "a damaged file isn't loaded");
    check(!saves::load("save-999.ti4", &err) && !err.empty(), "a missing file isn't loaded");
    for (const saves::Slot& x : l) saves::remove(x.file);
    std::remove((saves::folder() + "save-901.ti4").c_str());
    check(!saves::any(), "deleting");
    std::remove(GameSession::savePath().c_str());
    GameSession::savePath() = was;
    std::printf("saves: %d wrong\n", bad);
    return bad;
}

// (0.92.01, owner: "the monuments popout screen. The right side of the screen shows a jumbled mess of graphics") every monument's card
// upright in the right column's three widths (16:9, the Deck, 4:3): all its words fit; TI4_ISSUEMON=1: only this, with contact sheets
int monumentCards(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto picture = [&](const Canvas& c, const std::string& name) {
        FILE* fp = std::getenv("TI4_ISSUEMON") ? std::fopen((outDir + "/" + name + ".ppm").c_str(), "wb") : nullptr;
        if (!fp) return;
        std::fprintf(fp, "P6\n%d %d\n255\n", c.pw(), c.ph());
        for (int i = 0; i < c.pw() * c.ph(); ++i) {
            const uint32_t v = c.pixels()[i];
            const unsigned char b[3] = {(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v};
            std::fwrite(b, 1, 3, fp);
        }
        std::fclose(fp);
    };
    for (const int w : {290, 262, 224}) {
        const int cols = 10, rows = (kMonumentCount + cols - 1) / cols, h = 343;
        std::unique_ptr<Canvas> c(new Canvas(cols * (w + 8), rows * (h + 8), 1.f));
        c->clear(rgb(14, 22, 34));
        for (int m = 0; m < kMonumentCount; ++m)
            if (!monumentcard::upright(*c, m, Rect{m % cols * (w + 8) + 4, m / cols * (h + 8) + 4, w, h}, 0)) {
                ++bad;
                std::printf("monuments: WRONG - %s: its words don't fit %d wide\n", kMonuments[m].key, w);
            }
        picture(*c, "monuments_" + std::to_string(w));
    }
    // ... and every breakthrough in the same column (the second screen with the fault)
    int bts = 0;
    for (const int w : {290, 262, 224}) {
        const int cols = 10, h = 367, n = kFactionCount;
        std::unique_ptr<Canvas> c(new Canvas(cols * (w + 8), (n + cols - 1) / cols * (h + 8), 1.f));
        c->clear(rgb(14, 22, 34));
        int at = 0;
        for (int f = 0; f < n; ++f) {
            if (!breakthroughOf(kFactions[f].key)) continue;
            const Rect r{at % cols * (w + 8) + 4, at / cols * (h + 8) + 4, w, h};
            ++at, ++bts;
            if (!btcard::column(*c, f, at % 3 == 0 ? btcard::Ready : at % 3 == 1 ? btcard::NotGained : btcard::Exhausted, r, 0)) {
                ++bad;
                std::printf("breakthroughs: WRONG - %s: its words don't fit %d wide\n", kFactions[f].key, w);
            }
        }
        picture(*c, "breakthroughs_" + std::to_string(w));
    }
    std::printf("monuments: %d cards upright in 3 widths, %d breakthroughs, %d wrong\n", kMonumentCount, bts / 3, bad);
    return bad;
}

int issueTests(const std::string& outDir) {
    if (std::getenv("TI4_STALLME")) return stallMine(outDir) ? 0 : 1;
    if (const char* n = std::getenv("TI4_STALLWIDE")) return stallWide(outDir, std::atoi(n)) ? 0 : 1;
    if (std::getenv("TI4_ISSUESHOTS")) {
        issueShots(outDir);
        return 1;
    }
    (void)outDir;
    int problems = 0;
    for (int fixes : {34, 35}) {
        Setup s;
        s.players = 3;
        s.human = -1;
        s.autoplay = true;
        s.seed = 77;
        s.draft = 0;
        s.fixes = fixes;
        s.factions = {findFaction("cabal"), findFaction("sol"), findFaction("hacan")};
        Engine e;
        e.start(s);
        Game& g = e.g();
        const int p = 0;
        const int home = g.players[p].homeSystem;
        g.systems[size_t(home)].space[p].add(UnitType::Dreadnought, 2 - g.systems[size_t(home)].space[p].count(UnitType::Dreadnought));
        g.systems[size_t(home)].tokens = uint16_t(g.systems[size_t(home)].tokens | (1u << p));  // (no taking them back off the board)
        for (int i = 0; i < 3; ++i) g.players[p].captured.push_back(int16_t(p * 16 + int(UnitType::Dreadnought)));
        std::vector<int> plan(kUnitTypes + 1, 0);
        plan[int(UnitType::Dreadnought)] = 1;
        plan[kUnitTypes] = -1;
        const std::string err = checkProducePlan(g, p, home, plan, 20, 0, false, g.fixes >= 32);
        std::printf("issue #3 (fixes %d): dreadnoughts on the board %d, captured own %d, in reinforcements %d -> produce 1: %s\n", fixes,
                    unitsOnBoard(g, p, UnitType::Dreadnought), capturedFrom(g, p, UnitType::Dreadnought),
                    unitsAvailable(g, p, UnitType::Dreadnought), err.empty() ? "allowed" : ("refused - " + err).c_str());
        if (fixes >= 35 && !err.empty()) ++problems;
    }
    // (2026-11-25, the owner's tester) "Last Bastion selection of initial tech didn't trigger": a person seated as the Last
    // Bastion in a Thunder's Edge game must be asked for the starting technology (fixed in 0.43.0, fixes >= 2).
    {
        Setup s;
        s.players = 4;
        s.human = 0;
        s.seed = 91;
        s.draft = 0;
        s.modules = kModCodex | kModThundersEdge;
        s.factions = {findFaction("bastion"), findFaction("sol"), findFaction("hacan"), findFaction("xxcha")};
        Engine e;
        e.start(s);
        Rng rng(5);
        bool asked = false;
        for (int step = 0; step < 400 && e.waiting() && !asked; ++step) {
            const Decision& d = e.decision();
            if (d.player == 0 && d.tag == Tag::SetupTech) {
                asked = true;
                std::printf("Last Bastion (person, seat 0): asked \"%s\" with %d options:", d.prompt.c_str(), int(d.options.size()));
                for (const Option& o : d.options) std::printf(" %s;", o.label.c_str());
                std::printf("\n");
                break;
            }
            e.answer(aiAnswer(e.game(), d, rng));
        }
        if (!asked) {
            std::printf("Last Bastion (person, seat 0): NEVER ASKED for the starting technology\n");
            ++problems;
        }
    }
    // (2026-11-25, the owner's tester) "vuil'raith space docks do not have fixed production value of 5 instead they have res plus
    // 5": a Dimensional Tear on Acheron (4 resources) and one built on a non-home planet.
    {
        Setup s;
        s.players = 3;
        s.human = -1;
        s.autoplay = true;
        s.seed = 78;
        s.draft = 0;
        s.factions = {findFaction("cabal"), findFaction("sol"), findFaction("hacan")};
        for (int mods : {0, int(kModCodex | kModThundersEdge), int(kModCodex | kModThundersEdge | kModMonuments)}) {
            s.modules = mods;
            Engine e;
            e.start(s);
            Game& g = e.g();
            const int p = 0;
            const int home = g.players[p].homeSystem;
            std::printf("Vuil'raith (modules %d): %s production at home %d (Acheron resources %d)", mods,
                        unitDef(g, p, UnitType::SpaceDock).name, productionCapacity(g, p, home),
                        planetResources(g, g.systems[size_t(home)].planets[0]));
            if (productionCapacity(g, p, home) != 5) ++problems;
            // (0.91.19, fixes 62, owner 2026-12-13: "up to 9" through Warfare's secondary) one dock in the home system: 5, not 4 + 5;
            // Dimensional Tear II: 7; an older game (fixes 61) as it was
            {
                const int acheron = g.systems[size_t(home)].planets[0];
                const int dt1 = dockProduction(g, p, acheron);
                const int16_t keep = g.players[p].unit[int(UnitType::SpaceDock)];
                for (int u = 0; u < kUnitCount; ++u)
                    if (std::string(kUnits[u].key) == "cabal_spacedock2") g.players[p].unit[int(UnitType::SpaceDock)] = int16_t(u);
                const int dt2 = dockProduction(g, p, acheron);
                g.players[p].unit[int(UnitType::SpaceDock)] = keep;
                const uint8_t f = g.fixes;
                g.fixes = 61;
                const int old61 = dockProduction(g, p, acheron);
                g.fixes = f;
                std::printf("; Warfare's secondary at home: Dimensional Tear I %d, II %d (rules 61: %d)", dt1, dt2, old61);
                if (dt1 != 5 || dt2 != 7 || old61 != planetResources(g, acheron) + 5) ++problems;
            }
            // a planet with resources elsewhere, theirs, with a Dimensional Tear on it
            for (size_t sy = 0; sy < g.systems.size(); ++sy) {
                if (int(sy) == home || g.systems[sy].home >= 0 || g.systems[sy].planets.empty()) continue;
                const int pl = g.systems[sy].planets[0];
                if (planetResources(g, pl) < 2 || g.planets[size_t(pl)].owner >= 0) continue;
                g.planets[size_t(pl)].owner = int8_t(p);
                g.planets[size_t(pl)].units[p].add(UnitType::SpaceDock, 1);
                std::printf("; on %s (resources %d): %d\n", kPlanets[g.planets[size_t(pl)].def].name, planetResources(g, pl),
                            productionCapacity(g, p, int(sy)));
                if (productionCapacity(g, p, int(sy)) != 5) ++problems;
                break;
            }
        }
    }
    // (0.91.15, rules 60, GitHub #22) "The Council Keleres not offered a choice of faction components during setup": a person
    // playing the Keleres with the Mentak in the game (the Xxcha and the Argent free) and no home named in New Game is asked, and
    // gets the home they pick; at rules 59 nobody is asked
    for (int fixes : {60, 59}) {
        Setup s;
        s.players = 4;
        s.human = 0;
        s.seed = 4242;
        s.draft = 0;
        s.fixes = fixes;
        s.factions = {findFaction("keleres"), findFaction("mentak"), findFaction("sol"), findFaction("hacan")};
        Engine e;
        e.start(s);
        Rng rng(7);
        const int xx = findFaction("xxcha"), ar = findFaction("argent");
        bool asked = false, both = false;
        for (int step = 0; step < 60 && e.waiting(); ++step) {
            const Decision& d = e.decision();
            if (d.player == 0 && d.prompt.rfind("The Tribunii", 0) == 0) {
                asked = true;
                bool hx = false, ha = false;
                for (const Option& o : d.options) hx = hx || o.id == xx, ha = ha || o.id == ar;
                both = hx && ha && d.options.size() == 2;
                Answer a;
                a.picks = {xx};
                e.answer(a);
                continue;
            }
            e.answer(aiAnswer(e.game(), d, rng));
        }
        const Game& g = e.game();
        const int t = g.players[0].tribunii;
        const int h = g.players[0].homeSystem;
        const bool home = h >= 0 && &g.systems[size_t(h)].d() == &kSystems[size_t(kFactions[size_t(xx)].homeSystem)];
        std::printf("issue #22 (fixes %d): the Keleres player %s%s; home %s (%s)\n", fixes, asked ? "asked" : "not asked",
                    asked ? (both ? " (the Xxcha or the Argent Flight)" : " (WRONG CHOICES)") : "", t >= 0 ? kFactions[size_t(t)].name : "?",
                    home ? "the Xxcha home system" : "another home system");
        if (fixes >= 60 && !(asked && both && t == xx && home)) ++problems;
        if (fixes < 60 && asked) ++problems;
    }
    problems += issues66();
    problems += issues67();
    problems += monumentCards(outDir);
    if (std::getenv("TI4_ISSUEMON")) return problems == 0 ? 1 : 0;  // (only this one)
    problems += turnMouse();
    problems += firmamentSides(outDir);
    problems += namedSaves(outDir);
    std::printf("issues: %d problems\n", problems);
    return problems == 0 ? 1 : 0;
}
