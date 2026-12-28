// (0.91.37, owner 2026-12-16: "While you were away" and the end-of-game summary, "only pertain to single player games") on the REAL
// game screen. TI4_UITEST_ONLY=recap:
//  1. A Casual game, one person (seat 0) against three computers, the recap set to Always: at the person's turns it opens by
//     itself with what the others did (their blocks, the replay's stops); A replays it on the map (the camera, the flying fleets),
//     A the next stop, B back, B closes. X switches when it opens by itself (Always -> Off -> When it concerns you, remembered).
//     The menu's "While you were away" opens it too.
//  2. The same game played on to its end (the person's questions answered as the computer would): the game-over panel, A: the
//     summary - points by round (the winner's line ends at the goal), key moments, the players' numbers and awards; page 2 with
//     Right; A leaves.
//  3. A hot-seat game (two people) and a watched game have no recap; the watched game's end has the summary too.
// Pictures: recap_*.ppm, summary_*.ppm.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "app/app.h"
#include "app/recap.h"
#include "core/input.h"
#include "core/settings.h"
#include "engine/rng.h"
#include "engine/state.h"
#include "game/session.h"
#include "gfx/canvas.h"
#include "platform/platform.h"
#include "ui/faction_table.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
int recapStateOfGameScene(Scene* s, const recap::Recap** r, const recap::Summary** sum, int* step, int* page);  // scene_game.cpp

namespace {
void savePpmR(const Canvas& c, const std::string& path) {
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
}  // namespace

int recapTest(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto report = [&](const std::string& what, bool ok, const std::string& detail = "") {
        std::printf("recap: %s%s%s: %s\n", what.c_str(), detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 2);
    settings.setInt("card_pause", 2);
    settings.setInt("turn_summary", 3);  // Every turn (0.91.47: the new setting; 1 "when you continue" is the default)
    App app(*plat, settings);
    Canvas c(640, 480, 1.f);
    Input in;
    uint32_t t = 1000;

    // ---------------------------------------------------------------- 1 + 2: one person against three computers
    {
        GameSession::savePath() = outDir + "/recap_game.ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        Setup s;
        s.players = 4;
        s.human = 0;
        s.seed = 3707;
        s.draft = 0;
        if (!session->startNew(s)) {
            report("the game starts", false);
            return 1;
        }
        GameSession* sp = session.get();
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        Scene* sc = scene.get();
        Rng rng(5);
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
        auto frames = [&](int n) {
            for (int k = 0; k < n; ++k) frame();
        };
        auto drawnFrames = [&](int n) {  // (drawn too, as the game does each frame: the camera glides as it's drawn)
            for (int k = 0; k < n; ++k) {
                frame();
                sc->draw(app, c, t);
            }
        };
        auto shot = [&](const std::string& name) {
            sc->draw(app, c, t);
            savePpmR(c, outDir + "/" + name + ".ppm");
            std::printf("recap: picture %s (round %d)\n", name.c_str(), int(sp->game().round));
        };
        auto state = [&](const recap::Recap** r = nullptr, const recap::Summary** sum = nullptr, int* step = nullptr) {
            return recapStateOfGameScene(sc, r, sum, step, nullptr);
        };
        int opened = 0, firstRound = -1;
        bool looked = false, toggled = false, menuOpened = false;
        int waitedAt = -1;
        for (int guard = 0; guard < 600000 && !sp->over(); ++guard) {
            const int st = state();
            if (st == 1) {  // the recap is open
                ++opened;
                const recap::Recap* r = nullptr;
                state(&r);
                if (firstRound < 0) firstRound = sp->game().round;
                if (!looked && sp->game().round >= 2 && r && r->steps.size() >= 3) {
                    looked = true;
                    frames(4);
                    shot("recap_panel");
                    report("it opens by itself at your turn (Always), with the others' doings", r->players.size() >= 2 && !r->steps.empty(),
                           std::to_string(r->players.size()) + " players, " + std::to_string(r->steps.size()) + " stops, round " +
                               std::to_string(sp->game().round));
                    bool flies = false;
                    for (const recap::Step& stp : r->steps) flies |= stp.flights > 0;
                    report("the replay has fleets to fly", flies);
                    frame(Btn::A);  // replay
                    int step = -1;
                    report("A: the replay on the map", state(nullptr, nullptr, &step) == 2 && step == 0);
                    drawnFrames(18);
                    shot("recap_replay_1");
                    frame(Btn::A);  // the next stop at once
                    state(nullptr, nullptr, &step);
                    report("A: the next stop", step == 1, "stop " + std::to_string(step + 1));
                    drawnFrames(30);
                    shot("recap_replay_2");
                    for (int k = 0; k < 400 && state() == 2; ++k) frame();  // it goes on by itself to its end
                    // (0.91.75: to the game - it came back to the recap, where A only started it again)
                    report("the replay goes on by itself, then it's your turn", state() == 0);
                    continue;
                }
                if (looked && !toggled) {  // (0.91.47) X no longer changes when it opens by itself: Options > Game has it
                    toggled = true;
                    frame(Btn::X);
                    const int a = settings.getInt("turn_summary", -1);
                    frames(2);
                    shot("recap_setting_off");
                    frame(Btn::X);
                    const int b = settings.getInt("turn_summary", -1);
                    report("X leaves the setting alone (Options has it)", a == 3 && b == 3 && state() == 1,
                           std::to_string(a) + ", " + std::to_string(b));
                    frame(Btn::B);
                    continue;
                }
                frame(Btn::B);
                continue;
            }
            if (sp->holding()) {
                frame(Btn::A);
                continue;
            }
            frame();
            if (!sp->humanToAnswer()) continue;
            if (toggled && !menuOpened && state() == 0) {  // the menu's "Since your last turn"
                menuOpened = true;
                frame(Btn::Menu);
                // (Resume, Negotiations, Objectives, Laws, Your cards, the faction sheet / overview - on PC builds no Units,
                // Technology, Planets - Players, Game log, then it)
                for (int k = 0; k < (factable::available() ? 8 : 11); ++k) frame(Btn::Down);
                frames(2);
                shot("recap_menu");
                frame(Btn::A);
                report("the menu's Since your last turn opens it", state() == 1);
                frame(Btn::B);
                frame(Btn::B);
                continue;
            }
            const Decision& d = sp->engine().decision();
            if (d.tag == Tag::ActionChoice && waitedAt != sp->engine().answerCount()) {  // a moment to look, as a person would
                waitedAt = sp->engine().answerCount();
                frames(70);
                continue;
            }
            Answer a = aiAnswer(sp->game(), d, rng);
            std::string why;
            if (!sp->submit(a, &why, t)) {
                Answer f;
                if (d.kind == DecisionKind::Pick)
                    for (const Option& o : d.options)
                        if (o.enabled && int(f.picks.size()) < std::max(1, d.minPick)) f.picks.push_back(o.id);
                sp->submit(f, &why, t);
            }
        }
        report("the recap opened at the person's turns", opened >= 3 && looked, std::to_string(opened) + " times");
        report("the game reached its end", sp->over(), "round " + std::to_string(sp->game().round));
        for (int k = 0; k < 600 && state() != 4; ++k) frame(sp->holding() ? Btn::A : Btn::None);
        frames(10);
        shot("summary_gameover");
        report("the game-over panel", state() == 4);
        frame(Btn::A);
        const recap::Summary* sum = nullptr;
        report("A: the summary", state(nullptr, &sum) == 3 && sum);
        frames(3);
        shot("summary_story");
        if (sum) {
            const Game& g = sp->game();
            const int w = g.winner;
            bool ends = w >= 0 && w < int(sum->vp.size()) && !sum->vp[size_t(w)].empty() && sum->vp[size_t(w)].back() == g.players[size_t(w)].vp;
            report("points by round: every player, the winner's line ends at their points", int(sum->vp.size()) == g.numPlayers && ends,
                   std::to_string(sum->rounds) + " rounds");
            bool winning = false;
            for (const recap::Moment& m : sum->moments) winning |= m.title == "The winning point";
            report("key moments, the winning point among them", sum->moments.size() >= 2 && winning, std::to_string(sum->moments.size()) + " moments");
            int battles = 0;
            for (const recap::PlayerStats& stt : sum->stats) battles += stt.battlesWon + stt.battlesLost;
            report("the players' numbers and awards", !sum->awards.empty(), std::to_string(sum->awards.size()) + " awards, " +
                                                                               std::to_string(battles) + " battle results");
        }
        frame(Btn::Right);
        frames(3);
        shot("summary_players");
        int page = -1;
        recapStateOfGameScene(sc, nullptr, nullptr, nullptr, &page);
        report("Right: the players' page", page == 1);
        frame(Btn::B);
        report("B: back to the game-over panel", state() == 4);
        std::remove(GameSession::savePath().c_str());
    }

    // ---------------------------------------------------------------- 3: hot-seat and watched games
    {
        GameSession::savePath() = outDir + "/recap_hotseat.ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        Setup s;
        s.players = 4;
        s.human = 0;
        s.humans = 0b11;  // two people at one screen
        s.seed = 3708;
        s.draft = 0;
        const bool ok = session->startNew(s);
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        report("a hot-seat game has no recap", ok && recapStateOfGameScene(scene.get(), nullptr, nullptr, nullptr, nullptr) == -1);
        std::remove(GameSession::savePath().c_str());
    }
    {
        GameSession::savePath() = outDir + "/recap_watch.ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        Setup s;
        s.players = 3;
        s.human = -1;
        s.seed = 3709;
        s.draft = 0;
        settings.setInt("ai_speed", 3);
        if (!session->startNew(s)) {
            report("the watched game starts", false);
            return bad + 1;
        }
        GameSession* sp = session.get();
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        report("a watched game has no recap", recapStateOfGameScene(scene.get(), nullptr, nullptr, nullptr, nullptr) == -1);
        bool releaseA = false;
        for (int guard = 0; guard < 900000 && recapStateOfGameScene(scene.get(), nullptr, nullptr, nullptr, nullptr) != 4; ++guard) {
            in.beginFrame();
            in.update(t);
            if (releaseA) in.handle(Btn::A, false, t), releaseA = false;
            else if (sp->holding()) in.handle(Btn::A, true, t), releaseA = true;
            scene->update(app, in, t);
            t += 33;
        }
        in.beginFrame();
        in.update(t);
        in.handle(Btn::A, true, t);
        scene->update(app, in, t);
        in.beginFrame();
        in.handle(Btn::A, false, t + 1);
        t += 33;
        const recap::Summary* sum = nullptr;
        report("a watched game's end has the summary", recapStateOfGameScene(scene.get(), nullptr, &sum, nullptr, nullptr) == 3 && sum,
               "round " + std::to_string(sp->game().round));
        scene->draw(app, c, t);
        savePpmR(c, outDir + "/summary_watched.ppm");
        std::remove(GameSession::savePath().c_str());
    }
    // ---------------------------------------------------------------- 4 (0.91.47): the default - only when you continue a game
    {
        GameSession::savePath() = outDir + "/recap_continue.ti4";
        std::remove(GameSession::savePath().c_str());
        auto playTo = [&](Scene* sc, GameSession* sp, int round, int* opened) {  // the person's answers are the computer's
            Rng rng(9);
            for (int guard = 0; guard < 200000 && !sp->over(); ++guard) {
                in.beginFrame();
                in.update(t);
                sc->update(app, in, t);
                t += 33;
                if (recapStateOfGameScene(sc, nullptr, nullptr, nullptr, nullptr) == 1) {
                    ++*opened;
                    in.beginFrame();
                    in.handle(Btn::B, true, t);
                    sc->update(app, in, t);
                    in.beginFrame();
                    in.handle(Btn::B, false, t + 1);
                    sc->update(app, in, t + 1);
                    continue;
                }
                if (sp->holding()) {
                    in.beginFrame();
                    in.handle(Btn::A, true, t);
                    sc->update(app, in, t);
                    in.beginFrame();
                    in.handle(Btn::A, false, t + 1);
                    sc->update(app, in, t + 1);
                    continue;
                }
                if (!sp->humanToAnswer()) continue;
                if (sp->game().round >= round && sp->engine().decision().tag == Tag::ActionChoice) return;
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
            }
        };
        settings.setInt("turn_summary", 1);  // When you continue (the default)
        Setup s;
        s.players = 4;
        s.human = 0;
        s.seed = 3711;
        s.draft = 0;
        std::unique_ptr<GameSession> session(new GameSession());
        session->startNew(s);
        GameSession* sp = session.get();
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        int opened = 0;
        playTo(scene.get(), sp, 3, &opened);
        report("the default: it doesn't open by itself while you play", opened == 0 && sp->game().round >= 3, std::to_string(opened) + " times");
        sp->save();
        scene.reset();
        for (int mode : {1, 0}) {
            settings.setInt("turn_summary", mode);
            std::unique_ptr<GameSession> again(new GameSession());
            std::string err;
            const bool loaded = again->loadSaved(&err);
            GameSession* ap = again.get();
            std::unique_ptr<Scene> s2 = makeGameScene(std::move(again));
            int seen = 0;
            for (int k = 0; k < 200 && seen == 0; ++k) {
                in.beginFrame();
                in.update(t);
                s2->update(app, in, t);
                t += 33;
                seen = recapStateOfGameScene(s2.get(), nullptr, nullptr, nullptr, nullptr) == 1 ? 1 : 0;
                if (ap->holding()) {
                    in.beginFrame();
                    in.handle(Btn::A, true, t);
                    s2->update(app, in, t);
                    in.beginFrame();
                    in.handle(Btn::A, false, t + 1);
                    s2->update(app, in, t + 1);
                }
            }
            if (mode == 1) {
                s2->draw(app, c, t);
                savePpmR(c, outDir + "/recap_continue.ppm");
                report("continuing the game: Since your last turn opens by itself, once", loaded && ap->continued() && seen == 1, err);
            } else {
                report("... not when the setting is Never", loaded && seen == 0);
            }
        }
    }
    std::printf("recap: %d wrong\n", bad);
    return bad;
}
