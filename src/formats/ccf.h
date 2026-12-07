// .ccf scenes (Cc.dll CcRoom::LoadScene). Format: docs/formats/ccf.md
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace pux::ccf {

using Vec3 = std::array<float, 3>;
using Mat3 = std::array<Vec3, 3>;  // rows; world = scale * (v * R) + t

struct Name {
    std::string name, prefix;  // Latin-1 bytes as in the file
};

struct Srt {
    Vec3 t{};
    float scale = 1;
    Mat3 rot{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    bool rot_is_matrix = true;  // false: the 3-float form (never on the disc; kept raw)
    Vec3 rot_raw{};

    Vec3 apply(const Vec3& v) const {
        Vec3 w;
        for (int i = 0; i < 3; ++i)
            w[i] = scale * (v[0] * rot[0][i] + v[1] * rot[1][i] + v[2] * rot[2][i]) + t[i];
        return w;
    }
};

// BSP (docs/engine/engine-scene.md, "BSP"): node-stored polygon trees, built by the
// exporter and stored in the file.
struct BspPoly {  // 0xF0C1: one whole source triangle (CcBspNodePoly)
    Vec3 area_normal{}, normal{};  // e1 x (v2 - v0), and that normalised
    Vec3 v0{}, e1{}, e2{};         // v1 = v0 + e1, v2 = v1 + e2
    uint32_t polygon = 0;          // index in the object's mesh
    uint32_t object = 0;           // ref of the object it came from
};
struct BspNode {  // 0xF0C0
    int32_t negative = -1, positive = -1;  // child node indices (first / second in the file)
    Vec3 normal{}, point{};                // plane: (p - point) . normal
    std::vector<BspPoly> polys;
};
struct BspTree {
    std::vector<BspNode> nodes;  // nodes[0] is the root
};

struct Room {
    Name name;
    uint32_t ref = 0;
    std::vector<BspTree> bsp;   // 0x1200 / 0xF0C0: the static BSP chain (room+0x3c)
    std::vector<BspTree> bsp2;  // 0x1201: the portal BSP chain (room+0x40)
};

struct Material {
    Name name;
    uint32_t ref = 0;
    std::optional<std::string> texture;  // 0x2110
    Vec3 colour1{1, 1, 1}, colour2{1, 1, 1};
    float f2140 = 1;
    std::array<uint32_t, 3> p2150{};  // u8, u8, u32 (third: probably GT_ALPHA)
};

struct Vertex {
    Vec3 pos{};
    std::optional<Vec3> colour, normal;
};

struct Triangle {
    std::array<uint32_t, 3> v{};
    uint32_t material = 0;  // ref
    bool has_uv = false;
    std::array<std::array<float, 2>, 3> uv{};
    uint32_t paint_kind = 0;      // 0 none, 1 flat, 3 tri, 4 triF
    std::array<Vec3, 3> paint{};  // per corner (flat: all three equal)
};

struct Lod {
    bool enabled = false;
    float min_dist = 0, max_dist = 0;
};

struct Mesh {  // 0x3100 blueprint
    Name name;
    uint32_t ref = 0, parent = 0;
    uint8_t flag_a = 0, flag_b = 0;  // flag_b: portal mesh
    Srt srt;
    std::vector<Vertex> vertices;
    std::vector<Triangle> triangles;
    Lod lod;
};

struct Node {  // null or light, blueprint or instance
    Name name;
    uint32_t ref = 0, room = 0, parent = 0;
    Srt srt;
    std::vector<uint8_t> data;  // null user data (0x4210)
    std::optional<Vec3> light_colour;
};

struct Object {  // 0x4100 instance
    Name name;
    uint32_t ref = 0, mesh = 0, room = 0, parent = 0;
    uint8_t flag = 0;
    uint32_t portal_type = 0xFFFFFFFF;  // 0 = portal
    uint32_t portal_room = 0;
    Srt srt;
    bool is_portal() const { return portal_type == 0; }
};

struct Stats {
    size_t vertices = 0, triangles = 0, bsp_nodes = 0, bsp_polys = 0;
};

struct Scene {
    std::vector<Room> rooms;
    std::vector<Material> materials;
    std::vector<Mesh> meshes;
    std::vector<Node> null_blueprints, light_blueprints;
    std::vector<Object> objects;
    std::vector<Node> nulls, lights;
    Stats stats;

    const Mesh* mesh_by_ref(uint32_t ref) const;
    const Material* material_by_ref(uint32_t ref) const;
};

// Gameplay markers: null user data read by Pickup.exe (docs/formats/markers.md)
enum class MarkerKind { Pickup, Drop, Spawn, Fuel, Ai };

struct Marker {
    MarkerKind kind;
    bool has_lists = false;           // PKP1 / DRP0 carry lists
    std::vector<std::string> allow;   // list 1: packages accepted (empty + !has_allow = all)
    std::vector<std::string> deny;    // list 2: packages refused
    bool has_allow = false, has_deny = false;
};

// nullopt if the null carries no recognized marker block.
std::optional<Marker> marker(const Node& null_instance);

// Strict parse: every chunk must be consumed exactly (throws FormatError).
Scene parse(std::span<const uint8_t> data, const std::string& where = "ccf");

}  // namespace pux::ccf
