// Mobius's cards (0.89.93; TI4_UITEST_ONLY=artcards): every public objective and relic has its picture, and its words fit where the
// game shows it - owner 2026-11-28 23:16: "My concern is if the current font can allow all the text for the more wordier relics".
// Sizes: the reveal (objectives 235 wide, relics 256 - the same on every screen: the game is 480 units tall), Your cards' opened
// relic (258), the play-area window's card (title only, 160). Pictures: every card at the reveal size (artcards_*), at the PC's
// 2.25 scale (artcards_hd_*), a reveal in steps (artcards_reveal_*), the small spots (artcards_small).
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ai/ai.h"
#include "core/input.h"
#include "engine/data.h"
#include "engine/engine.h"
#include "gfx/canvas.h"
#include "gfx/image_cache.h"
#include "gfx/font.h"
#include "ui/art_card.h"
#include "ui/faction_table.h"
#include "ui/info_screens.h"
#include "ui/map_view.h"
#include "ui/play_area.h"
#include "ui/theme.h"
#include "ui/widgets.h"

using namespace ti;

namespace {
void savePpm(const Canvas& c, const std::string& path) {
    imgcache::nextFrame();  // (0.91.x: what was drawn for the last picture may go from the caches now)
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", c.pw(), c.ph());
    for (int i = 0; i < c.pw() * c.ph(); ++i) {
        const uint32_t p = c.pixels()[i];
        const unsigned char v[3] = {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p)};
        std::fwrite(v, 1, 3, f);
    }
    std::fclose(f);
}
void backFn(Canvas& c, Rect r, int alpha, void* ctx) { artcard::back(c, *static_cast<int*>(ctx), r, alpha); }
}  // namespace

int artCardCheck(const std::string& outDir) {
    using artcard::Kind;
    int missing = 0, wrong = 0, cards = 0;
    std::string why;
    Canvas c1(640, 480, 1.f), c2(640, 480, 2.25f);
    for (int o = 0; o < kObjectiveCount; ++o) {
        if (kObjectives[o].kind != 1 && kObjectives[o].kind != 2) continue;
        if (!objectiveImplemented(o)) continue;
        if (kObjectives[o].source != Source::Base && kObjectives[o].source != Source::PoK) continue;
        ++cards;
        if (!artcard::has(Kind::Objective, o)) {
            ++missing, why += std::string(" no picture: ") + kObjectives[o].key;
            continue;
        }
        for (Canvas* c : {&c1, &c2})
            if (!artcard::textFits(*c, Kind::Objective, o, 235)) ++wrong, why += std::string(" reveal: ") + kObjectives[o].key;
    }
    for (int r = 0; r < kRelicCount; ++r) {
        ++cards;
        if (!artcard::has(Kind::Relic, r)) {
            ++missing, why += std::string(" no picture: ") + kRelics[r].key;
            continue;
        }
        for (Canvas* c : {&c1, &c2}) {
            if (!artcard::textFits(*c, Kind::Relic, r, 256)) ++wrong, why += std::string(" reveal: ") + kRelics[r].key;
            if (!artcard::textFits(*c, Kind::Relic, r, 254)) ++wrong, why += std::string(" Your cards: ") + kRelics[r].key;
            if (!artcard::textFits(*c, Kind::Relic, r, 160, 1)) ++wrong, why += std::string(" play-area window title: ") + kRelics[r].key;
        }
    }
    std::printf("art cards: %d cards, %d without a picture, %d sizes where the words don't fit%s\n", cards, missing, wrong, why.c_str());
    // the pictures: every card at the reveal size, 8 to a sheet (Miyoo scale, then one HD sheet each)
    auto sheet = [&](Kind k, const std::vector<int>& ids, const char* name, float scale) {
        const int cw = k == Kind::Objective ? 235 : 256, ch = 356;
        for (size_t s = 0; s < ids.size(); s += 8) {
            const int n = int(std::min<size_t>(8, ids.size() - s));
            Canvas c((cw + 8) * 4 + 8, (ch + 8) * ((n + 3) / 4) + 8, scale);
            c.fillRect(0, 0, c.width(), c.height(), rgb(10, 10, 18));
            for (int i = 0; i < n; ++i)
                artcard::draw(c, k, ids[s + size_t(i)], Rect{8 + (i % 4) * (cw + 8), 8 + (i / 4) * (ch + 8), cw, ch}, 0, 255, 2);
            char buf[128];
            std::snprintf(buf, sizeof buf, "/%s_%02d.ppm", name, int(s / 8));
            savePpm(c, outDir + buf);
            if (scale > 1.f) break;  // (one HD sheet is enough to look at)
        }
    };
    std::vector<int> objs, rels;
    for (int o = 0; o < kObjectiveCount; ++o)
        if ((kObjectives[o].kind == 1 || kObjectives[o].kind == 2) && artcard::has(Kind::Objective, o)) objs.push_back(o);
    for (int r = 0; r < kRelicCount; ++r)
        if (artcard::has(Kind::Relic, r)) rels.push_back(r);
    if (!std::getenv("TI4_ARTCARD_NOSHEETS")) {
        sheet(Kind::Objective, objs, "artcards_obj", 1.f);
        sheet(Kind::Relic, rels, "artcards_relic", 1.f);
        sheet(Kind::Objective, objs, "artcards_hd_obj", 2.25f);
        // the longest relic texts at HD
        std::vector<int> wordy;
        for (const char* k : {"stellarconverter", "thesilverflame", "bookoflatvinia", "neuraloop", "shard", "circletofthevoid", "emphidia",
                              "quantumcore"})
            if (const int r = findRelic(k); r >= 0) wordy.push_back(r);
        sheet(Kind::Relic, wordy, "artcards_hd_relic_wordy", 2.25f);
        sheet(Kind::Relic, wordy, "artcards_relic_wordy", 1.f);
        // a reveal in steps
        if (!objs.empty()) {
            int stage = kObjectives[objs[0]].kind;
            Canvas c(6 * 243 + 8, 372, 1.f);
            c.fillRect(0, 0, c.width(), c.height(), rgb(10, 10, 18));
            const int ages[6] = {120, 450, 760, 900, 1100, 1500};
            for (int i = 0; i < 6; ++i)
                artcard::reveal(c, Kind::Objective, objs[0], Rect{8 + i * 243, 8, 235, 356}, ages[i], uint32_t(ages[i]), &backFn, &stage);
            savePpm(c, outDir + "/artcards_reveal.ppm");
        }
        // small spots: play-area cells (16 x 20, 30 x 39, 46 x 60), a faction-table chip (40 x 54)
        {
            Canvas c(420, 90, 1.f);
            c.fillRect(0, 0, c.width(), c.height(), rgb(10, 10, 18));
            int x = 8;
            for (const int sz : {16, 30, 46, 64}) {
                for (int i = 0; i < 3 && i < int(rels.size()); ++i) {
                    artcard::picture(c, Kind::Relic, rels[size_t(i * 7)], Rect{x, 8, sz, sz * 13 / 10}, 0, 255, i == 2);
                    x += sz + 6;
                }
            }
            savePpm(c, outDir + "/artcards_small.ppm");
        }
    }
    // the relics where the game shows them: a game to round 2 with player 1 holding four relics (one exhausted) - Your cards (the list,
    // a card opened), the play-area window, the map's play-area cell, the PC faction table's play area
    if (!std::getenv("TI4_ARTCARD_NOSHEETS")) {
        const float sc = std::getenv("TI4_SCALE") ? float(std::atof(std::getenv("TI4_SCALE"))) : 1.f;
        Canvas::screenScale() = sc > 1.f ? sc : 1.f;
        Engine e;
        Setup su;
        su.players = 6;
        su.human = -1;
        su.seed = 777u;
        su.modules = kModCodex | kModUncharted | kModThundersEdge;
        e.start(su);
        Rng rng(3);
        for (int steps = 0; e.waiting() && steps < 60000; ++steps) {
            const Game& g = e.game();
            if (g.round >= 2 && g.phase == Phase::Action) break;
            if (!e.answer(aiAnswer(g, e.decision(), rng))) break;
        }
        Game g = e.game();
        Player& pl = g.players[1];
        for (const char* k : {"stellarconverter", "thalnos", "eye_of_vogul", "thesilverflame"})
            if (const int r = findRelic(k); r >= 0) pl.relics.push_back(int16_t(r));
        pl.exhaustedRelics.push_back(int16_t(findRelic("thalnos")));
        auto shot = [&](InfoScreen& s, const char* name, std::initializer_list<Btn> presses) {
            Input in;
            for (Btn b : presses) {
                in.beginFrame();
                in.handle(b, true, 100);
                s.update(in);
                in.beginFrame();
                in.handle(b, false, 150);
            }
            Canvas c(640, 480, Canvas::screenScale());
            drawSpaceBackground(c, false);
            s.draw(c, 500);
            savePpm(c, outDir + "/" + name + ".ppm");
        };
        shot(*makeHandScreen(g, 1), "artcards_yourcards", {Btn::R1, Btn::R1});
        shot(*makeHandScreen(g, 1), "artcards_yourcards_open", {Btn::R1, Btn::R1, Btn::A});
        shot(*makePlayAreaScreen(g, 1, 1), "artcards_playarea_window", {});
        if (factable::available()) shot(*factable::make(g, 1, 1, factable::kZPlay, true), "artcards_table_play", {});
        {
            Canvas big(640, 480, Canvas::screenScale());
            big.clear(rgb(6, 8, 16));
            MapView map;
            map.setViewport(Rect{0, 0, 640, 480});
            map.setInfoTiles(true);
            map.setViewer(1);
            map.setZoom(3);
            map.setCursor(g, MapView::kInfoBase + 1);
            for (int f = 0; f < 4; ++f) map.draw(big, g, 5000 + uint32_t(f) * 150);
            savePpm(big, outDir + "/artcards_map_cell.ppm");
        }
    }
    return missing == 0 && wrong == 0 ? 1 : 0;
}
