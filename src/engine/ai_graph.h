// The AI navigation graph Pickup.exe builds at load (docs/formats/markers.md,
// "AI navigation graph"): AI, pickup, drop and fuel points; a pair is linked
// when the segment between them hits no BSP polygon in either direction and
// its slope is gentle.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "engine/line_test.h"
#include "formats/ccf.h"

namespace pux::engine {

struct AiGraph {
    struct Point {
        Vec3 pos{};       // file coordinates
        int room = -1;    // room index
        ccf::MarkerKind kind = ccf::MarkerKind::Ai;
    };
    std::vector<Point> points;
    std::vector<std::pair<uint32_t, uint32_t>> links;  // undirected, i < j
    size_t too_steep = 0;                              // clear line, slope rejected
};

// Town_LoadMarkers_Delivery (Pickup.exe 0x42fc30): for every pair, a -> b in
// a's room and b -> a in b's room must both be clear (LineTest::hits), and
// -0.5 < dy / distance < 0.5 (constants at 0x43d6c4 / 0x43d52c).
AiGraph build_ai_graph(const ccf::Scene& scene, const LineTest& lines);

}  // namespace pux::engine
