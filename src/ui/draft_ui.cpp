// Galaxy setup draft (0.15.0): the player places a system tile from their
// hand (owner's Polish list: the tiles along the bottom, the legal spaces
// marked on the map, "Place the tile here?" to confirm).
//   Hand:    LEFT / RIGHT choose a tile, A goes to the map.
//   Map:     the D-PAD moves between the spaces it may go to (X: next), the
//            tile is shown in place; A asks to confirm, B goes back.
//   Confirm: A places it, B goes back to the map.
#include "ui/draft_ui.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/pcolors.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "engine/query.h"
#include "gfx/font.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

using namespace ti;

namespace {

constexpr Rect kHandRect0{6, 300, 408, 84};
// (0.91.0, the interface size: the hand stays above the feed and the information panel runs down the right edge)
int layW() { return gameLayoutW() > 0 ? gameLayoutW() : theme::screenW(); }
int layDy() { return std::max(0, gameLayoutH() - 480); }
Rect handRect() {
    const int more = holo::on() ? 18 : 0;  // (the PC interface: a caption over the tiles)
    return Rect{kHandRect0.x, kHandRect0.y + layDy() - more, kHandRect0.w, kHandRect0.h + more};
}
// (widescreen, 0.46.0: the tile's panel stays at the right edge of the screen)
Rect infoRect() { return Rect{layW() - 216, 26, 212, 422 + layDy()}; }

const char* skipName(TechColor t) {
    switch (t) {
        case TechColor::Blue: return "blue";
        case TechColor::Green: return "green";
        case TechColor::Red: return "red";
        case TechColor::Yellow: return "yellow";
        default: return "";
    }
}

std::string tileName(int def) {
    const SystemDef& d = kSystems[def];
    if (d.planetCount) return d.name;
    return std::string(d.name) + " (" + d.key + ")";
}

// Who places the next tiles (the same snake order as Rules::galaxyDraft).
std::vector<int> draftOrder(const Game& g) {
    std::vector<int> fwd = fromSpeaker(g), order;
    const size_t n = std::max<size_t>(1, fwd.size()), passes = (size_t(g.draft.total) + n - 1) / n;
    for (size_t pass = 0; pass < passes; ++pass) {
        if (pass % 2 == 0) order.insert(order.end(), fwd.begin(), fwd.end());
        else order.insert(order.end(), fwd.rbegin(), fwd.rend());
    }
    return order;
}

class GalaxyDraftUI : public DecisionUI {
public:
    GalaxyDraftUI(const Game& g, const Decision& d, MapView& map)
        : DecisionUI(g, d), map_(map), savedView_(map.viewport()), savedZoom_(map.zoom()) {
        const int p = d_.player;
        if (p >= 0 && p < int(g.draft.hands.size()))
            for (int16_t t : g.draft.hands[size_t(p)])
                if (std::find(tiles_.begin(), tiles_.end(), int(t)) == tiles_.end()) tiles_.push_back(t);
        cells_.assign(tiles_.size(), {});
        for (const Option& o : d_.options) {
            if (!o.enabled) continue;
            auto it = std::find(tiles_.begin(), tiles_.end(), o.id / 1000);
            if (it == tiles_.end()) {  // (not in the hand list: add it anyway)
                tiles_.push_back(o.id / 1000);
                cells_.push_back({});
                it = tiles_.end() - 1;
            }
            cells_[size_t(it - tiles_.begin())].push_back(o.id % 1000);
        }
        for (size_t i = 0; i < tiles_.size(); ++i)
            if (!cells_[i].empty()) {
                sel_ = int(i);
                break;
            }
        Rect v = savedView_;
        v.h = handRect().y - v.y - 2;  // the hand sits below the map
        map_.setViewport(v);
        savedArea_ = map_.drawArea();
        // (2026-12-24, the owner: "part of the game map disappears during the galaxy setup" - zoomed in, the map ended in a straight
        // line at the tray's height, beside it too. The PC interface: it runs on behind the tray, which is solid)
        if (!holo::on()) map_.setDrawArea(Rect{savedArea_.x, v.y, savedArea_.w, v.h});  // not under the hand strip
        if (holo::on()) map_.fitDraft(g, galaxyDraftArea());
        else map_.setZoom(0);  // the whole galaxy in view
        if (p >= 0 && g.players[p].homeSystem >= 0) map_.setCursor(g, g.players[p].homeSystem);
        showSpots();
    }
    ~GalaxyDraftUI() override {
        map_.clearDraft();
        map_.setViewport(savedView_);
        map_.setDrawArea(savedArea_);
        if (holo::on()) map_.refitDraft();  // (the same picture while the others place theirs)
        else map_.setZoom(savedZoom_);
    }

    bool mapMode() const override { return true; }

    std::vector<std::pair<std::string, std::string>> hints() const override {
        if (mode_ == Mode::Confirm) return {{"A", "Place it"}, {"B", "No"}};
        if (mode_ == Mode::Spot) return {{"D-PAD", "Space"}, {"X", "Next"}, {"A", "Place here"}, {"B", "Tiles"}, {"L1/R1", "Zoom"}};
        return {{"\xE2\x97\x80\xE2\x96\xB6", "Tile"}, {"A", "Choose a space"}, {"L1/R1", "Zoom"}};
    }

    bool backAvailable() const override { return mode_ != Mode::Hand; }  // the hand: B undoes your previous step

    bool update(const Input& in, uint32_t now) override {
        (void)now;
        mouse_ = &in.mouse();
        if (int z = in.zoom()) map_.setZoom(map_.zoom() + z);  // L1 / R1 (the wheel: the game screen)
        if (tiles_.empty()) return false;
        // the mouse (0.27.0): pointing at a marked space picks it; a click on one in the
        // hand view goes straight to it (the click's A then asks "Place it here?")
        const Mouse& m = in.mouse();
        // (0.44.1, owner: after choosing a second tile its preview no longer showed under the pointer) pointing at a
        // marked space always shows the tile there, whether the tile was chosen with a click, the keys or not yet
        const bool onHand = m.x >= float(handRect().x) && m.x < float(handRect().x + handRect().w) && m.y >= float(handRect().y) &&
                            m.y < float(handRect().y + handRect().h);
        const Rect vp = map_.viewport();
        const bool onMap = m.active && m.x >= float(vp.x) && m.x < float(vp.x + vp.w) && m.y >= float(vp.y) && m.y < float(vp.y + vp.h) && !onHand &&
                           m.x < float(infoRect().x);
        bool onSpot = false;
        if ((m.moved || m.leftPress) && mode_ != Mode::Confirm && onMap) {
            const int cell = map_.hitDraftCell(g_, m.x, m.y);
            const std::vector<int>& cs = cells_[size_t(sel_)];
            const auto it = std::find(cs.begin(), cs.end(), cell);
            if (cell >= 0 && it != cs.end()) {
                onSpot = true;
                mode_ = Mode::Spot;
                spot_ = int(it - cs.begin());
                showSpots();
            }
        }
        // a click on the map only places the tile on a marked space (a click elsewhere used to mean "yes, the last one")
        const bool clickOffSpot = m.leftPress && onMap && !onSpot;
        switch (mode_) {
            case Mode::Hand: {
                const int n = int(tiles_.size());
                if (in.pressed(Btn::Left)) sel_ = (sel_ + n - 1) % n;
                if (in.pressed(Btn::Right)) sel_ = (sel_ + 1) % n;
                if (in.pressed(Btn::Left) || in.pressed(Btn::Right)) {
                    error_.clear();
                    showSpots();
                }
                if ((in.pressed(Btn::A) && !clickOffSpot) || in.pressed(Btn::Start)) {
                    if (cells_[size_t(sel_)].empty()) {
                        setError("This tile can't go anywhere this turn (it would touch an anomaly or the same wormhole) - choose another.");
                        return false;
                    }
                    mode_ = Mode::Spot;
                    spot_ = 0;
                    showSpots();
                }
                return false;
            }
            case Mode::Spot: {
                const std::vector<int>& cs = cells_[size_t(sel_)];
                if (in.pressed(Btn::B)) {
                    mode_ = Mode::Hand;
                    showSpots();
                    return false;
                }
                if (in.pressed(Btn::X)) spot_ = (spot_ + 1) % int(cs.size());
                const int dirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
                const Btn keys[4] = {Btn::Up, Btn::Right, Btn::Down, Btn::Left};
                for (int k = 0; k < 4; ++k)
                    if (in.pressed(keys[k])) step(float(dirs[k][0]), float(dirs[k][1]));
                showSpots();
                if ((in.pressed(Btn::A) && !clickOffSpot) || in.pressed(Btn::Start)) mode_ = Mode::Confirm;
                return false;
            }
            case Mode::Confirm:
                if (in.pressed(Btn::B)) {
                    mode_ = Mode::Spot;
                    return false;
                }
                if (in.pressed(Btn::A) || in.pressed(Btn::Start)) {
                    answer_ = Answer();
                    answer_.picks.push_back(tiles_[size_t(sel_)] * 1000 + cells_[size_t(sel_)][size_t(spot_)]);
                    return true;
                }
                return false;
        }
        return false;
    }

    void draw(Canvas& c, uint32_t now) override {
        if (holo::on()) drawHomes(c);
        drawHand(c, now);
        drawInfo(c);
        if (mode_ == Mode::Confirm) drawConfirm(c);
        if (!error_.empty()) {
            auto lines = wrapText(FONT_SM, error_, 380);
            int h = int(lines.size()) * 15 + 8, y = handRect().y - h - 4;
            c.fillRoundRect(16, y, 388, h, 6, rgb(70, 18, 18), 235);
            for (const std::string& l : lines) {
                drawText(c, FONT_SM, 24, y + 4, l, rgb(255, 200, 190));
                y += 15;
            }
        }
    }

private:
    enum class Mode { Hand, Spot, Confirm };

    void showSpots() {
        if (tiles_.empty()) return;
        map_.setDraftSpots(cells_[size_t(sel_)]);
        if (mode_ == Mode::Hand || cells_[size_t(sel_)].empty()) map_.setDraftGhost(-1, -1);
        else map_.setDraftGhost(cells_[size_t(sel_)][size_t(spot_)], tiles_[size_t(sel_)]);
    }

    // Move to the space that lies best in this direction on the screen.
    void step(float dx, float dy) {
        const std::vector<int>& cs = cells_[size_t(sel_)];
        float x0, y0;
        hexToPixel(g_.draft.cells[size_t(cs[size_t(spot_)])].pos, 1.f, x0, y0);
        int best = -1;
        float bestScore = 1e9f;
        for (size_t i = 0; i < cs.size(); ++i) {
            if (int(i) == spot_) continue;
            float x, y;
            hexToPixel(g_.draft.cells[size_t(cs[i])].pos, 1.f, x, y);
            const float vx = x - x0, vy = y - y0, len = std::sqrt(vx * vx + vy * vy);
            if (len < 1e-3f) continue;
            const float cosA = (vx * dx + vy * dy) / len;
            if (cosA < 0.3f) continue;
            const float score = len * (1.f + 2.f * (1.f - cosA));
            if (score < bestScore) {
                bestScore = score;
                best = int(i);
            }
        }
        if (best >= 0) spot_ = best;
    }

    // (the PC interface, board Galaxy setup) who sits where: a name under each home system
    void drawHomes(Canvas& c) {
        const Rect a = map_.drawArea();
        for (int p = 0; p < g_.numPlayers; ++p) {
            const int sys = g_.players[size_t(p)].homeSystem;
            float x, y, s;
            if (sys < 0 || !map_.systemAt(g_, sys, x, y, s)) continue;
            const std::string n = (p == d_.player ? std::string("You") : playerName(g_, p)) + (p == g_.speaker ? " \xE2\x98\x85" : "");
            const int tw = textWidth(FONT_XS, n), w = tw + 24, bx = int(x) - w / 2, by = int(y + s * 0.87f) + 2;
            if (by + 16 > a.y + a.h + 14 || by + 16 > handRect().y || bx + w > infoRect().x) continue;
            c.fillRect(bx, by, w, 15, rgb(4, 8, 14), 205);
            drawFactionIcon(c, g_.players[size_t(p)].faction, bx + 3, by + 1, 13);
            drawText(c, FONT_XS, bx + 19, by, n, pcolours::readable(pcolours::base(g_.players[size_t(p)].color)));
        }
    }
    // The question, at the top of the right-hand panel (the map keeps its height).
    int drawPrompt(Canvas& c) {
        std::string title, sub;
        const int ring = !cells_.empty() && !cells_[size_t(sel_)].empty() ? g_.draft.cells[size_t(cells_[size_t(sel_)][0])].ring : 0;
        if (mode_ == Mode::Hand) {
            title = "Galaxy setup: choose a tile to place";
            sub = "Ring " + std::to_string(ring) + " around Mecatol Rex is being built (the marked spaces).";
        } else {
            title = "Where should " + tileName(tiles_[size_t(sel_)]) + " go?";
            sub = "Ring " + std::to_string(ring) + ", a marked space. Anomalies and same wormholes may not touch.";
        }
        const int x = infoRect().x + 8, w = infoRect().w - 16;
        int y = infoRect().y + 6;
        if (holo::on()) {
            y = infoRect().y + holo::kCapH + 7;
            title = mode_ == Mode::Hand ? "Choose a tile to place" : title;
        }
        for (const std::string& l : wrapText(FONT_MDB, title, w)) {
            drawText(c, FONT_MDB, x, y, l, holo::on() ? theme::text : theme::cyan);
            y += 18;
        }
        for (const std::string& l : wrapText(FONT_XS, sub, w)) {
            drawText(c, FONT_XS, x, y, l, theme::dim);
            y += 12;
        }
        y += 3;
        c.hline(x, x + w, y, theme::border);
        return y + 5;
    }

    void drawHand(Canvas& c, uint32_t now) {
        const bool pc = holo::on();
        if (pc) {
            const int p = d_.player, held = p >= 0 && p < int(g_.draft.hands.size()) ? int(g_.draft.hands[size_t(p)].size()) : int(tiles_.size());
            const Rect t = handRect();
            c.fillRect(t.x + 4, t.y + 5, t.w, t.h, rgb(0, 0, 0), 130);
            for (int y = holo::kCapH; y < t.h; ++y)  // (a metal tray, not glass: the map is behind it)
                c.fillRect(t.x, t.y + y, t.w, 1, mix(rgb(17, 22, 30), holo::palette().metal, 150 - 120 * (y - holo::kCapH) / std::max(1, t.h - holo::kCapH)));
            holo::caption(c, Rect{t.x, t.y, t.w, holo::kCapH}, "Your tiles \xC2\xB7 " + std::to_string(held) + " to place", mode_ == Mode::Hand ? keyText("Left / Right, or click one") : "");
            c.frameRect(t.x, t.y, t.w, t.h, mix(holo::palette().metal, rgb(255, 255, 255), 60), 1);
            hits::addPanel(t);
        } else {
            drawPanel(c, handRect(), rgb(10, 14, 26), mode_ == Mode::Hand ? theme::gold : theme::border, 8);
            drawText(c, FONT_XS, handRect().x + 8, handRect().y + 3, "YOUR TILES", theme::faint);
        }
        const int n = int(tiles_.size());
        if (!n) return;
        const float pulse = 0.5f + 0.5f * std::sin(float(now % 1000) / 1000.f * 6.2831853f);
        const int slotW = std::min(78, (handRect().w - 16) / n);
        const int x0 = handRect().x + (handRect().w - slotW * n) / 2;
        for (int i = 0; i < n; ++i) {
            const bool sel = i == sel_, can = !cells_[size_t(i)].empty();
            const float cx = float(x0 + slotW * i + slotW / 2), cy = float(handRect().y + (pc ? 54 : 36 - (sel ? 3 : 0)));
            // the mouse: a click chooses the tile (0.44.1 - pointing at the tiles used to choose them, so the pointer's
            // way up to the map could change the tile, and pointing at the chosen one dropped the preview)
            const Rect slot{x0 + slotW * i, handRect().y + (pc ? 24 : 4), slotW, handRect().h - (pc ? 27 : 8)};
            if (pc) {  // (each tile lies in a well of the tray)
                c.fillRect(slot.x + 2, slot.y, slot.w - 4, slot.h, rgb(5, 8, 13), sel ? 235 : 170);
                c.frameRect(slot.x + 2, slot.y, slot.w - 4, slot.h, sel ? holo::trim() : rgb(8, 11, 16), 1);
                if (sel) c.fillRect(slot.x + 3, slot.y + 1, slot.w - 6, slot.h - 2, holo::trim(), 30);
            }
            if (mode_ != Mode::Confirm)
                hits::addAction(slot, [this, i]() {
                    if (sel_ == i) return;
                    sel_ = i;
                    mode_ = Mode::Hand;
                    spot_ = 0;
                    error_.clear();
                    showSpots();
                });
            const bool pointed = mouse_ && mouse_->active && mode_ != Mode::Confirm && mouse_->x >= float(slot.x) && mouse_->x < float(slot.x + slot.w) &&
                                 mouse_->y >= float(slot.y) && mouse_->y < float(slot.y + slot.h);
            if (pointed && !sel) c.fillRoundRect(slot.x + 1, slot.y + 2, slot.w - 2, slot.h - 4, 6, rgb(60, 80, 120), 70);
            const float size = sel ? 26.f : 22.f;
            MapView::drawTile(c, tiles_[size_t(i)], cx, cy, size);
            if (!can) {  // can't be placed this turn
                float xs[6], ys[6];
                for (int k = 0; k < 6; ++k) {
                    xs[k] = cx + size * std::cos(1.0471976f * k);
                    ys[k] = cy + size * std::sin(1.0471976f * k);
                }
                c.fillPolygon(xs, ys, 6, rgb(0, 0, 0), 150);
            }
            if (sel && !pc) {
                float xs[6], ys[6];
                for (int k = 0; k < 6; ++k) {
                    xs[k] = cx + (size + 2.f) * std::cos(1.0471976f * k);
                    ys[k] = cy + (size + 2.f) * std::sin(1.0471976f * k);
                }
                for (int k = 0; k < 6; ++k)
                    c.line(xs[k], ys[k], xs[(k + 1) % 6], ys[(k + 1) % 6], theme::gold, 2.f, mode_ == Mode::Hand ? 160 + int(pulse * 95) : 200);
            }
            const std::string name = kSystems[tiles_[size_t(i)]].name;
            drawTextAligned(c, FONT_XS, x0 + slotW * i, handRect().y + handRect().h - 16, slotW, Align::Center, fitText(FONT_XS, name, slotW - 4),
                            sel ? theme::text : can ? theme::dim : theme::faint);
        }
    }

    void drawInfo(Canvas& c) {
        const bool pc = holo::on();
        if (pc) holo::window(c, infoRect(), "Galaxy setup", "tile " + std::to_string(g_.draft.placed + 1) + " of " + std::to_string(g_.draft.total), 0, false);
        else drawPanel(c, infoRect(), theme::panel, theme::border, 8);
        if (tiles_.empty()) return;
        const int def = tiles_[size_t(sel_)];
        const SystemDef& d = kSystems[def];
        int x = infoRect().x + 8, w = infoRect().w - 16, y = drawPrompt(c);
        drawText(c, FONT_MDB, x, y, fitText(FONT_MDB, tileName(def), w), theme::gold);
        y += 19;
        drawText(c, FONT_XS, x, y, std::string("Tile ") + d.key + (d.back == Back::Red ? " \xC2\xB7 red back" : " \xC2\xB7 blue back"), theme::faint);
        y += 14;
        MapView::drawTile(c, def, float(infoRect().x + infoRect().w / 2), float(y + 32), 36.f);
        y += 70;
        auto para = [&](const std::string& s, uint32_t col, const FontData& f = FONT_SM) {
            for (const std::string& l : wrapText(f, s, w)) {
                if (y > infoRect().y + infoRect().h - (pc ? 112 : 60)) return;
                drawText(c, f, x, y, l, col);
                y += f.lineHeight + 1;
            }
        };
        for (int i = 0; i < d.planetCount; ++i) {
            const PlanetDef& pd = kPlanets[d.planets[i]];
            drawText(c, FONT_SMB, x, y, pd.name, pd.legendary ? theme::gold : theme::text);
            if (pc && icons::available()) {
                drawResourceIcon(c, x + w - 34, y + 8, 20, pd.res, FONT_XS, false);
                drawResourceIcon(c, x + w - 11, y + 8, 20, pd.inf, FONT_XS, true);
                y += 2;
            } else {
                const std::string ri = std::to_string(pd.res) + " / " + std::to_string(pd.inf);
                drawTextAligned(c, FONT_SMB, x, y, w, Align::Right, ri, theme::gold);
            }
            y += 15;
            // (0.91.15, GitHub #21: Olergodt said "Hazardous - red specialty") Thunder's Edge planets with two traits / specialties
            std::string line = traitName(pd.trait);
            if (pd.trait2 != Trait::None && pd.trait2 != pd.trait) line += std::string(line.empty() ? "" : " / ") + traitName(pd.trait2);
            if (pd.skip != TechColor::None) {
                line += std::string(line.empty() ? "" : " \xC2\xB7 ") + skipName(pd.skip);
                if (pd.skip2 != TechColor::None)
                    line += pd.skip2 == pd.skip ? std::string(" specialty x2") : std::string(" and ") + skipName(pd.skip2) + " specialties";
                else
                    line += " specialty";
            }
            if (pd.legendary) line += std::string(line.empty() ? "" : " \xC2\xB7 ") + "legendary";
            if (pc) {  // (its signs, as on the map's panel)
                int ix = x;
                auto sign = [&](const char* key) {
                    if (key && icons::draw(c, key, ix, y, 14)) ix += 17;
                };
                auto trait = [&](Trait tr) { sign(tr == Trait::Cultural ? "cultural" : tr == Trait::Hazardous ? "hazardous" : tr == Trait::Industrial ? "industrial" : nullptr); };
                trait(pd.trait);
                if (pd.trait2 != pd.trait) trait(pd.trait2);
                for (TechColor tc : {pd.skip, pd.skip2})
                    if (tc != TechColor::None) drawSkipIcon(c, tc, ix, y, 14), ix += 17;
                if (pd.legendary) sign("legendary_complete");
                drawText(c, FONT_XS, ix + (ix > x ? 2 : 0), y, fitText(FONT_XS, line, x + w - ix - 4), theme::dim);
                y += line.empty() && ix == x ? 0 : 17;
            } else if (!line.empty()) para(line, theme::dim, FONT_XS);
            y += 2;
        }
        if (d.anomalies & kAsteroid) para("Asteroid field: ships can't move into or through it (Antimass Deflectors allows it).", theme::text);
        if (d.anomalies & kNebula) para("Nebula: ships must stop in it; defenders there get +1 in space combat.", theme::text);
        if (d.anomalies & kSupernova) para("Supernova: ships can't move into or through it.", theme::text);
        if (d.anomalies & kRift) para("Gravity rift: +1 move for ships leaving it, but each may be lost (roll 1-3).", theme::text);
        if (d.wormholes & kAlpha) para("Alpha wormhole: next to every other alpha wormhole.", theme::text);
        if (d.wormholes & kBeta) para("Beta wormhole: next to every other beta wormhole.", theme::text);
        if (!d.planetCount && !d.anomalies && !d.wormholes) para("Empty space.", theme::text);
        y += 4;
        // who places next
        std::vector<int> order = draftOrder(g_);
        std::string next;
        int shown = 0;
        for (size_t i = size_t(g_.draft.placed) + 1; i < order.size() && shown < 3; ++i) {
            const int q = order[i];
            if (q < 0 || q >= int(g_.draft.hands.size())) continue;
            next += (next.empty() ? "" : ", ") + (q == d_.player ? std::string("you") : playerName(g_, q));
            ++shown;
        }
        const int left = g_.draft.total - g_.draft.placed;
        const int by = infoRect().y + infoRect().h - (pc ? 96 : 56);
        if (pc) {
            const bool can = !cells_[size_t(sel_)].empty();
            const Rect b{x, infoRect().y + infoRect().h - 38, w, 30};
            holo::button(c, b, mode_ == Mode::Hand ? "Choose a space" : "Place here", "A", can ? holo::Btn_::Primary : holo::Btn_::Off, true);
            if (can && mode_ != Mode::Confirm) hits::addButton(b, Btn::A);
        }
        c.hline(x, x + w, by - 4, theme::border);
        drawText(c, FONT_XS, x, by, fitText(FONT_XS, std::to_string(left) + " tiles left to place" + (next.empty() || left <= 1 ? "" : "; then " + next), w),
                 theme::dim);
        int ty = by + 14;
        for (const std::string& l : wrapText(FONT_XS, "Good planets next to your home; anomalies and empty space far from it, toward your rivals.", w)) {
            drawText(c, FONT_XS, x, ty, l, theme::faint);
            ty += 12;
        }
    }

    // "Place the tile here?" with Yes / No buttons (0.44.1, owner: he clicked the "no" text thinking it was a button). While it
    // is open a click anywhere else on the map does nothing (a click used to mean "yes").
    void drawConfirm(Canvas& c) {
        hits::addBackdrop(Rect{0, 0, layW(), handRect().y + handRect().h}, []() {});
        // the box sits above (or below) the space, so the tile it asks about stays in view
        Rect r{80, 140, 260, 104};
        float tx, ty, ts;
        if (!cells_[size_t(sel_)].empty() && map_.draftCellAt(g_, cells_[size_t(sel_)][size_t(spot_)], tx, ty, ts)) {
            const Rect v = map_.viewport();
            const int above = int(ty - ts) - 8 - r.h, below = int(ty + ts) + 8;
            r.y = above >= v.y + 2 ? above : below + r.h <= v.y + v.h - 2 ? below : r.y;
            r.x = std::max(v.x + 6, std::min(int(tx) - r.w / 2, std::min(v.x + v.w, infoRect().x) - 6 - r.w));
        }
        if (holo::on()) {
            const int cell = cells_[size_t(sel_)].empty() ? -1 : cells_[size_t(sel_)][size_t(spot_)];
            const int ring = cell >= 0 ? g_.draft.cells[size_t(cell)].ring : 0;
            const Rect in = holo::window(c, r, "Place it here?", "ring " + std::to_string(ring), 0, false);
            drawTextAligned(c, FONT_MDB, in.x, in.y + 10, in.w, Align::Center, fitText(FONT_MDB, tileName(tiles_[size_t(sel_)]), in.w - 16), theme::text);
            const Rect no{in.x + 10, r.y + r.h - 38, 78, 28}, yes{no.x + no.w + 8, no.y, in.w - 28 - no.w, 28};
            holo::button(c, no, "No", "B");
            holo::button(c, yes, "Place it", "A", holo::Btn_::Primary, true);
            hits::addButton(yes, Btn::A);
            hits::addButton(no, Btn::B);
            return;
        }
        c.fillRoundRect(r.x, r.y, r.w, r.h, 10, rgb(12, 17, 32), 240);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 10, theme::gold, 2);
        drawTextAligned(c, FONT_MDB, r.x, r.y + 10, r.w, Align::Center, "Place the tile here?", theme::gold);
        drawTextAligned(c, FONT_SM, r.x, r.y + 32, r.w, Align::Center, fitText(FONT_SM, tileName(tiles_[size_t(sel_)]), r.w - 16), theme::text);
        const Rect yes{r.x + 20, r.y + 58, 100, 32}, no{r.x + r.w - 120, r.y + 58, 100, 32};
        const Mouse& m = mouse_ ? *mouse_ : Mouse();
        auto button = [&](const Rect& b, const char* label, const char* key, uint32_t col) {
            const bool over = m.x >= float(b.x) && m.x < float(b.x + b.w) && m.y >= float(b.y) && m.y < float(b.y + b.h);
            c.fillRoundRect(b.x, b.y, b.w, b.h, 7, over ? mix(col, rgb(255, 255, 255), 50) : col, 235);
            c.frameRoundRect(b.x, b.y, b.w, b.h, 7, over ? theme::gold : theme::border, over ? 2 : 1);
            drawTextAligned(c, FONT_MDB, b.x, b.y + 4, b.w, Align::Center, label, theme::text);
            drawTextAligned(c, FONT_XS, b.x, b.y + 19, b.w, Align::Center, keyLabel(key), theme::dim);
        };
        button(yes, "Yes", "A", rgb(30, 92, 52));
        button(no, "No", "B", rgb(96, 34, 34));
        hits::addButton(yes, Btn::A);
        hits::addButton(no, Btn::B);
    }
    const Mouse* mouse_ = nullptr;  // (the pointer, for the buttons' hover)

    MapView& map_;
    Rect savedView_;
    Rect savedArea_;
    int savedZoom_ = 1;
    std::vector<int> tiles_;
    std::vector<std::vector<int>> cells_;
    int sel_ = 0, spot_ = 0;
    Mode mode_ = Mode::Hand;
};

}  // namespace

// (under the row of screen buttons, which shows as soon as the mouse moves; over the hand)
Rect galaxyDraftArea() {
    const int top = gameLayoutH() >= 540 ? 62 : 52;
    return Rect{8, top, infoRect().x - 16, handRect().y - top - 16};
}

std::unique_ptr<DecisionUI> makeGalaxyDraftUI(const Game& g, const Decision& d, MapView& map) {
    return std::unique_ptr<DecisionUI>(new GalaxyDraftUI(g, d, map));
}
