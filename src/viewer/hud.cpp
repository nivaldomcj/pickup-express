#include "viewer/hud.h"

#include <stdexcept>
#include <vector>

#include "formats/files.h"
#include "formats/gti.h"
#include "viewer/gl.h"

namespace viewer {
namespace {

const char* kVs = R"(#version 330 core
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_colour;
uniform vec2 u_screen;
out vec2 v_uv;
out vec4 v_colour;
void main() {
    v_uv = a_uv;
    v_colour = a_colour;
    gl_Position = vec4(a_pos.x / u_screen.x * 2.0 - 1.0, 1.0 - a_pos.y / u_screen.y * 2.0, 0.0, 1.0);
}
)";

const char* kFs = R"(#version 330 core
in vec2 v_uv;
in vec4 v_colour;
uniform sampler2D u_tex;
out vec4 o_colour;
void main() { o_colour = texture(u_tex, v_uv) * v_colour; }
)";

uint32_t shader(uint32_t type, const char* src) {
    uint32_t s = gl::glCreateShader(type);
    gl::glShaderSource(s, 1, &src, nullptr);
    gl::glCompileShader(s);
    int ok = 0;
    gl::glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        gl::glGetShaderInfoLog(s, sizeof log, nullptr, log);
        throw std::runtime_error(std::string("hud shader: ") + log);
    }
    return s;
}

struct V {
    float x, y, u, v;
    uint8_t c[4];
};

}  // namespace

std::string to_latin1(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) { out += char(c); ++i; continue; }
        if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            const unsigned cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
            out += cp < 256 ? char(cp) : '?';
            i += 2;
            continue;
        }
        out += '?';
        ++i;
        while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i;
    }
    return out;
}

Hud::Hud(const std::filesystem::path& root, const std::string& font) {
    auto dir = pux::find_in_dir(root, "Fonts");
    auto file = dir ? pux::find_in_dir(*dir, font + ".fnt") : std::nullopt;
    if (!file) throw std::runtime_error("font not found: Fonts/" + font + ".fnt");
    font_ = pux::fnt::parse(pux::read_file(*file));
    for (const auto& g : font_.glyphs) {  // GtFont's texture group searches the font's folder
        if (!g || textures_.count(g->texture)) continue;
        Tex t;
        if (auto tf = pux::find_in_dir(*dir, g->texture + ".gti")) {
            const auto data = pux::read_file(*tf);
            const auto gf = pux::gti::parse(data, tf->string().c_str());
            if (const auto* img = pux::gti::pick(gf)) {
                const auto rgba = pux::gti::to_rgba(*img);
                t.w = int(rgba.width);
                t.h = int(rgba.height);
                gl::glGenTextures(1, &t.gl);
                gl::glBindTexture(GL_TEXTURE_2D, t.gl);
                gl::glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                gl::glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                                 rgba.pixels.data());
                gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
        }
        textures_[g->texture] = t;
    }
    const uint8_t white[4] = {255, 255, 255, 255};
    gl::glGenTextures(1, &white_);
    gl::glBindTexture(GL_TEXTURE_2D, white_);
    gl::glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    const uint32_t vs = shader(GL_VERTEX_SHADER, kVs), fs = shader(GL_FRAGMENT_SHADER, kFs);
    program_ = gl::glCreateProgram();
    gl::glAttachShader(program_, vs);
    gl::glAttachShader(program_, fs);
    gl::glLinkProgram(program_);
    gl::glDeleteShader(vs);
    gl::glDeleteShader(fs);
    u_screen_ = gl::glGetUniformLocation(program_, "u_screen");
    u_tex_ = gl::glGetUniformLocation(program_, "u_tex");

    gl::glGenVertexArrays(1, &vao_);
    gl::glBindVertexArray(vao_);
    gl::glGenBuffers(1, &vbo_);
    gl::glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    gl::glEnableVertexAttribArray(0);
    gl::glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(V), reinterpret_cast<void*>(offsetof(V, x)));
    gl::glEnableVertexAttribArray(1);
    gl::glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(V), reinterpret_cast<void*>(offsetof(V, u)));
    gl::glEnableVertexAttribArray(2);
    gl::glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(V), reinterpret_cast<void*>(offsetof(V, c)));
    gl::glBindVertexArray(0);
}

Hud::~Hud() {
    for (auto& [k, t] : textures_)
        if (t.gl) gl::glDeleteTextures(1, &t.gl);
    if (white_) gl::glDeleteTextures(1, &white_);
    if (vbo_) gl::glDeleteBuffers(1, &vbo_);
    if (vao_) gl::glDeleteVertexArrays(1, &vao_);
    if (program_) gl::glDeleteProgram(program_);
}

void Hud::draw(const std::string& text, float x, float y, float scale, int vw, int vh) {
    const auto quads = pux::fnt::layout(font_, text, x, y, scale);
    // one draw per texture (fonts use a single texture; the white one covers missing-glyph boxes)
    std::map<uint32_t, std::vector<V>> batches;
    for (const auto& q : quads) {
        uint32_t tex = white_;
        float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
        if (q.glyph) {
            const Tex& t = textures_[q.glyph->texture];
            if (!t.gl) continue;
            tex = t.gl;
            u0 = float(q.glyph->x) / float(t.w);
            v0 = float(q.glyph->y) / float(t.h);
            u1 = float(q.glyph->x + q.glyph->w) / float(t.w);
            v1 = float(q.glyph->y + q.glyph->h) / float(t.h);
        }
        const uint8_t c[4] = {uint8_t(q.colour >> 16), uint8_t(q.colour >> 8), uint8_t(q.colour), uint8_t(q.colour >> 24)};
        const V a{q.x, q.y, u0, v0, {c[0], c[1], c[2], c[3]}}, b{q.x + q.w, q.y, u1, v0, {c[0], c[1], c[2], c[3]}};
        const V d{q.x, q.y + q.h, u0, v1, {c[0], c[1], c[2], c[3]}}, e{q.x + q.w, q.y + q.h, u1, v1, {c[0], c[1], c[2], c[3]}};
        auto& vs = batches[tex];
        vs.insert(vs.end(), {a, b, d, b, e, d});
    }
    gl::glUseProgram(program_);
    gl::glUniform2f(u_screen_, float(vw), float(vh));
    gl::glUniform1i(u_tex_, 0);
    gl::glActiveTexture(GL_TEXTURE0);
    gl::glDisable(GL_DEPTH_TEST);
    gl::glEnable(GL_BLEND);
    gl::glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl::glBindVertexArray(vao_);
    gl::glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    for (const auto& [tex, vs] : batches) {
        gl::glBindTexture(GL_TEXTURE_2D, tex);
        gl::glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vs.size() * sizeof(V)), vs.data(), GL_STREAM_DRAW);
        gl::glDrawArrays(GL_TRIANGLES, 0, GLsizei(vs.size()));
    }
    gl::glBindVertexArray(0);
    gl::glDisable(GL_BLEND);
    gl::glEnable(GL_DEPTH_TEST);
}

}  // namespace viewer
