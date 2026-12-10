// gtgl_webgl.h: OpenGL 1.x as gtgl.cpp uses it, on WebGL2 (ROADMAP 10.7.2).
#if defined(__EMSCRIPTEN__)
#include "render/gtgl_webgl.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace pux::render::webgl {

namespace {

// OpenGL 1.x names that OpenGL ES 3.0 lacks.
constexpr GLenum kLighting = 0x0B50, kFog = 0x0B60, kVertexArray = 0x8074, kColorArray = 0x8076, kTexCoordArray = 0x8078,
                 kModelview = 0x1700, kProjection = 0x1701, kFlat = 0x1D00, kBgra = 0x80E1, kUshort4444Rev = 0x8365,
                 kGenerateMipmap = 0x8191, kTextureEnvMode = 0x2200, kModulate = 0x2100;

void warn_once(const char* what, unsigned v) {
    static std::unordered_map<std::string_view, bool> seen;
    if (seen[what]) return;
    seen[what] = true;
    std::fprintf(stderr, "gtgl (WebGL2): %s 0x%x not written\n", what, v);
}

// ---- the fixed-function state gtgl.cpp sets

struct Array {
    bool on = false;
    GLint size = 4;
    GLenum type = GL_FLOAT;
    GLsizei stride = 0;
    const char* p = nullptr;
};
Array g_vertex, g_color, g_texcoord;
bool g_texture_2d = false, g_flat = false;

struct Matrix {
    float m[16];  // column-major, as GL
};
Matrix identity() {
    Matrix r{};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}
Matrix g_projection = identity(), g_modelview = identity();
Matrix* g_current = &g_modelview;

Matrix multiply(const Matrix& a, const Matrix& b) {  // a * b
    Matrix r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    return r;
}

GLint g_unpack_row_length = 0, g_unpack_alignment = 4, g_pack_alignment = 4;

struct Texture {
    GLsizei w = 0, h = 0;  // level 0
    bool generate_mipmap = false;
};
std::unordered_map<GLuint, Texture> g_textures;
GLuint g_bound = 0;

// ---- the shader, the stream buffer

const char* const kVertexShader = R"(#version 300 es
in vec4 a_pos;
in vec4 a_col;
in vec2 a_uv;
uniform mat4 u_mvp;
out vec4 v_col;
flat out vec4 v_flat;
out vec2 v_uv;
void main() {
    gl_Position = u_mvp * a_pos;
    gl_PointSize = 1.0;
    v_col = a_col;
    v_flat = a_col;
    v_uv = a_uv;
}
)";
// GL_MODULATE: the vertex colour times the texel; a texture without alpha samples alpha 1.
// GL_FLAT: the colour of the triangle's last vertex, OpenGL's and WebGL's provoking vertex.
const char* const kFragmentShader = R"(#version 300 es
precision highp float;
in vec4 v_col;
flat in vec4 v_flat;
in vec2 v_uv;
uniform int u_flat;
uniform int u_tex;
uniform sampler2D u_s;
out vec4 o;
void main() {
    vec4 c = u_flat != 0 ? v_flat : v_col;
    if (u_tex != 0) c *= texture(u_s, v_uv);
    o = c;
}
)";

GLuint g_program = 0, g_vao = 0, g_vbo = 0, g_fbo = 0;
GLint g_u_mvp = -1, g_u_flat = -1, g_u_tex = -1, g_u_s = -1;
constexpr GLuint kPos = 0, kCol = 1, kUv = 2;

GLuint compile(GLenum kind, const char* src) {
    const GLuint s = ::glCreateShader(kind);
    ::glShaderSource(s, 1, &src, nullptr);
    ::glCompileShader(s);
    GLint ok = 0;
    ::glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        ::glGetShaderInfoLog(s, sizeof log, nullptr, log);
        std::fprintf(stderr, "gtgl (WebGL2): shader: %s\n", log);
    }
    return s;
}

void setup() {
    if (g_program) return;
    g_program = ::glCreateProgram();
    const GLuint vs = compile(GL_VERTEX_SHADER, kVertexShader), fs = compile(GL_FRAGMENT_SHADER, kFragmentShader);
    ::glAttachShader(g_program, vs);
    ::glAttachShader(g_program, fs);
    ::glBindAttribLocation(g_program, kPos, "a_pos");
    ::glBindAttribLocation(g_program, kCol, "a_col");
    ::glBindAttribLocation(g_program, kUv, "a_uv");
    ::glLinkProgram(g_program);
    GLint ok = 0;
    ::glGetProgramiv(g_program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        ::glGetProgramInfoLog(g_program, sizeof log, nullptr, log);
        std::fprintf(stderr, "gtgl (WebGL2): program: %s\n", log);
    }
    ::glDeleteShader(vs);
    ::glDeleteShader(fs);
    g_u_mvp = ::glGetUniformLocation(g_program, "u_mvp");
    g_u_flat = ::glGetUniformLocation(g_program, "u_flat");
    g_u_tex = ::glGetUniformLocation(g_program, "u_tex");
    g_u_s = ::glGetUniformLocation(g_program, "u_s");
    ::glGenVertexArrays(1, &g_vao);
    ::glGenBuffers(1, &g_vbo);
    ::glUseProgram(g_program);
    ::glUniform1i(g_u_s, 0);
    // What gtgl.cpp leaves as it is: the driver's defaults there, WebGL's here.
    ::glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    ::glPixelStorei(GL_PACK_ALIGNMENT, 1);
}

int type_size(GLenum t) { return t == GL_FLOAT ? 4 : t == GL_UNSIGNED_BYTE || t == GL_BYTE ? 1 : t == GL_SHORT || t == GL_UNSIGNED_SHORT ? 2 : 4; }

// ---- textures: whatever gtgl.cpp uploads, as RGBA8

inline uint8_t x4(unsigned v) { return uint8_t(v * 17); }                 // 4 bits to 8: bit replication
inline uint8_t x5(unsigned v) { return uint8_t((v << 3) | (v >> 2)); }    // 5 bits
inline uint8_t x6(unsigned v) { return uint8_t((v << 2) | (v >> 4)); }    // 6 bits

// The w x h pixels at src (GL_UNPACK_ROW_LENGTH and _ALIGNMENT as gtgl.cpp set
// them), as RGBA bytes; alpha 255 where the internal format has none.
bool to_rgba(const void* src, GLsizei w, GLsizei h, GLenum format, GLenum type, bool opaque, std::vector<uint8_t>& out) {
    int bytes;
    if (format == kBgra && type == GL_UNSIGNED_BYTE) bytes = 4;
    else if (format == kBgra && type == kUshort4444Rev) bytes = 2;
    else if (format == GL_RGB && type == GL_UNSIGNED_SHORT_5_6_5) bytes = 2;
    else if (format == GL_RGBA && type == GL_UNSIGNED_BYTE) bytes = 4;
    else {
        warn_once("glTexImage2D format", format << 16 | type);
        return false;
    }
    const size_t row_px = size_t(g_unpack_row_length > 0 ? g_unpack_row_length : w);
    const size_t a = size_t(g_unpack_alignment);
    const size_t pitch = (row_px * size_t(bytes) + a - 1) / a * a;
    out.resize(size_t(w) * size_t(h) * 4);
    for (GLsizei y = 0; y < h; ++y) {
        const auto* s = static_cast<const uint8_t*>(src) + size_t(y) * pitch;
        uint8_t* d = &out[size_t(y) * size_t(w) * 4];
        for (GLsizei x = 0; x < w; ++x, d += 4) {
            if (bytes == 4 && format == kBgra) {
                d[0] = s[x * 4 + 2], d[1] = s[x * 4 + 1], d[2] = s[x * 4], d[3] = s[x * 4 + 3];
            } else if (bytes == 4) {
                std::memcpy(d, s + x * 4, 4);
            } else {
                const unsigned v = unsigned(s[x * 2]) | unsigned(s[x * 2 + 1]) << 8;
                if (type == kUshort4444Rev) d[0] = x4((v >> 8) & 15), d[1] = x4((v >> 4) & 15), d[2] = x4(v & 15), d[3] = x4(v >> 12);
                else d[0] = x5(v >> 11), d[1] = x6((v >> 5) & 63), d[2] = x5(v & 31), d[3] = 255;
            }
            if (opaque) d[3] = 255;
        }
    }
    return true;
}

}  // namespace

void glBindTexture(GLenum target, GLuint texture) {
    g_bound = texture;
    ::glBindTexture(target, texture);
}
void glBlendFunc(GLenum s, GLenum d) { ::glBlendFunc(s, d); }
void glClear(GLbitfield mask) { ::glClear(mask); }
void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a) { ::glClearColor(r, g, b, a); }
void glClearDepth(double d) { ::glClearDepthf(float(d)); }
void glColorPointer(GLint size, GLenum type, GLsizei stride, const void* p) {
    g_color.size = size, g_color.type = type, g_color.stride = stride, g_color.p = static_cast<const char*>(p);
}
void glCopyTexSubImage2D(GLenum target, GLint level, GLint xo, GLint yo, GLint x, GLint y, GLsizei w, GLsizei h) {
    ::glCopyTexSubImage2D(target, level, xo, yo, x, y, w, h);
}
void glDeleteTextures(GLsizei n, const GLuint* t) {
    for (GLsizei i = 0; i < n; ++i) g_textures.erase(t[i]);
    ::glDeleteTextures(n, t);
}
void glDepthFunc(GLenum f) { ::glDepthFunc(f); }
void glDepthMask(GLboolean m) { ::glDepthMask(m); }
void glDisable(GLenum cap) {
    if (cap == GL_TEXTURE_2D) g_texture_2d = false;
    else if (cap != kLighting && cap != kFog) ::glDisable(cap);
}
void glEnable(GLenum cap) {
    if (cap == GL_TEXTURE_2D) g_texture_2d = true;
    else if (cap == kLighting || cap == kFog) warn_once("glEnable", cap);
    else ::glEnable(cap);
}
void glDisableClientState(GLenum array) {
    if (array == kVertexArray) g_vertex.on = false;
    else if (array == kColorArray) g_color.on = false;
    else if (array == kTexCoordArray) g_texcoord.on = false;
}
void glEnableClientState(GLenum array) {
    if (array == kVertexArray) g_vertex.on = true;
    else if (array == kColorArray) g_color.on = true;
    else if (array == kTexCoordArray) g_texcoord.on = true;
}

// The vertices first..first+count of the client arrays, as one upload of the
// bytes they span (gtgl.cpp's three arrays interleave in one batch).
void glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    if (!g_vertex.on || count <= 0) return;
    setup();
    const bool textured = g_texture_2d && g_texcoord.on;
    Array* arrays[3] = {&g_vertex, g_color.on ? &g_color : nullptr, textured ? &g_texcoord : nullptr};
    const char* lo = nullptr;
    const char* hi = nullptr;
    const char* base[3] = {};
    GLsizei stride[3] = {};
    for (int i = 0; i < 3; ++i) {
        const Array* a = arrays[i];
        if (!a) continue;
        stride[i] = a->stride ? a->stride : GLsizei(a->size * type_size(a->type));
        base[i] = a->p + size_t(first) * size_t(stride[i]);
        const char* end = base[i] + size_t(count - 1) * size_t(stride[i]) + size_t(a->size * type_size(a->type));
        if (!lo || base[i] < lo) lo = base[i];
        if (!hi || end > hi) hi = end;
    }
    ::glUseProgram(g_program);
    ::glBindVertexArray(g_vao);
    ::glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    ::glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(hi - lo), lo, GL_STREAM_DRAW);
    const GLuint loc[3] = {kPos, kCol, kUv};
    for (int i = 0; i < 3; ++i) {
        if (!arrays[i]) {
            ::glDisableVertexAttribArray(loc[i]);
            continue;
        }
        ::glEnableVertexAttribArray(loc[i]);
        ::glVertexAttribPointer(loc[i], arrays[i]->size, arrays[i]->type, arrays[i]->type == GL_UNSIGNED_BYTE, stride[i],
                                reinterpret_cast<const void*>(base[i] - lo));
    }
    if (!arrays[1]) ::glVertexAttrib4f(kCol, 1, 1, 1, 1);  // the current colour: white
    const Matrix mvp = multiply(g_projection, g_modelview);
    ::glUniformMatrix4fv(g_u_mvp, 1, GL_FALSE, mvp.m);
    ::glUniform1i(g_u_flat, g_flat);
    ::glUniform1i(g_u_tex, textured);
    ::glActiveTexture(GL_TEXTURE0);
    ::glDrawArrays(mode, 0, count);
}

void glGenTextures(GLsizei n, GLuint* t) { ::glGenTextures(n, t); }
GLenum glGetError() { return ::glGetError(); }
const GLubyte* glGetString(GLenum name) { return ::glGetString(name); }

// The bound texture's level 0 as BGRA bytes (ReadScreen's copy of the frame
// shown): through a framebuffer, as WebGL reads no texture directly.
void glGetTexImage(GLenum, GLint level, GLenum format, GLenum type, void* pixels) {
    const Texture& t = g_textures[g_bound];
    if (level != 0 || format != kBgra || type != GL_UNSIGNED_BYTE || t.w <= 0) {
        warn_once("glGetTexImage format", format);
        return;
    }
    if (!g_fbo) ::glGenFramebuffers(1, &g_fbo);
    ::glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
    ::glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_bound, 0);
    std::vector<uint8_t> rgba(size_t(t.w) * size_t(t.h) * 4);
    ::glReadPixels(0, 0, t.w, t.h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    ::glBindFramebuffer(GL_FRAMEBUFFER, 0);
    auto* d = static_cast<uint8_t*>(pixels);
    for (size_t i = 0; i < rgba.size(); i += 4) d[i] = rgba[i + 2], d[i + 1] = rgba[i + 1], d[i + 2] = rgba[i], d[i + 3] = rgba[i + 3];
}

void glLoadIdentity() { *g_current = identity(); }
void glMatrixMode(GLenum mode) {
    if (mode == kProjection) g_current = &g_projection;
    else if (mode == kModelview) g_current = &g_modelview;
    else warn_once("glMatrixMode", mode);
}
void glOrtho(double l, double r, double b, double t, double n, double f) {
    Matrix o{};
    o.m[0] = float(2.0 / (r - l));
    o.m[5] = float(2.0 / (t - b));
    o.m[10] = float(-2.0 / (f - n));
    o.m[12] = float(-(r + l) / (r - l));
    o.m[13] = float(-(t + b) / (t - b));
    o.m[14] = float(-(f + n) / (f - n));
    o.m[15] = 1.0f;
    *g_current = multiply(*g_current, o);
}
void glPixelStorei(GLenum name, GLint v) {
    if (name == GL_UNPACK_ROW_LENGTH) g_unpack_row_length = v;
    else if (name == GL_UNPACK_ALIGNMENT) g_unpack_alignment = v;
    else if (name == GL_PACK_ALIGNMENT) g_pack_alignment = v;
    else warn_once("glPixelStorei", name);
}
void glReadBuffer(GLenum mode) { ::glReadBuffer(mode); }

// Read as RGBA and handed back as BGRA rows (GL_PACK_ALIGNMENT as set).
void glReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void* pixels) {
    if (format != kBgra || type != GL_UNSIGNED_BYTE) {
        warn_once("glReadPixels format", format);
        return;
    }
    std::vector<uint8_t> rgba(size_t(w) * size_t(h) * 4);
    ::glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    const size_t a = size_t(g_pack_alignment > 0 ? g_pack_alignment : 1);
    const size_t pitch = (size_t(w) * 4 + a - 1) / a * a;
    for (GLsizei r = 0; r < h; ++r) {
        const uint8_t* s = &rgba[size_t(r) * size_t(w) * 4];
        uint8_t* d = static_cast<uint8_t*>(pixels) + size_t(r) * pitch;
        for (GLsizei i = 0; i < w; ++i) d[i * 4] = s[i * 4 + 2], d[i * 4 + 1] = s[i * 4 + 1], d[i * 4 + 2] = s[i * 4], d[i * 4 + 3] = s[i * 4 + 3];
    }
}

void glShadeModel(GLenum mode) { g_flat = mode == kFlat; }
void glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const void* p) {
    g_texcoord.size = size, g_texcoord.type = type, g_texcoord.stride = stride, g_texcoord.p = static_cast<const char*>(p);
}
void glTexEnvi(GLenum, GLenum name, GLint v) {
    if (name != kTextureEnvMode || v != GLint(kModulate)) warn_once("glTexEnvi", unsigned(v));
}

// Every upload becomes RGBA8, but an RGB8 texture allocated without pixels (the
// frame's copy, Upscale): glCopyTexSubImage2D needs a format the canvas has.
void glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint, GLenum format, GLenum type, const void* pixels) {
    Texture& t = g_textures[g_bound];
    if (level == 0) t.w = w, t.h = h;
    const bool opaque = internal == GL_RGB8 || internal == GL_RGB;
    if (!pixels) {
        if (opaque) ::glTexImage2D(target, level, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        else ::glTexImage2D(target, level, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        return;
    }
    static std::vector<uint8_t> rgba;
    if (!to_rgba(pixels, w, h, format, type, opaque, rgba)) return;
    ::glTexImage2D(target, level, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    if (level == 0 && t.generate_mipmap) ::glGenerateMipmap(target);
}
void glTexParameteri(GLenum target, GLenum name, GLint v) {
    if (name == kGenerateMipmap) g_textures[g_bound].generate_mipmap = v != 0;
    else ::glTexParameteri(target, name, v);
}
void glVertexPointer(GLint size, GLenum type, GLsizei stride, const void* p) {
    g_vertex.size = size, g_vertex.type = type, g_vertex.stride = stride, g_vertex.p = static_cast<const char*>(p);
}
void glViewport(GLint x, GLint y, GLsizei w, GLsizei h) { ::glViewport(x, y, w, h); }

}  // namespace pux::render::webgl
#endif
