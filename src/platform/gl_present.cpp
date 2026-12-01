// (0.91.3) The final picture on the graphics card - see gl_present.h.
#include "platform/gl_present.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <cstring>
#include <string>
#include <vector>

#include "gfx/drawlist.h"
#include "platform/gl_draw.h"

#ifdef _WIN32
#define GLP_API __stdcall
#else
#define GLP_API
#endif

namespace glp {
namespace {

// The few OpenGL types and numbers used here (no GL header: the Windows cross-compiler has only 1.1's)
using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLbitfield = unsigned int;
using GLfloat = float;
using GLchar = char;
using GLubyte = unsigned char;
using GLboolean = unsigned char;

constexpr GLenum kTexture2D = 0x0DE1, kTexMinFilter = 0x2801, kTexMagFilter = 0x2800, kLinear = 0x2601, kNearest = 0x2600;
constexpr GLenum kWrapS = 0x2802, kWrapT = 0x2803, kClampToEdge = 0x812F, kRGBA8 = 0x8058, kBGRA = 0x80E1;
constexpr GLenum kUInt8888Rev = 0x8367, kColorBufferBit = 0x4000, kTriangleStrip = 0x0005;
constexpr GLenum kVertexShader = 0x8B31, kFragmentShader = 0x8B30, kCompileStatus = 0x8B81, kLinkStatus = 0x8B82;
constexpr GLenum kInfoLogLength = 0x8B84, kVendor = 0x1F00, kRenderer = 0x1F01, kVersion = 0x1F02, kUnpackAlignment = 0x0CF5;
constexpr GLenum kUnpackRowLength = 0x0CF2, kTexture0 = 0x84C0, kNoError = 0, kFramebuffer = 0x8D40, kScissorTest = 0x0C11;
constexpr GLenum kBlend = 0x0BE2, kDepthTest = 0x0B71, kCullFace = 0x0B44, kOne = 1, kSrcAlpha = 0x0302;

struct Gl {
    const GLubyte*(GLP_API* GetString)(GLenum);
    GLenum(GLP_API* GetError)();
    void(GLP_API* Viewport)(GLint, GLint, GLsizei, GLsizei);
    void(GLP_API* ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
    void(GLP_API* Clear)(GLbitfield);
    void(GLP_API* Disable)(GLenum);
    void(GLP_API* GenTextures)(GLsizei, GLuint*);
    void(GLP_API* DeleteTextures)(GLsizei, const GLuint*);
    void(GLP_API* BindTexture)(GLenum, GLuint);
    void(GLP_API* TexParameteri)(GLenum, GLenum, GLint);
    void(GLP_API* TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
    void(GLP_API* TexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*);
    void(GLP_API* PixelStorei)(GLenum, GLint);
    void(GLP_API* DrawArrays)(GLenum, GLint, GLsizei);
    void(GLP_API* ActiveTexture)(GLenum);
    GLuint(GLP_API* CreateShader)(GLenum);
    void(GLP_API* ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
    void(GLP_API* CompileShader)(GLuint);
    void(GLP_API* GetShaderiv)(GLuint, GLenum, GLint*);
    void(GLP_API* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
    void(GLP_API* DeleteShader)(GLuint);
    GLuint(GLP_API* CreateProgram)();
    void(GLP_API* AttachShader)(GLuint, GLuint);
    void(GLP_API* LinkProgram)(GLuint);
    void(GLP_API* GetProgramiv)(GLuint, GLenum, GLint*);
    void(GLP_API* GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
    void(GLP_API* UseProgram)(GLuint);
    void(GLP_API* DeleteProgram)(GLuint);
    GLint(GLP_API* GetUniformLocation)(GLuint, const GLchar*);
    void(GLP_API* Uniform1i)(GLint, GLint);
    void(GLP_API* Uniform2f)(GLint, GLfloat, GLfloat);
    void(GLP_API* GenVertexArrays)(GLsizei, GLuint*);
    void(GLP_API* BindVertexArray)(GLuint);
    void(GLP_API* DeleteVertexArrays)(GLsizei, const GLuint*);
    void(GLP_API* BindFramebuffer)(GLenum, GLuint);
    void(GLP_API* Enable)(GLenum);
    void(GLP_API* BlendFunc)(GLenum, GLenum);
    void(GLP_API* ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);  // (tests; may be missing)
    void(GLP_API* Finish)();
};

// A quad over the viewport, made from the vertex number (no vertex buffer). Row 0 of the texture is the
// picture's top.
const char* kVertex = R"(#version 330 core
out vec2 uv;
void main() {
    vec2 p = vec2((gl_VertexID & 1) != 0 ? 1.0 : 0.0, (gl_VertexID & 2) != 0 ? 1.0 : 0.0);
    uv = vec2(p.x, 1.0 - p.y);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// mode 0: one texel per pixel / a whole-number enlargement (square pixels, the texture's nearest filter);
// mode 1: Catmull-Rom bicubic in 9 bilinear reads (the texture's linear filter) - sharp, no blocks.
const char* kFragment = R"(#version 330 core
uniform sampler2D tex;
uniform vec2 texSize;
uniform int mode;
uniform int layered;
in vec2 uv;
out vec4 color;
vec3 catmullRom(vec2 p) {
    vec2 s = p * texSize;
    vec2 t1 = floor(s - 0.5) + 0.5;
    vec2 f = s - t1;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 t0 = (t1 - 1.0) / texSize;
    vec2 t3 = (t1 + 2.0) / texSize;
    vec2 t12 = (t1 + w2 / w12) / texSize;
    vec3 r = vec3(0.0);
    r += texture(tex, vec2(t0.x, t0.y)).rgb * w0.x * w0.y;
    r += texture(tex, vec2(t12.x, t0.y)).rgb * w12.x * w0.y;
    r += texture(tex, vec2(t3.x, t0.y)).rgb * w3.x * w0.y;
    r += texture(tex, vec2(t0.x, t12.y)).rgb * w0.x * w12.y;
    r += texture(tex, vec2(t12.x, t12.y)).rgb * w12.x * w12.y;
    r += texture(tex, vec2(t3.x, t12.y)).rgb * w3.x * w12.y;
    r += texture(tex, vec2(t0.x, t3.y)).rgb * w0.x * w3.y;
    r += texture(tex, vec2(t12.x, t3.y)).rgb * w12.x * w3.y;
    r += texture(tex, vec2(t3.x, t3.y)).rgb * w3.x * w3.y;
    return clamp(r, 0.0, 1.0);
}
void main() {
    vec4 t = texture(tex, uv);
    vec3 c = mode == 1 ? catmullRom(uv) : t.rgb;
    // (0.91.4) over the map: the picture is premultiplied, its alpha byte is how much of the map still shows (blended
    // ONE, SRC_ALPHA)
    if (layered != 0) color = vec4(min(c, vec3(1.0 - t.a)), t.a);
    else color = vec4(c, 1.0);
}
)";

}  // namespace

struct Presenter::Impl {
    Gl gl{};
    bool ready = false;
    GLuint prog = 0, vao = 0;
    GLuint tex[2] = {0, 0};  // two in turn: the next picture never waits for the card to finish drawing the last one
    int cur = 0;
    GLint uTex = -1, uSize = -1, uMode = -1, uLayered = -1;
    std::unique_ptr<MapRenderer> map;  // (0.91.4)
    const dl::DrawList* underlay = nullptr;
    bool layered = false;  // the last picture went over a map
    bool wholeNext = false, whole = false;  // (0.91.5) the next / the last frame: the list was the whole picture
    int tw = 0, th = 0;  // the textures' size
    int x = 0, y = 0, w = 0, h = 0, mode = 0;  // where the last picture went, and how
    std::string info;

    template <class F>
    bool load(GetProc get, F& f, const char* name, std::string& missing) {
        f = reinterpret_cast<F>(get(name));
        if (!f) missing += std::string(missing.empty() ? "" : ", ") + name;
        return f != nullptr;
    }
    GLuint shader(GLenum kind, const char* src, std::string& why) {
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
            why = std::string(kind == kVertexShader ? "vertex" : "fragment") + " shader: " + log.c_str();
            gl.DeleteShader(s);
            return 0;
        }
        return s;
    }
};

Presenter::Presenter() : impl_(new Impl()) {}
Presenter::~Presenter() { delete impl_; }
bool Presenter::ready() const { return impl_->ready; }
const std::string& Presenter::info() const { return impl_->info; }
int Presenter::lastMode() const { return impl_->mode; }

bool Presenter::init(GetProc get, std::string& why) {
    Impl& m = *impl_;
    Gl& g = m.gl;
    std::string missing;
    m.load(get, g.GetString, "glGetString", missing);
    m.load(get, g.GetError, "glGetError", missing);
    m.load(get, g.Viewport, "glViewport", missing);
    m.load(get, g.ClearColor, "glClearColor", missing);
    m.load(get, g.Clear, "glClear", missing);
    m.load(get, g.Disable, "glDisable", missing);
    m.load(get, g.GenTextures, "glGenTextures", missing);
    m.load(get, g.DeleteTextures, "glDeleteTextures", missing);
    m.load(get, g.BindTexture, "glBindTexture", missing);
    m.load(get, g.TexParameteri, "glTexParameteri", missing);
    m.load(get, g.TexImage2D, "glTexImage2D", missing);
    m.load(get, g.TexSubImage2D, "glTexSubImage2D", missing);
    m.load(get, g.PixelStorei, "glPixelStorei", missing);
    m.load(get, g.DrawArrays, "glDrawArrays", missing);
    m.load(get, g.ActiveTexture, "glActiveTexture", missing);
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
    m.load(get, g.Uniform2f, "glUniform2f", missing);
    m.load(get, g.GenVertexArrays, "glGenVertexArrays", missing);
    m.load(get, g.BindVertexArray, "glBindVertexArray", missing);
    m.load(get, g.DeleteVertexArrays, "glDeleteVertexArrays", missing);
    m.load(get, g.BindFramebuffer, "glBindFramebuffer", missing);
    m.load(get, g.Enable, "glEnable", missing);
    m.load(get, g.BlendFunc, "glBlendFunc", missing);
    {
        std::string optional;
        m.load(get, g.ReadPixels, "glReadPixels", optional);
        m.load(get, g.Finish, "glFinish", optional);
    }
    if (!missing.empty()) {
        why = "missing OpenGL functions: " + missing;
        return false;
    }
    auto str = [&](GLenum e) {
        const GLubyte* s = g.GetString(e);
        return s ? std::string(reinterpret_cast<const char*>(s)) : std::string("?");
    };
    m.info = "OpenGL " + str(kVersion) + " - " + str(kRenderer) + " (" + str(kVendor) + ")";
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
        why = std::string("link: ") + log.c_str();
        g.DeleteProgram(m.prog);
        m.prog = 0;
        return false;
    }
    m.uTex = g.GetUniformLocation(m.prog, "tex");
    m.uSize = g.GetUniformLocation(m.prog, "texSize");
    m.uMode = g.GetUniformLocation(m.prog, "mode");
    m.uLayered = g.GetUniformLocation(m.prog, "layered");
    g.GenVertexArrays(1, &m.vao);
    g.GenTextures(2, m.tex);
    const GLenum err = g.GetError();
    if (err != kNoError || !m.vao || !m.tex[0] || !m.tex[1]) {
        char b[64];
        std::snprintf(b, sizeof b, "GL error 0x%04X while setting up", err);
        why = b;
        shutdown();
        return false;
    }
    m.ready = true;
    return true;
}

bool Presenter::draw(const uint32_t* px, int w, int h, int dw, int dh, int x, int y, int destW, int destH) {
    Impl& m = *impl_;
    if (!m.ready || !px || w <= 0 || h <= 0 || dw <= 0 || dh <= 0) return m.ready;
    Gl& g = m.gl;
    if (m.wholeNext && m.underlay && m.map && m.map->ready()) {  // (0.91.5) the list is the whole picture: nothing to upload
        m.wholeNext = false;
        m.x = x, m.y = y, m.w = destW, m.h = destH;
        m.mode = destW == w && destH == h ? 0 : (destW % w == 0 && destH % h == 0 && destW / w == destH / h) ? 1 : 2;
        const dl::DrawList* under = m.underlay;
        m.underlay = nullptr;
        m.layered = true;
        m.whole = true;
        return paint(dw, dh, under);
    }
    m.wholeNext = false;
    m.whole = false;
    g.PixelStorei(kUnpackAlignment, 4);
    g.PixelStorei(kUnpackRowLength, 0);
    // the canvas's 0x00RRGGBB words are B, G, R, 0 in memory: BGRA bytes (the fast upload on every driver)
    if (w != m.tw || h != m.th) {
        for (int i = 0; i < 2; ++i) {
            g.BindTexture(kTexture2D, m.tex[i]);
            g.TexImage2D(kTexture2D, 0, GLint(kRGBA8), w, h, 0, kBGRA, kUInt8888Rev, px);
            g.TexParameteri(kTexture2D, kWrapS, GLint(kClampToEdge));
            g.TexParameteri(kTexture2D, kWrapT, GLint(kClampToEdge));
        }
        m.tw = w;
        m.th = h;
    } else {
        m.cur ^= 1;
        g.BindTexture(kTexture2D, m.tex[m.cur]);
        g.TexSubImage2D(kTexture2D, 0, 0, 0, w, h, kBGRA, kUInt8888Rev, px);
    }
    m.x = x;
    m.y = y;
    m.w = destW;
    m.h = destH;
    // pixel for pixel, or a whole-number enlargement: square pixels; anything else: bicubic
    m.mode = destW == w && destH == h ? 0 : (destW % w == 0 && destH % h == 0 && destW / w == destH / h) ? 1 : 2;
    const dl::DrawList* under = m.underlay;
    m.underlay = nullptr;
    m.layered = under && m.map && m.map->ready();
    return paint(dw, dh, under);
}

bool Presenter::redraw(int dw, int dh) { return paint(dw, dh, nullptr); }

// the window: black, the map (drawn from the list, or the last one again), the picture
bool Presenter::paint(int dw, int dh, const dl::DrawList* under) {
    Impl& m = *impl_;
    if (!m.ready || (m.tw <= 0 && !m.whole)) return m.ready;
    Gl& g = m.gl;
    g.BindFramebuffer(kFramebuffer, 0);
    g.Disable(kScissorTest);
    g.Disable(kBlend);
    g.Disable(kDepthTest);
    g.Disable(kCullFace);
    g.Viewport(0, 0, dw, dh);
    g.ClearColor(0.f, 0.f, 0.f, 1.f);
    g.Clear(kColorBufferBit);
    if (m.layered) {  // (0.91.4) the map first, at the window's own pixels
        const bool ok = under ? m.map->draw(*under, dw, dh, m.x, m.y, m.w, m.h) : m.map->redraw(dw, dh);
        if (!ok) {  // (this one picture goes without its map; the next frames draw the map on the processor)
            std::fprintf(stderr, "gl_present: the map failed - the processor draws it from here on\n");
            m.map->shutdown();
            m.layered = false;
        }
        g.Viewport(0, 0, dw, dh);
        g.Disable(kScissorTest);
        g.Disable(kDepthTest);
        g.Disable(kCullFace);
    }
    if (m.whole) {  // (0.91.5) the list was the whole picture
        const GLenum err = g.GetError();
        if (err != kNoError) {
            std::fprintf(stderr, "gl_present: GL error 0x%04X\n", err);
            return false;
        }
        return true;  // (a map that failed: this frame is lost, the next ones are the processor's)
    }
    if (m.layered) {
        g.Enable(kBlend);
        g.BlendFunc(kOne, kSrcAlpha);
    } else {
        g.Disable(kBlend);
    }
    g.Viewport(m.x, dh - m.y - m.h, m.w, m.h);  // (GL counts rows from the bottom)
    g.UseProgram(m.prog);
    g.ActiveTexture(kTexture0);
    g.BindTexture(kTexture2D, m.tex[m.cur]);
    const GLint f = GLint(m.mode == 2 ? kLinear : kNearest);
    g.TexParameteri(kTexture2D, kTexMinFilter, f);
    g.TexParameteri(kTexture2D, kTexMagFilter, f);
    g.Uniform1i(m.uTex, 0);
    g.Uniform2f(m.uSize, GLfloat(m.tw), GLfloat(m.th));
    g.Uniform1i(m.uMode, m.mode == 2 ? 1 : 0);
    g.Uniform1i(m.uLayered, m.layered ? 1 : 0);
    g.BindVertexArray(m.vao);
    g.DrawArrays(kTriangleStrip, 0, 4);
    g.BindVertexArray(0);
    g.Disable(kBlend);
    const GLenum err = g.GetError();
    if (err != kNoError) {
        std::fprintf(stderr, "gl_present: GL error 0x%04X\n", err);
        return false;
    }
    return true;
}

bool Presenter::initMap(GetProc get, std::string& why) {
    Impl& m = *impl_;
    if (!m.ready) {
        why = "no picture path";
        return false;
    }
    if (std::getenv("TI4_NOGPUMAP")) {  // (test only: the map stays the processor's)
        why = "TI4_NOGPUMAP";
        return false;
    }
    m.map.reset(new MapRenderer());
    if (m.map->init(get, why)) return true;
    m.map.reset();
    return false;
}
bool Presenter::mapReady() const { return impl_->map && impl_->map->ready(); }
void Presenter::setUnderlay(const dl::DrawList* l, bool whole) {
    impl_->underlay = l;
    impl_->wholeNext = l && whole;
}
std::string Presenter::mapStats() const { return impl_->map ? impl_->map->stats() : std::string("no map renderer"); }

bool Presenter::testMap(const dl::DrawList& l, int dw, int dh, std::vector<uint32_t>& out) {
    Impl& m = *impl_;
    if (!m.map || !m.map->ready() || !m.gl.ReadPixels || !m.gl.Finish || l.w > dw || l.h > dh) return false;
    Gl& g = m.gl;
    g.BindFramebuffer(kFramebuffer, 0);
    g.Disable(kScissorTest);
    g.Disable(kBlend);
    g.Viewport(0, 0, dw, dh);
    g.ClearColor(0.f, 0.f, 0.f, 1.f);
    g.Clear(kColorBufferBit);
    if (!m.map->draw(l, dw, dh, 0, 0, l.w, l.h)) return false;
    g.Finish();
    std::vector<uint32_t> rows(size_t(l.w) * size_t(l.h));
    g.PixelStorei(0x0D05 /*PACK_ALIGNMENT*/, 4);
    g.ReadPixels(0, dh - l.h, l.w, l.h, kBGRA, kUInt8888Rev, rows.data());
    out.resize(rows.size());
    for (int y = 0; y < l.h; ++y)
        for (int x = 0; x < l.w; ++x) out[size_t(y) * size_t(l.w) + size_t(x)] = rows[size_t(l.h - 1 - y) * size_t(l.w) + size_t(x)] & 0xFFFFFFu;
    g.Disable(kBlend);
    return g.GetError() == kNoError;
}

void Presenter::shutdown() {
    Impl& m = *impl_;
    Gl& g = m.gl;
    if (m.map) {
        m.map->shutdown();
        m.map.reset();
    }
    m.layered = false;
    if (m.tex[0] && g.DeleteTextures) g.DeleteTextures(2, m.tex);
    if (m.vao && g.DeleteVertexArrays) g.DeleteVertexArrays(1, &m.vao);
    if (m.prog && g.DeleteProgram) g.DeleteProgram(m.prog);
    m.tex[0] = m.tex[1] = m.vao = m.prog = 0;
    m.tw = m.th = 0;
    m.ready = false;
}

}  // namespace glp
