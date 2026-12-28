#include "gfx/hdfont.h"

#include <cstdlib>
#include <map>

#include "gfx/canvas.h"
#include "gfx/font.h"
#include "gfx/look.h"

#if defined(__arm__)  // the Miyoo: never scaled
namespace look {
bool pc() { return false; }
Classic::Classic() {}
Classic::~Classic() {}
}  // namespace look
namespace hdfont {
bool available() { return false; }
bool uiFace(const FontData&) { return false; }
float uiAdvance(const FontData&, uint32_t) { return 0.f; }
const Glyph* glyph(const FontData&, uint32_t, float) { return nullptr; }
}  // namespace hdfont
#else

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#include "stb/stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include "gfx/hdfont_data.inc"
#include "gfx/uifont_data.inc"

namespace look {
namespace {
thread_local int t_classic = 0;
}
bool pc() {
    static const bool off = std::getenv("TI4_OLDUI") != nullptr;  // (test only: the look before the revamp)
    return !off && t_classic == 0 && Canvas::screenScale() > 1.001f && hdfont::available();
}
Classic::Classic() { ++t_classic; }
Classic::~Classic() { --t_classic; }
}  // namespace look

namespace hdfont {
namespace {

struct Face {
    stbtt_fontinfo info;
    bool ok = false;
};

Face* faces() {
    static Face f[9];
    static bool init = false;
    if (!init) {
        init = true;
        const unsigned char* data[9] = {kTtfRegular, kTtfBold, kTtfCondensed, kTtfCondensedBold, kTtfLazaxian, kTtfUiText, kTtfUiBold, kTtfUiTitle, kTtfUiLabel};
        for (int i = 0; i < 9; ++i) f[i].ok = stbtt_InitFont(&f[i].info, data[i], stbtt_GetFontOffsetForIndex(data[i], 0)) != 0;
    }
    return f;
}

// the bitmap fonts' TrueType sources (tools/gen_font.py)
int faceOf(const FontData& f) {
    if (&f == &FONT_LAZ || &f == &FONT_LAZXL) return 4;  // the Lazaxian alphabet (0.57.0; XL 0.59.70)
    if (&f == &FONT_XS || &f == &FONT_SM) return 2;  // condensed
    if (&f == &FONT_SMB) return 3;                   // condensed bold
    if (&f == &FONT_MD) return 0;                    // regular
    if (&f == &FONT_CAP || &f == &FONT_CAPB) return 3;
    return 1;                                        // bold: MDB, LG, XL
}
// the interface's letters: 5 Barlow Semi Condensed, 6 its bold, 7 Oxanium bold, 8 Oxanium; k = their size against the font's
// (Barlow's small letters are lower than DejaVu's: a little larger reads the same)
int uiFaceOf(const FontData& f, float& k) {
    k = 1.f;
    if (&f == &FONT_XS || &f == &FONT_SM) return k = 1.1f, 5;
    if (&f == &FONT_SMB) return k = 1.09f, 6;
    if (&f == &FONT_MD) return k = 1.08f, 5;
    if (&f == &FONT_CAP) return k = 0.95f, 8;
    if (&f == &FONT_CAPB) return k = 0.98f, 7;
    return 7;  // MDB, LG, XL
}

}  // namespace

bool uiFace(const FontData& f) { return look::pc() && &f != &FONT_LAZ && &f != &FONT_LAZXL; }

float uiAdvance(const FontData& f, uint32_t cp) {
    float k;
    const int fi = uiFaceOf(f, k);
    // the ASCII letters once per font, the others looked up (thread-local: the cut scenes are laid out on another thread)
    struct Row {
        const FontData* f = nullptr;
        float a[128];
    };
    static thread_local Row rows[12];
    auto measure = [&](uint32_t ch) {
        Face* fs = faces();
        int face = fi;
        float size = float(f.size) * k;
        if (!fs[face].ok || !stbtt_FindGlyphIndex(&fs[face].info, int(ch))) face = faceOf(f), size = float(f.size);
        if (!fs[face].ok) return size * 0.5f;
        if (!stbtt_FindGlyphIndex(&fs[face].info, int(ch))) ch = '?';
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&fs[face].info, int(ch), &adv, &lsb);
        return float(adv) * stbtt_ScaleForMappingEmToPixels(&fs[face].info, size);
    };
    if (cp >= 128) return measure(cp);
    for (Row& r : rows) {
        if (r.f == &f) return r.a[cp];
        if (!r.f) {
            for (uint32_t i = 0; i < 128; ++i) r.a[i] = i < 32 ? 0.f : measure(i);
            r.f = &f;
            return r.a[cp];
        }
    }
    return measure(cp);
}

bool available() {
    static const bool off = std::getenv("TI4_NO_HDFONT") != nullptr;  // (test only: draw as the Miyoo does - the bitmap letters)
    return !off && faces()[0].ok;
}

const Glyph* glyph(const FontData& f, uint32_t cp, float scale) {
    // (0.91.4) two generations: when the cache fills up the glyphs move to the older one and stay valid until the cache
    // fills up again - a line being drawn (or a frame recorded for the graphics card) never points at a glyph let go
    static std::map<uint64_t, Glyph> cache, older;
    static int gen = -1;
    if (gen != Canvas::scaleGeneration()) {  // (the scale changed: the glyphs at the old sizes aren't needed; nothing is drawn now)
        cache.clear();
        older.clear();
        gen = Canvas::scaleGeneration();
    }
    float k0 = 1.f;
    int fi = faceOf(f);
    if (uiFace(f)) {  // (what the interface's letters lack - arrows, Greek, the star - comes from DejaVu, its own size)
        const int ui = uiFaceOf(f, k0);
        if (faces()[ui].ok && stbtt_FindGlyphIndex(&faces()[ui].info, int(cp))) fi = ui;
        else k0 = 1.f;
    }
    const uint64_t key = (uint64_t(fi) << 56) | (uint64_t(f.size & 255) << 48) | (uint64_t(uint32_t(scale * 1000.f)) << 24) | (cp & 0xFFFFFF);
    auto it = cache.find(key);
    if (it != cache.end()) return &it->second;
    it = older.find(key);
    if (it != older.end()) return &it->second;
    Face& face = faces()[fi];
    if (!face.ok) return nullptr;
    if (cache.size() > 4000) {
        older.swap(cache);
        cache.clear();
    }
    Glyph& g = cache[key];
    g.id = key;
    const float px = float(f.size) * k0 * scale;
    const float k = stbtt_ScaleForMappingEmToPixels(&face.info, px);
    int adv = 0, lsb = 0;
    if (!stbtt_FindGlyphIndex(&face.info, int(cp))) cp = '?';
    stbtt_GetCodepointHMetrics(&face.info, int(cp), &adv, &lsb);
    g.adv = float(adv) * k;
    int w = 0, h = 0, xo = 0, yo = 0;
    unsigned char* bm = stbtt_GetCodepointBitmap(&face.info, k, k, int(cp), &w, &h, &xo, &yo);
    if (bm) {
        g.w = w;
        g.h = h;
        g.xo = xo;
        g.yo = yo;
        g.bits.assign(bm, bm + size_t(w) * size_t(h));
        stbtt_FreeBitmap(bm, nullptr);
    }
    return &g;
}

}  // namespace hdfont
#endif
