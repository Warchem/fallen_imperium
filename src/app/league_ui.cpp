// League mode screens - see league_ui.h.
#include "app/league_ui.h"
#include "app/title_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "engine/data.h"
#include "engine/personality.h"
#include "game/profile.h"
#include "gfx/font.h"
#include "ui/backdrops.h"
#include "ui/emblems.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/menu_page.h"
#include "ui/icons.h"
#include "ui/newgame_bg.h"
#include "ui/pcolors.h"
#include "ui/retro.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace leagueui {
namespace {

struct GuideBlurb {
    const char* key;
    const char* difficulty;
    const char* tags;
    const char* text;
};
#include "app/gen/faction_blurbs.inc"

int* g_target = nullptr;
void pickHit(Rect r, int i) {
    hits::add(r, [i] {
        if (g_target) *g_target = i;
    });
}
const GuideBlurb* blurbOf(int f) {
    if (f < 0) return nullptr;
    for (const GuideBlurb& b : kGuideBlurbs)
        if (!std::strcmp(b.key, ti::kFactions[f].key)) return &b;
    return nullptr;
}

constexpr uint32_t kDone = rgb(232, 182, 76), kGoing = rgb(84, 196, 232), kOpenC = rgb(92, 204, 122);

const char* archName(int a) { return a >= 0 && a < int(ti::Arch::Count) ? ti::kArchetypes[a].name : ""; }
std::string ordinal(int place) {
    static const char* k[] = {"1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th"};
    return place >= 0 && place < 8 ? k[place] : "-";
}
void heading(Canvas& c, const std::string& title, const std::string& sub) {
    if (holo::on()) {  // (the PC interface: the frame says where you are)
        { menupage::Page pg(c, "Career \xC2\xB7 " + title, "Back", 31); }
        if (!sub.empty()) drawTextAligned(c, FONT_XS, 0, 36, 640, Align::Center, fitText(FONT_XS, sub, 620), theme::text);
        return;
    }
    drawTextAligned(c, FONT_LG, 0, 10, 640, Align::Center, title, theme::gold);
    if (!sub.empty()) drawTextAligned(c, FONT_XS, 0, 36, 640, Align::Center, sub, theme::dim);
}
void medal(Canvas& c, const LeagueDef* d, float cx, float cy, float r, RowState st, uint32_t now) {
    if (!d) return;
    const emblems::State es = st == kFinished ? emblems::kEarned : st == kLocked ? emblems::kLocked : emblems::kOpen;
    if (d->emblem && *d->emblem) {
        emblems::draw(c, d->emblem, cx, cy, r, d->color, es, now);
        return;
    }
    // the Custom League has no emblem: a plain token with a pencil-like mark
    c.fillCircle(cx, cy, r, st == kLocked ? rgb(40, 44, 58) : mix(rgb(30, 30, 50), d->color, 90));
    c.ring(cx, cy, r, std::max(1.f, r * 0.08f), st == kLocked ? rgb(80, 86, 104) : d->color);
    drawTextAligned(c, r >= 14.f ? FONT_SMB : FONT_XS, int(cx - r), int(cy - (r >= 14.f ? 8 : 6)), int(2 * r), Align::Center, "+",
                    st == kLocked ? rgb(110, 116, 134) : theme::text);
}
// a colour swatch with its finish
void swatch(Canvas& c, int colour, float cx, float cy, float r, uint32_t seed) {
    if (colour < 0) return;
    {
        pcolours::Finish fin(c, pcolours::around(cx, cy, r + 1.f, r + 1.f), colour, seed);
        c.fillCircle(cx, cy, r, pcolours::base(colour));
    }
    c.ring(cx, cy, r + 0.5f, 1.f, rgb(10, 10, 16));
}
std::string statusLine(const LadderEntry& e) {
    const LeagueDef* d = e.def;
    switch (e.state) {
    case kFinished: return "Finished";
    case kInProgress: return "Game " + std::to_string(e.game + 1) + " of " + std::to_string(d->maxGames) + " \xC2\xB7 " + std::to_string(e.points) + " / " +
                             std::to_string(d->target) + " points";
    case kOpen: return "Open - first to " + std::to_string(d->target) + " points in " + std::to_string(d->maxGames) + " games";
    default: {
        const LeagueDef* a = league::find(d->after ? d->after : "");
        return std::string("Locked - finish the ") + (a ? a->name : "league before it");
    }
    }
}
std::string rulesLine(const LeagueDef* d) {
    std::string s;
    auto add = [&](const std::string& x) { s += (s.empty() ? "" : " \xC2\xB7 ") + x; };
    if (d->factionDraft) add("Faction draft");
    else if (d->pool == league::kPoolPlayer) add("You pick your faction");
    else add("Factions dealt");
    add(d->kingslay ? "Kingslay on" : "No Kingslay");
    add(d->freeRefills ? "Free refills" : "No free refills");
    add(d->x1 ? "X-1 trades" : "No X-1");
    return s;
}
std::string modulesLine(const LeagueDef* d, bool compact = false) {
    if (compact) {  // (0.85.2: the Blue Reverie leagues - the long line didn't fit)
        std::string s = "Base + PoK";
        const char* nm[] = {"Codex", "Uncharted", "Thunder's Edge", "Discordant", "Absol", "Monuments+", "Blue Reverie"};
        for (int b = 0; b < 7; ++b)
            if (d->modules & (1 << b)) s += std::string(", ") + nm[b];
        return s;
    }
    std::string s = "Base + Prophecy of Kings";
    if (d->modules & 1) s += ", Codex";
    if (d->modules & 2) s += ", Uncharted Space";
    if (d->modules & 4) s += ", Thunder's Edge";
    if (d->modules & 8) s += ", Discordant Stars";
    if (d->modules & 16) s += ", Absol's Agendas";  // (0.85.2: the Blue Reverie leagues)
    if (d->modules & 32) s += ", Monuments+";
    if (d->modules & 64) s += ", Blue Reverie";
    return s;
}
void factionChip(Canvas& c, int faction, int x, int y, int size) {
    c.fillCircle(float(x + size / 2), float(y + size / 2), float(size) / 2.f + 1.f, rgb(14, 18, 32));
    if (faction >= 0) drawFactionIcon(c, faction, x, y, size);
    else c.ring(float(x + size / 2), float(y + size / 2), float(size) / 2.f - 1.f, 1.f, theme::faint);
}
void button(Canvas& c, Rect b, const std::string& label, bool sel, bool big, uint32_t now) {
    if (holo::on()) {
        holo::button(c, b, label, sel ? "A" : "", big ? holo::Btn_::Primary : sel ? holo::Btn_::On : holo::Btn_::Plain, big);
        if (sel) c.frameRect(b.x - 2, b.y - 2, b.w + 4, b.h + 4, big ? holo::tint() : holo::trim(), 1);
        return;
    }
    if (sel) {
        const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
        c.fillRoundRect(b.x, b.y, b.w, b.h, 8, big ? theme::gold : theme::panelHi, 245);
        c.frameRoundRect(b.x, b.y, b.w, b.h, 8, mix(theme::goldDim, theme::gold, int(pulse * 255)), 2);
    } else {
        c.fillRoundRect(b.x, b.y, b.w, b.h, 8, theme::panelHi, 220);
        c.frameRoundRect(b.x, b.y, b.w, b.h, 8, theme::border, 1);
    }
    const FontData& f = big ? FONT_MDB : FONT_SMB;
    drawTextAligned(c, f, b.x, b.y + (b.h - f.lineHeight) / 2, b.w, Align::Center, label, sel && big ? theme::black : theme::text);
}
// ================================================================ the PC interface (boards Career A, Faction draft, Rivals)
// where each league sits in the galaxy (0..1 across and down; the owner's map of 2026-12-24)
struct GalaxySpot {
    float x, y;
    bool big;
};
GalaxySpot galaxySpot(const LeagueDef* d) {
    static const struct {
        const char* id;
        int x, y;
    } kAt[] = {{"bronze", 190, 640}, {"silver", 500, 520}, {"gold", 800, 400}, {"ultimate", 1070, 250}, {"lantern", 80, 500}, {"ionstorm", 260, 470}, {"sunset", 220, 770},
               {"grand", 360, 330}, {"spacequest", 500, 290}, {"scpt", 630, 330}, {"caco", 260, 200}, {"pearl", 650, 640}, {"grid", 520, 740}, {"blueprint", 400, 805},
               {"crystal", 700, 200}, {"ashfall", 860, 170}, {"forge", 985, 345}, {"arsenal", 920, 580}, {"necropolis", 1080, 640}, {"tempest", 790, 720},
               {"pilgrimage", 1120, 470}, {"reverie", 110, 260}, {"builder", 1040, 800}};
    for (const auto& k : kAt)
        if (!std::strcmp(k.id, d->id)) {
            const bool big = !std::strcmp(k.id, "bronze") || !std::strcmp(k.id, "silver") || !std::strcmp(k.id, "gold") || !std::strcmp(k.id, "ultimate");
            return {float(k.x) / 1190.f, (float(k.y) - 110.f) / 730.f, big};
        }
    return {0.08f, 0.95f, false};
}
// a league's emblem in the galaxy: in its own colours - dimmed while it is locked, a gold ring once it is won
void world(Canvas& c, const LeagueDef* d, float cx, float cy, float r, RowState st, uint32_t now) {
    if (d->emblem && *d->emblem) emblems::draw(c, d->emblem, cx, cy, r, d->color, emblems::kEarned, now);
    else medal(c, d, cx, cy, r, st, now);
    if (st == kLocked) c.fillCircle(cx, cy, r + 0.6f, rgb(5, 10, 18), 150);
    if (st == kFinished) c.ring(cx, cy, r + 3.f, 1.8f, kDone);
}
uint32_t stateColour(RowState s) { return s == kFinished ? kDone : s == kInProgress ? kGoing : s == kOpen ? kOpenC : theme::faint; }

// the chosen league beside the map: what it is, its table, its rivals, the reward, the buttons
void leaguePanel(Canvas& c, Rect P, const LadderEntry& e, uint32_t now, bool map) {
    const LeagueDef* d = e.def;
    const Rect in = holo::window(c, P, "Selected league", "", 0, false);
    const int x = in.x + 12, w = in.w - 24, bottom = P.y + P.h - 10;
    int y = in.y + 9;
    world(c, d, float(x + 21), float(y + 21), 19.f, e.state, now);
    {
        const FontData& nf = textWidth(FONT_LG, d->name) <= w - 50 ? FONT_LG : FONT_MDB;
        drawText(c, nf, x + 50, y + 2, fitText(nf, d->name, w - 50), theme::text);
        menupage::words(c, FONT_XS, x + 50, y + 24, w - 50, statusLine(e), stateColour(e.state), 2, 13);
    }
    y += 53;
    y = menupage::words(c, FONT_XS, x, y, w, d->notes, rgb(200, 212, 226), 3, 13) + 4;
    auto kv = [&](const char* k, const std::string& v) {
        const int kw = textWidth(FONT_XS, k) + 12;
        drawText(c, FONT_XS, x, y, k, theme::dim);
        const std::vector<std::string> ls = wrapText(FONT_XS, v, w - kw);
        for (size_t i = 0; i < ls.size() && i < 2; ++i) drawTextAligned(c, FONT_XS, x, y + int(i) * 13, w, Align::Right, i == 1 && ls.size() > 2 ? fitText(FONT_XS, ls[i] + "...", w - kw) : ls[i], theme::text);
        y += 13 * std::max(1, int(std::min<size_t>(2, ls.size()))) + 2;
        holo::rule(c, x, x + w, y - 1, 30);
    };
    kv("Table", std::to_string(d->players) + " players \xC2\xB7 " + league::difficultyName(d->difficulty) + " bots \xC2\xB7 " + std::to_string(d->vp) + " VP");
    kv("Galaxy", league::galaxyName(d->galaxy));
    kv("Rules", d->x1 ? rulesLine(d).substr(0, rulesLine(d).size() - 7) : rulesLine(d));
    kv("Cards", textWidth(FONT_XS, modulesLine(d)) <= (w - 50) * 2 ? modulesLine(d) : modulesLine(d, true));
    // the buttons, from the foot up
    const std::string verb = e.state == kInProgress ? "Continue" : e.state == kLocked ? "Locked" : e.state == kFinished ? "Play again" : d->builder ? "Coming later" : "Open";
    const Rect a{x, bottom - 30, w, 30}, r1{x, a.y - 27, (w - 6) / 2, 23}, r2{x + (w - 6) / 2 + 6, a.y - 27, w - 6 - (w - 6) / 2, 23};
    holo::button(c, a, verb, "A", e.state == kLocked || d->builder ? holo::Btn_::Off : holo::Btn_::Primary, true);
    holo::button(c, r1, "Rivals", "X");
    holo::button(c, r2, map ? "List" : "Map", "Y");
    hits::addButton(a, Btn::A);
    hits::addButton(r1, Btn::X);
    hits::addButton(r2, Btn::Y);
    // the reward, over them
    const int ry = r1.y - 48;
    holo::label(c, x, ry, "Reward");
    int rx = x;
    const int half = w / 2;
    if (d->emblem && *d->emblem) {
        emblems::draw(c, d->emblem, float(rx + 12), float(ry + 29), 11.f, d->color, emblems::kEarned, now);
        menupage::words(c, FONT_XS, rx + 28, ry + (textWidth(FONT_XS, emblems::name(d->emblem)) > half - 32 ? 16 : 22), half - 32, emblems::name(d->emblem), theme::text, 2, 13);
        rx += half;
    }
    if (d->unlockFaction && *d->unlockFaction) {
        const int f = ti::findFaction(d->unlockFaction);
        if (e.state == kFinished) factionChip(c, f, rx + 1, ry + 18, 22);
        else {
            c.ring(float(rx + 12), float(ry + 29), 10.f, 1.5f, rgb(150, 120, 220));
            drawTextAligned(c, FONT_SMB, rx + 1, ry + 22, 22, Align::Center, "?", rgb(190, 170, 240));
        }
        menupage::words(c, FONT_XS, rx + 28, ry + 16, half - 30, e.state == kFinished ? (f >= 0 ? ti::factionShortName(f) : d->unlockFaction) + std::string(", yours to play") : "A secret faction", theme::text, 2, 13);
    } else if (d->colour >= 0) {
        swatch(c, d->colour, float(rx + 12), float(ry + 29), 10.f, 7);
        menupage::words(c, FONT_XS, rx + 28, ry + 16, half - 30, std::string(pcolours::info(d->colour).name) + " colour", theme::text, 2, 13);
    } else if (!(d->emblem && *d->emblem)) menupage::words(c, FONT_XS, rx, ry + 16, w, d->reward, theme::text, 2, 13);
    // the rivals, in what is left
    const std::vector<const RivalDef*> rv = league::rivalsOf(d->id);
    y += 3;
    holo::label(c, x, y, d->rivals > 0 ? "Rivals \xC2\xB7 " + std::to_string(d->rivals) + " at a table" : "No named rivals");
    y += 16;
    const int fit = std::max(0, (ry - 6 - y) / 20) * 2;
    for (int i = 0; i < int(rv.size()) && i < fit; ++i) {
        const int xx = x + (i % 2) * (half + 2), yy = y + (i / 2) * 20;
        const bool more = i == fit - 1 && int(rv.size()) > fit;
        if (more) {
            drawText(c, FONT_XS, xx, yy + 2, "+" + std::to_string(int(rv.size()) - i) + " more (Rivals)", theme::dim);
            break;
        }
        factionChip(c, ti::findFaction(rv[size_t(i)]->faction), xx, yy, 16);
        drawText(c, FONT_XS, xx + 20, yy + 2, fitText(FONT_XS, rv[size_t(i)]->name, half - 22), e.state == kLocked ? theme::dim : theme::text);
    }
}

void drawPadlock(Canvas& c, float x, float y) {
    c.fillCircle(x, y, 7.f, rgb(6, 12, 22), 235);
    c.line(x - 2.2f, y - 1.f, x - 2.2f, y - 3.2f, rgb(201, 213, 226), 1.1f);
    c.line(x - 2.2f, y - 3.2f, x, y - 4.6f, rgb(201, 213, 226), 1.1f);
    c.line(x, y - 4.6f, x + 2.2f, y - 3.2f, rgb(201, 213, 226), 1.1f);
    c.line(x + 2.2f, y - 3.2f, x + 2.2f, y - 1.f, rgb(201, 213, 226), 1.1f);
    const float xs[4] = {x - 3.4f, x + 3.4f, x + 3.4f, x - 3.4f}, ys[4] = {y - 1.f, y - 1.f, y + 4.f, y + 4.f};
    c.fillPolygon(xs, ys, 4, rgb(201, 213, 226));
}

int groupOf(const LeagueDef* d);
extern const char* kGroupName[5];

// the Career: the galaxy of leagues (or the list), the chosen league beside it
void drawCareerPc(Canvas& c, const std::vector<LadderEntry>& rows, int sel, uint32_t now, bool map) {
    if (rows.empty()) return;
    int done = 0;
    for (const LadderEntry& e : rows) done += e.state == kFinished;
    const uint32_t tint = holo::tint();
    if (map) {  // deep space: a glow in the hologram's colour, the galaxy's arm, stars
        const int ox = c.viewX(), vw = c.width();
        c.setView(0, c.fullWidth());
        c.resetClip();
        c.fillRect(0, 0, c.width(), c.height(), rgb(3, 6, 11));
        const float gx = float(c.width()) * 0.36f, gy = 250.f, gw = float(c.width()) * 0.40f;
        for (int k = 14; k >= 1; --k) {
            const float f = float(k) / 14.f;
            float xs[40], ys[40];
            for (int i = 0; i < 40; ++i) {
                const float a = 6.2831853f * float(i) / 40.f, ex = std::cos(a) * gw * f, ey = std::sin(a) * 175.f * f;
                xs[i] = gx + ex * 0.951f + ey * 0.309f, ys[i] = gy - ex * 0.309f + ey * 0.951f;
            }
            c.fillPolygon(xs, ys, 40, k == 13 || k == 12 || k == 11 ? mix(tint, rgb(255, 255, 255), 20) : tint, k >= 11 && k <= 13 ? 11 : 6);
        }
        uint32_t s = 12345u;
        auto rnd = [&]() { return float((s = s * 1664525u + 1013904223u) >> 16) / 65536.f; };
        for (int i = 0; i < 240; ++i) {
            const float x = rnd() * float(c.width()), y = 34.f + rnd() * 410.f, r = 0.4f + rnd() * 0.6f, tw = 0.75f + 0.25f * std::sin(float(now % 6283U) / 1000.f + float(i));
            c.fillCircle(x, y, r, rgb(255, 255, 255), int((60.f + 160.f * rnd()) * tw));
        }
        c.setView(ox, vw);
    }
    menupage::Page pg(c, "Career \xC2\xB7 " + std::to_string(done) + " of " + std::to_string(rows.size()) + " leagues finished", "Back to menu");
    const int W = pg.W, pw = W >= 800 ? 268 : W >= 760 ? 250 : 236;
    const Rect P{W - pw - 18, 42, pw, c.height() - 44 - 8 - 42};
    if (map) {
        const float x0 = 34.f, y0 = 66.f, aw = float(P.x) - x0 - 34.f, ah = 334.f;
        auto spot = [&](size_t i) {
            const GalaxySpot g = galaxySpot(rows[i].def);
            return std::pair<float, float>(x0 + g.x * aw, y0 + g.y * ah);
        };
        auto indexOf = [&](const char* id) {
            for (size_t i = 0; i < rows.size(); ++i)
                if (id && *id && !std::strcmp(rows[i].def->id, id)) return int(i);
            return -1;
        };
        // the roads: the main one in the trim's colour, the side leagues dashed
        for (size_t i = 0; i < rows.size(); ++i) {
            const int par = indexOf(rows[i].def->after);
            if (par < 0) continue;
            const auto a = spot(size_t(par)), b = spot(i);
            const bool main = galaxySpot(rows[i].def).big, lit = rows[size_t(par)].state == kFinished;
            if (main) c.line(a.first, a.second, b.first, b.second, holo::trim(), lit ? 2.6f : 2.f, lit ? 240 : 170);
            else {
                const float dx = b.first - a.first, dy = b.second - a.second, len = std::sqrt(dx * dx + dy * dy);
                for (float t = 0.f; t < len; t += 7.f) {
                    const float t1 = std::min(len, t + 3.2f);
                    c.line(a.first + dx * t / len, a.second + dy * t / len, a.first + dx * t1 / len, a.second + dy * t1 / len, lit ? holo::trim() : tint, 1.1f, lit ? 190 : 95);
                }
            }
        }
        const bool wide = W >= 760;
        for (int pass = 0; pass < 2; ++pass)  // (the names over every road and world)
            for (size_t i = 0; i < rows.size(); ++i) {
                const LadderEntry& e = rows[i];
                const GalaxySpot g = galaxySpot(e.def);
                const auto p = spot(i);
                const float r = g.big ? (wide ? 21.f : 17.f) : wide ? 13.f : 10.5f;
                const bool on = int(i) == sel;
                if (pass == 0) {
                    if (on) {
                        const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500U) / 1500.f * 6.2831853f);
                        c.fillCircle(p.first, p.second, r + 8.f, holo::trim(), int(46.f + 40.f * pulse));
                        c.ring(p.first, p.second, r + 5.f, 1.8f, holo::trim());
                    } else {
                        c.fillCircle(p.first, p.second, r + 4.f, e.def->color, e.state == kLocked ? 20 : 60);
                    }
                    pickHit(Rect{int(p.first - r) - 6, int(p.second - r) - 4, int(2 * r) + 12, int(2 * r) + 20}, int(i));
                    world(c, e.def, p.first, p.second, r, e.state, e.state == kFinished || on ? now : 0);
                    if (e.state == kInProgress) {
                        const float f = float(e.points) / float(std::max(1, e.def->target));
                        for (int k = 0; k < 32 && float(k) / 32.f <= f; ++k) {
                            const float a0 = -1.5708f + float(k) / 32.f * 6.2831853f, a1 = a0 + 6.2831853f / 32.f;
                            c.line(p.first + std::cos(a0) * (r + 3.f), p.second + std::sin(a0) * (r + 3.f), p.first + std::cos(a1) * (r + 3.f), p.second + std::sin(a1) * (r + 3.f), kGoing, 2.f);
                        }
                    }
                    if (e.state == kLocked) drawPadlock(c, p.first + r * 0.8f, p.second + r * 0.8f);
                } else {
                    const FontData& f = g.big ? FONT_SMB : FONT_XS;
                    const std::string name = !wide && !g.big ? narrowName(f, e.def->name, 74) : std::string(e.def->name);
                    const int tw = textWidth(f, name), tx = std::max(18, std::min(P.x - tw - 6, int(p.first) - tw / 2)), ty = int(p.second + r) + (on ? 7 : 3);
                    c.fillRect(tx - 4, ty, tw + 8, f.lineHeight - 1, rgb(3, 7, 13), 175);
                    drawText(c, f, tx, ty, name, on ? holo::trim() : e.state == kLocked ? rgb(143, 161, 181) : e.state == kFinished ? kDone : rgb(255, 255, 255));
                }
            }
        // what the roads mean
        c.fillRect(30, 49, 22, 2, holo::trim());
        int lx = 58 + drawText(c, FONT_XS, 58, 43, "the main road", theme::dim) + 14;
        for (int k = 0; k < 4; ++k) c.fillRect(lx + k * 6, 49, 4, 1, tint);
        drawText(c, FONT_XS, lx + 28, 43, "side leagues it opens", theme::dim);
    } else {
        const Rect L{18, 42, P.x - 26, P.h};
        holo::glass(c, L, 1, 0, 232);
        int heads = 0;
        for (int g = 0; g < 5; ++g)
            for (const LadderEntry& e : rows)
                if (groupOf(e.def) == g) {
                    ++heads;
                    break;
                }
        // two columns of leagues under their headings
        const int colW = (L.w - 28) / 2, total = int(rows.size()) + heads, per = (total + 1) / 2, step = std::min(26, (L.h - 16) / std::max(1, per + 1));
        int col = 0, y = L.y + 8, k = 0;
        auto next = [&]() {
            y += step;
            if (++k >= per + (col ? 100 : 0) && !col) col = 1, y = L.y + 8;
        };
        for (int g = 0; g < 5; ++g) {
            bool any = false;
            for (const LadderEntry& e : rows) any |= groupOf(e.def) == g;
            if (!any) continue;
            holo::label(c, L.x + 12 + col * (colW + 8), y + step / 2 - 5, kGroupName[g]);
            next();
            for (size_t i = 0; i < rows.size(); ++i) {
                const LadderEntry& e = rows[i];
                if (groupOf(e.def) != g) continue;
                const Rect r{L.x + 8 + col * (colW + 8), y, colW, step - 2};
                pickHit(r, int(i));
                if (int(i) == sel) holo::row(c, r);
                world(c, e.def, float(r.x + 15), float(r.y) + float(r.h) / 2.f, std::min(9.f, float(step) * 0.42f), e.state, e.state == kFinished ? now : 0);
                std::string st = e.state == kFinished ? "Finished" : e.state == kInProgress ? "Game " + std::to_string(e.game + 1) + " of " + std::to_string(e.def->maxGames) : e.state == kOpen ? "Open" : "";
                const int sw = st.empty() ? 14 : textWidth(FONT_XS, st);
                drawText(c, FONT_SMB, r.x + 32, r.y + (r.h - FONT_SMB.lineHeight) / 2, fitText(FONT_SMB, e.def->name, r.w - 46 - sw), e.state == kLocked ? theme::dim : theme::text);
                if (st.empty()) drawPadlock(c, float(r.x + r.w - 12), float(r.y) + float(r.h) / 2.f);
                else drawTextAligned(c, FONT_XS, r.x, r.y + (r.h - FONT_XS.lineHeight) / 2, r.w - 8, Align::Right, st, stateColour(e.state));
                next();
            }
        }
    }
    if (sel >= 0 && sel < int(rows.size())) leaguePanel(c, P, rows[size_t(sel)], now, map);
    pg.hints({{map ? "D-PAD" : "\xE2\x86\x91\xE2\x86\x93", "Choose a league"}, {"A", "Open"}, {"X", "Rivals"}, {"Y", map ? "List" : "Map"}, {"B", "Back"}});
}

// the faction draft (the Career's, and the online group draft)
void drawDraftPc(Canvas& c, const DraftView& v) {
    const LeagueDef* d = v.def;
    menupage::Page pg(c, !d ? "Online game \xC2\xB7 " + v.title : v.pickOnly ? "Career \xC2\xB7 Your faction" : "Career \xC2\xB7 Faction draft");
    const Rect r = pg.panel(822);
    const std::string sub = !d ? v.subtitle
                            : v.pickOnly ? std::string(d->name) + " \xC2\xB7 you keep this faction for the whole league; your rivals keep theirs"
                                         : std::string(d->name) + " \xC2\xB7 game " + std::to_string(v.game + 1) + " \xC2\xB7 a random seat picks first, then round the table; the last to pick is the speaker";
    drawText(c, FONT_XS, r.x, r.y - 3, fitText(FONT_XS, sub, r.w), theme::dim);
    int top = r.y + 15;
    // the picking order
    const int n = int(v.order.size());
    if (n) {
        const int gap = 5, cw = (r.w - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i) {
            const DraftSeat& s = v.order[size_t(i)];
            const Rect b{r.x + i * (cw + gap), top, cw, 46};
            const bool cur = i == v.current && !v.done;
            holo::glass(c, b, cur ? 1 : 0, cur ? holo::trim() : theme::border, 236, false);
            if (s.you) c.fillRect(b.x, b.y, 3, b.h, holo::trim());
            if (s.faction >= 0 && cw >= 86) drawFactionIcon(c, s.faction, b.x + b.w - 27, b.y + 12, 22);
            const int tw = b.w - 14 - (s.faction >= 0 && cw >= 86 ? 24 : 0);
            drawText(c, FONT_XS, b.x + 8, b.y + 2, "Pick " + std::to_string(i + 1) + (i == n - 1 ? (cw < 96 ? " \xC2\xB7 spkr" : " \xC2\xB7 speaker") : ""), i == n - 1 ? holo::trim() : theme::faint);
            drawText(c, FONT_SMB, b.x + 8, b.y + 14, fitText(FONT_SMB, s.you ? "You" : s.name, tw), s.you ? holo::trim() : theme::text);
            drawText(c, FONT_XS, b.x + 8, b.y + 30, s.faction >= 0 ? narrowName(FONT_XS, ti::factionShortName(s.faction), tw) : cur ? "picking..." : "waiting", s.faction >= 0 ? theme::text : cur ? holo::trim() : theme::faint);
        }
        top += 53;
    }
    // the factions on offer
    const int iw = r.w >= 700 ? 264 : 226, gw = r.w - iw - 12, bottomY = r.y + r.h + 4;
    holo::label(c, r.x, top, "On offer \xC2\xB7 " + std::to_string(v.offer.size()));
    {
        const std::string note = !d ? v.offerNote : v.pickOnly && v.offer.size() > 12 ? "every faction this league deals" : "favoured factions come up more often";
        drawTextAligned(c, FONT_XS, r.x, top - 1, gw, Align::Right, fitText(FONT_XS, note, gw - 110), theme::faint);
    }
    const Rect G{r.x, top + 16, gw, bottomY - top - 16};
    const int cnt = int(v.offer.size()), cols = cnt <= 9 ? 3 : cnt <= 16 ? 4 : 5, rowsN = std::max(1, (cnt + cols - 1) / cols), gap = 6;
    const int cardW = (G.w - (cols - 1) * gap - (rowsN > 4 ? 8 : 0)) / cols;
    int cardH = std::min(96, (G.h - (rowsN - 1) * gap) / rowsN), firstRow = 0, vis = rowsN;
    if (cardH < 60) {
        cardH = 62;
        vis = std::max(1, (G.h + gap) / (cardH + gap));
        firstRow = std::max(0, std::min(rowsN - vis, std::max(0, v.sel) / cols - vis / 2));
        drawScrollBar(c, Rect{G.x + G.w - 4, G.y, 4, vis * (cardH + gap) - gap}, firstRow, vis, rowsN);
    }
    const int icon = std::min(48, cardH - 36);
    for (int k = 0; k < cnt; ++k) {
        const int f = v.offer[size_t(k)], row = k / cols - firstRow;
        if (row < 0 || row >= vis) continue;
        const Rect b{G.x + (k % cols) * (cardW + gap), G.y + row * (cardH + gap), cardW, cardH};
        int taker = -1;
        for (int i = 0; i < n; ++i)
            if (v.order[size_t(i)].faction == f) taker = i;
        const bool blockedF = taker < 0 && std::find(v.blocked.begin(), v.blocked.end(), f) != v.blocked.end();
        const bool lockedF = std::find(v.locked.begin(), v.locked.end(), f) != v.locked.end();
        const bool sel = k == v.sel && taker < 0;
        holo::glass(c, b, sel ? 2 : 0, sel ? holo::trim() : theme::border, 240, false);
        pickHit(b, k);
        drawFactionIcon(c, f, b.x + (b.w - icon) / 2, b.y + 4, icon, taker >= 0 ? 60 : lockedF || blockedF ? 120 : 255);
        const int ty = b.y + icon + 5;
        drawTextAligned(c, FONT_SMB, b.x, ty, b.w, Align::Center, narrowName(FONT_SMB, ti::factionShortName(f), b.w - 6), taker >= 0 || lockedF || blockedF ? theme::faint : theme::text);
        std::string note;
        uint32_t nc = theme::faint;
        if (blockedF) note = "the Keleres need a home", nc = theme::red;
        else if (taker >= 0) note = "taken by " + (v.order[size_t(taker)].you ? std::string("you") : v.order[size_t(taker)].name);
        else if (lockedF) note = "locked for you", nc = theme::red;
        else if (d && league::listHas(d->favoured, ti::kFactions[f].key)) note = "\xE2\x98\x85 favoured", nc = holo::trim();
        else if (const GuideBlurb* bl = blurbOf(f)) {
            note = bl->difficulty;
            if (textWidth(FONT_XS, note) > b.w - 6 && note.find('-') != std::string::npos) note.resize(note.find('-'));
        }
        drawTextAligned(c, FONT_XS, b.x, ty + 15, b.w, Align::Center, fitText(FONT_XS, note, b.w - 6), nc);
    }
    // the highlighted one, and the button
    const Rect I{r.x + r.w - iw, top, iw, bottomY - top};
    holo::glass(c, I, 1, 0, 240, false);
    const bool yours = v.pickOnly || (!v.done && v.current >= 0 && v.current < n && v.order[size_t(v.current)].you);
    const Rect btn{I.x + 10, I.y + I.h - 40, I.w - 20, 30};
    if (v.sel >= 0 && v.sel < cnt) {
        const int f = v.offer[size_t(v.sel)];
        drawFactionIcon(c, f, I.x + 12, I.y + 10, 42);
        std::vector<std::string> nameL = wrapText(FONT_MDB, ti::kFactions[f].name, I.w - 72);
        const FontData* nf = &FONT_MDB;
        if (nameL.size() > 2) nf = &FONT_SMB, nameL = wrapText(FONT_SMB, ti::kFactions[f].name, I.w - 72);
        if (nameL.size() > 2) nameL.resize(2);
        int ny = I.y + (nameL.size() > 1 ? 6 : 12);
        for (const std::string& l : nameL) drawText(c, *nf, I.x + 62, ny, l, theme::text), ny += nf->lineHeight;
        int bottom = btn.y - 6;
        if (std::find(v.locked.begin(), v.locked.end(), f) != v.locked.end()) {
            const league::LeagueDef* by = league::find(profile::factionLeague(ti::kFactions[f].key));
            const std::string how = "Locked for you: finish the " + std::string(by ? by->name : "its league") + " in the Career to play as them. The bots may draft them.";
            const int yy = btn.y - 4 - 13 * int(wrapText(FONT_XS, how, I.w - 24).size());
            menupage::words(c, FONT_XS, I.x + 12, yy, I.w - 24, how, theme::red, 0, 13);
            bottom = yy - 4;
        }
        if (const GuideBlurb* b = blurbOf(f)) {
            drawText(c, FONT_XS, I.x + 62, ny, b->difficulty, holo::trim());
            int yy = std::max(I.y + 58, ny + 17);
            yy = menupage::words(c, FONT_XS, I.x + 12, yy, I.w - 24, b->tags, holo::tintText(), 0, 13) + 4;
            const FitWrap fw = fitWrap({&FONT_SM, &FONT_XS}, b->text, I.w - 24, bottom - yy, -1);
            for (const std::string& l : fw.lines) {
                if (yy + fw.font->lineHeight > bottom + 2) break;
                drawText(c, *fw.font, I.x + 12, yy, l, rgb(205, 214, 226));
                yy += fw.step;
            }
        }
        std::string what = v.done ? (v.pickOnly ? "Play the first game" : "Start the game") : yours ? "Take " + std::string(ti::factionShortName(f)) : "Hurry them";
        bool can = v.hints.empty();  // (an online draft says itself what A does - and a friend waiting for the host has no A at all)
        for (const auto& h : v.hints)
            if (h.first == "A") {
                can = true;
                if (!yours) what = h.second;
            }
        if (can) {
            holo::button(c, btn, what, "A", v.done || yours ? holo::Btn_::Primary : holo::Btn_::Plain, v.done || yours);
            hits::addButton(btn, Btn::A);
        } else {
            holo::button(c, btn, v.done ? "Waiting for the host" : "Waiting for the others", "", holo::Btn_::Off);
        }
    }
    if (!v.hints.empty()) pg.hints(v.hints);
    else if (v.done) pg.hints({{"A", v.pickOnly ? "Keep it - play the first game" : "Start the game"}, {"B", "Back"}});
    else if (yours) pg.hints({{"D-PAD", "Choose"}, {"A", "Take it"}, {"B", "Back"}});
    else pg.hints({{"A", "Hurry"}, {"B", "Back"}});
}

// the rival commanders, two across, six to a page
void drawRivalsPc(Canvas& c, const LeagueDef* lg, const std::vector<RivalCard>& cards, int sel) {
    menupage::Page pg(c, "Career \xC2\xB7 Rival commanders");
    const Rect r = pg.panel(822);
    holo::label(c, r.x, r.y - 3, (lg ? std::string(lg->name) + " \xC2\xB7 " : std::string()) + "they remember every game", true);
    const size_t first = size_t(std::max(0, sel) / 6 * 6);
    if (cards.size() > 6) drawTextAligned(c, FONT_XS, r.x, r.y - 4, r.w, Align::Right, "page " + std::to_string(first / 6 + 1) + " of " + std::to_string((cards.size() + 5) / 6), theme::dim);
    const int gap = 8, cw = (r.w - gap) / 2, ch = (r.h - 14 - 2 * gap) / 3;
    for (size_t i = first; i < cards.size() && i < first + 6; ++i) {
        const RivalCard& k = cards[i];
        const RivalDef* d = k.def;
        const size_t at = i - first;
        const Rect R{r.x + int(at % 2) * (cw + gap), r.y + 14 + int(at / 2) * (ch + gap), cw, ch};
        const bool s = int(i) == sel;
        pickHit(R, int(i));
        holo::glass(c, R, s ? 2 : 0, s ? holo::tint() : theme::border, 240, false);
        const int f = ti::findFaction(d->faction);
        factionChip(c, f, R.x + 10, R.y + 9, 36);
        const int x = R.x + 56, w = R.w - 66, foot = R.y + R.h - 18;
        drawText(c, FONT_MDB, x, R.y + 5, fitText(FONT_MDB, d->name, w), theme::text);
        drawText(c, FONT_XS, x, R.y + 24, fitText(FONT_XS, std::string(f >= 0 ? ti::factionShortName(f) : "?") + " \xC2\xB7 " + archName(d->arch), w), holo::trim());
        int y = R.y + 39;
        const int g = std::max(1, std::min(3, (foot - y) / 13 - 1));
        y = menupage::words(c, FONT_XS, x, y, w, std::string("Grudge: ") + d->grudge, rgb(240, 160, 140), g, 13);
        if (y + 13 <= foot) menupage::words(c, FONT_XS, x, y, w, std::string("\"") + d->taunt + "\"", rgb(214, 224, 236), std::max(1, (foot - y) / 13), 13);
        const int room = w - (k.commander ? 96 : 0);
        std::string rec = rivalRecord(k, false);
        if (textWidth(FONT_XS, rec) > room) rec = rivalRecord(k, true);
        drawText(c, FONT_XS, x, foot, fitText(FONT_XS, rec, room), theme::faint);
        if (k.commander) drawTextAligned(c, FONT_XS, R.x, foot, R.w - 10, Align::Right, "\xE2\x98\x85 In Casual Game", holo::trim());
    }
    pg.hints({{"D-PAD", "Choose"}, {"A", "Read the card"}, {"L1/R1", "Page"}, {"B", "Back"}});
}

// the table's order of the groups on the list (A): the main ladder, then what each of its leagues opens
int groupOf(const LeagueDef* d) {
    if (d->gate && *d->gate) return 4;  // (0.88.6) the hidden league: its own group, under the Ultimate League on the map
    const std::string id = d->id;
    if (id == "bronze" || id == "silver" || id == "gold" || id == "ultimate") return 0;
    const std::string a = d->after ? d->after : "";
    return a == "bronze" ? 1 : a == "silver" ? 2 : 3;
}
const char* kGroupName[5] = {"The ladder", "After Bronze", "After Silver", "After Gold", "Secret"};

}  // namespace

void setPickTarget(int* target) { g_target = target; }

void drawToast(Canvas& c, const std::string& text) {
    const int w = std::min(600, textWidth(FONT_SM, text) + 40);
    const Rect r{320 - w / 2, 396, w, 30};
    c.fillRoundRect(r.x, r.y, r.w, r.h, 10, rgb(30, 18, 24), 245);
    c.frameRoundRect(r.x, r.y, r.w, r.h, 10, theme::gold, 1);
    drawTextAligned(c, FONT_SM, r.x, r.y + 8, r.w, Align::Center, fitText(FONT_SM, text, r.w - 16), theme::text);
}

void drawBackdrop(Canvas& c, uint32_t now) {
    if (holo::on()) {  // (the PC interface: the title's own sky, a little darker)
        titleScreenBackdrop(c, now);
        c.fillRect(0, 0, 640, 480, rgb(4, 6, 14), 90);
        return;
    }
    if (retro::on()) {
#if defined(__arm__)
        backdrops::drawRetroNewGame(c, now);
#else
        newgamebg::draw(c, now);
#endif
    } else if (!(retro::hd() && backdrops::drawVoidfallNewGame(c, now)))
        drawSpaceBackground(c, false);
    c.fillRect(0, 0, 640, 480, rgb(4, 6, 14), 110);  // (a little darker: the screens are mostly text)
}

// ---------------------------------------------------------------- the ladder, A: a list and the chosen league in detail
void drawLadder(Canvas& c, const std::vector<LadderEntry>& rows, int sel, uint32_t now) {
    if (holo::on()) {
        drawCareerPc(c, rows, sel, now, false);
        return;
    }
    int done = 0;
    for (const LadderEntry& e : rows) done += e.state == kFinished;
    heading(c, "Career", std::to_string(done) + " of " + std::to_string(rows.size()) +
                                 " leagues finished \xC2\xB7 finish a league to earn its emblem and its reward");
    // the list, grouped
    const Rect L{10, 50, 244, 392};
    drawPanel(c, L, theme::panel, theme::border, 10, 230);
    int y = L.y + 6;
    // (0.85.2: the three Blue Reverie leagues - 19 rows; 0.88.0: 22 rows overflowed under the hint bar - the step shrinks to fit
    // the panel: 4 group headings of 14 and 2 px each)
    int groups = 0;
    for (int g = 0; g < 5; ++g)
        for (const LadderEntry& e : rows)
            if (groupOf(e.def) == g) {
                ++groups;
                break;
            }
    const int fit = rows.empty() ? 19 : (L.h - 12 - groups * 14) / int(rows.size());
    const int step = std::max(13, std::min(rows.size() > 16 ? 17 : 19, fit));  // (0.88.6: 23 rows in 5 groups - 13 a row)
    for (int g = 0; g < 5; ++g) {
        bool any = false;  // (0.88.6: the Secret group only once its league is open)
        for (const LadderEntry& e : rows) any = any || groupOf(e.def) == g;
        if (!any) continue;
        drawText(c, FONT_XS, L.x + 10, y, kGroupName[g], theme::faint);
        y += 12;
        for (size_t i = 0; i < rows.size(); ++i) {
            const LadderEntry& e = rows[i];
            if (groupOf(e.def) != g) continue;
            const Rect rr{L.x + 4, y, L.w - 8, step - 1};
            pickHit(rr, int(i));
            if (int(i) == sel) {
                c.fillRoundRect(rr.x, rr.y, rr.w, rr.h, 5, theme::panelHi, 240);
                c.frameRoundRect(rr.x, rr.y, rr.w, rr.h, 5, theme::gold, 1);
            }
            medal(c, e.def, float(rr.x + 13), float(rr.y) + float(step - 1) / 2.f, std::min(7.5f, float(step) * 0.44f), e.state,
                  e.state == kFinished ? now : 0);
            const uint32_t tc = e.state == kLocked ? theme::faint : int(i) == sel ? theme::text : rgb(196, 202, 218);
            drawText(c, FONT_SMB, rr.x + 27, rr.y + (step >= 17 ? 2 : 0), fitText(FONT_SMB, e.def->name, 140), tc);
            std::string st;
            uint32_t sc = theme::faint;
            if (e.state == kFinished) st = "\xE2\x9C\x93", sc = kDone;
            else if (e.state == kInProgress) st = std::to_string(e.game) + "/" + std::to_string(e.def->maxGames), sc = kGoing;
            else if (e.state == kOpen) st = "Open", sc = kOpenC;
            else st = "Locked";
            drawTextAligned(c, FONT_XS, rr.x, rr.y + (step >= 17 ? 4 : 2), rr.w - 6, Align::Right, st, sc);
            y += step;
        }
        y += 2;
    }
    // the chosen league
    if (sel < 0 || sel >= int(rows.size())) return;
    const LadderEntry& e = rows[size_t(sel)];
    const LeagueDef* d = e.def;
    const Rect R{262, 50, 368, 392};
    drawPanel(c, R, theme::panel, mix(theme::border, d->color, 90), 10, 235);
    c.fillRoundRect(R.x + 1, R.y + 1, R.w - 2, 70, 10, mix(theme::panel, d->color, 30), 255);
    medal(c, d, float(R.x + 40), float(R.y + 36), 28.f, e.state, now);
    drawText(c, FONT_LG, R.x + 78, R.y + 12, fitText(FONT_LG, d->name, R.w - 88), e.state == kLocked ? theme::dim : theme::text);
    drawText(c, FONT_SM, R.x + 78, R.y + 40, statusLine(e),
             e.state == kFinished ? kDone : e.state == kInProgress ? kGoing : e.state == kOpen ? kOpenC : theme::faint);
    int ty = R.y + 78;
    for (const std::string& l : wrapText(FONT_SM, d->notes, R.w - 24)) {
        if (ty > R.y + 78 + 15 * 3) break;
        drawText(c, FONT_SM, R.x + 12, ty, l, rgb(200, 206, 222));
        ty += 15;
    }
    ty = R.y + 140;
    // the table settings, two columns
    struct KV {
        const char* k;
        std::string v;
    } kv[] = {
        {"Players", std::to_string(d->players)},
        {"Victory", std::to_string(d->vp) + " VP"},
        {"Bots", league::difficultyName(d->difficulty)},
        {"Galaxy", league::galaxyName(d->galaxy)},
        {"Target", std::to_string(d->target) + " points"},
        {"Game limit", std::to_string(d->maxGames) + " games"},
    };
    for (int i = 0; i < 6; ++i) {
        const int x = R.x + 12 + (i % 2) * 178, yy = ty + (i / 2) * 17;
        drawText(c, FONT_XS, x, yy + 2, kv[i].k, theme::faint);
        drawText(c, FONT_SMB, x + 68, yy, kv[i].v, theme::text);
    }
    ty += 54;
    drawText(c, FONT_XS, R.x + 12, ty, fitText(FONT_XS, rulesLine(d), R.w - 24), theme::dim);
    {
        const std::string ml = textWidth(FONT_XS, modulesLine(d)) <= R.w - 24 ? modulesLine(d) : modulesLine(d, true);
        drawText(c, FONT_XS, R.x + 12, ty + 13, fitText(FONT_XS, ml, R.w - 24), theme::dim);
    }
    ty += 32;
    // rivals
    const std::vector<const RivalDef*> rv = league::rivalsOf(d->id);
    drawText(c, FONT_XS, R.x + 12, ty, d->rivals > 0 ? "Rival commanders (" + std::to_string(d->rivals) + " at each table)" : "No named rivals",
             theme::faint);
    ty += 14;
    for (size_t i = 0; i < rv.size() && i < 6; ++i) {
        const int x = R.x + 12 + int(i % 2) * 178, yy = ty + int(i / 2) * 22;
        factionChip(c, ti::findFaction(rv[i]->faction), x, yy, 18);
        drawText(c, FONT_SMB, x + 23, yy + 2, fitText(FONT_SMB, rv[i]->name, 150), e.state == kLocked ? theme::dim : theme::text);
    }
    if (rv.size() > 6) drawText(c, FONT_XS, R.x + 12, ty + 66, "+" + std::to_string(rv.size() - 6) + " more", theme::faint);
    // the reward
    const Rect W{R.x + 8, R.y + R.h - 64, R.w - 16, 56};
    c.fillRoundRect(W.x, W.y, W.w, W.h, 8, rgb(10, 13, 26), 230);
    c.frameRoundRect(W.x, W.y, W.w, W.h, 8, mix(theme::border, theme::gold, 80), 1);
    drawText(c, FONT_XS, W.x + 10, W.y + 4, "Reward", theme::gold);
    int rx = W.x + 10;
    if (d->emblem && *d->emblem) {
        emblems::draw(c, d->emblem, float(rx + 15), float(W.y + 34), 14.f, d->color, emblems::kEarned, now);
        drawText(c, FONT_SMB, rx + 34, W.y + 22, emblems::name(d->emblem), theme::text);
        drawText(c, FONT_XS, rx + 34, W.y + 37, "on the title screen", theme::faint);
        rx += std::max(182, 34 + textWidth(FONT_SMB, emblems::name(d->emblem)) + 14);  // (0.85.2: a long emblem name)
    }
    if (d->unlockFaction && *d->unlockFaction) {  // (0.85.2) a Blue Reverie faction to play - (0.85.3) a secret until it is won
        const int f = ti::findFaction(d->unlockFaction);
        if (e.state == kFinished) {
            factionChip(c, f, rx + 2, W.y + 23, 22);
            drawText(c, FONT_SMB, rx + 30, W.y + 22, fitText(FONT_SMB, f >= 0 ? ti::factionShortName(f) : d->unlockFaction, W.x + W.w - rx - 36),
                     theme::text);
            drawText(c, FONT_XS, rx + 30, W.y + 37, "unlocked - yours to play", theme::faint);
        } else {
            c.fillCircle(float(rx + 13), float(W.y + 34), 11.f, rgb(30, 24, 52));
            c.ring(float(rx + 13), float(W.y + 34), 11.f, 1.5f, rgb(150, 120, 220));
            drawTextAligned(c, FONT_SMB, rx + 2, W.y + 27, 22, Align::Center, "?", rgb(190, 170, 240));
            drawText(c, FONT_SMB, rx + 30, W.y + 22, "A secret faction", theme::text);
            drawText(c, FONT_XS, rx + 30, W.y + 37, "revealed when you win", theme::faint);
        }
    } else if (d->colour >= 0) {
        swatch(c, d->colour, float(rx + 13), float(W.y + 34), 11.f, 7);
        drawText(c, FONT_SMB, rx + 30, W.y + 22, std::string(pcolours::info(d->colour).name), theme::text);
        drawText(c, FONT_XS, rx + 30, W.y + 37, "faction colour", theme::faint);
    } else if (!(d->emblem && *d->emblem)) {
        drawText(c, FONT_SMB, rx, W.y + 24, d->reward, theme::text);
    }
    drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"},
                    {"A", e.state == kInProgress ? "Continue" : e.state == kLocked ? "-" : e.state == kFinished ? "Play again" : "Start"},
                    {"X", "Rivals"},
                    {"Y", "Map"},
                    {"B", "Back"}});
}

// ---------------------------------------------------------------- the ladder, B: a map of the leagues
// where each league sits on the map (shared by the drawing and the D-pad, 0.89.92)
struct MapPos {
    int i;
    float x, y, r;
};
const char* const kMainLadder[4] = {"bronze", "silver", "gold", "ultimate"};
int ladderIndex(const std::vector<LadderEntry>& rows, const std::string& id) {
    for (size_t i = 0; i < rows.size(); ++i)
        if (id == rows[i].def->id) return int(i);
    return -1;
}
std::vector<MapPos> ladderMapPositions(const std::vector<LadderEntry>& rows) {
    if (holo::on()) {  // (the PC interface: where they sit in the galaxy)
        std::vector<MapPos> v;
        for (size_t i = 0; i < rows.size(); ++i) {
            const GalaxySpot g = galaxySpot(rows[i].def);
            v.push_back({int(i), g.x * 560.f, g.y * 400.f, 14.f});
        }
        return v;
    }
    // the main ladder across the top, each with the leagues it opens hanging below it
    const int colX[4] = {86, 250, 430, 572};
    std::vector<MapPos> pos;
    for (int m = 0; m < 4; ++m) {
        const int i = ladderIndex(rows, kMainLadder[m]);
        if (i >= 0) pos.push_back({i, float(colX[m]), 96.f, 26.f});
    }
    for (int m = 0; m < 4; ++m) {  // children: a column of up to 4 under the parent, a second column beside it after that
                                    // (0.88.6: m 3 = the Secret group, under the Ultimate League)
        std::vector<int> kids;
        for (size_t i = 0; i < rows.size(); ++i)
            if (groupOf(rows[i].def) == m + 1) kids.push_back(int(i));
        for (size_t k = 0; k < kids.size(); ++k) {
            const int col = int(k) / 4, row = int(k) % 4;
            const float x = float(colX[m]) + (kids.size() > 4 ? (col == 0 ? -46.f : 46.f) : 0.f);
            pos.push_back({kids[k], x, 176.f + float(row) * 62.f, 17.f});
        }
    }
    return pos;
}
// the list's order on screen: group by group, the rows of each in their order
std::vector<int> ladderListOrder(const std::vector<LadderEntry>& rows) {
    std::vector<int> order;
    for (int g = 0; g < 5; ++g)
        for (size_t i = 0; i < rows.size(); ++i)
            if (groupOf(rows[i].def) == g) order.push_back(int(i));
    return order;
}

void drawLadderMap(Canvas& c, const std::vector<LadderEntry>& rows, int sel, uint32_t now) {
    if (holo::on()) {
        drawCareerPc(c, rows, sel, now, true);
        return;
    }
    int done = 0;
    for (const LadderEntry& e : rows) done += e.state == kFinished;
    heading(c, "Career", std::to_string(done) + " of " + std::to_string(rows.size()) + " leagues finished");
    const char* const* main = kMainLadder;
    auto idx = [&](const std::string& id) { return ladderIndex(rows, id); };
    using Pos = MapPos;
    const std::vector<Pos> pos = ladderMapPositions(rows);
    auto at = [&](int i) -> const Pos* {
        for (const Pos& p : pos)
            if (p.i == i) return &p;
        return nullptr;
    };
    // the lines: the main ladder, and each league to the one that opens it
    for (int m = 0; m + 1 < 4; ++m) {
        const Pos *a = at(idx(main[m])), *b = at(idx(main[m + 1]));
        if (!a || !b) continue;
        const bool lit = rows[size_t(a->i)].state == kFinished;
        c.line(a->x + a->r, a->y, b->x - b->r, b->y, lit ? theme::gold : theme::border, lit ? 3.f : 2.f);
    }
    for (const Pos& p : pos) {
        const LeagueDef* d = rows[size_t(p.i)].def;
        if (groupOf(d) == 0) continue;
        const Pos* par = at(idx(d->after ? d->after : ""));
        if (!par) continue;
        const bool lit = rows[size_t(par->i)].state == kFinished;
        const float midY = par->y + par->r + 24.f;
        c.line(par->x, par->y + par->r, par->x, midY, lit ? theme::goldDim : rgb(40, 50, 78), 1.5f);
        c.line(par->x, midY, p.x, midY, lit ? theme::goldDim : rgb(40, 50, 78), 1.5f);
        c.line(p.x, midY, p.x, p.y - p.r, lit ? theme::goldDim : rgb(40, 50, 78), 1.5f);
    }
    for (const Pos& p : pos) {
        const LadderEntry& e = rows[size_t(p.i)];
        if (p.i == sel) {
            const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
            c.fillCircle(p.x, p.y, p.r + 7.f, theme::gold, int(40.f + 40.f * pulse));
            c.ring(p.x, p.y, p.r + 5.f, 2.f, theme::gold);
        }
        pickHit(Rect{int(p.x - p.r), int(p.y - p.r), int(2 * p.r), int(2 * p.r)}, p.i);
        medal(c, e.def, p.x, p.y, p.r, e.state, e.state == kFinished || p.i == sel ? now : 0);
        if (e.state == kInProgress) {  // a progress arc
            const float f = float(e.points) / float(std::max(1, e.def->target));
            for (int k = 0; k < 24; ++k) {
                if (float(k) / 24.f > f) break;
                const float a0 = -1.5708f + float(k) / 24.f * 6.2831853f, a1 = a0 + 6.2831853f / 24.f;
                c.line(p.x + std::cos(a0) * (p.r + 3.f), p.y + std::sin(a0) * (p.r + 3.f), p.x + std::cos(a1) * (p.r + 3.f),
                       p.y + std::sin(a1) * (p.r + 3.f), kGoing, 2.f);
            }
        }
        const FontData& f = groupOf(e.def) == 0 ? FONT_SMB : FONT_XS;
        drawTextAligned(c, f, int(p.x) - 60, int(p.y + p.r + (groupOf(e.def) == 0 ? 3 : 2)), 120, Align::Center,
                        fitText(f, e.def->name, 118), e.state == kLocked ? theme::faint : p.i == sel ? theme::gold : theme::text);
    }
    // the chosen one, along the bottom
    if (sel >= 0 && sel < int(rows.size())) {
        const LadderEntry& e = rows[size_t(sel)];
        const LeagueDef* d = e.def;
        const Rect B{10, 404, 620, 40};
        drawPanel(c, B, theme::panel, mix(theme::border, d->color, 90), 8, 235);
        drawText(c, FONT_MDB, B.x + 10, B.y + 3, d->name, theme::text);
        drawText(c, FONT_XS, B.x + 10, B.y + 22, statusLine(e) + " \xC2\xB7 " + std::to_string(d->players) + " players \xC2\xB7 " +
                                                    league::difficultyName(d->difficulty) + " bots",
                 theme::dim);
        int rx = B.x + B.w - 10;
        if (d->colour >= 0) {
            const std::string n = pcolours::info(d->colour).name;
            rx -= textWidth(FONT_SMB, n);
            drawText(c, FONT_SMB, rx, B.y + 12, n, theme::text);
            swatch(c, d->colour, float(rx - 13), float(B.y + 20), 9.f, 3);
            rx -= 34;
        }
        if (d->emblem && *d->emblem) {
            const std::string n = emblems::name(d->emblem);
            rx -= textWidth(FONT_SMB, n);
            drawText(c, FONT_SMB, rx, B.y + 12, n, theme::text);
            emblems::draw(c, d->emblem, float(rx - 14), float(B.y + 20), 10.f, d->color, emblems::kEarned, now);
        }
    }
    drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Open"}, {"X", "Rivals"}, {"Y", "List"}, {"B", "Back"}});
}

// ---------------------------------------------------------------- a league in progress
void drawHub(Canvas& c, const HubView& v, uint32_t now) {
    const LeagueDef* d = v.def;
    if (!d) return;
    if (holo::on()) {
        { menupage::Page pg(c, std::string("Career \xC2\xB7 ") + d->name, "Back", 31); }
        world(c, d, 24.f, 49.f, 11.f, kInProgress, now);
    } else {
        medal(c, d, 34.f, 34.f, 22.f, kInProgress, now);
        drawText(c, FONT_LG, 64, 10, d->name, theme::text);
    }
    drawText(c, FONT_SM, holo::on() ? 42 : 64, holo::on() ? 41 : 38,
             "Game " + std::to_string(v.game + 1) + " of " + std::to_string(d->maxGames) + " \xC2\xB7 first to " + std::to_string(d->target) +
                 " points wins the league",
             theme::dim);
    // standings
    const Rect S{10, 62, 360, 300};
    drawPanel(c, S, theme::panel, theme::border, 10, 235);
    drawText(c, FONT_SMB, S.x + 10, S.y + 6, "Standings", theme::gold);
    drawTextAligned(c, FONT_XS, S.x, S.y + 9, S.w - 12, Align::Right, "last game", theme::faint);
    std::vector<Standing> t = v.table;
    std::stable_sort(t.begin(), t.end(), [](const Standing& a, const Standing& b) { return a.points > b.points; });
    int y = S.y + 28;
    const int rowH = std::min(44, (S.h - 34) / std::max<int>(1, int(t.size())));
    const bool compact = rowH < 34;  // (a league with many rivals: one line each)
    for (size_t i = 0; i < t.size(); ++i) {
        const Standing& s = t[i];
        if (s.you) c.fillRoundRect(S.x + 4, y - 2, S.w - 8, rowH - 2, 6, mix(theme::panelHi, theme::gold, 30), 240);
        if (compact) {
            drawText(c, FONT_SMB, S.x + 10, y + 1, std::to_string(i + 1), s.you ? theme::gold : theme::dim);
            factionChip(c, s.faction, S.x + 30, y, 16);
            drawText(c, FONT_SMB, S.x + 52, y + 1, fitText(FONT_SMB, s.name, 150), s.you ? theme::gold : theme::text);
            drawText(c, FONT_XS, S.x + 206, y + 3, fitText(FONT_XS, s.you ? "" : archName(s.arch), 60), theme::faint);
            const int bx = S.x + 52, bw = 196, by = y + rowH - 6;
            c.fillRoundRect(bx, by, bw, 3, 1, rgb(30, 36, 56));
            c.fillRoundRect(bx, by, std::max(2, bw * std::min(s.points, d->target) / std::max(1, d->target)), 3, 1, s.you ? theme::gold : d->color);
            drawTextAligned(c, FONT_SMB, S.x + 250, y + 1, 48, Align::Right, std::to_string(s.points), s.you ? theme::gold : theme::text);
            if (s.lastPlace >= 0)
                drawTextAligned(c, FONT_XS, S.x + 300, y + 3, S.w - 326, Align::Right, ordinal(s.lastPlace), theme::dim);
            if (s.move != 0)
                drawText(c, FONT_XS, S.x + S.w - 22, y + 3, s.move > 0 ? "\xE2\x96\xB2" : "\xE2\x96\xBC", s.move > 0 ? kOpenC : theme::red);
            y += rowH;
            continue;
        }
        drawText(c, FONT_MDB, S.x + 10, y + 4, std::to_string(i + 1), s.you ? theme::gold : theme::dim);
        factionChip(c, s.faction, S.x + 30, y + 1, 22);
        drawText(c, FONT_SMB, S.x + 58, y, fitText(FONT_SMB, s.name, 190), s.you ? theme::gold : theme::text);
        drawText(c, FONT_XS, S.x + 58, y + 15,
                 fitText(FONT_XS, std::string(s.faction >= 0 ? ti::factionShortName(s.faction) : "faction not chosen") + (s.you ? "" : std::string(" \xC2\xB7 ") + archName(s.arch)), 190),
                 theme::faint);
        // progress toward the target
        const int bx = S.x + 58, bw = 190, by = y + rowH - 9;
        c.fillRoundRect(bx, by, bw, 4, 2, rgb(30, 36, 56));
        c.fillRoundRect(bx, by, std::max(2, bw * std::min(s.points, d->target) / std::max(1, d->target)), 4, 2, s.you ? theme::gold : d->color);
        drawTextAligned(c, FONT_LG, S.x + 250, y + 2, 48, Align::Right, std::to_string(s.points), s.you ? theme::gold : theme::text);
        if (s.lastPlace >= 0) drawTextAligned(c, FONT_XS, S.x + 300, y + 4, S.w - 312, Align::Right, ordinal(s.lastPlace), theme::dim);
        if (s.move != 0)
            drawTextAligned(c, FONT_XS, S.x + 300, y + 16, S.w - 312, Align::Right, s.move > 0 ? "\xE2\x96\xB2" : "\xE2\x96\xBC",
                            s.move > 0 ? kOpenC : theme::red);
        y += rowH;
    }
    // the next game
    const Rect N{378, 62, 252, 150};
    drawPanel(c, N, theme::panel, mix(theme::border, d->color, 90), 10, 235);
    drawText(c, FONT_SMB, N.x + 10, N.y + 6, "Next: game " + std::to_string(v.game + 1), theme::gold);
    const std::string lines[] = {
        std::to_string(d->players) + " players \xC2\xB7 " + std::to_string(d->vp) + " VP \xC2\xB7 " + league::difficultyName(d->difficulty) + " bots",
        v.galaxy >= 0 ? std::string("Galaxy: ") + (v.galaxy ? "Draft" : "Random") + keyText(" (X: change)")
                      : std::string("Galaxy: ") + league::galaxyName(d->galaxy),
        d->factionDraft ? "Faction draft: a random seat picks first" : d->pool == league::kPoolPlayer ? "You pick your faction" : "Factions dealt at random",
        rulesLine(d).substr(rulesLine(d).find("\xC2\xB7") + 3),
    };
    int ly = N.y + 26;
    for (const std::string& l : lines) {
        drawText(c, FONT_XS, N.x + 10, ly, fitText(FONT_XS, l, N.w - 20), theme::dim);
        ly += 14;
    }
    if (!v.yourRival.empty()) {
        c.hline(N.x + 10, N.x + N.w - 10, ly + 4, theme::border);
        drawText(c, FONT_XS, N.x + 10, ly + 10, "Your rival this game", theme::faint);
        drawText(c, FONT_SMB, N.x + 10, ly + 23, fitText(FONT_SMB, v.yourRival, N.w - 20), theme::text);
        drawText(c, FONT_XS, N.x + 10, ly + 39,
                 v.rivalGap != 0 ? std::to_string(std::abs(v.rivalGap)) + (std::abs(v.rivalGap) == 1 ? " point " : " points ") +
                                       (v.rivalGap > 0 ? "ahead of you" : "behind you") + " - finish above them for +1"
                                 : "level with you - finish above them for +1",
                 kGoing);
    }
    // a rival's word
    if (!v.quote.empty()) {
        const Rect Q{378, 220, 252, 142};
        drawPanel(c, Q, rgb(12, 16, 30), theme::border, 10, 235);
        factionChip(c, v.talkerFaction, Q.x + 10, Q.y + 10, 30);
        drawText(c, FONT_SMB, Q.x + 48, Q.y + 10, fitText(FONT_SMB, v.talker, Q.w - 56), theme::gold);
        drawText(c, FONT_XS, Q.x + 48, Q.y + 26, "before the game", theme::faint);
        int qy = Q.y + 48;
        for (const std::string& l : wrapText(FONT_SM, "\"" + v.quote + "\"", Q.w - 24)) {
            if (qy > Q.y + Q.h - 16) break;
            drawText(c, FONT_SM, Q.x + 12, qy, l, rgb(214, 218, 232));
            qy += 16;
        }
    }
    // the buttons
    const char* labels[4] = {v.saved ? "Continue game" : v.pickFirst ? "Pick your faction" : "Play game", "Rivals", "League rules", "Give up"};
    const Rect bs[4] = {{10, 372, 250, 40}, {270, 372, 116, 40}, {394, 372, 116, 40}, {518, 372, 112, 40}};
    for (int i = 0; i < 4; ++i) {
        std::string l = labels[i];
        if (i == 0 && !v.pickFirst) l += " " + std::to_string(v.game + 1);
        button(c, bs[i], l, v.sel == i, i == 0, now);
        pickHit(bs[i], i);
    }
    drawTextAligned(c, FONT_XS, 0, 418, 640, Align::Center,
                    "Points: 1st " + std::to_string(league::placePoints(0)) + ", 2nd " + std::to_string(league::placePoints(1)) + ", 3rd " +
                        std::to_string(league::placePoints(2)) + ", 4th " + std::to_string(league::placePoints(3)) + " \xC2\xB7 +1 for each bonus",
                    theme::faint);
    if (v.galaxy >= 0) drawHintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", "Choose"}, {"A", "Open"}, {"X", "Galaxy"}, {"B", "Career"}});
    else drawHintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", "Choose"}, {"A", "Open"}, {"B", "Career"}});
}

// ---------------------------------------------------------------- the faction draft
void drawDraft(Canvas& c, const DraftView& v, uint32_t now) {
    const LeagueDef* d = v.def;
    if (!d && v.title.empty()) return;
    if (holo::on()) {
        drawDraftPc(c, v);
        return;
    }
    if (!d) heading(c, v.title, v.subtitle);  // (0.91.35: the online group draft)
    else if (v.pickOnly)
        heading(c, "Your faction", std::string(d->name) + " \xC2\xB7 you keep this faction for the whole league; your rivals keep theirs");
    else
        heading(c, "Faction draft", std::string(d->name) + " \xC2\xB7 game " + std::to_string(v.game + 1) +
                                        " \xC2\xB7 a random seat picks first, then round the table; the last to pick is the speaker");
    // the picking order
    const int n = int(v.order.size());
    const int cw = std::min(100, (620 - (n - 1) * 4) / std::max(1, n));
    const int top = n ? 120 : 52;  // (picking your league faction: no picking order)
    int x = 320 - (n * cw + (n - 1) * 4) / 2;
    for (int i = 0; i < n; ++i) {
        const DraftSeat& s = v.order[size_t(i)];
        const Rect r{x, 52, cw, 58};
        const bool now_ = i == v.current;
        c.fillRoundRect(r.x, r.y, r.w, r.h, 8, now_ ? mix(theme::panelHi, theme::gold, 40) : theme::panel, 235);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 8, now_ ? theme::gold : s.you ? theme::goldDim : theme::border, now_ ? 2 : 1);
        drawText(c, FONT_XS, r.x + 6, r.y + 4, std::to_string(i + 1) + (i == n - 1 ? (cw < 80 ? "  spkr" : "  speaker") : ""), i == n - 1 ? theme::gold : theme::faint);
        factionChip(c, s.faction, r.x + r.w - 26, r.y + 4, 20);
        drawText(c, FONT_SMB, r.x + 6, r.y + 22, fitText(FONT_SMB, s.you ? "You" : s.name, r.w - 10), s.you ? theme::gold : theme::text);
        // (0.91.67, GitHub #37: eight seats cut the long names off) a long faction name by its first word
        drawText(c, FONT_XS, r.x + 6, r.y + 39,
                 s.faction >= 0 ? narrowName(FONT_XS, ti::factionShortName(s.faction), r.w - 10) : now_ ? "picking..." : "waiting",
                 s.faction >= 0 ? theme::dim : now_ ? theme::gold : theme::faint);
        if (i + 1 < n) drawText(c, FONT_XS, r.x + r.w - 1, r.y + 24, "\xE2\x96\xB6", theme::faint);  // (0.91.35: ▶ - the fonts have no ▸, it showed "?")
        x += cw + 4;
    }
    // the factions on offer
    const Rect G{10, top, 380, 436 - top};
    drawPanel(c, G, theme::panel, theme::border, 10, 235);
    drawText(c, FONT_SMB, G.x + 10, G.y + 6, "On offer (" + std::to_string(v.offer.size()) + ")", theme::gold);
    drawTextAligned(c, FONT_XS, G.x, G.y + 9, G.w - 12, Align::Right, !d ? v.offerNote : v.pickOnly && v.offer.size() > 12 ? "every faction this league deals" : "players + 3, favoured factions more often", theme::faint);
    // the grid: 3 across up to 9 factions, then 4 and 5 across; rows past the panel scroll with the highlight
    const int cnt = int(v.offer.size());
    const int cols = cnt <= 9 ? 3 : cnt <= 16 ? 4 : 5, rowsN = (cnt + cols - 1) / cols;
    const int cardW = (G.w - 20 - (cols - 1) * 6) / cols, availH = G.h - 34;
    int cardH = std::min(90, availH / std::max(1, rowsN) - 6), firstRow = 0;
    if (cardH < 60) {
        cardH = 60;
        const int vis = std::max(1, availH / (cardH + 6));
        firstRow = std::max(0, std::min(rowsN - vis, std::max(0, v.sel) / cols - vis / 2));
        if (firstRow > 0) drawTextAligned(c, FONT_XS, G.x, G.y + 20, G.w, Align::Center, "\xE2\x96\xB2", theme::faint);
        if (firstRow + vis < rowsN) drawTextAligned(c, FONT_XS, G.x, G.y + G.h - 12, G.w, Align::Center, "\xE2\x96\xBC", theme::faint);
        drawScrollBar(c, Rect{G.x + G.w - 7, G.y + 30, 4, availH - 8}, firstRow, vis, rowsN);  // (0.81.1, owner: a slim scroll bar)
    }
    const int icon = std::min(44, cardH - 46);
    for (size_t k = 0; k < v.offer.size(); ++k) {
        const int f = v.offer[k];
        const int row = int(k) / cols - firstRow;
        if (row < 0 || G.y + 28 + row * (cardH + 6) + cardH > G.y + G.h - 4) continue;
        const Rect r{G.x + 10 + int(k % cols) * (cardW + 6), G.y + 28 + row * (cardH + 6), cardW, cardH};
        int taker = -1;
        for (int i = 0; i < n; ++i)
            if (v.order[size_t(i)].faction == f) taker = i;
        const bool blockedF = taker < 0 && std::find(v.blocked.begin(), v.blocked.end(), f) != v.blocked.end();  // (0.91.35)
        const bool sel = int(k) == v.sel && taker < 0;
        c.fillRoundRect(r.x, r.y, r.w, r.h, 8, sel ? theme::panelHi : rgb(14, 19, 34), 240);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 8, sel ? theme::gold : theme::border, sel ? 2 : 1);
        pickHit(r, int(k));
        const bool lockedF = std::find(v.locked.begin(), v.locked.end(), f) != v.locked.end();
        drawFactionIcon(c, f, r.x + (r.w - icon) / 2, r.y + 6, icon, taker >= 0 ? 60 : lockedF || blockedF ? 120 : 255);
        drawTextAligned(c, FONT_SMB, r.x, r.y + icon + 10, r.w, Align::Center, narrowName(FONT_SMB, ti::factionShortName(f), r.w - 6),  // (#34)
                        taker >= 0 || lockedF || blockedF ? theme::faint : theme::text);
        const GuideBlurb* b = blurbOf(f);
        if (blockedF)  // (0.91.35) the Keleres need one of the Mentak, the Xxcha and the Argent Flight left out of the game
            drawTextAligned(c, FONT_XS, r.x, r.y + icon + 27, r.w, Align::Center, fitText(FONT_XS, "the Keleres need a home", r.w - 6), theme::red);
        else if (taker < 0 && lockedF)  // (0.85.2) a Blue Reverie faction not earned yet: the bots may take it, you may not
            drawTextAligned(c, FONT_XS, r.x, r.y + icon + 27, r.w, Align::Center, "locked for you", theme::red);
        else if (taker >= 0)
            drawTextAligned(c, FONT_XS, r.x, r.y + icon + 27, r.w, Align::Center,
                            fitText(FONT_XS, "taken by " + (v.order[size_t(taker)].you ? std::string("you") : v.order[size_t(taker)].name), r.w - 6),
                            theme::faint);
        else if (b) {
            const bool fav = d && league::listHas(d->favoured, ti::kFactions[f].key);
            std::string dif = b->difficulty;  // (0.91.67, #34: "BEGINNER-FRIENDLY" ran into the next card) its first part if need be
            if (textWidth(FONT_XS, dif) > r.w - 6 && dif.find('-') != std::string::npos) dif.resize(dif.find('-'));
            drawTextAligned(c, FONT_XS, r.x, r.y + icon + 27, r.w, Align::Center, fav ? std::string("\xE2\x98\x85 favoured") : fitText(FONT_XS, dif, r.w - 6),
                            fav ? theme::gold : theme::faint);
        }
    }
    // the highlighted one
    const Rect I{398, top, 232, 436 - top};
    drawPanel(c, I, theme::panel, theme::border, 10, 235);
    if (v.sel >= 0 && v.sel < int(v.offer.size())) {
        const int f = v.offer[size_t(v.sel)];
        drawFactionIcon(c, f, I.x + 10, I.y + 10, 40);
        // (0.91.67, GitHub #34: long names and long summaries were cut off) the name on two lines if need be, a size smaller if
        // even that is too long; the summary in the largest size that fits what is left
        std::vector<std::string> nameL = wrapText(FONT_MDB, ti::kFactions[f].name, I.w - 62);
        const FontData* nf = &FONT_MDB;
        if (nameL.size() > 2) nf = &FONT_SMB, nameL = wrapText(FONT_SMB, ti::kFactions[f].name, I.w - 62);
        if (nameL.size() > 2) nameL.resize(2), nameL[1] = fitText(FONT_SMB, nameL[1] + "...", I.w - 62);
        int ny = I.y + (nameL.size() > 1 ? 6 : 10);
        for (const std::string& l : nameL) {
            drawText(c, *nf, I.x + 56, ny, l, theme::text);
            ny += nf->lineHeight;
        }
        int bottom = I.y + I.h - 10;  // (the summary ends above the locked note)
        if (std::find(v.locked.begin(), v.locked.end(), f) != v.locked.end()) {  // (0.85.2) how to earn it
            const league::LeagueDef* by = league::find(profile::factionLeague(ti::kFactions[f].key));
            const std::string how = "Locked for you: finish the " + std::string(by ? by->name : "its league") +
                                    " in the Career to play as them. The bots may draft them.";
            int yy = I.y + I.h - 16 - 13 * int(wrapText(FONT_XS, how, I.w - 20).size());
            bottom = yy - 6;
            for (const std::string& l : wrapText(FONT_XS, how, I.w - 20)) {
                drawText(c, FONT_XS, I.x + 10, yy, l, theme::red);
                yy += 13;
            }
        }
        if (const GuideBlurb* b = blurbOf(f)) {
            drawText(c, FONT_XS, I.x + 56, std::max(I.y + 30, ny + 1), b->difficulty, theme::gold);
            int yy = std::max(I.y + 58, ny + 18);
            for (const std::string& l : wrapText(FONT_XS, b->tags, I.w - 20)) {
                drawText(c, FONT_XS, I.x + 10, yy, l, kGoing);
                yy += 13;
            }
            yy += 4;
            const FitWrap fw = fitWrap({&FONT_SM, &FONT_XS}, b->text, I.w - 20, bottom - yy, -2);  // (15 and 12 apart, as before)
            for (const std::string& l : fw.lines) {
                if (yy + fw.font->lineHeight > bottom + 2) break;
                drawText(c, *fw.font, I.x + 10, yy, l, rgb(200, 206, 222));
                yy += fw.step;
            }
        }
    }
    const bool yours = !v.done && v.current >= 0 && v.current < n && v.order[size_t(v.current)].you;
    if (!v.hints.empty()) drawHintBar(c, v.hints);  // (0.91.35)
    else if (v.done) drawHintBar(c, {{"A", v.pickOnly ? "Keep it - play the first game" : "Start the game"}, {"B", "Back"}});
    else if (yours || v.pickOnly) drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Take it"}, {"B", "Back"}});
    else drawHintBar(c, {{"A", "Hurry"}, {"B", "Back"}});
}

// ---------------------------------------------------------------- after a game
void drawResults(Canvas& c, const ResultView& v, uint32_t now) {
    const LeagueDef* d = v.def;
    if (!d) return;
    (void)now;
    heading(c, "Game " + std::to_string(v.game) + " results", std::string(d->name) + " \xC2\xB7 " + std::to_string(d->maxGames - v.game) +
                                                                     " games left \xC2\xB7 first to " + std::to_string(d->target) + " points");
    const Rect T{10, 50, 620, 30 + 26 * int(v.rows.size())};
    drawPanel(c, T, theme::panel, theme::border, 10, 235);
    const int cx[] = {T.x + 10, T.x + 54, T.x + 300, T.x + 360, T.x + 420, T.x + 486, T.x + 556};
    const char* hd[] = {"", "Commander", "VP", "Place", "Bonus", "Gained", "Total"};
    for (int i = 1; i < 7; ++i)
        drawTextAligned(c, FONT_XS, i == 1 ? cx[i] : cx[i] - 30, T.y + 8, i == 1 ? 200 : 60, i == 1 ? Align::Left : Align::Right, hd[i], theme::faint);
    int y = T.y + 26;
    for (const ResultRow& r : v.rows) {
        if (r.you) c.fillRoundRect(T.x + 4, y - 2, T.w - 8, 24, 5, mix(theme::panelHi, theme::gold, 30), 240);
        drawText(c, FONT_MDB, cx[0], y + 2, ordinal(r.place), r.place == 0 ? theme::gold : theme::dim);
        factionChip(c, r.faction, cx[1], y, 20);
        drawText(c, FONT_SMB, cx[1] + 26, y + 3, fitText(FONT_SMB, r.you ? "You" : r.name, 200), r.you ? theme::gold : r.named ? theme::text : theme::dim);
        drawTextAligned(c, FONT_SMB, cx[2] - 30, y + 3, 60, Align::Right, std::to_string(r.vp), theme::text);
        if (r.named) {
            drawTextAligned(c, FONT_SMB, cx[3] - 30, y + 3, 60, Align::Right, "+" + std::to_string(r.placePts), theme::text);
            drawTextAligned(c, FONT_SMB, cx[4] - 30, y + 3, 60, Align::Right, r.bonusPts ? "+" + std::to_string(r.bonusPts) : "-",
                            r.bonusPts ? kOpenC : theme::faint);
            drawTextAligned(c, FONT_SMB, cx[5] - 30, y + 3, 60, Align::Right, "+" + std::to_string(r.placePts + r.bonusPts), theme::gold);
            drawTextAligned(c, FONT_MDB, cx[6] - 40, y + 1, 70, Align::Right, std::to_string(r.total), r.you ? theme::gold : theme::text);
            if (r.move) drawText(c, FONT_XS, cx[6] + 34, y + 5, r.move > 0 ? "\xE2\x96\xB2" : "\xE2\x96\xBC", r.move > 0 ? kOpenC : theme::red);
        } else
            drawTextAligned(c, FONT_XS, cx[3] - 30, y + 5, cx[6] - cx[3] + 40, Align::Center, "not in the standings", theme::faint);
        y += 26;
    }
    // your bonuses
    const int by = T.y + T.h + 8;
    const Rect B{10, by, 300, 436 - by};
    drawPanel(c, B, theme::panel, theme::border, 10, 235);
    drawText(c, FONT_SMB, B.x + 10, B.y + 6, "Your bonuses", theme::gold);
    int yy = B.y + 26;
    for (const auto& b : v.yourBonuses) {
        if (yy > B.y + B.h - 14) break;
        drawText(c, FONT_SMB, B.x + 12, yy - 1, b.second ? "\xE2\x9C\x93" : "\xC2\xB7", b.second ? kOpenC : theme::faint);
        drawText(c, FONT_XS, B.x + 28, yy, fitText(FONT_XS, b.first, B.w - 70), b.second ? theme::text : theme::faint);
        if (b.second) drawTextAligned(c, FONT_XS, B.x, yy, B.w - 10, Align::Right, "+1", kOpenC);
        yy += 14;
    }
    // a rival speaks
    const Rect Q{318, by, 312, 436 - by};
    drawPanel(c, Q, rgb(12, 16, 30), theme::border, 10, 235);
    factionChip(c, v.speakerFaction, Q.x + 10, Q.y + 10, 30);
    drawText(c, FONT_SMB, Q.x + 48, Q.y + 10, fitText(FONT_SMB, v.speaker, Q.w - 56), theme::gold);
    int qy = Q.y + 34;
    for (const std::string& l : wrapText(FONT_SM, "\"" + v.quote + "\"", Q.w - 60)) {
        drawText(c, FONT_SM, Q.x + 48, qy, l, rgb(214, 218, 232));
        qy += 16;
    }
    if (!v.memory.empty()) {
        qy += 4;
        for (const std::string& l : wrapText(FONT_XS, v.memory, Q.w - 20)) {
            if (qy > Q.y + Q.h - 14) break;
            drawText(c, FONT_XS, Q.x + 10, qy, l, rgb(232, 140, 120));
            qy += 13;
        }
    }
    drawHintBar(c, {{"A", "Continue"}});
}

// ---------------------------------------------------------------- a league finished (or lost)
void drawWon(Canvas& c, const WonView& v, uint32_t now) {
    const LeagueDef* d = v.def;
    if (!d) return;
    if (holo::on()) menupage::Page pg(c, std::string("Career \xC2\xB7 ") + d->name, "", 31);
    const float cx = 320.f, cy = 150.f;
    if (v.won) {  // rays behind the medal
        const float spin = float(now % 12000) / 12000.f * 6.2831853f;
        for (int i = 0; i < 16; ++i) {
            const float a = spin + float(i) / 16.f * 6.2831853f, b = a + 0.12f;
            float xs[3] = {cx, cx + std::cos(a) * 150.f, cx + std::cos(b) * 150.f};
            float ys[3] = {cy, cy + std::sin(a) * 150.f, cy + std::sin(b) * 150.f};
            c.fillPolygon(xs, ys, 3, d->color, 26);
        }
        c.fillCircle(cx, cy, 74.f, d->color, 40);
    }
    medal(c, d, cx, cy, 62.f, v.won ? kFinished : kOpen, now);
    drawTextAligned(c, FONT_XL, 0, 222, 640, Align::Center, v.won ? std::string(d->name) + " won!" : std::string(d->name) + " lost",
                    v.won ? theme::gold : theme::red);
    drawTextAligned(c, FONT_SM, 0, 258, 640, Align::Center,
                    v.won ? "You finished first with " + std::to_string(v.points) + " points in " + std::to_string(v.games) + " games."
                          : v.winner + " finished first. Start the league again from 0 points when you are ready.",
                    theme::text);
    if (!v.won) {
        if (!v.table.empty()) {
            std::vector<Standing> t = v.table;
            std::stable_sort(t.begin(), t.end(), [](const Standing& a, const Standing& b) { return a.points > b.points; });
            const Rect R{170, 284, 300, 22 + 22 * int(t.size())};
            drawPanel(c, R, theme::panel, theme::border, 10, 235);
            drawText(c, FONT_XS, R.x + 10, R.y + 5, "Final standings", theme::faint);
            int y = R.y + 22;
            for (size_t i = 0; i < t.size(); ++i) {
                drawText(c, FONT_SMB, R.x + 10, y, std::to_string(i + 1), t[i].you ? theme::gold : theme::dim);
                factionChip(c, t[i].faction, R.x + 28, y - 1, 18);
                drawText(c, FONT_SMB, R.x + 52, y, fitText(FONT_SMB, t[i].you ? "You" : t[i].name, 190), t[i].you ? theme::gold : theme::text);
                drawTextAligned(c, FONT_SMB, R.x, y, R.w - 12, Align::Right, std::to_string(t[i].points), t[i].you ? theme::gold : theme::text);
                y += 22;
            }
        }
        drawHintBar(c, {{"A", "Back to the Career"}});
        return;
    }
    const Rect R{60, 280, 520, 158};
    drawPanel(c, R, theme::panel, mix(theme::border, theme::gold, 100), 10, 235);
    drawText(c, FONT_SMB, R.x + 12, R.y + 8, "Unlocked", theme::gold);
    int x = R.x + 16;
    if (d->emblem && *d->emblem) {
        emblems::draw(c, d->emblem, float(x + 20), float(R.y + 50), 18.f, d->color, emblems::kEarned, now);
        drawText(c, FONT_SMB, x + 46, R.y + 36, emblems::name(d->emblem), theme::text);
        drawText(c, FONT_XS, x + 46, R.y + 52, "now under the title menu", theme::faint);
        x += 250;
    }
    if (d->colour >= 0) {
        swatch(c, d->colour, float(x + 18), float(R.y + 50), 16.f, 11);
        drawText(c, FONT_SMB, x + 42, R.y + 36, std::string(pcolours::info(d->colour).name) + " colour", theme::text);
        drawText(c, FONT_XS, x + 42, R.y + 52, "in New Game > Colour", theme::faint);
    } else if (d->unlockFaction && *d->unlockFaction) {  // (0.85.2) a Blue Reverie faction to play
        const int f = ti::findFaction(d->unlockFaction);
        factionChip(c, f, x + 4, R.y + 34, 30);
        drawText(c, FONT_SMB, x + 42, R.y + 36, f >= 0 ? std::string(ti::kFactions[f].name) : std::string(d->unlockFaction), theme::text);
        drawText(c, FONT_XS, x + 42, R.y + 52, "a secret faction, now yours to play", theme::faint);
    }
    if (!v.opens.empty()) {
        drawText(c, FONT_XS, R.x + 12, R.y + 80, "New leagues open", theme::faint);
        int lx = R.x + 12, ly = R.y + 94;
        for (const LeagueDef* o : v.opens) {
            const int w = textWidth(FONT_SM, o->name) + 30;
            if (lx + w > R.x + R.w - 10) lx = R.x + 12, ly += 20;
            c.fillRoundRect(lx, ly, w, 18, 9, mix(theme::panelHi, o->color, 50), 240);
            medal(c, o, float(lx + 10), float(ly + 9), 6.5f, kOpen, 0);
            drawText(c, FONT_SM, lx + 21, ly + 2, o->name, theme::text);
            lx += w + 5;
        }
    }
    drawHintBar(c, {{"A", "Back to the Career"}});
}

// ---------------------------------------------------------------- the rivals
void drawRivals(Canvas& c, const LeagueDef* lg, const std::vector<RivalCard>& cards, int sel, uint32_t now) {
    (void)now;
    if (holo::on()) {
        drawRivalsPc(c, lg, cards, sel);
        return;
    }
    heading(c, "Rival commanders", lg ? std::string(lg->name) + " \xC2\xB7 they remember every game they played with you" : "");
    const int cols = 2, cw = 306, ch = 124;
    const size_t first = size_t(std::max(0, sel) / 6 * 6);  // six to a page
    if (cards.size() > 6)
        drawTextAligned(c, FONT_XS, 0, 36, 630, Align::Right,
                        "page " + std::to_string(first / 6 + 1) + " of " + std::to_string((cards.size() + 5) / 6), theme::faint);
    for (size_t i = first; i < cards.size() && i < first + 6; ++i) {
        const RivalCard& k = cards[i];
        const RivalDef* r = k.def;
        const size_t at = i - first;
        const Rect R{10 + int(at % cols) * (cw + 8), 52 + int(at / cols) * (ch + 6), cw, ch};
        const bool s = int(i) == sel;
        pickHit(R, int(i));
        drawPanel(c, R, s ? theme::panelHi : theme::panel, s ? theme::gold : theme::border, 10, 235);
        const int f = ti::findFaction(r->faction);
        factionChip(c, f, R.x + 10, R.y + 10, 34);
        drawText(c, FONT_MDB, R.x + 52, R.y + 8, fitText(FONT_MDB, r->name, R.w - 60), theme::text);
        drawText(c, FONT_XS, R.x + 52, R.y + 28, fitText(FONT_XS, std::string(f >= 0 ? ti::factionShortName(f) : "?") + " \xC2\xB7 " + archName(r->arch), R.w - 60),
                 theme::gold);
        int yy = R.y + 48;
        for (const std::string& l : wrapText(FONT_XS, std::string("Grudge: ") + r->grudge, R.w - 20)) {
            if (yy > R.y + 74) break;
            drawText(c, FONT_XS, R.x + 10, yy, l, rgb(232, 150, 130));
            yy += 13;
        }
        for (const std::string& l : wrapText(FONT_XS, std::string("\"") + r->taunt + "\"", R.w - 20)) {
            if (yy > R.y + 90) break;
            drawText(c, FONT_XS, R.x + 10, yy, l, rgb(200, 206, 222));
            yy += 13;
        }
        c.hline(R.x + 10, R.x + R.w - 10, R.y + ch - 22, theme::border);
        // (0.91.33, GitHub #27: "the textbox for each commander reads, "1 Games together: you ahead 1, the..." with no way to read
        // the rest") the record in a form that fits beside the star; A opens the whole card
        const int room = R.w - 20 - (k.commander ? 92 : 0);
        std::string rec = rivalRecord(k, false);
        if (textWidth(FONT_XS, rec) > room) rec = rivalRecord(k, true);
        drawText(c, FONT_XS, R.x + 10, R.y + ch - 17, fitText(FONT_XS, rec, room), theme::dim);
        if (k.commander)  // (0.80.11) beaten: now one of your commanders for Casual Game
            drawTextAligned(c, FONT_XS, R.x, R.y + ch - 17, R.w - 10, Align::Right, "\xE2\x98\x85 In Casual Game", theme::gold);
    }
    drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Read the card"}, {"B", "Back"}});
}

std::string rivalRecord(const RivalCard& k, bool shortForm) {
    if (!k.games) return "Never met";
    const std::string g = std::to_string(k.games) + (k.games == 1 ? " game" : " games");
    if (shortForm)
        return g + ": you +" + std::to_string(k.youAbove) + ", them +" + std::to_string(k.theyAbove) + ", " + std::to_string(k.broken) + " broken";
    return g + " together: you ahead " + std::to_string(k.youAbove) + ", them ahead " + std::to_string(k.theyAbove) + ", " +
           std::to_string(k.broken) + (k.broken == 1 ? " promise broken" : " promises broken");
}

// (0.91.33, GitHub #27) one rival's whole card, over the others: everything the small card had to cut
void drawRivalDetail(Canvas& c, const RivalCard& k, uint32_t now) {
    (void)now;
    const RivalDef* r = k.def;
    if (!r) return;
    c.fillRect(0, 0, c.width(), c.height(), rgb(0, 0, 0), 150);
    const Rect R{70, 50, 500, 370};
    drawPanel(c, R, theme::panelHi, theme::gold, 12, 248);
    const int f = ti::findFaction(r->faction);
    factionChip(c, f, R.x + 16, R.y + 16, 48);
    drawText(c, FONT_LG, R.x + 76, R.y + 16, fitText(FONT_LG, r->name, R.w - 92), theme::text);
    drawText(c, FONT_SM, R.x + 76, R.y + 44, fitText(FONT_SM, std::string(f >= 0 ? ti::factionShortName(f) : "?") + " \xC2\xB7 " + archName(r->arch), R.w - 92),
             theme::gold);
    int y = R.y + 84;
    auto para = [&](const std::string& head, const std::string& text, uint32_t col) {
        drawText(c, FONT_SMB, R.x + 20, y, head, theme::dim);
        y += 18;
        for (const std::string& l : wrapText(FONT_SM, text, R.w - 40)) {
            drawText(c, FONT_SM, R.x + 20, y, l, col);
            y += 16;
        }
        y += 10;
    };
    para("Grudge", r->grudge, rgb(232, 150, 130));
    para("They say", std::string("\"") + r->taunt + "\"", rgb(200, 206, 222));
    std::string record = "You have never met at a table.";
    if (k.games)
        record = "You have played " + std::to_string(k.games) + (k.games == 1 ? " game" : " games") + " together. You finished ahead of them " +
                 std::to_string(k.youAbove) + (k.youAbove == 1 ? " time" : " times") + ", they finished ahead of you " + std::to_string(k.theyAbove) +
                 (k.theyAbove == 1 ? " time" : " times") + ", and " + std::to_string(k.broken) +
                 (k.broken == 1 ? " promise between you was broken." : " promises between you were broken.");
    para("With you", record, theme::text);
    if (k.commander) para("\xE2\x98\x85 Beaten", "One of your commanders now: you can seat them in a Casual Game.", theme::gold);
    drawHintBar(c, {{"B", "Back to the rivals"}});
}

// ---------------------------------------------------------------- the title screen's medals
void drawEmblemRow(Canvas& c, int cy, const std::vector<std::pair<std::string, uint32_t>>& earned, uint32_t now) {
    if (earned.empty()) return;
    const int n = int(earned.size());
    const float r = n > 12 ? 8.f : 10.f, gap = r * 2.f + 5.f;
    float x = 320.f - gap * float(n - 1) / 2.f;
    for (const auto& e : earned) {
        emblems::draw(c, e.first, x, float(cy), r, e.second, emblems::kEarned, now);
        x += gap;
    }
}

void drawEmblemSheet(Canvas& c, uint32_t now) {
    heading(c, "League emblems", "earned (top), not yet earned and locked (bottom); drawn by the game at any size");
    const std::vector<const LeagueDef*>& all = league::all();
    int i = 0, withEmblem = 0;
    for (const LeagueDef* d : all) withEmblem += d->emblem && *d->emblem ? 1 : 0;
    const int cols = withEmblem > 16 ? 5 : 4;  // (0.85.2: 19 emblems)
    for (const LeagueDef* d : all) {
        if (!d->emblem || !*d->emblem) continue;
        const int col = i % cols, row = i / cols;
        const float cx = (cols == 5 ? 64.f : 80.f) + float(col) * (cols == 5 ? 128.f : 160.f), cy = 92.f + float(row) * 82.f;
        emblems::draw(c, d->emblem, cx, cy, 28.f, d->color, emblems::kEarned, now);
        drawTextAligned(c, FONT_XS, int(cx) - 78, int(cy) + 30, 156, Align::Center, emblems::name(d->emblem), theme::text);
        ++i;
    }
    const LeagueDef* g = league::find("gold");
    if (g) {
        emblems::draw(c, "gold", 560.f, 424.f, 14.f, g->color, emblems::kOpen, now);
        emblems::draw(c, "gold", 600.f, 424.f, 14.f, g->color, emblems::kLocked, now);
        drawTextAligned(c, FONT_XS, 380, 418, 150, Align::Right, "not yet earned / locked:", theme::faint);
    }
    drawEmblemRow(c, 424, {{"bronze", 0xC98A52}, {"silver", 0xAEB9C6}, {"lantern", 0x68FF92}, {"bolt", 0x2ED4EE}, {"gold", 0xE6B84A}}, now);
}

// ---------------------------------------------------------------- the league's rules
void drawRules(Canvas& c, const LeagueDef* d, uint32_t now) {
    if (!d) return;
    heading(c, "League rules", std::string(d->name) + " \xC2\xB7 first to " + std::to_string(d->target) + " points within " +
                                   std::to_string(d->maxGames) + " games");
    const Rect L{10, 50, 306, 386};
    drawPanel(c, L, theme::panel, theme::border, 10, 235);
    drawText(c, FONT_SMB, L.x + 10, L.y + 6, "How a league works", theme::gold);
    int y = L.y + 26;
    for (const std::string& l : wrapText(FONT_XS, league::pitch(), L.w - 20)) {
        drawText(c, FONT_XS, L.x + 10, y, l, rgb(200, 206, 222));
        y += 13;
    }
    y += 6;
    const std::string limit = "Reach " + std::to_string(d->target) + " points first to win the league. After game " + std::to_string(d->maxGames) +
                              " the most points wins; if that isn't you, the league starts again from 0 (your rivals remember).";
    for (const std::string& l : wrapText(FONT_XS, limit, L.w - 20)) {
        drawText(c, FONT_XS, L.x + 10, y, l, theme::text);
        y += 13;
    }
    y += 8;
    drawText(c, FONT_XS, L.x + 10, y, "Points for each place", theme::faint);
    y += 14;
    for (int p = 0; p < std::min(8, d->players); ++p) {
        const int x = L.x + 10 + (p % 4) * 72, yy = y + (p / 4) * 18;
        drawText(c, FONT_SMB, x, yy, ordinal(p), theme::dim);
        drawText(c, FONT_SMB, x + 30, yy, std::to_string(league::placePoints(p)), league::placePoints(p) ? theme::gold : theme::faint);
    }
    y += d->players > 4 ? 40 : 22;
    for (const std::string& l : wrapText(FONT_XS, league::tieRule(), L.w - 20)) {
        drawText(c, FONT_XS, L.x + 10, y, l, theme::dim);
        y += 13;
    }
    const Rect Rr{324, 50, 306, 386};
    drawPanel(c, Rr, theme::panel, mix(theme::border, d->color, 90), 10, 235);
    if (holo::on()) world(c, d, float(Rr.x + 24), float(Rr.y + 24), 14.f, kOpen, now);
    else medal(c, d, float(Rr.x + 24), float(Rr.y + 24), 14.f, kOpen, now);
    drawText(c, FONT_SMB, Rr.x + 46, Rr.y + 8, "This league", theme::gold);
    drawText(c, FONT_XS, Rr.x + 46, Rr.y + 24,
             fitText(FONT_XS, textWidth(FONT_XS, modulesLine(d)) <= Rr.w - 56 ? modulesLine(d) : modulesLine(d, true), Rr.w - 56), theme::faint);
    y = Rr.y + 46;
    const std::string lines[] = {
        std::to_string(d->players) + " players \xC2\xB7 " + std::to_string(d->vp) + " VP \xC2\xB7 " + league::difficultyName(d->difficulty) + " bots",
        std::string("Galaxy: ") + league::galaxyName(d->galaxy),
        d->factionDraft ? "A faction draft before every game" : "You keep one faction for the whole league",
        rulesLine(d),
        d->rivals > 0 ? std::to_string(d->rivals) + " rival commanders at each table" : "No named rivals",
    };
    for (const std::string& l : lines) {
        drawText(c, FONT_XS, Rr.x + 10, y, fitText(FONT_XS, l, Rr.w - 20), theme::text);
        y += 14;
    }
    y += 6;
    drawText(c, FONT_XS, Rr.x + 10, y, "Bonus points (+1 each)", theme::faint);
    y += 14;
    for (const league::BonusDef& b : league::bonuses()) {
        const bool te = (d->modules & ti::kModThundersEdge) != 0;
        const bool off = !te && (!std::strcmp(b.id, "mecstyx") || !std::strcmp(b.id, "fracture"));
        drawText(c, FONT_XS, Rr.x + 12, y, fitText(FONT_XS, std::string("\xC2\xB7 ") + b.label + (off ? " (Thunder's Edge)" : ""), Rr.w - 22),
                 off ? theme::faint : rgb(200, 206, 222));
        y += 13;
    }
    y += 8;
    drawText(c, FONT_XS, Rr.x + 10, y, "Reward", theme::gold);
    y += 14;
    for (const std::string& l : wrapText(FONT_XS, d->reward, Rr.w - 20)) {
        if (y > Rr.y + Rr.h - 14) break;
        drawText(c, FONT_XS, Rr.x + 10, y, l, theme::text);
        y += 13;
    }
    drawHintBar(c, {{"B", "Back"}});
}

void drawConfirm(Canvas& c, const std::string& title, const std::string& text, const std::string& yes) {
    c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 140);
    const Rect r{120, 150, 400, 160};
    drawPanel(c, r, theme::panel, theme::gold, 12, 250);
    drawTextAligned(c, FONT_LG, r.x, r.y + 14, r.w, Align::Center, title, theme::gold);
    int y = r.y + 50;
    for (const std::string& l : wrapText(FONT_SM, text, r.w - 40)) {
        drawTextAligned(c, FONT_SM, r.x, y, r.w, Align::Center, l, theme::text);
        y += 16;
    }
    hits::addBlock(r);
    c.fillRect(0, 444, 640, 36, rgb(6, 8, 16));  // (the screen's own hint bar underneath)
    drawHintBar(c, {{"A", yes}, {"B", "Cancel"}});
}

int ladderStep(const std::vector<LadderEntry>& rows, int sel, int dx, int dy, bool map) {
    const int n = int(rows.size());
    if (n == 0) return 0;
    if (!map) {  // the list: Up / Down through the rows as drawn, wrapping
        if (dy == 0) return sel;
        const std::vector<int> order = ladderListOrder(rows);
        int at = 0;
        for (size_t k = 0; k < order.size(); ++k)
            if (order[k] == sel) at = int(k);
        const int m = int(order.size());
        return order[size_t(((at + (dy > 0 ? 1 : -1)) % m + m) % m)];
    }
    // the map: the nearest league in that direction (within a cone of it), else the far end of that direction's row / column
    const std::vector<MapPos> pos = ladderMapPositions(rows);
    const MapPos* from = nullptr;
    for (const MapPos& p : pos)
        if (p.i == sel) from = &p;
    if (!from) return pos.empty() ? sel : pos[0].i;
    int best = -1;
    float bestCost = 1e9f;
    for (const MapPos& p : pos) {
        if (p.i == sel) continue;
        const float vx = p.x - from->x, vy = p.y - from->y;
        const float along = vx * float(dx) + vy * float(dy), across = std::fabs(vx * float(dy) - vy * float(dx));
        if (along <= 1.f || across > along * 1.6f) continue;
        const float cost = along + 2.2f * across;
        if (cost < bestCost) {
            bestCost = cost;
            best = p.i;
        }
    }
    return best >= 0 ? best : sel;
}

}  // namespace leagueui
