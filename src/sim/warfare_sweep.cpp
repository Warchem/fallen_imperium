// (0.91.29, GitHub #7: "After choosing the system, my turn immediately ended without removing the token or allowing me to place
// one on my sheet") TI4_UITEST_ONLY=warsweep: whole games where every seat is a person's (answered by the computer, so the
// questions only people get are asked too) and the base Warfare card is in play. Every time a player picks the system to take a
// command token back from, the token must be gone from that system and the next question must be theirs: arranging their tokens,
// with that one token to place. TI4_WARGAMES=n games (24). Thunder's Edge games are played too, for the revised card (it never
// asks for a token back - checked that it never does).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ai/ai.h"
#include "engine/engine.h"
#include "engine/query.h"

int warfareSweep(const std::string& outDir) {
    using namespace ti;
    (void)outDir;
    const char* ng = std::getenv("TI4_WARGAMES");
    const int games = ng ? std::max(1, std::atoi(ng)) : 24;
    int bad = 0, asked = 0, teAsked = 0, finished = 0;
    for (int gi = 0; gi < games; ++gi) {
        Engine e;
        Setup s;
        s.players = 3 + gi % 6;
        s.seed = 9100u + uint32_t(gi) * 37u;
        const bool te = gi % 4 == 3;
        s.modules = te ? (kModCodex | kModThundersEdge) : gi % 2 ? kModCodex : 0;
        s.human = 0;
        s.humans = (1 << s.players) - 1;  // (everyone a person: the people's questions)
        s.aiLevel = 2;
        e.start(s);
        Rng rng(77 + uint32_t(gi));
        int steps = 0;
        int pendingSys = -1, pendingP = -1;  // a token just picked: check the next question
        for (; e.waiting() && steps < 14000; ++steps) {
            const Decision d = e.decision();
            if (pendingP >= 0) {
                const bool gone = !e.game().systems[size_t(pendingSys)].hasToken(pendingP);
                const bool next = d.player == pendingP && d.kind == DecisionKind::Tokens && d.newTokens == 1;
                if (!gone || !next) {
                    ++bad;
                    std::printf("warsweep: game %d, %s: token %s, next question \"%.60s\" (player %d, %d new): WRONG\n", gi + 1,
                                playerName(e.game(), pendingP).c_str(), gone ? "taken back" : "STILL THERE", d.prompt.c_str(), d.player + 1,
                                d.newTokens);
                }
                pendingP = pendingSys = -1;
            }
            Answer a = aiAnswer(e.game(), d, rng);
            if (d.tag == Tag::WarfareToken) {
                ++asked;
                if (te) ++teAsked;
                if (!a.picks.empty() && a.picks[0] >= 0) pendingP = d.player, pendingSys = a.picks[0];
            }
            std::string err;
            if (!e.answer(a, &err)) {
                ++bad;
                std::printf("warsweep: game %d: an answer refused at \"%.60s\": %s: WRONG\n", gi + 1, d.prompt.c_str(), err.c_str());
                break;
            }
            e.takeEvents();
        }
        finished += e.finished();
    }
    if (teAsked) ++bad;  // (the revised card must never ask)
    std::printf("warsweep: %d games (%d finished), Warfare's token taken back %d times, %d of them asked in Thunder's Edge games\n", games,
                finished, asked, teAsked);
    std::printf("warsweep: %d wrong\n", bad);
    return bad == 0 && asked > 0 ? 0 : 1;
}
