// (0.91.49, owner 2026-12-20: the Rules Reference in the game) TI4_UITEST_ONLY=rules:
//  1. the text: 104 topics (101 numbered, Complete Setup, Errata, FAQ), each with a title, an "In short" and its official text; the
//     related topics all lead somewhere; every lesson names a topic that exists; the question -> topic table;
//  2. search: the title first, then the text; nothing for nonsense;
//  3. the reader: the index (sections, A-Z), a topic, a related topic and back, previous / next, every topic drawn and scrolled to
//     its end, the search keyboard; pictures;
//  4. the title screen: the holo-codex in the bottom-left corner (640 x 480 and 1440 x 1080, pointed at), X opens the reader, B back;
//  5. in the game: R1 "Why?" on a lesson card opens its topic (the card stays), MENU > Rules Reference opens at the question's topic,
//     B goes back to the menu; MENU > Lessons, reading one again: R1 Why? too.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "app/app.h"
#include "app/rules_ref.h"
#include "core/input.h"
#include "core/settings.h"
#include "engine/decision.h"
#include "engine/rng.h"
#include "engine/state.h"
#include "game/session.h"
#include "game/tutorial.h"
#include "gfx/canvas.h"
#include "platform/platform.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
int tutorialStateOfGameScene(Scene* s, int what);  // scene_game.cpp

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
// the codex's colours in a box: pale page pixels and cyan hologram pixels
int codexPixels(const Canvas& c, int x0, int y0, int w, int h) {
    int n = 0;
    for (int y = std::max(0, y0); y < y0 + h && y < c.ph(); ++y)
        for (int x = std::max(0, x0); x < x0 + w && x < c.pw(); ++x) {
            const uint32_t v = c.pixels()[size_t(y) * size_t(c.pw()) + size_t(x)];
            const int r = int((v >> 16) & 255), g = int((v >> 8) & 255), b = int(v & 255);
            if ((r > 160 && g > 220 && b > 230) || (r < 120 && g > 190 && b > 230)) ++n;
        }
    return n;
}
}  // namespace

int rulesTest(const std::string& outDir) {
    using namespace rulesref;
    int bad = 0;
    auto report = [&](const std::string& what, bool ok, const std::string& detail = "") {
        std::printf("rules: %s%s%s: %s\n", what.c_str(), detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };

    // ---- 1. the text
    {
        report("174 topics in four books", topicCount() == 174, std::to_string(topicCount()));
        std::set<std::string> ids;
        int noShort = 0, noText = 0, badRel = 0, numbered = 0, lines = 0, notes = 0;
        for (int i = 0; i < topicCount(); ++i) {
            const RuleTopic& t = topic(i);
            ids.insert(t.id);
            if (!t.shortText || std::strlen(t.shortText) < 20) ++noShort;
            if (t.count <= 0) ++noText;
            numbered += t.id[0] >= '0' && t.id[0] <= '9' && std::strcmp(t.id, "0") != 0 ? 1 : 0;
            lines += t.count;
            notes += t.note ? 1 : 0;
            for (int k = 0; k < t.relCount; ++k) {
                const int r = related(t, k);
                if (r < 0 || r >= topicCount() || r == i) ++badRel;
            }
            if (t.group >= kGroups) ++badRel;
        }
        report("101 numbered topics, plus Complete Setup, Errata and FAQ", numbered == 101 && find("0") >= 0 && find("E") >= 0 && find("F") >= 0);
        // (0.91.51) the other books
        int te = 0, tf = 0, dsRules = 0, dsFactions = 0, clar = 0;
        for (int i = 0; i < topicCount(); ++i) {
            const RuleTopic& t = topic(i);
            te += t.group == 8 ? 1 : 0;
            tf += t.group == 9 ? 1 : 0;
            dsRules += t.group == 10 ? 1 : 0;
            dsFactions += t.group == 11 ? 1 : 0;
            for (int k = 0; k < t.count && t.group == 11; ++k)
                if (line(t.first + k).kind == 3 && std::string(line(t.first + k).text) == "Clarifications") ++clar;
        }
        report("Thunder's Edge: 23 topics", te == 23, std::to_string(te));
        report("Twilight's Fall: 12 topics", tf == 12, std::to_string(tf));
        report("Discordant Stars: its rulings and 34 factions", dsRules == 1 && dsFactions == 34, std::to_string(dsFactions));
        report("17 factions with their own clarifications", clar == 17, std::to_string(clar));
        report("each book has its books' number", bookOf(0) == 0 && bookOf(8) == 1 && bookOf(9) == 2 && bookOf(10) == 3 && bookOf(11) == 3);
        report("the gravity rift's newer ruling (Thunder's Edge)", topic(find("41")).update != nullptr &&
               std::string(topic(find("41")).update).find("once per ship") != std::string::npos);
        report("\"Thunder's Edge: The Fracture\"", label(find("TE7")) == "Thunder\xE2\x80\x99s Edge: The Fracture", label(find("TE7")));
        report("a Discordant Stars faction's In short (the faction guide)", find("DS2") >= 0 &&
               std::string(topic(find("DS2")).shortText).find("Shipwrights") != std::string::npos, topic(find("DS2")).title);
        report("every topic has its own number", int(ids.size()) == topicCount());
        report("every topic has an \"In short\"", noShort == 0, std::to_string(noShort) + " without");
        report("every topic has its official text", noText == 0, std::to_string(lines) + " lines");
        report("the related topics all lead to another topic", badRel == 0, std::to_string(badRel) + " wrong");
        report("a few \"In this game\" notes", notes >= 10, std::to_string(notes));
        report("58 is Movement", find("58") >= 0 && std::string(topic(find("58")).title) == "Movement");
        report("the lessons' line: \"Rules 58: Movement\"", label(find("58")) == "Rules 58: Movement", label(find("58")));
        report("Complete Setup's line has no number", label(find("0")) == "Rules: Complete Setup", label(find("0")));
        int missing = 0, rules = 0;
        for (int n = 1; n <= tutorial::kLessons; ++n)
            if (const char* r = tutorial::lessonRule(n)) {
                ++rules;
                if (find(r) < 0) ++missing;
            }
        report("every lesson's rule is a topic", missing == 0 && rules >= 20, std::to_string(rules) + " lessons with a rule");
        // the question -> topic table
        ti::Game g;
        ti::Decision d;
        auto ctx = [&](ti::Tag tag, int planet = -1, bool influence = false) {
            d.tag = tag;
            d.planet = planet;
            d.influence = influence;
            const int k = contextTopic(g, d);
            return k >= 0 ? std::string(topic(k).id) : std::string("-");
        };
        report("moving ships: 58", ctx(ti::Tag::Movement) == "58");
        report("landing: 49 Invasion", ctx(ti::Tag::LandForces) == "49");
        report("hits in space: 78; on a planet: 42", ctx(ti::Tag::AssignHits) == "78" && ctx(ti::Tag::AssignHits, 3) == "42");
        report("paying influence: 47; resources: 75", ctx(ti::Tag::Payment, -1, true) == "47" && ctx(ti::Tag::Payment) == "75");
        report("picking a strategy card: 84", ctx(ti::Tag::StrategyPick) == "84");
        report("voting: 8", ctx(ti::Tag::VoteOutcome) == "8");
        report("a question with no rule of its own: none", ctx(ti::Tag::Generic) == "-");
        d.ability = int(ti::Ab::Expedition);
        const std::string exp = ctx(ti::Tag::Generic);
        d.ability = int(ti::Ab::TfSplicePick);
        const std::string spl = ctx(ti::Tag::Generic);
        d.ability = 0;
        report("the expedition: TE5; a splice: TF4", exp == "TE5" && spl == "TF4", exp + " " + spl);
    }

    // ---- 2. search
    {
        const std::vector<int> a = search("gravity");
        report("\"gravity\": Gravity Rift first", !a.empty() && std::string(topic(a[0]).title) == "Gravity Rift",
               a.empty() ? "" : topic(a[0]).title);
        const std::vector<int> b = search("Trade goods");
        report("\"Trade goods\": Trade Goods first", !b.empty() && std::string(topic(b[0]).title) == "Trade Goods");
        const std::vector<int> c2 = search("custodians");
        report("\"custodians\": the token first, and more topics after it",
               c2.size() >= 3 && std::string(topic(c2[0]).title) == "Custodians Token", std::to_string(c2.size()) + " topics");
        report("\"58\": topic 58", !search("58").empty() && std::string(topic(search("58")[0]).id) == "58");
        report("nonsense finds nothing", search("qwxzy").empty());
        const std::vector<int> f = search("fracture");
        report("\"fracture\": The Fracture first (another book)", !f.empty() && std::string(topic(f[0]).id) == "TE7");
        const std::vector<int> g2 = search("encryption key");
        report("\"encryption key\": the Bentor's page", !g2.empty() && std::string(topic(g2[0]).id) == "DS3",
               g2.empty() ? "" : topic(g2[0]).title);
    }

    // ---- 3. the reader
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 3);
    settings.setInt("card_pause", 2);
    settings.setInt("turn_summary", 0);
    App app(*plat, settings);
    Canvas c(640, 480, 1.f);
    Input in;
    uint32_t t = 1000;
    {
        Reader r;
        auto press = [&](Btn b) {
            in.beginFrame();
            in.update(t);
            in.handle(b, true, t);
            const bool open = r.update(app, in, t);
            in.beginFrame();
            in.handle(b, false, t + 1);
            r.update(app, in, t + 1);
            t += 33;
            return open;
        };
        auto picture = [&](const char* name) {
            app.testFrame();
            c.clear(0);
            r.draw(c, t);
            savePpmR(c, outDir + "/" + name + ".ppm");
            std::printf("rules: picture %s\n", name);
        };
        report("it opens at the index", r.shownTopic() == -1);
        picture("rules_index");
        press(Btn::Right);  // Turns and phases
        press(Btn::Right);  // Map and movement
        picture("rules_index_map");
        // Movement's row in Map and movement (the section lists its topics by number)
        int row = 0;
        for (int i = 0; i < find("58"); ++i) row += topic(i).group == 1 ? 1 : 0;
        for (int k = 0; k < row; ++k) press(Btn::Down);
        press(Btn::A);
        const int opened = r.shownTopic();
        report("A reads the chosen topic (Movement, in Map and movement)", opened == find("58"));
        picture("rules_topic_58");
        press(Btn::Right);  // the second related topic
        const int link = related(topic(find("58")), 1);
        press(Btn::A);
        report("a related topic opens", link >= 0 && r.shownTopic() == link, link >= 0 ? topic(link).title : "");
        press(Btn::B);
        report("B goes back to the topic before", r.shownTopic() == find("58"));
        press(Btn::R1);
        const int next = r.shownTopic();
        report("R1: the next topic in its section", next >= 0 && next != find("58") && topic(next).group == topic(find("58")).group,
               next >= 0 ? topic(next).title : "");
        press(Btn::L1);
        report("L1: back to the one before", r.shownTopic() == find("58"));
        // every topic: drawn, and scrolled to its end
        int fine = 0;
        for (int i = 0; i < topicCount(); ++i) {
            Reader ri(i);
            app.testFrame();
            ri.draw(c, t);
            for (int k = 0; k < 120; ++k) {
                in.beginFrame();
                in.update(t);
                in.handle(Btn::Down, true, t);
                ri.update(app, in, t);
                in.beginFrame();
                in.handle(Btn::Down, false, t + 1);
                ri.update(app, in, t + 1);
                app.testFrame();
                ri.draw(c, t);
            }
            fine += ri.shownTopic() == i ? 1 : 0;
        }
        report("every topic draws and scrolls to its end", fine == topicCount(), std::to_string(fine));
        {
            Reader rf(find("F"));
            app.testFrame();
            c.clear(0);
            rf.draw(c, t);
            savePpmR(c, outDir + "/rules_topic_faq.ppm");
            Reader rs(find("0"));
            app.testFrame();
            c.clear(0);
            rs.draw(c, t);
            savePpmR(c, outDir + "/rules_topic_setup.ppm");
            Reader r81(find("81"));
            app.testFrame();
            c.clear(0);
            r81.draw(c, t);
            savePpmR(c, outDir + "/rules_topic_81.ppm");
            std::printf("rules: picture rules_topic_faq, rules_topic_setup, rules_topic_81\n");
        }
        press(Btn::Y);  // every topic: the index again
        report("Y: the index again", r.shownTopic() == -1);
        // (0.91.51) R1: the next book (Thunder's Edge), its topics; on to Discordant Stars' factions
        press(Btn::R1);
        picture("rules_book_te");
        press(Btn::A);
        report("R1, A: Thunder's Edge's first topic", r.shownTopic() == find("TE1"));
        press(Btn::B);
        press(Btn::R1);
        press(Btn::R1);
        press(Btn::Right);
        picture("rules_book_ds");
        press(Btn::A);
        report("Discordant Stars > Factions: the first faction", r.shownTopic() >= 0 && topic(r.shownTopic()).group == 11);
        picture("rules_topic_ds");
        press(Btn::B);
        press(Btn::L1);
        press(Btn::L1);
        press(Btn::L1);
        report("L1 three times: back to the Living Rules Reference", r.shownTopic() == -1);
        {
            Reader r41(find("41"));
            app.testFrame();
            c.clear(0);
            r41.draw(c, t);
            savePpmR(c, outDir + "/rules_topic_41.ppm");
            Reader rte(find("TE7"));
            app.testFrame();
            c.clear(0);
            rte.draw(c, t);
            savePpmR(c, outDir + "/rules_topic_te7.ppm");
            Reader rtf(find("TF2"));
            app.testFrame();
            c.clear(0);
            rtf.draw(c, t);
            savePpmR(c, outDir + "/rules_topic_tf2.ppm");
            std::printf("rules: picture rules_topic_41, rules_topic_te7, rules_topic_tf2\n");
        }
        // search: Y, type "nebula", START
        press(Btn::Y);
        report("Y on the index: the search keyboard", r.typing());
        in.beginFrame();
        in.update(t);
        for (const char* p = "nebula"; *p; ++p) in.type(*p);
        r.update(app, in, t);
        t += 33;
        app.testFrame();
        c.clear(0);
        r.draw(c, t);
        savePpmR(c, outDir + "/rules_search_keys.ppm");
        press(Btn::Start);
        report("the keyboard closes with START", !r.typing());
        picture("rules_search");
        press(Btn::A);
        report("the search's first result: Nebula", r.shownTopic() == find("59"), r.shownTopic() >= 0 ? topic(r.shownTopic()).title : "");
        press(Btn::B);
        report("B from a topic opened from the index: the index", r.shownTopic() == -1);
        report("B on the index closes it", !press(Btn::B));
        // opened straight at a topic (the game's way): B closes it
        Reader direct(find("49"));
        report("opened at a topic", direct.shownTopic() == find("49"));
        in.beginFrame();
        in.update(t);
        in.handle(Btn::B, true, t);
        report("... B closes it", !direct.update(app, in, t));
        in.beginFrame();
        in.handle(Btn::B, false, t + 1);
        t += 33;
    }

    // ---- 4. the title screen
    {
        app.push(makeTitleScene());
        Scene* title = app.top();
        auto frame = [&](Btn b = Btn::None) {
            in.beginFrame();
            in.update(t);
            if (b != Btn::None) in.handle(b, true, t);
            app.top()->update(app, in, t);
            if (b != Btn::None) {
                in.beginFrame();
                in.handle(b, false, t + 1);
                if (app.top()) app.top()->update(app, in, t + 1);
            }
            t += 33;
        };
        for (int k = 0; k < 30; ++k) frame();
        app.testFrame();
        title->draw(app, c, t);
        savePpmR(c, outDir + "/rules_title.ppm");
        const int lit = codexPixels(c, 8, 326, 96, 80);
        report("the holo-codex in the bottom-left corner", lit > 40, std::to_string(lit) + " pixels");
        report("... and nothing of it in the top-left", codexPixels(c, 8, 8, 96, 90) < lit / 3);
        in.mouseState().active = true;
        in.mouseState().x = 56.f;
        in.mouseState().y = 380.f;
        frame();
        app.testFrame();
        title->draw(app, c, t);
        savePpmR(c, outDir + "/rules_title_hover.ppm");
        in.mouseState().active = false;
        in.mouseState().x = in.mouseState().y = -1.f;
        {
            Canvas hd(640, 480, 2.25f);
            app.testFrame();
            title->draw(app, hd, t);
            savePpmR(hd, outDir + "/rules_title_hd.ppm");
            report("the codex at 1440 x 1080", codexPixels(hd, 18, 734, 216, 180) > 120);
        }
        std::printf("rules: picture rules_title, rules_title_hover, rules_title_hd\n");
        frame(Btn::X);
        report("X on the title screen opens the Rules Reference", app.top() != title);
        frame();
        app.testFrame();
        c.clear(0);
        app.top()->draw(app, c, t);
        savePpmR(c, outDir + "/rules_from_title.ppm");
        frame(Btn::B);
        report("B goes back to the title screen", app.top() == title);
        app.pop();
    }

    // ---- 5. in the game (the tutorial: its lessons)
    {
        settings.setInt(tutorial::kSeenKey, 0);
        settings.setInt(tutorial::kOffKey, 0);
        GameSession::savePath() = outDir + "/savegame.ti4";
        std::unique_ptr<GameSession> session(new GameSession());
        session->setSavePath(tutorial::savePath());
        if (!session->startNew(tutorial::setup())) {
            report("the tutorial game starts", false);
            return 1;
        }
        std::unique_ptr<Scene> scene = makeGameScene(std::move(session));
        Scene* sc = scene.get();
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
        auto drawn = [&](const char* name) {
            app.testFrame();
            sc->draw(app, c, t);
            if (app.testShowsSized() && &app.sizedCanvas() != &c && app.sizedCanvas().pw() == c.pw() && app.sizedCanvas().ph() == c.ph())
                c.pxCopy(app.sizedCanvas(), 0, 0);
            savePpmR(c, outDir + "/" + name + ".ppm");
            std::printf("rules: picture %s\n", name);
        };
        for (int k = 0; k < 10 && tutorialStateOfGameScene(sc, 0) == 0; ++k) frame();
        report("the first lesson's card", tutorialStateOfGameScene(sc, 0) == 1);
        drawn("rules_lesson_card");
        frame(Btn::R1);
        report("R1 Why?: its topic (98 Victory Points)", tutorialStateOfGameScene(sc, 10) == 2 + find("98"),
               std::to_string(tutorialStateOfGameScene(sc, 10) - 2));
        drawn("rules_lesson_why");
        frame(Btn::B);
        report("B closes it - the lesson card is still there", tutorialStateOfGameScene(sc, 10) == 0 && tutorialStateOfGameScene(sc, 0) == 1);
        frame(Btn::A);
        report("A: the card goes", tutorialStateOfGameScene(sc, 0) == 0);
        // the next lessons (the secret objective ...) - let them come and go
        for (int k = 0; k < 30; ++k) frame(tutorialStateOfGameScene(sc, 0) > 0 ? Btn::A : Btn::None);
        frame(Btn::Menu);
        report("MENU opens the game menu", tutorialStateOfGameScene(sc, 11) == 1);
        for (int k = 0; k < 30 && tutorialStateOfGameScene(sc, 12) != 22; ++k) frame(Btn::Down);
        report("the menu has Rules Reference", tutorialStateOfGameScene(sc, 12) == 22);
        drawn("rules_game_menu");
        frame(Btn::A);
        const int at = tutorialStateOfGameScene(sc, 10);
        report("A opens it", at >= 1, at >= 2 ? topic(at - 2).title : at == 1 ? "the index" : "");
        drawn("rules_in_game");
        frame(Btn::B);
        if (tutorialStateOfGameScene(sc, 10) == 1) frame(Btn::B);  // (from a topic opened at the question: B closed it; the index: once more)
        report("B goes back to the game menu", tutorialStateOfGameScene(sc, 10) == 0 && tutorialStateOfGameScene(sc, 11) == 1);
        frame(Btn::B);
    }
    std::printf("rules: %d wrong\n", bad);
    return bad;
}
