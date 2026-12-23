// (0.91.45, owner 2026-12-19, the "3-Player Tutorial" doc - part 1: the lesson system, the game and the star)
// TI4_UITEST_ONLY=tutorial:
//  1. the fixed game: Sol (you) against the Hacan (Easy, Merchant) and the Xxcha (Easy, Peacekeeper), 3 players, 10 points, base +
//     Prophecy of Kings + Codex, you the speaker; the first two objectives Lead From the Front and Sway the Council; New Albion and
//     Starpoint (one hazardous) next to your home, no anomaly beside it;
//  2. the lessons: played to round 4 with the computer's answers for you, each lesson card comes up once, in order (1 first, the
//     secret objective before the galaxy, the galaxy before the strategy cards ...), and the game waits for it; pictures of a few;
//  3. MENU > Lessons: the list, reading one again, X turns them off and on;
//  4. X on a card, then yes: no more lessons in that game;
//  5. its own save (tutorial.ti4, "tutorial 1"), the Continue game untouched;
//  6. the title screen: the star (pictures, at 640 x 480 and at 1440 x 1080), Y starts the tutorial; with a tutorial saved, Y asks
//     Continue / Start again, and Start again begins with every lesson.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "app/app.h"
#include "core/input.h"
#include "core/settings.h"
#include "engine/data.h"
#include "engine/personality.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "engine/rng.h"
#include "engine/state.h"
#include "game/session.h"
#include "game/tutorial.h"
#include "gfx/canvas.h"
#include "platform/platform.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
int tutorialStateOfGameScene(Scene* s, int what);  // scene_game.cpp (0.91.45)
int tutorialSubmitOfGameScene(Scene* s, App& app, const ti::Answer& a, uint32_t now);  // scene_game.cpp (0.91.47)
GameSession* sessionOfGameScene(Scene* s);

namespace {
void savePpmT(const Canvas& c, const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", c.pw(), c.ph());
    const uint32_t* px = c.pixels();
    std::vector<unsigned char> row(size_t(c.pw()) * 3);
    for (int y = 0; y < c.ph(); ++y) {
        for (int x = 0; x < c.pw(); ++x) {
            const uint32_t v = px[size_t(y) * size_t(c.pw()) + size_t(x)];
            row[size_t(x) * 3] = (unsigned char)((v >> 16) & 255);
            row[size_t(x) * 3 + 1] = (unsigned char)((v >> 8) & 255);
            row[size_t(x) * 3 + 2] = (unsigned char)(v & 255);
        }
        std::fwrite(row.data(), 1, row.size(), f);
    }
    std::fclose(f);
}
void tutSetenv(const char* k, const char* v) {
#ifdef _WIN32
    _putenv_s(k, v);
#else
    setenv(k, v, 1);
#endif
}
void tutUnsetenv(const char* k) {
#ifdef _WIN32
    _putenv_s(k, "");
#else
    unsetenv(k);
#endif
}
// bright cyan-white pixels in a box (the star's core and beams)
int starPixels(const Canvas& c, int x0, int y0, int w, int h) {
    int n = 0;
    for (int y = std::max(0, y0); y < y0 + h && y < c.ph(); ++y)
        for (int x = std::max(0, x0); x < x0 + w && x < c.pw(); ++x) {
            const uint32_t v = c.pixels()[size_t(y) * size_t(c.pw()) + size_t(x)];
            const int r = int((v >> 16) & 255), g = int((v >> 8) & 255), b = int(v & 255);
            n += g > 200 && b > 220 && r > 150;
        }
    return n;
}
}  // namespace

// (0.91.47) the tutorial's opponents, engine only: `runs` tutorials with the person's answers the computer's (a beginner: not Mecatol
// Rex) - the Hacan take Trade, the Xxcha Diplomacy; nobody attacks the person before round 4; the Hacan's lone carrier over a planet
// they hold; the Hacan on Mecatol Rex in round 3. Prints a line per check; returns how many were wrong. --simulate-tutorial runs it
// on every build (the Windows one has no --uitest).
int tutorialSimulate(int runs, const char* prefix) {
    using namespace ti;
    int bad = 0;
    auto rep = [&](const std::string& what, bool ok, const std::string& detail = "") {
        std::printf("%s%s%s%s: %s\n", prefix, what.c_str(), detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    // ---- 8. (0.91.47) the opponents' set moves, engine only: 6 tutorials with the person's answers the computer's (a beginner:
    // not Mecatol Rex) - the Hacan take Trade and use it first, the Xxcha Diplomacy; nobody attacks the person before round 4; the
    // Hacan's lone carrier over a planet with 1 infantry; the Hacan on Mecatol Rex in round 3
    {
        int trade = 0, diplomacy = 0, attacks = 0, lone = 0, mecatol = 0;
        for (int k = 1; k <= runs; ++k) {
            Engine e;
            e.start(tutorial::setup());
            Rng rh(uint64_t(k) * 7919u), rb(77);
            bool tradeFirst = false, sawLone = false;
            int mecRound = -1, lastRound = 0;
            for (int guard = 0; guard < 30000 && e.waiting(); ++guard) {
                const Game& g = e.game();
                if (g.round >= 4) break;
                if (g.round == 2 && lastRound == 1) {  // round 2 begins: the lone carrier
                    const int h = 1;
                    for (size_t s = 0; s < g.systems.size(); ++s) {
                        const Force& f = g.systems[s].space[h];
                        int gf = 0;
                        for (int16_t pl : g.systems[s].planets) gf += g.planets[size_t(pl)].units[h].groundForces();
                        if (int(s) != g.players[h].homeSystem && f.count(UnitType::Carrier) == 1 && f.nonFighterShips() == 1 && gf >= 1 &&
                            f.groundForces() == 0)
                            sawLone = true;
                    }
                }
                lastRound = g.round;
                const Decision& d = e.decision();
                Answer a = aiAnswer(g, d, d.player == 0 ? rh : rb);
                if (d.player == 0 && d.tag == Tag::Activate && !a.picks.empty() && a.picks[0] == g.mecatol())
                    for (const Option& o : d.options)
                        if (o.enabled && o.id >= 0 && o.id != g.mecatol()) {
                            a.picks[0] = o.id;
                            break;
                        }
                if (d.tag == Tag::StrategyPick && g.round == 1 && !a.picks.empty() && g.players[size_t(d.player)].cards.empty()) {
                    if (d.player == 1 && a.picks[0] == 4) ++trade;
                    if (d.player == 2 && a.picks[0] == 1) ++diplomacy;
                }
                if (d.tag == Tag::ActionChoice && d.player == 1 && g.round == 1 && !a.picks.empty() && a.picks[0] == 14) tradeFirst = true;
                if (!e.answer(a)) {
                    Answer f;
                    for (const Option& o : d.options)
                        if (o.enabled && int(f.picks.size()) < std::max(1, d.minPick)) f.picks.push_back(o.id);
                    if (!e.answer(f)) break;
                }
                for (const Event& ev : e.takeEvents()) {
                    if (ev.kind == EventKind::CombatStart && ev.player >= 1 && ev.other == 0 && e.game().round <= 3) ++attacks;
                    if (ev.kind == EventKind::Planetfall && ev.player == 1) mecRound = e.game().round;
                }
            }
            (void)tradeFirst;
            lone += sawLone ? 1 : 0;
            mecatol += mecRound == 3 ? 1 : 0;
        }
        rep("the Hacan pick Trade in round 1 (when you leave it)", trade >= runs - 2, std::to_string(trade) + " of " + std::to_string(runs));
        rep("the Xxcha pick Diplomacy in round 1", diplomacy >= runs - 2, std::to_string(diplomacy) + " of " + std::to_string(runs));
        rep("a safe start: no computer player attacks you before round 4", attacks == 0, std::to_string(attacks));
        rep("the Hacan's lone carrier, over a planet they hold", lone >= runs - 2, std::to_string(lone) + " of " + std::to_string(runs));
        rep("the Hacan take Mecatol Rex in round 3", mecatol >= runs / 2, std::to_string(mecatol) + " of " + std::to_string(runs));
    }
    return bad;
}

int tutorialTest(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto report = [&](const std::string& what, bool ok, const std::string& detail = "") {
        std::printf("tutorial: %s%s%s: %s\n", what.c_str(), detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    GameSession::savePath() = outDir + "/savegame.ti4";
    std::remove(GameSession::savePath().c_str());
    std::remove(tutorial::savePath().c_str());
    report("its own save slot next to the Continue game", tutorial::savePath() == outDir + "/tutorial.ti4", tutorial::savePath());

    // ---- 1. the fixed game
    {
        Engine e;
        e.start(tutorial::setup());
        const Game& g = e.game();
        report("3 players, 10 points", g.numPlayers == 3 && g.vpGoal == 10);
        report("Sol, the Hacan and the Xxcha", g.numPlayers == 3 && g.players[0].faction == findFaction("sol") &&
                                                   g.players[1].faction == findFaction("hacan") && g.players[2].faction == findFaction("xxcha"));
        report("you play Sol; the others are computer players", e.setup().human == 0 && !e.setup().isHuman(1) && !e.setup().isHuman(2));
        report("Easy computer players", e.setup().aiLevel == 0 && e.setup().levels.size() == 3 && e.setup().levels[1] == 0 && e.setup().levels[2] == 0);
        report("the Merchant and the Peacekeeper", g.players[1].pers.arch == int(Arch::Merchant) && g.players[2].pers.arch == int(Arch::Peacekeeper),
               std::to_string(g.players[1].pers.arch) + " / " + std::to_string(g.players[2].pers.arch));
        report("base game, Prophecy of Kings and Codex only", g.modules == kModCodex, std::to_string(int(g.modules)));
        report("you are the speaker", g.speaker == 0, std::to_string(g.speaker));
        const bool objs = g.publicObjectives.size() >= 2 && std::string(kObjectives[g.publicObjectives[0]].name) == "Lead From the Front" &&
                          std::string(kObjectives[g.publicObjectives[1]].name) == "Sway the Council";
        report("the first objectives: Lead From the Front, Sway the Council", objs,
               g.publicObjectives.size() >= 2 ? std::string(kObjectives[g.publicObjectives[0]].name) + " / " + kObjectives[g.publicObjectives[1]].name : "");
        const int home = g.players[0].homeSystem;
        bool albion = false, anomaly = false, empty = false;
        for (int16_t n : g.systems[size_t(home)].adj) {
            const SystemDef& d = kSystems[g.systems[size_t(n)].def];
            anomaly |= d.anomalies != 0;
            empty |= d.planetCount == 0 && !d.anomalies;
            std::string names;
            for (int16_t pl : g.systems[size_t(n)].planets) names += std::string(kPlanets[g.planets[size_t(pl)].def].name) + ";";
            albion |= names.find("New Albion") != std::string::npos && names.find("Starpoint") != std::string::npos;
        }
        report("next to your home: New Albion and Starpoint, an empty system, no anomaly", albion && empty && !anomaly);
        report("the setup says it is the tutorial (saved with the game)", e.setup().tutorial == 1);
    }

    // ---- 2. the lessons, played to round 4
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 3);
    settings.setInt("card_pause", 2);
    settings.setInt("turn_summary", 0);
    App app(*plat, settings);
    Canvas c(640, 480, 1.f);
    Input in;
    uint32_t t = 1000;
    Rng rng(45);
    Scene* sc = nullptr;
    auto frame = [&](Btn b = Btn::None) {
        in.beginFrame();
        in.update(t);
        if (b != Btn::None) in.handle(b, true, t);
        sc->update(app, in, t);
        if (b != Btn::None) {
            in.beginFrame();
            in.handle(b, false, t + 1);
            sc->update(app, in, t + 1);
        }
        t += 33;
    };
    auto drawn = [&]() {
        app.testFrame();
        sc->draw(app, c, t);
        if (app.testShowsSized() && &app.sizedCanvas() != &c && app.sizedCanvas().pw() == c.pw() && app.sizedCanvas().ph() == c.ph())
            c.pxCopy(app.sizedCanvas(), 0, 0);
    };
    auto answer = [&](GameSession* sp) {
        const Decision& d = sp->engine().decision();
        Answer a = aiAnswer(sp->game(), d, rng);
        std::string why;
        if (!sp->submit(a, &why, t)) {
            Answer f;
            if (d.kind == DecisionKind::Pick)
                for (const Option& o : d.options)
                    if (o.enabled && int(f.picks.size()) < std::max(1, d.minPick)) f.picks.push_back(o.id);
            sp->submit(f, &why, t);
        }
    };
    settings.setInt(tutorial::kSeenKey, 0);
    settings.setInt(tutorial::kOffKey, 0);
    std::unique_ptr<GameSession> session(new GameSession());
    session->setSavePath(tutorial::savePath());
    if (!session->startNew(tutorial::setup())) {
        report("the tutorial game starts", false);
        return 1;
    }
    GameSession* sp = session.get();
    std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
    sc = scene.get();
    report("the game screen knows it is the tutorial", tutorialStateOfGameScene(sc, 5) == 1);
    std::vector<int> order, roundOf;
    int twice = 0, waited = 0;
    const int pictures[] = {1, 3, 4, 7, 8};
    // (0.91.47) the guardrails, on the way: each guided step's goal (a wrong answer refused once, then Y: Show me), a mistake
    // check, the hand-over card at round 4
    std::vector<int> guidedSeen;
    bool refused = false, showedMe = true, mistakeTried = false, mistakeOk = false, handover = false, goalShot = false;
    for (int guard = 0; guard < 300000 && !sp->over(); ++guard) {
        const Game& g = sp->game();
        if (std::getenv("TI4_TUTDEBUG") && guard % 300 == 299 && sp->engine().waiting())  // (where a stuck run stands)
            std::printf("tutorial debug: guard %d round %d phase %d player %d tag %d \"%s\" human %d holding %d lesson %d guided %d\n", guard, g.round,
                        int(g.phase), sp->engine().decision().player, int(sp->engine().decision().tag), sp->engine().decision().prompt.c_str(),
                        int(sp->humanToAnswer()), int(sp->holding()), tutorialStateOfGameScene(sc, 0), tutorialStateOfGameScene(sc, 6));
        if (g.round >= 4 && g.phase == Phase::Action) break;
        frame();
        if (tutorialStateOfGameScene(sc, 8) == 1) {  // the hand-over card
            handover = true;
            for (int k = 0; k < 4; ++k) {
                frame();
                drawn();
            }
            savePpmT(c, outDir + "/tutorial_handover.ppm");
            std::printf("tutorial: picture tutorial_handover (round %d)\n", int(g.round));
            frame(Btn::A);  // keep playing
            continue;
        }
        const int L = tutorialStateOfGameScene(sc, 0);
        if (L > 0) {
            if (std::find(order.begin(), order.end(), L) != order.end()) ++twice;
            else order.push_back(L), roundOf.push_back(g.round);
            // the game waits while the card is up: the answers stay where they are
            const int answers = sp->engine().answerCount();
            for (int k = 0; k < 20; ++k) frame();
            waited += sp->engine().answerCount() == answers && tutorialStateOfGameScene(sc, 0) == L ? 1 : 0;
            if (std::find(std::begin(pictures), std::end(pictures), L) != std::end(pictures)) {
                for (int k = 0; k < 8; ++k) {
                    frame();
                    drawn();
                }
                savePpmT(c, outDir + "/tutorial_lesson_" + std::to_string(L) + ".ppm");
                std::printf("tutorial: picture tutorial_lesson_%d (round %d)\n", L, int(g.round));
            }
            frame(Btn::A);
            continue;
        }
        if (sp->holding()) {
            frame(Btn::A);
            continue;
        }
        if (!sp->humanToAnswer()) continue;
        frame();  // (a question's lessons open on the next frame, before it takes a press)
        if (tutorialStateOfGameScene(sc, 0) > 0) continue;
        const int guided = tutorialStateOfGameScene(sc, 6);
        if (guided >= 0) {  // a guided step
            guidedSeen.push_back(guided);
            const Decision& d = sp->engine().decision();
            if (guided == 1 && !refused) {  // the first activation: another system is refused, with the goal said again
                for (const Option& o : d.options)
                    if (o.enabled && o.id >= 0 && o.id != g.players[0].homeSystem) {
                        Answer wrong;
                        wrong.picks.push_back(o.id);
                        Answer probe = wrong;
                        if (d.validate && !d.validate(probe).empty()) continue;
                        const int before = sp->engine().answerCount();
                        const int r = tutorialSubmitOfGameScene(sc, app, wrong, t);
                        if (r == 2) break;  // (it was the goal's own system)
                        refused = r == 0 && sp->engine().answerCount() == before;
                        break;
                    }
            }
            if (!goalShot && (guided == 1 || guided == 2)) {
                goalShot = true;
                for (int k = 0; k < 4; ++k) {
                    frame();
                    drawn();
                }
                savePpmT(c, outDir + "/tutorial_goal.ppm");
                std::printf("tutorial: picture tutorial_goal (guided step %d)\n", guided);
            }
            const int before = sp->engine().answerCount();
            frame(Btn::Y);  // Show me
            const bool done = sp->engine().answerCount() > before && ((tutorialStateOfGameScene(sc, 9) >> guided) & 1);
            if (!done) std::printf("tutorial: Show me did nothing at guided step %d\n", guided);
            showedMe = showedMe && done;
            continue;
        }
        if (!mistakeTried && g.round >= 2) {  // a mistake check: every ship out of your home system
            const Decision& d = sp->engine().decision();
            const int home = g.players[0].homeSystem;
            if (d.tag == Tag::Movement && d.system >= 0 && d.system != home && home >= 0) {
                Answer all;
                const Force& f = g.systems[size_t(home)].space[0];
                for (UnitType ut : {UnitType::Carrier, UnitType::Cruiser, UnitType::Destroyer, UnitType::Dreadnought})
                    if (f.count(ut) > 0) all.data.insert(all.data.end(), {home, -1, int(ut), int(f.count(ut))});
                if (!all.data.empty() && (!d.validate || d.validate(all).empty()) && checkMovePlan(g, 0, d.system, all.data, false, true).empty()) {
                    mistakeTried = true;
                    const int before = sp->engine().answerCount();
                    const int r = tutorialSubmitOfGameScene(sc, app, all, t);
                    const bool asked = r == 1 && tutorialStateOfGameScene(sc, 7) == 1;
                    for (int k = 0; k < 3; ++k) {
                        frame();
                        drawn();
                    }
                    savePpmT(c, outDir + "/tutorial_mistake.ppm");
                    std::printf("tutorial: picture tutorial_mistake (round %d)\n", int(g.round));
                    frame(Btn::A);  // go back
                    mistakeOk = asked && tutorialStateOfGameScene(sc, 7) == 0 && sp->engine().answerCount() == before;
                    continue;
                }
            }
        }
        answer(sp);
    }
    {
        std::string gs;
        for (int k : guidedSeen) gs += std::to_string(k) + " ";
        std::printf("tutorial: guided steps met: %s\n", gs.c_str());
    }
    auto seen = [&](int k) { return std::find(guidedSeen.begin(), guidedSeen.end(), k) != guidedSeen.end(); };
    report("guided steps: both strategy cards, the first activation, move and landing", seen(0) && seen(5) && seen(1) && seen(2) && seen(3));
    report("a guided step refuses an answer that misses its goal", refused);
    report("Y (Show me) does each guided step", showedMe && !guidedSeen.empty());
    report("each guided step only once (firm the first time)", [&] {
        for (int k = 0; k < 6; ++k)
            if (std::count(guidedSeen.begin(), guidedSeen.end(), k) > 1) return false;
        return true;
    }());
    report("a mistake check asks first, and A goes back", mistakeTried && mistakeOk);
    report("the hand-over card at round 4", handover);
    {
        std::string seq;
        for (size_t i = 0; i < order.size(); ++i) seq += (i ? " " : "") + std::to_string(order[i]) + "(r" + std::to_string(roundOf[i]) + ")";
        std::printf("tutorial: lessons in the order they came: %s\n", seq.c_str());
    }
    auto pos = [&](int n) {
        const auto it = std::find(order.begin(), order.end(), n);
        return it == order.end() ? -1 : int(it - order.begin());
    };
    report("the first lesson comes first", !order.empty() && order[0] == 1);
    report("no lesson comes twice", twice == 0, std::to_string(twice));
    report("the game waits while a card is up", waited == int(order.size()), std::to_string(waited) + " of " + std::to_string(order.size()));
    report("the secret objective, then the galaxy, then the strategy cards", pos(2) >= 0 && pos(2) < pos(3) && pos(3) < pos(4));
    report("the strategy cards before the first turn", pos(4) >= 0 && pos(4) < pos(5) && pos(5) < pos(6));
    report("activate, move, land in that order", pos(7) >= 0 && pos(7) < pos(8) && pos(8) < pos(9));
    // (the person's answers here are the computer's: when it moves its first fleet is its own choice - the lessons follow it)
    bool round1 = true;
    for (int n : {1, 2, 3, 4, 5, 6})
        round1 = round1 && pos(n) >= 0 && roundOf[size_t(pos(n))] <= 1;
    report("the first six by the first turn of round 1", round1);
    report("most lessons met by round 4", order.size() >= 16, std::to_string(order.size()) + " of 24");
    report("scoring comes in the status phase", pos(15) < 0 || pos(15) > pos(6));
    uint32_t bits = 0;
    for (int n : order) bits |= 1U << (n - 1);
    const uint32_t kept = uint32_t(settings.getInt(tutorial::kSeenKey, 0));
    report("the lessons met are kept in the settings", kept == uint32_t(tutorialStateOfGameScene(sc, 1)) && (kept & bits) == bits);

    // ---- 3. MENU > Lessons
    for (int k = 0; k < 600 && (sp->holding() || tutorialStateOfGameScene(sc, 0) > 0); ++k) frame(Btn::A);
    frame(Btn::Menu);
    frame(Btn::Down);  // (Resume, then Lessons)
    frame(Btn::A);
    report("MENU > Lessons opens the list", tutorialStateOfGameScene(sc, 3) == 1);
    for (int k = 0; k < 4; ++k) {
        frame();
        drawn();
    }
    savePpmT(c, outDir + "/tutorial_lessons_menu.ppm");
    std::printf("tutorial: picture tutorial_lessons_menu\n");
    frame(Btn::A);  // (it opens on the last lesson met)
    report("A reads the chosen lesson again", tutorialStateOfGameScene(sc, 3) > 1, std::to_string(tutorialStateOfGameScene(sc, 3) - 1));
    for (int k = 0; k < 4; ++k) {
        frame();
        drawn();
    }
    savePpmT(c, outDir + "/tutorial_lesson_reread.ppm");
    frame(Btn::B);
    report("B goes back to the list", tutorialStateOfGameScene(sc, 3) == 1);
    frame(Btn::X);
    report("X in the list turns the lessons off", tutorialStateOfGameScene(sc, 2) == 1 && settings.getInt(tutorial::kOffKey, 0) == 1);
    frame(Btn::X);
    report("... and on again", tutorialStateOfGameScene(sc, 2) == 0 && settings.getInt(tutorial::kOffKey, 1) == 0);
    {  // (0.91.47) START: restart the round (it asks first)
        const int round = sp->game().round, start = sp->engine().roundStart(round), before = sp->engine().answerCount();
        frame(Btn::Start);
        for (int k = 0; k < 3; ++k) {
            frame();
            drawn();
        }
        savePpmT(c, outDir + "/tutorial_restart_ask.ppm");
        frame(Btn::A);
        // (the computer players answer again at once, up to your first question of the round)
        report("MENU > Lessons: restart the round", start >= 0 && start < before && sp->engine().answerCount() < before &&
                                                       sp->engine().answerCount() >= start &&
                                                       sp->game().round == round && tutorialStateOfGameScene(sc, 3) == 0,
               std::to_string(before) + " -> " + std::to_string(sp->engine().answerCount()) + " (round start " + std::to_string(start) + ")");
        frame(Btn::Menu);
        frame(Btn::Down);
        frame(Btn::A);  // (back in the list for the checks below)
    }
    frame(Btn::B);
    frame(Btn::B);
    report("B closes the list", tutorialStateOfGameScene(sc, 3) == 0);

    // ---- 5. its own save
    sp->save();
    {
        std::ifstream f(tutorial::savePath());
        std::stringstream ss;
        ss << f.rdbuf();
        report("saved in tutorial.ti4, marked as the tutorial", ss.str().find("\ntutorial 1\n") != std::string::npos);
        report("the Continue game is untouched", !GameSession::fileExists(GameSession::savePath()));
        std::unique_ptr<GameSession> again(new GameSession());
        again->setSavePath(tutorial::savePath());
        std::string err;
        const bool loaded = again->loadSaved(&err);
        std::unique_ptr<Scene> s2 = loaded ? makeGameScene(std::move(again)) : nullptr;
        report("it loads again as the tutorial", loaded && s2 && tutorialStateOfGameScene(s2.get(), 5) == 1, err);
    }
    scene.reset();

    // ---- 4. X on a card, then yes: no more lessons in that game
    {
        settings.setInt(tutorial::kSeenKey, 0);
        settings.setInt(tutorial::kOffKey, 0);
        std::unique_ptr<GameSession> s4(new GameSession());
        s4->setSavePath(outDir + "/tutorial_off.ti4");
        s4->startNew(tutorial::setup());
        GameSession* p4 = s4.get();
        std::unique_ptr<Scene> scene4 = makeGameScene(std::move(s4));
        sc = scene4.get();
        for (int k = 0; k < 200 && tutorialStateOfGameScene(sc, 0) == 0; ++k) frame();
        report("a new tutorial game opens with lesson 1", tutorialStateOfGameScene(sc, 0) == 1);
        frame(Btn::X);
        report("X asks first", tutorialStateOfGameScene(sc, 4) == 1 && tutorialStateOfGameScene(sc, 0) == 1);
        for (int k = 0; k < 3; ++k) {
            frame();
            drawn();
        }
        savePpmT(c, outDir + "/tutorial_lessons_off_ask.ppm");
        frame(Btn::A);
        report("yes: the lessons are off", tutorialStateOfGameScene(sc, 2) == 1 && tutorialStateOfGameScene(sc, 0) == 0);
        int shown = 0, asked = 0;
        for (int guard = 0; guard < 60000 && asked < 40 && !p4->over(); ++guard) {
            frame();
            shown += tutorialStateOfGameScene(sc, 0) > 0 ? 1 : 0;
            if (p4->holding()) {
                frame(Btn::A);
                continue;
            }
            if (!p4->humanToAnswer()) continue;
            frame();
            shown += tutorialStateOfGameScene(sc, 0) > 0 ? 1 : 0;
            answer(p4);
            ++asked;
        }
        report("no lesson in the next 40 questions", shown == 0 && asked >= 40, std::to_string(asked) + " questions");
    }

    // ---- 6. the title screen and the star
    {
        std::remove(tutorial::savePath().c_str());
        settings.setInt(tutorial::kOpenedKey, 0);
        settings.setInt(tutorial::kSeenKey, 5);
        app.push(makeTitleScene());
        Scene* title = app.top();
        sc = title;
        for (int k = 0; k < 30; ++k) frame();
        drawn();
        savePpmT(c, outDir + "/tutorial_title.ppm");
        const int lit = starPixels(c, 540, 8, 90, 84);
        report("the star is drawn in the top-right corner", lit > 30, std::to_string(lit) + " bright pixels");
        report("... and nothing of it in the top-left (the black hole's corner)", starPixels(c, 8, 8, 90, 84) < lit / 4);
        // pointed at: its cyan glow (the mouse is in the 640 x 480 units)
        in.mouseState().active = true;
        in.mouseState().x = 584.f;
        in.mouseState().y = 50.f;
        frame();
        drawn();
        savePpmT(c, outDir + "/tutorial_title_hover.ppm");
        in.mouseState().active = false;
        in.mouseState().x = in.mouseState().y = -1.f;
        // at 1440 x 1080 (the PC's hi-def screen): its own pixels, about two screen pixels each
        {
            Canvas hd(640, 480, 2.25f);
            app.testFrame();
            title->draw(app, hd, t);
            savePpmT(hd, outDir + "/tutorial_title_hd.ppm");
            std::printf("tutorial: picture tutorial_title_hd (%d x %d)\n", hd.pw(), hd.ph());
            report("the star at 1440 x 1080", starPixels(hd, 1215, 18, 205, 190) > 120);
        }
        frame(Btn::Y);
        Scene* top = app.top();
        report("Y on the title screen starts the tutorial", top != title && tutorialStateOfGameScene(top, 5) == 1);
        report("... a new tutorial: every lesson again", settings.getInt(tutorial::kSeenKey, -1) == 0);
        report("the star counts as opened (it stops glowing)", settings.getInt(tutorial::kOpenedKey, 0) == 1);
        if (GameSession* gs = sessionOfGameScene(top)) gs->save();
        if (top != title) app.pop();
        settings.setInt(tutorial::kSeenKey, 7);
        frame(Btn::Y);
        report("with a tutorial saved, Y asks Continue or Start again", app.top() == title);
        for (int k = 0; k < 3; ++k) {
            frame();
            drawn();
        }
        savePpmT(c, outDir + "/tutorial_title_window.ppm");
        frame(Btn::A);  // Continue
        top = app.top();
        report("Continue opens the saved tutorial", top != title && tutorialStateOfGameScene(top, 5) == 1 && settings.getInt(tutorial::kSeenKey, -1) == 7);
        if (top != title) app.pop();
        frame(Btn::Y);
        frame(Btn::Down);
        frame(Btn::A);  // Start again
        top = app.top();
        report("Start again begins a new tutorial with every lesson", top != title && tutorialStateOfGameScene(top, 5) == 1 &&
                                                                         settings.getInt(tutorial::kSeenKey, -1) == 0);
        if (top != title) app.pop();
    }
    // ---- 7. a first start (no game played, nothing saved): "New to Twilight Imperium?" once; B: not now, and never again; A starts it
    {
        std::remove(tutorial::savePath().c_str());
        std::remove(GameSession::savePath().c_str());
        tutSetenv("TI4_TUTASK", "1");  // (the tests leave the question out unless asked for)
        for (int round = 0; round < 3; ++round) {
            Settings fresh;
            if (round == 1) fresh.setInt("tutorial_asked", 1);  // (asked once already)
            App app2(*plat, fresh);
            app2.push(makeTitleScene());
            Scene* title = app2.top();
            Scene* keep = sc;
            sc = title;
            auto frame2 = [&](Btn b = Btn::None) {
                in.beginFrame();
                in.update(t);
                if (b != Btn::None) in.handle(b, true, t);
                title->update(app2, in, t);
                if (b != Btn::None) {
                    in.beginFrame();
                    in.handle(b, false, t + 1);
                    title->update(app2, in, t + 1);
                }
                t += 33;
            };
            for (int k = 0; k < 5; ++k) frame2();
            if (round == 0) {
                app2.testFrame();
                title->draw(app2, c, t);
                savePpmT(c, outDir + "/tutorial_first_start.ppm");
                std::printf("tutorial: picture tutorial_first_start\n");
                report("a first start asks once (it is remembered)", fresh.getInt("tutorial_asked", 0) == 1);
                frame2(Btn::B);
                frame2(Btn::Down);
                report("B: not now - the title menu has the buttons again", app2.top() == title);
            } else if (round == 1) {
                frame2(Btn::A);  // (no question: A opens the title menu's row instead - Casual game's screen, not the tutorial)
                report("asked before: no question, A is the title menu's", tutorialStateOfGameScene(app2.top(), 5) != 1);
            } else {
                frame2(Btn::A);
                report("A on the question starts the tutorial", tutorialStateOfGameScene(app2.top(), 5) == 1);
            }
            while (app2.top() && app2.top() != title) app2.pop();
            sc = keep;
        }
        tutUnsetenv("TI4_TUTASK");
    }
    // ---- 8. (0.91.47) the opponents' set moves, engine only (also --simulate-tutorial on every build: tutorialSimulate)
    bad += tutorialSimulate(6, "tutorial: ");
    std::printf("tutorial: %d wrong\n", bad);
    return bad;
}
