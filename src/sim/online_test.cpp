// (0.91.19) Online play, tested without people: the computer answers every person's questions.
//   --online-test [games]                     in one program: a host and two friends over this computer's own network - the
//                                             wrong code and the wrong version refused, garbage refused, whole games played,
//                                             a friend dropping out and coming back, every game the same at the end
//   --online-host friends [port] [seed]       hosts a game for that many friends (prints the address, port and PIN)
//   --online-join address port pin [name]     joins one (Windows and Linux builds together: the cross-play test)
// Each prints the game's fingerprint and answer count at the end; every computer's must match.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "ai/ai.h"
#include "app/app.h"
#include "ui/hits.h"
#include "engine/deal.h"
#include "engine/engine.h"
#include "game/session.h"
#include "net/net.h"
#include "net/online.h"

namespace ti {

namespace {
uint32_t nowMs() {
    using namespace std::chrono;
    return uint32_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// A person's question answered by the computer (as the simulator answers a "human" seat), with the same fallbacks the
// session gives a computer player.
void answerForPerson(GameSession& s, Rng& rng) {
    if (!s.humanToAnswer()) return;
    const Decision& d = s.engine().decision();
    Answer a = aiAnswer(s.game(), d, rng);
    std::string err;
    if (s.submit(a, &err, nowMs())) return;
    Answer f;
    if (d.kind == DecisionKind::Pick) {
        for (const Option& o : d.options)
            if (o.enabled && int(f.picks.size()) < std::max(1, d.minPick)) f.picks.push_back(o.id);
    } else if (d.kind == DecisionKind::Produce) {
        f.data.assign(kUnitTypes + 1, 0);
        f.data[kUnitTypes] = -1;
    } else if (d.kind == DecisionKind::Tokens) {
        const Player& p = s.game().players[size_t(d.player)];
        f.data = {p.tactic + d.newTokens, p.fleet, p.strategy};
    }
    s.submit(f, &err, nowMs());
}

void quiet(GameSession& s, const std::string& path) {
    s.setSavePath(path);
    s.setSpeed(3);  // instant: nothing waits on a screen
    s.setCardPause(2);
    s.setBotWait(-1);
}

struct Friend {
    std::unique_ptr<online::Client> link;
    std::unique_ptr<GameSession> s;
    Rng rng{7};
    bool linked = false;
    void join(int port, int pin, const std::string& name, const std::string& dir, uint32_t seed) {
        link.reset(new online::Client());
        s.reset(new GameSession());
        quiet(*s, dir + "/online-" + name + ".ti4");
        rng.reseed(seed);
        linked = false;
        std::string err;
        link->connect("127.0.0.1", port, pin, name, TI4_VERSION, &err);
    }
    void step(bool answer) {
        if (!link) return;
        if (!linked) {
            link->poll(nowMs());
            if (link->seat() >= 0) {
                s->setOnline(nullptr, link.get(), link->seat());
                linked = true;
            }
            return;
        }
        s->step(nowMs(), false);
        if (answer) answerForPerson(*s, rng);
    }
};

int check(int& bad, bool ok, const char* what, const std::string& detail = "") {
    std::printf("online: %s%s%s: %s\n", what, detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
    if (!ok) ++bad;
    return ok;
}
}  // namespace

// (0.91.27, owner 2026-12-14: "Deals between people") the host (seat 1) and Ana (seat 2) negotiate over the network: the host's
// offer goes to Ana's computer and waits for her - she accepts (the trade happens on every computer); a second offer the host takes
// back while she thinks; then Ana's offer to the host, which she takes back. Everyone's game stays the same.
void dealsBetweenPeople(int& bad) {
    const std::string dir = ".";
    const int port = net::kDefaultPort + 70;
    online::Host host;
    std::string err;
    if (!check(bad, host.open(port, TI4_VERSION, &err), "deals: the host listens", err)) return;
    Setup s;
    s.players = 4;
    s.seed = 5151;
    s.modules = 1;
    s.human = 0;
    s.humans = 1 << 1;
    host.setSeats({1}, {"Seat 2"}, 0, "Seat 1");
    Friend ana;
    ana.join(port, host.pin(), "Ana", dir, 31);
    for (int k = 0; k < 2000 && !host.allSeated(); ++k) {
        host.poll(nowMs());
        ana.link->poll(nowMs());
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (!check(bad, host.allSeated(), "deals: Ana joins")) return;
    GameSession hs;
    quiet(hs, dir + "/online-host.ti4");
    hs.startNew(s);
    hs.setOnline(&host, nullptr, 0);
    host.setGameSource([&hs] { return hs.engine().saveText(); });
    host.start();
    Rng hr(5), ar(6);
    // stages: 0 the host looks for a turn to negotiate, 1 picks Ana, 2 offers, 3 Ana accepts; 4-6 again, 7 the host takes it back;
    // 8 Ana looks for her turn, 9 picks the host, 10 offers, 11 she takes it back; 12 done (play on a little)
    int stage = 0, after = -1, waitedAt = -1;
    bool accepted = false, hostBack = false, anaBack = false, tgMoved = false;
    int hostTg0 = -1, anaTg0 = -1;
    auto pickId = [](GameSession& gs, int id) {
        Answer a;
        a.picks = {id};
        std::string e;
        return gs.submit(a, &e, nowMs());
    };
    auto has = [](const Decision& d, int id) {
        for (const Option& o : d.options)
            if (o.id == id && o.enabled) return true;
        return false;
    };
    auto offer = [&](GameSession& gs, int from, int to) {  // a trade good if there is one, else their own Ceasefire
        Deal d;
        d.from = from;
        d.to = to;
        const Player& p = gs.game().players[size_t(from)];
        if (gs.engine().decision().dealFlags & kDealComponents) {
            if (p.tradeGoods > 0) d.give.tg = 1;
            else d.give.note = makeNote(from, kNoteCeasefire);
        } else {  // (not neighbours: promises only) "I won't attack you this round"
            Promise pr;
            pr.kind = PromiseKind::NoAttack;
            pr.by = int8_t(from);
            pr.to = int8_t(to);
            pr.rounds = 1;
            d.promises.push_back(pr);
        }
        Answer a;
        a.data = encodeDeal(d);
        std::string e;
        if (gs.submit(a, &e, nowMs())) return true;
        std::printf("online: deals: (the offer %d -> %d was refused: %s - cancelled)\n", from, to, e.c_str());
        a.data.clear();  // cancelled
        gs.submit(a, &e, nowMs());
        return false;
    };
    const uint32_t t0 = nowMs();
    while (int32_t(nowMs() - t0) < 240000 && !hs.engine().finished()) {
        hs.step(nowMs(), false);
        ana.step(false);
        if (!ana.s || !ana.linked) continue;
        GameSession& as = *ana.s;
        // the host's questions
        if (hs.humanToAnswer()) {
            const Decision& d = hs.engine().decision();
            const bool hostTurn = (stage == 0 || stage == 4) && d.tag == Tag::ActionChoice && hs.game().round >= 2 && has(d, 650);
            if (hostTurn) {
                pickId(hs, 650);
                ++stage;
            } else if ((stage == 1 || stage == 5) && d.tag == Tag::Negotiate) {
                if (has(d, 1)) pickId(hs, 1), ++stage;
                else pickId(hs, -1), stage = stage == 1 ? 0 : 4;  // (not now: a later turn)
            } else if ((stage == 2 || stage == 6) && d.tag == Tag::DealOffer) {
                if (stage == 2) hostTg0 = hs.game().players[0].tradeGoods, anaTg0 = hs.game().players[1].tradeGoods;
                stage = offer(hs, 0, 1) ? stage + 1 : stage - 2;
            } else if (stage == 11 && d.tag == Tag::DealResponse && d.targetPlayer == 1) {
                // Ana's offer waits for the host: Ana takes it back (once her computer has the question too)
                if (as.engine().answerCount() == hs.engine().answerCount() && as.canTakeBack()) {
                    as.takeBack();
                    stage = 12;
                    after = hs.engine().answerCount();
                }
            } else if (stage == 12 && d.tag == Tag::DealResponse && d.targetPlayer == 1 && hs.engine().answerCount() == after) {
                // (waiting for her take-back to arrive)
            } else
                answerForPerson(hs, hr);
        }
        // Ana's questions
        if (as.humanToAnswer()) {
            const Decision& d = as.engine().decision();
            if (stage == 3 && d.tag == Tag::DealResponse && d.targetPlayer == 0) {
                if (pickId(as, 1)) {
                    accepted = true;
                    stage = 4;
                }
            } else if (stage == 7 && d.tag == Tag::DealResponse && d.targetPlayer == 0) {
                // she thinks; the host takes the offer back
                if (waitedAt != as.engine().answerCount()) waitedAt = as.engine().answerCount();
                if (hs.canTakeBack() && hs.engine().answerCount() == as.engine().answerCount()) {
                    hs.takeBack();
                    hostBack = true;
                    stage = 8;
                }
            } else if (stage == 8 && d.tag == Tag::DealResponse && d.targetPlayer == 0 && as.engine().answerCount() == waitedAt) {
                // (the host's take-back on its way)
            } else if (stage == 8 && d.tag == Tag::ActionChoice && as.game().round >= 2 && has(d, 650)) {
                pickId(as, 650);
                stage = 9;
            } else if (stage == 9 && d.tag == Tag::Negotiate) {
                if (has(d, 0)) pickId(as, 0), stage = 10;
                else pickId(as, -1), stage = 8;
            } else if (stage == 10 && d.tag == Tag::DealOffer) {
                stage = offer(as, 1, 0) ? 11 : 8;
            } else
                answerForPerson(as, ar);
        }
        if (stage == 4 && !tgMoved && hostTg0 >= 0) {
            // the trade on both computers (a trade good, or the Ceasefire)
            const Player& hp = hs.game().players[0];
            const Player& ap = hs.game().players[1];
            bool promised = false;
            for (const Promise& pr : hs.game().promises) promised |= pr.kind == PromiseKind::NoAttack && pr.by == 0 && pr.to == 1;
            tgMoved = (hostTg0 > 0 && hp.tradeGoods <= hostTg0 - 1 && ap.tradeGoods >= anaTg0 + 1) ||
                      std::find(ap.notes.begin(), ap.notes.end(), int16_t(makeNote(0, kNoteCeasefire))) != ap.notes.end() || promised;
        }
        if (stage == 12 && hs.engine().answerCount() > after + 40) {
            for (int k = 0; k < 400 && as.engine().answerCount() != hs.engine().answerCount(); ++k) {
                hs.step(nowMs(), false);
                ana.step(false);
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            anaBack = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    auto logged = [](const Game& g, const char* what) {
        for (const std::string& l : g.log)
            if (l.find(what) != std::string::npos) return true;
        return false;
    };
    auto recorded = [](const Game& g, int result, int from) {
        for (const DealRecord& r : g.deals)
            if (r.result == result && r.from == from) return true;
        return false;
    };
    for (const Promise& pr : hs.game().promises) tgMoved |= pr.kind == PromiseKind::NoAttack && pr.by == 0 && pr.to == 1;
    {
        const Player& ap = hs.game().players[1];
        tgMoved |= std::find(ap.notes.begin(), ap.notes.end(), int16_t(makeNote(0, kNoteCeasefire))) != ap.notes.end();
    }
    check(bad, accepted && tgMoved && recorded(hs.game(), 1, 0), "deals: the host's offer waited for Ana, she accepted, the trade happened",
          "stage " + std::to_string(stage));
    check(bad, hostBack && logged(hs.game(), "takes back the offer to") && recorded(hs.game(), 4, 0),
          "deals: the host took back an offer Ana was thinking about");
    check(bad, anaBack && recorded(hs.game(), 4, 1), "deals: Ana took back her offer to the host (through the host)");
    const bool same = ana.s && hs.fingerprint() == ana.s->fingerprint() && hs.engine().saveText() == ana.s->engine().saveText();
    check(bad, same, "deals: the same game on both computers",
          std::to_string(hs.engine().answerCount()) + " / " + std::to_string(ana.s ? ana.s->engine().answerCount() : -1) + " answers, " +
              std::to_string(ana.s ? ana.s->resyncCount() : -1) + " resyncs");
    host.close();
    if (ana.link) ana.link->close();
    std::remove((dir + "/online-host.ti4").c_str());
    std::remove((dir + "/online-Ana.ti4").c_str());
}

// (0.91.29, the plan's "Another night: Continue online game brings the same group back to where they stopped") a game of the
// host, Ana and Ben stops after 300 answers (everyone gone); another night the host loads its save and hosts it with a new code:
// Ana joins with her name, Ben as "Benjamin" (named differently: the seat nobody came for); colours can't be changed; the game
// goes on from the same answer on every computer and stays the same to 200 answers later.
void continueAnotherNight(int& bad) {
    const std::string dir = ".";
    const std::string save = dir + "/online-continue.ti4";
    Setup s;
    s.players = 5;
    s.seed = 6262;
    s.modules = 1;
    s.human = 0;
    s.humans = (1 << 1) | (1 << 3);
    int stopAt = -1;
    uint64_t fpStop = 0;
    {  // the first night
        online::Host host;
        std::string err;
        if (!check(bad, host.open(net::kDefaultPort + 80, TI4_VERSION, &err), "continue: the first night's host listens", err)) return;
        host.setSeats({1, 3}, {"Seat 2", "Seat 4"}, 0, "Seat 1");
        Friend ana, ben;
        ana.join(net::kDefaultPort + 80, host.pin(), "Ana", dir, 41);
        ben.join(net::kDefaultPort + 80, host.pin(), "Ben", dir, 42);
        for (int k = 0; k < 2000 && !host.allSeated(); ++k) {
            host.poll(nowMs());
            ana.step(false);
            ben.step(false);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        if (!check(bad, host.allSeated(), "continue: the first night, Ana and Ben join")) return;
        GameSession hs;
        quiet(hs, save);
        hs.startNew(s);
        hs.setOnline(&host, nullptr, 0);
        host.setGameSource([&hs] { return hs.engine().saveText(); });
        host.start();
        Rng hr(9);
        const uint32_t t0 = nowMs();
        while (hs.engine().answerCount() < 300 && int32_t(nowMs() - t0) < 120000) {
            hs.step(nowMs(), false);
            if (hs.humanToAnswer()) answerForPerson(hs, hr);
            ana.step(true);
            ben.step(true);
            std::this_thread::sleep_for(std::chrono::microseconds(300));
        }
        hs.save();
        stopAt = hs.engine().answerCount();
        fpStop = hs.fingerprint();
        host.close();
    }
    // another night
    online::Host host;
    std::string err;
    if (!check(bad, host.open(net::kDefaultPort + 81, TI4_VERSION, &err), "continue: another night's host listens", err)) return;
    GameSession hs;
    quiet(hs, save);
    std::string lerr;
    const bool loaded = hs.loadSaved(&lerr);
    check(bad, loaded && hs.engine().answerCount() == stopAt, "continue: the host's save loads where it stopped",
          std::to_string(hs.engine().answerCount()) + " / " + std::to_string(stopAt) + " answers " + lerr);
    host.setSeats({1, 3}, {"Seat 2", "Seat 4"}, 0, "Seat 1");
    std::vector<int> cols;
    for (const Player& pl : hs.game().players) cols.push_back(pl.color);
    host.setColors(cols);
    host.continueWith({{1, "Ana"}, {3, "Ben"}});
    Friend ben, ana;  // (Ben first, with another name: told the names this game was played with; then as Ben)
    ben.join(net::kDefaultPort + 81, host.pin(), "Benjamin", dir, 52);
    for (int k = 0; k < 300 && ben.link->phase() != online::Client::Phase::Refused && ben.link->phase() != online::Client::Phase::Lost && !ben.linked; ++k) {
        host.poll(nowMs());
        ben.step(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    const std::string why = ben.link->reason();
    check(bad, !ben.linked && why.find("Ana or Ben") != std::string::npos, "continue: a name that didn't play is told the names", why);
    ben.join(net::kDefaultPort + 81, host.pin(), "Ben", dir, 52);
    for (int k = 0; k < 300 && !ben.linked; ++k) {
        host.poll(nowMs());
        ben.step(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    ana.join(net::kDefaultPort + 81, host.pin(), "Ana", dir, 51);
    for (int k = 0; k < 2000 && !(host.allSeated() && ana.link->seat() >= 0); ++k) {  // (macOS: her answer comes a moment later)
        host.poll(nowMs());
        ana.step(false);
        ben.step(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(bad, ana.link && ana.link->seat() == 1 && ben.link && ben.link->seat() == 3, "continue: Ana and Ben get their own seats by name",
          std::to_string(ana.link ? ana.link->seat() + 1 : 0) + " / " + std::to_string(ben.link ? ben.link->seat() + 1 : 0));
    ana.link->pickColor((cols[1] + 1) % 8);  // (refused: the game's colours)
    for (int k = 0; k < 60; ++k) {
        host.poll(nowMs());
        ana.step(false);
        ben.step(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(bad, host.colors() == cols && ana.link->coloursFixed(), "continue: the colours stay the game's");
    hs.setOnline(&host, nullptr, 0);
    hs.loadSaved(&lerr);
    host.setGameSource([&hs] { return hs.engine().saveText(); });
    host.start();
    bool gotIt = false;
    Rng hr(19);
    const uint32_t t0 = nowMs();
    while (hs.engine().answerCount() < stopAt + 200 && !hs.engine().finished() && int32_t(nowMs() - t0) < 120000) {
        hs.step(nowMs(), false);
        if (hs.humanToAnswer()) answerForPerson(hs, hr);
        ana.step(true);
        ben.step(true);
        if (!gotIt && ana.s->engine().answerCount() >= stopAt && ben.s->engine().answerCount() >= stopAt) {
            gotIt = ana.s->engine().answerCount() == stopAt && ben.s->engine().answerCount() == stopAt && ana.s->fingerprint() == fpStop;
            if (!gotIt && ana.s->engine().answerCount() > stopAt) gotIt = true;  // (already played on: checked below)
        }
        std::this_thread::sleep_for(std::chrono::microseconds(300));
    }
    for (int k = 0; k < 400 && (ana.s->engine().answerCount() != hs.engine().answerCount() || ben.s->engine().answerCount() != hs.engine().answerCount()); ++k) {
        hs.step(nowMs(), false);
        ana.step(false);
        ben.step(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(bad, gotIt, "continue: both friends get the game where it stopped");
    const bool same = hs.fingerprint() == ana.s->fingerprint() && hs.fingerprint() == ben.s->fingerprint() &&
                      hs.engine().saveText() == ana.s->engine().saveText();
    check(bad, same && hs.engine().answerCount() >= stopAt + 200, "continue: it goes on, the same game on every computer",
          std::to_string(stopAt) + " -> " + std::to_string(hs.engine().answerCount()) + " answers, resyncs " +
              std::to_string(ana.s->resyncCount() + ben.s->resyncCount()));
    host.close();
    std::remove(save.c_str());
    std::remove((dir + "/online-Ana.ti4").c_str());
    std::remove((dir + "/online-Ben.ti4").c_str());
    std::remove((dir + "/online-Benjamin.ti4").c_str());  // (the refused try)
}

int routerTest();                              // (sim/router_test.cpp)
std::shared_ptr<void> pretendRouter(int base);  // (sim/router_test.cpp)

int runOnlineTest(int games) {
    if (!net::init()) {
        std::printf("online: no network on this computer\n");
        return 1;
    }
    int bad = 0;
    const std::string dir = ".";
    for (int gi = 0; gi < games; ++gi) {
        const int port = net::kDefaultPort + 40 + gi;
        online::Host host;
        std::string err;
        if (!check(bad, host.open(port, TI4_VERSION, &err), "the host listens", err)) continue;
        Setup s;
        s.players = 4 + gi % 3;
        s.seed = 4242u + uint32_t(gi) * 977u;
        s.modules = gi % 3 == 2 ? 128 : (gi % 2 ? 1 | 4 : 1);
        s.human = 0;
        s.humans = (1 << 1) | (1 << 2);
        host.setSeats({1, 2}, {"Seat 2", "Seat 3"}, 0, "Seat 1");

        // the wrong code, the wrong version, garbage: refused, the host goes on
        if (gi == 0) {
            online::Client wrongPin, wrongVer;
            wrongPin.connect("127.0.0.1", port, (host.pin() + 1) % 1000000, "Mallory", TI4_VERSION, &err);
            wrongVer.connect("127.0.0.1", port, host.pin(), "Old", "0.0.1", &err);
            std::unique_ptr<net::Conn> junk = net::Conn::connect("127.0.0.1", port, &err);
            bool junkSent = false;
            for (int k = 0; k < 400; ++k) {
                host.poll(nowMs());
                wrongPin.poll(nowMs());
                wrongVer.poll(nowMs());
                std::vector<net::Message> m;
                if (junk) {
                    junk->poll(m);
                    if (junk->open() && !junkSent) junk->sendRawForTest("GET / HTTP/1.1\r\nHost: x\r\n\r\n"), junkSent = true;
                }
                if (wrongPin.phase() == online::Client::Phase::Refused && wrongVer.phase() == online::Client::Phase::Refused && junk &&
                    junk->closed())
                    break;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            check(bad, wrongPin.phase() == online::Client::Phase::Refused && wrongPin.reason().find("code is wrong") != std::string::npos,
                  "a wrong code is refused", wrongPin.reason());
            check(bad, wrongVer.phase() == online::Client::Phase::Refused && wrongVer.reason().find("version") != std::string::npos,
                  "another version is refused", wrongVer.reason());
            check(bad, junk && junk->closed(), "garbage closes that connection");
            check(bad, !host.seatTaken(1) && !host.seatTaken(2), "nobody got a seat by it");
        }

        Friend f1, f2;
        f1.join(port, host.pin(), "Ana", dir, 11 + gi);
        f2.join(port, host.pin(), "Ben", dir, 22 + gi);
        for (int k = 0; k < 2000 && !host.allSeated(); ++k) {
            host.poll(nowMs());
            f1.link->poll(nowMs());
            f2.link->poll(nowMs());
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        if (!check(bad, host.allSeated(), "two friends join", host.seatName(1) + ", " + host.seatName(2))) continue;

        GameSession hs;
        quiet(hs, dir + "/online-host.ti4");
        Rng hostRng(99 + gi);
        hs.startNew(s);
        hs.setOnline(&host, nullptr, 0);
        host.setGameSource([&hs] { return hs.engine().saveText(); });
        host.start();

        const int cap = 2600;  // (enough for most of a game; the AI answering a person's seat can circle, so it stops there)
        bool dropped = false, back = false, tampered = false;
        int idle = 0;
        // (0.91.27) while Ben is away the host's computer plays his seat (Competitive); he comes back after it has answered a
        // few of his questions, and answers his own again
        int heldAsked = -1, heldQuestions = 0, ownAfter = 0, lastOwn = -1;
        const uint32_t t0 = nowMs();
        while (int32_t(nowMs() - t0) < 600000) {
            hs.step(nowMs(), false);
            const bool more = hs.engine().answerCount() < cap;
            if (more) answerForPerson(hs, hostRng);
            f1.step(more);
            f2.step(more);
            if (gi == 0 && !tampered && f1.s && f1.s->engine().answerCount() > 400 && !f1.s->catchingUp()) {
                // Ana's game made different on purpose (as a bug or a meddler would): the next answer's fingerprint shows it,
                // and the host's whole game replaces hers
                f1.s->engine().g().players[0].tradeGoods = int8_t(f1.s->engine().g().players[0].tradeGoods + 5);
                tampered = true;
            }
            if (!dropped && hs.engine().answerCount() > 700) {  // Ben's computer goes away...
                f2.link->close();
                f2.link.reset();
                f2.s.reset();
                dropped = true;
            } else if (dropped && !back && hs.engine().answerCount() > 700) {
                if (hs.engine().waiting() && hs.engine().decision().player == 2 && hs.onlineHeld(2) && hs.engine().answerCount() != heldAsked) {
                    heldAsked = hs.engine().answerCount();
                    ++heldQuestions;
                }
                if (heldQuestions >= 6 && !host.connected(2)) {  // ...and comes back, gets his seat and the game again
                    f2.join(port, host.pin(), "Ben", dir, 222 + gi);
                    back = true;
                }
            }
            if (back && host.connected(2) && hs.waitingForRemote() == 2 && hs.engine().answerCount() != lastOwn) {
                lastOwn = hs.engine().answerCount();
                ++ownAfter;  // (his question waits for him again)
            }
            const int n = hs.engine().answerCount();
            const bool done = hs.engine().finished() || n >= cap;
            const bool caught = f1.s && f2.s && f1.s->engine().answerCount() == n && f2.s->engine().answerCount() == n;
            if (done && caught) {
                if (++idle > 50) break;
            } else
                idle = 0;
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
        const int n = hs.engine().answerCount();
        const uint64_t fh = hs.fingerprint(), f1h = f1.s ? f1.s->fingerprint() : 0, f2h = f2.s ? f2.s->fingerprint() : 0;
        char buf[200];
        std::snprintf(buf, sizeof buf, "game %d (%d players, modules %d): %d answers%s, %s; resyncs %d / %d", gi + 1, s.players, s.modules, n,
                      hs.engine().finished() ? ", finished" : "", back ? "Ben dropped out and came back" : "nobody dropped out",
                      f1.s ? f1.s->resyncCount() : -1, f2.s ? f2.s->resyncCount() : -1);
        check(bad, n > 700 && f1.s && f2.s && f1.s->engine().answerCount() == n && f2.s->engine().answerCount() == n, "everyone at the same answer", buf);
        check(bad, fh == f1h && fh == f2h && fh != 0, "every computer's game is the same (fingerprints)");
        check(bad, f1.s && f2.s && hs.engine().saveText() == f1.s->engine().saveText() && hs.engine().saveText() == f2.s->engine().saveText(),
              "the same saved game on every computer");
        check(bad, heldQuestions >= 6, "the computer played Ben's seat while he was away", std::to_string(heldQuestions) + " of his questions");
        check(bad, ownAfter >= 1, "back, Ben answers his own questions again", std::to_string(ownAfter) + " waited for him");
        auto noted = [](const GameSession& gs, const char* what) {
            for (const std::string& l : gs.onlineNotes())
                if (l.find(what) != std::string::npos) return true;
            return false;
        };
        check(bad, noted(hs, "Ben (") && noted(hs, "a Competitive computer player plays for them") && noted(hs, "is back and plays their seat"),
              "the host's screen says so (dropped out / back)");
        check(bad, f1.s && noted(*f1.s, "a Competitive computer player plays for them") && noted(*f1.s, "is back and plays their seat"),
              "and Ana's screen too");
        if (gi == 0)
            check(bad, f1.s && f1.s->resyncCount() == 1, "Ana's game, changed on purpose, was put right by the host's",
                  std::to_string(f1.s ? f1.s->resyncCount() : -1) + " time(s)");
        else
            check(bad, f1.s && f1.s->resyncCount() == 0, "Ana's game never came out different");
        host.close();
        f1.link->close();
        if (f2.link) f2.link->close();
        std::remove((dir + "/online-host.ti4").c_str());
        std::remove((dir + "/online-Ana.ti4").c_str());
        std::remove((dir + "/online-Ben.ti4").c_str());
    }
    dealsBetweenPeople(bad);  // (0.91.27)
    continueAnotherNight(bad);  // (0.91.29)
    bad += routerTest();  // (0.91.31: the router - a pretend one - opens the way over the internet)
    std::printf("online: %d wrong\n", bad);
    return bad == 0 ? 0 : 1;
}

int runOnlineHost(int friends, int port, uint32_t seed) {
    if (!net::init()) return 1;
    online::Host host;
    std::string err;
    if (!host.open(port, TI4_VERSION, &err)) {
        std::printf("online-host: %s\n", err.c_str());
        return 1;
    }
    std::vector<int> seats;
    std::vector<std::string> labels;
    Setup s;
    s.players = std::max(3, friends + 2);
    s.seed = seed;
    s.modules = 1 | 4;
    s.human = 0;
    for (int i = 1; i <= friends; ++i) {
        seats.push_back(i);
        labels.push_back("Seat " + std::to_string(i + 1));
        s.humans |= 1 << i;
    }
    host.setSeats(seats, labels, 0, "Seat 1");
    std::printf("online-host: version %s, port %d, PIN %d\n", TI4_VERSION, host.port(), host.pin());
    for (const std::string& a : net::localAddresses()) std::printf("online-host: address %s  code %s\n", a.c_str(), online::spaced(online::makeCode(a, host.port(), host.pin())).c_str());
    std::fflush(stdout);
    const uint32_t t0 = nowMs();
    while (!host.allSeated()) {
        host.poll(nowMs());
        for (const std::string& n : host.takeNotices()) std::printf("online-host: %s\n", n.c_str());
        if (int32_t(nowMs() - t0) > 120000) {
            std::printf("online-host: nobody came\n");
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    GameSession hs;
    quiet(hs, "online-host.ti4");
    Rng rng(seed ^ 77u);
    hs.startNew(s);
    hs.setOnline(&host, nullptr, 0);
    host.setGameSource([&hs] { return hs.engine().saveText(); });
    host.start();
    const int cap = 2600;
    while (!hs.engine().finished() && hs.engine().answerCount() < cap && int32_t(nowMs() - t0) < 900000) {
        hs.step(nowMs(), false);
        answerForPerson(hs, rng);
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    for (int k = 0; k < 400; ++k) {  // (a moment for the last answers to go out)
        hs.step(nowMs(), false);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::printf("online-host: %d answers%s, fingerprint %016llx\n", hs.engine().answerCount(), hs.engine().finished() ? " (finished)" : "",
                (unsigned long long)hs.fingerprint());
    host.close();
    std::remove("online-host.ti4");
    return 0;
}

int runOnlineJoin(const std::string& address, int port, int pin, const std::string& name) {
    if (!net::init()) return 1;
    online::Client link;
    std::string err;
    if (!link.connect(address, port, pin, name, TI4_VERSION, &err)) {
        std::printf("online-join: %s\n", err.c_str());
        return 1;
    }
    GameSession s;
    quiet(s, "online-join.ti4");
    Rng rng(uint32_t(pin) ^ 1234u);
    bool linked = false, started = false;
    int lastCount = -1;
    uint32_t still = nowMs();
    const uint32_t t0 = nowMs();
    while (int32_t(nowMs() - t0) < 900000) {
        if (!linked) {
            link.poll(nowMs());
            if (link.phase() == online::Client::Phase::Refused || link.phase() == online::Client::Phase::Lost) {
                std::printf("online-join: %s\n", link.reason().c_str());
                return 1;
            }
            if (link.seat() >= 0) {
                std::printf("online-join: joined as seat %d\n", link.seat() + 1);
                s.setOnline(nullptr, &link, link.seat());
                linked = true;
            }
        } else {
            s.step(nowMs(), false);
            answerForPerson(s, rng);
            if (s.engine().started()) started = true;
            if (link.phase() == online::Client::Phase::Lost) break;  // (the host closed the game: it is over)
        }
        if (s.engine().answerCount() != lastCount) lastCount = s.engine().answerCount(), still = nowMs();
        if (started && int32_t(nowMs() - still) > 20000) break;
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    std::printf("online-join: %d answers%s, fingerprint %016llx, games replaced by the host's %d\n", s.engine().answerCount(),
                s.engine().finished() ? " (finished)" : "", (unsigned long long)s.fingerprint(), s.resyncCount());
    link.close();
    std::remove("online-join.ti4");
    return 0;
}

}  // namespace ti

// (0.91.19) TI4_UITEST_ONLY=onlineui: the online screens, driven like a person would - Online game (the menu, the name keyboard,
// How it works), Join a game (a code typed, a wrong one refused), Host a game (New Game in online mode, the lobby with its
// code), a friend joining the lobby over this computer's network, the game starting, then the host's and the friend's game
// screens side by side: "Waiting for ..." on each, a quick message both ways, the host's game menu, the same game on both, and
// the friend's screen when the host leaves. Pictures in the test folder (online_*.ppm).
#include "core/input.h"
#include "core/settings.h"
#include "gfx/canvas.h"
#include "gfx/drawlist.h"
#include "gfx/image_cache.h"
#include "platform/platform.h"
#include "ui/pcolors.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
GameSession* sessionOfGameScene(Scene* s);
std::unique_ptr<Scene> makeJoinScene();
const online::DraftState* draftOfHostLobby(Scene* s, int* hostSeat);  // (0.91.35, scene_online.cpp)
int seatOfJoinScene(Scene* s);
int joinSceneTest(Scene* s, int what);  // scene_online.cpp (0.91.43)

namespace {
void savePpmO(const Canvas& c, const std::string& path) {
    imgcache::nextFrame();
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

// (0.91.27) TI4_UITEST_ONLY=heldsims: the computer plays people's seats for whole games, as the host's computer does for a dropped
// friend - with the questions only people get (they're "human" in the game) and at Competitive. Every game must finish, with no
// answer refused (an answer refused twice would stall a real game) and no endless circling. TI4_HELDGAMES=n games (6).
int heldSeatSims(const std::string& outDir) {
    using namespace ti;
    (void)outDir;
    const char* ng = std::getenv("TI4_HELDGAMES");
    const int games = ng ? std::max(1, std::atoi(ng)) : 6;
    int bad = 0, refused = 0, fallbacks = 0;
    for (int gi = 0; gi < games; ++gi) {
        Engine e;
        Setup s;
        s.players = 3 + gi % 6;
        s.seed = 7300u + uint32_t(gi) * 131u;
        s.modules = gi % 3 == 0 ? 1 : gi % 3 == 1 ? (1 | 4) : 128;
        s.human = 0;
        s.humans = (1 << 1) | (s.players > 4 ? (1 << 3) : 0);
        s.aiLevel = gi % 2 ? 2 : 1;
        e.start(s);
        for (int q = 0; q < kMaxPlayers; ++q) aiSetSeatLevel(q, q < s.players && s.isHuman(q) ? kAiLevelCompetitive : -1);
        Rng rng(500 + uint32_t(gi));
        int steps = 0;
        const int cap = 12000;
        for (; e.waiting() && steps < cap; ++steps) {
            const Decision d = e.decision();
            Answer a = aiAnswer(e.game(), d, rng);
            static const bool heldDebug = std::getenv("TI4_HELDDEBUG") != nullptr;  // (test only: the last answers of a game that runs on)
            if (heldDebug && steps >= cap - 60)
                std::printf("heldsims debug: step %d round %d seat %d tag %d \"%.60s\" pick %d\n", steps, int(e.game().round), d.player, int(d.tag),
                            d.prompt.c_str(), a.picks.empty() ? -99 : a.picks[0]);
            std::string err;
            if (e.answer(a, &err)) {
                e.takeEvents();
                continue;
            }
            ++refused;
            if (s.isHuman(d.player))
                std::printf("heldsims: game %d, seat %d (a person's), refused \"%.80s\" (tag %d): %s\n", gi + 1, d.player + 1, d.prompt.c_str(),
                            int(d.tag), err.c_str());
            Answer f;  // (the session's own fallback)
            if (d.kind == DecisionKind::Pick) {
                for (const Option& o : d.options)
                    if (o.enabled && int(f.picks.size()) < std::max(1, d.minPick)) f.picks.push_back(o.id);
            } else if (d.kind == DecisionKind::Produce) {
                f.data.assign(kUnitTypes + 1, 0);
                f.data[kUnitTypes] = -1;
            } else if (d.kind == DecisionKind::Tokens) {
                const Player& p = e.game().players[size_t(d.player)];
                f.data = {p.tactic + d.newTokens, p.fleet, p.strategy};
            }
            ++fallbacks;
            if (!e.answer(f, &err)) {
                std::printf("heldsims: game %d STALLS at \"%.80s\": %s\n", gi + 1, d.prompt.c_str(), err.c_str());
                break;
            }
            e.takeEvents();
        }
        const bool fin = e.finished();
        if (!fin) ++bad;
        std::printf("heldsims: game %d (%d players, modules %d, people's seats played by the computer): %d answers, round %d, %s\n", gi + 1,
                    s.players, s.modules, e.answerCount(), e.game().round, fin ? "finished: OK" : "NOT finished: WRONG");
    }
    for (int q = 0; q < kMaxPlayers; ++q) aiSetSeatLevel(q, -1);
    if (refused) ++bad;
    std::printf("heldsims: %d answers refused (%d fallbacks)\nheldsims: %d wrong\n", refused, fallbacks, bad);
    return bad == 0 ? 0 : 1;
}

int onlineUiTest(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto report = [&](const char* what, bool ok, const std::string& detail = "") {
        std::printf("onlineui: %s%s%s: %s\n", what, detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    if (!net::init()) {
        std::printf("onlineui: no network on this computer\n");
        return 1;
    }
    const int port = 27440, pin = 246810;
    std::shared_ptr<void> router = pretendRouter(27950);  // (0.91.31: the lobby's internet code - a pretend router opens the port)
    std::remove((outDir + "/online-host.ti4").c_str());  // (0.91.29: a run before left its game - the menu would offer it)
    std::remove((outDir + "/online-host.people").c_str());
#ifdef _WIN32
    _putenv_s("TI4_ONLINE_PIN", std::to_string(pin).c_str());
    _putenv_s("TI4_ONLINE_PORT", std::to_string(port).c_str());
#else
    setenv("TI4_ONLINE_PIN", std::to_string(pin).c_str(), 1);
    setenv("TI4_ONLINE_PORT", std::to_string(port).c_str(), 1);
#endif
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 3);
    settings.setInt("card_pause", 2);
    settings.setInt("players", 4);
    settings.setInt("galaxy_draft", 0);
    settings.setInt("galaxy_mode", 0);
    settings.set("online_name", "Ana");
    App app(*plat, settings);
    GameSession::savePath() = outDir + "/savegame.ti4";
    Input in;
    Canvas c(640, 480, 1.f);
    // a screen drawn as the app shows it (the game screen draws on the app's own canvas: copied here)
    auto drawO = [&](Scene& sc, Canvas& cv, uint32_t t) {
        app.testFrame();
        app.testMapFrame();
        sc.draw(app, cv, t);
        if (app.testShowsSized() && &app.sizedCanvas() != &cv && app.sizedCanvas().pw() == cv.pw() && app.sizedCanvas().ph() == cv.ph())
            cv.pxCopy(app.sizedCanvas(), 0, 0);
        if (app.mapRecorded() && app.mapList().w == cv.pw() && app.mapList().h == cv.ph()) {
            Canvas out(cv.fullWidth(), cv.height(), cv.scale(), cv.pw(), cv.ph());
            dl::composite(out, app.mapList(), cv);
            cv.pxCopy(out, 0, 0);
        }
    };
    // one frame of whatever screen is on top (a button pressed in it, digits typed), then that screen (or the one it opened) drawn
    auto frame = [&](Btn b = Btn::None, const char* typed = nullptr) {
        const uint32_t t = nowMs();
        Scene* s = app.top();
        if (!s) return;
        in.beginFrame();
        in.update(t);
        if (b != Btn::None) in.handle(b, true, t);
        if (typed)
            for (const char* p = typed; *p; ++p) in.type(*p);
        s->update(app, in, t);
        if (Scene* now = app.top()) drawO(*now, c, t);
        if (b != Btn::None) {
            in.beginFrame();
            in.handle(b, false, t + 1);
        }
    };
    auto frames = [&](int n) {
        for (int i = 0; i < n; ++i) frame();
    };
    auto shot = [&](const char* name) { savePpmO(c, outDir + "/" + name + ".ppm"); };

    // ---- Online game: the menu, your name on the keyboard
    app.push(makeOnlineScene());
    frames(3);
    shot("online_menu");
    frame(Btn::Down), frame(Btn::Down), frame(Btn::A);  // Your name
    for (int i = 0; i < 3; ++i) frame(Btn::B);           // "Ana" deleted
    frame(Btn::Down), frame(Btn::Right), frame(Btn::Right), frame(Btn::A);  // M (the second row's third key)
    frame(Btn::Right), frame(Btn::Right), frame(Btn::A);                    // o
    frames(2);
    shot("online_name");
    frame(Btn::Start);
    report("the name typed on the keyboard is kept", settings.get("online_name") == "Mo", settings.get("online_name"));
    frame(Btn::Down), frame(Btn::A);  // How it works
    frames(2);
    shot("online_help");
    frame(Btn::B);
    // ---- Join a game: digits typed, a short code refused
    frame(Btn::Up), frame(Btn::Up), frame(Btn::A);
    frames(2);
    shot("online_join");
    frame(Btn::None, "12345");
    frames(2);
    shot("online_join_code");
    frame(Btn::Start);  // the keyboard closes; Join is chosen
    frame(Btn::A);
    frames(2);
    shot("online_join_refused");
    frame(Btn::B);
    // ---- Host a game: New Game in online mode, then the lobby
    frame(Btn::Up), frame(Btn::A);
    frames(3);
    shot("online_newgame");
    frame(Btn::Start);  // Invite friends
    frames(5);
    shot("online_lobby_waiting");
    // ---- (0.91.23, owner: "the host determined player color rather than the actual players") the friend's own Join screen (a
    // second screen on this computer): in the lobby, Right picks their next colour - a computer seat's, which swaps with them.
    // Then they leave and come back (below) - the host keeps their pick.
    std::vector<int> before;
    int benSeat = -1;
    {
        std::unique_ptr<online::Client> look(new online::Client());
        std::string e;
        look->connect("127.0.0.1", port, pin, "Ben", TI4_VERSION, &e);
        for (int i = 0; i < 400 && (look->phase() != online::Client::Phase::Lobby || look->colors().empty()); ++i) {
            look->poll(nowMs());
            frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        before = look->colors();
        benSeat = look->seat();
        look.reset();  // (gone again: "Ben" keeps the seat)
        frames(10);
    }
    report("the lobby tells the friend every seat's colour", benSeat >= 0 && benSeat < int(before.size()) && before.size() == 4,
           std::to_string(before.size()) + " colours");
    {
        settings.set("online_name", "Ben");
        std::string code = online::makeCode("127.0.0.1", port, pin);
        code.erase(std::remove(code.begin(), code.end(), '-'), code.end());
        settings.set("online_code", code);
        std::unique_ptr<Scene> join = makeJoinScene();
        Canvas jc(640, 480, 1.f);
        Input jin;
        auto joinFrame = [&](Btn b = Btn::None) {
            const uint32_t t = nowMs();
            jin.beginFrame();
            jin.update(t);
            if (b != Btn::None) jin.handle(b, true, t);
            join->update(app, jin, t);
            drawO(*join, jc, t);
            if (b != Btn::None) {
                jin.beginFrame();
                jin.handle(b, false, t + 1);
            }
        };
        auto both = [&](int n) {
            for (int i = 0; i < n; ++i) {
                frame();
                joinFrame();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        };
        joinFrame();
        joinFrame(Btn::A);  // Join (the code and the name are there already)
        both(80);
        savePpmO(jc, outDir + "/online_join_lobby.ppm");
        // (0.91.43, owner 2026-12-19 with two videos: "The controls on the menu are super sensitive") the mouse moving on Ready and on
        // the arrows - as a hand on a mouse does - presses nothing: Ready, the faction and the colour stay as they are
        {
            const int r0 = joinSceneTest(join.get(), 1), f0 = joinSceneTest(join.get(), 2), c0 = joinSceneTest(join.get(), 3);
            for (int k = 0; k < 12; ++k) {
                hits::clear();
                joinFrame();
                hits::hover(320.f + float(k % 3), 162.f + float(k % 2));  // Ready
                hits::hover(247.f, 111.f + float(k % 2));                 // the faction's left arrow
                hits::hover(247.f, 133.f + float(k % 2));                 // the colour's left arrow
            }
            both(30);
            const int r1 = joinSceneTest(join.get(), 1), f1 = joinSceneTest(join.get(), 2), c1 = joinSceneTest(join.get(), 3);
            report("the friend's lobby: pointing at Ready and the arrows presses nothing (the owner's videos)", r0 == r1 && f0 == f1 && c0 == c1,
                   "Ready " + std::to_string(r0) + ">" + std::to_string(r1) + ", faction " + std::to_string(f0) + ">" + std::to_string(f1) +
                       ", colour " + std::to_string(c0) + ">" + std::to_string(c1));
        }
        joinFrame(Btn::Down);  // (0.91.31: the colour row - the faction's is first)
        joinFrame(Btn::Right);
        both(60);
        // (0.91.31, owner 2026-12-14: "Friends picking their own faction in the lobby") back up to the faction: Right twice from
        // Random - the second faction in the list that no person plays; then Ready
        joinFrame(Btn::Up);
        joinFrame(Btn::Right);
        both(30);
        joinFrame(Btn::Right);
        both(60);
        savePpmO(jc, outDir + "/online_join_lobby_picked.ppm");
        shot("online_lobby_picked");
        // (0.91.43, owner 2026-12-19: "the faction menu and color menu does not appear for the player joining the game") A on the
        // faction row opens a window of every faction the host offers; Right, A takes the next one that is free
        {
            const int f0 = joinSceneTest(join.get(), 2);
            joinFrame(Btn::A);
            joinFrame();
            savePpmO(jc, outDir + "/online_join_faction_window.ppm");
            const bool opened = joinSceneTest(join.get(), 0) == 0;
            for (int k = 0; k < 12 && joinSceneTest(join.get(), 0) == 0; ++k) {
                joinFrame(Btn::Right);
                joinFrame(Btn::A);
                both(15);
            }
            both(30);
            const int f1 = joinSceneTest(join.get(), 2);
            report("the friend's lobby: A on the faction row opens a window of every faction; A in it takes one",
                   opened && joinSceneTest(join.get(), 0) < 0 && f1 >= 0 && f1 != f0,
                   std::string(opened ? "opened" : "NOT opened") + ", faction " + std::to_string(f0) + " > " + std::to_string(f1));
        }
        // ...and the colour row's window: a click on a colour in it takes it (pointing alone only highlights)
        {
            joinFrame(Btn::Down);
            const int c0 = joinSceneTest(join.get(), 3);
            joinFrame(Btn::A);
            joinFrame();
            savePpmO(jc, outDir + "/online_join_colour_window.ppm");
            const bool opened = joinSceneTest(join.get(), 0) == 1;
            hits::clear();
            joinFrame();
            for (int k = 0; k < 24; ++k) hits::hover(32.f + float(k % 6) * 96.f + 48.f, 46.f + float(k / 6) * 56.f + 28.f);  // (pointing: nothing taken)
            both(10);
            const bool stillOpen = joinSceneTest(join.get(), 0) == 1 && joinSceneTest(join.get(), 3) == c0;
            for (int k = 0; k < 24 && joinSceneTest(join.get(), 0) == 1; ++k) {
                if (k == c0) continue;
                hits::clear();
                joinFrame();
                const Btn b = hits::press(32.f + float(k % 6) * 96.f + 48.f, 46.f + float(k / 6) * 56.f + 28.f);  // a click: select + A
                joinFrame(b);
                both(15);
            }
            both(30);
            const int c1 = joinSceneTest(join.get(), 3);
            report("the friend's lobby: A on the colour row opens a window of every colour; pointing only highlights, a click takes one",
                   opened && stillOpen && joinSceneTest(join.get(), 0) < 0 && c1 >= 0 && c1 != c0,
                   std::string(opened ? "opened" : "NOT opened") + (stillOpen ? "" : ", pointing took one") + ", colour " + std::to_string(c0) +
                       " > " + std::to_string(c1));
            // (back to the colour picked before, for the checks after: the computer seat that had the new one takes it back)
            joinFrame(Btn::A);
            for (int k = 0; k < 6 && joinSceneTest(join.get(), 0) == 1; ++k) {
                hits::clear();
                joinFrame();
                joinFrame(hits::press(32.f + float(c0 % 6) * 96.f + 48.f, 46.f + float(c0 / 6) * 56.f + 28.f));
                both(15);
            }
            both(30);
            report("...and the window takes the old colour back", joinSceneTest(join.get(), 3) == c0, std::to_string(joinSceneTest(join.get(), 3)));
        }
        joinFrame(Btn::Start);  // Ready (0.91.43: START, or A on the Ready row)
        both(40);
        savePpmO(jc, outDir + "/online_join_ready.ppm");
        shot("online_lobby_friend_ready");
        joinFrame(Btn::B);  // leave (the host keeps the seat, its colour and faction; Ready goes)
        both(20);
        settings.set("online_name", "Mo");
    }
    // a friend joins
    std::unique_ptr<online::Client> link(new online::Client());
    std::string err;
    link->connect("127.0.0.1", port, pin, "Ben", TI4_VERSION, &err);
    for (int i = 0; i < 400 && link->phase() != online::Client::Phase::Lobby; ++i) {
        link->poll(nowMs());
        frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    report("the friend is in the host's lobby", link->phase() == online::Client::Phase::Lobby, err);
    for (int i = 0; i < 40; ++i) {
        link->poll(nowMs());
        frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    shot("online_lobby_choosing");
    // (0.91.31) the faction Ben picked on his Join screen is still his; a computer's fixed faction swaps; the host's can't be taken;
    // then he says Ready and the host can start
    int pickedFaction = -2;
    {
        const std::vector<online::FactionChoice>& opts = link->factionOptions();
        const std::vector<online::FactionChoice>& fac = link->factions();
        const int me = link->seat();
        pickedFaction = me >= 0 && me < int(fac.size()) ? fac[size_t(me)].faction : -2;
        report("the friend is offered factions, and his pick stayed his", opts.size() > 20 && pickedFaction >= 0,
               std::to_string(opts.size()) + " offered, his: " + (pickedFaction >= 0 ? online::factionChoiceName(fac[size_t(me)]) : "none"));
        int hostSeat = -1;
        for (size_t i = 0; i < fac.size(); ++i)
            if (int(i) != me && link->personAt(int(i))) hostSeat = int(i);
        const std::vector<online::FactionChoice> was = fac;
        if (hostSeat >= 0 && was[size_t(hostSeat)].faction >= 0) {
            link->pickFaction(was[size_t(hostSeat)]);
            for (int i = 0; i < 40; ++i) {
                link->poll(nowMs());
                frame();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            report("the host's faction can't be picked", link->factions() == was);
        }
        report("the host can't start before Ben is ready", sessionOfGameScene(app.top()) == nullptr);
        frame(Btn::A);
        frames(3);
        report("...not even with A", sessionOfGameScene(app.top()) == nullptr);
        link->setReady(true);
        for (int i = 0; i < 40; ++i) {
            link->poll(nowMs());
            frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        report("Ben is ready", link->readyAt(me));
    }
    shot("online_lobby_ready");
    bool named = false;
    for (const std::string& l : link->lobbyLines()) named |= l.find("Ben") != std::string::npos;
    report("the lobby the friend sees names them", named);
    // (0.91.23) the pick on the Join screen: the next colour (a computer's), the computer took the friend's old one; another
    // person's colour (the host's) can't be picked
    if (benSeat >= 0 && benSeat < int(before.size()) && link->colors().size() == before.size()) {
        const std::vector<int> after = link->colors();
        const int was = before[size_t(benSeat)], now = after[size_t(benSeat)];
        int swapped = -1;
        for (size_t i = 0; i < before.size(); ++i)
            if (int(i) != benSeat && before[i] == now) swapped = int(i);
        report("the friend's pick is their colour", now != was && now == (was + 1) % pcolours::kCount,
               std::to_string(was) + " -> " + std::to_string(now));
        report("the computer seat with that colour took the friend's old one", swapped >= 0 && after[size_t(swapped)] == was,
               "seat " + std::to_string(swapped + 1));
        int hostSeatColour = -1;
        for (size_t i = 0; i < after.size(); ++i)
            if (int(i) != benSeat && int(i) != swapped) hostSeatColour = after[i] == before[i] ? hostSeatColour : -2;
        report("nobody else's colour changed", hostSeatColour != -2);
        // the host's colour: refused (seat 0's here, the host's)
        int hostSeat = -1;
        for (size_t i = 0; i < after.size(); ++i)
            if (int(i) != benSeat && link->personAt(int(i))) hostSeat = int(i);
        if (hostSeat >= 0) {
            link->pickColor(after[size_t(hostSeat)]);
            for (int i = 0; i < 40; ++i) {
                link->poll(nowMs());
                frame();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        report("the host's colour can't be picked", hostSeat >= 0 && link->colors() == after);
        before = after;  // (what the game starts with)
    } else
        report("the friend's pick is their colour", false, "no colours");
    frame(Btn::A);  // the game starts
    GameSession* hs = sessionOfGameScene(app.top());
    report("the host's game screen opens", hs != nullptr);
    if (!hs) return bad;
    std::string text;
    for (int i = 0; i < 400 && !link->takeGame(text); ++i) {
        frame();  // (the host's screen goes on: its game goes out)
        link->poll(nowMs());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    report("the friend gets the game", !text.empty());
    if (text.empty()) return bad;
    std::unique_ptr<GameSession> fsOwned(new GameSession());
    fsOwned->setSavePath(outDir + "/online-join.ti4");
    const int fseat = link->seat();
    fsOwned->ownOnline(nullptr, std::move(link), fseat);
    report("the friend's game loads", fsOwned->loadText(text, &err), err);
    {
        bool same = before.size() == size_t(hs->engine().game().players.size());
        for (size_t i = 0; same && i < before.size(); ++i)
            same = hs->engine().game().players[i].color == before[i] && fsOwned->engine().game().players[i].color == before[i];
        report("the game starts with the lobby's colours (both screens)", same);
        const int me = fsOwned->onlineSeat();
        report("...and Ben's faction (both screens)",
               pickedFaction >= 0 && hs->engine().game().players[size_t(me)].faction == pickedFaction &&
                   fsOwned->engine().game().players[size_t(me)].faction == pickedFaction,
               ti::factionShortName(hs->engine().game().players[size_t(me)].faction));
    }
    GameSession* fs = fsOwned.get();
    std::unique_ptr<Scene> fscene = makeGameScene(std::move(fsOwned));
    Canvas fc(640, 480, 1.f);
    Input fin;
    auto friendFrame = [&](Btn b = Btn::None) {
        const uint32_t t = nowMs();
        fin.beginFrame();
        fin.update(t);
        if (b != Btn::None) fin.handle(b, true, t);
        fscene->update(app, fin, t);
        drawO(*fscene, fc, t);
        if (b != Btn::None) {
            fin.beginFrame();
            fin.handle(b, false, t + 1);
        }
    };
    // ---- the game, both screens: each person's questions answered by the computer, the first ones late (the other screen
    // says whom it waits for), a quick message each way, the host's game menu
    Rng rh(11), rf(12);
    uint32_t hostLateUntil = 0, friendLateUntil = 0;
    bool hostWaitShot = false, friendWaitShot = false, chatSent = false, chatShot = false, menuShot = false, friendChatShot = false;
    int hostLate = 0, friendLate = 0;
    // (0.91.27, deals between people) once the messages are done: the host offers Ben a deal; his screen shows it, the host's says
    // he is considering it, and the host takes it back (START, as on the screen)
    int dealStage = 0, dealFrames = 0;
    uint32_t dealSince = 0;
    bool offerShots = false, tookBack = false;
    const int ben = fs->onlineSeat(), mo = hs->onlineSeat();
    auto submitPick = [](GameSession& gs, int id) {
        Answer a;
        a.picks = {id};
        std::string e;
        return gs.submit(a, &e, nowMs());
    };
    auto enabled = [](const Decision& d, int id) {
        for (const Option& o : d.options)
            if (o.id == id && o.enabled) return true;
        return false;
    };
    for (int guard = 0; guard < 60000 && (hs->engine().answerCount() < 420 || (dealStage > 0 && dealStage < 4)) && !hs->over(); ++guard) {
        frame();
        friendFrame();
        const uint32_t t = nowMs();
        if (menuShot && dealStage < 4 && hs->humanToAnswer()) {
            const Decision& d = hs->engine().decision();
            if (dealStage == 0 && d.tag == Tag::ActionChoice && enabled(d, 650)) {
                if (submitPick(*hs, 650)) dealStage = 1;
                continue;
            }
            if (dealStage == 1 && d.tag == Tag::Negotiate) {
                if (enabled(d, ben)) dealStage = submitPick(*hs, ben) ? 2 : 1;
                else submitPick(*hs, -1), dealStage = 0;
                continue;
            }
            if (dealStage == 2 && d.tag == Tag::DealOffer) {
                Deal o;
                o.from = mo;
                o.to = ben;
                if ((d.dealFlags & kDealComponents) && hs->game().players[size_t(mo)].tradeGoods > 0) o.give.tg = 1;
                else {
                    Promise pr;
                    pr.kind = PromiseKind::NoAttack;
                    pr.by = int8_t(mo);
                    pr.to = int8_t(ben);
                    pr.rounds = 1;
                    o.promises.push_back(pr);
                }
                Answer a;
                a.data = encodeDeal(o);
                std::string e;
                if (hs->submit(a, &e, nowMs())) dealStage = 3;
                else {
                    a.data.clear();
                    hs->submit(a, &e, nowMs());
                    dealStage = 0;
                }
                continue;
            }
        }
        if (dealStage == 3) {  // Ben thinks it over (his question, unanswered); the host takes the offer back
            const ti::Engine& e = fs->engine();
            if (e.waiting() && e.decision().tag == Tag::DealResponse && e.decision().targetPlayer == mo && hs->canTakeBack()) {
                if (++dealFrames == 1) dealSince = nowMs();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                if (!offerShots && int32_t(nowMs() - dealSince) > 1300) {  // (the marker shows once the wait has lasted a moment)
                    savePpmO(fc, outDir + "/online_friend_offer.ppm");
                    shot("online_host_offer_waiting");
                    offerShots = true;
                    continue;
                }
                if (offerShots) {
                    frame(Btn::Start);  // Take the offer back
                    dealStage = 4;
                }
                continue;
            }
        }
        if (dealStage == 4 && !tookBack) {
            for (const std::string& l : hs->game().log) tookBack |= l.find("takes back the offer to") != std::string::npos;
            if (tookBack) {
                for (int i = 0; i < 30; ++i) {
                    frame();
                    friendFrame();
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                savePpmO(fc, outDir + "/online_friend_offer_gone.ppm");
            }
        }
        if (hs->humanToAnswer()) {
            if (hostLate < 1) {  // the first question: the host takes a moment (the friend's screen: "Waiting for Mo")
                if (!hostLateUntil) hostLateUntil = t + 1600;
                if (!friendWaitShot && int32_t(t - hostLateUntil) > -300) {
                    savePpmO(fc, outDir + "/online_friend_waiting.ppm");
                    friendWaitShot = true;
                }
                if (int32_t(t - hostLateUntil) < 0) continue;
                ++hostLate;
            }
            answerForPerson(*hs, rh);
        }
        if (fs->humanToAnswer() && !(dealStage == 3 && fs->engine().decision().tag == Tag::DealResponse && fs->engine().decision().targetPlayer == mo)) {
            if (friendLate < 1) {  // the friend's first question: the host's screen says "Waiting for Ben"
                if (!friendLateUntil) friendLateUntil = t + 1600;
                if (!hostWaitShot && int32_t(t - friendLateUntil) > -300) {
                    shot("online_host_waiting");
                    hostWaitShot = true;
                }
                if (int32_t(t - friendLateUntil) < 0) continue;
                ++friendLate;
            }
            answerForPerson(*fs, rf);
        }
        const int n = hs->engine().answerCount();
        if (!chatSent && n >= 60) {
            fs->sendChat("Good luck, have fun!");
            chatSent = true;
            for (int i = 0; i < 20; ++i) {
                frame();
                friendFrame();
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            shot("online_host_message");
            chatShot = true;
        }
        if (!menuShot && n >= 120 && !hs->humanToAnswer()) {
            frame(Btn::Menu);
            frames(2);
            shot("online_host_menu");
            frame(Btn::Down), frame(Btn::A);  // Chat
            frames(2);
            shot("online_host_chat");
            // (0.91.35, owner: typed chat "a feature and not an option for multiplayer play") Type a message: a real keyboard types
            // straight in; Enter (START) sends
            frame(Btn::A);
            frame(Btn::None, "gl hf, everyone!");
            frames(2);
            shot("online_host_chat_typing");
            frame(Btn::Start);
            menuShot = true;
            for (int i = 0; i < 20; ++i) {
                frame();
                friendFrame();
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            savePpmO(fc, outDir + "/online_friend_message.ppm");
            friendChatShot = true;
        }
    }
    report("the host's screen said whom it waited for", hostWaitShot);
    report("the friend's screen said whom it waited for", friendWaitShot);
    report("a quick message each way", chatShot && friendChatShot);
    {
        auto has = [](const std::vector<std::string>& log, const std::string& line) {
            return std::find(log.begin(), log.end(), line) != log.end();
        };
        report("the typed message reached Ben, the quick one the host (the chat's history)",
               has(fs->chatLog(), "Mo: gl hf, everyone!") && has(hs->chatLog(), "You: gl hf, everyone!") &&
                   has(hs->chatLog(), "Ben: Good luck, have fun!"),
               std::to_string(fs->chatLog().size()) + " / " + std::to_string(hs->chatLog().size()) + " lines");
    }
    report("the host's offer waited on Ben's screen, and START took it back", offerShots && tookBack,
           "stage " + std::to_string(dealStage));
    bool heard = false;
    for (const std::string& l : fs->onlineNotes()) heard |= l.find("Mo: gl hf, everyone!") != std::string::npos;  // (0.91.35: typed)
    report("the friend got the host's message, with the host's name", heard);
    bool heardF = false;
    for (const std::string& l : hs->onlineNotes()) heardF |= l.find("Ben: Good luck") != std::string::npos;
    report("the host got the friend's message, with their name", heardF);
    // the same game on both computers
    for (int i = 0; i < 400 && (fs->engine().answerCount() != hs->engine().answerCount() || fs->catchingUp()); ++i) {
        frame();
        friendFrame();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    char fp[96];
    std::snprintf(fp, sizeof fp, "%d answers, %016llx / %016llx", hs->engine().answerCount(), (unsigned long long)hs->fingerprint(),
                  (unsigned long long)fs->fingerprint());
    report("the same game on both screens", fs->engine().answerCount() == hs->engine().answerCount() && hs->fingerprint() == fs->fingerprint(), fp);
    report("the friend's game never needed the host's again", fs->resyncCount() == 0, std::to_string(fs->resyncCount()));
    // (0.91.27) the friend's computer goes away: the host's game goes on, the computer playing Ben's seat (Competitive) - the
    // host's screen says so (a line in the feed, the quiet "Computer playing for" line, and the marker on his questions)
    {
        const int benSeat = fs->onlineSeat(), before = hs->engine().answerCount();
        fs->clientLink()->close();
        bool held = false, heldShot = false, markerShot = false;
        int heldAnswered = 0, lastAt = -1;
        uint32_t askedAt = 0;
        auto notHosts = [&] {
            const ti::Engine& e = hs->engine();
            return !hs->humanToAnswer() && e.waiting() && e.decision().player != hs->onlineSeat();
        };
        for (int i = 0; i < 3000 && (!heldShot || heldAnswered < 3) && !hs->over(); ++i) {  // (the marker: if a question takes a moment)
            const bool wasNot = notHosts();
            frame();
            held |= hs->onlineHeld(benSeat);
            if (hs->humanToAnswer()) answerForPerson(*hs, rh);
            const ti::Engine& e = hs->engine();
            if (e.waiting() && e.decision().player == benSeat && hs->onlineHeld(benSeat)) {
                if (e.answerCount() != lastAt) lastAt = e.answerCount(), ++heldAnswered, askedAt = nowMs();
                if (!markerShot && int32_t(nowMs() - askedAt) > 900) {  // (the marker shows once a question has taken a moment)
                    drawO(*app.top(), c, nowMs());
                    shot("online_host_held_marker");
                    markerShot = true;
                }
            } else if (!heldShot && held && i > 20 && wasNot && notHosts()) {  // the quiet line, not under the host's own question
                drawO(*app.top(), c, nowMs());  // (drawn again as it is now: the test's copy of the screen can be a frame behind)
                shot("online_host_held");
                heldShot = true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        bool noted = false;
        for (const std::string& l : hs->onlineNotes()) noted |= l.find("Ben (") == 0 && l.find("a Competitive computer player plays for them") != std::string::npos;
        report("a dropped friend's seat goes to the computer", held && heldAnswered >= 1,
               std::to_string(heldAnswered) + " of Ben's questions answered by the host's computer, " + std::to_string(hs->engine().answerCount() - before) + " answers in all");
        report("the host's screen says so (the feed, the quiet line)", noted && heldShot);
    }
    // the host leaves: the friend's screen says so
    hs->hostLink()->close();
    for (int i = 0; i < 100 && fs->onlineLost().empty(); ++i) {
        friendFrame();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    friendFrame();
    friendFrame();
    savePpmO(fc, outDir + "/online_friend_lost.ppm");
    report("the friend's screen says the host left", !fs->onlineLost().empty(), fs->onlineLost());
    // (0.91.29) another night: the host's Online game menu offers "Continue online game" (with Ben); its lobby keeps Ben's seat
    // for him (the game's colours); Ben joins with his name and the game goes on where it stopped, on both computers
    {
        hs->save();
        const int stopAt = hs->engine().answerCount();
        const uint64_t fpStop = hs->fingerprint();
        app.pop();  // (the game screen: the host left it)
        frames(10);
        shot("online_menu_continue");
        frame(Btn::Up), frame(Btn::Up), frame(Btn::Up), frame(Btn::Up), frame(Btn::Up), frame(Btn::Up);  // (to the top: Continue)
        frame(Btn::A);
        frames(10);
        shot("online_continue_lobby");
        std::unique_ptr<online::Client> again(new online::Client());
        std::string e2;
        again->connect("127.0.0.1", port, pin, "Ben", TI4_VERSION, &e2);
        for (int i = 0; i < 400 && again->phase() != online::Client::Phase::Lobby; ++i) {
            frame();
            again->poll(nowMs());
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        for (int i = 0; i < 20; ++i) {
            frame();
            again->poll(nowMs());
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        shot("online_continue_ready");
        report("Ben gets his own seat back by name", again->seat() == ben && again->coloursFixed(),
               "seat " + std::to_string(again->seat() + 1) + (again->coloursFixed() ? ", colours fixed" : ""));
        frame(Btn::A);  // go on
        GameSession* hs2 = sessionOfGameScene(app.top());
        std::string text2;
        for (int i = 0; i < 400 && hs2 && !again->takeGame(text2); ++i) {
            frame();
            again->poll(nowMs());
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        GameSession ben2;
        ben2.setSavePath(outDir + "/online-join2.ti4");
        const bool loaded = !text2.empty() && ben2.loadText(text2, &e2);
        report("the game goes on where it stopped, on both computers",
               hs2 && hs2->engine().answerCount() >= stopAt && loaded && ben2.engine().answerCount() >= stopAt &&
                   (ben2.engine().answerCount() != stopAt || ben2.fingerprint() == fpStop),
               std::to_string(stopAt) + " answers -> host " + std::to_string(hs2 ? hs2->engine().answerCount() : -1) + ", Ben " +
                   std::to_string(ben2.engine().answerCount()));
        frames(20);
        shot("online_continue_game");
        again->close();
    }
    std::printf("onlineui: %d wrong\n", bad);
    return bad;
}

// (0.91.35, owner 2026-12-15: "a faction draft for the whole group as an option") TI4_UITEST_ONLY=onlinedraft: the host turns the
// group draft on in the lobby (X), a friend joins (no faction to pick - only a colour) and says Ready, the host starts the draft:
// a random seat first, then round the table - the host and the friend pick on their own screens, the computer seats by themselves.
// The game starts with the picks on both computers, the last to pick the speaker. Also the draft's rules on their own: out of
// turn, taken, not offered, the Council Keleres without a home. Pictures: online_draft_*.ppm.
int onlineDraftTest(const std::string& outDir) {
    using namespace ti;
    int bad = 0;
    auto report = [&](const char* what, bool ok, const std::string& detail = "") {
        std::printf("onlinedraft: %s%s%s: %s\n", what, detail.empty() ? "" : " - ", detail.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    {  // the rules of the draft, on a host of its own (no network)
        const int kel = findFaction("keleres"), men = findFaction("mentak"), xx = findFaction("xxcha"), arg = findFaction("argent"),
                  sol = findFaction("sol"), hac = findFaction("hacan");
        online::DraftState d;
        d.running = true;
        d.order = {0, 1, 2, 3};
        d.offer = {kel, men, xx, arg, sol};
        d.picks = {men, xx, arg, -1};
        report("the Keleres can't come after the Mentak, the Xxcha and the Argent Flight", !d.canTake(kel) && d.canTake(sol));
        d.picks = {kel, men, xx, -1};
        report("...nor the last of them after the Keleres", !d.canTake(arg) && d.canTake(sol));
        d.picks = {kel, -1, -1, -1};
        report("...but one of them may", d.canTake(men) && !d.canTake(kel) && !d.canTake(hac));
        online::Host h;
        h.setFactions(std::vector<online::FactionChoice>(4), {{sol, -1}, {hac, -1}});
        h.beginDraft({2, 3, 0, 1}, {sol, hac, men, xx, arg, kel, findFaction("jolnar")});
        const bool outOfTurn = !h.draftPick(3, sol);
        const bool first = h.draftPick(2, sol);
        const bool taken = !h.draftPick(3, sol), notOffered = !h.draftPick(3, findFaction("naalu")), second = h.draftPick(3, hac);
        report("the host takes a pick only from the seat whose turn it is, of a faction on offer and free",
               outOfTurn && first && taken && notOffered && second && h.draft().current() == 2 && h.draft().pickOf(3) == hac);
    }
    if (!net::init()) {
        std::printf("onlinedraft: no network on this computer\n");
        return 1;
    }
    const int port = 27460, pin = 135790;
    std::remove((outDir + "/online-host.ti4").c_str());
    std::remove((outDir + "/online-host.people").c_str());
#ifdef _WIN32
    _putenv_s("TI4_ONLINE_PIN", std::to_string(pin).c_str());
    _putenv_s("TI4_ONLINE_PORT", std::to_string(port).c_str());
    _putenv_s("TI4_UPNP", "off");
#else
    setenv("TI4_ONLINE_PIN", std::to_string(pin).c_str(), 1);
    setenv("TI4_ONLINE_PORT", std::to_string(port).c_str(), 1);
    setenv("TI4_UPNP", "off", 1);
#endif
    std::unique_ptr<Platform> plat = makeHeadlessPlatform("", outDir);
    Settings settings;
    settings.setInt("ai_speed", 3);
    settings.setInt("card_pause", 2);
    settings.setInt("players", 4);
    settings.setInt("galaxy_draft", 0);
    settings.setInt("galaxy_mode", 0);
    settings.set("online_name", "Mo");
    settings.set("online_fdraft", "0");
    App app(*plat, settings);
    GameSession::savePath() = outDir + "/savegame.ti4";
    Input in;
    Canvas c(640, 480, 1.f);
    auto drawO = [&](Scene& sc, Canvas& cv, uint32_t t) {
        app.testFrame();
        app.testMapFrame();
        sc.draw(app, cv, t);
        if (app.testShowsSized() && &app.sizedCanvas() != &cv && app.sizedCanvas().pw() == cv.pw() && app.sizedCanvas().ph() == cv.ph())
            cv.pxCopy(app.sizedCanvas(), 0, 0);
        if (app.mapRecorded() && app.mapList().w == cv.pw() && app.mapList().h == cv.ph()) {
            Canvas out(cv.fullWidth(), cv.height(), cv.scale(), cv.pw(), cv.ph());
            dl::composite(out, app.mapList(), cv);
            cv.pxCopy(out, 0, 0);
        }
    };
    auto frame = [&](Btn b = Btn::None) {
        const uint32_t t = nowMs();
        Scene* s = app.top();
        if (!s) return;
        in.beginFrame();
        in.update(t);
        if (b != Btn::None) in.handle(b, true, t);
        s->update(app, in, t);
        if (Scene* now = app.top()) drawO(*now, c, t);
        if (b != Btn::None) {
            in.beginFrame();
            in.handle(b, false, t + 1);
        }
    };
    auto frames = [&](int n) {
        for (int i = 0; i < n; ++i) frame();
    };
    auto shot = [&](const char* name) { savePpmO(c, outDir + "/" + name + ".ppm"); };
    // ---- Host a game (New Game in online mode: you + 1 friend + 2 computer players), the lobby, X: the group draft
    app.push(makeOnlineScene());
    frames(3);
    frame(Btn::A);  // Host a game
    frames(3);
    frame(Btn::Start);  // Invite friends
    frames(5);
    int hostSeat = -1;
    report("the host's lobby is open", draftOfHostLobby(app.top(), &hostSeat) != nullptr && hostSeat >= 0);
    frame(Btn::X);
    frames(2);
    shot("online_draft_lobby");
    const online::DraftState* d = draftOfHostLobby(app.top(), &hostSeat);
    report("X turns the group draft on (and it's remembered)", d && d->on && !d->running && settings.get("online_fdraft") == "1");
    if (!d) return bad;
    // (0.91.43, owner's video 2026-12-19) the mouse moving over the line under the seats ("... (X: each picks their own)") doesn't
    // switch it: pointing across the whole lobby, many times
    for (int k = 0; k < 6; ++k) {
        hits::clear();
        frame();
        for (int y = 120; y < 460; y += 3) hits::hover(320.f + float(k), float(y));
    }
    frames(2);
    d = draftOfHostLobby(app.top(), &hostSeat);
    report("...pointing at the line under the seats doesn't switch it (the owner's video)", d && d->on);
    if (!d) return bad;
    // ---- the friend's own Join screen: no faction to pick, only a colour; Ready
    settings.set("online_name", "Ben");
    {
        std::string code = online::makeCode("127.0.0.1", port, pin);
        code.erase(std::remove(code.begin(), code.end(), '-'), code.end());
        settings.set("online_code", code);
    }
    std::unique_ptr<Scene> join = makeJoinScene();
    Canvas jc(640, 480, 1.f);
    Input jin;
    auto joinFrame = [&](Btn b = Btn::None) {
        const uint32_t t = nowMs();
        jin.beginFrame();
        jin.update(t);
        if (b != Btn::None) jin.handle(b, true, t);
        join->update(app, jin, t);
        drawO(*join, jc, t);
        if (b != Btn::None) {
            jin.beginFrame();
            jin.handle(b, false, t + 1);
        }
    };
    auto both = [&](int n) {
        for (int i = 0; i < n; ++i) {
            frame();
            joinFrame();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    joinFrame();
    joinFrame(Btn::A);  // Join
    both(80);
    savePpmO(jc, outDir + "/online_draft_join_lobby.ppm");
    const int benSeat = seatOfJoinScene(join.get());
    report("Ben is in the lobby", benSeat >= 0 && benSeat != hostSeat, "seat " + std::to_string(benSeat + 1));
    joinFrame(Btn::Start);  // Ready (0.91.43: START - A on the colour row opens its window)
    both(40);
    shot("online_draft_lobby_ready");
    settings.set("online_name", "Mo");
    // ---- the draft
    frame(Btn::A);  // Start the draft
    both(10);
    d = draftOfHostLobby(app.top(), &hostSeat);
    report("A starts the draft: players + 3 on offer, a random seat first, then round the table",
           d && d->running && d->offer.size() == 7 && d->order.size() == 4 && d->order[1] == (d->order[0] + 1) % 4 &&
               d->order[3] == (d->order[0] + 3) % 4,
           d && !d->order.empty() ? "seat " + std::to_string(d->order[0] + 1) + " first" : "");
    if (!d || !d->running) return bad;
    shot("online_draft_start");
    savePpmO(jc, outDir + "/online_draft_join_start.ppm");
    bool hostShot = false, benShot = false, watchShot = false;
    int hostPicked = -1, benPicked = -1;
    for (int g = 0; g < 4000 && d && d->running && !d->done(); ++g) {
        const int at = d->current();
        const int who = d->order[size_t(at)];
        if (who == hostSeat) {
            if (!hostShot) {
                frame(Btn::Right);  // (the highlight moves: the next free faction)
                both(3);
                shot("online_draft_host_turn");
                savePpmO(jc, outDir + "/online_draft_join_watching.ppm");
                hostShot = true;
            }
            frame(Btn::A);
            both(25);
            hostPicked = d->pickOf(hostSeat);
        } else if (who == benSeat) {
            if (!benShot) {
                joinFrame(Btn::Down);
                both(3);
                savePpmO(jc, outDir + "/online_draft_join_turn.ppm");
                shot("online_draft_host_waits");
                benShot = true;
            }
            joinFrame(Btn::A);
            both(25);
            benPicked = d->pickOf(benSeat);
        } else {
            if (!watchShot) {
                both(2);
                shot("online_draft_computer_turn");
                watchShot = true;
            }
            both(1);
        }
        d = draftOfHostLobby(app.top(), &hostSeat);
    }
    report("everyone picked: the host and Ben on their own screens, the computer seats by themselves",
           d && d->done() && hostPicked >= 0 && benPicked >= 0 && hostPicked != benPicked,
           d ? std::to_string(d->current()) + " of 4 picks" : "no draft");
    if (!d || !d->done()) return bad;
    std::vector<int> picks(4, -1);
    for (int q = 0; q < 4; ++q) picks[size_t(q)] = d->pickOf(q);
    const int speaker = d->order.back();
    {
        std::vector<int> sorted = picks;
        std::sort(sorted.begin(), sorted.end());
        bool fromOffer = true;
        for (int f : picks) fromOffer &= std::find(d->offer.begin(), d->offer.end(), f) != d->offer.end();
        report("four different factions, all from the offer", std::unique(sorted.begin(), sorted.end()) == sorted.end() && fromOffer);
    }
    both(10);
    shot("online_draft_done");
    savePpmO(jc, outDir + "/online_draft_join_done.ppm");
    // ---- Ben leaves before the start (the computer plays his seat until he's back), the host starts, Ben joins again
    joinFrame(Btn::B);
    both(20);
    join.reset();
    frames(5);
    frame(Btn::A);  // Start the game
    GameSession* hs = sessionOfGameScene(app.top());
    report("the host starts the game", hs != nullptr);
    if (!hs) return bad;
    std::unique_ptr<online::Client> link(new online::Client());
    std::string err, text;
    link->connect("127.0.0.1", port, pin, "Ben", TI4_VERSION, &err);
    for (int i = 0; i < 600 && !link->takeGame(text); ++i) {
        frame();
        link->poll(nowMs());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    report("Ben gets his seat back and the game", link->seat() == benSeat && !text.empty(), err);
    if (text.empty()) return bad;
    GameSession ben;
    ben.setSavePath(outDir + "/online-join.ti4");
    report("Ben's game loads", ben.loadText(text, &err), err);
    bool same = true;
    std::string got;
    for (int q = 0; q < 4; ++q) {
        const int hf = hs->engine().game().players[size_t(q)].faction, bf = ben.engine().game().players[size_t(q)].faction;
        same &= hf == picks[size_t(q)] && bf == picks[size_t(q)];
        got += std::string(q ? ", " : "") + factionShortName(hf);
    }
    report("the game starts with the draft's factions (both computers)", same, got);
    // (0.91.53) the game takes the speaker from the setup after the Keleres' Tribunii question: a host who drafted the Keleres
    // is still on that question here (the speaker not placed yet, seat 1) - the check was right only when the draft's offer
    // left the Keleres to someone else
    const bool placed = hs->engine().game().speaker == speaker || hs->engine().game().round > 0 || hs->engine().game().speaker != 0;
    report("the last to pick is the speaker (both computers)",
           hs->engine().setup().speaker == speaker && ben.engine().setup().speaker == speaker &&
               hs->engine().game().speaker == ben.engine().game().speaker && (!placed || hs->engine().game().speaker == speaker),
           "seat " + std::to_string(speaker + 1) + " (setup " + std::to_string(hs->engine().setup().speaker + 1) + "/" +
               std::to_string(ben.engine().setup().speaker + 1) + ", game " + std::to_string(hs->engine().game().speaker + 1) + "/" +
               std::to_string(ben.engine().game().speaker + 1) + ", round " + std::to_string(hs->engine().game().round) + ")");
    frames(30);
    shot("online_draft_game");
    link->close();
    std::printf("onlinedraft: %d wrong\n", bad);
    return bad;
}
