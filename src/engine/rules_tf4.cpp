// Twilight's Fall (0.89.0): paradigms. Those with a hero's ability play through the hero's code (the paradigm has a hero entry -
// tfLeaderSync; caged() / tfHeroFirst put it first so leaderIndex finds it, and purgeHero purges both); the ones without (12 of
// them) are here. Also the strategy cards' primaries / secondaries outside a strategic action (Sins of the Father).
#include <algorithm>
#include <cstring>

#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

namespace {
struct HeroAction {
    int par;
    Ab ab;
};
// paradigms whose ACTION is a hero's component action (dispatched as 6000 + Ab)
const HeroAction kHeroActions[] = {
    {tfp::Awakening, Ab::TitansHero},     {tfp::VoidTransference, Ab::LetnevHero}, {tfp::Diaspora, Ab::L1Z1XHero},
    {tfp::LayOfLisis, Ab::SaarHero},      {tfp::Extortion, Ab::YssarilHero},       {tfp::OpeningTheEye, Ab::EmpyreanHero},
    {tfp::TimeWarp, Ab::NomadHero},       {tfp::SinsOfTheFather, Ab::WinnuHero},   {tfp::ChangingTheWays, Ab::CreussHero},
    {tfp::TwilightDirective, Ab::SolHero}, {tfp::Overgrowth, Ab::ArborecHero},     {tfp::FlockMigration, Ab::ArgentHero},
    {tfp::BlessingOfTheYin, Ab::YinHero}, {tfp::WindsOfChange, Ab::KeleresHarka},
};
// the paradigms of the mode's own (no hero to borrow): their ACTIONs
const int kOwnActions[] = {tfp::ForgeLegend, tfp::VoiceOfTheCouncil, tfp::Brilliance,  tfp::WitchingHour, tfp::EternitysEnd,
                           tfp::EventHorizon, tfp::DevourWorld,      tfp::LawsUnwritten, tfp::Sanction};
}  // namespace

void Rules::tfTurnOptions(int p, std::vector<Option>& opts) {
    const Player& pl = G.players[size_t(p)];
    auto heroReady = [&](int x) {  // (Time Warp, Void Transference: "near the game board" until the round ends - not again)
        for (const LeaderState& ls : pl.leaders)
            if (ls.leader == kTfParadigms[x].leader) return ls.status == kReady;
        return false;
    };
    // (fixes 47, found by a sim: Diaspora offered with no flagship or dreadnought on the board gathered nothing and went back to the
    // list) the borrowed hero's own condition for its ACTION
    auto usable = [&](Ab ab) {
        if (G.fixes < 47) return true;
        switch (ab) {
            case Ab::L1Z1XHero: return unitsOnBoard(G, p, UnitType::Flagship) + unitsOnBoard(G, p, UnitType::Dreadnought) > 0;
            case Ab::YinHero: return unitsAvailable(G, p, UnitType::Infantry) > 0;
            case Ab::SolHero: return tokensOnBoard(p) > 0;
            case Ab::ArborecHero: {
                for (size_t s = 0; s < G.systems.size(); ++s) {
                    if (G.systems[s].space[size_t(p)].groundForces()) return true;
                    for (int16_t x : G.systems[s].planets)
                        if (G.planets[size_t(x)].units[size_t(p)].groundForces()) return true;
                }
                return false;
            }
            case Ab::ArgentHero: {
                for (size_t s = 0; s < G.systems.size(); ++s)
                    if (G.systems[s].hasToken(p) && !otherShipsIn(G, p, int(s))) return true;
                return false;
            }
            case Ab::KeleresHarka: return !G.actionDeck.empty();
            default: return true;
        }
    };
    for (const HeroAction& h : kHeroActions)
        if (tfHasParadigm(G, p, h.par) && heroReady(h.par) && usable(h.ab))
            opts.push_back({7000 + h.par, std::string("Paradigm: ") + kTfParadigms[h.par].name, kTfParadigms[h.par].text});
    for (int x : kOwnActions)
        if (tfHasParadigm(G, p, x)) opts.push_back({7000 + x, std::string("Paradigm: ") + kTfParadigms[x].name, kTfParadigms[x].text});
    if (tfGenomeReadyIdx(p, tfg::Hyper)) {
        bool other = false;
        for (int q = 0; q < G.numPlayers; ++q) other = other || (q != p && !G.players[size_t(q)].eliminated);
        if (other) opts.push_back({7100, "Genome: Hyper Genome", std::string(kTfGenomes[tfg::Hyper].text) + " Doesn't use your action."});
    }
    if (tfHasHidden(p))  // the Veiled Heart variant
        opts.push_back({7101, "Reveal face-down cards", "Veiled Heart: turn face-down cards face up - their effects become active at once. "
                                                        "Doesn't use your action."});
    (void)pl;
}

bool Rules::tfParadigmAction(int p, int x) {
    for (const HeroAction& h : kHeroActions)
        if (h.par == x) {
            if (!tfHasParadigm(G, p, x)) return false;
            tfLeaderSync();
            tfHeroFirst(p, kTfParadigms[x].leader);
            return factionAction(p, 6000 + int(h.ab));
        }
    if (!tfHasParadigm(G, p, x)) return false;
    auto done = [&]() { tfLose(p, TfDeck::Paradigm, x, false, "used"); };
    Player& pl = G.players[size_t(p)];
    switch (x) {
        case tfp::ForgeLegend:  // "Gain 1 relic and 2 command tokens."
            done();
            gainRelic(p, "Forge Legend");
            gainTokens(p, 2, false, "Forge Legend: 2 command tokens.");
            return true;
        case tfp::VoiceOfTheCouncil: {  // "Reveal 3 edicts; choose 1 to resolve and shuffle the rest back into the edict deck."
            std::vector<int> drawn;
            for (int k = 0; k < 3 && !G.tf.edictDeck.empty(); ++k) {
                drawn.push_back(G.tf.edictDeck.back());
                G.tf.edictDeck.pop_back();
            }
            if (drawn.empty()) return false;
            E.revealed();
            done();
            std::vector<Option> o;
            for (int e : drawn) o.push_back({e, kTfEdicts[e].name, kTfEdicts[e].text});
            const int e = tfAsk(p, Ab::TfEdictPick, 0, "Voice of the Council: resolve which edict?", o);
            for (int d : drawn)
                if (d != e) G.tf.edictDeck.push_back(int16_t(d));
            tfResolveEdict(p, e);
            if (e != tfe::Censure || G.tf.censure < 0) G.tf.edictDeck.push_back(int16_t(e));
            E.rng().shuffle(G.tf.edictDeck);
            return true;
        }
        case tfp::Brilliance:  // "Draw 1 genome, 1 unit upgrade, and 1 ability."
            done();
            tfGain(p, TfDeck::Genome, tfDraw(TfDeck::Genome), "Brilliance of the Hylar");
            tfGain(p, TfDeck::Upgrade, tfDraw(TfDeck::Upgrade), "Brilliance of the Hylar");
            tfGain(p, TfDeck::Ability, tfDraw(TfDeck::Ability), "Brilliance of the Hylar");
            return true;
        case tfp::WitchingHour: {  // "Choose a player other than the current speaker to gain the speaker token. Choose a player other
                                   // than the tyrant to gain the benediction token."
            std::vector<Option> o;
            for (int q = 0; q < G.numPlayers; ++q)
                if (q != G.speaker && !G.players[size_t(q)].eliminated) o.push_back({q, pn(q), q == p ? "You" : ""});
            if (o.empty()) return false;
            done();
            const int s = tfAsk(p, Ab::TfChoice, kTfAskSpeaker, "Witching Hour: who gains the speaker token?", o);
            G.speaker = int8_t(s);
            say(p, pn(s) + " is now the speaker (Witching Hour).");
            o.clear();
            for (int q = 0; q < G.numPlayers; ++q)
                if (q != G.tf.tyrant && !G.players[size_t(q)].eliminated) o.push_back({q, pn(q), q == p ? "You" : ""});
            if (!o.empty()) {
                const int t = tfAsk(p, Ab::TfChoice, kTfAskBenediction, "Witching Hour: who gains the benediction token?", o);
                G.tf.tyrant = int8_t(t);
                say(p, pn(t) + " gains the benediction token and is the tyrant (Witching Hour).");
            }
            return true;
        }
        case tfp::EternitysEnd: {  // "Search the ability, unit upgrade, or genome deck for any card and gain it."
            std::vector<Option> o;
            for (int d = 0; d < 3; ++d)
                for (int16_t c : tfDeckOf(G, TfDeck(d)))
                    o.push_back({d * 1000 + c, std::string(tfDeckName(TfDeck(d))) + ": " + tfCardLine(TfDeck(d), c), tfCardText(TfDeck(d), c)});
            if (o.empty()) return false;
            E.revealed();
            done();
            const int prev = curValue_;
            curValue_ = kTfAskSearch;
            const int id = fpick(p, Ab::TfChoice, "Eternity's End: gain which card?", o, "Any card of the ability, unit upgrade or genome deck.");
            curValue_ = prev;
            std::vector<int16_t>& deck = tfDeckOf(G, TfDeck(id / 1000));
            deck.erase(std::find(deck.begin(), deck.end(), int16_t(id % 1000)));
            E.rng().shuffle(deck);
            tfGain(p, TfDeck(id / 1000), id % 1000, "Eternity's End");
            return true;
        }
        case tfp::EventHorizon: {  // "Each other player rolls a die for each of their non-fighter ships that are in or adjacent to a system
                                   // that contains a gravity rift; on a 1-5, return that unit to their reinforcements."
            done();
            for (int q = 0; q < G.numPlayers; ++q) {
                if (q == p || G.players[size_t(q)].eliminated) continue;
                for (size_t s = 0; s < G.systems.size(); ++s) {
                    bool near = (anomaliesFor(G, q, int(s)) & kRift) != 0;
                    for (int16_t a : G.systems[s].adj) near = near || (anomaliesFor(G, q, a) & kRift);
                    if (!near) continue;
                    for (int t : kShipIdx) {
                        if (UnitType(t) == UnitType::Fighter) continue;
                        const int n = G.systems[s].space[size_t(q)].n[t];
                        int lost = 0;
                        for (int i = 0; i < n; ++i)
                            if (E.rng().d10() <= 5) ++lost;
                        if (lost) {
                            const bool was = removing_;
                            removing_ = true;
                            destroyUnits(q, UnitType(t), lost, int(s), -1, p, "Event Horizon");
                            removing_ = was;
                        }
                    }
                    // (0.89.88, fixes 46) what the returned ships carried: over capacity now
                    if (G.fixes >= 46) removeExcessCapacity(q, int(s));
                }
            }
            say(p, pn(p) + " opens the Event Horizon: ships near gravity rifts are swept away.");
            return true;
        }
        case tfp::DevourWorld: {  // "Choose a planet that has a technology specialty in a system that contains your units. Destroy any other
                                  // players' units on that planet. Gain trade goods equal to that planet's combined resource and influence
                                  // values and draw 1 ability."
            std::vector<Option> o;
            for (size_t x2 = 0; x2 < G.planets.size(); ++x2) {
                const PlanetState& ps = G.planets[x2];
                if (ps.destroyed || ps.system < 0 || !planetHasSkip(G, int(x2)) || !hasUnits(G, p, ps.system)) continue;
                o.push_back({int(x2), planetName(int(x2)), std::to_string(planetResources(G, int(x2)) + planetInfluence(G, int(x2))) + " trade goods"});
            }
            if (o.empty()) return false;
            o.push_back({-1, "Cancel", ""});
            const int pl2 = tfAsk(p, Ab::TfChoice, kTfAskPlanet, "Devour World: which planet?", o);
            if (pl2 < 0) return false;
            done();
            const int sys = G.planets[size_t(pl2)].system;
            for (int q = 0; q < kSides; ++q) {
                if (q == p) continue;
                for (int t = 0; t < kUnitTypes; ++t)
                    if (G.planets[size_t(pl2)].units[size_t(q)].n[t]) destroyUnits(q, UnitType(t), G.planets[size_t(pl2)].units[size_t(q)].n[t], sys, pl2, p, "Devour World");
            }
            const int tg = planetResources(G, pl2) + planetInfluence(G, pl2);
            gainTG(p, tg);
            say(p, pn(p) + " devours " + planetName(pl2) + ": " + std::to_string(tg) + " trade goods.", sys);
            tfGain(p, TfDeck::Ability, tfDraw(TfDeck::Ability), "Devour World");
            checkEliminations();
            return true;
        }
        case tfp::LawsUnwritten: {  // "Purge an ability owned by any player."
            std::vector<Option> o;
            for (int q = 0; q < G.numPlayers; ++q) {
                const bool shield = q != p && tfAbility(G, q, tfa::BioSynthetic);  // ("cannot be ... purged ... by other players")
                for (int a : tfCardsOf(G, q, TfDeck::Ability, true))
                    if (!shield || a == tfa::BioSynthetic) o.push_back({q * 1000 + a, pn(q) + ": " + tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
            }
            if (o.empty()) return false;
            o.push_back({-1, "Cancel", ""});
            const int prev = curValue_;
            curValue_ = kTfAskPurge;
            const int id = fpick(p, Ab::TfChoice, "The Laws Unwritten: purge which ability?", o);
            curValue_ = prev;
            if (id < 0) return false;
            done();
            tfLose(id / 1000, TfDeck::Ability, id % 1000, false, "The Laws Unwritten");
            return true;
        }
        case tfp::Sanction: {  // "Resolve the PRODUCTION abilities of your units in your home system. You may reduce the cost of each of
                               // your units to 0 during this use of PRODUCTION."
            if (pl.homeSystem < 0 || productionCapacity(G, p, pl.homeSystem) <= 0) return false;
            done();
            tfFreeProduction_ = true;
            production(p, pl.homeSystem, productionCapacity(G, p, pl.homeSystem), false);
            tfFreeProduction_ = false;
            return true;
        }
        default: break;
    }
    return false;
}

// Poison of the Nefishh (Naalu origin): "At the end of the status phase: You may choose an ability owned by another player; they must
// either give you that ability or give you 2 other abilities. If you do, purge this card."
void Rules::tfPoison() {
    for (int p : initiativeOrder(G)) {
        if (!tfHasParadigm(G, p, tfp::Poison)) continue;
        std::vector<Option> o;
        for (int q = 0; q < G.numPlayers; ++q) {
            if (q == p || G.players[size_t(q)].eliminated) continue;
            // Bio-Synthetic Synergy: "Your OTHER abilities cannot be taken ..." - from fixes 47 the card itself can be (before: none)
            const bool shield = tfAbility(G, q, tfa::BioSynthetic);
            if (shield && G.fixes < 47) continue;
            for (int a : tfCardsOf(G, q, TfDeck::Ability, true))
                if (!shield || a == tfa::BioSynthetic) o.push_back({q * 1000 + a, pn(q) + ": " + tfCardLine(TfDeck::Ability, a), kTfAbilities[a].text});
        }
        if (o.empty()) continue;
        o.push_back({-1, "Don't use it", ""});
        const int prev = curValue_;
        curValue_ = kTfAskClaim;
        const int id = fpick(p, Ab::TfChoice, "Poison of the Nefishh: claim which ability?", o, kTfParadigms[tfp::Poison].text);
        curValue_ = prev;
        if (id < 0) continue;
        tfLose(p, TfDeck::Paradigm, tfp::Poison, false, "used");
        const int q = id / 1000, a = id % 1000;
        std::vector<int> others;  // (Bio-Synthetic Synergy taken: the others are shielded - it must be given)
        if (a != tfa::BioSynthetic)
            for (int b : tfCardsOf(G, q, TfDeck::Ability)) if (b != a) others.push_back(b);
        int c = 0;
        if (others.size() >= 2) {
            const int prevFor = curFor_;
            curFor_ = p;
            c = tfAsk(q, Ab::TfParadigm, tfp::Poison, pn(p) + " uses Poison of the Nefishh on your " + kTfAbilities[a].name + ":",
                      {{0, std::string("Give them ") + kTfAbilities[a].name, ""}, {1, "Give them 2 other abilities instead", ""}});
            curFor_ = prevFor;
        }
        if (c == 0) {
            tfLose(q, TfDeck::Ability, a, false, "Poison of the Nefishh", true);
            tfGain(p, TfDeck::Ability, a, "Poison of the Nefishh");
        } else {
            std::vector<Option> g2;
            for (int b : others) g2.push_back({b, tfCardLine(TfDeck::Ability, b), kTfAbilities[b].text});
            const int prev2 = curValue_;
            curValue_ = kTfAskArbitrate;
            const std::vector<int> give = fpickMany(q, Ab::TfChoice, "Poison of the Nefishh: give which 2 abilities?", g2, 2, 2);
            curValue_ = prev2;
            for (int b : give) {
                tfLose(q, TfDeck::Ability, b, false, "Poison of the Nefishh", true);
                tfGain(p, TfDeck::Ability, b, "Poison of the Nefishh");
            }
        }
    }
}

// The strategy cards' abilities outside a strategic action (Sins of the Father): a splice card's primary is a splice with the
// player alone; a secondary that would join a splice is a splice of their own
void Rules::tfPrimaryStandalone(int p, int card) {
    if (card == 1 || card == 5 || card == 6) {
        const TfDeck d = card == 1 ? TfDeck::Genome : card == 5 ? TfDeck::Upgrade : TfDeck::Ability;
        tfSplice(d, p, {p}, 0, strategyName(card));
    }
    tfPrimary(p, card);
}
void Rules::tfSecondaryStandalone(int q, int card) {
    if (tfSecondary(q, card, -1) && (card == 1 || card == 5 || card == 6)) {
        const TfDeck d = card == 1 ? TfDeck::Genome : card == 5 ? TfDeck::Upgrade : TfDeck::Ability;
        tfSplice(d, q, {q}, 0, strategyName(card));
    }
}

}  // namespace ti
