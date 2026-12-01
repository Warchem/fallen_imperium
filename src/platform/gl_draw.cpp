// (0.91.4) The recorded map drawn by the graphics card - see gl_draw.h.
#include "platform/gl_draw.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "gfx/drawlist.h"

#ifdef _WIN32
#define GLD_API __stdcall
#else
#define GLD_API
#endif

namespace glp {
namespace {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLbitfield = unsigned int;
using GLfloat = float;
using GLchar = char;
using GLubyte = unsigned char;
using GLboolean = unsigned char;
using GLsizeiptr = std::ptrdiff_t;
using GLintptr = std::ptrdiff_t;

constexpr GLenum kTexture2D = 0x0DE1, kTexMinFilter = 0x2801, kTexMagFilter = 0x2800, kLinear = 0x2601;
constexpr GLenum kWrapS = 0x2802, kWrapT = 0x2803, kClampToEdge = 0x812F, kRGBA8 = 0x8058, kBGRA = 0x80E1;
constexpr GLenum kUInt8888Rev = 0x8367, kTriangles = 0x0004, kUnsignedInt = 0x1405, kFloat = 0x1406;
constexpr GLenum kVertexShader = 0x8B31, kFragmentShader = 0x8B30, kCompileStatus = 0x8B81, kLinkStatus = 0x8B82;
constexpr GLenum kInfoLogLength = 0x8B84, kUnpackAlignment = 0x0CF5, kUnpackRowLength = 0x0CF2, kTexture0 = 0x84C0;
constexpr GLenum kNoError = 0, kBlend = 0x0BE2, kOne = 1, kOneMinusSrcAlpha = 0x0303, kArrayBuffer = 0x8892;
constexpr GLenum kDstColor = 0x0306;  // (0.91.8: the lights' first pass)
constexpr GLenum kElementArrayBuffer = 0x8893, kStreamDraw = 0x88E0, kStaticDraw = 0x88E4, kMaxTextureSize = 0x0D33;
constexpr GLenum kScissorTest = 0x0C11;
// (0.91.5) layers
constexpr GLenum kFramebuffer = 0x8D40, kColorAttachment0 = 0x8CE0, kFramebufferComplete = 0x8CD5, kDrawFramebufferBinding = 0x8CA6;
constexpr GLenum kColorBufferBit = 0x4000, kNearest = 0x2600, kTriangleFan = 0x0006;

struct Gl {
    GLenum(GLD_API* GetError)();
    void(GLD_API* GetIntegerv)(GLenum, GLint*);
    void(GLD_API* Enable)(GLenum);
    void(GLD_API* Disable)(GLenum);
    void(GLD_API* BlendFunc)(GLenum, GLenum);
    void(GLD_API* Viewport)(GLint, GLint, GLsizei, GLsizei);
    void(GLD_API* Scissor)(GLint, GLint, GLsizei, GLsizei);
    void(GLD_API* GenTextures)(GLsizei, GLuint*);
    void(GLD_API* DeleteTextures)(GLsizei, const GLuint*);
    void(GLD_API* BindTexture)(GLenum, GLuint);
    void(GLD_API* TexParameteri)(GLenum, GLenum, GLint);
    void(GLD_API* TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
    void(GLD_API* TexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*);
    void(GLD_API* PixelStorei)(GLenum, GLint);
    void(GLD_API* ActiveTexture)(GLenum);
    void(GLD_API* DrawElements)(GLenum, GLsizei, GLenum, const void*);
    GLuint(GLD_API* CreateShader)(GLenum);
    void(GLD_API* ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
    void(GLD_API* CompileShader)(GLuint);
    void(GLD_API* GetShaderiv)(GLuint, GLenum, GLint*);
    void(GLD_API* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
    void(GLD_API* DeleteShader)(GLuint);
    GLuint(GLD_API* CreateProgram)();
    void(GLD_API* AttachShader)(GLuint, GLuint);
    void(GLD_API* LinkProgram)(GLuint);
    void(GLD_API* GetProgramiv)(GLuint, GLenum, GLint*);
    void(GLD_API* GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
    void(GLD_API* UseProgram)(GLuint);
    void(GLD_API* DeleteProgram)(GLuint);
    GLint(GLD_API* GetUniformLocation)(GLuint, const GLchar*);
    void(GLD_API* Uniform1i)(GLint, GLint);
    void(GLD_API* Uniform1f)(GLint, GLfloat);
    void(GLD_API* Uniform2f)(GLint, GLfloat, GLfloat);
    void(GLD_API* GenVertexArrays)(GLsizei, GLuint*);
    void(GLD_API* BindVertexArray)(GLuint);
    void(GLD_API* DeleteVertexArrays)(GLsizei, const GLuint*);
    void(GLD_API* GenBuffers)(GLsizei, GLuint*);
    void(GLD_API* DeleteBuffers)(GLsizei, const GLuint*);
    void(GLD_API* BindBuffer)(GLenum, GLuint);
    void(GLD_API* BufferData)(GLenum, GLsizeiptr, const void*, GLenum);
    void(GLD_API* VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
    void(GLD_API* EnableVertexAttribArray)(GLuint);
    // (0.91.5) layers: pictures of their own on the card, and the effects' passes
    void(GLD_API* GenFramebuffers)(GLsizei, GLuint*);
    void(GLD_API* DeleteFramebuffers)(GLsizei, const GLuint*);
    void(GLD_API* BindFramebuffer)(GLenum, GLuint);
    void(GLD_API* FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
    GLenum(GLD_API* CheckFramebufferStatus)(GLenum);
    void(GLD_API* CopyTexSubImage2D)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei);
    void(GLD_API* ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
    void(GLD_API* Clear)(GLbitfield);
    void(GLD_API* DrawArrays)(GLenum, GLint, GLsizei);
    void(GLD_API* Uniform2i)(GLint, GLint, GLint);
    void(GLD_API* Uniform4i)(GLint, GLint, GLint, GLint, GLint);
};

// A vertex: where (the list's pixels) and, the same on all four corners, what the piece is.
struct Vtx {
    float x, y;
    float p0[4], p1[4], p2[4];
    float clip[4];
    float col[4], col2[4];
    float mode;
};
constexpr int kAttrs = 8;

// mode numbers (the fragment shader's)
enum Mode : int {
    kSolid = 0, kGradient = 1, kCircle = 2, kRing = 3, kLine = 4, kRound = 5, kRoundFrame = 6,
    kBlit = 7, kTint = 8, kShade = 9, kArt = 11, kMasked = 12, kIsland = 13, kScaled = 14, kStretch = 15, kLight = 16,
};

const char* kVertex = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aP0;
layout(location = 2) in vec4 aP1;
layout(location = 3) in vec4 aP2;
layout(location = 4) in vec4 aClip;
layout(location = 5) in vec4 aCol;
layout(location = 6) in vec4 aCol2;
layout(location = 7) in float aMode;
uniform vec2 uView;
uniform vec2 uOrigin;
uniform vec2 uScale;
uniform int uFlip;  // (0.91.5) 1: a layer's own picture - its rows from the top up (row r = the layer's r-th)
flat out vec4 p0;
flat out vec4 p1;
flat out vec4 p2;
flat out vec4 clipR;
flat out vec4 col;
flat out vec4 col2;
flat out int mode;
void main() {
    vec2 w = uOrigin + aPos * uScale;
    gl_Position = vec4(w.x / uView.x * 2.0 - 1.0, uFlip != 0 ? w.y / uView.y * 2.0 - 1.0 : 1.0 - w.y / uView.y * 2.0, 0.0, 1.0);
    p0 = aP0;
    p1 = aP1;
    p2 = aP2;
    clipR = aClip;
    col = aCol;
    col2 = aCol2;
    mode = int(aMode + 0.5);
}
)";

// p: the pixel's centre in the list's pixels. Shapes work out their coverage the way the canvas does (canvas.cpp).
const char* kFragment = R"(#version 330 core
uniform sampler2D tex0;
uniform sampler2D tex1;
uniform vec2 uView;
uniform vec2 uOrigin;
uniform vec2 uScale;
uniform int uExact;
uniform int uFlip;
flat in vec4 p0;
flat in vec4 p1;
flat in vec4 p2;
flat in vec4 clipR;
flat in vec4 col;
flat in vec4 col2;
flat in int mode;
out vec4 o;
float sat(float v) { return clamp(v, 0.0, 1.0); }
// a texel of the picture in slot s (x y w h in the texture) at picture coordinates uv (texels)
vec4 pick(sampler2D t, vec2 uv, vec4 s) {
    if (uExact != 0) return texelFetch(t, ivec2(s.xy) + clamp(ivec2(floor(uv)), ivec2(0), ivec2(s.zw) - 1), 0);
    vec2 q = clamp(uv, vec2(0.5), s.zw - 0.5) + s.xy;
    return texture(t, q / vec2(textureSize(t, 0)));
}
vec4 nearest(sampler2D t, vec2 uv, vec4 s) {
    return texelFetch(t, ivec2(s.xy) + clamp(ivec2(floor(uv)), ivec2(0), ivec2(s.zw) - 1), 0);
}
void main() {
    vec2 p = (vec2(gl_FragCoord.x, uFlip != 0 ? gl_FragCoord.y : uView.y - gl_FragCoord.y) - uOrigin) / uScale;
    if (p.x < clipR.x || p.y < clipR.y || p.x >= clipR.z || p.y >= clipR.w) discard;
    float a = col.a;
    vec3 c = col.rgb;
    float cov = 1.0;
    if (mode == 1) {  // vertical gradient: p0.x first row, p0.y rows
        float t = p0.y > 1.0 ? clamp(floor(p.y - p0.x) / (p0.y - 1.0), 0.0, 1.0) : 0.0;
        c = mix(col.rgb, col2.rgb, t);
    } else if (mode == 2) {  // circle: p0 = cx cy r
        cov = sat(p0.z + 0.5 - length(p - p0.xy));
    } else if (mode == 3) {  // ring: p0 = cx cy r thick
        float d = length(p - p0.xy);
        cov = min(sat(p0.z + 0.5 - d), sat(d - (p0.z - p0.w) + 0.5));
    } else if (mode == 4) {  // line: p0 = x0 y0 x1 y1, p1.x = half the thickness
        vec2 d = p0.zw - p0.xy, q = p - p0.xy;
        float l2 = dot(d, d);
        float t = l2 > 0.0 ? sat(dot(q, d) / l2) : 0.0;
        cov = sat(p1.x + 0.5 - length(q - t * d));
    } else if (mode == 5 || mode == 6) {  // rounded rectangle (6: its frame): p0 = x y w h, p1 = r thickness
        float r = p1.x;
        vec2 h = p0.zw * 0.5;
        vec2 q = abs(p - (p0.xy + h)) - (h - r);
        if (q.x > 0.0 && q.y > 0.0) {
            float d = length(q);
            cov = sat(r + 0.5 - d);
            if (mode == 6) cov = min(cov, sat(d - (r - p1.y) + 0.5));
        } else if (mode == 6) {
            vec2 e = h - abs(p - (p0.xy + h));
            cov = min(e.x, e.y) < p1.y ? 1.0 : 0.0;
        }
    } else if (mode >= 7 && mode <= 9) {  // a picture: p0 = where (x y), p1 = its slot, p2.x = mirrored
        vec2 uv = p - p0.xy;
        if (p2.x > 0.5) uv.x = p1.z - uv.x;
        vec4 t = pick(tex0, uv, p1);
        if (mode == 7) {
            o = t * a;
            return;
        }
        if (mode == 8) {
            cov = t.a;
        } else {  // shade: the grey picture's lightness through the colour's ramp (canvas pxBlitShade)
            if (t.a <= 0.0) discard;
            float l = min(255.0, floor(floor(t.g * 255.0 + 0.5) * 255.0 / floor(t.a * 255.0 + 0.5)));
            vec3 r;
            if (l < 217.0) r = col.rgb * ((50.0 + 205.0 * l / 217.0) / 255.0);
            else r = col.rgb + (1.0 - col.rgb) * ((l - 217.0) * 90.0 / 38.0 / 255.0);
            c = r;
            cov = t.a;
        }
    } else if (mode == 11) {  // Retrowave art: p0 = where (x y), p2.x = scale, p2.y = smooth; sharp edges between its pixels
        vec2 uv = (p - p0.xy) / p2.x;
        vec4 t;
        if (p2.y < 0.5 && p2.x >= 0.99) {  // (the 640x480 picture: whole art pixels)
            t = nearest(tex0, uv, p1);
        } else if (p2.x >= 1.0) {  // (sharp bilinear: each art pixel flat, blended only in the screen pixel across its edge)
            vec2 fl = floor(uv);
            vec2 cd = uv - fl - 0.5;
            vec2 range = vec2(0.5 - 0.5 / p2.x);
            vec2 f = (cd - clamp(cd, -range, range)) * p2.x + 0.5;
            vec2 q = clamp(fl + f, vec2(0.5), p1.zw - 0.5) + p1.xy;
            t = texture(tex0, q / vec2(textureSize(tex0, 0)));
        } else {  // (shrunk: the average of 2 x 2 art pixels in each screen pixel, as retro.cpp's scaledArt)
            vec2 r = p - p0.xy;
            vec2 a0 = (r - 0.25) / p2.x, a1 = (r + 0.25) / p2.x;
            t = (nearest(tex0, a0, p1) + nearest(tex0, vec2(a1.x, a0.y), p1) + nearest(tex0, vec2(a0.x, a1.y), p1) + nearest(tex0, a1, p1)) * 0.25;
        }
        if (t.a < 0.5) discard;
        o = vec4(t.rgb / t.a, 1.0) * a;
        return;
    } else if (mode == 12) {  // Voidfall's tile: p0 = where (x y w h), p1 = the part of the frame (x y w h), p2 = slots' corners
        vec2 uv = p1.xy + (p - p0.xy) * (p1.zw / p0.zw);
        vec2 sz = vec2(col2.xy);
        ivec2 tx = clamp(ivec2(floor(uv)), ivec2(0), ivec2(sz) - 1);
        float m = texelFetch(tex1, ivec2(p2.zw) + tx, 0).a;
        if (m <= 0.0) discard;
        vec3 f = texelFetch(tex0, ivec2(p2.xy) + tx, 0).rgb;
        o = vec4(f, 1.0) * (m * a);
        return;
    } else if (mode == 13) {  // a canvas's own pixels with their transparency (an island)
        vec4 t = nearest(tex0, p - p0.xy, p1);
        o = vec4(t.rgb, 1.0 - t.a) * a;
        return;
    } else if (mode == 14) {  // (0.91.5) a card's art: rows p2.x..p2.y enlarged to p0.zw, each art pixel flat, its edges blended
        vec2 kk = vec2(p0.z / p1.z, p0.w / max(1.0, p2.y - p2.x));
        vec2 u = (p - p0.xy) / kk - 0.5;
        vec2 fl = floor(u);
        vec2 f = clamp((u - fl - 0.5) * kk + 0.5, 0.0, 1.0);
        vec2 w = floor(f * 256.0 + 0.5) / 256.0;
        ivec2 n = ivec2(int(p1.z), int(p2.y - p2.x));
        ivec2 i0 = clamp(ivec2(fl), ivec2(0), n - 1), i1 = clamp(ivec2(fl) + 1, ivec2(0), n - 1);
        ivec2 b = ivec2(p1.xy) + ivec2(0, int(p2.x));
        vec3 c00 = texelFetch(tex0, b + i0, 0).rgb, c01 = texelFetch(tex0, b + ivec2(i1.x, i0.y), 0).rgb;
        vec3 c10 = texelFetch(tex0, b + ivec2(i0.x, i1.y), 0).rgb, c11 = texelFetch(tex0, b + i1, 0).rgb;
        vec3 r = mix(mix(c00, c01, w.x), mix(c10, c11, w.x), w.y);
        if (p2.z > 0.5) {  // dimmed (exhausted): towards its grey, darker
            ivec3 v = ivec3(r * 255.0 + 0.5);
            int l = (v.r * 77 + v.g * 150 + v.b * 29) >> 8;
            r = vec3((v.r + l) * 2 / 7, (v.g + l) * 2 / 7, (v.b + l) * 2 / 7 + 6) / 255.0;
        }
        if (p2.w < 255.5) r = vec3((ivec3(r * 255.0 + 0.5) * int(p2.w)) >> 8) / 255.0;  // (the reveal's turn: darker as it turns away)
        o = vec4(r, 1.0) * a;
        return;
    } else if (mode == 16) {  // (0.91.8) a light: p0 = cx cy r strength, p1 = lift add pass - Canvas::pxLight in two passes:
        // pass 0 blended dst x (1 + src) (each channel x its light x lift), pass 1 added (the glow over the dark)
        vec2 d = (floor(p) + 0.5) - p0.xy;
        float t = 1.0 - dot(d, d) / (p0.z * p0.z);
        if (t <= 0.0) discard;
        float f = t * t * p0.w;
        o = vec4(c * f * (p1.z < 0.5 ? p1.x : p1.y), 0.0);
        return;
    } else if (mode == 15) {  // (0.91.5) a picture stretched to p0.zw (the nearest pixel), its colours x p2.x / 256
        ivec2 d = ivec2(floor(p - p0.xy));
        ivec2 sz = ivec2(p1.zw), dw = max(ivec2(1), ivec2(p0.zw));
        int sh = int(p2.x);
        if (p2.y > 0.5) {  // (the Twilight's Fall cards' turn: p2.z / p2.w as wide / tall, blended across)
            float fx = max(0.0, (float(d.x) + 0.5) / p2.z - 0.5);
            int x0 = min(sz.x - 1, int(fx)), x1 = min(sz.x - 1, int(fx) + 1);
            int t = int((fx - float(int(fx))) * 256.0);
            int sy = min(sz.y - 1, int((float(d.y) + 0.5) / p2.w));
            ivec4 P = ivec4(texelFetch(tex0, ivec2(p1.xy) + ivec2(x0, sy), 0) * 255.0 + 0.5);
            ivec4 Q = ivec4(texelFetch(tex0, ivec2(p1.xy) + ivec2(x1, sy), 0) * 255.0 + 0.5);
            if (P.a == 0 && Q.a == 0) discard;
            ivec4 v = (P * (256 - t) + Q * t) >> 8;
            if (sh < 256) v.rgb = (v.rgb * sh) >> 8;
            o = vec4(v) / 255.0 * a;
            return;
        }
        vec4 t = texelFetch(tex0, ivec2(p1.xy) + min(sz - 1, d * sz / dw), 0);
        ivec3 v = (ivec3(t.rgb * 255.0 + 0.5) * sh) >> 8;
        o = vec4(vec3(v) / 255.0, t.a) * a;
        return;
    }
    float k = cov * a;
    if (k <= 0.0) discard;
    o = vec4(c * k, k);
}
)";

// (0.91.5) The layers' effects (gfx/drawlist.h LayerFx), each worked out as the processor does it (retro.cpp chunkyPx,
// voidfall.cpp gradePx, battle_fx.cpp's rows): a quad over the effect's rectangle (the list's pixels).
const char* kFxVertex = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec2 uView;
uniform vec2 uOrigin;
uniform vec2 uScale;
uniform int uFlip;
void main() {
    vec2 w = uOrigin + aPos * uScale;
    gl_Position = vec4(w.x / uView.x * 2.0 - 1.0, uFlip != 0 ? w.y / uView.y * 2.0 - 1.0 : 1.0 - w.y / uView.y * 2.0, 0.0, 1.0);
}
)";

const char* kFxFragment = R"(#version 330 core
uniform sampler2D tex0;  // what the effect reads: a layer's picture, or the copy of the region it works on
uniform sampler2D tex1;  // the blocks' colours (chunky) / the grade's table / the layer's rows
uniform sampler2D tex2;  // chunky: the palette table (1024 x 32)
uniform vec2 uView;
uniform vec2 uOrigin;
uniform vec2 uScale;
uniform int uFlip;
uniform int uFx;     // 1 a layer laid over what is under it, 2 chunky blocks, 3 chunky, 4 grade
uniform ivec4 uRect;  // the effect's rectangle (the list's pixels, x0 y0 x1 y1)
uniform ivec2 uSrc;   // the list's pixel at tex0's texel (0, 0) - or (uSrcFlip) at its last row's first texel (a copy of the window)
uniform int uSrcFlip;
uniform ivec4 uP;     // 2/3: block size; 4: period, look, grain; 1: rows (0/1), the ripple's x0, x1
out vec4 o;
const int kBayer[64] = int[64](0, 32, 8, 40, 2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26, 12, 44, 4, 36, 14, 46, 6, 38, 60, 28, 52, 20, 62,
                               30, 54, 22, 3, 35, 11, 43, 1, 33, 9, 41, 51, 19, 59, 27, 49, 17, 57, 25, 15, 47, 7, 39, 13, 45, 5, 37, 63, 31,
                               55, 23, 61, 29, 53, 21);
uint hash32(uint x) {
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    x ^= x >> 16u;
    return x;
}
uvec3 bytes(vec4 t) { return uvec3(t.rgb * 255.0 + 0.5); }
int rowValue(int row, int band) {
    vec4 t = texelFetch(tex1, ivec2(row, band), 0);
    return int(t.r * 255.0 + 0.5) * 256 + int(t.g * 255.0 + 0.5) - 32768;
}
int q5(int v) { return v < 0 ? 0 : v > 255 ? 31 : v * 31 / 255; }
ivec2 srcAt(ivec2 q) { return uSrcFlip != 0 ? ivec2(q.x - uSrc.x, uSrc.y - q.y) : q - uSrc; }
void main() {
    if (uFx == 2) {  // one block: its average, dithered, the nearest palette colour (alpha 0: a block of one colour, kept)
        ivec2 b = ivec2(gl_FragCoord.xy);
        int f = uP.x;
        ivec2 s = uRect.xy + b * f;
        ivec2 e = min(uRect.zw, s + f);
        vec4 first = texelFetch(tex0, srcAt(s), 0);
        bool same = true;
        uvec3 sum = uvec3(0u);
        for (int y = s.y; y < e.y; ++y)
            for (int x = s.x; x < e.x; ++x) {
                vec4 t = texelFetch(tex0, srcAt(ivec2(x, y)), 0);
                same = same && t == first;
                sum += bytes(t);
            }
        if (same) {
            o = vec4(0.0);
            return;
        }
        int n = max(1, (e.x - s.x) * (e.y - s.y));
        ivec3 avg = ivec3(sum) / n;
        int d = kBayer[((s.y / f) & 7) * 8 + ((s.x / f) & 7)] / 5 - 6;
        int idx = q5(avg.r + d) << 10 | q5(avg.g + d) << 5 | q5(avg.b + d);
        o = vec4(texelFetch(tex2, ivec2(idx & 1023, idx >> 10), 0).rgb, 1.0);
        return;
    }
    vec2 p = (vec2(gl_FragCoord.x, uFlip != 0 ? gl_FragCoord.y : uView.y - gl_FragCoord.y) - uOrigin) / uScale;
    ivec2 q = ivec2(floor(p));
    if (q.x < uRect.x || q.y < uRect.y || q.x >= uRect.z || q.y >= uRect.w) discard;
    if (uFx == 3) {  // the block's colour
        vec4 b = texelFetch(tex1, (q - uRect.xy) / uP.x, 0);
        if (b.a < 0.5) discard;
        o = vec4(b.rgb, 1.0);
        return;
    }
    if (uFx == 4) {  // the grade: each channel through the table, then the print lines (or scan lines, or grain)
        vec4 t = texelFetch(tex0, srcAt(q), 0);
        uvec3 c = bytes(t);
        int r = int(texelFetch(tex1, ivec2(int(c.r), 0), 0).r * 255.0 + 0.5);
        int g = int(texelFetch(tex1, ivec2(int(c.g), 0), 0).g * 255.0 + 0.5);
        int b = int(texelFetch(tex1, ivec2(int(c.b), 0), 0).b * 255.0 + 0.5);
        if (uP.y == 1) {
            uint ys = uint(q.y) * 0x85EBCA77u ^ uint(uP.z) * 0xC2B2AE3Du;
            int gn = int(hash32(uint(q.x) * 0x9E3779B1u ^ ys) & 15u) - 8;
            r = clamp(r + gn, 0, 255), g = clamp(g + gn, 0, 255), b = clamp(b + gn, 0, 255);
        } else if (uP.y == 2 ? q.y % uP.x == 0 : (q.x + q.y) % uP.x == 0) {
            r = r * 246 >> 8, g = g * 246 >> 8, b = b * 246 >> 8;
        }
        o = vec4(vec3(r, g, b) / 255.0, t.a);
        return;
    }
    // 1: a layer over what is under it - cut to the hex, its rows shifted by the ripple (both from its rows' table)
    int sx = q.x;
    if (uP.x != 0) {
        int row = q.y - uRect.y;
        if (q.x < rowValue(row, 1) || q.x >= rowValue(row, 2)) discard;
        int sh = rowValue(row, 0);
        if (sh != 0 && q.x >= uP.y && q.x < uP.z) sx = clamp(q.x - sh, uP.y, uP.z - 1);
    }
    o = texelFetch(tex0, ivec2(sx, q.y) - uSrc, 0);
}
)";

struct Slot {
    GLuint tex = 0;
    int x = 0, y = 0, w = 0, h = 0;  // in that texture (atlas: inside a one-texel clear border)
    uint64_t version = 0;
    uint32_t used = 0;
    bool own = false;
};

struct Batch {  // (0.91.5: a step - pieces, or a layer's start or end)
    GLuint t0 = 0, t1 = 0;
    int blend = 0;             // (0.91.8) pieces: 0 over, 1 dst x (1 + src) (a light's first pass), 2 added (its second)
    int first = 0, count = 0;  // indices
    int kind = 0;              // 0 pieces, 1 a layer starts, 2 a layer ends
    int layer = 0;             // 1/2: the layer's mode (1 a picture of its own, 0 in place)
    int r[4] = {0, 0, 0, 0};   // 1/2: the layer's rectangle (the list's pixels, on the list)
    int e[4] = {0, 0, 0, 0};   // 2: the effect's rectangle
    int fx = 0, rows = 0;      // 2: the effect (LayerFx); a rows table (mode 1 layers)
    int p[4] = {0, 0, 0, 0};   // 2: its numbers (see kFxFragment's uP)
    GLuint table = 0;          // 2: its table / rows
};
// a layer's picture on the card
struct Target {
    GLuint fbo = 0, tex = 0;
    int w = 0, h = 0;
};

}  // namespace

struct MapRenderer::Impl {
    Gl gl{};
    bool ready = false;
    GLuint prog = 0, vao = 0, vbo = 0, ibo = 0;
    GLint uTex0 = -1, uTex1 = -1, uView = -1, uOrigin = -1, uScale = -1, uExact = -1, uFlip = -1;
    // (0.91.5) layers: their pictures (one per depth), the copy of a region an effect reads, the chunky blocks
    GLuint fxProg = 0, fxVao = 0, fxVbo = 0;
    GLint fTex0 = -1, fTex1 = -1, fTex2 = -1, fView = -1, fOrigin = -1, fScale = -1, fFlip = -1, fFx = -1, fRect = -1, fSrc = -1, fP = -1,
          fSrcFlip = -1;
    std::vector<Target> layers;
    Target copy, blocks;
    bool layersOk = true;  // (false: this card can't make them - layers are drawn as plain pieces)
    int maxTex = 2048, atlasSize = 2048;
    GLuint atlas = 0;
    int shelfX = 0, shelfY = 0, shelfH = 0;
    std::unordered_map<uint64_t, Slot> slots;
    uint32_t frame = 0;
    std::vector<Vtx> verts;
    std::vector<Batch> batches;
    size_t iboQuads = 0;
    std::vector<uint32_t> tmp;
    // the last frame, for redraw()
    float ox = 0, oy = 0, sx = 1, sy = 1;
    // stats
    int pieces = 0, uploads = 0;
    size_t uploadBytes = 0;
    std::string why;

    template <class F>
    void load(GetProc get, F& f, const char* name, std::string& missing) {
        f = reinterpret_cast<F>(get(name));
        if (!f) missing += std::string(missing.empty() ? "" : ", ") + name;
    }
    GLuint shader(GLenum kind, const char* src, std::string& w) {
        const GLuint s = gl.CreateShader(kind);
        gl.ShaderSource(s, 1, &src, nullptr);
        gl.CompileShader(s);
        GLint ok = 0;
        gl.GetShaderiv(s, kCompileStatus, &ok);
        if (!ok) {
            GLint n = 0;
            gl.GetShaderiv(s, kInfoLogLength, &n);
            std::string log(size_t(n > 1 ? n : 1), '\0');
            gl.GetShaderInfoLog(s, GLsizei(log.size()), nullptr, &log[0]);
            w = std::string(kind == kVertexShader ? "map vertex" : "map fragment") + " shader: " + log.c_str();
            gl.DeleteShader(s);
            return 0;
        }
        return s;
    }

    GLuint newTexture(int w, int h) {
        GLuint t = 0;
        gl.GenTextures(1, &t);
        gl.BindTexture(kTexture2D, t);
        gl.TexImage2D(kTexture2D, 0, GLint(kRGBA8), w, h, 0, kBGRA, kUInt8888Rev, nullptr);
        gl.TexParameteri(kTexture2D, kTexMinFilter, GLint(kLinear));
        gl.TexParameteri(kTexture2D, kTexMagFilter, GLint(kLinear));
        gl.TexParameteri(kTexture2D, kWrapS, GLint(kClampToEdge));
        gl.TexParameteri(kTexture2D, kWrapT, GLint(kClampToEdge));
        return t;
    }

    void resetAtlas() {
        for (auto it = slots.begin(); it != slots.end();) {
            if (!it->second.own) it = slots.erase(it);
            else ++it;
        }
        shelfX = shelfY = shelfH = 0;
    }
    bool atlasPlace(int w, int h, int& x, int& y) {  // w, h with the border
        if (shelfX + w > atlasSize) {
            shelfY += shelfH;
            shelfX = 0;
            shelfH = 0;
        }
        if (shelfY + h > atlasSize) return false;
        x = shelfX;
        y = shelfY;
        shelfX += w;
        shelfH = std::max(shelfH, h);
        return true;
    }

    // the picture's texels as BGRA words (0xAARRGGBB in memory order), with a clear border of `b` texels round them
    const uint32_t* convert(const dl::Tex& t, int b) {
        const int W = t.w + 2 * b, H = t.h + 2 * b;
        tmp.assign(size_t(W) * size_t(H), 0u);
        for (int y = 0; y < t.h; ++y) {
            uint32_t* out = &tmp[size_t(y + b) * size_t(W) + size_t(b)];
            switch (t.fmt) {
                case dl::Tex::Argb:
                case dl::Tex::Xrgb:
                case dl::Tex::Trgb: {
                    const uint32_t* in = static_cast<const uint32_t*>(t.data) + size_t(y) * size_t(t.stride);
                    std::memcpy(out, in, size_t(t.w) * 4);
                    break;
                }
                case dl::Tex::Alpha8: {
                    const uint8_t* in = static_cast<const uint8_t*>(t.data) + size_t(y) * size_t(t.stride);
                    for (int x = 0; x < t.w; ++x) out[x] = uint32_t(in[x]) * 0x01010101u;
                    break;
                }
                case dl::Tex::Index16: {
                    const uint16_t* in = static_cast<const uint16_t*>(t.data) + size_t(y) * size_t(t.stride);
                    for (int x = 0; x < t.w; ++x) out[x] = in[x] ? (t.pal[in[x]] & 0xFFFFFFu) | 0xFF000000u : 0u;
                    break;
                }
                case dl::Tex::Index8: {  // (0.91.5)
                    const uint8_t* in = static_cast<const uint8_t*>(t.data) + size_t(y) * size_t(t.stride);
                    for (int x = 0; x < t.w; ++x) out[x] = (t.pal[in[x]] & 0xFFFFFFu) | 0xFF000000u;
                    break;
                }
            }
        }
        return tmp.data();
    }

    // the picture's texels into its place (the texture bound): 32-bit pictures in a texture of their own straight from
    // their rows, everything else through convert() (the atlas's clear border, letters, palette art)
    void upload(const dl::Tex& t, const Slot& s) {
        const bool direct = s.own && (t.fmt == dl::Tex::Argb || t.fmt == dl::Tex::Xrgb || t.fmt == dl::Tex::Trgb);
        if (direct) {
            gl.PixelStorei(kUnpackRowLength, t.stride);
            gl.TexSubImage2D(kTexture2D, 0, 0, 0, t.w, t.h, kBGRA, kUInt8888Rev, t.data);
            gl.PixelStorei(kUnpackRowLength, 0);
            return;
        }
        const int b = s.own ? 0 : 1;
        const uint32_t* px = convert(t, b);
        gl.TexSubImage2D(kTexture2D, 0, s.x - b, s.y - b, t.w + 2 * b, t.h + 2 * b, kBGRA, kUInt8888Rev, px);
    }

    // where the picture is on the card (uploaded now if it isn't there, or is an older version); nullptr: no room
    Slot* resolve(const dl::Tex& t, bool atlasOk) {
        if (t.w <= 0 || t.h <= 0 || !t.data) return nullptr;
        auto it = slots.find(t.key);
        if (it != slots.end() && it->second.w == t.w && it->second.h == t.h) {
            Slot& s = it->second;
            s.used = frame;
            if (s.version != t.version) {  // the same size: again in the same place
                gl.BindTexture(kTexture2D, s.tex);
                upload(t, s);
                s.version = t.version;
                ++uploads;
                uploadBytes += size_t(t.w) * size_t(t.h) * 4;
            }
            return &s;
        }
        if (it != slots.end()) {  // another size: let the old place go
            if (it->second.own) gl.DeleteTextures(1, &it->second.tex);
            slots.erase(it);
        }
        Slot s;
        s.w = t.w;
        s.h = t.h;
        s.version = t.version;
        s.used = frame;
        const bool small = t.w <= 256 && t.h <= 256 && t.fmt != dl::Tex::Index16 && t.fmt != dl::Tex::Xrgb;
        int ax = 0, ay = 0;
        if (small && atlasOk && atlasPlace(t.w + 2, t.h + 2, ax, ay)) {
            s.tex = atlas;
            s.x = ax + 1;
            s.y = ay + 1;
            const uint32_t* px = convert(t, 1);
            gl.BindTexture(kTexture2D, atlas);
            gl.TexSubImage2D(kTexture2D, 0, ax, ay, t.w + 2, t.h + 2, kBGRA, kUInt8888Rev, px);
        } else if (small && atlasOk) {
            return nullptr;  // the atlas is full: start it again
        } else {
            if (t.w > maxTex || t.h > maxTex) return nullptr;
            s.own = true;
            s.tex = newTexture(t.w, t.h);
            upload(t, s);
        }
        ++uploads;
        uploadBytes += size_t(t.w) * size_t(t.h) * 4;
        return &(slots[t.key] = s);
    }

    void ensureIndices(size_t quads) {
        if (quads <= iboQuads) return;
        size_t n = std::max<size_t>(quads, 4096);
        n = std::max(n, iboQuads * 2);
        std::vector<uint32_t> idx(n * 6);
        for (size_t q = 0; q < n; ++q) {
            const uint32_t v = uint32_t(q * 4);
            uint32_t* o = &idx[q * 6];
            o[0] = v, o[1] = v + 1, o[2] = v + 2, o[3] = v, o[4] = v + 2, o[5] = v + 3;
        }
        gl.BindVertexArray(vao);  // (the index buffer belongs to the vertex array)
        gl.BindBuffer(kElementArrayBuffer, ibo);
        gl.BufferData(kElementArrayBuffer, GLsizeiptr(idx.size() * 4), idx.data(), kStaticDraw);
        gl.BindVertexArray(0);
        iboQuads = n;
    }

    // where the pieces go: the window (its framebuffer, the list placed at ox, oy x sx, sy) or a layer's picture (the list's
    // pixels lx0, ly0 at its texel (0, 0), rows from the top up)
    struct View {
        GLuint fbo = 0;
        int w = 0, h = 0;
        float ox = 0, oy = 0, sx = 1, sy = 1;
        int flip = 0, lx0 = 0, ly0 = 0;
    };
    void bindPieces(const View& v) {
        if (gl.BindFramebuffer) gl.BindFramebuffer(kFramebuffer, v.fbo);
        gl.Viewport(0, 0, v.w, v.h);
        gl.UseProgram(prog);
        gl.Uniform1i(uTex0, 0);
        gl.Uniform1i(uTex1, 1);
        gl.Uniform2f(uView, GLfloat(v.w), GLfloat(v.h));
        gl.Uniform2f(uOrigin, v.ox, v.oy);
        gl.Uniform2f(uScale, v.sx, v.sy);
        gl.Uniform1i(uExact, std::fabs(v.sx - 1.f) < 1e-4f && std::fabs(v.sy - 1.f) < 1e-4f ? 1 : 0);
        gl.Uniform1i(uFlip, v.flip);
        gl.Enable(kBlend);
        gl.BlendFunc(kOne, kOneMinusSrcAlpha);
        gl.BindVertexArray(vao);
    }
    // a picture on the card the pieces can be drawn into, at least w x h (made bigger when it must be)
    bool target(Target& t, int w, int h, bool fbo) {
        if (t.tex && t.w >= w && t.h >= h) return true;
        const int nw = std::max(w, t.w), nh = std::max(h, t.h);
        if (nw > maxTex || nh > maxTex) return false;
        if (!t.tex) gl.GenTextures(1, &t.tex);
        gl.BindTexture(kTexture2D, t.tex);
        gl.TexImage2D(kTexture2D, 0, GLint(kRGBA8), nw, nh, 0, kBGRA, kUInt8888Rev, nullptr);
        gl.TexParameteri(kTexture2D, kTexMinFilter, GLint(kNearest));
        gl.TexParameteri(kTexture2D, kTexMagFilter, GLint(kNearest));
        gl.TexParameteri(kTexture2D, kWrapS, GLint(kClampToEdge));
        gl.TexParameteri(kTexture2D, kWrapT, GLint(kClampToEdge));
        t.w = nw;
        t.h = nh;
        if (fbo) {
            if (!t.fbo) gl.GenFramebuffers(1, &t.fbo);
            gl.BindFramebuffer(kFramebuffer, t.fbo);
            gl.FramebufferTexture2D(kFramebuffer, kColorAttachment0, kTexture2D, t.tex, 0);
            if (gl.CheckFramebufferStatus(kFramebuffer) != kFramebufferComplete) {
                std::fprintf(stderr, "gl_draw: a layer's picture can't be drawn into - layers drawn as plain pieces\n");
                layersOk = false;
                return false;
            }
        }
        return true;
    }
    void dropTarget(Target& t) {
        if (t.fbo && gl.DeleteFramebuffers) gl.DeleteFramebuffers(1, &t.fbo);
        if (t.tex && gl.DeleteTextures) gl.DeleteTextures(1, &t.tex);
        t = Target{};
    }
    // an effect's quad over x0 y0 x1 y1 (in the view's units) through the effect program, with the view's mapping
    void fxQuad(const View& v, int fx, float x0, float y0, float x1, float y1) {
        gl.UseProgram(fxProg);
        gl.Uniform1i(fTex0, 0);
        gl.Uniform1i(fTex1, 1);
        gl.Uniform1i(fTex2, 2);
        gl.Uniform2f(fView, GLfloat(v.w), GLfloat(v.h));
        gl.Uniform2f(fOrigin, v.ox, v.oy);
        gl.Uniform2f(fScale, v.sx, v.sy);
        gl.Uniform1i(fFlip, v.flip);
        gl.Uniform1i(fFx, fx);
        const float q[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
        gl.BindVertexArray(fxVao);
        gl.BindBuffer(kArrayBuffer, fxVbo);
        gl.BufferData(kArrayBuffer, GLsizeiptr(sizeof q), q, kStreamDraw);
        gl.DrawArrays(kTriangleFan, 0, 4);
    }
    void bindTex(int unit, GLuint t) {
        gl.ActiveTexture(kTexture0 + GLenum(unit));
        gl.BindTexture(kTexture2D, t);
        gl.ActiveTexture(kTexture0);
    }

    int lw = 0, lh = 0;  // (the list's size)
    void drawBatches(int dw, int dh) {
        GLint prev = 0;
        gl.GetIntegerv(kDrawFramebufferBinding, &prev);
        std::vector<View> views;
        View root;
        root.fbo = GLuint(prev);
        root.w = dw, root.h = dh;
        root.ox = ox, root.oy = oy, root.sx = sx, root.sy = sy;
        views.push_back(root);
        std::vector<int> open;  // each open layer: 1 if it has a picture of its own (a view)
        bindPieces(root);
        GLuint b0 = ~0u, b1 = ~0u;
        auto closeOwn = [&](const Batch* b) {  // a layer's picture laid over its parent, cut and rippled by its rows
            const View lv = views.back();
            views.pop_back();
            const View& pv = views.back();
            gl.BindFramebuffer(kFramebuffer, pv.fbo);
            gl.Viewport(0, 0, pv.w, pv.h);
            bindTex(0, layers[views.size() - 1].tex);
            const bool rows = b && b->rows && b->table;
            if (rows) bindTex(1, b->table);
            gl.Enable(kBlend);
            gl.BlendFunc(kOne, kOneMinusSrcAlpha);
            gl.UseProgram(fxProg);
            gl.Uniform4i(fRect, lv.lx0, lv.ly0, lv.lx0 + lv.w, lv.ly0 + lv.h);
            gl.Uniform2i(fSrc, lv.lx0, lv.ly0);
            gl.Uniform1i(fSrcFlip, 0);
            gl.Uniform4i(fP, rows ? 1 : 0, b ? b->p[1] : 0, b ? b->p[2] : 0, 0);
            fxQuad(pv, 1, float(lv.lx0), float(lv.ly0), float(lv.lx0 + lv.w), float(lv.ly0 + lv.h));
            bindPieces(pv);
            b0 = b1 = ~0u;
        };
        int blendNow = 0;
        auto setBlend = [&](int want) {
            if (want == blendNow) return;
            if (want == 1) gl.BlendFunc(kDstColor, kOne);
            else if (want == 2) gl.BlendFunc(kOne, kOne);
            else gl.BlendFunc(kOne, kOneMinusSrcAlpha);
            blendNow = want;
        };
        for (const Batch& b : batches) {
            if (b.kind != 0) setBlend(0);  // (layer steps set their own; pieces after them start from "over")
            if (b.kind == 0) {
                setBlend(b.blend);
                if (b.t0 != b0) {
                    gl.ActiveTexture(kTexture0);
                    gl.BindTexture(kTexture2D, b.t0);
                    b0 = b.t0;
                }
                if (b.t1 != b1) {
                    gl.ActiveTexture(kTexture0 + 1);
                    gl.BindTexture(kTexture2D, b.t1);
                    gl.ActiveTexture(kTexture0);
                    b1 = b.t1;
                }
                gl.DrawElements(kTriangles, b.count, kUnsignedInt, reinterpret_cast<const void*>(uintptr_t(b.first) * 4));
                continue;
            }
            if (b.kind == 1) {  // a layer starts
                const int w = b.r[2] - b.r[0], h = b.r[3] - b.r[1];
                if (b.layer == 1 && layersOk && w > 0 && h > 0) {
                    if (layers.size() < views.size()) layers.resize(views.size());
                    Target& t = layers[views.size() - 1];
                    if (target(t, w, h, true)) {
                        View v;
                        v.fbo = t.fbo;
                        v.w = w, v.h = h;
                        v.ox = -float(b.r[0]), v.oy = -float(b.r[1]);
                        v.flip = 1;
                        v.lx0 = b.r[0], v.ly0 = b.r[1];
                        gl.BindFramebuffer(kFramebuffer, t.fbo);
                        gl.Viewport(0, 0, w, h);
                        gl.ClearColor(0.f, 0.f, 0.f, 0.f);
                        gl.Clear(kColorBufferBit);
                        views.push_back(v);
                        bindPieces(v);
                        b0 = b1 = ~0u;
                        open.push_back(1);
                        continue;
                    }
                    bindPieces(views.back());
                }
                open.push_back(0);
                continue;
            }
            // a layer ends
            if (open.empty()) continue;
            const int own = open.back();
            open.pop_back();
            if (own) {
                closeOwn(&b);
                continue;
            }
            const View& cur = views.back();
            if (!layersOk || !b.table || (b.fx != 1 && b.fx != 2)) continue;
            // the region the effect works on, copied out of the layer's picture - or out of the window when the list is drawn
            // on it pixel for pixel (its rows from the bottom up); anything else: not done
            const bool onWindow = views.size() < 2;
            if (onWindow && (std::fabs(cur.sx - 1.f) > 1e-4f || std::fabs(cur.sy - 1.f) > 1e-4f)) continue;
            const int ex0 = std::max(b.e[0], onWindow ? 0 : cur.lx0), ey0 = std::max(b.e[1], onWindow ? 0 : cur.ly0);
            const int ex1 = std::min(b.e[2], onWindow ? lw : cur.lx0 + cur.w), ey1 = std::min(b.e[3], onWindow ? lh : cur.ly0 + cur.h);
            const int ew = ex1 - ex0, eh = ey1 - ey0;
            if (ew <= 0 || eh <= 0 || !target(copy, ew, eh, false)) continue;
            gl.BindTexture(kTexture2D, copy.tex);
            if (onWindow) gl.CopyTexSubImage2D(kTexture2D, 0, 0, 0, int(cur.ox) + ex0, cur.h - (int(cur.oy) + ey1), ew, eh);
            else gl.CopyTexSubImage2D(kTexture2D, 0, 0, 0, ex0 - cur.lx0, ey0 - cur.ly0, ew, eh);
            gl.Disable(kBlend);
            gl.UseProgram(fxProg);
            gl.Uniform4i(fRect, ex0, ey0, ex1, ey1);
            gl.Uniform2i(fSrc, ex0, onWindow ? ey1 - 1 : ey0);
            gl.Uniform1i(fSrcFlip, onWindow ? 1 : 0);
            bindTex(0, copy.tex);
            if (b.fx == 1) {  // chunky: the blocks first (a texel each), then each pixel its block's colour
                const int f = std::max(2, b.p[0]);
                const int nbx = (ew + f - 1) / f, nby = (eh + f - 1) / f;
                if (target(blocks, nbx, nby, true)) {
                    gl.BindFramebuffer(kFramebuffer, blocks.fbo);
                    gl.Viewport(0, 0, nbx, nby);
                    bindTex(2, b.table);
                    gl.Uniform4i(fP, f, 0, 0, 0);
                    View bv;
                    bv.w = nbx, bv.h = nby, bv.flip = 1;
                    fxQuad(bv, 2, 0.f, 0.f, float(nbx), float(nby));
                    gl.BindFramebuffer(kFramebuffer, cur.fbo);
                    gl.Viewport(0, 0, cur.w, cur.h);
                    bindTex(1, blocks.tex);
                    gl.UseProgram(fxProg);
                    gl.Uniform4i(fP, f, 0, 0, 0);
                    fxQuad(cur, 3, float(ex0), float(ey0), float(ex1), float(ey1));
                }
            } else {  // the grade
                bindTex(1, b.table);
                gl.Uniform4i(fP, std::max(1, b.p[0]), b.p[1], b.p[2], 0);
                fxQuad(cur, 4, float(ex0), float(ey0), float(ex1), float(ey1));
            }
            bindPieces(cur);
            b0 = b1 = ~0u;
        }
        while (!open.empty()) {  // (layers left open: laid over as they are)
            if (open.back()) closeOwn(nullptr);
            open.pop_back();
        }
        if (gl.BindFramebuffer) gl.BindFramebuffer(kFramebuffer, GLuint(prev));
        gl.Viewport(0, 0, dw, dh);
        gl.BindVertexArray(0);
    }
};

MapRenderer::MapRenderer() : impl_(new Impl()) {}
MapRenderer::~MapRenderer() { delete impl_; }
bool MapRenderer::ready() const { return impl_->ready; }

bool MapRenderer::init(GetProc get, std::string& why) {
    Impl& m = *impl_;
    Gl& g = m.gl;
    std::string missing;
    m.load(get, g.GetError, "glGetError", missing);
    m.load(get, g.GetIntegerv, "glGetIntegerv", missing);
    m.load(get, g.Enable, "glEnable", missing);
    m.load(get, g.Disable, "glDisable", missing);
    m.load(get, g.BlendFunc, "glBlendFunc", missing);
    m.load(get, g.Viewport, "glViewport", missing);
    m.load(get, g.Scissor, "glScissor", missing);
    m.load(get, g.GenTextures, "glGenTextures", missing);
    m.load(get, g.DeleteTextures, "glDeleteTextures", missing);
    m.load(get, g.BindTexture, "glBindTexture", missing);
    m.load(get, g.TexParameteri, "glTexParameteri", missing);
    m.load(get, g.TexImage2D, "glTexImage2D", missing);
    m.load(get, g.TexSubImage2D, "glTexSubImage2D", missing);
    m.load(get, g.PixelStorei, "glPixelStorei", missing);
    m.load(get, g.ActiveTexture, "glActiveTexture", missing);
    m.load(get, g.DrawElements, "glDrawElements", missing);
    m.load(get, g.CreateShader, "glCreateShader", missing);
    m.load(get, g.ShaderSource, "glShaderSource", missing);
    m.load(get, g.CompileShader, "glCompileShader", missing);
    m.load(get, g.GetShaderiv, "glGetShaderiv", missing);
    m.load(get, g.GetShaderInfoLog, "glGetShaderInfoLog", missing);
    m.load(get, g.DeleteShader, "glDeleteShader", missing);
    m.load(get, g.CreateProgram, "glCreateProgram", missing);
    m.load(get, g.AttachShader, "glAttachShader", missing);
    m.load(get, g.LinkProgram, "glLinkProgram", missing);
    m.load(get, g.GetProgramiv, "glGetProgramiv", missing);
    m.load(get, g.GetProgramInfoLog, "glGetProgramInfoLog", missing);
    m.load(get, g.UseProgram, "glUseProgram", missing);
    m.load(get, g.DeleteProgram, "glDeleteProgram", missing);
    m.load(get, g.GetUniformLocation, "glGetUniformLocation", missing);
    m.load(get, g.Uniform1i, "glUniform1i", missing);
    m.load(get, g.Uniform1f, "glUniform1f", missing);
    m.load(get, g.Uniform2f, "glUniform2f", missing);
    m.load(get, g.GenVertexArrays, "glGenVertexArrays", missing);
    m.load(get, g.BindVertexArray, "glBindVertexArray", missing);
    m.load(get, g.DeleteVertexArrays, "glDeleteVertexArrays", missing);
    m.load(get, g.GenBuffers, "glGenBuffers", missing);
    m.load(get, g.DeleteBuffers, "glDeleteBuffers", missing);
    m.load(get, g.BindBuffer, "glBindBuffer", missing);
    m.load(get, g.BufferData, "glBufferData", missing);
    m.load(get, g.VertexAttribPointer, "glVertexAttribPointer", missing);
    m.load(get, g.EnableVertexAttribArray, "glEnableVertexAttribArray", missing);
    if (!missing.empty()) {
        why = "map: missing OpenGL functions: " + missing;
        return false;
    }
    {  // (0.91.5) layers: without these the battles' layers are drawn as plain pieces
        std::string lm;
        m.load(get, g.GenFramebuffers, "glGenFramebuffers", lm);
        m.load(get, g.DeleteFramebuffers, "glDeleteFramebuffers", lm);
        m.load(get, g.BindFramebuffer, "glBindFramebuffer", lm);
        m.load(get, g.FramebufferTexture2D, "glFramebufferTexture2D", lm);
        m.load(get, g.CheckFramebufferStatus, "glCheckFramebufferStatus", lm);
        m.load(get, g.CopyTexSubImage2D, "glCopyTexSubImage2D", lm);
        m.load(get, g.ClearColor, "glClearColor", lm);
        m.load(get, g.Clear, "glClear", lm);
        m.load(get, g.DrawArrays, "glDrawArrays", lm);
        m.load(get, g.Uniform2i, "glUniform2i", lm);
        m.load(get, g.Uniform4i, "glUniform4i", lm);
        if (!lm.empty()) {
            std::fprintf(stderr, "gl_draw: no layers (missing %s)\n", lm.c_str());
            m.layersOk = false;
        }
    }
    while (g.GetError() != kNoError) {
    }
    const GLuint vs = m.shader(kVertexShader, kVertex, why);
    if (!vs) return false;
    const GLuint fs = m.shader(kFragmentShader, kFragment, why);
    if (!fs) {
        g.DeleteShader(vs);
        return false;
    }
    m.prog = g.CreateProgram();
    g.AttachShader(m.prog, vs);
    g.AttachShader(m.prog, fs);
    g.LinkProgram(m.prog);
    g.DeleteShader(vs);
    g.DeleteShader(fs);
    GLint ok = 0;
    g.GetProgramiv(m.prog, kLinkStatus, &ok);
    if (!ok) {
        GLint n = 0;
        g.GetProgramiv(m.prog, kInfoLogLength, &n);
        std::string log(size_t(n > 1 ? n : 1), '\0');
        g.GetProgramInfoLog(m.prog, GLsizei(log.size()), nullptr, &log[0]);
        why = std::string("map link: ") + log.c_str();
        g.DeleteProgram(m.prog);
        m.prog = 0;
        return false;
    }
    m.uTex0 = g.GetUniformLocation(m.prog, "tex0");
    m.uTex1 = g.GetUniformLocation(m.prog, "tex1");
    m.uView = g.GetUniformLocation(m.prog, "uView");
    m.uOrigin = g.GetUniformLocation(m.prog, "uOrigin");
    m.uScale = g.GetUniformLocation(m.prog, "uScale");
    m.uExact = g.GetUniformLocation(m.prog, "uExact");
    m.uFlip = g.GetUniformLocation(m.prog, "uFlip");
    if (m.layersOk) {  // (0.91.5) the effects' program
        std::string w;
        const GLuint fvs = m.shader(kVertexShader, kFxVertex, w);
        const GLuint ffs = fvs ? m.shader(kFragmentShader, kFxFragment, w) : 0;
        if (fvs && ffs) {
            m.fxProg = g.CreateProgram();
            g.AttachShader(m.fxProg, fvs);
            g.AttachShader(m.fxProg, ffs);
            g.LinkProgram(m.fxProg);
            GLint lk = 0;
            g.GetProgramiv(m.fxProg, kLinkStatus, &lk);
            if (!lk) {
                g.DeleteProgram(m.fxProg);
                m.fxProg = 0;
                w = "effects: link failed";
            }
        }
        if (fvs) g.DeleteShader(fvs);
        if (ffs) g.DeleteShader(ffs);
        if (!m.fxProg) {
            std::fprintf(stderr, "gl_draw: no layers (%s)\n", w.c_str());
            m.layersOk = false;
        } else {
            m.fTex0 = g.GetUniformLocation(m.fxProg, "tex0");
            m.fTex1 = g.GetUniformLocation(m.fxProg, "tex1");
            m.fTex2 = g.GetUniformLocation(m.fxProg, "tex2");
            m.fView = g.GetUniformLocation(m.fxProg, "uView");
            m.fOrigin = g.GetUniformLocation(m.fxProg, "uOrigin");
            m.fScale = g.GetUniformLocation(m.fxProg, "uScale");
            m.fFlip = g.GetUniformLocation(m.fxProg, "uFlip");
            m.fFx = g.GetUniformLocation(m.fxProg, "uFx");
            m.fRect = g.GetUniformLocation(m.fxProg, "uRect");
            m.fSrc = g.GetUniformLocation(m.fxProg, "uSrc");
            m.fP = g.GetUniformLocation(m.fxProg, "uP");
            m.fSrcFlip = g.GetUniformLocation(m.fxProg, "uSrcFlip");
            g.GenVertexArrays(1, &m.fxVao);
            g.GenBuffers(1, &m.fxVbo);
            g.BindVertexArray(m.fxVao);
            g.BindBuffer(kArrayBuffer, m.fxVbo);
            g.EnableVertexAttribArray(0);
            g.VertexAttribPointer(0, 2, kFloat, 0, 8, nullptr);
            g.BindVertexArray(0);
        }
    }
    GLint mt = 0;
    g.GetIntegerv(kMaxTextureSize, &mt);
    m.maxTex = mt > 0 ? mt : 2048;
    m.atlasSize = m.maxTex >= 4096 ? 4096 : 2048;
    g.GenVertexArrays(1, &m.vao);
    g.GenBuffers(1, &m.vbo);
    g.GenBuffers(1, &m.ibo);
    g.BindVertexArray(m.vao);
    g.BindBuffer(kArrayBuffer, m.vbo);
    const GLsizei stride = GLsizei(sizeof(Vtx));
    const int sizes[kAttrs] = {2, 4, 4, 4, 4, 4, 4, 1};
    size_t off = 0;
    for (int i = 0; i < kAttrs; ++i) {
        g.EnableVertexAttribArray(GLuint(i));
        g.VertexAttribPointer(GLuint(i), sizes[i], kFloat, 0, stride, reinterpret_cast<const void*>(off));
        off += size_t(sizes[i]) * 4;
    }
    g.BindVertexArray(0);
    m.ensureIndices(4096);
    m.atlas = m.newTexture(m.atlasSize, m.atlasSize);
    {  // a clear atlas (its unused texels are read by nothing, but start known)
        std::vector<uint32_t> zero(size_t(m.atlasSize) * 64u, 0u);
        g.PixelStorei(kUnpackAlignment, 4);
        g.PixelStorei(kUnpackRowLength, 0);
        for (int y = 0; y < m.atlasSize; y += 64) g.TexSubImage2D(kTexture2D, 0, 0, y, m.atlasSize, 64, kBGRA, kUInt8888Rev, zero.data());
    }
    const GLenum err = g.GetError();
    if (err != kNoError || !m.vao || !m.vbo || !m.ibo || !m.atlas) {
        char b[64];
        std::snprintf(b, sizeof b, "map: GL error 0x%04X while setting up", err);
        why = b;
        shutdown();
        return false;
    }
    m.ready = true;
    return true;
}

namespace {
inline void colourOf(uint32_t c, float a, float out[4]) {
    out[0] = float((c >> 16) & 255u) / 255.f;
    out[1] = float((c >> 8) & 255u) / 255.f;
    out[2] = float(c & 255u) / 255.f;
    out[3] = a;
}
// a polygon cut into triangles (ear clipping; a fan if that fails); out: index triples
void triangulate(const float* pts, int n, std::vector<int>& out) {
    out.clear();
    if (n < 3) return;
    double area = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) area += double(pts[2 * j]) * pts[2 * i + 1] - double(pts[2 * i]) * pts[2 * j + 1];
    const double sgn = area >= 0 ? 1.0 : -1.0;
    std::vector<int> v(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) v[size_t(i)] = i;
    auto X = [&](int i) { return double(pts[2 * i]); };
    auto Y = [&](int i) { return double(pts[2 * i + 1]); };
    auto cross = [&](int a, int b, int c) { return ((X(b) - X(a)) * (Y(c) - Y(a)) - (Y(b) - Y(a)) * (X(c) - X(a))) * sgn; };
    int guard = 0;
    while (v.size() > 3 && guard++ < n * n) {
        bool cut = false;
        const size_t m = v.size();
        for (size_t i = 0; i < m; ++i) {
            const int a = v[(i + m - 1) % m], b = v[i], c = v[(i + 1) % m];
            if (cross(a, b, c) <= 0) continue;  // a reflex (or flat) corner
            bool inside = false;
            for (size_t k = 0; k < m && !inside; ++k) {
                const int q = v[k];
                if (q == a || q == b || q == c) continue;
                inside = cross(a, b, q) > 0 && cross(b, c, q) > 0 && cross(c, a, q) > 0;
            }
            if (inside) continue;
            out.push_back(a), out.push_back(b), out.push_back(c);
            v.erase(v.begin() + long(i));
            cut = true;
            break;
        }
        if (!cut) break;
    }
    if (v.size() == 3) {
        out.push_back(v[0]), out.push_back(v[1]), out.push_back(v[2]);
    } else if (v.size() > 3) {  // (not a simple polygon: a fan over what is left)
        for (size_t i = 1; i + 1 < v.size(); ++i) out.push_back(v[0]), out.push_back(v[i]), out.push_back(v[i + 1]);
    }
}
}  // namespace

bool MapRenderer::draw(const dl::DrawList& l, int dw, int dh, int x, int y, int destW, int destH) {
    Impl& m = *impl_;
    if (!m.ready || l.w <= 0 || l.h <= 0 || destW <= 0 || destH <= 0) return m.ready;
    Gl& g = m.gl;
    ++m.frame;
    m.uploads = 0;
    m.uploadBytes = 0;
    m.ox = float(x);
    m.oy = float(y);
    m.sx = float(destW) / float(l.w);
    m.sy = float(destH) / float(l.h);
    m.lw = l.w;
    m.lh = l.h;
    g.PixelStorei(kUnpackAlignment, 4);
    g.PixelStorei(kUnpackRowLength, 0);
    // 1. every picture of the list on the card (the atlas starts again once if it fills up; what doesn't fit then
    //    gets a texture of its own)
    std::vector<Slot*> at(l.texs.size(), nullptr);
    for (int pass = 0; pass < 2; ++pass) {
        bool full = false;
        for (size_t i = 0; i < l.texs.size(); ++i) {
            at[i] = m.resolve(l.texs[i], true);
            if (!at[i] && l.texs[i].w <= 256 && l.texs[i].h <= 256 && l.texs[i].data) {
                full = true;
                break;
            }
        }
        if (!full) break;
        m.resetAtlas();
        if (pass == 1) break;
    }
    for (size_t i = 0; i < l.texs.size(); ++i)
        if (!at[i]) at[i] = m.resolve(l.texs[i], false);
    // 2. the pieces as quads (a polygon: its triangles, each as a quad with a repeated corner)
    m.verts.clear();
    m.batches.clear();
    m.pieces = 0;
    std::vector<int> tri;
    std::vector<size_t> openLayers;  // (0.91.5) the steps where the open layers start
    auto batchFor = [&](GLuint t0, GLuint t1, int blend = 0) {
        if (m.batches.empty() || m.batches.back().kind != 0 || m.batches.back().t0 != t0 || m.batches.back().t1 != t1 ||
            m.batches.back().blend != blend) {
            Batch b;
            b.t0 = t0;
            b.t1 = t1;
            b.blend = blend;
            b.first = int(m.verts.size() / 4 * 6);
            m.batches.push_back(b);
        }
    };
    auto quad = [&](const Vtx& proto, float x0, float y0, float x1, float y1) {
        Vtx v = proto;
        v.x = x0, v.y = y0;
        m.verts.push_back(v);
        v.x = x1, v.y = y0;
        m.verts.push_back(v);
        v.x = x1, v.y = y1;
        m.verts.push_back(v);
        v.x = x0, v.y = y1;
        m.verts.push_back(v);
        m.batches.back().count += 6;
    };
    for (const dl::Cmd& k : l.cmds) {
        if (k.op == dl::Op::LayerBegin || k.op == dl::Op::LayerEnd) {  // (0.91.5) a step of its own
            Batch b;
            b.first = int(m.verts.size() / 4 * 6);
            if (k.op == dl::Op::LayerBegin) {
                b.kind = 1;
                b.layer = k.mode;
                b.r[0] = std::max(0, k.i[0]), b.r[1] = std::max(0, k.i[1]), b.r[2] = std::min(l.w, k.i[2]), b.r[3] = std::min(l.h, k.i[3]);
                openLayers.push_back(m.batches.size());
                m.batches.push_back(b);
                continue;
            }
            if (openLayers.empty()) continue;
            const Batch& st = m.batches[openLayers.back()];
            openLayers.pop_back();
            b.kind = 2;
            b.layer = st.layer;
            for (int q = 0; q < 4; ++q) b.r[q] = st.r[q];
            b.e[0] = std::max(0, k.i[0]), b.e[1] = std::max(0, k.i[1]), b.e[2] = std::min(l.w, k.i[2]), b.e[3] = std::min(l.h, k.i[3]);
            b.fx = k.mode;
            const Slot* tb = k.tex >= 0 && size_t(k.tex) < at.size() ? at[size_t(k.tex)] : nullptr;
            b.table = tb ? tb->tex : 0;
            if (k.mode == dl::kFxChunky) b.p[0] = int(k.f[3]);
            if (k.mode == dl::kFxGrade) b.p[0] = int(k.f[3]), b.p[1] = int(k.f[4]), b.p[2] = k.i[5];
            if (st.layer == 1) {  // its rows: the hex cut, the ripple's shifts inside x0..x1
                b.rows = k.i[4] && tb ? 1 : 0;
                b.p[1] = b.e[0], b.p[2] = b.e[2];
            }
            m.batches.push_back(b);
            continue;
        }
        const float cx0 = float(std::max(0, k.clip[0])), cy0 = float(std::max(0, k.clip[1]));
        const float cx1 = float(std::min(l.w, k.clip[2])), cy1 = float(std::min(l.h, k.clip[3]));
        if (cx1 <= cx0 || cy1 <= cy0) continue;
        Vtx v{};
        v.clip[0] = cx0, v.clip[1] = cy0, v.clip[2] = cx1, v.clip[3] = cy1;
        const float a = float(std::min(255, k.alpha)) / 255.f;
        colourOf(k.color, a, v.col);
        auto box = [&](float x0, float y0, float x1, float y1) {  // a quad clipped to the clip rect
            x0 = std::max(x0, cx0), y0 = std::max(y0, cy0), x1 = std::min(x1, cx1), y1 = std::min(y1, cy1);
            if (x1 > x0 && y1 > y0) quad(v, x0, y0, x1, y1);
        };
        ++m.pieces;
        switch (k.op) {
            case dl::Op::Fill: {
                if (k.alpha > 255) {  // (clear: what it was set to)
                    const uint32_t t = k.color >> 24;
                    if (t >= 255) break;
                    colourOf(k.color, 1.f - float(t) / 255.f, v.col);
                }
                v.mode = kSolid;
                batchFor(0, 0);
                box(float(k.i[0]), float(k.i[1]), float(k.i[2]), float(k.i[3]));
                break;
            }
            case dl::Op::Gradient:
                v.mode = kGradient;
                colourOf(k.color, 1.f, v.col);
                colourOf(k.color2, 1.f, v.col2);
                v.p0[0] = float(k.i[1]), v.p0[1] = float(k.i[3] - k.i[1]);
                batchFor(0, 0);
                box(float(k.i[0]), float(k.i[1]), float(k.i[2]), float(k.i[3]));
                break;
            case dl::Op::RoundFill:
            case dl::Op::RoundFrame: {
                const int w = k.i[2], h = k.i[3];
                const int r = std::max(0, std::min(k.i[4], std::min(w, h) / 2));
                v.mode = k.op == dl::Op::RoundFill ? kRound : kRoundFrame;
                v.p0[0] = float(k.i[0]), v.p0[1] = float(k.i[1]), v.p0[2] = float(w), v.p0[3] = float(h);
                v.p1[0] = float(r), v.p1[1] = float(k.i[5]);
                batchFor(0, 0);
                box(float(k.i[0]), float(k.i[1]), float(k.i[0] + w), float(k.i[1] + h));
                break;
            }
            case dl::Op::Line: {
                v.mode = kLine;
                const float hw = k.f[4] * 0.5f;
                for (int q = 0; q < 4; ++q) v.p0[q] = k.f[q];
                v.p1[0] = hw;
                batchFor(0, 0);
                // an oriented quad round the segment, a pixel wider than the line all round
                const float dx = k.f[2] - k.f[0], dy = k.f[3] - k.f[1], len = std::sqrt(dx * dx + dy * dy);
                const float e = hw + 1.5f;
                if (len < 1e-3f) {
                    box(k.f[0] - e, k.f[1] - e, k.f[0] + e, k.f[1] + e);
                    break;
                }
                const float ux = dx / len * e, uy = dy / len * e, nx = -uy, ny = ux;
                Vtx w = v;
                const float px[4] = {k.f[0] - ux + nx, k.f[2] + ux + nx, k.f[2] + ux - nx, k.f[0] - ux - nx};
                const float py[4] = {k.f[1] - uy + ny, k.f[3] + uy + ny, k.f[3] + uy - ny, k.f[1] - uy - ny};
                for (int q = 0; q < 4; ++q) {
                    w.x = px[q], w.y = py[q];
                    m.verts.push_back(w);
                }
                m.batches.back().count += 6;
                break;
            }
            case dl::Op::Light: {  // (0.91.8) two passes over its square
                v.mode = kLight;
                colourOf(k.color, 1.f, v.col);
                v.p0[0] = k.f[0], v.p0[1] = k.f[1], v.p0[2] = k.f[2], v.p0[3] = float(std::min(255, k.i[0])) / 255.f;
                v.p1[0] = float(k.i[1]) / 256.f, v.p1[1] = float(k.i[2]) / 255.f;
                const float r = k.f[2] + 1.f;
                for (int pass = 0; pass < 2; ++pass) {
                    v.p1[2] = float(pass);
                    batchFor(0, 0, pass + 1);
                    box(k.f[0] - r, k.f[1] - r, k.f[0] + r, k.f[1] + r);
                }
                break;
            }
            case dl::Op::Circle:
            case dl::Op::Ring: {
                v.mode = k.op == dl::Op::Circle ? kCircle : kRing;
                v.p0[0] = k.f[0], v.p0[1] = k.f[1], v.p0[2] = k.f[2], v.p0[3] = k.f[3];
                batchFor(0, 0);
                const float r = k.f[2] + 1.5f;
                box(k.f[0] - r, k.f[1] - r, k.f[0] + r, k.f[1] + r);
                break;
            }
            case dl::Op::Polygon: {
                v.mode = kSolid;
                batchFor(0, 0);
                const float* pts = &l.pts[size_t(k.i[0])];
                triangulate(pts, k.i[1], tri);
                for (size_t t = 0; t + 2 < tri.size(); t += 3) {
                    Vtx w = v;
                    const int c[4] = {tri[t], tri[t + 1], tri[t + 2], tri[t + 2]};
                    for (int q = 0; q < 4; ++q) {
                        w.x = pts[2 * c[q]], w.y = pts[2 * c[q] + 1];
                        m.verts.push_back(w);
                    }
                    m.batches.back().count += 6;
                }
                break;
            }
            case dl::Op::Pixel:
                v.mode = kSolid;
                batchFor(0, 0);
                box(float(k.i[0]), float(k.i[1]), float(k.i[0] + 1), float(k.i[1] + 1));
                break;
            case dl::Op::Blit:
            case dl::Op::Glyph: {
                if (k.tex < 0 || !at[size_t(k.tex)]) break;
                const Slot& s = *at[size_t(k.tex)];
                v.mode = k.op == dl::Op::Glyph || k.mode == 1 ? kTint : k.mode == 0 ? kBlit : kShade;
                v.p0[0] = float(k.i[0]), v.p0[1] = float(k.i[1]);
                v.p1[0] = float(s.x), v.p1[1] = float(s.y), v.p1[2] = float(s.w), v.p1[3] = float(s.h);
                v.p2[0] = k.mode == 3 && k.op == dl::Op::Blit ? 1.f : 0.f;
                batchFor(s.tex, 0);
                box(float(k.i[0]), float(k.i[1]), float(k.i[0] + s.w), float(k.i[1] + s.h));
                break;
            }
            case dl::Op::Art: {
                if (k.tex < 0 || !at[size_t(k.tex)]) break;
                const Slot& s = *at[size_t(k.tex)];
                v.mode = kArt;
                v.p0[0] = k.f[0], v.p0[1] = k.f[1];
                v.p1[0] = float(s.x), v.p1[1] = float(s.y), v.p1[2] = float(s.w), v.p1[3] = float(s.h);
                v.p2[0] = k.f[2], v.p2[1] = k.mode ? 1.f : 0.f;
                batchFor(s.tex, 0);
                box(k.f[0], k.f[1], k.f[0] + std::ceil(float(s.w) * k.f[2]), k.f[1] + std::ceil(float(s.h) * k.f[2]));
                break;
            }
            case dl::Op::Masked: {
                if (k.tex < 0 || k.tex2 < 0 || !at[size_t(k.tex)] || !at[size_t(k.tex2)]) break;
                const Slot& f = *at[size_t(k.tex)];
                const Slot& mk = *at[size_t(k.tex2)];
                v.mode = kMasked;
                v.p0[0] = float(k.i[2]), v.p0[1] = float(k.i[3]), v.p0[2] = float(k.i[4]), v.p0[3] = float(k.i[5]);
                v.p1[0] = k.f[4], v.p1[1] = k.f[5], v.p1[2] = k.f[6], v.p1[3] = k.f[7];
                v.p2[0] = float(f.x), v.p2[1] = float(f.y), v.p2[2] = float(mk.x), v.p2[3] = float(mk.y);
                v.col2[0] = float(f.w), v.col2[1] = float(f.h);
                batchFor(f.tex, mk.tex);
                box(float(k.i[2]), float(k.i[3]), float(k.i[2] + k.i[4]), float(k.i[3] + k.i[5]));
                break;
            }
            case dl::Op::Copy:
            case dl::Op::Island: {
                if (k.tex < 0 || !at[size_t(k.tex)]) break;
                const Slot& s = *at[size_t(k.tex)];
                v.mode = kIsland;
                v.col[3] = float(std::max(0, std::min(255, k.alpha))) / 255.f;  // (0.91.5: a copy can be faded in)
                v.p0[0] = float(k.i[0]), v.p0[1] = float(k.i[1]);
                v.p1[0] = float(s.x), v.p1[1] = float(s.y), v.p1[2] = float(s.w), v.p1[3] = float(s.h);
                batchFor(s.tex, 0);
                box(float(k.i[0]), float(k.i[1]), float(k.i[0] + s.w), float(k.i[1] + s.h));
                break;
            }
            case dl::Op::Scaled:
            case dl::Op::Stretch: {  // (0.91.5)
                if (k.tex < 0 || !at[size_t(k.tex)]) break;
                const Slot& s = *at[size_t(k.tex)];
                v.mode = k.op == dl::Op::Scaled ? kScaled : kStretch;
                v.p0[0] = float(k.i[0]), v.p0[1] = float(k.i[1]), v.p0[2] = float(k.i[2]), v.p0[3] = float(k.i[3]);
                v.p1[0] = float(s.x), v.p1[1] = float(s.y), v.p1[2] = float(s.w), v.p1[3] = float(s.h);
                if (k.op == dl::Op::Scaled)
                    v.p2[0] = float(k.i[4]), v.p2[1] = float(k.i[5]), v.p2[2] = (k.mode & 1) ? 1.f : 0.f, v.p2[3] = (k.mode & 2) ? k.f[4] : 256.f;
                else v.p2[0] = float(k.i[4]), v.p2[1] = float(k.mode), v.p2[2] = k.f[0], v.p2[3] = k.f[1];
                batchFor(s.tex, 0);
                box(float(k.i[0]), float(k.i[1]), float(k.i[0] + k.i[2]), float(k.i[1] + k.i[3]));
                break;
            }
            case dl::Op::LayerBegin:
            case dl::Op::LayerEnd:
                break;  // (below: whatever the clip)
        }
    }
    // 3. pictures not used for a couple of seconds leave the card (their own textures; the atlas starts again when full),
    //    and the oldest go sooner when the card holds more than 384 MB of them
    if (m.frame % 30 == 0) {
        size_t bytes = 0;
        for (auto it = m.slots.begin(); it != m.slots.end();) {
            if (it->second.own && m.frame - it->second.used > 120) {
                g.DeleteTextures(1, &it->second.tex);
                it = m.slots.erase(it);
            } else {
                if (it->second.own) bytes += size_t(it->second.w) * size_t(it->second.h) * 4;
                ++it;
            }
        }
        while (bytes > (size_t(384) << 20)) {
            auto oldest = m.slots.end();
            for (auto it = m.slots.begin(); it != m.slots.end(); ++it)
                if (it->second.own && it->second.used != m.frame && (oldest == m.slots.end() || it->second.used < oldest->second.used)) oldest = it;
            if (oldest == m.slots.end()) break;
            bytes -= size_t(oldest->second.w) * size_t(oldest->second.h) * 4;
            g.DeleteTextures(1, &oldest->second.tex);
            m.slots.erase(oldest);
        }
    }
    m.ensureIndices(m.verts.size() / 4);
    g.BindBuffer(kArrayBuffer, m.vbo);
    g.BufferData(kArrayBuffer, GLsizeiptr(m.verts.size() * sizeof(Vtx)), m.verts.data(), kStreamDraw);
    return redraw(dw, dh);
}

bool MapRenderer::redraw(int dw, int dh) {
    Impl& m = *impl_;
    if (!m.ready) return false;
    Gl& g = m.gl;
    g.Viewport(0, 0, dw, dh);
    g.Disable(kScissorTest);
    m.drawBatches(dw, dh);
    const GLenum err = g.GetError();
    if (err != kNoError) {
        std::fprintf(stderr, "gl_draw: GL error 0x%04X\n", err);
        return false;
    }
    return true;
}

void MapRenderer::shutdown() {
    Impl& m = *impl_;
    Gl& g = m.gl;
    for (auto& e : m.slots)
        if (e.second.own && g.DeleteTextures) g.DeleteTextures(1, &e.second.tex);
    m.slots.clear();
    for (Target& t : m.layers) m.dropTarget(t);
    m.layers.clear();
    m.dropTarget(m.copy);
    m.dropTarget(m.blocks);
    if (m.fxVbo && g.DeleteBuffers) g.DeleteBuffers(1, &m.fxVbo);
    if (m.fxVao && g.DeleteVertexArrays) g.DeleteVertexArrays(1, &m.fxVao);
    if (m.fxProg && g.DeleteProgram) g.DeleteProgram(m.fxProg);
    m.fxVbo = m.fxVao = m.fxProg = 0;
    if (m.atlas && g.DeleteTextures) g.DeleteTextures(1, &m.atlas);
    if (m.vbo && g.DeleteBuffers) g.DeleteBuffers(1, &m.vbo);
    if (m.ibo && g.DeleteBuffers) g.DeleteBuffers(1, &m.ibo);
    if (m.vao && g.DeleteVertexArrays) g.DeleteVertexArrays(1, &m.vao);
    if (m.prog && g.DeleteProgram) g.DeleteProgram(m.prog);
    m.atlas = m.vbo = m.ibo = m.vao = m.prog = 0;
    m.iboQuads = 0;
    m.shelfX = m.shelfY = m.shelfH = 0;
    m.ready = false;
}

std::string MapRenderer::stats() const {
    const Impl& m = *impl_;
    char b[160];
    std::snprintf(b, sizeof b, "%d pieces in %d calls, %d pictures uploaded (%zu KB), %zu on the card", m.pieces, int(m.batches.size()),
                  m.uploads, m.uploadBytes / 1024, m.slots.size());
    return b;
}

}  // namespace glp
