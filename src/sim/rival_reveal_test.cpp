// (0.91.41, owner 2026-12-18: "I would keep the rivals seat showing their name ... Maybe for when their ambitions are revealed after
// turn 3") A rival commander at the table keeps their name; at the end of round 3 ("Our Enemies' Ambitions have been Revealed!")
// the banner names them, with their faction under the name, and MENU > Players shows their personality under their name.
// TI4_UITEST_ONLY=rivalreveal - a Casual game, one person (seat 0) against three computers, The Broker at seat 1:
//  1. before the reveal the Players list shows no personality under The Broker's name;
//  2. the reveal banner (picture rival_reveal_banner.ppm);
//  3. after it, MENU > Players shows it in the third line of The Broker's row - and nothing there for a computer player without a
//     rival (its personality is in its second line, as before). Pictures rival_players_before.ppm, rival_players_after.ppm.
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
#include "engine/personality.h"
#include "engine/query.h"
#include "engine/rng.h"
#include "engine/state.h"
#include "game/leagues.h"
#include "game/session.h"
#include "gfx/canvas.h"
#include "platform/platform.h"
#include "ui/faction_table.h"
#include "ui/icons.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
int cardShownOfGameScene(Scene* s);  // scene_game.cpp (0.91.41)

namespace {
void savePpmV(const Canvas& c, const std::string& path) {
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
// Pixels close to the revealed-personality colour (230, 190, 120) in a box: text drawn there in that colour.
int warmPixels(const Canvas& c, int x0, int y0, int w, int h) {
    int n = 0;
    for (int y = y0; y < y0 + h && y < c.ph(); ++y)
        for (int x = x0; x < x0 + w && x < c.pw(); ++x) {
            const uint32_t v = c.pixels()[size_t(y) * size_t(c.pw()) + size_t(x)];
            const int r = int((v >> 16) & 255), g = int((v >> 8) & 255), b = int(v & 255);
            n += std::abs(r - 230) < 40 && std::abs(g - 190) < 40 && std::abs(b - 120) < 40 && r > g && g > b;
        }
    return n;
}
}  // namespace

int rivalRevealTest(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto report = [&](const std::string& what, bool ok, const std::string& detail = "") {
        std::printf("rivalreveal: %s%s%s: %s\n", what.c_str(), detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    const league::RivalDef* broker = league::rival("broker");
    if (!broker) {
        report("The Broker is a rival commander", false);
        return 1;
    }
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 2);
    settings.setInt("card_pause", 2);
    settings.setInt("turn_summary", 0);
    App app(*plat, settings);
    Canvas c(640, 480, 1.f);
    Input in;
    uint32_t t = 1000;

    GameSession::savePath() = outDir + "/rival_game.ti4";
    std::unique_ptr<GameSession> session(new GameSession());
    Setup s;
    s.players = 4;
    s.human = 0;
    s.seed = 4101;
    s.draft = 0;
    s.commanders = {"", broker->id, "", ""};
    s.grudges = {0, 0, 0, 0};
    if (s.archetypes.size() < 4) s.archetypes.resize(4, -1);
    s.archetypes[1] = broker->arch;
    if (!session->startNew(s)) {
        report("the game starts", false);
        return 1;
    }
    GameSession* sp = session.get();
    std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
    Scene* sc = scene.get();
    Rng rng(7);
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
    auto drawn = [&]() {  // (the game layer is drawn on the app's sized canvas when it's the one shown - as fog_test does)
        app.testFrame();
        sc->draw(app, c, t);
        if (app.testShowsSized() && &app.sizedCanvas() != &c && app.sizedCanvas().pw() == c.pw() && app.sizedCanvas().ph() == c.ph())
            c.pxCopy(app.sizedCanvas(), 0, 0);
    };
    // MENU > Players (Resume, Negotiations, Objectives, Laws, Your cards, the faction sheet / overview - on PC builds no Units,
    // Technology, Planets - then Players), drawn; the row of each seat is found from the turn order.
    auto players = [&](const std::string& name) {
        frame(Btn::Menu);
        for (int k = 0; k < (factable::available() ? 6 : 9); ++k) frame(Btn::Down);
        frame(Btn::A);
        for (int k = 0; k < 3; ++k) {
            frame();
            drawn();
        }
        savePpmV(c, outDir + "/" + name + ".ppm");
        std::printf("rivalreveal: picture %s (round %d)\n", name.c_str(), int(sp->game().round));
        const Game& g = sp->game();
        const std::vector<int> order = initiativeOrder(g);
        const int pitch = std::min(46, 360 / std::max(1, g.numPlayers));
        int brokerLine3 = -1, otherLine3 = -1, otherLine2 = -1;
        for (size_t i = 0; i < order.size(); ++i) {
            const int y = 72 + int(i) * pitch, x = 24 + (icons::available() ? 30 : 0);
            if (order[i] == 1) brokerLine3 = warmPixels(c, x, y + 28, 120, 12);
            else if (order[i] == 2) otherLine3 = warmPixels(c, x, y + 28, 120, 12), otherLine2 = warmPixels(c, x, y + 16, 120, 12);
        }
        frame(Btn::B);
        frame(Btn::B);
        return std::vector<int>{brokerLine3, otherLine3, otherLine2};
    };

    bool before = false, banner = false;
    std::vector<int> after;
    for (int guard = 0; guard < 400000 && !sp->over() && after.empty(); ++guard) {
        const Game& g = sp->game();
        if (g.archRevealed && !banner) {  // the banner shows (it waits for A when the game holds for it)
            banner = true;
            const int revealRound = g.round;
            // (the screen shows the events in order, after the engine: the reveal card comes up a little later)
            for (int k = 0; k < 20000 && cardShownOfGameScene(sc) != 10; ++k) {
                if (sp->holding()) frame(Btn::A);
                else frame();
                if (sp->humanToAnswer() && cardShownOfGameScene(sc) != 10) {  // (the person's turn may come first)
                    const Decision& d = sp->engine().decision();
                    Answer a = aiAnswer(sp->game(), d, rng);
                    std::string why;
                    sp->submit(a, &why, t);
                }
            }
            report("the reveal card comes up", cardShownOfGameScene(sc) == 10);
            for (int k = 0; k < 30; ++k) {  // (drawn each frame, as the game does)
                frame();
                drawn();
            }
            savePpmV(c, outDir + "/rival_reveal_banner.ppm");
            std::printf("rivalreveal: picture rival_reveal_banner (round %d)\n", revealRound);
            report("the reveal comes at the end of round 3", revealRound >= 3 && revealRound <= 4, "round " + std::to_string(revealRound));
            report("The Broker plays their own personality", archName(g, 1) == kArchetypes[broker->arch].name, archName(g, 1));
            continue;
        }
        if (sp->holding()) {
            frame(Btn::A);
            continue;
        }
        frame();
        if (!sp->humanToAnswer()) continue;
        if (!before && g.round == 2) {
            before = true;
            const std::vector<int> v = players("rival_players_before");
            report("before the reveal: no personality under The Broker's name", v[0] == 0, std::to_string(v[0]) + " warm pixels");
            continue;
        }
        if (banner) {
            after = players("rival_players_after");
            report("after the reveal: The Broker's personality under their name", after[0] > 20, std::to_string(after[0]) + " warm pixels");
            report("... a computer player without a rival: its personality in its second line, nothing in a third",
                   after[1] == 0 && after[2] > 20, std::to_string(after[2]) + " / " + std::to_string(after[1]));
            break;
        }
        const Decision& d = sp->engine().decision();
        Answer a = aiAnswer(g, d, rng);
        std::string why;
        if (!sp->submit(a, &why, t)) {
            Answer f;
            if (d.kind == DecisionKind::Pick)
                for (const Option& o : d.options)
                    if (o.enabled && int(f.picks.size()) < std::max(1, d.minPick)) f.picks.push_back(o.id);
            sp->submit(f, &why, t);
        }
    }
    report("the Players list was looked at before and after", before && !after.empty());
    std::printf("rivalreveal: %d wrong\n", bad);
    return bad;
}
