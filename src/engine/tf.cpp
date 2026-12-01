// Twilight's Fall (0.89.0): read-only helpers (tf.h).
#include "engine/tf.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include "engine/query.h"

namespace ti {

bool tfAbility(const Game& g, int p, int a) {
    if (tfHasAb(g, p, a)) return true;
    if (!tfOn(g) || p < 0 || p >= g.numPlayers) return false;
    // Singularity X / Y / Z (Nekro origin): "While that token is on a card, this card gains that card's text"
    for (int k = 0; k < 3; ++k)
        if (g.tf.singularity[k] == a && tfHasAb(g, p, tfa::SingularityX + k)) return true;
    return false;
}

bool facAb(const Game& g, int p, const char* factionKey, int a) { return tfOn(g) ? tfAbility(g, p, a) : isFaction(g, p, factionKey); }

int tfAbilityOfCommander(const char* k) {
    struct C {
        const char* faction;
        int ab;
    };
    static const C kC[] = {{"sardakk", tfa::ValkyrieVanguard}, {"jolnar", tfa::TacticalBrilliance}, {"argent", tfa::Zealous},
                           {"muaat", tfa::StellarGenesis},     {"nomad", tfa::QuantumDrive},        {"empyrean", tfa::Overwatch},
                           {"titans", tfa::Abundance},         {"crimson", tfa::EntropicHarvest},   {"firmament", tfa::BurningEye},
                           {"bastion", tfa::BioSynthetic}};
    for (const C& c : kC)
        if (!std::strcmp(c.faction, k)) return c.ab;
    return -1;
}

void tfRename(std::string& s) {
    static thread_local std::vector<std::pair<std::string, std::string>> table;
    if (table.empty()) {
        auto add = [&](const std::string& from, const std::string& to) {
            if (!from.empty() && from != to) table.push_back({from, to});
        };
        for (int i = 0; i < kTfGenomeCount; ++i)
            if (kTfGenomes[i].leader >= 0) add(kLeaders[kTfGenomes[i].leader].name, kTfGenomes[i].name);
        for (int i = 0; i < kTfParadigmCount; ++i)
            if (kTfParadigms[i].leader >= 0) add(kLeaders[kTfParadigms[i].leader].name, kTfParadigms[i].name);
        // the shorter forms the faction code says (after the full names: longest first below)
        static const char* const kShort[][2] = {
            {"Xander", "Action Genome"},       {"Mendosa", "Captain's Genome"},    {"Mercer", "Deployment Genome"},
            {"Taivra", "Enigmatic Genome"},    {"Artuno", "Investment Genome"},   {"Thundarian", "Temporal Genome"},
            {"Kyver", "Extortion"},            {"Jace X", "Twilight Directive"},  {"Ipswitch", "Insurrection"},
            {"Ba'al", "Gravitational Collapse"}, {"Sh'val", "Brood Swarm"},       {"Dannel", "Blessing of the Yin"},
            // the commanders whose words are an ability card's (tfAbilityOfCommander; Magmus says Stellar Genesis itself - "Magmus
            // Reactor" is a card too)
            {"G'hom Sek'kus", "Valkyrie Vanguard"}, {"Agnlan Oln", "Tactical Brilliance"}, {"Trrakan Aun Zulok", "Zealous"},
            {"Navarch Feng", "Quantum Drive"}, {"Xuange", "Overwatch"},          {"Tungstantus", "Abundance"},
            {"Ahk Siever", "Entropic Harvest"}, {"Captain Aroz", "The Burning Eye"}, {"Nip and Tuck", "Bio-Synthetic Synergy"},
            // faction abilities with another name on the card
            {"Council Patronage", "Puppet Council"}, {"Research Team", "Pacifist"},
            // the faction unit upgrades the unit upgrade cards are
            {"Exotrireme II", "Exotrireme"},   {"Super-Dreadnought II", "Super-Dreadnought"}, {"Strike Wing Alpha II", "Strike Wing Alpha"},
            {"Hybrid Crystal Fighter II", "Hybrid Crystal Fighter"}, {"Prototype War Sun II", "Prototype War Sun"},
            {"Advanced Carrier II", "Advanced Carrier"}, {"Hel-Titan II", "Hel-Titan"}, {"Letani Warrior II", "Letani Warrior"},
            // the leader words on the option labels
            {"Agent: ", "Genome: "},           {"Hero: ", "Paradigm: "},
            // (0.89.88) the strategy card the Construction code plays: Civitas
            {"Construction", "Civitas"}};
        for (const auto& k : kShort) add(k[0], k[1]);
        std::stable_sort(table.begin(), table.end(), [](const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b) {
            return a.first.size() > b.first.size();
        });
    }
    if (s.empty()) return;
    for (const auto& kv : table) {
        size_t at = s.find(kv.first);
        while (at != std::string::npos) {
            // a whole name only (not the inside of a longer word), and not a TF name the text already says
            const bool before = at == 0 || !std::isalnum(static_cast<unsigned char>(s[at - 1]));
            const size_t end = at + kv.first.size();
            const bool after = end >= s.size() || !std::isalnum(static_cast<unsigned char>(s[end])) || kv.first.back() == ' ';
            if (before && after) {
                s.replace(at, kv.first.size(), kv.second);
                at = s.find(kv.first, at + kv.second.size());
            } else {
                at = s.find(kv.first, at + 1);
            }
        }
    }
}

int tfParadigmCount(const Game& g, int p) {
    if (!tfOn(g) || p < 0 || p >= g.numPlayers) return 0;
    const TfHand& h = g.players[size_t(p)].tf;
    int n = 0;
    for (int i = 0; i < kTfParadigmCount; ++i)
        if (h.par.has(i) && !h.parHidden.has(i)) ++n;
    return n;
}

int tfGenomeOfLeader(int leader) {
    for (int i = 0; i < kTfGenomeCount; ++i)
        if (kTfGenomes[i].leader == leader) return i;
    return -1;
}
int tfParadigmOfLeader(int leader) {
    for (int i = 0; i < kTfParadigmCount; ++i)
        if (kTfParadigms[i].leader == leader) return i;
    return -1;
}
int tfGenomeOfFaction(const char* factionKey, int nth) {
    if (!std::strcmp(factionKey, "nomad")) {
        static const char* const kNomad[3] = {"nomadagentmercer", "nomadagentthundarian", "nomadagentartuno"};
        for (int i = 0; i < kTfGenomeCount; ++i)
            if (!std::strcmp(kTfGenomes[i].key, kNomad[nth < 0 || nth > 2 ? 0 : nth])) return i;
        return -1;
    }
    const int f = findFaction(factionKey);
    if (f < 0) return -1;
    for (int i = 0; i < kTfGenomeCount; ++i)
        if (kTfGenomes[i].origin == f && kLeaders[kTfGenomes[i].leader].faction == f) return i;
    return -1;
}
int tfParadigmOfFaction(const char* factionKey) {
    const int f = findFaction(factionKey);
    if (f < 0) return -1;
    for (int i = 0; i < kTfParadigmCount; ++i)
        if (kTfParadigms[i].origin == f && kLeaders[kTfParadigms[i].leader].faction == f) return i;
    return -1;
}

namespace {
// Abilities whose words are those of a technology the engine already plays (checked one by one against the cards - see the
// notes in rules_tf2.cpp): in Twilight's Fall, ownsTechKey(key) is true for the owner of the ability card
struct TechAlias {
    int ab;
    const char* tech;
    bool exhausts;  // the ability card says "exhaust this card" too (else the technology's exhaust is not there)
};
const TechAlias kTechAlias[] = {
    {tfa::Bioplasmosis, "bio", false},      {tfa::NonEuclidean, "nes", false},      {tfa::MagmusReactor, "mr", false},
    {tfa::Qdn, "qdn", false},               {tfa::DimensionalSplicer, "ds", false}, {tfa::MirrorComputing, "mc", false},
    {tfa::Neuroglaive, "ng", false},        {tfa::ValkyrieWeave, "vpw", false},     {tfa::Scc, "scc", false},
    {tfa::ERes, "ers", false},              {tfa::Htp, "htp", false},               {tfa::InstinctTraining, "it", false},
    {tfa::NullificationField, "nf", true},  {tfa::Tcs, "tcs", false},               {tfa::Ahl, "ah", false},
    {tfa::Aetherstream, "as", false},       {tfa::Proxima, "proxima", false},       {tfa::Asn, "asn", false},
    {tfa::FleetLogistics, "fl", false},     {tfa::Nanomachines, "nanomachines", true}, {tfa::ChaosMapping, "cm", false},
    {tfa::Subatomic, "subatomic", false},   {tfa::NeuralParasite, "parasite-obs", false}, {tfa::NeuralParasite, "parasite-firm", false},
};
}  // namespace

bool tfAliasExhausts(const char* techKey) {
    for (const TechAlias& t : kTechAlias)
        if (!std::strcmp(t.tech, techKey)) return t.exhausts;
    return true;
}

int tfAbilityOfTech(const char* techKey) {
    for (const TechAlias& t : kTechAlias)
        if (!std::strcmp(t.tech, techKey)) return t.ab;
    return -1;
}

bool tfOwnsTechKey(const Game& g, int p, const char* key) {
    if (p < 0 || p >= g.numPlayers) return false;
    const uint8_t ft = g.players[size_t(p)].tf.techs;
    // the kings' faction technologies: Wavelength = "Your ships can move into and through asteroid fields" (Antimass Deflectors'
    // first sentence) + "When you activate a system, you may explore 1 planet ..." (Scanlink Drone Network's words); Antimatter =
    // Dark Energy Tap's two abilities
    if (!std::strcmp(key, "amd") || !std::strcmp(key, "sdn")) return (ft & 1) != 0;
    if (!std::strcmp(key, "det")) return (ft & 2) != 0;
    const int a = tfAbilityOfTech(key);
    return a >= 0 && tfAbility(g, p, a);
}

int tfTechCount(const Game& g, int p, TechColor c) {
    if (p < 0 || p >= g.numPlayers) return 0;
    const TfHand& h = g.players[size_t(p)].tf;
    int n = 0;
    for (int a = 0; a < kTfAbilityCount; ++a)
        if (h.ab.has(a) && !h.abHidden.has(a) && kTfAbilities[a].color == c) ++n;
    return n;
}
// "When scoring objectives, players may exhaust planets that have technology specialties. Each planet exhausted in this way counts
// as one technology of the corresponding color." - out[] holds the abilities per colour; each ready specialty planet p controls
// is added where it helps reach k (single-colour planets first); used: the planets it took
void tfSpecialtyCounts(const Game& g, int p, int k, int out[4], std::vector<int>* used) {
    std::vector<std::pair<int, int>> planets;  // (colour bits, planet)
    for (size_t x = 0; x < g.planets.size(); ++x) {
        const PlanetState& ps = g.planets[x];
        if (ps.owner != p || ps.exhausted || ps.destroyed) continue;
        const int bits = planetSkips(g, int(x)) & 15;
        if (bits) planets.push_back({bits, int(x)});
    }
    std::sort(planets.begin(), planets.end(),
              [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return __builtin_popcount(a.first) < __builtin_popcount(b.first); });
    for (const auto& pr : planets) {
        int bestC = -1;
        for (int c = 0; c < 4; ++c)
            if (((pr.first >> c) & 1) && out[c] < k && (bestC < 0 || out[c] > out[bestC])) bestC = c;  // (the colour nearest to k)
        if (bestC < 0) continue;
        ++out[bestC];
        if (used) used->push_back(pr.second);
    }
}

int tfUnitUpgradeCount(const Game& g, int p) {
    if (p < 0 || p >= g.numPlayers) return 0;
    const TfHand& h = g.players[size_t(p)].tf;
    int n = 0;
    for (int u = 0; u < kTfUpgradeCount; ++u)
        if (h.up.has(u) && !h.upHidden.has(u)) ++n;
    return n;
}

const char* tfStrategyName(int card) { return card >= 0 && card < 8 ? kTfStrategy[card].name : "?"; }

int tfPriority(int faction) {
    if (faction < 0 || faction >= kFactionCount) return 0;
    if (!std::strcmp(kFactions[faction].key, "keleres")) return 23;  // (AsyncTI4 "keleresm"; the reference card's number)
    return kFactionPriority[faction];
}

std::vector<int> tfReferenceDeck(int modules, int extras) {
    std::vector<int> out;
    for (int f = 0; f < kFactionCount; ++f) {
        const FactionDef& d = kFactions[f];
        if (tfPriority(f) <= 0) continue;
        if (d.source == Source::ThundersEdge && (!(modules & kModThundersEdge) || !std::strcmp(d.key, "obsidian"))) continue;
        if (!std::strcmp(d.key, "keleres") && !(extras & 2)) continue;
        if (d.source != Source::Base && d.source != Source::PoK && d.source != Source::ThundersEdge) continue;
        out.push_back(f);
    }
    return out;
}

int tfKingOf(const Game& g, int p) {
    if (p < 0 || p >= g.numPlayers) return -1;
    for (int k = 0; k < kTfKingCount; ++k)
        if (kTfKings[k].faction == g.players[size_t(p)].faction) return k;
    return -1;
}

bool tfKingIs(const Game& g, int p, const char* key) {
    if (!tfOn(g)) return false;
    const int k = tfKingOf(g, p);
    return k >= 0 && !std::strcmp(kTfKings[k].key, key);
}

std::vector<int16_t>& tfDeckOf(Game& g, TfDeck d) {
    switch (d) {
        case TfDeck::Ability: return g.tf.abDeck;
        case TfDeck::Upgrade: return g.tf.upDeck;
        case TfDeck::Genome: return g.tf.genDeck;
        case TfDeck::Paradigm: break;
    }
    return g.tf.parDeck;
}
const char* tfDeckName(TfDeck d) {
    switch (d) {
        case TfDeck::Ability: return "ability";
        case TfDeck::Upgrade: return "unit upgrade";
        case TfDeck::Genome: return "genome";
        case TfDeck::Paradigm: break;
    }
    return "paradigm";
}
const char* tfCardName(TfDeck d, int c) {
    switch (d) {
        case TfDeck::Ability: return c >= 0 && c < kTfAbilityCount ? kTfAbilities[c].name : "?";
        case TfDeck::Upgrade: return c >= 0 && c < kTfUpgradeCount ? kTfUpgrades[c].name : "?";
        case TfDeck::Genome: return c >= 0 && c < kTfGenomeCount ? kTfGenomes[c].name : "?";
        case TfDeck::Paradigm: break;
    }
    return c >= 0 && c < kTfParadigmCount ? kTfParadigms[c].name : "?";
}
const char* tfCardText(TfDeck d, int c) {
    switch (d) {
        case TfDeck::Ability: return c >= 0 && c < kTfAbilityCount ? kTfAbilities[c].text : "";
        case TfDeck::Upgrade: return c >= 0 && c < kTfUpgradeCount ? kTfUpgrades[c].text : "";
        case TfDeck::Genome: return c >= 0 && c < kTfGenomeCount ? kTfGenomes[c].text : "";
        case TfDeck::Paradigm: break;
    }
    return c >= 0 && c < kTfParadigmCount ? kTfParadigms[c].text : "";
}
int tfCardOrigin(TfDeck d, int c) {
    switch (d) {
        case TfDeck::Ability: return c >= 0 && c < kTfAbilityCount ? kTfAbilities[c].origin : -1;
        case TfDeck::Upgrade: return c >= 0 && c < kTfUpgradeCount ? kTfUpgrades[c].origin : -1;
        case TfDeck::Genome: return c >= 0 && c < kTfGenomeCount ? kTfGenomes[c].origin : -1;
        case TfDeck::Paradigm: break;
    }
    return c >= 0 && c < kTfParadigmCount ? kTfParadigms[c].origin : -1;
}

std::vector<int> tfCardsOf(const Game& g, int p, TfDeck d, bool faceUpOnly) {
    std::vector<int> out;
    if (p < 0 || p >= g.numPlayers) return out;
    const TfHand& h = g.players[size_t(p)].tf;
    const TfBits* own = &h.ab;
    const TfBits* hid = &h.abHidden;
    int n = kTfAbilityCount;
    if (d == TfDeck::Upgrade) own = &h.up, hid = &h.upHidden, n = kTfUpgradeCount;
    if (d == TfDeck::Genome) own = &h.gen, hid = &h.genHidden, n = kTfGenomeCount;
    if (d == TfDeck::Paradigm) own = &h.par, hid = &h.parHidden, n = kTfParadigmCount;
    for (int i = 0; i < n; ++i)
        if (own->has(i) && (!faceUpOnly || !hid->has(i))) out.push_back(i);
    return out;
}

int tfOriginCount(const Game& g, int p, int origin) {
    int n = 0;
    for (TfDeck d : {TfDeck::Ability, TfDeck::Upgrade, TfDeck::Genome, TfDeck::Paradigm})
        for (int c : tfCardsOf(g, p, d, true))
            if (tfCardOrigin(d, c) == origin) ++n;
    return n;
}

}  // namespace ti
