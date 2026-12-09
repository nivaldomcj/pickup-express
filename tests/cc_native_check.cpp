// Runs src/cc natively (64-bit: CC_PORTABLE arithmetic, Ptr32 offsets in the
// arena) on the player's disc: loads every town scene the way the Windows test
// src/cc/test/line.inc loads Country with the original Cc.dll (a CcWorld, a
// texture group without a device, flags 0), counts rooms and BSPs, and
// deletes the world. Country's counts are compared with that test's
// (docs/port/cc-replacement.md, "Loading a town in the test"). Then a renderer
// built into the program goes through the plugin loader, and a Fill reaches it
// through GtDevice's slots called by MSVC offset (gtvcall.h).
//
// Collision: on every pair of the scene's AI graph points (built by src/engine,
// as pux-engine-check does), src/cc's PhLine::GetBspCollision (portals followed,
// no dynamic objects) against the original Cc.dll's results when given
// (linedump.exe under Wine or on Windows), and against src/engine's
// LineTest::hits as information. Rigid bodies: CcRigidBody simulations as
// ccdiff's sim.inc runs them, against the original's.
//
//   pux-cc-native-check <disc-dir> [--inputs <dir>] [--reference <dir>]
//
// --inputs writes each scene's segments for linedump.exe and the rigid-body
// simulations for simdump.exe; --reference reads what they wrote with the
// original Cc.dll (<dir>/<scene>.res, <dir>/sims.res): PhLine must return the
// same bool, t and normal on every segment, and the bodies must stay within a
// millimetre of the original's (float arithmetic: decision B).
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <vector>

#include "cc/ccphys.h"
#include "cc/clip.h"
#include "cc/gtdevice.h"
#include "cc/gttexture.h"
#include "cc/loaded.h"
#include "cc/native/platform.h"
#include "cc/ph.h"
#include "cc/room.h"
#include "engine/ai_graph.h"
#include "engine/line_test.h"
#include "formats/ccf.h"
#include "formats/files.h"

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

// The segments: every pair of the scene's AI graph points, in the start
// point's room. Files for linedump.exe (src/cc/test/linedump.cpp), which runs
// the original Cc.dll on them: "PXL1", count, records.
struct Segment {
    uint32_t room_ref;
    float a[3], b[3];
};
struct Result {  // linedump's
    unsigned char hit, pad[3];
    float t;
    float normal[3];
};
const char* g_input_dir;      // --inputs: write <dir>/<scene>.seg and <dir>/sims.sim
const char* g_reference_dir;  // --reference: compare with <dir>/<scene>.res and <dir>/sims.res

template <class T>
std::vector<T> read_records(const std::string& path, const char* want) {
    std::vector<T> v;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return v;
    char magic[4];
    uint32_t n = 0;
    if (std::fread(magic, 4, 1, f) == 1 && std::fread(&n, 4, 1, f) == 1 && !std::memcmp(magic, want, 4)) {
        v.resize(n);
        if (std::fread(v.data(), sizeof(T), n, f) != n) v.clear();
    }
    std::fclose(f);
    return v;
}

// PhLine::GetBspCollision (portals followed, no dynamic objects) on every
// segment: against the original's results when there are some (a failure if
// any field differs), and against src/engine's LineTest::hits as information.
int check_lines(const char* name, const std::string& path, CcLoadedScene* loaded) {
    const auto data = pux::read_file(path);
    const auto scene = pux::ccf::parse(data, name);
    const pux::engine::LineTest lines(scene);
    const auto graph = pux::engine::build_ai_graph(scene, lines);
    std::vector<Segment> segs;
    std::vector<int> engine_room;
    for (const auto& a : graph.points) {
        if (a.room < 0) continue;
        for (const auto& b : graph.points) {
            if (&a == &b) continue;
            Segment s{scene.rooms[size_t(a.room)].ref, {a.pos[0], a.pos[1], a.pos[2]}, {b.pos[0], b.pos[1], b.pos[2]}};
            segs.push_back(s);
            engine_room.push_back(a.room);
        }
    }
    if (g_input_dir) {
        const std::string out = std::string(g_input_dir) + "/" + name + ".seg";
        if (std::FILE* f = std::fopen(out.c_str(), "wb")) {
            const auto n = uint32_t(segs.size());
            std::fwrite("PXL1", 4, 1, f);
            std::fwrite(&n, 4, 1, f);
            std::fwrite(segs.data(), sizeof(Segment), n, f);
            std::fclose(f);
        }
    }
    std::vector<Result> ref;
    if (g_reference_dir) ref = read_records<Result>(std::string(g_reference_dir) + "/" + name + ".res", "PXL1");
    const bool have_ref = ref.size() == segs.size() && !segs.empty();

    size_t hits = 0, vs_engine = 0, vs_orig_hit = 0, vs_orig_fields = 0, no_room = 0;
    for (size_t i = 0; i < segs.size(); ++i) {
        const Segment& s = segs[i];
        CcRoom* const room = loaded->GetRoomByReference(int(s.room_ref));
        if (!room) {
            ++no_room;
            continue;
        }
        alignas(PhLine) unsigned char block[sizeof(PhLine)] = {};  // zeroed, as linedump's
        PhLine& l = *new (block) PhLine;
        std::memcpy(&l.start, s.a, 12);
        std::memcpy(&l.end, s.b, 12);
        l.room = room;
        l.follow = true;
        l.dynamic = false;
        const bool cc = l.GetBspCollision();
        hits += cc;
        const pux::engine::Vec3 a{s.a[0], s.a[1], s.a[2]}, b{s.b[0], s.b[1], s.b[2]};
        vs_engine += cc != lines.hits(engine_room[i], a, b);
        if (have_ref) {
            const Result& r = ref[i];
            if (cc != (r.hit != 0)) {
                ++vs_orig_hit;
            } else if (std::memcmp(&l.t, &r.t, 4) || std::memcmp(&l.normal, r.normal, 12)) {
                ++vs_orig_fields;
            }
        }
    }
    std::printf("    PhLine: %zu segments, %zu hit; vs src/engine's LineTest %zu differ", segs.size(), hits, vs_engine);
    if (have_ref) std::printf("; vs the original %zu differ in the result, %zu more in t or the normal", vs_orig_hit, vs_orig_fields);
    std::printf("%s\n", no_room ? "  (rooms not found)" : "");
    return no_room || vs_orig_hit || vs_orig_fields ? 1 : 0;
}

// ---- rigid bodies --------------------------------------------------------------
// The simulations of src/cc/test/sim.inc (a car-sized body, 200 steps of
// gravity, a thrust at a body point, an Euler or Runge step, a contact every
// third step on average), generated here and run by simdump.exe on the
// original. The native build computes in float (CC_PORTABLE); at pc24 ccdiff
// found the float variant bit-exact on 14 of 20 Euler and 9 of 20 Runge
// simulations of its own, within 1.1e-5 m (docs/port/cc-replacement.md, step 3.1).
struct SimBody {
    double mass;
    float inertia[9];
    float damping;
    float state[13];
    float R[9];
    float gravity;
};
struct SimStep {
    float dt;
    float f[3], p[3], cp[3], cn[3];
    float e;
    uint32_t collide;
};
struct SimOut {
    float state[13];
    float vel[3];
};
constexpr uint32_t kSims = 20, kSimSteps = 200;

struct Rng {
    uint32_t s = 0x2545f491u;
    uint32_t next() {
        s ^= s << 13, s ^= s >> 17, s ^= s << 5;
        return s;
    }
    double unit() { return (next() >> 8) / 16777216.0; }
    float uniform(double a, double b) { return float(a + (b - a) * unit()); }
};

void gen_sims(std::vector<SimBody>& bodies, std::vector<SimStep>& steps) {
    Rng r;
    bodies.assign(kSims, SimBody{});
    steps.assign(size_t(kSims) * kSimSteps, SimStep{});
    for (uint32_t i = 0; i < kSims; ++i) {
        SimBody& b = bodies[i];
        b.mass = 800 + 1500 * r.unit();
        const double x = 4.0, y = 1.5, z = 2.0;  // a car-sized box: inverse inertia
        b.inertia[0] = float(12 / (b.mass * (y * y + z * z)));
        b.inertia[4] = float(12 / (b.mass * (x * x + z * z)));
        b.inertia[8] = float(12 / (b.mass * (x * x + y * y)));
        b.damping = 0.3f;
        b.state[0] = r.uniform(-100, 100), b.state[1] = 2, b.state[2] = r.uniform(-100, 100);
        double q[4], len = 0;
        for (double& v : q) v = r.uniform(-1, 1), len += v * v;
        len = __builtin_sqrt(len);
        for (int k = 0; k < 4; ++k) b.state[3 + k] = float(q[k] / len);
        b.state[7] = float(b.mass * r.uniform(-20, 20)), b.state[8] = float(b.mass * r.uniform(-2, 2));
        b.state[9] = float(b.mass * r.uniform(-20, 20));
        for (int k = 10; k < 13; ++k) b.state[k] = r.uniform(-3000, 3000);
        const double w = b.state[3], qx = b.state[4], qy = b.state[5], qz = b.state[6];  // R of (w, x, y, z)
        const double m[9] = {1 - 2 * (qy * qy + qz * qz), 2 * (qx * qy - w * qz), 2 * (qx * qz + w * qy),
                             2 * (qx * qy + w * qz), 1 - 2 * (qx * qx + qz * qz), 2 * (qy * qz - w * qx),
                             2 * (qx * qz - w * qy), 2 * (qy * qz + w * qx), 1 - 2 * (qx * qx + qy * qy)};
        for (int k = 0; k < 9; ++k) b.R[k] = float(m[k]);
        b.gravity = float(-9.81 * b.mass);
        for (uint32_t k = 0; k < kSimSteps; ++k) {
            SimStep& s = steps[size_t(i) * kSimSteps + k];
            s.dt = r.uniform(0.01, 0.03);
            s.f[0] = r.uniform(-5e3, 5e3), s.f[1] = r.uniform(-1e3, 1e3), s.f[2] = r.uniform(-1e4, 1e4);
            s.p[0] = r.uniform(-2, 2), s.p[1] = r.uniform(-0.7, 0.7), s.p[2] = r.uniform(-1, 1);
            s.cp[0] = (r.next() & 1) ? 1.8f : -1.8f, s.cp[1] = -0.7f, s.cp[2] = (r.next() & 1) ? 1.0f : -1.0f;
            double n[3] = {r.unit() * 0.2 - 0.1, 1, r.unit() * 0.2 - 0.1}, nl = 0;
            for (double v : n) nl += v * v;
            nl = __builtin_sqrt(nl);
            for (int c = 0; c < 3; ++c) s.cn[c] = float(n[c] / nl);
            s.e = r.uniform(0, 0.5);
            s.collide = (r.next() % 3) == 0;
        }
    }
}

// The same sequence on our CcRigidBody, built on a zeroed block, fields from
// inv_inertia on zeroed, as simdump.exe does on the original.
void run_sim(const SimBody& body, const SimStep* steps, bool runge, SimOut* out) {
    alignas(CcRigidBody) unsigned char block[sizeof(CcRigidBody)] = {};
    CcRigidBody& b = *new (block) CcRigidBody;
    b.mass = body.mass;
    std::memcpy(&b.inertia, body.inertia, 36);
    b.angular_damping = body.damping;
    std::memcpy(&b.pos, body.state, 52);  // pos, rot, momentum, angular momentum
    std::memcpy(&b.R, body.R, 36);
    std::memset(&b.inv_inertia, 0, size_t(reinterpret_cast<char*>(&b.unknown_ec + 1) - reinterpret_cast<char*>(&b.inv_inertia)));
    for (uint32_t k = 0; k < kSimSteps; ++k) {
        const SimStep& t = steps[k];
        b.ResetForceAndTorque();
        CcCoord3d g = {0, body.gravity, 0}, gp = {0, 0, 0};
        b.ApplyForce(g, gp, 0);
        CcCoord3d f = {t.f[0], t.f[1], t.f[2]}, p = {t.p[0], t.p[1], t.p[2]};
        b.ApplyForce(f, p, 1);
        if (runge)
            b.RungeODE(t.dt);
        else
            b.EulerODE(t.dt);
        b.CalcAuxiliary();
        if (t.collide) {
            CcCoord3d cp = {t.cp[0], t.cp[1], t.cp[2]}, cn = {t.cn[0], t.cn[1], t.cn[2]};
            b.StaticCollision(cp, cn, t.e);
        }
        CcCoord3d cp = {t.cp[0], t.cp[1], t.cp[2]};
        const CcCoord3d v = b.GetPointVel(cp);
        std::memcpy(out[k].state, &b.pos, 52);
        std::memcpy(out[k].vel, &v, 12);
    }
}

int check_sims() {
    std::vector<SimBody> bodies;
    std::vector<SimStep> steps;
    gen_sims(bodies, steps);
    if (g_input_dir) {
        const std::string out = std::string(g_input_dir) + "/sims.sim";
        if (std::FILE* f = std::fopen(out.c_str(), "wb")) {
            std::fwrite("PXS1", 4, 1, f);
            std::fwrite(&kSims, 4, 1, f);
            std::fwrite(&kSimSteps, 4, 1, f);
            for (uint32_t i = 0; i < kSims; ++i) {
                std::fwrite(&bodies[i], sizeof(SimBody), 1, f);
                std::fwrite(&steps[size_t(i) * kSimSteps], sizeof(SimStep), kSimSteps, f);
            }
            std::fclose(f);
        }
    }
    std::vector<SimOut> ours(size_t(kSims) * 2 * kSimSteps);
    for (uint32_t i = 0; i < kSims; ++i)
        for (int m = 0; m < 2; ++m) run_sim(bodies[i], &steps[size_t(i) * kSimSteps], m == 1, &ours[(size_t(i) * 2 + size_t(m)) * kSimSteps]);
    if (g_input_dir) {  // ours, in simdump's format, to look at a difference
        const std::string out = std::string(g_input_dir) + "/sims.ours";
        if (std::FILE* f = std::fopen(out.c_str(), "wb")) {
            const auto n = uint32_t(ours.size());
            std::fwrite("PXS1", 4, 1, f);
            std::fwrite(&n, 4, 1, f);
            std::fwrite(ours.data(), sizeof(SimOut), n, f);
            std::fclose(f);
        }
    }
    std::printf("rigid bodies: %u simulations x %u steps, EulerODE and RungeODE\n", kSims, kSimSteps);
    std::vector<SimOut> ref;
    if (g_reference_dir) ref = read_records<SimOut>(std::string(g_reference_dir) + "/sims.res", "PXS1");
    if (ref.size() != ours.size()) {
        std::printf("    (no reference from simdump.exe)\n");
        return 0;
    }
    int bad = 0;
    for (int m = 0; m < 2; ++m) {
        int exact = 0;
        double worst = 0;
        bool finite = true;
        for (uint32_t i = 0; i < kSims; ++i) {
            bool same = true;
            for (uint32_t k = 0; k < kSimSteps; ++k) {
                const size_t at = (size_t(i) * 2 + size_t(m)) * kSimSteps + k;
                const SimOut &a = ours[at], &b = ref[at];
                same = same && !std::memcmp(&a, &b, sizeof a);
                double d = 0;
                for (int c = 0; c < 3; ++c) d += (double(a.state[c]) - b.state[c]) * (double(a.state[c]) - b.state[c]);
                d = __builtin_sqrt(d);
                if (!(d == d)) finite = false;
                if (d > worst) worst = d;
            }
            exact += same;
        }
        // Gross errors (a wrong field, a wrong offset) move the body by metres.
        const bool ok = finite && worst <= 1e-3;
        std::printf("    %s: %d/%u bit-exact over all steps, position error <= %.2g m%s\n", m ? "RungeODE" : "EulerODE", exact, kSims,
                    worst, ok ? "" : "  MISMATCH");
        bad += !ok;
    }
    return bad;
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

// Every town scene of the three releases (Towns/<town>/<scene>.ccf, not the backdrops):
// PT-BR's Country and UpnDownTown, PUE1's and PUE2's Suburb, PUE2's UpnDown. A town whose
// folder is not on the disc is another release's and is skipped; a scene missing from a
// town that is there fails.
const char* const kScenes[][2] = {
    {"Chinatown", "chinatown-express"}, {"Chinatown", "chinatown-bomb"},     {"Country", "country-express"},
    {"Country", "country-bomb"},         {"Docks", "docks-express"},          {"Docks", "docks-bomb"},
    {"Downtown", "downtown-express"},    {"Downtown", "downtown-bomb"},       {"Downtown", "downtown-stunt"},
    {"Suburb", "suburb-express"},        {"Suburb", "suburb-bomb"},           {"UpnDown", "UpnDown-express"},
    {"UpnDown", "UpnDown-bomb"},         {"UpnDownTown", "UpnDownTown-express"}, {"UpnDownTown", "UpnDownTown-bomb"},
};

int main(int argc, char** argv) {
    for (int i = 2; i + 1 < argc; i += 2) {
        if (!std::strcmp(argv[i], "--inputs")) g_input_dir = argv[i + 1];
        else if (!std::strcmp(argv[i], "--reference")) g_reference_dir = argv[i + 1];
    }
    if (argc < 2 || argc % 2) {
        std::fprintf(stderr, "usage: %s <disc-dir> [--inputs <dir>] [--reference <dir>]\n", argv[0]);
        return 2;
    }
    int bad = 0, scenes = 0;
    for (const auto& sc : kScenes) {
        std::error_code ec;
        if (!std::filesystem::is_directory(std::filesystem::path(argv[1]) / "Towns" / sc[0], ec)) continue;
        // In the arena (operator new), as the loader may keep the path.
        char* const path = new char[4096];
        std::snprintf(path, 4096, "%s/Towns/%s/%s.ccf", argv[1], sc[0], sc[1]);
        if (std::FILE* f = std::fopen(path, "rb")) {
            std::fclose(f);
        } else {
            std::fprintf(stderr, "%s: not found\n", path);
            return 2;
        }
        ++scenes;
        CcWorld* const world = new CcWorld;
        GtTextureGroup* const textures = new GtTextureGroup(nullptr);
        CcLoadedScene* const loaded = world->LoadScene(path, textures, 0, nullptr);
        if (!loaded) {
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
        bad += check_lines(sc[1], path, loaded);
        delete world;  // the rooms, objects, lights, BSPs and the loaded scene
        delete textures;
        delete[] path;
    }
    if (!scenes) {
        std::fprintf(stderr, "%s: no town scene of PT-BR, PUE1 or PUE2 (Towns/<town>/<scene>.ccf)\n", argv[1]);
        return 2;
    }
    bad += check_device();
    bad += check_sims();
    std::printf(bad ? "FAILED\n" : "ok\n");
    return bad ? 1 : 0;
}
