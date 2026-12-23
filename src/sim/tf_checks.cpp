// Twilight's Fall debug pass (0.89.88, owner 2026-11-27 20:13): staged checks of the cards and their interactions
// (TI4_UITEST_ONLY=tfdebug). Each case starts a Twilight's Fall game, sets the board at the first strategy phase (the cards a
// player owns, units), lets one player take one action on their first turn and checks what happened. Most cases run with the
// rules version of this build (46) and with the one before (45): the 0.89.x games keep what they did.
// TI4_TFDEBUG=1 prints each case's log.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "engine/engine.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "engine/tf.h"

namespace {
using namespace ti;

struct TfCase {
    const char* name = "";
    int fixes = 46, modules = kModTwilight | kModCodex;
    uint32_t seed = 7300;
    int actor = 1, act = 0;
    std::function<bool(Game&)> setup;
    std::function<bool(const Game&, const Decision&, Answer&)> drive;  // true = it answered
    std::function<void(const Game&, const Decision&)> watch;          // every question after the action
    std::function<bool(const Game&)> until;  // (0.89.89) set: the case runs on until this is true (not just to the actor's turn end)
    int tries = 12;
    int scCard = -1;  // (0.91.10) the actor picks this strategy card (the others leave it) - act = 10 + scCard plays it
    int scRound = 1;  // (in this round)
    std::function<void(Game&)> atAct;  // (0.91.10) changes made when the actor acts (after the strategy phase)
    int events = 0;  // (0.91.55) galactic events asked for in the setup
};
struct TfResult {
    bool setUp = false, acted = false, finished = false;
    std::vector<std::string> log, refused;
    Game atAct, end;
};

TfResult tfRun1(const TfCase& c, uint32_t seed) {
    TfResult r;
    Engine e;
    Setup s;
    s.players = 6;
    s.human = -1;
    s.seed = seed;
    s.draft = 0;
    s.fixes = c.fixes;
    s.modules = c.modules;
    s.events = c.events;
    e.start(s);
    Rng rng(5);
    bool set = false;
    for (int steps = 0; e.waiting() && steps < 60000 && !r.finished; ++steps) {
        const Game& g = e.game();
        const Decision& d = e.decision();
        Answer a = aiAnswer(g, d, rng);
        if (!set && g.phase == Phase::Strategy) {
            set = true;
            Game& gm = e.g();
            for (Player& pq : gm.players) pq.actionCards.clear();
            r.setUp = c.setup(gm);
            if (!r.setUp) break;
        }
        if (set && !r.acted && c.scCard >= 0 && g.round == c.scRound && g.phase == Phase::Strategy && d.tag == Tag::StrategyPick) {
            if (d.player == c.actor) {
                for (const Option& o : d.options)
                    if (o.id == c.scCard) a = Answer{}, a.picks = {c.scCard};
            } else if (!a.picks.empty() && a.picks[0] == c.scCard) {
                for (const Option& o : d.options)
                    if (o.id != c.scCard) {
                        a = Answer{};
                        a.picks = {o.id};
                        break;
                    }
            }
        } else if (set && !r.acted && g.phase == Phase::Action && d.player == c.actor && d.tag == Tag::ActionChoice &&
                   (c.scCard < 0 || g.round == c.scRound)) {
            if (c.scCard >= 0) {
                bool has = false;
                for (const Option& o : d.options) has = has || o.id == c.act;
                if (!has) break;  // (the card isn't the actor's: r.acted stays false)
            }
            r.acted = true;
            if (c.atAct) c.atAct(e.g());
            r.atAct = e.game();
            a = Answer{};
            a.picks = {c.act};
        } else if (r.acted) {
            if (c.watch) c.watch(g, d);
            if (c.drive) {
                Answer b = a;
                if (c.drive(g, d, b)) a = b;
            }
        }
        std::string why;
        if (!e.answer(a, &why)) {
            std::string opts;
            for (const Option& op : d.options) opts += " " + std::to_string(op.id) + "=" + op.label;
            r.refused.push_back(d.prompt + " [" + why + "] options:" + opts);
            break;
        }
        for (const Event& ev : e.takeEvents()) {
            if (r.acted && !c.until && ev.kind == EventKind::TurnEnd && ev.player == c.actor) r.finished = true;
            if (r.acted && !ev.text.empty()) r.log.push_back(ev.text);
        }
        if (r.acted && c.until && c.until(e.game())) r.finished = true;
    }
    r.end = e.game();
    if (std::getenv("TI4_TFDEBUG")) {
        std::printf("tfdebug [%s] fixes %d seed %u: set %d acted %d finished %d\n", c.name, c.fixes, seed, r.setUp, r.acted, r.finished);
        for (const std::string& l : r.log) std::printf("tfdebug [%s]:   %s\n", c.name, l.c_str());
        for (const std::string& l : r.refused) std::printf("tfdebug [%s]: REFUSED at '%s'\n", c.name, l.c_str());
    }
    return r;
}
TfResult tfRun(const TfCase& c, int tries = 0) {
    TfResult r;
    if (tries <= 0) tries = c.tries;
    for (int k = 0; k < tries; ++k) {
        r = tfRun1(c, c.seed + uint32_t(k) * 97u);
        if (r.setUp) break;
    }
    return r;
}

// a card to p: out of the deck and out of everyone's hands
void give(Game& g, int p, TfDeck d, int c, bool hidden = false) {
    std::vector<int16_t>& deck = d == TfDeck::Ability ? g.tf.abDeck : d == TfDeck::Upgrade ? g.tf.upDeck : d == TfDeck::Genome ? g.tf.genDeck : g.tf.parDeck;
    for (size_t i = 0; i < deck.size(); ++i)
        if (deck[i] == c) {
            deck.erase(deck.begin() + long(i));
            break;
        }
    for (Player& q : g.players) {
        TfHand& h = q.tf;
        TfBits& own = d == TfDeck::Ability ? h.ab : d == TfDeck::Upgrade ? h.up : d == TfDeck::Genome ? h.gen : h.par;
        TfBits& hid = d == TfDeck::Ability ? h.abHidden : d == TfDeck::Upgrade ? h.upHidden : d == TfDeck::Genome ? h.genHidden : h.parHidden;
        own.clr(c);
        hid.clr(c);
        if (d == TfDeck::Genome) h.genExhausted.clr(c);
    }
    TfHand& h = g.players[size_t(p)].tf;
    TfBits& own = d == TfDeck::Ability ? h.ab : d == TfDeck::Upgrade ? h.up : d == TfDeck::Genome ? h.gen : h.par;
    TfBits& hid = d == TfDeck::Ability ? h.abHidden : d == TfDeck::Upgrade ? h.upHidden : d == TfDeck::Genome ? h.genHidden : h.parHidden;
    own.set(c);
    if (hidden) hid.set(c);
    if (d == TfDeck::Upgrade && !hidden) {
        const UnitType t = kTfUpgrades[c].type;
        if (t != UnitType::Mech && t != UnitType::Flagship) g.players[size_t(p)].unit[int(t)] = kTfUpgrades[c].unit;
    }
}
void card(Game& g, int p, const char* key) {
    const int c = findActionCard(key);
    if (c >= 0) g.players[size_t(p)].actionCards.push_back(int16_t(c));
}
bool logHas(const TfResult& r, const char* what) {
    for (const std::string& l : r.log)
        if (l.find(what) != std::string::npos) return true;
    return false;
}
// a system next to `from` (not a home, not Mecatol, not an anomaly, not off the board)
int plainNext(const Game& g, int from) {
    for (int16_t t : g.systems[size_t(from)].adj) {
        const SystemState& ts = g.systems[size_t(t)];
        if (ts.offBoard || ts.isHyperlane() || ts.home >= 0 || t == g.mecatol() || isAnomaly(g, t)) continue;
        return t;
    }
    return -1;
}
int planetKey(const Game& g, const char* key) {
    for (size_t x = 0; x < g.planets.size(); ++x)
        if (!std::strcmp(kPlanets[g.planets[x].def].key, key)) return int(x);
    return -1;
}
void clearSystem(Game& g, int s) {
    for (int q = 0; q < kSides; ++q) {
        g.systems[size_t(s)].space[size_t(q)] = Force();
        for (int16_t x : g.systems[size_t(s)].planets) g.planets[size_t(x)].units[size_t(q)] = Force();
    }
}
}  // namespace

// (0.91.17, pull request #17) Lakoe's Roots with the new mechs split: the green king produces 2 mechs in X (2 planets, both theirs,
// a space dock on each), 1 on A and 1 on B; each mech is offered and moved home from its own planet (before #17 only the planet named
// in the answer was looked at: the second mech wasn't found). Run by TI4_UITEST_ONLY=splitfx; returns the cases (0 = one wrong).
int tfSplitCheck(const std::string&) {
    int bad = 0, done = 0;
    auto report = [&](const char* name, bool ok, const std::string& what) {
        std::printf("splitfx: %s - %s: %s\n", name, what.c_str(), ok ? "OK" : "WRONG");
        bad += ok ? 0 : 1;
        ++done;
    };
    const int f = 1;
    TfCase c;
    c.name = "lakoe split";
    c.fixes = 61;
    c.actor = f;
    c.seed = 8300;
    c.tries = 60;
    int home = -1, X = -1, A = -1, B = -1, homeP = -1, mech0 = 0, offered = 0;
    bool produced = false;
    std::string why;
    c.setup = [&](Game& g) {
        if (!tfKingIs(g, f, "greentf")) return false;
        home = g.players[f].homeSystem;
        homeP = g.systems[size_t(home)].planets.empty() ? -1 : g.systems[size_t(home)].planets[0];
        X = -1;
        for (int16_t t : g.systems[size_t(home)].adj) {
            const SystemState& ts = g.systems[size_t(t)];
            if (ts.offBoard || ts.isHyperlane() || ts.home >= 0 || t == g.mecatol() || isAnomaly(g, t) || ts.planets.size() < 2) continue;
            bool dmz = false;
            for (int16_t x : ts.planets) dmz = dmz || isDMZ(g, x);
            if (dmz) continue;
            X = t;
            break;
        }
        if (X < 0 || homeP < 0 || unitsAvailable(g, f, UnitType::Mech) < 2) return false;
        clearSystem(g, X);
        A = g.systems[size_t(X)].planets[0];
        B = g.systems[size_t(X)].planets[1];
        for (int16_t x : g.systems[size_t(X)].planets) g.planets[size_t(x)].owner = int8_t(f);
        g.planets[size_t(A)].units[f].add(UnitType::SpaceDock, 1);
        g.planets[size_t(B)].units[f].add(UnitType::SpaceDock, 1);
        g.players[f].tactic = std::max<int>(g.players[f].tactic, 2);
        g.players[f].tradeGoods = 10;
        mech0 = g.planets[size_t(homeP)].units[f].count(UnitType::Mech);
        return true;
    };
    c.drive = [&](const Game&, const Decision& d, Answer& a) {
        if (d.player != f) return false;
        if (d.tag == Tag::Activate) return a = Answer{}, a.picks = {X}, true;
        if (d.tag == Tag::ActivateConfirm) return a = Answer{}, a.picks = {1}, true;
        if (d.kind == DecisionKind::Move) return a = Answer{}, true;
        if (d.kind == DecisionKind::Produce && d.system == X && !produced) {
            produced = true;
            a = Answer{};
            a.data.assign(size_t(kUnitTypes) + 1, 0);
            a.data[size_t(UnitType::Mech)] = 2;
            a.data[kUnitTypes] = A;
            a.data.insert(a.data.end(), {A, 0, 1, B, 0, 1});
            if (d.validate) why = d.validate(a);
            return true;
        }
        if (d.prompt.find("Lakoe's Roots") == 0) return ++offered, a = Answer{}, a.picks = {homeP}, true;
        if (d.tag == Tag::Faction && d.ability == int(Ab::ArgentAgent)) return a = Answer{}, a.picks = {0}, true;  // (not the Scornful Genome)
        return false;
    };
    TfResult r = tfRun(c);
    const int mA = A >= 0 ? r.end.planets[size_t(A)].units[f].count(UnitType::Mech) : -1, mB = B >= 0 ? r.end.planets[size_t(B)].units[f].count(UnitType::Mech) : -1;
    const int mH = homeP >= 0 ? r.end.planets[size_t(homeP)].units[f].count(UnitType::Mech) - mech0 : -1;
    report("Lakoe's Roots: 2 new mechs split between A and B, both offered and moved home",
           r.setUp && r.acted && r.refused.empty() && produced && why.empty() && offered == 2 && mA == 0 && mB == 0 && mH == 2,
           std::string(produced ? "produced" : "NOT produced") + (why.empty() ? "" : " (refused: " + why + ")") + ", offered " + std::to_string(offered) +
               "x, A " + std::to_string(mA) + ", B " + std::to_string(mB) + ", " + std::to_string(mH) + " new at home" +
               (r.setUp ? "" : " - no green king seat found") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    return bad == 0 ? done : 0;
}

int tfDebugCheck(const std::string&) {
    int bad = 0, done = 0;
    auto report = [&](const char* name, bool ok, const std::string& what) {
        std::printf("tfdebug: %s - %s: %s\n", name, what.c_str(), ok ? "OK" : "WRONG");
        bad += ok ? 0 : 1;
        ++done;
    };
    const int f = 1, o = 2;

    // ---- 1. Awakening (Ul the Progenitor's paradigm): "Ready a planet you control and attach this card to it" - any planet (46);
    // the 0.89.x games looked for Elysium
    for (int fx : {46, 45}) {
        TfCase c;
        c.name = "awakening";
        c.fixes = fx;
        c.act = 7000 + tfp::Awakening;
        int target = -1;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Paradigm, tfp::Awakening);
            for (int x : controlledPlanets(g, f)) g.planets[size_t(x)].exhausted = true, target = x;
            return target >= 0 && planetKey(g, "elysium") < 0;
        };
        TfResult r = tfRun(c);
        int ul = -1;
        for (size_t x = 0; x < r.end.planets.size(); ++x)
            if (r.end.planets[x].ulHero) ul = int(x);
        const bool used = ul >= 0 && r.end.planets[size_t(ul)].owner == f && !r.end.planets[size_t(ul)].exhausted && !tfHasParadigm(r.end, f, tfp::Awakening);
        report(fx == 46 ? "1a Awakening (rules 46)" : "1b Awakening (rules 45)", r.setUp && r.acted && (fx == 46 ? used : ul < 0),
               ul >= 0 ? std::string("attached to ") + kPlanets[r.end.planets[size_t(ul)].def].name + (r.end.planets[size_t(ul)].exhausted ? " (exhausted)" : " (ready)")
                       : std::string("not used"));
    }

    // ---- 2. Helix / Evolve: "a splice of any type" / "any splice deck" - not the paradigm deck (46); Scarab: "Choose a spliced card"
    for (const char* k : {"tf-helix", "tf-evolve", "tf-scarab"})
        for (int fx : {46, 45}) {
            TfCase c;
            c.name = k;
            c.fixes = fx;
            c.act = 1000 + findActionCard(k);
            bool asked = false, paradigm = false;
            c.setup = [&](Game& g) {
                card(g, f, k);
                give(g, f, TfDeck::Paradigm, tfp::ForgeLegend);
                return true;
            };
            c.watch = [&](const Game&, const Decision& d) {
                if (d.player != f) return;
                if (d.prompt.find("which deck") != std::string::npos || d.prompt.find("Scarab: choose") != std::string::npos) {
                    asked = true;
                    for (const Option& op : d.options)
                        if ((d.prompt.find("Scarab") != std::string::npos && op.id >= 3000) ||
                            (d.prompt.find("Scarab") == std::string::npos && op.id == int(TfDeck::Paradigm)))
                            paradigm = true;
                }
            };
            TfResult r = tfRun(c);
            const std::string nm = std::string(k == std::string("tf-helix") ? "2 Helix" : k == std::string("tf-evolve") ? "3 Evolve" : "4 Scarab") +
                                   " (rules " + std::to_string(fx) + ")";
            report(nm.c_str(), r.setUp && r.acted && asked && (fx == 46 ? !paradigm : paradigm),
                   asked ? (paradigm ? "the paradigm deck / a paradigm offered" : "abilities, unit upgrades, genomes only") : "NOT asked");
        }

    // ---- 5. Rise: 1 infantry on each planet you control - not on the Demilitarized Zone (46)
    for (int fx : {46, 45}) {
        TfCase c;
        c.name = "rise";
        c.fixes = fx;
        c.act = 1000 + findActionCard("tf-rise");
        int dmz = -1, before = 0;
        c.setup = [&](Game& g) {
            card(g, f, "tf-rise");
            const int home = g.players[f].homeSystem;
            const int X = plainNext(g, home);
            if (X < 0 || g.systems[size_t(X)].planets.empty()) return false;
            clearSystem(g, X);
            dmz = g.systems[size_t(X)].planets[0];
            g.planets[size_t(dmz)].owner = int8_t(f);
            g.planets[size_t(dmz)].attachments.push_back(int16_t(findExploreCard("dmz")));
            before = 0;
            return findExploreCard("dmz") >= 0;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == f && d.prompt.find("Rise: place which") != std::string::npos) {
                a = Answer{};
                a.picks = {0};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int inf = dmz >= 0 ? r.end.planets[size_t(dmz)].units[f].count(UnitType::Infantry) : -1;
        // (addUnits never put units on the DMZ: rules 45 was right already - the check stays for both)
        report(fx == 46 ? "5a Rise on the DMZ (rules 46)" : "5b Rise on the DMZ (rules 45)", r.setUp && r.acted && inf == before,
               std::to_string(inf) + " infantry on the DMZ planet");
    }

    // ---- 6. Production Biomes (with Manifest): its strategy token is "spent" (46) - Stellar Genesis gives a trade good for it
    for (int fx : {46, 45}) {
        TfCase c;
        c.name = "biomes";
        c.fixes = fx;
        c.act = 1000 + findActionCard("tf-manifest");
        int strat = 0;
        c.setup = [&](Game& g) {
            card(g, f, "tf-manifest");
            give(g, f, TfDeck::Upgrade, tfu::ProductionBiomes);
            give(g, f, TfDeck::Ability, tfa::StellarGenesis);
            g.players[f].strategy = 3;
            strat = 3;
            return productionCapacity(g, f, g.players[f].homeSystem) > 0;
        };
        c.drive = [&](const Game& g, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.prompt.find("Manifest: produce in which") != std::string::npos) {
                a = Answer{};
                a.picks = {g.players[f].homeSystem};
                return true;
            }
            if (d.prompt.find("Production Biomes: spend 1 strategy token") != std::string::npos) {
                a = Answer{};
                a.picks = {1};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const bool biomes = logHas(r, "(Production Biomes)"), genesis = logHas(r, "(Stellar Genesis)");
        report(fx == 46 ? "6a Production Biomes + Stellar Genesis (rules 46)" : "6b Production Biomes + Stellar Genesis (rules 45)",
               r.setUp && r.acted && biomes && r.end.players[f].strategy == strat - 1 && (fx == 46 ? genesis : !genesis),
               std::string(biomes ? "Biomes used" : "Biomes NOT used") + ", strategy " + std::to_string(strat) + " -> " + std::to_string(r.end.players[f].strategy) +
                   (genesis ? ", Stellar Genesis paid" : ", no Stellar Genesis"));
    }

    // ---- 7. Splitting Genome (Brother Milor's genome): "After a player's unit is destroyed during combat: ... that player may place up to
    // 2 fighters ... in that unit's system" - any unit, fighters (46); a combat started with Magnificence. And 8. Dimensional
    // Reflection (the Homesick Phantom's paradigm) without the Thunder's Edge module: the ships on the card join that combat (46)
    for (int fx : {46, 45}) {
        int got = 0, tries = 0, phantomIn = -1;
        bool splitOk = false, phantomAsked = false;
        for (uint32_t sd = 0; sd < 10 && !got; ++sd) {
            TfCase c;
            c.name = "splitting";
            c.fixes = fx;
            c.seed = 7600 + sd * 13;
            c.act = 1000 + findActionCard("tf-magnificence");
            int X = -1, Y = -1;
            c.setup = [&](Game& g) {
                card(g, f, "tf-magnificence");
                give(g, o, TfDeck::Genome, tfg::Splitting);
                give(g, f, TfDeck::Paradigm, tfp::DimensionalReflection);
                g.players[f].phantom = Force();
                g.players[f].phantom.add(UnitType::Cruiser, 2);
                const int home = g.players[f].homeSystem;
                X = plainNext(g, home);
                if (X < 0) return false;
                Y = plainNext(g, X);
                if (Y < 0 || Y == home) return false;
                clearSystem(g, X);
                clearSystem(g, Y);
                g.systems[size_t(X)].space[f].add(UnitType::Dreadnought, 2);
                g.systems[size_t(X)].space[f].add(UnitType::Cruiser, 2);
                g.systems[size_t(Y)].space[o].add(UnitType::Carrier, 2);
                g.systems[size_t(Y)].space[o].add(UnitType::Destroyer, 3);
                return true;
            };
            c.drive = [&](const Game&, const Decision& d, Answer& a) {
                if (d.player == f && d.prompt.find("Magnificence: move which") != std::string::npos) {
                    for (const Option& op : d.options)
                        if (op.id % 8 == f && op.id / 8 / 1000 == X && op.id / 8 % 1000 == Y) {
                            a = Answer{};
                            a.picks = {op.id};
                            return true;
                        }
                }
                if (d.player == f && d.prompt.find("Homesick Phantom") != std::string::npos) {  // (the engine's words; the screen says Dimensional Reflection)
                    phantomAsked = true;
                    a = Answer{};
                    a.picks = {1};
                    return true;
                }
                if (d.player == o && d.prompt.find("Splitting Genome: YOU") != std::string::npos) {
                    a = Answer{};
                    a.picks = {1};
                    return true;
                }
                return false;
            };
            TfResult r = tfRun(c, 3);
            if (!r.setUp || !r.acted) continue;
            ++tries;
            if (fx == 46) {
                if (logHas(r, "(Splitting Genome)")) got = 1, splitOk = true;
                if (logHas(r, "Brother Milor")) got = 1, splitOk = false;  // (the old card's words)
            } else {
                if (logHas(r, "Splitting Genome") || logHas(r, "Brother Milor")) got = 1;  // (rules 45: Brother Milor Omega's fighters - the old way)
                splitOk = true;
            }
            phantomIn = r.end.players[f].phantom.ships();
            if (!got && sd == 9) got = -1;
        }
        report(fx == 46 ? "7a Splitting Genome (rules 46)" : "7b Splitting Genome (rules 45)", got == 1 && splitOk,
               got == 1 ? (splitOk ? "2 fighters by the genome's words" : "the old card's words") : "no destroyed unit in " + std::to_string(tries) + " combats");
        report(fx == 46 ? "8a Dimensional Reflection without Thunder's Edge (rules 46)" : "8b Dimensional Reflection without Thunder's Edge (rules 45)",
               fx == 46 ? phantomAsked && phantomIn == 0 : !phantomAsked && phantomIn == 2,
               std::string(phantomAsked ? "asked" : "not asked") + ", " + std::to_string(phantomIn) + " ships left on the card");
    }

    // ---- 9. Shatter on a genome: the Hyper Genome is exhausted without effect
    {
        TfCase c;
        c.name = "shatter";
        c.act = 7100;
        int tgF = 0, tgO = 0;
        size_t cardsF = 0;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Genome, tfg::Hyper);
            for (int q = 0; q < g.numPlayers; ++q) g.players[size_t(q)].actionCards.clear();
            card(g, o, "tf-shatter");
            g.players[o].tradeGoods = 3;
            tgO = 3;
            tgF = g.players[f].tradeGoods;
            return true;
        };
        bool offered = false;
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == f && d.prompt.find("Hyper Genome: choose a player") != std::string::npos) {
                a = Answer{};
                a.picks = {o};
                return true;
            }
            if (d.player == o && d.tag == Tag::PlayActionCard) {
                for (const Option& op : d.options)
                    if (op.id >= 0 && op.id < kActionCardCount && !std::strcmp(kActionCards[op.id].key, "tf-shatter")) {
                        offered = true;
                        a = Answer{};
                        a.picks = {op.id};
                        return true;
                    }
            }
            return false;
        };
        TfResult r = tfRun(c);
        cardsF = r.atAct.players[f].actionCards.size();
        // (the rest of the turn may change trade goods: the log says what the genome did)
        (void)tgF;
        (void)tgO;
        (void)cardsF;
        const bool ok = r.setUp && r.acted && offered && logHas(r, "without effect (Shatter)") && !logHas(r, "each draw an action card (Hyper Genome)") &&
                        r.end.players[f].tf.genExhausted.has(tfg::Hyper);
        report("9 Shatter on the Hyper Genome", ok,
               std::string(offered ? "Shatter offered" : "Shatter NOT offered") + ", trade goods " + std::to_string(tgF) + "/" + std::to_string(tgO) + " -> " +
                   std::to_string(r.end.players[f].tradeGoods) + "/" + std::to_string(r.end.players[o].tradeGoods) + ", genome " +
                   (r.end.players[f].tf.genExhausted.has(tfg::Hyper) ? "exhausted" : "ready"));
    }

    // ---- 10-12. Board checks without an action: Armada face down / face up (Veiled Heart), a Singularity copy, Terraform + a monument
    {
        Engine e;
        Setup s;
        s.players = 6;
        s.human = -1;
        s.seed = 7700;
        s.draft = 0;
        s.fixes = 46;
        s.modules = kModTwilight | kModCodex;
        s.tf = 1;
        e.start(s);
        Rng rng(5);
        for (int steps = 0; e.waiting() && steps < 20000 && e.game().phase != Phase::Strategy; ++steps) e.answer(aiAnswer(e.game(), e.decision(), rng));
        Game& g = e.g();
        give(g, f, TfDeck::Ability, tfa::Armada, true);
        const int down = fleetLimit(g, f);
        g.players[f].tf.abHidden.clr(tfa::Armada);
        const int up = fleetLimit(g, f);
        report("10 Armada face down / face up (Veiled Heart)", up == down + 2, std::to_string(down) + " / " + std::to_string(up));
        give(g, o, TfDeck::Ability, tfa::Armada);
        give(g, f, TfDeck::Ability, tfa::SingularityX);
        const int before = fleetLimit(g, f);
        g.tf.singularity[0] = int16_t(tfa::Armada);
        g.tf.singOwner[0] = int8_t(o);
        const int after = fleetLimit(g, f);
        report("11 Singularity X on another player's Armada", after == before + 2, std::to_string(before) + " -> " + std::to_string(after));
        give(g, f, TfDeck::Ability, tfa::Terraform);
        int x = -1;
        for (size_t y = 0; y < g.planets.size() && x < 0; ++y) {
            bool empty = true;
            for (int q = 0; q < kSides; ++q) empty = empty && g.planets[y].units[size_t(q)].empty();
            if (empty && !g.planets[y].destroyed &&
                (!hasTraitOf(g, int(y), Trait::Cultural) || !hasTraitOf(g, int(y), Trait::Industrial) || !hasTraitOf(g, int(y), Trait::Hazardous)))
                x = int(y);
        }
        bool ok = false;
        std::string what = "no planet without all three traits";
        if (x >= 0) {
            g.planets[size_t(x)].units[f] = Force();
            g.planets[size_t(x)].units[f].add(UnitType::Monument, 1);
            ok = hasTraitOf(g, x, Trait::Cultural) && hasTraitOf(g, x, Trait::Industrial) && hasTraitOf(g, x, Trait::Hazardous);
            g.fixes = 45;
            const bool old = hasTraitOf(g, x, Trait::Cultural) && hasTraitOf(g, x, Trait::Industrial) && hasTraitOf(g, x, Trait::Hazardous);
            g.fixes = 46;
            ok = ok && !old;
            what = std::string(kPlanets[g.planets[size_t(x)].def].name) + " with a monument: " + (ok ? "all three traits (rules 45: not)" : "wrong");
        }
        report("12 Terraform and a monument", ok, what);
    }

    // ---- 13. Event Horizon: what the returned carriers carried does not stay in space (46)
    for (int fx : {46, 45}) {
        int over = -1, gone = 0;
        for (uint32_t sd = 0; sd < 8 && gone == 0; ++sd) {
            TfCase c;
            c.name = "event horizon";
            c.fixes = fx;
            c.seed = 7800 + sd * 17;
            c.act = 7000 + tfp::EventHorizon;
            int R = -1;
            c.setup = [&](Game& g) {
                give(g, f, TfDeck::Paradigm, tfp::EventHorizon);
                for (size_t s2 = 0; s2 < g.systems.size(); ++s2)
                    if (!g.systems[s2].offBoard && (g.systems[s2].d().anomalies & kRift) && g.systems[s2].home < 0) R = int(s2);
                if (R < 0) return false;
                clearSystem(g, R);
                g.systems[size_t(R)].space[o].add(UnitType::Carrier, 3);
                g.systems[size_t(R)].space[o].add(UnitType::Infantry, 6);
                g.systems[size_t(R)].space[o].add(UnitType::Fighter, 6);
                return true;
            };
            TfResult r = tfRun(c, 4);
            if (!r.setUp || !r.acted || R < 0) continue;
            const Force& sp = r.end.systems[size_t(R)].space[o];
            gone = 3 - sp.count(UnitType::Carrier);
            over = std::max(0, sp.count(UnitType::Infantry) + sp.count(UnitType::Fighter) - shipCapacity(r.end, o, R));
        }
        // (the end of the action removed what was over capacity under rules 45 too - 46 does it at once)
        report(fx == 46 ? "13a Event Horizon capacity (rules 46)" : "13b Event Horizon capacity (rules 45)", gone > 0 && over == 0,
               std::to_string(gone) + " carriers returned, " + std::to_string(over) + " units over capacity");
    }

    // ---- 14. Ravenous Genome (The Stillness of Stars): "After another player replenishes commodities" - offered to its holder (46; in
    // 0.89.x games it looked for the Vuil'raith and was never offered). Triggered by the Silver Genome (Carth) refilling a third player
    for (int fx : {46, 45}) {
        TfCase c;
        c.name = "ravenous";
        c.fixes = fx;
        c.actor = o;
        c.act = 700 + int(Ab::HacanAgent);  // (a free action: it doesn't use the turn)
        const int q3 = 3;
        bool asked = false;
        c.setup = [&](Game& g) {
            give(g, o, TfDeck::Genome, tfg::Silver);
            give(g, f, TfDeck::Genome, tfg::Ravenous);
            g.players[q3].commodities = 0;
            return commodityValue(g, q3) >= 2;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == o && d.prompt.find("Carth of Golden Sands") == 0) {
                a = Answer{};
                a.picks = {q3};
                return true;
            }
            if (d.player == f && d.prompt.find("The Stillness of Stars") != std::string::npos) {
                asked = true;
                for (const Option& op : d.options)
                    if (op.id >= 0) {
                        a = Answer{};
                        a.picks = {op.id};
                        return true;
                    }
            }
            return false;
        };
        TfResult r = tfRun(c);
        const bool used = logHas(r, "(The Stillness of Stars)") || logHas(r, "(Ravenous Genome)");
        report(fx == 46 ? "14a Ravenous Genome (rules 46)" : "14b Ravenous Genome (rules 45)", r.setUp && r.acted && (fx == 46 ? asked && used : !asked),
               std::string(asked ? "offered" : "not offered") + (used ? ", used" : ""));
    }

    // ---- 15. Mirror Genome (Myru Vos): "When a player moves ships" - offered to its holder (46; the 0.89.x games looked for the
    // Firmament). f moves into a system covered by o's PDS
    for (int fx : {46, 45}) {
        TfCase c;
        c.name = "mirror";
        c.fixes = fx;
        int X = -1, home = -1;
        bool asked = false;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Genome, tfg::Mirror);
            home = g.players[f].homeSystem;
            X = plainNext(g, home);
            if (X < 0 || g.systems[size_t(X)].planets.empty()) return false;
            clearSystem(g, X);
            const int x = g.systems[size_t(X)].planets[0];
            for (int16_t y : g.systems[size_t(X)].planets) g.planets[size_t(y)].owner = -1;
            g.planets[size_t(x)].owner = int8_t(o);
            g.planets[size_t(x)].units[o].add(UnitType::PDS, 2);
            g.planets[size_t(x)].units[o].add(UnitType::Infantry, 1);
            g.systems[size_t(home)].space[f] = Force();
            g.systems[size_t(home)].space[f].add(UnitType::Dreadnought, 2);
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) {
                a = Answer{};
                a.picks = {X};
                return true;
            }
            if (d.prompt.find("Exhaust Myru Vos") == 0) {
                asked = true;
                a = Answer{};
                a.picks = {1};
                return true;
            }
            if (d.tag == Tag::Movement) {
                a = Answer{};
                a.data = {home, -1, int(UnitType::Dreadnought), 2};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const bool used = logHas(r, "Space cannon can't fire at");
        report(fx == 46 ? "15a Mirror Genome (rules 46)" : "15b Mirror Genome (rules 45)", r.setUp && r.acted && (fx == 46 ? asked && used : !asked),
               std::string(asked ? "offered" : "not offered") + (used ? ", used" : ""));
    }

    // ======== (0.89.89) the owner's RULES-CHECK 0.89.88 answers: "follow the text of the cards first" (rules 47; 46 kept as it was)
    auto pick1 = [](int id) {
        Answer a;
        a.picks = {id};
        return a;
    };
    // ---- 16. Valiant Genome: "After a player's unit is destroyed during combat" - any player's (47): f holds it, o attacks player 3
    for (int fx : {47, 46}) {
        TfCase c;
        c.name = "valiant";
        c.fixes = fx;
        c.actor = o;
        c.seed = 7700;
        int X = -1, home = -1;
        bool asked = false;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Genome, tfg::Valiant);
            home = g.players[o].homeSystem;
            X = plainNext(g, home);
            if (X < 0) return false;
            clearSystem(g, X);
            for (int16_t y : g.systems[size_t(X)].planets) g.planets[size_t(y)].owner = -1;
            g.systems[size_t(X)].space[3].add(UnitType::Destroyer, 3);
            g.systems[size_t(home)].space[o] = Force();
            g.systems[size_t(home)].space[o].add(UnitType::Dreadnought, 3);
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == f && d.prompt.find("Valiant Genome: roll for") == 0) asked = true;
            if (d.player != o) return false;
            if (d.tag == Tag::Activate) return a = pick1(X), true;
            if (d.tag == Tag::Movement) {
                a = Answer{};
                a.data = {home, -1, int(UnitType::Dreadnought), 3};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const bool used = logHas(r, "(Valiant Genome,");
        report(fx == 47 ? "16a Valiant Genome, another player's unit (rules 47)" : "16b Valiant Genome, another player's unit (rules 46)",
               r.setUp && r.acted && r.refused.empty() && (fx == 47 ? asked && used : !asked),
               std::string(asked ? "offered" : "not offered") + (used ? ", rolled" : "") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 17. Experimental Genome: "When a player spends resources ... allow that player to remove ... their infantry" - any player's
    // (47): f (a person) holds it, o produces at home; o chooses how many infantry go
    for (int fx : {47, 46}) {
        TfCase c;
        c.name = "experimental";
        c.fixes = fx;
        c.actor = o;
        c.seed = 7800;
        int home = -1, before = 0;
        bool asked = false, chose = false;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Genome, tfg::Experimental);
            g.players[f].human = true;
            home = g.players[o].homeSystem;
            g.systems[size_t(home)].space[o] = Force();
            before = 0;
            for (int16_t y : g.systems[size_t(home)].planets) before += g.planets[size_t(y)].units[o].count(UnitType::Infantry);
            return before >= 2;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == f && d.prompt.find("Experimental Genome: let") == 0) return asked = true, a = pick1(1), true;
            if (d.player == o && d.prompt.find("Experimental Genome: remove infantry") != std::string::npos && d.ability == int(Ab::TfChoice))
                return chose = true, a = pick1(1), true;
            if (d.player != o) return false;
            if (d.tag == Tag::Activate) return a = pick1(home), true;
            if (d.tag == Tag::Movement) return a = Answer{}, true;
            if (d.tag == Tag::Production && d.kind == DecisionKind::Produce) {
                a = Answer{};
                a.data.assign(size_t(kUnitTypes) + 1, 0);
                a.data[int(UnitType::Cruiser)] = 1;
                a.data[kUnitTypes] = -1;
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        int after = 0;
        for (int16_t y : r.end.systems[size_t(home)].planets) after += r.end.planets[size_t(y)].units[o].count(UnitType::Infantry);
        report(fx == 47 ? "17a Experimental Genome, another player pays (rules 47)" : "17b Experimental Genome, another player pays (rules 46)",
               r.setUp && r.acted && r.refused.empty() && (fx == 47 ? asked && chose && after == before - 1 : !asked && after == before),
               std::string(asked ? "offered" : "not offered") + (chose ? ", the payer chose" : "") + ", infantry " + std::to_string(before) + " -> " +
                   std::to_string(after) + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 18. Poison of the Nefishh vs Bio-Synthetic Synergy ("Your OTHER abilities cannot be taken"): the card itself may be (47)
    for (int fx : {47, 46}) {
        TfCase c;
        c.name = "poison";
        c.fixes = fx;
        c.actor = f;
        c.seed = 7900;
        int home = -1;
        bool asked = false, offered = false;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Paradigm, tfp::Poison);
            for (int a : tfCardsOf(g, o, TfDeck::Ability)) g.players[o].tf.ab.clr(a);
            give(g, o, TfDeck::Ability, tfa::BioSynthetic);
            give(g, o, TfDeck::Ability, tfa::SpecOps);
            home = g.players[f].homeSystem;
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == f && d.prompt.find("Poison of the Nefishh: claim") == 0) {
                asked = true;
                for (const Option& op : d.options)
                    if (op.id == o * 1000 + tfa::BioSynthetic) offered = true;
                return a = pick1(offered ? o * 1000 + tfa::BioSynthetic : -1), true;
            }
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = pick1(home), true;
            if (d.tag == Tag::Movement) return a = Answer{}, true;
            return false;
        };
        c.until = [&](const Game& g) { return asked || g.round >= 2; };
        TfResult r = tfRun(c);
        const bool moved = tfHasAb(r.end, f, tfa::BioSynthetic) && !tfHasAb(r.end, o, tfa::BioSynthetic);
        report(fx == 47 ? "18a Poison claims Bio-Synthetic Synergy (rules 47)" : "18b Poison and Bio-Synthetic Synergy (rules 46)",
               r.setUp && r.acted && r.refused.empty() && (fx == 47 ? offered && moved : !offered && !moved),
               std::string(asked ? "Poison asked" : "Poison NOT asked") + (offered ? ", the card offered" : ", the card not offered") +
                   (moved ? ", taken" : "") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 19. The Sharpened Edge: "When your flagship is placed" - producing it places it (47): the red king builds its flagship
    for (int fx : {47, 46}) {
        TfCase c;
        c.name = "sharpened";
        c.fixes = fx;
        c.actor = f;
        c.seed = 8000;
        c.tries = 60;
        int home = -1;
        bool asked = false;
        c.setup = [&](Game& g) {
            if (!tfKingIs(g, f, "redtf")) return false;
            home = g.players[f].homeSystem;
            g.systems[size_t(home)].space[f] = Force();
            g.players[f].tradeGoods = 12;
            return unitsAvailable(g, f, UnitType::Flagship) > 0;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.prompt.find("The Sharpened Edge") == 0) return asked = true, a = pick1(1), true;
            if (d.tag == Tag::Activate) return a = pick1(home), true;
            if (d.tag == Tag::Movement) return a = Answer{}, true;
            if (d.tag == Tag::Production && d.kind == DecisionKind::Produce) {
                a = Answer{};
                a.data.assign(size_t(kUnitTypes) + 1, 0);
                a.data[int(UnitType::Flagship)] = 1;
                a.data[kUnitTypes] = -1;
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int mechs = home >= 0 ? r.end.systems[size_t(home)].space[f].count(UnitType::Mech) : -1;
        const int flag = home >= 0 ? r.end.systems[size_t(home)].space[f].count(UnitType::Flagship) : -1;
        report(fx == 47 ? "19a The Sharpened Edge when produced (rules 47)" : "19b The Sharpened Edge when produced (rules 46)",
               r.setUp && r.acted && r.refused.empty() && flag == 1 && (fx == 47 ? asked && mechs == 1 : !asked && mechs == 0),
               std::to_string(flag) + " flagship, " + std::to_string(mechs) + " mech in space" + (asked ? " (offered)" : "") +
                   (r.setUp ? "" : " - no red king seat found") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ======== (0.89.96) the tester's 0.89.94 reports (rules 49; 47 / 48 kept as they were)
    // ---- 20. Twilight's Fall with Thunder's Edge ticked: no expedition to Thunder's Edge (49); the 0.89.9x games offered it
    for (int fx : {49, 47}) {
        TfCase c;
        c.name = "expedition";
        c.fixes = fx;
        c.modules = kModTwilight | kModCodex | kModThundersEdge;
        c.seed = 8100;
        bool asked = false;
        c.setup = [&](Game& g) {
            for (int q = 0; q < g.numPlayers; ++q) g.players[size_t(q)].tradeGoods = 8;
            return true;
        };
        c.watch = [&](const Game&, const Decision& d) {
            if (d.ability == int(Ab::Expedition)) asked = true;
        };
        c.until = [&](const Game& g) { return asked || g.round >= 2; };
        TfResult r = tfRun(c);
        report(fx == 49 ? "20a no Thunder's Edge expedition in Twilight's Fall (rules 49)" : "20b the expedition (rules 47)",
               r.setUp && r.acted && (fx == 49 ? !asked && !logHas(r, "joins the expedition") : asked),
               std::string(asked ? "offered" : "not offered") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 20c. (0.91.55, owner 2026-12-21: "Twilights Fall shouldn't have galactic events") every playable event asked for with
    // Thunder's Edge ticked: the Twilight's Fall game plays with none (no minor factions, no event status steps)
    {
        TfCase c;
        c.name = "no events";
        c.fixes = 49;
        c.modules = kModTwilight | kModCodex | kModThundersEdge;
        c.seed = 8150;
        for (int k = 0; k < kEventCount; ++k)
            if (galacticEvent(k).done) c.events |= 1 << k;
        int seen = 0;
        c.setup = [&](Game& g) {
            seen = int(g.events);
            return true;
        };
        c.watch = [&](const Game& g, const Decision&) { seen |= int(g.events); };
        c.until = [&](const Game& g) { return g.round >= 2; };
        TfResult r = tfRun(c);
        report("20c no galactic events in Twilight's Fall, even when ticked", r.setUp && c.events != 0 && seen == 0 && r.end.events == 0,
               "asked " + std::to_string(c.events) + ", the game has " + std::to_string(seen | int(r.end.events)));
    }

    // ---- 21. Captain's Genome (Captain Mendosa): the boosted ship still gets to move (49) - f's only ship is a cruiser (move 2) 3
    // systems from the system it activates; another player has a cruiser II (move 3) on the board
    for (int fx : {49, 48}) {
        TfCase c;
        c.name = "captains";
        c.fixes = fx;
        c.actor = f;
        c.seed = 8200;
        int home = -1, target = -1;
        bool boosted = false, moveAsked = false;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Genome, tfg::Captains);
            home = g.players[f].homeSystem;
            for (size_t s = 0; s < g.systems.size(); ++s) {
                Force& sp = g.systems[s].space[f];
                for (int t : kShipIdx) sp.n[t] = 0, sp.dmg[t] = 0;
                sp.n[int(UnitType::Infantry)] = sp.n[int(UnitType::Mech)] = 0;
            }
            g.systems[size_t(home)].space[f].add(UnitType::Cruiser, 1);
            g.players[f].unit[int(UnitType::Cruiser)] = int16_t(unitByKey("cruiser"));
            g.players[o].unit[int(UnitType::Cruiser)] = int16_t(unitByKey("cruiser2"));
            {  // (in place of one of their ships: over the fleet pool it would be removed)
                Force& oh = g.systems[size_t(g.players[o].homeSystem)].space[o];
                for (UnitType t : {UnitType::Destroyer, UnitType::Carrier, UnitType::Cruiser, UnitType::Dreadnought})
                    if (oh.count(t)) {
                        oh.remove(t, 1, false);
                        break;
                    }
                oh.add(UnitType::Cruiser, 1);
            }
            if (maxShipMove(g) != 3 || moveValue(g, f, home, UnitType::Cruiser) != 2) return false;
            const int mb = moveBonusMax(g, f);
            for (size_t s = 0; s < g.systems.size() && target < 0; ++s) {
                const SystemState& ts = g.systems[s];
                if (int(s) == home || ts.offBoard || ts.isHyperlane() || ts.home >= 0 || int(s) == g.mecatol() || isAnomaly(g, int(s)) ||
                    !canActivate(g, f, int(s)))
                    continue;
                if (!shipReach(g, f, home, int(s), UnitType::Cruiser, mb).ok && shipReach(g, f, home, int(s), UnitType::Cruiser, mb + 1).ok) {
                    target = int(s);
                    clearSystem(g, target);
                }
            }
            return target >= 0;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = Answer{}, a.picks = {target}, true;
            if (d.tag == Tag::ActivateConfirm) return a = Answer{}, a.picks = {1}, true;
            if (d.ability == int(Ab::SaarAgent)) return boosted = true, a = Answer{}, a.picks = {1}, true;
            if (d.kind == DecisionKind::Move) {
                moveAsked = true;
                a = Answer{};
                a.data = {home, -1, int(UnitType::Cruiser), 1};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int there = target >= 0 ? r.end.systems[size_t(target)].space[f].count(UnitType::Cruiser) : -1;
        report(fx == 49 ? "21a Captain's Genome: the ship moves (rules 49)" : "21b Captain's Genome (rules 48)",
               r.setUp && r.acted && r.refused.empty() && boosted && (fx == 49 ? moveAsked && there == 1 : !moveAsked && there == 0),
               std::string(boosted ? "genome used" : "genome NOT offered") + ", movement " + (moveAsked ? "asked" : "skipped") + ", " +
                   std::to_string(there) + " cruiser in the active system" + (r.setUp ? "" : " - no system 3 away found") +
                   (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 22. Lakoe's Roots (the green king's mech): "When this unit is produced, place it on any planet you control" - also a mech
    // produced by Freelancers (49): f lands on a cultural planet next to home, explores Freelancers, produces a mech there
    for (int fx : {49, 48}) {
        TfCase c;
        c.name = "lakoe";
        c.fixes = fx;
        c.actor = f;
        c.seed = 8300;
        c.tries = 60;
        int home = -1, target = -1, homeP = -1, mech0 = 0;
        bool asked = false, freelancers = false;
        c.setup = [&](Game& g) {
            if (!tfKingIs(g, f, "greentf")) return false;
            home = g.players[f].homeSystem;
            homeP = g.systems[size_t(home)].planets.empty() ? -1 : g.systems[size_t(home)].planets[0];
            for (int16_t t : g.systems[size_t(home)].adj) {
                const SystemState& ts = g.systems[size_t(t)];
                if (ts.offBoard || ts.isHyperlane() || ts.home >= 0 || t == g.mecatol() || isAnomaly(g, t)) continue;
                for (int16_t x : ts.planets)
                    if (kPlanets[g.planets[size_t(x)].def].trait == Trait::Cultural && g.planets[size_t(x)].owner < 0) target = t;
                if (target >= 0) break;
            }
            if (target < 0 || homeP < 0 || unitsAvailable(g, f, UnitType::Mech) <= 0) return false;
            clearSystem(g, target);
            for (int16_t x : g.systems[size_t(target)].planets)
                if (kPlanets[g.planets[size_t(x)].def].trait != Trait::Cultural) g.planets[size_t(x)].owner = int8_t(f);  // (only the cultural one to take)
            g.systems[size_t(target)].space[f].add(UnitType::Carrier, 1);
            g.systems[size_t(target)].space[f].add(UnitType::Infantry, 2);
            std::vector<int16_t>& deck = g.exploreDeck[size_t(ExploreType::Cultural)];
            const int16_t fr = int16_t(findExploreCard("frln"));
            deck.erase(std::remove(deck.begin(), deck.end(), fr), deck.end());
            deck.push_back(fr);
            g.players[f].tradeGoods = 6;
            mech0 = g.planets[size_t(homeP)].units[f].count(UnitType::Mech);
            return fr >= 0;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = Answer{}, a.picks = {target}, true;
            if (d.tag == Tag::ActivateConfirm) return a = Answer{}, a.picks = {1}, true;
            if (d.kind == DecisionKind::Move) return a = Answer{}, true;
            if (d.prompt.find("Freelancers") == 0) return freelancers = true, a = Answer{}, a.picks = {int(UnitType::Mech)}, true;
            if (d.prompt.find("Lakoe's Roots") == 0) return asked = true, a = Answer{}, a.picks = {homeP}, true;
            return false;
        };
        TfResult r = tfRun(c);
        const int mech1 = homeP >= 0 ? r.end.planets[size_t(homeP)].units[f].count(UnitType::Mech) : -1;
        report(fx == 49 ? "22a Lakoe's Roots after Freelancers (rules 49)" : "22b Lakoe's Roots after Freelancers (rules 48)",
               r.setUp && r.acted && r.refused.empty() && freelancers && (fx == 49 ? asked && mech1 == mech0 + 1 : !asked && mech1 == mech0),
               std::string(freelancers ? "Freelancers drawn" : "Freelancers NOT drawn") + ", " + (asked ? "offered" : "not offered") + ", " +
                   std::to_string(mech1 - mech0) + " new mech at home" + (r.setUp ? "" : " - no green king seat found") +
                   (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 23. (0.90.0, rules 50) the Investment Genome + Temporal Command Suite: f plays Scarab, puts the trade goods on the Investment
    // Genome as it is exhausted, Temporal Command Suite readies it at once - and pays them out (49: they stayed on the card)
    for (int fx : {50, 49}) {
        TfCase c;
        c.name = "investment";
        c.fixes = fx;
        c.actor = f;
        c.seed = 8400;
        c.act = 1000 + findActionCard("tf-scarab");
        bool artuno = false, tcs = false;
        int tg0 = 0;
        c.setup = [&](Game& g) {
            card(g, f, "tf-scarab");
            give(g, f, TfDeck::Genome, tfg::Investment);
            give(g, f, TfDeck::Ability, tfa::Tcs);
            for (int q = 0; q < g.numPlayers; ++q) g.players[size_t(q)].agentTG = 0;
            tg0 = g.players[f].tradeGoods;
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.ability == int(Ab::NomadArtuno)) return artuno = true, a = Answer{}, a.picks = {1}, true;
            if (d.ability == int(Ab::TemporalCommand)) return tcs = true, a = Answer{}, a.picks = {1}, true;
            return false;
        };
        c.until = [&](const Game& g) { return artuno && g.players[f].tf.genExhausted.has(tfg::Investment) == false && tcs; };
        TfResult r = tfRun(c);
        const int left = r.end.players[f].agentTG, gained = r.end.players[f].tradeGoods - tg0;
        report(fx == 50 ? "23a Investment Genome readied by Temporal Command Suite pays out (rules 50)" : "23b ... (rules 49)",
               r.setUp && r.acted && r.refused.empty() && artuno && tcs && (fx == 50 ? left == 0 && logHas(r, "collects") : left > 0),
               std::string(artuno ? "genome used" : "genome NOT offered") + ", " + (tcs ? "TCS used" : "TCS NOT offered") + ", " +
                   std::to_string(left) + " trade goods left on the card, +" + std::to_string(gained) + " in the pool" +
                   (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 24. (0.90.0, rules 50) Twilight's Fall's starting war sun has a printed move of 0: Command (+1 to every ship) lets it move 1
    // (49: "no movement" - the +1 skipped it). f's only ship: a war sun at home; f plays Command and moves it next door
    for (int fx : {50, 49}) {
        TfCase c;
        c.name = "warsun0";
        c.fixes = fx;
        c.actor = f;
        c.seed = 8500;
        int home = -1, target = -1;
        bool cmd = false, moveAsked = false;
        c.setup = [&](Game& g) {
            home = g.players[f].homeSystem;
            target = plainNext(g, home);
            if (target < 0 || std::strcmp(unitDef(g, f, UnitType::WarSun).key, "tf_warsun")) return false;
            clearSystem(g, target);
            for (size_t s = 0; s < g.systems.size(); ++s) {
                Force& sp = g.systems[s].space[f];
                for (int t : kShipIdx) sp.n[t] = 0, sp.dmg[t] = 0;
                sp.n[int(UnitType::Infantry)] = sp.n[int(UnitType::Mech)] = 0;
            }
            g.systems[size_t(home)].space[f].add(UnitType::WarSun, 1);
            card(g, f, "tf-command");
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = Answer{}, a.picks = {target}, true;
            if (d.tag == Tag::ActivateConfirm) return a = Answer{}, a.picks = {1}, true;
            for (const Option& op : d.options)  // the Command card, when offered (after the activation)
                if (!cmd && op.id >= 0 && op.id < kActionCardCount && !std::strcmp(kActionCards[op.id].key, "tf-command"))
                    return cmd = true, a = Answer{}, a.picks = {op.id}, true;
            if (d.kind == DecisionKind::Move) {
                moveAsked = true;
                a = Answer{};
                if (cmd) a.data = {home, -1, int(UnitType::WarSun), 1};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int there = target >= 0 ? r.end.systems[size_t(target)].space[f].count(UnitType::WarSun) : -1;
        report(fx == 50 ? "24a the move-0 war sun moves with Command (rules 50)" : "24b ... (rules 49)",
               r.setUp && r.acted && cmd && (fx == 50 ? moveAsked && r.refused.empty() && there == 1 : there == 0),
               std::string(cmd ? "Command played" : "Command NOT played") + ", movement " + (moveAsked ? "asked" : "skipped") + ", " +
                   std::to_string(there) + " war sun in the active system" + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 25. (0.90.02, rules 51) the Ravenous Genome offers only units really in the other player's reinforcements: none of q3's
    // destroyers are (1 on the board, the rest captured) - 50 offered "Capture a destroyer" too: capture() then took nothing
    for (int fx : {51, 50}) {
        TfCase c;
        c.name = "ravenous reinforcements";
        c.fixes = fx;
        c.actor = o;
        c.act = 700 + int(Ab::HacanAgent);
        const int q3 = 3;
        bool asked = false, destroyer = false, other = false;
        int ty = -1;
        c.setup = [&](Game& g) {
            give(g, o, TfDeck::Genome, tfg::Silver);
            give(g, f, TfDeck::Genome, tfg::Ravenous);
            g.players[q3].commodities = 0;
            const int home = g.players[q3].homeSystem;
            // a ship type q3 has on the board: the rest captured by a fourth player (none left in the reinforcements)
            ty = -1;
            for (UnitType t : {UnitType::Destroyer, UnitType::Cruiser, UnitType::Carrier}) {
                int on = 0;
                for (const SystemState& ss : g.systems) on += ss.space[size_t(q3)].count(t);
                if (on > 0 && unitCost2(g, q3, t) <= 2 * commodityValue(g, q3)) {
                    ty = int(t);
                    break;
                }
            }
            if (ty < 0) return false;
            for (int k = unitsAvailable(g, q3, UnitType(ty)); k > 0; --k) g.players[4].captured.push_back(int16_t(q3 * 16 + ty));
            return home >= 0 && unitsAvailable(g, q3, UnitType(ty)) == 0;
        };
        c.drive = [&](const Game& g, const Decision& d, Answer& a) {
            if (d.player == o && d.prompt.find("Carth of Golden Sands") == 0) {
                a = Answer{};
                a.picks = {q3};
                return true;
            }
            if (d.player == f && d.prompt.find("The Stillness of Stars") != std::string::npos) {
                asked = true;
                if (std::getenv("TI4_TFDEBUG"))
                    std::printf("  ravenous: fixes %d, %s's %s available %d\n", g.fixes, kFactions[g.players[q3].faction].key, unitTypeName(UnitType(ty)), unitsAvailable(g, q3, UnitType(ty)));
                for (const Option& op : d.options) {
                    if (op.id == ty) destroyer = true;
                    else if (op.id >= 0) other = true;
                }
                a = Answer{};
                a.picks = {-1};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        report(fx == 51 ? "25a Ravenous Genome: only units in the reinforcements (rules 51)" : "25b ... (rules 50)",
               r.setUp && r.acted && asked && other && (fx == 51 ? !destroyer : destroyer),
               std::string(asked ? "offered" : "NOT offered") + ", " + (ty >= 0 ? unitTypeName(UnitType(ty)) : "?") + " " + (destroyer ? "offered" : "not offered"));
    }

    // ---- 26. (0.90.02) building from captured units in Twilight's Fall: a king with the Amalgamation card and a captured cruiser
    // produces a cruiser at home with nothing to pay - the captured one pays (the production question says so)
    {
        TfCase c;
        c.name = "amalgamation";
        c.fixes = 51;
        c.actor = f;
        c.seed = 8550;
        int home = -1, before = 0;
        bool said = false;
        c.setup = [&](Game& g) {
            give(g, f, TfDeck::Ability, tfa::Amalgamation);
            home = g.players[f].homeSystem;
            bool dock = false;
            for (int16_t y : g.systems[size_t(home)].planets)
                if (g.planets[size_t(y)].units[f].count(UnitType::SpaceDock)) dock = true;
            if (!dock) return false;
            for (int y : controlledPlanets(g, f)) g.planets[size_t(y)].exhausted = true;
            g.players[f].tradeGoods = 0;
            g.players[f].commodities = 0;
            g.players[f].captured.clear();
            g.players[f].captured.push_back(int16_t(o * 16 + int(UnitType::Cruiser)));
            g.systems[size_t(home)].space[f] = Force();
            before = 0;
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = Answer{}, a.picks = {home}, true;
            if (d.tag == Tag::Movement) return a = Answer{}, true;
            if (d.tag == Tag::Production && d.kind == DecisionKind::Produce) {
                said = d.context.find("Amalgamation:") != std::string::npos;
                a = Answer{};
                a.data.assign(size_t(kUnitTypes) + 1, 0);
                a.data[int(UnitType::Cruiser)] = 1;
                a.data[kUnitTypes] = -1;
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int made = home >= 0 ? r.end.systems[size_t(home)].space[f].count(UnitType::Cruiser) - before : -1;
        const size_t left = r.end.players[f].captured.size();
        report("26 Amalgamation: a captured cruiser pays for a cruiser", r.setUp && r.acted && r.refused.empty() && said && made == 1 && left == 0,
               std::to_string(made) + " cruiser made, " + std::to_string(left) + " captured left" + (said ? "" : ", NOT explained") +
                   (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 27. (0.91.9, rules 57 - the owner's tester: "+1 movement not being applied to the twilight fall's War Sun") the printed-0 war
    // sun alone in a gravity rift: a ship moving out of a rift gets +1 (rule 41.1), so it can fly to the system next door. With the
    // Crucible card it doesn't roll for the rift (57 - the printed rifts rolled before). 56: it stays.
    for (int variant = 0; variant < 3; ++variant) {  // 0 = 57 + Crucible, 1 = 57 without (it rolls), 2 = 56 + Crucible
        TfCase c;
        c.name = "warsun rift";
        c.fixes = variant == 2 ? 56 : 57;
        c.actor = f;
        c.seed = 8600;
        int rift = -1, target = -1;
        bool moveAsked = false;
        c.setup = [&](Game& g) {
            rift = target = -1;
            if (std::strcmp(unitDef(g, f, UnitType::WarSun).key, "tf_warsun")) return false;
            for (size_t s = 0; s < g.systems.size() && rift < 0; ++s) {
                const SystemState& ss = g.systems[s];
                if (ss.offBoard || ss.isHyperlane() || ss.home >= 0 || !(ss.d().anomalies & kRift)) continue;
                const int t = plainNext(g, int(s));
                if (t >= 0) rift = int(s), target = t;
            }
            if (rift < 0) return false;
            clearSystem(g, rift);
            clearSystem(g, target);
            for (size_t s = 0; s < g.systems.size(); ++s) {
                Force& sp = g.systems[s].space[f];
                for (int t : kShipIdx) sp.n[t] = 0, sp.dmg[t] = 0;
                sp.n[int(UnitType::Infantry)] = sp.n[int(UnitType::Mech)] = 0;
            }
            g.systems[size_t(rift)].space[f].add(UnitType::WarSun, 1);
            if (variant != 1) give(g, f, TfDeck::Ability, tfa::Crucible);
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = Answer{}, a.picks = {target}, true;
            if (d.tag == Tag::ActivateConfirm) return a = Answer{}, a.picks = {1}, true;
            if (d.kind == DecisionKind::Move) {
                moveAsked = true;
                a = Answer{};
                if (variant != 2) a.data = {rift, -1, int(UnitType::WarSun), 1};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int there = target >= 0 ? r.end.systems[size_t(target)].space[f].count(UnitType::WarSun) : -1;
        const int stayed = rift >= 0 ? r.end.systems[size_t(rift)].space[f].count(UnitType::WarSun) : -1;
        bool rolled = false;
        for (const std::string& l : r.log)
            if (l.find("gravity rift") != std::string::npos || l.find("Gravity rift") != std::string::npos) rolled = true;
        const bool ok = r.setUp && r.acted && r.refused.empty() &&
                        (variant == 0 ? moveAsked && there == 1 && !rolled
                                      : variant == 1 ? moveAsked && stayed == 0 && rolled  // (it may be lost to the roll)
                                                     : stayed == 1 && there == 0);
        report(variant == 0 ? "27a the move-0 war sun flies out of a gravity rift, Crucible: no roll (rules 57)"
                            : variant == 1 ? "27b ... without Crucible it rolls for the rift (rules 57)" : "27c ... rules 56: it stays",
               ok,
               std::string("movement ") + (moveAsked ? "asked" : "skipped") + ", " + std::to_string(there) + " war sun in the active system, " +
                   std::to_string(stayed) + " in the rift" + (rolled ? ", rolled for the rift" : "") +
                   (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 28. (0.91.10, rules 58 - the owner: "I lost my strategy token and 4 resources when trying to produce from calamitas ...
    // Can you check all the strategy cards") seat f plays a strategy card in round 1; seat o (to f's left: asked first) answers.
    {
        struct ScRun {
            bool payCal = false, prodHome = false, magusOnePay = false, magusTwoPays = false, refused = false, joined = false;
            int oTok = 0, oUp = 0, fAb = 0, fPar = 0, fVp = 0;
            std::vector<int> oPaid;  // planets o exhausted paying for Calamitas
            TfResult r;
        };
        // join: o's answer to "use the secondary?"; kind: o's Calamitas / Magus choice (-1 the bots')
        auto scRun = [&](int card, int fixes, int join, int kind, std::function<void(Game&)> at, std::function<bool(const Game&, const Decision&, Answer&)> more) {
            ScRun out;
            TfCase c;
            c.name = "strategy cards";
            c.fixes = fixes;
            c.actor = f;
            c.seed = 9100;
            c.scCard = card;
            c.act = 10 + card;
            c.setup = [&](Game&) { return true; };
            c.atAct = [&](Game& g) {
                g.players[size_t(o)].strategy = 2;
                if (at) at(g);
            };
            c.drive = [&](const Game& g, const Decision& d, Answer& a) {
                if (more && more(g, d, a)) return true;
                if (d.player == o && d.tag == Tag::Faction && d.ability == int(Ab::TfJoin) && join >= 0) {
                    out.joined = join == 1;
                    return a = Answer{}, a.picks = {join}, true;
                }
                if (d.player == o && d.tag == Tag::Faction && d.ability == int(Ab::TfChoice) && kind >= 0)
                    for (const Option& op : d.options)
                        if (op.id == kind) return a = Answer{}, a.picks = {kind}, true;
                return false;
            };
            c.watch = [&](const Game& g, const Decision& d) {
                if (d.player == o && d.kind == DecisionKind::Pay && d.prompt.find("Calamitas") != std::string::npos) out.payCal = true;
                if (d.player == o && d.kind == DecisionKind::Produce && d.system == g.players[size_t(o)].homeSystem) out.prodHome = true;
                if (d.player == f && d.kind == DecisionKind::Pay && d.prompt.find("Magus") != std::string::npos) {
                    if (d.amount == 3 && d.amount2 == 3) out.magusOnePay = true;
                    if (d.amount2 == 0 && d.maxPick == 1) out.magusTwoPays = true;  // (an optional influence payment of its own: before 58)
                }
            };
            out.r = tfRun(c, 1);
            const Game& s0 = out.r.atAct;
            const Game& s1 = out.r.end;
            out.oTok = s1.players[size_t(o)].strategy - 2;
            out.oUp = s1.players[size_t(o)].tf.up.count() - s0.players[size_t(o)].tf.up.count();
            out.fAb = s1.players[size_t(f)].tf.ab.count() - s0.players[size_t(f)].tf.ab.count();
            out.fPar = s1.players[size_t(f)].tf.par.count() - s0.players[size_t(f)].tf.par.count();
            out.fVp = s1.players[size_t(f)].vp - s0.players[size_t(f)].vp;
            out.refused = !out.r.refused.empty();
            return out;
        };
        auto line = [&](const ScRun& x) {
            return std::string(x.r.acted ? "" : "NOT PLAYED, ") + "token " + std::to_string(x.oTok) + (x.payCal ? ", paid 4 resources" : "") +
                   (x.prodHome ? ", produced at home" : "") + ", " + std::to_string(x.oUp) + " upgrade(s)" +
                   (x.refused ? ", REFUSED: " + x.r.refused[0] : "");
        };
        {  // 28a: the home PRODUCTION costs the token only
            ScRun x = scRun(5, 58, 1, 1, nullptr, nullptr);
            report("28a Calamitas secondary: home PRODUCTION for the token alone (rules 58)",
                   x.r.acted && !x.refused && x.oTok == -1 && !x.payCal && x.prodHome, line(x));
        }
        {  // 28b: the splice costs 4 resources and gives a card
            ScRun x = scRun(5, 58, 1, 0, nullptr, nullptr);
            report("28b Calamitas secondary: the splice costs 4 resources (rules 58)",
                   x.r.acted && !x.refused && x.oTok == -1 && x.payCal && !x.prodHome && x.oUp == 1, line(x));
        }
        {  // 28c: rules 57 games keep the printed words
            ScRun x = scRun(5, 57, 1, 1, nullptr, nullptr);
            report("28c Calamitas secondary: rules 57 - the printed words (4 resources for the PRODUCTION too)",
                   x.r.acted && !x.refused && x.oTok == -1 && x.payCal && x.prodHome, line(x));
        }
        {  // 28d: a splice with too few cards gives the token AND the resources back
            std::vector<int> paid;
            ScRun x = scRun(5, 58, 1, 0,
                            [&](Game& g) {
                                g.tf.upDeck.resize(1);  // one card: the initiator takes it
                                g.players[size_t(f)].tf.techs = 3;
                                g.players[size_t(o)].tf.techs = 3;  // (no faction technology to take instead)
                            },
                            nullptr);
            int readyAgain = 0;
            for (size_t pl = 0; pl < x.r.end.planets.size(); ++pl)
                if (x.r.end.planets[pl].owner == o && !x.r.end.planets[pl].exhausted && x.r.atAct.planets[pl].owner == o) ++readyAgain;
            int readyBefore = 0;
            for (size_t pl = 0; pl < x.r.atAct.planets.size(); ++pl)
                if (x.r.atAct.planets[pl].owner == o && !x.r.atAct.planets[pl].exhausted) ++readyBefore;
            bool said = false;
            for (const std::string& l : x.r.log) said = said || l.find("what they paid come back") != std::string::npos;
            report("28d Calamitas: too few cards in the splice - the token and the 4 resources come back (rules 58)",
                   x.r.acted && !x.refused && x.oTok == 0 && x.payCal && x.oUp == 0 && said && readyAgain == readyBefore,
                   line(x) + ", " + std::to_string(readyAgain) + " of " + std::to_string(readyBefore) + " planets ready again" +
                       (said ? ", said so" : ""));
        }
        {  // 28e: Magus' extra ability - one payment of 3 resources + 3 influence
            ScRun x = scRun(6, 58, 0, -1, [&](Game& g) { g.players[size_t(f)].tradeGoods = 8; },
                            [&](const Game&, const Decision& d, Answer& a) {
                                if (d.player == f && d.tag == Tag::Faction && d.ability == int(Ab::TfChoice) && d.value == kTfAskMagusExtra)
                                    return a = Answer{}, a.picks = {1}, true;
                                return false;
                            });
            report("28e Magus: the extra ability is paid in one payment (3 + 3) and taken (rules 58)",
                   x.r.acted && !x.refused && x.magusOnePay && !x.magusTwoPays && x.fAb == 2,
                   std::string(x.magusOnePay ? "one payment" : "") + (x.magusTwoPays ? " two payments" : "") + ", " + std::to_string(x.fAb) +
                       " abilities" + (x.refused ? ", REFUSED: " + x.r.refused[0] : ""));
        }
        for (int fx : {58, 57}) {  // 28f/g: Aeterna - declining to score draws the paradigm (58); nothing before
            const int tr = findObjective("trade_routes");
            ScRun x = scRun(7, fx, 0, -1,
                            [&](Game& g) {
                                g.publicObjectives.push_back(int16_t(tr));
                                g.players[size_t(f)].tradeGoods = 6;
                            },
                            [&](const Game&, const Decision& d, Answer& a) {
                                if (d.player == f && d.tag == Tag::ImperialScore) return a = Answer{}, a.picks = {-1}, true;
                                return false;
                            });
            const bool ok = x.r.acted && !x.refused && x.fVp == 0 && (fx == 58 ? x.fPar == 1 : x.fPar == 0);
            report(fx == 58 ? "28f Aeterna: not scoring draws the paradigm (rules 58)" : "28g ... rules 57: nothing (as before)", ok,
                   std::to_string(x.fPar) + " paradigm(s), " + std::to_string(x.fVp) + " VP" + (x.refused ? ", REFUSED: " + x.r.refused[0] : ""));
        }
        {  // 28h: every card played with o joining - no answer refused, the strategy token spent (Lux: none)
            std::string bad1;
            for (int card = 0; card < 8; ++card) {
                ScRun x = scRun(card, 58, 1, -1, nullptr, nullptr);
                const bool fine = x.r.acted && !x.refused && (card == 0 ? x.oTok == 0 : x.oTok <= 0);
                if (!fine) bad1 += std::string(" ") + strategyName(card) + "(" + line(x) + ")";
            }
            report("28h all eight strategy cards played, the next player joining: no refused answers", bad1.empty(), bad1.empty() ? "ok" : bad1);
        }
    }

    std::printf("tfdebug: %d cases, %d wrong\n", done, bad);
    return bad == 0 ? 1 : 0;
}

// ================================================================== (0.89.88) Monuments+ in Twilight's Fall (TI4_UITEST_ONLY=tfmon)
namespace {
constexpr int kTfMon = kModTwilight | kModCodex | kModMonuments;
// p's monument card -> this king's (the board checks give any player any king's monument)
void giveMon(Game& g, int p, const char* king) {
    char k[40];
    std::snprintf(k, sizeof k, "%s_monument", king);
    g.players[size_t(p)].unit[int(UnitType::Monument)] = int16_t(unitByKey(k));
}
// a system next to p's home with a planet that card m allows (and nobody's units), -1 none; *x = the planet
int monSpotNext(const Game& g, int p, int m, int* x) {
    const int home = g.players[size_t(p)].homeSystem;
    for (int16_t t : g.systems[size_t(home)].adj) {
        const SystemState& ts = g.systems[size_t(t)];
        if (ts.offBoard || ts.isHyperlane() || ts.home >= 0 || t == g.mecatol() || isAnomaly(g, t)) continue;
        for (int16_t y : ts.planets)
            if (!isDMZ(g, y) && !isStation(g, y) && (m < 0 || monumentFitsPlanetCard(g, m, y))) {
                *x = y;
                return t;
            }
    }
    return -1;
}
int capturedInfantry(const Game& g, int p) {
    int n = 0;
    for (int16_t c : g.players[size_t(p)].captured) n += c % 16 == int(UnitType::Infantry) ? 1 : 0;
    return n;
}
Answer picks1(int id) {
    Answer a;
    a.picks = {id};
    return a;
}
}  // namespace

int tfMonCheck(const std::string&) {
    int bad = 0, done = 0;
    auto report = [&](const char* name, bool ok, const std::string& what) {
        std::printf("tfmon: %s - %s: %s\n", name, what.c_str(), ok ? "OK" : "WRONG");
        bad += ok ? 0 : 1;
        ++done;
    };
    const int f = 1, o = 2;

    // ---- 1. Setup: the kings' monuments only with Monuments+ and rules 46; the deck's 2 cards likewise; Civitas' words
    for (int v = 0; v < 3; ++v) {
        const int fx = v == 1 ? 45 : 46, mods = v == 2 ? (kModTwilight | kModCodex) : kTfMon;
        Engine e;
        Setup s;
        s.players = 6;
        s.human = -1;
        s.seed = 8100;
        s.draft = 0;
        s.fixes = fx;
        s.modules = mods;
        e.start(s);
        Rng rng(5);
        for (int steps = 0; e.waiting() && steps < 20000 && e.game().phase != Phase::Strategy; ++steps) e.answer(aiAnswer(e.game(), e.decision(), rng));
        const Game& g = e.game();
        int mons = 0, cards = 0;
        for (int q = 0; q < g.numPlayers; ++q) mons += playerMonument(g, q) >= 0 ? 1 : 0;
        std::vector<int16_t> all = g.actionDeck;
        for (const Player& q : g.players) all.insert(all.end(), q.actionCards.begin(), q.actionCards.end());
        for (int16_t c : all) cards += !std::strncmp(kActionCards[c].key, "tfm-", 4) ? 1 : 0;
        const bool want = v == 0;
        std::string words = strategyPrimary(3);
        report(v == 0 ? "1a setup (Monuments+, rules 46)" : v == 1 ? "1b setup (Monuments+, rules 45)" : "1c setup (no Monuments+)",
               (want ? mons == g.numPlayers && cards == 2 : mons == 0 && cards == 0) &&
                   (mods & kModMonuments ? words.find("monument") != std::string::npos : words.find("monument") == std::string::npos),
               std::to_string(mons) + " monuments, " + std::to_string(cards) + " Monuments+ action cards; Civitas " +
                   (words.find("monument") != std::string::npos ? "with the monument line" : "without it"));
    }

    // ---- 2. The Serrated Throne: DEPLOY at the start of the ground combat - 2 hits; kept when its owner takes the planet, destroyed
    // when they don't
    for (int lose = 0; lose < 2; ++lose) {
        TfCase c;
        c.name = "throne";
        c.modules = kTfMon;
        c.seed = 8200 + uint32_t(lose) * 31;
        int X = -1, x = -1, home = -1;
        c.setup = [&](Game& g) {
            giveMon(g, f, "redtf");
            home = g.players[f].homeSystem;
            X = monSpotNext(g, f, monumentIndex("redtf"), &x);
            if (X < 0) return false;
            clearSystem(g, X);
            for (int16_t y : g.systems[size_t(X)].planets) g.planets[size_t(y)].owner = -1;
            g.planets[size_t(x)].owner = int8_t(o);
            g.planets[size_t(x)].units[o].add(UnitType::Infantry, lose ? 8 : 2);
            g.systems[size_t(home)].space[f] = Force();
            g.systems[size_t(home)].space[f].add(UnitType::Carrier, 1);
            g.systems[size_t(home)].space[f].add(UnitType::Infantry, lose ? 1 : 4);
            return true;
        };
        bool asked = false;
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = picks1(X), true;
            if (d.tag == Tag::Movement) {
                a = Answer{};
                a.data = {home, -1, int(UnitType::Carrier), 1, home, -1, int(UnitType::Infantry), lose ? 1 : 4};
                return true;
            }
            if (d.tag == Tag::LandForces) {
                a = Answer{};
                a.data = {x, int(UnitType::Infantry), lose ? 1 : 4};
                return true;
            }
            if (d.tag == Tag::MonumentAbility && d.value == kMonAskRedtf) return asked = true, a = picks1(1), true;
            return false;
        };
        TfResult r = tfRun(c);
        const bool taken = x >= 0 && r.end.planets[size_t(x)].owner == f;
        const bool standing = x >= 0 && r.end.planets[size_t(x)].units[f].count(UnitType::Monument) > 0;
        report(lose ? "2b The Serrated Throne, the planet not taken" : "2a The Serrated Throne, the planet taken",
               r.setUp && r.acted && r.refused.empty() && asked && logHas(r, "(DEPLOY)") && taken == standing && (lose ? !taken : taken),
               std::string(asked ? "deployed" : "NOT asked") + ", planet " + (taken ? "taken" : "not taken") + ", monument " +
                   (standing ? "standing" : "gone") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 3. Caracas: 2 destroyers in its system carry 2 infantry this tactical action
    {
        TfCase c;
        c.name = "caracas";
        c.modules = kTfMon;
        c.seed = 8300;
        int X = -1, x = -1, home = -1, hp = -1;
        c.setup = [&](Game& g) {
            giveMon(g, f, "bluetf");
            home = g.players[f].homeSystem;
            hp = g.systems[size_t(home)].planets[0];
            g.planets[size_t(hp)].units[f].add(UnitType::Monument, 1);
            g.planets[size_t(hp)].units[f].add(UnitType::Infantry, 2);
            X = monSpotNext(g, f, -1, &x);
            if (X < 0) return false;
            clearSystem(g, X);
            for (int16_t y : g.systems[size_t(X)].planets) g.planets[size_t(y)].owner = -1;
            g.systems[size_t(home)].space[f] = Force();
            g.systems[size_t(home)].space[f].add(UnitType::Destroyer, 2);
            return unitDef(g, f, UnitType::Destroyer).capacity <= 0;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = picks1(X), true;
            if (d.tag == Tag::Movement) {
                a = Answer{};
                a.data = {home, -1, int(UnitType::Destroyer), 2, home, hp, int(UnitType::Infantry), 2};
                return true;
            }
            if (d.tag == Tag::LandForces) {
                a = Answer{};
                a.data = {x, int(UnitType::Infantry), 2};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        report("3 Caracas: destroyers carry", r.setUp && r.acted && r.refused.empty() && x >= 0 && r.end.planets[size_t(x)].owner == f && logHas(r, "capacity of 1"),
               r.refused.empty() ? std::string("2 infantry carried by 2 destroyers, planet ") + (x >= 0 && r.end.planets[size_t(x)].owner == f ? "taken" : "NOT taken")
                                 : "REFUSED: " + r.refused[0]);
    }

    // ---- 4. Avatar of Mirrors: carried from its planet, committed, fights as a mech (COMBAT 4 x2, SUSTAIN DAMAGE), takes the planet
    {
        int ok = 0, tries = 0;
        std::string what = "never set up";
        for (uint32_t sd = 0; sd < 6 && ok == 0; ++sd) {
            TfCase c;
            c.name = "avatar";
            c.modules = kTfMon;
            c.seed = 8400 + sd * 7;
            int X = -1, x = -1, home = -1, hp = -1;
            c.setup = [&](Game& g) {
                giveMon(g, f, "pinktf");
                home = g.players[f].homeSystem;
                hp = g.systems[size_t(home)].planets[0];
                g.planets[size_t(hp)].units[f].add(UnitType::Monument, 1);
                X = monSpotNext(g, f, -1, &x);
                if (X < 0) return false;
                clearSystem(g, X);
                for (int16_t y : g.systems[size_t(X)].planets) g.planets[size_t(y)].owner = -1;
                g.planets[size_t(x)].owner = int8_t(o);
                g.planets[size_t(x)].units[o].add(UnitType::Infantry, 1);
                g.systems[size_t(home)].space[f] = Force();
                g.systems[size_t(home)].space[f].add(UnitType::Carrier, 1);
                return avatarMech(g, f) && groundForcesOn(g, f, hp) >= 1;
            };
            c.drive = [&](const Game&, const Decision& d, Answer& a) {
                if (d.player != f) return false;
                if (d.tag == Tag::Activate) return a = picks1(X), true;
                if (d.tag == Tag::Movement) {
                    a = Answer{};
                    a.data = {home, -1, int(UnitType::Carrier), 1, home, hp, int(UnitType::Monument), 1};
                    return true;
                }
                if (d.tag == Tag::LandForces) {
                    a = Answer{};
                    a.data = {x, int(UnitType::Monument), 1};
                    return true;
                }
                return false;
            };
            TfResult r = tfRun(c, 3);
            if (!r.setUp || !r.acted) continue;
            ++tries;
            const bool there = r.end.planets[size_t(x)].units[f].count(UnitType::Monument) > 0;
            const bool taken = r.end.planets[size_t(x)].owner == f;
            what = r.refused.empty() ? std::string("carried and committed, planet ") + (taken ? "taken" : "not taken") + ", Avatar " + (there ? "there" : "gone")
                                     : "REFUSED: " + r.refused[0];
            if (!r.refused.empty()) {
                ok = -1;
                break;
            }
            if (taken && there) ok = 1;
        }
        report("4 Avatar of Mirrors transported and fighting", ok == 1, what + " (" + std::to_string(tries) + " tries)");
    }

    // ---- 5. The Flesh Cathedral: infantry destroyed in its system are captured (both sides'); then spent as resources producing there
    {
        TfCase c;
        c.name = "cathedral";
        c.modules = kTfMon;
        c.seed = 8500;
        c.actor = o;
        int X = -1, x = -1, home = -1, hp = -1;
        c.setup = [&](Game& g) {
            giveMon(g, f, "blacktf");
            home = g.players[f].homeSystem;
            hp = g.systems[size_t(home)].planets[0];
            for (int16_t y : g.systems[size_t(home)].planets) g.planets[size_t(y)].units[f] = Force();
            g.planets[size_t(hp)].units[f].add(UnitType::Monument, 1);
            g.planets[size_t(hp)].units[f].add(UnitType::Infantry, 2);
            g.systems[size_t(home)].space[f] = Force();
            X = monSpotNext(g, f, -1, &x);
            if (X < 0) return false;
            clearSystem(g, X);
            g.systems[size_t(X)].space[o].add(UnitType::Carrier, 2);
            g.systems[size_t(X)].space[o].add(UnitType::Infantry, 6);
            g.players[f].captured.clear();
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != o) return false;
            if (d.tag == Tag::Activate) return a = picks1(home), true;
            if (d.tag == Tag::Movement) {
                a = Answer{};
                a.data = {X, -1, int(UnitType::Carrier), 2, X, -1, int(UnitType::Infantry), 6};
                return true;
            }
            if (d.tag == Tag::LandForces) {
                a = Answer{};
                a.data = {hp, int(UnitType::Infantry), 6};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int cap = capturedInfantry(r.end, f);
        report("5a The Flesh Cathedral captures", r.setUp && r.acted && r.refused.empty() && cap >= 2 && logHas(r, "The Flesh Cathedral"),
               std::to_string(cap) + " infantry captured" + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }
    {
        TfCase c;
        c.name = "cathedral spend";
        c.modules = kTfMon;
        c.seed = 8550;
        int home = -1, hp = -1, before = 0;
        c.setup = [&](Game& g) {
            giveMon(g, f, "blacktf");
            home = g.players[f].homeSystem;
            hp = -1;
            for (int16_t y : g.systems[size_t(home)].planets)
                if (g.planets[size_t(y)].units[f].count(UnitType::SpaceDock)) hp = y;
            if (hp < 0) return false;
            g.planets[size_t(hp)].units[f].add(UnitType::Monument, 1);
            for (int y : controlledPlanets(g, f)) g.planets[size_t(y)].exhausted = true;
            g.players[f].tradeGoods = 0;
            g.players[f].commodities = 0;
            g.players[f].captured.clear();
            for (int i = 0; i < 3; ++i) g.players[f].captured.push_back(int16_t(kCapturedToken * 16 + int(UnitType::Infantry)));
            g.systems[size_t(home)].space[f] = Force();  // (room in the fleet pool)
            before = 0;
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = picks1(home), true;
            if (d.tag == Tag::Movement) return a = Answer{}, true;
            if (d.tag == Tag::Production && d.kind == DecisionKind::Produce) {
                a = Answer{};
                a.data.assign(size_t(kUnitTypes) + 1, 0);
                a.data[int(UnitType::Cruiser)] = 1;
                a.data[kUnitTypes] = -1;
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        const int left = capturedInfantry(r.end, f), made = r.end.systems[size_t(home)].space[f].count(UnitType::Cruiser) - before;
        report("5b The Flesh Cathedral pays", r.setUp && r.acted && r.refused.empty() && made == 1 && left == 1,
               std::to_string(made) + " cruiser made, " + std::to_string(left) + " captured infantry left" + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 6. Aura Vault: a command token onto the card at a splice (Helix); tokens off it cancel hits in its system
    {
        TfCase c;
        c.name = "vault splice";
        c.modules = kTfMon;
        c.seed = 8600;
        c.act = 1000 + findActionCard("tf-helix");
        bool asked = false;
        c.setup = [&](Game& g) {
            giveMon(g, f, "yellowtf");
            card(g, f, "tf-helix");
            g.players[f].monTokens = 0;
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == f && d.tag == Tag::MonumentAbility && d.value == kMonAskYellowtf) return asked = true, a = picks1(1), true;
            return false;
        };
        TfResult r = tfRun(c);
        report("6a Aura Vault: a token at a splice", r.setUp && r.acted && asked && r.end.players[f].monTokens >= 1,
               std::string(asked ? "asked" : "NOT asked") + ", " + std::to_string(r.end.players[f].monTokens) + " on the card");
    }
    {
        int ok = 0;
        std::string what = "never set up";
        for (uint32_t sd = 0; sd < 6 && ok == 0; ++sd) {
            TfCase c;
            c.name = "vault hits";
            c.modules = kTfMon;
            c.seed = 8650 + sd * 11;
            c.actor = o;
            int X = -1, x = -1, home = -1;
            bool asked = false;
            c.setup = [&](Game& g) {
                giveMon(g, f, "yellowtf");
                home = g.players[f].homeSystem;
                const int hp = g.systems[size_t(home)].planets[0];
                g.planets[size_t(hp)].units[f].add(UnitType::Monument, 1);
                g.players[f].monTokens = 3;
                g.systems[size_t(home)].space[f] = Force();
                g.systems[size_t(home)].space[f].add(UnitType::Cruiser, 2);
                for (int16_t y : g.systems[size_t(home)].planets) g.planets[size_t(y)].units[f].n[int(UnitType::PDS)] = 0;
                X = monSpotNext(g, f, -1, &x);
                if (X < 0) return false;
                clearSystem(g, X);
                g.systems[size_t(X)].space[o].add(UnitType::Dreadnought, 3);
                return true;
            };
            c.drive = [&](const Game&, const Decision& d, Answer& a) {
                if (d.player == o && d.tag == Tag::Activate) return a = picks1(home), true;
                if (d.player == o && d.tag == Tag::Movement) {
                    a = Answer{};
                    a.data = {X, -1, int(UnitType::Dreadnought), 3};
                    return true;
                }
                if (d.player == f && d.tag == Tag::MonumentAbility && d.value == kMonAskYellowtfHit) {
                    asked = true;
                    int most = 0;
                    for (const Option& op : d.options) most = std::max(most, op.id);
                    return a = picks1(most), true;
                }
                return false;
            };
            TfResult r = tfRun(c, 3);
            if (!r.setUp || !r.acted) continue;
            what = std::string(asked ? "asked" : "not asked (no hits?)") + ", " + std::to_string(r.end.players[f].monTokens) + " tokens left" +
                   (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]);
            if (asked) ok = r.end.players[f].monTokens < 3 && (logHas(r, "hit is cancelled") || logHas(r, "hits are cancelled")) && r.refused.empty() ? 1 : -1;
        }
        report("6b Aura Vault: tokens cancel hits", ok == 1, what);
    }

    // ---- 7. The Starlit Redoubt: asked at the start of the tactical action, our mechs +1 in and next to its system
    {
        TfCase c;
        c.name = "redoubt";
        c.modules = kTfMon;
        c.seed = 8700;
        int X = -1, x = -1, home = -1, hp = -1;
        bool asked = false;
        c.setup = [&](Game& g) {
            giveMon(g, f, "orangetf");
            home = g.players[f].homeSystem;
            hp = g.systems[size_t(home)].planets[0];
            g.planets[size_t(hp)].units[f].add(UnitType::Monument, 1);
            g.planets[size_t(hp)].units[f].add(UnitType::Mech, 2);
            X = monSpotNext(g, f, -1, &x);
            if (X < 0) return false;
            clearSystem(g, X);
            for (int16_t y : g.systems[size_t(X)].planets) g.planets[size_t(y)].owner = -1;
            g.planets[size_t(x)].owner = int8_t(o);
            g.planets[size_t(x)].units[o].add(UnitType::Infantry, 2);
            g.systems[size_t(home)].space[f] = Force();
            g.systems[size_t(home)].space[f].add(UnitType::Carrier, 1);
            return true;
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player != f) return false;
            if (d.tag == Tag::Activate) return a = picks1(X), true;
            if (d.tag == Tag::MonumentAbility && d.value == kMonAskOrangetf) return asked = true, a = picks1(1 << f), true;
            if (d.tag == Tag::Movement) {
                a = Answer{};
                a.data = {home, -1, int(UnitType::Carrier), 1, home, hp, int(UnitType::Mech), 2};
                return true;
            }
            if (d.tag == Tag::LandForces) {
                a = Answer{};
                a.data = {x, int(UnitType::Mech), 2};
                return true;
            }
            return false;
        };
        TfResult r = tfRun(c);
        report("7 The Starlit Redoubt", r.setUp && r.acted && r.refused.empty() && asked && logHas(r, "gain +1 to their combat rolls"),
               std::string(asked ? "asked" : "NOT asked") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 8. The Crown of Thorns: another player's ground combat next to it - 1 hit
    {
        TfCase c;
        c.name = "crown";
        c.modules = kTfMon;
        c.seed = 8800;
        c.actor = o;
        int X = -1, x = -1, home = -1, T = -1;
        bool asked = false;
        c.setup = [&](Game& g) {
            giveMon(g, f, "greentf");
            home = g.players[f].homeSystem;
            const int hp = g.systems[size_t(home)].planets[0];
            g.planets[size_t(hp)].units[f].add(UnitType::Monument, 1);
            X = monSpotNext(g, f, -1, &x);
            if (X < 0) return false;
            clearSystem(g, X);
            for (int16_t y : g.systems[size_t(X)].planets) g.planets[size_t(y)].owner = -1;
            const int q = 3;
            g.planets[size_t(x)].owner = int8_t(q);
            g.planets[size_t(x)].units[q].add(UnitType::Infantry, 5);
            g.systems[size_t(X)].tokens = uint16_t(g.systems[size_t(X)].tokens | (1u << q));  // (q's infantry stay: q can't move there first)
            T = plainNext(g, X);
            if (T < 0 || T == home) return false;
            clearSystem(g, T);
            g.systems[size_t(T)].space[o].add(UnitType::Carrier, 1);
            g.systems[size_t(T)].space[o].add(UnitType::Cruiser, 2);  // (no bombardment: the defenders must be there for the ground combat)
            g.systems[size_t(T)].space[o].add(UnitType::Infantry, 4);
            return coexistBarred(g, x) == false && coexistBarred(g, hp);
        };
        c.drive = [&](const Game&, const Decision& d, Answer& a) {
            if (d.player == o && d.tag == Tag::Activate) return a = picks1(X), true;
            if (d.player == o && d.tag == Tag::Movement) {
                a = Answer{};
                a.data = {T, -1, int(UnitType::Carrier), 1, T, -1, int(UnitType::Cruiser), 2, T, -1, int(UnitType::Infantry), 4};
                return true;
            }
            if (d.player == o && d.tag == Tag::LandForces) {
                a = Answer{};
                a.data = {x, int(UnitType::Infantry), 4};
                return true;
            }
            if (d.player == f && d.tag == Tag::MonumentAbility && d.value == kMonAskGreentf) return asked = true, a = picks1(3), true;
            return false;
        };
        TfResult r = tfRun(c);
        report("8 The Crown of Thorns", r.setUp && r.acted && r.refused.empty() && asked && logHas(r, "produces 1 hit against"),
               std::string(asked ? "asked" : "NOT asked") + (r.refused.empty() ? "" : ", REFUSED: " + r.refused[0]));
    }

    // ---- 9. Halo Cortex (board): placed in the space area of a system with a planet you control; PRODUCTION 3, CAPACITY 3, 1 ship free
    {
        Engine e;
        Setup s;
        s.players = 6;
        s.human = -1;
        s.seed = 8900;
        s.draft = 0;
        s.fixes = 46;
        s.modules = kTfMon;
        e.start(s);
        Rng rng(5);
        for (int steps = 0; e.waiting() && steps < 20000 && e.game().phase != Phase::Strategy; ++steps) e.answer(aiAnswer(e.game(), e.decision(), rng));
        Game& g = e.g();
        giveMon(g, f, "purpletf");
        const int home = g.players[f].homeSystem;
        int far = -1;
        for (size_t sy = 0; sy < g.systems.size() && far < 0; ++sy) {
            bool mine = false;
            for (int16_t y : g.systems[sy].planets) mine = mine || g.planets[size_t(y)].owner == f;
            if (!mine && !g.systems[sy].planets.empty() && !g.systems[sy].offBoard) far = int(sy);
        }
        const bool fits = monumentFitsSpace(g, f, home) && (far < 0 || !monumentFitsSpace(g, f, far)) && !monumentFitsPlanet(g, f, g.systems[size_t(home)].planets[0]);
        Force& sp = g.systems[size_t(home)].space[f];
        sp = Force();
        sp.add(UnitType::Cruiser, 2);
        const int prod0 = productionCapacity(g, f, home), cap0 = shipCapacity(g, f, home), use0 = fleetUseIn(g, f, home);
        sp.add(UnitType::Monument, 1);
        const int prod1 = productionCapacity(g, f, home), cap1 = shipCapacity(g, f, home), use1 = fleetUseIn(g, f, home);
        report("9 Halo Cortex", fits && prod1 == prod0 + 3 && cap1 == cap0 + 3 && use1 == use0 - 1,
               std::string(fits ? "placement right" : "placement WRONG") + ", production " + std::to_string(prod0) + " -> " + std::to_string(prod1) +
                   ", capacity " + std::to_string(cap0) + " -> " + std::to_string(cap1) + ", fleet use " + std::to_string(use0) + " -> " + std::to_string(use1));
        // ---- 10. the Avatar on the board (board checks): a ground force and a fighter on its planet; another king's monument isn't
        giveMon(g, o, "pinktf");
        const int ohp = g.systems[size_t(g.players[o].homeSystem)].planets[0];
        const int gf0 = groundForcesOn(g, o, ohp);
        g.planets[size_t(ohp)].units[o].add(UnitType::Monument, 1);
        const int gf1 = groundForcesOn(g, o, ohp);
        giveMon(g, 3, "orangetf");
        const int thp = g.systems[size_t(g.players[3].homeSystem)].planets[0];
        g.planets[size_t(thp)].units[3].add(UnitType::Monument, 1);
        report("10 Avatar of Mirrors is a ground force", gf1 == gf0 + 1 && sleepingWorldOn(g, o, ohp) && !sleepingWorldOn(g, 3, thp) && avatarMech(g, o) && !avatarMech(g, 3),
               "ground forces " + std::to_string(gf0) + " -> " + std::to_string(gf1));
    }

    // ---- 11. Dematerialize / Materialize
    {
        TfCase c;
        c.name = "dematerialize";
        c.modules = kTfMon;
        c.seed = 9000;
        c.act = 1000 + findActionCard("tfm-dematerialize");
        c.setup = [&](Game& g) {
            card(g, f, "tfm-dematerialize");
            giveMon(g, o, "pinktf");
            const int ohp = g.systems[size_t(g.players[o].homeSystem)].planets[0];
            g.planets[size_t(ohp)].units[o].add(UnitType::Monument, 1);
            return findActionCard("tfm-dematerialize") >= 0;
        };
        TfResult r = tfRun(c);
        report("11a Dematerialize", r.setUp && r.acted && r.refused.empty() && unitsOnBoard(r.end, o, UnitType::Monument) == 0 && logHas(r, "(Dematerialize)"),
               std::to_string(unitsOnBoard(r.end, o, UnitType::Monument)) + " of their monuments left on the board");
    }
    {
        TfCase c;
        c.name = "materialize";
        c.modules = kTfMon;
        c.seed = 9050;
        c.act = 1000 + findActionCard("tfm-materialize");
        c.setup = [&](Game& g) {
            card(g, f, "tfm-materialize");
            giveMon(g, f, "purpletf");
            return unitsOnBoard(g, f, UnitType::Monument) == 0;
        };
        TfResult r = tfRun(c);
        int sy = -1;
        const int s2 = monumentSystem(r.end, f, &sy);
        bool own = false;
        if (s2 >= 0)
            for (int16_t y : r.end.systems[size_t(s2)].planets) own = own || r.end.planets[size_t(y)].owner == f;
        report("11b Materialize", r.setUp && r.acted && r.refused.empty() && s2 >= 0 && sy < 0 && own,
               s2 >= 0 ? std::string("in the space area of ") + (own ? "a system with their planet" : "a system WITHOUT their planet") : "not placed");
    }

    std::printf("tfmon: %d cases, %d wrong\n", done, bad);
    return bad == 0 ? 1 : 0;
}

