// A loaded .ccf scene on the GPU (OpenGL 3.3): textures from the disc's
// search paths, one vertex buffer, draw ranges per object and texture.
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

struct DrawFlags {
    bool vertex_light = true;  // multiply by the baked vertex paint
    bool portals = false;      // draw portal polygons (normally invisible)
    bool lod = true;           // pick LOD by distance; off = most detailed only
    bool wireframe = false;
    bool markers = true;       // pickup / drop / spawn / fuel points
    bool ai_points = false;    // AI navigation points (AIP0)
};

class SceneGpu {
public:
    // disc_root: the extracted disc; scene_path: a .ccf inside it.
    SceneGpu(const std::filesystem::path& disc_root, const std::filesystem::path& scene_path);
    ~SceneGpu();
    SceneGpu(const SceneGpu&) = delete;
    SceneGpu& operator=(const SceneGpu&) = delete;

    // view_proj: column-major 4x4; eye in GL space (z negated).
    void draw(const float* view_proj, const Vec3& eye, const DrawFlags& f) const;

    Vec3 bounds_min() const { return min_; }
    Vec3 bounds_max() const { return max_; }
    size_t triangles() const { return tri_count_; }
    size_t marker_count() const { return marker_count_; }
    size_t last_drawn_triangles() const { return drawn_; }
    std::vector<std::string> warnings;

private:
    struct Range {
        uint32_t first = 0, count = 0;  // vertices
        uint32_t texture = 0;           // GL name, 0 = none
        bool alpha = false;
    };
    struct ObjectDraw {
        Vec3 centre{};
        pux::ccf::Lod lod;
        bool portal = false;
        bool lod_finest = true;  // the nearest LOD level (min distance <= 0)
        std::vector<Range> ranges;
    };
    struct Tex {
        uint32_t gl = 0;
        bool alpha = false;
    };

    Tex texture(const std::string& name_latin1);

    std::vector<std::filesystem::path> search_;
    std::map<std::string, Tex> textures_;
    std::vector<ObjectDraw> objects_;
    Range markers_, ai_markers_;
    uint32_t vao_ = 0, vbo_ = 0, program_ = 0, white_ = 0;
    int u_mvp_ = -1, u_tex_ = -1, u_has_tex_ = -1, u_light_ = -1;
    Vec3 min_{}, max_{};
    size_t tri_count_ = 0, marker_count_ = 0;
    mutable size_t drawn_ = 0;
};

}  // namespace viewer
