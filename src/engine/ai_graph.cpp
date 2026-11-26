#include "engine/ai_graph.h"

#include <cmath>

namespace pux::engine {

AiGraph build_ai_graph(const ccf::Scene& scene, const LineTest& lines) {
    AiGraph g;
    for (const auto& n : scene.nulls) {
        auto m = ccf::marker(n);
        if (!m || m->kind == ccf::MarkerKind::Spawn) continue;
        g.points.push_back({n.srt.t, lines.room_index(n.room), m->kind});
    }
    for (uint32_t i = 0; i < g.points.size(); ++i)
        for (uint32_t j = i + 1; j < g.points.size(); ++j) {
            const auto& a = g.points[i];
            const auto& b = g.points[j];
            if (lines.hits(a.room, a.pos, b.pos) || lines.hits(b.room, b.pos, a.pos)) continue;
            const float dx = a.pos[0] - b.pos[0], dy = a.pos[1] - b.pos[1], dz = a.pos[2] - b.pos[2];
            const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
            const float slope = len > 0 ? dy / len : 0;
            if (slope <= -0.5f || slope >= 0.5f) {
                ++g.too_steep;
                continue;
            }
            g.links.emplace_back(i, j);
        }
    return g;
}

}  // namespace pux::engine
