// Computer players and Twilight's Fall (0.89.0): the starting draft, the kings, splices (what each card is worth to us), the
// strategy cards' secondaries and choices, the edicts. Called from aiFactionAnswer (Ab::Tf*).
#include <algorithm>
#include <cstring>

#include "ai/ai.h"
#include "ai/ai_internal.h"
#include "engine/personality.h"
#include "engine/query.h"
#include "engine/rules.h"
#include "engine/tf.h"

namespace ti {

namespace {
bool holdsMecatol(const Game& g, int p) {
    const int mec = g.mecatol();
    if (mec < 0) return false;
    for (int16_t x : g.systems[size_t(mec)].planets)
        if (g.planets[size_t(x)].owner == p) return true;
    return false;
}
Answer one(int id) {
    Answer a;
    a.picks.push_back(id);
    return a;
}
bool has(const Decision& d, int id) {
    for (const Option& o : d.options)
        if (o.enabled && o.id == id) return true;
    return false;
}

// What each card is worth on its own (about 0-10; 4 = an average card). Tuned by hand from the cards' words; the context
// (objectives, what we already own) is added in aiTfCardValue.
const float kAbilityBase[tfa::Count] = {
    5.0f, 2.5f, 3.0f, 6.0f, 4.0f, 5.0f, 4.0f, 2.0f, 4.0f, 4.0f,  // Mitosis .. Stellar Genesis
    5.0f, 3.0f, 4.0f, 6.0f, 3.0f, 6.0f, 4.0f, 4.0f, 3.0f, 4.0f,  // Star Forge .. Slipstream
    3.5f, 3.5f, 3.0f, 6.0f, 4.5f, 4.0f, 5.5f, 3.0f, 6.0f, 3.5f,  // Dimensional Splicer .. Neuroglaive
    3.5f, 3.5f, 3.5f, 6.0f, 3.0f, 5.0f, 4.0f, 4.0f, 3.0f, 3.0f,  // Singularity X .. Reclamation
    3.0f, 3.0f, 4.5f, 4.5f, 6.0f, 4.0f, 4.0f, 5.0f, 5.0f, 3.0f,  // Hegemonic Trade Policy .. Crafty
    2.0f, 3.0f, 4.5f, 2.5f, 4.0f, 5.0f, 3.0f, 5.0f, 3.0f, 4.0f,  // Stall Tactics .. Fabrication
    3.0f, 4.0f, 3.0f, 2.5f, 4.0f, 3.5f, 3.0f, 3.0f, 2.5f, 4.0f,  // Crucible .. Liberate
    4.0f, 3.0f, 4.0f, 4.0f, 3.0f, 2.0f, 3.5f, 5.0f, 3.0f, 2.5f,  // Proxima .. Courier Transport
    5.0f, 6.0f, 4.0f, 9.0f, 4.0f, 3.5f, 3.0f,                    // Nanomachines .. Planesplitter
};
const float kGenomeBase[tfg::Count] = {
    4.0f, 4.5f, 4.0f, 3.0f, 3.5f, 4.0f, 4.5f, 3.5f, 5.0f, 3.5f, 3.5f,  // Action .. Diplomatic
    5.0f, 3.0f, 4.0f, 4.0f, 4.0f, 4.0f, 3.0f, 3.5f, 4.5f, 4.5f, 3.0f,  // Divine .. Ravenous
    3.5f, 3.0f, 4.0f, 5.0f, 5.0f, 4.0f, 4.0f, 3.5f,                    // Recursive .. Valiant
};
const float kParadigmBase[tfp::Count] = {
    5.0f, 6.0f, 4.0f, 4.5f, 4.5f, 4.5f, 5.0f, 4.0f, 5.0f, 6.5f, 3.5f,  // Artemiris .. Voice of the Council
    6.0f, 3.0f, 7.0f, 4.0f, 5.0f, 4.0f, 4.0f, 6.0f, 4.0f, 6.0f, 4.0f,  // Sins .. Event Horizon
    5.0f, 4.0f, 4.5f, 5.5f, 5.0f, 5.0f, 5.0f, 3.5f,                    // Devour World .. Intelligence Unshackled
};

// a unit upgrade over the unit it replaces: better numbers are worth more on units we build often
float upgradeValue(const Game& g, int p, int u) {
    const TfUpgradeDef& c = kTfUpgrades[u];
    const UnitType t = c.type;
    if (t == UnitType::Mech) return 4.0f;          // (they add to the king's mech)
    if (t == UnitType::Flagship) return 3.5f;
    const UnitDef& now = unitDef(g, p, t);
    const UnitDef& nu = kUnits[c.unit];
    float v = 2.0f;
    v += 0.9f * float(now.combat - nu.combat) * std::max(1, int(nu.combatDice));
    v += 0.6f * float(nu.combatDice - now.combatDice);
    v += 1.2f * float(nu.move - now.move);
    v += 0.5f * float(nu.capacity - now.capacity);
    v += 0.5f * float(now.cost2 - nu.cost2);
    if (nu.sustain && !now.sustain) v += 1.5f;
    if (nu.production > now.production) v += 0.5f * float(nu.production - now.production);
    if (nu.cannon > 0 && (now.cannon <= 0 || nu.cannon < now.cannon)) v += 1.0f;
    if (nu.afb > 0 && (now.afb <= 0 || nu.afb < now.afb)) v += 0.4f;
    if (nu.bombard > 0 && (now.bombard <= 0 || nu.bombard < now.bombard)) v += 0.4f;
    if (t == UnitType::WarSun && now.move == 0 && nu.move > 0) v += 2.0f;  // (the king's war sun can't move)
    if (std::strlen(c.text) > 0) v += 0.6f;
    // (0.89.2) El Nen Janovet: The Faces of Janovet gains the abilities of our destroyer, cruiser and dreadnought upgrades
    if ((t == UnitType::Destroyer || t == UnitType::Cruiser || t == UnitType::Dreadnought) && tfKingIs(g, p, "pinktf") &&
        aiTune("tfpolish", 1.f) > 0.f)
        v += 1.5f;
    // a card for a slot we already filled: only the difference counts
    for (int o = 0; o < kTfUpgradeCount; ++o)
        if (o != u && g.players[size_t(p)].tf.up.has(o) && kTfUpgrades[o].type == t) v -= 1.5f;
    return std::max(0.5f, v);
}
}  // namespace

float aiTfCardValue(const Game& g, int p, TfDeck d, int c) {
    if (c < 0) return 0.f;
    float v = 0.f;
    switch (d) {
        case TfDeck::Ability: {
            v = c < tfa::Count ? kAbilityBase[c] : 3.f;
            // technology colours for objectives: a colour we have few of
            const int have = tfTechCount(g, p, kTfAbilities[c].color);
            if (have < 2) v += 0.8f;
            else if (have < 3) v += 0.3f;
            break;
        }
        case TfDeck::Upgrade: v = upgradeValue(g, p, c); break;
        case TfDeck::Genome: v = c < tfg::Count ? kGenomeBase[c] : 3.f; break;
        case TfDeck::Paradigm: v = c < tfp::Count ? kParadigmBase[c] : 3.f; break;
    }
    return v;
}

namespace {
float facTechValue(const Game& g, int p, int which) {
    (void)g;
    (void)p;
    return which == 0 ? 3.5f : 2.5f;
}

// a faction reference card in the starting draft: its home system and its starting units
float homeValue(int f) {
    const FactionDef& d = kFactions[f];
    if (d.homeSystem < 0) return 3.f;
    float v = 0.f;
    const SystemDef& s = kSystems[d.homeSystem];
    for (int i = 0; i < s.planetCount; ++i) {
        const PlanetDef& pl = kPlanets[s.planets[i]];
        v += float(pl.res) + 0.8f * float(pl.inf);
    }
    return v;
}
float startValue(int f) {
    const FactionDef& d = kFactions[f];
    float v = 0.f;
    for (int i = 0; i < d.fleetCount; ++i) {
        const UnitDef& u = kUnits[genericUnit(d.fleet[i].type)];
        v += float(d.fleet[i].count) * float(std::max(1, int(u.cost2))) * 0.5f;
    }
    return v * 0.6f;
}
float cardWorth(int f) { return std::max(homeValue(f), startValue(f)); }

// the strategy card value of joining a splice (a card of that deck, roughly)
float spliceWorth(const Game& g, int p, TfDeck d) {
    const std::vector<int16_t>* deck = d == TfDeck::Ability ? &g.tf.abDeck : d == TfDeck::Upgrade ? &g.tf.upDeck : &g.tf.genDeck;
    if (deck->empty()) return 0.f;
    float s = 0.f;
    int n = 0;
    for (int16_t c : *deck) {  // (the deck's average - no peeking at the order)
        s += aiTfCardValue(g, p, d, c);
        ++n;
    }
    return n ? s / float(n) + 0.8f : 0.f;  // (the best of a few cards beats the average)
}

float edictValue(const Game& g, int t, int e) {
    const Player& me = g.players[size_t(t)];
    switch (e) {
        case tfe::Splice: return 5.f;
        case tfe::Bless: return 5.5f;
        case tfe::Execute: {
            int theirs = 0;
            for (size_t x = 0; x < g.planets.size(); ++x)
                for (int q = 0; q < g.numPlayers; ++q)
                    if (q != t) theirs += g.planets[x].units[size_t(q)].count(UnitType::Infantry);
            return 2.f + std::min(4.f, float(theirs) * 0.3f);
        }
        case tfe::Convene: return 5.f;
        case tfe::Censure: return 2.5f;
        case tfe::Foretell: return 0.5f;
        case tfe::Artifice: {
            int best = 0;
            for (int q = 0; q < g.numPlayers; ++q) best = std::max(best, int(g.players[size_t(q)].vp));
            return 5.f + float(best - me.vp) * 0.5f;
        }
        case tfe::Arise: return 3.f + 0.3f * float(controlledPlanets(g, t).size());
        case tfe::Arbitrate: return 2.5f;
        case tfe::LegacyOfIxth: {
            // our units at Mecatol Rex make the 1-5 result a loss
            const int mec = g.mecatol();
            const bool mine = mec >= 0 && hasUnits(g, t, mec);
            return mine ? 1.f : 3.5f;
        }
    }
    return 1.f;
}

float playerThreat(const Game& g, int p, int q) {
    if (q == p) return -100.f;
    return float(g.players[size_t(q)].vp) * 2.f + float(controlledPlanets(g, q).size()) * 0.2f;
}

// (0.89.89) infantry we can spare to pay with (Experimental Genome): those riding in space, and beyond the first on each planet (beyond
// two at home)
int spareInfantry(const Game& g, int p) {
    int n = 0;
    for (const SystemState& sy : g.systems) n += sy.space[size_t(p)].count(UnitType::Infantry);
    const int home = g.players[size_t(p)].homeSystem;
    for (const PlanetState& ps : g.planets) {
        const int k = ps.units[size_t(p)].count(UnitType::Infantry);
        n += std::max(0, k - (ps.system == home ? 2 : 1));
    }
    return n;
}
int infantryToPay(const Game& g, int p, const Decision& d) {
    const int want = spareInfantry(g, p);
    int bestId = 0;
    for (const Option& o : d.options)
        if (o.enabled && o.id >= 0 && o.id <= want && o.id > bestId) bestId = o.id;
    return bestId;
}
}  // namespace

// The TF strategy cards for the strategy phase (cardValuePlain's place in this mode)
float aiTfStrategyValue(const Game& g, int p, int card) {
    const Player& pl = g.players[size_t(p)];
    float v = 0.f;
    switch (card) {
        case 0: v = 5.5f; break;  // Lux
        case 1: {                 // Noctis: a genome + 2 planets ready
            int ex = 0;
            for (int x : controlledPlanets(g, p))
                if (g.planets[size_t(x)].exhausted) ++ex;
            v = 2.0f + spliceWorth(g, p, TfDeck::Genome) + std::min(2, ex) * 0.6f;
            break;
        }
        case 2: v = 4.0f + (g.tf.tyrant == p ? 0.f : 1.5f); break;  // Tyrannus: speaker, the tyrant, 2 action cards
        case 3:  // Civitas ((0.89.88) with Monuments+: its third line raises the king's monument)
            v = (unitsOnBoard(g, p, UnitType::SpaceDock) < 2 ? 6.0f : 4.0f) + ((g.modules & kModMonuments) ? aiMonumentCardBonus(g, p) : 0.f);
            break;
        case 4: v = 5.0f + (pl.tradeGoods < 3 ? 1.f : 0.f); break;                       // Amicus
        case 5: v = 2.5f + spliceWorth(g, p, TfDeck::Upgrade) + (spendable(g, p, false) >= 4 ? 1.f : 0.f); break;  // Calamitas
        case 6: v = 2.5f + spliceWorth(g, p, TfDeck::Ability) * 1.1f; break;                                        // Magus
        case 7: {  // Aeterna
            v = 5.0f + float(g.round) * 0.5f;
            if (holdsMecatol(g, p)) v += 4.f;
            for (int16_t o : g.publicObjectives)
                if (!hasScored(g, p, o) && meetsObjective(g, p, o)) v += 2.f;
            break;
        }
    }
    return v;
}

float aiTfComponentValue(const Game& g, int p, int option) {
    const Player& me = g.players[size_t(p)];
    if (option == 7100) return int(me.actionCards.size()) < actionCardLimit(g, p) ? 0.8f : 0.f;  // Hyper Genome
    const int x = option - 7000;
    // paradigms with a hero's ACTION: as the hero's value
    static const struct {
        int par;
        Ab ab;
    } kHero[] = {{tfp::Awakening, Ab::TitansHero},     {tfp::VoidTransference, Ab::LetnevHero}, {tfp::Diaspora, Ab::L1Z1XHero},
                 {tfp::LayOfLisis, Ab::SaarHero},      {tfp::Extortion, Ab::YssarilHero},       {tfp::OpeningTheEye, Ab::EmpyreanHero},
                 {tfp::TimeWarp, Ab::NomadHero},       {tfp::SinsOfTheFather, Ab::WinnuHero},   {tfp::ChangingTheWays, Ab::CreussHero},
                 {tfp::TwilightDirective, Ab::SolHero}, {tfp::Overgrowth, Ab::ArborecHero},     {tfp::FlockMigration, Ab::ArgentHero},
                 {tfp::BlessingOfTheYin, Ab::YinHero}, {tfp::WindsOfChange, Ab::KeleresHarka}};
    for (const auto& h : kHero)
        if (h.par == x) {
            const float v = aiFactionComponentValue(g, p, 6000 + int(h.ab));
            // (0.91.63) Flock Migration with no ship away from home to move does nothing - it was chosen, cancelled and chosen
            // again for ever (the held-seat test, round 7)
            if (h.ab == Ab::ArgentHero && v <= 0.f) return 0.f;
            // (a paradigm unused at the end is worth nothing: from round 5 any positive use)
            return v > 0.f ? v : (g.round >= 6 ? 0.6f : 0.f);
        }
    switch (x) {
        case tfp::ForgeLegend: return 1.6f;
        case tfp::Brilliance: return 2.4f;
        case tfp::EternitysEnd: return 2.0f;
        case tfp::VoiceOfTheCouncil: return 1.2f;
        case tfp::WitchingHour: return g.tf.tyrant == p ? 0.4f : 1.1f;
        case tfp::EventHorizon: {
            int ships = 0;
            for (int q = 0; q < g.numPlayers; ++q)
                if (q != p)
                    for (size_t s = 0; s < g.systems.size(); ++s) {
                        bool near = (anomaliesFor(g, q, int(s)) & kRift) != 0;
                        for (int16_t a : g.systems[s].adj) near = near || (anomaliesFor(g, q, a) & kRift);
                        if (near) ships += g.systems[s].space[size_t(q)].nonFighterShips();
                    }
            return ships >= 3 ? 0.4f * float(ships) : 0.f;
        }
        case tfp::DevourWorld: {
            float best = 0.f;
            for (size_t x2 = 0; x2 < g.planets.size(); ++x2) {
                const PlanetState& ps = g.planets[x2];
                if (ps.destroyed || ps.system < 0 || !planetHasSkip(g, int(x2)) || !hasUnits(g, p, ps.system)) continue;
                best = std::max(best, 0.25f * float(planetResources(g, int(x2)) + planetInfluence(g, int(x2))) + 1.f);
            }
            return best;
        }
        case tfp::LawsUnwritten: return g.round >= 3 ? 1.0f : 0.f;
        case tfp::Sanction: {
            if (me.homeSystem < 0) return 0.f;
            return std::min(3.f, 0.35f * float(productionCapacity(g, p, me.homeSystem)));
        }
        default: break;
    }
    return 0.f;
}

bool aiTfAnswer(const Game& g, const Decision& d, Answer& out) {
    const Ab ab = Ab(d.ability);
    if (int(ab) < int(Ab::TfDraftKeep) || int(ab) > int(Ab::TfReveal)) return false;
    const int p = d.player;
    const Player& me = g.players[size_t(p)];
    auto best = [&](auto score) {
        int bi = -1;
        float bv = -1e9f;
        for (const Option& o : d.options) {
            if (!o.enabled) continue;
            const float v = score(o.id);
            if (v > bv) bv = v, bi = o.id;
        }
        return bi;
    };
    switch (ab) {
        case Ab::TfDraftKeep: out = one(best([&](int f) { return cardWorth(f); })); return true;
        case Ab::TfPriority: {
            // reveal the card worth least to us as a home or starting units; a low number (speaker) breaks ties
            out = one(best([&](int f) { return -cardWorth(f) - 0.05f * float(tfPriority(f)); }));
            return true;
        }
        case Ab::TfHome: {
            // the home whose card is worth more as a home, the other as the starting units
            float bv = -1e9f;
            int bi = d.options.empty() ? -1 : d.options[0].id;
            for (const Option& a : d.options)
                for (const Option& b : d.options)
                    if (a.id != b.id) {
                        const float v = homeValue(a.id) + startValue(b.id);
                        if (v > bv) bv = v, bi = a.id;
                    }
            if (d.options.size() == 1) bi = d.options[0].id;
            out = one(bi);
            return true;
        }
        case Ab::TfKing: {
            // commodities and the units (a rough order)
            static const float kKing[kTfKingCount] = {4.f, 5.f, 6.f, 5.f, 4.5f, 5.f, 4.5f, 4.f};
            // (0.89.1) plus a taste of its own (prand: not the game's dice) - every king gets played, not the same six each game
            out = one(best([&](int k) {
                return kKing[k] + float(kFactions[kTfKings[k].faction].commodities) * 0.2f + float(prand(g, 0x7f1c, uint32_t(p), uint32_t(k), 0, 500)) / 100.f;
            }));
            return true;
        }
        case Ab::TfSplicePick: {
            if (d.value < 0) {  // the inaugural splice: TfDeck * 1000 + card
                out = one(best([&](int id) {
                    const TfDeck dk = TfDeck(id / 1000);
                    // a type we need more of (2 abilities, 1 unit upgrade, 1 genome are kept)
                    return aiTfCardValue(g, p, dk, id % 1000);
                }));
                return true;
            }
            const TfDeck dk = TfDeck(d.value);
            out = one(best([&](int id) { return id >= 1000 ? facTechValue(g, p, id - 1000) : aiTfCardValue(g, p, dk, id); }));
            return true;
        }
        case Ab::TfSpliceKeep: {
            const TfDeck dk = TfDeck(d.value);
            std::vector<std::pair<float, int>> v;
            for (const Option& o : d.options)
                if (o.enabled) v.push_back({o.id >= 1000 ? facTechValue(g, p, o.id - 1000) : aiTfCardValue(g, p, dk, o.id), o.id});
            std::sort(v.begin(), v.end(), [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first; });
            Answer a;
            for (int i = 0; i < d.minPick && i < int(v.size()); ++i) a.picks.push_back(v[size_t(i)].second);
            out = a;
            return true;
        }
        case Ab::TfUpgradeSlot: {
            out = one(best([&](int u) {
                const UnitDef& nu = kUnits[kTfUpgrades[u].unit];
                return -float(nu.combat) * std::max(1, int(nu.combatDice)) + float(nu.move) + 0.5f * float(nu.capacity) +
                       (nu.sustain ? 1.5f : 0.f) - 0.3f * float(nu.cost2);
            }));
            return true;
        }
        case Ab::TfJoin: {
            const int card = d.value;
            bool yes = false;
            // (0.89.2) kings paid by every splice they join: Avarice Rex (Scintillia 2, each Delver 1), the Sickening Lurch (each Bone
            // Picked Clean mech next to another player captures 1 infantry) - one strategy token is enough for a splice
            const bool paid = aiTune("tfpolish", 1.f) > 0.f &&
                              ((tfKingIs(g, p, "yellowtf") && (unitsOnBoard(g, p, UnitType::Flagship) + unitsOnBoard(g, p, UnitType::Mech)) > 0) ||
                               (tfKingIs(g, p, "blacktf") && unitsOnBoard(g, p, UnitType::Mech) > 0));
            switch (card) {
                case 1: yes = me.strategy >= 2 || (me.strategy >= 1 && (g.round <= 4 || paid)); break;  // Noctis: a genome
                case 2: yes = me.strategy >= 2; break;                                         // Tyrannus: 2 action cards
                case 3: {
                    bool spot = false;
                    for (int x : controlledPlanets(g, p))
                        if (!isHomePlanet(g, x) && !g.planets[size_t(x)].units[size_t(p)].count(UnitType::PDS)) spot = true;
                    yes = spot && me.strategy >= 2;
                    break;
                }
                case 4: yes = me.strategy >= 2 && commodityValue(g, me) - me.commodities >= 2; break;
                case 5:  // Calamitas
                    yes = me.strategy >= 1 && spendable(g, p, false) >= (paid ? 4 : 6) && (g.round <= 6 || paid);
                    // (rules 58) the home PRODUCTION costs only the token: worth it with a second token and resources to build with
                    if (!yes && g.fixes >= 58 && me.strategy >= 2 && me.homeSystem >= 0 && productionCapacity(g, p, me.homeSystem) >= 2 &&
                        spendable(g, p, false) >= 4)
                        yes = true;
                    break;
                case 6: yes = me.strategy >= 1 && (spendable(g, p, false) >= 5 || spendable(g, p, true) >= 5); break;  // Magus
                case 7: yes = me.strategy >= 2 || (me.strategy >= 1 && me.secrets.size() < 2); break;
                default: break;
            }
            out = one(yes ? 1 : 0);
            return true;
        }
        case Ab::TfEdictPick: out = one(best([&](int e) { return edictValue(g, p, e); })); return true;
        case Ab::TfChoice: {
            switch (d.value) {
                case kTfAskInfantryPay: out = one(infantryToPay(g, p, d)); return true;  // (0.89.89) another's Experimental Genome
                case kTfAskFacTech: out = one(has(d, 0) ? 0 : 1); return true;
                case kTfAskMorphwing: out = one(has(d, 1) ? 1 : 0); return true;  // (0.89.1) one infantry holds the planet; the rest fly
                case kTfAskScarletKnife: {  // (0.89.1) the flagship back for our weakest card - not for one worth keeping
                    // (0.89.2) a flagship costs 8: the DEPLOY also brings it the first time, so it is worth a middling card
                    int pick = -1;
                    float low = aiTune("tfknife", 3.5f);
                    for (const Option& o : d.options) {
                        if (!o.enabled || o.id < 0) continue;
                        const float v = o.id >= 2000 ? aiTfCardValue(g, p, TfDeck::Genome, o.id - 2000) : aiTfCardValue(g, p, TfDeck::Ability, o.id);
                        if (v < low) low = v, pick = o.id;
                    }
                    out = one(pick >= 0 || !has(d, -1) ? (pick >= 0 ? pick : d.options[0].id) : -1);
                    return true;
                }
                case kTfAskSystem: {  // (0.89.1) our strongest fleet (enemies close by count double)
                    out = one(best([&](int s) {
                        if (s < 0 || s >= int(g.systems.size())) return 0.f;
                        float v = 0.f;
                        for (int t : kShipIdx) v += float(g.systems[size_t(s)].space[size_t(p)].n[t]) * float(unitDef(g, p, UnitType(t)).cost2 + 1);
                        for (int16_t a : g.systems[size_t(s)].adj)
                            for (int q = 0; q < g.numPlayers; ++q)
                                if (q != p && g.systems[size_t(a)].space[size_t(q)].nonFighterShips() > 0) v *= 1.3f;
                        return v;
                    }));
                    return true;
                }
                case kTfAskAmbassador: {  // (0.89.1) coexist rather than lose the fight (or fight a friend we'd rather not)
                    const int q = d.targetPlayer;
                    int pl = g.groundCombatPlanet;
                    (void)pl;
                    int mine = 0, theirs = 0;
                    if (q >= 0 && q < g.numPlayers && g.activeSystem >= 0)
                        for (int16_t x : g.systems[size_t(g.activeSystem)].planets)
                            if (groundForcesOn(g, q, x) > 0 && g.planets[size_t(x)].units[size_t(p)].groundForces() > 0) {
                                mine = std::max(mine, int(g.planets[size_t(x)].units[size_t(p)].groundForces()));
                                theirs = std::max(theirs, groundForcesOn(g, q, x));
                            }
                    out = one(mine < theirs ? 1 : 0);
                    return true;
                }
                case kTfAskPlanet: {  // (0.89.2) where our own forces should go: the planet that needs a defender most
                    if (d.prompt.find("Devour") != std::string::npos) break;
                    out = one(best([&](int x) {
                        if (x < 0 || x >= int(g.planets.size())) return 0.2f;
                        const PlanetState& ps = g.planets[size_t(x)];
                        if (ps.owner != p) return 0.5f;
                        const int sys = ps.system;
                        float threat = 0.f;
                        for (int q = 0; q < g.numPlayers; ++q) {
                            if (q == p) continue;
                            if (hasShips(g, q, sys)) threat += 3.f;
                            for (int16_t a : g.systems[size_t(sys)].adj)
                                if (hasShips(g, q, a)) threat += 1.f + 0.2f * float(g.systems[size_t(a)].space[size_t(q)].groundForces());
                        }
                        const float worth = float(planetResources(g, x) + planetInfluence(g, x)) + (isLegendaryPlanet(g, x) ? 2.f : 0.f);
                        const float guard = float(ps.units[size_t(p)].groundForces());
                        return 1.f + threat * (1.f + 0.25f * worth) / (1.f + guard) - (isHomePlanet(g, x) ? 1.5f : 0.f);
                    }));
                    return true;
                }
                case kTfAskDragon: {  // (0.89.1) The Dragon, Freed: only when it hurts the others more than us
                    int mine = 0, theirs = 0;
                    const int sys = g.activeSystem;
                    auto count = [&](int s2) {
                        for (int16_t x : g.systems[size_t(s2)].planets)
                            for (int q = 0; q < g.numPlayers; ++q) (q == p ? mine : theirs) += groundForcesOn(g, q, x);
                    };
                    if (sys >= 0) {
                        count(sys);
                        for (int16_t s2 : g.systems[size_t(sys)].adj) count(s2);
                    }
                    out = one(theirs > mine + mine / 2 ? 1 : 0);
                    return true;
                }
                case kTfAskScintillia:
                case kTfAskDelver: out = one(has(d, 1) && me.commodities >= 2 ? 1 : has(d, 0) ? 0 : 1); return true;
                case kTfAskSpeaker: {  // ourselves, else the weakest player
                    out = one(has(d, p) ? p : best([&](int q) { return -playerThreat(g, p, q); }));
                    return true;
                }
                case kTfAskBenediction: out = one(has(d, p) ? p : best([&](int q) { return -playerThreat(g, p, q); })); return true;
                case kTfAskCalamitasSys:
                    out = one(best([&](int s) { return s < 0 ? 0.5f : float(productionCapacity(g, p, s)) + (g.systems[size_t(s)].home == p ? 0.5f : 0.f); }));
                    return true;
                case kTfAskMagusExtra: out = one(spendable(g, p, false) >= 6 && spendable(g, p, true) >= 6 ? 1 : 0); return true;
                case kTfAskCalamitas2: {
                    // (rules 58) the splice costs 4 resources, the home PRODUCTION is paid as usual: the splice early while 4 are spare
                    int want = g.round <= 5 ? 0 : 1;
                    if (g.fixes >= 58 && want == 0 && spendable(g, p, false) < 6) want = 1;
                    out = one(has(d, want) ? want : want == 0 ? 1 : 0);
                    return true;
                }
                case kTfAskMagus2: out = one(has(d, 1) && spendable(g, p, true) >= spendable(g, p, false) ? 1 : has(d, 0) ? 0 : 1); return true;
                case kTfAskAeterna2: out = one(has(d, 0) && me.secrets.size() < 2 ? 0 : has(d, 1) ? 1 : 0); return true;
                case kTfAskBless: out = one(me.tradeGoods < 3 ? 2 : me.tactic + me.fleet + me.strategy < 8 ? 0 : 1); return true;
                case kTfAskConvene: {
                    // for ourselves the best; for another player the one worth least to them
                    const int to = d.targetPlayer >= 0 ? d.targetPlayer : p;
                    if (to == p) out = one(best([&](int c) { return aiTfCardValue(g, p, TfDeck::Ability, c); }));
                    else out = one(best([&](int c) { return -aiTfCardValue(g, to, TfDeck::Ability, c); }));
                    return true;
                }
                case kTfAskCensure: out = one(best([&](int q) { return q == p ? -100.f : playerThreat(g, p, q); })); return true;
                case kTfAskArtifice: {
                    if (has(d, -1)) {  // draw more: yes
                        out = one(has(d, 1) ? 1 : has(d, 0) ? 0 : -1);
                        return true;
                    }
                    out = one(best([&](int id) { return id >= 5000 ? 1.f : aiTfCardValue(g, p, TfDeck::Paradigm, id - 3000); }));
                    return true;
                }
                case kTfAskArise: {
                    int sys = 0;
                    for (size_t s = 0; s < g.systems.size(); ++s)
                        if (hasShips(g, p, int(s))) ++sys;
                    out = one(int(controlledPlanets(g, p).size()) >= sys ? 0 : 1);
                    return true;
                }
                case kTfAskLegacyDeck: out = one(best([&](int dk) { return spliceWorth(g, p, TfDeck(dk)); })); return true;
                case kTfAskDestroy: {  // the cheapest unit
                    out = one(best([&](int id) {
                        const UnitType t = UnitType(id / 1000);
                        return -float(unitDef(g, p, t).cost2) - (t == UnitType::SpaceDock || t == UnitType::PDS ? 4.f : 0.f);
                    }));
                    return true;
                }
                case kTfAskExecute: {  // other players' infantry, most first
                    std::vector<std::pair<float, int>> v;
                    for (const Option& o : d.options) {
                        int theirs = 0, mine = 0;
                        for (int q = 0; q < g.numPlayers; ++q)
                            (q == p ? mine : theirs) += g.planets[size_t(o.id)].units[size_t(q)].count(UnitType::Infantry);
                        if (theirs > mine) v.push_back({float(theirs - mine), o.id});
                    }
                    std::sort(v.begin(), v.end(), [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first; });
                    Answer a;
                    for (size_t i = 0; i < v.size() && int(i) < d.maxPick; ++i) a.picks.push_back(v[i].second);
                    out = a;
                    return true;
                }
                case kTfAskArbitrate: {  // the cards worth least (below 2.5); a set number: the cheapest ones
                    Answer a;
                    auto val = [&](int id) { return id >= 1000 && id < 4000 ? aiTfCardValue(g, p, TfDeck(id / 1000), id % 1000)
                                                                            : aiTfCardValue(g, p, TfDeck::Ability, id); };
                    if (d.minPick > 0) {
                        std::vector<std::pair<float, int>> v;
                        for (const Option& o : d.options)
                            if (o.enabled) v.push_back({val(o.id), o.id});
                        std::sort(v.begin(), v.end());
                        for (int i = 0; i < d.minPick && i < int(v.size()); ++i) a.picks.push_back(v[size_t(i)].second);
                    } else {
                        for (const Option& o : d.options)
                            if (val(o.id) < 2.5f && int(a.picks.size()) < d.maxPick) a.picks.push_back(o.id);
                    }
                    out = a;
                    return true;
                }
                case kTfAskArbitrateWho: out = Answer(); return true;
                case kTfAskSearch:
                    out = one(best([&](int id) { return aiTfCardValue(g, p, TfDeck(id / 1000), id % 1000); }));
                    return true;
                case kTfAskKill:  // the most expensive unit of the most dangerous player
                    out = one(best([&](int id) {
                        if (id < 0) return 0.1f;
                        const int q = id / 1000, t = id % 1000;
                        if (q == p) return -10.f;
                        return 0.5f * float(unitDef(g, q, UnitType(t)).cost2) * (1.f + 0.1f * std::max(0.f, playerThreat(g, p, q)));
                    }));
                    return true;
                case kTfAskTakeCard: out = one(best([&](int c) { return aiCardKeepValue(c); })); return true;
                case kTfAskGiveTg: out = one(best([&](int q) { return -playerThreat(g, p, q); })); return true;
                case kTfAskPurge:  // the leader's best ability (never our own)
                case kTfAskClaim: {
                    out = one(best([&](int id) {
                        if (id < 0) return 0.5f;
                        const int q = id / 1000;
                        if (q == p) return -10.f;
                        return aiTfCardValue(g, q, TfDeck::Ability, id % 1000) + (d.value == kTfAskPurge ? playerThreat(g, p, q) * 0.3f : 0.f);
                    }));
                    return true;
                }
                default: break;
            }
            break;
        }
        case Ab::TfGenome:
            if (d.value == tfg::Experimental && !has(d, 2)) {  // (0.89.89) our own payment: the spare infantry pay
                out = one(infantryToPay(g, p, d));
                return true;
            }
            if (d.value == tfg::Valiant && has(d, 2)) {  // (0.89.89) another player's unit: roll when the loser-to-be leads the table
                const int opp = d.targetPlayer;
                float top = -1e9f;
                for (int q = 0; q < g.numPlayers; ++q)
                    if (q != p && !g.players[size_t(q)].eliminated) top = std::max(top, playerThreat(g, p, q));
                out = one(opp >= 0 && opp < g.numPlayers && playerThreat(g, p, opp) >= top - 1.f ? 1 : 0);
                return true;
            }
            break;
        case Ab::TfAbility:
        case Ab::TfParadigm:
        case Ab::TfCard:
            break;  // (the specific ones are answered where they are asked - else the default below)
        case Ab::TfReveal: {  // the computer players reveal everything at once
            Answer a;
            for (const Option& o : d.options)
                if (o.enabled && o.id >= 0) a.picks.push_back(o.id);
            if (a.picks.empty() && has(d, -1)) a.picks.push_back(-1);
            out = a;
            return true;
        }
        default: break;
    }
    // default: yes / the first option
    if (has(d, 1) && has(d, 0) && d.options.size() == 2) {
        out = one(1);
        return true;
    }
    for (const Option& o : d.options)
        if (o.enabled) {
            out = one(o.id);
            return true;
        }
    return false;
}

}  // namespace ti
