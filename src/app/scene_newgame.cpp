// New game setup: number of players, victory point goal, the round-1 trade
// house rule, galaxy draft, AI speed, and (0.19.0, owner) the Faction Menu:
// for every seat who plays it (you, another person at the same device -
// hot-seat - or the computer), its faction (or Random), colour, and for
// computer players their difficulty (Competitive by default) and personality.
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <array>
#include <cstring>
#include <memory>

#include "game/habits.h"
#include "app/app.h"
#include "app/title_ui.h"
#include "audio/audio.h"
#include "ui/backdrops.h"
#include "ui/newgame_bg.h"
#include "ui/retro.h"
#include "core/log.h"
#include "engine/data.h"
#include "engine/map.h"
#include "engine/personality.h"
#include "game/session.h"
#include "game/saves.h"
#include "gfx/font.h"
#include "gfx/image.h"
#include "ui/icons.h"
#include "ui/map_view.h"
#include "ui/theme.h"
#include "ui/transition.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/menu_page.h"
#include "ui/widgets.h"
#include "ui/pcolors.h"
#include "game/profile.h"
#include "game/league_run.h"
#include "game/leagues.h"

using namespace ti;

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);
std::unique_ptr<Scene> makeHostLobbyScene(const ti::Setup& s, const std::vector<int>& friendSeats, const std::vector<std::string>& labels,
                                          const std::string& hostLabel);  // (0.91.19, scene_online.cpp)
std::unique_ptr<Scene> makeEventsScene();  // scene_title.cpp (0.36.0): the galactic events list

namespace {

const char* kSpeedNames[4] = {"Slow", "Normal", "Fast", "Instant"};
// (0.74.0) A.I. = kAiLevelAI: experimental, no personality, plays only to win
constexpr int kLevelCount = 5;
const char* kLevels[kLevelCount] = {"Easy", "Normal", "Hard", "Competitive", "A.I."};
// (0.91.61) levels that think differently: Easy makes a person's mistakes, Hard and up punish them (ai_levels.cpp)
const char* kLevelInfo[kLevelCount] = {"Relaxed opponents who make a person's mistakes.", "They plan for objectives.",
                                       "They play to win by rounds 6-8 and punish mistakes.",
                                       "Sharpest play; personality habits toned down.",
                                       "Experimental: no personality; it plays only to win."};
uint32_t levelColour(int l) { return l >= kAiLevelAI ? rgb(255, 112, 140) : l == kAiLevelCompetitive ? theme::gold : theme::text; }

// The faction picker (0.28.2, owner): every faction as its emblem with name and a line
// about it; Thunder's Edge and Discordant Stars (fan-made) shown greyed, "coming soon".
// 0.43.0: the summary, difficulty and style of every faction, from the owner's faction strategy guide
// (tools/gen_guides.py writes the table).
struct GuideBlurb {
    const char* key;
    const char* difficulty;  // BEGINNER-FRIENDLY, INTERMEDIATE, ADVANCED or EXPERT
    const char* tags;        // the guide's style tags, comma separated
    const char* text;
};
#include "app/gen/faction_blurbs.inc"
const GuideBlurb* guideBlurbOf(int f) {
    if (f < 0) return nullptr;
    for (const GuideBlurb& b : kGuideBlurbs)
        if (!std::strcmp(b.key, kFactions[f].key)) return &b;
    return nullptr;
}
const char* blurbOf(int f) {
    if (f < 0) return "A faction chosen at random when the game starts.";
    const GuideBlurb* b = guideBlurbOf(f);
    return b ? b->text : "";
}
struct SoonFaction {
    const char* key;
    const char* name;
};
const SoonFaction kThundersEdge[] = {{"lastbastion", "Last Bastion"},          {"ralnel", "The Ral Nel Consortium"},
                                     {"deepwrought", "The Deepwrought Scholarate"}, {"crimson", "The Crimson Rebellion"},
                                     {"obsidian", "The Firmament / The Obsidian"}};
const SoonFaction kDiscordant[] = {
    {"axis", "The Shipwrights of Axis"},     {"bentor", "The Bentor Conglomerate"},   {"kjalengard", "The Berserkers of Kjalengard"},
    {"celdauri", "The Celdauri Trade Confederation"}, {"cheiran", "The Cheiran Hordes"}, {"cymiae", "The Savages of Cymiae"},
    {"dihmohn", "The Dih-Mohn Flotilla"},    {"edyn", "The Edyn Mandate"},           {"florzen", "The Florzen Profiteers"},
    {"freesystems", "The Free Systems Compact"}, {"ghemina", "The Ghemina Raiders"}, {"ghoti", "The Ghoti Wayfarers"},
    {"gledge", "The Gledge Union"},          {"ilyxum", "The Augurs of Ilyxum"},     {"kollecc", "The Kollecc Society"},
    {"kolume", "The Monks of Kolume"},       {"kortali", "The Kortali Tribunal"},    {"kyro", "The Kyro Sodality"},
    {"lanefir", "The Lanefir Remnants"},     {"lizho", "The Li-Zho Dynasty"},        {"ltokk", "The L'tokk Khrask"},
    {"mirveda", "The Mirveda Protectorate"}, {"mortheus", "The Glimmer of Mortheus"}, {"myko", "The Myko-Mentori"},
    {"nivyn", "The Nivyn Star Kings"},       {"nokar", "The Nokar Sellships"},       {"olradin", "The Olradin League"},
    {"rohdhna", "Roh'Dhna Mechatronics"},    {"tnelis", "The Tnelis Syndicate"},     {"vaden", "The Vaden Banking Clans"},
    {"vaylerian", "The Vaylerian Scourge"},  {"veldyr", "The Veldyr Sovereignty"},   {"rhodun", "The Zealots of Rhodun"},
    {"zelian", "The Zelian Purifier"}};
// Blue Reverie (0.83.0, TacticBlue): its factions in this game, playable one by one (owner 2026-11-23 20:58: only these five)
const SoonFaction kBlueReverie[] = {{"atokera", "The Atokera Legacy"}, {"belkosea", "The Belkosea Allied States"},
                                    {"pharadn", "The Pharad'n Order"}, {"qhet", "The Qhet Republic"},
                                    {"uydai", "The Uydai Conclave"}};

struct SeatSetup {
    bool human = false;
    int faction = -1;  // index into kFactions, -1 = random
    int tribunii = -1; // the Council Keleres: whose home they take (Mentak / Xxcha / Argent), -1 = random
    int color = -1;    // -1 = the next free colour
    int level = 3;     // computer difficulty (Competitive by default - owner)
    int arch = -1;     // computer personality, -1 = random
    std::string commander;  // (0.80.11) a rival commander you have beaten in the Career, sitting here ("" none)
};

class NewGameScene : public Scene {
public:
    explicit NewGameScene(bool twilight = false, bool online = false) : twilight_(twilight), online_(online) {
        std::vector<int> fs;
        for (int f = 0; f < kFactionCount; ++f)
            if (kFactions[f].source != Source::ThundersEdge && kFactions[f].source != Source::Discordant &&
                kFactions[f].source != Source::BlueReverie && kFactions[f].source != Source::TwilightsFall)
                fs.push_back(f);  // (Thunder's Edge, Discordant Stars, Blue Reverie: their own groups)
        std::sort(fs.begin(), fs.end(), [](int a, int b) { return std::strcmp(factionShortName(a), factionShortName(b)) < 0; });
        // the Council Keleres (0.21.0): random home, or the Mentak / Xxcha / Argent home
        const int keleres = findFaction("keleres");
        for (int f : fs) {
            factions_.push_back({f, -1});
            if (f == keleres)
                for (const char* k : {"mentak", "xxcha", "argent"}) factions_.push_back({f, findFaction(k)});
        }
    }
    static std::string choiceName(int f, int t) {
        if (f < 0) return "Random";
        if (f == findFaction("keleres")) return t < 0 ? "Keleres (random home)" : std::string("Keleres (") + factionShortName(t) + " home)";
        return factionShortName(f);
    }

    // 0.63.0 (owner's document): Mecatol Rex, Round 1 trade and AI speed moved into "Game options"; Hyperlanes into the Players
    // window; Galaxy opens its own window (draft / random / seed, fair or unbalanced, a preview)
    enum Row { kPlayers, kSeats, kVP, kGalaxy, kOptions, kStart, kRows };
    enum Col { kWho, kFaction, kColour, kLevel, kPers, kCols };

    int humans() const {
        int n = 0;
        for (int i = 0; i < players_; ++i)
            if (seats_[size_t(i)].human) ++n;
        return n;
    }
    // the seat you sit in: the one at the bottom of the map if a person plays it, else the first person's
    int layout() const { return hyperlanes_ ? 0 : 1; }  // (0.58.0) Setup::layout
    int primary() const {
        const int bottom = std::max(0, southernmostSeat(players_, layout()));
        if (seats_[size_t(bottom)].human) return bottom;
        for (int i = 0; i < players_; ++i)
            if (seats_[size_t(i)].human) return i;
        return -1;
    }
    void resetSeats() {
        for (SeatSetup& s : seats_) s = SeatSetup();
        const int bottom = std::max(0, southernmostSeat(players_, layout()));
        seats_[size_t(bottom)].human = true;
        seats_[size_t(bottom)].color = myColor_;
        if (online_) seats_[size_t((bottom + 1) % players_)].human = true;  // (0.91.19) a friend's seat to begin with
    }
    // (0.91.19) a seat as the online lobby shows it: "Seat 2 - Sol" / "Seat 2 - Random faction"
    std::string seatLabel(int i) const {
        const SeatSetup& st = seats_[size_t(i)];
        return "Seat " + std::to_string(i + 1) + " - " + (st.faction < 0 ? std::string("Random faction") : choiceName(st.faction, st.tribunii));
    }

    // ---------------------------------------------------------------- the faction menu
    bool factionOffered(int f) const {  // (in the faction list for the modules ticked)
        for (const auto& e : factions_)
            if (e.first == f) return true;
        return false;
    }
    bool factionFree(int f, int except, int tribunii = -1) const {
        for (int i = 0; i < players_; ++i) {
            if (i == except) continue;
            const SeatSetup& o = seats_[size_t(i)];
            if (o.faction == f) return false;
            if (tribunii >= 0 && o.faction == tribunii) return false;  // that home is in use
            if (o.tribunii >= 0 && o.tribunii == f) return false;      // the Keleres took this home
        }
        return true;
    }
    bool colourFree(int c, int except) const {
        if (!profile::colourUnlocked(c)) return false;  // 0.80.0: a league's colour, not earned yet
        for (int i = 0; i < players_; ++i)
            if (i != except && seats_[size_t(i)].color == c) return false;
        return true;
    }
    void change(int step) {
        SeatSetup& s = seats_[size_t(seatSel_)];
        switch (Col(colSel_)) {
            case kWho:
                if (online_ && seatSel_ == primary()) break;  // (0.91.19) the host's own seat stays theirs
                s.human = !s.human;
                break;
            case kFaction: {  // Random, then the factions in name order, skipping ones other seats took
                const int count = int(factions_.size());
                const int n = count + 1;
                int pos = 0;
                for (int k = 0; k < count; ++k)
                    if (factions_[size_t(k)].first == s.faction && factions_[size_t(k)].second == s.tribunii) pos = k + 1;
                for (int tries = 0; tries < n; ++tries) {
                    pos = ((pos + step) % n + n) % n;
                    const int f = pos == 0 ? -1 : factions_[size_t(pos - 1)].first;
                    const int t = pos == 0 ? -1 : factions_[size_t(pos - 1)].second;
                    if (f < 0 || factionFree(f, seatSel_, t)) {
                        s.faction = f;
                        s.tribunii = t;
                        break;
                    }
                    step = step > 0 ? 1 : -1;
                }
                break;
            }
            case kColour: {  // Auto, then the sixteen colours (0.62.0: the classic 8 + 8 new), skipping taken ones
                constexpr int kPos = pcolours::kCount + 1;
                int pos = s.color + 1;
                for (int tries = 0; tries < kPos; ++tries) {
                    pos = ((pos + (step > 0 ? 1 : -1)) % kPos + kPos) % kPos;
                    const int c = pos - 1;
                    if (c < 0 || colourFree(c, seatSel_)) {
                        s.color = c;
                        break;
                    }
                }
                break;
            }
            case kLevel:
                if (!s.human) s.level = ((s.level + (step > 0 ? 1 : -1)) % kLevelCount + kLevelCount) % kLevelCount;
                break;
            case kPers:
                if (!s.human && s.level < kAiLevelAI) {  // (the A.I. has no personality)
                    const int m = int(Arch::Count) + 1;  // Random + the archetypes
                    if (!s.commander.empty()) s.commander.clear(), s.arch = step > 0 ? -2 : int(Arch::Count);  // (back to the archetypes)
                    s.arch = ((s.arch + 1 + (step > 0 ? 1 : -1)) % m + m) % m - 1;
                }
                break;
            default: break;
        }
    }
    void updateMenu(const Input& in) {
        // 0.62.1 (owner's document: a Confirm button at the bottom - before, only B / Backspace / a right click left the table): the
        // button is a stop of its own after the last seat (and before the first); A, START or a click on it keeps the choices and goes
        // back to the New Game screen
        if (onConfirm_) {
            if (in.pressed(Btn::Up)) onConfirm_ = false, seatSel_ = players_ - 1;
            else if (in.pressed(Btn::Down)) onConfirm_ = false, seatSel_ = 0;
            else if (in.pressed(Btn::A) || in.pressed(Btn::B) || in.pressed(Btn::Start) || in.pressed(Btn::Menu)) menuOpen_ = onConfirm_ = false;
            return;
        }
        if (in.pressed(Btn::Up)) {
            if (seatSel_ == 0) onConfirm_ = true;
            else --seatSel_;
        }
        if (in.pressed(Btn::Down)) {
            if (seatSel_ >= players_ - 1) onConfirm_ = true;
            else ++seatSel_;
        }
        if (onConfirm_) return;
        if (in.pressed(Btn::Left)) colSel_ = (colSel_ + kCols - 1) % kCols;
        if (in.pressed(Btn::Right)) colSel_ = (colSel_ + 1) % kCols;
        if (in.pressed(Btn::A)) {
            if (colSel_ == kFaction) openPicker();  // 0.28.2 (owner): the faction picker
            else if ((colSel_ == kLevel || colSel_ == kPers) && !seats_[size_t(seatSel_)].human) openOpponent(colSel_ == kLevel ? 0 : 1);  // (0.91.37)
            else if (colSel_ == kColour) openOpt();
            else change(1);
        }
        if (in.pressed(Btn::Y)) change(-1);
        if (colSel_ == kFaction && in.pressed(Btn::R1)) change(5);
        if (colSel_ == kFaction && in.pressed(Btn::L1)) change(-5);
        if (in.pressed(Btn::X)) {  // back to random / automatic
            SeatSetup& s = seats_[size_t(seatSel_)];
            if (colSel_ == kFaction) s.faction = s.tribunii = -1;
            else if (colSel_ == kColour) s.color = -1;
            else if (colSel_ == kPers) s.arch = -1, s.commander.clear();
            else if (colSel_ == kLevel) s.level = 3;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Start) || in.pressed(Btn::Menu)) menuOpen_ = false;
    }

    void update(App& app, const Input& in, uint32_t now) override {
        teOn_ = (app.settings().getInt("modules", ti::kModCodex) & ti::kModThundersEdge) != 0;
        modules_ = app.settings().getInt("modules", ti::kModCodex) & ~ti::kModTwilight;
        if (twilight_) modules_ |= ti::kModTwilight;  // (0.89.1, owner: Twilight's Fall from the Campaigns screen, not a module)
        events_ = app.settings().getInt("events", 0);
        dsOn_ = (app.settings().getInt("modules", ti::kModCodex) & ti::kModDiscordant) != 0;
        // (0.85.3, owner: no Blue Reverie box - its factions are secret unlockables earned in the Career) on when any is unlocked
        brMask_ = profile::brUnlockedMask();
        brOn_ = brMask_ != 0;
        if (pending_) {  // the transition plays; then the game
            if (!startAt_) {
                startAt_ = now;
                transition::pickStyle();  // 0.58.4: blue or red Lazaxian letters, at random
                // 0.30.0 (owner): the title's song fades out with the flood; GAME START brings the game's
                audio::musicFadeOut(int(transition::kFlood + transition::kReveal / 2));
            }
            if (now - startAt_ >= transition::kFade + transition::kFlood) {
                transition::pending = true;
                std::unique_ptr<GameSession> s = std::move(pending_);
                app.pop();
                app.push(makeGameScene(std::move(s)));
            }
            return;
        }
        if (first_) {
            speed_ = app.settings().getInt("ai_speed", 1);
            players_ = std::max(3, std::min(8, app.settings().getInt("players", 6)));
            myColor_ = std::max(-1, std::min(pcolours::kCount - 1, app.settings().getInt("color", 0)));  // (0.62.0: up to the 16th)
            freeTrade_ = app.settings().getInt("trade_r1", 1) != 0;
            contested_ = app.settings().getInt("mecatol_contested", 1) != 0;  // (0.54.0)
            veiled_ = app.settings().getInt("tf_veiled", 0) != 0;               // (0.89.1) the Veiled Heart variant (Twilight's Fall)
            fog_ = app.settings().getInt("fog_of_war", 0) != 0;                 // (0.89.88) fog of war
            hyperlanes_ = app.settings().getInt("hyperlanes", 1) != 0;          // (0.58.0)
            draft_ = app.settings().getInt("galaxy_draft", 1) != 0;
            galaxy_ = std::max(0, std::min(2, app.settings().getInt("galaxy_mode", draft_ ? 1 : 0)));  // 0.43.0: + Seeded
            mapSeed_ = uint32_t(std::max(1, app.settings().getInt("map_seed", int(now % 99991u) + 1)));
            fair_ = app.settings().getInt("galaxy_fair", 1) != 0;  // (0.63.0)
            resetSeats();
            first_ = false;
        }
        if (pickerOpen_) {
            updatePicker(in);
            return;
        }
        if (optOpen_) {  // (0.61.4) the colour / difficulty / personality window
            updateOpt(in);
            return;
        }
        if (oppOpen_) {  // (0.91.37) the Opponent window
            updateOpponent(in);
            return;
        }
        if (menuOpen_) {
            updateMenu(in);
            return;
        }
        if (holo::on()) {
            updateTable(app, in, now);
            return;
        }
        if (pop_ != kNoPop) {  // (0.63.0) the Players, Galaxy and Game options windows
            updatePop(in, now);
            if (codexFlip_) {  // (0.88.2) Codex updates moved here from the Modules screen (the same setting)
                codexFlip_ = false;
                const int m = app.settings().getInt("modules", ti::kModCodex) ^ ti::kModCodex;
                app.settings().setInt("modules", m);
                app.settings().save();
                modules_ = m;
            }
            if (openEvents_) {  // (0.88.2) the galactic events list, from Game options
                openEvents_ = false;
                app.push(makeEventsScene());
            }
            return;
        }
        if (in.pressed(Btn::Up)) sel_ = (sel_ + kRows - 1) % kRows;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % kRows;
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            app.pop();
            return;
        }
        if (in.pressed(Btn::A)) {
            switch (sel_) {
                case kSeats:
                    menuOpen_ = true;
                    onConfirm_ = false;
                    seatSel_ = std::max(0, primary());
                    colSel_ = kFaction;
                    return;
                case kPlayers: openPop(kPopPlayers); return;
                case kGalaxy: openPop(kPopGalaxy); return;
                case kOptions: openPop(kPopOptions); return;
                case kVP: vp_ = nextVp(vp_, 1); break;  // (0.82.6, owner: 12 points as in the leagues)
                default: break;
            }
        }
        const int step = in.pressed(Btn::Right) ? 1 : in.pressed(Btn::Left) ? -1 : 0;
        if (step) {
            switch (sel_) {
                case kPlayers: setPlayers(players_ + step); break;
                case kVP: vp_ = nextVp(vp_, step); break;
                case kGalaxy: galaxy_ = (galaxy_ + (step > 0 ? 1 : 2)) % 3; break;  // Random, Draft, Seeded (0.43.0)
                default: break;
            }
        }
        if ((in.pressed(Btn::A) && sel_ == kStart) || in.pressed(Btn::Start)) start(app, now);
    }

    void setPlayers(int n) {
        players_ = std::max(3, std::min(8, n));
        resetSeats();
    }
    void setHyperlanes(bool on) {  // (0.58.0) the seat at the bottom of the map can change: your seat moves with it
        if (on == hyperlanes_) return;
        const int was = std::max(0, southernmostSeat(players_, layout()));
        hyperlanes_ = on;
        const int now2 = std::max(0, southernmostSeat(players_, layout()));
        if (was != now2) std::swap(seats_[size_t(was)], seats_[size_t(now2)]);
    }

    void start(App& app, uint32_t now) {
        const int me = primary();
        const bool watch = me < 0;  // nobody at the device: watch the computer play every seat
        app.settings().setInt("ai_speed", speed_);
        app.settings().setInt("players", players_);
        if (me >= 0) app.settings().setInt("color", seats_[size_t(me)].color);
        app.settings().setInt("trade_r1", freeTrade_ ? 1 : 0);
        app.settings().setInt("mecatol_contested", contested_ ? 1 : 0);
        if (twilight_) app.settings().setInt("tf_veiled", veiled_ ? 1 : 0);  // (0.89.1)
        app.settings().setInt("fog_of_war", fog_ ? 1 : 0);                   // (0.89.88)
        app.settings().setInt("hyperlanes", hyperlanes_ ? 1 : 0);
        app.settings().setInt("galaxy_draft", galaxy_ == 1 ? 1 : 0);
        app.settings().setInt("galaxy_mode", galaxy_);
        app.settings().setInt("map_seed", int(mapSeed_));
        app.settings().setInt("galaxy_fair", fair_ ? 1 : 0);
        app.settings().save();
        Setup s;
        s.players = players_;
        s.human = watch ? std::max(0, southernmostSeat(players_, layout())) : me;
        s.vpGoal = vp_;
        s.humanColor = -1;
        s.trade = 1 | (freeTrade_ ? 2 : 0) | 4 | 8;  // community X-1 trades; round-1 free refills when a bot plays Trade (house rule)
        s.draft = galaxy_ == 1 ? 1 : 0;            // players build the galaxy (0.15.0) or a random one
        s.mapSeed = galaxy_ == 2 ? mapSeed_ : 0;   // ...or the map of the player's number (0.43.0)
        s.unbalanced = galaxy_ != 2 && !fair_ ? 1 : 0;  // (0.63.0) "Fair slices" unticked: the first deal as it falls
        s.layout = layout();                        // the printed board without hyperlanes (0.58.0)
        s.modules = app.settings().getInt("modules", ti::kModCodex) & ~ti::kModTwilight;  // the Modules screen (0.31.0)
        if (twilight_) s.modules |= ti::kModTwilight;  // (0.89.1) Twilight's Fall: started from the Campaigns screen
        if (twilight_ && veiled_) s.tf |= 1;            // (0.89.1) the Veiled Heart variant
        s.fog = fog_ && !watch ? 1 : 0;                 // (0.89.88) fog of war: for the people at the table (watching: none)
        s.modules = (s.modules & ~ti::kModBlueReverie) | (brOn_ ? ti::kModBlueReverie : 0);  // (0.85.3: by the unlocks, not a box)
        s.brMask = brMask_;
        // (0.91.55, owner 2026-12-21: "Twilights Fall shouldn't have galactic events (it conflicts with some elements of the game
        // mode)") none in Twilight's Fall - the engine keeps them off too (Rules::tfSetupGame)
        if ((s.modules & ti::kModThundersEdge) && !twilight_) {  // galactic events (0.36.0): only the playable ones
            const int ev = app.settings().getInt("events", 0);
            for (int k = 0; k < ti::kEventCount; ++k)
                if (((ev >> k) & 1) && ti::galacticEvent(k).done) s.events |= 1 << k;
        }
        s.extras = 1 | 2 | 4 | 8 | 16 | 32 | 64 | (contested_ ? 128 : 0);  // Kingslay (0.19.0); the Keleres can be dealt (0.21.0);
                                                  // no random Rusher / Chaotic for Competitive bots (0.27.0);
                                                  // AIDA / X-1 in the agenda (0.30.0); Trade Convoys (0.32.0) and
                                                  // Dark Pact (0.32.1) as actions; Mecatol Rex contested (0.54.0)
        s.autoplay = watch;
        if (!watch) s.habits = habits::load(app.settings());  // (0.54.0) the bots know your habits from earlier games
        s.seed = now * 2654435761u ^ 0x7154u;
        s.factions.assign(players_, -1);
        s.colors.assign(players_, -1);
        s.levels.assign(players_, -1);
        s.archetypes.assign(players_, -1);
        s.tribunii.assign(players_, -1);
        int levelCount[kLevelCount] = {};
        for (int i = 0; i < players_; ++i) {
            const SeatSetup& st = seats_[size_t(i)];
            // (0.85.3: a Blue Reverie faction not unlocked - picked in an older version - is Random)
            s.factions[size_t(i)] = st.faction >= 0 && kFactions[st.faction].source == Source::BlueReverie && !brInPool(st.faction, kBrLevel, brMask_)
                                        ? -1 : st.faction;
            s.tribunii[size_t(i)] = st.tribunii;
            s.colors[size_t(i)] = st.color;
            if (st.human && i != s.human) s.humans |= 1 << i;
            if (!st.human || watch) {
                s.levels[size_t(i)] = st.level;
                s.archetypes[size_t(i)] = st.arch;
                ++levelCount[st.level];
            }
        }
        s.aiLevel = int(std::max_element(levelCount, levelCount + kLevelCount) - levelCount);  // the most common one
        if (online_) {  // (0.91.19) the lobby: friends join with the code, then the game starts there
            std::vector<int> friends;
            std::vector<std::string> labels;
            for (int i = 0; i < players_; ++i)
                if (seats_[size_t(i)].human && i != s.human) {
                    friends.push_back(i);
                    labels.push_back(seatLabel(i));
                }
            if (friends.empty()) {
                error_ = "Make at least one seat a Friend: Factions & seats, then A on Who.";
                return;
            }
            error_.clear();
            app.push(makeHostLobbyScene(s, friends, labels, seatLabel(s.human)));
            return;
        }
        // (0.80.11) rival commanders you have beaten: their personality, their name, their grudge from your Career games - and their
        // own faction when the seat's is Random and it's free
        for (int i = 0; i < players_; ++i) {
            const SeatSetup& st = seats_[size_t(i)];
            const league::RivalDef* r = st.commander.empty() ? nullptr : league::rival(st.commander);
            if (!r || st.human || st.level >= kAiLevelAI) continue;
            if (s.commanders.empty()) s.commanders.assign(players_, std::string()), s.grudges.assign(players_, 0);
            s.commanders[size_t(i)] = r->id;
            s.archetypes[size_t(i)] = r->arch;
            s.grudges[size_t(i)] = leaguerun::grudgeOf(r->id);
            const int sig = r->faction && *r->faction ? findFaction(r->faction) : -1;
            if (st.faction < 0 && sig >= 0 && factionOffered(sig) && factionFree(sig, i)) {
                bool taken = false;
                for (int j = 0; j < players_; ++j) taken |= j != i && s.factions[size_t(j)] == sig;
                if (!taken) s.factions[size_t(i)] = sig;
            }
        }
        std::unique_ptr<GameSession> session(new GameSession());
        if (!online_) saves::keepLive(twilight_);  // (0.92) the game it replaces stays in the list of saved games
        if (twilight_) session->setSavePath(GameSession::twilightPath());  // (0.89.91) its own save, continued from Campaigns
        if (!session->startNew(s)) {
            LOG("newgame: engine failed to start: %s", session->engine().crashMessage().c_str());
            error_ = "The game could not start: " + session->engine().crashMessage();
            return;
        }
        LOG("newgame: %d players, %d at the device%s", players_, humans(), watch ? ", watching" : "");
        // 0.28.0 (owner): the game-start transition (not in the scripted tests)
        if (app.platform().headless() && !std::getenv("TI4_INTRO")) {
            app.pop();
            app.push(makeGameScene(std::move(session)));
            return;
        }
        pending_ = std::move(session);
        startAt_ = 0;  // (0.28.1: the music plays on)
    }
    std::unique_ptr<GameSession> pending_;
    uint32_t startAt_ = 0;

    std::string seatsSummary() const {
        const int h = humans();
        int levels[kLevelCount] = {};
        for (int i = 0; i < players_; ++i)
            if (!seats_[size_t(i)].human) ++levels[seats_[size_t(i)].level];
        std::string lv;
        int kinds = 0;
        for (int l = 0; l < kLevelCount; ++l)
            if (levels[l]) {
                ++kinds;
                lv = kLevels[l];
            }
        if (kinds > 1) lv = "mixed";
        std::string who = online_ ? "you + " + std::to_string(h - 1) + (h == 2 ? " friend + " : " friends + ") + std::to_string(players_ - h) + " computer"
                          : h == 0 ? "computer only (watch)" : h == 1 ? "you + " + std::to_string(players_ - 1) + " computer"
                                                                    : std::to_string(h) + " people (hot-seat) + " +
                                                                          std::to_string(players_ - h) + " computer";
        return who + (players_ - h > 0 ? " - " + lv : std::string());
    }

    void draw(App& app, Canvas& c, uint32_t now) override {
        drawScreen(app, c, now);
        if (pending_) transition::drawCover(c, startAt_ ? now - startAt_ : 0);
    }
    // 0.62.1: on the seat table and its pickers a click on nothing (the panel's background, a gap) does nothing - it used to act as A
    // on the highlighted cell (a click just under the Confirm button opened the faction picker); cells, rows and buttons still take it
    bool bareClickIsA(float x, float y) const override {
        (void)x, (void)y;
        return !(menuOpen_ || pickerOpen_ || optOpen_ || oppOpen_);
    }
    bool animating() const override {
        if (pending_ != nullptr || holo::on() || retro::on() || retro::hd() || optOpen_ || oppOpen_ || (menuOpen_ && onConfirm_)) return true;
        if (menuOpen_)  // (0.62.0) a seat in one of the new colours: its swatch moves
            for (int i = 0; i < players_; ++i)
                if (seats_[size_t(i)].color >= 0 && pcolours::animated(seats_[size_t(i)].color)) return true;
        return false;
    }
    // 0.44.1 (owner: the wheel "snapping to the factions instead of allowing me to free-scroll"): in the picker the
    // wheel scrolls the grid itself (updatePicker), not the chosen faction
    bool wheelScrolls(float x, float y) const override { return pickerOpen_ ? false : Scene::wheelScrolls(x, y); }  // the backdrops move (0.30.0, 0.33.1)
    void drawScreen(App&, Canvas& c, uint32_t now) {
        if (holo::on()) {  // (the PC interface: everything on the war table; the seat windows over it)
            drawTable(c, now);
            if (menuOpen_) {
                hits::clear();
                drawMenu(c);
                if (pickerOpen_) {
                    hits::clear();
                    drawPicker(c, now);
                }
                if (optOpen_) drawOpt(c, now);
                if (oppOpen_) drawOpponent(c, now);
            }
            return;
        }
        if (retro::on()) {  // 0.30.0 (owner): the Retrowave New Game backdrop
#if defined(__arm__)
            backdrops::drawRetroNewGame(c, now);  // (the Miyoo keeps 0.60.0's chunky one)
#else
            newgamebg::draw(c, now);  // 0.60.1 (owner): in the title's detail
#endif
        }
        else if (!(retro::hd() && backdrops::drawVoidfallNewGame(c, now)))  // 0.33.1 (owner): Voidfall's own
            drawSpaceBackground(c, true);
        if (retro::hd()) {  // (0.33.1) the title and the line under the panel kept readable over the painting
            c.fillRoundRect(240, 18, 160, 30, 10, rgb(10, 4, 18), 170);
            c.fillRoundRect(40, 368, 560, 20, 8, rgb(10, 4, 18), 175);
        }
        drawTextAligned(c, FONT_LG, 0, 22, 640, Align::Center, twilight_ ? "Twilight's Fall" : online_ ? "Host an online game" : "New game", theme::gold);
        if (online_)  // (0.91.19)
            drawTextAligned(c, FONT_XS, 0, 44, 640, Align::Center, "In Factions & seats, A on Who makes a seat a friend's. Then Invite friends: they join with a code.",
                            rgb(150, 200, 230));
        if (twilight_ && twilightSaved_)  // (0.89.91) starting replaces the saved Twilight's Fall game (casual and league saves stay)
            drawTextAligned(c, FONT_XS, 0, 44, 640, Align::Center, "Starting replaces your saved Twilight's Fall game", rgb(240, 190, 110));
        Rect r{100, 58, 440, 284};  // (0.63.0: five rows - the rest went into the windows)
        drawPanel(c, r, theme::panel, theme::border, 12, retro::on() || retro::hd() ? 228 : 255);
        struct R {
            const char* label;
            std::string value, detail;
            bool arrows;
        } rows[kRows - 1] = {
            {"Players", std::to_string(players_), players_ == 6 ? "Choose the count and see the map" : hyperlanes_ ? "Hyperlanes on" : "No hyperlanes: the printed board", true},
            {"Factions & seats", "Set up", seatsSummary(), false},
            {"Victory points", std::to_string(vp_), "", true},
            {"Galaxy", galaxyName(), galaxyDetail(), true},
            {"Game options", "Set up", optionsSummary(), false},
        };
        const int rowH = 40;
        int y = r.y + 16;
        const bool covered = menuOpen_ || pop_ != kNoPop;
        for (int i = 0; i < kRows - 1; ++i) {
            const bool sel = i == sel_;
            if (!covered) {  // the mouse (0.27.0): point at a row, click it to open its window (or change it)
                hits::add(Rect{r.x + 12, y - 4, r.w - 24, rowH - 4}, [this, i]() { sel_ = i; });
                if (sel && rows[i].arrows) {
                    hits::addButton(Rect{r.x + r.w - 228, y - 4, 26, rowH - 4}, Btn::Left);
                    hits::addButton(Rect{r.x + r.w - 46, y - 4, 30, rowH - 4}, Btn::Right);
                }
            }
            if (sel) c.fillRoundRect(r.x + 12, y - 4, r.w - 24, rowH - 4, 6, theme::panelHi);
            drawText(c, FONT_MDB, r.x + 26, y + (rows[i].detail.empty() ? 7 : 2), rows[i].label, sel ? theme::text : theme::dim);
            const int right = r.x + r.w - 46;
            drawTextAligned(c, FONT_MDB, r.x, y + (rows[i].detail.empty() ? 7 : 2), right - r.x, Align::Right, rows[i].value, theme::gold);
            if (!rows[i].detail.empty())
                drawTextAligned(c, FONT_XS, r.x, y + 21, right - r.x, Align::Right, fitText(FONT_XS, rows[i].detail, 300), theme::faint);
            if (sel && rows[i].arrows) {
                drawText(c, FONT_SM, r.x + r.w - 220, y + 9, "\xE2\x97\x80", theme::dim);
                drawText(c, FONT_SM, r.x + r.w - 38, y + 9, "\xE2\x96\xB6", theme::dim);
            }
            y += rowH;
        }
        const bool sel = sel_ == kStart;
        const bool watch = primary() < 0;
        Rect b{r.x + (r.w - 180) / 2, y + 10, 180, 40};
        if (!covered) hits::add(b, [this]() { sel_ = kStart; });
        c.fillRoundRect(b.x, b.y, b.w, b.h, 10, sel ? theme::gold : theme::panelHi);
        drawTextAligned(c, FONT_LG, b.x, b.y + 8, b.w, Align::Center, online_ ? "Invite friends" : watch ? "Watch game" : "Start game",
                        sel ? theme::black : theme::text);
        drawTextAligned(c, FONT_XS, 0, 372, 640, Align::Center,
                        keyLabel("A") + " on a row opens its window: the player count and its map, the seats, the galaxy, game options.",
                        theme::faint);
        if (!error_.empty()) drawTextAligned(c, FONT_SM, 0, 390, 640, Align::Center, error_, theme::red);
        if (pop_ != kNoPop) {
            drawPop(c, now);
            return;
        }
        if (menuOpen_) {
            drawMenu(c);
            if (pickerOpen_) {
                hits::clear();  // 0.28.4: the seat table under the picker must not take the mouse (it changed another seat)
                drawPicker(c, now);
            }
            if (optOpen_) drawOpt(c, now);  // (0.61.4)
            if (oppOpen_) drawOpponent(c, now);  // (0.91.37)
            return;
        }
        drawHintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", "Change"}, {"A", "Open"}, {"START", watch ? "Watch" : "Begin"}, {"B", "Back"}});
    }

    std::string galaxyName() const { return galaxy_ == 1 ? "Draft" : galaxy_ == 2 ? "Seed " + std::to_string(mapSeed_) : "Random"; }
    std::string galaxyDetail() const {
        if (galaxy_ == 2) return "The same number always makes the same map";
        return std::string(galaxy_ == 1 ? "Everyone places tiles in turn" : "A random map") + (fair_ ? " - fair slices" : " - unbalanced");
    }
    std::string optionsSummary() const {
        const bool codex = teOn_ || (modules_ & ti::kModCodex);
        return std::string(contested_ ? "Mecatol contested" : "Mecatol calm") + " \xC2\xB7 " + (freeTrade_ ? "free refills" : "Trade as printed") +
               " \xC2\xB7 AI " + kSpeedNames[speed_] + (codex ? " \xC2\xB7 Codex" : "");
    }

    // 0.58.0 (owner): Hyperlanes On = the usual maps; Off = the printed board without them, at any player count
    std::string hyperlaneDetail() const {
        if (players_ == 6) return "Six players never use them";
        if (hyperlanes_) return "The usual map: hyperlanes fill the gaps";
        switch (players_) {
            case 3: return "The printed 3-player board, 8 tiles each";
            case 4: return "The printed 4-player board, 8 tiles each";
            case 5: return "Printed board; 3 seats get +2/+4/+2 trade goods";
            case 7: return "The 7-player board, its gap filled with systems";
            default: return "The printed 8-player board, 61 systems";
        }
    }

    // ============================================================ 0.63.0: the New Game windows (owner's document)
    // "Players": the count and an example map for it, Hyperlanes as a tick box that redraws the map. "Galaxy": Draft, Random or
    // a seed (typed on the keyboard, or stepped), "Fair slices" for the maps that aren't seeded, and the map it makes - the
    // seed's own, or an example - with what each seat's slice (or draft hand) holds. "Game options": Mecatol Rex, Round 1
    // trade, AI speed. D-pad / mouse to point, A or a click to change, the Done button (or B, or a click beside it) closes.
    enum Pop { kNoPop, kPopPlayers, kPopGalaxy, kPopOptions };
    int pop_ = kNoPop, popSel_ = 0;
    std::string seedTyped_;  // the digits typed into the seed so far (keyboard)
    static constexpr int kGalaxyButtons[3] = {1, 0, 2};  // the Galaxy window's buttons, left to right: Draft, Random, Seed

    void openPop(int which) {
        pop_ = which;
        popSel_ = 0;
        seedTyped_.clear();
    }
    int popRows() const { return pop_ == kPopPlayers ? 3 : pop_ == kPopOptions ? (twilight_ ? 8 : 7) : 4; }  // (the last row is the Done button)
    void setSeed(uint32_t v) { mapSeed_ = std::max<uint32_t>(1, std::min<uint32_t>(999999u, v)); }

    void updatePop(const Input& in, uint32_t now) {
        const int n = popRows();
        if (pop_ == kPopGalaxy && !in.typed().empty()) {  // digits typed: the seed (a seeded map from then on)
            if (galaxy_ != 2) galaxy_ = 2;
            if (popSel_ != 1) seedTyped_.clear();
            popSel_ = 1;
            for (char ch : in.typed())
                if (seedTyped_.size() < 6 && !(seedTyped_.empty() && ch == '0')) seedTyped_ += ch;
            if (!seedTyped_.empty()) setSeed(uint32_t(std::atoi(seedTyped_.c_str())));
            return;
        }
        if (pop_ == kPopGalaxy && popSel_ == 1 && !seedTyped_.empty() && in.pressed(Btn::B)) {  // Backspace: the last digit
            seedTyped_.pop_back();
            if (!seedTyped_.empty()) setSeed(uint32_t(std::atoi(seedTyped_.c_str())));
            return;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.pressed(Btn::Start) || (popSel_ == n - 1 && in.pressed(Btn::A))) {
            pop_ = kNoPop;
            return;
        }
        auto usable = [&](int row) { return !(pop_ == kPopGalaxy && ((row == 1 && galaxy_ != 2) || (row == 2 && galaxy_ == 2))); };
        if (in.pressed(Btn::Up) || in.pressed(Btn::Down)) {
            const int d = in.pressed(Btn::Up) ? -1 : 1;
            for (int k = 0; k < n; ++k) {
                popSel_ = (popSel_ + d + n) % n;
                if (usable(popSel_)) break;
            }
            seedTyped_.clear();
        }
        const int step = in.pressed(Btn::Right) ? 1 : in.pressed(Btn::Left) ? -1 : 0;
        const bool a = in.pressed(Btn::A);
        switch (pop_) {
            case kPopPlayers:
                if (popSel_ == 0 && (step || a)) setPlayers(players_ + (step ? step : 1) > 8 ? 3 : players_ + (step ? step : 1));
                if (popSel_ == 1 && (step || a)) setHyperlanes(!hyperlanes_);
                break;
            case kPopGalaxy:
                if (popSel_ == 0 && (step || a)) {
                    int k = 0;
                    while (k < 3 && kGalaxyButtons[k] != galaxy_) ++k;
                    galaxy_ = kGalaxyButtons[(k + (step < 0 ? 2 : 1)) % 3];
                }
                if (popSel_ == 1 && galaxy_ == 2) {
                    if (step || in.pressed(Btn::L1) || in.pressed(Btn::R1) || in.pressed(Btn::X)) seedTyped_.clear();
                    if (step > 0) setSeed(mapSeed_ + 1);
                    if (step < 0) setSeed(mapSeed_ > 1 ? mapSeed_ - 1 : 1);
                    if (in.pressed(Btn::R1)) setSeed(mapSeed_ + 100);
                    if (in.pressed(Btn::L1)) setSeed(mapSeed_ > 100 ? mapSeed_ - 100 : 1);
                    if (in.pressed(Btn::X) || a) setSeed(1 + (now * 2654435761u >> 8) % 99991u);
                }
                if (popSel_ == 2 && (step || a) && galaxy_ != 2) fair_ = !fair_;
                break;
            case kPopOptions:
                if (popSel_ == 0 && (step || a)) contested_ = !contested_;
                if (popSel_ == 1 && (step || a)) freeTrade_ = !freeTrade_;
                if (popSel_ == 2 && (step || a)) speed_ = (speed_ + (step < 0 ? 3 : 1)) % 4;
                // (0.88.2, owner: "Codex: let's move it" - from Modules) Thunder's Edge brings the Codex with it: no switch then
                if (popSel_ == 3 && (step || a) && !teOn_) codexFlip_ = true;
                if (popSel_ == 4 && a && teOn_ && !twilight_) openEvents_ = true;  // the galactic events list (Thunder's Edge)
                if (popSel_ == 5 && (step || a)) fog_ = !fog_;                     // (0.89.88) fog of war
                if (popSel_ == 6 && twilight_ && (step || a)) veiled_ = !veiled_;  // (0.89.1) the Veiled Heart variant
                break;
            default: break;
        }
        if (!usable(popSel_)) popSel_ = n - 1;  // (the row it was on went grey: Done)
    }

    // ---- the windows' pieces
    void popFrame(Canvas& c, Rect r, const std::string& title) {
        hits::clear();  // (the screen under the window doesn't take the mouse)
        hits::addBackdrop(Rect{0, 0, 640, 446}, [this] { pop_ = kNoPop; });  // (a click beside it closes it)
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 150);
        c.fillRect(r.x + 5, r.y + 6, r.w, r.h, rgb(0, 0, 0), 110);
        drawPanel(c, r, rgb(12, 16, 30), theme::gold, 12, 250);
        hits::addBlock(r);
        drawTextAligned(c, FONT_LG, r.x, r.y + 8, r.w, Align::Center, title, theme::gold);
    }
    void popRowFrame(Canvas& c, Rect rr, int idx, bool enabled) {
        if (enabled) hits::add(rr, [this, idx] {
                if (popSel_ != idx) seedTyped_.clear();
                popSel_ = idx;
            });
        if (popSel_ == idx) c.fillRoundRect(rr.x, rr.y, rr.w, rr.h, 6, theme::panelHi);
    }
    // a row with a value that steps (arrows either side of it while it is chosen)
    void popValueRow(Canvas& c, Rect rr, int idx, const std::string& label, const std::string& value, const std::string& detail,
                     bool enabled = true) {
        popRowFrame(c, rr, idx, enabled);
        const bool sel = popSel_ == idx && enabled;
        const int ty = detail.empty() ? rr.y + (rr.h - FONT_MDB.lineHeight) / 2 : rr.y + 3;
        drawText(c, FONT_MDB, rr.x + 12, ty, label, !enabled ? theme::faint : sel ? theme::text : theme::dim);
        const int right = rr.x + rr.w - 30, vw = textWidth(FONT_MDB, value);
        drawTextAligned(c, FONT_MDB, rr.x, ty, right - rr.x, Align::Right, value, enabled ? theme::gold : theme::faint);
        if (!detail.empty())
            drawTextAligned(c, FONT_XS, rr.x + 12, rr.y + rr.h - 15, right - rr.x - 12, Align::Right, fitText(FONT_XS, detail, rr.w - 50),
                            theme::faint);
        if (sel) {
            drawText(c, FONT_SM, right - vw - 20, ty + 2, "\xE2\x97\x80", theme::dim);
            drawText(c, FONT_SM, right + 8, ty + 2, "\xE2\x96\xB6", theme::dim);
            hits::addButton(Rect{right - vw - 26, rr.y, 22, rr.h}, Btn::Left);
            hits::addButton(Rect{right + 2, rr.y, 26, rr.h}, Btn::Right);
        }
    }
    // a row with a tick box
    void popTickRow(Canvas& c, Rect rr, int idx, const std::string& label, bool on, const std::string& detail, bool enabled = true) {
        popRowFrame(c, rr, idx, enabled);
        const bool sel = popSel_ == idx && enabled;
        const int bx = rr.x + 12, by = rr.y + (detail.empty() ? (rr.h - 16) / 2 : 5);
        c.fillRoundRect(bx, by, 16, 16, 3, rgb(8, 10, 18));
        c.frameRoundRect(bx, by, 16, 16, 3, !enabled ? theme::border : sel ? theme::gold : theme::dim, sel ? 2 : 1);
        if (on) {
            const uint32_t tc = enabled ? theme::green : theme::faint;
            c.line(float(bx + 3), float(by + 8), float(bx + 7), float(by + 12), tc, 2.2f);
            c.line(float(bx + 7), float(by + 12), float(bx + 13), float(by + 4), tc, 2.2f);
        }
        drawText(c, FONT_MDB, bx + 24, by - 1, label, !enabled ? theme::faint : sel ? theme::text : theme::dim);
        if (!detail.empty()) drawText(c, FONT_XS, bx + 24, by + 18, fitText(FONT_XS, detail, rr.x + rr.w - bx - 30), theme::faint);
    }
    void popDone(Canvas& c, Rect b, int idx) {
        hits::add(b, [this, idx] { popSel_ = idx; });
        const bool sel = popSel_ == idx;
        c.fillRoundRect(b.x, b.y, b.w, b.h, 7, sel ? rgb(40, 76, 44) : rgb(22, 40, 28), 245);
        c.frameRoundRect(b.x, b.y, b.w, b.h, 7, sel ? theme::gold : theme::green, sel ? 2 : 1);
        drawTextAligned(c, FONT_MDB, b.x, b.y + (b.h - FONT_MDB.lineHeight) / 2, b.w, Align::Center, "Done", sel ? theme::text : theme::green);
    }

    // ---- the map previews
    struct Preview {
        ti::Game g;
        uint64_t key = ~0ull;
        bool ok = false;
        std::vector<int> owner;
        std::vector<ti::SliceStats> stats;
        MapView map;
    };
    Preview pvPlayers_, pvGalaxy_;
    // the colours the seats will have - as the game gives them out: the picks, then the classic eight in seat order
    std::vector<int> seatColours() const {
        std::vector<int> col(size_t(players_), -1);
        std::vector<bool> taken(size_t(pcolours::kCount), false);
        for (int i = 0; i < players_; ++i) {
            const int c = seats_[size_t(i)].color;
            if (c >= 0 && c < pcolours::kCount && !taken[size_t(c)]) col[size_t(i)] = c, taken[size_t(c)] = true;
        }
        for (int i = 0, next = 0; i < players_; ++i) {
            if (col[size_t(i)] >= 0) continue;
            while (next < pcolours::kClassic && taken[size_t(next)]) ++next;
            col[size_t(i)] = next < pcolours::kClassic ? next : 0;
            if (next < pcolours::kClassic) taken[size_t(next)] = true;
        }
        return col;
    }
    // mode 0: a random map (fair or not) from `number`; 1: the board before the draft, with the hands dealt; 2: the seed's
    // map. Built the way the game builds it, again only when something it depends on changes.
    void buildMap(Preview& pv, int mode, uint32_t number, bool fair) {
        const std::vector<int> cols = seatColours();
        uint64_t key = 1469598103934665603ull;
        auto mixIn = [&](uint64_t v) { key = (key ^ v) * 1099511628211ull; };
        mixIn(uint64_t(mode)), mixIn(number), mixIn(fair ? 1 : 0), mixIn(uint64_t(players_)), mixIn(uint64_t(modules_)), mixIn(uint64_t(layout()));
        for (int i = 0; i < players_; ++i) mixIn(uint64_t(seats_[size_t(i)].faction + 2) * 64u + uint64_t(cols[size_t(i)]));
        if (key == pv.key) return;
        pv.key = key;
        pv.g = ti::Game();
        pv.g.numPlayers = players_;
        pv.g.modules = uint8_t(modules_);
        pv.g.layout = uint8_t(layout());
        pv.g.players.assign(size_t(players_), ti::Player());
        std::vector<int> homes(size_t(players_), 0);
        for (int i = 0; i < players_; ++i) {
            const int f = seats_[size_t(i)].faction >= 0 ? seats_[size_t(i)].faction : i % ti::kFactionCount;  // (random seats: a stand-in home)
            homes[size_t(i)] = f;
            pv.g.players[size_t(i)].faction = int8_t(f);
            pv.g.players[size_t(i)].color = int8_t(cols[size_t(i)]);
        }
        ti::Rng mr(uint32_t(number * 2654435761u + uint32_t(players_)));  // (a seed: exactly as the game seeds it, 32-bit)
        std::string err;
        pv.owner.clear();
        pv.stats.clear();
        if (mode == 1) {
            pv.ok = ti::startGalaxyDraft(pv.g, mr, homes, &err, !fair);
            if (pv.ok) {  // what each hand holds
                pv.stats.assign(size_t(players_), ti::SliceStats());
                for (int p = 0; p < players_ && p < int(pv.g.draft.hands.size()); ++p)
                    for (int d : pv.g.draft.hands[size_t(p)]) {
                        ti::SliceStats& st = pv.stats[size_t(p)];
                        const ti::SystemDef& sd = ti::kSystems[d];
                        st.wormholes += sd.wormholes ? 1 : 0;
                        st.anomalies += sd.anomalies ? 1 : 0;
                        for (int k = 0; k < sd.planetCount; ++k) {
                            const ti::PlanetDef& pd = ti::kPlanets[sd.planets[k]];
                            st.res += pd.res, st.inf += pd.inf, st.optimal += std::max(pd.res, pd.inf);
                            st.planets += 1, st.legendary += pd.legendary ? 1 : 0, st.skips += pd.skip != ti::TechColor::None ? 1 : 0;
                        }
                    }
            }
        } else {
            pv.ok = ti::buildGalaxy(pv.g, mr, homes, &err, mode == 2, &pv.owner, mode == 0 && !fair);
            if (pv.ok) pv.stats = ti::sliceStats(pv.g, pv.owner, players_);
        }
        if (pv.ok) ti::computeAdjacency(pv.g);
    }
    void drawMap(Canvas& c, Preview& pv, Rect area, uint32_t now) {
        c.fillRoundRect(area.x, area.y, area.w, area.h, 8, rgb(4, 6, 12), 235);
        if (!pv.ok) {
            drawTextAligned(c, FONT_MD, area.x, area.y + area.h / 2 - 10, area.w, Align::Center, "No legal map - try another number.", theme::red);
            return;
        }
        pv.map.setInfoTiles(false);
        pv.map.fitTo(pv.g, area);
        pv.map.draw(c, pv.g, now);
    }
    // each seat's slice (or draft hand): resources, influence, the best of each planet, planets, legendary, wormholes, anomalies
    void drawSliceTable(Canvas& c, const Preview& pv, int x, int y) {
        static const char* kHeads[] = {"Res", "Inf", "Best", "Pl", "Leg", "Wh", "An"};
        constexpr int kColW = 30, kNameW = 92;
        for (int k = 0; k < 7; ++k) drawTextAligned(c, FONT_XS, x + kNameW + k * kColW, y, kColW, Align::Center, kHeads[k], theme::dim);
        y += 14;
        int lo = 1 << 20, hi = -1;
        for (int i = 0; i < players_ && i < int(pv.stats.size()); ++i) {
            const ti::SliceStats& st = pv.stats[size_t(i)];
            const uint32_t col = pcolours::base(pv.g.players[size_t(i)].color);
            c.fillRect(x, y + 2, 3, 11, col);
            const SeatSetup& ss = seats_[size_t(i)];
            const std::string who = "Seat " + std::to_string(i + 1) + (ss.faction >= 0 ? std::string(" ") + ti::factionShortName(ss.faction) : "");
            drawText(c, FONT_XS, x + 7, y, fitText(FONT_XS, who, kNameW - 10), pcolours::readable(col));
            const int v[7] = {st.res, st.inf, st.optimal, st.planets, st.legendary, st.wormholes, st.anomalies};
            for (int k = 0; k < 7; ++k)
                drawTextAligned(c, FONT_XS, x + kNameW + k * kColW, y, kColW, Align::Center, std::to_string(v[k]), k == 2 ? theme::gold : theme::text);
            lo = std::min(lo, st.optimal), hi = std::max(hi, st.optimal);
            y += 14;
        }
        if (hi >= 0)
            drawText(c, FONT_XS, x, y + 3, "Richest and poorest differ by " + std::to_string(hi - lo) + " (Best).", hi - lo >= 6 ? rgb(255, 200, 120) : theme::faint);
    }

    // ============================================================ the war table (the PC interface, board New game)
    // Everything of a new game on one screen: its setup at the left, the galaxy as a hologram over the table with the expansions
    // under it, the seats at the right, Start in the console. The arrows walk through it, Left / Right change a value, Q / E go to
    // the next group; a seat opens the seats' window.
    enum T {
        tPlayers, tHyper, tVP, tGalaxy, tSeed, tFair, tMecatol, tTrade, tSpeed, tCodex, tEvents, tFog, tVeiled,
        tMods = 20, tSeats = 40, tStart = 60
    };
    struct TableMod {
        int bit;
        const char* name;
        const char* sub;
        const char* about;
    };
    static const std::vector<TableMod>& tableMods() {
        static const std::vector<TableMod> v = {
            {0, "Prophecy of Kings", "and the base game", "The base game and Prophecy of Kings are always in: the factions, cards, tiles and rules you play now."},
            {ti::kModThundersEdge, "Thunder's Edge", "an expansion",
             "Thunder's Edge: 5 factions, new systems, space stations, neutral units, the expedition, breakthroughs, the Fracture, cards and relics. It brings the "
             "Codex and the galactic events."},
            {ti::kModUncharted, "Uncharted Space", "fan-made systems",
             "Uncharted Space, fan-made (by the Discordant Stars team): 24 new systems with legendary planets, 30 action cards, 16 exploration cards and 7 relics."},
            {ti::kModDiscordant, "Discordant Stars", "fan-made factions",
             "Discordant Stars, fan-made: 34 more factions join the faction list. Faction breakthroughs are off with it."},
            {ti::kModAbsol, "Absol's Agendas", "fan-made agendas",
             "Absol's Agendas, fan-made (by Absol197): a 60-card agenda deck that replaces the normal one. The top voter is often rewarded."},
            {ti::kModMonuments, "Monuments+", "fan-made",
             "Monuments+, fan-made (Cacotopos, after Blarknob's Monuments): a monument for each faction, placed with Construction; 3 action cards, 2 agendas, 2 secrets."}};
        return v;
    }
    int tab_ = tStart;
    std::vector<std::vector<int>> tableGroups() const {
        std::vector<int> l = {tPlayers, tHyper, tVP, tGalaxy, galaxy_ == 2 ? tSeed : tFair, tMecatol, tTrade, tSpeed, tCodex, tEvents, tFog}, m, s;
        if (twilight_) l.push_back(tVeiled);
        for (int i = 0; i < int(tableMods().size()); ++i) m.push_back(tMods + i);
        for (int i = 0; i < players_; ++i) s.push_back(tSeats + i);
        return {l, m, s, {tStart}};
    }
    void tableStep(int id, int step, App& app) {
        const int d = step ? step : 1;
        switch (id) {
            case tPlayers: setPlayers(players_ + d > 8 ? 3 : players_ + d < 3 ? 8 : players_ + d); break;
            case tHyper: setHyperlanes(!hyperlanes_); break;
            case tVP: vp_ = nextVp(vp_, d); break;
            case tGalaxy: {
                int k = 0;
                while (k < 3 && kGalaxyButtons[k] != galaxy_) ++k;
                galaxy_ = kGalaxyButtons[(k + (d < 0 ? 2 : 1)) % 3];
                break;
            }
            case tFair: fair_ = !fair_; break;
            case tMecatol: contested_ = !contested_; break;
            case tTrade: freeTrade_ = !freeTrade_; break;
            case tSpeed: speed_ = (speed_ + (d < 0 ? 3 : 1)) % 4; break;
            case tCodex:
                if (teOn_) return;  // (Thunder's Edge brings it)
                app.settings().setInt("modules", app.settings().getInt("modules", ti::kModCodex) ^ ti::kModCodex);
                app.settings().save();
                break;
            case tEvents:
                if (teOn_ && !twilight_) app.push(makeEventsScene());
                else return;
                break;
            case tFog: fog_ = !fog_; break;
            case tVeiled: veiled_ = !veiled_; break;
            default: {
                const int k = id - tMods;
                if (k <= 0 || k >= int(tableMods().size())) return;
                const int bit = tableMods()[size_t(k)].bit;
                const int on = (app.settings().getInt("modules", ti::kModCodex) & ~ti::kModTwilight) ^ bit;
                app.settings().setInt("modules", on);
                app.settings().save();
                for (SeatSetup& s : seats_) {  // (a seat's faction whose module went off: random again)
                    if (s.faction < 0) continue;
                    const Source src = kFactions[s.faction].source;
                    if ((src == Source::ThundersEdge && !(on & ti::kModThundersEdge)) || (src == Source::Discordant && !(on & ti::kModDiscordant))) s.faction = s.tribunii = -1;
                }
                break;
            }
        }
        audio::play(audio::Sfx::Toggle);
    }
    void openSeat(int i) {
        menuOpen_ = true;
        onConfirm_ = false;
        seatSel_ = std::max(0, std::min(players_ - 1, i));
        colSel_ = kFaction;
    }
    void updateTable(App& app, const Input& in, uint32_t now) {
        if (tableAct_ >= 0) {  // (a click on one of a row's values)
            const int id = tableAct_, v = tableVal_;
            tableAct_ = -1;
            tab_ = id;
            seedTyped_.clear();
            if (id == tPlayers && v != players_) setPlayers(v);
            else if (id == tVP) vp_ = v;
            else if (id == tGalaxy) galaxy_ = v;
            audio::play(audio::Sfx::Toggle);
            return;
        }
        const auto groups = tableGroups();
        auto find = [&](int id) {
            for (int g = 0; g < int(groups.size()); ++g)
                for (int k = 0; k < int(groups[size_t(g)].size()); ++k)
                    if (groups[size_t(g)][size_t(k)] == id) return std::pair<int, int>(g, k);
            return std::pair<int, int>(-1, 0);
        };
        if ((tab_ == tSeed || tab_ == tFair) && find(tab_).first < 0) tab_ = tab_ == tSeed ? tFair : tSeed;
        if (find(tab_).first < 0) tab_ = tab_ >= tSeats && tab_ < tStart ? tSeats + players_ - 1 : tStart;
        // the seed typed on the keyboard
        if ((tab_ == tGalaxy || tab_ == tSeed) && !in.typed().empty()) {
            if (tab_ != tSeed || galaxy_ != 2) seedTyped_.clear();
            galaxy_ = 2, tab_ = tSeed;
            for (char ch : in.typed())
                if (seedTyped_.size() < 6 && !(seedTyped_.empty() && ch == '0')) seedTyped_ += ch;
            if (!seedTyped_.empty()) setSeed(uint32_t(std::atoi(seedTyped_.c_str())));
            return;
        }
        if (tab_ == tSeed && !seedTyped_.empty() && in.pressed(Btn::B)) {
            seedTyped_.pop_back();
            if (!seedTyped_.empty()) setSeed(uint32_t(std::atoi(seedTyped_.c_str())));
            return;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            app.pop();
            return;
        }
        if (in.pressed(Btn::Start) || (in.pressed(Btn::A) && tab_ == tStart)) {
            start(app, now);
            return;
        }
        const std::pair<int, int> at = find(tab_);
        const int step = in.pressed(Btn::Right) ? 1 : in.pressed(Btn::Left) ? -1 : 0;
        const bool a = in.pressed(Btn::A);
        if (tab_ == tSeed && (step || a || in.pressed(Btn::L1) || in.pressed(Btn::R1) || in.pressed(Btn::X))) {
            seedTyped_.clear();
            if (step > 0) setSeed(mapSeed_ + 1);
            if (step < 0) setSeed(mapSeed_ > 1 ? mapSeed_ - 1 : 1);
            if (in.pressed(Btn::R1)) setSeed(mapSeed_ + 100);
            if (in.pressed(Btn::L1)) setSeed(mapSeed_ > 100 ? mapSeed_ - 100 : 1);
            if (a || in.pressed(Btn::X)) setSeed(1 + (now * 2654435761u >> 8) % 99991u);
            return;
        }
        const int ng = int(groups.size());
        if (in.pressed(Btn::L1) || in.pressed(Btn::R1)) {  // the next group
            const int g = (at.first + (in.pressed(Btn::R1) ? 1 : ng - 1)) % ng;
            tab_ = groups[size_t(g)][0];
            return;
        }
        // up and down: through the group, then on to the next one (the expansions: a row at a time)
        if (in.pressed(Btn::Up) || in.pressed(Btn::Down)) {
            const int dir = in.pressed(Btn::Down) ? 1 : -1, by = at.first == 1 ? modsAcross_ : 1;
            const int k = at.second + dir * by, n = int(groups[size_t(at.first)].size());
            seedTyped_.clear();
            if (k >= 0 && k < n) tab_ = groups[size_t(at.first)][size_t(k)];
            else {
                const std::vector<int>& g = groups[size_t((at.first + dir + ng) % ng)];
                tab_ = dir > 0 ? g.front() : g.back();
            }
            return;
        }
        if (at.first == 1) {
            if (step && at.second + step >= 0 && at.second + step < int(groups[1].size())) tab_ += step;
            if (a) tableStep(tab_, 0, app);
        } else if (at.first == 2) {
            const int i = tab_ - tSeats;
            if (a) openSeat(i);
            if (in.pressed(Btn::X)) seats_[size_t(i)].faction = seats_[size_t(i)].tribunii = -1, audio::play(audio::Sfx::Toggle);
            if (step < 0) tab_ = tMods;
            if (step > 0) tab_ = tStart;
        } else if (at.first == 3) {
            if (step < 0) tab_ = tSeats;
        } else if (step || a) {
            if (tab_ == tEvents && !a) return;
            tableStep(tab_, step, app);
        }
    }
    int tableAct_ = -1, tableVal_ = 0;
    int modsAcross_ = 3;

    // the galaxy as a hologram: the map drawn flat once, then tilted, in the tileset's light
    Image holoMap_;
    std::string holoKey_;
    void hologram(Canvas& c, Preview& pv, Rect area) {
        const std::string key = std::to_string(pv.key) + "/" + std::to_string(holo::tint()) + "/" + std::to_string(area.w) + "x" + std::to_string(area.h) + "/" +
                                std::to_string(retro::tileset()) + "/" + std::to_string(int(c.scale() * 1000.f));
        if (key != holoKey_) {
            holoKey_ = key;
            holoMap_ = Image();
            const int side = 340;
            Canvas flat(side, side, std::max(1.f, c.scale() * float(area.w) / float(side) * 1.2f));
            flat.clear(kTransparent);
            pv.map.setInfoTiles(false);
            pv.map.fitTo(pv.g, Rect{-14, -14, side + 28, side + 28});
            pv.map.draw(flat, pv.g, 0);
            const Rect px = c.toPx(area);
            const int W = px.w, H = px.h, SW = flat.pw(), SH = flat.ph();
            holoMap_.w = W, holoMap_.h = H;
            holoMap_.px.assign(size_t(W) * size_t(H), 0);
            const uint32_t* src = flat.pixels();
            // the far edge is smaller: how far down the picture each row of the flat map lands
            const float far = 0.70f;
            auto widthAt = [&](float v) { return far + (1.f - far) * v; };
            std::vector<float> rowOf(size_t(H), 0.f);
            {
                std::vector<float> acc(size_t(SH) + 1, 0.f);
                for (int y = 0; y < SH; ++y) acc[size_t(y) + 1] = acc[size_t(y)] + widthAt((float(y) + 0.5f) / float(SH));
                int y = 0;
                for (int o = 0; o < H; ++o) {
                    const float want = (float(o) + 0.5f) / float(H) * acc[size_t(SH)];
                    while (y < SH - 1 && acc[size_t(y) + 1] < want) ++y;
                    rowOf[size_t(o)] = float(y) + (want - acc[size_t(y)]) / std::max(1e-3f, acc[size_t(y) + 1] - acc[size_t(y)]);
                }
            }
            const uint32_t tint = holo::tint();
            const float tr = float((tint >> 16) & 255), tg = float((tint >> 8) & 255), tb = float(tint & 255);
            const int line = std::max(2, int(c.scale() * 1.6f));
            for (int o = 0; o < H; ++o) {
                const float sy = rowOf[size_t(o)], v = sy / float(SH), wv = widthAt(v);
                const int y0 = std::max(0, int(sy) - SH / H / 2), y1 = std::min(SH - 1, y0 + std::max(1, SH / H));
                const float dim = o % line == 0 ? 0.62f : 1.f, fade = 0.72f + 0.28f * v;
                for (int x = 0; x < W; ++x) {
                    const float u = (float(x) + 0.5f - float(W) / 2.f) / (float(W) * wv) + 0.5f;
                    if (u <= 0.f || u >= 1.f) continue;
                    const float sxf = u * float(SW);
                    const int sx0 = std::min(SW - 1, int(sxf)), sx1 = std::min(SW - 1, sx0 + 1);
                    float r = 0, g = 0, b = 0, a = 0;
                    int n = 0;
                    for (int y = y0; y <= y1; ++y)
                        for (int sx : {sx0, sx1}) {
                            const uint32_t p = src[size_t(y) * size_t(SW) + size_t(sx)];
                            r += float((p >> 16) & 255), g += float((p >> 8) & 255), b += float(p & 255), a += 255.f - float(p >> 24), ++n;
                        }
                    r /= float(n), g /= float(n), b /= float(n), a /= float(n);
                    if (a < 6.f) continue;
                    const float lum = std::min(1.f, (0.30f * r + 0.59f * g + 0.11f * b) / 190.f);
                    // its own colours, half turned to the light of the hologram
                    const float al = a / 255.f * std::min(1.f, 0.60f + 0.70f * lum) * dim * fade;
                    auto ch = [&](float own, float t) { return std::min(255.f, 0.55f * own * 1.6f + (0.20f + 1.05f * lum) * t * 0.80f) * al; };
                    holoMap_.px[size_t(o) * size_t(W) + size_t(x)] = uint32_t(al * 255.f + 0.5f) << 24 | uint32_t(ch(r, tr)) << 16 | uint32_t(ch(g, tg)) << 8 | uint32_t(ch(b, tb));
                }
            }
        }
        if (holoMap_.w > 0) c.pxBlit(holoMap_, c.X(area.x), c.Y(area.y), 255);
    }
    void drawWarTable(Canvas& c, Rect r, uint32_t now) {
        // the map the game makes (a seed), or an example of it
        buildMap(pvGalaxy_, galaxy_ == 2 ? 2 : galaxy_ == 1 ? 1 : 0, galaxy_ == 2 ? mapSeed_ : 7u, galaxy_ == 2 || fair_);
        const uint32_t t = holo::tint(), white = rgb(255, 255, 255);
        const float cx = float(r.x) + float(r.w) / 2.f, rx = std::min(float(r.w) / 2.f - 8.f, float(r.h) * 0.94f), ry = std::min(rx * 0.27f, float(r.h) * 0.2f);
        const float cy = float(r.y + r.h) - ry - 13.f;
        auto ellipse = [&](float ex, float ey, float ew, float eh, uint32_t col, int a) {
            float xs[48], ys[48];
            for (int k = 0; k < 48; ++k) xs[k] = ex + std::cos(6.2831853f * float(k) / 48.f) * ew, ys[k] = ey + std::sin(6.2831853f * float(k) / 48.f) * eh;
            c.fillPolygon(xs, ys, 48, col, a);
        };
        auto rim = [&](float ex, float ey, float ew, float eh, uint32_t col, float th, int a) {
            for (int k = 0; k < 72; ++k) {
                const float a0 = 6.2831853f * float(k) / 72.f, a1 = 6.2831853f * float(k + 1) / 72.f;
                c.line(ex + std::cos(a0) * ew, ey + std::sin(a0) * eh, ex + std::cos(a1) * ew, ey + std::sin(a1) * eh, col, th, a);
            }
        };
        // the table: a dark disc of metal with a lit well in it
        const uint32_t m = holo::palette().metal;
        ellipse(cx, cy + 9.f, rx, ry, rgb(4, 7, 12), 235);
        ellipse(cx, cy, rx, ry, mix(m, rgb(8, 11, 16), 110), 255);
        ellipse(cx, cy, rx * 0.86f, ry * 0.82f, rgb(7, 13, 22), 255);
        rim(cx, cy, rx, ry, mix(m, white, 50), 1.2f, 200);
        rim(cx, cy, rx * 0.86f, ry * 0.82f, t, 1.6f, 210);
        const float pulse = 0.5f + 0.5f * std::sin(float(now % 4000U) / 4000.f * 6.2831853f);
        ellipse(cx, cy, rx * 0.7f, ry * 0.66f, t, 26 + int(12.f * pulse));
        ellipse(cx, cy, rx * 0.44f, ry * 0.4f, t, 40);
        // its light, up to the map
        const int mw = std::min(r.w - 16, int(float(r.h - 34) * 1.72f)), mh = std::min(int(float(mw) * 0.60f), int(cy - ry * 0.62f) - r.y - 4);
        const Rect at{int(cx) - mw / 2, r.y + 4, mw, mh};
        for (int k = 0; k < 5; ++k) {
            const float in0 = float(k) * 9.f;
            const float xs[4] = {float(at.x) + 14.f + in0, float(at.x + at.w) - 14.f - in0, cx + rx * 0.5f - in0 * 0.5f, cx - rx * 0.5f + in0 * 0.5f};
            const float ys[4] = {float(at.y + at.h * 3 / 4), float(at.y + at.h * 3 / 4), cy, cy};
            c.fillPolygon(xs, ys, 4, t, 9);
        }
        // (a draft: the picture of a finished galaxy - the board before it is empty)
        if (galaxy_ == 1) buildMap(pvPlayers_, 0, 2026u, true);
        Preview& shown = galaxy_ == 1 && pvPlayers_.ok ? pvPlayers_ : pvGalaxy_;
        if (shown.ok) hologram(c, shown, at);
        else drawTextAligned(c, FONT_MD, r.x, r.y + r.h / 2 - 20, r.w, Align::Center, "No legal map - try another number.", theme::red);
        // the seats round the table
        const std::vector<int> cols = seatColours();
        const int bottom = std::max(0, southernmostSeat(players_, layout()));
        for (int i = 0; i < players_; ++i) {
            const float a = 1.5707963f + 6.2831853f * float((i - bottom + players_) % players_) / float(players_);
            const float x = cx + std::cos(a) * rx * 0.93f, y = cy + std::sin(a) * ry * 0.92f;
            const bool lit = tab_ == tSeats + i;
            const uint32_t col = pcolours::base(cols[size_t(i)]);
            if (lit) c.fillCircle(x, y, 13.f, white, 90);
            c.fillCircle(x, y, 9.f, rgb(6, 9, 15));
            c.fillCircle(x, y, 7.6f, col);
            drawTextAligned(c, FONT_SMB, int(x) - 9, int(y) - FONT_SMB.lineHeight / 2, 19, Align::Center, std::to_string(i + 1), pcolours::readable(col) == col ? rgb(8, 10, 16) : white);
            const int seat = i;
            hits::add(Rect{int(x) - 11, int(y) - 11, 22, 22}, [this, seat] { tab_ = tSeats + seat; });
        }
    }
    std::string sliceWords(int i) const {
        if (i < 0 || i >= int(pvGalaxy_.stats.size())) return "";
        const ti::SliceStats& s = pvGalaxy_.stats[size_t(i)];
        auto n = [](int k, const char* one, const char* many) { return std::to_string(k) + " " + (k == 1 ? one : many); };
        return std::string(galaxy_ == 1 ? "Tiles to place" : "Slice") + (galaxy_ == 2 ? ": " : " (an example): ") + std::to_string(s.res) + " resources, " + std::to_string(s.inf) +
               " influence (" + std::to_string(s.optimal) + " with each planet at its best), " + n(s.planets, "planet", "planets") + ", " + n(s.legendary, "legendary", "legendary") + ", " +
               n(s.wormholes, "wormhole", "wormholes") + ", " + n(s.anomalies, "anomaly", "anomalies") + ".";
    }
    void tableWords(std::string& head, std::string& text) const {
        switch (tab_) {
            case tPlayers: head = "Players", text = "3 to 8 players: you, friends at this computer, and computer players. The map changes with the count."; return;
            case tHyper: head = "Hyperlanes", text = hyperlaneDetail() + "."; return;
            case tVP: head = "Victory points", text = "The first player to this many victory points wins. 10 is the usual game, 14 a long one."; return;
            case tGalaxy: case tFair: case tSeed: {
                head = tab_ == tFair ? "Fair slices" : tab_ == tSeed ? "Seed" : "Galaxy";
                if (tab_ == tFair) text = fair_ ? "On: of many deals the most even one is used - every seat gets about as much." : "Off: nothing is evened out - some seats start richer than others.";
                else if (tab_ == tSeed) text = keyText(keyboardKeys() ? "The same number and player count always make this same map. Type it, Left / Right by 1, L1 / R1 by 100, X: a new one."
                                                                      : "The same number and player count always make this same map. Left / Right by 1, L1 / R1 by 100, X: a new one.");
                else text = galaxy_ == 1 ? "Draft: everyone holds 3 blue and 2 red tiles and places them in turn, the speaker first, as in the rulebook."
                          : galaxy_ == 0 ? "Random: the map is dealt when the game starts. The one shown is an example."
                                         : "Seed: the number makes the map - share it to play the same galaxy as a friend.";
                int lo = 1 << 20, hi = -1;
                for (const ti::SliceStats& s : pvGalaxy_.stats) lo = std::min(lo, s.optimal), hi = std::max(hi, s.optimal);
                if (hi >= 0) text += " Richest and poorest seat differ by " + std::to_string(hi - lo) + (galaxy_ == 2 ? "." : " here.");
                return;
            }
            case tMecatol: optionWords(0, head, text); return;
            case tTrade: optionWords(1, head, text); return;
            case tSpeed: optionWords(2, head, text); return;
            case tCodex: optionWords(3, head, text); return;
            case tEvents: optionWords(4, head, text); return;
            case tFog: optionWords(5, head, text); return;
            case tVeiled: optionWords(6, head, text); return;
            case tStart:
                head = online_ ? "Invite friends" : primary() < 0 ? "Watch game" : "Start game";
                text = online_ ? "Opens the lobby with your code: your friends join with it, then the game starts." : seatsSummary() + ".";
                if (!text.empty()) text[0] = char(std::toupper(static_cast<unsigned char>(text[0])));
                return;
            default: break;
        }
        if (tab_ >= tSeats) {
            const int i = std::min(players_ - 1, tab_ - tSeats);
            head = "Seat " + std::to_string(i + 1);
            text = sliceWords(i) + keyText(twilight_ ? " Press A to choose who plays it, its colour, difficulty and personality." : " Press A to choose who plays it, its faction, colour, difficulty and personality.");
        } else if (tab_ >= tMods && tab_ < tMods + int(tableMods().size())) {
            const TableMod& m = tableMods()[size_t(tab_ - tMods)];
            head = m.name, text = m.about;
        }
    }
    void drawTable(Canvas& c, uint32_t now) {
        titleScreenBackdrop(c, now);
        menupage::Page pg(c, online_ ? "Online game \xC2\xB7 Set up" : twilight_ ? "Twilight's Fall \xC2\xB7 War table" : "Casual game \xC2\xB7 War table");
        const int W = pg.W;
        const bool wide = W >= 760;
        const int lw = wide ? 200 : 184, rw = wide ? 204 : 172, y0 = 42, hh = c.height() - 44 - 8 - y0;
        const int step = twilight_ ? 20 : 22;
        const Rect L{wide ? 20 : 18, y0, lw, hh}, R{W - (wide ? 20 : 18) - rw, y0, rw, hh}, M{L.x + L.w + 8, y0, R.x - L.x - L.w - 16, hh};
        const bool covered = menuOpen_;
        auto point = [&](Rect r, int id) {
            if (!covered) hits::add(r, [this, id] {
                    if (tab_ != id) seedTyped_.clear();
                    tab_ = id;
                });
        };
        // ---- the setup
        holo::glass(c, L, 1, 0, 236);
        int y = L.y + 7;
        const int x = L.x + 11, w = L.w - 22;
        auto choices = [&](int id, const std::vector<std::pair<std::string, int>>& v, int now2) {
            const int n = int(v.size()), gap = 4, bw = (w - gap * (n - 1)) / n;
            if (tab_ == id) c.frameRect(x - 3, y - 3, w + 6, 25, holo::trim(), 1);
            for (int k = 0; k < n; ++k) {
                const Rect b{x + k * (bw + gap), y, bw, 19};
                const bool on = v[size_t(k)].second == now2;
                holo::button(c, b, "", "", on ? holo::Btn_::On : holo::Btn_::Plain);
                drawTextAligned(c, FONT_SMB, b.x, b.y + (b.h - FONT_SMB.lineHeight) / 2, b.w, Align::Center, v[size_t(k)].first, on ? theme::text : theme::dim);
                const int val = v[size_t(k)].second;
                if (!covered) hits::addAction(b, [this, id, val] { tableAct_ = id, tableVal_ = val; });
            }
            y += 24;
        };
        auto rowAt = [&](int id, const std::string& label, const std::string& value, bool enabled, bool opens = false) {
            const Rect r{x - 5, y, w + 10, 19};
            const bool sel = tab_ == id;
            if (sel) holo::row(c, r);
            point(r, id);
            drawText(c, FONT_SM, x, y + (r.h - FONT_SM.lineHeight) / 2, label, !enabled ? theme::faint : sel ? theme::text : rgb(198, 210, 224));
            const std::string v = sel && enabled && !opens ? "\xE2\x97\x80 " + value + " \xE2\x96\xB6" : opens && enabled ? value + " \xE2\x96\xB6" : value;
            const int room = w - textWidth(FONT_SM, label) - 8;
            const FontData& vf = textWidth(FONT_SMB, v) <= room ? FONT_SMB : FONT_XS;
            drawTextAligned(c, vf, x, y + (r.h - vf.lineHeight) / 2, w, Align::Right, fitText(vf, v, room), !enabled ? theme::faint : holo::tintText());
            y += step;
        };
        auto toggle = [&](int id, const std::string& label, bool on) {
            const Rect r{x - 5, y, w + 10, 19};
            const bool sel = tab_ == id;
            if (sel) holo::row(c, r);
            point(r, id);
            drawText(c, FONT_SM, x, y + (r.h - FONT_SM.lineHeight) / 2, label, sel ? theme::text : rgb(198, 210, 224));
            const Rect sw{x + w - 28, y + 4, 28, 12};
            c.fillRoundRect(sw.x, sw.y, sw.w, sw.h, 6, on ? mix(rgb(10, 20, 30), holo::tint(), 150) : rgb(30, 40, 54));
            c.fillCircle(float(on ? sw.x + sw.w - 6 : sw.x + 6), float(sw.y) + 6.f, 5.f, on ? rgb(255, 255, 255) : theme::dim);
            y += step;
        };
        holo::label(c, x, y, "Players", true);
        y += 16;
        choices(tPlayers, {{"3", 3}, {"4", 4}, {"5", 5}, {"6", 6}, {"7", 7}, {"8", 8}}, players_);
        toggle(tHyper, "Hyperlanes", hyperlanes_);
        y += 3;
        holo::label(c, x, y, "Victory points", true);
        y += 16;
        choices(tVP, {{"10", 10}, {"12", 12}, {"14", 14}}, vp_);
        y += 1;
        holo::label(c, x, y, "Galaxy", true);
        y += 16;
        choices(tGalaxy, {{"Draft", 1}, {"Random", 0}, {"Seed", 2}}, galaxy_);
        if (galaxy_ == 2) rowAt(tSeed, "Seed", seedTyped_.empty() || tab_ != tSeed ? std::to_string(mapSeed_) : seedTyped_ + "_", true);
        else toggle(tFair, "Fair slices", fair_);
        y += 3;
        holo::label(c, x, y, "Game options", true);
        y += 16;
        const bool codex = teOn_ || (modules_ & ti::kModCodex);
        rowAt(tMecatol, "Mecatol Rex", contested_ ? "Contested" : "Calm", true);
        rowAt(tTrade, "Round 1 trade", freeTrade_ ? "Free refills" : "As printed", true);
        rowAt(tSpeed, "AI speed", kSpeedNames[speed_], true);
        rowAt(tCodex, "Codex updates", codex ? "On" : "Off", !teOn_);
        rowAt(tEvents, "Galactic events", teOn_ && !twilight_ ? eventsValue() : "None", teOn_ && !twilight_, true);
        rowAt(tFog, "Fog of war", fog_ ? "On" : "Off", true);
        if (twilight_) rowAt(tVeiled, "Veiled Heart", veiled_ ? "On" : "Off", true);
        // ---- the hologram, the expansions, what is chosen
        const std::vector<TableMod>& mods = tableMods();
        const int across = M.w >= 380 ? 3 : M.w >= 290 ? 2 : 1, nm = int(mods.size()), mrows = (nm + across - 1) / across;
        modsAcross_ = across;
        const int mh = across == 3 ? 36 : across == 2 ? 24 : 19, boxH = wide ? 62 : 78, modsY = M.y + M.h - boxH - 8 - mrows * (mh + 4) - 15;
        drawWarTable(c, Rect{M.x, M.y + 4, M.w, modsY - M.y - 18}, now);
        {
            const std::string s = galaxy_ == 2 ? "The map you will play" : galaxy_ == 1 ? "An example \xC2\xB7 you place the tiles in turn" : "An example map";
            drawTextAligned(c, FONT_XS, M.x, modsY - 15, M.w, Align::Center, s, theme::dim);
        }
        holo::label(c, M.x + 2, modsY, "Expansions and modules", true);
        for (int i = 0; i < nm; ++i) {
            const int gap = 4, bw = (M.w - gap * (across - 1)) / across;
            const Rect b{M.x + (i % across) * (bw + gap), modsY + 15 + (i / across) * (mh + 4), bw, mh};
            const bool on = mods[size_t(i)].bit == 0 || (modules_ & mods[size_t(i)].bit), sel = tab_ == tMods + i;
            holo::glass(c, b, on ? 1 : 0, on ? holo::tint() : theme::border, 236, false);
            if (sel) holo::row(c, b), c.frameRect(b.x - 1, b.y - 1, b.w + 2, b.h + 2, holo::trim(), 1);
            point(b, tMods + i);
            menupage::tick(c, b.x + 7, b.y + (b.h - 14) / 2, on, mods[size_t(i)].bit != 0);
            const bool two = mh >= 32;
            const std::string name = mods[size_t(i)].name;
            const FontData& nf = textWidth(FONT_SMB, name) <= b.w - 32 ? FONT_SMB : FONT_XS;
            drawText(c, nf, b.x + 27, two ? b.y + 3 : b.y + (b.h - nf.lineHeight) / 2, fitText(nf, name, b.w - 32), theme::text);
            if (two) drawText(c, FONT_XS, b.x + 27, b.y + 19, fitText(FONT_XS, mods[size_t(i)].sub, b.w - 32), theme::dim);
        }
        {
            const Rect b{M.x, M.y + M.h - boxH, M.w, boxH};
            holo::glass(c, b, 0, 0, 236, false);
            std::string head, text;
            tableWords(head, text);
            if (!error_.empty()) head = "Not started", text = error_;
            drawText(c, FONT_SMB, b.x + 10, b.y + 5, fitText(FONT_SMB, head, b.w - 20), error_.empty() ? holo::trim() : theme::red);
            menupage::words(c, FONT_XS, b.x + 10, b.y + 21, b.w - 20, text, rgb(200, 212, 226), (boxH - 22) / 13, 13);
        }
        // ---- the seats
        holo::glass(c, R, 1, 0, 236);
        holo::label(c, R.x + 11, R.y + 7, "Factions and seats", true);
        const std::vector<int> cols = seatColours();
        const int me = primary(), sh = std::min(54, (R.h - 28) / players_);
        int person = 1;
        for (int i = 0; i < players_; ++i) {
            const SeatSetup& s = seats_[size_t(i)];
            const Rect r{R.x + 6, R.y + 24 + i * sh, R.w - 12, sh - 3};
            const bool sel = tab_ == tSeats + i;
            if (sel) holo::row(c, r);
            else holo::rule(c, r.x, r.x + r.w, r.y + r.h + 1, 30);
            if (!covered) hits::add(r, [this, i] { tab_ = tSeats + i; });
            c.fillRect(r.x, r.y, 4, r.h, pcolours::base(cols[size_t(i)]));
            const int ix = r.x + 10, is = 24, iy = r.y + (r.h - is) / 2;
            if (s.faction >= 0) drawFactionIcon(c, s.faction, ix, iy, is);
            else {
                c.ring(float(ix) + 12.f, float(iy) + 12.f, 10.f, 1.2f, theme::border);
                drawTextAligned(c, FONT_SMB, ix, iy + (is - FONT_SMB.lineHeight) / 2, is, Align::Center, "?", theme::dim);
            }
            const int tx = ix + is + 7, tw = r.x + r.w - 5 - tx;
            const std::string name = twilight_ ? "Mahact king" : s.faction < 0 ? "Random faction" : choiceName(s.faction, s.tribunii);
            std::string sub = !s.human ? (s.level >= kAiLevelAI ? std::string("A.I.") : std::string("AI \xC2\xB7 ") + kLevels[s.level]) : i == me ? (online_ ? "You (host)" : "You") : online_ ? "Friend " + std::to_string(person++) : "Person " + std::to_string(++person);
            if (!s.human && s.level < kAiLevelAI) {
                const league::RivalDef* rv = s.commander.empty() ? nullptr : league::rival(s.commander);
                sub += std::string(" \xC2\xB7 ") + (rv ? rv->name : s.arch < 0 ? "Random" : kArchetypes[s.arch].name);
            }
            const bool three = sh >= 44 && i < int(pvGalaxy_.stats.size());
            const int ty = r.y + (r.h - (three ? 42 : 29)) / 2;
            drawText(c, FONT_SMB, tx, ty, fitText(FONT_SMB, name, tw), sel ? theme::text : rgb(214, 224, 236));
            drawText(c, FONT_XS, tx, ty + 16, fitText(FONT_XS, sub, tw), theme::dim);
            if (three) {  // what its slice (or hand of tiles) holds
                const ti::SliceStats& st = pvGalaxy_.stats[size_t(i)];
                const std::string v = std::to_string(st.res) + " res \xC2\xB7 " + std::to_string(st.inf) + " inf \xC2\xB7 " + std::to_string(st.planets) + (st.planets == 1 ? " planet" : " planets");
                drawText(c, FONT_XS, tx, ty + 29, fitText(FONT_XS, v, tw), theme::faint);
            }
        }
        // ---- the console: Start
        const Rect b{W - (wide ? 20 : 18) - rw, c.height() - 37, rw, 30};
        if (!covered) hits::add(b, [this] { tab_ = tStart; });
        holo::button(c, b, online_ ? "Invite friends" : me < 0 ? "Watch game" : "Start game", tab_ == tStart ? "A" : "START", holo::Btn_::Primary, true);
        if (tab_ == tStart) c.frameRect(b.x - 3, b.y - 3, b.w + 6, b.h + 6, holo::tint(), 1);
        std::vector<std::pair<std::string, std::string>> h;
        if (tab_ == tSeed) h = {{"\xE2\x97\x80\xE2\x96\xB6", "Seed -/+1"}, {"L1/R1", "-/+100"}, {"X", "New seed"}};
        else if (tab_ >= tSeats && tab_ < tStart) h = {{"\xE2\x86\x91\xE2\x86\x93", "Seat"}, {"A", "Set it up"}, {"X", "Random"}, {"L1/R1", "Next group"}};
        else if (tab_ >= tMods && tab_ < tSeats) h = {{"D-PAD", "Choose"}, {"A", "Tick / untick"}, {"L1/R1", "Next group"}};
        else if (tab_ == tStart) h = {{"A", online_ ? "Invite" : "Start"}, {"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"L1/R1", "Next group"}};
        else h = {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"\xE2\x97\x80\xE2\x96\xB6", "Change"}, {"L1/R1", "Next group"}};
        pg.hints(h, rw + 30);
        // (words that mustn't be missed: replacing a saved game)
        if (twilight_ && twilightSaved_) {
            const std::string s = "Your saved Twilight's Fall game stays under Load game";  // (0.92: it is kept in the list)
            const int tw = textWidth(FONT_XS, s) + 16;
            c.fillRect(M.x + (M.w - tw) / 2, M.y + 1, tw, 16, rgb(40, 26, 4), 220);
            drawTextAligned(c, FONT_XS, M.x, M.y + 2, M.w, Align::Center, s, rgb(240, 190, 110));
        } else if (online_) {
            const std::string s = fitText(FONT_XS, "Make a seat a friend's (Who), then Invite friends: they join with a code", M.w - 12);
            const int tw = textWidth(FONT_XS, s) + 16;
            c.fillRect(M.x + (M.w - tw) / 2, M.y + 1, tw, 16, rgb(6, 20, 32), 220);
            drawTextAligned(c, FONT_XS, M.x, M.y + 2, M.w, Align::Center, s, holo::tintText());
        }
    }

    void drawPop(Canvas& c, uint32_t now) {
        if (pop_ == kPopPlayers) {
            const Rect r{40, 12, 560, 432};
            popFrame(c, r, "Players");
            popValueRow(c, Rect{56, 46, 528, 32}, 0, "Players", std::to_string(players_), "");
            popTickRow(c, Rect{56, 82, 528, 40}, 1, "Hyperlanes", hyperlanes_,
                       players_ == 6 ? "Six players never use them - the same map either way." : hyperlaneDetail());
            buildMap(pvPlayers_, 0, 2026u, true);
            drawMap(c, pvPlayers_, Rect{56, 128, 528, 252}, now);
            const int me = primary();
            const std::string you = me >= 0 ? "You play the seat at the bottom, in " + std::string(pcolours::info(seatColours()[size_t(me)]).name) + "."
                                             : "Nobody plays at the device: you watch.";
            drawTextAligned(c, FONT_XS, 56, 384, 528, Align::Center, "An example map for " + std::to_string(players_) + " players. " + you, theme::faint);
            popDone(c, Rect{250, 404, 140, 30}, 2);
            c.fillRect(0, 446, 640, 34, rgb(5, 8, 16));
            drawHintBar(c, {{"D-PAD", "Move"}, {"\xE2\x97\x80\xE2\x96\xB6", "Change"}, {"A", popSel_ == 2 ? "Done" : "Change"}, {"B", "Done"}});
        } else if (pop_ == kPopGalaxy) {
            const Rect r{8, 8, 624, 436};
            popFrame(c, r, "Galaxy");
            // the three ways to make the map
            popRowFrame(c, Rect{18, 44, 250, 36}, 0, true);
            static const char* kNames[3] = {"Draft", "Random", "Seed"};
            for (int k = 0; k < 3; ++k) {
                const Rect b{24 + k * 80, 48, 76, 28};
                const bool on = galaxy_ == kGalaxyButtons[k];
                c.fillRoundRect(b.x, b.y, b.w, b.h, 6, on ? theme::gold : rgb(22, 28, 46));
                c.frameRoundRect(b.x, b.y, b.w, b.h, 6, on ? theme::gold : theme::border, 1);
                drawTextAligned(c, FONT_SMB, b.x, b.y + 6, b.w, Align::Center, kNames[k], on ? theme::black : theme::text);
                const int mode = kGalaxyButtons[k];
                hits::addAction(b, [this, mode] {
                    galaxy_ = mode;
                    popSel_ = 0;
                    seedTyped_.clear();
                });
            }
            const bool seeded = galaxy_ == 2;
            popValueRow(c, Rect{18, 84, 250, 44}, 1, "Seed", seedTyped_.empty() || popSel_ != 1 ? std::to_string(mapSeed_) : seedTyped_ + "_",
                        seeded ? keyboardKeys() ? "Type it, or " + keyLabel("L1") + "/" + keyLabel("R1") + " by 100, " + keyLabel("X") + " new"
                                                : keyLabel("L1") + "/" + keyLabel("R1") + " by 100, " + keyLabel("X") + " a new one"
                               : "Only for a seeded map",
                        seeded);
            popTickRow(c, Rect{18, 132, 250, 44}, 2, "Fair slices", seeded || fair_,
                       seeded ? "A seeded map is always balanced" : fair_ ? "The most even of many deals" : "The first deal as it falls", !seeded);
            const char* about = galaxy_ == 1
                                    ? "Draft: everyone holds 3 blue and 2 red tiles and places them in turn, the speaker first, as in the rulebook. "
                                      "The map on the right is the board before anyone places a tile; the table is an example of the hands."
                                : galaxy_ == 0 ? "Random: the map is dealt when the game starts. The map on the right is an example - every game deals its own."
                                               : "Seed: the number makes the map. The same number and player count always make this same map - "
                                                 "share it with a friend to play the same galaxy.";
            int ay = 188;
            for (const std::string& l : wrapText(FONT_XS, about, 238)) {
                drawText(c, FONT_XS, 24, ay, l, theme::dim);
                ay += 13;
            }
            if (!seeded)
                for (const std::string& l : wrapText(FONT_XS, fair_ ? "Fair slices: of many deals the most even one is used - every seat gets about as much."
                                                                     : "Unbalanced: nothing is evened out - some seats start richer than others.",
                                                       238)) {
                    drawText(c, FONT_XS, 24, ay + 6, l, fair_ ? theme::faint : rgb(255, 200, 120));
                    ay += 13;
                }
            popDone(c, Rect{78, 404, 140, 30}, 3);
            // the map it makes, and its slices
            buildMap(pvGalaxy_, galaxy_ == 2 ? 2 : galaxy_ == 1 ? 1 : 0, galaxy_ == 2 ? mapSeed_ : 7u, galaxy_ == 2 || fair_);
            drawMap(c, pvGalaxy_, Rect{278, 44, 344, 226}, now);
            drawTextAligned(c, FONT_XS, 278, 273, 344, Align::Center,
                            galaxy_ == 2 ? "Seed " + std::to_string(mapSeed_) + ": the map you will play" : galaxy_ == 1 ? "The board before the draft (an example)" : "An example map",
                            theme::faint);
            if (pvGalaxy_.ok) drawSliceTable(c, pvGalaxy_, 282, 288);
            c.fillRect(0, 446, 640, 34, rgb(5, 8, 16));
            if (popSel_ == 1) drawHintBar(c, {{"\xE2\x97\x80\xE2\x96\xB6", "Seed -/+1"}, {"L1/R1", "-/+100"}, {"X", "New seed"}, {"B", seedTyped_.empty() ? "Done" : "Delete"}});
            else drawHintBar(c, {{"D-PAD", "Move"}, {"\xE2\x97\x80\xE2\x96\xB6", "Change"}, {"A", popSel_ == 3 ? "Done" : "Change"}, {"B", "Done"}});
        } else if (pop_ == kPopOptions) {
            drawOptions(c);
        }
    }

    // (0.88.2, owner: "redesign the game options since it's getting crowded") two groups of rows, a value on the right of
    // each, and the chosen row explained in a box under the list - room for more rules later (Codex updates and the
    // galactic events came here from the Modules screen)
    std::string eventsValue() const {
        if (twilight_) return "Not in Twilight's Fall";  // (0.91.55)
        if (!teOn_) return "Needs Thunder's Edge";
        int k = 0;
        for (int e = 0; e < ti::kEventCount; ++e)
            if (((events_ >> e) & 1) && ti::galacticEvent(e).done) ++k;
        return k ? std::to_string(k) + " on" : "None";
    }
    void optionIcon(Canvas& c, int idx, int x, int y, bool lit) {
        const uint32_t col = lit ? theme::gold : theme::dim;
        c.fillRoundRect(x, y, 24, 24, 6, rgb(8, 10, 18));
        c.frameRoundRect(x, y, 24, 24, 6, lit ? theme::goldDim : theme::border, 1);
        const float cx = float(x) + 12.f, cy = float(y) + 12.f;
        switch (idx) {
            case 0:  // Mecatol Rex: a world with a crown of lights
                c.fillCircle(cx, cy, 6.5f, mix(rgb(8, 10, 18), col, 150));
                c.ring(cx, cy, 6.5f, 1.2f, col);
                for (int k = 0; k < 5; ++k) c.fillCircle(cx - 6.f + float(k) * 3.f, cy - 1.f + float((k % 2) * 2), 0.9f, rgb(255, 230, 160));
                break;
            case 1:  // round 1 trade: the trade good
                if (!icons::draw(c, "trade_good", x + 3, y + 3, 18, lit ? 255 : 150)) c.fillCircle(cx, cy, 5.f, col);
                break;
            case 2:  // AI speed: chevrons
                for (int k = 0; k < 3; ++k) {
                    const float ox = float(x) + 6.f + float(k) * 5.f;
                    c.line(ox, cy - 5.f, ox + 4.f, cy, col, 1.6f);
                    c.line(ox + 4.f, cy, ox, cy + 5.f, col, 1.6f);
                }
                break;
            case 3:  // Codex: its icon, else an omega
                if (!icons::draw(c, "codex", x + 3, y + 3, 18, lit ? 255 : 150)) drawTextAligned(c, FONT_SMB, x, y + 4, 24, Align::Center, "\xCE\xA9", col);
                break;
            case 5:  // fog of war: an eye half lost in drifting mist
                c.line(cx - 8.f, cy, cx - 3.f, cy - 4.f, col, 1.4f);
                c.line(cx - 3.f, cy - 4.f, cx + 3.f, cy - 4.f, col, 1.4f);
                c.line(cx + 3.f, cy - 4.f, cx + 8.f, cy, col, 1.4f);
                c.fillCircle(cx, cy - 1.f, 2.2f, col);
                for (int k = 0; k < 3; ++k) c.fillRoundRect(x + 4 + (k % 2) * 3, int(cy) + 1 + k * 3, 14 - (k % 2) * 3, 2, 1, col, lit ? 200 - k * 40 : 110 - k * 25);
                break;
            default:  // galactic events: a burst
                for (int k = 0; k < 8; ++k) {
                    const float a = 0.785398f * float(k), r1 = (k % 2) ? 4.f : 8.f;
                    c.line(cx, cy, cx + std::cos(a) * r1, cy + std::sin(a) * r1, col, 1.3f);
                }
                c.fillCircle(cx, cy, 2.2f, col);
                break;
        }
    }
    void optionRow(Canvas& c, Rect rr, int idx, const std::string& label, const std::string& value, bool enabled, bool opens) {
        popRowFrame(c, rr, idx, true);
        const bool sel = popSel_ == idx;
        optionIcon(c, idx, rr.x + 8, rr.y + (rr.h - 24) / 2, sel && enabled);
        drawText(c, FONT_MDB, rr.x + 42, rr.y + (rr.h - FONT_MDB.lineHeight) / 2, label, !enabled ? theme::faint : sel ? theme::text : rgb(200, 206, 220));
        // the value in a pill on the right
        const int vw = textWidth(FONT_SMB, value) + 20, vx = rr.x + rr.w - 36 - vw, vy = rr.y + (rr.h - 22) / 2;
        c.fillRoundRect(vx, vy, vw, 22, 11, enabled ? rgb(46, 36, 14) : rgb(20, 24, 34));
        c.frameRoundRect(vx, vy, vw, 22, 11, enabled ? (sel ? theme::gold : theme::goldDim) : theme::border, 1);
        drawTextAligned(c, FONT_SMB, vx, vy + 3, vw, Align::Center, value, enabled ? theme::gold : theme::faint);
        if (opens) {  // a list opens on A
            drawText(c, FONT_SM, rr.x + rr.w - 24, rr.y + (rr.h - FONT_SM.lineHeight) / 2, "\xE2\x96\xB6", enabled ? theme::gold : theme::faint);
        } else if (sel && enabled) {
            drawText(c, FONT_SM, vx - 18, vy + 3, "\xE2\x97\x80", theme::dim);
            drawText(c, FONT_SM, rr.x + rr.w - 26, vy + 3, "\xE2\x96\xB6", theme::dim);
            hits::addButton(Rect{vx - 24, rr.y, 22, rr.h}, Btn::Left);
            hits::addButton(Rect{rr.x + rr.w - 32, rr.y, 30, rr.h}, Btn::Right);
        }
    }
    // what a row of the game options means
    void optionWords(int row, std::string& head, std::string& text) const {
        const bool tf = twilight_;
        switch (row) {
            case 0:
                head = "Mecatol Rex";
                text = contested_ ? "Contested: the computer players fight whoever holds Mecatol Rex for it - the Imperial card's extra point is "
                                    "worth a war."
                                  : "Calm: the computer players take Mecatol Rex only when its holder leaves it open.";
                break;
            case 1:
                head = "Round 1 trade";
                text = freeTrade_ ? "Free refills (a house rule): a computer player who takes Trade in round 1 refills everyone's commodities "
                                    "for nothing - a friendly start that gets the deals going."
                                  : "As printed: the Trade card works the way the card says, in round 1 too.";
                break;
            case 2:
                head = "AI speed";
                text = keyText("How fast the computer players' turns are shown on the map. Instant skips the animations; you can still hold A "
                               "to hurry any of them.");
                break;
            case 3:
                head = "Codex updates";
                text = modulesAt(teOn_ ? "The Codex's reworked cards (marked \xCE\xA9) replace the originals. Thunder's Edge comes with them, so they "
                               "are always on while it is ticked on the Modules screen."
                             : "The Codex's reworked cards (marked \xCE\xA9) - Fantasy Flight's official updates - replace the original "
                               "cards. Off: the cards as first printed.");
                break;
            case 4:
                head = "Galactic events";
                text = modulesAt(twilight_ ? "Not used in Twilight's Fall: the galactic events clash with its own rules (the kings, splices and "
                                   "edicts), so a Twilight's Fall game is always played without them."
                     : teOn_ ? "Optional rules that change the whole game, from Thunder's Edge. A opens the list to tick them one by one."
                             : "Optional rules that change the whole game. They come with Thunder's Edge: tick it on the Modules screen "
                               "first.");
                break;
            case 5:
                head = "Fog of war";
                text = fog_ ? "A homebrew galactic event, a handicap for you alone: you see the systems with your units or planets and "
                              "those next to your ships or PDS. Other units hide in mist (the last ones seen stay as ghosts). Bots see all."
                            : "Off: you see the whole board, as in the board game. On: you see only what your units see.";
                break;
            case 6:
                if (tf) {
                    head = "Veiled Heart variant";
                    text = veiled_ ? "Spliced cards and paradigms are gained face down - secret, with no effect until revealed (on your turn, or "
                                     "as a combat or the strategy phase starts)."
                                   : "Off: every spliced card is gained face up and works at once (the standard rules).";
                    break;
                }
                [[fallthrough]];
            default:
                head = "Done";
                text = "Back to the New Game screen. These choices are kept for your next games too.";
                break;
        }
    }
    void drawOptions(Canvas& c) {
        const Rect r{40, 24, 560, 416};
        popFrame(c, r, "Game options");
        auto section = [&](int y, const char* name, const char* sub) {
            drawText(c, FONT_SMB, r.x + 22, y, name, theme::gold);
            const int x2 = r.x + 32 + textWidth(FONT_SMB, name);
            drawText(c, FONT_XS, x2, y + 2, sub, theme::faint);
            const int x3 = x2 + textWidth(FONT_XS, sub) + 10;
            c.fillRect(x3, y + 8, r.x + r.w - 22 - x3, 1, theme::border);
        };
        const int rx = r.x + 16, rw = r.w - 32;
        // (0.89.1) Twilight's Fall: a third section (the Veiled Heart variant) - the rows close up
        const bool tf = twilight_;
        const int rh = tf ? 27 : 32, gap = tf ? 29 : 35;  // (0.89.88: one more row - fog of war)
        int y = r.y + (tf ? 40 : 44);
        section(y, "COMPUTER PLAYERS", "how the bots play and how fast");
        y += tf ? 17 : 20;
        optionRow(c, Rect{rx, y, rw, rh}, 0, "Mecatol Rex", contested_ ? "Contested" : "Calm", true, false);
        optionRow(c, Rect{rx, y + gap, rw, rh}, 1, "Round 1 trade", freeTrade_ ? "Free refills" : "As printed", true, false);
        optionRow(c, Rect{rx, y + 2 * gap, rw, rh}, 2, "AI speed", kSpeedNames[speed_], true, false);
        y += 3 * gap + (tf ? 4 : 6);
        section(y, "RULES AND CARDS", "what the game plays with");
        y += tf ? 17 : 20;
        const bool codex = teOn_ || (modules_ & ti::kModCodex);
        optionRow(c, Rect{rx, y, rw, rh}, 3, "Codex updates", teOn_ ? "On with Thunder's Edge" : codex ? "On" : "Off", !teOn_, false);
        optionRow(c, Rect{rx, y + gap, rw, rh}, 4, "Galactic events", eventsValue(), teOn_ && !tf, !tf);
        optionRow(c, Rect{rx, y + 2 * gap, rw, rh}, 5, "Fog of war", fog_ ? "On" : "Off", true, false);  // (0.89.88)
        y += 3 * gap;
        if (tf) {
            y += 4;
            section(y, "TWILIGHT'S FALL", "optional rules of the campaign");
            y += 17;
            optionRow(c, Rect{rx, y, rw, rh}, 6, "Veiled Heart variant", veiled_ ? "On" : "Off", true, false);
            y += gap;
        }
        // the chosen row explained
        const Rect box{rx, y + 2, rw, 72};
        c.fillRoundRect(box.x, box.y, box.w, box.h, 8, rgb(8, 11, 20), 230);
        c.frameRoundRect(box.x, box.y, box.w, box.h, 8, theme::border, 1);
        std::string head, text;
        optionWords(popSel_, head, text);
        drawText(c, FONT_SMB, box.x + 12, box.y + 7, head, theme::gold);
        int ty = box.y + 26;
        for (const std::string& l : wrapText(FONT_SM, text, box.w - 24)) {
            if (ty > box.y + box.h - 16) break;
            drawText(c, FONT_SM, box.x + 12, ty, l, theme::dim);
            ty += 15;
        }
        popDone(c, Rect{r.x + r.w / 2 - 70, r.y + 380, 140, 30}, popRows() - 1);
        c.fillRect(0, 446, 640, 34, rgb(5, 8, 16));
        drawHintBar(c, {{"D-PAD", "Move"}, {"\xE2\x97\x80\xE2\x96\xB6", "Change"}, {"A", popSel_ == popRows() - 1 ? "Done" : popSel_ == 4 && !twilight_ ? "Open the list" : "Change"},
                        {"B", "Done"}});
    }

    void drawWrapped(Canvas& c, const FontData& f, int x, int y, int w, const std::string& s, uint32_t col) {
        for (const std::string& l : wrapText(f, s, w)) {
            drawText(c, f, x, y, l, col);
            y += f.lineHeight;
        }
    }

    // ------------------------------------------------------------ the faction picker (0.28.2)
    struct PickEntry {
        int faction = -1, tribunii = -1;  // playable ones
        const char* soonKey = nullptr;     // coming soon: the emblem's key
        std::string name;
        int group = 0;                     // 0 playable, 1 Thunder's Edge, 2 Discordant Stars
        int real = -1;                     // 0.43.0: the faction behind a greyed one (its module is off)
        const char* secret = nullptr;      // (0.85.3) a Blue Reverie faction not unlocked yet: its key (shown as "?")
    };
    std::vector<PickEntry> picks_;
    std::vector<int> pickX_, pickY_;  // layout, in content units (y grows down; headers take space)
    int pickH_ = 0;
    bool pickerOpen_ = false;
    bool teOn_ = false;  // Thunder's Edge ticked on the Modules screen
    bool dsOn_ = false;  // Discordant Stars too
    bool brOn_ = false;  // ... and Blue Reverie (0.83.0; 0.85.3: any of its factions unlocked)
    uint32_t brMask_ = 0;  // (0.85.3) the Blue Reverie factions unlocked (Setup::brMask)
    int pickSel_ = 0, pickScroll_ = 0, pickSeat_ = 0;  // pickSeat_: the seat the picker was opened for
    float pickScrollF_ = 0.f;  // the wheel's scroll (smooth), and whether the view follows the chosen one
    bool pickFree_ = false;
    static constexpr int kPickAreaH = 300;
    std::string pickMsg_;
    static constexpr int kPickCols = 8, kCellW = 74, kCellH = 62, kHeadH = 18;

    void buildPicks() {
        if (!picks_.empty()) return;
        picks_.push_back({-1, -1, nullptr, "Random", 0});
        for (const auto& ft : factions_) picks_.push_back({ft.first, ft.second, nullptr, choiceName(ft.first, ft.second), 0});
        // Thunder's Edge (0.35.0): playable once the faction is in and the module is ticked; the rest coming soon
        for (const SoonFaction& sf : kThundersEdge) {
            int f = findFaction(!std::strcmp(sf.key, "lastbastion") ? "bastion" : !std::strcmp(sf.key, "obsidian") ? "firmament" : sf.key);
            if (f >= 0 && teOn_ && factionImplemented(f)) picks_.push_back({f, -1, nullptr, kFactions[f].name, 1});
            else picks_.push_back({-1, -1, sf.key, sf.name, 1, f});
        }
        // Discordant Stars (0.37.0): the same way, with its module
        for (const SoonFaction& sf : kDiscordant) {
            const char* k = sf.key;
            const int f = findFaction(!std::strcmp(k, "ilyxum") ? "augers" : !std::strcmp(k, "ltokk") ? "khrask" : !std::strcmp(k, "myko") ? "mykomentori"
                                      : !std::strcmp(k, "rhodun") ? "zealots" : k);
            if (f >= 0 && dsOn_ && factionImplemented(f)) picks_.push_back({f, -1, nullptr, kFactions[f].name, 2});
            else picks_.push_back({-1, -1, sf.key, sf.name, 2, f});
        }
        // Blue Reverie (0.83.0): the same way, with its module (the ones in this version's level)
        // (0.85.3, owner: "secret unlockables") the ones not earned yet are a "?" - nobody plays them, the bots neither
        for (const SoonFaction& sf : kBlueReverie) {
            const int f = findFaction(sf.key);
            if (f >= 0 && brInPool(f, kBrLevel, brMask_)) picks_.push_back({f, -1, nullptr, kFactions[f].name, 3});
            else {
                PickEntry e;
                e.name = "Secret faction";
                e.group = 3;
                e.secret = sf.key;
                picks_.push_back(e);
            }
        }
        int col = 0, y = kHeadH, group = 0;
        for (const PickEntry& e : picks_) {
            if (e.group != group) {
                group = e.group;
                y += (col ? kCellH : 0) + kHeadH;
                col = 0;
            }
            pickX_.push_back(col * kCellW);
            pickY_.push_back(y);
            if (++col == kPickCols) {
                col = 0;
                y += kCellH;
            }
        }
        pickH_ = y + (col ? kCellH : 0);
    }
    void openPicker() {
        if (twilight_) return;  // (0.89.1) Twilight's Fall: the starting draft deals the factions
        picks_.clear();  // (rebuilt: the Modules choice may have changed)
        pickX_.clear();
        pickY_.clear();
        buildPicks();
        pickerOpen_ = true;
        pickMsg_.clear();
        pickSeat_ = seatSel_;
        const SeatSetup& s = seats_[size_t(pickSeat_)];
        pickSel_ = 0;
        pickFree_ = false;
        for (size_t i = 0; i < picks_.size(); ++i)
            if (picks_[i].group == 0 && picks_[i].faction == s.faction && picks_[i].tribunii == s.tribunii) pickSel_ = int(i);
    }
    bool pickable(const PickEntry& e) const {
        return !e.soonKey && !e.secret && (e.faction < 0 || factionFree(e.faction, pickSeat_, e.tribunii));
    }
    // (0.85.3) a secret Blue Reverie faction: how it is earned (its name stays hidden)
    static std::string secretWhy(const char* key) {
        const int f = findFaction(key);
        if (f < 0 || brBatch(f) <= 0 || !brInPool(f, kBrLevel)) return "A secret Blue Reverie faction - it comes in a later version.";
        const league::LeagueDef* by = league::find(profile::factionLeague(key));
        return std::string("A secret Blue Reverie faction. Finish the ") + (by ? by->name : "its league") + " in the Career to unlock it.";
    }
    void movePick(int dx, int dy) {
        const int n = int(picks_.size());
        if (dx) pickSel_ = std::max(0, std::min(n - 1, pickSel_ + dx));
        if (dy) {
            const int y0 = pickY_[size_t(pickSel_)], x0 = pickX_[size_t(pickSel_)];
            int best = -1, by = 0;
            for (int i = 0; i < n; ++i) {  // the nearest row up / down, then the closest column
                const int y = pickY_[size_t(i)];
                if (dy > 0 ? y <= y0 : y >= y0) continue;
                if (best >= 0 && (dy > 0 ? y > by : y < by)) continue;
                if (best < 0 || y != by || std::abs(pickX_[size_t(i)] - x0) < std::abs(pickX_[size_t(best)] - x0)) {
                    best = i;
                    by = y;
                }
            }
            if (best >= 0) pickSel_ = best;
        }
        pickMsg_.clear();
    }
    void updatePicker(const Input& in) {
        if (in.mouse().wheel != 0.f) {  // free scrolling: the grid moves, the pointer chooses
            if (!pickFree_) pickScrollF_ = float(pickScroll_);
            pickFree_ = true;
            pickScrollF_ = std::max(0.f, std::min(float(std::max(0, pickH_ - kPickAreaH)), pickScrollF_ - in.mouse().wheel * 36.f));
            pickScroll_ = int(pickScrollF_ + 0.5f);
        }
        if (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::Up) || in.pressed(Btn::Down) || in.pressed(Btn::L1) ||
            in.pressed(Btn::R1))
            pickFree_ = false;  // the keys: the view follows the chosen faction again
        if (in.pressed(Btn::Left)) movePick(-1, 0);
        if (in.pressed(Btn::Right)) movePick(1, 0);
        if (in.pressed(Btn::Up)) movePick(0, -1);
        if (in.pressed(Btn::Down)) movePick(0, 1);
        if (in.pressed(Btn::L1)) movePick(-kPickCols * 2, 0);
        if (in.pressed(Btn::R1)) movePick(kPickCols * 2, 0);
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) pickerOpen_ = false;
        if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
            const PickEntry& e = picks_[size_t(pickSel_)];
            if (e.soonKey) {
                pickMsg_ = modulesAt(e.group == 3 ? (brOn_ ? "This Blue Reverie faction is coming soon."
                                                 : "Tick Blue Reverie on the Modules screen (title screen) to play its factions.")
                           : e.group == 2 ? (dsOn_ ? "This Discordant Stars faction is coming soon."
                                                 : "Tick Discordant Stars on the Modules screen (title screen) to play its factions.")
                           : teOn_      ? "This Thunder's Edge faction is coming soon."
                                        : "Tick Thunder's Edge on the Modules screen (title screen) to play its factions.");
            } else if (e.secret) {
                pickMsg_ = secretWhy(e.secret);
            } else if (!pickable(e)) {
                pickMsg_ = "Another seat already has that faction (or its home).";
            } else {
                SeatSetup& s = seats_[size_t(pickSeat_)];
                s.faction = e.faction;
                s.tribunii = e.tribunii;
                seatSel_ = pickSeat_;
                pickerOpen_ = false;
            }
        }
    }
    // (the PC interface: the modules are ticked on the war table itself)
    static std::string modulesAt(std::string s) {
        if (!holo::on()) return s;
        for (const char* was : {"on the Modules screen (title screen)", "on the Modules screen"})
            for (size_t k; (k = s.find(was)) != std::string::npos;) s.replace(k, std::strlen(was), "under Modules on the war table");
        return s;
    }
    void drawPicker(Canvas& c, uint32_t now) {
        c.fillRect(0, 0, 640, 480, rgb(4, 6, 12), 245);
        Rect r{8, 8, 624, 436};
        c.fillRoundRect(r.x, r.y, r.w, r.h, 12, rgb(12, 16, 28));
        drawPanel(c, r, rgb(12, 16, 28), theme::gold, 12);
        drawTextAligned(c, FONT_LG, r.x, r.y + 6, r.w, Align::Center, "Choose a faction - seat " + std::to_string(pickSeat_ + 1), theme::gold);
        const Rect area{r.x + 16, r.y + 34, kPickCols * kCellW, kPickAreaH};
        // keep the chosen one in view (not while the wheel scrolls)
        const int sy = pickY_[size_t(pickSel_)];
        if (!pickFree_ && sy - kHeadH < pickScroll_) pickScroll_ = std::max(0, sy - kHeadH);
        if (!pickFree_ && sy + kCellH > pickScroll_ + area.h) pickScroll_ = sy + kCellH - area.h;
        c.setClip(area);
        const char* kGroup[4] = {"Prophecy of Kings and the Council Keleres",
                                 teOn_ ? "Thunder's Edge" : holo::on() ? "Thunder's Edge - tick it under Modules on the war table" : "Thunder's Edge - tick it on the Modules screen",
                                 dsOn_ ? "Discordant Stars (fan-made)" : holo::on() ? "Discordant Stars (fan-made) - tick it under Modules on the war table" : "Discordant Stars (fan-made) - tick it on the Modules screen",
                                 brOn_ ? "Blue Reverie (fan-made) - more are unlocked in the Career" : "Blue Reverie (fan-made) - secret factions, unlocked in the Career"};
        int lastGroup = -1;
        for (size_t i = 0; i < picks_.size(); ++i) {
            const PickEntry& e = picks_[i];
            const int x = area.x + pickX_[i], y = area.y + pickY_[i] - pickScroll_;
            if (e.group != lastGroup) {
                lastGroup = e.group;
                const int hy = y - kHeadH + 2;
                if (hy > area.y - kHeadH && hy < area.y + area.h)
                    drawText(c, FONT_SMB, area.x, hy, kGroup[e.group],
                             e.group == 0 || (e.group == 1 && teOn_) || (e.group == 2 && dsOn_) || (e.group == 3 && brOn_) ? theme::gold
                                                                                                                         : rgb(150, 150, 170));
            }
            if (y + kCellH < area.y || y > area.y + area.h) continue;
            const bool sel = int(i) == pickSel_, ok = pickable(e);
            const Rect cr{x + 2, y + 2, kCellW - 4, kCellH - 4};
            if (y >= area.y && y + kCellH <= area.y + area.h) hits::add(cr, [this, i]() { pickSel_ = int(i); });
            c.fillRoundRect(cr.x, cr.y, cr.w, cr.h, 6, sel ? rgb(34, 44, 72) : rgb(20, 26, 42), 235);
            if (sel) {
                const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
                c.frameRoundRect(cr.x, cr.y, cr.w, cr.h, 6, mix(theme::goldDim, theme::gold, int(pulse * 255)), 2);
            }
            const int is = 32, ix = cr.x + (cr.w - is) / 2, iy = cr.y + 3;
            const int a = e.soonKey ? 110 : ok ? 255 : 90;
            if (e.soonKey) icons::draw(c, std::string("faction/") + e.soonKey, ix, iy, is, a);
            else if (e.faction >= 0) drawFactionIcon(c, e.faction, ix, iy, is, a);
            else drawTextAligned(c, FONT_LG, cr.x, iy + 6, cr.w, Align::Center, "?", e.secret ? rgb(150, 120, 220) : theme::dim);
            std::string nm = e.name;
            if (nm.compare(0, 4, "The ") == 0) nm = nm.substr(4);
            if (!e.soonKey && e.faction >= 0 && e.tribunii < 0) nm = factionShortName(e.faction);
            if (e.tribunii >= 0) nm = std::string("Keleres/") + factionShortName(e.tribunii);
            const auto lines = wrapText(FONT_XS, nm, cr.w - 4);
            for (size_t k = 0; k < lines.size() && k < 2; ++k)
                drawTextAligned(c, FONT_XS, cr.x, cr.y + 37 + int(k) * 10, cr.w, Align::Center, lines[k],
                                e.soonKey ? rgb(110, 112, 128) : ok ? theme::text : theme::faint);
        }
        c.resetClip();
        // (0.81.1, owner) a slim scroll bar beside the grid
        drawScrollBar(c, Rect{area.x + area.w + 3, area.y, 4, area.h}, pickScroll_, area.h, pickH_, [this](int dir) {
            if (!pickFree_) pickScrollF_ = float(pickScroll_);
            pickFree_ = true;
            pickScrollF_ = std::max(0.f, std::min(float(std::max(0, pickH_ - kPickAreaH)), pickScrollF_ + float(dir * (kPickAreaH - 40))));
            pickScroll_ = int(pickScrollF_ + 0.5f);
        });
        if (pickScroll_ > 0) drawTextAligned(c, FONT_XS, r.x, area.y - 12, r.w - 20, Align::Right, "\xE2\x96\xB2 more", theme::dim);
        if (pickScroll_ + area.h < pickH_)
            drawTextAligned(c, FONT_XS, r.x, area.y + area.h + 1, r.w - 20, Align::Right, "\xE2\x96\xBC more", theme::dim);
        // the chosen one, with a line about it
        const PickEntry& e = picks_[size_t(pickSel_)];
        const int dy = area.y + area.h + 14;
        c.fillRoundRect(r.x + 12, dy, r.w - 24, 70, 8, rgb(18, 24, 40));
        if (e.soonKey) icons::draw(c, std::string("faction/") + e.soonKey, r.x + 20, dy + 7, 56, 170);
        else if (e.faction >= 0) drawFactionIcon(c, e.faction, r.x + 20, dy + 7, 56);
        else if (e.secret) drawTextAligned(c, FONT_XL, r.x + 20, dy + 16, 56, Align::Center, "?", rgb(150, 120, 220));
        const int tx = r.x + 86;
        if (e.secret) {  // (0.85.3) a secret Blue Reverie faction: no name, how to earn it
            drawText(c, FONT_MDB, tx, dy + 6, "Secret faction", rgb(170, 150, 230));
            int sy = dy + 26;
            for (const std::string& l : wrapText(FONT_SM, pickMsg_.empty() ? secretWhy(e.secret) : pickMsg_, r.w - 110)) {
                drawText(c, FONT_SM, tx, sy, l, theme::dim);
                sy += 15;
            }
            drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Take it"}, {"L1/R1", "Page"}, {"B", "Back"}});
            return;
        }
        drawText(c, FONT_MDB, tx, dy + 6, !e.soonKey ? choiceName(e.faction, e.tribunii) : e.name, !e.soonKey ? theme::gold : rgb(170, 170, 190));
        const int shown = e.soonKey ? e.real : e.faction;  // a greyed faction: still its summary (0.43.0)
        if (const GuideBlurb* gb = pickMsg_.empty() ? guideBlurbOf(shown) : nullptr) {
            // difficulty and style (0.43.0): a coloured word, then the tags, at the right of the name line
            const char* d = gb->difficulty;
            const bool beg = !std::strncmp(d, "BEG", 3), inter = !std::strncmp(d, "INT", 3), adv = !std::strncmp(d, "ADV", 3);
            const char* word = beg ? "Beginner-friendly" : inter ? "Intermediate" : adv ? "Advanced" : "Expert";
            const uint32_t col = beg ? rgb(120, 210, 130) : inter ? theme::gold : adv ? rgb(240, 150, 70) : rgb(235, 90, 90);
            const int right = r.x + r.w - 22;
            const int ww = textWidth(FONT_XS, word);
            drawTextAligned(c, FONT_XS, right - ww, dy + 9, ww, Align::Right, word, col);
            const int room = right - ww - 12 - (tx + textWidth(FONT_MDB, !e.soonKey ? choiceName(e.faction, e.tribunii) : e.name) + 10);
            std::string tags = gb->tags;  // as many tags as fit beside the name
            while (textWidth(FONT_XS, tags) > room && tags.rfind(", ") != std::string::npos) tags.resize(tags.rfind(", "));
            const int tw = textWidth(FONT_XS, tags);
            if (tw <= room) drawText(c, FONT_XS, right - ww - 10 - tw, dy + 9, tags, theme::dim);
        }
        const std::string text = !pickMsg_.empty()       ? pickMsg_
                                 : e.soonKey && shown < 0 ? std::string("Coming soon.")
                                                          : std::string(blurbOf(shown));
        // the box holds three lines (0.43.0: the guide summaries are longer); (0.91.67, GitHub #34: the summaries are whole now)
        // a longer one in the small font, four lines
        const FitWrap fw = fitWrap({&FONT_SM, &FONT_XS}, text, r.w - 110, 47, -2);
        const bool small = fw.font == &FONT_XS;
        int ly = dy + (small ? 24 : 26);
        std::vector<std::string> lines = fw.lines;
        const size_t maxL = small ? 4 : 3;
        if (lines.size() > maxL) {
            lines.resize(maxL);
            std::string& last = lines.back();
            while (!last.empty() && textWidth(*fw.font, last + "...") > r.w - 110) last.resize(last.rfind(' ') == std::string::npos ? 0 : last.rfind(' '));
            last += "...";
        }
        for (const std::string& l : lines) {
            drawText(c, *fw.font, tx, ly, l, !pickMsg_.empty() ? theme::red : e.soonKey ? theme::dim : theme::text);
            ly += small ? 11 : 15;
        }
        drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Take it"}, {"L1/R1", "Page"}, {"B", "Back"}});
    }

    void drawMenu(Canvas& c) {
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 200);
        Rect r{8, 8, 624, 428};
        c.fillRoundRect(r.x, r.y, r.w, r.h, 12, rgb(12, 16, 28));
        drawPanel(c, r, theme::panel, theme::gold, 12);
        drawTextAligned(c, FONT_LG, r.x, r.y + 8, r.w, Align::Center, "Factions and seats", theme::gold);
        // columns: seat, played by, faction, colour, difficulty, personality
        static const int kX[kCols + 1] = {58, 150, 330, 418, 526, 620};
        static const char* kHead[kCols] = {"Played by", "Faction", "Colour", "Difficulty", "Personality"};
        int y = r.y + 40;
        drawText(c, FONT_XS, r.x + 12, y, "Seat", theme::faint);
        for (int k = 0; k < kCols; ++k) drawText(c, FONT_XS, kX[k] + 4, y, kHead[k], colSel_ == k ? theme::gold : theme::faint);
        y += 16;
        const int rowH = players_ > 6 ? 34 : 40;
        const int bottom = std::max(0, southernmostSeat(players_, layout()));
        const int me = primary();
        int personNo = 1;
        for (int i = 0; i < players_; ++i) {
            const SeatSetup& s = seats_[size_t(i)];
            const bool rowSel = i == seatSel_ && !onConfirm_;
            if (rowSel) c.fillRoundRect(r.x + 6, y, r.w - 12, rowH - 3, 6, theme::panelHi);
            const int ty = y + (rowH - 3) / 2 - FONT_SMB.lineHeight / 2;
            drawText(c, FONT_SMB, r.x + 12, ty - (i == bottom ? 6 : 0), std::to_string(i + 1), theme::dim);
            if (i == bottom) drawText(c, FONT_XS, r.x + 8, ty + 9, "bottom", theme::faint);
            for (int col = 0; col < kCols; ++col)  // the mouse (0.27.0): point at a cell, click to change it
                hits::add(Rect{kX[col], y, kX[col + 1] - kX[col] - 4, rowH - 3}, [this, i, col]() {
                    seatSel_ = i;
                    colSel_ = col;
                    onConfirm_ = false;
                });
            auto cell = [&](int col, const std::string& text, uint32_t colour, int iconFaction = -1) {
                const int x = kX[col], w = kX[col + 1] - kX[col] - 4;
                if (rowSel && colSel_ == col) c.frameRoundRect(x, y + 2, w, rowH - 7, 5, theme::gold, 2);
                int tx = x + 6;
                if (iconFaction >= 0) {
                    drawFactionIcon(c, iconFaction, tx, y + (rowH - 3) / 2 - 11, 22);
                    tx += 26;
                }
                drawText(c, FONT_SMB, tx, ty, fitText(FONT_SMB, text, x + w - tx - 4), colour);
            };
            std::string who = !s.human ? "Computer" : i == me ? (online_ ? "You (host)" : "You")
                              : online_ ? "Friend " + std::to_string(++personNo - 1) : "Person " + std::to_string(++personNo);
            cell(kWho, who, s.human ? theme::text : theme::dim);
            if (modules_ & ti::kModTwilight) cell(kFaction, "Starting draft", theme::dim, -1);  // (0.89.0) Twilight's Fall deals the kings in play
            else cell(kFaction, choiceName(s.faction, s.tribunii), s.faction < 0 ? theme::dim : theme::gold, s.faction);
            {
                const int x = kX[kColour];
                if (rowSel && colSel_ == kColour) c.frameRoundRect(x, y + 2, kX[kColour + 1] - x - 4, rowH - 7, 5, theme::gold, 2);
                if (s.color >= 0) {
                    {
                        pcolours::Finish fin(c, pcolours::around(float(x + 16), float(y + (rowH - 3) / 2), 9.f, 9.f), s.color, uint32_t(i) * 5u);
                        c.fillCircle(float(x + 16), float(y + (rowH - 3) / 2), 8.f, pcolours::base(s.color));
                    }
                    drawText(c, FONT_SM, x + 28, ty + 1, fitText(FONT_SM, pcolours::info(s.color).brief, kX[kColour + 1] - x - 32), theme::text);
                } else {
                    drawText(c, FONT_SMB, x + 6, ty, "Auto", theme::dim);
                }
            }
            if (s.human) {
                cell(kLevel, "-", theme::faint);
                cell(kPers, "-", theme::faint);
            } else {
                cell(kLevel, kLevels[s.level], levelColour(s.level));
                if (s.level >= kAiLevelAI) cell(kPers, "None", theme::faint);
                else if (const league::RivalDef* r = s.commander.empty() ? nullptr : league::rival(s.commander)) cell(kPers, r->name, theme::gold);
                else cell(kPers, s.arch < 0 ? "Random" : kArchetypes[s.arch].name, s.arch < 0 ? theme::dim : theme::text);
            }
            y += rowH;
        }
        // the Confirm button (0.62.1), above the line that says what the selection means
        {
            const Rect b{r.x + r.w / 2 - 90, r.y + r.h - 86, 180, 30};
            hits::add(b, [this] { onConfirm_ = true; });  // (pointing at it selects it; a click confirms)
            const float pulse = 0.5f + 0.5f * std::sin(float(pcolours::now() % 1500) / 1500.f * 6.2831853f);
            c.fillRoundRect(b.x, b.y, b.w, b.h, 7, onConfirm_ ? rgb(40, 76, 44) : rgb(22, 40, 28), 245);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 7, onConfirm_ ? mix(theme::goldDim, theme::gold, int(pulse * 255)) : theme::green, onConfirm_ ? 2 : 1);
            drawTextAligned(c, FONT_MDB, b.x, b.y + (b.h - FONT_MDB.lineHeight) / 2, b.w, Align::Center, "Confirm", onConfirm_ ? theme::text : theme::green);
        }
        // what the selected cell means
        const SeatSetup& s = seats_[size_t(seatSel_)];
        std::string info;
        switch (onConfirm_ ? kCols : Col(colSel_)) {
            case kWho:
                info = s.human ? (seatSel_ == me ? (online_ ? "You play this seat, and your computer hosts the game." : "You play this seat.")
                                  : online_ ? "A friend plays this seat on their own computer, after joining with your code."
                                            : "Another person plays this seat at the same device (hot-seat): the game asks you to pass it over before their turns.")
                               : online_ ? "The computer plays this seat (on your computer, the host's)." : "The computer plays this seat.";
                break;
            case kFaction:
                if (s.faction < 0) info = "A random faction (never one another seat picked).";
                else if (s.faction == findFaction("keleres"))
                    info = std::string("The Council Keleres: they take the home system (and the matching hero) of ") +
                           (s.tribunii < 0 ? "the Mentak, the Xxcha or the Argent Flight - one not in the game." : std::string(kFactions[s.tribunii].name) + ".");
                else info = std::string(kFactions[s.faction].name) + ".";
                break;
            case kColour:
                info = s.color < 0                       ? "Auto: the next of the classic eight colours nobody picked."
                       : s.color >= pcolours::kClassic ? std::string(pcolours::info(s.color).name) + ": " + pcolours::info(s.color).look + "."
                                                        : "Each colour can be used by one seat only.";
                break;
            case kLevel: info = s.human ? "Difficulty is for computer players." : kLevelInfo[s.level]; break;
            case kPers:
                info = s.human ? "Personalities are for computer players."
                       : s.level >= kAiLevelAI ? "The A.I. has no personality: no archetype, grudges or betrayals. Every move is chosen to win."
                       : !s.commander.empty() && league::rival(s.commander) ? commanderInfo(*league::rival(s.commander))
                               : s.arch < 0 ? (s.level == 3 ? "Random: any archetype but Rusher and Chaotic (Competitive bots). Hidden until the end of round 3."
                                                            : "Random: any of the ten archetypes, Chaotic included. Hidden until the end of round 3.")
                                            : std::string(kArchetypes[s.arch].blurb) + ".";
                break;
            default: break;
        }
        if (onConfirm_) info = "Keep these seats and go back to the New Game screen.";
        auto lines = wrapText(FONT_SM, info, r.w - 40);
        int yy = r.y + r.h - 12 - int(std::min<size_t>(2, lines.size())) * 16;
        for (size_t k = 0; k < lines.size() && k < 2; ++k) {
            drawTextAligned(c, FONT_SM, r.x, yy, r.w, Align::Center, lines[k], theme::text);
            yy += 16;
        }
        if (onConfirm_) drawHintBar(c, {{"D-PAD", "Move"}, {"A", "Confirm"}, {"B", "Done"}});
        else drawHintBar(c, {{"D-PAD", "Move"}, {"A", "Choose"}, {"Y", "Previous"}, {"X", "Random"}, {"B", "Done"}});
    }

    // ---------------------------------------------------------------- 0.61.4: the option windows
    // Owner's document: "When a color, difficulty, or personality is to be chosen, have a small window open over the respective field
    // to allow the player to choose from a menu of their options." A on the cell (or a click) opens it under the cell; the D-pad / the
    // mouse point, A (a click) takes one, B (or a click beside it) closes it. Taken colours are greyed with the seat that has them.
    // (0.80.11) a rival commander, in a line or two
    static std::string commanderInfo(const league::RivalDef& r) {
        const int f = r.faction && *r.faction ? findFaction(r.faction) : -1;
        const int g = leaguerun::grudgeOf(r.id);
        std::string s = std::string(r.name) + ": " + (r.arch >= 0 ? kArchetypes[r.arch].name : "a hidden personality") +
                        (f >= 0 ? std::string(", plays ") + factionShortName(f) : std::string()) + ".";
        s += g > 0 ? " Remembers your Career games - and holds a grudge." : " Remembers your Career games.";
        return s;
    }
    struct Opt {
        int value = 0;
        std::string label, sub;
        bool enabled = true;
        int swatch = -1;     // a colour's index
        std::string detail;  // (colours) what it is, under the grid
        bool lockedSwatch = false;  // (0.80.0) not earned yet: still highlighted to read why
    };
    void openOpt() {
        opts_.clear();
        const SeatSetup& s = seats_[size_t(seatSel_)];
        int cur = 0;
        optCol_ = colSel_;
        if (colSel_ == kColour) {
            opts_.push_back({-1, "Auto", "", true, -1, "The next of the classic eight colours nobody picked."});
            for (int c = 0; c < pcolours::kCount; ++c) {  // (0.62.0: index 1..8 the classic colours, then the new ones; 0.75.0: 24)
                Opt o{c, pcolours::info(c).name, "", colourFree(c, seatSel_), c,
                      c >= pcolours::kClassic ? std::string(pcolours::info(c).look) + "." : "One of the classic colours."};
                if (!profile::colourUnlocked(c)) {  // 0.80.0: locked until its league is finished
                    o.sub = "locked";
                    o.detail = std::string(pcolours::info(c).look) + ". Locked: " + profile::colourSource(c) + " to earn it.";
                    o.lockedSwatch = true;
                }
                if (!o.enabled)
                    for (int i = 0; i < players_; ++i)
                        if (i != seatSel_ && seats_[size_t(i)].color == c) o.sub = "seat " + std::to_string(i + 1);
                opts_.push_back(o);
            }
            for (size_t k = 0; k < opts_.size(); ++k)
                if (opts_[k].value == s.color) cur = int(k);
            optLastCol_ = s.color >= 0 ? s.color / pcolours::kClassic : 0;
        } else if (colSel_ == kLevel) {
            for (int l = 0; l < kLevelCount; ++l) opts_.push_back({l, kLevels[l], kLevelInfo[l], true, -1});
            cur = s.level;
        } else {
            opts_.push_back({-1, "Random", s.level == 3 ? "Any but Rusher and Chaotic (Competitive bots)" : "Any of the ten", true, -1});
            for (int a = 0; a < int(Arch::Count); ++a) opts_.push_back({a, kArchetypes[a].name, kArchetypes[a].blurb, true, -1});
            // (0.80.11) the rival commanders you have beaten in the Career - none listed until you have (a hidden unlock)
            commanders_ = leaguerun::commanders();
            if (!commanders_.empty()) {
                Opt head{kCommanderHead, "Rival commanders", "", false, -1};
                opts_.push_back(head);
                for (size_t k = 0; k < commanders_.size(); ++k) {
                    const league::RivalDef& r = *commanders_[k];
                    Opt o{kCommanderBase + int(k), r.name, commanderInfo(r), true, -1};
                    for (int i = 0; i < players_; ++i)
                        if (i != seatSel_ && seats_[size_t(i)].commander == r.id) o.enabled = false, o.detail = "seat " + std::to_string(i + 1);
                    opts_.push_back(o);
                }
            }
            for (size_t k = 0; k < opts_.size(); ++k)
                if (s.commander.empty() ? opts_[k].value == s.arch
                                        : opts_[k].value >= kCommanderBase && commanders_[size_t(opts_[k].value - kCommanderBase)]->id == s.commander)
                    cur = int(k);
        }
        optSel_ = cur;
        optFirst_ = -1;  // (0.91.13) the first look centres the current choice
        optSeat_ = seatSel_;
        optOpen_ = true;
    }
    // (0.80.0) a locked colour can be highlighted - to read how it is earned - but not taken
    bool seeable(int k) const { return k >= 0 && k < int(opts_.size()) && (opts_[size_t(k)].enabled || opts_[size_t(k)].lockedSwatch); }
    void takeOpt() {
        const Opt& o = opts_[size_t(optSel_)];
        if (!o.enabled) return;
        SeatSetup& s = seats_[size_t(optSeat_)];
        if (optCol_ == kColour) s.color = o.value;
        else if (optCol_ == kLevel) s.level = o.value;
        else if (o.value >= kCommanderBase) s.commander = commanders_[size_t(o.value - kCommanderBase)]->id, s.arch = commanders_[size_t(o.value - kCommanderBase)]->arch;
        else s.arch = o.value, s.commander.clear();
        optOpen_ = false;
        audio::play(audio::Sfx::Confirm);
    }
    void updateOpt(const Input& in) {
        const int n = int(opts_.size());
        auto step = [&](int d) {
            for (int k = 0; k < n; ++k) {
                optSel_ = (optSel_ + d + n) % n;
                if (opts_[size_t(optSel_)].enabled) break;
            }
        };
        if (optCol_ == kColour) {  // (0.62.0) Auto on top, then columns of eight: the classic colours, then the new ones (0.75.0: 3)
            constexpr int kRows = pcolours::kClassic, kColourCols = pcolours::kCount / pcolours::kClassic;
            auto colOf = [](int k) { return k <= 0 ? 0 : (k - 1) / kRows; };
            auto rowOf = [](int k) { return k == 0 ? -1 : (k - 1) % kRows; };
            auto idx = [](int col, int row) { return row < 0 ? 0 : 1 + col * kRows + row; };
            const int cur = optSel_;
            int col = cur == 0 ? optLastCol_ : colOf(cur), row = rowOf(cur);
            auto vert = [&](int d) {
                for (int k = 0; k < kRows + 1; ++k) {
                    row += d;
                    if (row >= kRows) row = -1;
                    if (row < -1) row = kRows - 1;
                    if (seeable(idx(col, row))) return;
                }
            };
            if (in.pressed(Btn::Up)) vert(-1);
            if (in.pressed(Btn::Down)) vert(1);
            if ((in.pressed(Btn::Left) || in.pressed(Btn::Right)) && row >= 0) {
                const int other = (col + (in.pressed(Btn::Right) ? 1 : kColourCols - 1)) % kColourCols;
                for (int d = 0; d < kRows; ++d) {  // the same row in the other column, or the nearest free one
                    const int r1 = row - d, r2 = row + d;
                    if (r1 >= 0 && seeable(idx(other, r1))) { col = other, row = r1; break; }
                    if (r2 < kRows && seeable(idx(other, r2))) { col = other, row = r2; break; }
                }
            }
            optSel_ = idx(col, row);
            if (row >= 0) optLastCol_ = col;
        } else {
            if (in.pressed(Btn::Up)) step(-1);
            if (in.pressed(Btn::Down)) step(1);
        }
        if (in.pressed(Btn::A) || in.pressed(Btn::Start)) takeOpt();
        else if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) optOpen_ = false;
    }
    // the window, under the cell it was opened from (above it when there is no room)
    void drawOpt(Canvas& c, uint32_t now) {
        static const int kX[kCols + 1] = {58, 150, 330, 418, 526, 620};
        const bool pers = optCol_ == kPers, colour = optCol_ == kColour;
        const int rowH = colour ? 22 : pers ? 22 : 36;
        const int w = colour ? 466 : pers ? 236 : 292;  // (0.75.0: three columns of colours)
        const int detailH = pers ? 46 : colour ? 32 : 0;
        const int shown = pers ? std::min(int(opts_.size()), kPersRows) : int(opts_.size());  // (0.80.11: commanders scroll)
        const int h = colour ? 28 + 24 + 14 + rowH * pcolours::kClassic + detailH + 6 : 30 + rowH * shown + detailH + 8;
        const int rowsTop = 56, rowsH = players_ > 6 ? 34 : 40;
        const int cellY = 8 + rowsTop + optSeat_ * rowsH;
        int x = std::min(640 - w - 6, std::max(6, kX[optCol_] - (w - (kX[optCol_ + 1] - kX[optCol_])) / 2));
        int y = cellY + rowsH;
        if (y + h > 446) y = std::max(6, cellY - h - 2);
        if (y + h > 446) y = std::max(6, 446 - h);
        if (y < cellY + rowsH && y + h > cellY) {  // no room above or below: beside the cell (left of its column), level with it
            x = kX[optCol_] - w - 6 >= 6 ? kX[optCol_] - w - 6 : std::min(640 - w - 6, kX[optCol_ + 1] + 6);
            y = std::min(446 - h, std::max(6, cellY + rowsH / 2 - h / 2));
        }
        hits::clear();  // (the table under the window doesn't take the mouse)
        hits::addBackdrop(Rect{0, 0, 640, 446}, [this] { optOpen_ = false; });  // (a click beside it closes it)
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 90);
        c.fillRect(x + 4, y + 5, w, h, rgb(0, 0, 0), 120);
        drawPanel(c, Rect{x, y, w, h}, rgb(12, 16, 30), theme::gold, 10, 250);
        hits::addBlock(Rect{x, y, w, h});
        const char* title = colour ? "Colour" : pers ? "Personality" : "Difficulty";
        drawText(c, FONT_SMB, x + 12, y + 7, std::string(title) + " - seat " + std::to_string(optSeat_ + 1), theme::gold);
        int ry = y + 28;
        if (colour) {  // (0.62.0) Auto across the top, the classic colours on the left, the new ones beside them (0.75.0: two columns)
            constexpr int kColourCols = pcolours::kCount / pcolours::kClassic;
            const int colW = (w - 12 - 6 * (kColourCols - 1)) / kColourCols;
            auto cellOf = [&](size_t k) {
                if (k == 0) return Rect{x + 6, y + 28, w - 12, 22};
                const int col = (int(k) - 1) / pcolours::kClassic, row = (int(k) - 1) % pcolours::kClassic;
                return Rect{x + 6 + col * (colW + 6), y + 28 + 24 + 14 + row * rowH, colW, rowH - 2};
            };
            drawText(c, FONT_XS, x + 14, y + 28 + 24 + 1, "Classic", theme::faint);
            drawText(c, FONT_XS, x + 12 + colW + 8, y + 28 + 24 + 1, "New", theme::faint);
            for (size_t k = 0; k < opts_.size(); ++k) {
                const Opt& o = opts_[k];
                const bool sel = int(k) == optSel_;
                const Rect rr = cellOf(k);
                if (o.enabled || o.lockedSwatch) hits::add(rr, [this, k] { optSel_ = int(k); });
                if (sel) {
                    const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
                    c.fillRoundRect(rr.x, rr.y, rr.w, rr.h, 5, rgb(34, 44, 72), 240);
                    c.frameRoundRect(rr.x, rr.y, rr.w, rr.h, 5, mix(theme::goldDim, theme::gold, int(pulse * 255)), 1);
                }
                const uint32_t tc = !o.enabled ? theme::faint : sel ? theme::text : rgb(190, 196, 212);
                int tx = rr.x + 8;
                if (o.swatch >= 0) {
                    {
                        pcolours::Finish fin(c, pcolours::around(float(tx + 7), float(rr.y + rr.h / 2), 8.f, 8.f), o.enabled ? o.swatch : -1, uint32_t(k) * 7u);
                        c.fillCircle(float(tx + 7), float(rr.y + rr.h / 2), 7.f, pcolours::base(o.swatch), o.enabled ? 255 : 90);
                    }
                    c.ring(float(tx + 7), float(rr.y + rr.h / 2), 7.5f, 1.f, rgb(10, 10, 16));
                    if (o.lockedSwatch) {  // (0.80.0) a small padlock on it
                        const float px = float(tx + 7), py = float(rr.y + rr.h / 2);
                        c.ring(px, py - 2.f, 2.6f, 1.2f, rgb(210, 214, 228));
                        c.fillRoundRect(int(px - 3.5f), int(py - 1.f), 7, 6, 1, rgb(210, 214, 228));
                    }
                    tx += 20;
                }
                const int subW = o.sub.empty() ? 0 : textWidth(FONT_XS, o.sub) + 6, room = rr.x + rr.w - tx - 4 - subW;
                const FontData& lf = textWidth(FONT_SMB, o.label) <= room ? FONT_SMB : FONT_SM;  // (Luminescent Green: a size down)
                drawText(c, lf, tx, rr.y + (&lf == &FONT_SMB ? 3 : 4), fitText(lf, o.label, room), tc);
                if (!o.sub.empty()) drawTextAligned(c, FONT_XS, rr.x, rr.y + 6, rr.w - 6, Align::Right, o.sub, theme::faint);
            }
            const int dy = y + 28 + 24 + 14 + rowH * pcolours::kClassic + 2;  // what the highlighted one is
            c.hline(x + 10, x + w - 10, dy, theme::border);
            if (optSel_ >= 0 && optSel_ < int(opts_.size())) {
                const Opt& o = opts_[size_t(optSel_)];
                int ly = dy + 4;
                for (const std::string& l : wrapText(FONT_XS, o.detail, w - 24)) {
                    if (ly > y + h - 12) break;
                    drawText(c, FONT_XS, x + 12, ly, l, theme::dim);
                    ly += 13;
                }
            }
            c.fillRect(0, 446, 640, 34, rgb(5, 8, 16));
            drawHintBar(c, {{"D-PAD", "Choose"}, {"A", "Take it"}, {"B", "Back"}});
            return;
        }
        // (0.91.13, owner: "the mouse acts weird and scrolls by itself when I'm trying to pick the rivals") the list used to be
        // centred on the highlighted row every frame - and pointing at a row highlights it, so the list slid under a still
        // pointer and the next twitch picked the next row. It now keeps its place and moves only to bring the highlighted
        // row into view (the D-pad, the wheel, the scroll bar).
        int first = 0;
        if (shown < int(opts_.size())) {
            if (optFirst_ < 0) optFirst_ = optSel_ - shown / 2;
            if (optSel_ < optFirst_) optFirst_ = optSel_;
            if (optSel_ >= optFirst_ + shown) optFirst_ = optSel_ - shown + 1;
            optFirst_ = std::max(0, std::min(int(opts_.size()) - shown, optFirst_));
            first = optFirst_;
        }
        if (first > 0) drawTextAligned(c, FONT_XS, x, y + 9, w - 12, Align::Right, "\xE2\x96\xB2 more", theme::faint);
        // (0.81.1, owner) a slim scroll bar when some choices are hidden
        drawScrollBar(c, Rect{x + w - 5, ry, 3, rowH * shown - 2}, first, shown, int(opts_.size()), [this, shown](int dir) {
            const int n = int(opts_.size());
            optSel_ = std::max(0, std::min(n - 1, optSel_ + dir * std::max(1, shown - 1)));
            for (int k = 0; k < n && (!opts_[size_t(optSel_)].enabled || opts_[size_t(optSel_)].value == kCommanderHead); ++k)
                optSel_ = std::max(0, std::min(n - 1, optSel_ + (dir > 0 ? 1 : -1)));
        });
        for (size_t k = size_t(first); k < opts_.size() && int(k) < first + shown; ++k) {
            const Opt& o = opts_[k];
            const bool sel = int(k) == optSel_;
            const Rect rr{x + 6, ry, w - 12, rowH - 2};
            if (pers && o.value == kCommanderHead) {  // (0.80.11) the commanders' heading
                c.hline(x + 10, x + w - 10, ry + 4, theme::border);
                drawText(c, FONT_XS, rr.x + 8, ry + 7, o.label, theme::gold);
                ry += rowH;
                continue;
            }
            if (o.enabled) hits::add(rr, [this, k] { optSel_ = int(k); });
            if (sel) {
                const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
                c.fillRoundRect(rr.x, rr.y, rr.w, rr.h, 5, rgb(34, 44, 72), 240);
                c.frameRoundRect(rr.x, rr.y, rr.w, rr.h, 5, mix(theme::goldDim, theme::gold, int(pulse * 255)), 1);
            }
            const uint32_t tc = !o.enabled ? theme::faint : sel ? theme::text : rgb(190, 196, 212);
            int tx = rr.x + 8;
            if (colour) {
                if (o.swatch >= 0) {
                    c.fillCircle(float(tx + 7), float(rr.y + rr.h / 2), 7.f, pcolours::base(o.swatch), o.enabled ? 255 : 90);
                    c.ring(float(tx + 7), float(rr.y + rr.h / 2), 7.5f, 1.f, rgb(10, 10, 16));
                }
                tx += 22;
                drawText(c, FONT_SMB, tx, rr.y + 3, o.label, tc);
                if (!o.sub.empty())
                    drawTextAligned(c, FONT_XS, rr.x, rr.y + 6, rr.w - 8, Align::Right, o.enabled && o.swatch < 0 ? "" : o.sub, theme::faint);
            } else if (pers) {
                const bool cmd = o.value >= kCommanderBase;
                drawText(c, FONT_SMB, tx, rr.y + 2, fitText(FONT_SMB, o.label, rr.w - 16 - (o.detail.empty() ? 0 : 50)),
                         cmd && o.enabled ? (sel ? theme::gold : theme::goldDim) : tc);
                if (!o.detail.empty()) drawTextAligned(c, FONT_XS, rr.x, rr.y + 5, rr.w - 8, Align::Right, o.detail, theme::faint);
            } else {
                drawText(c, FONT_SMB, tx, rr.y + 2, o.label, o.value == 3 && o.enabled ? (sel ? theme::gold : theme::goldDim) : tc);
                drawText(c, FONT_XS, tx, rr.y + 19, fitText(FONT_XS, o.sub, rr.w - 16), sel ? theme::dim : theme::faint);
            }
            ry += rowH;
        }
        if (pers && optSel_ >= 0 && optSel_ < int(opts_.size())) {  // the highlighted personality, in a line or two
            c.hline(x + 10, x + w - 10, ry + 2, theme::border);
            int ly = ry + 6;
            for (const std::string& l : wrapText(FONT_XS, opts_[size_t(optSel_)].sub, w - 24)) {
                if (ly > y + h - 12) break;
                drawText(c, FONT_XS, x + 12, ly, l, theme::dim);
                ly += 13;
            }
        }
        c.fillRect(0, 446, 640, 34, rgb(5, 8, 16));  // (the table's own hints don't show through)
        drawHintBar(c, {{"\xE2\x96\xB2\xE2\x96\xBC", "Choose"}, {"A", "Take it"}, {"B", "Back"}});
    }
    // ---------------------------------------------------------------- (0.91.37) the Opponent window
    // (owner 2026-12-16, the draft "looks fine"; approved 12-08: "one window per computer seat: difficulty, personality and rival
    // commander together"; rivals not yet beaten stay hidden; pointing only highlights, nothing scrolls under the pointer) A on a
    // computer seat's Difficulty or Personality. The difficulty buttons on top (focus 0), then the cards of the open tab (focus 1):
    // Personality - Random and the ten; Rival commanders - one league at a time (L2 / R2), the ones you have beaten. A rival keeps
    // their own personality (the Personality tab shows it locked); the A.I. difficulty has none (both tabs greyed).
    static uint32_t archColour(int a) {
        static const uint32_t kCol[10] = {rgb(120, 170, 255), rgb(110, 210, 170), rgb(236, 96, 80),  rgb(200, 90, 200),  rgb(220, 170, 90),
                                          rgb(240, 200, 90),  rgb(170, 150, 240), rgb(255, 130, 60), rgb(110, 190, 120), rgb(240, 110, 170)};
        return a >= 0 && a < 10 ? kCol[a] : theme::dim;
    }
    void oppFill() {  // the shown league's beaten rivals
        oppRivals_.clear();
        if (oppLeague_ < 0 || oppLeague_ >= int(oppLeagues_.size())) return;
        for (const league::RivalDef* r : commanders_)
            if (oppLeagues_[size_t(oppLeague_)] == r->league) oppRivals_.push_back(r);
    }
    int oppCards() const { return oppTab_ == 0 ? 1 + int(Arch::Count) : int(oppRivals_.size()); }
    void oppSelectCurrent() {  // the card for what the seat has now
        const SeatSetup& s = seats_[size_t(oppSeat_)];
        oppSel_ = 0;
        if (oppTab_ == 0) {
            const league::RivalDef* r = s.commander.empty() ? nullptr : league::rival(s.commander);
            oppSel_ = r ? r->arch + 1 : s.arch + 1;
        } else {
            for (size_t k = 0; k < oppRivals_.size(); ++k)
                if (oppRivals_[k]->id == s.commander) oppSel_ = int(k);
        }
        oppSel_ = std::max(0, std::min(std::max(0, oppCards() - 1), oppSel_));
    }
    void openOpponent(int focus) {
        oppSeat_ = seatSel_;
        oppOpen_ = true;
        commanders_ = leaguerun::commanders();
        oppLeagues_.clear();
        for (const league::LeagueDef* d : league::all())
            for (const league::RivalDef* r : commanders_)
                if (r->league && !std::strcmp(r->league, d->id)) {
                    oppLeagues_.push_back(d->id);
                    break;
                }
        const SeatSetup& s = seats_[size_t(oppSeat_)];
        oppLeague_ = 0;
        oppTab_ = 0;
        if (const league::RivalDef* r = s.commander.empty() ? nullptr : league::rival(s.commander))
            for (size_t k = 0; k < oppLeagues_.size(); ++k)
                if (oppLeagues_[k] == r->league) oppLeague_ = int(k), oppTab_ = 1;
        oppFill();
        oppSelectCurrent();
        oppFocus_ = s.level >= kAiLevelAI ? 0 : focus;
    }
    int rivalSeat(const std::string& id) const {  // the other seat a rival sits at (-1 none)
        for (int i = 0; i < players_; ++i)
            if (i != oppSeat_ && seats_[size_t(i)].commander == id) return i;
        return -1;
    }
    void oppTake() {
        SeatSetup& s = seats_[size_t(oppSeat_)];
        if (oppTab_ == 0) {
            s.arch = oppSel_ - 1;
            s.commander.clear();
        } else {
            if (oppSel_ < 0 || oppSel_ >= int(oppRivals_.size())) return;
            const league::RivalDef* r = oppRivals_[size_t(oppSel_)];
            if (rivalSeat(r->id) >= 0) {
                audio::play(audio::Sfx::Back);
                return;
            }
            s.commander = r->id;
            s.arch = r->arch;
        }
        oppOpen_ = false;
        audio::play(audio::Sfx::Confirm);
    }
    void oppSetLevel(int l) {
        SeatSetup& s = seats_[size_t(oppSeat_)];
        s.level = std::max(0, std::min(kLevelCount - 1, l));
        if (s.level >= kAiLevelAI) s.commander.clear();  // (the A.I. difficulty plays with no personality, so no rival either)
        audio::play(audio::Sfx::Toggle);
    }
    void updateOpponent(const Input& in) {
        SeatSetup& s = seats_[size_t(oppSeat_)];
        const bool ai = s.level >= kAiLevelAI;
        const bool rivals = !oppLeagues_.empty();
        if (oppTabClick_ >= 0) {
            if (!ai && (oppTabClick_ == 0 || rivals)) oppTab_ = oppTabClick_, oppFocus_ = 1, oppSelectCurrent();
            oppTabClick_ = -1;
        }
        if (oppLevelClick_ >= 0) {
            oppSetLevel(oppLevelClick_);
            oppLevelClick_ = -1;
        }
        if (oppLeagueClick_ != 0 && oppTab_ == 1 && rivals) {
            oppLeague_ = (oppLeague_ + oppLeagueClick_ + int(oppLeagues_.size())) % int(oppLeagues_.size());
            oppFill();
            oppSelectCurrent();
        }
        oppLeagueClick_ = 0;
        if (!ai && rivals && (in.pressed(Btn::L1) || in.pressed(Btn::R1))) {
            oppTab_ ^= 1;
            oppFocus_ = 1;
            oppSelectCurrent();
            audio::play(audio::Sfx::Toggle);
        }
        if (oppTab_ == 1 && rivals && (in.pressed(Btn::L2) || in.pressed(Btn::R2))) {
            oppLeague_ = (oppLeague_ + (in.pressed(Btn::R2) ? 1 : int(oppLeagues_.size()) - 1)) % int(oppLeagues_.size());
            oppFill();
            oppSelectCurrent();
            audio::play(audio::Sfx::Toggle);
        }
        const int n = oppCards();
        if (oppFocus_ == 0) {
            if (in.pressed(Btn::Left)) oppSetLevel((s.level + kLevelCount - 1) % kLevelCount);
            if (in.pressed(Btn::Right)) oppSetLevel((s.level + 1) % kLevelCount);
            if (in.pressed(Btn::Down) && !(s.level >= kAiLevelAI) && n > 0) oppFocus_ = 1;
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
                oppOpen_ = false;
                audio::play(audio::Sfx::Confirm);
                return;
            }
        } else if (n > 0) {
            const int col = oppSel_ % 3;
            if (in.pressed(Btn::Left)) oppSel_ = col == 0 ? std::min(n - 1, oppSel_ + 2) : oppSel_ - 1;
            if (in.pressed(Btn::Right)) oppSel_ = col == 2 || oppSel_ + 1 >= n ? oppSel_ - col : oppSel_ + 1;
            if (in.pressed(Btn::Up)) {
                if (oppSel_ < 3) oppFocus_ = 0;
                else oppSel_ -= 3;
            }
            if (in.pressed(Btn::Down) && oppSel_ + 3 < n) oppSel_ += 3;
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
                oppTake();
                return;
            }
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            oppOpen_ = false;
            audio::play(audio::Sfx::Back);
        }
    }
    void drawOpponent(Canvas& c, uint32_t now) {
        const SeatSetup& s = seats_[size_t(oppSeat_)];
        const bool ai = s.level >= kAiLevelAI;
        const league::RivalDef* seated = s.commander.empty() ? nullptr : league::rival(s.commander);
        hits::clear();  // (the table under the window doesn't take the mouse)
        hits::addBackdrop(Rect{0, 0, 640, 446}, [this] { oppOpen_ = false; });
        c.fillRect(0, 0, 640, 480, rgb(0, 0, 0), 130);
        const Rect W{16, 12, 608, 428};
        c.fillRect(W.x + 4, W.y + 5, W.w, W.h, rgb(0, 0, 0), 120);
        drawPanel(c, W, rgb(12, 16, 30), theme::gold, 10, 250);
        hits::addBlock(W);
        const int L = W.x + 14, R = W.x + W.w - 14, IW = R - L;
        drawText(c, FONT_MDB, L, W.y + 9, "Opponent - seat " + std::to_string(oppSeat_ + 1), theme::gold);
        const std::string who = ai ? "no personality" : seated ? std::string(seated->name) : s.arch < 0 ? "Random personality" : kArchetypes[s.arch].name;
        drawTextAligned(c, FONT_SM, L, W.y + 11, IW, Align::Right, std::string(kLevels[s.level]) + "  \xC2\xB7  " + who, theme::dim);
        // the difficulty
        drawText(c, FONT_XS, L, W.y + 34, "DIFFICULTY", theme::faint);
        const int pw = (IW - 4 * 6) / kLevelCount;
        for (int l = 0; l < kLevelCount; ++l) {
            const Rect b{L + l * (pw + 6), W.y + 48, pw, 24};
            const bool on = l == s.level, foc = on && oppFocus_ == 0;
            c.fillRoundRect(b.x, b.y, b.w, b.h, 7, on ? rgb(34, 44, 72) : theme::panel, 245);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 7, foc ? theme::gold : on ? theme::goldDim : theme::border, 1);
            drawTextAligned(c, FONT_SMB, b.x, b.y + 5, b.w, Align::Center, kLevels[l], on ? levelColour(l) : mix(levelColour(l), theme::panel, 90));
            hits::addAction(b, [this, l] { oppLevelClick_ = l; });
        }
        drawText(c, FONT_XS, L, W.y + 78, kLevelInfo[s.level], theme::dim);
        // the tabs
        const bool rivals = !oppLeagues_.empty();
        int tx = L;
        for (int t = 0; t < (rivals ? 2 : 1); ++t) {
            const bool on = t == oppTab_;
            const std::string lab = t == 0 ? "PERSONALITY" : "RIVAL COMMANDERS";
            const uint32_t col = ai ? theme::faint : on ? theme::gold : theme::dim;
            drawText(c, FONT_SMB, tx, W.y + 98, lab, col);
            int w = textWidth(FONT_SMB, lab);
            if (t == 1) {
                const std::string n = std::to_string(commanders_.size());
                const int bw = textWidth(FONT_XS, n) + 14;
                c.fillRoundRect(tx + w + 6, W.y + 97, bw, 14, 7, on && !ai ? rgb(40, 34, 18) : theme::panelHi);
                drawTextAligned(c, FONT_XS, tx + w + 6, W.y + 99, bw, Align::Center, n, on && !ai ? theme::gold : theme::dim);
                w += bw + 6;
            }
            if (on && !ai) c.fillRect(tx, W.y + 113, w, 2, theme::gold);
            hits::addAction(Rect{tx - 4, W.y + 94, w + 8, 22}, [this, t] { oppTabClick_ = t; });
            tx += w + 24;
        }
        if (rivals && !ai) drawTextAligned(c, FONT_XS, L, W.y + 99, IW, Align::Right, keyText("L1 / R1  switch"), theme::faint);
        c.hline(L, R, W.y + 116, theme::border);
        const int detailY = W.y + W.h - 100;
        if (ai) {  // the A.I. difficulty: no personality, no rival
            drawTextAligned(c, FONT_SM, L, W.y + 180, IW, Align::Center, "The A.I. difficulty plays only to win: it has no personality,", theme::dim);
            drawTextAligned(c, FONT_SM, L, W.y + 198, IW, Align::Center, "so no rival commander can sit here. Pick another difficulty for them.", theme::dim);
        } else if (oppTab_ == 0) {
            const int cw = (IW - 2 * 8) / 3, ch = 43, gap = 6;
            for (int k = 0; k < 1 + int(Arch::Count); ++k) {
                const Rect r{L + (k % 3) * (cw + 8), W.y + 124 + (k / 3) * (ch + gap), cw, ch};
                const bool sel = k == oppSel_ && oppFocus_ == 1;
                const bool locked = seated && k == seated->arch + 1;
                const bool cur = seated ? locked : k == s.arch + 1;
                c.fillRoundRect(r.x, r.y, r.w, r.h, 7, sel ? rgb(34, 44, 72) : theme::panel, 245);
                if (sel) {
                    const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
                    c.frameRoundRect(r.x, r.y, r.w, r.h, 7, mix(theme::goldDim, theme::gold, int(pulse * 255)), 1);
                } else {
                    c.frameRoundRect(r.x, r.y, r.w, r.h, 7, cur ? theme::goldDim : theme::border, 1);
                }
                const uint32_t ac = k == 0 ? theme::dim : archColour(k - 1);
                c.fillCircle(float(r.x + 20), float(r.y + r.h / 2), 11.5f, mix(ac, theme::black, 170));
                c.ring(float(r.x + 20), float(r.y + r.h / 2), 11.5f, 1.2f, ac);
                drawTextAligned(c, FONT_SMB, r.x + 9, r.y + r.h / 2 - 7, 22, Align::Center, k == 0 ? "?" : std::string(1, kArchetypes[k - 1].name[0]), ac);
                const std::string name = k == 0 ? "Random" : kArchetypes[k - 1].name;
                drawText(c, FONT_SMB, r.x + 39, r.y + 6, name, sel ? theme::text : rgb(200, 205, 220));
                static const char* const kShort[10] = {"Agendas and fair deals",      "Ceasefires and alliances", "Big fleets, all-out attack",
                                                       "Alliances it means to break", "Promises freely, keeps some", "Trade and economy first",
                                                       "Kind to the weak only",       "Races for Mecatol Rex",    "Fortifies its own slice",
                                                       "A new archetype every round"};  // (Arch's order; the full line below)
                const std::string sub = k == 0 ? (s.level == 3 ? "Any but Rusher and Chaotic" : "Any of the ten") : kShort[k - 1];
                drawText(c, FONT_XS, r.x + 39, r.y + 24, fitText(FONT_XS, sub, r.w - 46 - (locked ? 16 : 0)), sel ? theme::dim : theme::faint);
                if (locked) {  // the seated rival's own personality: a small padlock
                    const float px = float(r.x + r.w - 14), py = float(r.y + 12);
                    c.ring(px, py - 2.f, 3.f, 1.3f, theme::gold);
                    c.fillRoundRect(int(px - 4.5f), int(py - 0.5f), 9, 7, 1, theme::gold);
                }
                hits::add(r, [this, k] { oppSel_ = k, oppFocus_ = 1; });
            }
            // the highlighted card, in full
            drawPanel(c, Rect{L, detailY, IW, 92}, theme::panel, theme::border, 8, 245);
            const int k = oppSel_;
            const uint32_t ac = k == 0 ? theme::dim : archColour(k - 1);
            c.fillCircle(float(L + 32), float(detailY + 34), 18.f, mix(ac, theme::black, 170));
            c.ring(float(L + 32), float(detailY + 34), 18.f, 1.4f, ac);
            drawTextAligned(c, FONT_LG, L + 14, detailY + 22, 36, Align::Center, k == 0 ? "?" : std::string(1, kArchetypes[k - 1].name[0]), ac);
            drawText(c, FONT_MDB, L + 62, detailY + 8, k == 0 ? "Random personality" : kArchetypes[k - 1].name, theme::text);
            std::string text = k == 0 ? std::string(s.level == 3 ? "Any archetype but Rusher and Chaotic (Competitive bots)." : "Any of the ten archetypes.") +
                                            " Hidden from you until the end of round 3: you learn it by watching how they play."
                                      : std::string(kArchetypes[k - 1].blurb) + ". You see it when the archetypes are revealed at the end of round 3.";
            const bool lockedCard = seated && k == seated->arch + 1;
            if (lockedCard)
                text = std::string(seated->name) + " sits here and is always a " + kArchetypes[seated->arch].name + ". Taking another card takes " +
                       seated->name + " off the seat.";
            else if (seated)
                text = (k == 0 ? std::string("Any archetype, hidden until the end of round 3.") : std::string(kArchetypes[k - 1].blurb) + ".") +
                       " Taking it takes " + seated->name + " (always a " + kArchetypes[seated->arch].name + ") off the seat.";
            int ly = detailY + 30;
            for (const std::string& l : wrapText(FONT_SM, text, IW - 76)) {
                if (ly > detailY + 74) break;
                drawText(c, FONT_SM, L + 62, ly, l, lockedCard ? theme::gold : theme::dim);
                ly += 15;
            }
            if (rivals && !seated) drawText(c, FONT_XS, L + 62, detailY + 76, keyText("Or one of the rival commanders you have beaten in the Career: R1."), theme::faint);
        } else {
            // the league: a bar with its name, how many are beaten, a pip per league (L2 / R2 or click)
            const league::LeagueDef* lg = league::find(oppLeagues_[size_t(oppLeague_)]);
            const Rect bar{L, W.y + 122, IW, 24};
            drawPanel(c, bar, theme::panel, theme::border, 7, 245);
            drawText(c, FONT_SMB, bar.x + 10, bar.y + 5, "\xE2\x97\x80", theme::dim);
            drawTextAligned(c, FONT_SMB, bar.x, bar.y + 5, bar.w - 10, Align::Right, "\xE2\x96\xB6", theme::dim);
            hits::addAction(Rect{bar.x, bar.y, 26, bar.h}, [this] { oppLeagueClick_ = -1; });
            hits::addAction(Rect{bar.x + bar.w - 26, bar.y, 26, bar.h}, [this] { oppLeagueClick_ = 1; });
            const uint32_t lc = lg ? lg->color : theme::gold;
            c.fillCircle(float(bar.x + 37), float(bar.y + 12), 5.f, lc);
            const std::string lname = lg ? lg->name : "League";
            drawText(c, FONT_SMB, bar.x + 48, bar.y + 5, lname, theme::text);
            const int all = int(league::rivalsOf(oppLeagues_[size_t(oppLeague_)]).size()), left = std::max(0, all - int(oppRivals_.size()));
            drawText(c, FONT_XS, bar.x + 56 + textWidth(FONT_SMB, lname), bar.y + 7,
                     std::to_string(oppRivals_.size()) + " beaten" + (left ? "  \xC2\xB7  " + std::to_string(left) + " more to beat in the Career" : "  \xC2\xB7  all of them"),
                     left ? theme::dim : theme::gold);
            const int np = int(oppLeagues_.size());
            for (int k = 0; k < np; ++k) {
                const league::LeagueDef* d = league::find(oppLeagues_[size_t(k)]);
                const float px = float(bar.x + bar.w - 32 - (np - 1 - k) * 13), py = float(bar.y + 12);
                const uint32_t col = d ? d->color : theme::dim;
                if (k == oppLeague_) {
                    c.fillCircle(px, py, 4.5f, col);
                    c.ring(px, py, 5.f, 1.f, theme::text);
                } else {
                    c.fillCircle(px, py, 3.f, mix(col, theme::black, 110));
                }
                hits::addAction(Rect{int(px) - 6, int(py) - 8, 12, 16}, [this, k] { oppLeagueClick_ = k - oppLeague_; }, hits::Light::Round);
            }
            // the league's beaten rivals, three across
            const int cw = (IW - 2 * 6) / 3, ch = 38, gap = 5;
            for (size_t k = 0; k < oppRivals_.size() && k < 12; ++k) {
                const league::RivalDef* r = oppRivals_[k];
                const Rect rr{L + int(k % 3) * (cw + gap), W.y + 152 + int(k / 3) * (ch + gap), cw, ch};
                const bool sel = int(k) == oppSel_ && oppFocus_ == 1;
                const int elsewhere = rivalSeat(r->id);
                const bool here = s.commander == r->id;
                c.fillRoundRect(rr.x, rr.y, rr.w, rr.h, 6, sel ? rgb(34, 44, 72) : theme::panel, 245);
                if (sel) {
                    const float pulse = 0.5f + 0.5f * std::sin(float(now % 1500) / 1500.f * 6.2831853f);
                    c.frameRoundRect(rr.x, rr.y, rr.w, rr.h, 6, mix(theme::goldDim, theme::gold, int(pulse * 255)), 1);
                } else {
                    c.frameRoundRect(rr.x, rr.y, rr.w, rr.h, 6, here ? theme::goldDim : theme::border, 1);
                }
                const int f = r->faction && *r->faction ? findFaction(r->faction) : -1;
                if (f >= 0) drawFactionIcon(c, f, rr.x + 5, rr.y + 4, 30, elsewhere >= 0 ? 110 : 255);
                drawText(c, FONT_SMB, rr.x + 40, rr.y + 5, fitText(FONT_SMB, r->name, rr.w - 46),
                         elsewhere >= 0 ? theme::faint : sel ? theme::gold : rgb(200, 160, 70));
                const std::string sub = elsewhere >= 0 ? "Already at seat " + std::to_string(elsewhere + 1)
                                                       : std::string(r->arch >= 0 ? kArchetypes[r->arch].name : "Hidden") + " \xC2\xB7 " +
                                                             (f >= 0 ? factionShortName(f) : "?");
                drawText(c, FONT_XS, rr.x + 40, rr.y + 21, fitText(FONT_XS, sub, rr.w - 46), elsewhere >= 0 ? theme::faint : theme::dim);
                hits::add(rr, [this, k] { oppSel_ = int(k), oppFocus_ = 1; });
            }
            // the highlighted rival, in full
            drawPanel(c, Rect{L, detailY, IW, 92}, theme::panel, theme::border, 8, 245);
            if (oppSel_ >= 0 && oppSel_ < int(oppRivals_.size())) {
                const league::RivalDef* r = oppRivals_[size_t(oppSel_)];
                const int f = r->faction && *r->faction ? findFaction(r->faction) : -1;
                if (f >= 0) drawFactionIcon(c, f, L + 10, detailY + 12, 48);
                drawText(c, FONT_MDB, L + 68, detailY + 6, r->name, theme::gold);
                drawText(c, FONT_SM, L + 68, detailY + 25,
                         std::string(r->arch >= 0 ? kArchetypes[r->arch].name : "A hidden personality") + "  \xC2\xB7  plays " +
                             (f >= 0 ? factionShortName(f) : "?") + "  \xC2\xB7  " + lname,
                         theme::dim);
                int ly = detailY + 42;
                for (const std::string& l : wrapText(FONT_XS, std::string("Grudge: ") + r->grudge, IW - 82)) {
                    if (ly > detailY + 54) break;
                    drawText(c, FONT_XS, L + 68, ly, l, rgb(236, 140, 120));
                    ly += 12;
                }
                drawText(c, FONT_XS, L + 68, detailY + 64, fitText(FONT_XS, std::string("\xE2\x80\x9C") + r->taunt + "\xE2\x80\x9D", IW - 82), theme::goldDim);
                const leaguerun::Career k = leaguerun::career(r->id);
                std::string rec = "With you: ";
                rec += !k.games ? std::string("never met at a table")
                                : std::to_string(k.games) + (k.games == 1 ? " game" : " games") + " together: you ahead " + std::to_string(k.youAbove) +
                                      ", them ahead " + std::to_string(k.theyAbove) + ", " + std::to_string(k.broken) +
                                      (k.broken == 1 ? " promise broken" : " promises broken");
                drawText(c, FONT_XS, L + 68, detailY + 77, fitText(FONT_XS, rec, IW - 82), theme::text);
            }
        }
        c.fillRect(0, 446, 640, 34, rgb(5, 8, 16));  // (the table's own hints don't show through)
        std::vector<std::pair<std::string, std::string>> hints;
        if (oppFocus_ == 0) hints = {{"\xE2\x97\x80\xE2\x96\xB6", "Difficulty"}, {"A", "Done"}};
        else hints = {{"D-PAD", "Choose"}, {"A", "Take it"}};
        if (oppTab_ == 1 && rivals && !ai) hints.push_back({"L2/R2", "League"});
        if (rivals && !ai) hints.push_back({"L1/R1", "Personality / Rivals"});
        hints.push_back({"B", "Back"});
        drawHintBar(c, hints);
    }
    bool oppOpen_ = false;
    int oppSeat_ = 0, oppTab_ = 0, oppSel_ = 0, oppFocus_ = 1, oppLeague_ = 0;
    int oppTabClick_ = -1, oppLevelClick_ = -1, oppLeagueClick_ = 0;  // the mouse's clicks, done in the next update
    std::vector<std::string> oppLeagues_;              // the leagues with a rival you have beaten, in the page's order
    std::vector<const league::RivalDef*> oppRivals_;   // the shown league's

    std::vector<Opt> opts_;
    // (0.80.11) the personality picker's rival commanders: rows kCommanderBase + k, under a heading row; 14 rows show at once
    static constexpr int kCommanderHead = -100, kCommanderBase = 1000, kPersRows = 14;
    std::vector<const league::RivalDef*> commanders_;
    bool optOpen_ = false;
    int optSel_ = 0, optSeat_ = 0, optCol_ = 0, optLastCol_ = 0;
    int optFirst_ = -1;  // (0.91.13) the first row the list shows (-1: centre the choice on the next draw)

private:
    bool twilight_ = false;  // (0.89.1) the Twilight's Fall game mode (from the Campaigns screen)
    bool online_ = false;    // (0.91.19) hosting an online game: the seats people play are friends' on their own computers
    bool twilightSaved_ = GameSession::twilightSaved();  // (0.89.91) a Twilight's Fall game is saved: starting replaces it
    std::vector<std::pair<int, int>> factions_;  // (faction, Keleres home: -1 = random)
    bool freeTrade_ = true, draft_ = true;
    bool contested_ = true;  // Mecatol Rex: Contested / Calm (0.54.0, Setup::extras bit 128)
    bool veiled_ = false;    // (0.89.1) Twilight's Fall: the Veiled Heart variant (Setup::tf bit 0)
    bool fog_ = false;       // (0.89.88) fog of war (Setup::fog)
    bool codexFlip_ = false, openEvents_ = false;  // (0.88.2) asked for by the Game options window (they need the app)
    int events_ = 0;  // (0.88.2) the galactic events ticked (settings "events"), for the Game options row
    bool hyperlanes_ = true; // Hyperlanes: On / Off (0.58.0, Setup::layout 0 / 1)
    int galaxy_ = 1;              // 0 Random, 1 Draft, 2 Seeded (0.43.0)
    uint32_t mapSeed_ = 1;
    bool fair_ = true;  // (0.63.0) Galaxy: "Fair slices" - off = Setup::unbalanced
    int modules_ = 1;
    // the victory point goals offered: 10, 12 (0.82.6, owner 2026-11-23: "we have 12 point options for league; can we add 12 points as
    // an option for casual games too?") and 14
    static int nextVp(int vp, int step) {
        static const int kGoals[] = {10, 12, 14};
        int i = 0;
        while (i < 3 && kGoals[i] != vp) ++i;
        return kGoals[((i < 3 ? i : 0) + (step > 0 ? 1 : 2)) % 3];
    }
    int sel_ = kStart, players_ = 6, vp_ = 10, speed_ = 1, myColor_ = 0;
    bool first_ = true;
    bool menuOpen_ = false;
    int seatSel_ = 0, colSel_ = kFaction;
    bool onConfirm_ = false;  // (0.62.1) the Confirm button has the focus
    std::array<SeatSetup, 8> seats_{};
    std::string error_;
};

}  // namespace

std::unique_ptr<Scene> makeNewGameScene(bool twilight, bool online) { return std::unique_ptr<Scene>(new NewGameScene(twilight, online)); }
