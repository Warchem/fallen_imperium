// The Rules Reference (0.91.49): data, the topic for a question, search, the reader and its title-screen scene. See rules_ref.h.
#include "app/rules_ref.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#include "app/app.h"
#include "audio/audio.h"
#include "engine/decision.h"
#include "engine/state.h"
#include "gfx/font.h"
#include "app/title_ui.h"
#include "ui/hits.h"
#include "ui/holo.h"
#include "ui/menu_page.h"
#include "ui/rules_codex.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace rulesref {

namespace {
#include "app/gen/rules_lrr.inc"

constexpr int kTopics = int(sizeof(kRuleTopics) / sizeof(kRuleTopics[0]));
const char* const kGroupNames[kGroups] = {"Turns and phases",       "Map and movement",        "Combat",
                                          "Units and production",   "Planets and technology",  "Cards, tokens and deals",
                                          "Strategy cards",         "Setup, errata and FAQ",   "Thunder\xE2\x80\x99s Edge",
                                          "Twilight\xE2\x80\x99s Fall", "Discordant Stars",        "Discordant Stars factions"};
const char* const kGroupTabs[kGroups] = {"Turns", "Map", "Combat", "Units", "Planets", "Cards", "Strategy", "Setup & FAQ",
                                         "All topics", "All topics", "Rules", "Factions"};
const char* const kBookNames[kBooks] = {"Living Rules Reference 2.0", "Thunder\xE2\x80\x99s Edge", "Twilight\xE2\x80\x99s Fall",
                                        "Discordant Stars"};
const char* const kBookShort[kBooks] = {"Rules Reference", "Thunder\xE2\x80\x99s Edge", "Twilight\xE2\x80\x99s Fall",
                                        "Discordant Stars"};

std::string lower(const std::string& s) {
    std::string o = s;
    for (char& ch : o) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return o;
}
bool contains(const char* text, const std::string& q) { return text && lower(text).find(q) != std::string::npos; }

// the Living Rules Reference's topics A to Z by title (its own order is by number: nearly the same, but Complete Setup, Errata
// and FAQ go in their places)
const std::vector<int>& alphabetical() {
    static std::vector<int> v;
    if (v.empty()) {
        for (int i = 0; i < kTopics; ++i)
            if (kRuleTopics[i].group < 8) v.push_back(i);
        std::stable_sort(v.begin(), v.end(), [](int a, int b) { return lower(kRuleTopics[a].title) < lower(kRuleTopics[b].title); });
    }
    return v;
}

const Rect kPanel{12, 6, 616, 442};
constexpr int kTextX = 30, kTextW = 572;
}  // namespace

int topicCount() { return kTopics; }
const RuleTopic& topic(int i) { return kRuleTopics[std::max(0, std::min(kTopics - 1, i))]; }
const RuleLine& line(int i) { return kRuleLines[std::max(0, std::min(int(sizeof(kRuleLines) / sizeof(kRuleLines[0])) - 1, i))]; }
int related(const RuleTopic& t, int k) { return k >= 0 && k < t.relCount ? kRuleRelated[t.relFirst + k] : -1; }
int find(const std::string& id) {
    for (int i = 0; i < kTopics; ++i)
        if (id == kRuleTopics[i].id) return i;
    return -1;
}
const char* groupName(int g) { return g >= 0 && g < kGroups ? kGroupNames[g] : ""; }
const char* groupTab(int g) { return g >= 0 && g < kGroups ? kGroupTabs[g] : ""; }
int bookOf(int group) { return group < 8 ? 0 : group == 8 ? 1 : group == 9 ? 2 : 3; }
const char* bookName(int book) { return book >= 0 && book < kBooks ? kBookNames[book] : ""; }
std::string label(int i) {
    if (i < 0 || i >= kTopics) return std::string();
    const RuleTopic& t = kRuleTopics[i];
    if (t.group >= 8) return std::string(kBookShort[bookOf(t.group)]) + ": " + t.title;  // "Thunder's Edge: The Fracture"
    return std::isdigit(static_cast<unsigned char>(t.id[0])) && std::strcmp(t.id, "0") != 0
               ? std::string("Rules ") + t.id + ": " + t.title
               : std::string("Rules: ") + t.title;
}

int contextTopic(const ti::Game& g, const ti::Decision& d) {
    (void)g;
    using ti::Tag;
    const char* id = nullptr;
    switch (d.tag) {
        case Tag::Faction: case Tag::GalaxyPlace: id = "0"; break;
        case Tag::SetupSecret: id = "61"; break;
        case Tag::SetupTech: id = "90"; break;
        case Tag::StrategyPick: id = "84"; break;
        case Tag::ActionChoice: case Tag::EndTurn: id = "3"; break;
        case Tag::Activate: case Tag::ActivateConfirm: id = "89"; break;
        case Tag::Movement: id = "58"; break;
        case Tag::SpaceCannonFire: case Tag::CannonTarget: id = "77"; break;
        case Tag::AssignHits: id = d.planet >= 0 ? "42" : "78"; break;
        case Tag::Retreat: case Tag::RetreatTo: case Tag::RetreatCargo: id = "78"; break;
        case Tag::Bombard: case Tag::BombardPlan: id = "15"; break;
        case Tag::LandForces: id = "49"; break;
        case Tag::Custodians: id = "27"; break;
        case Tag::Production: id = "67"; break;
        case Tag::Payment: id = d.influence ? "47" : "75"; break;
        case Tag::Research: case Tag::ExtraResearch: case Tag::SkipPrereq: case Tag::UseTech: id = "90"; break;
        case Tag::SecondaryUse: id = "82"; break;
        case Tag::Leadership: id = "52"; break;
        case Tag::DiplomacySystem: case Tag::ReadyPlanets: id = "32"; break;
        case Tag::PoliticsSpeaker: case Tag::AgendaPeek: id = "66"; break;
        case Tag::ConstructionWhat: case Tag::ConstructionWhere: case Tag::ConstructionSystem: case Tag::ConstructionChoice:
        case Tag::ConstructionDock: id = "24"; break;
        case Tag::TradeReplenish: case Tag::TradeX1Offer: case Tag::TradeX1Accept: case Tag::TradeX1Settle: id = "92"; break;
        case Tag::WarfareToken: case Tag::WarfareDock: id = "99"; break;
        case Tag::ScorePublic: case Tag::ScoreSecret: case Tag::DiscardSecret: id = "61"; break;
        case Tag::ImperialScore: id = "45"; break;
        case Tag::TokenGain: case Tag::TokenRedistribute: case Tag::TokenSpend: case Tag::TokenFromPool: id = "20"; break;
        case Tag::RemoveExcess: id = "37"; break;
        case Tag::PlayActionCard: case Tag::CardTarget: case Tag::DiscardActionCard: id = "2"; break;
        case Tag::VoteOutcome: case Tag::VotePlanets: case Tag::Predict: case Tag::TieBreak: case Tag::AgendaChoice: id = "8"; break;
        case Tag::GiveNote: case Tag::PlayNote: id = "69"; break;
        case Tag::LawAbility: id = "7"; break;
        case Tag::StrategyGive: id = "83"; break;
        case Tag::ComponentChoice: id = "22"; break;
        case Tag::ExploreChoice: case Tag::ExploreOrder: id = "35"; break;
        case Tag::RelicChoice: id = "73"; break;
        case Tag::LegendaryAbility: id = "53"; break;
        case Tag::Negotiate: case Tag::DealOffer: case Tag::DealResponse: case Tag::DealCounter: case Tag::LoanRepay: id = "28"; break;
        case Tag::EngageCoexisting: id = "TE16"; break;  // (0.91.51)
        default: break;
    }
    // (0.91.51) Thunder's Edge's and Twilight's Fall's own questions (by the ability asking)
    using ti::Ab;
    switch (static_cast<Ab>(d.ability)) {
        case Ab::Expedition: case Ab::ExpeditionPay: case Ab::TePlace: case Ab::TeInfantry: id = "TE5"; break;
        case Ab::IngressPlace: case Ab::FractureRoll: id = "TE7"; break;
        case Ab::ScarTech: id = "TE13"; break;
        case Ab::TfSplicePick: case Ab::TfSpliceKeep: id = "TF4"; break;
        case Ab::TfEdictPick: id = "TF8"; break;
        case Ab::TfGenome: id = "TF3"; break;
        case Ab::TfParadigm: id = "TF5"; break;
        default: break;
    }
    return id ? find(id) : -1;
}

std::vector<int> search(const std::string& query) {
    std::string q = lower(query);
    while (!q.empty() && q.back() == ' ') q.pop_back();
    while (!q.empty() && q.front() == ' ') q.erase(0, 1);
    std::vector<std::pair<int, int>> hits;  // (score, topic)
    if (q.empty()) return {};
    for (int i = 0; i < kTopics; ++i) {
        const RuleTopic& t = kRuleTopics[i];
        int score = -1;
        if (q == t.id || lower(t.title) == q) score = 0;
        else if (lower(t.title).find(q) == 0) score = 1;
        else if (contains(t.title, q)) score = 2;
        else if (contains(t.shortText, q) || contains(t.note, q)) score = 3;
        else {
            int n = 0;
            for (int k = 0; k < t.count; ++k) n += contains(kRuleLines[t.first + k].text, q) ? 1 : 0;
            if (n) score = 10 - std::min(5, n);  // (more mentions first)
        }
        if (score >= 0) hits.push_back({score, i});
    }
    std::stable_sort(hits.begin(), hits.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
    std::vector<int> out;
    for (const auto& h : hits) out.push_back(h.second);
    return out;
}

// ---------------------------------------------------------------- the reader
Reader::Reader(int t) {
    if (t >= 0 && t < kTopics) {
        book_ = bookOf(kRuleTopics[t].group);
        const std::vector<int> secs = sections();
        tab_ = int(std::find(secs.begin(), secs.end(), int(kRuleTopics[t].group)) - secs.begin());
        if (tab_ >= int(secs.size())) tab_ = 0;
        const std::vector<int> l = list();
        sel_ = int(std::find(l.begin(), l.end(), t) - l.begin());
        if (sel_ >= int(l.size())) sel_ = 0;
        direct_ = true;
        openTopic(t, false);
    }
}

std::vector<int> Reader::sections() const {
    std::vector<int> v;
    if (book_ == 0) {
        v.push_back(-1);  // A-Z
        for (int g = 0; g < 8; ++g) v.push_back(g);
    } else if (book_ == 1) {
        v.push_back(8);
    } else if (book_ == 2) {
        v.push_back(9);
    } else {
        v.push_back(10);
        v.push_back(11);
    }
    if (!query_.empty()) v.push_back(-2);  // the search's results, from every book
    return v;
}
int Reader::section() const {
    const std::vector<int> v = sections();
    return v[size_t(std::max(0, std::min(int(v.size()) - 1, tab_)))];
}

std::vector<int> Reader::list() const {
    const int s = section();
    if (s == -1) return alphabetical();
    if (s == -2) return found_;
    std::vector<int> v;
    for (int i = 0; i < kTopics; ++i)
        if (kRuleTopics[i].group == s) v.push_back(i);
    return v;
}

void Reader::openTopic(int t, bool remember) {
    if (t < 0 || t >= kTopics) return;
    if (remember && view_ == kTopic && topic_ >= 0) history_.push_back(topic_);
    view_ = kTopic;
    topic_ = t;
    textScroll_ = 0;
    link_ = 0;
    listFree_ = false;
    buildRows();
}

void Reader::buildRows() {
    rows_.clear();
    const RuleTopic& t = kRuleTopics[topic_];
    const int W = textW_ > 0 ? textW_ : kTextW;
    rowsTopic_ = topic_, rowsW_ = textW_;
    auto add = [this](uint8_t kind, const std::string& num, const std::string& text, int h, int indent, uint32_t colour,
                      uint32_t numColour = 0) {
        Row r;
        r.kind = kind;
        r.num = num;
        r.text = text;
        r.h = h;
        r.indent = indent;
        r.colour = colour;
        r.numColour = numColour;
        rows_.push_back(r);
    };
    auto gap = [&](int h) { add(5, "", "", h, 0, 0); };
    // a paragraph, wrapped (its "\n" start new lines at the same indent); the number on its first line
    auto para = [&](uint8_t kind, const std::string& num, const char* text, const FontData& f, int indent, uint32_t colour,
                    uint32_t numColour) {
        std::string s = text, piece;
        bool first = true;
        size_t from = 0;
        while (from <= s.size()) {
            const size_t nl = s.find('\n', from);
            piece = s.substr(from, nl == std::string::npos ? std::string::npos : nl - from);
            const std::vector<std::string> ls = wrapText(f, piece, kind == 1 || kind == 2 || kind == 7 ? W - 24 : W - indent - 4);
            for (const std::string& l : ls) {
                add(kind, first ? num : "", l, f.lineHeight, indent, colour, numColour);
                first = false;
            }
            if (nl == std::string::npos) break;
            from = nl + 1;
        }
    };
    add(0, "", "IN SHORT", 16, 0, theme::cyan);
    para(1, "", t.shortText, FONT_MD, 0, theme::text, 0);
    gap(8);
    if (t.note) {
        add(0, "", "IN THIS GAME", 16, 0, theme::gold);
        para(2, "", t.note, FONT_SM, 0, theme::text, 0);
        gap(8);
    }
    if (t.update) {  // (0.91.51) a newer ruling (Thunder's Edge's)
        add(0, "", "NEWER RULING", 16, 0, rgb(255, 120, 200));
        para(7, "", t.update, FONT_SM, 0, theme::text, 0);
        gap(8);
    }
    {
        static const char* const kSource[kBooks] = {"LIVING RULES REFERENCE 2.0", "THUNDER\xE2\x80\x99S EDGE RULEBOOK",
                                                    "TWILIGHT\xE2\x80\x99S FALL RULEBOOK", "DISCORDANT STARS REFERENCE"};
        add(0, "", kSource[bookOf(t.group)], 16, 0, theme::faint);
    }
    for (int k = 0; k < t.count; ++k) {
        const RuleLine& l = kRuleLines[t.first + k];
        switch (l.kind) {
            case 0: para(3, "", l.text, FONT_SM, 0, theme::text, 0); break;
            case 1: para(3, l.num, l.text, FONT_SM, 42, theme::text, theme::cyan); break;
            case 2: para(3, l.num, l.text, FONT_SM, 58, theme::text, theme::cyan); break;
            case 3:
                gap(6);
                add(4, l.num, l.text, 20, 0, theme::gold, theme::dim);
                break;
            case 4: para(3, "Q", l.text, FONT_SM, 22, rgb(236, 218, 170), theme::gold); break;
            case 5: para(3, "A", l.text, FONT_SM, 22, theme::text, theme::cyan); break;
            case 6:  // (0.91.51) a card's or a unit's name
                gap(2);
                add(8, "", l.text, 18, 0, rgb(245, 232, 205));
                break;
            default: break;
        }
        gap(4);
    }
}

bool Reader::update(App& app, const Input& in, uint32_t now) {
    (void)now;
    if (keys_.open) {  // the search's keyboard (a real keyboard types straight in)
        app.textEntry(true);
        const int r = keys_.update(in);
        if (r != 0) {
            if (r > 0) {
                query_ = keys_.text;
                found_ = search(query_);
                if (query_.empty()) found_.clear();
                if (view_ == kTopic) view_ = kIndex, history_.clear(), direct_ = false;  // (0.91.77: a search from an open topic)
                listFree_ = false;
                tab_ = query_.empty() ? 0 : int(sections().size()) - 1;  // (the results: the last section)
                sel_ = scroll_ = 0;
            }
        }
        return true;
    }
    const int ct = clickTab_, cl = clickLink_;
    clickTab_ = clickLink_ = -1;
    const int cT = clickTopic_;
    clickTopic_ = -1;
    // (0.91.77, owner) everything of the page takes the mouse while a topic is read too: the search, a section, a book
    if (clickSearch_) {
        clickSearch_ = false;
        keys_.begin(kbd::Keyboard::Name, query_);
        keys_.text.clear();
        return true;
    }
    if (view_ == kTopic && ((ct >= 0 && ct != tab_) || (clickBook_ >= 0 && clickBook_ != book_))) view_ = kIndex, history_.clear(), direct_ = false;
    if (view_ == kTopic) clickBook_ = -1;  // (the open book's own button)
    if (view_ == kIndex && cl >= 0 && topic_ >= 0 && cl < kRuleTopics[topic_].relCount) {  // (a related topic of the page shown beside the list)
        openTopic(related(kRuleTopics[topic_], cl), false);
        return true;
    }
    if (view_ == kTopic && cT >= 0) {  // (the PC interface: a click on another topic of the list)
        const std::vector<int> l = list();
        if (cT < int(l.size())) sel_ = cT, openTopic(l[size_t(cT)], true), audio::play(audio::Sfx::Toggle);
        return true;
    }
    if (view_ == kTopic) {
        const RuleTopic& t = kRuleTopics[topic_];
        const int maxScroll = std::max(0, int(rows_.size()) - textShown_);
        if (in.pressed(Btn::Up)) textScroll_ = std::max(0, textScroll_ - 1);
        if (in.pressed(Btn::Down)) textScroll_ = std::min(maxScroll, textScroll_ + 1);
        if (in.pressed(Btn::L2)) textScroll_ = std::max(0, textScroll_ - std::max(1, textShown_ - 2));
        if (in.pressed(Btn::R2)) textScroll_ = std::min(maxScroll, textScroll_ + std::max(1, textShown_ - 2));
        if (t.relCount > 0) {
            if (in.pressed(Btn::Left)) {
                link_ = (link_ + t.relCount - 1) % t.relCount;
                audio::play(audio::Sfx::Toggle);
            }
            if (in.pressed(Btn::Right)) {
                link_ = (link_ + 1) % t.relCount;
                audio::play(audio::Sfx::Toggle);
            }
        }
        if (cl >= 0 && cl < t.relCount) {
            openTopic(related(t, cl), true);
            return true;
        }
        if (in.pressed(Btn::A) && t.relCount > 0) {
            openTopic(related(t, link_), true);
            return true;
        }
        if (in.pressed(Btn::L1) || in.pressed(Btn::R1)) {  // the one before / after it in the section
            const std::vector<int> l = list();
            if (!l.empty()) {
                int at = int(std::find(l.begin(), l.end(), topic_) - l.begin());
                if (at >= int(l.size())) at = 0;
                else at = (at + (in.pressed(Btn::R1) ? 1 : int(l.size()) - 1)) % int(l.size());
                sel_ = at;
                openTopic(l[size_t(at)], true);
                audio::play(audio::Sfx::Toggle);
            }
            return true;
        }
        if (in.pressed(Btn::Y)) {  // every topic
            view_ = kIndex;
            history_.clear();
            direct_ = false;
            if (section() != -2 && bookOf(kRuleTopics[topic_].group) != book_) {  // (a link led to another book: show that one)
                book_ = bookOf(kRuleTopics[topic_].group);
                const std::vector<int> secs = sections();
                tab_ = int(std::find(secs.begin(), secs.end(), int(kRuleTopics[topic_].group)) - secs.begin());
                if (tab_ >= int(secs.size())) tab_ = 0;
            }
            const std::vector<int> l = list();
            const int at = int(std::find(l.begin(), l.end(), topic_) - l.begin());
            if (at < int(l.size())) sel_ = at;
            audio::play(audio::Sfx::Confirm);
            return true;
        }
        if (in.pressed(Btn::B) || in.mouse().rightClick) {
            if (!history_.empty()) {
                const int back = history_.back();
                history_.pop_back();
                openTopic(back, false);
            } else if (direct_) {
                return false;
            } else {
                view_ = kIndex;
            }
            return true;
        }
        if (in.pressed(Btn::Menu)) return false;
        return true;
    }
    // the index: L1 / R1 the book, left / right its sections
    const int cb = clickBook_;
    clickBook_ = -1;
    const int nb = kBooks;
    if ((in.pressed(Btn::L1) || in.pressed(Btn::R1) || (cb >= 0 && cb != book_))) {
        book_ = cb >= 0 ? cb : (book_ + (in.pressed(Btn::R1) ? 1 : nb - 1)) % nb;
        tab_ = sel_ = scroll_ = 0;
        audio::play(audio::Sfx::Toggle);
    }
    const int n = int(sections().size());
    if (ct >= 0 && ct < n && ct != tab_) {
        tab_ = ct;
        sel_ = scroll_ = 0;
        audio::play(audio::Sfx::Toggle);
    }
    if (in.pressed(Btn::Left) && n > 1) {
        tab_ = (tab_ + n - 1) % n;
        sel_ = scroll_ = 0;
        audio::play(audio::Sfx::Toggle);
    }
    if (in.pressed(Btn::Right) && n > 1) {
        tab_ = (tab_ + 1) % n;
        sel_ = scroll_ = 0;
        audio::play(audio::Sfx::Toggle);
    }
    const std::vector<int> l = list();
    const int m = int(l.size());
    for (Btn b : {Btn::Up, Btn::Down, Btn::Left, Btn::Right, Btn::L1, Btn::R1, Btn::L2, Btn::R2})
        if (in.pressed(b)) listFree_ = false;
    if (m > 0) {
        if (in.pressed(Btn::Up)) sel_ = (sel_ + m - 1) % m;
        if (in.pressed(Btn::Down)) sel_ = (sel_ + 1) % m;
        if (in.pressed(Btn::L2)) sel_ = std::max(0, sel_ - listShown_);
        if (in.pressed(Btn::R2)) sel_ = std::min(m - 1, sel_ + listShown_);
        sel_ = std::max(0, std::min(m - 1, sel_));
        if (!listFree_) {
            if (sel_ < scroll_) scroll_ = sel_;
            if (sel_ >= scroll_ + listShown_) scroll_ = sel_ - listShown_ + 1;
        }
        if (in.pressed(Btn::A)) {
            history_.clear();
            const int keep = holo::on() && rowsTopic_ == l[size_t(sel_)] ? textScroll_ : 0;  // (its page beside the list may be scrolled already)
            openTopic(l[size_t(sel_)], false);
            textScroll_ = keep;
            return true;
        }
    }
    if (in.pressed(Btn::Y)) {
        keys_.begin(kbd::Keyboard::Name, query_);
        keys_.text.clear();
        return true;
    }
    if (in.pressed(Btn::B) || in.pressed(Btn::Menu) || in.mouse().rightClick) return false;
    return true;
}

void Reader::draw(Canvas& c, uint32_t now) {
    if (holo::on()) drawPc(c, now);
    else if (view_ == kTopic) drawTopic(c, now);
    else drawIndex(c, now);
    if (keys_.open) keys_.draw(c, now, "Search the rules", keyText("A word or two - a title, a unit, a card. Done: START.").c_str());
}

void Reader::drawIndex(Canvas& c, uint32_t now) {
    const Rect P = kPanel;
    drawPanel(c, P, theme::panel, theme::cyan, 12, 248);
    hits::addBlock(P);
    rulescodex::draw(c, float(P.x + 30), float(P.y + 34), now, false, 255, true);
    drawText(c, FONT_LG, P.x + 58, P.y + 10, "Rules Reference", theme::gold);
    static const char* const kAbout[kBooks] = {"Twilight Imperium Fourth Edition \xC2\xB7 Prophecy of Kings",
                                               "The expansion\xE2\x80\x99s rulebook and its clarifications",
                                               "The game mode\xE2\x80\x99s rulebook", "Fan expansion \xC2\xB7 the factions and their rulings"};
    drawTextAligned(c, FONT_XS, P.x, P.y + 12, P.w - 16, Align::Right, kBookNames[book_], theme::dim);
    if (section() == -2)
        drawTextAligned(c, FONT_XS, P.x, P.y + 25, P.w - 16, Align::Right,
                        std::to_string(found_.size()) + (found_.size() == 1 ? " topic mentions \"" : " topics mention \"") + query_ + "\"",
                        theme::cyan);
    else
        drawTextAligned(c, FONT_XS, P.x, P.y + 25, P.w - 16, Align::Right, kAbout[book_], theme::faint);
    // (0.91.51) the books: L1 / R1
    {
        static const char* const kPill[kBooks] = {"Living Rules 2.0", "Thunder\xE2\x80\x99s Edge", "Twilight\xE2\x80\x99s Fall",
                                                  "Discordant Stars"};
        const int by0 = P.y + 44;
        int bx = P.x + 14;
        bx += drawButtonBadge(c, bx, by0 + 2, "L1") + 6;
        const int right = P.x + P.w - 14 - 30;
        const int pw = (right - bx - 3 * 6) / kBooks;
        for (int b = 0; b < kBooks; ++b) {
            const Rect r{bx + b * (pw + 6), by0, pw, 20};
            const bool on = b == book_;
            c.fillRoundRect(r.x, r.y, r.w, r.h, 10, on ? rgb(40, 30, 70) : rgb(13, 18, 32), 255);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 10, on ? theme::cyan : theme::border, 1);
            drawTextAligned(c, FONT_XS, r.x, r.y + 4, r.w, Align::Center, kPill[b], on ? theme::cyan : theme::dim);
            hits::addAction(r, [this, b]() { clickBook_ = b; });
        }
        drawButtonBadge(c, right + 6, by0 + 2, "R1");
    }
    // the book's sections (the A-Z and the groups; the search's results, from every book)
    const std::vector<int> secs = sections();
    const int n = int(secs.size());
    std::vector<std::string> names;
    for (int sg : secs) names.push_back(sg == -1 ? "A\xE2\x80\x93Z" : sg == -2 ? "Found" : kGroupTabs[sg]);
    const FontData* tf = &FONT_SMB;
    int total = 0;
    for (const std::string& nm : names) total += textWidth(*tf, nm) + 14;
    if (total > P.w - 28) {
        tf = &FONT_XS;
        total = 0;
        for (const std::string& nm : names) total += textWidth(*tf, nm) + 12;
    }
    const int pad = tf == &FONT_SMB ? 14 : 12;
    const int extra = n > 1 ? std::max(0, (P.w - 28 - total) / n) : 0;
    int x = P.x + 14;
    const int ty = P.y + 72;
    for (int k = 0; k < n; ++k) {
        const int w = textWidth(*tf, names[size_t(k)]) + pad + extra + (n == 1 ? 40 : 0);
        const Rect r{x, ty, w - 3, 24};
        const bool on = k == tab_;
        c.fillRoundRect(r.x, r.y, r.w, r.h, 6, on ? theme::panelHi : rgb(13, 18, 32), 255);
        c.frameRoundRect(r.x, r.y, r.w, r.h, 6, on ? theme::gold : theme::border, 1);
        drawTextAligned(c, *tf, r.x, r.y + (24 - tf->lineHeight) / 2, r.w, Align::Center, names[size_t(k)],
                        on ? theme::gold : secs[size_t(k)] == -2 ? theme::cyan : theme::dim);
        hits::addAction(r, [this, k]() { clickTab_ = k; });
        x += w;
    }
    // the list
    const std::vector<int> l = list();
    const int rowH = 21, ly = ty + 30;
    listShown_ = 12;
    const int lh = listShown_ * rowH;
    for (int k = scroll_; k < int(l.size()) && k < scroll_ + listShown_; ++k) {
        const RuleTopic& t = kRuleTopics[l[size_t(k)]];
        const Rect r{P.x + 14, ly + (k - scroll_) * rowH, P.w - 40, rowH - 1};
        const bool sel = k == sel_;
        if (sel) {
            c.fillRoundRect(r.x, r.y, r.w, r.h, 5, theme::panelHi, 255);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 5, theme::gold, 1, 220);
        }
        const bool numbered = std::isdigit(static_cast<unsigned char>(t.id[0])) && std::strcmp(t.id, "0") != 0;
        drawTextAligned(c, FONT_SMB, r.x, r.y + 2, 36, Align::Right, numbered ? t.id : "\xE2\x80\xA2", theme::cyan);
        drawText(c, FONT_SM, r.x + 46, r.y + 2, fitText(FONT_SM, t.title, 260), sel ? theme::text : rgb(200, 205, 220));
        if (section() < 0)
            drawTextAligned(c, FONT_XS, r.x, r.y + 4, r.w - 10, Align::Right, kGroupNames[t.group], theme::faint);
        else
            drawText(c, FONT_XS, r.x + 312, r.y + 4, fitText(FONT_XS, t.shortText, r.w - 322), theme::faint);
        hits::add(r, [this, k]() { sel_ = k; });  // (a click: chosen, and A reads it)
    }
    if (l.empty())
        drawTextAligned(c, FONT_SM, P.x, ly + 40, P.w, Align::Center,
                        query_.empty() ? "Nothing here." : "Nothing in the rules mentions \"" + query_ + "\".", theme::dim);
    if (int(l.size()) > listShown_)
        drawScrollBar(c, Rect{P.x + P.w - 18, ly, 4, lh}, scroll_, listShown_, int(l.size()));
    // the chosen topic in short
    const int by = ly + lh + 6;
    c.fillRoundRect(P.x + 14, by, P.w - 28, P.y + P.h - 10 - by, 8, rgb(10, 16, 30), 255);
    c.frameRoundRect(P.x + 14, by, P.w - 28, P.y + P.h - 10 - by, 8, theme::border, 1);
    if (!l.empty()) {
        const RuleTopic& t = kRuleTopics[l[size_t(std::max(0, std::min(int(l.size()) - 1, sel_)))]];
        drawText(c, FONT_XS, P.x + 26, by + 6, "IN SHORT", theme::cyan);
        drawTextAligned(c, FONT_XS, P.x + 26, by + 6, P.w - 52, Align::Right, label(l[size_t(std::max(0, sel_))]), theme::faint);
        const std::vector<std::string> ls = wrapText(FONT_SM, t.shortText, P.w - 52);
        int yy = by + 21;
        for (size_t i = 0; i < ls.size() && i < 3; ++i, yy += FONT_SM.lineHeight) drawText(c, FONT_SM, P.x + 26, yy, ls[i], theme::text);
    }
    drawHintBar(c, {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"\xE2\x86\x90\xE2\x86\x92", "Section"}, {"R1", "Book"}, {"A", "Read"},
                    {"Y", "Search"}, {"B", "Close"}});
    (void)now;
}

void Reader::drawPage(Canvas& c, int x0, int w, int top, int bottom, int barX) {
    // the page, from textScroll_
    int y = top, shown = 0;
    for (size_t k = size_t(std::max(0, textScroll_)); k < rows_.size(); ++k) {
        const Row& r = rows_[k];
        if (y + r.h > bottom) break;
        switch (r.kind) {
            case 0: drawText(c, FONT_XS, x0, y + 2, r.text, r.colour); break;
            case 1:
            case 2:
            case 7:
                c.fillRect(x0, y, 3, r.h, r.kind == 1 ? theme::cyan : r.kind == 2 ? theme::gold : rgb(255, 120, 200), 200);
                c.fillRect(x0 + 3, y, w - 3, r.h, r.kind == 1 ? rgb(14, 30, 46) : r.kind == 2 ? rgb(36, 28, 14) : rgb(40, 16, 36), 255);
                drawText(c, r.kind == 1 ? FONT_MD : FONT_SM, x0 + 12, y + (r.kind == 1 ? 1 : 0), r.text, r.colour);
                break;
            case 3: {
                if (!r.num.empty()) drawTextAligned(c, FONT_XS, x0 + r.indent - 46, y + 3, 38, Align::Right, r.num, r.numColour);
                // a step's own name ("STEP 1\xE2\x80\x94SCORE OBJECTIVES:", "ii. VOTE:") in gold
                const size_t colon = r.text.find(':');
                size_t lab = 0;
                if (colon != std::string::npos && colon <= 48) {
                    bool caps = false, lowerSeen = false;
                    for (size_t q = 0; q < colon; ++q) {
                        const unsigned char ch = static_cast<unsigned char>(r.text[q]);
                        if (std::isupper(ch)) caps = true;
                        if (std::islower(ch) && !(q < 4 && (ch == 'i' || ch == 'v'))) lowerSeen = true;  // ("ii." "iv.")
                    }
                    if (caps && !lowerSeen) lab = colon + 1;
                }
                int tx = x0 + r.indent;
                if (lab) tx += drawText(c, FONT_SM, tx, y, r.text.substr(0, lab), rgb(236, 200, 120));
                drawText(c, FONT_SM, tx, y, r.text.substr(lab), r.colour);
                break;
            }
            case 8: drawText(c, FONT_SMB, x0, y + 2, r.text, r.colour); break;
            case 4: {
                int hx = x0;
                if (!r.num.empty()) hx += drawText(c, FONT_XS, hx, y + 6, r.num, r.numColour) + 8;
                drawText(c, FONT_SMB, hx, y + 3, r.text, r.colour);
                break;
            }
            default: break;
        }
        y += r.h;
        ++shown;
    }
    textShown_ = shown;
    if (shown < int(rows_.size())) {
        drawScrollBar(c, Rect{barX, top, 4, bottom - top}, textScroll_, shown, int(rows_.size()), [this](int dir) { scrollText(dir * std::max(1, textShown_ - 2)); });
        if (!holo::on() && textScroll_ + shown < int(rows_.size()))
            drawTextAligned(c, FONT_XS, x0, bottom - 2, barX - 10 - x0, Align::Right, "\xE2\x96\xBC more", theme::faint);
    }
}
void Reader::scrollText(int d) { textScroll_ = std::max(0, std::min(std::max(0, int(rows_.size()) - textShown_), textScroll_ + d)); }
void Reader::scrollList(int d) {
    scroll_ = std::max(0, std::min(std::max(0, int(list().size()) - listShown_), scroll_ + d));
    listFree_ = true;
}
void Reader::drawRelated(Canvas& c, const RuleTopic& t, int x, int right, int ry, bool active) {
        drawText(c, FONT_XS, x, ry + 6, "RELATED", theme::faint);
        const int cx0 = x + 60, cw = right - cx0;
        // lay them out in lines; pages of two lines
        struct Chip {
            int k, line, x, w;
        };
        std::vector<Chip> chips;
        int lineNo = 0, lx = 0;
        for (int k = 0; k < t.relCount; ++k) {
            const int w = std::min(cw, textWidth(FONT_XS, kRuleTopics[related(t, k)].title) + 16);
            if (lx > 0 && lx + w > cw) {
                ++lineNo;
                lx = 0;
            }
            chips.push_back(Chip{k, lineNo, lx, w});
            lx += w + 5;
        }
        const int page = chips[size_t(std::max(0, std::min(t.relCount - 1, link_)))].line / 2;
        const int pages = chips.back().line / 2 + 1;
        for (const Chip& ch : chips) {
            if (ch.line / 2 != page) continue;
            const Rect r{cx0 + ch.x, ry + 2 + (ch.line % 2) * 24, ch.w, 20};
            const bool on = active && ch.k == link_;
            c.fillRoundRect(r.x, r.y, r.w, r.h, 9, on ? theme::panelHi : rgb(13, 18, 32), 255);
            c.frameRoundRect(r.x, r.y, r.w, r.h, 9, on ? theme::gold : theme::border, 1);
            drawTextAligned(c, FONT_XS, r.x, r.y + 3, r.w, Align::Center, fitText(FONT_XS, kRuleTopics[related(t, ch.k)].title, r.w - 8),
                            on ? theme::gold : theme::dim);
            const int k = ch.k;
            hits::addAction(r, [this, k]() { clickLink_ = k; });
        }
        if (pages > 1) {
            char buf[24];
            std::snprintf(buf, sizeof buf, "%d/%d", page + 1, pages);
            drawText(c, FONT_XS, x, ry + 26, buf, theme::faint);
        }
    }

// (the PC interface, board Rules codex) the books, the sections and the topics at the left; the chosen topic's page beside them - read
// as you move through the list, A goes into it (its related topics, the longer pages)
void Reader::drawPc(Canvas& c, uint32_t now) {
    menupage::Page pg(c, "Rules Codex", "Close");
    const Rect r = pg.panel(824);
    const bool wide = r.w >= 700, reading = view_ == kTopic;
    const int lw = wide ? 238 : 196;
    if (reading) hits::addBlock(r);  // (0.91.77: a click on the page's words is no A - it opened the first related topic)
    // ---- the search, and the sections
    rulescodex::draw(c, float(r.x + 15), float(r.y + 12), now, false, 255, true);
    const Rect q{r.x + 34, r.y, lw - 34, 24};
    c.fillRect(q.x, q.y, q.w, q.h, rgb(5, 10, 18), 235);
    c.frameRect(q.x, q.y, q.w, q.h, section() == -2 ? holo::tint() : theme::border, 1);
    drawText(c, FONT_SM, q.x + 9, q.y + (q.h - FONT_SM.lineHeight) / 2, fitText(FONT_SM, query_.empty() ? "Search the rules" : query_, q.w - 40), query_.empty() ? theme::dim : theme::text);
    if (!reading) holo::key(c, q.x + q.w - holo::keyWidth("Y") - 6, q.y + 5, "Y");
    if (!keys_.open) {
        hits::addAction(q, [this]() { clickSearch_ = true; });
        // (0.91.77, owner: "I have to click V in order to switch between scrolls") the wheel turns the part under the pointer
        hits::addWheel(Rect{r.x - 8, r.y, lw + 14, r.h}, [this](int dir) { scrollList(dir * 3); });
        hits::addWheel(Rect{r.x + lw + 6, r.y, r.w - lw + 2, r.h}, [this](int dir) { scrollText(dir * 3); });
    }
    const std::vector<int> secs = sections();
    int x = r.x, y = r.y + 31;
    for (int k = 0; k < int(secs.size()); ++k) {
        const std::string nm = secs[size_t(k)] == -1 ? "A\xE2\x80\x93Z" : secs[size_t(k)] == -2 ? "Found" : kGroupTabs[secs[size_t(k)]];
        const int w = capsWidth(FONT_CAP, nm, 0.8f) + 14;
        if (x + w > r.x + lw) x = r.x, y += 22;
        const Rect b{x, y, w, 19};
        const bool on = k == tab_;
        holo::button(c, b, "", "", on ? holo::Btn_::On : holo::Btn_::Plain);
        drawCaps(c, FONT_CAP, b.x + 7, b.y + (b.h - FONT_CAP.lineHeight) / 2, nm, on ? theme::text : secs[size_t(k)] == -2 ? holo::tintText() : theme::dim, 0.8f);
        hits::addAction(b, [this, k]() { clickTab_ = k; });
        x += w + 4;
    }
    y += 25;
    // ---- the topics
    const std::vector<int> l = list();
    {
        const int s = section();
        holo::label(c, r.x, y, s == -2 ? std::to_string(found_.size()) + (found_.size() == 1 ? " topic" : " topics") + " found" : s == -1 ? "Every topic" : kGroupNames[s], true);
    }
    y += 15;
    const int rowH = 19;
    listShown_ = std::max(3, (r.y + r.h - y) / rowH);
    int cur = sel_;
    if (reading) {
        const int at = int(std::find(l.begin(), l.end(), topic_) - l.begin());
        cur = at < int(l.size()) ? at : -1;
        if (!listFree_) {
            if (cur >= 0 && cur < scroll_) scroll_ = cur;
            if (cur >= scroll_ + listShown_) scroll_ = cur - listShown_ + 1;
        }
    }
    scroll_ = std::max(0, std::min(scroll_, std::max(0, int(l.size()) - listShown_)));
    for (int k = scroll_; k < int(l.size()) && k < scroll_ + listShown_; ++k) {
        const RuleTopic& t = kRuleTopics[l[size_t(k)]];
        const Rect b{r.x, y + (k - scroll_) * rowH, lw - 8, rowH - 1};
        const bool on = k == cur;
        if (on) holo::row(c, b, !reading);
        const bool numbered = std::isdigit(static_cast<unsigned char>(t.id[0])) && std::strcmp(t.id, "0") != 0;
        drawTextAligned(c, FONT_XS, b.x, b.y + (b.h - FONT_XS.lineHeight) / 2, 24, Align::Right, numbered ? t.id : "\xE2\x80\xA2", holo::tintText());
        drawText(c, FONT_SM, b.x + 31, b.y + (b.h - FONT_SM.lineHeight) / 2, fitText(FONT_SM, t.title, b.w - 36), on ? theme::text : rgb(200, 212, 226));
        if (!reading) hits::add(b, [this, k]() { sel_ = k; });
        else hits::addAction(b, [this, k]() { clickTopic_ = k; });
    }
    if (l.empty()) menupage::words(c, FONT_SM, r.x, y + 6, lw - 10, query_.empty() ? "Nothing here." : "Nothing in the rules mentions \"" + query_ + "\".", theme::dim);
    if (int(l.size()) > listShown_)
        drawScrollBar(c, Rect{r.x + lw - 5, y, 4, listShown_ * rowH}, scroll_, listShown_, int(l.size()), [this](int dir) { scrollList(dir * std::max(1, listShown_ - 1)); });
    // ---- the books
    const int px = r.x + lw + 16, pw = r.x + r.w - px;
    c.vline(px - 9, r.y, r.y + r.h, theme::border, 160);
    {
        static const char* const kPill[kBooks] = {"Living Rules 2.0", "Thunder\xE2\x80\x99s Edge", "Twilight\xE2\x80\x99s Fall", "Discordant Stars"};
        int total = 0;
        for (const char* s : kPill) total += textWidth(FONT_XS, s) + 14 + 5;
        const int extra = std::max(0, std::min(14, (pw - total) / kBooks));
        int bx = px;
        for (int b = 0; b < kBooks; ++b) {
            const int w = std::min(textWidth(FONT_XS, kPill[b]) + 14 + extra, (pw - 15) / (total > pw ? kBooks : 1));
            const Rect rr{bx, r.y, w, 22};
            const bool on = b == book_;
            holo::button(c, rr, "", "", on ? holo::Btn_::On : holo::Btn_::Plain);
            drawTextAligned(c, FONT_XS, rr.x, rr.y + (rr.h - FONT_XS.lineHeight) / 2, rr.w, Align::Center, fitText(FONT_XS, kPill[b], rr.w - 4), on ? theme::text : theme::dim);
            hits::addAction(rr, [this, b]() { clickBook_ = b; });
            bx += w + 5;
        }
    }
    // ---- the page
    const int want = reading ? topic_ : l.empty() ? -1 : l[size_t(std::max(0, std::min(int(l.size()) - 1, sel_)))];
    if (want >= 0) {
        textW_ = pw - 12;
        if (rowsTopic_ != want || rowsW_ != textW_) {
            const int keep = rowsTopic_ == want ? textScroll_ : 0;
            topic_ = want;
            buildRows();
            textScroll_ = std::min(keep, std::max(0, int(rows_.size()) - 1));
        }
        const RuleTopic& t = kRuleTopics[want];
        const bool numbered = std::isdigit(static_cast<unsigned char>(t.id[0])) && std::strcmp(t.id, "0") != 0;
        holo::label(c, px, r.y + 31, std::string(kBookShort[bookOf(t.group)]) + " \xC2\xB7 " + kGroupNames[t.group], true);
        int tx = px;
        if (numbered) tx += drawText(c, FONT_LG, tx, r.y + 44, t.id, holo::tintText()) + 10;
        drawText(c, FONT_LG, tx, r.y + 44, fitText(FONT_LG, t.title, r.x + r.w - tx), theme::text);
        const int relH = t.relCount > 0 ? 52 : 0, bottom = r.y + r.h - relH;
        drawPage(c, px, pw - 12, r.y + 74, bottom, r.x + r.w - 4);
        if (relH) {
            holo::rule(c, px, r.x + r.w, bottom + 2);
            drawRelated(c, t, px, r.x + r.w, bottom + 4, reading);
        }
    }
    if (keys_.open) return;
    if (reading) {
        std::vector<std::pair<std::string, std::string>> h = {{"\xE2\x86\x91\xE2\x86\x93", "Scroll"}};
        if (kRuleTopics[topic_].relCount > 0) h.push_back({"\xE2\x86\x90\xE2\x86\x92", "Related"}), h.push_back({"A", "Open it"});
        h.push_back({"L1/R1", "Previous / next"});
        h.push_back({"Y", "All topics"});
        h.push_back({"B", history_.empty() && direct_ ? "Close" : "Back"});
        pg.hints(h);
    } else
        pg.hints({{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"\xE2\x86\x90\xE2\x86\x92", "Section"}, {"L1/R1", "Book"}, {"A", "Read"}, {"Y", "Search"}, {"B", "Close"}});
}

void Reader::drawTopic(Canvas& c, uint32_t now) {
    (void)now;
    const Rect P = kPanel;
    const RuleTopic& t = kRuleTopics[topic_];
    drawPanel(c, P, theme::panel, theme::cyan, 12, 248);
    hits::addBlock(P);
    // the heading: its number and title, its section
    int x = P.x + 18;
    const bool numbered = std::isdigit(static_cast<unsigned char>(t.id[0])) && std::strcmp(t.id, "0") != 0;
    if (numbered) x += drawText(c, FONT_LG, x, P.y + 10, t.id, theme::cyan) + 12;
    drawText(c, FONT_LG, x, P.y + 10, fitText(FONT_LG, t.title, P.x + P.w - 150 - x), theme::gold);
    drawTextAligned(c, FONT_XS, P.x, P.y + 16, P.w - 16, Align::Right, kGroupNames[t.group], theme::dim);
    c.fillRect(P.x + 14, P.y + 40, P.w - 28, 1, theme::border);
    // the related topics, at the foot
    const int relH = t.relCount > 0 ? 54 : 0;
    const int top = P.y + 48, bottom = P.y + P.h - 10 - relH;
    drawPage(c, P.x + kTextX, kTextW, top, bottom, P.x + P.w - 14);
    if (t.relCount > 0) {
        c.fillRect(P.x + 14, bottom + 2, P.w - 28, 1, theme::border);
        drawRelated(c, t, P.x + 18, P.x + P.w - 18, bottom + 4, true);
    }
    std::vector<std::pair<std::string, std::string>> hints;
    hints.push_back({"\xE2\x86\x91\xE2\x86\x93", "Scroll"});
    if (t.relCount > 0) {
        hints.push_back({"\xE2\x86\x90\xE2\x86\x92", "Related"});
        hints.push_back({"A", "Open"});
    }
    hints.push_back({"L1", "Previous"});
    hints.push_back({"R1", "Next"});
    hints.push_back({"Y", "All topics"});
    hints.push_back({"B", history_.empty() && direct_ ? "Close" : "Back"});
    drawHintBar(c, hints);
}

// ---------------------------------------------------------------- the title screen's
namespace {
class RulesRefScene : public Scene {
public:
    explicit RulesRefScene(int t) : reader_(t) {}
    void update(App& app, const Input& in, uint32_t now) override {
        if (!reader_.update(app, in, now)) app.pop();
    }
    void draw(App&, Canvas& c, uint32_t now) override {
        if (holo::on()) titleScreenBackdrop(c, now);
        else drawSpaceBackground(c, false);
        reader_.draw(c, now);
    }
    bool animating() const override { return true; }

private:
    Reader reader_;
};
}  // namespace

std::unique_ptr<Scene> makeRulesScene(int t) { return std::unique_ptr<Scene>(new RulesRefScene(t)); }

}  // namespace rulesref
