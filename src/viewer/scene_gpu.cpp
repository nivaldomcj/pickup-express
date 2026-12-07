#include "viewer/scene_gpu.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "formats/files.h"
#include "formats/gti.h"
#include "formats/reader.h"
#include "engine/ai_graph.h"
#include "viewer/gl.h"

#include <chrono>

namespace viewer {
namespace fs = std::filesystem;

struct GpuVertex {
    float pos[3];
    float uv[2];
    uint8_t colour[4];
};

namespace {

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

// texture x vertex colour (baked paint, or the material's colour 1). Like the
// original there is no alpha test: GT_ALPHA 0 draws opaque even when the
// texture has alpha, GT_ALPHA 1-3 blend (docs/engine/engine-scene.md).
const char* kFragmentShader = R"(#version 330 core
in vec2 v_uv;
in vec4 v_colour;
uniform sampler2D u_tex;
uniform int u_has_tex;
uniform int u_light;
uniform int u_blend;
out vec4 o_colour;
void main() {
    vec4 c = (u_has_tex != 0) ? texture(u_tex, v_uv) : vec4(1.0);
    vec4 shade = (u_light != 0 || u_has_tex == 0) ? v_colour : vec4(1.0, 1.0, 1.0, v_colour.a);
    c *= shade;
    o_colour = (u_blend != 0) ? c : vec4(c.rgb, 1.0);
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

float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

std::string latin1_to_utf8(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (c < 0x80) { out += char(c); continue; }
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 0x3F));
    }
    return out;
}

// The renderer's blend modes (docs/engine/renderer-plugin.md, "Blend mode").
void blend_func(uint8_t mode) {
    switch (mode) {
        case 1: gl::glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE); break;  // screen
        case 2: gl::glBlendFunc(GL_ZERO, GL_SRC_COLOR); break;           // multiply
        default: gl::glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); break;
    }
}

}  // namespace

SceneGpu::SceneGpu(const fs::path& disc_root, const fs::path& scene_path) {
    // Texture search like Pickup.exe (docs/formats/ccf.md#textures)
    const fs::path dir = scene_path.parent_path();
    search_.push_back(dir);
    if (auto t = pux::find_in_dir(dir, "Textures")) search_.push_back(*t);
    if (auto t = pux::find_path(disc_root, "General/Textures")) search_.push_back(*t);
    if (auto t = pux::find_in_dir(disc_root, "Posters")) search_.push_back(*t);

    std::vector<GpuVertex> verts;
    min_ = {1e30f, 1e30f, 1e30f};
    max_ = {-1e30f, -1e30f, -1e30f};
    const auto data = pux::read_file(scene_path);
    const pux::ccf::Scene scene = pux::ccf::parse(data, scene_path.filename().string());
    // Rooms in file order; the first one becomes the world room (docs/engine/engine-scene.md,
    // "Overview"). Objects with an unknown room go to the world.
    for (const auto& r : scene.rooms) rooms_.push_back({r.name.name, {}, {}, {}});
    if (rooms_.empty()) rooms_.push_back({"world", {}, {}, {}});
    add_scene(scene, verts, false);

    // The town's sky: Towns\<t>\backdrop.ccf, one mesh with flag A, which the
    // game moves to the camera every frame (Pickup.exe 0x4057f0).
    if (pux::name_key_latin1(scene_path.filename().string()) != pux::name_key_latin1("backdrop.ccf"))
        if (auto b = pux::find_in_dir(dir, "backdrop.ccf")) {
            try {
                const auto bdata = pux::read_file(*b);
                add_scene(pux::ccf::parse(bdata, b->filename().string()), verts, true);
            } catch (const std::exception& e) {
                warnings.push_back(std::string("backdrop: ") + e.what());
            }
        }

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

    // AI graph links as lines between the AI diamonds' centres
    {
        const auto t0 = std::chrono::steady_clock::now();
        const pux::engine::LineTest lines(scene);
        const auto graph = pux::engine::build_ai_graph(scene, lines);
        ai_ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        ai_links_ = graph.links.size();
        ai_edges_.first = uint32_t(verts.size());
        for (const auto& [i, j] : graph.links)
            for (uint32_t k : {i, j}) {
                GpuVertex gv{};
                const auto& p = graph.points[k].pos;
                gv.pos[0] = p[0];
                gv.pos[1] = p[1] + 1.55f;  // the AI diamonds' centre height (r = 0.7)
                gv.pos[2] = -p[2];
                gv.colour[0] = 60;
                gv.colour[1] = 200;
                gv.colour[2] = 255;
                gv.colour[3] = 255;
                verts.push_back(gv);
            }
        ai_edges_.count = uint32_t(verts.size()) - ai_edges_.first;
    }

    program_ = link_program();
    u_mvp_ = gl::glGetUniformLocation(program_, "u_mvp");
    u_tex_ = gl::glGetUniformLocation(program_, "u_tex");
    u_has_tex_ = gl::glGetUniformLocation(program_, "u_has_tex");
    u_light_ = gl::glGetUniformLocation(program_, "u_light");
    u_blend_ = gl::glGetUniformLocation(program_, "u_blend");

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
    gl::glGenBuffers(1, &ebo_);  // blended triangles, re-sorted every frame
    gl::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    gl::glBindVertexArray(0);
}

// Adds a scene's objects. Per triangle (docs/engine/engine-scene.md, "Vertex colour
// pipeline"): colour = the triangle's paint if it has one, else the
// material's colour 1 (textured or not); alpha = 1 with paint, else the
// 0x2140 float. Materials with GT_ALPHA 0 go into opaque ranges; the others
// become single triangles for the sorted pass.
void SceneGpu::add_scene(const pux::ccf::Scene& scene, std::vector<GpuVertex>& verts, bool backdrop) {
    for (const auto& obj : scene.objects) {
        const pux::ccf::Mesh* mesh = scene.mesh_by_ref(obj.mesh);
        if (!mesh) continue;
        ObjectDraw od;
        od.portal = obj.is_portal() || mesh->flag_b;
        od.hidden = obj.flag == 0;
        od.lod = mesh->lod;
        od.lod_finest = !mesh->lod.enabled || mesh->lod.min_dist <= 0.01f;
        od.scale = obj.srt.scale > 0 ? obj.srt.scale : 1;
        od.origin = {obj.srt.t[0], obj.srt.t[1], -obj.srt.t[2]};
        const uint32_t object_index = uint32_t(objects_.size());
        auto room_index = [&](uint32_t ref) -> int {
            for (size_t i = 0; i < scene.rooms.size(); ++i)
                if (scene.rooms[i].ref == ref) return int(i);
            return -1;
        };
        if (!backdrop) od.room = uint32_t(std::max(0, room_index(obj.room)));

        // world positions; z negated: the engine is left-handed (D3D), GL right-handed.
        // The backdrop is placed at the origin and moved to the camera when drawn.
        pux::ccf::Srt srt = obj.srt;
        if (backdrop) srt.t = {0, 0, 0};
        std::vector<Vec3> world;
        world.reserve(mesh->vertices.size());
        for (const auto& v : mesh->vertices) {
            auto w = srt.apply(v.pos);
            world.push_back({w[0], w[1], -w[2]});
        }
        if (!backdrop && od.portal) {  // a portal: triangles leading into portal_room
            const int dest = room_index(obj.portal_room);
            if (dest >= 0 && uint32_t(dest) != od.room) {
                Portal p;
                p.room = od.room;
                p.dest = uint32_t(dest);
                p.object = object_index;
                for (const auto& t : mesh->triangles) p.tris.push_back({world[t.v[0]], world[t.v[1]], world[t.v[2]]});
                rooms_[od.room].portals.push_back(uint32_t(portals_.size()));
                portals_.push_back(std::move(p));
            }
        } else if (!backdrop) {
            for (const auto& t : mesh->triangles)
                pick_.push_back({world[t.v[0]], world[t.v[1]], world[t.v[2]], object_index});
        }
        std::map<uint32_t, std::vector<const pux::ccf::Triangle*>> by_mat;
        for (const auto& t : mesh->triangles) by_mat[t.material].push_back(&t);
        for (const auto& [mat_ref, tris] : by_mat) {
            const pux::ccf::Material* mat = scene.material_by_ref(mat_ref);
            Tex tex;
            if (mat && mat->texture) tex = texture(*mat->texture);
            const uint8_t mode = mat ? uint8_t(mat->p2150[2]) : 0;  // GT_ALPHA
            const bool blended = mode != 0 && !backdrop;
            const Vec3 base = mat ? mat->colour1 : Vec3{1, 1, 1};
            const float base_alpha = mat ? mat->f2140 : 1.0f;
            Range r;
            r.first = uint32_t(verts.size());
            r.texture = tex.gl;
            for (const auto* t : tris) {
                const uint32_t first = uint32_t(verts.size());
                for (int k = 0; k < 3; ++k) {
                    GpuVertex gv{};
                    const Vec3& p = world[t->v[k]];
                    std::copy(p.begin(), p.end(), gv.pos);
                    if (t->has_uv) { gv.uv[0] = t->uv[k][0]; gv.uv[1] = t->uv[k][1]; }
                    const Vec3& c = t->paint_kind ? t->paint[k] : base;
                    gv.colour[0] = to_byte(c[0]);
                    gv.colour[1] = to_byte(c[1]);
                    gv.colour[2] = to_byte(c[2]);
                    gv.colour[3] = to_byte(t->paint_kind ? 1.0f : base_alpha);
                    verts.push_back(gv);
                    if (!od.portal && !od.hidden && !backdrop)
                        for (int i = 0; i < 3; ++i) {
                            min_[i] = std::min(min_[i], p[i]);
                            max_[i] = std::max(max_[i], p[i]);
                        }
                }
                if (blended) {
                    BlendTri b;
                    b.first = first;
                    b.texture = tex.gl;
                    b.object = object_index;
                    b.mode = mode;
                    for (int i = 0; i < 3; ++i)
                        b.centre[i] = (world[t->v[0]][i] + world[t->v[1]][i] + world[t->v[2]][i]) / 3;
                    rooms_[od.room].blend.push_back(uint32_t(blend_.size()));
                    blend_.push_back(b);
                }
            }
            r.count = uint32_t(verts.size()) - r.first;
            if (backdrop)
                backdrop_.push_back(r);
            else if (!blended)
                od.ranges.push_back(r);
            tri_count_ += r.count / 3;
        }
        if (!backdrop) {
            rooms_[od.room].objects.push_back(object_index);
            objects_.push_back(std::move(od));
        }
    }
}

SceneGpu::~SceneGpu() {
    for (auto& [k, t] : textures_)
        if (t.gl) gl::glDeleteTextures(1, &t.gl);
    if (white_) gl::glDeleteTextures(1, &white_);
    if (ebo_) gl::glDeleteBuffers(1, &ebo_);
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

// Object-level tests in the order the camera applies them. LOD measure as in
// Cc.dll: the camera-space depth of the object's origin divided by its scale.
bool SceneGpu::visible(const ObjectDraw& o, const Vec3& eye, const Vec3& fwd, const DrawFlags& f) const {
    if (o.portal && !f.portals) return false;
    if (o.hidden && !f.hidden) return false;
    if (f.lod && o.lod.enabled) {
        const float d = dot(sub(o.origin, eye), fwd) / o.scale;
        if (d < o.lod.min_dist || d >= o.lod.max_dist) return false;
    } else if (!f.lod && !o.lod_finest) {
        return false;
    }
    return true;
}

std::string SceneGpu::last_room() const {
    return room_ >= 0 ? latin1_to_utf8(rooms_[size_t(room_)].name) : std::string();
}

// The camera's room. Cc.dll has no point-in-room query (the game traces moves
// through portals); for a free camera: the room of the first surface straight
// below the eye. -1 above or outside the town, or over the world room.
int SceneGpu::room_at(const Vec3& eye, const DrawFlags& f) const {
    const Vec3 dir{0, -1, 0};
    float best = 1e30f;
    int obj = -1;
    for (const auto& t : pick_) {
        const ObjectDraw& o = objects_[t.object];
        if (o.hidden && !f.hidden) continue;
        const Vec3 e1 = sub(t.b, t.a), e2 = sub(t.c, t.a);
        const Vec3 p = cross(dir, e2);
        const float det = dot(e1, p);
        if (std::fabs(det) < 1e-9f) continue;
        const float inv = 1 / det;
        const Vec3 s = sub(eye, t.a);
        const float u = dot(s, p) * inv;
        if (u < 0 || u > 1) continue;
        const Vec3 q = cross(s, e1);
        const float v = dot(dir, q) * inv;
        if (v < 0 || u + v > 1) continue;
        const float d = dot(e2, q) * inv;
        if (d > 1e-4f && d < best) { best = d; obj = int(t.object); }
    }
    if (obj < 0) return -1;
    const uint32_t room = objects_[size_t(obj)].room;
    return room == 0 ? -1 : int(room);
}

// Screen rectangle of a portal as CcRectBuilder makes it: the bounding box of
// its front-facing triangles after near clipping, cut down to the parent clip.
SceneGpu::Rect SceneGpu::portal_rect(const Portal& p, const float* m, const Vec3& eye, const Rect& clip) const {
    struct C { float x, y, w; };
    constexpr float kNearW = 0.25f;  // the viewer's near plane
    Rect r{1e30f, 1e30f, -1e30f, -1e30f};
    for (const auto& t : p.tris) {
        // front-facing in GL space (counter-clockwise seen from the eye)
        if (dot(sub(t[0], eye), cross(sub(t[1], t[0]), sub(t[2], t[0]))) > 0) continue;
        C in[3], out[4];
        for (int k = 0; k < 3; ++k) {
            const Vec3& v = t[k];
            in[k] = {m[0] * v[0] + m[4] * v[1] + m[8] * v[2] + m[12], m[1] * v[0] + m[5] * v[1] + m[9] * v[2] + m[13],
                     m[3] * v[0] + m[7] * v[1] + m[11] * v[2] + m[15]};
        }
        int n = 0;  // Sutherland-Hodgman against w >= near
        for (int k = 0; k < 3; ++k) {
            const C& a = in[k];
            const C& b = in[(k + 1) % 3];
            const bool ain = a.w >= kNearW, bin = b.w >= kNearW;
            if (ain) out[n++] = a;
            if (ain != bin) {
                const float s = (kNearW - a.w) / (b.w - a.w);
                out[n++] = {a.x + s * (b.x - a.x), a.y + s * (b.y - a.y), kNearW};
            }
        }
        for (int k = 0; k < n; ++k) {
            const float x = out[k].x / out[k].w, y = out[k].y / out[k].w;
            r.x0 = std::min(r.x0, x);
            r.y0 = std::min(r.y0, y);
            r.x1 = std::max(r.x1, x);
            r.y1 = std::max(r.y1, y);
        }
    }
    return {std::max(r.x0, clip.x0), std::max(r.y0, clip.y0), std::min(r.x1, clip.x1), std::min(r.y1, clip.y1)};
}

void SceneGpu::scissor(const Rect& r) const {
    const int x0 = int(std::floor((r.x0 * 0.5f + 0.5f) * float(vw_)));
    const int y0 = int(std::floor((r.y0 * 0.5f + 0.5f) * float(vh_)));
    const int x1 = int(std::ceil((r.x1 * 0.5f + 0.5f) * float(vw_)));
    const int y1 = int(std::ceil((r.y1 * 0.5f + 0.5f) * float(vh_)));
    gl::glScissor(x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0));
}

void SceneGpu::draw_objects(const std::vector<uint32_t>& objects, const Vec3& eye, const Vec3& fwd,
                            const DrawFlags& f) const {
    for (uint32_t i : objects) {
        const ObjectDraw& o = objects_[i];
        if (!visible(o, eye, fwd, f)) continue;
        for (const auto& r : o.ranges) {
            if (r.texture != bound_) {
                gl::glBindTexture(GL_TEXTURE_2D, r.texture ? r.texture : white_);
                gl::glUniform1i(u_has_tex_, r.texture ? 1 : 0);
                bound_ = r.texture;
            }
            gl::glDrawArrays(GL_TRIANGLES, GLint(r.first), GLsizei(r.count));
            drawn_ += r.count / 3;
        }
    }
}

// Blended triangles back to front by the camera-space depth of their centre,
// depth test on, depth write off; runs of the same texture and mode share a draw.
void SceneGpu::draw_blended(const std::vector<uint32_t>& candidates, const Vec3& eye, const Vec3& fwd,
                            const DrawFlags& f) const {
    order_.clear();
    for (uint32_t i : candidates)
        if (visible(objects_[blend_[i].object], eye, fwd, f)) order_.push_back(i);
    if (order_.empty()) return;
    std::sort(order_.begin(), order_.end(), [&](uint32_t a, uint32_t b) {
        return dot(sub(blend_[a].centre, eye), fwd) > dot(sub(blend_[b].centre, eye), fwd);
    });
    indices_.clear();
    for (uint32_t i : order_)
        for (uint32_t k = 0; k < 3; ++k) indices_.push_back(blend_[i].first + k);
    gl::glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indices_.size() * sizeof(uint32_t)), indices_.data(),
                     GL_STREAM_DRAW);
    gl::glEnable(GL_BLEND);
    gl::glDepthMask(GL_FALSE);
    gl::glUniform1i(u_blend_, 1);
    size_t start = 0;
    while (start < order_.size()) {
        const BlendTri& b = blend_[order_[start]];
        size_t end = start + 1;
        while (end < order_.size() && blend_[order_[end]].texture == b.texture && blend_[order_[end]].mode == b.mode)
            ++end;
        if (b.texture != bound_) {
            gl::glBindTexture(GL_TEXTURE_2D, b.texture ? b.texture : white_);
            gl::glUniform1i(u_has_tex_, b.texture ? 1 : 0);
            bound_ = b.texture;
        }
        blend_func(b.mode);
        gl::glDrawElements(GL_TRIANGLES, GLsizei((end - start) * 3), GL_UNSIGNED_INT,
                           reinterpret_cast<void*>(start * 3 * sizeof(uint32_t)));
        start = end;
    }
    drawn_ += order_.size();
    gl::glUniform1i(u_blend_, 0);
    gl::glDepthMask(GL_TRUE);
    gl::glDisable(GL_BLEND);
}

// CcCamera::RenderRoom (docs/engine/engine-scene.md, "Per-frame flow"): the room, plus
// the world room at the top level; first the rooms behind its portals (portals
// facing the camera, not back into this room, at most 5 levels, each clipped to
// the portal's screen rectangle), then its opaque objects, then its blended
// triangles, all inside `clip`.
void SceneGpu::draw_room(uint32_t room, const Rect& clip, int depth, const float* view_proj, const Vec3& eye,
                         const Vec3& fwd, const DrawFlags& f) const {
    ++room_visits_;
    uint32_t chain[2] = {room, 0};
    const int n = (depth == 0 && room != 0) ? 2 : 1;
    if (depth < 5)
        for (int c = 0; c < n; ++c)
            for (uint32_t pi : rooms_[chain[c]].portals) {
                const Portal& p = portals_[pi];
                if (p.dest == room) continue;
                const ObjectDraw& po = objects_[p.object];
                if (f.lod && po.lod.enabled) {
                    const float d = dot(sub(po.origin, eye), fwd) / po.scale;
                    if (d < po.lod.min_dist || d > po.lod.max_dist) continue;
                }
                const Rect r = portal_rect(p, view_proj, eye, clip);
                if (r.empty()) continue;
                draw_room(p.dest, r, depth + 1, view_proj, eye, fwd, f);
            }
    scissor(clip);
    std::vector<uint32_t> blend;
    for (int c = 0; c < n; ++c) {
        draw_objects(rooms_[chain[c]].objects, eye, fwd, f);
        blend.insert(blend.end(), rooms_[chain[c]].blend.begin(), rooms_[chain[c]].blend.end());
    }
    draw_blended(blend, eye, fwd, f);
}

// One frame: backdrop around the camera, markers, then either the camera's
// room and what it sees through portals, or (outside every room, or R off)
// everything: opaque pass, then all blended triangles sorted.
void SceneGpu::draw(const float* view_proj, const Vec3& eye, const Vec3& fwd, int width, int height,
                    const DrawFlags& f) const {
    vw_ = std::max(1, width);
    vh_ = std::max(1, height);
    gl::glUseProgram(program_);
    gl::glUniform1i(u_tex_, 0);
    gl::glUniform1i(u_light_, f.vertex_light ? 1 : 0);
    gl::glUniform1i(u_blend_, 0);
    gl::glActiveTexture(GL_TEXTURE0);
    gl::glBindVertexArray(vao_);
    gl::glPolygonMode(GL_FRONT_AND_BACK, f.wireframe ? GL_LINE : GL_FILL);
    // Cc.dll culls every triangle on the CPU and draws the front of
    // (v0 - eye) . ((v1 - v0) x (v2 - v0)) >= 0 in file coordinates; with z
    // negated that is GL's counter-clockwise front face.
    if (f.cull) gl::glEnable(GL_CULL_FACE); else gl::glDisable(GL_CULL_FACE);
    drawn_ = 0;
    room_visits_ = 0;
    bound_ = ~0u;
    auto bind = [&](uint32_t tex) {
        if (tex == bound_) return;
        gl::glBindTexture(GL_TEXTURE_2D, tex ? tex : white_);
        gl::glUniform1i(u_has_tex_, tex ? 1 : 0);
        bound_ = tex;
    };

    // 1. backdrop around the camera, behind everything
    if (f.backdrop && !backdrop_.empty()) {
        float m[16];
        std::copy(view_proj, view_proj + 16, m);
        for (int r = 0; r < 4; ++r)  // m = view_proj * translate(eye)
            m[12 + r] = view_proj[r] * eye[0] + view_proj[4 + r] * eye[1] + view_proj[8 + r] * eye[2] +
                        view_proj[12 + r];
        gl::glUniformMatrix4fv(u_mvp_, 1, GL_FALSE, m);
        gl::glDisable(GL_DEPTH_TEST);
        for (const auto& r : backdrop_) {
            bind(r.texture);
            gl::glDrawArrays(GL_TRIANGLES, GLint(r.first), GLsizei(r.count));
            drawn_ += r.count / 3;
        }
        gl::glEnable(GL_DEPTH_TEST);
    }
    gl::glUniformMatrix4fv(u_mvp_, 1, GL_FALSE, view_proj);
    gl::glDepthFunc(GL_LEQUAL);
    gl::glDepthMask(GL_TRUE);

    // 2. markers (opaque, ours)
    bind(0);
    if (f.markers && markers_.count) gl::glDrawArrays(GL_TRIANGLES, GLint(markers_.first), GLsizei(markers_.count));
    if (f.ai_points && ai_markers_.count)
        gl::glDrawArrays(GL_TRIANGLES, GLint(ai_markers_.first), GLsizei(ai_markers_.count));
    if (f.ai_points && ai_edges_.count)
        gl::glDrawArrays(GL_LINES, GLint(ai_edges_.first), GLsizei(ai_edges_.count));

    // 3. the scene
    room_ = f.rooms ? room_at(eye, f) : -1;
    if (room_ >= 0) {
        gl::glEnable(GL_SCISSOR_TEST);
        draw_room(uint32_t(room_), Rect{-1, -1, 1, 1}, 0, view_proj, eye, fwd, f);
        gl::glDisable(GL_SCISSOR_TEST);
    } else {
        std::vector<uint32_t> all(objects_.size()), blend(blend_.size());
        for (uint32_t i = 0; i < all.size(); ++i) all[i] = i;
        for (uint32_t i = 0; i < blend.size(); ++i) blend[i] = i;
        draw_objects(all, eye, fwd, f);
        draw_blended(blend, eye, fwd, f);
    }
    gl::glDisable(GL_CULL_FACE);
    gl::glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    gl::glBindVertexArray(0);
}

}  // namespace viewer
