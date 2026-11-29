// Twilight's Fall (0.89.0, docs/design/twilights_fall.md): the indices of its cards (the order of the tables tools/gen_data.py
// writes - kTfAbilities, kTfUpgrades, kTfGenomes, kTfParadigms, kTfEdicts) and the read-only helpers the rules, the AI and the
// screens share. Nothing here changes a game; with the mode off every helper says "no" and the game plays as before.
#pragma once
#include "engine/state.h"

namespace ti {

// kTfAbilities
namespace tfa {
enum : int {
    Mitosis, Stymie, Bioplasmosis, Armada, Munitions, NonEuclidean, Scavenge, Nomadic, ChaosMapping, StellarGenesis, StarForge,
    MagmusReactor, GuildShips, SledFactories, Qdn, Versatile, OrbitalDrop, SpecOps, QuantumEntanglement, Slipstream,
    DimensionalSplicer, Assimilate, Harrow, InheritanceSystems, Ambush, Pillage, MirrorComputing, Foresight, Telepathic,
    Neuroglaive, SingularityX, SingularityY, SingularityZ, Unrelenting, ValkyrieVanguard, ValkyrieWeave, Scc, ERes,
    TacticalBrilliance, Reclamation, Htp, LazaxGateFolding, InstinctTraining, NullificationField, PeaceAccords, Indoctrination,
    Devotion, YinAscendant, Scheming, Crafty, StallTactics, QuantumDrive, FuturePath, Tcs, Terraform, Abundance, Awaken,
    Supercharge, DistantSuns, Fabrication, Crucible, Amalgamation, DimensionalTear, RaidFormation, Ahl, Zealous, Aetherstream,
    Voidborn, Overwatch, Liberate, Proxima, BioSynthetic, Subatomic, EntropicHarvest, Smothering, Pacifist, RadicalAdvancement,
    GeneticResearch, SurvivalInstinct, CourierTransport, Nanomachines, PuppetCouncil, Asn, FleetLogistics, BurningEye,
    NeuralParasite, Planesplitter, Count
};
}
// kTfUpgrades
namespace tfu {
enum : int {
    GuildAgents, LetaniWarrior, YinClone, ValefarPrime, EidolonTerminus, EidolonLandwaster, HybridCrystal, Triune, Morphwing,
    StrikeWingAlpha, Exile, Linkship, Corsair, AhkSylFier, Saggitaria, Vortexer, AdvancedCarrier, Ambassador, Dawncrusher,
    Exotrireme, SuperDreadnought, PrototypeWarSun, UniversityWarSun, DragonFreed, HelTitan, KeeperMatrix, JusticerRail,
    ProductionBiomes, FloatingFactories, HeliosEntity, EchoOfAscension, Count
};
}
// kTfGenomes (each an agent's ability: kTfGenomes[i].leader is its kLeaders entry)
namespace tfg {
enum : int {
    Action, Altruistic, Aristocratic, Breach, Brutal, Captains, Clever, Cosmic, Courier, Curious, Deployment, Diplomatic, Divine,
    Enigmatic, Experimental, Human, Hyper, Investment, Limit, Mirror, Molten, Pacific, Ravenous, Recursive, Research, Scornful,
    Silver, Swarm, Splitting, Temporal, Valiant, Count
};
}
// kTfParadigms (each a hero's: kTfParadigms[i].leader)
namespace tfp {
enum : int {
    ArtemirisAscendant, Awakening, VoidTransference, DimensionalReflection, Diaspora, LayOfLisis, Extortion, OpeningTheEye,
    LimitBreak, ForgeLegend, TimeWarp, VoiceOfTheCouncil, SinsOfTheFather, ChangingTheWays, Brilliance, TwilightDirective,
    Insurrection, WitchingHour, Poison, EternitysEnd, GravitationalCollapse, Overgrowth, EventHorizon, DevourWorld,
    LawsUnwritten, FlockMigration, Sanction, BroodSwarm, BlessingOfTheYin, WindsOfChange, IntelligenceUnshackled, Count
};
}
// kTfEdicts
namespace tfe {
enum : int { Splice, Bless, Execute, Convene, Censure, Foretell, Artifice, Arise, Arbitrate, LegacyOfIxth, Count };
}
// The splice decks (TfSplice::kind and the like)
enum class TfDeck : int8_t { Ability = 0, Upgrade = 1, Genome = 2, Paradigm = 3 };

inline bool tfOn(const Game& g) { return (g.modules & kModTwilight) != 0; }
// p owns this card, face up (a face-down card of the Veiled Heart variant has no effect)
inline bool tfHasAb(const Game& g, int p, int a) {
    if (!tfOn(g) || p < 0 || p >= g.numPlayers) return false;
    const TfHand& h = g.players[size_t(p)].tf;
    return h.ab.has(a) && !h.abHidden.has(a);
}
// a faction ability with a Twilight's Fall card: the card in this mode, the faction otherwise (isFaction)
bool facAb(const Game& g, int p, const char* factionKey, int a);
// ... or the card's text through a singularity token on it (Singularity X / Y / Z: "this card gains that card's text")
bool tfAbility(const Game& g, int p, int a);
inline bool tfHasUp(const Game& g, int p, int u) {
    if (!tfOn(g) || p < 0 || p >= g.numPlayers) return false;
    const TfHand& h = g.players[size_t(p)].tf;
    return h.up.has(u) && !h.upHidden.has(u);
}
inline bool tfHasGenome(const Game& g, int p, int x) {
    if (!tfOn(g) || p < 0 || p >= g.numPlayers) return false;
    const TfHand& h = g.players[size_t(p)].tf;
    return h.gen.has(x) && !h.genHidden.has(x);
}
inline bool tfHasParadigm(const Game& g, int p, int x) {
    if (!tfOn(g) || p < 0 || p >= g.numPlayers) return false;
    const TfHand& h = g.players[size_t(p)].tf;
    return h.par.has(x) && !h.parHidden.has(x);
}
// (0.89.1) the Veiled Heart variant: card c is held face down by a player other than the viewer (its name is secret to the viewer)
inline bool tfHiddenFrom(const Game& g, int viewer, TfDeck d, int c) {
    if (!g.tf.veiled || c < 0) return false;
    for (int q = 0; q < g.numPlayers; ++q) {
        if (q == viewer) continue;
        const TfHand& h = g.players[size_t(q)].tf;
        switch (d) {
            case TfDeck::Ability: if (h.ab.has(c) && h.abHidden.has(c)) return true; break;
            case TfDeck::Upgrade: if (h.up.has(c) && h.upHidden.has(c)) return true; break;
            case TfDeck::Genome: if (h.gen.has(c) && h.genHidden.has(c)) return true; break;
            case TfDeck::Paradigm: if (h.par.has(c) && h.parHidden.has(c)) return true; break;
        }
    }
    return false;
}
// the ability card with a commander's words (the faction's commander), -1 none
int tfAbilityOfCommander(const char* factionKey);
// (0.89.88) the words the borrowed faction code says, in Twilight's Fall's names: an agent's name -> its genome ("Brother Milor" ->
// "Splitting Genome"), a hero's -> its paradigm, a commander's -> the ability card with its words, "Agent:" -> "Genome:" ... Used on
// the game log / feed (Engine::emit) and on the questions as the screens show them (DecisionUI) - never on what the computer players
// read, which keeps the original words
void tfRename(std::string& s);
int tfParadigmCount(const Game& g, int p);  // face-up paradigms
// the genome / paradigm whose card is this kLeaders entry (-1 none)
int tfGenomeOfLeader(int leader);
int tfParadigmOfLeader(int leader);
// the genome whose ability is this faction's agent (Nomad: nth = 0 Mercer, 1 Thundarian, 2 Artuno), -1 none
int tfGenomeOfFaction(const char* factionKey, int nth = 0);
int tfParadigmOfFaction(const char* factionKey);
// the ability card whose text is this technology (techKey) in Twilight's Fall (-1 none): the generic technologies' texts the
// engine already has, under the ability's gate (ownsTechKey)
int tfAbilityOfTech(const char* techKey);
bool tfOwnsTechKey(const Game& g, int p, const char* key);  // ownsTechKey in Twilight's Fall
bool tfAliasExhausts(const char* techKey);  // its ability card exhausts too
// technologies of this colour for objectives (abilities of the colour); unit upgrade technologies (unit upgrade cards + the
// faction technologies count as nothing)
int tfTechCount(const Game& g, int p, TechColor c);
int tfUnitUpgradeCount(const Game& g, int p);
void tfSpecialtyCounts(const Game& g, int p, int k, int out[4], std::vector<int>* used);
// the strategy cards: kTfStrategy names (Lux .. Aeterna)
const char* tfStrategyName(int card);
// the faction reference cards of the starting draft (priority > 0 and in the game's modules)
std::vector<int> tfReferenceDeck(int modules, int extras);
int tfPriority(int faction);  // its reference card's priority number (the Keleres: 23)
// the king this player is (kTfKings index), -1 none
int tfKingOf(const Game& g, int p);
bool tfKingIs(const Game& g, int p, const char* key);  // this player is that king ("blacktf" ...)
// the deck of a splice type
std::vector<int16_t>& tfDeckOf(Game& g, TfDeck d);
const char* tfDeckName(TfDeck d);  // "ability", "unit upgrade", "genome", "paradigm"
const char* tfCardName(TfDeck d, int card);
const char* tfCardText(TfDeck d, int card);
int tfCardOrigin(TfDeck d, int card);  // kFactions index
// a player's cards of a type (face up and face down), in table order
std::vector<int> tfCardsOf(const Game& g, int p, TfDeck d, bool faceUpOnly = false);
// how many abilities this player owns of a technology colour (Genetic Research) / with this faction origin (Scarab)
int tfOriginCount(const Game& g, int p, int origin);

}  // namespace ti
