// Runs src/cc natively (64-bit: CC_PORTABLE arithmetic, Ptr32 offsets in the
// arena) on the player's disc: loads every town scene the way the Windows test
// src/cc/test/line.inc loads Country with the original Cc.dll (a CcWorld, a
// texture group without a device, flags 0), counts rooms and BSPs, and
// deletes the world. Country's counts are compared with that test's
// (docs/cc-replacement.md, "Loading a town in the test"). Then a renderer
// built into the program goes through the plugin loader, and a Fill reaches it
// through GtDevice's slots called by MSVC offset (gtvcall.h).
//
//   pux-cc-native-check <disc-dir>
#include <cstdio>
#include <cstring>

#include "cc/clip.h"
#include "cc/gtdevice.h"
#include "cc/gttexture.h"
#include "cc/loaded.h"
#include "cc/native/platform.h"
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

// A renderer that records what reaches it.
class TestDevice : public GtDevice {
public:
    TestDevice(void* lib, HWND__* wnd) : GtDevice(static_cast<HINSTANCE__*>(lib), wnd) {}
    bool SetMode(int w, int h, bool) override {
        mode_w = w, mode_h = h;
        screen_w = float(w), screen_h = float(h);
        return true;
    }
    bool Init() override { return true; }
    void Shutdown() override {}
    void Activate() override {}
    void Deactivate() override {}
    void Clear() override {}
    void Present() override {}
    void Begin(const GtBatchMaterial*, int, int) override { ++begins; }
    void End() override { ++ends; }
    void DrawPoint(GtVertex*) override {}
    void DrawLine(GtVertex*, GtVertex*) override {}
    void DrawTriangle(GtVertex* a, GtVertex* b, GtVertex* c) override {
        if (triangles == 4) return;
        const GtVertex* const v[3] = {a, b, c};
        for (int i = 0; i < 3; ++i) xy[triangles][2 * i] = v[i]->sx, xy[triangles][2 * i + 1] = v[i]->sy;
        ++triangles;
    }
    GtTexture* LoadTexture(char*, char*, bool, bool, bool, bool) override { return nullptr; }

    int begins = 0, ends = 0, triangles = 0;
    float xy[4][6] = {};
};
GtDevice* create_test_device(void* lib, HWND__* wnd) { return new TestDevice(lib, wnd); }

int check_device() {
    std::printf("renderer through the plugin loader and the slots:\n");
    pux::cc::native::add_device("gttest.dll", "Test", 0x10b, create_test_device);
    int found = 0;
    GtEnumDevices([](char* file, char* name, void* user) {
        if (!std::strcmp(file, "gttest.dll") && !std::strcmp(name, "Test")) ++*static_cast<int*>(user);
        return true;
    }, &found);
    char file[] = "gttest.dll";
    auto* const d = static_cast<TestDevice*>(GtOpenDevice(file, nullptr));
    if (!found || !d) {
        std::printf("    GtEnumDevices found it: %d, GtOpenDevice: %p  MISMATCH\n", found, static_cast<void*>(d));
        return 1;
    }
    d->SetMode(640, 480, false);
    d->ResetClipWindow();
    CcColorInt c;
    c.value = 0xff00ff00u;
    d->Fill(c, 10.0f, 20.0f, 30.0f, 40.0f, false);  // slot 40, then 39 (by offset), Begin, DrawTriangle x2, End
    const float want[2][6] = {{10, 20, 40, 20, 40, 60}, {10, 20, 40, 60, 10, 60}};
    bool same = d->begins == 1 && d->ends == 1 && d->triangles == 2;
    for (int t = 0; same && t < 2; ++t)
        for (int i = 0; i < 6; ++i) same = same && d->xy[t][i] == want[t][i];
    std::printf("    Fill(10, 20, 30, 40): %d batch, %d triangles: (%g,%g %g,%g %g,%g) (%g,%g %g,%g %g,%g)%s\n", d->begins, d->triangles,
                d->xy[0][0], d->xy[0][1], d->xy[0][2], d->xy[0][3], d->xy[0][4], d->xy[0][5], d->xy[1][0], d->xy[1][1], d->xy[1][2],
                d->xy[1][3], d->xy[1][4], d->xy[1][5], same ? "" : "  MISMATCH");
    d->Release();
    return same ? 0 : 1;
}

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
    bad += check_device();
    std::printf(bad ? "FAILED\n" : "ok\n");
    return bad ? 1 : 0;
}
