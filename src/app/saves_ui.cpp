// The Saved games screen - see saves_ui.h.
#include "app/saves_ui.h"

#include <algorithm>
#include <ctime>

#include "app/app.h"
#include "app/title_ui.h"
#include "core/input.h"
#include "engine/data.h"
#include "engine/state.h"
#include "game/session.h"
#include "gfx/canvas.h"
#include "gfx/font.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/icons.h"
#include "ui/menu_page.h"
#include "ui/pcolors.h"
#include "ui/portraits.h"
#include "ui/theme.h"
#include "ui/widgets.h"

std::unique_ptr<Scene> makeGameScene(std::unique_ptr<GameSession> session);

namespace savesui {

namespace {
constexpr int kRowH = 36;
const char* const kDot = " \xC2\xB7 ";

std::string whenText(long long t, bool year) {
    if (t <= 0) return "";
    const std::time_t tt = std::time_t(t);
    const std::tm* m = std::localtime(&tt);
    if (!m) return "";
    static const char* const kMon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int h = m->tm_hour % 12 ? m->tm_hour % 12 : 12;
    char at[32];
    std::snprintf(at, sizeof at, ", %d:%02d %s", h, m->tm_min, m->tm_hour < 12 ? "AM" : "PM");
    return std::string(kMon[std::max(0, std::min(11, m->tm_mon))]) + " " + std::to_string(m->tm_mday) + (year ? ", " + std::to_string(m->tm_year + 1900) : std::string()) + at;
}
int factionOf(const saves::Info& i) {
    const saves::Seat* y = i.you();
    return y && !y->faction.empty() ? ti::findFaction(y->faction.c_str()) : -1;
}
std::string titleOf(const saves::Slot& s) {
    if (!s.info.name.empty()) return s.info.name;
    const int f = factionOf(s.info);
    if (f < 0) return "An earlier game";
    return std::string(ti::factionShortName(f)) + " round " + std::to_string(std::max(1, s.info.round));
}
std::string phaseText(int phase) {
    switch (ti::Phase(phase)) {
        case ti::Phase::Strategy: return "strategy phase";
        case ti::Phase::Action: return "action phase";
        case ti::Phase::Status: return "status phase";
        case ti::Phase::Agenda: return "agenda phase";
        case ti::Phase::GameOver: return "finished";
        default: return "setup";
    }
}
std::string modulesText(int m) {
    static const std::pair<int, const char*> kNames[] = {{ti::kModTwilight, "Twilight's Fall"}, {ti::kModThundersEdge, "Thunder's Edge"}, {ti::kModCodex, "Codex"},
                                                         {ti::kModUncharted, "Uncharted Space"}, {ti::kModDiscordant, "Discordant Stars"}, {ti::kModBlueReverie, "Blue Reverie"},
                                                         {ti::kModAbsol, "Absol"}, {ti::kModMonuments, "Monuments+"}};
    std::string s;
    for (const auto& n : kNames)
        if (m & n.first) s += (s.empty() ? "" : kDot) + std::string(n.second);
    return s;
}
}  // namespace

Panel::Panel(GameSession* playing) : playing_(playing) {
    if (playing_) suggested_ = saves::suggest(*playing_);
    reload("");
}
Panel::~Panel() = default;

const saves::Slot* Panel::slot() const {
    const int k = sel_ - first();
    return k >= 0 && k < int(slots_.size()) ? &slots_[size_t(k)] : nullptr;
}
std::vector<int> Panel::acts() const {
    if (!slot()) return {};
    if (!playing_) return {aLoad, aRename, aDelete};
    if (slot()->kept) return {aLoad, aRename, aDelete};  // (one kept by itself isn't saved over: a new save is)
    return {aLoad, aOver, aRename, aDelete};
}
void Panel::reload(const std::string& pick) {
    slots_ = saves::list();
    act_ = sure_ = -1;
    free_ = false;
    if (!pick.empty())
        for (size_t i = 0; i < slots_.size(); ++i)
            if (slots_[i].file == pick) sel_ = int(i) + first();
    sel_ = std::max(0, std::min(rows() - 1, sel_));
}
void Panel::say(const std::string& s, bool bad) {
    note_ = s;
    noteBad_ = bad;
}
void Panel::choose(int row, bool follow) {
    if (row != sel_) note_.clear();
    sel_ = std::max(0, std::min(rows() - 1, row));
    act_ = sure_ = -1;
    if (follow) free_ = false;
}
void Panel::newSave() {
    renaming_.clear();
    keys_.begin(kbd::Keyboard::Name, suggested_);
    keys_.most = 28;
    keys_.fresh = true;
}

void Panel::run(int act) {
    const saves::Slot* s = slot();
    if (!s) return;
    const std::string file = s->file, name = titleOf(*s);
    if ((act == aOver || act == aDelete) && sure_ != act) {  // (these can't be taken back: once more)
        sure_ = act;
        note_.clear();
        return;
    }
    sure_ = -1;
    switch (act) {
        case aLoad: {
            if (playing_) playing_->save();  // (it goes into the list by itself: saves::keepLive)
            std::string err;
            loaded_ = saves::load(file, &err);
            if (!loaded_) say("It can't be loaded: " + err, true);
            break;
        }
        case aOver:
            if (saves::write(*playing_, name, file)) {
                reload(file);
                say("Saved over \"" + name + "\".");
            } else say("It couldn't be saved.", true);
            break;
        case aRename:
            renaming_ = file;
            keys_.begin(kbd::Keyboard::Name, name);
            keys_.most = 28;
            break;
        case aDelete:
            if (saves::remove(file)) {
                reload("");
                say("\"" + name + "\" is deleted.");
            } else say("It couldn't be deleted.", true);
            break;
    }
}

bool Panel::update(App& app, const Input& in, uint32_t) {
    if (loaded_) return false;
    if (keys_.open) {
        app.textEntry(true);
        const int r = keys_.update(in);
        if (r > 0) {
            const std::string name = keys_.text;
            if (renaming_.empty()) {
                if (saves::write(*playing_, name, "")) {
                    slots_ = saves::list();
                    reload(slots_.empty() ? "" : slots_[0].file);
                    suggested_ = saves::suggest(*playing_);
                    say("Saved. The game goes on; this save stays as it is.");
                } else say("It couldn't be saved.", true);
            } else if (!name.empty()) {
                if (saves::rename(renaming_, name)) {
                    reload("");
                    for (size_t i = 0; i < slots_.size(); ++i)
                        if (slots_[i].info.name == name) sel_ = int(i) + first();
                    note_.clear();
                } else say("It couldn't be renamed.", true);
            }
        }
        return true;
    }
    const int cr = clickRow_, ca = clickAct_;
    clickRow_ = clickAct_ = -1;
    if (ca >= 0) {
        const std::vector<int> a = acts();
        if (ca < int(a.size())) act_ = ca, run(a[size_t(ca)]);
        return !loaded_;
    }
    if (cr >= 0) {
        choose(cr, false);
        if (playing_ && cr == 0) newSave();
        return true;
    }
    if (in.pressed(Btn::B) || in.pressed(Btn::Menu)) {
        if (sure_ >= 0) sure_ = -1;
        else if (act_ >= 0) act_ = -1;
        else return false;
        return true;
    }
    if (rows() == 0) return true;
    const std::vector<int> a = acts();
    if (act_ < 0) {
        if (in.pressed(Btn::Down)) choose((sel_ + 1) % rows(), true);
        if (in.pressed(Btn::Up)) choose((sel_ + rows() - 1) % rows(), true);
        if (in.pressed(Btn::R1)) choose(std::min(rows() - 1, sel_ + shown_), true);
        if (in.pressed(Btn::L1)) choose(std::max(0, sel_ - shown_), true);
        if (in.pressed(Btn::Right) && !a.empty()) act_ = 0;
        if (in.pressed(Btn::A)) {
            if (!slot()) newSave();
            else if (!a.empty()) act_ = 0;
        }
        return true;
    }
    if (in.pressed(Btn::Left) || in.pressed(Btn::Up)) sure_ = -1, --act_;  // (left of the first: the list again)
    if (in.pressed(Btn::Right) || in.pressed(Btn::Down)) sure_ = -1, act_ = std::min(int(a.size()) - 1, act_ + 1);
    if (in.pressed(Btn::A) && act_ >= 0 && act_ < int(a.size())) run(a[size_t(act_)]);
    return !loaded_;
}

std::unique_ptr<GameSession> Panel::takeLoaded() { return std::move(loaded_); }

void Panel::draw(Canvas& c, uint32_t now) {
    std::vector<std::pair<std::string, std::string>> hints;
    {
        menupage::Page pg(c, "Saved games", playing_ ? "Close" : "Back");
        const Rect r = pg.panel(800);
        const int lw = std::min(330, r.w * 44 / 100), px = r.x + lw + 22, pw = r.x + r.w - px;
        // ---- the list
        holo::label(c, r.x, r.y + 2, playing_ ? "Save or load" : "Your saved games", true);
        const int top = r.y + 22;
        shown_ = std::max(3, (r.y + r.h - top) / kRowH);
        if (!free_) {
            if (sel_ < scroll_) scroll_ = sel_;
            if (sel_ >= scroll_ + shown_) scroll_ = sel_ - shown_ + 1;
        }
        scroll_ = std::max(0, std::min(scroll_, std::max(0, rows() - shown_)));
        const bool bar = rows() > shown_;
        if (!keys_.open) hits::addWheel(Rect{r.x - 8, r.y, lw + 16, r.h}, [this](int dir) {
            scroll_ += dir;
            free_ = true;
        });
        for (int k = scroll_; k < rows() && k < scroll_ + shown_; ++k) {
            const Rect b{r.x, top + (k - scroll_) * kRowH, lw - (bar ? 10 : 0), kRowH - 3};
            const bool on = k == sel_;
            if (on) holo::row(c, b, act_ < 0);
            else c.frameRect(b.x, b.y, b.w, b.h, holo::tint(), 1, 34);
            hits::addAction(b, [this, k]() { clickRow_ = k; }, hits::Light::Box);
            if (playing_ && k == 0) {
                drawTextAligned(c, FONT_LG, b.x, b.y + (b.h - FONT_LG.lineHeight) / 2 - 1, 40, Align::Center, "+", holo::trim());
                drawText(c, FONT_MDB, b.x + 44, b.y + 1, "Save this game", on ? rgb(255, 255, 255) : theme::text);
                drawText(c, FONT_XS, b.x + 44, b.y + 18, "Under a name of your own", theme::dim);
                continue;
            }
            const saves::Slot& s = slots_[size_t(k - first())];
            const int f = factionOf(s.info);
            if (f >= 0) drawFactionIcon(c, f, b.x + 8, b.y + (b.h - 24) / 2, 24);
            drawText(c, FONT_MDB, b.x + 44, b.y + 1, fitText(FONT_MDB, titleOf(s), b.w - 52), on ? rgb(255, 255, 255) : theme::text);
            const saves::Seat* y = s.info.you();
            std::string sub = s.kept ? "Kept automatically" : "";
            if (s.info.round > 0 && !s.kept) sub = "Round " + std::to_string(s.info.round);
            if (y && !s.kept) sub += (sub.empty() ? "" : kDot) + std::to_string(y->vp) + "/" + std::to_string(s.info.goal) + " VP";
            const std::string w = whenText(s.info.when, false);
            if (!w.empty()) sub += (sub.empty() ? "" : kDot) + w;
            drawText(c, FONT_XS, b.x + 44, b.y + 18, fitText(FONT_XS, sub, b.w - 52), s.kept ? theme::goldDim : theme::dim);
        }
        if (bar) drawScrollBar(c, Rect{r.x + lw - 5, top, 4, shown_ * kRowH - 3}, scroll_, shown_, rows(), [this](int dir) {
            scroll_ += dir * std::max(1, shown_ - 1);
            free_ = true;
        });
        c.fillRect(r.x + lw + 10, r.y, 1, r.h, holo::tint(), 70);
        // ---- the chosen one
        const saves::Slot* s = slot();
        if (!s) {
            const char* head = playing_ ? "Save this game" : "No saved games yet";
            drawText(c, FONT_LG, px, r.y + 2, head, holo::trim());
            menupage::words(c, FONT_SM, px, r.y + 34, pw,
                            playing_ ? "Give it a name and it stays in the list as the game is now. You can load it whenever you like, and it stays there."
                                     : "In a game, open the menu and choose Saved games to keep it under a name.",
                            theme::text);
            if (playing_) menupage::words(c, FONT_XS, px, r.y + 92, pw,
                                          "Your game also saves itself after every answer, as always: Continue game on the title screen takes you back to where you left it.", theme::dim);
            if (!note_.empty()) drawText(c, FONT_SM, px, r.y + r.h - 20, fitText(FONT_SM, note_, pw), noteBad_ ? theme::red : theme::green);
            if (playing_) hints = {{"A", "Save"}, {"\xE2\x86\x91\xE2\x86\x93", "Choose"}};
        } else {
            const saves::Info& i = s->info;
            const int f = factionOf(i);
            int tx = px;
            if (f >= 0) {
                const Rect pic{px, r.y + 2, 58, 58};
                if (portraits::has(f)) {
                    c.fillRect(pic.x, pic.y, pic.w, pic.h, portraits::backdrop(f));
                    portraits::draw(c, f, pic.x, pic.y, pic.w, now);
                    c.frameRect(pic.x, pic.y, pic.w, pic.h, holo::tint(), 1, 220);
                } else drawFactionIcon(c, f, pic.x + 5, pic.y + 5, 48);
                tx = px + 70;
            }
            const int tw = px + pw - tx;
            const std::string title = titleOf(*s);
            drawText(c, textWidth(FONT_LG, title) <= tw ? FONT_LG : FONT_MDB, tx, r.y, fitText(FONT_MDB, title, tw), holo::trim());
            drawText(c, FONT_SM, tx, r.y + 25, fitText(FONT_SM, f >= 0 ? ti::kFactions[f].name : "Saved by an earlier version", tw), theme::text);
            std::string line = i.round > 0 ? "Round " + std::to_string(i.round) + ", " + phaseText(i.phase) : std::string();
            const std::string head = line;
            for (const bool year : {true, false}) {
                const std::string w = whenText(i.when, year);
                line = head + (w.empty() || head.empty() ? "" : kDot) + w;
                if (textWidth(FONT_XS, line) <= tw) break;
            }
            drawText(c, FONT_XS, tx, r.y + 45, fitText(FONT_XS, line, tw), theme::dim);
            int y = r.y + 68;
            const std::string mods = modulesText(i.modules);
            if (!mods.empty()) {
                drawText(c, FONT_XS, px, y, fitText(FONT_XS, mods, pw), holo::tintText());
                y += 18;
            }
            // everyone's points
            const int n = int(i.seats.size()), by = r.y + r.h - 30, room = by - 24 - y;
            if (n > 0) {
                holo::label(c, px, y, "Victory points, to " + std::to_string(i.goal), true);
                y += 17;
                std::vector<int> order;
                for (int k = 0; k < n; ++k) order.push_back(k);
                std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return i.seats[size_t(a)].vp > i.seats[size_t(b)].vp; });
                const int rh = std::max(18, std::min(25, (room - 17) / n));
                for (int k : order) {
                    const saves::Seat& q = i.seats[size_t(k)];
                    const int qf = q.faction.empty() ? -1 : ti::findFaction(q.faction.c_str());
                    const Rect b{px, y, pw, rh - 2};
                    if (q.you) c.fillRect(b.x, b.y, b.w, b.h, holo::tint(), 34);
                    c.fillRect(b.x, b.y, 3, b.h, q.color >= 0 ? pcolours::base(q.color) : theme::border);
                    if (qf >= 0) drawFactionIcon(c, qf, b.x + 9, b.y + (b.h - 18) / 2, 18);
                    drawText(c, q.you ? FONT_SMB : FONT_SM, b.x + 34, b.y + (b.h - FONT_SM.lineHeight) / 2,
                             fitText(FONT_SM, (qf >= 0 ? std::string(ti::kFactions[qf].name) : std::string("Not chosen yet")) + (q.you ? " (you)" : ""), b.w - 34 - 130), q.you ? theme::text : rgb(200, 212, 226));
                    const int goal = std::max(1, i.goal), bw = 84, bx = b.x + b.w - 30 - bw;
                    c.fillRect(bx, b.y + b.h / 2 - 2, bw, 4, theme::border, 120);
                    c.fillRect(bx, b.y + b.h / 2 - 2, bw * std::min(q.vp, goal) / goal, 4, q.you ? holo::trim() : holo::tint());
                    drawTextAligned(c, FONT_SMB, b.x, b.y + (b.h - FONT_SMB.lineHeight) / 2, b.w - 6, Align::Right, std::to_string(q.vp), theme::text);
                    y += rh;
                }
            } else drawText(c, FONT_XS, px, y, "What is in it wasn't noted then. It loads all the same.", theme::dim);
            // the buttons, and what they do
            const std::vector<int> a = acts();
            int x = px;
            for (int k = 0; k < int(a.size()); ++k) {
                static const char* const kLabel[4] = {"Load", "Save over it", "Rename", "Delete"};
                const bool sure = sure_ == a[size_t(k)], on = act_ == k;
                const std::string label = sure ? "Sure?" : kLabel[a[size_t(k)]];
                const int bw = std::max(66, holo::buttonWidth(kLabel[a[size_t(k)]], "", true) + (a[size_t(k)] == aLoad ? 26 : 0));
                const Rect b{x, by, bw, 26};
                holo::button(c, b, label, "", sure ? holo::Btn_::Bad : a[size_t(k)] == aLoad ? holo::Btn_::Primary : holo::Btn_::Plain, true);
                if (on) c.frameRect(b.x - 3, b.y - 3, b.w + 6, b.h + 6, holo::tint(), 1);
                hits::addAction(b, [this, k]() { clickAct_ = k; }, hits::Light::Box);
                x += bw + 9;
            }
            std::string tell = note_;
            if (sure_ == aDelete) tell = "Delete it for good? Press again.";
            else if (sure_ == aOver) tell = "It becomes the game as it is now. Press again.";
            else if (tell.empty() && playing_) tell = "Load: the game you are in is kept in this list.";
            else if (tell.empty() && s->kept) tell = "Kept when another game took its place. Rename it to keep it for good.";
            drawText(c, FONT_XS, px, by - 19, fitText(FONT_XS, tell, pw), sure_ >= 0 ? theme::gold : noteBad_ && !note_.empty() ? theme::red : !note_.empty() ? theme::green : theme::dim);
            if (act_ < 0) hints = {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"A", "Load, rename, delete"}};
            else hints = {{"\xE2\x97\x80\xE2\x96\xB6", "Choose"}, {"A", "Press it"}};
        }
        hints.push_back({"B", act_ >= 0 ? "Back to the list" : playing_ ? "Close" : "Back"});
        pg.hints(hints);
    }
    if (keys_.open) keys_.draw(c, now, renaming_.empty() ? "Save this game as" : "Rename it to", keyText("Type a name. Done: START."));
}

// ------------------------------------------------------------------ from the title
class SavesScene : public Scene {
public:
    SavesScene() : panel_(nullptr) {}
    void update(App& app, const Input& in, uint32_t now) override {
        if (panel_.update(app, in, now)) return;
        std::unique_ptr<GameSession> s = panel_.takeLoaded();
        app.pop();
        if (s) app.push(makeGameScene(std::move(s)));
    }
    void draw(App&, Canvas& c, uint32_t now) override {
        titleScreenBackdrop(c, now);
        panel_.draw(c, now);
    }
    bool animating() const override { return true; }

private:
    Panel panel_;
};

}  // namespace savesui

std::unique_ptr<Scene> makeSavesScene() { return std::unique_ptr<Scene>(new savesui::SavesScene()); }
