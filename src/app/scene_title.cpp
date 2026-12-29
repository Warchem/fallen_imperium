// Title screen: continue / new game / device tests / quit.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include <memory>

#include "game/habits.h"
#include "app/app.h"
#include "app/bug_report.h"
#include "audio/audio.h"
#include "audio/library.h"
#include "ui/backdrops.h"
#include "ui/title_classic.h"
#include "ui/title_hatred.h"
#include "ui/title_synth.h"
#include "gfx/picture.h"
#include "core/paths.h"
#include "core/keymap.h"
#include "core/log.h"
#include "platform/platform.h"
#include "game/session.h"
#include "game/tutorial.h"
#include "ui/tutorial_star.h"
#include "ui/rules_codex.h"
#include "app/rules_ref.h"
#include "app/saves_ui.h"
#include "game/profile.h"
#include "app/league_ui.h"
#include "gfx/font.h"
#include "gfx/look.h"
#include "engine/data.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/menu_page.h"
#include "ui/icons.h"
#include "ui/map_view.h"
#include "ui/motion.h"
#include "ui/retro.h"
#include "ui/ground_units.h"
#include "ui/theme.h"
#include "ui/title_bg.h"
#include "ui/title_war.h"
#include "ui/widgets.h"
#include "app/title_ui.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);

// (the PC interface revamp, shown to the owner in steps: which step this is; empty in a release)
#define TI4_UI_PREVIEW ""

namespace {

std::unique_ptr<Scene> makeCampaignScene();  // below (0.30.0)
std::unique_ptr<Scene> makeModulesScene();   // below (0.31.0)
}  // namespace
std::unique_ptr<Scene> makeEventsScene();  // below (0.36.0; 0.88.2: outside, New Game opens it too)
namespace {

// ---------------------------------------------------------------- 0.59.70: the Retrowave and Voidfall titles (owner)
// With the Retrowave tileset the title and its menus stand over the animated planet (ui/title_bg: the nuclear-battered world,
// its one great city, the station and the traffic); with Voidfall over the battlefield (ui/title_war: a neon twilight, ruins,
// the two armies, the ships above); the menus are see-through then, in neon (Retrowave) or ember (Voidfall) colours. The
// Simplistic tileset keeps the Simplistic title.
bool retroTitle() { return retro::tileset() == retro::kRetrowave; }
bool voidTitle() { return retro::tileset() == retro::kVoidfall; }
// (0.88.0) Cosmic Hatred: the station scene behind the title (ui/title_hatred), menus in blood colours
bool hatredTitle() { return retro::tileset() == retro::kHatred; }
// (0.88.0) Artificial: the owner's race into the sunset behind the title (ui/title_synth), menus in sunset colours
bool synthTitle() { return retro::tileset() == retro::kArtificial; }
// (0.91.65) Classic: Mecatol Rex rising under the menu, painted from its printed tile (ui/title_classic), menus in the printed
// tiles' navy, gold and cyan; without its pack (classic-*.dat) the Simplistic title
bool classicTitle() { return retro::tileset() == retro::kClassic && titleclassic::ready(); }
bool artTitle() { return retroTitle() || voidTitle() || hatredTitle() || synthTitle() || classicTitle(); }
void titleBackdrop(Canvas& c, uint32_t now) {
    if (classicTitle()) titleclassic::draw(c, now, 1.f, 1.f);
    else if (retroTitle()) titlebg::draw(c, now, 1.f, 1.f);
    else if (voidTitle()) titlewar::draw(c, now, 1.f, 1.f);
    else if (hatredTitle()) titlehate::draw(c, now, 1.f, 1.f);
    else if (synthTitle()) titlesynth::draw(c, now, 1.f, 1.f);
    else drawSpaceBackground(c, true);
    if (holo::on()) {  // (the PC interface: the deck's frame, thin, round every title-side screen)
        const int ox = c.viewX(), vw = c.width();
        const Rect clip = c.clip();
        c.setView(0, c.fullWidth());
        c.resetClip();
        holo::deck(c, 7, 33, 8);
        c.setView(ox, vw);
        c.setClip(clip);
    }
}
struct TitlePal {
    uint32_t fill, glow, frame, top, selFill, selA, selB, marker, label, labelSel, detail, detailSel;
};
const TitlePal& titlePal() {
    static const TitlePal neon{rgb(12, 6, 30),   rgb(255, 60, 200), rgb(255, 80, 210), rgb(110, 230, 255), rgb(92, 22, 98),  rgb(50, 120, 160),
                               rgb(120, 240, 255), rgb(120, 240, 255), rgb(196, 176, 226), rgb(246, 240, 255), rgb(128, 110, 158), rgb(170, 214, 236)};
    static const TitlePal ember{rgb(18, 8, 22),   rgb(255, 110, 50), rgb(255, 140, 70),  rgb(255, 206, 130), rgb(112, 36, 40), rgb(190, 80, 50),
                                rgb(255, 204, 110), rgb(255, 170, 80), rgb(226, 196, 196), rgb(255, 244, 232), rgb(150, 116, 128), rgb(236, 188, 160)};
    static const TitlePal blood{rgb(16, 4, 6),     rgb(255, 40, 30),  rgb(255, 70, 50),   rgb(255, 196, 176), rgb(100, 14, 14), rgb(170, 30, 20),
                                rgb(255, 130, 100), rgb(255, 90, 60), rgb(222, 192, 188), rgb(255, 240, 236), rgb(150, 112, 112), rgb(236, 180, 170)};
    static const TitlePal sunset{rgb(18, 6, 36),    rgb(255, 92, 170), rgb(255, 138, 190), rgb(255, 214, 120), rgb(96, 24, 92),  rgb(230, 70, 140),
                                 rgb(255, 196, 110), rgb(255, 214, 120), rgb(228, 202, 238), rgb(255, 246, 236), rgb(152, 118, 170), rgb(255, 204, 172)};
    static const TitlePal plate{rgb(6, 12, 34),    rgb(236, 190, 92), rgb(236, 190, 92),  rgb(150, 205, 255), rgb(18, 70, 110), rgb(60, 140, 190),
                                rgb(120, 220, 255), rgb(120, 220, 255), rgb(222, 218, 244), rgb(255, 236, 196), rgb(132, 144, 186), rgb(160, 208, 250)};
    if (holo::on()) {  // (the PC interface: every title-side window in the tileset's hologram light)
        static TitlePal p;
        static uint32_t was = 0;
        const uint32_t t = holo::tint();
        if (was != t) {
            was = t;
            const uint32_t ink = rgb(6, 12, 22), white = rgb(255, 255, 255);
            p = TitlePal{mix(ink, t, 24), t, mix(ink, t, 150), mix(t, white, 80), mix(ink, t, 70), mix(ink, t, 170), t, t,
                         rgb(212, 226, 240), white, rgb(159, 176, 195), mix(t, white, 120)};
        }
        return p;
    }
    return classicTitle() ? plate : hatredTitle() ? blood : voidTitle() ? ember : synthTitle() ? sunset : neon;
}
// a see-through panel with glowing edges (fade 0..255 for the intro)
void neonPanel(Canvas& c, Rect r, int radius, int fade = 255) {
    const TitlePal& p = titlePal();
    c.fillRoundRect(r.x, r.y, r.w, r.h, radius, p.fill, 168 * fade / 255);
    c.frameRoundRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, radius + 2, p.glow, 1, 50 * fade / 255);
    c.frameRoundRect(r.x, r.y, r.w, r.h, radius, p.frame, 1, 210 * fade / 255);
    c.hline(r.x + radius, r.x + r.w - radius - 1, r.y + 1, p.top, 150 * fade / 255);  // a highlight along the top
}
void titlePanel(Canvas& c, Rect r, int radius, int fade = 255) {
    if (holo::on()) {
        holo::glass(c, r, 1, 0, 236 * fade / 255);
        return;
    }
    if (artTitle()) neonPanel(c, r, radius, fade);
    else drawPanel(c, r, theme::panel, theme::border, radius, 235 * fade / 255);
}
// a chosen row on the Modules / Galactic events lists
void selectedRow(Canvas& c, Rect r, int radius) {
    if (holo::on()) {
        holo::row(c, r);
        return;
    }
    if (artTitle()) {
        c.fillRoundRect(r.x, r.y, r.w, r.h, radius, titlePal().selFill, 150);
        c.frameRoundRect(r.x, r.y, r.w, r.h, radius, titlePal().selB, 1);
    } else {
        c.fillRoundRect(r.x, r.y, r.w, r.h, radius, theme::panelHi, 240);
        c.frameRoundRect(r.x, r.y, r.w, r.h, radius, theme::gold, 1);
    }
}
// drawMenu (widgets) in the neon look, or the usual one; fade < 255 (the intro) draws it see-through and takes no clicks
void titleMenu(Canvas& c, Rect r, const std::vector<MenuItem>& items, int selected, uint32_t now, int* pick, int rowH = 40, int fade = 255) {
    if (!artTitle() && fade >= 255) {
        drawMenu(c, r, items, selected, now, pick, rowH);
        return;
    }
    const bool neon = artTitle();
    const TitlePal& pal = titlePal();
    if (fade < 255) pick = nullptr;
    for (size_t i = 0; i < items.size(); ++i) {
        const int y = r.y + int(i) * rowH;
        const bool sel = int(i) == selected;
        if (pick) hits::add(Rect{r.x, y, r.w, rowH - 4}, [pick, i]() { *pick = int(i); });
        const int boxH = rowH <= 30 ? rowH - 1 : rowH - 6;  // (0.69.0: twelve Options rows - the detail line stays inside)
        if (sel) {
            const float pulse = 0.5f + 0.5f * std::sin(float(now % 2000) / 2000.f * 6.2831853f);
            if (neon) {
                c.fillRoundRect(r.x, y, r.w, boxH, 8, pal.selFill, 150 * fade / 255);
                c.frameRoundRect(r.x, y, r.w, boxH, 8, mix(pal.selA, pal.selB, int(pulse * 255)), 2, fade);
            } else {
                c.fillRoundRect(r.x, y, r.w, boxH, 8, theme::panelHi, 240 * fade / 255);
                c.frameRoundRect(r.x, y, r.w, boxH, 8, mix(theme::goldDim, theme::gold, int(pulse * 255)), 2, fade);
            }
            const float tx = float(r.x + 12), ty = float(y + boxH / 2);
            float xs[3] = {tx, tx + 8, tx}, ys[3] = {ty - 6, ty, ty + 6};
            c.fillPolygon(xs, ys, 3, neon ? pal.marker : theme::gold);
        }
        const int dy = rowH <= 30 ? 1 : rowH < 40 ? 2 : 3, ddy = rowH <= 30 ? 15 : rowH < 40 ? 17 : 20;
        const uint32_t label = neon ? (sel ? pal.labelSel : pal.label) : (sel ? theme::text : theme::dim);
        const uint32_t detail = neon ? (sel ? pal.detailSel : pal.detail) : (sel ? theme::dim : theme::faint);
        drawText(c, FONT_MDB, r.x + 28, y + dy, items[i].label, label, fade);
        if (!items[i].detail.empty()) drawText(c, FONT_XS, r.x + 28, y + ddy, items[i].detail, detail, fade);
        static const std::string kArrows = "\xE2\x97\x80 \xE2\x96\xB6";
        if (sel && pick && items[i].detail.compare(0, kArrows.size(), kArrows) == 0) {
            const int aw = textWidth(FONT_XS, "\xE2\x97\x80 ");
            hits::addButton(Rect{r.x + 22, y + ddy - 3, aw + 2, 16}, Btn::Left);
            hits::addButton(Rect{r.x + 24 + aw, y + ddy - 3, aw + 4, 16}, Btn::Right);
        }
    }
}

// The opening (0.59.70, owner): "when the game starts up, the screen is black with scrolling stars. The text of 'Fallen Imperium'
// appears slowly from left to right with a sound effect, but in Lazaxian font. Trailing the appearance of the word, the font
// changes slowly to English ... The background slowly pans to a highly detailed planet" - and "the title screen music doesn't
// start until the sound effects of the title and its transformation to the English font in its entirety is complete".
// Times in ms from the start (once the sounds are made, at most kWait after the title first shows); any button skips it.
namespace intro {
constexpr uint32_t kWait = 2500;                       // longest wait for the sound effects to be made
constexpr uint32_t kFirst = 700, kStep = 210;          // the Lazaxian letters, one by one from the left
constexpr uint32_t kFade = 280;                        // each letter's fade in
constexpr uint32_t kMorphLag = 1500, kMorph = 900;     // each phases into its English letter this long after it came
constexpr uint32_t kRevealSound = 3450;                // TitleReveal's length (synth.cpp)
// (0.60.0, owner 2026-11-17 14:59: "have it blend to the start of the intro song" - the title track starts from its beginning,
// rising as the reveal's swell dies away: the swell peaks 1.1 s in and has decayed to a third by 2 s)
constexpr uint32_t kMusicBlend = 1900;                 // the music starts this long after the reveal
constexpr uint32_t kMusicFade = 2300;                  // the title track's fade in
constexpr uint32_t kSkyStart = 2600, kSky = 5400;      // the nebula and the sky fade in
constexpr uint32_t kPanStart = 3400, kPan = 6000;      // the slow pan down to the planet
constexpr uint32_t kMenuStart = 9200, kMenu = 1300;    // the rest of the title and the menu fade in
const char* const kName = "FALLEN IMPERIUM";
constexpr int kLetters = 15;
constexpr uint32_t morphEnd() { return kFirst + uint32_t(kLetters - 1) * kStep + kMorphLag + kMorph; }  // the name in English
constexpr uint32_t revealAt() { return morphEnd() + 60; }
constexpr uint32_t musicAt() { return revealAt() + kMusicBlend; }
constexpr uint32_t endAt() { return kMenuStart + kMenu; }
// Voidfall (owner 12:45: "After the font transformation, the screen pans down to an open battlefield"): the pan starts when the
// name is complete, and the menu comes when it is over
constexpr uint32_t kVoidPan = 4200;
constexpr uint32_t voidPanStart() { return morphEnd() + 260; }
constexpr uint32_t voidMenuStart() { return voidPanStart() + kVoidPan - 300; }
constexpr uint32_t voidEndAt() { return voidMenuStart() + kMenu; }
float span(uint32_t t, uint32_t from, uint32_t len) { return t <= from ? 0.f : t >= from + len ? 1.f : float(t - from) / float(len); }
}  // namespace intro

// The Simplistic title's planet rising into place during the pan (the cached background has it fixed): the space background
// without it, darkened while the sky fades in, and its circles drawn lower.
void simplisticIntro(Canvas& c, float pan, float sky) {
    drawSpaceBackground(c, false);
    {
        const int ox = c.viewX(), vw = c.width();
        const Rect clip = c.clip();
        c.setView(0, c.fullWidth());
        if (sky < 1.f) c.fillRect(0, 0, c.width(), c.height(), rgb(0, 0, 0), int((1.f - sky) * 255.f));
        const float e = pan * pan * (3.f - 2.f * pan);
        const float dx = float(c.width() - theme::kScreenW), lift = (1.f - e) * 440.f;
        if (lift < 300.f + 20.f) {
            c.fillCircle(560 + dx, 600 + lift, 300, rgb(14, 22, 44));
            c.fillCircle(585 + dx, 625 + lift, 290, rgb(10, 15, 30));
            c.ring(560 + dx, 600 + lift, 300, 2.5f, rgb(70, 120, 200), 150);
        }
        c.setView(ox, vw);
        c.setClip(clip);
    }
}

class TitleScene : public Scene {
public:
    // the PC interface's menu: a click on the empty sky does nothing (it still skips the opening and closes the Credits)
    bool bareClickIsA(float, float) const override { return !look::pc() || introState_ == 1 || credits_ || tutMenu_ >= 0 || tutAsk_; }
    void update(App& app, const Input& in, uint32_t now) override {
        if (!creditsTest_) {  // screen tests: open the Credits straight away
            creditsTest_ = true;
            if (std::getenv("TI4_SHOW_CREDITS")) credits_ = true;
        }
        // 0.30.0 (owner): the title has its own track (back from a game, the game's music hands over)
        if (audio::musicTrack() != audio::kTrackTitle && audio::musicTrack() != -1) audio::musicTo(audio::kTrackTitle, 1200, 2000);
        if (!tilesetRead_) {  // the tileset chosen last time (0.26.0)
            tilesetRead_ = true;
            // 0.32.0: 2 = Voidfall; 0.57.2 (owner): Retrowave is the default; 0.91.65 (owner): Classic is
            retro::setTileset(savedTileset(app));
            gunits::setFactionUnits(app.settings().getInt("ground_units", 1) != 0);  // 0.44.0
            motion::setReduced(app.settings().getInt("motion", 0) != 0);           // 0.91.8
            items_.clear();
        }
        decideIntro(app, now);
        if (introState_ == 1) {
            introTick(now);
            bool skip = in.mouse().click || in.mouse().rightClick;
            for (int b = 0; b <= int(Btn::Menu); ++b) skip = skip || in.pressed(Btn(b));
            if (skip) {  // any button: straight to the menu (and the music - from its beginning, as after the whole opening)
                introState_ = 0;
                audio::releaseMusic(1500, true);
            }
            return;
        }
        buildItems();
        if ((tutMenu_ >= 0 || tutAsk_) && tutorialUpdate(app, in)) return;  // (0.91.45: the Tutorial's window has the buttons)
        const int n = int(items_.size());
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        if (sel_ >= n) sel_ = 0;
        // Credits (0.28.0, owner): the black hole in the top-left corner, for the mouse only
        const Mouse& m = in.mouse();
        const float mx = m.x - float(theme::legacyX());  // (widescreen: the title screen is drawn centred)
        creditsHover_ = m.active && mx >= 8.f && mx < 104.f && m.y >= 4.f && m.y < 104.f;
        // (0.91.45) the Tutorial star, its mirror in the top-right corner: the mouse, or Y (the Miyoo has no mouse)
        tutHover_ = m.active && mx >= 536.f && mx < 632.f && m.y >= 4.f && m.y < 104.f && !credits_ && tutMenu_ < 0;
        tutOpened_ = app.settings().getInt(tutorial::kOpenedKey, 0) != 0;
        // (0.91.49) the Rules, under the black hole: the mouse, or X
        rulesHover_ = m.active && mx >= 8.f && mx < 104.f && m.y >= 326.f && m.y < 428.f && !credits_ && tutMenu_ < 0 && !tutAsk_;
        if (holo::on()) {  // (the plates at the right: whole-screen units)
            auto over = [&](const Rect& b) { return m.active && b.w > 0 && m.x >= float(b.x) && m.x < float(b.x + b.w) && m.y >= float(b.y) && m.y < float(b.y + b.h); };
            const bool free = !credits_ && tutMenu_ < 0 && !tutAsk_;
            tutHover_ = free && over(deckTile_[0]);
            rulesHover_ = free && over(deckTile_[1]);
            creditsHover_ = free && over(deckTile_[2]);
            if (tilesetWanted_ >= 0) {
                if (retro::tilesetAvailable(tilesetWanted_) && tilesetWanted_ != retro::tileset()) {
                    retro::setTileset(tilesetWanted_);
                    app.settings().setInt("tileset", retro::tileset());
                    app.settings().save();
                    items_.clear();
                    const int keep = sel_;
                    buildItems();
                    sel_ = keep;
                    audio::play(audio::Sfx::Toggle);
                }
                tilesetWanted_ = -1;
            }
        }
        if (credits_) {
            if (in.pressed(Btn::A) || in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.pressed(Btn::Start)) credits_ = false;
            return;
        }
        if (tutorialUpdate(app, in)) return;
        if (in.pressed(Btn::X) || rulesClick_) {  // (0.91.49) the Rules Reference
            rulesClick_ = false;
            audio::play(audio::Sfx::Confirm);
            error_.clear();
            app.push(rulesref::makeRulesScene());
            return;
        }
        if (in.pressed(Btn::Menu)) app.quit();
        // Tilesets (0.26.0, owner): Simplistic (the drawn shapes), Retrowave (animated pixel art) and
        // Voidfall (0.32.0: high definition, animated); left / right go round them, missing art is skipped.
        // 0.57.2 (owner): in the order Retrowave, Voidfall, Simplistic
        // 0.91.65 (owner 2026-12-23: "Remove the simplistic tileset and replace it with the Classic tileset ... have the classic
        // tileset be the main one, followed by retrowave, then voidfall, then artifical, then cosmic hatred"). (The game still
        // draws the Simplistic shapes when no tileset's art can be found.)
        if (ids_[sel_] == "tileset" && (in.pressed(Btn::Left) || in.pressed(Btn::Right) || in.pressed(Btn::A))) {
            error_.clear();
            const int dir = in.pressed(Btn::Left) ? -1 : 1;
            int pos = 0;
            for (int k = 0; k < kCycle; ++k)
                if (kTilesetOrder[k] == retro::tileset()) pos = k;
            int t = retro::tileset();
            for (int k = 0; k < kCycle; ++k) {
                pos = (pos + dir + kCycle) % kCycle;
                t = kTilesetOrder[pos];
                if (retro::tilesetAvailable(t)) break;
                error_ = t == retro::kRetrowave ? "The Retrowave art (retro.dat) is missing - copy it next to the game."
                         : t == retro::kHatred  ? "The Cosmic Hatred art (hatred-*.dat) is missing - copy it next to the game."
                         : t == retro::kArtificial ? "The Artificial art (artificial-*.dat) is missing - copy it next to the game."
                         : t == retro::kClassic ? "The Classic art (classic-*.dat) is missing - copy it next to the game."
                                                : "The Voidfall art (voidfall-*.dat) is missing - copy it next to the game.";
            }
            if (retro::tilesetAvailable(t)) error_.clear();
            retro::setTileset(t);
            app.settings().setInt("tileset", retro::tileset());
            app.settings().save();
            items_[size_t(sel_)].label = tilesetLabel();
            return;
        }
        if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
            const std::string& id = ids_[sel_];
            error_.clear();
            if (id == "continue") {
                std::unique_ptr<GameSession> s(new GameSession());
                std::string err;
                if (s->loadSaved(&err)) app.push(makeGameScene(std::move(s)));
                else error_ = "Couldn't load the saved game: " + err;
            } else if (id == "load") {
                app.push(makeSavesScene());
            } else if (id == "new") {
                app.push(makeNewGameScene());
            } else if (id == "online") {
                app.push(makeOnlineScene());
            } else if (id == "tournament") {
                app.push(makeTournamentScene());
            } else if (id == "campaigns") {
                app.push(makeCampaignScene());
            } else if (id == "modules") {
                app.push(makeModulesScene());
            } else if (id == "options") {
                app.push(makeOptionsScene());
            } else if (id == "tests") {
                app.push(makeTestsMenuScene());
            } else if (id == "quit") {
                app.quit();
            }
        }
    }

    bool animating() const override { return true; }

    void draw(App& app, Canvas& c, uint32_t now) override {
        buildItems();
        decideIntro(app, now);
        // 0.59.70: during the opening the sky, the pan and the menu follow its clock (t: ms into it; -1 waiting for the sounds)
        const bool opening = introState_ == 1;
        const int t = opening ? introClock(now) : 0;
        const bool vt = voidTitle();
        const uint32_t panStart = vt ? intro::voidPanStart() : intro::kPanStart, panLen = vt ? intro::kVoidPan : intro::kPan;
        const uint32_t menuStart = vt ? intro::voidMenuStart() : intro::kMenuStart;
        const float pan = !opening ? 1.f : t < 0 ? 0.f : intro::span(uint32_t(t), panStart, panLen);
        const float sky = !opening ? 1.f : t < 0 ? 0.f : intro::span(uint32_t(t), intro::kSkyStart, intro::kSky);
        const int fade = !opening ? 255 : t < 0 ? 0 : int(255.f * intro::span(uint32_t(t), menuStart, intro::kMenu));
        if (classicTitle()) titleclassic::draw(c, now, pan, sky);  // (0.91.65) Mecatol Rex at dawn
        else if (retroTitle()) titlebg::draw(c, now, pan, sky);  // (with its own stars)
        else if (vt) titlewar::draw(c, now, pan, sky);
        else if (hatredTitle()) titlehate::draw(c, now, pan, sky);  // (0.88.0) the station, and what comes for it
        else if (synthTitle()) titlesynth::draw(c, now, pan, sky);  // (0.88.0) the owner's race into the sunset
        else {
            if (opening) simplisticIntro(c, pan, sky);
            else drawSpaceBackground(c, true);
            drawMarquee(c, now);
        }
        framed_ = true;
        if (holo::on()) {  // (the PC interface: the Command deck, board MainMenu)
            if (opening) {
                drawName(c, t, 255 - std::min(255, fade * 2));
                if (t > 1500 && fade == 0)
                    drawTextAligned(c, FONT_XS, 0, 456, c.width(), Align::Center, "Press any button to skip", rgb(150, 160, 180),
                                    int(90.f * intro::span(uint32_t(t), 1500, 800)));
            }
            if (fade > 0) drawDeck(c, now, fade);
            return;
        }
        {
            // (0.91.71, the owner: "the rules, credits, and tutorial for all menus clip into the 4:3 ratio, with rules hiding
            // behind the tileset examples") on a wider screen they go to the screen's own corners, outside the 4:3 middle
            const int lm = c.viewX(), rm = std::max(0, c.fullWidth() - c.viewX() - c.width());
            const Rect old = c.clip();
            c.setClip(Rect{-lm, 0, c.fullWidth(), c.height()});
            if (fade > 0) drawBlackHole(c, now, fade, -lm);
            if (fade > 0) drawTutorialStar(c, now, fade, rm);  // (0.91.45)
            if (fade > 0) drawRulesCodex(c, now, fade, -lm);   // (0.91.49)
            c.setClip(old);
        }
        drawName(c, opening ? t : -2);
        drawTextAligned(c, FONT_MD, 0, 88, c.width(), Align::Center, "Fourth Edition \xC2\xB7 Prophecy of Kings", theme::text, fade);
        drawTextAligned(c, FONT_SM, 0, 110, c.width(), Align::Center,
#ifdef _WIN32
                        "Windows version \xE2\x80\x94 " TI4_STAGE, theme::dim, fade);
#elif defined(TI4_SDL2)
                        "Steam Deck / Linux version \xE2\x80\x94 " TI4_STAGE, theme::dim, fade);
#else
                        "Miyoo Mini Plus homebrew \xE2\x80\x94 " TI4_STAGE, theme::dim, fade);
#endif
        int n = int(items_.size());
        // 0.80.0 (owner 2026-11-19: "a row of the earned medals on the title screen, under the menu") - room for it
        const std::vector<std::pair<std::string, uint32_t>> medals = profile::earnedEmblems();
        // (0.91.19: nine rows with Online game - a little closer together, a little higher)
        const int rowH = n > 8 ? (!medals.empty() ? 28 : 30) : !medals.empty() && n > 6 ? 30 : n > 7 ? 33 : n > 5 ? 36 : 40;
        Rect menu{150, n > 8 ? 140 : n > 5 ? 148 : 160, 340, n * rowH};
        if (fade > 0) {
            titlePanel(c, Rect{menu.x - 14, menu.y - 12, menu.w + 28, menu.h + 18}, 12, fade);
            titleMenu(c, menu, items_, sel_, now, &sel_, rowH, fade);
        }
        if (fade >= 255 && !medals.empty()) leagueui::drawEmblemRow(c, menu.y + menu.h + 22, medals, now);
        if (opening && t > 1500 && fade == 0)  // a quiet line: the opening can be skipped
            drawTextAligned(c, FONT_XS, 0, 456, c.width(), Align::Center, "Press any button to skip", rgb(150, 140, 180),
                            int(90.f * intro::span(uint32_t(t), 1500, 800)));
        if (fade < 255) return;
        if (sel_ < int(ids_.size()) && ids_[size_t(sel_)] == "tileset") {
            // a few tiles either side, in the chosen tileset
            static const char* left[] = {"18", "42", "36"}, *right[] = {"39", "43", "26"};
            auto defOf = [](const char* key) {
                for (int i = 0; i < ti::kSystemCount; ++i)
                    if (!std::strcmp(ti::kSystems[i].key, key)) return i;
                return -1;
            };
            // (0.91.71) on a 4:3 screen, where the Rules share the left side, a little smaller and higher - clear of it
            const bool narrow = c.viewX() < 40;
            const float y0 = narrow ? 182.f : 196.f, step = narrow ? 56.f : 62.f, r = narrow ? 30.f : 34.f;
            for (int k = 0; k < 3; ++k) {
                MapView::drawTile(c, defOf(left[k]), 68.f, y0 + step * float(k), r, now);
                MapView::drawTile(c, defOf(right[k]), 572.f, y0 + step * float(k), r, now);
            }
        }
        if (!error_.empty()) {
            int ey = 160 + n * 40 + 4;
            for (const std::string& l : wrapText(FONT_SM, error_, c.width() - 60)) {
                drawTextAligned(c, FONT_SM, 0, ey, c.width(), Align::Center, l, theme::red);
                ey += 16;
            }
        }
        // 0.85.1: the first start of this version brought the profile in from an older copy - said for the first minute, in place
        // of the version lines
        static uint32_t importShownFrom = 0;
        if (!importShownFrom) importShownFrom = now ? now : 1;
        const bool importNote = bugreport::crashFolder().empty() && paths::importedCount() > 0 && now - importShownFrom < 60000;
        if (importNote) {
            std::unique_ptr<TextHalo> halo(artTitle() ? new TextHalo(170) : nullptr);
            const std::string msg = "Your profile, settings and saved game were brought over from " + paths::importedFrom() +
                                    ". They now live in " + paths::shownDir() + " - every new version finds them there.";
            int ey = 446 - 2 * 13;
            for (const std::string& l : wrapText(FONT_XS, msg, c.width() - 80)) {
                drawTextAligned(c, FONT_XS, 0, ey, c.width(), Align::Center, l, theme::gold);
                ey += 13;
            }
        } else {
            std::unique_ptr<TextHalo> halo(artTitle() ? new TextHalo(170) : nullptr);  // (0.59.70: over the planet's clouds)
            drawTextAligned(c, FONT_XS, 0, 423, c.width(), Align::Center,
                            "Version " TI4_VERSION " \xC2\xB7 Unofficial Fan Project of Twilight Imperium", artTitle() ? rgb(150, 140, 180) : theme::faint);
            // 0.81.0 (owner, from Asmodee on the phone 2026-11-21): say the game isn't affiliated with them
            drawTextAligned(c, FONT_XS, 0, 436, c.width(), Align::Center,
                            "Not affiliated with or endorsed by Asmodee or Fantasy Flight Games", artTitle() ? rgb(120, 112, 150) : theme::faint);
        }
        if (!bugreport::crashFolder().empty()) {  // 0.43.3: the last run crashed - a report was made by itself
            const std::string msg = "The game closed unexpectedly last time. A crash report was saved in the folder " +
                                    bugreport::crashFolder() + " (next to the game) - please send it.";
            int ey = 446 - 2 * 13;
            for (const std::string& l : wrapText(FONT_XS, msg, c.width() - 80)) {
                drawTextAligned(c, FONT_XS, 0, ey, c.width(), Align::Center, l, theme::red);
                ey += 13;
            }
        }
        // the track playing, like a watermark (0.28.0, owner)
        if (audio::musicPlaying() && audio::musicTrack() >= 0)
            drawTextAligned(c, FONT_XS, 0, 6, c.width() - 112, Align::Right,  // (0.91.45: left of the Tutorial star)
                            std::string("\xE2\x99\xAA ") + audio::trackTitle(audio::musicTrack()) + " / " +
                                audio::trackAlbum(audio::musicTrack()) + " \xC2\xB7 Michael Keane",
                            rgb(70, 78, 104));  // top right (owner, 0.28.3)
        drawHintBar(c, {{"A", "Open"}, {"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"Y", "Tutorial"}, {"X", "Rules"}, {"MENU", "Quit"}});
        if (credits_) drawCredits(c, now);
        if (tutMenu_ >= 0 || tutAsk_) drawTutorialWindow(c, now);  // (0.91.45)
    }

private:
    // ---- 0.59.70: the opening
    // once per run of the game (not in the automated tests unless TI4_TITLEINTRO=1; TI4_NOINTRO=1 leaves it out)
    void decideIntro(App& app, uint32_t now) {
        if (introState_ >= 0) return;
        if (!tilesetRead_) {  // (the tileset decides the backdrop)
            tilesetRead_ = true;
            retro::setTileset(savedTileset(app));
            gunits::setFactionUnits(app.settings().getInt("ground_units", 1) != 0);
            motion::setReduced(app.settings().getInt("motion", 0) != 0);  // 0.91.8
            items_.clear();
        }
        static bool seen = false;
        const bool want = !seen && !std::getenv("TI4_NOINTRO") && (!app.platform().headless() || std::getenv("TI4_TITLEINTRO"));
        seen = true;
        introState_ = want ? 1 : 0;
        introBegin_ = now;
        if (retroTitle()) titlebg::prepare();  // the planet is made in the background meanwhile
        if (voidTitle()) titlewar::prepare();  // the battle starts (a little ahead)
        if (retroTitle() && app.platform().headless()) titlebg::finish();  // (the automated tests: the same picture every run)
        if (!want) audio::releaseMusic(1500);   // (nothing to wait for)
    }
    // ms into the opening; -1 while it waits for the sound effects to be made (at most intro::kWait)
    int introClock(uint32_t now) {
        if (!introT0_) {
            // (the clock starts once a first frame is up: on the Miyoo the Voidfall battlefield takes a moment to paint)
            if (!framed_ || (!audio::soundsReady() && now - introBegin_ < intro::kWait)) return -1;
            introT0_ = now ? now : 1u;
        }
        return int(now - introT0_);
    }
    // its sounds, each once when its moment comes; then the music; then the end
    void introTick(uint32_t now) {
        using namespace intro;
        const int t = introClock(now);
        if (t < 0) return;
        const uint32_t ut = uint32_t(t);
        auto panOf = [](int i) { return -0.7f + 1.4f * float(i) / float(kLetters - 1); };  // left to right across the speakers
        while (glyphs_ < kLetters && ut >= kFirst + uint32_t(glyphs_) * kStep) {
            if (kName[glyphs_] != ' ') audio::play(audio::Sfx::TitleGlyph, 0.85f, panOf(glyphs_));
            ++glyphs_;
        }
        // (owner 12:13: "have no sound for the font change" - the phase shift is silent; Sfx::TitleDecode is no longer played)
        if (!revealed_ && ut >= revealAt()) {
            audio::play(audio::Sfx::TitleReveal, 1.f);
            revealed_ = true;
        }
        if (ut >= musicAt()) audio::releaseMusic(int(kMusicFade), true);  // (only the first call starts it; from the song's start)
        if (ut >= (voidTitle() ? voidEndAt() : endAt())) introState_ = 0;
    }
    // the middle of a letter's drawing, down from the top of its line
    static int glyphMid(const FontData& f, uint32_t cp) {
        for (int i = 0; i < f.count; ++i)
            if (f.glyphs[i].cp == cp) return f.ascent + f.glyphs[i].yo + f.glyphs[i].h / 2;
        return f.ascent / 2;
    }
    // The name: Lazaxian letters coming one by one from the left, each phasing into its English letter a moment later; when the last has turned, the name flares and its underline grows (t = ms into the opening, -2 = done).
public:  // (0.89.90: the trailer draws the opening name too - drawTitleOpeningName)
    static void drawName(Canvas& c, int t, int nameA = 255) {
        using namespace intro;
        const std::string name = kName;
        const int y = 34, x0 = (c.width() - textWidth(FONT_XL, name)) / 2;
        const bool neon = artTitle();
        const uint32_t glowC = classicTitle() ? rgb(90, 170, 255) : hatredTitle() ? rgb(255, 40, 30) : voidTitle() ? rgb(255, 110, 50) : synthTitle() ? rgb(255, 120, 90) : rgb(255, 60, 200);
        auto english = [&](int x, const std::string& s, uint32_t col, int a) {
            a = a * nameA / 255;
            if (neon)  // a neon glow round the gold (magenta; embers in Voidfall)
                for (int k = 0; k < 4; ++k) drawText(c, FONT_XL, x + (k == 0 ? -1 : k == 1 ? 1 : 0), y + (k == 2 ? -1 : k == 3 ? 1 : 0), s, glowC, 55 * a / 255);
            drawText(c, FONT_XL, x, y, s, col, a);
        };
        // the underline and the emblems either side (they come with the flare)
        const float deco = t == -2 ? 1.f : t < 0 ? 0.f : span(uint32_t(t), revealAt(), 700);
        if (deco > 0.f && nameA >= 255) {
            const int half = int(150.f * deco);
            c.fillRect(320 - half, 80, 2 * half, 1, neon ? (classicTitle() ? rgb(236, 190, 92) : hatredTitle() ? rgb(255, 60, 40) : voidTitle() ? rgb(255, 140, 70) : synthTitle() ? rgb(255, 160, 110) : rgb(255, 90, 210)) : theme::goldDim);
            icons::draw(c, "pok", 140, 70, 22, int(255.f * deco), theme::gold);
            icons::draw(c, "pok", 478, 70, 22, int(255.f * deco), theme::gold);
        }
        if (t == -2) {
            english(x0, name, theme::gold, 255);
            return;
        }
        if (t < 0) return;
        const uint32_t ut = uint32_t(t);
        const float flare = ut >= revealAt() ? 1.f - span(ut, revealAt(), 900) : 0.f;
        const uint32_t gold = mix(theme::gold, rgb(255, 244, 214), int(flare * 255.f));
        const int top = y + 2, bot = y + FONT_XL.lineHeight;
        const int capMid = glyphMid(FONT_XL, 'E');
        const Rect clip = c.clip();
        for (int i = 0; i < kLetters; ++i) {
            if (name[size_t(i)] == ' ') continue;
            const uint32_t at = kFirst + uint32_t(i) * kStep;
            if (ut < at) break;
            const std::string ch = name.substr(size_t(i), 1);
            const int lx = x0 + textWidth(FONT_XL, name.substr(0, size_t(i))), lw = textWidth(FONT_XL, ch);
            // (centred on the English capital: the Lazaxian letters are shorter and sit lower on their line)
            const int zw = textWidth(FONT_LAZXL, ch), zx = lx + lw / 2 - zw / 2, zy = y + capMid - glyphMid(FONT_LAZXL, uint32_t(name[size_t(i)]));
            const float come = span(ut, at, kFade), m = span(ut, at + kMorphLag, kMorph);  // m: 0 Lazaxian .. 1 English
            // The phase shift (owner 12:12: "a phase transformation of the letters from Lazaxian to English"): the Lazaxian
            // letter goes out of phase - its rows slide apart in a rippling wave, its colours split and it fades - while the
            // English letter comes into phase the other way, from a faint ripple into the still gold letter.
            const float out = std::min(1.f, m / 0.65f), in = std::max(0.f, (m - 0.35f) / 0.65f);
            const float wave = float(ut % 1000000u) * 0.016f + float(i) * 1.7f;
            auto phased = [&](bool lazaxian, int gx, int gy, uint32_t col, int a, float amp) {
                if (a <= 0) return;
                const FontData& f = lazaxian ? FONT_LAZXL : FONT_XL;
                if (amp < 0.4f) {  // in phase: the whole letter, with its glow
                    if (lazaxian) {
                        for (int k = 0; k < 4; ++k)
                            drawText(c, f, gx + (k == 0 ? -1 : k == 1 ? 1 : 0), gy + (k == 2 ? -1 : k == 3 ? 1 : 0), ch, rgb(60, 190, 255), 70 * a / 255);
                        drawText(c, f, gx, gy, ch, col, a);
                    } else {
                        english(gx, ch, col, a);
                    }
                    return;
                }
                const int split = std::max(1, int(amp * 0.45f + 0.5f)), w = (lazaxian ? zw : lw) + 40;
                for (int by = top; by < bot; by += 2) {  // two units a slice
                    const int ox = int(std::lround(amp * std::sin(wave + float(by - top) * 0.5f)));
                    c.setClip(Rect{gx - 20, by, w, 2});
                    drawText(c, f, gx + ox - split, gy, ch, rgb(255, 60, 200), a * 2 / 5);  // the colours drifting apart
                    drawText(c, f, gx + ox + split, gy, ch, rgb(60, 220, 255), a * 2 / 5);
                    drawText(c, f, gx + ox, gy, ch, col, a);
                }
                c.setClip(clip);
            };
            if (out < 1.f) {  // the Lazaxian letter: pale cyan with a glow, a white flash as it comes; then out of phase
                const int a = int(255.f * come * (1.f - out) * (1.f - out * 0.4f));
                phased(true, zx, zy, mix(rgb(176, 242, 255), rgb(255, 255, 255), int(out * 140.f)), a, 7.f * out * std::sqrt(out));
                if (ut - at < 240) drawText(c, FONT_LAZXL, zx, zy, ch, rgb(255, 255, 255), int(220.f * (1.f - float(ut - at) / 240.f)));
            }
            if (in > 0.f) {  // the English letter coming into phase, cyan warming to gold
                const float still = 1.f - in;
                phased(false, lx, y, mix(rgb(200, 245, 255), gold, int(255.f * in * in)), int(255.f * std::min(1.f, in * 1.3f)), 7.f * still * still);
            }
        }
    }

private:
    void buildItems() {
        // check for a saved game now and then, not every frame
        if (!items_.empty() && ++checkTimer_ % 90 != 0) return;
        bool save = GameSession::saveExists();
        const bool named = holo::on() && saves::any();  // (0.92) the list of saved games
        std::string cont = "Your casual game, where you left off";
        saves::Info live;
        if (save && holo::on() && saves::read(GameSession::savePath(), live) && live.round > 0 && live.you() && !live.you()->faction.empty())
            cont = std::string(ti::factionShortName(ti::findFaction(live.you()->faction.c_str()))) + ", round " + std::to_string(live.round) + " \xC2\xB7 " +
                   std::to_string(live.you()->vp) + " of " + std::to_string(live.goal) + " points";
        if (save == hadSave_ && named == hadNamed_ && cont == contText_ && !items_.empty()) return;
        contText_ = cont;
        const std::string was = sel_ >= 0 && sel_ < int(ids_.size()) ? ids_[size_t(sel_)] : std::string();
        const bool sameSave = save == hadSave_;
        hadSave_ = save;
        hadNamed_ = named;
        items_.clear();
        ids_.clear();
        if (save) {
            items_.push_back({"Continue game", cont});  // (0.89.91: leagues and Twilight's Fall keep their own)
            ids_.push_back("continue");
        }
        if (named) {
            items_.push_back({"Load game", "Your saved games, by name"});
            ids_.push_back("load");
        }
        // 0.80.0 (the owner's League Designer page: "Campaign", "Tournament", "Casual Game"); Device tests moved into Options
        items_.push_back({"Campaigns", "Eve of the Fall, Fated Expedition, Trade Wars \xC2\xB7 coming soon"});
        ids_.push_back("campaigns");
        items_.push_back({"Career", "Leagues against rival commanders who remember you"});
        ids_.push_back("tournament");
        items_.push_back({"Casual game", "3 to 8 players against the computer"});
        ids_.push_back("new");
#if !defined(__arm__)
        // (0.91.19) online play with friends on their own computers (not on the Miyoo)
        items_.push_back({"Online game", "Play with friends on their own computers \xC2\xB7 experimental"});
        ids_.push_back("online");
#endif
        items_.push_back({"Modules", "Expansions and add-ons in your next game"});
        ids_.push_back("modules");
        items_.push_back({tilesetLabel(), "\xE2\x97\x80 \xE2\x96\xB6 The look of the map and this screen"});
        ids_.push_back("tileset");
#if defined(_WIN32) || defined(TI4_SDL2)
        items_.push_back({"Options", "Music, sounds, controls and screen"});
#else
        items_.push_back({"Options", "Music and sound volume"});
#endif
        ids_.push_back("options");
#if defined(_WIN32) || defined(TI4_SDL2)
        items_.push_back({"Quit", "Close the game"});
#else
        items_.push_back({"Quit", "Back to OnionOS"});
#endif
        ids_.push_back("quit");
        // (0.80.0) the cursor starts on Continue game when there is one, else on Casual game (Campaigns, first in the list,
        // is still "coming soon")
        sel_ = int(std::find(ids_.begin(), ids_.end(), save ? "continue" : "new") - ids_.begin());
        if (sameSave && !was.empty()) {  // (only the list of saved games came or went: the cursor stays where it was)
            const int at = int(std::find(ids_.begin(), ids_.end(), was) - ids_.begin());
            if (at < int(ids_.size())) sel_ = at;
        }
    }

    static std::string tilesetLabel() { return std::string("Tilesets: ") + retro::tilesetName(retro::tileset()); }
    // (0.91.65) the tilesets the menu goes round, and the one chosen last time: Classic unless another was chosen (a saved
    // Simplistic - no longer on the list - becomes Classic too)
    static constexpr int kCycle = 5;
    static constexpr int kTilesetOrder[kCycle] = {retro::kClassic, retro::kRetrowave, retro::kVoidfall, retro::kArtificial, retro::kHatred};
    static int savedTileset(App& app) {
        const int t = app.settings().getInt("tileset", retro::kClassic);
        return t == retro::kSimplistic ? retro::kClassic : t;
    }

    // A rolling marquee of stars (0.28.0, owner): three layers drifting left at their own speeds.
    // 0.58.4 (owner: "cut off where the aspect ratio for the miyoo mini was"): on a widescreen PC the title is laid
    // out in the middle 640 units, so the stars are drawn on the whole canvas (view reset, as many per unit of width).
    static void drawMarquee(Canvas& c, uint32_t now) {
        static const int kSpeed[3] = {6, 13, 26};  // units per second
        const int ox = c.viewX(), vw = c.width();
        const Rect clip = c.clip();
        c.setView(0, c.fullWidth());
        const int W = c.width();
        const int n = 46 * W / 640;
        for (int layer = 0; layer < 3; ++layer)
            for (int i = 0; i < n; ++i) {
                uint32_t h = uint32_t(i * 2654435761u) ^ uint32_t(layer * 40503u + 977u);
                h ^= h >> 15;
                h *= 2246822519u;
                h ^= h >> 13;
                const int y = int(h % 452u);
                const int x0 = int((h >> 9) % uint32_t(W));
                const int x = ((x0 - int((uint64_t(now) * uint64_t(kSpeed[layer]) / 1000u) % uint64_t(W))) % W + W) % W;
                const int a = 70 + layer * 60 + int((h >> 20) % 40u);
                const uint32_t col = (h >> 3) % 7 == 0 ? rgb(170, 200, 255) : (h >> 3) % 11 == 0 ? rgb(255, 210, 170) : rgb(230, 234, 245);
                if (layer == 2) c.fillRect(x, y, 2, 2, col, a);
                else c.fillRect(x, y, 1, 1, col, a);
            }
        c.setView(ox, vw);
        c.setClip(clip);
    }
    // ---- (0.91.45, owner 2026-12-19, the "3-Player Tutorial" doc) the Tutorial
    void drawTutorialStar(Canvas& c, uint32_t now, int fade, int dx = 0) const {
        const float cx = 584.f + float(dx), cy = 50.f;  // (the black hole's mirror: 640 - 56; dx: a wider screen's right margin)
        tutstar::draw(c, cx, cy, now, tutHover_, !tutOpened_, fade);
        const float glow = tutOpened_ ? 0.f : 0.5f + 0.5f * std::sin(float(now % 2400U) / 2400.f * 6.2831853f);
        const uint32_t col = tutHover_ ? rgb(140, 230, 255)
                                       : rgb(120 + int(40.f * glow), 110 + int(110.f * glow), 150 + int(90.f * glow));
        drawTextAligned(c, FONT_SMB, int(cx) - 40, int(cy) + 30, 80, Align::Center, "Tutorial", col, fade);
        if (fade >= 255 && tutMenu_ < 0 && !tutAsk_)
            hits::addAction(Rect{536 + dx, 4, 96, 100}, [this]() { tutClick_ = true; }, hits::Light::None);  // (its own glow)
    }
    // ---- (0.91.49, owner 2026-12-20: version A of the draft) the Rules: the holo-codex in the bottom-left corner
    void drawRulesCodex(Canvas& c, uint32_t now, int fade, int dx = 0) const {
        const float cx = 56.f + float(dx), cy = 380.f;  // (under the black hole, opposite the star's corner; dx: the left margin)
        rulescodex::draw(c, cx, cy, now, rulesHover_, fade);
        drawTextAligned(c, FONT_SMB, int(cx) - 40, int(cy) + 28, 80, Align::Center, "Rules",
                        rulesHover_ ? rgb(250, 215, 120) : rgb(120, 110, 150), fade);
        if (fade >= 255 && tutMenu_ < 0 && !tutAsk_)
            hits::addAction(Rect{8 + dx, 326, 96, 102}, [this]() { rulesClick_ = true; }, hits::Light::None);  // (its own glow)
    }
    // the star's buttons and windows; true when they took this frame's input
    bool tutorialUpdate(App& app, const Input& in) {
        if (!tutAskDecided_ && introState_ == 0) {  // a first start: no game played, nothing saved - ask once
            tutAskDecided_ = true;
            const bool asked = app.settings().getInt("tutorial_asked", 0) != 0;
            const bool fresh = app.settings().getInt("players", -1) < 0 && !GameSession::saveExists() && !tutorial::saved();
            const bool tests = app.platform().headless() && !std::getenv("TI4_TUTASK");
            tutAsk_ = !asked && fresh && !tests;
            if (!asked && !tests) {
                app.settings().setInt("tutorial_asked", 1);
                app.settings().save();
            }
        }
        if (tutAsk_) {
            if (in.pressed(Btn::A) || in.pressed(Btn::Start) || in.pressed(Btn::Y)) {
                tutAsk_ = false;
                openTutorial(app);
            } else if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
                tutAsk_ = false;
                audio::play(audio::Sfx::Back);
            }
            return true;
        }
        if (tutMenu_ >= 0) {
            if (in.pressed(Btn::Up) || in.pressed(Btn::Down)) tutMenu_ = 1 - tutMenu_;
            if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
                const int pick = tutMenu_;
                tutMenu_ = -1;
                audio::play(audio::Sfx::Confirm);
                if (pick == 0) continueTutorial(app);
                else startTutorial(app);
            } else if (in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.pressed(Btn::Y)) {
                tutMenu_ = -1;
                audio::play(audio::Sfx::Back);
            }
            return true;
        }
        if (in.pressed(Btn::Y) || tutClick_) {
            tutClick_ = false;
            openTutorial(app);
            return true;
        }
        return false;
    }
    void openTutorial(App& app) {
        audio::play(audio::Sfx::Confirm);
        error_.clear();
        if (!tutOpened_) {
            app.settings().setInt(tutorial::kOpenedKey, 1);
            app.settings().save();
            tutOpened_ = true;
        }
        if (tutorial::saved()) {  // its own slot: continue it, or start again
            tutMenu_ = 0;
            return;
        }
        startTutorial(app);
    }
    void startTutorial(App& app) {
        app.settings().setInt(tutorial::kSeenKey, 0);  // a new tutorial game: every lesson again
        app.settings().setInt(tutorial::kOffKey, 0);
        app.settings().setInt("tutorial_guided", 0);    // (0.91.47) every guided step, and the hand-over, again
        app.settings().setInt("tutorial_handover", 0);
        app.settings().save();
        std::unique_ptr<GameSession> s(new GameSession());
        s->setSavePath(tutorial::savePath());
        if (!s->startNew(tutorial::setup())) {
            LOG("tutorial: the engine failed to start: %s", s->engine().crashMessage().c_str());
            error_ = "The tutorial could not start: " + s->engine().crashMessage();
            return;
        }
        LOG("tutorial: a new tutorial game");
        app.push(makeGameScene(std::move(s)));
    }
    void continueTutorial(App& app) {
        std::unique_ptr<GameSession> s(new GameSession());
        s->setSavePath(tutorial::savePath());
        std::string err;
        if (s->loadSaved(&err)) app.push(makeGameScene(std::move(s)));
        else error_ = "Couldn't load the tutorial game: " + err;
    }
    // the window over the title: Continue / Start again, or the first start's question
    void drawTutorialWindow(Canvas& c, uint32_t now) {
        c.fillRect(0, 0, 640, 480, rgb(4, 6, 14), 150);
        c.fillRect(0, c.height() - 28, c.width(), 28, rgb(5, 8, 16), 255);  // (the title's own hints don't show through this window's)
        const Rect r{150, 150, 340, tutAsk_ ? 150 : 158};
        drawPanel(c, r, theme::panel, theme::cyan, 10, 252);
        hits::addBlock(r);
        if (tutAsk_) {
            drawTextAligned(c, FONT_LG, r.x, r.y + 14, r.w, Align::Center, "New to Twilight Imperium?", theme::cyan);
            int yy = r.y + 46;
            for (const std::string& l : wrapText(FONT_SM, "Try the Tutorial: a real 3-player game that teaches you as you play. The lessons take "
                                                          "about 45 to 60 minutes.", r.w - 40)) {
                drawTextAligned(c, FONT_SM, r.x, yy, r.w, Align::Center, l, theme::text);
                yy += FONT_SM.lineHeight;
            }
            drawTextAligned(c, FONT_XS, r.x, yy + 6, r.w, Align::Center, keyText("Start it any time: click the star at the top right, or press Y."),
                            theme::dim);
            drawHintBar(c, {{"A", "Start the tutorial"}, {"B", "Not now"}});
            return;
        }
        drawTextAligned(c, FONT_LG, r.x, r.y + 14, r.w, Align::Center, "Tutorial", theme::cyan);
        static const char* const kRows[2][2] = {{"Continue the tutorial", "Your tutorial game, where you left it"},
                                                {"Start again", "A new tutorial game, with every lesson"}};
        for (int k = 0; k < 2; ++k) {
            const Rect row{r.x + 20, r.y + 48 + k * 50, r.w - 40, 44};
            const bool sel = k == tutMenu_;
            c.fillRoundRect(row.x, row.y, row.w, row.h, 6, sel ? theme::panelHi : rgb(20, 26, 46), 255);
            if (sel) c.frameRoundRect(row.x, row.y, row.w, row.h, 6, theme::cyan, 1, 220);
            drawText(c, FONT_MDB, row.x + 12, row.y + 5, kRows[k][0], sel ? theme::text : theme::dim);
            drawText(c, FONT_XS, row.x + 12, row.y + 26, kRows[k][1], theme::faint);
            hits::add(row, [this, k]() { tutMenu_ = k; });
        }
        (void)now;
        drawHintBar(c, {{"A", "Choose"}, {"B", "Back"}});
    }

    // ---- (the PC interface revamp, board "Main menu - Command deck with Imperial holograms", owner 2026-12-24) the metal deck round
    // the backdrop, the menu a hologram at the left, the Tutorial star, the rules codex and the Credits' black hole in a row at the
    // right, the tilesets along the bottom. in: 0..255 while the opening ends (the deck slides in)
    void drawDeck(Canvas& c, uint32_t now, int in) {
        const int ox = c.viewX(), vw = c.width();
        const Rect oldClip = c.clip();
        c.setView(0, c.fullWidth());
        c.resetClip();
        const int oldHits = hits::origin();
        hits::origin() = 0;
        const int W = c.width();
        const float e = float(in) / 255.f, ease = 1.f - (1.f - e) * (1.f - e);
        const int up = int((1.f - ease) * 80.f);
        // the frame (it closes in from the edges)
        holo::deck(c, 34 - up / 2, 74 - up, std::max(2, 12 - up / 6));
        if (in >= 255) {
            const uint32_t m = holo::palette().metal, white = rgb(255, 255, 255);
            c.fillRect(0, 410, W, 17, mix(m, white, 22));
            c.fillRect(0, 418, W, 9, mix(m, rgb(8, 11, 16), 70));
            c.hline(0, W - 1, 410, mix(m, white, 60));
            c.hline(0, W - 1, 427, mix(m, white, 40));
            // the top bar: the name in its colours, where you are, the track playing
            brand(c, 34, 6);
            const char* crumb = "Main command";
            drawCaps(c, FONT_CAPB, W >= 760 ? (W - capsWidth(FONT_CAPB, crumb, 3.f)) / 2 : W - 34 - capsWidth(FONT_CAPB, crumb, 3.f), 9, crumb, holo::tintText(), 3.f);
            const bool roomy = W >= 760;
            const std::string track = !roomy ? std::string() : audio::musicPlaying() && audio::musicTrack() >= 0
                                          ? std::string("\xE2\x99\xAA ") + audio::trackTitle(audio::musicTrack()) + " \xC2\xB7 Michael Keane" : std::string();
            if (!roomy) {
            } else if (track.empty()) {
                // (the short one where the long one would run into "Main command": the Deck's width)
                const char* meta = "Unofficial TI4 fan game \xC2\xB7 Beta " TI4_VERSION TI4_UI_PREVIEW;
                if (W - 34 - capsWidth(FONT_CAP, meta, 1.2f) < (W + capsWidth(FONT_CAPB, crumb, 3.f)) / 2 + 12) meta = "Beta " TI4_VERSION TI4_UI_PREVIEW;
                drawCaps(c, FONT_CAP, W - 34 - capsWidth(FONT_CAP, meta, 1.2f), 10, meta, theme::dim, 1.2f);
            } else {
                drawTextAligned(c, FONT_XS, W / 2, 10, W / 2 - 34, Align::Right, fitText(FONT_XS, track, W / 2 - 130), theme::dim);
            }
        }
        // the menu
        const int n = int(items_.size()), rowH = n > 9 ? 27 : n > 8 ? 29 : n > 7 ? 32 : 34;
        const Rect r{34, std::max(48, 226 - (n * rowH + 74) / 2), 258, n * rowH + 74};
        {  // its light, up from the console
            const float x0 = float(r.x + 30), x1 = float(r.x + r.w - 30), y0 = float(r.y + r.h), y1 = 412.f;
            for (int k = 0; k < 6; ++k) {
                const float a = float(k) / 6.f, b = float(k + 1) / 6.f, in0 = a * 46.f, in1 = b * 46.f;
                const float xs[4] = {x0 - 24 + in0, x1 + 24 - in0, x1 + 24 - in1, x0 - 24 + in1};
                const float ya = y0 + (y1 - y0) * a, yb = y0 + (y1 - y0) * b;
                const float ys[4] = {ya, ya, yb, yb};
                if (y1 > y0 + 2) c.fillPolygon(xs, ys, 4, holo::tint(), (14 + 12 * k) * in / 255);
            }
            c.fillRect(int(x0) + 22, 412, int(x1 - x0) - 44, 3, mix(holo::tint(), rgb(255, 255, 255), 70), in);
        }
        holo::glass(c, r, 2, 0, 214 * in / 255);
        drawCaps(c, FONT_CAP, r.x + 24, r.y + 10, "Imperial command", holo::tintText(), 1.8f, in);
        {
            const float dx = float(r.x + 15), dy = float(r.y + 17);
            c.line(dx - 4, dy, dx, dy - 4, holo::tint(), 1.f, in), c.line(dx, dy - 4, dx + 4, dy, holo::tint(), 1.f, in);
            c.line(dx + 4, dy, dx, dy + 4, holo::tint(), 1.f, in), c.line(dx, dy + 4, dx - 4, dy, holo::tint(), 1.f, in);
        }
        holo::rule(c, r.x + 12, r.x + r.w - 12, r.y + 27, 60 * in / 255);
        for (int i = 0; i < n; ++i) {
            const Rect row{r.x + 10, r.y + 32 + i * rowH, r.w - 20, rowH - 3};
            const bool sel = i == sel_;
            if (in >= 255) hits::add(row, [this, i]() { sel_ = i; });
            if (sel) holo::row(c, row, true, in);
            const bool tiles = ids_[size_t(i)] == "tileset";
            const std::string label = tiles ? std::string("Tileset") : items_[size_t(i)].label;
            const int ty = row.y + (row.h - FONT_MDB.lineHeight) / 2;
            drawCaps(c, FONT_MDB, row.x + 12, ty, label, sel ? rgb(255, 255, 255) : mix(holo::tint(), rgb(255, 255, 255), 175), 1.4f, in);
            if (tiles) {
                const std::string name = retro::tilesetName(retro::tileset());
                const int nw = textWidth(FONT_SM, name), x1 = row.x + row.w - 10;
                drawText(c, FONT_SM, x1 - nw - (sel ? 14 : 0), row.y + (row.h - FONT_SM.lineHeight) / 2, name, holo::tintText(), in);
                if (sel) {
                    drawText(c, FONT_XS, x1 - 9, row.y + (row.h - FONT_XS.lineHeight) / 2, "\xE2\x96\xB6", holo::tint(), in);
                    drawText(c, FONT_XS, x1 - nw - 27, row.y + (row.h - FONT_XS.lineHeight) / 2, "\xE2\x97\x80", holo::tint(), in);
                    if (in >= 255) {
                        hits::addButton(Rect{x1 - 14, row.y, 18, row.h}, Btn::Right);
                        hits::addButton(Rect{x1 - nw - 32, row.y, 18, row.h}, Btn::Left);
                    }
                }
            } else if (sel) {
                drawText(c, FONT_SMB, row.x + row.w - 16, row.y + (row.h - FONT_SMB.lineHeight) / 2, "\xE2\x96\xB6", holo::trim(), in);
            }
        }
        // what the chosen one is, and the keys
        const int fy = r.y + 32 + n * rowH + 2;
        holo::rule(c, r.x + 12, r.x + r.w - 12, fy, 60 * in / 255);
        std::string about = sel_ >= 0 && sel_ < n ? items_[size_t(sel_)].detail : "";
        if (about.compare(0, 8, "\xE2\x97\x80 \xE2\x96\xB6 ") == 0) about = about.substr(8);
        drawText(c, FONT_XS, r.x + 22, fy + 5, fitText(FONT_XS, about, r.w - 36), theme::text, in);
        {
            int x = r.x + 22;
            const int ky = fy + 21;
            if (in >= 255)
                for (const auto& k : {std::pair<const char*, const char*>{"A", "open"}, {"MENU", "quit"}}) {
                    const int kx = x;
                    x += holo::key(c, x, ky, k.first) + 5;
                    x += drawText(c, FONT_XS, x, ky, k.second, theme::dim) + 14;
                    hits::addButton(Rect{kx - 2, ky - 2, x - kx - 8, 18}, k.first[0] == 'A' ? Btn::A : Btn::Menu);
                }
        }
        if (in < 255) {
            c.setView(ox, vw);
            c.setClip(oldClip);
            hits::origin() = oldHits;
            return;
        }
        // the Tutorial, the Rules, the Credits: their own moving pictures
        // (owner 2026-12-24: "moved to the top right of the screen with no bordered background" - the scene is free below them)
        const int tw = std::min(92, (W - 366) / 3), th = 100, tx = W - 28 - 3 * tw, tyy = 40;  // (wide enough for the whole star)
        const bool open = tutMenu_ < 0 && !tutAsk_ && !credits_;
        for (int k = 0; k < 3; ++k) {
            const Rect b{tx + k * tw, tyy, tw, th};
            const bool hot = k == 0 ? tutHover_ : k == 1 ? rulesHover_ : creditsHover_;
            const float cx = float(b.x) + float(b.w) / 2.f, cy = float(b.y) + (k == 1 ? 50.f : 43.f);
            if (k == 0) tutstar::draw(c, cx, cy, now, tutHover_, !tutOpened_, 255);
            else if (k == 1) rulescodex::draw(c, cx, cy, now, rulesHover_, 255);
            else blackHoleAt(c, cx, cy, now, 255);
            c.setClip(Rect{0, 0, W, c.height()});
            static const char* const kName[3] = {"Tutorial", "Rules", "Credits"};
            {
                TextHalo halo;
                const int nw = capsWidth(FONT_CAPB, kName[k], 1.4f), nx = b.x + (b.w - nw) / 2, ny = b.y + b.h - 17;
                drawCaps(c, FONT_CAPB, nx, ny, kName[k], hot ? rgb(255, 255, 255) : mix(holo::tint(), rgb(255, 255, 255), 175), 1.4f);
                if (hot) c.fillRect(nx, ny + 15, nw, 2, holo::trim());
            }
            deckTile_[k] = b;
            if (open) hits::addAction(b, [this, k]() {
                if (k == 0) tutClick_ = true;
                else if (k == 1) rulesClick_ = true;
                else credits_ = true;
            }, hits::Light::None);  // (the icon lights up itself: no box)
        }
        // the medals earned in the Career, low over the planet
        const std::vector<std::pair<std::string, uint32_t>> medals = profile::earnedEmblems();
        if (!medals.empty()) {
            c.setView((r.x + r.w + W - 20) / 2 - 320, 640);
            leagueui::drawEmblemRow(c, 366, medals, now);
            c.setView(0, W);
        }
        // the tilesets along the bottom: a click changes it; a few of its tiles while the row is chosen
        {
            int need = capsWidth(FONT_CAP, "Tileset", 1.6f) + 14;
            for (int k = 0; k < kCycle; ++k) need += textWidth(FONT_XS, retro::tilesetName(kTilesetOrder[k])) + 20 + 6;
            int x = (W - need) / 2;
            const int y = 433;
            x += drawCaps(c, FONT_CAP, x, y + 2, "Tileset", theme::dim, 1.6f) + 14;
            for (int k = 0; k < kCycle; ++k) {
                const int t = kTilesetOrder[k];
                const Rect b{x, y, textWidth(FONT_XS, retro::tilesetName(t)) + 20, 17};
                const bool on = retro::tileset() == t, there = retro::tilesetAvailable(t);
                c.fillRect(b.x, b.y, b.w, b.h, on ? mix(rgb(12, 22, 34), holo::tint(), 72) : rgb(18, 24, 32));
                c.frameRect(b.x, b.y, b.w, b.h, on ? holo::tint() : rgb(51, 64, 79), 1);
                drawTextAligned(c, FONT_XS, b.x, b.y + 1, b.w, Align::Center, retro::tilesetName(t), on ? rgb(255, 255, 255) : there ? rgb(185, 196, 210) : theme::faint);
                if (there && open) hits::addAction(b, [this, t]() { tilesetWanted_ = t; });
                x += b.w + 6;
            }
        }
        if (sel_ < int(ids_.size()) && ids_[size_t(sel_)] == "tileset") {
            static const char* const keys[] = {"18", "42", "36", "39", "43", "26", "41"};
            // (owner 2026-12-27: they covered the Tutorial, the Rules and the Credits - between those and the medals now)
            const float R = 40.f, cx = float(r.x + r.w + W - 20) / 2.f, cy = 249.f;
            static const float kx[7] = {0.f, 1.5f, 1.5f, 0.f, -1.5f, -1.5f, 0.f}, ky[7] = {0.f, -0.866f, 0.866f, 1.732f, 0.866f, -0.866f, -1.732f};
            for (int k = 0; k < 7; ++k)
                for (int i = 0; i < ti::kSystemCount; ++i)
                    if (!std::strcmp(ti::kSystems[i].key, keys[k])) {
                        MapView::drawTile(c, i, cx + kx[k] * R, cy + ky[k] * R, R, now);
                        break;
                    }
        }
        // the words that must be there
        if (W < 700) {  // (4:3: one under the other)
            drawTextAligned(c, FONT_XS, 0, 451, W, Align::Center, "Version " TI4_VERSION TI4_UI_PREVIEW " \xC2\xB7 Unofficial Fan Project of Twilight Imperium", theme::dim);
            drawTextAligned(c, FONT_XS, 0, 464, W, Align::Center, "Not affiliated with or endorsed by Asmodee or Fantasy Flight Games", theme::dim);
        } else {
            drawText(c, FONT_XS, 34, 456, "Version " TI4_VERSION TI4_UI_PREVIEW " \xC2\xB7 Unofficial Fan Project of Twilight Imperium", theme::dim);
            drawTextAligned(c, FONT_XS, 0, 456, W - 34, Align::Right, "Not affiliated with or endorsed by Asmodee or Fantasy Flight Games", theme::dim);
        }
        // messages: an error, the profile brought over, a crash report
        std::string msg = error_;
        uint32_t col = theme::red;
        static uint32_t importShownFrom = 0;
        if (!importShownFrom) importShownFrom = now ? now : 1;
        if (!bugreport::crashFolder().empty())
            msg = "The game closed unexpectedly last time. A crash report was saved in the folder " + bugreport::crashFolder() + " (next to the game) - please send it.";
        else if (msg.empty() && paths::importedCount() > 0 && now - importShownFrom < 60000)
            msg = "Your profile, settings and saved game were brought over from " + paths::importedFrom() + ". They now live in " + paths::shownDir() +
                  " - every new version finds them there.", col = theme::gold;
        if (!msg.empty()) {
            const int mw = std::min(420, W - r.x - r.w - 60);
            const std::vector<std::string> lines = wrapText(FONT_SM, msg, mw - 24);
            const Rect mr{W - 34 - mw, 144, mw, int(lines.size()) * 15 + 16};
            holo::glass(c, mr, 1, col, 244);
            int y = mr.y + 8;
            for (const std::string& l : lines) {
                drawText(c, FONT_SM, mr.x + 12, y, l, col);
                y += 15;
            }
        }
        c.setView(ox, vw);
        c.setClip(oldClip);
        hits::origin() = oldHits;
        if (credits_) drawCredits(c, now);
        if (tutMenu_ >= 0 || tutAsk_) drawTutorialWindow(c, now);
    }
    // FALLEN IMPERIUM, #ee5011 at the top of the letters blending to #fad41f at the bottom (owner: "A smooth")
    static void brand(Canvas& c, int x, int y) {
        const std::string name = "Fallen Imperium";
        const Rect clip = c.clip();
        const int w = capsWidth(FONT_LG, name, 2.6f) + 4;
        const float top = float(y) + 4.f, span = 16.f;
        const int bands = 16;
        for (int k = 0; k < bands; ++k) {
            const int y0 = int(top + span * float(k) / bands), y1 = int(top + span * float(k + 1) / bands);
            const Rect band{x - 2, k == 0 ? y : y0, w, k == 0 ? y1 - y : k == bands - 1 ? 30 - y0 + y : y1 - y0};
            if (band.h <= 0) continue;
            c.setClip(band);
            drawCaps(c, FONT_LG, x, y, name, mix(rgb(238, 80, 17), rgb(250, 212, 31), 255 * k / (bands - 1)), 2.6f);
        }
        c.setClip(clip);
    }
    Rect deckTile_[3] = {};
    mutable int tilesetWanted_ = -1;

    // The Credits black hole (0.28.0): a dark heart, a turning ring of neon dust, a glow when the mouse is on it.
    // (0.59.70: fade < 255 while the opening's menu fades in)
    void drawBlackHole(Canvas& c, uint32_t now, int fade = 255, int dx = 0) const {
        const float cx = 56.f + float(dx), cy = 50.f;  // (dx: a wider screen's left margin)
        blackHoleAt(c, cx, cy, now, fade);
        drawTextAligned(c, FONT_SMB, int(cx) - 40, int(cy) + 30, 80, Align::Center, "Credits",
                        creditsHover_ ? rgb(255, 140, 230) : rgb(120, 110, 150), fade);
        if (fade >= 255) hits::addAction(Rect{8 + dx, 4, 96, 100}, [this]() { credits_ = true; }, hits::Light::None);  // (its own glow)
    }
    void blackHoleAt(Canvas& c, float cx, float cy, uint32_t now, int fade) const {
        const float t = float(now % 12000u) / 12000.f * 6.2831853f;
        auto f = [fade](int a) { return a * fade / 255; };
        if (creditsHover_)  // (a soft light, not a disc)
            for (int k = 0; k < 8; ++k) c.fillCircle(cx, cy, 46.f - 4.f * float(k), rgb(255, 60, 200), f(9));
        for (int i = 0; i < 90; ++i) {  // the accretion disc, flattened, two colours
            const float a = t * (i % 3 == 0 ? 1.4f : 1.f) + float(i) * 0.0698f * 1.0f;
            const float rr = 22.f + float((i * 37) % 17);
            const float x = cx + std::cos(a) * rr, y = cy + std::sin(a) * rr * 0.42f;
            const bool front = std::sin(a) > 0.f;
            const uint32_t col = i % 2 ? rgb(255, 70, 210) : rgb(70, 220, 255);
            const int al = creditsHover_ ? 255 : (front ? 210 : 120);
            c.fillRect(int(x), int(y), 2, 2, col, f(al));
        }
        c.fillCircle(cx, cy, 15.f, rgb(255, 120, 230), f(creditsHover_ ? 150 : 90));  // the photon ring
        c.fillCircle(cx, cy, 13.f, rgb(0, 0, 0), f(255));                              // the heart
        for (int i = 0; i < 24; ++i) {  // the near side of the disc passes in front of it
            const float a = t + float(i) * 0.13f;
            if (std::sin(a) <= 0.f) continue;
            const float rr = 22.f + float((i * 37) % 17);
            c.fillRect(int(cx + std::cos(a) * rr), int(cy + std::sin(a) * rr * 0.42f), 2, 2, i % 2 ? rgb(255, 70, 210) : rgb(70, 220, 255), f(230));
        }
    }
    static void drawCredits(Canvas& c, uint32_t now) {
        backdrops::drawCredits(c, now);  // 0.30.0 (owner): darker, a starscape rolling left, ships in hyperspace
        const bool pc = holo::on();
        if (!pc) {
            drawTextAligned(c, FONT_XL, 0, 28, 640, Align::Center, "Credits", theme::gold);
            c.fillRect(220, 70, 200, 1, theme::goldDim);
        }
        // (0.89.93, owner 2026-11-28: Mobius and Caco "under 'Card Art Design'. Credits seems to be crowded as well, so go ahead and
        // rearrange it as you see fit") grouped under headings, two columns. Earlier notes kept: 0.81.0 Absol's Agendas; 0.82.0 / 0.82.4
        // Monuments+ as its rulebook credits it (design Cacotopos, after Blarknob's original Monuments); 0.83.0 Blue Reverie (its
        // faction portraits are Cacotopos's, made into our pixel art)
        struct Entry {
            const char* name;
            const char* role;
        };
        struct Section {
            const char* head;
            std::vector<Entry> who;
        };
        static const Section left[] = {
            {"TWILIGHT IMPERIUM",
             {{"Christian T. Peterson", "Creator of Twilight Imperium"},
              {"Asmodee & Fantasy Flight Games", "IP and copyright holders of the official TI4 content"}}},
            {"FALLEN IMPERIUM", {{"Warchem", "Designer"}, {"Mobiusuchronic", "Playtester"}}},
            {"CARD ART DESIGN", {{"Mobiusuchronic", "Public objective and relic cards"}, {"Cacotopos", "Card design influence"}}},
        };
        static const Section right[] = {
            {"MUSIC", {{"Michael Keane", "The Council Keleres, Infiltration (Embers of the Imperium), Action (Twilight Symposium)"}}},
            {"OPTIONAL MODULES",
             {{"Absol197", "Absol's Agendas"},
              {"Cacotopos & Blarknob", "Monuments+: by Cacotopos, after Blarknob's original Monuments"},
              {"TacticBlue", "Blue Reverie - faction portraits by Cacotopos"}}},
            // (0.91.65, owner 2026-12-23: "Move the 'Classic Tileset Art Copyright by Fantasy flight games' to credits with
            // 'supplied by Async, redesigned by Warchem'")
            {"CLASSIC TILESET",
             {{"Fantasy Flight Games", "Classic tileset art \xC2\xA9 Fantasy Flight Games \xC2\xB7 supplied by Async \xC2\xB7 redesigned by Warchem"}}},
        };
        auto column = [&](const Section* secs, int n, int x, int w) {
            int y = pc ? 58 : 84;
            for (int i = 0; i < n; ++i) {
                if (pc) holo::label(c, x, y + 1, secs[i].head);
                else drawText(c, FONT_SMB, x, y, secs[i].head, theme::gold);
                if (!pc) c.fillRect(x, y + 17, std::min(w, textWidth(FONT_SMB, secs[i].head) + 30), 1, theme::goldDim, 160);
                y += 23;
                for (const Entry& e : secs[i].who) {
                    const FontData& nf = textWidth(FONT_MDB, e.name) <= w ? FONT_MDB : FONT_SMB;  // (a long name: a size smaller)
                    drawText(c, nf, x, y, fitText(nf, e.name, w), theme::text);
                    y += nf.lineHeight;
                    for (const std::string& l : wrapText(FONT_XS, e.role, w)) {
                        drawText(c, FONT_XS, x, y, l, theme::dim);
                        y += 13;
                    }
                    y += 5;
                }
                y += 8;
            }
            return y;
        };
        if (pc) {  // (the PC interface, board Credits)
            menupage::Page pg(c, "Credits");
            const Rect in = pg.panel(700);
            const int cw = (in.w - 28) / 2;
            column(left, int(sizeof left / sizeof left[0]), in.x + 4, cw);
            column(right, int(sizeof right / sizeof right[0]), in.x + 28 + cw, cw);
            int fy = in.y + in.h - 46;
            holo::rule(c, in.x, in.x + in.w, fy - 6);
            fy = menupage::words(c, FONT_XS, in.x + 4, fy, in.w - 8,
                                 "Fallen Imperium is an unofficial fan project. It is not affiliated with, endorsed or sponsored by Asmodee or Fantasy "
                                 "Flight Games. Twilight Imperium is a trademark of Fantasy Flight Games.", theme::dim, 0, 14);
            drawText(c, FONT_XS, in.x + 4, fy + 3, "Letters: Oxanium and Barlow Semi Condensed, SIL Open Font License", theme::faint);
            pg.hints({{"B", "Close"}});
            return;
        }
        const int yl = column(left, int(sizeof left / sizeof left[0]), 44, 268);
        const int yr = column(right, int(sizeof right / sizeof right[0]), 340, 262);
        const int y = std::max({yl, yr, 380});
        // 0.81.0 (owner, from Asmodee 2026-11-21)
        drawTextAligned(c, FONT_XS, 0, y, 640, Align::Center,
                        "Fallen Imperium is an unofficial fan project. It is not affiliated with, endorsed or sponsored by", theme::dim);
        drawTextAligned(c, FONT_XS, 0, y + 13, 640, Align::Center,
                        "Asmodee or Fantasy Flight Games. Twilight Imperium is a trademark of Fantasy Flight Games.", theme::dim);
        if (look::pc() && y + 26 <= 432)
            drawTextAligned(c, FONT_XS, 0, y + 28, 640, Align::Center, "Letters: Oxanium and Barlow Semi Condensed, SIL Open Font License", theme::faint);
        drawTextAligned(c, FONT_XS, 0, 446, 640, Align::Center, "Click or press any button to close", theme::faint);
    }

    int sel_ = 0, checkTimer_ = 0;
    bool hadSave_ = false, hadNamed_ = false, tilesetRead_ = false;
    std::string contText_;  // (0.92) what Continue game goes back to
    int introState_ = -1;                    // 0.59.70: -1 not decided yet, 1 the opening runs, 0 the menu
    uint32_t introBegin_ = 0, introT0_ = 0;  // when the title came up; when the opening's clock started
    int glyphs_ = 0;                         // the letters whose chimes have played
    bool revealed_ = false;
    bool framed_ = false;  // a first frame has been drawn
    bool creditsHover_ = false, creditsTest_ = false;
    mutable bool credits_ = false;
    // (0.91.45) the Tutorial star: pointed at, opened before (else it glows now and then), clicked; the window that asks Continue
    // or Start again (tutMenu_: the row, -1 closed); the one-time "New to Twilight Imperium?" on a first start (tutAsk_)
    bool tutHover_ = false, tutOpened_ = true, tutAsk_ = false, tutAskDecided_ = false;
    mutable bool tutClick_ = false;
    int tutMenu_ = -1;
    bool rulesHover_ = false;  // (0.91.49) the Rules: pointed at, clicked
    mutable bool rulesClick_ = false;
    std::vector<MenuItem> items_;
    std::vector<std::string> ids_;
    std::string error_;
};

// Options (0.27.0): music and sound volume; on Windows / the Steam Deck also the
// controls (keyboard & mouse or a controller), the picture (sharp at the
// monitor's resolution or the original 640x480) and full screen.
// (0.88.3, owner 2026-11-25 20:24: "Can we also do a cleanup of the options menu at the main menu of the game?") The sixteen rows
// of one long list sorted into tabs - Sound, Picture, Controls, Game, Help - in the window of New Game's Game options: an icon, the
// name, the value in a pill (arrows either side while chosen), the chosen row explained underneath, Done. L1 / R1 (or a click, or
// Left / Right on the tab strip) change the tab. The Miyoo has only Sound, Game and Help (the others are PC settings).
class OptionsScene : public Scene {
public:
    void update(App& app, const Input& in, uint32_t) override {
        build(app);
        const int nt = int(tabs_.size());
        if (pickTab_ >= 0) {
            setTab(pickTab_);
            pickTab_ = -1;
        }
        if (in.pressed(Btn::L1)) setTab((tab_ + nt - 1) % nt);
        if (in.pressed(Btn::R1)) setTab((tab_ + 1) % nt);
        const int nr = int(tabs_[size_t(tab_)].rows.size());  // sel_: -1 the tabs, 0..nr-1 the settings, nr Done
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            app.pop();
            return;
        }
        if (in.pressed(Btn::Up)) sel_ = sel_ <= -1 ? nr : sel_ - 1;
        if (in.pressed(Btn::Down)) sel_ = sel_ >= nr ? -1 : sel_ + 1;
        sel_ = std::max(-1, std::min(sel_, nr));
        const int dir = in.pressed(Btn::Left) ? -1 : in.pressed(Btn::Right) ? 1 : in.pressed(Btn::A) ? 2 : 0;
        if (!dir) return;
        if (sel_ == -1) {  // the tab strip: Left / Right change the tab, A goes into it
            if (dir == 2) sel_ = 0;
            else setTab((tab_ + nt + dir) % nt);
            return;
        }
        if (sel_ == nr) {
            if (dir == 2) app.pop();
            return;
        }
        apply(app, tabs_[size_t(tab_)].rows[size_t(sel_)].id, dir);
    }
    bool animating() const override { return true; }
    // (the PC interface, board Options) the tabs, a row for each setting, the chosen one's words at the foot
    void drawPc(Canvas& c) {
        menupage::Page pg(c, "Options", "Back to menu");
        const Rect r = pg.panel(600);
        const Tab& T = tabs_[size_t(tab_)];
        std::vector<std::string> names;
        for (const Tab& t : tabs_) names.push_back(t.name);
        menupage::tabs(c, r.x, r.y, names, tab_, [this](int i) { pickTab_ = i; }, sel_ == -1);
        drawText(c, FONT_SM, r.x, r.y + 30, fitText(FONT_SM, T.about, r.w), theme::dim);
        const int n = int(T.rows.size()), rh = 36;
        for (int i = 0; i < n; ++i) {
            const Row& row = T.rows[size_t(i)];
            const Rect rr{r.x, r.y + 54 + i * (rh + 3), r.w, rh};
            const bool sel = sel_ == i;
            hits::add(rr, [this, i] { sel_ = i; });
            if (sel) holo::row(c, rr);
            else holo::rule(c, rr.x, rr.x + rr.w, rr.y + rr.h + 1, 34);
            glyph(c, row.id, float(rr.x + 20), float(rr.y + rr.h / 2), sel ? holo::tint() : theme::dim);
            drawText(c, FONT_MDB, rr.x + 42, rr.y + (rr.h - FONT_MDB.lineHeight) / 2, row.label, sel ? theme::text : rgb(205, 214, 226));
            const int vy = rr.y + (rr.h - 22) / 2;
            if (row.kind == kVolume) {
                const int bx = rr.x + rr.w - 24 - 100;
                drawTextAligned(c, FONT_SMB, bx - 44, vy + 3, 34, Align::Right, row.vol ? std::to_string(row.vol) : std::string("Off"), theme::text);
                for (int k = 0; k < 10; ++k) c.fillRect(bx + k * 10, vy + 6, 8, 11, k < row.vol ? holo::tint() : theme::border, k < row.vol ? 255 : 150);
                if (sel) {
                    drawText(c, FONT_SM, bx - 62, vy + 3, "\xE2\x97\x80", holo::tint());
                    drawText(c, FONT_SM, rr.x + rr.w - 16, vy + 3, "\xE2\x96\xB6", holo::tint());
                    hits::addButton(Rect{bx - 70, rr.y, 26, rr.h}, Btn::Left);
                    hits::addButton(Rect{rr.x + rr.w - 24, rr.y, 24, rr.h}, Btn::Right);
                }
                continue;
            }
            const bool cyc = row.kind == kCycle;
            const int vw = textWidth(FONT_SMB, row.value) + (cyc && sel ? 52 : 24), vx = rr.x + rr.w - 8 - vw;
            holo::button(c, Rect{vx, vy, vw, 22}, "", "", sel ? holo::Btn_::On : holo::Btn_::Plain);
            drawTextAligned(c, FONT_SMB, vx, vy + (22 - FONT_SMB.lineHeight) / 2, vw, Align::Center, row.value, cyc ? holo::tintText() : theme::text);
            if (cyc && sel) {
                drawText(c, FONT_SM, vx + 7, vy + 3, "\xE2\x97\x80", holo::tint());
                drawText(c, FONT_SM, vx + vw - 16, vy + 3, "\xE2\x96\xB6", holo::tint());
                hits::addButton(Rect{vx, rr.y, 24, rr.h}, Btn::Left);
                hits::addButton(Rect{vx + vw - 24, rr.y, 24, rr.h}, Btn::Right);
            }
        }
        // the chosen one explained, and Done
        const Rect box{r.x, r.y + r.h - 96, r.w - 132, 96};
        const bool made = !report_.empty() && sel_ >= 0 && sel_ < n && T.rows[size_t(sel_)].id == "report";
        c.fillRect(box.x, box.y, box.w, box.h, rgb(6, 12, 20), 190);
        c.frameRect(box.x, box.y, box.w, box.h, made ? theme::green : theme::border, 1, 200);
        std::string head = T.name, text = T.about;
        if (sel_ >= 0 && sel_ < n) head = T.rows[size_t(sel_)].label, text = T.rows[size_t(sel_)].explain;
        else if (sel_ == n) head = "Done", text = "Back to the title screen. Every setting is saved as you change it.";
        drawText(c, FONT_SMB, box.x + 12, box.y + 7, head, made ? theme::green : holo::tintText());
        const bool longText = wrapText(FONT_SM, text, box.w - 24).size() > 4;
        menupage::words(c, longText ? FONT_XS : FONT_SM, box.x + 12, box.y + 26, box.w - 24, text, rgb(200, 212, 226), longText ? 5 : 4, longText ? 13 : 16);
        const Rect d{r.x + r.w - 120, r.y + r.h - 34, 120, 34};
        hits::add(d, [this, n] { sel_ = n; });
        holo::button(c, d, "Done", sel_ == n ? "A" : "", holo::Btn_::Primary, true);
        if (sel_ == n) c.frameRect(d.x - 3, d.y - 3, d.w + 6, d.h + 6, holo::tint(), 1);
        std::string what = "Change";
        if (sel_ == -1) what = "Choose";
        else if (sel_ == n) what = "Done";
        else if (T.rows[size_t(sel_)].kind == kOpens) what = "Open";
        else if (T.rows[size_t(sel_)].kind == kAction) what = T.rows[size_t(sel_)].value;
        pg.hints({{"L1/R1", "Tabs"}, {"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"\xE2\x97\x80\xE2\x96\xB6", sel_ == -1 ? "Tab" : "Change"}, {"A", what}, {"B", "Back"}});
    }
    void draw(App& app, Canvas& c, uint32_t now) override {
        build(app);
        titleBackdrop(c, now);
        if (holo::on()) {
            drawPc(c);
            return;
        }
        const bool neon = artTitle();
        const TitlePal& pal = titlePal();
        const uint32_t acc = neon ? pal.marker : theme::gold, accDim = neon ? pal.selA : theme::goldDim;
        const float pulse = 0.5f + 0.5f * std::sin(float(now % 2000) / 2000.f * 6.2831853f);
        const Rect r{40, 18, 560, 426};
        titlePanel(c, r, 12);
        drawTextAligned(c, FONT_LG, r.x, r.y + 8, r.w, Align::Center, "Options", acc);
        // the tabs
        const int nt = int(tabs_.size()), gap = 6, tw = (r.w - 32 - gap * (nt - 1)) / nt, ty = r.y + 46;
        for (int i = 0; i < nt; ++i) {
            const Rect t{r.x + 16 + i * (tw + gap), ty, tw, 26};
            const bool on = i == tab_;
            hits::add(t, [this, i] { pickTab_ = i; });
            c.fillRoundRect(t.x, t.y, t.w, t.h, 13, on ? mix(rgb(10, 12, 22), acc, 70) : rgb(10, 12, 22), on ? 235 : 170);
            c.frameRoundRect(t.x, t.y, t.w, t.h, 13, on ? (sel_ == -1 ? mix(accDim, acc, int(pulse * 255)) : acc) : (neon ? pal.frame : theme::border),
                             on && sel_ == -1 ? 2 : 1, on ? 255 : 120);
            drawTextAligned(c, FONT_SMB, t.x, t.y + (t.h - FONT_SMB.lineHeight) / 2, t.w, Align::Center, tabs_[size_t(i)].name,
                            on ? (neon ? pal.labelSel : theme::text) : (neon ? pal.detail : theme::dim));
        }
        // the settings of the tab
        const Tab& T = tabs_[size_t(tab_)];
        const int rx = r.x + 16, rw = r.w - 32, rh = 40;
        for (int i = 0; i < int(T.rows.size()); ++i) drawRow(c, Rect{rx, r.y + 84 + i * (rh + 5), rw, rh}, T.rows[size_t(i)], i, acc, accDim);
        // the chosen one explained
        const Rect box{rx, r.y + 270, rw, 100};
        c.fillRoundRect(box.x, box.y, box.w, box.h, 8, rgb(8, 11, 20), 220);
        c.frameRoundRect(box.x, box.y, box.w, box.h, 8, neon ? pal.frame : theme::border, 1, neon ? 120 : 255);
        std::string head, text;
        if (sel_ >= 0 && sel_ < int(T.rows.size())) head = T.rows[size_t(sel_)].label, text = T.rows[size_t(sel_)].explain;
        else if (sel_ == -1) head = T.name, text = T.about;
        else head = "Done", text = "Back to the title screen. Every setting is saved as you change it.";
        drawText(c, FONT_SMB, box.x + 12, box.y + 8, head, acc);
        int yy = box.y + 28;
        for (const std::string& l : wrapText(FONT_SM, text, box.w - 24)) {
            if (yy > box.y + box.h - 16) break;
            drawText(c, FONT_SM, box.x + 12, yy, l, neon ? pal.detailSel : theme::dim);
            yy += 15;
        }
        // Done
        const Rect d{r.x + r.w / 2 - 70, r.y + 384, 140, 30};
        const int doneIdx = int(T.rows.size());
        hits::add(d, [this, doneIdx] { sel_ = doneIdx; });
        const bool ds = sel_ == doneIdx;
        c.fillRoundRect(d.x, d.y, d.w, d.h, 7, ds ? rgb(40, 76, 44) : rgb(22, 40, 28), 245);
        c.frameRoundRect(d.x, d.y, d.w, d.h, 7, ds ? acc : theme::green, ds ? 2 : 1);
        drawTextAligned(c, FONT_MDB, d.x, d.y + (d.h - FONT_MDB.lineHeight) / 2, d.w, Align::Center, "Done", ds ? theme::text : theme::green);
        std::string aWhat = "Change";
        if (sel_ == -1) aWhat = "Choose";
        else if (sel_ == doneIdx) aWhat = "Done";
        else if (T.rows[size_t(sel_)].kind == kOpens) aWhat = "Open";
        else if (T.rows[size_t(sel_)].kind == kAction) aWhat = T.rows[size_t(sel_)].value;
        drawHintBar(c, {{"L1/R1", "Tabs"}, {"D-PAD", "Move"}, {"\xE2\x97\x80\xE2\x96\xB6", sel_ == -1 ? "Tab" : "Change"}, {"A", aWhat}, {"B", "Back"}});
    }

private:
    enum Kind { kCycle, kVolume, kOpens, kAction };
    struct Row {
        std::string id, label, value, explain;
        int kind = kCycle;
        int vol = 0;
    };
    struct Tab {
        std::string name, about;
        std::vector<Row> rows;
    };
    void setTab(int t) {
        if (t == tab_) return;
        tab_ = t;
        if (sel_ != -1) sel_ = 0;
        audio::play(audio::Sfx::Toggle);
    }
    void apply(App& app, const std::string& id, int dir) {
        Settings& st = app.settings();
        if (id == "player") {  // 0.68.0 (owner): the music player
            if (dir == 2) app.push(makeMusicScene());
            return;
        }
        if (id == "layout") {  // 0.28.0 (owner): both control layouts on one screen; 0.72.0 the key bindings
            if (dir == 2) app.push(makeControlsScene());
            return;
        }
        if (id == "tests") {
            if (dir == 2) app.push(makeTestsMenuScene());
            return;
        }
        if (id == "profilefolder") {  // 0.85.1: open it (Windows)
            if (dir == 2) paths::openFolder();
            return;
        }
        if (id == "report") {  // 0.28.0 (owner): the log, save and settings copied into one folder to send
            if (dir == 2) report_ = makeBugReport();
            return;
        }
        if (id == "music" || id == "sound") {
            int v = id == "music" ? audio::musicVolume() : audio::soundVolume();
            v = dir == -1 ? std::max(0, v - 1) : dir == 1 ? std::min(10, v + 1) : (v + 1) % 11;
            if (id == "music") audio::setMusicVolume(v);
            else audio::setSoundVolume(v);
            st.setInt(id == "music" ? "music_vol" : "sound_vol", v);
            if (dir != 2) audio::play(id == "sound" ? audio::Sfx::Railgun : audio::Sfx::Toggle);
        } else if (id == "mapsounds") {  // 0.69.0: the siren, the landings, the factions on the move
            st.setInt("map_sounds", st.getInt("map_sounds", 1) != 0 ? 0 : 1);
        } else if (id == "ground") {  // 0.44.0 (owner): the faction ground units, or the Default for everyone
            const bool on = st.getInt("ground_units", 1) == 0;
            st.setInt("ground_units", on ? 1 : 0);
            gunits::setFactionUnits(on);
        } else if (id == "habits") {  // 0.54.0: the bots learn the player's habits
            habits::setEnabled(st, !habits::enabled(st));
        } else if (id == "controls") {
            st.setInt("controls", st.getInt("controls", 0) == 0 ? 1 : 0);
        } else if (id == "screen") {  // (0.46.0) Sharp widescreen -> Sharp 4:3 -> Original 640x480 -> ...
            const bool sharp = st.getInt("screen", 1) == 1, wide = st.getInt("wide", 1) == 1;
            const int at = !sharp ? 2 : wide ? 0 : 1, next = (at + (dir == -1 ? 2 : 1)) % 3;
            st.setInt("screen", next == 2 ? 0 : 1);
            st.setInt("wide", next == 0 ? 1 : 0);
        } else if (id == "fullscreen") {
            st.setInt("fullscreen", st.getInt("fullscreen", 1) == 1 ? 0 : 1);
        } else if (id == "uisize") {  // 0.91.0: Auto -> Small -> Normal -> Large -> Extra large -> Auto
            const int v = std::max(0, std::min(4, st.getInt("ui_size", 0)));
            st.setInt("ui_size", (v + (dir == -1 ? 4 : 1)) % 5);
            app.updateUiSize();
        } else if (id == "unlock") {  // 0.80.0: the testing switch - every league, colour and emblem source open
            profile::setUnlockAll(!profile::unlockAll());
            profile::save();
        } else if (id == "endturn") {  // 0.91.0: the end-of-turn step
            st.setInt("end_turn_step", st.getInt("end_turn_step", 1) != 0 ? 0 : 1);
        } else if (id == "summary") {  // (0.91.47) when "Since your last turn" opens by itself: Never / Continue / Concerns / Every turn
            const int v = std::max(0, std::min(3, st.getInt("turn_summary", 1)));
            st.setInt("turn_summary", (v + (dir == -1 ? 3 : 1)) % 4);
        } else if (id == "motion") {  // 0.91.8 (Step 4 part 2): screen shake and gliding cameras, or none
            st.setInt("motion", st.getInt("motion", 0) != 0 ? 0 : 1);
            motion::setReduced(st.getInt("motion", 0) != 0);
        } else if (id == "edge") {  // 0.72.0 (owner: "Keep the edge scrolling off but available in the main menu options")
            st.setInt("edge_scroll", st.getInt("edge_scroll", 0) != 0 ? 0 : 1);
        }
        st.save();
        app.platform().configure(st);
        if (id != "music" && id != "sound" && dir != 2) audio::play(audio::Sfx::Toggle);
    }
    // a small drawing for each setting
    static void glyph(Canvas& c, const std::string& id, float cx, float cy, uint32_t col) {
        if (id == "music") {  // a note
            c.fillCircle(cx - 3.f, cy + 5.f, 3.2f, col);
            c.line(cx, cy + 5.f, cx, cy - 7.f, col, 1.6f);
            c.line(cx, cy - 7.f, cx + 6.f, cy - 4.f, col, 1.6f);
        } else if (id == "sound" || id == "mapsounds") {  // a speaker (a siren: with its light)
            const float xs[6] = {cx - 8.f, cx - 4.f, cx + 1.f, cx + 1.f, cx - 4.f, cx - 8.f}, ys[6] = {cy - 3.f, cy - 3.f, cy - 7.f, cy + 7.f, cy + 3.f, cy + 3.f};
            if (id == "sound") {
                c.fillPolygon(xs, ys, 6, col);
                c.line(cx + 4.f, cy - 3.f, cx + 5.f, cy + 3.f, col, 1.3f);
                c.line(cx + 7.f, cy - 6.f, cx + 8.f, cy + 6.f, col, 1.3f);
            } else {
                c.fillRoundRect(int(cx) - 6, int(cy) - 4, 12, 9, 4, col);
                c.fillRect(int(cx) - 8, int(cy) + 5, 16, 3, col);
                for (int k = -1; k <= 1; ++k) c.line(cx + float(k) * 6.f, cy - 7.f, cx + float(k) * 9.f, cy - 10.f, col, 1.3f);
            }
        } else if (id == "player") {  // play
            c.ring(cx, cy, 8.f, 1.4f, col);
            const float xs[3] = {cx - 3.f, cx + 5.f, cx - 3.f}, ys[3] = {cy - 5.f, cy, cy + 5.f};
            c.fillPolygon(xs, ys, 3, col);
        } else if (id == "screen") {  // a monitor
            c.frameRect(int(cx) - 9, int(cy) - 7, 18, 12, col, 1);
            c.fillRect(int(cx) - 1, int(cy) + 5, 2, 3, col);
            c.fillRect(int(cx) - 5, int(cy) + 8, 10, 1, col);
        } else if (id == "uisize") {  // a small and a large letter
            drawText(c, FONT_XS, int(cx) - 10, int(cy) - 3, "A", col);
            drawText(c, FONT_MDB, int(cx) - 3, int(cy) - 9, "A", col);
        } else if (id == "fullscreen") {  // four corners
            for (int sx : {-1, 1})
                for (int sy : {-1, 1}) {
                    c.line(cx + float(sx) * 8.f, cy + float(sy) * 8.f, cx + float(sx) * 3.f, cy + float(sy) * 8.f, col, 1.6f);
                    c.line(cx + float(sx) * 8.f, cy + float(sy) * 8.f, cx + float(sx) * 8.f, cy + float(sy) * 3.f, col, 1.6f);
                }
        } else if (id == "ground") {  // a soldier
            c.fillCircle(cx, cy - 6.f, 3.f, col);
            c.line(cx, cy - 3.f, cx, cy + 4.f, col, 2.f);
            c.line(cx, cy + 4.f, cx - 4.f, cy + 9.f, col, 1.6f);
            c.line(cx, cy + 4.f, cx + 4.f, cy + 9.f, col, 1.6f);
            c.line(cx - 5.f, cy - 1.f, cx + 8.f, cy - 4.f, col, 1.4f);  // the rifle
        } else if (id == "controls") {  // a gamepad
            c.fillRoundRect(int(cx) - 10, int(cy) - 5, 20, 11, 5, col);
            c.fillRect(int(cx) - 7, int(cy) - 1, 5, 2, rgb(10, 12, 22));
            c.fillRect(int(cx) - 5, int(cy) - 3, 2, 6, rgb(10, 12, 22));
            c.fillCircle(cx + 5.f, cy - 1.f, 1.3f, rgb(10, 12, 22));
            c.fillCircle(cx + 3.f, cy + 2.f, 1.3f, rgb(10, 12, 22));
        } else if (id == "edge") {  // an arrow to the edge
            c.fillRect(int(cx) + 7, int(cy) - 8, 2, 16, col);
            c.line(cx - 8.f, cy, cx + 4.f, cy, col, 1.6f);
            c.line(cx + 4.f, cy, cx, cy - 4.f, col, 1.6f);
            c.line(cx + 4.f, cy, cx, cy + 4.f, col, 1.6f);
        } else if (id == "layout") {  // keys
            for (int k = 0; k < 3; ++k) c.frameRect(int(cx) - 10 + k * 7, int(cy) - 7, 6, 6, col, 1);
            c.frameRect(int(cx) - 7, int(cy) + 1, 14, 6, col, 1);
        } else if (id == "motion") {  // (0.91.8) a little ship with speed lines behind it
            const float xs[3] = {cx + 8.f, cx - 2.f, cx - 2.f}, ys[3] = {cy, cy - 5.f, cy + 5.f};
            c.fillPolygon(xs, ys, 3, col);
            for (int k = 0; k < 3; ++k) c.line(cx - 10.f, cy - 4.f + float(k) * 4.f, cx - 4.f, cy - 4.f + float(k) * 4.f, col, 1.2f, 200);
        } else if (id == "habits") {  // an eye
            c.line(cx - 10.f, cy, cx, cy - 6.f, col, 1.4f);
            c.line(cx, cy - 6.f, cx + 10.f, cy, col, 1.4f);
            c.line(cx - 10.f, cy, cx, cy + 6.f, col, 1.4f);
            c.line(cx, cy + 6.f, cx + 10.f, cy, col, 1.4f);
            c.fillCircle(cx, cy, 3.f, col);
        } else if (id == "summary") {  // (0.91.47) a page of lines with a turning arrow: what happened since your turn
            c.frameRoundRect(int(cx) - 7, int(cy) - 8, 12, 16, 2, col, 1, 255);
            for (int k = 0; k < 3; ++k) c.line(cx - 4.f, cy - 4.f + float(k) * 4.f, cx + 2.f, cy - 4.f + float(k) * 4.f, col, 1.2f);
            c.ring(cx + 6.f, cy + 5.f, 3.5f, 1.3f, col);
        } else if (id == "endturn") {  // an hourglass: the sand in the top half, the bottom half drawn
            const float xs[3] = {cx - 6.f, cx + 6.f, cx}, ys[3] = {cy - 8.f, cy - 8.f, cy};
            c.fillPolygon(xs, ys, 3, col);
            c.line(cx - 6.f, cy + 8.f, cx + 6.f, cy + 8.f, col, 1.4f);
            c.line(cx, cy, cx - 6.f, cy + 8.f, col, 1.2f);
            c.line(cx, cy, cx + 6.f, cy + 8.f, col, 1.2f);
        } else if (id == "unlock") {  // an open padlock
            c.fillRoundRect(int(cx) - 7, int(cy) - 1, 14, 10, 2, col);
            c.line(cx - 4.f, cy - 1.f, cx - 4.f, cy - 6.f, col, 1.6f);
            c.line(cx - 4.f, cy - 6.f, cx + 2.f, cy - 9.f, col, 1.6f);
            c.line(cx + 2.f, cy - 9.f, cx + 6.f, cy - 6.f, col, 1.6f);
        } else if (id == "profilefolder") {  // a folder
            c.fillRoundRect(int(cx) - 10, int(cy) - 7, 9, 5, 2, col);
            c.fillRoundRect(int(cx) - 10, int(cy) - 4, 20, 12, 2, col);
        } else if (id == "report") {  // a bug
            c.fillCircle(cx, cy + 1.f, 5.f, col);
            c.fillCircle(cx, cy - 6.f, 2.5f, col);
            for (int k = -1; k <= 1; ++k) {
                c.line(cx - 5.f, cy + float(k) * 3.f + 1.f, cx - 10.f, cy + float(k) * 4.f, col, 1.2f);
                c.line(cx + 5.f, cy + float(k) * 3.f + 1.f, cx + 10.f, cy + float(k) * 4.f, col, 1.2f);
            }
        } else {  // device tests: a tick in a box
            c.frameRect(int(cx) - 8, int(cy) - 8, 16, 16, col, 1);
            c.line(cx - 4.f, cy, cx - 1.f, cy + 4.f, col, 1.8f);
            c.line(cx - 1.f, cy + 4.f, cx + 5.f, cy - 4.f, col, 1.8f);
        }
    }
    void drawRow(Canvas& c, Rect rr, const Row& row, int i, uint32_t acc, uint32_t accDim) {
        const bool neon = artTitle();
        const TitlePal& pal = titlePal();
        hits::add(rr, [this, i] { sel_ = i; });
        const bool sel = sel_ == i;
        if (sel) selectedRow(c, rr, 6);
        glyph(c, row.id, float(rr.x + 20), float(rr.y + rr.h / 2), sel ? acc : (neon ? pal.label : theme::dim));
        drawText(c, FONT_MDB, rr.x + 42, rr.y + (rr.h - FONT_MDB.lineHeight) / 2, row.label,
                 neon ? (sel ? pal.labelSel : pal.label) : (sel ? theme::text : rgb(200, 206, 220)));
        const int vy = rr.y + (rr.h - 22) / 2;
        int vx = 0, vw = 0;
        if (row.kind == kVolume) {  // ten bars and the number
            vw = 150;
            vx = rr.x + rr.w - 36 - vw;
            c.fillRoundRect(vx, vy, vw, 22, 11, rgb(14, 16, 28), 230);
            c.frameRoundRect(vx, vy, vw, 22, 11, sel ? acc : accDim, 1);
            drawTextAligned(c, FONT_SMB, vx + 6, vy + 3, 28, Align::Center, row.vol ? std::to_string(row.vol) : std::string("Off"), acc);
            for (int k = 0; k < 10; ++k)
                c.fillRoundRect(vx + 38 + k * 10, vy + 6, 7, 10, 2, k < row.vol ? acc : rgb(44, 48, 64), k < row.vol ? 255 : 200);
        } else {
            vw = textWidth(FONT_SMB, row.value) + 20;
            vx = rr.x + rr.w - 36 - vw;
            const bool cmd = row.kind == kOpens || row.kind == kAction;
            c.fillRoundRect(vx, vy, vw, 22, 11, cmd ? rgb(16, 22, 36) : rgb(46, 36, 14), 235);
            c.frameRoundRect(vx, vy, vw, 22, 11, sel ? acc : accDim, 1);
            drawTextAligned(c, FONT_SMB, vx, vy + 3, vw, Align::Center, row.value, cmd ? (neon ? pal.labelSel : theme::text) : acc);
        }
        if (row.kind == kOpens) {
            drawText(c, FONT_SM, rr.x + rr.w - 24, rr.y + (rr.h - FONT_SM.lineHeight) / 2, "\xE2\x96\xB6", acc);
        } else if (sel && (row.kind == kCycle || row.kind == kVolume)) {
            drawText(c, FONT_SM, vx - 18, vy + 3, "\xE2\x97\x80", theme::dim);
            drawText(c, FONT_SM, rr.x + rr.w - 26, vy + 3, "\xE2\x96\xB6", theme::dim);
            hits::addButton(Rect{vx - 24, rr.y, 22, rr.h}, Btn::Left);
            hits::addButton(Rect{rr.x + rr.w - 32, rr.y, 30, rr.h}, Btn::Right);
        }
    }
    void build(App& app) {
        const Settings& st = app.settings();
        tabs_.clear();
        auto row = [](const char* id, const std::string& label, const std::string& value, const std::string& explain, int kind = kCycle) {
            Row r;
            r.id = id, r.label = label, r.value = value, r.explain = explain, r.kind = kind;
            return r;
        };
        {
            Tab t{"Sound", "Music, sound effects and the music player.", {}};
            Row m = row("music", "Music", "", audio::running() ? "The music's volume, 0 to 10 (0 = off)." : "No sound on this device (see System info).",
                        kVolume);
            m.vol = audio::musicVolume();
            Row s = row("sound", "Sounds", "", "Button clicks and battle sounds, 0 to 10 (0 = off).", kVolume);
            s.vol = audio::soundVolume();
            t.rows.push_back(m);
            t.rows.push_back(s);
            const bool on = st.getInt("map_sounds", 1) != 0;  // 0.69.0 (owner: the grim map sounds)
            t.rows.push_back(row("mapsounds", "Map sounds", on ? "On" : "Off",
                                 on ? "Sirens when a system is attacked, invasions, and each faction's ships on the move."
                                    : "Off: no sirens, invasions or ships on the move - the music and the other sounds stay."));
            const int mm = audio::musicMode();  // 0.68.0 (owner): your own music in games
            t.rows.push_back(row("player", "Music player", mm == audio::kPlayMine ? "Your music" : mm == audio::kPlayBoth ? "Both" : "Soundtrack",
                                 "What games play: the game's soundtrack, your own MP3s (My Music) or both. A opens the player.", kOpens));
            tabs_.push_back(t);
        }
#if defined(_WIN32) || defined(TI4_SDL2)
        {
            Tab t{"Picture", "How the game is shown on your screen.", {}};
            const bool sharp = st.getInt("screen", 1) == 1, wide = sharp && st.getInt("wide", 1) == 1;
            t.rows.push_back(row("screen", "Picture", wide ? "Sharp widescreen" : sharp ? "Sharp 4:3" : "Original 640x480",
                                 wide    ? "Sharp widescreen: your screen's resolution and shape - the map uses the whole width."
                                 : sharp ? "Sharp 4:3: your screen's resolution, with bars at the sides."
                                         : "Original 640x480: the Miyoo's picture, enlarged."));
            t.rows.push_back(row("fullscreen", "Full screen", st.getInt("fullscreen", 1) == 1 ? "On" : "Off",
                                 "Fill the whole screen, or play in a window. Also F11 or Alt+Enter."));
            {  // 0.91.0 (owner's plan, Step 1): how big the game screen's text and panels are
                static const char* kSizes[5] = {"Auto", "Small", "Normal", "Large", "Extra large"};
                const int set = app.uiSizeSetting(), used = app.uiSize();
                std::string v = kSizes[set];
                if (set == 0) v += std::string(" (") + kSizes[used] + ")";
                const std::string why = !app.sizedOn() && used != 4 ? " Your screen is too small for more room: the game looks as at Extra large." : "";
                t.rows.push_back(row("uisize", "Interface size", v,
                                     (set == 0 ? std::string("Auto: Extra large on the Steam Deck; on a monitor by its height - Large (900 lines), Normal (1080), Small (1440 and more). ")
                                               : std::string()) +
                                         "Smaller: smaller text and panels and more of the map on the game screen; Extra large: as the game "
                                         "was made (480 lines tall). The menus over the game keep their size." + why));
            }
            const bool fu = st.getInt("ground_units", 1) != 0;  // 0.44.0 (owner)
            t.rows.push_back(row("ground", "Ground combat", fu ? "Faction units" : "Default",
                                 fu ? "Faction units: each faction fights with its own soldiers, mechs and effects."
                                    : "Default: the game's own soldiers and mechs for every faction."));
            tabs_.push_back(t);
        }
        {
            Tab t{"Controls", "Keyboard and mouse, or a controller - and your own keys.", {}};
            const bool pad = st.getInt("controls", 0) == 1;
            t.rows.push_back(row("controls", "Controls", pad ? "Controller" : "Keyboard & mouse",
                                 pad ? "Controller: a gamepad (the camera keys move the cursor); the mouse still works."
                                     : "Keyboard & mouse: the keys move the camera (" + keyLabel("D-PAD").substr(keyLabel("D-PAD").find('/') + 1) +
                                           "), the mouse points, clicks and drags."));
            const bool edge = st.getInt("edge_scroll", 0) != 0;  // 0.72.0 (owner): off unless asked for
            t.rows.push_back(row("edge", "Edge scrolling", edge ? "On" : "Off",
                                 edge ? "On: the map moves when the pointer touches the edge of the screen."
                                      : "Off: the map moves with the camera keys or a right drag."));
            t.rows.push_back(row("layout", "Key bindings", "Choose keys",
                                 "Every key, mouse button and controller button on one screen - choose your own keys.", kOpens));
            tabs_.push_back(t);
        }
#endif
        {
            Tab t{"Game", "Your turns, how the computer players treat you, and the testing switch.", {}};
            const bool et = st.getInt("end_turn_step", 1) != 0;  // 0.91.0 (owner's plan, Step 1): on by default
            t.rows.push_back(row("endturn", "End-of-turn step", et ? "On" : "Off",
                                 et ? keyText("On: your turn ends when you choose End turn - first you can still negotiate, or take back your "
                                              "last step (press B). (Games started before 0.91.0 end turns as they did.)")
                                    : std::string("Off: your turn ends as soon as your action is done, as before 0.91.0.")));
            {  // (0.91.47, owner 2026-12-19: "Since your last turn" - off unless you continue a game, adjustable here)
                static const char* const kVal[4] = {"Never", "When you continue", "When it concerns you", "Every turn"};
                static const char* const kWhy[4] = {
                    "Never: it opens only from the game's menu (Since your last turn).",
                    "When you continue a saved game: what the others did since your last turn, once. The game's menu has it any time.",
                    "When it concerns you: an attack, a deal or a planet taken from you since your last turn - and when you continue.",
                    "Every turn: what the others did since your last turn, at the start of each of your turns."};
                const int v = std::max(0, std::min(3, st.getInt("turn_summary", 1)));
                t.rows.push_back(row("summary", "Since your last turn", kVal[v], kWhy[v]));
            }
            const bool red = st.getInt("motion", 0) != 0;  // 0.91.8 (Step 4 part 2): for players who prefer less movement
            t.rows.push_back(row("motion", "Motion", red ? "Reduced" : "Full",
                                 red ? "Reduced: no screen shake in battles; the map's camera and zoom jump where they go instead of "
                                       "gliding; lights hold steady. Fleets still fly to show where ships went."
                                     : "Full: big hits shake the battle a little, the map's camera and zoom glide, wormholes and "
                                       "supernovas glow and pulse."));
            const bool on = habits::enabled(st);  // 0.54.0 (owner): the bots adapt to how you play
            const int games = habits::load(st).games;
            t.rows.push_back(row("habits", "Bots learn your habits", on ? "On" : "Off",
                                 !on        ? "Off: the bots know nothing of how you played before."
                                 : games > 0 ? "On: they remember " + std::to_string(games) + (games == 1 ? " game" : " games") +
                                                   " - your attacks, raids, Mecatol Rex and the promises you keep or break."
                                             : "On: from your first game on they remember your attacks, raids, Mecatol Rex and the promises you keep or break."));
            const bool un = profile::unlockAll();  // 0.80.0 (owner's plan: "an unlock-everything switch for testing")
            t.rows.push_back(row("unlock", "Unlock everything", un ? "On" : "Off",
                                 un ? "For testing: every league, faction colour and unlockable is open without earning it."
                                    : "For testing. Off: leagues, faction colours and unlockables are earned in the Career."));
            tabs_.push_back(t);
        }
        {
            Tab t{"Help", "Your files, a bug report to send, and the device checks.", {}};
            if (!paths::userDir().empty())  // 0.85.1 (owner): leagues, unlocks, settings and the save - kept between versions (PC only)
#ifdef _WIN32
                t.rows.push_back(row("profilefolder", "Your profile folder", "Open",
                                     "Your leagues, unlocks, settings and save, kept between versions: " + paths::shownDir() + ".", kAction));
#else
                t.rows.push_back(row("profilefolder", "Your profile folder", "Where",
                                     "Your leagues, unlocks, settings and save, kept between versions: " + paths::shownDir() + ".", kAction));
#endif
            t.rows.push_back(row("report", "Make a bug report", report_.empty() ? "Make one" : "Made",
                                 report_.empty() ? "Copies ti4.log, your save and your settings into one folder next to the game, ready to send."
                                                 : report_ + ".",
                                 kAction));
            t.rows.push_back(row("tests", "Device tests", "Open", "Buttons, screen and speed checks, and the System info.", kOpens));
            tabs_.push_back(t);
        }
        if (tab_ >= int(tabs_.size())) tab_ = 0;
    }
    // Copies the files that help find a bug into "bug-report-<date>-<time>" next to the game (app/bug_report.cpp).
    static std::string makeBugReport() {
        const std::string folder = bugreport::make("", true);
        return !folder.empty() ? std::string("Done: folder ") + folder + " (next to the game)" : std::string("Nothing to copy yet");
    }
    int tab_ = 0, sel_ = 0, pickTab_ = -1;
    std::string report_;
    std::vector<Tab> tabs_;
};

// Controls and key bindings (0.28.0 the layout; 0.72.0, owner: "the key bindings" in the main menu's Options): every action
// with its keyboard keys - choose one and press a key to give it that key (an action that had the key gets this one's old
// key: they swap) - and the controller's buttons beside them; the mouse below. Saved in settings.cfg (core/keymap).
class ControlsScene : public Scene {
public:
    void update(App& app, const Input& in, uint32_t now) override {
        now_ = now;
        const int n = kRows + 1;  // (the last row: back to the defaults)
        if (capture_ >= 0) {
            const int k = keymap::takeKey();
            if (k != keymap::KNone) {
                const int act = kOrder[capture_];
                if (k == keymap::KEsc && act != keymap::Menu) {
                    note("Not changed", false);
                } else if (!keymap::bindable(k)) {
                    note(keymap::longName(k) + std::string(k == keymap::KF1 + 10 ? " is full screen" : " types numbers") +
                             " - choose another key",
                         true);
                    return;  // (still waiting)
                } else {
                    const int loser = keymap::bind(act, k);
                    keymap::save(app.settings());
                    app.settings().save();
                    std::string msg = keymap::actName(act) + std::string(": ") + keymap::longName(k);
                    if (loser >= 0) msg += "   " + std::string(keymap::actName(loser)) + ": " + keymap::allKeys(loser);
                    note(msg, false);
                    audio::play(audio::Sfx::Confirm);
                }
                capture_ = -1;
                return;
            }
            if (in.pressed(Btn::B) && in.mouse().rightClick) {  // (a right click gives up)
                capture_ = -1;
                note("Not changed", false);
            }
            return;
        }
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            app.pop();
            return;
        }
        if (in.pressed(Btn::A)) {
            if (sel_ == kRows) {
                keymap::reset();
                keymap::save(app.settings());
                app.settings().save();
                note("Every key is back to the defaults", false);
            } else {
                capture_ = sel_;
                keymap::takeKey();  // (the key that chose this row doesn't count)
                captureSince_ = now;
            }
        }
    }
    // while waiting for a key, nothing else reads the buttons (the key may be Space or Backspace)
    bool wantsAllButtons() const override { return capture_ >= 0; }
    bool animating() const override { return true; }
    // (the PC interface, board Key bindings) every action with its keys drawn as keys; the mouse beside them (under them at 4:3)
    void drawPc(Canvas& c, uint32_t now) {
        menupage::Page pg(c, "Options \xC2\xB7 Key bindings");
        const Rect r = pg.panel(812);
        const bool wide = r.w >= 700;
        const int lw = wide ? r.w - 236 : r.w, c1 = r.x + 8, c2 = r.x + (wide ? 196 : 206), c3 = r.x + lw - (wide ? 132 : 128);
        holo::label(c, c1, r.y, "Action", true);
        holo::label(c, c2, r.y, "Keyboard", true);
        holo::label(c, c3, r.y, "Controller", true);
        const int top = r.y + 17, rowH = wide ? 14 : 13;
        int y = top;
        for (int i = 0; i <= kRows; ++i) {
            if (i == 5 || i == 9 || i == 20 || i == kRows) y += wide ? 5 : 3;
            const bool sel = i == sel_;
            if (i == kRows) {
                const Rect b = wide ? Rect{r.x + lw + 20, r.y + r.h - 28, r.w - lw - 20, 28} : Rect{r.x + r.w - 130, r.y + r.h - 26, 130, 26};
                holo::button(c, b, "Back to the defaults", "", sel ? holo::Btn_::On : holo::Btn_::Plain);
                if (sel) c.frameRect(b.x - 2, b.y - 2, b.w + 4, b.h + 4, holo::trim(), 1);
                if (capture_ < 0) hits::add(b, [this, i]() { sel_ = i; });
                if (wide && !keymap::isDefault()) drawText(c, FONT_XS, b.x, b.y - 17, "Some keys are changed.", theme::dim);
                continue;
            }
            const Rect row{r.x, y, lw, rowH};
            if (sel) holo::row(c, row);
            if (capture_ < 0) hits::add(row, [this, i]() { sel_ = i; });
            const int act = kOrder[i], ty = y + (rowH - FONT_SM.lineHeight) / 2;
            drawText(c, FONT_SM, c1, ty, keymap::actName(act), sel ? theme::text : rgb(200, 212, 226));
            if (capture_ == i) {
                const bool on = ((now - captureSince_) / 450U) % 2U == 0U;
                drawText(c, FONT_SMB, c2, ty, on ? "Press a key..." : "", holo::trim());
                drawText(c, FONT_XS, c2 + 100, ty + 2, act == keymap::Menu ? "(right click: keep it)" : "(Esc: keep it)", theme::dim);
            } else {
                drawText(c, FONT_SMB, c2, ty, fitText(FONT_SMB, keymap::allKeys(act), c3 - c2 - 10), holo::tintText());
            }
            drawText(c, FONT_SM, c3, ty, fitText(FONT_SM, kPad[i], r.x + lw - c3), theme::dim);
            y += rowH;
        }
        // the mouse, which isn't bound
        static const char* const kMouse[6][2] = {{"Left click", "choose, open"}, {"Right click", "back"}, {"Right drag", "move the map"},
                                                 {"Wheel", "zoom, scroll lists"}, {"Number keys", "type numbers"}, {"F11, Alt+Enter", "full screen"}};
        if (wide) {
            const int mx = r.x + lw + 20, mw = r.x + r.w - mx;
            c.vline(r.x + lw + 9, r.y, r.y + r.h, theme::border, 160);
            holo::label(c, mx, r.y, "Mouse", true);
            int my = r.y + 20;
            for (const auto& m : kMouse) {
                drawText(c, FONT_SM, mx, my, m[0], rgb(200, 212, 226));
                drawTextAligned(c, FONT_SM, mx, my, mw, Align::Right, m[1], theme::dim);
                holo::rule(c, mx, mx + mw, my + 19, 34);
                my += 24;
            }
            my = menupage::words(c, FONT_XS, mx, my + 4, mw, "Edge scrolling is in Options > Controls.", theme::dim, 0, 13);
            holo::label(c, mx, my + 12, "How to change a key");
            menupage::words(c, FONT_SM, mx, my + 30, mw, keyText("Choose a row, press A or click it, then press the key you want. An action that had the key gets this one's old key."), theme::dim, 0, 16);
        } else {
            menupage::words(c, FONT_XS, r.x, r.y + r.h - 27, r.w - 144, "Mouse: left click = choose, right click = back, right drag = move the map, wheel = zoom and scroll. F11 or Alt+Enter: full screen. "
                                                                        "Number keys type numbers.", theme::dim, 2, 13);
        }
        if (!note_.empty() && int32_t(noteUntil_ - now) > 0) {
            const std::string s = fitText(FONT_SMB, note_, r.w - 40);
            const int w = textWidth(FONT_SMB, s) + 28;
            const Rect n{(pg.W - w) / 2, r.y + r.h - 28, w, 26};
            holo::glass(c, n, 2, noteBad_ ? theme::red : theme::green, 250);
            drawTextAligned(c, FONT_SMB, n.x, n.y + 6, n.w, Align::Center, s, noteBad_ ? rgb(255, 150, 140) : rgb(150, 236, 170));
        }
        if (capture_ >= 0) drawTextAligned(c, FONT_SM, 0, c.height() - 27, pg.W, Align::Center, "Press the key you want for " + std::string(keymap::actName(kOrder[capture_])), theme::text);
        else pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Change key"}, {"B", "Back"}});
    }
    void draw(App&, Canvas& c, uint32_t now) override {
        now_ = now;
        titleBackdrop(c, now);
        if (holo::on()) {
            drawPc(c, now);
            return;
        }
        drawTextAligned(c, FONT_LG, 0, 8, c.width(), Align::Center, "Controls and key bindings", theme::gold);
        const Rect r{12, 36, 616, 412};
        titlePanel(c, r, 12);
        const bool neon = artTitle();
        const TitlePal& pal = titlePal();
        const uint32_t ink = neon ? pal.label : theme::text, gold = neon ? pal.top : theme::gold;
        const uint32_t keyCol = neon ? pal.labelSel : theme::cyan, padCol = rgb(140, 220, 150), dim = neon ? pal.detail : theme::dim;
        const int c1 = r.x + 14, c2 = r.x + 236, c3 = r.x + 470;
        drawText(c, FONT_SMB, c1, r.y + 6, "Action", gold);
        drawText(c, FONT_SMB, c2, r.y + 6, "Keyboard (choose to change)", gold);
        drawText(c, FONT_SMB, c3, r.y + 6, "Controller", gold);
        const int rowH = 14, top = r.y + 23;
        for (int i = 0; i <= kRows; ++i) {
            const int y = top + i * rowH + (i == kRows ? 3 : 0) + (i >= 5 ? 3 : 0) + (i >= 9 ? 3 : 0) + (i >= 20 ? 3 : 0);
            const Rect row{r.x + 6, y - 1, r.w - 12, rowH};
            const bool sel = i == sel_;
            if (sel) {
                if (neon) {
                    c.fillRoundRect(row.x, row.y, row.w, row.h, 5, pal.selFill, 150);
                    c.frameRoundRect(row.x, row.y, row.w, row.h, 5, pal.selB, 1);
                } else {
                    c.fillRoundRect(row.x, row.y, row.w, row.h, 5, theme::panelHi, 240);
                    c.frameRoundRect(row.x, row.y, row.w, row.h, 5, theme::gold, 1);
                }
            }
            if (capture_ < 0) hits::add(row, [this, i]() { sel_ = i; });
            if (i == kRows) {
                const int w = drawText(c, FONT_SMB, c1, y, "Put every key back to the defaults", sel ? gold : ink);
                if (!keymap::isDefault()) drawText(c, FONT_XS, c1 + w + 10, y + 2, "(some keys are changed)", dim);
                continue;
            }
            const int act = kOrder[i];
            drawText(c, FONT_SM, c1, y, keymap::actName(act), sel ? gold : ink);
            if (capture_ == i) {
                const bool on = ((now - captureSince_) / 450U) % 2U == 0U;
                drawText(c, FONT_SMB, c2, y, on ? "Press a key..." : "", rgb(255, 214, 120));
                drawText(c, FONT_XS, c2 + 110, y + 2, act == keymap::Menu ? "(right click: keep it)" : "(Esc: keep it)", dim);
            } else {
                drawText(c, FONT_SM, c2, y, fitText(FONT_SM, keymap::allKeys(act), c3 - c2 - 10), keyCol);
            }
            drawText(c, FONT_SM, c3, y, kPad[i], padCol);
        }
        // the mouse, which isn't bound
        const int fy = r.y + r.h - 38;
        c.fillRect(r.x + 10, fy - 6, r.w - 20, 1, neon ? pal.frame : theme::border, 160);
        drawText(c, FONT_XS, c1, fy, "Mouse: point at a tile or row, left click = choose (A), right click = back (B), right drag moves the map,", dim);
        drawText(c, FONT_XS, c1, fy + 12, "the wheel zooms. Edge scrolling is in Options. F11 or Alt+Enter: full screen. Number keys type numbers.", dim);
        if (!note_.empty() && int32_t(noteUntil_ - now) > 0)
            drawTextAligned(c, FONT_SMB, r.x, r.y + r.h - 14, r.w, Align::Center, fitText(FONT_SMB, note_, r.w - 20),
                            noteBad_ ? rgb(255, 120, 110) : rgb(140, 230, 160));
        if (capture_ >= 0) {
            drawHintBar(c, {});
            drawText(c, FONT_SM, 12, c.height() - 22, "Press the key you want for " + std::string(keymap::actName(kOrder[capture_])), theme::dim);
        } else {
            drawHintBar(c, {{"A", "Change key"}, {"B", "Back"}});
        }
    }

private:
    static constexpr int kRows = 23;
    // the rows' order: the camera, the cursor, then the buttons
    static constexpr int kOrder[kRows] = {keymap::CamUp,  keymap::CamDown, keymap::CamLeft, keymap::CamRight, keymap::CamFast,
                                         keymap::Up,     keymap::Down,    keymap::Left,    keymap::Right,    keymap::A,
                                         keymap::B,      keymap::L1,      keymap::R1,      keymap::Start,    keymap::Menu,
                                         keymap::R2,     keymap::L2,      keymap::X,       keymap::Y,        keymap::Select,
                                         keymap::Nego,   keymap::Sheet,   keymap::Rules};
    static constexpr const char* kPad[kRows] = {"Right stick", "Right stick", "Right stick", "Right stick", "-",
                                                "D-pad / left stick", "D-pad / left stick", "D-pad / left stick", "D-pad / left stick", "A",
                                                "B", "L1 (LB)", "R1 (RB)", "View (Start)", "Menu",
                                                "Right trigger", "Left trigger", "X", "Y", "Click a stick", "-", "-", "-"};
    void note(const std::string& s, bool bad) {
        note_ = s;
        noteBad_ = bad;
        noteUntil_ = now_ + 4000;
    }
    int sel_ = 0, capture_ = -1;
    uint32_t now_ = 0, captureSince_ = 0, noteUntil_ = 0;
    std::string note_;
    bool noteBad_ = false;
};
constexpr int ControlsScene::kOrder[ControlsScene::kRows];
constexpr const char* ControlsScene::kPad[ControlsScene::kRows];

// ---------------------------------------------------------------- 0.68.0: the music player (owner: "a music player for the
// game ... where the player can put their own music in a folder so that they can play sound tracks that they want. The default
// music will be what we have currently. The title screen music should stay unchanged as well"; "only accessible at the game
// menu under options ... not accessible when viewing and playing on the game map"). Options -> Music player: what a game
// plays (the game soundtrack, My Music, both), in order or shuffled, every song ticked on or off, a song listened to here (the
// title's music comes back when you leave), the folder looked at again. audio/mixer.cpp keeps the choices.
class MusicScene : public Scene {
public:
    MusicScene() {
        folder_ = audio::musicFolder();
        build();
    }
    void update(App& app, const Input& in, uint32_t now) override {
        now_ = now;
        const int n = int(rows_.size());
        auto selectable = [&](int i) { return rows_[size_t(i)].kind != Row::Header && rows_[size_t(i)].kind != Row::Empty; };
        auto step = [&](int d, bool wrap) {  // the next row that can be chosen (the D-pad goes round; L1 / R1 stop at the ends)
            for (int k = 0, i = sel_; k < n; ++k) {
                i += d;
                if (i < 0 || i >= n) {
                    if (!wrap) return;
                    i = (i + n) % n;
                }
                if (selectable(i)) {
                    sel_ = i;
                    return;
                }
            }
        };
        if (in.pressed(Btn::Up)) step(-1, true);
        if (in.pressed(Btn::Down)) step(1, true);
        if (in.pressed(Btn::L1)) for (int k = 0; k < 10; ++k) step(-1, false);
        if (in.pressed(Btn::R1)) for (int k = 0; k < 10; ++k) step(1, false);
        if (listen_ >= 0) {  // a click on a song's listen button
            sel_ = listen_;
            listen();
            listen_ = -1;
        }
        if (in.pressed(Btn::A)) act(0);
        if (in.pressed(Btn::Left)) act(-1);
        if (in.pressed(Btn::Right)) act(1);
        if (in.pressed(Btn::X)) listen();
        if (openClick_) {  // (Windows) the folder in File Explorer
            openClick_ = false;
            if (!audio::showFolder(folder_)) {
                note_ = "Couldn't open the folder";
                noteUntil_ = now + 3000;
                noteBad_ = true;
            }
        }
        if (in.pressed(Btn::Y) || rescanClick_) {  // look in the folder again
            rescanClick_ = false;
            const int found = audio::rescanMusic();
            build();
            note_ = found == 0 ? "No MP3 files in the folder yet" : "Found " + std::to_string(found) + (found == 1 ? " song" : " songs");
            noteBad_ = found == 0;
            noteUntil_ = now + 3000;
            audio::play(audio::Sfx::Confirm);
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            if (listening_ >= 0 || audio::musicTrack() != audio::kTrackTitle) backToTitleTheme(700, 1500);
            app.pop();
        }
    }
    bool animating() const override { return true; }
    bool bareClickIsA(float, float) const override { return false; }  // (a click on empty space ticks nothing)
    void draw(App&, Canvas& c, uint32_t now) override {
        now_ = now;
        titleBackdrop(c, now);
        std::unique_ptr<menupage::Page> pg;
        Rect r{12, 40, 616, 404};
        if (holo::on()) {
            pg.reset(new menupage::Page(c, "Options \xC2\xB7 Music player"));
            const Rect in = pg->panel(700);
            r = Rect{in.x - 10, in.y - 8, in.w + 20, in.h + 16};
        } else {
            drawTextAligned(c, FONT_LG, 0, 10, c.width(), Align::Center, "Music player", theme::gold);
            titlePanel(c, r, 12);
        }
        const TitlePal& pal = titlePal();
        const bool neon = artTitle();
        const uint32_t ink = neon ? pal.label : theme::text, inkSel = neon ? pal.labelSel : theme::text;
        const uint32_t dim = neon ? pal.detail : theme::dim, gold = neon ? pal.top : theme::gold;
        // now playing (listening here)
        const int playing = audio::musicTrack();
        {
            const Rect np{r.x + 10, r.y + 8, r.w - 20, 40};
            std::string line = "The title screen plays its own theme. X on a song: listen to it here.";
            if (playing > audio::kTrackTitle && playing < audio::trackCount()) {
                line = "\xE2\x99\xAA " + audio::trackTitle(playing);
                const std::string by = audio::trackAlbum(playing);
                if (!by.empty()) line += "  \xC2\xB7  " + by;
            }
            drawText(c, FONT_SMB, np.x + 4, np.y + 2, fitText(FONT_SMB, line, np.w - 8), playing > audio::kTrackTitle ? gold : dim);
            const float pr = playing > audio::kTrackTitle ? audio::musicProgress() : -1.f;
            if (pr >= 0.f) {
                c.fillRect(np.x + 4, np.y + 24, np.w - 8, 4, neon ? rgb(60, 40, 90) : theme::border);
                c.fillRect(np.x + 4, np.y + 24, int(float(np.w - 8) * pr), 4, gold);
            }
        }
        // the list
        const int top = r.y + 54, rowH = 19, bottom = r.y + r.h - 40;
        const int vis = (bottom - top) / rowH;
        const int n = int(rows_.size());
        if (sel_ < scroll_) scroll_ = sel_;
        if (sel_ >= scroll_ + vis) scroll_ = sel_ - vis + 1;
        if (sel_ <= 3) scroll_ = 0;  // (the two choices and the first header stay in view at the top)
        scroll_ = std::max(0, std::min(scroll_, std::max(0, n - vis)));
        const std::vector<int> list = audio::musicPlaylist();
        for (int k = 0; k < vis && scroll_ + k < n; ++k) {
            const int i = scroll_ + k;
            const Row& row = rows_[size_t(i)];
            const int y = top + k * rowH;
            const Rect rr{r.x + 10, y, r.w - 20, rowH - 1};
            const bool sel = i == sel_;
            if (row.kind == Row::Header) {  // (a section the games don't play says so)
                const int mode = audio::musicMode();
                const bool unused = (row.track == 0 && mode == audio::kPlayMine) || (row.track == 1 && mode == audio::kPlayGame);
                const std::string head = row.text + (unused ? "  \xC2\xB7  NOT PLAYED IN GAMES" : "");
                drawText(c, FONT_XS, rr.x + 4, y + 6, head, unused ? dim : gold);
                c.fillRect(rr.x + 4 + textWidth(FONT_XS, head) + 8, y + 11, rr.w - textWidth(FONT_XS, head) - 16, 1, neon ? pal.frame : theme::border);
                continue;
            }
            if (row.kind == Row::Empty) {
                drawText(c, FONT_XS, rr.x + 4, y + 4, fitText(FONT_XS, row.text, rr.w - 8), dim);
                continue;
            }
            if (sel) selectedRow(c, rr, 6);
            const int idx = i;
            hits::add(rr, [this, idx] { sel_ = idx; });  // (pointing chooses the row; a click also presses A: tick / change)
            if (row.kind == Row::Mode || row.kind == Row::Order) {
                drawText(c, FONT_SMB, rr.x + 8, y + 2, row.kind == Row::Mode ? "In games, play:" : "Order:", sel ? inkSel : ink);
                const std::string v = row.kind == Row::Mode ? modeName(audio::musicMode()) : audio::musicShuffle() ? "Shuffled" : "In order";
                const std::string arrows = sel ? "\xE2\x97\x80  " + v + "  \xE2\x96\xB6" : v;
                drawText(c, FONT_SMB, rr.x + 150, y + 2, arrows, gold);
                continue;
            }
            // a track: its tick, title, artist, listen button
            const int t = row.track;
            const bool on = audio::trackOn(t);
            const bool counts = std::find(list.begin(), list.end(), t) != list.end();
            const Rect box{rr.x + 8, y + 3, 12, 12};
            if (holo::on()) menupage::tick(c, rr.x + 7, y + 2, on, counts);
            else {
                c.frameRect(box.x, box.y, box.w, box.h, sel ? gold : dim, 1);
                if (on) c.fillRect(box.x + 3, box.y + 3, 6, 6, counts ? theme::green : dim);
            }
            const bool here = playing == t;
            std::string title = (here ? "\xE2\x99\xAA " : "") + audio::trackTitle(t);
            const std::string by = audio::trackAlbum(t);
            const int tx = rr.x + 28, lw = rr.w - 28 - 50;
            const int titleW = std::min(textWidth(FONT_SM, title), by.empty() ? lw : lw * 3 / 5);
            drawText(c, FONT_SM, tx, y + 3, fitText(FONT_SM, title, titleW), here ? gold : on ? (sel ? inkSel : ink) : dim);
            if (!by.empty()) drawText(c, FONT_XS, tx + titleW + 10, y + 5, fitText(FONT_XS, by, lw - titleW - 10), dim);
            const Rect play{rr.x + rr.w - 44, y + 1, 40, rowH - 3};
            if (holo::on()) holo::button(c, play, "", "", here ? holo::Btn_::On : holo::Btn_::Plain);
            else drawPanel(c, play, here ? rgb(60, 48, 20) : rgb(20, 26, 46), here ? theme::gold : theme::border, 4, 220);
            drawTextAligned(c, FONT_XS, play.x, play.y + (holo::on() ? (play.h - FONT_XS.lineHeight) / 2 : 2), play.w, Align::Center, here ? "Stop" : "Listen", here ? theme::gold : theme::text);
            hits::addAction(play, [this, idx] { listen_ = idx; });
        }
        if (scroll_ > 0) drawTextAligned(c, FONT_XS, r.x, top - 11, r.w - 16, Align::Right, "\xE2\x96\xB2 more", dim);
        if (scroll_ + vis < n) drawTextAligned(c, FONT_XS, r.x, top + vis * rowH, r.w - 16, Align::Right, "\xE2\x96\xBC more", dim);
        drawScrollBar(c, Rect{r.x + r.w - 8, top, 4, vis * rowH - 2}, scroll_, vis, n, [this, vis, n](int dir) {  // (0.81.1, owner)
            sel_ = std::max(0, std::min(n - 1, sel_ + dir * std::max(1, vis - 1)));
        });
        // the folder
        const int fy = r.y + r.h - 38;
        c.fillRect(r.x + 10, fy - 4, r.w - 20, 1, neon ? pal.frame : theme::border);
        if (!note_.empty() && int32_t(noteUntil_ - now) > 0) drawText(c, FONT_SMB, r.x + 14, fy - 2, note_, noteBad_ ? theme::gold : theme::green);
        else drawText(c, FONT_XS, r.x + 14, fy, fitText(FONT_XS, "Your own music goes in this folder (MP3 files; folders inside it too):", r.w - 240), dim);
        const bool explorer = audio::canShowFolder();  // (Windows: a button opens the folder in File Explorer)
        drawText(c, FONT_XS, r.x + 14, fy + 13, fitText(FONT_XS, folder_, r.w - (explorer ? 236 : 150)), ink);
        const Rect again{r.x + r.w - 128, fy + 2, 114, 20};
        if (holo::on()) holo::button(c, again, "", "");
        else drawPanel(c, again, rgb(20, 26, 46), theme::border, 4, 220);
        drawTextAligned(c, FONT_XS, again.x, again.y + 4, again.w, Align::Center, "Look for new songs", theme::text);
        hits::addAction(again, [this] { rescanClick_ = true; });
        if (explorer) {
            const Rect open{again.x - 86, fy + 2, 80, 20};
            if (holo::on()) holo::button(c, open, "", "");
            else drawPanel(c, open, rgb(20, 26, 46), theme::border, 4, 220);
            drawTextAligned(c, FONT_XS, open.x, open.y + 4, open.w, Align::Center, "Open folder", theme::text);
            hits::addAction(open, [this] { openClick_ = true; });
        }
        if (pg) pg->hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Tick / change"}, {"X", "Listen"}, {"Y", "Look for new songs"}, {"B", "Back"}});
        else drawHintBar(c, {{"A", "Tick / change"}, {"X", "Listen"}, {"Y", "Look for new songs"}, {"B", "Back"}});
    }

private:
    struct Row {
        enum Kind { Mode, Order, Header, Track, Empty } kind;
        int track = -1;
        std::string text;
    };
    static const char* modeName(int m) { return m == audio::kPlayMine ? "My Music" : m == audio::kPlayBoth ? "Both" : "Game soundtrack"; }
    void build() {
        const int keep = sel_ < int(rows_.size()) && rows_[size_t(sel_)].kind == Row::Track ? rows_[size_t(sel_)].track : -1;
        rows_.clear();
        rows_.push_back({Row::Mode, -1, ""});
        rows_.push_back({Row::Order, -1, ""});
        rows_.push_back({Row::Header, 0, "GAME SOUNDTRACK"});
        for (int t = audio::kTrackAction; t < audio::kTracks; ++t)
            if (audio::trackAvailable(t)) rows_.push_back({Row::Track, t, ""});
        int mine = 0;
        for (int t = audio::kTracks; t < audio::trackCount(); ++t) ++mine;
        rows_.push_back({Row::Header, 1, "MY MUSIC  \xC2\xB7  " + std::to_string(mine) + (mine == 1 ? " song" : " songs")});
        if (mine == 0) rows_.push_back({Row::Empty, -1, keyText("No songs yet: put MP3 files in the folder below, then press Y (or click Look for new songs).")});
        if (const int skipped = audio::musicSkippedFiles())  // (FLAC, M4A, WAV ... aren't played)
            rows_.push_back({Row::Empty, -1, std::to_string(skipped) + (skipped == 1 ? " other music file is" : " other music files are") +
                                                 " not MP3 - only MP3 files play (convert them to MP3 to hear them)."});
        for (int t = audio::kTracks; t < audio::trackCount(); ++t) rows_.push_back({Row::Track, t, ""});
        sel_ = 0;
        for (int i = 0; i < int(rows_.size()); ++i)
            if (keep >= 0 && rows_[size_t(i)].kind == Row::Track && rows_[size_t(i)].track == keep) sel_ = i;
    }
    // A / click (0) or left / right (-1 / +1) on the chosen row
    void act(int dir) {
        if (sel_ < 0 || sel_ >= int(rows_.size())) return;
        const Row& row = rows_[size_t(sel_)];
        if (row.kind == Row::Mode) {
            audio::setMusicMode((audio::musicMode() + (dir < 0 ? 2 : 1)) % 3);
        } else if (row.kind == Row::Order) {
            audio::setMusicShuffle(!audio::musicShuffle());
        } else if (row.kind == Row::Track && dir == 0) {
            audio::setTrackOn(row.track, !audio::trackOn(row.track));
        } else {
            return;
        }
        audio::play(audio::Sfx::Toggle);
    }
    void listen() {
        if (sel_ < 0 || sel_ >= int(rows_.size()) || rows_[size_t(sel_)].kind != Row::Track) return;
        const int t = rows_[size_t(sel_)].track;
        if (audio::musicTrack() == t) {  // listening to it: back to the title's theme
            backToTitleTheme(500, 1200);
            listening_ = -1;
        } else {
            audio::musicTo(t, 400, 600);
            listening_ = t;
        }
    }
    static void backToTitleTheme(int outMs, int inMs) {  // (the title's theme; without its file, quiet as before)
        if (audio::trackAvailable(audio::kTrackTitle)) audio::musicTo(audio::kTrackTitle, outMs, inMs);
        else audio::musicFadeOut(outMs);
    }
    std::vector<Row> rows_;
    std::string folder_, note_;
    uint32_t noteUntil_ = 0, now_ = 0;
    int sel_ = 0, scroll_ = 0, listen_ = -1, listening_ = -1;
    bool rescanClick_ = false, openClick_ = false, noteBad_ = false;
};

class TestsMenuScene : public Scene {
public:
    void update(App& app, const Input& in, uint32_t) override {
        const int n = 4;
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
            app.pop();
            return;
        }
        if (in.pressed(Btn::A)) {
            switch (sel_) {
                case 0: app.push(makeButtonTestScene()); break;
                case 1: app.push(makeDisplayTestScene()); break;
                case 2: app.push(makeSystemInfoScene(app)); break;
                case 3: app.pop(); break;
            }
        }
    }
    bool animating() const override { return true; }
    void draw(App&, Canvas& c, uint32_t now) override {
        titleBackdrop(c, now);
        std::unique_ptr<menupage::Page> pg;
        if (holo::on()) pg.reset(new menupage::Page(c, "Options \xC2\xB7 Device tests"));
        else drawTextAligned(c, FONT_LG, 0, 40, c.width(), Align::Center, "Device tests", theme::gold);
        std::vector<MenuItem> items = {{"Button test", "Check that every button is detected"},
                                       {"Screen test", "Colours, orientation and screen edges"},
                                       {"System info", "Device details and speed benchmark"},
                                       {"Back", ""}};
        Rect menu{(c.width() - 340) / 2, holo::on() ? 150 : 110, 340, 4 * 40};
        titlePanel(c, Rect{menu.x - 14, menu.y - 12, menu.w + 28, menu.h + 18}, 12);
        titleMenu(c, menu, items, sel_, now, &sel_);
        if (pg) pg->hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Open"}, {"B", "Back"}});
        else drawHintBar(c, {{"A", "Open"}, {"B", "Back"}});
    }

private:
    int sel_ = 0;
};

}  // namespace

std::unique_ptr<Scene> makeTitleScene() { return std::unique_ptr<Scene>(new TitleScene()); }
// (0.91.19) the title's look for the Online game screens (title_ui.h)
void titleScreenBackdrop(Canvas& c, uint32_t now) { titleBackdrop(c, now); }
void titleScreenPanel(Canvas& c, Rect r, int radius) { titlePanel(c, r, radius); }
void titleScreenMenu(Canvas& c, Rect r, const std::vector<MenuItem>& items, int selected, uint32_t now, int* pick, int rowH) {
    titleMenu(c, r, items, selected, now, pick, rowH);
}
bool titleScreenAnimated() { return artTitle(); }
std::unique_ptr<Scene> makeTestsMenuScene() { return std::unique_ptr<Scene>(new TestsMenuScene()); }
std::unique_ptr<Scene> makeOptionsScene() { return std::unique_ptr<Scene>(new OptionsScene()); }

// Campaigns / Modules (0.28.0, owner): placeholders - the entries are greyed out for now.
namespace {
class ComingSoonScene : public Scene {
public:
    ComingSoonScene(std::string title, std::string sub, std::vector<std::string> entries)
        : title_(std::move(title)), sub_(std::move(sub)), entries_(std::move(entries)) {}
    void update(App& app, const Input& in, uint32_t) override {
        if (in.pressed(Btn::B) || in.pressed(Btn::A) || in.pressed(Btn::Menu)) app.pop();
    }
    bool animating() const override { return artTitle(); }  // (0.59.70: the Retrowave / Voidfall backdrop moves)
    void draw(App&, Canvas& c, uint32_t now) override {
        titleBackdrop(c, now);
        drawTextAligned(c, FONT_XL, 0, 40, c.width(), Align::Center, title_, theme::gold);
        drawTextAligned(c, FONT_MD, 0, 86, c.width(), Align::Center, sub_, theme::dim);
        const int n = int(entries_.size());
        Rect r{170, 140, 300, n * 44 + 20};
        titlePanel(c, r, 12);
        for (int i = 0; i < n; ++i) {
            const int y = r.y + 14 + i * 44;
            c.fillRoundRect(r.x + 12, y, r.w - 24, 36, 8, rgb(24, 28, 40));
            drawText(c, FONT_MDB, r.x + 26, y + 4, entries_[size_t(i)], rgb(90, 96, 112));
            drawText(c, FONT_XS, r.x + 26, y + 21, "Coming soon", rgb(70, 74, 90));
        }
        drawHintBar(c, {{"B", "Back"}});
    }

private:
    std::string title_, sub_;
    std::vector<std::string> entries_;
};
// Campaigns (0.30.0, owner's Big Push): each one has its backdrop across the top, and moving
// between them fades one picture into the next. None can be played yet; Twilight's Fall is
// there, greyed out.
class CampaignScene : public Scene {
public:
    struct Entry {
        const char* name;
        const char* pic;  // art/<pic>-pc.jpg / -miyoo.jpg
        const char* blurb;
        bool open;        // planned for a later update (Twilight's Fall: not planned yet); none is playable
        bool playable = false;  // (0.89.1) Twilight's Fall: its own game mode, set up on the New Game screen
    };
    CampaignScene() {
        entries_ = {{"Eve of the Fall", "eve_of_the_fall",
                     "The last days of the Lazax. The emperor still sits on Mecatol Rex, but the great houses are already "
                     "counting the fleets they will need when the throne falls.", true},
                    {"Fated Expedition", "fated_expedition",
                     "A fleet goes out beyond the charted lanes, and something out there has been waiting for it.", true},
                    {"Trade Wars", "trade_wars",
                     "When contracts are worth more than planets, every deal is a weapon and every partner a rival.", true},
                    {"Twilight's Fall", "twilights_fall",
                     "The crown shatters. Play one of the eight Mahact kings: abilities, unit upgrades, genomes and paradigms are "
                     "spliced in play, edicts replace agendas, and there is no technology deck. Press A to set up a game.", false, true}};
        pics_.resize(entries_.size());
        tried_.assign(entries_.size(), false);
    }
    void update(App& app, const Input& in, uint32_t now) override {
        const int n = int(entries_.size());
        int prev = sel_;
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        if (sel_ != prev) {
            from_ = prev;
            fadeAt_ = now;
        }
        // (0.89.91, owner: "a separate continue for Twilight's Fall") its own saved game: A continues it, X sets up a new one
        if (checkTimer_++ % 60 == 0) saved_ = GameSession::twilightSaved();
        const bool play = entries_[size_t(sel_)].playable;
        if (in.pressed(Btn::A)) {
            if (play && saved_) {
                std::unique_ptr<GameSession> s(new GameSession());
                s->setSavePath(GameSession::twilightPath());
                std::string err;
                if (s->loadSaved(&err)) {
                    audio::play(audio::Sfx::Confirm);
                    app.push(makeGameScene(std::move(s)));
                } else {
                    error_ = "Couldn't load the saved game: " + err;
                    errorAt_ = now;
                }
                checkTimer_ = 0;
            } else if (play) {
                audio::play(audio::Sfx::Confirm);
                app.push(makeNewGameScene(true));
                checkTimer_ = 0;
            } else {
                toast_ = now;
            }
        }
        if (in.pressed(Btn::X) && play && saved_) {
            audio::play(audio::Sfx::Confirm);
            app.push(makeNewGameScene(true));
            checkTimer_ = 0;
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) app.pop();
    }
    bool animating() const override { return true; }
    // (the PC interface, board Campaigns) the picture fills the opening; the list and the chosen one's story over it
    void drawPc(Canvas& c, uint32_t now) {
        drawSpaceBackground(c, true);
        const int ox = c.viewX(), vw = c.width();
        c.setView(0, c.fullWidth());
        c.resetClip();
        const float fade = fadeAt_ ? std::min(1.f, float(now - fadeAt_) / 900.f) : 1.f;
        if (fade < 1.f && from_ >= 0) backdropPc(c, from_, 255);
        backdropPc(c, sel_, fade < 1.f && from_ >= 0 ? int(fade * fade * (3.f - 2.f * fade) * 255.f) : 255);
        for (int k = 0; k < 90; ++k) c.fillRect(0, 34 + k, c.width(), 1, rgb(4, 6, 14), (90 - k) * 3 / 2);  // (dark where the words are)
        c.setView(ox, vw);
        menupage::Page pg(c, "Campaigns", "Back to menu");
        const Entry& e = entries_[size_t(sel_)];
        const int x0 = pg.in.x + 14;
        holo::gradient(c, FONT_XL, x0, 50, e.name, 1.5f, 5, 22);
        {
            const std::string s = e.playable ? (saved_ ? "Game mode \xC2\xB7 a game in progress" : "Game mode \xC2\xB7 playable now") : e.open ? "Campaign \xC2\xB7 coming soon" : "Not available yet";
            c.fillRect(x0 - 6, 88, textWidth(FONT_SMB, s) + 12, 20, rgb(4, 8, 14), 190);
            drawText(c, FONT_SMB, x0, 90, s, e.playable ? holo::trim() : rgb(205, 214, 226));
        }
        const int n = int(entries_.size()), rh = 36;
        const Rect list{x0, 424 - n * rh - 16, std::min(290, (pg.W - 80) * 42 / 100), n * rh + 14};
        holo::glass(c, list, 1, 0, 236);
        for (int i = 0; i < n; ++i) {
            const Rect r{list.x + 7, list.y + 7 + i * rh, list.w - 14, rh - 3};
            const bool sel = i == sel_, play = entries_[size_t(i)].playable;
            hits::add(r, [this, i, now]() {
                if (sel_ != i) from_ = sel_, fadeAt_ = now, sel_ = i;
            });
            if (sel) holo::row(c, r);
            const std::string note = play ? "game mode" : "coming soon";
            const float gap = capsWidth(FONT_CAPB, entries_[size_t(i)].name, 1.4f) + textWidth(FONT_XS, note) + 30 > r.w ? 0.4f : 1.4f;
            drawCaps(c, FONT_CAPB, r.x + 10, r.y + (r.h - FONT_CAPB.lineHeight) / 2, entries_[size_t(i)].name, play ? (sel ? rgb(255, 255, 255) : holo::trim()) : sel ? theme::text : theme::dim, gap);
            drawTextAligned(c, FONT_XS, r.x, r.y + (r.h - FONT_XS.lineHeight) / 2, r.w - 9, Align::Right, note, play ? holo::tintText() : theme::faint);
        }
        const int px = list.x + list.w + 14;
        const Rect box{px, list.y, std::min(430, pg.in.x + pg.in.w - 14 - px), list.h};
        holo::glass(c, box, 1, 0, 236);
        std::string blurb = e.blurb;
        const size_t k = blurb.find(" Press A to set up a game.");
        if (k != std::string::npos) blurb.erase(k);
        int y = menupage::words(c, FONT_SM, box.x + 14, box.y + 11, box.w - 28, blurb, theme::text, 6, 17) + 4;
        if (toast_ && now - toast_ < 1800) drawText(c, FONT_SMB, box.x + 14, box.y + box.h - 27, "This campaign isn't playable yet.", holo::trim());
        else if (e.playable && saved_) {
            drawText(c, FONT_XS, box.x + 14, y, "You have a game in progress.", holo::trim());
            const Rect a{box.x + 12, box.y + box.h - 38, (box.w - 32) * 58 / 100, 28}, b{a.x + a.w + 8, a.y, box.w - 32 - a.w, 28};
            holo::button(c, a, "Continue", "A", holo::Btn_::Primary, true);
            holo::button(c, b, "New game", "X");
            hits::addButton(a, Btn::A);
            hits::addButton(b, Btn::X);
        } else if (e.playable) {
            const Rect a{box.x + 12, box.y + box.h - 38, box.w - 24, 28};
            holo::button(c, a, "Set up a game", "A", holo::Btn_::Primary, true);
            hits::addButton(a, Btn::A);
        } else {
            drawText(c, FONT_XS, box.x + 14, box.y + box.h - 24, "Twilight's Fall can be played now.", theme::dim);
        }
        if (!error_.empty() && now - errorAt_ < 4000) {
            c.fillRect(x0 - 6, list.y - 26, textWidth(FONT_SMB, error_) + 12, 20, rgb(20, 4, 4), 220);
            drawText(c, FONT_SMB, x0, list.y - 24, error_, theme::red);
        }
        if (e.playable && saved_) pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Continue"}, {"X", "New game"}, {"B", "Back"}});
        else if (e.playable) pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Set up a game"}, {"B", "Back"}});
        else pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"B", "Back"}});
    }
    // the picture over the whole opening (cropped to its shape, its middle kept)
    void backdropPc(Canvas& c, int i, int alpha) {
        const Entry& e = entries_[size_t(i)];
        const int w = c.pw(), h = c.Y(c.height() - 40) - c.Y(30);
        Image& pic = full_[size_t(i)];
        if (pic.w != w && !(tried_[size_t(i)] && pic.empty())) {
            tried_[size_t(i)] = true;
            Image src;
            if (loadPicture(e.pic, src) && src.w > 0 && src.h > 0) {
                const float s = std::max(float(w) / float(src.w), float(h) / float(src.h));
                const Image big = resizeImage(src, std::max(w, int(float(src.w) * s + 0.5f)), std::max(h, int(float(src.h) * s + 0.5f)));
                pic.w = w, pic.h = h;
                pic.px.resize(size_t(w) * size_t(h));
                const int sx = (big.w - w) / 2, sy = (big.h - h) / 5;
                for (int y = 0; y < h; ++y) std::copy_n(big.px.begin() + long(size_t(y + sy) * size_t(big.w) + size_t(sx)), size_t(w), pic.px.begin() + long(size_t(y) * size_t(w)));
            } else {
                LOG("campaigns: no picture %s", e.pic);
            }
        }
        if (!pic.empty()) c.pxBlit(pic, 0, c.Y(30), alpha);
        else c.fillRect(0, 30, c.width(), c.height() - 70, rgb(20, 14, 30), alpha * 3 / 4);
    }
    std::vector<Image> full_ = std::vector<Image>(8);
    void draw(App&, Canvas& c, uint32_t now) override {
        if (holo::on()) {
            drawPc(c, now);
            return;
        }
        drawSpaceBackground(c, false);
        const int bannerH = 300;
        const float fade = fadeAt_ ? std::min(1.f, float(now - fadeAt_) / 900.f) : 1.f;
        if (fade < 1.f && from_ >= 0) drawBackdrop(c, from_, bannerH, 255);
        drawBackdrop(c, sel_, bannerH, fade < 1.f && from_ >= 0 ? int(fade * fade * (3.f - 2.f * fade) * 255.f) : 255);
        // a dark fall-off at the foot of the picture, where the text sits
        for (int k = 0; k < 60; ++k) c.fillRect(0, bannerH - 60 + k, c.width(), 1, rgb(4, 6, 14), k * 4);
        const Entry& e = entries_[size_t(sel_)];
        // 0.32.0 (owner): the campaigns stay greyed out until they can be played; the pictures keep their colour
        drawText(c, FONT_XL, 22, bannerH - 52, e.name, e.playable ? theme::gold : rgb(150, 156, 170));
        drawText(c, FONT_SM, 24, bannerH - 18,
                 e.playable ? (saved_ ? "Game mode \xC2\xB7 a game in progress" : "Game mode \xC2\xB7 A: set up a game")
                 : e.open   ? "Campaign \xC2\xB7 coming soon"
                            : "Not available yet",
                 e.playable ? theme::text : theme::dim);
        drawTextAligned(c, FONT_SMB, 0, 8, c.width() - 12, Align::Right, "CAMPAIGNS", rgb(230, 220, 200));
        // the list, and the chosen one's story
        const int ly = bannerH + 10;
        for (int i = 0; i < int(entries_.size()); ++i) {
            const Rect r{16, ly + i * 34, 220, 30};
            const bool sel = i == sel_;
            hits::add(r, [this, i, now]() {
                if (sel_ != i) {
                    from_ = sel_;
                    fadeAt_ = now;
                    sel_ = i;
                }
            });
            c.fillRoundRect(r.x, r.y, r.w, r.h, 7, sel ? rgb(30, 34, 46) : rgb(16, 20, 32), 235);
            if (sel) c.frameRoundRect(r.x, r.y, r.w, r.h, 7, rgb(110, 116, 132), 1);
            const bool play = entries_[size_t(i)].playable;
            drawText(c, FONT_MDB, r.x + 12, r.y + 6, entries_[size_t(i)].name,
                     play ? (sel ? theme::gold : theme::goldDim) : sel ? rgb(140, 146, 160) : rgb(84, 90, 104));
        }
        drawPanel(c, Rect{250, ly, 374, 134}, theme::panel, theme::border, 10, 235);
        int ty = ly + 10;
        std::string blurb = e.blurb;
        if (e.playable && saved_) {  // (0.89.91) "Press A to set up a game." -> the saved game's keys
            const size_t k = blurb.find(" Press A to set up a game.");
            if (k != std::string::npos) blurb.erase(k);
        }
        for (const std::string& l : wrapText(FONT_SM, keyText(blurb), 350)) {
            drawText(c, FONT_SM, 262, ty, l, theme::text);
            ty += 17;
        }
        if (e.playable && saved_) {  // (inside the panel, under the story)
            int gy = ly + 134 - 10;
            const std::vector<std::string> ls = wrapText(FONT_SMB, keyText("You have a game in progress: A continues it, X starts a new one."), 350);
            gy -= int(ls.size()) * 15;
            for (const std::string& l : ls) {
                drawTextAligned(c, FONT_SMB, 250, gy, 374, Align::Center, l, theme::gold);
                gy += 15;
            }
        }
        if (toast_ && now - toast_ < 1800)
            drawTextAligned(c, FONT_SMB, 250, ly + 108, 374, Align::Center, "This campaign isn't playable yet.", theme::gold);
        if (!error_.empty() && now - errorAt_ < 4000) drawTextAligned(c, FONT_SMB, 0, ly - 22, c.width(), Align::Center, error_, theme::red);
        if (e.playable && saved_) drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Continue"}, {"X", "New game"}, {"B", "Back"}});
        else if (e.playable) drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Play"}, {"B", "Back"}});
        else drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"B", "Back"}});
    }

private:
    void drawBackdrop(Canvas& c, int i, int bannerH, int alpha) {
        const Entry& e = entries_[size_t(i)];
        if (!e.pic[0]) {  // no picture: a dim, empty sky
            c.fillRect(0, 0, c.width(), bannerH, rgb(8, 10, 20), alpha * 3 / 4);
            return;
        }
        if (!tried_[size_t(i)]) {
            tried_[size_t(i)] = true;
            Image src;
            if (loadPicture(e.pic, src)) {
                // fitted once to the banner in real pixels (sharp on the PC picture)
                const int w = c.X(c.width()) - c.X(0), h = c.Y(bannerH) - c.Y(0);
                pics_[size_t(i)] = resizeImage(src, w, h);
            } else {
                LOG("campaigns: no picture %s", e.pic);
            }
        }
        if (pics_[size_t(i)].empty()) {
            c.fillRect(0, 0, c.width(), bannerH, rgb(20, 14, 30), alpha * 3 / 4);
            return;
        }
        if (c.fullWidth() > c.width()) {  // widescreen (0.46.0): a soft, darkened copy fills the sides
            Wide& wd = wide_[size_t(i)];
            if (wd.sides.w != c.pw() || wd.pic.w != pics_[size_t(i)].w) {
                wd.sides = blurredSides(pics_[size_t(i)], c.pw(), pics_[size_t(i)].h);
                wd.pic = fadedEdges(pics_[size_t(i)], c.S(40));
            }
            const Rect clip = c.clip();
            c.setClip(Rect{-c.viewX(), 0, c.fullWidth(), c.height()});  // (the sides are outside the centred view)
            c.pxBlit(wd.sides, 0, c.Y(0), alpha);
            c.setClip(clip);
            c.pxBlit(wd.pic, c.X(0), c.Y(0), alpha);
            return;
        }
        c.pxBlit(pics_[size_t(i)], c.X(0), c.Y(0), alpha);
    }
    // the picture blurred, darkened and stretched to w x h (behind it on a widescreen)
    static Image blurredSides(const Image& src, int w, int h) {
        const int sw = std::max(8, src.w / 8), sh = std::max(6, src.h / 8);
        Image sm = resizeImage(src, sw, sh);
        for (int pass = 0; pass < 3; ++pass) {  // a box blur, across then down
            std::vector<uint32_t> tmp = sm.px;
            auto at = [&](int x, int y) { return tmp[size_t(std::clamp(y, 0, sh - 1)) * size_t(sw) + size_t(std::clamp(x, 0, sw - 1))]; };
            for (int y = 0; y < sh; ++y)
                for (int x = 0; x < sw; ++x) {
                    int r = 0, g = 0, b = 0;
                    for (int k = -2; k <= 2; ++k) {
                        const uint32_t p = pass % 2 ? at(x, y + k) : at(x + k, y);
                        r += int((p >> 16) & 255);
                        g += int((p >> 8) & 255);
                        b += int(p & 255);
                    }
                    sm.px[size_t(y) * size_t(sw) + size_t(x)] = 0xFF000000u | uint32_t(r / 5) << 16 | uint32_t(g / 5) << 8 | uint32_t(b / 5);
                }
        }
        Image out;
        out.w = w;
        out.h = h;
        out.px.resize(size_t(w) * size_t(h));
        for (int y = 0; y < h; ++y) {  // smooth enlargement, darkened
            const float fy = std::clamp((float(y) + 0.5f) * float(sh) / float(h) - 0.5f, 0.f, float(sh - 1));
            const int y0 = int(fy), y1 = std::min(sh - 1, y0 + 1);
            const float ty = fy - float(y0);
            for (int x = 0; x < w; ++x) {
                const float fx = std::clamp((float(x) + 0.5f) * float(sw) / float(w) - 0.5f, 0.f, float(sw - 1));
                const int x0 = int(fx), x1 = std::min(sw - 1, x0 + 1);
                const float tx = fx - float(x0);
                uint32_t o = 0xFF000000u;
                for (int sh8 = 0; sh8 <= 16; sh8 += 8) {
                    auto ch = [&](int xx, int yy) { return float((sm.px[size_t(yy) * size_t(sw) + size_t(xx)] >> sh8) & 255u); };
                    const float v = (ch(x0, y0) * (1.f - tx) + ch(x1, y0) * tx) * (1.f - ty) + (ch(x0, y1) * (1.f - tx) + ch(x1, y1) * tx) * ty;
                    o |= uint32_t(std::clamp(v * 0.45f, 0.f, 255.f)) << sh8;
                }
                out.px[size_t(y) * size_t(w) + size_t(x)] = o;
            }
        }
        return out;
    }
    // the picture with its left and right edges fading out over `edge` pixels (premultiplied)
    static Image fadedEdges(const Image& src, int edge) {
        Image out = src;
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x) {
                const int d = std::min(x, out.w - 1 - x);
                if (d >= edge) continue;
                const float k = float(d) / float(std::max(1, edge));
                const float a = k * k * (3.f - 2.f * k);
                uint32_t& p = out.px[size_t(y) * size_t(out.w) + size_t(x)];
                uint32_t q = 0;
                for (int sh8 = 0; sh8 <= 24; sh8 += 8) q |= uint32_t(float((p >> sh8) & 255u) * a + 0.5f) << sh8;
                p = q;
            }
        return out;
    }
    struct Wide {
        Image sides, pic;
    };
    std::vector<Wide> wide_ = std::vector<Wide>(8);
    std::vector<Entry> entries_;
    std::vector<Image> pics_;
    std::vector<bool> tried_;
    int sel_ = 0, from_ = -1;
    uint32_t fadeAt_ = 0, toast_ = 0;
    bool saved_ = false;  // (0.89.91) a Twilight's Fall game is saved (its own slot)
    int checkTimer_ = 0;
    std::string error_;
    uint32_t errorAt_ = 0;
};
std::unique_ptr<Scene> makeCampaignScene() { return std::unique_ptr<Scene>(new CampaignScene()); }

// Modules (0.31.0, roadmap Stage 11, owner: "the ruleset changes depending on which module is active"):
// the base game and Prophecy of Kings are always in; the rest are ticked here and saved with each new game.
class ModulesScene : public Scene {
public:
    struct Mod {
        int bit;  // 0 = always on
        const char* name;
        const char* about;
        bool ready;  // can be ticked yet
    };
    ModulesScene() {
        // (0.32.1, owner: Thunder's Edge right under the base game - the official expansions first)
        mods_ = {{0, "Base game + Prophecy of Kings", "Always in: the factions, cards, tiles and rules you play now.", true},
                 {ti::kModThundersEdge, "Thunder's Edge",
                  "Its 5 factions, new systems, space stations, neutral units, the expedition, breakthroughs, the "
                  "Fracture, cards and relics. Its galactic events: New Game > Game options.", true},
                 {ti::kModUncharted, "Uncharted Space",
                  "Fan-made (by the Discordant Stars team): 24 new systems with legendary planets, 30 action cards, "
                  "16 exploration cards (Star Charts add systems to the board) and 7 relics.", true},
                 {ti::kModDiscordant, "Discordant Stars",
                  "Fan-made: 34 more factions, coming in batches (the playable ones join the faction list). Faction "
                  "breakthroughs are off with it.", true},
                 {ti::kModAbsol, "Absol's Agendas",
                  "Fan-made (by Absol197): a 60-card agenda deck that replaces the normal one - reworked agendas, "
                  "new ones and Emergency Sessions. The top voter is often rewarded.", true}};
        // (0.88.2, owner: "Codex: let's move it") Codex updates and the galactic events list moved to New Game > Game options
        // (0.82.0) Monuments+: the base game's, Prophecy of Kings' and the Keleres' 25 monuments; Thunder's Edge's in 0.82.1,
        // Discordant Stars' 35 in 0.82.2 - 0.82.4 (all 66 cards)
        mods_.insert(mods_.end(), Mod{ti::kModMonuments, "Monuments+",
                                          "Fan-made (Cacotopos, after Blarknob's Monuments): a monument for each faction, placed with Construction, "
                                          "each with its own ability; 3 action cards, 2 agendas, 2 secrets.",
                                          true});
        // (0.83.0) Blue Reverie: its factions one by one - (0.85.3, owner 2026-11-24 13:08: "get rid of the blue reverie box ... we'll
        // keep these as unlockables through the leagues") no box: a game has the module when any of its factions is unlocked
    }
    void update(App& app, const Input& in, uint32_t) override {
        if (!read_) {
            read_ = true;
            on_ = app.settings().getInt("modules", ti::kModCodex) & ~ti::kModTwilight;  // (0.89.1: Twilight's Fall is on the Campaigns screen)
        }
        events_ = app.settings().getInt("events", 0);  // (the events list may have changed it)
        const int n = int(mods_.size());
        const bool cards = holo::on();  // (two across: the arrows move over them)
        if (cards) {
            if (in.pressed(Btn::Up) && sel_ >= 2) sel_ -= 2;
            if (in.pressed(Btn::Down)) sel_ = std::min(n - 1, sel_ + 2 < n + (sel_ % 2) ? sel_ + 2 : sel_);
            if (in.pressed(Btn::Left) && sel_ % 2) --sel_;
            if (in.pressed(Btn::Right) && !(sel_ % 2) && sel_ + 1 < n) ++sel_;
        } else {
            if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
            if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        }
        if (in.pressed(Btn::A) || (!cards && (in.pressed(Btn::Left) || in.pressed(Btn::Right)))) {
            const Mod& m = mods_[size_t(sel_)];
            if (m.bit < 0) {  // galactic events: their own list
                if (on_ & ti::kModThundersEdge) {
                    note_.clear();
                    app.push(makeEventsScene());
                    audio::play(audio::Sfx::Toggle);
                } else {
                    note_ = "Tick Thunder's Edge first - galactic events are part of it.";
                }
            } else if (m.bit && m.ready) {
                on_ ^= m.bit;
                app.settings().setInt("modules", on_);
                app.settings().save();
                audio::play(audio::Sfx::Toggle);
            } else if (m.bit) {
                note_ = "Not ready yet - it will be in a coming update.";
            }
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) app.pop();
    }
    bool animating() const override { return artTitle(); }  // (0.59.70: the Retrowave / Voidfall backdrop moves)
    // (the PC interface) the expansions as cards, two across
    void drawPc(Canvas& c) {
        menupage::Page pg(c, "Modules", "Back to menu");
        const Rect r = pg.panel(760);
        holo::label(c, r.x, r.y, "Expansions and add-ons for your next new game", true);
        const int n = int(mods_.size()), gap = 10, w = (r.w - gap) / 2, rows = (n + 1) / 2, h = std::min(112, (r.h - 20 - 56 - (rows - 1) * gap) / rows);
        for (int i = 0; i < n; ++i) {
            const Mod& m = mods_[size_t(i)];
            const Rect b{r.x + (i % 2) * (w + gap), r.y + 20 + (i / 2) * (h + gap), w, h};
            const bool sel = i == sel_, ticked = m.bit == 0 || (on_ & m.bit);
            hits::add(b, [this, i]() { sel_ = i; });
            holo::glass(c, b, ticked ? 2 : 0, ticked ? holo::tint() : theme::border, 236, false);
            if (sel) holo::row(c, b), c.frameRect(b.x - 2, b.y - 2, b.w + 4, b.h + 4, holo::trim(), 1);
            menupage::tick(c, b.x + 12, b.y + 12, ticked, m.bit != 0 && m.ready);
            drawText(c, FONT_MDB, b.x + 36, b.y + 9, fitText(FONT_MDB, m.name, b.w - 44), !m.ready ? theme::faint : theme::text);
            menupage::words(c, FONT_XS, b.x + 36, b.y + 31, b.w - 48, m.about, theme::dim, std::max(1, (b.h - 36) / 14), 14);
        }
        const int fy = r.y + r.h - 46;  // (the chosen one's words in full)
        if (!note_.empty()) menupage::words(c, FONT_SMB, r.x, fy + 6, r.w, note_, holo::trim(), 2);
        else menupage::words(c, FONT_XS, r.x, fy, r.w, mods_[size_t(sel_)].about, theme::text, 2, 14);
        drawText(c, FONT_XS, r.x, r.y + r.h - 13, fitText(FONT_XS, "Games already started keep the modules they began with. Codex updates and galactic events: New game > Game options.", r.w), theme::dim);
        pg.hints({{"D-PAD", "Choose"}, {"A", "Tick / untick"}, {"B", "Back"}});
    }
    void draw(App&, Canvas& c, uint32_t now) override {
        titleBackdrop(c, now);
        if (holo::on()) {
            drawPc(c);
            return;
        }
        const int n = int(mods_.size());
        // (0.82.0: eight rows with Monuments+ - the title moves up so each row keeps room for two lines of description)
        const int top = n > 8 ? -22 : n > 7 ? -18 : 0;  // (0.83.0: nine with Blue Reverie)
        drawTextAligned(c, FONT_XL, 0, 30 + top, c.width(), Align::Center, "Modules", theme::gold);
        if (n <= 8)  // (0.83.0: with nine rows the panel takes its place)
            drawTextAligned(c, FONT_SM, 0, 74 + top, c.width(), Align::Center, "Expansions and add-ons for your next new game", theme::dim);
        // (0.88.2: six rows again - Codex and the galactic events went to Game options - rows of 53 keep two description lines inside)
        const int rowH = n > 8 ? 42 : n > 7 ? 44 : n > 6 ? 45 : 53;  // (0.81.0: seven rows with Absol's Agendas; eight: Monuments+)
        const Rect panel{60, n > 8 ? 48 : n > 7 ? 72 : n > 6 ? 96 : 92, 520, n * rowH + 12};
        titlePanel(c, panel, 12);
        for (int i = 0; i < n; ++i) {
            Mod m = mods_[size_t(i)];
            const Rect r{panel.x + 10, panel.y + 6 + i * rowH, panel.w - 20, rowH - 3};
            const bool sel = i == sel_;
            hits::add(r, [this, i]() { sel_ = i; });
            if (sel) {
                selectedRow(c, r, 8);
            }
            std::string evAbout;
            if (m.bit < 0) {  // galactic events: how many are ticked
                const int ev = events_;
                int k = 0;
                for (int e = 0; e < ti::kEventCount; ++e)
                    if (((ev >> e) & 1) && ti::galacticEvent(e).done) {
                        evAbout += std::string(k ? ", " : "") + ti::galacticEvent(e).name;
                        ++k;
                    }
                evAbout = !(on_ & ti::kModThundersEdge) ? "Part of Thunder's Edge: tick it first."
                          : k ? std::to_string(k) + " on: " + evAbout
                              : keyText("None on. Press A to choose optional rules that change the whole game.");
                m.about = evAbout.c_str();
                m.ready = (on_ & ti::kModThundersEdge) != 0;
                if (m.ready) {  // an arrow instead of a box
                    drawText(c, FONT_MDB, r.x + 14, r.y + 6, "\xE2\x96\xB6", theme::gold);
                }
            }
            const bool ticked = m.bit == 0 || (m.bit > 0 && (on_ & m.bit));
            const uint32_t box = !m.ready ? rgb(70, 76, 92) : m.bit == 0 ? theme::dim : theme::text;
            const int dy = rowH < 45 ? -5 : rowH < 51 ? -3 : -2;  // (0.81.0: tighter rows; 0.88.3: rows of 53 - the 2nd line off the frame)
            // (0.82.0) eight rows of 44: the name and the two description lines kept inside the row's 41 (lines 10 apart)
            const bool tight = rowH <= 44;  // (0.83.0: and nine of 42)
            const int k = rowH < 44 ? 1 : 0;  // (0.83.0: rows of 42 - one unit higher)
            const int nameY = tight ? r.y + 1 - k / 2 : r.y + 6 + dy, l1 = tight ? r.y + 18 - k : r.y + 26 + dy - (dy ? 1 : 0),
                      l2 = tight ? r.y + 28 - k : r.y + 38 + dy - (dy ? 2 : 0), one = tight ? r.y + 21 - k : r.y + 28 + dy;
            if (m.bit >= 0) c.frameRoundRect(r.x + 12, nameY + 4, 18, 18, 4, box, 2);
            if (ticked && (m.ready || m.bit == 0)) c.fillRoundRect(r.x + 16, nameY + 8, 10, 10, 2, m.bit == 0 ? theme::dim : theme::gold);
            drawText(c, FONT_MDB, r.x + 42, nameY, m.name, !m.ready ? rgb(100, 106, 122) : sel ? theme::text : rgb(200, 206, 220));
            // (0.59.70: a long description in two lines - not drawn over a one-line one, the neon panels are see-through)
            const std::vector<std::string> lines =
                std::string(m.about).size() > 70 ? wrapText(FONT_XS, m.about, r.w - 52) : std::vector<std::string>();
            if (lines.size() <= 1)
                drawText(c, FONT_XS, r.x + 42, one, fitText(FONT_XS, m.about, r.w - 52), !m.ready ? rgb(80, 86, 100) : theme::dim);
            {
                if (lines.size() > 1) {
                    drawText(c, FONT_XS, r.x + 42, l1, lines[0], !m.ready ? rgb(80, 86, 100) : theme::dim);
                    drawText(c, FONT_XS, r.x + 42, l2, fitText(FONT_XS, lines[1], r.w - 52), !m.ready ? rgb(80, 86, 100) : theme::dim);
                }
            }
        }
        if (!note_.empty()) drawTextAligned(c, FONT_SMB, 0, panel.y + panel.h + 4, c.width(), Align::Center, note_, theme::gold);
        else {  // (the note, when there is one, takes the footnote's place)
            std::unique_ptr<TextHalo> halo(artTitle() ? new TextHalo(170) : nullptr);  // (0.59.70: over the backdrop)
            drawTextAligned(c, FONT_XS, 0, std::max(434, panel.y + panel.h + 2), c.width(), Align::Center,
                            "Games already started keep the modules they began with. Codex updates and galactic events: New Game > Game options.",
                            theme::faint);
        }
        drawHintBar(c, {{"A", "Tick / untick"}, {"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"B", "Back"}});
    }

private:
    std::vector<Mod> mods_;
    int sel_ = 1, on_ = ti::kModCodex, events_ = 0;
    bool read_ = false;
    std::string note_;
};

// Galactic events (0.36.0, Thunder's Edge): optional rules for the next new game, ticked one by one; the text of
// the one under the cursor is shown below the list.
class EventsScene : public Scene {
public:
    void update(App& app, const Input& in, uint32_t) override {
        if (!read_) {
            read_ = true;
            on_ = app.settings().getInt("events", 0);
        }
        const int n = ti::kEventCount;
        if (in.pressed(Btn::Up)) sel_ = (sel_ + n - 1) % n;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % n;
        if (in.pressed(Btn::A) || in.pressed(Btn::Left) || in.pressed(Btn::Right)) {
            if (ti::galacticEvent(sel_).done) {
                on_ ^= 1 << sel_;
                app.settings().setInt("events", on_);
                app.settings().save();
                audio::play(audio::Sfx::Toggle);
                note_.clear();
            } else {
                note_ = "Not ready yet - it will be in a coming update.";
            }
        }
        if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) app.pop();
    }
    bool animating() const override { return artTitle(); }  // (0.59.70: the Retrowave / Voidfall backdrop moves)
    // (the PC interface) the list at the left, the chosen one's words beside it
    void drawPc(Canvas& c) {
        menupage::Page pg(c, "Galactic events");
        const Rect r = pg.panel(780);
        const int n = ti::kEventCount, lw = r.w * 44 / 100, rowH = 24, rows = std::min(n, (r.h - 20) / rowH);
        if (sel_ < top_) top_ = sel_;
        if (sel_ >= top_ + rows) top_ = sel_ - rows + 1;
        int ticked = 0;
        for (int i = 0; i < n; ++i) ticked += ((on_ >> i) & 1) && ti::galacticEvent(i).done;
        holo::label(c, r.x, r.y, "Optional rules \xC2\xB7 " + std::to_string(ticked) + " on", true);
        for (int k = 0; k < rows && top_ + k < n; ++k) {
            const int i = top_ + k;
            const ti::GalacticEventDef& e = ti::galacticEvent(i);
            const Rect b{r.x, r.y + 20 + k * rowH, lw, rowH - 2};
            const bool sel = i == sel_;
            hits::add(b, [this, i]() { sel_ = i; });
            if (sel) holo::row(c, b);
            menupage::tick(c, b.x + 7, b.y + 4, ((on_ >> i) & 1) && e.done, e.done);
            drawText(c, FONT_SMB, b.x + 30, b.y + (b.h - FONT_SMB.lineHeight) / 2, fitText(FONT_SMB, e.name, b.w - (e.done ? 40 : 100)), !e.done ? theme::faint : sel ? theme::text : rgb(200, 212, 226));
            if (!e.done) drawTextAligned(c, FONT_XS, b.x, b.y + 4, b.w - 8, Align::Right, "coming later", theme::faint);
        }
        if (n > rows)
            drawScrollBar(c, Rect{r.x + lw + 4, r.y + 20, 4, rows * rowH - 2}, top_, rows, n, [this, rows, n](int dir) { sel_ = std::max(0, std::min(n - 1, sel_ + dir * std::max(1, rows - 1))); });
        const ti::GalacticEventDef& e = ti::galacticEvent(sel_);
        const int x = r.x + lw + 24, w = r.x + r.w - x;
        c.vline(x - 10, r.y, r.y + r.h, theme::border, 160);
        int y = menupage::words(c, FONT_LG, x, r.y, w, e.name, holo::trim(), 2) + 6;
        const bool small = int(wrapText(FONT_SM, e.text, w).size()) * 17 > r.y + r.h - 52 - y;
        menupage::words(c, small ? FONT_XS : FONT_SM, x, y, w, e.text, theme::text, 0, small ? 14 : 17);
        const int fy = r.y + r.h - 32;
        if (!note_.empty()) menupage::words(c, FONT_SMB, x, fy, w, note_, holo::trim(), 2);
        else if (ticked > 2) menupage::words(c, FONT_SMB, x, fy, w, std::to_string(ticked) + " events ticked: more than 2 at once can make for a chaotic game.", theme::red, 2);
        else menupage::words(c, FONT_XS, x, fy, w, "Thunder's Edge's optional rules, for your next new game.", theme::dim, 2);
        pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Tick / untick"}, {"B", "Back"}});
    }
    void draw(App&, Canvas& c, uint32_t now) override {
        titleBackdrop(c, now);
        if (holo::on()) {
            drawPc(c);
            return;
        }
        drawTextAligned(c, FONT_XL, 0, 14, c.width(), Align::Center, "Galactic events", theme::gold);
        drawTextAligned(c, FONT_SM, 0, 52, c.width(), Align::Center, "Thunder's Edge's optional rules for your next new game", theme::dim);
        const int n = ti::kEventCount, rows = 7, rowH = 21;  // (0.61.0: 7 rows - the cards' own texts are long)
        if (sel_ < top_) top_ = sel_;
        if (sel_ >= top_ + rows) top_ = sel_ - rows + 1;
        const Rect panel{60, 74, 520, rows * rowH + 12};
        titlePanel(c, panel, 12);
        for (int k = 0; k < rows && top_ + k < n; ++k) {
            const int i = top_ + k;
            const ti::GalacticEventDef& e = ti::galacticEvent(i);
            const Rect r{panel.x + 8, panel.y + 6 + k * rowH, panel.w - 16, rowH - 2};
            const bool sel = i == sel_;
            hits::add(r, [this, i]() { sel_ = i; });
            if (sel) {
                selectedRow(c, r, 6);
            }
            const uint32_t box = e.done ? theme::text : rgb(70, 76, 92);
            c.frameRoundRect(r.x + 8, r.y + 3, 13, 13, 3, box, 2);
            if (((on_ >> i) & 1) && e.done) c.fillRoundRect(r.x + 11, r.y + 6, 7, 7, 2, theme::gold);
            drawText(c, FONT_SMB, r.x + 30, r.y + 1, e.name, !e.done ? rgb(100, 106, 122) : sel ? theme::text : rgb(200, 206, 220));
            if (!e.done) drawTextAligned(c, FONT_XS, r.x, r.y + 3, r.w - 8, Align::Right, "coming later", rgb(90, 96, 112));
        }
        if (top_ > 0) drawTextAligned(c, FONT_XS, panel.x, panel.y - 2, panel.w - 10, Align::Right, "\xE2\x96\xB2 more", theme::faint);
        if (top_ + rows < n) drawTextAligned(c, FONT_XS, panel.x, panel.y + panel.h - 12, panel.w - 10, Align::Right, "\xE2\x96\xBC more", theme::faint);
        drawScrollBar(c, Rect{panel.x + panel.w - 6, panel.y + 6, 3, rows * rowH - 2}, top_, rows, n, [this, rows, n](int dir) {  // (0.81.1, owner)
            sel_ = std::max(0, std::min(n - 1, sel_ + dir * std::max(1, rows - 1)));
        });
        // the text of the selected event
        const ti::GalacticEventDef& e = ti::galacticEvent(sel_);
        const Rect box{60, panel.y + panel.h + 8, 520, 196};
        titlePanel(c, box, 10);
        drawText(c, FONT_MDB, box.x + 12, box.y + 6, e.name, theme::gold);
        int y = box.y + 28;
        std::vector<std::string> lines = wrapText(FONT_SM, e.text, box.w - 24);
        const bool small = 28 + int(lines.size()) * 15 > box.h - 6;
        if (small) lines = wrapText(FONT_XS, e.text, box.w - 24);
        for (const std::string& line : lines) {
            if (y > box.y + box.h - (small ? 14 : 16)) break;
            drawText(c, small ? FONT_XS : FONT_SM, box.x + 12, y, line, theme::text);
            y += small ? 13 : 15;
        }
        int ticked = 0;
        for (int i = 0; i < n; ++i)
            if (((on_ >> i) & 1) && ti::galacticEvent(i).done) ++ticked;
        if (!note_.empty())
            drawTextAligned(c, FONT_SMB, 0, box.y + box.h + 4, c.width(), Align::Center, note_, theme::gold);
        else if (ticked > 2)  // 0.43.4 (owner, T34): any number may be on, with a warning past two
            drawTextAligned(c, FONT_SMB, 0, box.y + box.h + 4, c.width(), Align::Center,
                            std::to_string(ticked) + " events ticked: more than 2 at once can make for a chaotic game.", theme::red);
        drawHintBar(c, {{"A", "Tick / untick"}, {"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"B", "Back"}});
    }

private:
    int sel_ = 0, top_ = 0, on_ = 0;
    bool read_ = false;
    std::string note_;
};

std::unique_ptr<Scene> makeModulesScene() { return std::unique_ptr<Scene>(new ModulesScene()); }
std::unique_ptr<Scene> eventsSceneHere() { return std::unique_ptr<Scene>(new EventsScene()); }
}  // namespace

// (0.88.2) also opened from New Game > Game options
std::unique_ptr<Scene> makeEventsScene() { return eventsSceneHere(); }

std::unique_ptr<Scene> makeControlsScene() { return std::unique_ptr<Scene>(new ControlsScene()); }
std::unique_ptr<Scene> makeMusicScene() { return std::unique_ptr<Scene>(new MusicScene()); }

std::unique_ptr<Scene> makeComingSoonScene(const std::string& title, const std::string& sub, const std::vector<std::string>& entries) {
    return std::unique_ptr<Scene>(new ComingSoonScene(title, sub, entries));
}

// (0.89.90, the trailer - sim/trailer.cpp) the opening's name t ms into the opening (-2: the finished gold name), as the title draws it
void drawTitleOpeningName(Canvas& c, int t) { TitleScene::drawName(c, t); }
