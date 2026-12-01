// Twilight's Fall card drafts (owner 2026-11-26 16:03: "draw the genome, the ability, paradigm, edicts, etc, card designs exactly
// how they look so when a player draws the card ingame, you see the card type icon, then it changes to show the card text ... Send
// me a draft of those designs and the animations"). TI4_UITEST_ONLY=tfcards writes:
//   tf_backs.ppm / tf_faces.ppm   every deck's back / a sample face, side by side
//   tf_pair_<kind>.ppm            one deck's back and face, large
//   tf_reveal_<kind>_NNN.ppm      the draw animation (every 40 ms, on a dimmed screen) - TI4_TFCARD_ANIM=0 skips them
// (owner 2026-11-26 16:49) the base game's decks in the same style: base_backs.ppm / base_faces.ppm, base_pair_<kind>,
// base_reveal_<kind>_NNN (the cards' own words from the game's data).
// Nothing here is part of the game yet (ui/tf_cards.* is used only by this file so far).
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "engine/data.h"
#include "gfx/canvas.h"
#include "gfx/image_cache.h"
#include "gfx/font.h"
#include "ui/cards.h"
#include "ui/codec.h"
#include "ui/portraits.h"
#include "ui/deal_ui.h"
#include "ui/info_screens.h"
#include "ui/tf_cards.h"

using namespace ti;

namespace {
float testScale() {
    const char* e = std::getenv("TI4_SCALE");
    const float v = e ? float(std::atof(e)) : 1.f;
    Canvas::screenScale() = v > 1.f ? v : 1.f;
    return v > 1.f ? v : 1.f;
}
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

using tfcards::Kind;
const char* kKey[14] = {"ability", "upgrade", "genome", "paradigm", "edict", "action", "actioncard", "relic",
                        "cultural", "hazardous", "industrial", "frontier", "agenda", "secret"};
std::string str(const char* s) { return s ? s : ""; }

// the sample faces: the printed cards' exact wording (owner 2026-11-21 11:29)
tfcards::Face sample(Kind k) {
    tfcards::Face f;
    switch (k) {
        case Kind::Ability:
            f.title = "Star Forge";
            f.text = "ACTION: Spend 1 token from your strategy pool to place either 2 fighters or 1 destroyer from your "
                     "reinforcements in a system that contains 1 or more of your ships.";
            f.origin = findFaction("muaat");
            f.techColour = 3;
            break;
        case Kind::UnitUpgrade:
            f.title = "Echo of Ascension";
            f.sub = "Precursor Flagship";
            f.text = "Keep this card in your play area and adjust the printed values of your flagship by the indicated amounts.";
            f.origin = findFaction("nomad");
            f.stats[0] = "-1 +1d";
            f.stats[1] = "+1";
            f.stats[2] = "+2";
            break;
        case Kind::Genome:
            f.title = "Pacific Genome";
            f.sub = "Abundance";
            f.text = "ACTION: Exhaust this card and choose any player's non-fighter ship; that player may replace that ship with one "
                     "from their reinforcements that costs up to 2 more than the replaced ship.";
            f.origin = findFaction("arborec");
            break;
        case Kind::Paradigm:
            f.title = "Sins of the Father";
            f.sub = "Winnu Paradigm";
            f.text = "ACTION: Perform the primary ability of any strategy card. Then, choose any number of other players. Those "
                     "players may perform the secondary ability of that strategy card. Then, purge this card.";
            f.origin = findFaction("winnu");
            break;
        case Kind::Edict:
            f.title = "Bless";
            f.text = "Gain each of the following, then each other player chooses 1 of the following to gain:\n* 1 command token\n"
                     "* 2 action cards\n* 3 trade goods";
            break;
        case Kind::ActionCard: {
            const int c = findActionCard("sabo");
            f.title = kActionCards[c].name;
            f.text = "**" + str(actionCardWhen(c)) + ":** " + str(actionCardText(c));
            break;
        }
        case Kind::Relic: {
            const int r = findRelic("shard");
            f.title = kRelics[r].name;
            f.text = relicText(r);
            break;
        }
        case Kind::Cultural:
        case Kind::Hazardous:
        case Kind::Industrial:
        case Kind::Frontier: {
            static const char* keys[4] = {"frln", "ls", "biotic", "dv"};
            const int e = findExploreCard(keys[int(k) - int(Kind::Cultural)]);
            f.title = kExploreCards[e].name;
            f.text = exploreText(e);
            if (f.text.rfind("ATTACH: ", 0) == 0) f.text = f.text.substr(8), f.foot = "Attach";
            if (kExploreCards[e].kind == ExploreKind::Fragment) f.foot = "Relic fragment";
            break;
        }
        case Kind::Agenda: {
            const int a = findAgenda("mutiny");
            f.title = kAgendas[a].name;
            f.sub = kAgendas[a].law ? "Law" : "Directive";
            f.text = "**For:** " + str(agendaText(a, false)) + "\n**Against:** " + str(agendaText(a, true));
            break;
        }
        case Kind::Secret: {
            const int o = findObjective("dtgs");
            f.title = kObjectives[o].name;
            static const char* phase[3] = {"Status phase", "Action phase", "Agenda phase"};
            f.sub = phase[int(kObjectives[o].phase) % 3];
            f.text = objectiveSummary(o);
            f.foot = std::to_string(kObjectives[o].points) + (kObjectives[o].points == 1 ? " victory point" : " victory points");
            break;
        }
        default:
            f.title = "Transpose";
            f.text = "ACTION: Give 1 of your abilities to 1 of your neighbors, then take one of their abilities.";
            break;
    }
    return f;
}
Rect cardRect(Kind k, int cx, int cy, int big) {  // big = the longer side
    const int s = big, t = int(float(big) * 0.714f);
    return tfcards::landscape(k) ? Rect{cx - s / 2, cy - t / 2, s, t} : Rect{cx - t / 2, cy - s / 2, t, s};
}
void backdrop(Canvas& c) {
    c.verticalGradient(0, 0, 640, 480, rgb(14, 12, 24), rgb(4, 4, 8));
    uint32_t s = 12345u;
    for (int i = 0; i < 260; ++i) {
        s = s * 1664525u + 1013904223u;
        const int x = int((s >> 8) % 640u);
        s = s * 1664525u + 1013904223u;
        const int y = int((s >> 8) % 480u);
        c.fillRect(x, y, 1, 1, rgb(200, 200, 230), 40 + int((s >> 4) % 120u));
    }
}
void label(Canvas& c, Kind k, Rect r) {
    const std::string s = tfcards::kindName(k);
    drawText(c, FONT_SMB, r.x + (r.w - textWidth(FONT_SMB, s)) / 2, r.y + r.h + 4, s, rgb(225, 225, 235));
}
// the sheet: 4 splice decks in a 2 x 2 block on the left, the edict and action decks on the right
void sheet(const std::string& dir, bool faces, float sc) {
    Canvas c(640, 480, sc);
    backdrop(c);
    const std::string head = faces ? "TWILIGHT'S FALL - CARD FACES (samples)" : "TWILIGHT'S FALL - CARD BACKS";
    drawText(c, FONT_MDB, 16, 10, head, rgb(240, 220, 140));
    for (int i = 0; i < 6; ++i) {
        const Kind k = Kind(i);
        Rect r;
        if (i < 4) r = cardRect(k, 118 + (i % 2) * 222, 112 + (i / 2) * 176, 206);
        else r = cardRect(k, 520 + 0 * (i - 4), 132 + (i - 4) * 0, 0);
        if (i == 4) r = Rect{458, 44, 124, 174};
        if (i == 5) r = Rect{458, 254, 124, 174};
        if (faces) tfcards::face(c, k, sample(k), r, 1000);
        else tfcards::back(c, k, r, 1000);
        label(c, k, r);
    }
    savePpm(c, dir + (faces ? "/tf_faces.ppm" : "/tf_backs.ppm"));
}
// the strategy cards (owner 2026-11-26 17:26): the eight Twilight's Fall cards and, in the same style, the base game's
// a base card's primary as bullets: split at its sentences, but "That ...", "Those ..." and "Place each ..." stay with the one before
std::vector<std::string> bulletsOf(const std::string& t) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a < t.size()) {
        size_t e = t.find(". ", a);
        std::string sent = t.substr(a, e == std::string::npos ? std::string::npos : e + 1 - a);
        a = e == std::string::npos ? t.size() : e + 2;
        if (!out.empty() && (sent.rfind("That ", 0) == 0 || sent.rfind("Those ", 0) == 0 || sent.rfind("Place each", 0) == 0))
            out.back() += " " + sent;
        else out.push_back(sent);
    }
    for (std::string& b : out) {  // the unit abilities' names in bold, as printed
        const size_t k = b.find("PRODUCTION");
        if (k != std::string::npos) b.replace(k, 10, "**PRODUCTION**");
    }
    return out;
}
tfcards::StrategyFace baseStrategy(int i) {
    tfcards::StrategyFace f;
    f.name = strategyName(i);
    f.number = i + 1;
    f.colour = strategyCardColor(i);
    f.primary = bulletsOf(strategyPrimary(i));
    f.secondary = bulletsOf(strategySecondary(i));
    f.tf = false;
    if (i == 2) f.mark[0] = int(Kind::Agenda), f.mark[1] = int(Kind::ActionCard);
    if (i == 7) f.mark[1] = int(Kind::Secret);
    return f;
}
void strategySheets(const std::string& dir, float sc) {
    for (int set = 0; set < 2; ++set) {
        Canvas c(640, 480, sc);
        backdrop(c);
        drawText(c, FONT_MDB, 16, 10, set ? "BASE GAME - STRATEGY CARDS (same style)" : "TWILIGHT'S FALL - STRATEGY CARDS", rgb(240, 220, 140));
        for (int i = 0; i < 8; ++i) {
            const Rect r{18 + (i % 4) * 156, 40 + (i / 4) * 218, 148, 185};
            tfcards::strategyCard(c, set ? baseStrategy(i) : tfcards::tfStrategy(i), r);
        }
        savePpm(c, dir + (set ? "/strat_base.ppm" : "/strat_tf.ppm"));
    }
    for (int k = 0; k < 2; ++k) {  // two of each, large
        Canvas c(640, 480, sc);
        backdrop(c);
        for (int j = 0; j < 2; ++j) {
            const int i = k ? (j ? 7 : 2) : (j ? 6 : 2);
            tfcards::strategyCard(c, k ? baseStrategy(i) : tfcards::tfStrategy(i), Rect{24 + j * 312, 50, 300, 375});
        }
        savePpm(c, dir + (k ? "/strat_base_large.ppm" : "/strat_tf_large.ppm"));
    }
}
// (owner 2026-11-26 19:00) the small strategy cards (the right panel's banner when a player uses one, the web's mini cards) and the
// tyrant token: strat_mini.ppm (both sets at the banner's shape), strat_mini_panel.ppm (the banner as it is now and as drafted, the
// tiny sizes, the tyrant token beside the speaker token)
void miniSheets(const std::string& dir, float sc) {
    {
        Canvas c(640, 480, sc);
        backdrop(c);
        drawText(c, FONT_MDB, 16, 8, "SMALL STRATEGY CARDS - DRAFT", rgb(240, 220, 140));
        for (int set = 0; set < 2; ++set) {
            const int y0 = 34 + set * 222;
            drawText(c, FONT_SMB, 18, y0, set ? "Base game (same style)" : "Twilight's Fall", rgb(200, 200, 215));
            for (int i = 0; i < 8; ++i) {
                const Rect r{18 + (i % 4) * 152, y0 + 18 + (i / 4) * 100, 144, 89};
                tfcards::strategyMini(c, set ? baseStrategy(i) : tfcards::tfStrategy(i), r);
            }
        }
        savePpm(c, dir + "/strat_mini.ppm");
    }
    {
        Canvas c(640, 480, sc);
        backdrop(c);
        drawText(c, FONT_MDB, 16, 8, "THE RIGHT PANEL'S BANNER - NOW / DRAFT", rgb(240, 220, 140));
        auto strip = [&](int x, int y, const std::string& t) {
            c.fillRoundRect(x, y, 204, 18, 6, rgb(6, 8, 16), 230);
            drawTextAligned(c, FONT_SM, x, y + 1, 204, Align::Center, t, rgb(120, 200, 255));
        };
        // now: the game's card (base Warfare); the draft: base Warfare and Twilight's Fall Tyrannus
        int x = 16;
        for (int k = 0; k < 3; ++k) {
            const int y = 36;
            c.fillRoundRect(x - 3, y - 3, 210, 148, 12, rgb(0, 0, 0), 150);
            if (k == 0) cards::strategy(c, 5, x + 2, y + 2, 200);
            else tfcards::strategyMini(c, k == 1 ? baseStrategy(5) : tfcards::tfStrategy(2), Rect{x + 2, y + 2, 200, 124});
            strip(x, y + 126, k == 2 ? "The Ruby Monarch takes it" : "Sol takes it");
            drawText(c, FONT_XS, x, y + 150, k == 0 ? "now" : k == 1 ? "draft (base)" : "draft (Twilight's Fall)", rgb(170, 170, 185));
            x += 210;
        }
        // the tiny sizes: the negotiation web (46) and the faction sheet's header (30)
        drawText(c, FONT_SMB, 16, 212, "Mini cards: the web (46) and the faction sheet (30)", rgb(200, 200, 215));
        for (int set = 0; set < 2; ++set)
            for (int i = 0; i < 8; ++i) {
                const auto f = set ? baseStrategy(i) : tfcards::tfStrategy(i);
                tfcards::strategyMini(c, f, Rect{16 + i * 52, 234 + set * 40, 46, 29});
                tfcards::strategyMini(c, f, Rect{450 + (i % 4) * 34, 234 + set * 40 + (i / 4) * 20, 30, 19});
            }
        // the tyrant token beside the speaker token
        drawText(c, FONT_SMB, 16, 330, "The tyrant token (beside the speaker token)", rgb(200, 200, 215));
        drawSpeakerToken(c, 80.f, 366.f, 120.f, 255, 400);
        drawTyrantToken(c, 230.f, 352.f, 150.f, 255, 400);
        drawSpeakerToken(c, 360.f, 362.f, 64.f, 255, 400);
        drawTyrantToken(c, 360.f, 388.f, 56.f, 255, 400);
        drawTyrantToken(c, 450.f, 372.f, 22.f, 255, 400);
        drawText(c, FONT_XS, 470, 372, "Il Na Viroset", rgb(200, 120, 255));
        drawText(c, FONT_XS, 340, 430, "on the web", rgb(170, 170, 185));
        drawText(c, FONT_XS, 430, 392, "in the player lists", rgb(170, 170, 185));
        savePpm(c, dir + "/strat_mini_panel.ppm");
    }
}
// (owner 2026-11-26 22:59: keep the banner's shape - "it helps differentiate strategy actions from standard actions" - with the draft's
// colour scheme for Twilight's Fall) strat_banner.ppm: the base cards as they are, the Twilight's Fall ones in the same shape
void bannerSheet(const std::string& dir, float sc) {
    Canvas c(640, 480, sc);
    backdrop(c);
    drawText(c, FONT_MDB, 16, 8, "STRATEGY CARD BANNER - SAME SHAPE, TWILIGHT'S FALL COLOURS", rgb(240, 220, 140));
    auto strip = [&](int x, int y, const std::string& t) {
        c.fillRoundRect(x, y, 204, 18, 6, rgb(6, 8, 16), 230);
        drawTextAligned(c, FONT_SM, x, y + 1, 204, Align::Center, t, rgb(120, 200, 255));
    };
    for (int set = 0; set < 2; ++set) {
        setStrategyTexts(false, false, set == 1);
        const int x = 16 + set * 312, y = 34;
        drawText(c, FONT_SMB, x, y, set ? "Twilight's Fall (new)" : "Base game (as now)", rgb(200, 200, 215));
        const int card = set ? 2 : 5;
        c.fillRoundRect(x - 3, y + 17, 210, 148, 12, rgb(0, 0, 0), 150);
        cards::strategy(c, card, x + 2, y + 22, 200);
        strip(x, y + 146, set ? "The Ruby Monarch takes it" : "Sol takes it");
        for (int i = 0; i < 8; ++i) {
            cards::strategy(c, i, x + (i % 4) * 74, y + 178 + (i / 4) * 52, 70);
            cards::strategy(c, i, x + (i % 4) * 50, y + 290 + (i / 4) * 34, 46);
        }
        for (int i = 0; i < 8; ++i) cards::strategy(c, i, x + i * 34, y + 368, 30);
    }
    setStrategyTexts(false, false, false);
    drawText(c, FONT_XS, 16, 456, "The banner (200), the strategy pick list (70), the negotiation web (46), the faction sheet (30).", rgb(170, 170, 185));
    savePpm(c, dir + "/strat_banner.ppm");
}
// the base game's eight decks: 4 x 2 portrait cards
void baseSheet(const std::string& dir, bool faces, float sc) {
    Canvas c(640, 480, sc);
    backdrop(c);
    drawText(c, FONT_MDB, 16, 10, faces ? "BASE GAME - CARD FACES (samples)" : "BASE GAME - CARD BACKS", rgb(240, 220, 140));
    for (int i = 0; i < 8; ++i) {
        const Kind k = Kind(int(Kind::ActionCard) + i);
        const Rect r{24 + (i % 4) * 152, 42 + (i / 4) * 214, 136, 190};
        if (faces) tfcards::face(c, k, sample(k), r, 1000);
        else tfcards::back(c, k, r, 1000);
        label(c, k, r);
    }
    savePpm(c, dir + (faces ? "/base_faces.ppm" : "/base_backs.ppm"));
}
void pair(const std::string& dir, Kind k, float sc) {
    Canvas c(640, 480, sc);
    backdrop(c);
    const bool land = tfcards::landscape(k);
    const Rect a = land ? cardRect(k, 166, 240, 300) : cardRect(k, 210, 236, 330);
    const Rect b = land ? cardRect(k, 474, 240, 300) : cardRect(k, 430, 236, 330);
    tfcards::back(c, k, a, 1000);
    tfcards::face(c, k, sample(k), b, 1000);
    drawText(c, FONT_MDB, 16, 10, std::string(tfcards::kindName(k)) + " - back and face", rgb(240, 220, 140));
    savePpm(c, dir + (tfcards::baseGame(k) ? "/base_pair_" : "/tf_pair_") + kKey[int(k)] + ".ppm");
}
// as in the game: the map dims, the back comes in, its icon flares, it turns over, the face stays (then A: Continue)
int reveal(const std::string& dir, Kind k, float sc) {
    int n = 0;
    const bool land = tfcards::landscape(k);
    const Rect r = land ? cardRect(k, 320, 236, 360) : cardRect(k, 320, 236, 340);
    for (int t = 0; t <= tfcards::kRevealMs + 900; t += 40) {
        Canvas c(640, 480, sc);
        backdrop(c);
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), std::min(110, t * 110 / 200));
        tfcards::reveal(c, k, sample(k), r, t, uint32_t(5000 + t));
        if (t > tfcards::kRevealMs + 150) {
            const int a = std::min(255, (t - tfcards::kRevealMs - 150) * 255 / 250);
            const int bw = 140, bx = (640 - bw) / 2, by = 444;
            c.fillRoundRect(bx, by, bw, 24, 8, rgb(40, 34, 60), a);
            c.frameRoundRect(bx, by, bw, 24, 8, rgb(150, 130, 210), 1, a);
            const int kw = 18, tw = textWidth(FONT_SMB, "Continue"), x0 = bx + (bw - (kw + 6 + tw)) / 2;
            c.fillRoundRect(x0, by + 3, kw, 18, 9, rgb(235, 235, 245), a);
            drawText(c, FONT_SMB, x0 + 5, by + 4, "A", rgb(20, 20, 30), a);
            drawText(c, FONT_SMB, x0 + kw + 6, by + 4, "Continue", rgb(235, 235, 245), a);
        }
        char name[64];
        std::snprintf(name, sizeof name, "/%s_reveal_%s_%03d.ppm", tfcards::baseGame(k) ? "base" : "tf", kKey[int(k)], n++);
        savePpm(c, dir + name);
    }
    return n;
}
}  // namespace

int tfCardDrafts(const std::string& outDir) {
    const float sc = testScale();
    // TI4_TFCARD_SET=tf | base | strategy (all when unset)
    const char* set = std::getenv("TI4_TFCARD_SET");
    const std::string only = set ? set : "";
    const bool tf = only.empty() || only == "tf", base = only.empty() || only == "base";
    if (only == "kingheads") {  // (0.90.01) the eight Mahact kings' negotiation heads, as the codec shows them
        Canvas c(640, 480, sc);
        codec::backdrop(c, 2000, false, 0, 480);
        for (int i = 0; i < 8; ++i) {
            const int f = 70 + i;
            const Rect r{16 + (i % 4) * 156, 20 + (i / 4) * 230, 140, 140};
            codec::window(c, f, r, rgb(110, 240, 210), 2000 + uint32_t(i) * 300, 5000, 255, i * 400);
            codec::plate(c, f, Rect{r.x, r.y + r.h + 8, r.w, 30}, kFactions[f].name, portraits::has(f) ? "head" : "NO HEAD",
                         rgb(110, 240, 210));
        }
        savePpm(c, outDir + "/king_heads.ppm");
        return 1;
    }
    if (only == "ingamestrat") {  // (0.90.01) the in-game Twilight's Fall strategy cards (cards::strategy) at the sizes the game uses
        setStrategyTexts(false, false, true);
        Canvas c(640, 480, sc);
        backdrop(c);
        const int ws[4] = {60, 120, 200, 300};
        int y = 8;
        for (int i = 0; i < 4; ++i) {
            int x = 8;
            for (int k = 0; k < (i == 3 ? 2 : i == 2 ? 3 : 4); ++k) {
                cards::strategy(c, (i * 3 + k) % 8, x, y, ws[i], 255);
                x += ws[i] + 10;
            }
            y += cards::strategyHeight(ws[i]) + 10;
        }
        savePpm(c, outDir + "/strat_ingame.ppm");
        setStrategyTexts(false, false, false);
        return 1;
    }
    if (only == "upgrades") {  // (0.90.1) all 31 unit upgrade cards, 8 to a sheet - their unit abilities printed above the text
        for (int s = 0; s * 8 < kTfUpgradeCount; ++s) {
            Canvas c(640, 480, sc);
            backdrop(c);
            for (int i = 0; i < 8 && s * 8 + i < kTfUpgradeCount; ++i) {
                Kind k;
                tfcards::Face f;
                if (!tfcards::tfFace(1, s * 8 + i, k, f)) continue;
                tfcards::face(c, k, f, Rect{8 + (i % 4) * 158, 8 + (i / 4) * 236, 150, 228}, 1000);
            }
            savePpm(c, outDir + "/tf_upgrades_" + std::to_string(s) + ".ppm");
        }
        return 1;
    }
    if (only == "check") {  // every base card's face height (350 = the usual; 560 = the most a long text gets)
        std::map<int, int> hist;
        for (int d = 0; d < 5; ++d) {
            const int n = d == 0 ? kActionCardCount : d == 1 ? kExploreCardCount : d == 2 ? kRelicCount : d == 3 ? kAgendaCount : kObjectiveCount;
            for (int i = 0; i < n; ++i) {
                Kind k;
                tfcards::Face f;
                if (!tfcards::baseFace(tfcards::Deck(d), i, k, f)) continue;
                const int h = tfcards::faceHeight(k, f, 250);
                ++hist[h];
                if (h >= 450) std::printf("tall %d: %s (%d chars)\n", h, f.title.c_str(), int(f.text.size()));
                int lw = 0, lh = 0;
                tfcards::faceLayout(k, f, lw, lh);
                if (lw > 330) {  // (the widest: drawn as the game shows them)
                    std::printf("wide %dx%d: %s\n", lw, lh, f.title.c_str());
                    const float sc = std::min(358.f / float(lh), 396.f / float(lw));
                    const int w = int(float(lw) * sc), hh = tfcards::faceHeight(k, f, w);
                    Canvas c(w + 20, hh + 20, testScale());
                    c.clear(rgb(10, 10, 16));
                    tfcards::face(c, k, f, Rect{10, 10, w, hh}, 1000);
                    savePpm(c, outDir + "/check_" + std::to_string(d) + "_" + std::to_string(i) + ".ppm");
                }
            }
        }
        for (const auto& e : hist) std::printf("height %d: %d cards\n", e.first, e.second);
        return 1;
    }
    int sheets = 0, frames = 0;
    if (only.empty() || only == "strategy") strategySheets(outDir, sc), sheets += 4;
    if (only == "mini") {  // (0.89.x) the small strategy cards and the tyrant token
        miniSheets(outDir, sc);
        bannerSheet(outDir, sc);
        std::printf("card drafts: 3 sheets\n");
        return 3;
    }
    const char* anim = std::getenv("TI4_TFCARD_ANIM");
    const bool animate = !anim || std::string(anim) != "0";
    if (tf) {
        sheet(outDir, false, sc);
        sheet(outDir, true, sc);
        for (int i = 0; i < 6; ++i) pair(outDir, Kind(i), sc);
        sheets += 8;
        if (animate)
            for (int i = 0; i < 6; ++i) frames += reveal(outDir, Kind(i), sc);
    }
    if (base) {
        baseSheet(outDir, false, sc);
        baseSheet(outDir, true, sc);
        for (int i = int(Kind::ActionCard); i < int(Kind::Count); ++i) pair(outDir, Kind(i), sc);
        sheets += 10;
        if (animate)
            for (int i = int(Kind::ActionCard); i < int(Kind::Count); ++i) frames += reveal(outDir, Kind(i), sc);
    }
    std::printf("card drafts: %d sheets, %d reveal frames\n", sheets, frames);
    return sheets + frames;
}
