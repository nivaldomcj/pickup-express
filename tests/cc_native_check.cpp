// Runs src/cc natively (64-bit: CC_PORTABLE arithmetic, Ptr32 offsets in the
// arena) on the player's disc: loads every town scene the way the Windows test
// src/cc/test/line.inc loads Country with the original Cc.dll (a CcWorld, a
// texture group without a device, flags 0), counts rooms and BSPs, and
// deletes the world. Country's counts are compared with that test's
// (docs/cc-replacement.md, "Loading a town in the test").
//
//   pux-cc-native-check <disc-dir>
#include <cstdio>
#include <cstring>

#include "cc/gttexture.h"
#include "cc/loaded.h"
#include "cc/ph.h"
#include "cc/room.h"

using pux::cc::BspNode;
using pux::cc::BspNodePoly;
using pux::cc::BspTree;
using pux::cc::RoomView;

namespace {

struct Counts {
    int rooms = 0, rooms_with_bsp = 0, nodes = 0, node_polys = 0;
};

void count_node(const BspNode* n, Counts& c) {
    for (; n; n = n->pos) {  // the positive side iteratively, the negative recursively
        ++c.nodes;
        for (const BspNodePoly* p = n->polys; p; p = p->next) ++c.node_polys;
        count_node(n->neg, c);
    }
}

void count_room(CcRoom* r, Counts& c) {
    ++c.rooms;
    const int before = c.nodes;
    for (BspTree* t = RoomView::static_bsp(r); t; t = t->next) count_node(t->root, c);
    for (BspTree* t = RoomView::portal_bsp(r); t; t = t->next) count_node(t->root, c);
    if (c.nodes > before) ++c.rooms_with_bsp;
}

int check(const char* what, int got, int want) {
    std::printf("    %-20s %7d  (Windows test with the original: %d)%s\n", what, got, want, got == want ? "" : "  MISMATCH");
    return got == want ? 0 : 1;
}

}  // namespace

// Every town scene on the disc (Towns/<town>/<scene>.ccf, not the backdrops).
const char* const kScenes[][2] = {
    {"Chinatown", "chinatown-express"}, {"Chinatown", "chinatown-bomb"},     {"Country", "country-express"},
    {"Country", "country-bomb"},         {"Docks", "docks-express"},          {"Docks", "docks-bomb"},
    {"Downtown", "downtown-express"},    {"Downtown", "downtown-bomb"},       {"Downtown", "downtown-stunt"},
    {"UpnDownTown", "UpnDownTown-express"}, {"UpnDownTown", "UpnDownTown-bomb"},
};

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <disc-dir>\n", argv[0]);
        return 2;
    }
    int bad = 0;
    for (const auto& sc : kScenes) {
        // In the arena (operator new), as the loader may keep the path.
        char* const path = new char[4096];
        std::snprintf(path, 4096, "%s/Towns/%s/%s.ccf", argv[1], sc[0], sc[1]);
        if (std::FILE* f = std::fopen(path, "rb")) {
            std::fclose(f);
        } else {
            std::fprintf(stderr, "%s: not found\n", path);
            return 2;
        }
        CcWorld* const world = new CcWorld;
        GtTextureGroup* const textures = new GtTextureGroup(nullptr);
        if (!world->LoadScene(path, textures, 0, nullptr)) {
            std::printf("%-20s LoadScene failed\n", sc[1]);
            ++bad;
            continue;
        }
        Counts c;
        count_room(world, c);  // the world itself is not in its own room list
        for (CcRoom* r = world->GetFirstRoom(); r; r = r->GetNextRoom()) count_room(r, c);
        std::printf("%-20s %3d rooms, %3d with BSPs, %6d BSP nodes, %6d node polygons\n", sc[1], c.rooms, c.rooms_with_bsp, c.nodes,
                    c.node_polys);
        if (!std::strcmp(sc[1], "country-express")) {
            bad += check("rooms", c.rooms, 15);
            bad += check("rooms with BSPs", c.rooms_with_bsp, 13);
            bad += check("BSP nodes", c.nodes, 17750);
            bad += check("BSP node polygons", c.node_polys, 27234);
        }
        delete world;  // the rooms, objects, lights, BSPs and the loaded scene
        delete textures;
        delete[] path;
    }
    std::printf(bad ? "FAILED\n" : "ok\n");
    return bad ? 1 : 0;
}
