// Small RGBA images (the game's icons). Pixels are premultiplied
// 0xAARRGGBB, so drawing one is a single multiply-add per channel.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct Image;
namespace dl {
extern int g_keeping;                  // (0.91.4) draw lists that may still read pictures (gfx/drawlist.h)
void imageGoing(const Image& img);     // a picture's pixels are about to go: lists that drew it keep a copy
}  // namespace dl

struct Image {
    int w = 0, h = 0;
    bool mono = false;    // shape only (white); drawn in a chosen colour
    bool shaded = false;  // a grey picture painted in a chosen colour (unit art)
    std::vector<uint32_t> px;
    bool empty() const { return w <= 0 || h <= 0; }

    // (0.91.4) a frame recorded for the graphics card points at pictures' pixels until the card has them: a picture let go
    // (or given other pixels) before that leaves a copy in the list first. Moving a picture keeps its pixels where they are.
    Image() = default;
    Image(const Image&) = default;
    Image(Image&&) noexcept = default;
    Image& operator=(const Image& o) {
        if (this != &o) {
            going();
            w = o.w, h = o.h, mono = o.mono, shaded = o.shaded;
            px = o.px;
        }
        return *this;
    }
    Image& operator=(Image&& o) noexcept {
        if (this != &o) {
            going();
            w = o.w, h = o.h, mono = o.mono, shaded = o.shaded;
            px = std::move(o.px);
        }
        return *this;
    }
    ~Image() { going(); }

private:
    void going() const {
        if (dl::g_keeping > 0 && !px.empty()) dl::imageGoing(*this);
    }
};

// Area-averaged resize (every source pixel contributes by the share of it
// that a destination pixel covers). Good for shrinking icons; also enlarges.
Image resizeImage(const Image& src, int w, int h);

// Reads an icon pack written by tools/gen_icons.py. Returns false (and leaves
// `out` empty) when the file is missing or damaged.
struct NamedImage {
    std::string name;
    Image img;
};
bool loadIconPack(const std::string& path, std::vector<NamedImage>& out);
