// pux-engine-check <disc>: checks the engine reimplementations in src/engine.
// For every town scene: builds the AI graph and prints its size; as
// information, how often the engine's BSP walk (LineTest::hits) and a
// brute-force test over every BSP polygon disagree on the graph's point pairs
// (they can: BSP polygons are whole source triangles stored per node, and the
// walk only tests a node's polygons where the segment crosses its plane).
// Fails if a scene has points but no links.
#include <cstdio>
#include <filesystem>

#include "engine/ai_graph.h"
#include "formats/ccf.h"
#include "formats/files.h"

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <disc-dir>\n", argv[0]);
        return 2;
    }
    const auto towns = pux::find_in_dir(argv[1], "Towns");
    if (!towns) {
        std::fprintf(stderr, "no Towns folder\n");
        return 2;
    }
    int failures = 0;
    for (const auto& town : fs::directory_iterator(*towns)) {
        if (!town.is_directory()) continue;
        for (const auto& f : fs::directory_iterator(town.path())) {
            if (f.path().extension() != ".ccf" || f.path().filename() == "backdrop.ccf") continue;
            const auto data = pux::read_file(f.path());
            const auto scene = pux::ccf::parse(data, f.path().filename().string());
            const pux::engine::LineTest lines(scene);
            const auto graph = pux::engine::build_ai_graph(scene, lines);
            size_t tests = 0, differ = 0;
            for (const auto& a : graph.points)
                for (const auto& b : graph.points) {
                    if (&a == &b) continue;
                    ++tests;
                    if (lines.hits(a.room, a.pos, b.pos) != lines.hits_brute_force(a.room, a.pos, b.pos)) ++differ;
                }
            std::printf("%-28s %4zu points %5zu links %4zu too steep  %7zu BSP polygons  walk vs brute force differ on %zu/%zu\n",
                        f.path().filename().string().c_str(), graph.points.size(), graph.links.size(),
                        graph.too_steep, lines.polygons(), differ, tests);
            if (!graph.points.empty() && graph.links.empty()) ++failures;
        }
    }
    return failures ? 1 : 0;
}
