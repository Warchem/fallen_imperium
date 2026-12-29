// The faction overview (0.88.2; the faction sheet redesign - see faction_table.h).
#include "ui/faction_table.h"
#include "audio/audio.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "engine/tf.h"
#include "engine/data.h"
#include "engine/personality.h"
#include "core/input.h"
#include "engine/query.h"
#include "gfx/canvas.h"
#include "gfx/font.h"
#include "engine/breakthroughs.h"
#include "ui/breakthrough_card.h"
#include "ui/cards.h"
#include "ui/faction_pieces.h"
#include "ui/firmament_side.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/icons.h"
#include "ui/info_screens.h"
#include "ui/pcolors.h"
#include "ui/play_area.h"
#include "ui/art_card.h"
#include "ui/portraits.h"
#include "ui/superweapon_ui.h"
#include "ui/tf_cards.h"
#include "ui/theme.h"
#include "ui/widgets.h"

using namespace ti;

namespace {
std::string costText(const UnitDef& u) {
    if (u.cost2 <= 0) return "-";
    if (u.cost2 == 1) return "1 for 2";
    return std::to_string(u.cost2 / 2);
}
std::string rollText(int value, int dice) {
    if (value <= 0) return "-";
    return std::to_string(value) + (dice > 1 ? " x" + std::to_string(dice) : "");
}
}  // namespace

namespace factable {

const char* zoneName(int z) {
    static const char* const k[kZoneCount] = {"Technology", "Planets", "Leaders", "Units", "Faction abilities", "Command sheet",
                                              "Play area", "Faction pieces"};
    return z >= 0 && z < kZoneCount ? k[z] : "";
}
// (0.89.2) Twilight's Fall: the kings' table - the technology row holds the spliced abilities and unit upgrades, the leaders' place
// the genomes and paradigms, the faction abilities' place the king
const char* zoneName(const Game& g, int z) {
    if (tfOn(g)) {
        if (z == kZTech) return "Abilities";
        if (z == kZLeaders) return "Genomes";
        if (z == kZAbilities) return "The king";
    }
    return zoneName(z);
}

namespace {
// ------------------------------------------------------------------ the table, flat, in table units
constexpr int kTW = 1040, kTH = 636;

Rect zoneRect(int z) {
    switch (z) {
        case kZTech: return {30, 6, 484, 114};
        case kZPlanets: return {526, 6, 484, 114};
        case kZLeaders: return {10, 130, 196, 390};
        case kZUnits: return {216, 130, 450, 390};
        case kZAbilities: return {666, 130, 158, 390};
        case kZTokens: return {834, 130, 196, 390};
        case kZPlay: return {216, 532, 608, 96};
        case kZPieces: return {834, 532, 196, 96};  // (0.91.21: the corner under the command sheet)
    }
    return {0, 0, 0, 0};
}

std::string upper(std::string s) {
    for (char& ch : s)
        if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
    return s;
}

uint32_t colOf(const Game& g, int p) { return p >= 0 && p < g.numPlayers ? pcolours::base(g.players[size_t(p)].color) : theme::text; }

// the table's look: a panel with cut corners, a thin neon edge in the player's colour
void cutPanel(Canvas& c, Rect r, int cut, uint32_t fill, int fa, uint32_t edge, int ea, float thick = 1.2f) {
    if (holo::on()) {  // (the PC interface, board Faction overview: square panes of the hologram's light)
        if (fa) c.fillRect(r.x, r.y, r.w, r.h, mix(fill, holo::tint(), 14), fa);
        c.frameRect(r.x, r.y, r.w, r.h, edge, thick >= 2.f ? 2 : 1, ea);
        return;
    }
    const float x = float(r.x), y = float(r.y), w = float(r.w), h = float(r.h), k = float(cut);
    const float xs[8] = {x + k, x + w - k, x + w, x + w, x + w - k, x + k, x, x};
    const float ys[8] = {y, y, y + k, y + h - k, y + h, y + h, y + h - k, y + k};
    c.fillPolygon(xs, ys, 8, fill, fa);
    for (int i = 0; i < 8; ++i) c.line(xs[i], ys[i], xs[(i + 1) % 8], ys[(i + 1) % 8], edge, thick, ea);
}

// a zone's frame: the panel, its title tab along the top edge, a faint inner line
void zoneFrame(Canvas& c, Rect r, const char* title, uint32_t pc, const std::string& right = std::string()) {
    if (holo::on()) {
        const uint32_t t = holo::tint();
        for (int y = 0; y < r.h; y += 4) {  // lit from the top, fine scan lines
            const int k = 40 - 24 * y / std::max(1, r.h);
            c.fillRect(r.x, r.y + y, r.w, std::min(4, r.h - y), mix(rgb(6, 12, 20), t, k), 238);
        }
        for (int y = 2; y < r.h; y += 4) c.fillRect(r.x, r.y + y, r.w, 1, rgb(0, 0, 0), 34);
        c.frameRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, t, 2, 34);
        c.frameRect(r.x, r.y, r.w, r.h, t, 1, 220);
        const int tw = textWidth(FONT_SMB, title) + 28;
        const float tx = float(r.x + 14), ty = float(r.y);
        const float xs[4] = {tx + 7.f, tx + float(tw) - 7.f, tx + float(tw), tx}, ys[4] = {ty, ty, ty + 18.f, ty + 18.f};
        c.fillPolygon(xs, ys, 4, t);
        drawText(c, FONT_SMB, int(tx) + 14, r.y + 1, title, rgb(5, 14, 24));
        if (!right.empty()) drawTextAligned(c, FONT_XS, r.x, r.y + 4, r.w - 14, Align::Right, right, mix(theme::dim, t, 60));
        return;
    }
    cutPanel(c, r, 12, rgb(8, 11, 21), 236, pc, 210, 1.6f);
    cutPanel(c, Rect{r.x + 4, r.y + 4, r.w - 8, r.h - 8}, 9, rgb(8, 11, 21), 0, pc, 46, 1.f);
    const int tw = textWidth(FONT_SMB, title) + 26;
    const float tx = float(r.x + 14), ty = float(r.y);
    const float xs[4] = {tx, tx + float(tw), tx + float(tw) - 8.f, tx + 8.f}, ys[4] = {ty, ty, ty + 18.f, ty + 18.f};
    c.fillPolygon(xs, ys, 4, mix(rgb(8, 11, 21), pc, 120));
    drawText(c, FONT_SMB, int(tx) + 13, r.y + 1, title, rgb(250, 250, 255));
    if (!right.empty()) drawTextAligned(c, FONT_XS, r.x, r.y + 4, r.w - 14, Align::Right, right, mix(theme::dim, pc, 60));
}

void statusPill(Canvas& c, int right, int y, const std::string& s, uint32_t col) {
    const int w = textWidth(FONT_XS, s) + 10;
    c.fillRoundRect(right - w, y, w, 14, 7, col, 70);
    c.frameRoundRect(right - w, y, w, 14, 7, col, 1, 230);
    drawText(c, FONT_XS, right - w + 5, y + 1, s, mix(col, rgb(255, 255, 255), 140));
}

int wrapped(Canvas& c, const FontData& f, int x, int y, int w, const std::string& s, uint32_t col, int maxLines, int alpha = 255) {
    std::vector<std::string> lines = wrapText(f, s, w);
    for (int i = 0; i < int(lines.size()) && i < maxLines; ++i) {
        std::string ln = lines[size_t(i)];
        if (i == maxLines - 1 && int(lines.size()) > maxLines) ln = fitText(f, ln + " \xE2\x80\xA6", w);
        drawText(c, f, x, y, ln, col, alpha);
        y += f.lineHeight;
    }
    return y;
}

// leaders in the player's own order (agents, commander, hero)
struct LeaderView {
    int leader = -1;
    int type = 0;
    uint8_t status = kLocked;
};
std::vector<LeaderView> leadersOf(const Game& g, int p) {
    std::vector<LeaderView> v;
    const Player& pl = g.players[size_t(p)];
    for (const LeaderState& ls : pl.leaders)
        if (ls.leader >= 0) v.push_back({ls.leader, kLeaders[ls.leader].type, ls.status});
    if (v.empty() && pl.faction >= 0)  // (before the galaxy is set up: the faction's leaders as they will start)
        for (int i = 0; i < kLeaderCount; ++i)
            if (kLeaders[i].faction == pl.faction)
                v.push_back({i, kLeaders[i].type, uint8_t(kLeaders[i].type == kAgent ? kReady : kLocked)});
    return v;
}
// the unit a player has of a type (before the galaxy is set up the unit table is still empty: the faction's starting units)
const UnitDef& shownUnit(const Game& g, int p, UnitType t) {
    const Player& pl = g.players[size_t(p)];
    const bool unset = pl.unit[int(UnitType::Infantry)] == pl.unit[int(UnitType::Cruiser)];  // (still all 0: setupFaction hasn't run)
    if (!unset || pl.faction < 0) return unitDef(g, p, t);
    for (int u : kFactions[pl.faction].units)
        if (u >= 0 && kUnits[u].upgradeOf < 0 && kUnits[u].type == t) return kUnits[u];
    return kUnits[genericUnit(t)];
}
const char* leaderTypeName(int t) { return t == kAgent ? "AGENT" : t == kCommander ? "COMMANDER" : "HERO"; }
void leaderStatus(int type, uint8_t st, std::string& s, uint32_t& col) {
    if (st == kPurged) s = "PURGED", col = theme::red;
    else if (st == kExhausted) s = type == kHero ? "IN PLAY" : "EXHAUSTED", col = rgb(240, 160, 60);
    else if (st == kLocked) s = "LOCKED", col = rgb(130, 138, 160);
    else if (type == kAgent) s = "READY", col = theme::green;
    else s = "UNLOCKED", col = theme::cyan;
}
int commanderOf(int faction) {
    for (int i = 0; i < kLeaderCount; ++i)
        if (kLeaders[i].faction == faction && kLeaders[i].type == kCommander) return i;
    return -1;
}

// the alliances a player holds: Alliance notes in their play area, then (Thunder's Edge) Yin Ascendant's
struct AllianceView {
    int faction = -1;
    int commander = -1;
    std::string from;
};
std::vector<AllianceView> alliancesOf(const Game& g, int p) {
    std::vector<AllianceView> v;
    const Player& pl = g.players[size_t(p)];
    for (int16_t n : pl.notesInPlay) {
        if (noteType(n) != kNoteAlliance) continue;
        const int owner = noteOwner(n);
        if (owner < 0 || owner >= g.numPlayers) continue;
        const int f = g.players[size_t(owner)].faction;
        v.push_back({f, commanderOf(f), "Alliance from " + playerName(g, owner)});
    }
    for (int8_t f : pl.yinAlliances) v.push_back({f, commanderOf(f), "Yin Ascendant"});
    for (int8_t f : pl.alliances) v.push_back({f, commanderOf(f), "Galactic event"});
    return v;
}

// (owner 2026-11-25: "for any alliances, let's have them in the play area if the player holds another player's alliance card")
// The play area's cards: play_area.cpp's (notes in play, relics, heroes, ...) with each Alliance showing the commander it lends,
// then the alliances that aren't cards (Yin Ascendant, galactic events).
struct PlayItem {
    std::string name, kind, text;
    uint32_t col = 0;
    int faction = -1;
    bool dim = false, alliance = false, relic = false;
    bool legendary = false;  // (0.91.12) a legendary planet ability card: the legendary symbol, not the relic one
    bool device = false;     // (0.91.55) an Enigmatic Device: the frontier exploration symbol
    int relicIdx = -1;  // (0.89.93: Mobius's card picture)
    int unit = -1;      // (0.90.02) a captured unit: its picture
};
std::vector<PlayItem> playItems(const Game& g, int p, int viewer) {
    std::vector<PlayItem> out;
    const std::vector<AllianceView> al = alliancesOf(g, p);
    for (const playarea::Item& it : playarea::of(g, p, viewer)) {
        PlayItem pi;
        pi.name = it.name;
        pi.kind = it.kindLine.empty() ? it.detail : it.kindLine;
        pi.text = it.text;
        pi.col = it.col;
        pi.faction = it.faction;
        pi.dim = it.dim;
        pi.relic = it.kind == playarea::Kind::Relic;
        if (pi.relic) pi.relicIdx = it.value;
        pi.legendary = it.kind == playarea::Kind::Legendary;
        pi.device = it.kind == playarea::Kind::Device;
        if (it.kind == playarea::Kind::Captured) pi.unit = it.unit;
        if (it.kind == playarea::Kind::Note && it.note >= 0 && noteType(int16_t(it.note)) == kNoteAlliance)  // an Alliance card: the commander it lends
            for (const AllianceView& a : al)
                if (a.faction == it.faction && a.commander >= 0) {
                    pi.alliance = true;
                    pi.name = std::string("Alliance: ") + kLeaders[a.commander].name;
                    pi.kind = a.from + " \xC2\xB7 " + factionShortName(a.faction) + "'s commander";
                    pi.text = leaderText(a.commander);
                    break;
                }
        out.push_back(pi);
    }
    for (const AllianceView& a : al) {
        if (a.from.rfind("Alliance from", 0) == 0 || a.commander < 0) continue;  // (the cards are above)
        PlayItem pi;
        pi.alliance = true;
        pi.name = std::string("Alliance: ") + kLeaders[a.commander].name;
        pi.kind = a.from + " \xC2\xB7 " + factionShortName(a.faction) + "'s commander";
        pi.text = leaderText(a.commander);
        pi.col = theme::cyan;
        pi.faction = a.faction;
        out.push_back(pi);
    }
    return out;
}

const UnitType kGrid[12] = {UnitType::Flagship, UnitType::WarSun,    UnitType::Dreadnought, UnitType::Carrier,
                            UnitType::Cruiser,  UnitType::Destroyer, UnitType::Fighter,     UnitType::Infantry,
                            UnitType::Mech,     UnitType::PDS,       UnitType::SpaceDock,   UnitType::Count};

std::string rollShort(int value, int dice) {
    if (value <= 0) return "-";
    return std::to_string(value) + (dice > 1 ? "x" + std::to_string(dice) : "");
}

// the unit's abilities as short keywords (structures: what the stat row doesn't say)
std::string keywords(const UnitDef& u) {
    std::string s;
    auto add = [&](const std::string& k) { s += (s.empty() ? "" : " \xC2\xB7 ") + k; };
    if (u.sustain) add("SUSTAIN");
    if (u.bombard) add("BOMB " + rollShort(u.bombard, u.bombardDice));
    if (u.afb) add("AFB " + rollShort(u.afb, u.afbDice));
    if (u.type == UnitType::PDS) {
        if (u.shield) add("PLANETARY SHIELD");
        if (u.deepCannon) add("DEEP CANNON");
        return s;
    }
    if (u.type == UnitType::SpaceDock) {
        if (u.capacity) add(std::to_string(u.capacity) + " FIGHTERS FREE");
        return s;
    }
    if (u.cannon) add(std::string(u.deepCannon ? "DEEP " : "") + "CANNON " + rollShort(u.cannon, u.cannonDice));
    if (u.shield) add("SHIELD");
    if (u.production || u.productionPlusResources) add("PROD " + std::string(u.productionPlusResources ? "R+" : "") + std::to_string(u.production));
    return s;
}

// stat colours: cost, combat, move, capacity (the legend in the units zone's title)
const uint32_t kStatCol[4] = {rgb(224, 178, 60), rgb(226, 88, 80), rgb(84, 160, 236), rgb(96, 200, 120)};
const char* const kStatName[4] = {"COST", "COMBAT", "MOVE", "CAPACITY"};

void statBox(Canvas& c, int x, int y, int w, int h, const std::string& v, uint32_t col, bool big) {
    c.fillRect(x, y, w, h, col, 46);
    c.frameRect(x, y, w, h, col, 1, 170);
    c.fillRect(x, y + h - 2, w, 2, col, 200);
    const FontData& f = big && textWidth(FONT_SMB, v) <= w - 2 ? FONT_SMB : FONT_XS;
    drawTextAligned(c, f, x, y + (h - f.lineHeight) / 2, w, Align::Center, fitText(f, v, w), v == "-" ? theme::faint : rgb(250, 250, 255));
}

void unitCard(Canvas& c, Rect r, const Game& g, int p, UnitType t, uint32_t pc, bool large, bool sel = false) {
    const UnitDef& u = shownUnit(g, p, t);
    const bool upgraded = u.upgradeOf >= 0;
    // (0.89.2: Twilight's Fall's war sun needs no technology)
    const bool noTech = t == UnitType::WarSun && !tfOn(g) && !ownsWarSunTech(g, p) && !(g.players[size_t(p)].faction >= 0 &&
                                                                               !std::strcmp(kFactions[g.players[size_t(p)].faction].key, "muaat"));
    const int a = noTech ? 120 : 255;
    cutPanel(c, r, 8, rgb(11, 15, 27), 245, sel ? mix(pc, rgb(255, 255, 255), 90) : mix(theme::border, pc, 110), sel ? 255 : 220, sel ? 2.f : 1.2f);
    const FontData& tf = large ? FONT_SMB : FONT_XS;
    drawText(c, tf, r.x + 7, r.y + 4, fitText(tf, upper(u.name), r.w - 14 - (upgraded ? 18 : 0)), mix(rgb(255, 255, 255), pc, 70), a);
    if (upgraded) {  // an upgraded unit: a small "II" chip
        c.fillRoundRect(r.x + r.w - 21, r.y + 4, 16, 12, 3, pc, 220);
        drawTextAligned(c, FONT_XS, r.x + r.w - 21, r.y + 4, 16, Align::Center, "II", rgb(10, 12, 20));
    }
    // the abilities as keywords: one or two lines, the drawing gives way
    std::vector<std::string> kw;  // whole keywords per line (never "BOMB" / "5" apart)
    {
        const std::string all = keywords(u), sep = " \xC2\xB7 ";
        std::vector<std::string> words;
        for (size_t at = 0; at <= all.size() && !all.empty();) {
            const size_t k = all.find(sep, at);
            words.push_back(all.substr(at, k == std::string::npos ? std::string::npos : k - at));
            if (k == std::string::npos) break;
            at = k + sep.size();
        }
        for (std::string w : words) {
            if (textWidth(FONT_XS, w) > r.w - 14) {  // a keyword wider than a narrow card: its short form
                if (w == "PLANETARY SHIELD") w = "SHIELD";
                else if (w.find(" FIGHTERS FREE") != std::string::npos) w = w.substr(0, w.find(' ')) + " FTR FREE";
                w = fitText(FONT_XS, w, r.w - 14);
            }
            if (!kw.empty() && textWidth(FONT_XS, kw.back() + sep + w) <= r.w - 14) kw.back() += sep + w;
            else kw.push_back(w);
        }
        if (kw.size() > 2) kw.resize(2);
    }
    const int bh = large ? 24 : 21;
    const int statsY = r.y + r.h - bh - 6, kwY = statsY - 2 - 14 * int(kw.size());
    const int wy = r.y + tf.lineHeight + 4, wh = std::max(16, kwY - wy - 2);
    cards::unitWireframe(c, t, Rect{r.x + 8, wy, r.w - 16, wh}, mix(pc, rgb(255, 255, 255), 60), noTech ? 90 : 235);
    if (noTech) {  // (the narrowest cards - the 640 x 480 picture - say it in fewer words)
        std::string why = large ? "NEEDS ITS TECHNOLOGY" : "NOT RESEARCHED";
        if (textWidth(FONT_XS, why) > r.w - 6) why = "NEEDS TECH";
        drawTextAligned(c, FONT_XS, r.x, wy + wh / 2 - 7, r.w, Align::Center, why, rgb(240, 180, 90));
    }
    // how many are out (fighters and infantry: no limit printed)
    const int on = unitsOnBoard(g, p, t), lim = unitLimitOf(g, p, t);
    const bool unlimited = t == UnitType::Fighter || t == UnitType::Infantry;
    const std::string cnt = unlimited ? std::to_string(on) + " out" : std::to_string(on) + " / " + std::to_string(lim);
    if (!noTech) drawTextAligned(c, FONT_XS, r.x, wy - 1, r.w - 8, Align::Right, upgraded ? std::string() : cnt, on > 0 ? rgb(236, 240, 250) : theme::faint);
    if (upgraded) drawTextAligned(c, FONT_XS, r.x, wy + 13, r.w - 8, Align::Right, cnt, on > 0 ? rgb(236, 240, 250) : theme::faint);
    for (size_t i = 0; i < kw.size(); ++i) drawText(c, FONT_XS, r.x + 7, kwY + int(i) * 14, kw[i], mix(theme::dim, pc, 50), a);
    const bool tight = r.w < 110;  // (narrow cards: thinner margins so "5x2" still fits its box)
    const int gap = tight ? 2 : 3, mx = tight ? 5 : 7, bw = (r.w - 2 * mx - 3 * gap) / 4;
    if (t == UnitType::PDS) {  // structures: one wide box for what they do
        const std::string full = "SPACE CANNON " + rollShort(u.cannon, u.cannonDice), brief = "CANNON " + rollShort(u.cannon, u.cannonDice);
        statBox(c, r.x + 7, statsY, r.w - 14, bh, !u.cannon ? std::string("-") : textWidth(FONT_XS, full) <= r.w - 18 ? full : brief, kStatCol[1], false);
    } else if (t == UnitType::SpaceDock) {
        const std::string v = std::string(u.productionPlusResources ? "R+" : "") + std::to_string(u.production);
        statBox(c, r.x + 7, statsY, r.w - 14, bh, textWidth(FONT_XS, "PRODUCTION " + v) <= r.w - 18 ? "PRODUCTION " + v : "PROD " + v, kStatCol[0], false);
    } else {
        const std::string v[4] = {costText(u) == "1 for 2" ? "1:2" : costText(u), rollShort(u.combat, u.combatDice),
                                  unitMoveText(u), u.capacity ? std::to_string(u.capacity) : "-"};
        for (int k = 0; k < 4; ++k) statBox(c, r.x + mx + k * (bw + gap), statsY, bw, bh, v[k], kStatCol[k], true);
    }
}

void forcesCard(Canvas& c, Rect r, const Game& g, int p, uint32_t pc) {
    cutPanel(c, r, 8, mix(rgb(11, 15, 27), pc, 20), 245, mix(theme::border, pc, 110), 220);
    drawText(c, FONT_XS, r.x + 7, r.y + 4, "ON THE BOARD", mix(rgb(255, 255, 255), pc, 70));
    int ships = 0, ground = 0, structs = 0, fighters = 0;
    for (int t = 0; t < kUnitTypes; ++t) {
        const UnitType ut = UnitType(t);
        const int n = unitsOnBoard(g, p, ut);
        if (ut == UnitType::Fighter) fighters += n;
        else if (ut == UnitType::Infantry || ut == UnitType::Mech) ground += n;
        else if (ut == UnitType::PDS || ut == UnitType::SpaceDock || ut == UnitType::Monument) structs += n;
        else ships += n;
    }
    const std::pair<const char*, int> rows[4] = {{"Ships", ships}, {"Fighters", fighters}, {"Ground forces", ground}, {"Structures", structs}};
    int y = r.y + 22;
    const int step = std::min(19, (r.h - 26) / 5);
    for (const auto& row : rows) {
        std::string label = row.first;
        if (textWidth(FONT_XS, label) > r.w - 34) label = label == std::string("Ground forces") ? "Ground" : fitText(FONT_XS, label, r.w - 34);
        drawText(c, FONT_XS, r.x + 8, y, label, theme::dim);
        drawTextAligned(c, FONT_SMB, r.x, y - 2, r.w - 9, Align::Right, std::to_string(row.second), rgb(240, 244, 252));
        y += step;
    }
    drawText(c, FONT_XS, r.x + 8, y, fitText(FONT_XS, "Fleet pool " + std::to_string(fleetLimit(g, p)), r.w - 16), mix(theme::dim, pc, 60));
}

// ------------------------------------------------------------------ the zones, flat
void drawTech(Canvas& c, const Game& g, int p, uint32_t pc) {
    const Rect r = zoneRect(kZTech);
    const Player& pl = g.players[size_t(p)];
    std::string right = std::to_string(pl.techs.size()) + " researched";
    if (btcard::has(g, p)) {  // (Thunder's Edge) the breakthrough lives with the technology
        const BreakthroughDef* bd = breakthroughOf(kFactions[pl.faction].key);
        const btcard::State st = btcard::stateOf(g, p);
        if (bd) right += std::string(" \xC2\xB7 ") + bd->name + (st == btcard::NotGained ? " (not yet)" : st == btcard::Exhausted ? " (exhausted)" : " (ready)");
    }
    zoneFrame(c, r, "TECHNOLOGY", pc, right);
    // columns: propulsion, biotic, cybernetic, warfare, unit upgrades
    const TechColor cols[4] = {TechColor::Blue, TechColor::Green, TechColor::Yellow, TechColor::Red};
    const uint32_t cc[5] = {rgb(70, 140, 236), rgb(80, 200, 110), rgb(232, 200, 70), rgb(226, 84, 76), rgb(190, 196, 214)};
    const int cw = (r.w - 24) / 5;
    const char* const head[5] = {"PROPULSION", "BIOTIC", "CYBERNETIC", "WARFARE", "UNIT UPGRADES"};
    for (int k = 0; k < 5; ++k) {
        const int x = r.x + 12 + k * cw, y0 = r.y + 36;
        drawText(c, FONT_XS, x, r.y + 21, head[k], mix(cc[k], rgb(0, 0, 0), 40));
        c.fillRect(x, y0, cw - 6, 2, cc[k], 220);
        std::vector<int> mine, faction;
        for (int16_t t : pl.techs) {
            const TechDef& d = kTechs[t];
            if ((k < 4 && !d.unitUpgrade && d.color == cols[k]) || (k == 4 && d.unitUpgrade)) mine.push_back(t);
        }
        for (int t = 0; t < kTechCount; ++t)  // the faction's own technologies not researched yet: dimmed
            if (kTechs[t].faction == pl.faction && !pl.hasTech(t) &&
                ((k < 4 && !kTechs[t].unitUpgrade && kTechs[t].color == cols[k]) || (k == 4 && kTechs[t].unitUpgrade)))
                faction.push_back(t);
        int y = y0 + 6, shown = 0;
        auto chip = [&](int t, bool own) {
            if (y > r.y + r.h - 16) return;
            const bool fac = kTechs[t].faction >= 0;
            c.fillRect(x, y + 2, 3, 10, cc[k], own ? 255 : 90);
            std::string name = kTechs[t].name;
            drawText(c, FONT_XS, x + 6, y, fitText(FONT_XS, name, cw - 12 - (fac ? 8 : 0)), own ? rgb(232, 236, 246) : theme::faint);
            if (fac) c.fillCircle(float(x + cw - 10), float(y + 7), 2.6f, own ? pc : mix(theme::faint, pc, 80));
            y += 14;
            ++shown;
        };
        for (int t : mine) chip(t, true);
        for (int t : faction) chip(t, false);
        if (mine.empty() && faction.empty()) drawText(c, FONT_XS, x + 6, y, "-", theme::faint);
        (void)shown;
    }
}

void drawPlanets(Canvas& c, const Game& g, int p, uint32_t pc) {
    const Rect r = zoneRect(kZPlanets);
    std::vector<int> ps = controlledPlanets(g, p);
    int res = 0, inf = 0, rr = 0, ri = 0;
    for (int x : ps) {
        res += planetResources(g, x);
        inf += planetInfluence(g, x);
        if (!g.planets[size_t(x)].exhausted) rr += planetResources(g, x), ri += planetInfluence(g, x);
    }
    zoneFrame(c, r, "PLANETS", pc, std::to_string(ps.size()) + " held");
    // totals: ready / all
    drawText(c, FONT_XS, r.x + 14, r.y + 22, "RESOURCES READY", theme::resource);
    drawText(c, FONT_SMB, r.x + 118, r.y + 20, std::to_string(rr) + " of " + std::to_string(res), rgb(250, 240, 210));
    drawText(c, FONT_XS, r.x + 250, r.y + 22, "INFLUENCE READY", theme::influence);
    drawText(c, FONT_SMB, r.x + 352, r.y + 20, std::to_string(ri) + " of " + std::to_string(inf), rgb(214, 228, 252));
    const int cw = (r.w - 24) / 3;
    int i = 0;
    for (int x : ps) {
        const int col = i / 5, row = i % 5;
        if (col >= 3) {
            drawTextAligned(c, FONT_XS, r.x, r.y + 4, r.w - 120, Align::Right, "+" + std::to_string(int(ps.size()) - 15) + " more", theme::dim);
            break;
        }
        const int px = r.x + 12 + col * cw, py = r.y + 40 + row * 14;
        const PlanetState& st = g.planets[size_t(x)];
        const PlanetDef& d = kPlanets[st.def];
        const uint32_t tc = d.trait == Trait::Cultural ? theme::cultural : d.trait == Trait::Hazardous ? theme::hazardous
                            : d.trait == Trait::Industrial                                     ? theme::industrial
                                                                                               : rgb(200, 200, 210);
        const int a = st.exhausted ? 110 : 255;
        c.fillCircle(float(px + 4), float(py + 7), 3.2f, tc, a);
        const std::string v = std::to_string(planetResources(g, x)) + "/" + std::to_string(planetInfluence(g, x));
        drawText(c, FONT_XS, px + 11, py, fitText(FONT_XS, d.name, cw - 40), st.exhausted ? theme::faint : rgb(232, 236, 246));
        drawTextAligned(c, FONT_XS, px, py, cw - 8, Align::Right, v, st.exhausted ? theme::faint : theme::dim);
        ++i;
    }
    if (ps.empty()) drawText(c, FONT_XS, r.x + 14, r.y + 44, "No planets", theme::faint);
}

void drawLeaders(Canvas& c, const Game& g, int p, uint32_t pc) {
    const Rect r = zoneRect(kZLeaders);
    zoneFrame(c, r, "LEADERS", pc);
    std::vector<LeaderView> ls = leadersOf(g, p);
    const int n = std::max(1, int(ls.size()));
    const int top = r.y + 24, avail = r.h - 30;
    const int sh = avail / n;
    for (int i = 0; i < int(ls.size()); ++i) {
        const LeaderView& lv = ls[size_t(i)];
        const Rect s{r.x + 8, top + i * sh, r.w - 16, sh - 6};
        cutPanel(c, s, 7, rgb(12, 16, 29), 245, mix(theme::border, pc, 90), 200);
        // the numeral chip: I agent, II commander, III hero
        const char* num = lv.type == kAgent ? "I" : lv.type == kCommander ? "II" : "III";
        c.fillRect(s.x + 5, s.y + 5, 24, 15, mix(rgb(12, 16, 29), pc, 140));
        drawTextAligned(c, FONT_XS, s.x + 5, s.y + 6, 24, Align::Center, num, rgb(255, 255, 255));
        drawText(c, FONT_XS, s.x + 34, s.y + 6, leaderTypeName(lv.type), theme::dim);
        std::string st;
        uint32_t scol;
        leaderStatus(lv.type, lv.status, st, scol);
        statusPill(c, s.x + s.w - 5, s.y + 5, st, scol);
        drawText(c, FONT_SMB, s.x + 6, s.y + 23, fitText(FONT_SMB, kLeaders[lv.leader].name, s.w - 12),
                 lv.status == kPurged ? theme::faint : pcolours::readable(pc));
        const int lines = std::max(1, (s.y + s.h - (s.y + 42) - 4) / 14);
        if (lv.status == kLocked && *leaderUnlock(lv.leader)) {
            const int y = wrapped(c, FONT_XS, s.x + 6, s.y + 42, s.w - 12, leaderText(lv.leader), theme::faint, std::max(1, lines - 2));
            wrapped(c, FONT_XS, s.x + 6, y, s.w - 12, std::string("UNLOCK: ") + leaderUnlock(lv.leader), rgb(240, 180, 90), 2);
        } else {
            wrapped(c, FONT_XS, s.x + 6, s.y + 42, s.w - 12, leaderText(lv.leader), lv.status == kPurged ? theme::faint : rgb(206, 212, 228),
                    lines);
        }
    }
}

// ------------------------------------------------------------------ (0.89.2) Twilight's Fall: the kings' table
// a spliced card as the viewer may see it (another player's face-down card stays a back - the Veiled Heart variant)
struct TfView {
    int deck = 0, card = -1;
    bool hidden = false, exhausted = false, faceDown = false;
};
bool tfHiddenBit(const TfHand& h, int d, int c) {
    return (d == 0 && h.abHidden.has(c)) || (d == 1 && h.upHidden.has(c)) || (d == 2 && h.genHidden.has(c)) || (d == 3 && h.parHidden.has(c));
}
std::vector<TfView> tfViews(const Game& g, int p, int viewer, int deck) {
    std::vector<TfView> v;
    const TfHand& h = g.players[size_t(p)].tf;
    for (int c : tfCardsOf(g, p, TfDeck(deck))) {
        TfView t;
        t.deck = deck;
        t.card = c;
        t.hidden = tfHiddenBit(h, deck, c);
        t.exhausted = (deck == 0 && h.abExhausted.has(c)) || (deck == 2 && h.genExhausted.has(c));
        t.faceDown = t.hidden && viewer >= 0 && viewer != p;
        v.push_back(t);
    }
    return v;
}
const uint32_t kTfTechCol[4] = {rgb(70, 140, 236), rgb(80, 200, 110), rgb(226, 84, 76), rgb(232, 200, 70)};  // TechColor order

void drawTfAbilities(Canvas& c, const Game& g, int p, int viewer, uint32_t pc) {
    const Rect r = zoneRect(kZTech);
    const std::vector<TfView> ab = tfViews(g, p, viewer, 0), up = tfViews(g, p, viewer, 1);
    int down = 0;
    for (const TfView& t : ab) down += t.faceDown;
    for (const TfView& t : up) down += t.faceDown;
    std::string right = std::to_string(ab.size()) + (ab.size() == 1 ? " ability \xC2\xB7 " : " abilities \xC2\xB7 ") + std::to_string(up.size()) +
                        (up.size() == 1 ? " unit upgrade" : " unit upgrades");
    if (down) right += " \xC2\xB7 " + std::to_string(down) + " face down";
    zoneFrame(c, r, "ABILITIES", pc, right);
    // columns as the technology's: propulsion, biotic, cybernetic, warfare (the colour each ability counts as), unit upgrades
    const TechColor cols[4] = {TechColor::Blue, TechColor::Green, TechColor::Yellow, TechColor::Red};
    const uint32_t cc[5] = {rgb(70, 140, 236), rgb(80, 200, 110), rgb(232, 200, 70), rgb(226, 84, 76), rgb(190, 196, 214)};
    const char* const head[5] = {"PROPULSION", "BIOTIC", "CYBERNETIC", "WARFARE", "UNIT UPGRADES"};
    const int cw = (r.w - 24) / 5;
    for (int k = 0; k < 5; ++k) {
        const int x = r.x + 12 + k * cw, y0 = r.y + 36;
        drawText(c, FONT_XS, x, r.y + 21, head[k], mix(cc[k], rgb(0, 0, 0), 40));
        c.fillRect(x, y0, cw - 6, 2, cc[k], 220);
        int y = y0 + 6, shown = 0;
        const int bottom = r.y + r.h - (down ? 30 : 16);  // room for the face-down line
        auto chip = [&](const TfView& t) {
            if (y > bottom) return;
            c.fillRect(x, y + 2, 3, 10, cc[k], t.exhausted ? 110 : 255);
            const std::string name = t.faceDown ? std::string("(face down)") : tfCardName(TfDeck(t.deck), t.card);
            drawText(c, FONT_XS, x + 6, y, fitText(FONT_XS, name, cw - 14), t.exhausted || t.faceDown ? theme::faint : rgb(232, 236, 246));
            if (t.hidden && !t.faceDown) c.fillCircle(float(x + cw - 10), float(y + 7), 2.6f, theme::dim);  // your own face-down card
            y += 14;
            ++shown;
        };
        if (k < 4) {
            for (const TfView& t : ab)
                if (!t.faceDown && kTfAbilities[t.card].color == cols[k]) chip(t);
        } else {
            for (const TfView& t : up)
                if (!t.faceDown) chip(t);
        }
        if (!shown) drawText(c, FONT_XS, x + 6, y, "-", theme::faint);
    }
    // another player's face-down cards (Veiled Heart): one grey line under the columns - their colour is secret
    if (down) {
        int da = 0, du = 0;
        for (const TfView& t : ab) da += t.faceDown;
        for (const TfView& t : up) du += t.faceDown;
        std::string line = "FACE DOWN  ";
        if (da) line += std::to_string(da) + (da == 1 ? " ability" : " abilities");
        if (da && du) line += " \xC2\xB7 ";
        if (du) line += std::to_string(du) + (du == 1 ? " unit upgrade" : " unit upgrades");
        const int y = r.y + r.h - 20;
        c.fillRect(r.x + 12, y + 2, 3, 10, theme::dim, 200);
        drawText(c, FONT_XS, r.x + 18, y, line, theme::faint);
    }
}

void drawTfLeaders(Canvas& c, const Game& g, int p, int viewer, uint32_t pc) {
    const Rect r = zoneRect(kZLeaders);
    zoneFrame(c, r, "GENOMES", pc);
    int y = r.y + 24;
    for (int deck : {2, 3}) {
        const std::vector<TfView> v = tfViews(g, p, viewer, deck);
        drawText(c, FONT_XS, r.x + 10, y, deck == 2 ? "GENOMES (AGENTS)" : "PARADIGMS (HEROES)", mix(tfcards::kindColour(tfcards::Kind(deck)), rgb(255, 255, 255), 60));
        y += 15;
        if (v.empty()) {
            drawText(c, FONT_XS, r.x + 12, y, "-", theme::faint);
            y += 18;
        }
        for (const TfView& t : v) {
            if (y > r.y + r.h - 40) {
                drawText(c, FONT_XS, r.x + 12, y, "+ more", theme::dim);
                y += 14;
                break;
            }
            const Rect s{r.x + 8, y, r.w - 16, 40};
            cutPanel(c, s, 6, rgb(12, 16, 29), 245, mix(theme::border, tfcards::kindColour(tfcards::Kind(deck)), 110), 200);
            c.fillRect(s.x + 1, s.y + 5, 4, s.h - 10, tfcards::kindColour(tfcards::Kind(deck)), t.exhausted ? 110 : 255);
            const std::string name = t.faceDown ? std::string("Face down") : tfCardName(TfDeck(deck), t.card);
            drawText(c, FONT_SMB, s.x + 10, s.y + 4, fitText(FONT_SMB, name, s.w - 16), t.exhausted || t.faceDown ? theme::faint : pcolours::readable(pc));
            const int o = t.faceDown ? -1 : tfCardOrigin(TfDeck(deck), t.card);
            std::string sub = o >= 0 ? std::string(factionShortName(o)) : std::string(tfDeckName(TfDeck(deck)));
            std::string st = t.faceDown ? "SECRET" : t.hidden ? "FACE DOWN" : t.exhausted ? "EXHAUSTED" : "READY";
            const uint32_t scol = t.faceDown || t.hidden ? theme::dim : t.exhausted ? rgb(240, 160, 60) : theme::green;
            drawText(c, FONT_XS, s.x + 10, s.y + 23, fitText(FONT_XS, sub, s.w - 90), theme::dim);
            statusPill(c, s.x + s.w - 5, s.y + 22, st, scol);
            y += 44;
        }
        y += 6;
    }
}

// the king: its commodities, its flagship and its mech
void drawTfKing(Canvas& c, const Game& g, int p, uint32_t pc) {
    const Rect r = zoneRect(kZAbilities);
    zoneFrame(c, r, "THE KING", pc);
    const int f = g.players[size_t(p)].faction;
    int y = r.y + 26;
    drawText(c, FONT_XS, r.x + 10, y, "COMMODITIES", theme::dim);
    drawText(c, FONT_SMB, r.x + 10 + textWidth(FONT_XS, "COMMODITIES") + 8, y - 2, std::to_string(commodityValue(g, p)), rgb(250, 240, 210));
    y += 22;
    const int per = (r.y + r.h - y - 6) / 2;
    for (int16_t u : kFactions[f].units) {
        if (u < 0 || (kUnits[u].type != UnitType::Flagship && kUnits[u].type != UnitType::Mech)) continue;
        drawText(c, FONT_XS, r.x + 10, y, kUnits[u].type == UnitType::Flagship ? "FLAGSHIP" : "MECH", theme::dim);
        drawText(c, FONT_SMB, r.x + 10, y + 13, fitText(FONT_SMB, upper(kUnits[u].name), r.w - 20), pcolours::readable(pc));
        const char* ab = unitAbilityText(u);
        wrapped(c, FONT_XS, r.x + 10, y + 31, r.w - 20, ab && *ab ? ab : "No special ability.", rgb(206, 212, 228), std::max(1, (per - 36) / 14));
        y += per;
    }
}

void drawUnits(Canvas& c, const Game& g, int p, uint32_t pc) {
    const Rect r = zoneRect(kZUnits);
    zoneFrame(c, r, "UNITS", pc);
    // the stat legend along the title row
    int lx = r.x + r.w - 14;
    for (int k = 3; k >= 0; --k) {
        const int w = textWidth(FONT_XS, kStatName[k]);
        lx -= w;
        drawText(c, FONT_XS, lx, r.y + 4, kStatName[k], kStatCol[k]);
        c.fillRect(lx - 9, r.y + 8, 6, 6, kStatCol[k]);
        lx -= 18;
    }
    const int cw = (r.w - 20 - 3 * 6) / 4, ch = (r.h - 30 - 2 * 6) / 3;
    for (int i = 0; i < 12; ++i) {
        const Rect cr{r.x + 10 + (i % 4) * (cw + 6), r.y + 24 + (i / 4) * (ch + 6), cw, ch};
        if (kGrid[i] == UnitType::Count) forcesCard(c, cr, g, p, pc);
        else unitCard(c, cr, g, p, kGrid[i], pc, false);
    }
}

void drawAbilities(Canvas& c, const Game& g, int p, uint32_t pc) {
    const Rect r = zoneRect(kZAbilities);
    zoneFrame(c, r, "ABILITIES", pc);
    const int f = g.players[size_t(p)].faction;
    int y = r.y + 26;
    int n = 0;
    for (int i = 0; i < 3; ++i)
        if (kFactionInfo[f].abilities[i]) ++n;
    const int notesH = 58;
    const int per = n ? (r.h - 32 - notesH) / n : 0;
    for (int i = 0; i < 3; ++i) {
        if (!kFactionInfo[f].abilities[i]) continue;
        drawText(c, FONT_SMB, r.x + 10, y, fitText(FONT_SMB, upper(kFactionInfo[f].abilities[i]), r.w - 20), pcolours::readable(pc));
        wrapped(c, FONT_XS, r.x + 10, y + 17, r.w - 20, abilityText(f, i), rgb(206, 212, 228), std::max(1, (per - 22) / 14));
        y += per;
    }
    // the faction's promissory notes at the foot
    const int ny = r.y + r.h - notesH;
    c.fillRect(r.x + 10, ny, r.w - 20, 1, pc, 120);
    drawText(c, FONT_XS, r.x + 10, ny + 4, "PROMISSORY NOTES", theme::dim);
    std::vector<std::string> names;
    for (int type : {kNoteFaction, kNoteFaction2, kNoteFaction3, kNoteFaction4})
        if (*factionNoteName(f, type)) names.push_back(factionNoteName(f, type));
    int yy = ny + 19;
    for (size_t k = 0; k < names.size(); ++k) {
        if (k == 1 && names.size() > 2) {  // (room for two lines: the Empyrean's / Veldyr's others as "+ N more")
            drawText(c, FONT_XS, r.x + 10, yy, "+ " + std::to_string(names.size() - 1) + " more", theme::dim);
            break;
        }
        drawText(c, FONT_XS, r.x + 10, yy, fitText(FONT_XS, names[k], r.w - 20), rgb(226, 230, 240));
        yy += 14;
    }
}

void drawTokens(Canvas& c, const Game& g, int p, int viewer, uint32_t pc) {
    const Rect r = zoneRect(kZTokens);
    const Player& pl = g.players[size_t(p)];
    zoneFrame(c, r, "COMMAND SHEET", pc);
    int onBoard = 0;
    for (const SystemState& s : g.systems)
        if (s.hasToken(p)) ++onBoard;
    const int reinf = std::max(0, kCommandTokens - pl.tactic - pl.fleet - pl.strategy - onBoard - edictTokensOf(g, p));
    struct Pool {
        const char* name;
        int n;
        bool ship;
    } pools[3] = {{"TACTIC", pl.tactic, false}, {"FLEET", pl.fleet, true}, {"STRATEGY", pl.strategy, false}};
    // (0.91.12, owner 2026-12-08: "Command sheet for Mahact does not show other player tokens in the fleet section (if they have any
    // from edict)") the fleet pool holds the Edict tokens too - in their owners' colours, faction side up, always shown (own tokens
    // give way to "+N" first); the number counts them, as the player board and the info screen do
    std::vector<int> edictOf;
    for (int q = 0; q < g.numPlayers; ++q)
        if ((pl.edict >> q) & 1) edictOf.push_back(q);
    int y = r.y + 26;
    for (const Pool& po : pools) {
        const Rect b{r.x + 8, y, r.w - 16, 50};
        const int extra = po.ship ? int(edictOf.size()) : 0;
        cutPanel(c, b, 6, rgb(12, 16, 29), 245, mix(theme::border, pc, 90), 200);
        drawText(c, FONT_XS, b.x + 7, b.y + 4, extra ? "FLEET (+ EDICT)" : po.name, theme::dim);
        drawTextAligned(c, FONT_LG, b.x, b.y + 1, b.w - 8, Align::Right, std::to_string(po.n + extra), pcolours::readable(pc));
        float tx = float(b.x + 14);
        const int ownShown = std::min(po.n, std::max(0, 7 - std::min(extra, 7)));
        for (int k = 0; k < ownShown; ++k) {
            cards::commandToken(c, pl.faction, pc, int(tx), b.y + 35, 18, 255, po.ship);
            tx += 20.f;
        }
        for (int k = 0; k < extra && k < 7; ++k) {
            const int q = edictOf[size_t(k)];
            cards::commandToken(c, g.players[size_t(q)].faction, colOf(g, q), int(tx), b.y + 35, 18, 255, false);
            tx += 20.f;
        }
        if (po.n > ownShown) drawText(c, FONT_XS, int(tx), b.y + 29, "+" + std::to_string(po.n - ownShown), theme::dim);
        y += 56;
    }
    drawText(c, FONT_XS, r.x + 12, y + 2, "REINFORCEMENTS", theme::dim);
    drawTextAligned(c, FONT_SMB, r.x, y, r.w - 12, Align::Right, std::to_string(reinf), rgb(236, 240, 250));
    y += 16;
    drawText(c, FONT_XS, r.x + 12, y, fitText(FONT_XS, std::to_string(onBoard) + " on the board", r.w - 24), theme::faint);
    y += 18;
    c.fillRect(r.x + 10, y, r.w - 20, 1, pc, 120);
    y += 6;
    // trade goods and commodities, side by side
    const int half = (r.w - 22) / 2;
    const Rect tg{r.x + 8, y, half, 54}, cm{r.x + 14 + half, y, half, 54};
    cutPanel(c, tg, 6, mix(rgb(12, 16, 29), theme::gold, 18), 245, theme::goldDim, 220);
    cutPanel(c, cm, 6, mix(rgb(12, 16, 29), theme::cyan, 14), 245, mix(theme::border, theme::cyan, 90), 220);
    drawText(c, FONT_XS, tg.x + 6, tg.y + 4, "TRADE GOODS", rgb(236, 200, 120));
    drawText(c, FONT_XS, cm.x + 6, cm.y + 4, "COMMODITIES", rgb(150, 210, 236));
    icons::draw(c, "trade_good", tg.x + 6, tg.y + 22, 22);
    icons::draw(c, "commodity", cm.x + 6, cm.y + 22, 22);
    drawTextAligned(c, FONT_LG, tg.x, tg.y + 21, tg.w - 8, Align::Right, std::to_string(pl.tradeGoods), rgb(255, 230, 170));
    drawTextAligned(c, FONT_LG, cm.x, cm.y + 21, cm.w - 8, Align::Right,
                    std::to_string(pl.commodities) + "/" + std::to_string(commodityValue(g, p)), rgb(190, 230, 250));
    y += 62;
    // hand counts (others see counts only)
    const int frags = int(pl.fragments.size());
    const std::string hand = std::to_string(pl.actionCards.size()) + " action cards \xC2\xB7 " + std::to_string(pl.notes.size()) + " notes";
    drawText(c, FONT_XS, r.x + 12, y, fitText(FONT_XS, hand, r.w - 24), theme::dim);
    y += 14;
    drawText(c, FONT_XS, r.x + 12, y, fitText(FONT_XS, std::to_string(frags) + " relic fragments", r.w - 24), theme::dim);
    (void)viewer;
}

// the play area's cards (playItems: notes in play with the alliances' commanders, relics, heroes, ...)
void drawPlay(Canvas& c, const Game& g, int p, int viewer, uint32_t pc, uint32_t now) {
    const Rect r = zoneRect(kZPlay);
    const std::vector<PlayItem> items = playItems(g, p, viewer);
    zoneFrame(c, r, "PLAY AREA", pc, items.empty() ? std::string() : std::to_string(items.size()) + " in play");
    if (items.empty()) {
        drawText(c, FONT_XS, r.x + 16, r.y + 38, "Nothing in play: relics, other players' notes, alliances and heroes land here.", theme::faint);
        return;
    }
    const int cw = 140, ch = 62;
    int x = r.x + 12;
    for (size_t i = 0; i < items.size(); ++i) {
        if (x + cw > r.x + r.w - 12) {
            drawText(c, FONT_SMB, x, r.y + 44, "+" + std::to_string(items.size() - i), theme::dim);
            break;
        }
        const PlayItem& it = items[i];
        const Rect cr{x, r.y + 24, cw, ch};
        cutPanel(c, cr, 6, rgb(12, 16, 29), it.dim ? 150 : 245, it.alliance ? theme::cyan : it.col, it.dim ? 110 : 220);
        int ix = 30;
        if (it.relic && artcard::has(artcard::Kind::Relic, it.relicIdx)) {  // (0.89.93) the relic's picture down the left
            artcard::picture(c, artcard::Kind::Relic, it.relicIdx, Rect{cr.x + 4, cr.y + 4, 40, ch - 8}, now, 255, it.dim);
            ix = 50;
        } else if (it.unit >= 0 && it.unit < kUnitTypes) {  // (0.90.02) a captured unit: its picture in its owner's colour, their emblem
            static const char* kArt[kUnitTypes] = {"unit/carrier", "unit/cruiser",  "unit/destroyer", "unit/dreadnought", "unit/fighter",
                                                   "unit/flagship", "unit/warsun",  "unit/infantry",  "unit/mech",        "unit/pds",
                                                   "unit/spacedock", "unit/flagship", nullptr};
            ix = 44;
            if (kArt[it.unit] && !icons::drawUnitArt(c, kArt[it.unit], float(cr.x + 23), float(cr.y + ch / 2 + 4), 34, 30, it.col))
                c.fillCircle(float(cr.x + 23), float(cr.y + ch / 2 + 4), 9.f, it.col);
            if (it.faction >= 0) drawFactionIcon(c, it.faction, cr.x + 4, cr.y + 4, 14, 255);
        } else if (it.faction >= 0) drawFactionIcon(c, it.faction, cr.x + 6, cr.y + 6, 20, it.dim ? 110 : 255);
        else if (it.legendary) {  // (0.91.12, owner 2026-12-08: "place the legend icon on the card") - it showed the relic mark
            icons::draw(c, "legendary_complete", cr.x + 4, cr.y + 6, 24, it.dim ? 110 : 255);
            ix = 34;
        } else icons::draw(c, it.device ? "frontier" : "relic", cr.x + 6, cr.y + 6, 20, it.dim ? 110 : 255, it.device ? it.col : 0xE2E6F0u);
        drawText(c, FONT_XS, cr.x + ix, cr.y + 6, fitText(FONT_XS, it.name, cw - ix - 6), it.dim ? theme::faint : it.alliance ? rgb(170, 225, 250) : rgb(240, 242, 250));
        wrapped(c, FONT_XS, cr.x + ix, cr.y + 20, cw - ix - 6, it.kind, theme::dim, 2);
        x += cw + 8;
    }
}

// the table's surface: dark, a faint hex grid in the player's colour (it recedes with the table)
constexpr int kFloor = 104;  // (the PC interface: the holodeck's floor, squares in table units - the same lines run on past the table)
void drawSurface(Canvas& c, uint32_t pc) {
    if (holo::on()) {
        c.fillRect(0, 0, kTW, kTH, rgb(4, 9, 16));
        for (int x = 0; x <= kTW; x += kFloor) c.vline(x, 0, kTH, holo::tint(), 44);
        for (int y = 0; y <= kTH; y += kFloor) c.hline(0, kTW, y, holo::tint(), 44);
        return;
    }
    c.fillRect(0, 0, kTW, kTH, rgb(6, 8, 16));
    const float s = 22.f, hh = s * 0.8660254f;
    for (int row = -1; row * hh < kTH + hh; ++row)
        for (int col = -1; col * s * 1.5f < kTW + s; ++col) {
            const float cx = float(col) * s * 1.5f, cy = float(row) * hh * 2.f + ((col & 1) ? hh : 0.f);
            for (int k = 0; k < 3; ++k) {
                const float a0 = 1.0471976f * float(k), a1 = a0 + 1.0471976f;
                c.line(cx + s * std::cos(a0), cy + s * std::sin(a0), cx + s * std::cos(a1), cy + s * std::sin(a1), pc, 1.f, 16);
            }
        }
    // darker toward the rim
    for (int i = 0; i < 14; ++i) c.frameRect(i * 3, i * 3, kTW - i * 6, kTH - i * 6, rgb(0, 0, 0), 3, 70 - i * 5);
}

// ------------------------------------------------------------------ perspective
struct Homog {
    double m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    void apply(double u, double v, double& x, double& y) const {
        const double w = m[6] * u + m[7] * v + m[8];
        x = (m[0] * u + m[1] * v + m[2]) / w;
        y = (m[3] * u + m[4] * v + m[5]) / w;
    }
};
// the homography taking the 4 points s[] (u, v pairs) onto d[] (x, y pairs)
Homog solve(const double s[8], const double d[8]) {
    double A[8][9] = {};
    for (int i = 0; i < 4; ++i) {
        const double u = s[2 * i], v = s[2 * i + 1], x = d[2 * i], y = d[2 * i + 1];
        double* r0 = A[2 * i];
        double* r1 = A[2 * i + 1];
        r0[0] = u, r0[1] = v, r0[2] = 1, r0[6] = -u * x, r0[7] = -v * x, r0[8] = x;
        r1[3] = u, r1[4] = v, r1[5] = 1, r1[6] = -u * y, r1[7] = -v * y, r1[8] = y;
    }
    for (int col = 0; col < 8; ++col) {
        int piv = col;
        for (int r = col + 1; r < 8; ++r)
            if (std::fabs(A[r][col]) > std::fabs(A[piv][col])) piv = r;
        for (int k = 0; k < 9; ++k) std::swap(A[col][k], A[piv][k]);
        for (int r = 0; r < 8; ++r) {
            if (r == col || A[col][col] == 0) continue;
            const double f = A[r][col] / A[col][col];
            for (int k = col; k < 9; ++k) A[r][k] -= f * A[col][k];
        }
    }
    Homog h;
    for (int i = 0; i < 8; ++i) h.m[i] = A[i][i] != 0 ? A[i][8] / A[i][i] : 0;
    h.m[8] = 1;
    return h;
}
Homog inverse(const Homog& h) {
    const double* a = h.m;
    const double det = a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);
    Homog r;
    r.m[0] = (a[4] * a[8] - a[5] * a[7]) / det;
    r.m[1] = (a[2] * a[7] - a[1] * a[8]) / det;
    r.m[2] = (a[1] * a[5] - a[2] * a[4]) / det;
    r.m[3] = (a[5] * a[6] - a[3] * a[8]) / det;
    r.m[4] = (a[0] * a[8] - a[2] * a[6]) / det;
    r.m[5] = (a[2] * a[3] - a[0] * a[5]) / det;
    r.m[6] = (a[3] * a[7] - a[4] * a[6]) / det;
    r.m[7] = (a[1] * a[6] - a[0] * a[7]) / det;
    r.m[8] = (a[0] * a[4] - a[1] * a[3]) / det;
    return r;
}

// Draw src's pixels [sx0, sx1) x [sy0, sy1) onto dst through `toDst` (src pixels -> dst pixels), bilinear.
void warp(Canvas& dst, const Canvas& src, const Homog& toDst, double sx0, double sy0, double sx1, double sy1, int alpha = 255) {
    double bx0 = 1e9, by0 = 1e9, bx1 = -1e9, by1 = -1e9;
    const double cu[4] = {sx0, sx1, sx1, sx0}, cv[4] = {sy0, sy0, sy1, sy1};
    for (int i = 0; i < 4; ++i) {
        double x, y;
        toDst.apply(cu[i], cv[i], x, y);
        bx0 = std::min(bx0, x), by0 = std::min(by0, y), bx1 = std::max(bx1, x), by1 = std::max(by1, y);
    }
    const int W = dst.pw(), H = dst.ph(), SW = src.pw(), SH = src.ph();
    const int x0 = std::max(0, int(std::floor(bx0))), x1 = std::min(W, int(std::ceil(bx1)) + 1);
    const int y0 = std::max(0, int(std::floor(by0))), y1 = std::min(H, int(std::ceil(by1)) + 1);
    const Homog inv = inverse(toDst);
    const uint32_t* sp = src.pixels();
    uint32_t* dp = dst.pixels();
    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px) {
            double u, v;
            inv.apply(px + 0.5, py + 0.5, u, v);
            if (u < sx0 || u >= sx1 || v < sy0 || v >= sy1) continue;
            u -= 0.5, v -= 0.5;
            int iu = int(std::floor(u)), iv = int(std::floor(v));
            const int fu = int((u - iu) * 256.0), fv = int((v - iv) * 256.0);
            const int u0 = std::clamp(iu, 0, SW - 1), u1 = std::clamp(iu + 1, 0, SW - 1);
            const int v0 = std::clamp(iv, 0, SH - 1), v1 = std::clamp(iv + 1, 0, SH - 1);
            const uint32_t a = sp[v0 * SW + u0], b = sp[v0 * SW + u1], cc = sp[v1 * SW + u0], d = sp[v1 * SW + u1];
            const uint32_t top = mix(a, b, fu), bot = mix(cc, d, fu);
            uint32_t& o = dp[py * W + px];
            o = mix(o, mix(top, bot, fv), alpha);
        }
}

// where the table sits on the screen (game units): its four corners, far edge narrower
struct Placement {
    double corners[8];  // TL, TR, BR, BL (x, y)
};
Placement placement(const Canvas& c) {
    const double W = c.width(), cx = W / 2.0;
    const double bw = std::min(W - 14.0, 836.0), tw = bw * 0.74, yt = 66.0, yb = 432.0;
    return {{cx - tw / 2, yt, cx + tw / 2, yt, cx + bw / 2, yb, cx - bw / 2, yb}};
}
// table units -> screen game units
Homog tableToScreen(const Canvas& c) {
    const Placement pl = placement(c);
    const double s[8] = {0, 0, kTW, 0, kTW, kTH, 0, kTH};
    return solve(s, pl.corners);
}

void quadOf(const Homog& h, Rect r, float xs[4], float ys[4]) {
    const double u[4] = {double(r.x), double(r.x + r.w), double(r.x + r.w), double(r.x)};
    const double v[4] = {double(r.y), double(r.y), double(r.y + r.h), double(r.y + r.h)};
    for (int i = 0; i < 4; ++i) {
        double x, y;
        h.apply(u[i], v[i], x, y);
        xs[i] = float(x), ys[i] = float(y);
    }
}

// table units -> dst pixels, given table units -> screen game units
Homog toPixels(const Canvas& dst, const Homog& h, double srcScale) {
    // scale src pixels -> table units (1 / srcScale), then h, then game units -> pixels (dst scale, view offset)
    Homog r = h;
    const double s = dst.scale(), ox = dst.viewX();
    for (int k = 0; k < 3; ++k) {
        r.m[0 + k] = (h.m[0 + k] + ox * h.m[6 + k]) * s;
        r.m[3 + k] = h.m[3 + k] * s;
        r.m[6 + k] = h.m[6 + k];
    }
    for (int row = 0; row < 3; ++row) {  // columns 0 and 1 take src pixels: divide by the src scale
        r.m[row * 3 + 0] /= srcScale;
        r.m[row * 3 + 1] /= srcScale;
    }
    return r;
}
// ------------------------------------------------------------------ the flat table, drawn once per player shown
// (0.92) the Obsidian side of a Firmament player who has not turned: their plots stay face down for everyone else
bool plotsDown = false;
// (0.91.21) whether p's table has the Faction pieces corner: tokens, dice or cards of their own (as the abilities' card), or a
// Blue Reverie superweapon's cards
bool piecesShown(const Game& g, int p, int viewer) {
    const Player& pl = g.players[size_t(p)];
    return !pieces::of(g, p, viewer, plotsDown).empty() || brBelkosea(g, p) || pl.swCards || pl.swPurged;
}

// (0.91.21, owner 2026-12-13) the faction pieces on the table, as the pieces themselves (the tray of the faction sheet)
void drawPiecesZone(Canvas& c, const Game& g, int p, int viewer, uint32_t pc, uint32_t now) {
    if (!piecesShown(g, p, viewer)) return;
    const Rect r = zoneRect(kZPieces);
    zoneFrame(c, r, "FACTION PIECES", pc);
    const std::vector<pieces::Group> pcs = pieces::of(g, p, viewer, plotsDown);
    const Rect t{r.x + 8, r.y + 22, r.w - 16, r.h - 28};
    if (!pcs.empty()) pieces::drawTray(c, pcs, t, now, false, "");
    else {  // (a superweapon's cards: no pieces to draw, the large view has them)
        const Player& pl = g.players[size_t(p)];
        drawText(c, FONT_XS, t.x + 4, t.y + 6, fitText(FONT_XS, "Superweapon cards", t.w - 8), theme::gold);
        drawText(c, FONT_XS, t.x + 4, t.y + 22, fitText(FONT_XS, std::to_string(pl.swCards) + " held \xC2\xB7 " + std::to_string(pl.swPurged) + " purged", t.w - 8),
                 theme::dim);
    }
}

std::unique_ptr<Canvas> renderFlat(const Canvas& screen, const Game& g, int p, int viewer, uint32_t now, double& scale) {
    // the near edge shown about 1:1
    scale = std::max(1.0, double(screen.scale()) * (std::min(screen.width() - 14.0, 836.0) / kTW));
    std::unique_ptr<Canvas> f(new Canvas(kTW, kTH, float(scale)));
    Canvas& c = *f;
    const uint32_t pc = holo::on() ? holo::tint() : colOf(g, p);
    drawSurface(c, pc);
    const bool tf = tfOn(g);  // (0.89.2) the kings' table
    if (tf) drawTfAbilities(c, g, p, viewer, pc);
    else drawTech(c, g, p, pc);
    drawPlanets(c, g, p, pc);
    if (tf) drawTfLeaders(c, g, p, viewer, pc);
    else drawLeaders(c, g, p, pc);
    drawUnits(c, g, p, pc);
    if (tf) drawTfKing(c, g, p, pc);
    else drawAbilities(c, g, p, pc);
    drawTokens(c, g, p, viewer, pc);
    drawPlay(c, g, p, viewer, pc, now);
    drawPiecesZone(c, g, p, viewer, pc, now);
    return f;
}

// ------------------------------------------------------------------ the screen around the table
void drawHeader(Canvas& c, const Game& g, int p, int viewer, uint32_t now, int* playerHit, const std::string& side = "") {
    const int W = c.width();
    const Player& pl = g.players[size_t(p)];
    const uint32_t pc = colOf(g, p);
    if (holo::on()) {
        holo::metal(c, Rect{0, 0, W, 52});
    } else {
        c.fillRect(0, 0, W, 52, rgb(4, 6, 12), 210);
        c.fillRect(0, 51, W, 1, pc, 160);
    }
    if (portraits::has(pl.faction)) {
        c.fillRect(10, 5, 42, 42, portraits::backdrop(pl.faction));
        portraits::draw(c, pl.faction, 10, 5, 42, now);
        c.frameRect(10, 5, 42, 42, pc, 1, 220);
    } else {
        drawFactionIcon(c, pl.faction, 12, 7, 38);
    }
    const int nameW = drawText(c, FONT_LG, 62, 5, fitText(FONT_LG, kFactions[pl.faction].name, W - 470), rgb(250, 250, 255));
    std::string who = p == viewer ? "You" : isBot(g, p) ? "Computer player" : playerName(g, p);
    who += std::string(" \xC2\xB7 ") + pcolours::info(pl.color).name;
    if (p == g.speaker) who += " \xC2\xB7 speaker";
    if (tfOn(g) && p == g.tf.tyrant) who += " \xC2\xB7 tyrant";  // (0.89.0) Twilight's Fall
    if (pl.eliminated) who += " \xC2\xB7 eliminated";
    if (!side.empty()) who += " \xC2\xB7 " + side;  // (0.92) the Firmament's other side
    drawText(c, FONT_SM, 63, 30, who, side.empty() ? mix(theme::dim, pc, 60) : theme::gold);
    // the strategy cards held this round (used ones dimmed)
    int sx = 62 + std::max(nameW, textWidth(FONT_SM, who)) + 18;
    for (int8_t cd : pl.cards) {
        const bool used = (pl.cardsUsed >> cd) & 1;
        cards::strategy(c, cd, sx, 8, 30, used ? 110 : 255);
        sx += 34;
    }
    // victory points
    const int vx = W - 14 - g.numPlayers * 22 - 120;
    drawTextAligned(c, FONT_XL, vx - 90, 4, 90, Align::Right, std::to_string(pl.vp), theme::gold);
    drawText(c, FONT_SM, vx + 4, 10, "/ " + std::to_string(g.vpGoal), theme::goldDim);
    drawText(c, FONT_XS, vx + 4, 28, "VICTORY POINTS", theme::goldDim);
    // every player's table (L1 / R1, or a click on the emblem)
    int x = W - 14 - g.numPlayers * 22;
    drawTextAligned(c, FONT_XS, x - 2, 34, g.numPlayers * 22, Align::Center, keyText("L1 / R1  other players"), theme::faint);
    for (int q = 0; q < g.numPlayers; ++q) {
        const bool on = q == p;
        if (on) c.fillRoundRect(x - 2, 6, 22, 24, 5, colOf(g, q), 90);
        drawFactionIcon(c, g.players[size_t(q)].faction, x, 8, 18, on ? 255 : 120);
        if (on) c.frameRoundRect(x - 2, 6, 22, 24, 5, colOf(g, q), 1, 255);
        // (0.88.3: a click only - pointing at an emblem used to switch players, and a click also opened the area)
        if (playerHit) hits::addAction(Rect{x - 2, 6, 22, 24}, [playerHit, q] { *playerHit = q; }, hits::Light::Box);
        x += 22;
    }
}

void drawBackground(Canvas& c) {
    drawSpaceBackground(c, false);
    c.fillRect(0, 0, c.width(), c.height(), rgb(0, 0, 0), holo::on() ? 90 : 120);
    if (!holo::on()) return;
    // the floor's lines, to the horizon and past the table on every side
    const Homog h = tableToScreen(c);
    auto at = [&](double u, double v, float& x, float& y) {
        double a, b;
        h.apply(u, v, a, b);
        x = float(a), y = float(b);
    };
    const int vFar = -7 * kFloor, vNear = kTH + kFloor;
    for (int k = -14; k * kFloor <= kTW + 14 * kFloor; ++k) {
        float x0, y0, x1, y1;
        at(k * kFloor, vFar, x0, y0);
        at(k * kFloor, vNear, x1, y1);
        c.line(x0, y0, x1, y1, holo::tint(), 1.f, 40);
    }
    for (int v = vFar; v <= vNear; v += kFloor) {
        float x0, y0, x1, y1;
        at(-14 * kFloor, v, x0, y0);
        at(kTW + 14 * kFloor, v, x1, y1);
        c.line(x0, y0, x1, y1, holo::tint(), 1.f, 40);
    }
    for (int i = 0; i < 40; ++i) c.fillRect(0, 52 + i, c.width(), 1, rgb(3, 6, 12), 235 - i * 6);  // (into the dark)
}

// the flat table onto the screen in perspective, with the slab's front face and the rim
void paintTable(Canvas& c, const Canvas& flat, double flatScale, uint32_t pc) {
    const Homog h = tableToScreen(c);
    const Placement pl = placement(c);
    if (holo::on()) {  // (light, not a slab: it rises from the projector at the foot)
        const float cx = float(c.width()) / 2.f, ex = std::min(250.f, float(c.width()) * 0.32f), ey = float(c.height()) - 34.f;
        const float xs[4] = {float(pl.corners[6]) + 40.f, float(pl.corners[4]) - 40.f, cx + ex * 0.7f, cx - ex * 0.7f};
        const float ys[4] = {float(pl.corners[7]) - 60.f, float(pl.corners[5]) - 60.f, ey, ey};
        c.fillPolygon(xs, ys, 4, holo::tint(), 26);
        warp(c, flat, toPixels(c, h, flatScale), 0, 0, flat.pw(), flat.ph(), 236);
        const int bx = int(cx - ex), bw = int(ex * 2.f), by = int(ey);
        c.fillRect(bx, by, bw, 5, rgb(86, 96, 110));
        c.fillRect(bx, by + 4, bw, 1, rgb(30, 36, 46));
        c.fillRect(bx + bw / 8, by + 1, bw * 3 / 4, 2, holo::tint());
        c.fillRect(bx + bw / 8 - 6, by - 1, bw * 3 / 4 + 12, 6, holo::tint(), 50);
        return;
    }
    {
        const float xs[4] = {float(pl.corners[6]), float(pl.corners[4]), float(pl.corners[4]) - 3.f, float(pl.corners[6]) + 3.f};
        const float ys[4] = {float(pl.corners[7]), float(pl.corners[5]), float(pl.corners[5]) + 9.f, float(pl.corners[7]) + 9.f};
        c.fillPolygon(xs, ys, 4, rgb(14, 18, 30));
        c.line(xs[2], ys[2], xs[3], ys[3], pc, 1.f, 90);
    }
    warp(c, flat, toPixels(c, h, flatScale), 0, 0, flat.pw(), flat.ph());
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4;
        c.line(float(pl.corners[2 * i]), float(pl.corners[2 * i + 1]), float(pl.corners[2 * j]), float(pl.corners[2 * j + 1]), pc, 1.4f, 150);
    }
}

// the highlighted zone, lifted off the table (liftK 0..1) with a pulsing glow
void paintLift(Canvas& c, const Canvas& flat, double flatScale, uint32_t pc, int zone, float liftK, uint32_t now) {
    const Homog h = tableToScreen(c);
    const Rect zr = zoneRect(zone);
    float xs[4], ys[4];
    quadOf(h, zr, xs, ys);
    c.fillPolygon(xs, ys, 4, rgb(0, 0, 0), int(150 * liftK));
    const float pulse = 0.5f + 0.5f * std::sin(float(now % 1800u) / 1800.f * 6.2831853f);
    float mx = 0, my = 0;
    for (int i = 0; i < 4; ++i) mx += xs[i] / 4.f, my += ys[i] / 4.f;
    double d[8];
    for (int i = 0; i < 4; ++i) {
        d[2 * i] = mx + (xs[i] - mx) * (1.0 + 0.018 * liftK);
        d[2 * i + 1] = my + (ys[i] - my) * (1.0 + 0.018 * liftK) - 8.0 * liftK;
    }
    const double s[8] = {double(zr.x), double(zr.y), double(zr.x + zr.w), double(zr.y), double(zr.x + zr.w), double(zr.y + zr.h),
                         double(zr.x), double(zr.y + zr.h)};
    const Homog lift = solve(s, d);
    warp(c, flat, toPixels(c, lift, flatScale), zr.x * flatScale, zr.y * flatScale, (zr.x + zr.w) * flatScale, (zr.y + zr.h) * flatScale);
    for (int k = 4; k >= 1; --k)
        for (int i = 0; i < 4; ++i) {
            const int j = (i + 1) % 4;
            c.line(float(d[2 * i]), float(d[2 * i + 1]), float(d[2 * j]), float(d[2 * j + 1]), pc, float(k) * 2.2f, int((18.f + 22.f * pulse) / float(k) * 2.f));
        }
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4;
        c.line(float(d[2 * i]), float(d[2 * i + 1]), float(d[2 * j]), float(d[2 * j + 1]), mix(pc, rgb(255, 255, 255), 110), 1.6f, 255);
    }
}

bool inQuad(const float xs[4], const float ys[4], float x, float y) {
    bool in = false;
    for (int i = 0, j = 3; i < 4; j = i++)
        if (((ys[i] > y) != (ys[j] > y)) && (x < (xs[j] - xs[i]) * (y - ys[i]) / (ys[j] - ys[i]) + xs[i])) in = !in;
    return in;
}

// the zone next to z in a direction on the table (dx, dy: -1 / 0 / 1); pieces: the Faction pieces corner is there (0.91.21)
int neighbour(int z, int dx, int dy, bool pieces) {
    switch (z) {
        case kZTech: return dx > 0 ? kZPlanets : dy > 0 ? kZUnits : dx < 0 ? kZLeaders : z;
        case kZPlanets: return dx < 0 ? kZTech : dy > 0 ? kZAbilities : dx > 0 ? kZTokens : z;
        case kZLeaders: return dx > 0 ? kZUnits : dy < 0 ? kZTech : dy > 0 ? kZPlay : z;
        case kZUnits: return dx < 0 ? kZLeaders : dx > 0 ? kZAbilities : dy < 0 ? kZTech : dy > 0 ? kZPlay : z;
        case kZAbilities: return dx < 0 ? kZUnits : dx > 0 ? kZTokens : dy < 0 ? kZPlanets : dy > 0 ? kZPlay : z;
        case kZTokens: return dx < 0 ? kZAbilities : dy < 0 ? kZPlanets : dy > 0 ? (pieces ? kZPieces : kZPlay) : z;
        case kZPlay: return dy < 0 ? kZUnits : dx < 0 ? kZLeaders : dx > 0 ? (pieces ? kZPieces : kZTokens) : z;
        case kZPieces: return dx < 0 ? kZPlay : dy < 0 ? kZTokens : z;
    }
    return z;
}

// ------------------------------------------------------------------ the zones opened: what each one lists
// One thing the cursor can stop on in an open zone (its card is drawn by the zone; the strip under them says it in full).
struct Item {
    int kind = 0;  // per zone (see build)
    int id = -1;
    std::string title, sub, text;
    bool dim = false;
};
enum ItemKind { kItLeader, kItUnit, kItForces, kItBreak, kItTech, kItTechLater, kItPlanet, kItAbility, kItNote, kItSpecial, kItPieces,
                kItPlay, kItSecret, kItSecretHidden, kItPublic,
                kItTf, kItTfDown };  // (0.89.2) a Twilight's Fall card (id = deck * 1000 + card) / another player's face-down one

std::string techKind(int t) {
    const TechDef& d = kTechs[t];
    std::string kind = d.unitUpgrade ? "Unit upgrade" : d.color == TechColor::None ? "Faction technology" : colorName(d.color);
    if (d.faction >= 0 && d.color != TechColor::None) kind += " \xC2\xB7 faction";
    int req = d.req[0] + d.req[1] + d.req[2] + d.req[3];
    if (req) {
        static const char* kCol[4] = {"blue", "green", "red", "yellow"};
        std::string r;
        for (int k = 0; k < 4; ++k)
            if (d.req[k]) r += (r.empty() ? "" : ", ") + std::to_string(d.req[k]) + " " + kCol[k];
        kind += " \xC2\xB7 needs " + r;
    }
    return kind;
}

std::vector<Item> buildItems(const Game& g, int p, int viewer, int zone) {
    std::vector<Item> v;
    const Player& pl = g.players[size_t(p)];
    if (tfOn(g) && (zone == kZTech || zone == kZLeaders || zone == kZAbilities)) {  // (0.89.2) the kings' table
        auto add = [&](int deck) {
            for (const TfView& t : tfViews(g, p, viewer, deck)) {
                if (t.faceDown) {
                    v.push_back(Item{kItTfDown, deck * 1000, std::string("Face down"), std::string("A secret ") + tfDeckName(TfDeck(deck)) + " card",
                                     "The Veiled Heart variant: only its owner sees it until it is revealed.", true});
                    continue;
                }
                const int o = tfCardOrigin(TfDeck(deck), t.card);
                std::string kind = deck == 0 && int(kTfAbilities[t.card].color) >= 0 && int(kTfAbilities[t.card].color) < 4
                                       ? std::string(colorName(kTfAbilities[t.card].color)) + " ability"
                                       : std::string(deck == 1 ? "Unit upgrade" : deck == 2 ? "Genome (agent)" : deck == 3 ? "Paradigm (hero)" : "Ability");
                if (o >= 0) kind += std::string(" \xC2\xB7 ") + factionShortName(o);
                if (t.hidden) kind += " \xC2\xB7 face down (only you see it)";
                if (t.exhausted) kind += " \xC2\xB7 exhausted";
                std::string text = tfCardText(TfDeck(deck), t.card);
                if (deck == 1 && t.card >= 0) text = std::string(unitTypeName(kTfUpgrades[t.card].type)) + ". " + text;
                v.push_back(Item{kItTf, deck * 1000 + t.card, tfCardName(TfDeck(deck), t.card), kind, text, t.exhausted || t.hidden});
            }
        };
        if (zone == kZTech) add(0), add(1);
        if (zone == kZLeaders) add(2), add(3);
        if (zone == kZAbilities) {
            const int f = pl.faction;
            for (int16_t u : kFactions[f].units)
                if (u >= 0 && (kUnits[u].type == UnitType::Flagship || kUnits[u].type == UnitType::Mech)) {
                    const char* ab = unitAbilityText(u);
                    v.push_back(Item{kItAbility, u, kUnits[u].name, kUnits[u].type == UnitType::Flagship ? "The king's flagship" : "The king's mech",
                                     ab && *ab ? ab : "No special ability."});
                }
            v.push_back(Item{kItSpecial, -1, "Commodities", "On the king's sheet",
                             std::to_string(commodityValue(g, p)) + " - the most commodities this king can hold. Their own commodities are "
                             "worth nothing to them: they trade them to other players, who get trade goods."});
        }
        return v;
    }
    switch (zone) {
        case kZLeaders:
            for (const LeaderView& lv : leadersOf(g, p)) {
                Item it{kItLeader, lv.leader, kLeaders[lv.leader].name, leaderTypeName(lv.type), leaderText(lv.leader)};
                v.push_back(it);
            }
            break;
        case kZUnits:
            for (UnitType t : kGrid) {
                if (t == UnitType::Count) {
                    v.push_back(Item{kItForces, -1, "On the board", "Everything this player has out", ""});
                    continue;
                }
                const UnitDef& u = shownUnit(g, p, t);
                v.push_back(Item{kItUnit, int(t), u.name, unitTypeName(t), ""});
            }
            break;
        case kZTech: {
            if (btcard::has(g, p)) {  // (owner: the breakthrough stays with the technology cards)
                const BreakthroughDef* bd = breakthroughOf(kFactions[pl.faction].key);
                v.push_back(Item{kItBreak, -1, bd ? bd->name : "Breakthrough", "Breakthrough \xC2\xB7 " + btcard::statusLine(g, p, viewer),
                                 bd ? std::string(bd->text) + "  " + btcard::synergyLine(pl.faction) : std::string()});
            }
            std::vector<int> mine(pl.techs.begin(), pl.techs.end());
            std::sort(mine.begin(), mine.end(), [](int a, int b) {  // by colour, unit upgrades last
                auto key = [](int t) { return kTechs[t].unitUpgrade ? 9 : int(kTechs[t].color) + 1; };
                return key(a) != key(b) ? key(a) < key(b) : std::strcmp(kTechs[a].name, kTechs[b].name) < 0;
            });
            for (int t : mine) {
                const bool ex = std::find(pl.exhaustedTechs.begin(), pl.exhaustedTechs.end(), int16_t(t)) != pl.exhaustedTechs.end();
                v.push_back(Item{kItTech, t, kTechs[t].name, techKind(t) + (ex ? " \xC2\xB7 exhausted" : ""), techSummary(t), ex});
            }
            for (int t = 0; t < kTechCount; ++t)  // the faction's own not researched yet
                if (kTechs[t].faction == pl.faction && !pl.hasTech(t))
                    v.push_back(Item{kItTechLater, t, kTechs[t].name, techKind(t) + " \xC2\xB7 not researched", techSummary(t), true});
            break;
        }
        case kZPlanets:
            for (int x : controlledPlanets(g, p)) {
                const PlanetState& st = g.planets[size_t(x)];
                const PlanetDef& d = kPlanets[st.def];
                std::string sub = std::to_string(planetResources(g, x)) + " resources, " + std::to_string(planetInfluence(g, x)) + " influence";
                if (d.trait != Trait::None) {
                    static const char* kTrait[4] = {"", "cultural", "hazardous", "industrial"};
                    sub += std::string(" \xC2\xB7 ") + kTrait[int(d.trait)];
                    if (d.trait2 != Trait::None) sub += std::string(" + ") + kTrait[int(d.trait2)];
                }
                const int sk = planetSkips(g, x);
                for (int k = 0; k < 4; ++k)
                    if ((sk >> k) & 1) sub += std::string(" \xC2\xB7 ") + colorName(TechColor(k)) + " skip";
                if (st.exhausted) sub += " \xC2\xB7 exhausted";
                std::string text;
                if (isLegendaryPlanet(g, x) && *legendaryName(st.def))
                    text = std::string(legendaryName(st.def)) + (st.abilityExhausted ? " (exhausted): " : ": ") + legendaryText(st.def);
                for (int16_t a : st.attachments) text += (text.empty() ? "" : "  ") + std::string("Attached: ") + kExploreCards[a].name + ".";
                if (isHomePlanet(g, x)) text += (text.empty() ? "" : "  ") + std::string("A home planet.");
                else if (st.system >= 0 && std::string(g.systems[size_t(st.system)].d().name) != d.name)
                    text += (text.empty() ? "" : "  ") + std::string("In the ") + g.systems[size_t(st.system)].d().name + " system.";
                text += (text.empty() ? "" : "  ") +
                        std::string(st.exhausted ? "Exhausted: it readies in the status phase." : "Ready: it can be spent this round.");
                v.push_back(Item{kItPlanet, x, d.name, sub, text, st.exhausted});
            }
            break;
        case kZAbilities: {
            const int f = pl.faction;
            for (int i = 0; i < 3; ++i)
                if (kFactionInfo[f].abilities[i]) v.push_back(Item{kItAbility, i, kFactionInfo[f].abilities[i], "Faction ability", abilityText(f, i)});
            for (int type : {kNoteFaction, kNoteFaction2, kNoteFaction3, kNoteFaction4})  // the faction's own notes (the Alliance is everyone's)
                if (*factionNoteName(f, type)) v.push_back(Item{kItNote, type, factionNoteName(f, type), "Faction promissory note", factionNoteText(f, type)});
            std::string label, value;
            factionSpecialLine(g, p, viewer, label, value);
            const std::string ev = factionEventsLine(g, p);
            if (!label.empty() || !ev.empty())
                v.push_back(Item{kItSpecial, -1, label.empty() ? std::string("Galactic events") : label, "On this faction's sheet",
                                 value + (ev.empty() ? "" : (value.empty() ? "" : "  \xC2\xB7  ") + ev)});
            if (!pieces::of(g, p, viewer, plotsDown).empty() || brBelkosea(g, p) || pl.swCards || pl.swPurged)
                v.push_back(Item{kItPieces, -1, "Faction pieces", keyText("A: see them large"), "This faction's own tokens and cards."});
            break;
        }
        case kZPlay: {
            int i = 0;
            for (const PlayItem& it : playItems(g, p, viewer)) v.push_back(Item{kItPlay, i++, it.name, it.kind, it.text, it.dim});
            // the objectives: scored ones face up in front of the player; secrets held only to their owner (or Search Warrant)
            for (int16_t o : pl.scored) {
                const bool secret = scoredAsSecret(g, p, o);
                v.push_back(Item{secret ? kItSecret : kItPublic, o, kObjectives[o].name,
                                 std::string(secret ? "Secret objective, scored" : kObjectives[o].kind == 2 ? "Stage II public objective, scored"
                                                                                                            : "Stage I public objective, scored") +
                                     " \xC2\xB7 " + std::to_string(kObjectives[o].points) + " VP",
                                 objectiveSummary(o)});
            }
            const bool warrant = lawOwner(g, "warrant") == p || (absolLaw(g, "absol_warrant") && absolLaw(g, "absol_warrant")->owner == p);
            if (p == viewer || viewer < 0 || warrant) {
                for (int16_t o : pl.secrets)
                    v.push_back(Item{kItSecret, o, kObjectives[o].name, std::string("Secret objective, held") + (p == viewer ? "" : " (Search Warrant)"),
                                     objectiveSummary(o), true});
            } else if (!pl.secrets.empty()) {
                v.push_back(Item{kItSecretHidden, int(pl.secrets.size()), std::to_string(pl.secrets.size()) + " secret objective" + (pl.secrets.size() == 1 ? "" : "s"),
                                 "Held face down", "Only their player sees them until they are scored."});
            }
            break;
        }
        default: break;
    }
    return v;
}

// a technology tile with its name, kind and prerequisites (as on the Technology screen)
void techCard(Canvas& c, int t, Rect r, int alpha, bool exhausted, bool sel) {
    const TechDef& d = kTechs[t];
    const uint32_t tc = techColor(t);
    const bool colored = !d.unitUpgrade && d.color != TechColor::None;
    cards::techTile(c, t, r, alpha);
    c.fillRoundRect(r.x, r.y, 5, r.h, 3, tc, alpha);
    const int x = r.x + 14, w = r.w - (colored ? 56 : 22);
    std::vector<std::string> lines = wrapText(FONT_SMB, d.name, w);
    int y = r.y + 6;
    for (size_t k = 0; k < lines.size() && k < (r.h >= 60 ? 2u : 1u); ++k, y += 16) drawText(c, FONT_SMB, x, y, lines[k], theme::text, alpha);
    if (r.h >= 50) {
        std::string kind = d.unitUpgrade ? "Unit upgrade" : d.color == TechColor::None ? "Faction" : colorName(d.color);
        if (d.faction >= 0) kind += " \xC2\xB7 faction";
        drawText(c, FONT_XS, x, r.y + r.h - 34, kind, shade(tc, 0.85f), alpha);
    }
    int px = x;
    for (int k = 0; k < 4; ++k)
        for (int n = 0; n < d.req[k]; ++n) {
            drawSkipIcon(c, TechColor(k), px, r.y + r.h - 19, 13, alpha);
            px += 14;
        }
    if (exhausted) drawTextAligned(c, FONT_XS, r.x, r.y + r.h - 19, r.w - 8 - (colored ? r.h * 9 / 10 : 0), Align::Right, "exhausted", rgb(240, 160, 60), alpha);
    if (sel) c.frameRoundRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 8, rgb(255, 255, 255), 2);
}

// the open zone's layout: where each item's card goes (P = the panel), and whether the strip under them is used
struct OpenLayout {
    std::vector<Rect> rects;
    bool strip = false;
    Rect stripR{};
};
OpenLayout layoutItems(Rect P, int zone, const std::vector<Item>& items) {
    OpenLayout L;
    const int top = P.y + 50, left = P.x + 16, width = P.w - 32, stripH = 78;
    const int n = int(items.size());
    auto grid = [&](int first, int count, int cols, int y0, int y1, int gap, int maxH) {
        if (count <= 0) return y0;
        cols = std::max(1, cols);
        const int rows = (count + cols - 1) / cols;
        const int cw = (width - gap * (cols - 1)) / cols;
        const int ch = std::max(30, std::min(maxH, (y1 - y0 - gap * (rows - 1)) / rows));
        for (int i = 0; i < count; ++i) L.rects[size_t(first + i)] = Rect{left + (i % cols) * (cw + gap), y0 + (i / cols) * (ch + gap), cw, ch};
        return y0 + rows * (ch + gap);
    };
    L.rects.assign(size_t(n), Rect{});
    if (!items.empty() && (items[0].kind == kItTf || items[0].kind == kItTfDown)) {  // (0.89.2) Twilight's Fall cards: tiles + the strip
        L.strip = true;
        grid(0, n, n > 12 ? 5 : 4, top, P.y + P.h - 16 - stripH - 8, 8, 64);
        L.stripR = Rect{left, P.y + P.h - 16 - stripH, width, stripH};
        return L;
    }
    switch (zone) {
        case kZLeaders: grid(0, n, std::max(1, n), top, P.y + P.h - 16, 12, 400); break;
        case kZUnits:
            L.strip = true;
            grid(0, n, 6, top, P.y + P.h - 16 - stripH - 8, 8, 200);
            break;
        case kZTech: {
            L.strip = true;
            int nb = 0;
            while (nb < n && items[size_t(nb)].kind == kItBreak) ++nb;
            const int cols = n - nb > 12 ? 5 : 4;
            int y = top;
            if (nb) y = grid(0, nb, cols, top, top + 82, 10, 82);  // the breakthrough card on its own row
            grid(nb, n - nb, cols, y, P.y + P.h - 16 - stripH - 8, 10, 78);
            break;
        }
        case kZPlanets:
            L.strip = true;
            grid(0, n, (width < 640 ? 3 : 4) + (n > 12 ? 1 : 0), top, P.y + P.h - 16 - stripH - 8, 8, 64);  // (3 across the 640 x 480 picture)
            break;
        case kZAbilities: {
            int na = 0;
            while (na < n && items[size_t(na)].kind == kItAbility) ++na;
            const int y = grid(0, na, std::max(1, na), top, P.y + P.h - 16 - 120, 12, 400);
            grid(na, n - na, std::max(1, n - na), y + 2, P.y + P.h - 16, 12, 120);
            break;
        }
        case kZPlay: {
            L.strip = true;
            int np = 0;
            while (np < n && items[size_t(np)].kind == kItPlay) ++np;
            const int bottom = P.y + P.h - 16 - stripH - 8;
            const int split = np && n - np ? top + (bottom - top) * 55 / 100 : bottom;
            int y = grid(0, np, 4, top, split, 10, 70);
            grid(np, n - np, 3, np ? std::max(y, split) + 18 : top + 18, bottom, 8, 42);
            break;
        }
        default: break;
    }
    if (L.strip) L.stripR = Rect{left, P.y + P.h - 16 - stripH, width, stripH};
    return L;
}

// the leader card, large (full text; what unlocks it)
void leaderCard(Canvas& c, Rect r, const LeaderView& lv, uint32_t pc, bool sel) {
    cutPanel(c, r, 10, rgb(12, 16, 29), 250, sel ? mix(pc, rgb(255, 255, 255), 100) : lv.status == kLocked ? mix(theme::border, pc, 60) : pc,
             sel ? 255 : 230, sel ? 2.2f : 1.6f);
    const char* num = lv.type == kAgent ? "I" : lv.type == kCommander ? "II" : "III";
    c.fillRect(r.x + 8, r.y + 8, 30, 19, mix(rgb(12, 16, 29), pc, 150));
    drawTextAligned(c, FONT_SMB, r.x + 8, r.y + 9, 30, Align::Center, num, rgb(255, 255, 255));
    std::string st;
    uint32_t scol;
    leaderStatus(lv.type, lv.status, st, scol);
    statusPill(c, r.x + r.w - 9, r.y + 10, st, scol);
    drawText(c, FONT_SM, r.x + 46, r.y + 9, fitText(FONT_SM, leaderTypeName(lv.type), r.w - 46 - 9 - textWidth(FONT_XS, st) - 16), theme::dim);
    drawText(c, FONT_MDB, r.x + 10, r.y + 34, fitText(FONT_MDB, kLeaders[lv.leader].name, r.w - 20), pcolours::readable(pc));
    const int y = r.y + 58;
    const bool locked = lv.status == kLocked && *leaderUnlock(lv.leader);
    const int room = r.y + r.h - y - (locked ? 52 : 8);
    const bool fits = int(wrapText(FONT_SM, leaderText(lv.leader), r.w - 20).size()) * 17 <= room;
    const FontData& lf = fits ? FONT_SM : FONT_XS;
    wrapped(c, lf, r.x + 10, y, r.w - 20, leaderText(lv.leader), lv.status == kPurged ? theme::faint : rgb(222, 226, 238), std::max(1, room / lf.lineHeight));
    if (locked) {
        const Rect u{r.x + 8, r.y + r.h - 50, r.w - 16, 42};
        c.fillRect(u.x, u.y, u.w, u.h, rgb(240, 170, 70), 26);
        c.frameRect(u.x, u.y, u.w, u.h, rgb(240, 170, 70), 1, 160);
        drawText(c, FONT_XS, u.x + 6, u.y + 3, "TO UNLOCK", rgb(240, 180, 90));
        wrapped(c, FONT_XS, u.x + 6, u.y + 16, u.w - 12, leaderUnlock(lv.leader), rgb(246, 222, 180), 2);
    }
}

// a card with a title and its text (abilities, notes, the faction's own pieces)
void textCard(Canvas& c, Rect r, const Item& it, uint32_t pc, uint32_t edge, bool sel) {
    cutPanel(c, r, 8, rgb(12, 16, 29), 250, sel ? mix(pc, rgb(255, 255, 255), 100) : edge, sel ? 255 : 220, sel ? 2.f : 1.4f);
    drawText(c, FONT_XS, r.x + 10, r.y + 6, upper(it.sub), theme::dim);
    drawText(c, FONT_MDB, r.x + 10, r.y + 20, fitText(FONT_MDB, it.title, r.w - 20), pcolours::readable(pc));
    const int y = r.y + 42, room = r.y + r.h - y - 6;
    const bool fits = int(wrapText(FONT_SM, it.text, r.w - 20).size()) * 17 <= room;
    const FontData& f = fits ? FONT_SM : FONT_XS;
    wrapped(c, f, r.x + 10, y, r.w - 20, it.text, rgb(222, 226, 238), std::max(1, room / f.lineHeight));
}

// the strip under the cards: the chosen one in full
void detailStrip(Canvas& c, Rect S, const Item& it, uint32_t pc) {
    cutPanel(c, S, 8, mix(rgb(10, 14, 26), pc, 22), 250, pc, 200, 1.4f);
    drawText(c, FONT_MDB, S.x + 12, S.y + 7, fitText(FONT_MDB, it.title, S.w / 2), pcolours::readable(pc));
    const int nw = std::min(S.w / 2, textWidth(FONT_MDB, it.title));
    drawText(c, FONT_SM, S.x + 24 + nw, S.y + 9, fitText(FONT_SM, it.sub, S.w - nw - 40), theme::dim);
    // (0.88.5) a long text in the smaller font before it is cut short (A shows all of it large)
    const int room = S.h - 34;
    const FontData& f = int(wrapText(FONT_SM, it.text, S.w - 24).size()) * FONT_SM.lineHeight <= room ? FONT_SM : FONT_XS;
    wrapped(c, f, S.x + 12, S.y + 30, S.w - 24, it.text.empty() ? std::string(" ") : it.text, rgb(222, 226, 238), std::max(1, room / f.lineHeight));
}

// a unit in words (its card shows the numbers)
std::string unitDetail(const Game& g, int p, UnitType t) {
    const UnitDef& u = shownUnit(g, p, t);
    std::string s;
    const int ui = g.players[size_t(p)].unit[int(t)];
    const char* ab = ui >= 0 ? unitAbilityText(ui) : "";
    if (ab && *ab) s = ab;
    const std::string kw = keywords(u);
    if (!kw.empty()) s += (s.empty() ? "" : "  ") + std::string("[") + kw + "]";
    for (int t2 = 0; t2 < kTechCount; ++t2) {  // the upgrade: which technology, owned or not
        if (!kTechs[t2].unitUpgrade) continue;
        bool upgradesThis = false;
        for (int k = 0; k < kUnitCount; ++k)
            if (kUnits[k].tech == t2 && kUnits[k].type == t && (kUnits[k].faction < 0 || kUnits[k].faction == g.players[size_t(p)].faction))
                upgradesThis = true;
        if (!upgradesThis || (kTechs[t2].faction >= 0 && kTechs[t2].faction != g.players[size_t(p)].faction)) continue;
        if (kTechs[t2].faction < 0) {
            bool replaced = false;
            for (int k = 0; k < kTechCount; ++k)
                if (kTechs[k].faction == g.players[size_t(p)].faction && kTechs[k].replaces == t2) replaced = true;
            if (replaced) continue;
        }
        s += (s.empty() ? "" : "  ") + std::string("Upgrade: ") + kTechs[t2].name + (g.players[size_t(p)].hasTech(t2) ? " (researched)." : " (not researched).");
        break;
    }
    return s.empty() ? std::string("No special ability.") : s;
}

// ------------------------------------------------------------------ the screen
class Overview : public InfoScreen {
public:
    Overview(const Game& g, int viewer, int start, int zone, bool open) : g_(g), viewer_(viewer), zone_(zone), open_(open) {
        for (int q = 0; q < g.numPlayers; ++q) order_.push_back(q);
        if (viewer >= 0 && viewer < g.numPlayers) std::rotate(order_.begin(), order_.begin() + viewer, order_.end());
        const int want = start >= 0 ? start : viewer;
        for (size_t i = 0; i < order_.size(); ++i)
            if (order_[i] == want) sel_ = int(i);
        if (zone_ < 0 || zone_ >= kZoneCount) zone_ = kZUnits;
        if (zone_ == kZPieces && !piecesShown(g, order_[size_t(sel_)], viewer)) zone_ = kZTokens;  // (0.91.21: none here)
        if (open_ && zone_ == kZPieces) bigOpen_ = 2;  // (opened: the pieces large)
    }
    bool wide() const override { return true; }

    bool update(const Input& in) override {
        if (sub_) {  // a deeper screen (every technology, the planet cards, the play area's cards large)
            if (!sub_->update(in)) sub_.reset();
            return true;
        }
        const Mouse& m = in.mouse();
        const int n = int(order_.size());
        if (pickPlayer_ >= 0) {  // a click on an emblem in the header
            for (int i = 0; i < n; ++i)
                if (order_[size_t(i)] == pickPlayer_) switchTo(i);
            pickPlayer_ = -1;
        }
        if ((in.pressed(Btn::R2) || clickSide_) && canTurn()) {
            clickSide_ = false;
            turnOver();
            return true;
        }
        clickSide_ = false;
        if (in.pressed(Btn::R1)) switchTo((sel_ + 1) % n);
        if (in.pressed(Btn::L1)) switchTo((sel_ + n - 1) % n);
        if (bigOpen_) {  // the breakthrough, the faction pieces or a card, large
            // (0.88.5, owner: "clicking the breakthrough or faction pieces section briefly shows the information ... but disappears
            // immediately. I need to hold it" - the click that opened it closed it again when the button was let go (m.click). A new
            // click still closes it: a press on nothing is A.)
            if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Menu)) {
                bigOpen_ = 0;
                if (zone_ == kZPieces) {  // (0.91.21: opened from the table's corner - back to the table)
                    open_ = false;
                    liftT0_ = 0;
                }
            }
            if (bigOpen_ == 2 && in.pressed(Btn::Down)) bigScroll_ = std::min(std::max(0, bigH_ - 380), bigScroll_ + 40);
            if (bigOpen_ == 2 && in.pressed(Btn::Up)) bigScroll_ = std::max(0, bigScroll_ - 40);
            if (bigOpen_ == 3 && (in.pressed(Btn::Left) || in.pressed(Btn::Right))) {  // the previous / next card, still large
                const int n = int(items_.size()), d = in.pressed(Btn::Left) ? -1 : 1;
                for (int k = 1; k < n; ++k) {
                    const int j = ((item_ + d * k) % n + n) % n;
                    if (looksCloser(items_[size_t(j)].kind)) {
                        item_ = j;
                        break;
                    }
                }
            }
            return true;
        }
        if (!open_) {
            const bool pcs = piecesShown(G(), order_[size_t(sel_)], viewer_);
            if (m.active && m.moved && quadsOk_) {  // the pointer picks the zone under it
                for (int z = 0; z < kZoneCount; ++z)
                    if ((z != kZPieces || pcs) && inQuad(qx_[z], qy_[z], m.x, m.y) && z != zone_) setZone(z);
            }
            if (in.pressed(Btn::A)) {
                if (m.active && m.click && quadsOk_) {  // a click opens the zone it is on (nothing beside the table)
                    int hit = -1;
                    for (int z = 0; z < kZoneCount; ++z)
                        if ((z != kZPieces || pcs) && inQuad(qx_[z], qy_[z], m.x, m.y)) hit = z;
                    if (hit < 0) return true;
                    zone_ = hit;
                }
                openZone();
                return true;
            }
            if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) return false;
            const int dx = in.pressed(Btn::Right) ? 1 : in.pressed(Btn::Left) ? -1 : 0;
            const int dy = in.pressed(Btn::Down) ? 1 : in.pressed(Btn::Up) ? -1 : 0;
            if (dx || dy) setZone(neighbour(zone_, dx, dy, pcs));
            return true;
        }
        // an open zone
        if (zonePick_ >= 0) {  // a click on the zone strip
            zone_ = zonePick_;
            zonePick_ = -1;
            openZone();
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            open_ = false;
            liftT0_ = 0;
            return true;
        }
        if (in.pressed(Btn::Y)) {  // the next zone, open (the seven of the strip; the pieces open from the table or the abilities)
            zone_ = (zone_ + 1) % kZPieces;
            openZone();
            return true;
        }
        const int p = order_[size_t(sel_)];
        if (in.pressed(Btn::X)) {  // deeper screens that are only yours
            if (zone_ == kZTech && tfOn(G())) sub_ = makeFactionSheet(G(), viewer_, p, false);  // (0.89.2) the kings' sheet: every card large
            else if (zone_ == kZTech && p == viewer_) sub_ = makeTechScreen(G(), viewer_);
            if (zone_ == kZPlanets && p == viewer_) sub_ = makePlanetScreen(G(), viewer_);
            return true;
        }
        if (in.pressed(Btn::A) && item_ >= 0 && item_ < int(items_.size())) {
            const Item& it = items_[size_t(item_)];
            if (it.kind == kItBreak) bigOpen_ = 1;
            else if (it.kind == kItPieces) bigOpen_ = 2, bigScroll_ = 0;
            else if (it.kind == kItPlay) sub_ = makePlayAreaScreen(G(), viewer_, p);
            else if (looksCloser(it.kind)) bigOpen_ = 3;  // (0.88.5, owner) any other card: large, with all its text
            return true;
        }
        const int dx = in.pressed(Btn::Right) ? 1 : in.pressed(Btn::Left) ? -1 : 0;
        const int dy = in.pressed(Btn::Down) ? 1 : in.pressed(Btn::Up) ? -1 : 0;
        if ((dx || dy) && !rects_.empty()) moveItem(dx, dy);
        return true;
    }

    void draw(Canvas& c, uint32_t now) override {
        refreshSide();
        struct Down {
            ~Down() { plotsDown = false; }
        } down;
        const int p = order_[size_t(sel_)];
        const uint32_t pc = holo::on() ? holo::tint() : colOf(G(), p);  // (the hologram's light; the player's colour is in the header)
        // the table, drawn once per player and size (the background and the table don't move)
        const uint64_t key = (uint64_t(p) << 48) ^ (uint64_t(c.pw()) << 24) ^ uint64_t(c.ph()) ^ (uint64_t(Canvas::scaleGeneration()) << 40) ^ (other_ ? uint64_t(1) << 60 : 0);
        if (!base_ || key != baseKey_) {
            flat_ = renderFlat(c, G(), p, viewer_, now, flatScale_);
            base_.reset(new Canvas(c.fullWidth(), c.height(), c.scale()));
            drawBackground(*base_);
            paintTable(*base_, *flat_, flatScale_, pc);
            baseKey_ = key;
            const Homog h = tableToScreen(c);
            for (int z = 0; z < kZoneCount; ++z) quadOf(h, zoneRect(z), qx_[z], qy_[z]);
            quadsOk_ = true;
            items_.clear();
            if (open_) items_ = buildItems(G(), p, viewer_, zone_);
        }
        c.pxCopy(*base_, 0, 0);
        if (sub_) {
            c.fillRect(0, 0, c.width(), c.height(), rgb(2, 3, 8), 160);
            CentredView v(c);
            sub_->draw(c, now);
            return;
        }
        if (!open_) {
            if (!liftT0_) liftT0_ = now ? now : 1;
            float k = std::min(1.f, float(now - liftT0_) / 160.f);
            k = k * k * (3.f - 2.f * k);
            paintLift(c, *flat_, flatScale_, pc, zone_, k, now);
            drawHeader(c, G(), p, viewer_, now, &pickPlayer_, sideNote());
            if (canTurn()) sideSwitch(c);
            hintBar(c, {{"D-PAD", "Move"}, {"A", std::string("Open ") + zoneName(G(), zone_)}, {"L1/R1", "Other players"}, {"B", "Back"}});
            return;
        }
        c.fillRect(0, 0, c.width(), c.height(), rgb(2, 3, 8), 175);
        drawHeader(c, G(), p, viewer_, now, &pickPlayer_, sideNote());
        if (bigOpen_ == 3) {
            drawLook(c, p, pc);
            return;
        }
        if (bigOpen_) {
            drawBig(c, p, now);
            return;
        }
        drawOpenZone(c, p, pc, now);
    }

private:
    // the two sides in the free corner at the table's lower left: the one shown is lit, a click (or the key) turns the sheet over
    void sideSwitch(Canvas& c) {
        const bool obs = firmside::turned(G(), order_[size_t(sel_)]);
        const char* const names[2] = {"Firmament", "Obsidian"};
        const bool slim = c.width() < 700;  // (4:3: the play area starts sooner; the key is in the hint bar)
        const float gap = slim ? 0.4f : 1.2f;
        const int w = std::max(capsWidth(FONT_CAPB, names[0], gap), capsWidth(FONT_CAPB, names[1], gap)) + 22 + (slim ? 0 : holo::keyWidth("R2") + 8);
        int y = 372;
        holo::label(c, 14, y - 16, "Their two sides", true);
        for (int k = 0; k < 2; ++k) {
            const bool on = (k == 1) == obs;
            const Rect b{14, y, w, 24};
            c.fillRect(b.x, b.y, b.w, b.h, on ? mix(rgb(8, 12, 20), holo::tint(), 90) : rgb(8, 12, 20), 235);
            c.frameRect(b.x, b.y, b.w, b.h, on ? holo::tint() : theme::border, 1, on ? 255 : 200);
            drawCaps(c, FONT_CAPB, b.x + 11, b.y + (b.h - FONT_CAPB.lineHeight) / 2, names[k], on ? rgb(255, 255, 255) : theme::dim, gap);
            if (!on) {
                if (!slim) holo::key(c, b.x + b.w - holo::keyWidth("R2") - 7, b.y + 5, "R2");
                hits::addAction(b, [this] { clickSide_ = true; }, hits::Light::Box);
            }
            y += 28;
        }
    }
    std::string sideNote() const {
        if (!other_) return "";
        return firmside::turned(g_, order_[size_t(sel_)]) ? "the side they have left" : "the side they can turn to";
    }
    void switchTo(int i) {
        if (i == sel_) return;
        sel_ = i;
        other_ = false;  // (0.92: every table opens on the side in play)
        plotsDown = false;
        base_.reset();  // drawn again for that player
        item_ = 0;
        bigOpen_ = 0;
        liftT0_ = 0;
        if (zone_ == kZPieces) {  // (0.91.21) the next player's pieces, large - or, with none, their command sheet on the table
            if (piecesShown(G(), order_[size_t(sel_)], viewer_)) {
                if (open_) bigOpen_ = 2, bigScroll_ = 0;
            } else {
                zone_ = kZTokens;
                open_ = false;
            }
        }
    }
    void setZone(int z) {
        if (z == zone_) return;
        zone_ = z;
        liftT0_ = 0;
    }
    void openZone() {
        open_ = true;
        item_ = 0;
        if (zone_ == kZPieces) {  // (0.91.21) the faction pieces: straight to them, large
            bigOpen_ = 2;
            bigScroll_ = 0;
        }
        items_ = buildItems(G(), order_[size_t(sel_)], viewer_, zone_);
        rects_.clear();
    }
    // the nearest card in a direction
    void moveItem(int dx, int dy) {
        if (item_ < 0 || item_ >= int(rects_.size())) {
            item_ = 0;
            return;
        }
        const Rect& a = rects_[size_t(item_)];
        const float ax = float(a.x) + float(a.w) / 2.f, ay = float(a.y) + float(a.h) / 2.f;
        int best = -1;
        float bestD = 1e9f;
        for (int i = 0; i < int(rects_.size()); ++i) {
            if (i == item_) continue;
            const Rect& b = rects_[size_t(i)];
            const float bx = float(b.x) + float(b.w) / 2.f, by = float(b.y) + float(b.h) / 2.f;
            const float ddx = bx - ax, ddy = by - ay;
            if (dx && (ddx * float(dx) <= 4.f || std::fabs(ddy) > std::fabs(ddx) * 2.f + 30.f)) continue;
            if (dy && (ddy * float(dy) <= 4.f)) continue;
            const float d = dx ? std::fabs(ddx) + 3.f * std::fabs(ddy) : std::fabs(ddy) + 0.6f * std::fabs(ddx);
            if (d < bestD) bestD = d, best = i;
        }
        if (best >= 0) item_ = best;
    }

    void drawOpenZone(Canvas& c, int p, uint32_t pc, uint32_t now) {
        const Rect P{14, 58, c.width() - 28, 386};
        cutPanel(c, P, 16, rgb(7, 10, 19), 246, pc, 240, 2.f);
        cutPanel(c, Rect{P.x + 5, P.y + 5, P.w - 10, P.h - 10}, 12, rgb(7, 10, 19), 0, pc, 60, 1.f);
        // the zone strip: the other areas of the table (Y: the next one; a click). On narrow screens (the Steam Deck's 16:10, the
        // 640 x 480 picture) the tabs take short names, and the title a smaller font when it would run into them.
        static const char* const kShortBase[kZPieces] = {"Tech", "Planets", "Leaders", "Units", "Abilities", "Sheet", "Play area"};
        static const char* const kShortTf[kZPieces] = {"Abilities", "Planets", "Genomes", "Units", "King", "Sheet", "Play area"};
        const char* const* kShort = tfOn(G()) ? kShortTf : kShortBase;
        auto stripWidth = [&](bool brief) {
            int w = 0;
            for (int z = 0; z < kZPieces; ++z) w += textWidth(FONT_XS, brief ? kShort[z] : zoneName(G(), z)) + 16;
            return w;
        };
        const std::string title = upper(zoneName(G(), zone_));
        const bool brief = P.w - 36 - stripWidth(false) < textWidth(FONT_LG, title) + 12;
        const int room = P.w - 36 - stripWidth(brief);
        const FontData& tf = textWidth(FONT_LG, title) + 12 <= room ? FONT_LG : FONT_MDB;
        drawText(c, tf, P.x + 20, P.y + (&tf == &FONT_LG ? 12 : 16), fitText(tf, title, room - 12), rgb(255, 255, 255));
        int x = P.x + P.w - 16;
        for (int z = kZPieces - 1; z >= 0; --z) {  // (the strip: the seven areas; the pieces open large from the table)
            const std::string s = brief ? kShort[z] : zoneName(G(), z);
            const int w = textWidth(FONT_XS, s) + 12;
            x -= w;
            if (z == zone_) c.fillRoundRect(x, P.y + 16, w, 16, 4, pc, 150);
            drawText(c, FONT_XS, x + 6, P.y + 17, s, z == zone_ ? rgb(255, 255, 255) : theme::faint);
            hits::addAction(Rect{x, P.y + 14, w, 20}, [this, z] { zonePick_ = z; });  // (0.88.3: a click, not pointing)
            x -= 4;
        }
        if (zone_ == kZTokens) {  // (one view, no cards to choose: its own hint bar)
            drawTokensOpen(c, P, p, pc);
            return;
        }
        if (items_.empty()) {
            drawText(c, FONT_SM, P.x + 22, P.y + 60,
                     zone_ == kZPlay ? "Nothing in play yet: relics, other players' notes, alliances and heroes land here." : "Nothing here yet.", theme::faint);
        } else {
            const OpenLayout L = layoutItems(P, zone_, items_);
            rects_ = L.rects;
            if (item_ >= int(items_.size())) item_ = 0;
            drawItems(c, p, pc, now, L);
            if (L.strip && item_ >= 0) {
                Item it = items_[size_t(item_)];
                if (it.kind == kItUnit) it.text = unitDetail(G(), p, UnitType(it.id)), it.sub = unitStats(p, UnitType(it.id));
                if (it.kind == kItForces) it.text = forcesText(p);
                detailStrip(c, L.stripR, it, pc);
            }
        }
        std::vector<std::pair<std::string, std::string>> hints = {{"D-PAD", "Choose"}, {"Y", "Next area"}, {"L1/R1", "Other players"}};
        const int kind = item_ >= 0 && item_ < int(items_.size()) ? items_[size_t(item_)].kind : -1;
        if (kind == kItBreak || kind == kItPieces || kind == kItPlay || looksCloser(kind)) hints.insert(hints.begin() + 1, {"A", "Look closer"});
        if (zone_ == kZTech && tfOn(G())) hints.push_back({"X", "Every card"});
        else if ((zone_ == kZTech || zone_ == kZPlanets) && p == viewer_) hints.push_back({"X", zone_ == kZTech ? "All technology" : "Planet cards"});
        hints.push_back({"B", "Back to the table"});
        hintBar(c, hints);
    }

    void drawItems(Canvas& c, int p, uint32_t pc, uint32_t now, const OpenLayout& L) {
        const std::vector<LeaderView> ls = zone_ == kZLeaders ? leadersOf(G(), p) : std::vector<LeaderView>();
        const std::vector<PlayItem> play = zone_ == kZPlay ? playItems(G(), p, viewer_) : std::vector<PlayItem>();
        bool objHead = false;
        for (int i = 0; i < int(items_.size()); ++i) {
            const Item& it = items_[size_t(i)];
            const Rect r = L.rects[size_t(i)];
            const bool sel = i == item_;
            // pointing chooses the card, a click also looks closer (A). (0.88.3: 0.88.2 also opened the chosen card when the pointer
            // moved over it again - pointing runs this too - so the faction pieces / breakthrough / play cards opened by themselves)
            hits::add(r, [this, i] { item_ = i; });
            switch (it.kind) {
                case kItLeader:
                    if (i < int(ls.size())) leaderCard(c, r, ls[size_t(i)], pc, sel);
                    break;
                case kItUnit: unitCard(c, r, G(), p, UnitType(it.id), pc, true, sel); break;
                case kItForces:
                    forcesCard(c, r, G(), p, pc);
                    if (sel) cutPanel(c, r, 8, 0, 0, mix(pc, rgb(255, 255, 255), 90), 255, 2.f);
                    break;
                case kItBreak:
                    btcard::draw(c, G().players[size_t(p)].faction, r, btcard::stateOf(G(), p), sel, now);
                    break;
                case kItTech:
                case kItTechLater: techCard(c, it.id, r, it.kind == kItTechLater ? 120 : 255, it.kind == kItTech && it.dim, sel); break;
                case kItPlanet: planetCard(c, r, it, sel); break;
                case kItAbility: textCard(c, r, it, pc, pc, sel); break;
                case kItNote: textCard(c, r, it, pc, mix(theme::border, pc, 120), sel); break;
                case kItSpecial:
                case kItPieces: {
                    // (0.91.21, owner's photo: the card's line "This faction's own tokens and cards." ran into the tray's title) with
                    // the tray drawn, the card keeps only its title
                    const std::vector<pieces::Group> pcs =
                        it.kind == kItPieces && r.h >= 60 ? pieces::of(G(), p, viewer_, plotsDown) : std::vector<pieces::Group>();
                    if (pcs.empty()) textCard(c, r, it, pc, mix(theme::border, theme::gold, 120), sel);
                    else {
                        Item bare = it;
                        bare.text.clear();
                        textCard(c, r, bare, pc, mix(theme::border, theme::gold, 120), sel);
                        pieces::drawTray(c, pcs, Rect{r.x + 8, r.y + 40, r.w - 16, r.h - 46}, now, sel, "");
                    }
                    break;
                }
                case kItPlay:
                    if (it.id >= 0 && it.id < int(play.size())) playCard(c, r, play[size_t(it.id)], sel, now);
                    break;
                case kItTf:
                case kItTfDown: tfTile(c, r, it, sel, now); break;
                case kItSecret:
                case kItPublic:
                case kItSecretHidden:
                    if (!objHead) {
                        objHead = true;
                        drawText(c, FONT_SMB, r.x + 2, r.y - 17, "OBJECTIVES", theme::gold);
                    }
                    objectiveChip(c, r, it, sel);
                    break;
            }
        }
    }

    // (0.89.2) a Twilight's Fall card on the open table: its deck's colour (an ability: the colour it counts as), name and kind; a
    // face-down card of another player as its back
    void tfTile(Canvas& c, Rect r, const Item& it, bool sel, uint32_t now) {
        const int deck = it.id / 1000, card = it.id % 1000;
        const tfcards::Kind k = tfcards::Kind(deck);
        if (it.kind == kItTfDown) {
            tfcards::back(c, k, r, now, 220);
            if (sel) c.frameRoundRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 8, rgb(255, 255, 255), 2);
            return;
        }
        uint32_t bar = tfcards::kindColour(k);
        if (deck == 0 && int(kTfAbilities[card].color) >= 0 && int(kTfAbilities[card].color) < 4) bar = kTfTechCol[int(kTfAbilities[card].color)];
        const int a = it.dim ? 140 : 255;
        cutPanel(c, r, 7, rgb(12, 16, 29), 245, sel ? rgb(255, 255, 255) : mix(theme::border, tfcards::kindColour(k), 120), sel ? 255 : 210, sel ? 2.f : 1.2f);
        c.fillRect(r.x + 1, r.y + 6, 5, r.h - 12, bar, a);
        drawText(c, FONT_SMB, r.x + 12, r.y + 6, fitText(FONT_SMB, it.title, r.w - 20), it.dim ? theme::dim : theme::text);
        wrapped(c, FONT_XS, r.x + 12, r.y + 24, r.w - 20, it.sub, theme::faint, std::max(1, (r.h - 28) / 14));
    }
    void planetCard(Canvas& c, Rect r, const Item& it, bool sel) {
        const PlanetState& st = G().planets[size_t(it.id)];
        const PlanetDef& d = kPlanets[st.def];
        const uint32_t tc = d.trait == Trait::Cultural ? theme::cultural : d.trait == Trait::Hazardous ? theme::hazardous
                            : d.trait == Trait::Industrial                                     ? theme::industrial
                                                                                               : rgb(200, 200, 210);
        const int a = st.exhausted ? 130 : 255;
        cutPanel(c, r, 7, rgb(12, 16, 29), 245, sel ? rgb(255, 255, 255) : mix(theme::border, tc, 120), sel ? 255 : 210, sel ? 2.f : 1.2f);
        c.fillRect(r.x + 1, r.y + 6, 4, r.h - 12, tc, a);
        const int cy = r.y + r.h / 2;
        c.fillCircle(float(r.x + 24), float(cy), 12.f, mix(rgb(20, 24, 36), tc, 120), a);
        c.ring(float(r.x + 24), float(cy), 12.f, 1.2f, tc, a);
        if (isLegendaryPlanet(G(), it.id)) c.ring(float(r.x + 24), float(cy), 15.f, 1.4f, theme::gold, a);
        drawText(c, FONT_SMB, r.x + 44, r.y + 6, fitText(FONT_SMB, d.name, r.w - 100), st.exhausted ? theme::faint : theme::text);
        drawText(c, FONT_XS, r.x + 44, r.y + 23, st.exhausted ? "exhausted" : "ready", st.exhausted ? rgb(240, 160, 60) : theme::green);
        drawResourceIcon(c, r.x + r.w - 46, cy, 22, planetResources(G(), it.id), FONT_SMB, false);
        drawResourceIcon(c, r.x + r.w - 20, cy, 22, planetInfluence(G(), it.id), FONT_SMB, true);
        const int sk = planetSkips(G(), it.id);
        int sx = r.x + 44;
        for (int k = 0; k < 4; ++k)
            if ((sk >> k) & 1) {
                drawSkipIcon(c, TechColor(k), sx, r.y + r.h - 18, 13, a);
                sx += 15;
            }
    }
    void playCard(Canvas& c, Rect r, const PlayItem& it, bool sel, uint32_t now) {
        cutPanel(c, r, 7, rgb(12, 16, 29), it.dim ? 170 : 248, sel ? rgb(255, 255, 255) : it.alliance ? theme::cyan : it.col, sel ? 255 : it.dim ? 120 : 220,
                 sel ? 2.f : 1.3f);
        int es = std::min(30, r.h - 16);
        if (it.relic && artcard::has(artcard::Kind::Relic, it.relicIdx)) {  // (0.89.93) the relic's picture
            es = std::min(r.h - 10, 56);
            artcard::picture(c, artcard::Kind::Relic, it.relicIdx, Rect{r.x + 5, r.y + 5, es, r.h - 10}, now, 255, it.dim);
        } else if (it.faction >= 0) drawFactionIcon(c, it.faction, r.x + 8, r.y + 8, es, it.dim ? 120 : 255);
        else icons::draw(c, it.legendary ? "legendary_complete" : it.device ? "frontier" : "relic", r.x + 8, r.y + 8, es, it.dim ? 120 : 255,
                         it.device ? it.col : 0xE2E6F0u);  // (0.91.12; 0.91.55 the Enigmatic Device)
        drawText(c, FONT_SMB, r.x + 16 + es, r.y + 7, fitText(FONT_SMB, it.name, r.w - es - 24), it.dim ? theme::faint : it.alliance ? rgb(170, 225, 250) : theme::text);
        wrapped(c, FONT_XS, r.x + 16 + es, r.y + 25, r.w - es - 24, it.kind, theme::dim, std::max(1, (r.h - 30) / 14));
    }
    void objectiveChip(Canvas& c, Rect r, const Item& it, bool sel) {
        const bool secret = it.kind != kItPublic;
        const uint32_t col = secret ? rgb(220, 80, 80) : kObjectives[std::max(0, it.id)].kind == 2 ? rgb(110, 150, 255) : rgb(240, 180, 80);
        cutPanel(c, r, 6, rgb(12, 16, 29), 245, sel ? rgb(255, 255, 255) : col, sel ? 255 : 200, sel ? 2.f : 1.2f);
        if (!icons::draw(c, secret ? "secret" : kObjectives[std::max(0, it.id)].kind == 2 ? "public2" : "public1", r.x + 6, r.y + (r.h - 18) / 2, 18))
            c.fillCircle(float(r.x + 15), float(r.y + r.h / 2), 6.f, col);
        drawText(c, FONT_SMB, r.x + 30, r.y + 4, fitText(FONT_SMB, it.title, r.w - 38), it.kind == kItSecretHidden ? theme::dim : theme::text);
        drawText(c, FONT_XS, r.x + 30, r.y + r.h - 16, fitText(FONT_XS, it.sub, r.w - 38), theme::faint);
    }
    std::string unitStats(int p, UnitType t) const {
        const UnitDef& u = shownUnit(G(), p, t);
        if (t == UnitType::PDS || t == UnitType::SpaceDock) return std::string(unitTypeName(t)) + " \xC2\xB7 structure";
        return std::string(unitTypeName(t)) + " \xC2\xB7 cost " + costText(u) + " \xC2\xB7 combat " + rollText(u.combat, u.combatDice) + " \xC2\xB7 move " +
               unitMoveText(u) + " \xC2\xB7 capacity " + std::to_string(u.capacity);
    }
    std::string forcesText(int p) const {
        std::string s;
        for (UnitType t : kGrid) {
            if (t == UnitType::Count) continue;
            const int n = unitsOnBoard(G(), p, t);
            if (n) s += (s.empty() ? "" : ", ") + std::to_string(n) + " " + unitTypeName(t, n > 1);
        }
        std::string label, value;
        factionSpecialLine(G(), p, viewer_, label, value);
        if (!label.empty()) s += (s.empty() ? "" : ".  ") + label + ": " + value;
        return s.empty() ? std::string("Nothing on the board.") : s + ".";
    }

    // the command sheet, opened: the pools with their tokens, reinforcements, trade goods and commodities, the hand
    void drawTokensOpen(Canvas& c, Rect P, int p, uint32_t pc) {
        const Player& pl = G().players[size_t(p)];
        int onBoard = 0;
        for (const SystemState& s : G().systems)
            if (s.hasToken(p)) ++onBoard;
        const int reinf = std::max(0, kCommandTokens - pl.tactic - pl.fleet - pl.strategy - onBoard - edictTokensOf(G(), p));
        int edict = 0;
        for (int q = 0; q < G().numPlayers; ++q)
            if ((pl.edict >> q) & 1) ++edict;
        struct Pool {
            const char* name;
            const char* what;
            int n;
            bool ship;
        } pools[3] = {{"TACTIC POOL", "Spend 1 to activate a system", pl.tactic, false},
                      {"FLEET POOL", edict ? "Non-fighter ships in one system (+ Edict tokens)" : "Non-fighter ships in one system", pl.fleet + edict, true},
                      {"STRATEGY POOL", "Spend 1 to use another player's strategy card", pl.strategy, false}};
        const int left = P.x + 16, width = P.w - 32, gap = 12, cw = (width - 2 * gap) / 3;
        for (int k = 0; k < 3; ++k) {
            const Pool& po = pools[k];
            const Rect b{left + k * (cw + gap), P.y + 52, cw, 116};
            cutPanel(c, b, 10, rgb(12, 16, 29), 250, pc, 220, 1.6f);
            drawText(c, FONT_SMB, b.x + 12, b.y + 8, po.name, theme::text);
            drawTextAligned(c, FONT_XL, b.x, b.y + 2, b.w - 12, Align::Right, std::to_string(po.n), pcolours::readable(pc));
            drawText(c, FONT_XS, b.x + 12, b.y + 28, fitText(FONT_XS, po.what, b.w - 70), theme::faint);
            float tx = float(b.x + 24), ty = float(b.y + 72);
            for (int i = 0; i < po.n && i < 16; ++i) {
                int fac = pl.faction;
                uint32_t col = pc;
                if (po.ship && i >= pl.fleet) {  // Edict tokens in their owners' colours
                    int e = i - pl.fleet;
                    for (int q = 0; q < G().numPlayers; ++q)
                        if ((pl.edict >> q) & 1) {
                            if (e-- == 0) fac = G().players[size_t(q)].faction, col = colOf(G(), q);
                        }
                }
                cards::commandToken(c, fac, col, int(tx), int(ty), 26, 255, po.ship && i < pl.fleet);
                tx += 30.f;
                if (tx > float(b.x + b.w - 20)) tx = float(b.x + 24), ty += 24.f;
            }
        }
        // reinforcements and the rest
        int y = P.y + 182;
        const Rect R{left, y, cw, 82};
        cutPanel(c, R, 8, rgb(12, 16, 29), 250, mix(theme::border, pc, 100), 220);
        drawText(c, FONT_SMB, R.x + 12, R.y + 8, "REINFORCEMENTS", theme::text);
        drawTextAligned(c, FONT_LG, R.x, R.y + 4, R.w - 12, Align::Right, std::to_string(reinf), rgb(236, 240, 250));
        float tx = float(R.x + 22);
        const float step = std::min(17.f, float(R.w - 44) / float(std::max(1, std::min(reinf, 12) - 1)));  // (narrow screens: closer)
        for (int k = 0; k < reinf && k < 12; ++k, tx += step) cards::commandToken(c, pl.faction, pc, int(tx), R.y + 46, 15, 150);
        const std::string back = std::to_string(onBoard) + " on the board, back in the status phase";
        drawText(c, FONT_XS, R.x + 12, R.y + 62,
                 textWidth(FONT_XS, back) <= R.w - 20 ? back : fitText(FONT_XS, std::to_string(onBoard) + " on the board", R.w - 20), theme::faint);
        const Rect T{left + cw + gap, y, cw, 82}, M{left + 2 * (cw + gap), y, cw, 82};
        cutPanel(c, T, 8, mix(rgb(12, 16, 29), theme::gold, 18), 250, theme::goldDim, 220);
        cutPanel(c, M, 8, mix(rgb(12, 16, 29), theme::cyan, 14), 250, mix(theme::border, theme::cyan, 90), 220);
        drawText(c, FONT_SMB, T.x + 12, T.y + 8, "TRADE GOODS", rgb(236, 200, 120));
        drawText(c, FONT_SMB, M.x + 12, M.y + 8, "COMMODITIES", rgb(150, 210, 236));
        icons::draw(c, "trade_good", T.x + 14, T.y + 34, 34);
        icons::draw(c, "commodity", M.x + 14, M.y + 34, 34);
        drawTextAligned(c, FONT_XL, T.x, T.y + 34, T.w - 16, Align::Right, std::to_string(pl.tradeGoods), rgb(255, 230, 170));
        drawTextAligned(c, FONT_XL, M.x, M.y + 34, M.w - 16, Align::Right, std::to_string(pl.commodities) + " / " + std::to_string(commodityValue(G(), p)),
                        rgb(190, 230, 250));
        // the hand and the rest, in words (other players: counts only)
        y += 96;
        const int frags = fragmentCount(G(), p), charts = starChartCount(G(), p);
        std::string rel = std::to_string(pl.relics.size()) + (pl.relics.size() == 1 ? " relic" : " relics") + " \xC2\xB7 " + std::to_string(frags) +
                          (frags == 1 ? " relic fragment" : " relic fragments");
        if (charts) rel += " \xC2\xB7 " + std::to_string(charts) + (charts == 1 ? " star chart" : " star charts");
        if (pl.enigmatic) rel += " \xC2\xB7 " + std::to_string(pl.enigmatic) + " Enigmatic Device";
        const std::string hand = std::to_string(pl.actionCards.size()) + (pl.actionCards.size() == 1 ? " action card" : " action cards") + " \xC2\xB7 " +
                                 std::to_string(pl.notes.size()) + (pl.notes.size() == 1 ? " promissory note" : " promissory notes") + " in hand";
        const Rect H{left, y, width, 64};
        cutPanel(c, H, 8, rgb(12, 16, 29), 250, mix(theme::border, pc, 80), 200);
        icons::draw(c, "action_card", H.x + 12, H.y + 10, 18, 255, rgb(240, 160, 140));
        drawText(c, FONT_SM, H.x + 36, H.y + 10, hand, theme::text);
        icons::draw(c, "relic", H.x + 12, H.y + 36, 18);
        drawText(c, FONT_SM, H.x + 36, H.y + 36, rel, pl.relics.empty() ? theme::dim : theme::gold);
        std::string label, value;
        factionSpecialLine(G(), p, viewer_, label, value);
        if (!label.empty()) drawTextAligned(c, FONT_SM, H.x, H.y + 10, H.w - 14, Align::Right, fitText(FONT_SM, label + ": " + value, H.w / 2), theme::dim);
        const std::string ev = factionEventsLine(G(), p);
        if (!ev.empty()) drawTextAligned(c, FONT_SM, H.x, H.y + 36, H.w - 14, Align::Right, fitText(FONT_SM, ev, H.w / 2 - 20), theme::faint);
        hintBar(c, {{"Y", "Next area"}, {"L1/R1", "Other players"}, {"B", "Back to the table"}});
    }

    // the breakthrough (1) or the faction pieces (2), large
    // (0.88.5, owner: "I'm unable to expand the technology [cards] or unit cards when I click on them ... some technology and units
    // whos descriptions may not fit at the bottom description of the area (Like A.I. Development algorithm or Dark energy tap)")
    // Every card but the face-down secrets opens large: the card on the left (technology, unit, objective, what is on the board),
    // its name and all its text on the right; abilities, notes and planets as text across the window; leaders as one big card.
    static bool looksCloser(int kind) {
        return kind == kItLeader || kind == kItUnit || kind == kItForces || kind == kItTech || kind == kItTechLater || kind == kItPlanet ||
               kind == kItAbility || kind == kItNote || kind == kItSpecial || kind == kItSecret || kind == kItPublic || kind == kItTf || kind == kItTfDown;
    }
    void drawLook(Canvas& c, int p, uint32_t pc) {
        CentredView v(c);
        if (item_ < 0 || item_ >= int(items_.size())) return;
        Item it = items_[size_t(item_)];
        if (it.kind == kItUnit) it.text = unitDetail(G(), p, UnitType(it.id)), it.sub = unitStats(p, UnitType(it.id));
        if (it.kind == kItForces) it.text = forcesText(p);
        const Rect r{10, 58, 620, 388};
        cutPanel(c, r, 12, rgb(10, 14, 26), 250, pc, 230, 1.6f);
        int tx = r.x + 20, tw = r.w - 40;
        const Rect pic{r.x + 16, r.y + 16, 210, 300};
        bool text = true;
        switch (it.kind) {
            case kItTf:
            case kItTfDown: {  // (0.89.2) the Twilight's Fall card as printed, large
                tfcards::Kind k;
                tfcards::Face f;
                const int deck = it.id / 1000, card = it.id % 1000;
                const int w = 380;
                if (it.kind == kItTfDown || !tfcards::tfFace(deck, card, k, f)) {
                    tfcards::back(c, tfcards::Kind(deck), Rect{r.x + (r.w - w) / 2, r.y + 40, w, w * 5 / 7}, 0);
                } else {
                    const int h = tfcards::faceHeight(k, f, w);
                    tfcards::face(c, k, f, Rect{r.x + (r.w - w) / 2, r.y + std::max(14, (r.h - h - 34) / 2), w, h}, 0);
                }
                drawTextAligned(c, FONT_SM, r.x, r.y + r.h - 26, r.w, Align::Center, it.sub, theme::dim);
                text = false;
                break;
            }
            case kItLeader: {  // the leader's own card, as big as the window
                const std::vector<LeaderView> ls = leadersOf(G(), p);
                for (const LeaderView& lv : ls)
                    if (lv.leader == it.id) leaderCard(c, Rect{r.x + 16, r.y + 16, r.w - 32, r.h - 32}, lv, pc, false);
                text = false;
                break;
            }
            case kItTech:
            case kItTechLater: {
                const int cw = 300, ch = cw * 494 / 759;
                cards::tech(c, it.id, Rect{r.x + 16, r.y + 16, cw, ch}, it.kind == kItTechLater ? 170 : 255);
                if (kTechs[it.id].unitUpgrade)  // the unit it gives, under the card
                    for (int u = 0; u < kUnitCount; ++u)
                        if (kUnits[u].tech == it.id) {
                            const UnitDef& ud = kUnits[u];
                            std::string st = std::string(ud.name) + ": cost " + costText(ud) + ", combat " + rollText(ud.combat, ud.combatDice) +
                                             ", move " + unitMoveText(ud) + ", capacity " + std::to_string(ud.capacity);
                            wrapped(c, FONT_SM, r.x + 18, r.y + 26 + ch, cw - 4, st, theme::cyan, 6);
                            break;
                        }
                tx = r.x + 16 + cw + 18;
                break;
            }
            case kItUnit:
                unitCard(c, pic, G(), p, UnitType(it.id), pc, true, false);
                tx = pic.x + pic.w + 18;
                break;
            case kItForces:
                forcesCard(c, pic, G(), p, pc);
                tx = pic.x + pic.w + 18;
                break;
            case kItSecret:
            case kItPublic:
                if (it.id >= 0) cards::objective(c, it.id, pic);
                tx = pic.x + pic.w + 18;
                break;
            default: break;
        }
        if (text) {
            tw = r.x + r.w - 20 - tx;
            int ty = r.y + 16;
            const FontData& tf = textWidth(FONT_LG, it.title) <= tw ? FONT_LG : FONT_MDB;
            ty = wrapped(c, tf, tx, ty, tw, it.title, pcolours::readable(pc), 2) + 4;
            ty = wrapped(c, FONT_SM, tx, ty, tw, it.sub, theme::dim, 3) + 10;
            const int room = r.y + r.h - 16 - ty;
            const FontData* f = &FONT_MD;  // the biggest size that shows all of it
            for (const FontData* cand : {&FONT_MD, &FONT_SM, &FONT_XS}) {
                f = cand;
                if (int(wrapText(*cand, it.text, tw).size()) * cand->lineHeight <= room) break;
            }
            wrapped(c, *f, tx, ty, tw, it.text.empty() ? std::string(" ") : it.text, rgb(226, 230, 240), std::max(1, room / f->lineHeight));
        }
        hintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", "Previous / next"}, {"A", "Close"}, {"L1/R1", "Other players"}, {"B", "Back"}});
    }

    void drawBig(Canvas& c, int p, uint32_t now) {
        CentredView v(c);
        if (bigOpen_ == 1) {
            btcard::drawLarge(c, G(), p, viewer_, Rect{30, 60, 580, 380}, now);
        } else if (brBelkosea(G(), p) || G().players[size_t(p)].swCards || G().players[size_t(p)].swPurged) {
            superweapon::drawWindow(c, G(), p, now);
        } else {
            const Rect r{10, 58, 620, 388};
            drawPanel(c, r, theme::panel, colOf(G(), p), 12);
            drawText(c, FONT_LG, r.x + 14, r.y + 10, std::string(factionShortName(G().players[size_t(p)].faction)) + " - faction pieces", colOf(G(), p));
            bigH_ = pieces::drawDetail(c, G(), p, pieces::of(G(), p, viewer_, plotsDown), r, now, bigScroll_);
        }
        hintBar(c, {{"A", "Close"}, {"L1/R1", "Other players"}, {"B", "Back"}});
    }

    const Game& g_;
    // (0.92, owner) the Firmament's other side: `alt_` is the game with the shown player's sheet turned over, drawn in its place
    const Game& G() const { return other_ && alt_ ? *alt_ : g_; }
    bool canTurn() const { return firmside::has(g_, order_[size_t(sel_)]); }
    std::string sideHint() const { return firmside::turned(G(), order_[size_t(sel_)]) ? "The Firmament side" : "The Obsidian side"; }
    void refreshSide() {
        const int p = order_[size_t(sel_)];
        if (other_ && !firmside::has(g_, p)) other_ = false;
        plotsDown = other_ && !firmside::turned(g_, p);
        if (!other_) return;
        const size_t key = (g_.log.size() << 4) ^ size_t(p);
        if (alt_ && key == altKey_) return;
        if (!alt_) alt_.reset(new Game());
        firmside::view(g_, p, *alt_);
        altKey_ = key;
    }
    void turnOver() {
        if (!canTurn()) return;
        other_ = !other_;
        altKey_ = ~size_t(0);
        refreshSide();
        audio::play(audio::Sfx::Toggle);
        base_.reset();
        if (open_) {
            items_ = buildItems(G(), order_[size_t(sel_)], viewer_, zone_);
            rects_.clear();
            if (item_ >= int(items_.size())) item_ = 0;
        }
    }
    void hintBar(Canvas& c, std::vector<std::pair<std::string, std::string>> h) {
        if (canTurn()) h.insert(h.end() - 1, {"R2", sideHint()});
        drawHintBar(c, h);
    }
    bool other_ = false, clickSide_ = false;
    std::unique_ptr<Game> alt_;
    size_t altKey_ = ~size_t(0);
    int viewer_;
    std::vector<int> order_;
    int sel_ = 0, zone_ = kZUnits, item_ = 0;
    bool open_ = false;
    uint32_t liftT0_ = 0;
    std::unique_ptr<InfoScreen> sub_;
    int bigOpen_ = 0, bigScroll_ = 0, bigH_ = 0;
    int pickPlayer_ = -1, zonePick_ = -1;
    std::unique_ptr<Canvas> flat_, base_;
    double flatScale_ = 1;
    uint64_t baseKey_ = 0;
    float qx_[kZoneCount][4] = {}, qy_[kZoneCount][4] = {};
    bool quadsOk_ = false;
    std::vector<Item> items_;
    std::vector<Rect> rects_;
};

}  // namespace

bool available() {
#if defined(__arm__)
    return false;  // (owner: the Windows and Steam Deck builds only - the Miyoo keeps its faction sheet)
#else
    return true;
#endif
}

std::unique_ptr<InfoScreen> make(const Game& g, int viewer, int start, int zone, bool open) {
    if (!factionsChosen(g)) return makeNotYetScreen(g);  // (0.89.93: Twilight's Fall before the kings - no faction to show)
    return std::unique_ptr<InfoScreen>(new Overview(g, viewer, start, zone, open));
}

}  // namespace factable
