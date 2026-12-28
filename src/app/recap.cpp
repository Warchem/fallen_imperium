// (0.91.37) "While you were away" and the end-of-game summary - see recap.h.
#include "app/recap.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "engine/data.h"
#include "engine/deal.h"
#include "engine/query.h"
#include "gfx/font.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/icons.h"
#include "ui/pcolors.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace recap {

using namespace ti;

namespace {

using Entry = Chronicle::Entry;

bool seated(const Game& g, int p) { return p >= 0 && p < g.numPlayers; }
std::string who(const Game& g, int p, int me = -1) {
    if (p == me && p >= 0) return "you";
    if (seated(g, p)) return playerName(g, p);
    if (p == kNeutral) return "the neutral forces";
    return "someone";
}
std::string Who(const Game& g, int p, int me = -1) {
    std::string s = who(g, p, me);
    if (!s.empty()) s[0] = char(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
std::string sysName(const Game& g, int s) {
    if (s < 0 || s >= int(g.systems.size())) return "a system";
    const SystemState& sy = g.systems[size_t(s)];
    if (sy.home >= 0 && seated(g, sy.home)) return playerName(g, sy.home) + " home";
    const SystemDef& d = sy.d();
    if (d.planetCount == 0) return std::string(d.name) + " (" + d.key + ")";
    return d.name;
}
std::string planetName(const Game& g, int pl) {
    if (pl < 0 || pl >= int(g.planets.size()) || g.planets[size_t(pl)].def < 0) return "a planet";
    return kPlanets[g.planets[size_t(pl)].def].name;
}
std::string logLine(const Game& g, const Entry& e) { return e.log >= 0 && e.log < int(g.log.size()) ? g.log[size_t(e.log)] : std::string(); }
// the log line without its subject and full stop: "Hacan researches Gravity Drive." -> "Researches Gravity Drive"
std::string predicate(const Game& g, const Entry& e) {
    std::string t = logLine(g, e);
    if (seated(g, e.player)) {
        const std::string n = playerName(g, e.player) + " ";
        if (t.rfind(n, 0) == 0) t = t.substr(n.size());
    }
    if (!t.empty()) t[0] = char(std::toupper(static_cast<unsigned char>(t[0])));
    while (!t.empty() && (t.back() == '.' || t.back() == ' ')) t.pop_back();
    return t;
}
std::string plainLine(const Game& g, const Entry& e) {
    std::string t = logLine(g, e);
    while (!t.empty() && t.back() == ' ') t.pop_back();
    return t;
}
std::string count(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }
uint32_t colourOf(const Game& g, int p) {
    return seated(g, p) ? pcolours::readable(pcolours::base(g.players[size_t(p)].color)) : theme::text;
}
std::string forceList(const int n[kUnitTypes]) {
    std::string s;
    for (int t = 0; t < kUnitTypes; ++t)
        if (n[t] > 0) s += (s.empty() ? "" : ", ") + std::to_string(n[t]) + " " + unitTypeName(UnitType(t), n[t] > 1);
    return s;
}

}  // namespace

// ================================================================ the recap
Recap build(const Game& g, const Chronicle& c, int me) {
    Recap r;
    const std::vector<Entry>& E = c.entries;
    int to = -1;
    for (int i = int(E.size()) - 1; i >= 0; --i)
        if (E[size_t(i)].kind == EventKind::TurnStart && E[size_t(i)].player == me) {
            to = i;
            break;
        }
    if (to < 0 || !seated(g, me)) return r;
    int from = 0;
    for (int i = to - 1; i >= 0; --i)
        if (E[size_t(i)].kind == EventKind::TurnEnd && E[size_t(i)].player == me) {
            from = i + 1;
            break;
        }
    r.from = from, r.to = to, r.round = E[size_t(to)].round;

    auto blockOf = [&](int p) -> int {
        if (!seated(g, p) || p == me) return -1;
        for (size_t k = 0; k < r.players.size(); ++k)
            if (r.players[k].player == p) return int(k);
        r.players.push_back(Block{p, {}});
        return int(r.players.size()) - 1;
    };
    auto say = [&](int p, const std::string& text) {
        const int b = blockOf(p);
        if (b >= 0 && !text.empty()) r.players[size_t(b)].lines.push_back(text);
    };
    auto aim = [&](int p, const std::string& text, int rank) {
        r.aimed.push_back(Line{text, p, rank});
        r.concernsYou = true;
    };
    auto table = [&](int p, const std::string& text) {
        if (!text.empty()) r.table.push_back(Line{text, p, 9});
    };
    auto step = [&](int sys, int p, const std::string& caption, bool hostile = false) {
        if (sys < 0 || r.steps.size() >= 80) return;
        Step s;
        s.system = sys, s.player = p, s.caption = caption, s.hostile = hostile;
        r.steps.push_back(s);
    };

    int lastActivate[kMaxPlayers + 1];
    int lastActivateLine[kMaxPlayers + 1];
    std::fill(lastActivate, lastActivate + kMaxPlayers + 1, -1);
    std::fill(lastActivateLine, lastActivateLine + kMaxPlayers + 1, -1);
    struct Fight {
        bool on = false, space = true;
        int att = -1, def = -1, sys = -1, planet = -1, units = 0;
    } fight;
    int lost[kUnitTypes] = {};
    std::vector<std::vector<std::string>> gained(static_cast<size_t>(kMaxPlayers));  // planets gained with nobody to take them from

    for (int i = from; i < to; ++i) {
        const Entry& e = E[size_t(i)];
        const int p = e.player;
        switch (e.kind) {
            case EventKind::StrategyPick:
                if (e.card >= 0 && e.card < kStrategyCards) say(p, std::string("Picks ") + strategyName(e.card));
                break;
            case EventKind::ActionChosen:
                if (e.card >= 0 && e.card < kStrategyCards) say(p, std::string("Plays ") + strategyName(e.card));
                else if (e.card == kActionPass) say(p, "Passes");
                break;
            case EventKind::Activate:
                if (p == me) break;
                say(p, "Activates " + sysName(g, e.system));
                if (seated(g, p)) {
                    lastActivate[p] = e.system;
                    const int b = blockOf(p);
                    lastActivateLine[p] = b >= 0 ? int(r.players[size_t(b)].lines.size()) - 1 : -1;
                }
                step(e.system, p, Who(g, p, me) + " activates " + sysName(g, e.system), e.hostile);
                break;
            case EventKind::Move:
            case EventKind::Retreat: {
                if (p == me) break;
                int ships = 0, ground = 0;
                for (int k = 0; k < e.flights; ++k) {
                    const Event::Flight& f = c.flights[size_t(e.flight + k)];
                    ships += f.units.ships();
                    ground += f.units.groundForces();
                }
                const bool retreat = e.kind == EventKind::Retreat;
                std::string what = ships ? count(ships, "ship", "ships") : std::string("units");
                if (ground) what += " (" + count(ground, "ground force", "ground forces") + ")";
                const int b = seated(g, p) && p != me ? blockOf(p) : -1;
                if (!retreat && seated(g, p) && lastActivate[p] == e.system && b >= 0 && lastActivateLine[p] >= 0 &&
                    lastActivateLine[p] == int(r.players[size_t(b)].lines.size()) - 1 && e.flights > 0)
                    r.players[size_t(b)].lines.back() += " and moves " + what + " in";
                else if (e.flights > 0)
                    say(p, (retreat ? "Retreats " : "Moves ") + what + (retreat ? " to " : " into ") + sysName(g, e.system));
                if (e.flights > 0) {
                    if (!r.steps.empty() && r.steps.back().system == e.system && r.steps.back().player == p && r.steps.back().flights == 0) {
                        r.steps.back().flight = e.flight, r.steps.back().flights = e.flights;
                    } else {
                        step(e.system, p, Who(g, p, me) + (retreat ? " retreats to " : " moves into ") + sysName(g, e.system));
                        if (!r.steps.empty() && r.steps.back().system == e.system) r.steps.back().flight = e.flight, r.steps.back().flights = e.flights;
                    }
                }
                break;
            }
            case EventKind::CombatStart:
                if (!(fight.on && fight.sys == e.system && fight.att == p && fight.def == e.other && fight.planet == e.planet))
                    fight = Fight{true, e.space, p, e.other, e.system, e.planet, e.sideA + e.sideB};
                if (p == me || e.other == me) r.concernsYou = true;
                break;
            case EventKind::CombatEnd: {
                if (!fight.on) break;
                const int att = fight.att, def = fight.def, winner = p;
                const std::string where = fight.space ? "in " + sysName(g, fight.sys) : "on " + planetName(g, fight.planet);
                const char* kindName = fight.space ? "space combat" : "ground combat";
                if (def == me || att == me) {
                    const int foe = def == me ? att : def;
                    const std::string res = winner == me ? (def == me ? "you held" : "you won")
                                            : winner < 0 ? "a draw" : (def == me ? "you lost" : "you lost");
                    aim(foe, Who(g, foe, me) + (def == me ? " attacked you " : " fought you ") + where + ": " + res,
                        winner == me ? 4 : winner < 0 ? 3 : 0);
                } else if (seated(g, att)) {
                    const std::string res = winner == att ? "wins" : winner < 0 ? "a draw" : "loses";
                    say(att, std::string(fight.space ? "Attacks " : "Invades ") + (fight.space ? who(g, def, me) + " " + where
                                                                                                 : planetName(g, fight.planet) + " (" + who(g, def, me) + ")") +
                                 ": " + res);
                }
                step(fight.sys, winner, winner >= 0 ? Who(g, winner, me) + (winner == me ? " win the " : " wins the ") + kindName + " " + where
                                                    : std::string("The ") + kindName + " " + where + " is a draw",
                     true);
                fight.on = false;
                break;
            }
            case EventKind::Destroyed:
                if (p == me && e.unit >= 0 && e.unit < kUnitTypes) lost[e.unit] += e.count;
                break;
            case EventKind::Control: {
                const int o = e.other;
                if (p == me) break;
                if (o == me) {
                    aim(p, Who(g, p, me) + " took " + planetName(g, e.planet) + " from you", 1);
                    step(e.system, p, Who(g, p, me) + " takes " + planetName(g, e.planet) + " from you", true);
                } else if (seated(g, o) && o != p) {
                    say(p, "Takes " + planetName(g, e.planet) + " from " + who(g, o, me));
                    step(e.system, p, Who(g, p, me) + " takes " + planetName(g, e.planet));
                } else if (seated(g, p)) {
                    gained[size_t(p)].push_back(planetName(g, e.planet));
                    blockOf(p);
                }
                break;
            }
            case EventKind::Produce:
                if (p == me) break;
                say(p, predicate(g, e));
                step(e.system, p, Who(g, p, me) + " produces in " + sysName(g, e.system));
                break;
            case EventKind::Research:
            case EventKind::ActionCard:
            case EventKind::Relic:
                if (p != me) say(p, predicate(g, e));
                break;
            case EventKind::Leader:
                if (p != me && e.card >= 0 && kLeaders[e.card].type == kHero) say(p, predicate(g, e));
                break;
            case EventKind::Deal:
                if (p == me || e.other == me) {
                    const int foe = p == me ? e.other : p;
                    if (e.card == kDealBroken) aim(foe, plainLine(g, e), 2);
                    else if (e.card == kDealMade) aim(foe, plainLine(g, e), 6);
                } else if (e.card == kDealMade && seated(g, e.other)) {
                    say(p, "Makes a deal with " + who(g, e.other, me));
                } else if (e.card == kDealBroken) {
                    table(p, plainLine(g, e));
                }
                break;
            case EventKind::Betrayal:
                if (e.other == me) aim(p, plainLine(g, e), 2);
                break;
            case EventKind::ObjectiveScored:
                if (e.count >= 0) {
                    int now = -1;  // its points: the Score entry that follows
                    for (int j = i + 1; j < to && j < i + 4; ++j)
                        if (E[size_t(j)].kind == EventKind::Score && E[size_t(j)].player == p) {
                            now = E[size_t(j)].vpAfter;
                            break;
                        }
                    table(p, Who(g, p, me) + (p == me ? " score " : " scores ") + kObjectives[e.count].name +
                                 (now >= 0 ? " (now " + std::to_string(now) + " VP)" : ""));
                    r.concernsYou = true;
                }
                break;
            case EventKind::Score: {
                bool objective = false;  // (the objective's line already says it)
                for (int j = i - 1; j >= from && j >= i - 3; --j)
                    if (E[size_t(j)].kind == EventKind::ObjectiveScored && E[size_t(j)].player == p) objective = true;
                if (!objective && g.phase != Phase::GameOver) {
                    table(p, plainLine(g, e));
                    r.concernsYou = true;
                }
                break;
            }
            case EventKind::AgendaResult: {
                std::string t = plainLine(g, e);
                const size_t w = t.find(" wins.");
                if (w != std::string::npos) t = t.substr(0, w + 5);
                table(-1, t);
                break;
            }
            case EventKind::ObjectiveRevealed:
                if (e.count >= 0) table(-1, std::string("New public objective: ") + kObjectives[e.count].name);
                break;
            case EventKind::Reveal:
            case EventKind::Eliminated:
            case EventKind::Planetfall: table(p, plainLine(g, e)); break;
            default: break;
        }
    }
    for (int p = 0; p < g.numPlayers && p < kMaxPlayers; ++p) {
        const std::vector<std::string>& v = gained[size_t(p)];
        if (v.empty()) continue;
        std::string t = "Gains ";
        for (size_t k = 0; k < v.size(); ++k) t += (k ? (k + 1 == v.size() ? " and " : ", ") : "") + v[k];
        say(p, t);
    }
    const std::string lostText = forceList(lost);
    if (!lostText.empty()) aim(-1, "You lost " + lostText, 1);
    std::stable_sort(r.aimed.begin(), r.aimed.end(), [](const Line& a, const Line& b) { return a.rank < b.rank; });
    r.players.erase(std::remove_if(r.players.begin(), r.players.end(), [](const Block& b) { return b.lines.empty(); }), r.players.end());
    return r;
}

std::vector<Row> rows(const Game& g, const Recap& r, int width) {
    std::vector<Row> out;
    auto wrapped = [&](const std::string& text, uint32_t col, int indentW, int player) {
        bool cont = false;
        for (const std::string& l : wrapText(FONT_SM, text, width - indentW)) out.push_back(Row{l, col, 2, player, cont}), cont = true;
    };
    if (!r.aimed.empty()) {
        out.push_back(Row{"AIMED AT YOU", theme::red, 0, -1});
        for (const Line& l : r.aimed) wrapped(l.text, theme::text, 14, l.player);
    }
    for (const Block& b : r.players) {
        out.push_back(Row{playerName(g, b.player), colourOf(g, b.player), 1, b.player});
        for (const std::string& l : b.lines) wrapped(l, theme::text, 14, -1);
    }
    if (!r.table.empty()) {
        out.push_back(Row{"AT THE TABLE", theme::gold, 0, -1});
        for (const Line& l : r.table) wrapped(l.text, theme::text, 14, l.player);
    }
    return out;
}

namespace {
const Rect kPanel{48, 34, 544, 406};
int rowHeight(const Row& w) { return w.kind == 0 ? 22 : w.kind == 1 ? 24 : 16; }
}  // namespace

int drawRecap(Canvas& c, const Game& g, const Recap& r, const std::vector<Row>& rs, int scroll) {
    const Rect P = kPanel;
    drawPanel(c, P, theme::panel, theme::gold, 12, 245);
    drawText(c, FONT_LG, P.x + 18, P.y + 12, "Since your last turn", theme::gold);  // (0.91.47, owner: was "While you were away")
    drawTextAligned(c, FONT_XS, P.x, P.y + 20, P.w - 18, Align::Right,
                    "Round " + std::to_string(r.round) + " \xC2\xB7 since your last turn", theme::dim);
    const int top = P.y + 46, bottom = P.y + P.h - 12;
    c.fillRect(P.x + 14, top - 6, P.w - 28, 1, theme::border);
    int y = top, shown = 0;
    for (size_t k = size_t(std::max(0, scroll)); k < rs.size(); ++k) {
        const Row& w = rs[k];
        const int h = rowHeight(w);
        if (y + h > bottom) break;
        if (w.kind == 0) {
            drawText(c, FONT_SMB, P.x + 18, y + 5, w.text, w.colour);
        } else if (w.kind == 1) {
            if (seated(g, w.player)) drawFactionIcon(c, g.players[size_t(w.player)].faction, P.x + 18, y + 3, 18);
            drawText(c, FONT_MDB, P.x + 42, y + 3, w.text, w.colour);
        } else {
            drawText(c, FONT_SM, P.x + 32, y, w.text, w.colour);
            if (w.player >= 0 && seated(g, w.player)) c.fillRect(P.x + 22, y + 4, 4, 8, colourOf(g, w.player));
        }
        y += h;
        ++shown;
    }
    if (rs.empty()) drawTextAligned(c, FONT_SM, P.x, top + 40, P.w, Align::Center, "Nothing happened that you missed.", theme::dim);
    if (shown < int(rs.size())) drawScrollBar(c, Rect{P.x + P.w - 10, top, 4, bottom - top}, scroll, shown, int(rs.size()));
    std::vector<std::pair<std::string, std::string>> hints;
    if (!r.steps.empty()) hints.push_back({"A", "Replay on the map"});
    if (shown < int(rs.size())) hints.push_back({"\xE2\x86\x91\xE2\x86\x93", "Scroll"});
    hints.push_back({"B", "Close"});
    drawHintBar(c, hints);
    return shown;
}

void drawReplayCaption(Canvas& c, const Game& g, const Recap& r, int step, uint32_t now) {
    (void)now;
    if (step < 0 || step >= int(r.steps.size())) return;
    const Step& s = r.steps[size_t(step)];
    const std::string t = fitText(FONT_MDB, s.caption, 430);
    const int w = std::max(260, textWidth(FONT_MDB, t) + 120);
    const Rect R{320 - w / 2, 40, w, 40};
    drawPanel(c, R, theme::panel, s.hostile ? theme::red : theme::gold, 10, 235);
    drawText(c, FONT_XS, R.x + 12, R.y + 14, std::to_string(step + 1) + " / " + std::to_string(r.steps.size()), theme::dim);
    if (seated(g, s.player)) drawFactionIcon(c, g.players[size_t(s.player)].faction, R.x + 56, R.y + 9, 22);
    drawText(c, FONT_MDB, R.x + 84, R.y + 11, t, seated(g, s.player) ? colourOf(g, s.player) : theme::text);
    drawHintBar(c, {{"A", step + 1 < int(r.steps.size()) ? "Next" : "Done"}, {"B", "Stop"}});
}

// ================================================================ the summary
Summary summarize(const Game& g, const Chronicle& c) {
    Summary s;
    const int n = g.numPlayers;
    s.stats.assign(size_t(n), PlayerStats());
    // points by round: 0 at the start, then each round's end; the game's end as the last point when its round didn't end
    s.vp.assign(size_t(n), std::vector<int>(1, 0));
    for (const auto& v : c.vp)
        for (int p = 0; p < n; ++p) s.vp[size_t(p)].push_back(v[size_t(p)]);
    if (int(c.vp.size()) < g.round)
        for (int p = 0; p < n; ++p) s.vp[size_t(p)].push_back(g.players[size_t(p)].vp);
    s.rounds = int(s.vp.empty() ? 0 : s.vp[0].size() - 1);

    const std::vector<Entry>& E = c.entries;
    // per player
    for (const Entry& e : E) {
        const int p = e.player, o = e.other;
        switch (e.kind) {
            case EventKind::CombatEnd:
                if (seated(g, p)) ++s.stats[size_t(p)].battlesWon;
                if (seated(g, o) && seated(g, p)) ++s.stats[size_t(o)].battlesLost;
                break;
            case EventKind::Destroyed:
                if (seated(g, p)) s.stats[size_t(p)].lost += e.count;
                if (seated(g, o) && o != p) s.stats[size_t(o)].killed += e.count;
                break;
            case EventKind::Research:
                if (seated(g, p)) ++s.stats[size_t(p)].techs;
                break;
            case EventKind::Control:
                if (seated(g, p) && seated(g, o) && o != p) ++s.stats[size_t(p)].taken;
                break;
            case EventKind::Deal:
                if (e.card == kDealMade) {
                    if (seated(g, p)) ++s.stats[size_t(p)].deals;
                    if (seated(g, o) && o != p) ++s.stats[size_t(o)].deals;
                }
                break;
            default: break;
        }
    }
    for (const Promise& pr : g.promises)
        if (seated(g, pr.by)) {
            if (pr.state == kPromiseKept) ++s.stats[size_t(pr.by)].kept;
            if (pr.state == kPromiseBroken) ++s.stats[size_t(pr.by)].broken;
        }
    for (int p = 0; p < n; ++p) {
        PlayerStats& st = s.stats[size_t(p)];
        st.tg = c.tgEarned[p];
        for (const PlanetState& pl : g.planets)
            if (pl.owner == p) ++st.planets;
        for (const SystemState& sy : g.systems) {
            if (sy.offBoard) continue;
            bool mine = !sy.space[size_t(p)].empty();
            for (int pi : sy.planets)
                if (pi >= 0 && pi < int(g.planets.size()) && g.planets[size_t(pi)].owner == p) mine = true;
            if (mine) ++st.systems;
        }
    }

    // key moments
    auto where = [&](const Entry& e) { return e.planet >= 0 ? "on " + planetName(g, e.planet) : "in " + sysName(g, e.system); };
    auto outcomeAfter = [&](size_t i) -> int {  // the winner of the combat that starts at entry i (-1 draw, -2 not found)
        for (size_t j = i + 1; j < E.size() && j < i + 400; ++j)
            if (E[j].kind == EventKind::CombatEnd && E[j].system == E[i].system) return E[j].player;
        return -2;
    };
    int first = -1, biggest = -1;
    for (size_t i = 0; i < E.size(); ++i)
        if (E[i].kind == EventKind::CombatStart && seated(g, E[i].player)) {
            if (first < 0) first = int(i);
            if (biggest < 0 || E[i].sideA + E[i].sideB > E[size_t(biggest)].sideA + E[size_t(biggest)].sideB) biggest = int(i);
        }
    if (first >= 0) {
        const Entry& e = E[size_t(first)];
        const int w = outcomeAfter(size_t(first));
        s.moments.push_back(Moment{"First battle", Who(g, e.player) + " attacks " + who(g, e.other) + " " + where(e) +
                                                     (w >= 0 ? " - " + who(g, w) + " wins" : w == -1 ? " - a draw" : ""),
                                   e.round, e.player});
    }
    if (biggest >= 0 && biggest != first) {
        const Entry& e = E[size_t(biggest)];
        const int w = outcomeAfter(size_t(biggest));
        s.moments.push_back(Moment{"Biggest battle", Who(g, e.player) + " against " + who(g, e.other) + " " + where(e) + ", " +
                                                       std::to_string(e.sideA + e.sideB) + " units" +
                                                       (w >= 0 ? " - " + who(g, w) + " wins" : w == -1 ? " - a draw" : ""),
                                   e.round, e.player});
    }
    for (const Entry& e : E)
        if (e.kind == EventKind::Planetfall && seated(g, e.player)) {
            s.moments.push_back(Moment{"Mecatol Rex", Who(g, e.player) + " lands on Mecatol Rex first", e.round, e.player});
            break;
        }
    {  // the lead: who led after each change of points, and when the winner took it for good
        int vp[kMaxPlayers] = {};
        int leader = -1, changes = 0, goodRound = -1, goodVp = 0;
        for (const Entry& e : E) {
            if (e.kind != EventKind::Score || !seated(g, e.player) || e.vpAfter < 0) continue;
            vp[e.player] = e.vpAfter;
            int best = -1, top = -1, tied = 0;
            for (int p = 0; p < n; ++p)
                if (vp[p] > top) top = vp[p], best = p, tied = 1;
                else if (vp[p] == top) ++tied;
            const int now = tied == 1 && top > 0 ? best : -1;
            if (now >= 0 && now != leader) {
                if (leader >= 0) ++changes;
                leader = now;
                goodRound = e.round, goodVp = top;
            } else if (now < 0 && leader >= 0) {
                leader = -1;
            }
        }
        s.leadChanges = changes;
        if (g.winner >= 0 && leader == g.winner && goodRound > 0)
            s.moments.push_back(Moment{"The lead", Who(g, g.winner) + " takes the lead for good at " + std::to_string(goodVp) + " VP" +
                                                      (changes > 0 ? " (it changed hands " + count(changes, "time", "times") + ")" : ""),
                                       goodRound, g.winner});
    }
    if (g.winner >= 0)
        for (size_t i = E.size(); i-- > 0;)
            if (E[i].kind == EventKind::Score && E[i].player == g.winner && E[i].vpAfter >= 0 &&
                logLine(g, E[i]).find(" gains ") != std::string::npos) {  // (not "... wins the game")
                std::string why;
                const std::string t = logLine(g, E[i]);
                const size_t a = t.find(" ("), b = t.rfind(") - now");
                if (a != std::string::npos && b != std::string::npos && b > a) why = t.substr(a + 2, b - a - 2);
                s.moments.push_back(Moment{"The winning point", Who(g, g.winner) + " reaches " + std::to_string(E[i].vpAfter) + " VP" +
                                                                    (why.empty() ? "" : ": " + why),
                                           E[i].round, g.winner});
                break;
            }

    // awards: the most of each (ties share it); none when nobody has any
    auto award = [&](const char* title, const char* what, int PlayerStats::*field, const char* unitOne, const char* unitMany) {
        int best = 0;
        for (const PlayerStats& st : s.stats) best = std::max(best, st.*field);
        if (best <= 0) return;
        Award a;
        a.title = title;
        a.value = best;
        a.why = std::string(what) + ": " + count(best, unitOne, unitMany);
        for (int p = 0; p < n; ++p)
            if (s.stats[size_t(p)].*field == best) a.players.push_back(p);
        if (int(a.players.size()) <= 2) s.awards.push_back(a);
    };
    award("Warlord", "Most units destroyed", &PlayerStats::killed, "unit", "units");
    award("Conqueror", "Most planets taken", &PlayerStats::taken, "planet", "planets");
    award("Tycoon", "Most trade goods", &PlayerStats::tg, "trade good", "trade goods");
    award("Diplomat", "Most promises kept", &PlayerStats::kept, "promise", "promises");
    award("Scholar", "Most technologies", &PlayerStats::techs, "technology", "technologies");
    award("Backstabber", "Most promises broken", &PlayerStats::broken, "promise", "promises");
    return s;
}

namespace {
// a line chart of the points by round: one line per player in their colour, the goal dashed
void drawChart(Canvas& c, const Game& g, const Summary& s, Rect R, int you) {
    drawPanel(c, R, theme::panelHi, theme::border, 8, 200);
    const int rounds = std::max(1, s.rounds);
    int top = std::max(1, g.vpGoal);
    for (const auto& v : s.vp)
        for (int x : v) top = std::max(top, x);
    const int L = R.x + 30, T = R.y + 12, W = R.w - (holo::on() ? 58 : 44), H = R.h - 36;
    auto X = [&](int r) { return float(L) + float(W) * float(r) / float(rounds); };
    auto Y = [&](int v) { return float(T + H) - float(H) * float(v) / float(top); };
    for (int v = 0; v <= top; v += top > 12 ? 4 : 2) {
        c.fillRect(L, int(Y(v)), W, 1, theme::border, 120);
        drawTextAligned(c, FONT_XS, R.x + 2, int(Y(v)) - 6, 24, Align::Right, std::to_string(v), theme::faint);
    }
    for (int x = L; x < L + W; x += 8) c.fillRect(x, int(Y(g.vpGoal)), 4, 1, theme::gold, 160);  // the goal
    for (int r = 0; r <= rounds; ++r)
        drawTextAligned(c, FONT_XS, int(X(r)) - 10, T + H + 6, 20, Align::Center, r == 0 ? "" : std::to_string(r), theme::faint);
    drawText(c, FONT_XS, L, T + H + 6, "Round", theme::faint);
    std::vector<int> order;  // the winner and you drawn last, on top
    for (int p = 0; p < int(s.vp.size()); ++p)
        if (p != g.winner && p != you) order.push_back(p);
    if (you >= 0 && you != g.winner && you < int(s.vp.size())) order.push_back(you);
    if (g.winner >= 0 && g.winner < int(s.vp.size())) order.push_back(g.winner);
    for (int p : order) {
        const std::vector<int>& v = s.vp[size_t(p)];
        const uint32_t col = colourOf(g, p);
        const float thick = p == g.winner || p == you ? 2.6f : 1.6f;
        for (size_t r = 1; r < v.size(); ++r) c.line(X(int(r - 1)), Y(v[r - 1]), X(int(r)), Y(v[r]), col, thick);
        if (!v.empty()) {
            c.fillCircle(X(int(v.size() - 1)), Y(v.back()), p == g.winner ? 4.f : 3.f, col);
            if (seated(g, p)) drawFactionIcon(c, g.players[size_t(p)].faction, int(X(int(v.size() - 1))) + 5, int(Y(v.back())) - 8, 16);
        }
    }
}

// (the PC interface) the story over the whole width: the points beside the key moments, the players beside the awards; one under the
// other on a narrow screen
static void drawSummaryPc(Canvas& c, const Game& g, const Summary& s, int page, int you) {
    const int w = g.winner;
    const std::string who = w >= 0 ? (w == you ? "Your victory" : playerName(g, w) + " wins") : "Game over";
    const Rect in = holo::page(c, "The game's story", who + " \xC2\xB7 " + count(std::max(1, g.round), "round", "rounds"), 830);
    const bool wide = in.w >= 740;
    // the two pages
    int tx = in.x + 14;
    for (int i = 0; i < kSummaryPages; ++i) {
        const char* const t = i == 0 ? "The story" : "The players";
        const Rect r{tx, in.y + 9, capsWidth(FONT_CAP, t, 1.2f) + 20, 21};
        holo::button(c, r, "", "", i == page ? holo::Btn_::On : holo::Btn_::Plain);
        drawCaps(c, FONT_CAP, r.x + 10, r.y + (21 - FONT_CAP.lineHeight) / 2, t, i == page ? theme::text : theme::dim, 1.2f);
        if (i != page) hits::addButton(r, Btn::Right);
        tx += r.w + 5;
    }
    const int top = in.y + 42, bottom = in.y + in.h - 10, x0 = in.x + 14, W = in.w - 28;
    if (page == 0) {
        const int cw = wide ? W * 54 / 100 : W, ch = wide ? bottom - top - 18 : 168;
        holo::label(c, x0, top, "Victory points by round", true);
        drawChart(c, g, s, Rect{x0, top + 18, cw, ch}, you);
        const int mx = wide ? x0 + cw + 22 : x0, mw = wide ? W - cw - 22 : W;
        int y = wide ? top : top + 18 + ch + 10;
        holo::label(c, mx, y, "Key moments", true);
        y += 18;
        const int last = bottom - 16 * int(std::min<size_t>(2, s.career.size()));
        for (const Moment& m : s.moments) {
            const uint32_t col = seated(g, m.player) ? colourOf(g, m.player) : theme::text;
            const std::string round = m.round > 0 ? "Round " + std::to_string(m.round) : "";
            if (wide) {
                const std::vector<std::string> ls = wrapText(FONT_SM, m.text, mw - 14);
                const int h = 18 + 16 * int(ls.size()) + 8;
                if (y + h > last + 8) break;
                c.fillRect(mx, y + 1, 3, h - 10, seated(g, m.player) ? colourOf(g, m.player) : holo::tint());
                drawText(c, FONT_SMB, mx + 10, y, m.title, holo::trim());
                drawTextAligned(c, FONT_XS, mx, y + 2, mw, Align::Right, round, theme::faint);
                for (size_t k = 0; k < ls.size(); ++k) drawText(c, FONT_SM, mx + 10, y + 18 + int(k) * 16, ls[k], col);
                y += h;
            } else {
                const std::vector<std::string> ls = wrapText(FONT_SM, m.text, mw - 170);
                if (y + 8 + 16 * int(ls.size()) > last + 6) break;
                drawText(c, FONT_SMB, mx, y, m.title, holo::trim());
                drawText(c, FONT_XS, mx + 118, y + 2, round, theme::faint);
                for (size_t k = 0; k < ls.size(); ++k) drawText(c, FONT_SM, mx + 170, y + int(k) * 16, ls[k], col);
                y += 8 + 16 * int(ls.size());
            }
        }
        if (s.moments.empty()) drawText(c, FONT_SM, mx, y, "A quiet game: no battles, no change of lead.", theme::dim);
        for (size_t k = 0; k < s.career.size() && k < 2; ++k)
            drawText(c, FONT_SM, mx, last + 2 + int(k) * 16, fitText(FONT_SM, s.career[k], mw), k == 0 ? holo::trim() : theme::text);
    } else {
        std::vector<int> order;
        for (int p = 0; p < g.numPlayers; ++p) order.push_back(p);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return g.players[size_t(a)].vp > g.players[size_t(b)].vp; });
        const int tw = wide ? W * 66 / 100 : W, nameW = wide ? 150 : 158, cols = 8;
        static const char* const kHead[8] = {"VP", "Planets", "Battles", "Destroyed", "Lost", "Trade goods", "Deals", "Promises"};
        static const char* const kShort[8] = {"VP", "Planets", "Battles", "Destr.", "Lost", "TG", "Deals", "Promises"};
        auto colX = [&](int i) { return x0 + nameW + (tw - nameW) * i / cols; };
        const int cellW = (tw - nameW) / cols;
        bool full = true;
        for (const char* h : kHead) full = full && textWidth(FONT_XS, h) <= cellW - 2;
        for (int i = 0; i < cols; ++i) drawTextAligned(c, FONT_XS, colX(i), top, cellW, Align::Center, full ? kHead[i] : kShort[i], holo::tintText());
        int y = top + 18;
        const int rowH = wide ? std::min(38, (bottom - 40 - y) / std::max(1, g.numPlayers)) : g.numPlayers > 6 ? 23 : 28;
        for (int p : order) {
            const PlayerStats& st = s.stats[size_t(p)];
            const Rect r{x0, y, tw, rowH - 2};
            if (p == you) holo::row(c, r, false);
            c.fillRect(r.x, r.y, 4, r.h, colourOf(g, p));
            const int ty = r.y + (r.h - FONT_SMB.lineHeight) / 2;
            drawFactionIcon(c, g.players[size_t(p)].faction, r.x + 9, r.y + r.h / 2 - 9, 18);
            drawText(c, FONT_SMB, r.x + 32, ty, fitText(FONT_SMB, playerName(g, p) + (p == you ? " (you)" : ""), nameW - 34), colourOf(g, p));
            auto cell = [&](int i, const std::string& v, uint32_t col = theme::text) { drawTextAligned(c, FONT_SMB, colX(i), ty, cellW, Align::Center, v, col); };
            cell(0, std::to_string(g.players[size_t(p)].vp), p == w ? holo::trim() : theme::text);
            cell(1, std::to_string(st.planets));
            cell(2, std::to_string(st.battlesWon) + "-" + std::to_string(st.battlesLost));
            cell(3, std::to_string(st.killed));
            cell(4, std::to_string(st.lost));
            cell(5, std::to_string(st.tg));
            cell(6, std::to_string(st.deals));
            cell(7, std::to_string(st.kept) + "/" + std::to_string(st.broken), st.broken > st.kept ? theme::red : theme::text);
            holo::rule(c, x0, x0 + tw, y + rowH - 1, 40);
            y += rowH;
        }
        for (const std::string& l : wrapText(FONT_XS, std::string("Battles: won-lost \xC2\xB7 Destroyed: their units you destroyed") + (full ? "" : " \xC2\xB7 TG: trade goods gained") + " \xC2\xB7 Promises: kept/broken", tw))
            drawText(c, FONT_XS, x0, y + 4, l, theme::faint), y += 13;
        const int ax = wide ? x0 + tw + 20 : x0, aw = wide ? W - tw - 20 : W;
        int ay = wide ? top : y + 10;
        holo::label(c, ax, ay, "Awards", true);
        ay += 18;
        const int across = wide ? 1 : 2, bw = (aw - (across - 1) * 8) / across;
        int row = ay, high = 0;
        for (size_t k = 0; k < s.awards.size(); ++k) {
            const Award& a = s.awards[k];
            const int bx = ax + int(k) % across * (bw + 8);
            if (int(k) % across == 0) row += high, high = 0;
            const int ind = 10 + 20 * int(a.players.size());
            std::string names;
            for (size_t q = 0; q < a.players.size(); ++q) names += (q ? " & " : "") + playerName(g, a.players[q]);
            const std::vector<std::string> ls = wrapText(FONT_XS, names + " \xC2\xB7 " + a.why, bw - ind - 8);
            const int bh = 24 + 13 * int(ls.size());
            if (row + bh > bottom) break;
            holo::glass(c, Rect{bx, row, bw, bh}, 1, 0, 200, false);
            for (size_t q = 0; q < a.players.size(); ++q) drawFactionIcon(c, g.players[size_t(a.players[q])].faction, bx + 6 + int(q) * 20, row + bh / 2 - 9, 18);
            drawText(c, FONT_SMB, bx + ind, row + 3, a.title, holo::trim());
            for (size_t q = 0; q < ls.size(); ++q) drawText(c, FONT_XS, bx + ind, row + 20 + int(q) * 13, ls[q], theme::text);
            high = std::max(high, bh + 5);
        }
        if (s.awards.empty()) for (const std::string& l : wrapText(FONT_SM, "No awards: a peaceful game with nothing to count.", aw)) drawText(c, FONT_SM, ax, ay, l, theme::dim), ay += 16;
    }
}
}  // namespace

void drawSummary(Canvas& c, const Game& g, const Summary& s, int page, int you) {
    if (holo::on()) {
        drawSummaryPc(c, g, s, page, you);
        return;
    }
    const Rect P{12, 10, 616, 430};
    drawPanel(c, P, theme::panel, theme::gold, 12, 248);
    const int w = g.winner;
    const std::string title = w >= 0 ? (w == you ? "Your victory" : playerName(g, w) + " wins") : "Game over";
    drawText(c, FONT_LG, P.x + 18, P.y + 10, title, theme::gold);
    drawTextAligned(c, FONT_XS, P.x, P.y + 18, P.w - 18, Align::Right,
                    std::string(page == 0 ? "The story" : "The players") + " \xC2\xB7 page " + std::to_string(page + 1) + " of " +
                        std::to_string(kSummaryPages) + " \xC2\xB7 " + count(std::max(1, g.round), "round", "rounds"),
                    theme::dim);
    if (page == 0) {
        drawText(c, FONT_SMB, P.x + 18, P.y + 44, "VICTORY POINTS BY ROUND", theme::dim);
        drawChart(c, g, s, Rect{P.x + 14, P.y + 60, P.w - 28, 166}, you);
        drawText(c, FONT_SMB, P.x + 18, P.y + 234, "KEY MOMENTS", theme::dim);
        int y = P.y + 252;
        const int last = P.y + P.h - (s.career.empty() ? 30 : 30 + 14 * int(std::min<size_t>(2, s.career.size())));
        for (const Moment& m : s.moments) {
            if (y + 26 > last) break;
            drawText(c, FONT_SMB, P.x + 22, y, m.title, theme::gold);
            drawText(c, FONT_XS, P.x + 22, y + 15, m.round > 0 ? "Round " + std::to_string(m.round) : "", theme::faint);
            const std::vector<std::string> ls = wrapText(FONT_SM, m.text, P.w - 180);
            for (size_t k = 0; k < ls.size() && k < 2; ++k)
                drawText(c, FONT_SM, P.x + 150, y + int(k) * 15, ls[k], seated(g, m.player) ? colourOf(g, m.player) : theme::text);
            y += std::max(28, int(std::min<size_t>(2, ls.size())) * 15 + 4);
        }
        if (s.moments.empty()) drawText(c, FONT_SM, P.x + 22, y, "A quiet game: no battles, no change of lead.", theme::dim);
        for (size_t k = 0; k < s.career.size() && k < 2; ++k)
            drawText(c, FONT_SM, P.x + 22, P.y + P.h - 32 + int(k) * 14 - int(std::min<size_t>(2, s.career.size()) - 1) * 14,
                     fitText(FONT_SM, s.career[k], P.w - 44), k == 0 ? theme::gold : theme::text);
    } else {
        // the players: one row each, ranked by points
        std::vector<int> order;
        for (int p = 0; p < g.numPlayers; ++p) order.push_back(p);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return g.players[size_t(a)].vp > g.players[size_t(b)].vp; });
        struct Col {
            const char* head;
            int x;
        };
        const Col cols[] = {{"VP", 222}, {"Planets", 262}, {"Battles", 318}, {"Destroyed", 378}, {"Lost", 442}, {"TG", 486}, {"Deals", 526},
                            {"Promises", 572}};
        const int y0 = P.y + 46;
        for (const Col& cl : cols) drawTextAligned(c, FONT_XS, P.x + cl.x - 40, y0, 70, Align::Center, cl.head, theme::dim);
        int y = y0 + 18;
        const int rowH = g.numPlayers > 6 ? 24 : 28;
        for (int p : order) {
            const PlayerStats& st = s.stats[size_t(p)];
            if (p == you) c.fillRect(P.x + 10, y - 3, P.w - 20, rowH - 2, theme::panelHi, 200);
            drawFactionIcon(c, g.players[size_t(p)].faction, P.x + 16, y, 18);
            drawText(c, FONT_SMB, P.x + 40, y + 2, fitText(FONT_SMB, playerName(g, p) + (p == you ? " (you)" : ""), 150), colourOf(g, p));
            auto cell = [&](int x, const std::string& v, uint32_t col = theme::text) {
                drawTextAligned(c, FONT_SMB, P.x + x - 40, y + 2, 70, Align::Center, v, col);
            };
            cell(cols[0].x, std::to_string(g.players[size_t(p)].vp), p == g.winner ? theme::gold : theme::text);
            cell(cols[1].x, std::to_string(st.planets));
            cell(cols[2].x, std::to_string(st.battlesWon) + "-" + std::to_string(st.battlesLost));
            cell(cols[3].x, std::to_string(st.killed));
            cell(cols[4].x, std::to_string(st.lost));
            cell(cols[5].x, std::to_string(st.tg));
            cell(cols[6].x, std::to_string(st.deals));
            cell(cols[7].x, std::to_string(st.kept) + "/" + std::to_string(st.broken), st.broken > st.kept ? theme::red : theme::text);
            y += rowH;
        }
        drawText(c, FONT_XS, P.x + 18, y + 2,
                 "Battles: won-lost \xC2\xB7 Destroyed: their units you destroyed \xC2\xB7 TG: trade goods gained \xC2\xB7 Promises: kept/broken",
                 theme::faint);
        // the awards, two across
        int ay = y + 26;
        drawText(c, FONT_SMB, P.x + 18, ay, "AWARDS", theme::dim);
        ay += 18;
        for (size_t k = 0; k < s.awards.size(); ++k) {
            const Award& a = s.awards[k];
            const int ax = P.x + 18 + int(k % 2) * 296, by = ay + int(k / 2) * 38;
            if (by > P.y + P.h - 40) break;
            drawPanel(c, Rect{ax, by, 286, 34}, theme::panelHi, theme::border, 7, 220);
            int ix = ax + 8;
            for (int p : a.players) {
                drawFactionIcon(c, g.players[size_t(p)].faction, ix, by + 8, 18);
                ix += 20;
            }
            drawText(c, FONT_SMB, ix + 4, by + 3, a.title, theme::gold);
            std::string names;
            for (size_t q = 0; q < a.players.size(); ++q) names += (q ? " & " : "") + playerName(g, a.players[q]);
            drawText(c, FONT_XS, ix + 4, by + 19, fitText(FONT_XS, names + " \xC2\xB7 " + a.why, 286 - (ix - ax) - 10), theme::text);
        }
        if (s.awards.empty()) drawText(c, FONT_SM, P.x + 22, ay, "No awards: a peaceful game with nothing to count.", theme::dim);
    }
    drawHintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", page == 0 ? "The players" : "The story"}, {"A", "Done"}});
}

}  // namespace recap
