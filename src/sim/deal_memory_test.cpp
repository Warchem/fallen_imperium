// (0.91.55, owner 2026-12-21: "It is easy for me to abuse the AI players by threatening or paying off players to get their
// ceasefires, even after they activate a system and I return it to them ... add memory of types of transactions")
// TI4_UITEST_ONLY=dealmemory:
//  1. the prices: a computer player's Ceasefire costs more each time the same player has had it lately, and the memory fades;
//     played against it, it isn't handed over again for a while (Warlords and Betrayers: never; Peacekeepers and Merchants:
//     only that round); Normal raises the price only, Easy remembers nothing; the A.I. level the middle numbers;
//  2. demands: each one paid makes the next dearer; after 3 lately (2 for a Warlord, 4 for a Peacekeeper) the bluff is
//     called; threats carried out weigh more, bluffs less; Normal never calls the bluff;
//  3. the trap: a bot that sold its Ceasefire keeps out of the holder's systems (Hard and up);
//  4. the lines: what the bot says when its memory decided;
//  5. a scripted abuser in a real game (Competitive): buys the bot's Ceasefire, hands it back, buys again, makes demands -
//     the engine counts every one, the price goes up, the demands stop working, the bot says why, never walks into the trap;
//  6. the same at Normal, where the bot does walk in: the abuser plays the Ceasefire and the bot remembers it.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/deal.h"
#include "engine/engine.h"
#include "engine/personality.h"
#include "engine/query.h"
#include "engine/rng.h"
#include "engine/state.h"

using namespace ti;

namespace {
int g_wrong = 0, g_cases = 0;
void report(const std::string& what, bool ok, const std::string& detail) {
    ++g_cases;
    if (!ok) ++g_wrong;
    std::printf("dealmemory: %s - %s: %s\n", what.c_str(), detail.c_str(), ok ? "OK" : "WRONG");
}
std::string f1(float v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", double(v));
    return b;
}

struct Spots {
    int s1 = -1, s2 = -1, p2 = -1;  // the big fleet's system, the lone planet's system and planet (both next to b's home)
};

// next to b's home: S1 an empty system for a big fleet of p's, S2 a system with a planet - p's lone infantry on it
Spots placeNear(Game& g, int p, int b) {
    Spots sp;
    const int home = g.players[size_t(b)].homeSystem;
    if (home < 0) return sp;
    for (int16_t a : g.systems[size_t(home)].adj) {
        const SystemState& ss = g.systems[size_t(a)];
        if (ss.home >= 0 || ss.isHyperlane() || int(a) == g.mecatol()) continue;
        bool taken = false;
        for (int q = 0; q < g.numPlayers; ++q) taken = taken || hasUnits(g, q, a);
        if (taken) continue;
        if (sp.s2 < 0 && !ss.planets.empty() && g.planets[size_t(ss.planets[0])].owner < 0) {
            sp.s2 = a;
            sp.p2 = ss.planets[0];
        } else if (sp.s1 < 0) {
            sp.s1 = a;
        }
    }
    if (sp.s1 >= 0) {
        Force& f = g.systems[size_t(sp.s1)].space[size_t(p)];
        f.add(UnitType::Dreadnought, 2);
        f.add(UnitType::Cruiser, 3);
        f.add(UnitType::Carrier, 1);
    }
    if (sp.p2 >= 0) {
        g.planets[size_t(sp.p2)].owner = int8_t(p);
        g.planets[size_t(sp.p2)].units[size_t(p)].add(UnitType::Infantry, 1);
    }
    return sp;
}

void setArch(Game& g, int b, Arch a) {
    Personality& pe = g.players[size_t(b)].pers;
    pe.arch = pe.now = int8_t(a);
    pe.quirk = int8_t(Quirk::Reckless);  // (not the Grudge Keeper)
}
void clearMemory(Game& g, int b) {
    Personality& pe = g.players[size_t(b)].pers;
    pe.cfSold.fill(0), pe.cfSoldRound.fill(0), pe.cfUsed.fill(0), pe.cfUsedRound.fill(0), pe.paid.fill(0), pe.paidRound.fill(0);
    pe.bluffs.fill(0), pe.carried.fill(0), pe.pendRound.fill(0), pe.notesSold.fill(0);
}
float netFor(const Game& g, int b, const Deal& d) {
    AiSeat seat(b);
    return aiDealNet(g, b, d);
}
bool holds(const Game& g, int p, int note) {
    const auto& h = g.players[size_t(p)].notes;
    return std::find(h.begin(), h.end(), int16_t(note)) != h.end();
}

// a 4-player game at Competitive (or `level`), seat 0 a person, run to round 2's action phase; S1 / S2 placed in round 1
Game startGame(int level, uint32_t seed, Spots& sp, int b) {
    Engine e;
    Setup s;
    s.players = 4;
    s.human = 0;
    s.seed = seed;
    s.draft = 0;
    s.aiLevel = level;
    e.start(s);
    Rng rng(3);
    bool placed = false;
    for (int steps = 0; e.waiting() && steps < 40000; ++steps) {
        const Game& g = e.game();
        if (!placed && g.phase == Phase::Strategy) {
            placed = true;
            sp = placeNear(e.g(), 0, b);
            setArch(e.g(), b, Arch::Opportunist);
        }
        if (g.round >= 2 && g.phase == Phase::Action) break;
        if (!e.answer(aiAnswer(g, e.decision(), rng))) break;
    }
    return e.game();
}

// ------------------------------------------------------------------ 1-4: the bot's sums on a fixed position
void unitChecks() {
    const int b = 1;
    Spots sp;
    const Game base = startGame(3, 5501, sp, b);
    report("setup", base.round == 2 && sp.s1 >= 0 && sp.s2 >= 0 && areNeighbours(base, 0, b),
           "round " + std::to_string(base.round) + ", fleet " + std::to_string(sp.s1) + ", planet " + std::to_string(sp.s2) +
               (areNeighbours(base, 0, b) ? ", neighbours" : ", NOT neighbours"));
    if (sp.s1 < 0 || sp.s2 < 0) return;
    const int R = base.round;
    const int16_t cf = makeNote(b, kNoteCeasefire);
    Deal buy;
    buy.from = 0, buy.to = b, buy.give.tg = 3, buy.get.note = cf;

    // ---- 1. Ceasefire prices
    Game g = base;
    clearMemory(g, b);
    const float n0 = netFor(g, b, buy);
    g.players[size_t(b)].pers.cfSold[0] = 1, g.players[size_t(b)].pers.cfSoldRound[0] = int8_t(R);
    const float n1 = netFor(g, b, buy);
    g.players[size_t(b)].pers.cfSold[0] = 2;
    const float n2 = netFor(g, b, buy);
    report("1a dearer each time they had it", n1 < n0 - 0.9f && n2 < n1 - 0.9f, "fresh " + f1(n0) + ", once " + f1(n1) + ", twice " + f1(n2));
    g.players[size_t(b)].pers.cfSoldRound[0] = int8_t(R - 2);  // two rounds ago (an Opportunist: 0.6 a round)
    const float nf = netFor(g, b, buy);
    report("1b the memory fades", nf > n2 + 0.9f && nf < n0, "twice, 2 rounds ago " + f1(nf));
    clearMemory(g, b);
    g.players[size_t(b)].pers.cfUsed[0] = 1, g.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R);
    report("1c used against it this round: not handed over", netFor(g, b, buy) < -500.f, f1(netFor(g, b, buy)));
    g.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R - 1);
    const float opp1 = netFor(g, b, buy);
    g.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R - 2);
    const float opp2 = netFor(g, b, buy);
    report("1d an Opportunist: not the next round either, then dearer", opp1 < -500.f && opp2 > -500.f && opp2 < n0 - 0.4f,
           "1 round ago " + f1(opp1) + ", 2 rounds ago " + f1(opp2));
    for (Arch a : {Arch::Warlord, Arch::Betrayer}) {
        setArch(g, b, a);
        g.players[size_t(b)].pers.cfUsedRound[0] = int8_t(std::max(1, R - 1));
        Game h = g;
        h.round = int8_t(R + 5);  // (much later)
        report(std::string("1e a ") + (a == Arch::Warlord ? "Warlord" : "Betrayer") + ": never again", netFor(h, b, buy) < -500.f, f1(netFor(h, b, buy)));
    }
    for (Arch a : {Arch::Peacekeeper, Arch::Merchant}) {
        setArch(g, b, a);
        g.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R);
        const float same = netFor(g, b, buy);
        g.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R - 1);
        const float next = netFor(g, b, buy);
        report(std::string("1f a ") + (a == Arch::Peacekeeper ? "Peacekeeper" : "Merchant") + ": only that round", same < -500.f && next > -500.f,
               "that round " + f1(same) + ", the next " + f1(next));
    }
    setArch(g, b, Arch::Opportunist);
    {  // Normal: dearer, never refused; Easy: nothing
        Game h = g;
        h.players[size_t(b)].aiLevel = 1;
        h.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R);
        const float nn = netFor(h, b, buy);
        clearMemory(h, b);
        const float nfresh = netFor(h, b, buy);
        report("1g Normal: dearer, not refused", nn > -500.f && nn < nfresh - 0.4f, "used this round " + f1(nn) + ", fresh " + f1(nfresh));
        h.players[size_t(b)].aiLevel = 0;
        const float ef = netFor(h, b, buy);
        h.players[size_t(b)].pers.cfUsed[0] = 1, h.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R);
        h.players[size_t(b)].pers.cfSold[0] = 3, h.players[size_t(b)].pers.cfSoldRound[0] = int8_t(R);
        report("1h Easy: no memory", std::abs(netFor(h, b, buy) - ef) < 0.01f, f1(ef) + " / " + f1(netFor(h, b, buy)));
    }
    {  // the A.I. level: no personality, the middle numbers (2 rounds)
        Game h = g;
        clearMemory(h, b);
        h.players[size_t(b)].aiLevel = int8_t(kAiLevelAI);
        h.players[size_t(b)].pers.arch = h.players[size_t(b)].pers.now = -1;
        h.players[size_t(b)].pers.cfUsed[0] = 1, h.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R - 1);
        const float a1 = netFor(h, b, buy);
        h.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R - 2);
        const float a2 = netFor(h, b, buy);
        report("1i the A.I. level: refused the next round, then dearer", a1 < -500.f && a2 > -500.f, f1(a1) + " / " + f1(a2));
    }

    // ---- 2. demands
    Deal dem;
    dem.from = 0, dem.to = b, dem.get.tg = 1, dem.threat = g.players[size_t(b)].homeSystem;
    clearMemory(g, b);
    const float t0 = netFor(g, b, dem);
    g.players[size_t(b)].pers.paid[0] = 1, g.players[size_t(b)].pers.paidRound[0] = int8_t(R);
    const float t1 = netFor(g, b, dem);
    g.players[size_t(b)].pers.paid[0] = 2;
    const float t2 = netFor(g, b, dem);
    g.players[size_t(b)].pers.paid[0] = 3;
    const float t3 = netFor(g, b, dem);
    report("2a each demand paid makes the next dearer; the 3rd lately: the bluff is called", t1 < t0 - 0.9f && t2 < t1 - 0.9f && t3 < -500.f,
           "fresh " + f1(t0) + ", 1 paid " + f1(t1) + ", 2 paid " + f1(t2) + ", 3 paid " + f1(t3));
    setArch(g, b, Arch::Warlord);
    g.players[size_t(b)].pers.paid[0] = 2;
    const float w2 = netFor(g, b, dem);
    setArch(g, b, Arch::Peacekeeper);
    g.players[size_t(b)].pers.paid[0] = 3;
    const float p3 = netFor(g, b, dem);
    report("2b a Warlord calls it after 2, a Peacekeeper not after 3", w2 < -500.f && p3 > -500.f, "Warlord " + f1(w2) + ", Peacekeeper " + f1(p3));
    setArch(g, b, Arch::Opportunist);
    clearMemory(g, b);
    g.players[size_t(b)].pers.bluffs[0] = 2;
    const float tb = netFor(g, b, dem);
    clearMemory(g, b);
    g.players[size_t(b)].pers.carried[0] = 2;
    const float tc = netFor(g, b, dem);
    report("2c bluffs weigh less, threats carried out more", tb < t0 - 0.05f && tc > t0 + 0.05f, "2 bluffs " + f1(tb) + ", fresh " + f1(t0) + ", 2 carried out " + f1(tc));
    {
        Game h = g;
        clearMemory(h, b);
        h.players[size_t(b)].aiLevel = 1;
        const float nfresh = netFor(h, b, dem);
        h.players[size_t(b)].pers.paid[0] = 5, h.players[size_t(b)].pers.paidRound[0] = int8_t(R);
        const float n5 = netFor(h, b, dem);
        report("2d Normal: dearer, the bluff never called", n5 > -500.f && n5 < nfresh - 0.9f, "fresh " + f1(nfresh) + ", 5 paid " + f1(n5));
    }

    // ---- 3. the trap: b's Ceasefire in seat 0's hand (a deal everyone saw) - b keeps out of seat 0's systems
    {
        Game h = g;
        clearMemory(h, b);
        for (Player& pl : h.players) pl.notes.erase(std::remove(pl.notes.begin(), pl.notes.end(), cf), pl.notes.end());
        h.players[size_t(b)].notes.push_back(cf);  // (its Ceasefire back in its own hand, as far as anyone knows)
        h.dealNotes.erase(std::remove_if(h.dealNotes.begin(), h.dealNotes.end(), [&](const std::pair<int16_t, int8_t>& x) { return x.first == cf; }),
                          h.dealNotes.end());
        {  // a strike force at b's home, a token to spare: the lone planet next door is worth taking
            const int home = h.players[size_t(b)].homeSystem;
            Force& f = h.systems[size_t(home)].space[size_t(b)];
            f.add(UnitType::Cruiser, 2);
            f.add(UnitType::Carrier, 1);
            f.add(UnitType::Infantry, 3);
            h.players[size_t(b)].tactic = std::max<int8_t>(h.players[size_t(b)].tactic, 3);
            h.systems[size_t(sp.s2)].tokens = uint16_t(h.systems[size_t(sp.s2)].tokens & ~(1u << b));
            h.systems[size_t(home)].tokens = uint16_t(h.systems[size_t(home)].tokens & ~(1u << b));
        }
        bool before = false, stopsBefore = false;
        {
            AiSeat seat(b);
            stopsBefore = aiCeasefireStops(h, b, sp.s2);
            for (int s : aiActivationRanking(h, b, 40)) before = before || s == sp.s2;
        }
        auto& bn = h.players[size_t(b)].notes;
        bn.erase(std::remove(bn.begin(), bn.end(), cf), bn.end());
        h.players[0].notes.push_back(cf);
        h.dealNotes.push_back({cf, int8_t(0)});
        bool after = false, stops = false, stopsFleet = false;
        {
            AiSeat seat(b);
            stops = aiCeasefireStops(h, b, sp.s2);
            stopsFleet = aiCeasefireStops(h, b, sp.s1);
            for (int s : aiActivationRanking(h, b, 40)) after = after || s == sp.s2;
        }
        report("3a holding its Ceasefire: the bot keeps out of your systems", !stopsBefore && stops && stopsFleet && before && !after,
               std::string(stopsBefore ? "STOPPED before, " : "") + (stops && stopsFleet ? "both systems stopped, " : "NOT stopped, ") + "your lone planet " +
                   (before ? "a target before" : "NOT a target before") + (after ? ", STILL a target" : ", not a target now"));
        Game n = h;
        n.players[size_t(b)].aiLevel = 1;
        bool st = false;
        {
            AiSeat seat(b);
            st = aiCeasefireStops(n, b, sp.s2);
        }
        report("3b Normal walks into it", !st, st ? "keeps out" : "doesn't look");
    }

    // ---- 4. the lines
    {
        Game h = g;
        clearMemory(h, b);
        const std::string none = dealMemoryLine(h, b, buy, 1);
        h.players[size_t(b)].pers.cfSold[0] = 2, h.players[size_t(b)].pers.cfSoldRound[0] = int8_t(R);
        const std::string sold = dealMemoryLine(h, b, buy, 1);
        h.players[size_t(b)].pers.cfUsed[0] = 1, h.players[size_t(b)].pers.cfUsedRound[0] = int8_t(R);
        const std::string used = dealMemoryLine(h, b, buy, 2);
        h.players[size_t(b)].pers.paid[0] = 3, h.players[size_t(b)].pers.paidRound[0] = int8_t(R);
        const std::string bluff = dealMemoryLine(h, b, dem, 1);
        report("4 the lines", none.empty() && sold.find("twice") != std::string::npos && !used.empty() && bluff.find("3 times") != std::string::npos,
               "\"" + sold + "\" / \"" + used + "\" / \"" + bluff + "\"");
    }
}

// ------------------------------------------------------------------ 5-6: a scripted abuser in a real game
struct AbuseResult {
    int buys = 0, prices[16] = {}, gaveBack = 0, demands = 0, demandsPaid = 0, demandsRefused = 0, refusedAfterPaying = 0;
    int trapWalks = 0, cfPlays = 0, lines = 0, rounds = 0, winner = -1;
    int answered = 0, undoable = 0;  // (0.91.63) the bot's answers to the person's offers, and how many could still be undone
    std::vector<std::string> said;
    std::string stopped;  // (an answer the game refused)
    Personality end;
};

// keep: hold on to the Ceasefire once bought (no demands, nothing handed back) - until the bot walks into it and gets it back
AbuseResult abuse(int level, uint32_t seed, bool keep) {
    const int b = 1;
    AbuseResult r;
    Engine e;
    Setup s;
    s.players = 4;
    s.human = 0;
    s.seed = seed;
    s.draft = 0;
    s.aiLevel = level;
    e.start(s);
    Rng rng(11);
    bool placed = false;
    int lastTurn = -1, scriptedTurn = -1, price = 2, offered = 0;  // offered: 1 buy, 2 give back, 3 demand
    int offerAt = -1;                                                // (0.91.63) the answer index of the last offer
    bool scripted = false;
    int holdDemands = 0;  // demands made since the last Ceasefire bought
    const int16_t cf = makeNote(b, kNoteCeasefire);
    for (int steps = 0; e.waiting() && steps < 150000; ++steps) {
        const Game& g = e.game();
        if (g.round > 6 || g.winner >= 0) break;
        const Decision& d = e.decision();
        if (!placed && g.phase == Phase::Strategy) {
            placed = true;
            placeNear(e.g(), 0, b);
            setArch(e.g(), b, Arch::Opportunist);
        }
        Answer a = aiAnswer(g, d, rng);
        const bool iHold = holds(g, 0, cf);
        if (d.player == 0 && d.tag == Tag::ActionChoice && g.turnCount != lastTurn && transactionAllowed(g, 0, b) && canOffer(g, 0, b) &&
            !(keep && iHold)) {
            for (const Option& o : d.options)
                if (o.id == 650 && o.enabled) {
                    lastTurn = g.turnCount;
                    e.g().players[0].tradeGoods = 12;  // (the abuser never runs short)
                    if (e.g().players[size_t(b)].tradeGoods < 2) e.g().players[size_t(b)].tradeGoods = 2;
                    a = Answer{};
                    a.picks = {650};
                }
        } else if (d.player == 0 && d.tag == Tag::Negotiate && lastTurn == g.turnCount && scriptedTurn != g.turnCount) {
            bool canB = false;
            for (const Option& o : d.options) canB = canB || (o.id == b && o.enabled);
            if (canB) {  // (otherwise the computer answers for seat 0 as usual)
                scriptedTurn = g.turnCount;
                scripted = true;
                a = Answer{};
                a.picks = {b};
            }
        } else if (d.player == 0 && d.tag == Tag::DealOffer && d.targetPlayer == b && scripted && offered == 0) {
            Deal dl;
            dl.from = 0, dl.to = b;
            if (!iHold && holds(g, b, cf)) {
                dl.give.tg = int8_t(std::min(price, 12)), dl.get.note = cf, offered = 1;
            } else if (iHold && holdDemands >= 2) {
                dl.give.note = cf, offered = 2;  // hand it back (to buy it again)
            } else {
                ++holdDemands;
                const std::vector<int> ts = threatSystems(g, 0, b);
                dl.get.tg = 1, dl.threat = ts.empty() ? g.players[size_t(b)].homeSystem : ts[0], offered = 3;
                ++r.demands;
            }
            a = Answer{};
            a.data = encodeDeal(dl);
            offerAt = e.answerCount();  // (0.91.63) the answer index of the offer
        } else if (d.player == 0 && d.tag == Tag::DealResponse && offered) {  // their counter: no
            a = Answer{};
            a.picks = {0};
        } else if (d.player == 0 && d.tag == Tag::PlayNote) {  // their Ceasefire: always played
            for (const Option& o : d.options)
                if (o.id == cf) {
                    a = Answer{};
                    a.picks = {cf};
                    ++r.cfPlays;
                }
        } else if (d.player == b && d.tag == Tag::Activate && !a.picks.empty() && iHold && a.picks[0] >= 0 && hasUnits(g, 0, a.picks[0])) {
            ++r.trapWalks;
        }
        const int paidBefore = g.players[size_t(b)].pers.paid[0];
        const bool heldBefore = iHold;
        std::string err;
        if (!e.answer(a, &err)) {
            r.stopped = "player " + std::to_string(d.player) + " tag " + std::to_string(int(d.tag)) + ": " + err;
            break;
        }
        for (const Event& ev : e.takeEvents())
            if (ev.kind == EventKind::Deal && (ev.card == kDealDeclined || ev.card == kDealCountered) && ev.player == b && !ev.label.empty()) {
                ++r.lines;
                if (r.said.size() < 4) r.said.push_back(ev.label);
            }
        const Game& g2 = e.game();
        if (offered && g2.phase != Phase::Action) offered = 0, scripted = false;
        // what came of the offer (once the answers are in: back at seat 0's own questions or someone else's turn)
        if (offered && (g2.activePlayer != 0 || (e.waiting() && e.decision().player == 0 && (e.decision().tag == Tag::ActionChoice ||
                                                                                                e.decision().tag == Tag::Negotiate)))) {
            if (e.waiting() && e.decision().player == 0) {  // (0.91.63) back at seat 0's own questions: can it undo past the answer?
                ++r.answered;
                if (offerAt >= 0 && e.answerCount() - e.undoDepth([](int q) { return q != 0; }) <= offerAt) {
                    ++r.undoable;
                    if (std::getenv("TI4_DMDEBUG"))
                        std::fprintf(stderr, "undoable after offer %d: round %d, last deal %s result %d\n", offered, int(g2.round),
                                     g2.deals.empty() ? "-" : g2.deals.back().text.c_str(), g2.deals.empty() ? -1 : int(g2.deals.back().result));
                }
            }
            if (offered == 1) {
                if (holds(g2, 0, cf) && !heldBefore) {
                    if (r.buys < 16) r.prices[r.buys] = price;
                    ++r.buys;
                    holdDemands = 0;
                } else {
                    ++price;  // refused: offer more next time
                }
            } else if (offered == 2) {
                if (!holds(g2, 0, cf)) ++r.gaveBack;
            } else if (offered == 3) {
                if (g2.players[size_t(b)].pers.paid[0] > paidBefore) ++r.demandsPaid;
                else {
                    ++r.demandsRefused;
                    if (r.demandsPaid > 0) ++r.refusedAfterPaying;
                }
            }
            offered = 0;
            scripted = false;
        }
    }
    r.rounds = e.game().round;
    r.winner = e.game().winner;
    r.end = e.game().players[size_t(b)].pers;
    if (r.stopped.empty() && r.rounds < 6 && e.game().winner < 0)
        r.stopped = e.waiting() ? "still waiting: player " + std::to_string(e.decision().player) + " tag " + std::to_string(int(e.decision().tag)) +
                                      " \"" + e.decision().prompt + "\""
                                : "the game stopped waiting (winner " + std::to_string(e.game().winner) + ")";
    return r;
}

void gameChecks() {
    {
        const AbuseResult r = abuse(3, 7707, false);
        std::string ps;
        for (int i = 0; i < std::min(r.buys, 16); ++i) ps += (i ? "," : "") + std::to_string(r.prices[i]);
        const bool rising = r.buys >= 2 && r.prices[std::min(r.buys, 16) - 1] > r.prices[0];
        report("5 the scripted game runs to round 6 (or someone wins)", r.stopped.empty() && (r.rounds >= 6 || r.winner >= 0),
               "round " + std::to_string(r.rounds) + (r.winner >= 0 ? ", won by seat " + std::to_string(r.winner) : "") +
                   (r.stopped.empty() ? "" : ", stopped at " + r.stopped));
        report("5a Competitive: the engine counts the Ceasefires bought", r.buys >= 2 && r.end.cfSold[0] == r.buys,
               std::to_string(r.buys) + " bought (counted " + std::to_string(r.end.cfSold[0]) + "), " + std::to_string(r.gaveBack) + " handed back, by round " +
                   std::to_string(r.rounds));
        report("5b the price went up", rising, "paid " + ps);
        report("5c demands: paid, then refused", r.demandsPaid >= 1 && r.refusedAfterPaying >= 1 && r.end.paid[0] == r.demandsPaid,
               std::to_string(r.demands) + " made, " + std::to_string(r.demandsPaid) + " paid (counted " + std::to_string(r.end.paid[0]) + "), " +
                   std::to_string(r.demandsRefused) + " refused");
        report("5d a refused demand is watched: carried out or a bluff",
               r.demandsRefused == 0 || r.end.bluffs[0] + r.end.carried[0] + (r.end.pendRound[0] > 0 ? 1 : 0) >= 1,
               std::to_string(r.end.bluffs[0]) + " bluff(s), " + std::to_string(r.end.carried[0]) + " carried out" + (r.end.pendRound[0] > 0 ? ", 1 watched" : ""));
        std::string said;
        for (const std::string& l : r.said) said += (said.empty() ? "\"" : " / \"") + l + "\"";
        report("5e the bot says why", r.lines >= 1, std::to_string(r.lines) + " line(s): " + said);
        report("5f no move into the holder's systems", r.trapWalks == 0, std::to_string(r.trapWalks) + " walk(s) in, " + std::to_string(r.cfPlays) + " Ceasefire(s) played");
        report("5g (0.91.63) a bot's answer to the person's offer can't be undone", r.answered >= 2 && r.undoable == 0,
               std::to_string(r.undoable) + " of " + std::to_string(r.answered) + " answers could be undone");
    }
    {
        const AbuseResult r = abuse(1, 7707, true);
        if (!r.stopped.empty()) report("6 the scripted game", false, "stopped at " + r.stopped);
        std::string ps;
        for (int i = 0; i < std::min(r.buys, 16); ++i) ps += (i ? "," : "") + std::to_string(r.prices[i]);
        report("6 Normal: it walks in, the Ceasefire is played, it remembers", r.cfPlays >= 1 && r.end.cfUsed[0] == r.cfPlays,
               std::to_string(r.trapWalks) + " walk(s) in, " + std::to_string(r.cfPlays) + " Ceasefire(s) played, remembered " + std::to_string(r.end.cfUsed[0]) +
                   ", " + std::to_string(r.buys) + " bought (paid " + ps + ")");
    }
}
}  // namespace

int dealMemoryTest(const std::string&) {
    unitChecks();
    gameChecks();
    std::printf("dealmemory: %d cases, %d wrong\n", g_cases, g_wrong);
    return g_wrong;
}
