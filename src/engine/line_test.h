// Segment tests against a scene's BSPs, as Cc.dll's PhLine does
// (docs/engine/engine-scene.md, "BSP"; PhLine::GetBspCollision 0x10034d40,
// PhLine::TraceBspNode 0x10035380).
#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>

#include "formats/ccf.h"

namespace pux::engine {

using Vec3 = std::array<float, 3>;  // file (engine) coordinates

class LineTest {
public:
    explicit LineTest(const ccf::Scene& scene);

    // Index of a room by its file ref (-1 if unknown).
    int room_index(uint32_t ref) const;

    // PhLine::GetBspCollision with portals followed (line+0x30 = 1) and no
    // dynamic objects (line+0x31 = 0), the way Pickup.exe tests the AI graph:
    // true if the segment a -> b, starting in `room`, hits a polygon of a
    // room's static BSP. Hits are one-sided: a polygon counts only when the
    // segment crosses it from the negative to the positive side of its normal
    // (the engine's normal points away from the visible face). Hitting a
    // visible type-0 portal continues in its destination room from the hit point.
    bool hits(int room, const Vec3& a, const Vec3& b) const;

    // The same test without the tree walk: every polygon of every static BSP
    // tree of the room. Reference for tests/engine_check.cpp.
    bool hits_brute_force(int room, const Vec3& a, const Vec3& b) const;

    // Number of static BSP polygons, for statistics.
    size_t polygons() const { return polygons_; }

private:
    struct Hit {
        float t = 2;
        uint32_t object = 0;
        bool found = false;
    };
    void trace(const ccf::BspTree& tree, int32_t node, const Vec3& p0, const Vec3& d, float t0, float t1,
               Hit& best) const;
    bool follow(int room, const Vec3& a, const Vec3& b, bool brute_force) const;

    const ccf::Scene& scene_;
    std::unordered_map<uint32_t, int> rooms_;
    std::unordered_map<uint32_t, const ccf::Object*> objects_;
    size_t polygons_ = 0;
};

}  // namespace pux::engine
