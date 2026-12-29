// Fallen Imperium - the on-screen keyboard (0.91.19, scene_online.cpp; its own header in 0.91.35 for the game screen's chat).
// The D-pad (or the mouse) picks a key, A presses it. (0.91.35) While one is open the platform hands over typed text: a real
// keyboard (or the Steam Deck's own) types straight in, Enter is Done, Backspace deletes, Esc puts it back.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "core/input.h"
#include "gfx/canvas.h"
#include "gfx/font.h"
#include "ui/hits.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace kbd {

inline std::string codeShown(const std::string& digits) {
    std::string main = digits.substr(0, std::min<size_t>(17, digits.size())), out;
    for (size_t i = 0; i < main.size(); ++i) {
        if (i && i % 4 == 0) out += ' ';
        out += main[i];
    }
    if (digits.size() > 17) out += "-" + digits.substr(17);
    return out;
}


// ---------------------------------------------------------------- the on-screen keyboard (a name, or a code's digits)
// The D-pad (or the mouse) picks a key, A presses it; the keyboard's own number keys type digits too.
struct Keyboard {
    enum Kind { Name, Code, Chat };  // (0.91.35: Chat - a message, with more punctuation)
    Kind kind = Name;
    bool open = false;
    std::string text, before;
    int row = 0, col = 0;
    bool shift = false;  // the next letter the other case
    size_t most = 0;     // (0.92) how long it may be (0: the kind's own)
    bool fresh = false;  // (0.92) the text is a suggestion: the first letter typed takes its place, Delete clears it
    static constexpr int kShift = -1, kSpace = -2, kDel = -3, kDone = -4;  // (the keys that aren't a character)

    bool words() const { return kind != Code; }  // (a name or a message: letters, Shift, Space)
    int cols() const { return words() ? 10 : 3; }
    int rows() const { return kind == Chat ? 6 : kind == Name ? 5 : 4; }
    size_t maxLen() const { return most ? most : kind == Chat ? 120 : kind == Name ? 16 : 22; }
    int charRows() const { return kind == Chat ? 5 : 4; }
    // the key in that cell: a character, or a Special
    int key(int r, int c) const {
        static const char* kGrid[5] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ-'.!", "1234567890", "?,:;()&@#+"};
        if (words()) {
            if (r < charRows()) return kGrid[r][c];
            return c < 2 ? kShift : c < 5 ? kSpace : c < 7 ? kDel : kDone;
        }
        if (r < 3) return '1' + r * 3 + c;
        return c == 0 ? kDel : c == 1 ? '0' : kDone;
    }
    // a key's cells in its row: [first, end)
    void span(int r, int c, int& first, int& end) const {
        first = c;
        end = c + 1;
        if (!words() || r != charRows()) return;
        static const int kStarts[5] = {0, 2, 5, 7, 10};
        for (int k = 0; k < 4; ++k)
            if (c >= kStarts[k] && c < kStarts[k + 1]) first = kStarts[k], end = kStarts[k + 1];
    }
    void begin(Kind k, const std::string& t) {
        kind = k;
        most = 0;
        fresh = false;
        open = true;
        text = before = t;
        row = kind == Name ? 0 : 0;
        col = 0;
        shift = false;
    }
    // (the on-screen keys) a name's words start with a capital; a message's sentences
    bool capitalNext() const {
        if (fresh) return true;
        if (kind == Chat) {
            size_t i = text.size();
            while (i > 0 && text[i - 1] == ' ') --i;
            return i == 0 || text[i - 1] == '.' || text[i - 1] == '!' || text[i - 1] == '?';
        }
        return text.empty() || text.back() == ' ' || text.back() == '-';
    }
    // (0.91.35) a character typed on a real keyboard, as it was typed: a name's letters and its few marks, a code's digits, any
    // character of a message
    void typeRaw(char ch) {
        const unsigned char u = static_cast<unsigned char>(ch);
        if (u < 32 || u > 126 || (text.size() >= maxLen() && !fresh)) return;
        if (kind == Code && !std::isdigit(u)) return;
        if (kind == Name && !std::isalnum(u) && !std::strchr(" -'.!", ch)) return;
        if (ch == ' ' && (text.empty() || text.back() == ' ')) return;
        if (fresh) text.clear(), fresh = false;
        text += ch;
        shift = false;
    }
    void type(int k) {
        if (fresh && (k > 0 || k == kDel)) {
            text.clear();
            fresh = false;
            if (k == kDel) return;
        }
        if (k > 0) {
            if (text.size() >= maxLen()) return;
            char ch = char(k);
            if (words() && std::isalpha(static_cast<unsigned char>(ch))) {
                const bool upper = capitalNext() != shift;
                ch = char(upper ? std::toupper(static_cast<unsigned char>(ch)) : std::tolower(static_cast<unsigned char>(ch)));
                shift = false;
            }
            text += ch;
        } else if (k == kShift) shift = !shift;
        else if (k == kSpace) {
            if (!text.empty() && text.back() != ' ' && text.size() < maxLen()) text += ' ';
        } else if (k == kDel) {
            if (!text.empty()) text.pop_back();
        }
    }
    // 1: done, -1: put back as it was, 0: still open
    int update(const Input& in) {
        for (char ch : in.typed()) typeRaw(ch);  // (the number keys; 0.91.35: a real keyboard's typing)
        int first = 0, end = 0;
        if (in.pressed(Btn::Left)) {
            span(row, col, first, end);
            col = (first - 1 + cols()) % cols();
            span(row, col, first, end);
            col = first;
        }
        if (in.pressed(Btn::Right)) {
            span(row, col, first, end);
            col = end % cols();
        }
        if (in.pressed(Btn::Up)) row = (row + rows() - 1) % rows();
        if (in.pressed(Btn::Down)) row = (row + 1) % rows();
        if (in.pressed(Btn::Start)) return close(1);
        if (in.pressed(Btn::Menu)) return close(-1);
        if (in.pressed(Btn::X) && words()) shift = !shift;
        if (in.pressed(Btn::Y) && words()) type(kSpace);
        if (in.pressed(Btn::B)) {
            if (text.empty()) return close(-1);
            if (fresh) text.clear(), fresh = false;
            else text.pop_back();
        }
        if (in.pressed(Btn::A)) {
            const int k = key(row, col);
            if (k == kDone) return close(1);
            type(k);
        }
        return 0;
    }
    int close(int how) {
        open = false;
        if (how < 0) text = before;
        while (!text.empty() && text.back() == ' ') text.pop_back();
        return how;
    }
    void draw(Canvas& c, uint32_t now, const std::string& title, const std::string& help) {
        c.fillRect(0, 0, c.width(), 480, rgb(0, 0, 0), 150);
        hits::addBackdrop(Rect{0, 0, c.width(), 480}, [] {});
        const int cw = words() ? 38 : 64, ch = kind == Chat ? 30 : kind == Name ? 32 : 40;
        const int gridW = cols() * cw, w = std::max(gridW + 40, 420), h = 120 + rows() * ch + 20;
        const Rect r{(640 - w) / 2, (480 - h) / 2 - 10, w, h};
        drawPanel(c, r, theme::panel, theme::gold, 12, 252);
        drawTextAligned(c, FONT_MDB, r.x, r.y + 10, r.w, Align::Center, title, theme::gold);
        drawTextAligned(c, FONT_XS, r.x + 10, r.y + 32, r.w - 20, Align::Center, help, theme::faint);
        // the text so far, with a blinking cursor
        const Rect f{r.x + 20, r.y + 52, r.w - 40, 34};
        c.fillRoundRect(f.x, f.y, f.w, f.h, 6, rgb(8, 10, 18));
        c.frameRoundRect(f.x, f.y, f.w, f.h, 6, theme::border, 1);
        const std::string shown = kind == Code ? codeShown(text) : text;
        const FontData& tf = kind == Chat ? FONT_SM : FONT_LG;  // (a message: smaller, and its end shown when it's long)
        std::string vis = shown;
        while (vis.size() > 1 && textWidth(tf, vis) > f.w - 16) vis.erase(0, 1);
        const int tw = textWidth(tf, vis);
        const int tx = kind == Chat ? f.x + 8 : f.x + (f.w - tw) / 2;
        if (fresh && tw > 0) c.fillRect(tx - 3, f.y + 5, tw + 6, 24, theme::gold, 70);  // (marked, as a text about to be replaced)
        drawText(c, tf, tx, f.y + (kind == Chat ? 10 : 6), vis, theme::text);
        if ((now / 500) % 2 == 0) c.fillRect(tx + tw + 2, f.y + 7, 2, 22, theme::gold);
        if (words() && shift) drawText(c, FONT_XS, f.x + 6, f.y + 2, "Shift", theme::gold);
        if (kind == Chat) drawTextAligned(c, FONT_XS, f.x, f.y + f.h - 12, f.w - 6, Align::Right,
                                          std::to_string(text.size()) + "/" + std::to_string(maxLen()), theme::faint);
        // the keys
        const int gx = r.x + (r.w - gridW) / 2, gy = f.y + f.h + 14;
        for (int rr = 0; rr < rows(); ++rr)
            for (int cc = 0; cc < cols();) {
                int first = 0, end = 0;
                span(rr, cc, first, end);
                const Rect k{gx + first * cw + 2, gy + rr * ch + 2, (end - first) * cw - 4, ch - 4};
                const bool sel = rr == row && col >= first && col < end;
                hits::add(k, [this, rr, first] {
                    row = rr;
                    col = first;
                });
                c.fillRoundRect(k.x, k.y, k.w, k.h, 6, sel ? theme::panelHi : rgb(22, 26, 38));
                c.frameRoundRect(k.x, k.y, k.w, k.h, 6, sel ? theme::gold : theme::border, sel ? 2 : 1);
                const int kk = key(rr, cc);
                std::string label;
                if (kk > 0) {
                    label = std::string(1, char(kk));
                    if (words() && std::isalpha(kk)) {
                        const bool upper = capitalNext() != shift;
                        if (!upper) label[0] = char(std::tolower(kk));
                    }
                } else
                    label = kk == kShift ? "Shift" : kk == kSpace ? "Space" : kk == kDel ? "Delete" : kind == Chat ? "Send" : "Done";
                const FontData& font = kk > 0 ? FONT_MDB : FONT_SMB;
                drawTextAligned(c, font, k.x, k.y + (k.h - font.lineHeight) / 2, k.w, Align::Center, label,
                                kk == kDone ? theme::green : sel ? theme::text : theme::dim);
                cc = end;
            }
        if (kind == Chat) drawHintBar(c, {{"A", "Type"}, {"B", "Delete"}, {"X", "Shift"}, {"Y", "Space"}, {"START", "Send"}, {"MENU", "Cancel"}});
        else if (kind == Name) drawHintBar(c, {{"A", "Type"}, {"B", "Delete"}, {"X", "Shift"}, {"Y", "Space"}, {"START", "Done"}});
        else drawHintBar(c, {{"A", "Type"}, {"B", "Delete"}, {"START", "Done"}, {"MENU", "Cancel"}});
    }
};


}  // namespace kbd
