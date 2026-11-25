#include "viewer/scene_gpu.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "formats/files.h"
#include "formats/gti.h"
#include "formats/reader.h"
#include "viewer/gl.h"

namespace viewer {
namespace fs = std::filesystem;

namespace {

struct GpuVertex {
    float pos[3];
    float uv[2];
    uint8_t colour[4];
};

const char* kVertexShader = R"(#version 330 core
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_colour;
uniform mat4 u_mvp;
out vec2 v_uv;
out vec4 v_colour;
void main() {
    v_uv = a_uv;
    v_colour = a_colour;
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
)";

// texture x vertex paint (baked lighting); alpha textures are alpha-tested
const char* kFragmentShader = R"(#version 330 core
in vec2 v_uv;
in vec4 v_colour;
uniform sampler2D u_tex;
uniform int u_has_tex;
uniform int u_light;
out vec4 o_colour;
void main() {
    vec4 c = (u_has_tex != 0) ? texture(u_tex, v_uv) : vec4(1.0);
    vec4 shade = (u_light != 0 || u_has_tex == 0) ? v_colour : vec4(1.0);
    c *= shade;
    if (c.a < 0.5) discard;
    o_colour = vec4(c.rgb, 1.0);
}
)";

uint32_t compile(uint32_t type, const char* src) {
    uint32_t s = gl::glCreateShader(type);
    gl::glShaderSource(s, 1, &src, nullptr);
    gl::glCompileShader(s);
    int ok = 0;
    gl::glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        gl::glGetShaderInfoLog(s, sizeof log, nullptr, log);
        throw std::runtime_error(std::string("shader: ") + log);
    }
    return s;
}

uint32_t link_program() {
    uint32_t vs = compile(GL_VERTEX_SHADER, kVertexShader);
    uint32_t fs_ = compile(GL_FRAGMENT_SHADER, kFragmentShader);
    uint32_t p = gl::glCreateProgram();
    gl::glAttachShader(p, vs);
    gl::glAttachShader(p, fs_);
    gl::glLinkProgram(p);
    gl::glDeleteShader(vs);
    gl::glDeleteShader(fs_);
    int ok = 0;
    gl::glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        gl::glGetProgramInfoLog(p, sizeof log, nullptr, log);
        throw std::runtime_error(std::string("link: ") + log);
    }
    return p;
}

uint8_t to_byte(float v) { return uint8_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

}  // namespace

SceneGpu::SceneGpu(const fs::path& disc_root, const fs::path& scene_path) {
    // Texture search like Pickup.exe (docs/formats/ccf.md#textures)
    const fs::path dir = scene_path.parent_path();
    search_.push_back(dir);
    if (auto t = pux::find_in_dir(dir, "Textures")) search_.push_back(*t);
    if (auto t = pux::find_path(disc_root, "General/Textures")) search_.push_back(*t);
    if (auto t = pux::find_in_dir(disc_root, "Posters")) search_.push_back(*t);

    const auto data = pux::read_file(scene_path);
    const pux::ccf::Scene scene = pux::ccf::parse(data, scene_path.filename().string());

    std::vector<GpuVertex> verts;
    min_ = {1e30f, 1e30f, 1e30f};
    max_ = {-1e30f, -1e30f, -1e30f};
    for (const auto& obj : scene.objects) {
        const pux::ccf::Mesh* mesh = scene.mesh_by_ref(obj.mesh);
        if (!mesh) continue;
        ObjectDraw od;
        od.portal = obj.is_portal() || mesh->flag_b;
        od.lod = mesh->lod;
        od.lod_finest = !mesh->lod.enabled || mesh->lod.min_dist <= 0;
        od.centre = {obj.srt.t[0], obj.srt.t[1], -obj.srt.t[2]};

        // world positions; z negated: the engine is left-handed (D3D), GL right-handed
        std::vector<Vec3> world;
        world.reserve(mesh->vertices.size());
        for (const auto& v : mesh->vertices) {
            auto w = obj.srt.apply(v.pos);
            world.push_back({w[0], w[1], -w[2]});
        }
        // group triangles by material
        std::map<uint32_t, std::vector<const pux::ccf::Triangle*>> by_mat;
        for (const auto& t : mesh->triangles) by_mat[t.material].push_back(&t);
        for (const auto& [mat_ref, tris] : by_mat) {
            const pux::ccf::Material* mat = scene.material_by_ref(mat_ref);
            Tex tex;
            if (mat && mat->texture) tex = texture(*mat->texture);
            Range r;
            r.first = uint32_t(verts.size());
            r.texture = tex.gl;
            r.alpha = tex.alpha;
            const Vec3 base = mat ? mat->colour1 : Vec3{1, 1, 1};
            for (const auto* t : tris) {
                for (int k = 0; k < 3; ++k) {
                    GpuVertex gv{};
                    const Vec3& p = world[t->v[k]];
                    std::copy(p.begin(), p.end(), gv.pos);
                    if (t->has_uv) { gv.uv[0] = t->uv[k][0]; gv.uv[1] = t->uv[k][1]; }
                    const Vec3& c = t->paint_kind ? t->paint[k] : (tex.gl ? Vec3{1, 1, 1} : base);
                    gv.colour[0] = to_byte(c[0]);
                    gv.colour[1] = to_byte(c[1]);
                    gv.colour[2] = to_byte(c[2]);
                    gv.colour[3] = 255;
                    verts.push_back(gv);
                    if (!od.portal)
                        for (int i = 0; i < 3; ++i) {
                            min_[i] = std::min(min_[i], p[i]);
                            max_[i] = std::max(max_[i], p[i]);
                        }
                }
            }
            r.count = uint32_t(verts.size()) - r.first;
            od.ranges.push_back(r);
        }
        objects_.push_back(std::move(od));
    }
    tri_count_ = verts.size() / 3;

    // Gameplay markers as coloured diamonds floating above each null
    auto diamond = [&](const pux::ccf::Vec3& at, float r, const Vec3& colour) {
        const Vec3 c{at[0], at[1] + 1.5f * r + 0.5f, -at[2]};
        const Vec3 pts[6] = {{c[0], c[1] + 1.5f * r, c[2]}, {c[0], c[1] - 1.5f * r, c[2]},
                             {c[0] + r, c[1], c[2]}, {c[0] - r, c[1], c[2]},
                             {c[0], c[1], c[2] + r}, {c[0], c[1], c[2] - r}};
        const int faces[8][3] = {{0, 2, 4}, {0, 4, 3}, {0, 3, 5}, {0, 5, 2},
                                 {1, 4, 2}, {1, 3, 4}, {1, 5, 3}, {1, 2, 5}};
        for (int f = 0; f < 8; ++f)
            for (int k = 0; k < 3; ++k) {
                GpuVertex gv{};
                const Vec3& p = pts[faces[f][k]];
                std::copy(p.begin(), p.end(), gv.pos);
                const float shade = (f % 2) ? 0.75f : 1.0f;  // facets readable without lighting
                for (int i = 0; i < 3; ++i) gv.colour[i] = to_byte(colour[i] * shade);
                gv.colour[3] = 255;
                verts.push_back(gv);
            }
    };
    using MK = pux::ccf::MarkerKind;
    markers_.first = uint32_t(verts.size());
    for (const auto& n : scene.nulls) {
        auto m = pux::ccf::marker(n);
        if (!m || m->kind == MK::Ai) continue;
        const Vec3 colour = m->kind == MK::Pickup ? Vec3{0.2f, 0.9f, 0.2f}
                          : m->kind == MK::Drop   ? Vec3{0.95f, 0.2f, 0.15f}
                          : m->kind == MK::Fuel   ? Vec3{1.0f, 0.85f, 0.1f}
                                                  : Vec3{1.0f, 1.0f, 1.0f};  // spawn
        diamond(n.srt.t, 1.8f, colour);
        ++marker_count_;
    }
    markers_.count = uint32_t(verts.size()) - markers_.first;
    ai_markers_.first = uint32_t(verts.size());
    for (const auto& n : scene.nulls) {
        auto m = pux::ccf::marker(n);
        if (m && m->kind == MK::Ai) diamond(n.srt.t, 0.7f, Vec3{0.2f, 0.5f, 1.0f});
    }
    ai_markers_.count = uint32_t(verts.size()) - ai_markers_.first;

    program_ = link_program();
    u_mvp_ = gl::glGetUniformLocation(program_, "u_mvp");
    u_tex_ = gl::glGetUniformLocation(program_, "u_tex");
    u_has_tex_ = gl::glGetUniformLocation(program_, "u_has_tex");
    u_light_ = gl::glGetUniformLocation(program_, "u_light");

    // 1x1 white texture for untextured ranges, so unit 0 always holds a valid texture
    const uint8_t white[4] = {255, 255, 255, 255};
    gl::glGenTextures(1, &white_);
    gl::glBindTexture(GL_TEXTURE_2D, white_);
    gl::glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    gl::glGenVertexArrays(1, &vao_);
    gl::glBindVertexArray(vao_);
    gl::glGenBuffers(1, &vbo_);
    gl::glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    gl::glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts.size() * sizeof(GpuVertex)), verts.data(),
                     GL_STATIC_DRAW);
    gl::glEnableVertexAttribArray(0);
    gl::glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GpuVertex),
                              reinterpret_cast<void*>(offsetof(GpuVertex, pos)));
    gl::glEnableVertexAttribArray(1);
    gl::glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(GpuVertex),
                              reinterpret_cast<void*>(offsetof(GpuVertex, uv)));
    gl::glEnableVertexAttribArray(2);
    gl::glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GpuVertex),
                              reinterpret_cast<void*>(offsetof(GpuVertex, colour)));
    gl::glBindVertexArray(0);
}

SceneGpu::~SceneGpu() {
    for (auto& [k, t] : textures_)
        if (t.gl) gl::glDeleteTextures(1, &t.gl);
    if (white_) gl::glDeleteTextures(1, &white_);
    if (vbo_) gl::glDeleteBuffers(1, &vbo_);
    if (vao_) gl::glDeleteVertexArrays(1, &vao_);
    if (program_) gl::glDeleteProgram(program_);
}

SceneGpu::Tex SceneGpu::texture(const std::string& name) {
    const std::string key = pux::name_key_latin1(name);
    if (auto it = textures_.find(key); it != textures_.end()) return it->second;
    Tex t;
    for (const auto& dir : search_) {
        auto file = pux::find_in_dir(dir, name + ".gti");
        if (!file) continue;
        try {
            const auto data = pux::read_file(*file);
            const auto g = pux::gti::parse(data, file->string().c_str());
            const pux::gti::Image* img = pux::gti::pick(g);
            if (!img) break;
            const auto rgba = pux::gti::to_rgba(*img);
            t.alpha = img->has_alpha();
            gl::glGenTextures(1, &t.gl);
            gl::glBindTexture(GL_TEXTURE_2D, t.gl);
            gl::glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            // rows top to bottom: v = 0 is the first row, as in the engine
            gl::glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(rgba.width), GLsizei(rgba.height), 0,
                             GL_RGBA, GL_UNSIGNED_BYTE, rgba.pixels.data());
            gl::glGenerateMipmap(GL_TEXTURE_2D);
            // trilinear, wrapping: the D3D7 plugin's fixed state
            gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            gl::glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        } catch (const pux::FormatError& e) {
            warnings.push_back(e.what());
        }
        break;
    }
    if (!t.gl) warnings.push_back("texture not found: " + name);
    textures_[key] = t;
    return t;
}

void SceneGpu::draw(const float* view_proj, const Vec3& eye, const DrawFlags& f) const {
    gl::glUseProgram(program_);
    gl::glUniformMatrix4fv(u_mvp_, 1, GL_FALSE, view_proj);
    gl::glUniform1i(u_tex_, 0);
    gl::glUniform1i(u_light_, f.vertex_light ? 1 : 0);
    gl::glActiveTexture(GL_TEXTURE0);
    gl::glBindVertexArray(vao_);
    gl::glPolygonMode(GL_FRONT_AND_BACK, f.wireframe ? GL_LINE : GL_FILL);
    drawn_ = 0;
    uint32_t bound = ~0u;
    for (const auto& o : objects_) {
        if (o.portal && !f.portals) continue;
        if (f.lod && o.lod.enabled) {
            const float dx = o.centre[0] - eye[0], dy = o.centre[1] - eye[1], dz = o.centre[2] - eye[2];
            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (d < o.lod.min_dist || d >= o.lod.max_dist) continue;
        } else if (!f.lod && !o.lod_finest) {
            continue;
        }
        for (const auto& r : o.ranges) {
            if (r.texture != bound) {
                gl::glBindTexture(GL_TEXTURE_2D, r.texture ? r.texture : white_);
                gl::glUniform1i(u_has_tex_, r.texture ? 1 : 0);
                bound = r.texture;
            }
            gl::glDrawArrays(GL_TRIANGLES, GLint(r.first), GLsizei(r.count));
            drawn_ += r.count / 3;
        }
    }
    gl::glBindTexture(GL_TEXTURE_2D, white_);
    gl::glUniform1i(u_has_tex_, 0);
    if (f.markers && markers_.count) gl::glDrawArrays(GL_TRIANGLES, GLint(markers_.first), GLsizei(markers_.count));
    if (f.ai_points && ai_markers_.count)
        gl::glDrawArrays(GL_TRIANGLES, GLint(ai_markers_.first), GLsizei(ai_markers_.count));
    gl::glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    gl::glBindVertexArray(0);
}

}  // namespace viewer
