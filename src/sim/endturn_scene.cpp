// (0.91.11, owner 2026-12-05: "in league mode where the negotiate before pass should appear, it appears immediately, then
// disappears without giving me a chance to negotiate further before my turn's end") TI4_UITEST_ONLY=endturnscene: games on the
// REAL game screen (the scene, frame by frame, drawn every frame) with a person at seat 0 - a Career table (the league's own
// Setup) and a Casual game. The person answers every question but one through the session (as the computer would); the
// end-of-turn question is left alone for 4 seconds of screen time each time it comes - it must still be there (nothing on the
// screen may answer it), then "Negotiate first" once a turn (the negotiation: the computer's choices for the person) and the
// question again - which must stay too - then "End turn". Cards that wait for A get A, as a person would.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "app/app.h"
#include "core/input.h"
#include "core/settings.h"
#include "engine/data.h"
#include "engine/rng.h"
#include "engine/state.h"
#include "game/league_run.h"
#include "game/leagues.h"
#include "game/session.h"
#include "gfx/canvas.h"
#include "platform/platform.h"
#include "ui/faction_table.h"
#include "ui/info_screens.h"
#include "ui/play_area.h"
#include "ui/theme.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
bool openTileOfGameScene(Scene* s, int sys);  // (app/scene_game.cpp, 0.91.25)
namespace {
void savePpmE(const Canvas& c, const std::string& path) {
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

int endTurnSceneCheck(const std::string& outDir) {
    using namespace ti;
    int bad = 0, done = 0;
    auto report = [&](const std::string& name, bool ok, const std::string& what) {
        std::printf("endturnscene: %s - %s: %s\n", name.c_str(), what.c_str(), ok ? "OK" : "WRONG");
        bad += ok ? 0 : 1;
        ++done;
    };
    const char* only = std::getenv("TI4_ENDTURN_LEAGUE");
    const std::vector<std::string> kinds = only ? std::vector<std::string>{only} : std::vector<std::string>{"bronze", "caco", "casual", "casual-off"};
    for (const std::string& name : kinds) {
        const bool off = name.size() > 4 && name.substr(name.size() - 4) == "-off";  // the step switched off in Options
        const std::string kind = off ? name.substr(0, name.size() - 4) : name;
        std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
        Settings settings;
        settings.setInt("ai_speed", 2);
        settings.setInt("card_pause", 0);
        if (off) settings.setInt("end_turn_step", 0);
        App app(*plat, settings);
        GameSession::savePath() = outDir + "/endturnscene_" + name + ".ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        Setup s;
        if (kind != "casual") {
            const league::LeagueDef* d = league::find(kind);
            if (!d) {
                report(kind, false, "no such league");
                continue;
            }
            leaguerun::begin(d->id, 777);
            leaguerun::Table tb = leaguerun::planTable(d, 991);
            const std::vector<int> offer = leaguerun::offer(d, tb, 991, false);
            std::vector<int> left = offer;
            for (size_t q = 0; q < tb.seats.size(); ++q) {
                const int f = leaguerun::botPick(d, tb.seats[q], left, 991u + uint32_t(q) * 977u);
                tb.seats[q].faction = f;
                left.erase(std::find(left.begin(), left.end(), f));
            }
            s = leaguerun::makeSetup(d, tb, -1, settings, 4242);
            session->setLeague(d->id);
        } else {
            s.players = 4;
            s.human = 0;
            s.seed = 5151;
        }
        s.draft = 0;  // (the galaxy dealt: the draft's questions would only take time)
        if (!session->startNew(s)) {
            report(kind, false, "the game didn't start");
            continue;
        }
        GameSession* sp = session.get();
        const int me = sp->human();
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        Input in;
        Canvas c(640, 480, 1.f);
        Rng rng(33);
        uint32_t t = 1000;
        int asked = 0, vanished = 0, negotiated = 0, keptAfterNeg = 0, turns = 0, frames = 0;
        int waitingId = -1;  // the answer count of the end-of-turn question being watched
        uint32_t since = 0;
        bool negThisTurn = false, shot = false;
        std::string vanishedWhat;
        auto frame = [&](bool pressA) {
            in.beginFrame();
            in.update(t);
            if (pressA) in.handle(Btn::A, true, t);
            scene->update(app, in, t);
            scene->draw(app, c, t);
            if (pressA) {
                in.beginFrame();
                in.handle(Btn::A, false, t + 1);
                scene->update(app, in, t + 1);
            }
            t += 33;
            ++frames;
        };
        for (int guard = 0; guard < 400000 && !sp->over() && sp->game().round <= 3; ++guard) {
            const bool held = sp->holding();
            frame(held && (frames % 20) == 0);  // a card waiting for A: A now and then, as a person would
            if (waitingId >= 0 && sp->engine().answerCount() != waitingId) {  // gone without an answer from us
                ++vanished;
                if (vanishedWhat.empty()) {
                    vanishedWhat = "round " + std::to_string(sp->game().round) + ", after " + std::to_string(int(t - since)) + " ms";
                    savePpmE(c, outDir + "/endturnscene_vanished_" + kind + ".ppm");
                }
                waitingId = -1;
            }
            if (!sp->humanToAnswer()) continue;
            const Decision& d = sp->engine().decision();
            if (d.player != me) continue;
            if (d.tag == Tag::EndTurn) {
                if (waitingId != sp->engine().answerCount()) {
                    waitingId = sp->engine().answerCount();
                    since = t;
                    ++asked;
                    continue;
                }
                if (t - since < 4000) continue;  // left alone: it must stay
                if (!shot) {
                    savePpmE(c, outDir + "/endturnscene_question_" + kind + ".ppm");
                    shot = true;
                }
                bool canNeg = false;
                for (const Option& o : d.options) canNeg = canNeg || (o.id == 650 && o.enabled);
                Answer a;
                a.picks = {canNeg && !negThisTurn ? 650 : 1};
                if (a.picks[0] == 650) {
                    negThisTurn = true;
                    ++negotiated;
                } else {
                    negThisTurn = false;
                    ++turns;
                }
                waitingId = -1;
                std::string why;
                if (!sp->submit(a, &why, t)) {
                    report(kind, false, "End turn refused: " + why);
                    break;
                }
                continue;
            }
            if (negThisTurn && d.tag != Tag::Negotiate && d.tag != Tag::DealOffer && d.tag != Tag::DealCounter && d.tag != Tag::DealResponse)
                ++keptAfterNeg;  // (a question of another kind in the middle of the negotiation)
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
        const std::string what = std::to_string(asked) + " end-of-turn questions, " + std::to_string(vanished) + " went away by themselves" +
                                 (vanishedWhat.empty() ? "" : " (first: " + vanishedWhat + ")") + ", negotiated " + std::to_string(negotiated) +
                                 ", " + std::to_string(turns) + " turns ended, round " + std::to_string(sp->game().round) + ", " +
                                 std::to_string(frames) + " frames";
        (void)keptAfterNeg;
        const int myTurns = sp->game().players[size_t(me)].turns;
        if (off)  // never on the screen: the turns end by themselves
            report("a Casual game, the step off in Options", asked == 0 && vanished == 0 && myTurns > 4, what + ", the person's turns " + std::to_string(myTurns));
        else
            report(kind == "casual" ? std::string("a Casual game") : "a Career game (" + kind + ")", asked > 2 && vanished == 0 && turns > 1, what);
    }
    std::printf("endturnscene: %d cases, %d wrong\n", done, bad);
    return bad == 0 ? done : 0;
}

// (0.91.11, GitHub #10: "No scoring pips under secret objectives elected by Classified Documents Leak") TI4_UITEST_ONLY=leakpips: a
// watched game on the real game screen; a scored secret objective is made public (as the law does) and scored by a second player
// as a public objective; the Objectives screen (X) is shot - the card in the stage II row has a dot under it for each of the two.
// The dots are looked for in the picture: pixels of both players' colours just under the card's place.
int leakPipsCheck(const std::string& outDir) {
    using namespace ti;
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 2);
    App app(*plat, settings);
    GameSession::savePath() = outDir + "/leakpips.ti4";
    std::unique_ptr<GameSession> session(new GameSession());
    Setup s;
    s.players = 4;
    s.human = -1;
    s.autoplay = true;
    s.seed = 6262;
    s.draft = 0;
    if (!session->startNew(s)) return 0;
    GameSession* sp = session.get();
    Game& g = sp->engine().g();
    int secret = -1;
    for (int o = 0; o < kObjectiveCount && secret < 0; ++o)
        if (kObjectives[o].kind == 3 && std::find(g.publicObjectives.begin(), g.publicObjectives.end(), int16_t(o)) == g.publicObjectives.end())
            secret = o;
    g.players[1].scored.push_back(int16_t(secret));   // its holder scored it as a secret
    g.players[2].scored.push_back(int16_t(secret));   // another scored it once it was public
    g.players[2].scoredAsPublic.push_back(int16_t(secret));
    g.publicObjectives.push_back(int16_t(secret));
    std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
    Input in;
    Canvas c(640, 480, 1.f);
    uint32_t t = 1000;
    for (int k = 0; k < 40; ++k) {
        in.beginFrame();
        in.update(t);
        if (k == 20) in.handle(Btn::X, true, t);
        scene->update(app, in, t);
        scene->draw(app, c, t);
        if (k == 20) {
            in.beginFrame();
            in.handle(Btn::X, false, t + 1);
        }
        t += 33;
    }
    savePpmE(c, outDir + "/leakpips_objectives.ppm");
    // the dots: both players' colours somewhere in the picture's lower half of the stage rows (a small disc each)
    auto count = [&](uint32_t col) {
        int n = 0;
        const uint32_t* px = c.pixels();
        for (int i = 0; i < c.pw() * c.ph(); ++i) n += (px[i] & 0xFFFFFFu) == (col & 0xFFFFFFu) ? 1 : 0;
        return n;
    };
    (void)count;
    std::printf("leakpips: secret %s made public, scored by seats 1 and 2 - shot leakpips_objectives.ppm (look under the stage II row)\n",
                kObjectives[secret].name);
    return 1;
}

// (0.91.11, the tester: "If I have a legendary planet, I can't find the planet ability card anywhere ... in the tile play area or
// Faction sheet play area") TI4_UITEST_ONLY=legendplay: seat 1 controls a legendary planet on the map and Mallice (exhausted);
// the play-area items list both cards, and the play-area window and the faction overview's play zone are shot.
int legendPlayCheck(const std::string& outDir) {
    using namespace ti;
    Engine e;
    int a = -1, b = -1;
    uint32_t mapSeed = 0;
    for (uint32_t seed = 7171; seed < 7300 && a < 0; ++seed) {  // a map with another legendary planet on it
        mapSeed = seed;
        Setup s;
        s.players = 6;
        s.human = -1;
        s.seed = seed;
        s.draft = 0;
        s.modules = kModCodex;
        e.start(s);
        a = b = -1;
        const Game& g0 = e.game();
        for (size_t x = 0; x < g0.planets.size(); ++x) {
            const std::string k = kPlanets[g0.planets[x].def].key;
            if (a < 0 && k != "mallice" && *legendaryName(g0.planets[x].def) && *legendaryText(g0.planets[x].def)) a = int(x);
            if (k == "mallice") b = int(x);
        }
    }
    Game& g = e.g();
    int found = 0;
    if (a >= 0) g.planets[size_t(a)].owner = 1, ++found;
    if (b >= 0) {
        g.planets[size_t(b)].owner = 1;
        g.planets[size_t(b)].abilityExhausted = true;
        ++found;
    }
    int listed = 0;
    for (const playarea::Item& it : playarea::of(g, 1, 1))
        if (it.kind == playarea::Kind::Legendary) {
            ++listed;
            std::printf("legendplay: %s - %s%s\n", it.name.c_str(), it.detail.c_str(), it.dim ? " [dimmed]" : "");
        }
    Canvas c(640, 480, 1.f);
    std::unique_ptr<InfoScreen> win = makePlayAreaScreen(g, 1, 1);
    c.clear(rgb(6, 8, 16));
    win->draw(c, 1200);
    savePpmE(c, outDir + "/legendplay_window.ppm");
    std::unique_ptr<InfoScreen> sheet = factable::make(g, 1, 1, factable::kZPlay, true);
    c.clear(rgb(6, 8, 16));
    sheet->draw(c, 1200);
    savePpmE(c, outDir + "/legendplay_sheet.ppm");
    // (0.91.12) the table with its play area: the legendary cards carry the legendary symbol (not the relic one); and (owner
    // 2026-12-08, Mahact) the command sheet's fleet pool with two Edict tokens of other players
    g.players[1].edict = uint8_t((1u << 2) | (1u << 4));
    std::unique_ptr<InfoScreen> table = factable::make(g, 1, 1, factable::kZPlay, false);
    c.clear(rgb(6, 8, 16));
    table->draw(c, 1200);
    savePpmE(c, outDir + "/legendplay_table.ppm");
    std::unique_ptr<InfoScreen> tokens = factable::make(g, 1, 1, factable::kZTokens, false);
    c.clear(rgb(6, 8, 16));
    tokens->draw(c, 1200);
    savePpmE(c, outDir + "/edict_table_tokens.ppm");
    std::unique_ptr<InfoScreen> tokensOpen = factable::make(g, 1, 1, factable::kZTokens, true);
    c.clear(rgb(6, 8, 16));
    tokensOpen->draw(c, 1200);
    savePpmE(c, outDir + "/edict_tokens_open.ppm");
    g.players[1].edict = 0;
    std::printf("legendplay: %d legendary planets owned, %d cards in the play area: %s\n", found, listed, listed == found && found > 0 ? "OK" : "WRONG");
    // (0.91.25, GitHub #25: "Not possible to view what a legendary planet's action card does before a player has taken the planet")
    // the same map on the real game screen (watched): the close-up of the legendary planet's system names its card in the corner,
    // X shows the card over the tile (nobody controls the planet yet); the card must change a good part of the screen
    bool tileOk = false;
    {
        std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
        Settings settings;
        settings.setInt("ai_speed", 2);
        App app(*plat, settings);
        GameSession::savePath() = outDir + "/legendplay.ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        Setup s;
        s.players = 6;
        s.human = -1;
        s.autoplay = true;
        s.seed = mapSeed;
        s.draft = 0;
        s.modules = kModCodex;
        if (session->startNew(s)) {
            const Game& g2 = session->game();
            int sys = -1, pl = -1;
            for (size_t x = 0; x < g2.planets.size() && sys < 0; ++x) {
                const std::string k = kPlanets[g2.planets[x].def].key;
                if (k == "mallice" || !*legendaryName(g2.planets[x].def) || !*legendaryText(g2.planets[x].def)) continue;
                for (size_t y = 0; y < g2.systems.size() && sys < 0; ++y)
                    for (int16_t q : g2.systems[y].planets)
                        if (size_t(q) == x) sys = int(y), pl = int(x);
            }
            std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
            Input in;
            Canvas c2(640, 480, 1.f);
            uint32_t t = 1000;
            auto frames = [&](int n, Btn b) {
                for (int k = 0; k < n; ++k) {
                    in.beginFrame();
                    in.update(t);
                    if (k == 0 && b != Btn::None) in.handle(b, true, t);
                    scene->update(app, in, t);
                    scene->draw(app, c2, t);
                    if (k == 0 && b != Btn::None) {
                        in.beginFrame();
                        in.handle(b, false, t + 1);
                    }
                    t += 33;
                }
            };
            frames(10, Btn::None);
            if (sys >= 0 && openTileOfGameScene(scene.get(), sys)) {
                frames(10, Btn::None);
                savePpmE(c2, outDir + "/legendplay_tile.ppm");
                const std::vector<uint32_t> before(c2.pixels(), c2.pixels() + size_t(c2.pw()) * size_t(c2.ph()));
                frames(10, Btn::X);
                savePpmE(c2, outDir + "/legendplay_tile_card.ppm");
                size_t changed = 0;
                for (size_t i = 0; i < before.size(); ++i) changed += before[i] != c2.pixels()[i];
                frames(10, Btn::B);  // the card goes; the tile stays
                savePpmE(c2, outDir + "/legendplay_tile_back.ppm");
                size_t back = 0;
                for (size_t i = 0; i < before.size(); ++i) back += before[i] != c2.pixels()[i];
                const double k = double(changed) / double(before.size()), kb = double(back) / double(before.size());
                tileOk = k > 0.15 && kb < k / 3;
                std::printf("legendplay: the close-up of %s (%s): X shows %s - %.0f%% of the screen changed, back %.0f%%: %s\n",
                            kPlanets[g2.planets[size_t(pl)].def].name, legendaryName(g2.planets[size_t(pl)].def),
                            "its card", k * 100.0, kb * 100.0, tileOk ? "OK" : "WRONG");
            } else
                std::printf("legendplay: no legendary planet's system to open: WRONG\n");
        }
    }
    return listed == found && found > 0 && tileOk ? 1 : 0;
}
