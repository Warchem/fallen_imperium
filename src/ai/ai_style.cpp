// Personalities in play (0.12.0): turns a bot's archetype, evolution path,
// generic and faction traits, memory of other players and its hidden
// betrayal objective into a Style - multipliers and switches the planner,
// production, research, strategy cards, deals and votes read. A Style never
// gives anything material; it only shifts what the bot wants.
#include "ai/ai_internal.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "engine/deal.h"
#include "engine/personality.h"
#include "engine/query.h"

namespace ti {

namespace {
// 0.43.4 (owner, E8): how many victory points the holder of Mecatol Rex leads everyone else by (negative: behind)
int kingslayLead(const Game& g, int holder) {
    if (holder < 0 || holder >= g.numPlayers) return 0;
    int best = -100;
    for (int q = 0; q < g.numPlayers; ++q)
        if (q != holder && !g.players[size_t(q)].eliminated) best = std::max(best, int(g.players[size_t(q)].vp));
    return best < -50 ? 0 : int(g.players[size_t(holder)].vp) - best;
}

bool fac(const Game& g, int p, const char* key) { return !std::strcmp(kFactions[g.players[p].faction].key, key); }

int leaderOtherThan(const Game& g, int p) {
    int best = -1, bv = -1;
    for (int q = 0; q < g.numPlayers; ++q)
        if (q != p && !g.players[q].eliminated && g.players[q].vp > bv) {
            bv = g.players[q].vp;
            best = q;
        }
    return best;
}

int shipsNear(const Game& g, int q, int p) {  // q's non-fighter ships in or next to p's systems
    int n = 0;
    for (size_t s = 0; s < g.systems.size(); ++s) {
        int k = g.systems[s].space[q].nonFighterShips();
        if (!k) continue;
        bool near = false;
        for (int s2 : systemsWithin(g, int(s), 1)) {
            if (g.systems[s2].home == p) near = true;
            for (int16_t x : g.systems[s2].planets)
                if (g.planets[x].owner == p) near = true;
            if (near) break;
        }
        if (near) n += k;
    }
    return n;
}

void archetype(Style& st, const Game& g, int p, Arch a) {
    const ArchDef& d = kArchetypes[int(a)];
    st.tra = d.tra;
    st.cea = d.cea;
    st.sup = d.sup;
    st.all = d.all;
    st.pol = d.pol;
    st.comm = d.comm;
    st.agent = d.agent;
    st.noteMult = d.noteMult;
    switch (a) {
        case Arch::Politician:
            st.card[2] += 1.5f;
            st.dealRate = 1.3f;
            st.persistent = true;
            break;
        case Arch::Peacekeeper:
            st.aggression = 0.6f;
            st.minOdds = 0.7f;
            st.peaceDeals = 1.f;
            st.acceptBias = -0.3f;
            st.homeGuard = 1;
            st.farPenalty = 0.3f;
            st.card[1] += 1.f;  // Diplomacy
            break;
        case Arch::Warlord:
            st.aggression = 1.5f;
            st.minOdds = 0.5f;
            st.fleetTokens = 5;
            st.card[5] += 1.5f;  // Warfare
            st.dealRate = 0.5f;
            st.acceptBias = 1.0f;
            st.acceptChance = 0.3f;
            st.threat = 1.f;
            st.keepPromise = 0.85f;
            st.bigFights = 1.2f;
            break;
        case Arch::Betrayer:
            st.aggression = 1.1f;
            st.minOdds = 0.55f;
            st.allianceDeals = 1.f;
            st.dealRate = 1.2f;
            st.acceptBias = -0.2f;
            st.keepPromise = 0.8f;
            break;
        case Arch::Swindler:
            if (g.round <= 2) st.expansion *= 1.1f;  // self-preservation starts with a solid slice
            // (0.91.53, the Improvement Plan's step 7: the weakest personality - test knobs sw*)
            st.aggression = aiTune("swagg", 0.8f);
            st.minOdds = aiTune("swodds", 0.65f);
            st.homeGuard = int(aiTune("swguard", 1.f));
            st.promiseSell = aiTune("swsell", 1.f);
            st.dealRate = 1.3f;
            st.keepPromise = aiTune("swkeep", 0.5f);
            st.retreatOdds = aiTune("swretreat", 0.35f);
            // its Support for the Throne is a shield (a player holding it can't come into our systems): worth 3 trade goods to
            // it, not the price list's 1, so it swaps when its round comes. 240 games, two Swindlers in each: 14.8% wins /
            // 6.90 VP -> 17.3% / 7.23 (the fair share 16.7%); its fights, promises, home guard and deviation knobs changed
            // nothing measurable (13.6-14.8%)
            st.sup = aiTune("swsup", 3.f);
            break;
        case Arch::Merchant:
            st.aggression = 0.85f;
            st.minOdds = 0.62f;
            st.card[4] += 2.f;  // Trade
            st.dealRate = 1.8f;
            st.acceptBias = -0.1f;
            st.threat = 0.3f;
            st.lend = 0.5f;
            break;
        case Arch::Opportunist: {
            st.aggression = 1.1f;
            st.minOdds = 0.55f;
            st.threat = 0.4f;
            // kind to the weak, hard on whoever crowds it
            const int mine = shipsNear(g, p, p);
            for (int q = 0; q < g.numPlayers && q < 8; ++q) {
                if (q == p) continue;
                int theirs = shipsNear(g, q, p);
                if (theirs >= 2 && theirs * 2 >= mine) st.vs[q] *= 1.25f;
                else if (theirs == 0) st.vs[q] *= 0.85f;
            }
            break;
        }
        case Arch::Rusher:
            // 0.17.0 (owner: too weak, doesn't build its slice): round 1 takes the planets
            // around home (on the way in), the Mecatol Rex rush starts in round 2
            st.mecatol = g.round <= 1 ? 1.15f : g.round <= 4 ? 1.9f : 1.5f;
            if (g.round <= 2) st.expansion *= 1.15f;
            st.unit[int(UnitType::Cruiser)] = 1.3f;  // fast ships reach Mecatol Rex in one move
            st.techPref[2] = "gd";                   // Gravity Drive: carriers too
            st.card[7] += 2.f;  // Imperial
            st.homeGuard = 1;
            st.peaceDeals = 1.f;
            break;
        case Arch::Turtler:
            st.aggression = 0.7f;
            st.minOdds = 0.68f;
            st.expansion = 1.25f;
            st.farPenalty = 0.5f;
            st.homeGuard = 1;
            st.fleetTokens = 5;
            st.dealRate = 0.5f;
            st.card[3] += 1.f;  // Construction
            st.pdsPref = 1.f;
            for (int q = 0; q < g.numPlayers && q < 8; ++q)  // fierce against anyone who attacked it
                if (g.players[p].pers.attacks[q] > 0) st.vs[q] *= 2.f;
            break;
        default: break;
    }
}

void evolution(Style& st, const Game& g, int p, Evo e) {
    const Personality& pe = g.players[p].pers;
    const int r = g.round;
    switch (e) {
        case Evo::LateBloomer:
            if (r <= 3) {
                st.aggression *= 0.75f;
                st.expansion *= 1.15f;
                st.dealRate *= 1.2f;
            } else {
                st.aggression *= 1.f + 0.12f * float(std::min(r - 3, 5));
                st.threat += 0.15f * float(std::min(r - 3, 5));
            }
            break;
        case Evo::Vengeful:
            for (int q = 0; q < g.numPlayers && q < 8; ++q) st.vs[q] *= std::min(2.f, 1.f + 0.25f * pe.attacks[q]);
            break;
        case Evo::Mirror:
            for (int q = 0; q < g.numPlayers && q < 8; ++q) {
                float m = 1.f + 0.2f * pe.attacks[q] + 0.3f * pe.broke[q] - 0.1f * pe.deals[q] - 0.1f * pe.kept[q];
                st.vs[q] *= std::max(0.6f, std::min(2.f, m));
                st.biasVs[q] += 0.4f * (pe.attacks[q] + pe.broke[q]) - 0.3f * (pe.deals[q] + pe.kept[q]);
            }
            break;
        case Evo::Kingslayer:
            if (r >= 4) {
                int l = leaderOtherThan(g, p);
                if (l >= 0 && g.players[l].vp >= g.players[p].vp && g.players[l].vp > 0) {
                    st.vs[l] *= 1.6f;
                    st.refuseFrom[l] = true;
                    st.voteAgainst = l;
                }
            }
            break;
        case Evo::Ambitious:
            if (g.players[p].vp >= g.vpGoal - 3) {
                st.keepPromise = 0.f;
                st.aggression *= 1.2f;
                st.dealRate *= 0.6f;
            }
            break;
        case Evo::Learner:
            for (int q = 0; q < g.numPlayers && q < 8; ++q)
                st.biasVs[q] += std::max(-1.5f, std::min(1.5f, 0.3f * pe.refused[q] - 0.2f * pe.gifts[q] - 0.1f * pe.deals[q]));
            break;
        case Evo::RisingDiplomat: {
            int deals = 0, refused = 0;
            for (int q = 0; q < 8; ++q) {
                deals += pe.deals[q];
                refused += pe.refused[q];
            }
            st.acceptBias += std::max(-1.f, std::min(1.f, 0.15f * float(refused - deals)));
            break;
        }
        case Evo::BorderWatch: {
            int crowd = 0;
            for (int q = 0; q < g.numPlayers; ++q)
                if (q != p && !g.players[q].eliminated) crowd += shipsNear(g, q, p);
            if (crowd >= 3) {
                st.homeGuard += 1;
                st.aggression *= 0.8f;
                st.peaceDeals += 1.f;
            }
            break;
        }
        case Evo::Scavenger:
            for (int q = 0; q < g.numPlayers && q < 8; ++q)
                if (q != p && pe.lostBig[q] > 0 && pe.lostBig[q] >= r - 1 && areNeighbours(g, p, q)) st.vs[q] *= 1.8f;
            break;
        case Evo::ThreeActs:
            if (r <= 2) {
                st.expansion *= 1.3f;
                st.aggression *= 0.7f;
            } else if (r <= 4) {
                st.homeGuard += 1;
                st.research *= 1.2f;
            } else {
                st.aggression *= 1.4f;
            }
            break;
        default: break;
    }
}

void quirk(Style& st, const Game& g, int p, Quirk q) {
    switch (q) {
        case Quirk::Reckless:
            st.anomaly += 1.5f;
            st.minOdds -= 0.05f;
            break;
        case Quirk::HolyDiver: st.mecatol *= 1.6f; break;
        case Quirk::ChessMaster: st.stage *= 1.6f; break;
        case Quirk::Kneecapper: {
            int best = -1, lead = 0;
            for (const Player& pl : g.players) lead = std::max<int>(lead, pl.vp);
            for (int o = 0; o < g.numPlayers; ++o) {
                if (o == p || g.players[o].eliminated || !areNeighbours(g, p, o)) continue;
                if (g.players[o].vp < g.players[p].vp + 2 || g.players[o].vp < lead) continue;  // a neighbour leading by 2+
                if (best < 0 || g.players[o].vp > g.players[best].vp ||
                    (g.players[o].vp == g.players[best].vp && prand(g, 30, p, o, g.round, 2)))
                    best = o;
            }
            if (best >= 0) {
                st.homeHitTarget = best;
                st.homeHit = 8.f;
                if (best < 8) st.vs[best] *= 1.5f;
            }
            break;
        }
        case Quirk::TechHoarder:
            st.research *= 1.4f;
            st.card[6] += 2.f;
            break;
        case Quirk::Collector:
            st.explore += 1.5f;
            st.fragment = 2.f;
            break;
        case Quirk::GrudgeKeeper:  // its B-Factor never cools (rules side); hits back harder
            for (int o = 0; o < g.numPlayers && o < 8; ++o)
                if (g.players[p].pers.attacks[o] > 0) st.vs[o] *= 1.3f;
            break;
        case Quirk::BargainHunter: st.acceptBias += 0.4f; break;
        case Quirk::Showboat:
            st.aggression *= 1.1f;
            st.unit[int(UnitType::Flagship)] = 2.f;
            st.unit[int(UnitType::WarSun)] = 2.f;
            break;
        case Quirk::CautiousAdmiral:
            st.minOdds = std::max(st.minOdds, 0.75f);
            st.retreatOdds = std::max(st.retreatOdds, 0.4f);
            break;
        case Quirk::Spoiler: st.spoiler = 1.f; break;
        case Quirk::Homebody:
            st.homeGuard += 1;
            st.farPenalty += 0.5f;
            break;
        case Quirk::Gambler: st.minOdds -= 0.1f; break;
        default: break;
    }
}

void factionQuirk(Style& st, const Game& g, int p) {
    const int w = g.players[p].pers.fquirk;
    auto is = [&](const char* k, int which) { return w == which && fac(g, p, k); };
    if (is("naalu", 0)) {
        // REVISIT (the Naalu review, checkpoint 2, 90 forced games each; base 22 wins / 7.46 VP): Crystal Swarm 24 / 7.72 -
        // fighters built 13.9 a game against 14.0 with Slithering Tongue, Hybrid Crystal Fighter II in 61% either way (the
        // Strategy Core already favours fighters). Slithering Tongue 26 / 7.52 - deals 9.6 a game either way
        st.unit[int(UnitType::Fighter)] = 2.f;
        st.techPref[0] = "ff2";
    } else if (is("naalu", 1)) {
        st.notePay = 1.3f;
        st.sweetener = 1.f;
    } else if (is("muaat", 0)) {
        // REVISIT (the Muaat review, 2026-11-12; owner: "leave them as is, note why"): Terrorist makes ~50% more threats
        // (679 vs 439 in 90 games), but "its hero hits a valuable system of whoever refuses" isn't built: Ba'al is used
        // only where the war sun happens to move (ai_faction Ab::MuaatHero) - the planner has no Ba'al plan (a bigger
        // job: odds 1, the value of the units / planets it deletes, x for refusers). Left as is: the Muaat already win
        // about their share (13-19% in 6-player games). Notes in CLAUDE.md, EMBERS OF MUAAT.
        st.threat += 1.f;
    } else if (is("muaat", 1)) {
        // REVISIT (the Muaat review, 2026-11-12; owner: "leave them as is, note why"): on Competitive the flagship liking
        // (2) is damped to 1.35, under the 1.4 bar, and "ws" never matched Prototype War Sun II - test knobs
        // emperorfirm / emperortech made the trait do what it says (flagship in 55 games vs 48, a round sooner) but
        // didn't help (90 games: 14 -> 13 / 11 wins), so both are OFF. Notes in CLAUDE.md, EMBERS OF MUAAT.
        st.unit[int(UnitType::WarSun)] = 2.5f;
        st.unit[int(UnitType::Flagship)] = 2.f;
        // (the Muaat review, checkpoint 2 - test knob emperortech) the Muaat's war sun upgrade is Prototype War Sun II:
        // "ws" never matched it (they can't research the generic War Sun)
        st.techPref[0] = aiTune("emperortech", 0.f) > 0.f ? "pws2" : "ws";
        st.threat += 0.5f;
    } else if (is("arborec", 0)) {
        st.unit[int(UnitType::Infantry)] = 2.f;
        st.unit[int(UnitType::Mech)] = 2.f;
        // (the Arborec review, checkpoint 2 - test knob arbtech) the Arborec's infantry upgrade is Letani Warrior II:
        // "inf2" never matched it (they can't research the generic Infantry II). Tested OFF: with Overgrowth forced,
        // Letani Warrior II in 63 games of 90 (43 without) but 12 wins / 7.12 VP against 15 / 7.28. REVISIT with the
        // trait texts (the description promises the upgrade first), as New Emperor's emperortech above
        st.techPref[0] = aiTune("arbtech", 0.f) > 0.f ? "lw2" : "inf2";
        st.expansion *= 0.9f;
    } else if (is("arborec", 1)) {
        // REVISIT (owner 2026-11-12, "down the road we will have to revisit faction modifiers"): Best Friend says it
        // fortifies its legendary planets and Mecatol Rex; this PDS liking is general and Competitive tones it to 35%
        // (see the bestfriend test knob in ai.cpp). Left as is with this note, as Overgrowth's tech above
        st.pdsPref += 1.f;
        st.mecatol *= 1.2f;
    } else if (is("hacan", 0)) {
        // REVISIT (the Hacan review, checkpoint 2, 90 forced games each; base 17 wins / 7.30 VP): Wheel and Deal 14 / 7.26,
        // threats 0.71 a game vs 3.47 with Scarface; Scarface 17 / 7.31 sells no action card at all (0 offers in 90
        // games: 1 card for 2 trade goods nets 0 at its acValue 2, and buyers value a card below 2) - the "leans on players"
        // part works (threats). Bots never trade action cards with the Hacan (Arbiters unused).
        st.tgKeep += 2;
        st.acValue = 3.f;
    } else if (is("hacan", 1)) {
        st.acValue = 2.f;
        st.sellCards = 1.f;
        st.threat += 0.5f;
    } else if (is("mahact", 0)) {
        // REVISIT (the Mahact review, checkpoint 2, 90 forced games each): Subjugation's small-fight liking is damped to
        // ~1.1 on Competitive - small fights 334 vs 318 with Annihilation, Edict tokens the same (220 vs 217). Annihilation
        // works (fleet pool 4.3 vs 3.4, threats 6.1 vs 3.3 a game) but never asks for notes: threat deals ask for trade goods.
        st.smallFights = 1.3f;
    } else if (is("mahact", 1)) {
        st.fleetTokens = 5;
        st.bigFights = 1.3f;
        st.threat += 0.5f;
    } else if (is("l1z1x", 0)) {
        // REVISIT (the L1Z1X review, checkpoint 2, 90 forced games each; base 17 wins / 7.04 VP): Maximum Impact 17 / 7.09 -
        // threats work (6.08 a game vs 2.28 with Assimilation Protocol), but the dreadnought liking is damped to ~1.35 on
        // Competitive (under the 1.4 bar: 3.28 built a game vs 3.16), and "dn2" never matched Super-Dreadnought II (sdn2;
        // knob prefresolve in techWant - no effect, the prerequisites decide: 19 games either way). Assimilation Protocol
        // 14 / 6.77: Assimilate 28 vs 20, planets taken 754 vs 757 - near-cosmetic.
        st.unit[int(UnitType::Dreadnought)] = 2.f;
        st.techPref[0] = "dn2";
        st.threat += 0.5f;
    } else if (is("l1z1x", 1)) {
        st.explore += 0.f;  // handled in planet values: enemy structures
        st.aggression *= 1.1f;
    } else if (is("sol", 0)) {
        // REVISIT (the Sol review, checkpoint 2, 90 forced games each; base 27 wins / 7.84 VP): Imperium 27 / 7.92 - Support
        // for the Throne given 85 vs 77 (Helldivers), but no more ceasefires (218 vs 226) and fewer planets taken (840 vs
        // 912): "spreads infantry wide" doesn't show. Helldivers 27 / 7.99 does what it says: 18.3 infantry built a game vs
        // 9.6, invasions 188 vs 163, ground combats won 229 vs 175.
        st.sup += 1.f;
        st.cea += 1.f;
        st.expansion *= 1.1f;
    } else if (is("sol", 1)) {
        st.unit[int(UnitType::Infantry)] = 1.6f;
        st.minOdds -= 0.05f;
    } else if (is("yin", 0)) {
        st.smallFights = 1.25f;
    } else if (is("yin", 1)) {
        st.unit[int(UnitType::Cruiser)] = 1.5f;
        st.unit[int(UnitType::Destroyer)] = 1.5f;
        st.aggression *= 1.1f;
    } else if (is("sardakk", 0)) {  // Blood Rage
        // REVISIT (the Sardakk checkpoint 2, 90 forced games; base 14 / 7.41): 15 / 7.46 - no clear effect (Hive Command: 19 / 7.57)
        st.neverRetreat = true;
        if (g.round >= 2 && g.round <= 3) {  // the nearest neighbour
            int best = -1, bd = 1 << 20;
            for (int q = 0; q < g.numPlayers; ++q) {
                if (q == p || g.players[q].eliminated || !areNeighbours(g, p, q)) continue;
                int dd = hexDistance(g.systems[g.players[p].homeSystem].pos, g.systems[g.players[q].homeSystem].pos);
                if (dd < bd) {
                    bd = dd;
                    best = q;
                }
            }
            if (best >= 0 && best < 8) st.vs[best] *= 1.6f;
        }
    } else if (is("sardakk", 1)) {
        // REVISIT (Sardakk review, owner 2026-11-12: "leave it off, but note it"): on Competitive this trait does nothing -
        // competitiveDamp pulls these likings to 1.175, under aiProduce's 1.4 bar for favourite units, and no bot ever
        // strikes another player's home, so the home target below never comes into play. Tried and left OFF (none
        // helped the Sardakk, 90 games each): hivefirm (the likings kept after the damp - built twice the ground
        // forces, 18 -> 15 wins), hivepush (ai_ops: the target home as a campaign - no change), unstrand (ai.cpp
        // aiUnstrand - no change). Details in CLAUDE.md, SARDAKK "FACTION MODIFIERS". Every trait that sets unit
        // likings is blunted the same way on Competitive - check it in each faction's review.
        st.unit[int(UnitType::Infantry)] = 1.5f;
        st.unit[int(UnitType::Mech)] = 1.5f;
        if (g.round >= 5) {
            int l = leaderOtherThan(g, p);
            if (l >= 0 && areNeighbours(g, p, l)) {
                st.homeHitTarget = l;
                st.homeHit = std::max(st.homeHit, 6.f);
            }
        }
    } else if (is("empyrean", 0)) {
        // REVISIT (the Empyrean review, checkpoint 2, 90 forced games each; base 18 wins / 7.07 VP): Void Wardens 12 / 7.03 -
        // it does what it says (frontier tokens explored 3.9 a game vs 3.3, moves into empty systems 4.7 vs 4.2) but it
        // doesn't pay; Dark Bargainers 18 / 6.98 hands out Dark Pact a little more (0.59 a game vs 0.53) and never Blood
        // Pact (no bot deal offers it - knob bloodpact)
        st.pres *= 1.4f;
        st.explore += 1.f;
    } else if (is("empyrean", 1)) {
        st.noteMult *= 0.7f;  // its Dark Pact / Blood Pact go out cheaply
        st.dealRate *= 1.2f;
    } else if (is("yssaril", 0)) {
        // REVISIT (the Yssaril review, checkpoint 2, 90 forced games each; base 18 wins / 7.07 VP): Card Sharks 18 / 7.14 plays
        // 11.7 action cards a game vs 11.5 with Ghost Fleet - no hoarding to see; Ghost Fleet 16 / 7.02 builds the flagship
        // as often (0.92 a game vs 0.90: the 1.8 liking is damped under the 1.4 bar on Competitive) and attacks a little more
        // (3.33 a game vs 3.20).
        st.card[2] += 1.f;
        st.acValue = 3.f;
    } else if (is("yssaril", 1)) {
        st.smallFights = 1.3f;
        st.unit[int(UnitType::Flagship)] = 1.8f;
    } else if (is("nekro", 0)) {
        // REVISIT (the Nekro review, checkpoint 2, 90 forced games each; base 13 wins / 6.54 VP): Tech Parasite 10 / 6.40 - a
        // little more fighting (3.99 space attacks a game vs 3.90, Singularity gains 5.09 vs 4.86): the x1.5 grudge is damped to
        // x1.3 on Competitive. Plague Spreader 12 / 6.48 - no spreading to see (moves 16.0 a game vs 16.1, 1-2 unit moves 860 vs
        // 851): its presence / expansion likings are damped to ~1.1 / 1.05
        int best = -1;
        size_t most = 0;
        for (int q = 0; q < g.numPlayers; ++q)
            if (q != p && !g.players[q].eliminated && areNeighbours(g, p, q) && g.players[q].techs.size() > most) {
                most = g.players[q].techs.size();
                best = q;
            }
        if (best >= 0 && best < 8) st.vs[best] *= 1.5f;
    } else if (is("nekro", 1)) {
        st.pres *= 1.3f;
        st.expansion *= 1.15f;
    } else if (is("cabal", 0)) {
        // REVISIT (the Vuil'raith review, checkpoint 2, 90 forced games each): both traits play like the plain faction on
        // Competitive - Hungry Void's guard is cut to 1 by competitiveDamp, Soul Collector's big-fight liking is damped to
        // ~1.1 (attacks on 5+ ship fleets 8 vs 8, captures 1471 vs 1457, 11 vs 10 wins).
        st.homeGuard += 1;
    } else if (is("cabal", 1)) {
        st.bigFights = 1.3f;
    } else if (is("titans", 0)) {
        // REVISIT (the Titans review, checkpoint 2, 90 forced games each; base 11 wins / 6.94 VP): Sleeping Giant 14 / 6.86 -
        // space attacks 3.22 a game against 3.20 (the early / late split isn't measured). Iron Shepherd 9 / 7.07 - PDS built
        // 0.78 a game against 0.66 with Sleeping Giant (small; Hecatoncheires takes most awakened sleepers as mechs)
        st.aggression *= g.round <= 3 ? 0.7f : 1.4f;
    } else if (is("titans", 1)) {
        st.pdsPref += 1.5f;
        st.homeGuard += 1;
    } else if (is("mentak", 0)) {
        // REVISIT (the Mentak review, checkpoint 2, 90 forced games each; base 16 wins / 7.04 VP): Cheapskates 20 / 7.28 -
        // deals 14.0 a game either way (the price changes don't show in the counts). Corsairs 16 / 7.02 - space attacks 4.0 a
        // game vs 3.7 with Cheapskates; "pillages whenever it can" is what every Mentak bot does (37.5 vs 38.1 a game).
        st.noteAdj = -1.f;
        st.acValue = 3.f;
    } else if (is("mentak", 1)) {
        st.smallFights = 1.35f;
    } else if (is("saar", 0)) {
        // REVISIT (the Saar review, checkpoint 2, 90 forced games each; base 13 wins / 6.76 VP): Wanderers 13 / 6.77 - factory
        // moves 1.51 a game (1.38), planets taken 8.13 (8.20): the home guard was already low, the expansion x1.2 changes
        // little; Junk Barons 11 / 6.79 - planets 8.10, deals 14.7 (14.4): "grabs many cheap planets" doesn't show
        st.homeGuard = std::max(0, st.homeGuard - 1);
        st.expansion *= 1.2f;
    } else if (is("saar", 1)) {
        st.expansion *= 1.2f;
        st.dealRate *= 1.3f;
    } else if (is("argent", 0)) {
        // REVISIT (the Argent review, checkpoint 2, 90 forced games each; base 21 wins / 7.71 VP): Wingmen 18 / 7.77 - more
        // deals (15.8 a game vs 13.6 with Strike Doctrine), but nothing proposes joint attacks or guards a partner's
        // systems. Strike Doctrine 18 / 7.62 - more space attacks (3.0 vs 2.7), but the destroyer liking is damped on
        // Competitive (4.0 built a game either way) and "dd2" never matched Strike Wing Alpha II (swa2; knob argpref in
        // techWant - no effect: it is the first tech of the Argent's core path already) - nothing hunts fighter-heavy fleets.
        st.peaceDeals += 0.5f;
        st.dealRate *= 1.2f;
    } else if (is("argent", 1)) {
        st.unit[int(UnitType::Destroyer)] = 2.f;
        st.techPref[0] = "dd2";
        st.aggression *= 1.1f;
    } else if (is("naaz", 0)) {
        // REVISIT (the Naaz-Rokha review, checkpoint 2, 90 forced games each; base 9 wins / 7.19 VP): Scrap Divers 8 / 7.18 -
        // explores 13.3 a game against 13.5, relics 1.80 against 1.81 (Garv and Gunn and Distant Suns explore everything
        // already). Odd Couple 7 / 7.06 - mechs built 2.38 against 2.37 (the mech limit caps it; mechs kept with the fleet
        // not measured)
        st.explore += 1.5f;
        st.fragment = 2.f;
    } else if (is("naaz", 1)) {
        st.unit[int(UnitType::Mech)] = 1.6f;
    } else if (is("xxcha", 0)) {
        // REVISIT (the Xxcha review, checkpoint 2, 90 forced games each; base 11 wins / 6.98 VP): Diplomatic Corps 9 / 6.79 -
        // deals 17.3 a game vs 15.2 with Shell Defense; "votes to stop wars" isn't measured. Shell Defense 15 / 7.13 - PDS
        // placed 268 vs 251, space attacks 1.9 vs 2.1 a game - small (Competitive damps unit likings).
        st.aggression *= 0.8f;
        st.peaceDeals += 1.f;
        st.dealRate *= 1.3f;
    } else if (is("xxcha", 1)) {
        st.pdsPref += 1.5f;
        st.farPenalty += 0.3f;
    } else if (is("letnev", 0)) {
        // REVISIT (the Letnev review, checkpoint 2, 90 forced games each): Iron Barons research Dreadnought II more (57 games
        // vs 45, round 3.7 vs 4.0) but build as many dreadnoughts (3.1 a game vs 3.0) - the liking is damped to 1.35 on
        // Competitive, under the 1.4 bar. War Bankers lend almost never (3 loans in 90 games) and hoard no visible extra
        // trade goods (Munitions Reserves rerolls 246 vs 242).
        st.unit[int(UnitType::Dreadnought)] = 2.f;
        st.techPref[0] = "dn2";
    } else if (is("letnev", 1)) {
        st.tgKeep += 2;
        st.lend += 1.f;
    } else if (is("jolnar", 0)) {
        // REVISIT (the Jol-Nar review, checkpoint 2, 90 forced games each; base 12 wins / 6.93 VP): Ivory Tower 12 / 6.92 -
        // 7.3 technologies a game (7.4), space attacks 2.6 (2.7): "research first" doesn't research more (the bots already
        // take every research they can afford); Arms Dealers 13 / 6.92 - deals 13.5 a game either way, no technology-for-
        // goods deals exist to make
        st.research *= 1.4f;
        st.aggression *= 0.7f;
    } else if (is("jolnar", 1)) {
        st.dealRate *= 1.3f;
        st.noteMult *= 0.8f;
    } else if (is("ghost", 0)) {  // Wormhole Weavers
        // REVISIT (the Creuss checkpoint 2, 90 forced games; base 6 / 6.03): 7 / 6.11; Phantom Raiders 6 / 5.96 - no clear effect
        st.aggression *= 1.1f;
        if (aiTune("weavetech", 1.f) > 0.f) st.techPref[0] = "wg";  // (0.59.0: Wormhole Generator early - the doors it strikes through)
    } else if (is("ghost", 1)) {
        st.aggression *= 1.2f;
        st.retreatOdds = std::max(st.retreatOdds, 0.4f);
    } else if (is("winnu", 0)) {
        // REVISIT (the Winnu review, checkpoint 2, 90 forced games each; base 4 wins / 6.10 VP): Heirs of Lazax 5 / 6.07 takes
        // Mecatol Rex in 20 games (Old Diplomats 19) - the doubled liking doesn't show; Old Diplomats 3 / 6.17 gives
        // Acquiescence away 3 times (Heirs 5) and makes as many vote deals (2 / 2) - neither trait does what it says.
        st.mecatol *= 2.f;
    } else if (is("winnu", 1)) {
        st.noteMult *= 0.7f;
        st.dealRate *= 1.2f;
    } else if (is("nomad", 0)) {
        // REVISIT (the Nomad review, checkpoint 2, 90 forced games each; base 10 wins / 7.12 VP): Drifters 12 / 7.11 - moves
        // 19.6 a game vs 19.5, space attacks 3.9 vs 4.0: near-cosmetic; Mercenaries 8 / 7.03 - deals 15.8 vs 15.6, notes or
        // other items given 1.19 vs 1.18: near-cosmetic (it never sold The Cavalry - knob cavalrysell)
        st.homeGuard = std::max(0, st.homeGuard - 1);
        st.aggression *= 1.1f;
    } else if (is("nomad", 1)) {
        st.tgKeep += 1;
        st.noteMult *= 0.8f;
        st.dealRate *= 1.2f;
    } else if (is("keleres", 0)) {  // Internal Affairs: promise breakers and aggressors are its targets
        for (int q = 0; q < g.numPlayers && q < 8; ++q) {
            if (q == p || g.players[q].eliminated) continue;
            int offences = g.players[q].promisesBroken;
            for (int r = 0; r < g.numPlayers; ++r)
                if (r != q && r != p && ((g.hostile >> (q * 8 + r)) & 1)) ++offences;
            st.vs[q] *= 1.f + 0.12f * float(std::min(offences, 4));
        }
        st.peaceDeals += 0.5f;
        st.keepPromise = std::max(st.keepPromise, 0.95f);
    } else if (is("keleres", 1)) {  // Gavel of the Council (Law's Order and votes: ai_faction / ai_cards)
        st.mecatol *= 1.3f;
        st.card[2] += 1.f;  // Politics
        st.techPref[0] = "executiveorder";
    }
    // (0.87.0) Black Ops (Qhet): 3 of a player's control tokens on their sheet buy a reward after a win against them as the attacker
    // (knob qhbo: the weight; 0 off)
    if (brQhet(g, p) && aiTune("qhbo", 1.f) > 0.f)
        for (int q = 0; q < g.numPlayers && q < 8; ++q)
            if (q != p && qhetTokensOf(g, p, q) >= 3) st.vs[q] *= 1.f + 0.25f * aiTune("qhbo", 1.f);
    // (the Ral Nel review, checkpoint 2 - switch rnmech, test: 0.07 mechs a game - Alarum 0.23)
    if (isFaction(g, p, "ralnel") && aiTune("rnmech", 0.f) > 0.f)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("rnmech", 0.f));
    // (the Deepwrought review, checkpoint 2 - switch dwmech, test: 0.11 mechs a game - Eanautic 3 times in 180 games; with it
    // 3.4 a game and 70 of 180 wins vs 53. ON - owner 2026-11-14: "if something is working for the Deepwrought to win more,
    // we should look into why" at the balancing pass; dwmech=0 turns it off)
    if (isFaction(g, p, "deepwrought") && aiTune("dwmech", 1.6f) > 0.f)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("dwmech", 1.6f));
    // (the Khrask review, checkpoint 2 - test switch khmech, OFF: 0.07 mechs a game, the Megalith in 0.2 first rounds of ground combat;
    // at 1.6 nothing changes (the production list never reaches the mech), at 3: 2.8 mechs a game, Megalith 0.58 first rounds, 24 / 7.51
    // against 23 / 7.62 - no gain: Megalith holds planets the Khrask rarely need to hold, and mechs cost Garden Worlds its +1)
    if (isFaction(g, p, "khrask") && aiTune("khmech", 0.f) > 0.f)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("khmech", 0.f));
    // (the Cheiran review, checkpoint 2 - test switch chmech, OFF: no effect - 19 / 7.04 and 2.59 mechs a game either way) the
    // strategy guide: "Spread mechs (which count as structures) to
    // make every planet a Brood Pod trigger and a Lithodax bonus zone" - and 4 structures outside home unlock Spc. Phquaiset
    if (isFaction(g, p, "cheiran") && aiTune("chmech", 0.f) > 0.f)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("chmech", 0.f));
    // (the Myko-Mentori review, checkpoint 2 - test switch mkdock) every Myko-Mentori space dock is +1 commodity value (Necrophage)
    // and a Mycelium Ring produces its planet's resources + 2 / + 5: Construction for a dock out on the board
    if (isFaction(g, p, "mykomentori") && aiTune("mkdock", 0.f) > 0.f) st.card[3] += 0.8f;
    // (the Roh'Dhna review, checkpoint 2 - test switch rhcons) Industrious: a space dock placed where no other player's ships are can be
    // swapped for a war sun for 6 resources - Construction (a dock out on the board) is the way to it. REVISIT (checkpoint 2, 90 forced games
    // each, +1): 9 wins / 6.66 VP against 8 / 6.68, second sample 12 / 7.06 against 13 / 6.98 - no gain, off
    if (isFaction(g, p, "rohdhna") && aiTune("rhcons", 0.f) > 0.f) st.card[3] += aiTune("rhcons", 0.f);
    // (balance pass 0.66.0 - test knobs zrmech / cymech / rhmech; above 2.15 at Competitive - competitiveDamp keeps 35%, 1.6 left
    // every game unchanged) mechs as favourite units, as dwmech did for the Deepwrought (29% -> 39% of their games): the Zealots'
    // Templar (+1 for each faction technology of the opponent; 0 built in 45 games), the Cymiae's Revenant (repairs every ground
    // round when alone), the Roh'Dhna's Autofabricator. REVISIT (2.5, 360 games each): Zealots 35 wins / 6.38 VP against 31 / 6.39
    // - not clear; Cymiae (with cyauto 3) 38 / 6.56 against 44 / 6.60 - no gain; Roh'Dhna (540 games) 58 / 6.71 against 65 / 6.65 -
    // worse in the third sample (18 against 26)
    {
        float m = 0.f;
        if (isFaction(g, p, "zealots")) m = aiTune("zrmech", 0.f);
        else if (isFaction(g, p, "cymiae")) m = aiTune("cymech", 0.f);
        else if (isFaction(g, p, "rohdhna")) m = aiTune("rhmech", 0.f);
        if (m > 0.f) st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], m);
    }
    // (the Tnelis review, checkpoint 2 - test switch tnimp) Plausible Deniability + Information Brokers: every secret drawn is 2 to pick
    // from and they hold 1 more - Imperial (a secret from its primary or secondary) is worth more to them. REVISIT (checkpoint 2, 90 forced
    // games each, +1): 12 wins / 7.07 VP against 11 / 7.01, second sample 9 / 6.63 against 11 / 6.83 - not clear in both, off
    if (isFaction(g, p, "tnelis") && aiTune("tnimp", 0.f) > 0.f) st.card[7] += aiTune("tnimp", 0.f);
    // (the Vaden review, checkpoint 2 - test switch vdmech) the Collector: 1 infantry for each token at the end of every ground combat round -
    // 0.1 mechs built a game. REVISIT (checkpoint 2, 90 forced games each, 1.4): the games came out identical (17 / 7.73 and 20 / 7.54) - the
    // preference never decided a build; off
    // (the Vaylerian review, checkpoint 2 - test switch vyflag) Lost Cause: an opponent can't retreat to one system, and with no way out the
    // Raiders' hits go to their non-fighter ships - used in 0.33-0.38 of their games. REVISIT (checkpoint 2, 90 forced games each, 1.4): the
    // games came out identical (18 / 7.04 and 15 / 7.11) - the preference never decided a build; off
    if (isFaction(g, p, "vaylerian") && aiTune("vyflag", 0.f) > 0.f)
        st.unit[int(UnitType::Flagship)] = std::max(st.unit[int(UnitType::Flagship)], aiTune("vyflag", 0.f));
    // (the Creuss / Firmament checkpoint 2 - test switches crexpand / fmexpand, OFF) both have a weak home (Creuss 4/2, the Firmament 3/3) -
    // expansion worth more in rounds 1-3. REVISIT (90 forced games each, x1.2): Creuss 4 / 5.96 against 6 / 6.03, second sample 7 / 6.21
    // against 7 / 6.19; Firmament 6 / 6.51 against 6 / 6.52, second sample 4 / 6.41 against 5 / 6.46 - no gain
    if (g.round <= 3 && isFaction(g, p, "ghost") && aiTune("crexpand", 0.f) > 0.f) st.expansion *= aiTune("crexpand", 0.f);
    if (g.round <= 3 && isFaction(g, p, "firmament") && aiTune("fmexpand", 0.f) > 0.f) st.expansion *= aiTune("fmexpand", 0.f);
    // (the Sardakk checkpoint 2 - test switch sdtech, OFF) the strategy guide: "Technology early is good because you start with nothing" -
    // Technology worth more to them in rounds 1-2. REVISIT (90 forced games each, +1.5): 11 / 7.32 against 14 / 7.41, second sample 15 /
    // 6.80 against 15 / 6.77 - no gain
    if (isFaction(g, p, "sardakk") && aiTune("sdtech", 0.f) > 0.f && g.round <= 2) st.card[6] += aiTune("sdtech", 0.f);
    // (the Zelian review, checkpoint 2 - test switch zlmech) the Collider (a mech in space removes 1 unit on a planet at the start of an
    // invasion) - 0.04-0.13 mechs built a game (their mechs come from Zelian A: ~3.8 a game). REVISIT (checkpoint 2, 90 forced games each,
    // 1.4): the games came out identical (19 / 7.51 and 14 / 6.93) - the preference never decided a build; off
    if (isFaction(g, p, "zelian") && aiTune("zlmech", 0.f) > 0.f)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("zlmech", 0.f));
    if (isFaction(g, p, "vaden") && aiTune("vdmech", 0.f) > 0.f)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("vdmech", 0.f));
    // (the Last Bastion review, checkpoint 2 - switch bastionmech, test: 0.14 mechs a game - A3 Valiance once in 90 games)
    if (isFaction(g, p, "bastion") && aiTune("bastionmech", 0.f) > 0.f)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("bastionmech", 0.f));
    if (false) {
    } else if (is("bastion", 0)) {  // Phoenix Banner: small sure fights for galvanize tokens
        st.smallFights *= 1.4f;
        st.minOdds -= 0.05f;
    } else if (is("bastion", 1)) {  // Liberator: infantry for Liberate; protection for neighbours
        // REVISIT (the Last Bastion review, checkpoint 2, 90 forced games each; base 16 wins / 7.33 VP): Liberator 12 / 7.12 -
        // Liberate readies 4.2 a game (4.3), infantry placed 3.5 (3.6): the landings don't grow to the planet's resources (the
        // planner lands what the fight needs); Phoenix Banner 18 / 7.57 - space attacks 3.9 a game (3.5), Phoenix Standard 4.1
        // (3.6): it does what it says
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.5f);
        st.peaceDeals += 0.4f;
    } else if (is("ralnel", 0)) {  // Last Gecko Out (passing late: ai.cpp)
        // REVISIT (the Ral Nel review, checkpoint 2 - 90 games forced): Data Skimmer 5.43 a game vs 5.39, Director Nel 0.96 vs
        // 0.94 - every Ral Nel bot is already last to pass most rounds, so the trait barely shows; 18 wins / 7.57 VP vs 19 / 7.40
        st.tgKeep += 1;
    } else if (is("ralnel", 1)) {  // Skittering Ring: small groups everywhere
        // REVISIT (the Ral Nel review, checkpoint 2 - 90 games forced): Survival Instinct 1.64 ships a game vs 1.92 - the small
        // groups don't sit next to the fights it should rush into; 17 wins / 7.30 VP vs 19 / 7.40
        st.pres *= 1.3f;
        st.bigFights *= 0.85f;
        st.unit[int(UnitType::Destroyer)] = std::max(st.unit[int(UnitType::Destroyer)], 1.3f);
    } else if (is("crimson", 0)) {  // Empty House: no home guard, all forward
        // REVISIT (the Crimson checkpoint 2, 90 forced games, with the starting breakthrough; base 10 / 6.88): 14 / 7.19 - better, not
        // tested on a second sample; Quiet Breaches 8 / 6.64 - worse
        st.homeGuard = 0;
        st.aggression *= 1.1f;
        st.unit[int(UnitType::Destroyer)] = std::max(st.unit[int(UnitType::Destroyer)], 1.3f);
    } else if (is("crimson", 1)) {  // Quiet Breaches (ai_te: inactive breaches, our own closed)
        st.aggression *= 0.95f;
    } else if (is("deepwrought", 0)) {  // Visiting Scholar (ai_te: coexist unless sure to win)
        st.aggression *= 0.9f;
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.3f);
    } else if (is("deepwrought", 1)) {  // Library Card (ai_te: Visionaria Select, Radical Advancement)
        // REVISIT (the Deepwrought review, checkpoint 2 - 90 games forced): Radical Advancement 3.71 a game vs 3.60, Visionaria
        // Select 3.58 vs 3.58 - every Deepwrought bot already climbs and opens the library at each chance, so the trait barely
        // shows; 30 wins / 7.98 VP vs 32 / 8.17
        st.research *= 1.2f;
    } else if (is("firmament", 0) || is("obsidian", 0)) {  // Puppet Master: courts its neighbours (ai_deals bestProposal)
        // REVISIT (the Firmament checkpoint 2, 90 forced games; base 6 / 6.52): 5 / 6.63; Coup Clock 9 / 6.59 - no clear effect
        if (aiTune("puppetold", 0.f) > 0.f) {  // (test only: the trait before the owner's 2026-11-11 review)
            st.dealRate *= 1.3f;
            st.pres *= 1.15f;
        }
    } else if (is("firmament", 1) || is("obsidian", 1)) {  // Coup Clock (ai_te: The Sowing, the coup at 2 plots / round 3)
        if (aiTune("coupclock", 1.f) <= 0.f) st.tgKeep += 1;  // (test only: the old trait kept a trade good more)
    } else if (is("kortali", 0)) {  // Exhausted Prey (Ruthless)
        st.aggression *= 1.15f;
        st.unit[int(UnitType::Dreadnought)] = std::max(st.unit[int(UnitType::Dreadnought)], 1.4f);
    } else if (is("kortali", 1)) {  // Zealot's Banner: leaves Warfare to others
        st.card[5] -= 1.5f;
        st.card[0] += 0.5f;
    } else if (is("vaylerian", 0)) {  // Corsair Code: small fights, raiders
        // REVISIT (the Vaylerian review, checkpoint 2, 90 forced games; base 18 / 7.04): 16 / 7.22 - no clear effect
        st.smallFights *= 1.3f;
        st.unit[int(UnitType::Cruiser)] = std::max(st.unit[int(UnitType::Cruiser)], 1.8f);
    } else if (is("vaylerian", 1)) {  // Card Sharp (ai_ds: Scour on cheaper planets)
        // REVISIT (checkpoint 2, 90 forced games): 21 / 7.17 - a little better, not clear
        st.card[2] += 1.f;
    } else if (is("lanefir", 0)) {  // Grave Robber
        st.expansion *= 1.15f;
        st.smallFights *= 1.15f;
    } else if (is("lanefir", 1)) {  // Iconoclast Scholar (ai_ds: Troubadour)
        st.research *= 1.15f;
    } else if (is("kyro", 0)) {  // Patient Plague: Politics for Contagion
        st.card[2] += 1.5f;
    } else if (is("kyro", 1)) {  // Pale Rider (ai_ds: Silas Deriga, Kyro Rider)
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.5f);
    } else if (is("cheiran", 0)) {  // Hive Bastion
        // REVISIT (the Cheiran review, checkpoint 2, 90 forced games; base 19 / 7.04): 19 / 6.94 - PDS 1.52 a game vs 1.44,
        // mechs 2.54 vs 2.59: the mechs "on everything it holds" don't come
        st.pdsPref += 1.f;
        st.homeGuard += 1;
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], 1.4f);
    } else if (is("cheiran", 1)) {  // Moulting Season: defender
        // REVISIT (the Cheiran review, checkpoint 2, 90 forced games): 19 / 7.16 - dreadnoughts 3.11 a game vs 3.01, but space
        // attacks 3.43 vs 3.07 (attacked 3.71 vs 3.61): it doesn't wait for the enemy to come
        st.aggression *= 0.85f;
        st.unit[int(UnitType::Dreadnought)] = std::max(st.unit[int(UnitType::Dreadnought)], 1.5f);
    } else if (is("celdauri", 0)) {  // Merchant Princes
        // REVISIT (the Celdauri review, checkpoint 2, 90 forced games; base 12 / 7.16): 12 / 7.16 - deals 15.1 a game vs 14.9;
        // it never sells its Trade Alliance (the tasell switch tried it for every Celdauri bot: 9 / 6.98)
        st.dealRate *= 1.3f;
    } else if (is("celdauri", 1)) {  // Dock Barons
        // REVISIT (the Celdauri review, checkpoint 2, 90 forced games): 14 / 7.24 - Construction taken 63 vs 60, docks built
        // 0.77 a game vs 0.72; George Nobin "every turn it can" is every Celdauri bot's habit already
        st.card[3] += 1.f;
    } else if (is("khrask", 0)) {  // Stone Garden
        // REVISIT (the Khrask review, checkpoint 2, 90 forced games; base 23 / 7.62): 22 / 7.59 - no clear effect
        st.unit[int(UnitType::Infantry)] = std::min(st.unit[int(UnitType::Infantry)], 0.7f);
        st.pdsPref += 1.f;
    } else if (is("khrask", 1)) {  // Crystal Bloc
        // REVISIT (the Khrask review, checkpoint 2, 90 forced games; base 23 / 7.62): 25 / 7.72 - no clear effect
        st.card[2] += 1.f;
        st.dealRate *= 1.15f;
    } else if (is("zealots", 0)) {  // Relic Hunters
        // REVISIT (the Zealots review, checkpoint 2, 90 forced games; base 9 / 6.41): 10 / 6.46 - no clear effect
        st.research *= 1.2f;
        st.expansion *= 1.1f;
    } else if (is("zealots", 1)) {  // Last Word
        // REVISIT (checkpoint 2, 90 forced games): 9 / 6.47 - no clear effect
        st.card[2] += 1.f;
    } else if (is("zelian", 0)) {  // Purifier's Zeal
        // REVISIT (the Zelian review, checkpoint 2, 90 forced games; base 19 / 7.51): 18 / 7.61 - no clear effect
        st.aggression *= 1.15f;
        st.smallFights *= 1.2f;
    } else if (is("zelian", 1)) {  // Hammerfall
        // REVISIT (checkpoint 2, 90 forced games): 17 / 7.53 - no clear effect
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.6f);
        st.techPref[0] = "inf2";
    } else if (is("rohdhna", 0)) {  // Foundry Lords
        // REVISIT (the Roh'Dhna review, checkpoint 2, 90 forced games): 12 wins / 6.82 VP against 8 / 6.68 - a little better, not clear
        st.unit[int(UnitType::WarSun)] = std::max(st.unit[int(UnitType::WarSun)], 2.5f);
        st.card[3] += 1.f;
    } else if (is("rohdhna", 1)) {  // Scrap Economy
        // REVISIT (checkpoint 2, 90 forced games): 8 / 6.40 against 8 / 6.68 - weaker on VP
        st.tgKeep += 1;
        st.dealRate *= 1.1f;
    } else if (is("tnelis", 0)) {  // Shadow Brokers
        // REVISIT (the Tnelis review, checkpoint 2, 90 forced games; base 11 / 7.01): 13 / 7.00 - a little better, not clear
        st.card[7] += 1.5f;
    } else if (is("tnelis", 1)) {  // Runner Fleets
        // REVISIT (checkpoint 2, 90 forced games): 10 / 6.91 - no clear effect
        st.unit[int(UnitType::Destroyer)] = std::max(st.unit[int(UnitType::Destroyer)], 1.8f);
        st.smallFights *= 1.2f;
    } else if (is("kolume", 0)) {  // Silent Gunners
        st.aggression *= 1.1f;
        st.unit[int(UnitType::Dreadnought)] = std::max(st.unit[int(UnitType::Dreadnought)], 1.4f);
    } else if (is("kolume", 1)) {  // Patient Order
        st.research *= 1.15f;
        st.card[0] += 1.f;
    } else if (is("bentor", 0)) {  // Map Collectors
        // REVISIT (the Bentor review, checkpoint 2, 90 forced games; base 12 / 6.70): 11 / 6.71 - explorations 15.3 a game vs
        // 15.2, docks built 1.09 vs 1.04 (damped on Competitive): barely what it says.
        st.explore += 1.f;
        st.expansion *= 1.15f;
        st.card[3] += 0.5f;
    } else if (is("bentor", 1)) {  // Company Store
        // REVISIT (the Bentor review, checkpoint 2, 90 forced games): 13 / 6.70 - deals 16.7 a game vs 16.6; Mgur never goes to
        // another player ("lends a hand with Mgur's dividends" isn't done).
        st.dealRate *= 1.25f;
        st.card[4] += 0.5f;
    } else if (is("dihmohn", 0)) {  // Grand Armada
        // REVISIT (the Dih-Mohn review, checkpoint 2, 90 forced games; base 12 / 6.51): 12 / 6.51 - destroyers 4.5 a game vs
        // 4.8: at Competitive the preference is damped below the "favourite unit" bar (1.4)
        st.unit[int(UnitType::Destroyer)] = std::max(st.unit[int(UnitType::Destroyer)], 1.8f);
        st.bigFights *= 1.15f;
    } else if (is("dihmohn", 1)) {  // Pressgangs (ai_ds: Impressment Programs)
        // REVISIT (the Dih-Mohn review, checkpoint 2, 90 forced games): 8 / 6.54 - Impressment ships 4.2 a game vs 3.6,
        // its action 2.1 vs 1.9: more ships from exploring, no gain
        st.explore += 1.f;
        st.techPref[0] = "dsdihmy";
    } else if (is("florzen", 0)) {  // Swarm Lords
        st.unit[int(UnitType::Fighter)] = std::max(st.unit[int(UnitType::Fighter)], 1.8f);
        st.unit[int(UnitType::Carrier)] = std::max(st.unit[int(UnitType::Carrier)], 1.3f);
    } else if (is("florzen", 1)) {  // Extortionists (ai_ds: Blackmail Programs)
        st.techPref[0] = "dsflorg";
        st.spoiler += 0.5f;
    } else if (is("gledge", 0)) {  // Deep Core Miners (the Gledge review, checkpoint 2: forced 13 wins / 6.69 VP of 90, unforced 15 / 6.76 - REVISIT)
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], 1.8f);
        st.tgKeep += 1;
    } else if (is("gledge", 1)) {  // Platform Builders (the Gledge review, checkpoint 2: forced 10 / 6.64 - no clear effect, REVISIT)
        st.pdsPref += 1.5f;
        st.card[3] += 1.f;
    } else if (is("augers", 0)) {  // Foresight
        // REVISIT (the Augurs review, checkpoint 2, 90 forced games; base 13 / 6.99): forced 10 / 6.82 - Imperial taken 89 times
        // vs 85 (the liking is damped on Competitive). "Plans for the objective it knows is coming next" is now done for every
        // Augurs bot (ai_goals knob foresight = 2, owner's go 2026-11-14), so this trait is the Imperial liking only.
        st.card[7] += 1.f;
    } else if (is("augers", 1)) {  // Data Brokers (ai_ds: Sentient Datapool)
        // (the Augurs review, checkpoint 2: forced 15 / 7.31 - Sentient Datapool used 66 times vs 50: does what it says)
        st.tgKeep += 2;
        st.research *= 1.15f;
    } else if (is("kjalengard", 0)) {  // Saga Seekers
        st.aggression *= 1.2f;
        st.smallFights *= 1.25f;
    } else if (is("kjalengard", 1)) {  // Shield Wall
        st.unit[int(UnitType::Carrier)] = std::max(st.unit[int(UnitType::Carrier)], 1.5f);
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.4f);
    } else if (is("kollecc", 0)) {  // Hidden Hand (ai_ds: Cloaked Fleets / Shroud of Lith)
        st.aggression *= 1.1f;
        st.unit[int(UnitType::Cruiser)] = std::max(st.unit[int(UnitType::Cruiser)], 1.4f);
    } else if (is("kollecc", 1)) {  // Relic Collectors
        st.explore += 1.f;
        st.techPref[0] = "dskolly";
    } else if (is("mortheus", 0)) {  // Mirror Wall
        st.aggression *= 0.9f;
        st.homeGuard += 1;
    } else if (is("mortheus", 1)) {  // Void Foundries
        st.techPref[0] = "dsmorty";
        st.pres *= 1.15f;
    } else if (is("vaden", 0)) {  // Loan Sharks
        // REVISIT (the Vaden review, checkpoint 2, 90 forced games): 18 wins / 7.73 VP against 17 / 7.73 - no clear effect
        st.card[4] += 0.8f;
        st.card[6] += 0.5f;
    } else if (is("vaden", 1)) {  // Gold Engines
        // REVISIT (checkpoint 2, 90 forced games): 16 / 7.60 against 17 / 7.73 - no clear effect
        st.tgKeep += 2;
    } else if (is("cymiae", 0)) {  // Card Hoarders
        // REVISIT (the Cymiae review, checkpoint 2, 90 forced games; base 9 / 6.23): 8 / 6.13 - Politics taken 54 times vs 50,
        // action cards played 16.6 a game vs 16.6: the hand doesn't change
        st.card[2] += 1.f;
    } else if (is("cymiae", 1)) {  // Undying Horde
        // REVISIT (the Cymiae review, checkpoint 2, 90 forced games): 8 / 6.21 - infantry built 14.1 a game vs 13.5, Unholy II
        // returns 1.6 vs 1.5: a little more infantry, no gain
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.7f);
    } else if (is("nivyn", 0)) {  // Rift Riders
        // REVISIT (the Nivyn review, checkpoint 2, 90 forced games): 15 wins / 7.41 VP against 14 / 7.47 - no clear effect
        st.anomaly += 1.f;
    } else if (is("nivyn", 1)) {  // Wound Keepers
        // REVISIT (checkpoint 2, 90 forced games): 8 wins / 7.34 VP against 14 / 7.47 - the home guard keeps the fleet back; weaker
        st.homeGuard += 1;
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], 1.4f);
    } else if (is("olradin", 0)) {  // Popular Front
        // REVISIT (the Olradin review, checkpoint 2, 90 forced games): 18 wins / 7.23 VP against 19 / 7.32 - no clear effect
        st.expansion *= 1.15f;
    } else if (is("olradin", 1)) {  // Council Hall
        // REVISIT (checkpoint 2, 90 forced games): 21 / 7.34 against 19 / 7.32 - no clear effect
        st.card[2] += 1.f;
    } else if (is("freesystems", 0)) {  // Liberators (ai_ds: Rally to the Cause, Liberator)
        st.expansion *= 1.15f;
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], 1.3f);
    } else if (is("freesystems", 1)) {  // Diplomatic Corps
        st.card[2] += 0.8f;
        st.techPref[0] = "dsfreeg";
    } else if (is("edyn", 0)) {  // Sigil Wardens
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], 1.6f);
        st.anomaly += 0.5f;
    } else if (is("edyn", 1)) {  // Oracles
        st.card[2] += 0.8f;
        st.card[7] += 0.6f;
    } else if (is("nokar", 0)) {  // Privateers (ai_ds: Hired Guns)
        // REVISIT (the Nokar review, checkpoint 2, 90 forced games): 16 wins / 7.23 VP against 15 / 7.17 - no clear effect
        st.unit[int(UnitType::Destroyer)] = std::max(st.unit[int(UnitType::Destroyer)], 1.8f);
    } else if (is("nokar", 1)) {  // Mercenary Admiralty
        // REVISIT (checkpoint 2, 90 forced games): 14 wins / 7.11 VP against 15 / 7.17 - no clear effect
        st.aggression *= 1.1f;
        st.unit[int(UnitType::Destroyer)] = std::max(st.unit[int(UnitType::Destroyer)], 1.5f);
    } else if (is("axis", 0)) {  // War Profiteers (ai_deals: Axis Orders for trade goods)
        // REVISIT (the Axis review, checkpoint 2, 90 forced games; base 14 / 7.30): 13 / 7.23 - deals with Axis Orders 14.9 a game
        // vs 15.1, Trade 120 picks vs 117: every Axis bot already sells its orders to everyone (ai_deals), so the trait is a
        // Trade liking only (damped on Competitive).
        st.card[4] += 1.f;
    } else if (is("axis", 1)) {  // Shipyards
        // REVISIT (the Axis review, checkpoint 2, 90 forced games): 13 / 7.31 - Construction 54 vs 47, dreadnoughts 167 vs 161;
        // "with Industry Secrets in its customers' hands" isn't done: selling it (ai_deals knob secretsale) lost games, left off.
        st.card[3] += 0.8f;
        st.unit[int(UnitType::Dreadnought)] = std::max(st.unit[int(UnitType::Dreadnought)], 1.4f);
    } else if (is("mykomentori", 0)) {  // Fungal Bloom (Mycelium Ring)
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.6f);
    } else if (is("mykomentori", 1)) {  // Seers (ai_ds: Divination)
        st.homeGuard += 1;
    } else if (is("ghemina", 0)) {  // Twin Raiders (the Ghemina review, checkpoint 2: forced 13 wins / 7.18 VP of 90, unforced 11 / 7.10 - REVISIT)
        st.aggression *= 1.15f;
        st.unit[int(UnitType::Flagship)] = std::max(st.unit[int(UnitType::Flagship)], 1.5f);
    } else if (is("ghemina", 1)) {  // Plunderers (the Ghemina review, checkpoint 2: forced 11 / 7.10 - no clear effect, REVISIT)
        st.smallFights *= 1.2f;
    } else if (is("veldyr", 0)) {  // Board of Directors (ai_ds: Targeted Acquisition)
        // REVISIT (the Veldyr review, checkpoint 2, 90 forced games; base 21 / 7.36): 21 / 7.31 - no clear effect
        st.card[4] += 0.6f;
    } else if (is("veldyr", 1)) {  // Lancer Line
        // REVISIT (checkpoint 2, 90 forced games): 21 / 7.38 - no clear effect
        st.unit[int(UnitType::Dreadnought)] = std::max(st.unit[int(UnitType::Dreadnought)], 1.6f);
    } else if (is("lizho", 0)) {  // Trapmasters
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.3f);
    } else if (is("lizho", 1)) {  // Bomber Wings
        st.unit[int(UnitType::Fighter)] = std::max(st.unit[int(UnitType::Fighter)], 1.7f);
    } else if (is("mirveda", 0)) {  // Flying Batteries
        st.unit[int(UnitType::PDS)] = std::max(st.unit[int(UnitType::PDS)], 1.5f);
    } else if (is("mirveda", 1)) {  // Drone Carriers
        st.unit[int(UnitType::Carrier)] = std::max(st.unit[int(UnitType::Carrier)], 1.4f);
        st.unit[int(UnitType::Fighter)] = std::max(st.unit[int(UnitType::Fighter)], 1.5f);
    } else if (is("ghoti", 0)) {  // Wandering Court (the Ghoti review, checkpoint 2: forced 14 wins / 6.74 VP of 90, unforced 14 / 6.72 - REVISIT)
        st.aggression *= 1.05f;
    } else if (is("ghoti", 1)) {  // Deep Void (the Ghoti review, checkpoint 2: forced 12 / 6.78 - no clear effect, REVISIT)
        st.expansion *= 1.15f;
    } else if (is("atokera", 0)) {  // (0.83.0) Living Foundries (Synthesis: each readied planet produces)
        st.expansion *= 1.1f;
        st.unit[int(UnitType::Cruiser)] = std::max(st.unit[int(UnitType::Cruiser)], 1.3f);
    } else if (is("atokera", 1)) {  // (0.83.0) Voice of the Council (Ordagka, Magruda, Mirrorshard II)
        st.card[2] += 0.6f;
    } else if (is("belkosea", 0)) {  // (0.84.0) Arms Race (Classified Developments: superweapons first)
        st.card[6] += 0.3f;
        st.aggression *= 1.05f;
    } else if (is("belkosea", 1)) {  // (0.84.0) Wyvern Wings
        st.unit[int(UnitType::Fighter)] = std::max(st.unit[int(UnitType::Fighter)], 1.5f);
        st.unit[int(UnitType::Carrier)] = std::max(st.unit[int(UnitType::Carrier)], 1.3f);
    } else if (is("pharadn", 0)) {  // (0.85.0) Tomb Raiders (Ancient Empire: a tomb opened = 2 captured infantry)
        st.expansion *= 1.15f;
    } else if (is("pharadn", 1)) {  // (0.85.0) Endless Legion (Immortal: their fallen infantry are captured again)
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.4f);
        st.aggression *= 1.05f;
    } else if (is("qhet", 0)) {  // (0.87.0) Shock Doctrine (Black Ops, Ghaist Asmora: winning combats pays)
        st.aggression *= 1.1f;
        st.unit[int(UnitType::Cruiser)] = std::max(st.unit[int(UnitType::Cruiser)], 1.3f);
    } else if (is("qhet", 1)) {  // (0.87.0) Commando Raids (Commandos: no space cannon against them; Tempest Squads)
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.4f);
        st.expansion *= 1.1f;
    } else if (is("uydai", 0)) {  // (0.88.0) Foretold Path (Prescience: a strategic action planned; tokens for the Starlit Path)
        st.card[0] += 0.4f;
        st.card[6] += 0.3f;
    } else if (is("uydai", 1)) {  // (0.88.0) Desert Legion (Messiah Protocols, Narrow Way, Death Commandos)
        st.unit[int(UnitType::Infantry)] = std::max(st.unit[int(UnitType::Infantry)], 1.4f);
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], 1.2f);
        st.expansion *= 1.05f;
    }
    // test switch dmnflag (the Dih-Mohn review, checkpoint 2: off) - the guide: "Get Maximus out early; it produces wherever your
    // fleet goes" (the flagship was built in 43% of games): the flagship a favourite unit (built first once affordable). 1.8
    // did nothing at Competitive (competitiveDamp: 1 + 0.8 x .35 < 1.4); 2.5 - built in 74% of games, VP 6.51 -> 6.34 and
    // fresh seeds 6.58 -> 6.48: off
    // (the Veldyr review, checkpoint 2 - test switch vlflag) Richtyrian: 1 more die for every round already fought - a flagship for the long
    // fights. REVISIT (checkpoint 2, 90 forced games each, 1.4): the games came out identical (21 / 7.36 and 22 / 7.58) - the preference
    // never decided a build; off
    if (aiTune("vlflag", 0.f) > 0.f && fac(g, p, "veldyr"))
        st.unit[int(UnitType::Flagship)] = std::max(st.unit[int(UnitType::Flagship)], aiTune("vlflag", 0.f));
    if (aiTune("dmnflag", 0.f) > 0.f && fac(g, p, "dihmohn"))
        st.unit[int(UnitType::Flagship)] = std::max(st.unit[int(UnitType::Flagship)], aiTune("dmnflag", 0.f));  // (before the damping)
    // test switch flzmech (the Florzen review, checkpoint 2: off) - the Privateer (paid with influence) was built in 4 of 90
    // games: the mech a favourite unit
    if (aiTune("flzmech", 0.f) > 0.f && fac(g, p, "florzen"))
        st.unit[int(UnitType::Mech)] = std::max(st.unit[int(UnitType::Mech)], aiTune("flzmech", 0.f));
}

// Competitive: the personality still shows in deals, grudges and betrayals, but its
// habits on the board are moved most of the way back to plain strong play.
void competitiveDamp(Style& s) {
    if (!s.on) return;
    auto toward = [](float v, float neutral, float keep) { return neutral + (v - neutral) * keep; };
    const float k = 0.35f;
    s.aggression = toward(s.aggression, 1.f, k);
    for (float& v : s.vs) v = toward(v, 1.f, 0.6f);  // grudges toward players keep more of their bite
    s.minOdds = toward(s.minOdds, 0.6f, k);
    s.expansion = std::max(1.f, toward(s.expansion, 1.f, k));
    s.farPenalty *= k;
    s.mecatol = std::max(1.f, toward(s.mecatol, 1.f, k));
    s.homeGuard = std::min(s.homeGuard, 1);
    s.stage = std::max(1.f, toward(s.stage, 1.f, k));
    s.anomaly *= k;
    s.pres = std::max(1.f, toward(s.pres, 1.f, k));
    s.smallFights = toward(s.smallFights, 1.f, k);
    s.bigFights = toward(s.bigFights, 1.f, k);
    for (float& c : s.card) c *= k;
    for (float& u : s.unit) u = toward(u, 1.f, k);
    s.research = toward(s.research, 1.f, k);
    s.pdsPref *= k;
    s.tgKeep = std::min(s.tgKeep, 1);
    s.dealRate = std::min(s.dealRate, 1.2f);
}

Style compute(const Game& g, int p) {
    Style st;
    if (!isBot(g, p)) return st;
    const Personality& pe = g.players[p].pers;
    st.on = true;
    archetype(st, g, p, Arch(pe.now >= 0 ? pe.now : pe.arch));
    if (pe.evo >= 0) evolution(st, g, p, Evo(pe.evo));
    if (pe.quirk >= 0) quirk(st, g, p, Quirk(pe.quirk));
    if (pe.fquirk >= 0) factionQuirk(st, g, p);
    // (Sardakk review, owner 2026-11-11 - test B) "pick a target early and hit it before it can develop": in rounds 2-3
    // every Sardakk bot leans on its weakest neighbour (the least fleet strength)
    if (aiTune("sardearly", 0.f) > 0.f && isFaction(g, p, "sardakk") && g.round >= 2 && g.round <= 3) {
        int best = -1, bs = 1 << 20;
        for (int q = 0; q < g.numPlayers; ++q) {
            if (q == p || g.players[q].eliminated || !areNeighbours(g, p, q)) continue;
            int str = 0;
            for (size_t s2 = 0; s2 < g.systems.size(); ++s2) str += combatStrength(g, q, int(s2), true);
            if (str < bs) bs = str, best = q;
        }
        if (best >= 0 && best < 8) st.vs[best] *= aiTune("sardearlyvs", 1.5f);
        st.aggression *= aiTune("sardearlyagg", 1.15f);
    }
    // the hidden betrayal objective
    if (pe.target >= 0) {
        st.betrayTarget = pe.target;
        st.betrayKind = pe.kind;
        st.betrayArg = pe.arg;
        const int t = pe.target;
        // how hard it pushes now (0.25.0 betrayal timing): 1 = the 0.12-0.24 strength
        const float f = std::max(0.1f, std::min(1.6f, aiBetrayUrge(g, p) / 1.5f));
        switch (Betrayal(pe.kind)) {
            case Betrayal::BreakPromise:
            case Betrayal::AttackWeakest:
            case Betrayal::TakePlanet: st.vs[t] *= 1.f + 0.6f * f; break;
            case Betrayal::RefuseOffers: st.refuseFrom[t] = true; break;
            case Betrayal::VoteAgainst: st.voteAgainst = t; break;
            case Betrayal::Kingslay:  // take Mecatol Rex from them: gather a fleet, go
                st.vs[t] *= 1.f + f;
                st.mecatol *= 1.f + 1.5f * f;
                if (f >= 0.5f) st.minOdds = std::min(st.minOdds, 0.5f);
                st.stage *= 1.f + 0.5f * f;
                st.aggression *= 1.f + 0.2f * f;
                st.unit[int(UnitType::Dreadnought)] *= 1.3f;
                st.refuseFrom[t] = true;
                // 0.43.0 (owner: "bots are still afraid to attack a fortified Mecatol - maybe have them also target that
                // player's home"): their home is a target too - its fleet sits on Mecatol Rex
                st.homeHitTarget = t;
                st.homeHit = std::max(st.homeHit, 5.f + 4.f * f);
                // 0.43.4 (owner, E8): more push when the holder is ahead on points (1 or more over everyone else)
                if (kingslayLead(g, t) >= 1) {
                    st.vs[t] *= 1.3f;
                    st.mecatol *= 1.25f;
                    st.aggression *= 1.15f;
                    st.minOdds = std::min(st.minOdds, 0.45f);
                    st.homeHit += 2.f;
                }
                break;
            default: break;
        }
    }
    // Kingslay (0.43.0): the other bots lean against the long-time holder of Mecatol Rex too - one bot alone seldom
    // breaks a fortified seat
    for (int q = 0; q < g.numPlayers; ++q) {
        const Personality& qe = g.players[size_t(q)].pers;
        if (q == p || !isBot(g, q) || qe.kind != int8_t(Betrayal::Kingslay) || qe.target < 0 || qe.target == p) continue;
        if (pe.target == qe.target && pe.kind == int8_t(Betrayal::Kingslay)) continue;
        const bool ahead = kingslayLead(g, qe.target) >= 1;  // (0.43.4, E8: a holder ahead on points draws more)
        st.vs[qe.target] *= ahead ? 1.4f : 1.25f;
        st.mecatol *= ahead ? 1.3f : 1.2f;
    }
    st.minOdds = std::max(0.35f, std::min(0.85f, st.minOdds));
    return st;
}

// 0.54.0 (owner: bots that adapt to the players' habits): what the people did in their earlier games (Game::habits,
// fixed when the game started) shapes how each bot treats their seats - how far it trusts their promises, how much
// it guards home from them, how hard it watches them. Weighs in fully from the third game remembered.
void applyHabits(Style& s, const Game& g, int p) {
    const HabitProfile& h = g.habits;
    if (h.games <= 0 || !s.on || aiTune("habits", 1.f) <= 0.f || aiLevelScale(g) <= 0.f) return;
    const float conf = std::min(1.f, float(h.games) / 3.f) * aiTune("habits", 1.f);
    const int myHome = g.players[size_t(p)].homeSystem;
    for (int q = 0; q < g.numPlayers; ++q) {
        if (q == p || !g.players[size_t(q)].human) continue;
        // an attacker (6-player bots average about half an attack on others a round): watched and answered in kind
        const float aggr = std::max(0.5f, std::min(2.f, h.attacks / 0.5f));
        s.vs[size_t(q)] *= 1.f + 0.15f * conf * (aggr - 1.f);
        // a raider of home systems: its neighbours keep one more ship at home
        const int qHome = g.players[size_t(q)].homeSystem;
        if (h.raids >= 0.5f && myHome >= 0 && qHome >= 0 && conf >= 0.5f) {  // (bots: ~0.12 a game)
            bool near = false;
            for (int x : systemsWithin(g, qHome, 3)) near = near || x == myHome;
            if (near) s.homeGuard += 1;
        }
        // a promise breaker: deals with them need more in them
        const float trust = (h.broken + 0.5f) / (h.broken + h.kept + 1.f);  // (share of promises broken)
        if (h.broken >= 0.5f && trust > 0.35f) s.biasVs[size_t(q)] += 4.f * conf * (trust - 0.35f);  // (bots: ~0.27)
        // a keeper of promises and a maker of deals: a little more welcome
        if (h.deals >= 6.f && trust < 0.2f) s.biasVs[size_t(q)] -= 0.5f * conf;
    }
    // one who sits on Mecatol Rex: the bots value contesting it more (aiMecatolHill reads the habit as well)
    if (h.mecatol >= 6.f) s.mecatol *= 1.f + 0.15f * conf;  // (bots: ~3.3 turns a game)
}

// Test only (0.55.0, the owner's final bot pass): TI4_PERSONA="2:breaker,4:camper" plays those seats like a person
// with one strong habit, to check the bots answer it and can't be farmed by it. Kinds: breaker (promises everything,
// keeps nothing), camper (sits on Mecatol Rex), spammer (offers deals all the time, re-offers after a no), turtle
// (never attacks, guards home with everything), rusher (attacks whatever it can).
}  // namespace

int aiPersona(int p) {
    static int kind[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    static const bool read = [] {
        const char* s = std::getenv("TI4_PERSONA");
        if (!s) return true;
        static const char* kNames[] = {"", "breaker", "camper", "spammer", "turtle", "rusher"};
        for (const char* c = s; *c;) {
            const int seat = *c - '0';
            const char* colon = std::strchr(c, ':');
            if (!colon) break;
            const char* end = std::strchr(colon, ',');
            const size_t len = end ? size_t(end - colon - 1) : std::strlen(colon + 1);
            for (int k = 1; k <= 5; ++k)
                if (seat >= 0 && seat < 8 && std::strlen(kNames[k]) == len && !std::strncmp(colon + 1, kNames[k], len)) kind[seat] = k;
            if (!end) break;
            c = end + 1;
        }
        return true;
    }();
    (void)read;
    return p >= 0 && p < 8 ? kind[p] : 0;
}

namespace {

void applyPersona(Style& s, const Game& g, int p) {
    switch (aiPersona(p)) {
        case 1:  // breaker
            s.keepPromise = 0.f, s.peaceDeals = std::max(s.peaceDeals, 1.f), s.allianceDeals = std::max(s.allianceDeals, 1.f);
            s.promiseSell = std::max(s.promiseSell, 1.f), s.dealRate *= 2.f, s.acceptChance = 1.f;
            break;
        case 2:  // camper
            s.mecatol *= 3.f, s.stage *= 1.5f, s.homeGuard = 0, s.unit[int(UnitType::Dreadnought)] *= 1.5f;
            break;
        case 3:  // spammer
            s.dealRate *= 4.f, s.persistent = true, s.peaceDeals = std::max(s.peaceDeals, 1.f), s.lend = std::max(s.lend, 1.f);
            break;
        case 4:  // turtle
            s.aggression *= 0.2f, s.minOdds = std::max(s.minOdds, 0.95f), s.homeGuard += 3, s.pdsPref += 3.f, s.expansion *= 0.7f;
            for (float& v : s.vs) v *= 0.3f;
            break;
        case 5:  // rusher
            s.aggression *= 2.f, s.minOdds = std::min(s.minOdds, 0.45f), s.bigFights *= 1.5f, s.smallFights *= 1.5f;
            s.neverRetreat = true;
            for (int q = 0; q < g.numPlayers; ++q)
                if (q != p) s.vs[size_t(q)] *= 1.5f;
            break;
        default: break;
    }
}

}  // namespace

const Style& aiStyle(const Game& g, int p) {
    // cached per player until the game moves on
    static thread_local Style cache[8];
    static thread_local size_t key[8] = {};
    static thread_local const Game* who[8] = {};
    static thread_local int round[8] = {};
    static thread_local Style none;
    if (p < 0 || p >= 8 || p >= g.numPlayers) return none;
    const size_t k = g.log.size() * 31 + size_t(g.phase) * 7 + size_t(g.activePlayer + 1);
    if (who[p] != &g || key[p] != k || round[p] != g.round) {
        AiSeat seat(p);  // its own difficulty
        cache[p] = compute(g, p);
        if (aiCompetitiveSeat(g, p)) competitiveDamp(cache[p]);
        // the Strategy Core: not damped, it is how the faction plays well. (0.74.0) The A.I. has no personality (its Style
        // stays neutral, `on` false) but plays its faction by the guide, never straying from it.
        const bool core = cache[p].on || aiIsAISeat(g, p);
        if (core) aiCoreApply(cache[p], g, p);
        aiPlanApply(cache[p], g, p);  // (0.91.57) the game plan's dials (none on Easy, in Twilight's Fall or for a person)
        // (0.59.1, owner: the Creuss almost never take the custodians - 0.07 a game, Sol 0.47) Mecatol Rex counts more for them
        if (core && isFaction(g, p, "ghost") && g.round >= 2 && g.round <= 5) cache[p].mecatol *= aiTune("creussmec", 1.3f);
        // (test knobs, the Firmament bot review) an earlier, wider slice; Construction early (a second dock)
        if (cache[p].on && isFaction(g, p, "firmament") && g.round <= 3) {
            cache[p].expansion *= aiTune("firmexp", 1.f);
            if (g.round <= 2) cache[p].card[3] += aiTune("firmcon", 0.f);
        }
        // (test knob, the Firmament bot review) the Obsidian lean on their puppets: Assail, The Reaping, Seethe
        if (cache[p].on && isFaction(g, p, "obsidian"))
            if (const float pv = aiTune("obspuppet", 0.f); pv > 0.f)
                for (int q = 0; q < g.numPlayers && q < 8; ++q)
                    if (anyPuppet(g, p, q)) cache[p].vs[q] *= 1.f + pv;
        // (test knob, the Sardakk review 2026-11-12) Hive Command: "masses ground forces" - on Competitive the damp above
        // pulled its infantry / mech liking (1.5) under the bar where production adds favourite units (1.4), so the
        // trait built nothing extra
        if (cache[p].on && aiTune("hivefirm", 0.f) > 0.f && fquirkIs(g, p, "sardakk", 1)) {
            cache[p].unit[int(UnitType::Infantry)] = std::max(cache[p].unit[int(UnitType::Infantry)], 1.5f);
            cache[p].unit[int(UnitType::Mech)] = std::max(cache[p].unit[int(UnitType::Mech)], 1.5f);
        }
        // (test knob, the Muaat review 2026-11-12) New Emperor: "war suns ... and its flagship first" - the damp pulled
        // the flagship liking (2) to 1.35, under the 1.4 bar, so the flagship came no sooner
        if (cache[p].on && aiTune("emperorfirm", 0.f) > 0.f && fquirkIs(g, p, "muaat", 1)) {
            cache[p].unit[int(UnitType::WarSun)] = std::max(cache[p].unit[int(UnitType::WarSun)], 2.5f);
            cache[p].unit[int(UnitType::Flagship)] = std::max(cache[p].unit[int(UnitType::Flagship)], 2.f);
        }
        // (the Nekro review, checkpoint 2 - switch nekromech, ON - owner 2026-11-14: "Keep those switches on ... these switches
        // may help us with how to define a more concrete and effective modifier or strategy for the future") Mordred (+2) once a
        // Valefar token is on another player's technology; after the damp (as Hive Command above - under the 1.4 bar nothing
        // extra is built). Test, 90 games: mechs 0.61 -> 1.78 a game, 10 wins / 6.39 VP vs 13 / 6.54. nekromech=0 turns it off
        if (cache[p].on && aiTune("nekromech", 1.6f) > 0.f && isFaction(g, p, "nekro") &&
            (g.players[size_t(p)].assimX >= 0 || g.players[size_t(p)].assimY >= 0))
            cache[p].unit[int(UnitType::Mech)] = std::max(cache[p].unit[int(UnitType::Mech)], aiTune("nekromech", 1.6f));
        applyHabits(cache[p], g, p);                       // (0.54.0) the people's habits from earlier games
        if (cache[p].on) applyPersona(cache[p], g, p);     // (test only: TI4_PERSONA)
        cache[p].unit[int(UnitType::Flagship2)] = cache[p].unit[int(UnitType::Flagship)];  // (0.52.0: the Ghemina's Lady too)
        who[p] = &g;
        key[p] = k;
        round[p] = g.round;
    }
    return cache[p];
}

}  // namespace ti
