// A loaded .ccf scene on the GPU (OpenGL 3.3): textures from the disc's
// search paths, one vertex buffer, draw ranges per object and material, and
// the drawing rules of the original engine (docs/engine/engine-scene.md): backdrop
// first, opaque geometry, then blended triangles sorted back to front.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "formats/ccf.h"

namespace viewer {

using Vec3 = std::array<float, 3>;
struct GpuVertex;  // scene_gpu.cpp

struct DrawFlags {
    bool vertex_light = true;  // multiply by the baked vertex paint / material colour
    bool portals = false;      // draw portal polygons (normally invisible)
    bool lod = true;           // pick LOD by distance; off = most detailed only
    bool wireframe = false;
    bool markers = true;       // pickup / drop / spawn / fuel points
    bool ai_points = false;    // AI navigation points (AIP0)
    bool hidden = false;       // also draw objects whose 0x4100 flag hides them
    bool cull = true;          // back-face culling, as Cc.dll does on the CPU
    bool backdrop = true;      // the town's backdrop.ccf around the camera
    bool rooms = true;         // draw only what the camera's room sees through portals
};

class SceneGpu {
public:
    // disc_root: the extracted disc; scene_path: a .ccf inside it. A
    // backdrop.ccf next to the scene is loaded as its sky.
    SceneGpu(const std::filesystem::path& disc_root, const std::filesystem::path& scene_path);
    ~SceneGpu();
    SceneGpu(const SceneGpu&) = delete;
    SceneGpu& operator=(const SceneGpu&) = delete;

    // view_proj: column-major 4x4; eye and forward (unit) in GL space (z negated);
    // width/height: the viewport in pixels (portal rectangles become scissor boxes).
    void draw(const float* view_proj, const Vec3& eye, const Vec3& forward, int width, int height,
              const DrawFlags& f) const;

    Vec3 bounds_min() const { return min_; }
    Vec3 bounds_max() const { return max_; }
    size_t triangles() const { return tri_count_; }
    size_t marker_count() const { return marker_count_; }
    size_t last_drawn_triangles() const { return drawn_; }
    bool has_backdrop() const { return !backdrop_.empty(); }
    // The room the camera was in at the last draw ("" outside every room or with
    // room culling off) and how many room visits that frame drew.
    std::string last_room() const;
    size_t last_room_visits() const { return room_visits_; }
    // AI navigation graph built at load like Pickup.exe (drawn with the AI points).
    size_t ai_links() const { return ai_links_; }
    double ai_graph_ms() const { return ai_ms_; }
    std::vector<std::string> warnings;

private:
    struct Range {
        uint32_t first = 0, count = 0;  // vertices
        uint32_t texture = 0;           // GL name, 0 = none
    };
    struct BlendTri {  // one triangle of a GT_ALPHA 1-3 material, sorted every frame
        uint32_t first = 0;  // first of its 3 vertices
        uint32_t texture = 0;
        uint32_t object = 0;
        uint8_t mode = 3;    // GT_ALPHA
        Vec3 centre{};
    };
    struct ObjectDraw {
        Vec3 origin{};  // the object's translation (GL space), for LOD
        float scale = 1;
        pux::ccf::Lod lod;
        bool portal = false, hidden = false;
        bool lod_finest = true;  // the nearest LOD level
        uint32_t room = 0;          // index into rooms_ (0 = the world room)
        std::vector<Range> ranges;  // opaque (GT_ALPHA 0) material groups
    };
    struct RoomDraw {
        std::string name;
        std::vector<uint32_t> objects;  // non-portal objects of the room
        std::vector<uint32_t> blend;    // its blended triangles (indices into blend_)
        std::vector<uint32_t> portals;  // indices into portals_
    };
    struct Portal {  // a portal object: its triangles lead from `room` into `dest`
        uint32_t room = 0, dest = 0, object = 0;
        std::vector<std::array<Vec3, 3>> tris;  // GL space
    };
    struct PickTri {  // for finding the camera's room (ray straight down)
        Vec3 a, b, c;
        uint32_t object;
    };
    struct Rect {  // NDC
        float x0, y0, x1, y1;
        bool empty() const { return x0 >= x1 || y0 >= y1; }
    };
    struct Tex {
        uint32_t gl = 0;
        bool alpha = false;
    };

    Tex texture(const std::string& name_latin1);
    void add_scene(const pux::ccf::Scene& scene, std::vector<GpuVertex>& verts, bool backdrop);
    bool visible(const ObjectDraw& o, const Vec3& eye, const Vec3& fwd, const DrawFlags& f) const;
    int room_at(const Vec3& eye, const DrawFlags& f) const;
    Rect portal_rect(const Portal& p, const float* view_proj, const Vec3& eye, const Rect& clip) const;
    void draw_room(uint32_t room, const Rect& clip, int depth, const float* view_proj, const Vec3& eye,
                   const Vec3& fwd, const DrawFlags& f) const;
    void draw_objects(const std::vector<uint32_t>& objects, const Vec3& eye, const Vec3& fwd,
                      const DrawFlags& f) const;
    void draw_blended(const std::vector<uint32_t>& candidates, const Vec3& eye, const Vec3& fwd,
                      const DrawFlags& f) const;
    void scissor(const Rect& r) const;

    std::vector<std::filesystem::path> search_;
    std::map<std::string, Tex> textures_;
    std::vector<ObjectDraw> objects_;
    std::vector<Range> backdrop_;
    std::vector<BlendTri> blend_;
    std::vector<RoomDraw> rooms_;
    std::vector<Portal> portals_;
    std::vector<PickTri> pick_;
    Range markers_, ai_markers_, ai_edges_;
    size_t ai_links_ = 0;
    double ai_ms_ = 0;
    uint32_t vao_ = 0, vbo_ = 0, ebo_ = 0, program_ = 0, white_ = 0;
    int u_mvp_ = -1, u_tex_ = -1, u_has_tex_ = -1, u_light_ = -1, u_blend_ = -1;
    Vec3 min_{}, max_{};
    size_t tri_count_ = 0, marker_count_ = 0;
    mutable size_t drawn_ = 0, room_visits_ = 0;
    mutable int room_ = -1;
    mutable uint32_t bound_ = ~0u;
    mutable int vw_ = 1, vh_ = 1;
    mutable std::vector<uint32_t> order_;   // blended triangles, back to front
    mutable std::vector<uint32_t> indices_;
};

}  // namespace viewer
