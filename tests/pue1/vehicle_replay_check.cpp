// PUE1's instance (src/pue1/vehicle first on the include path; 10.4.6): tests/vehicle_replay_check.cpp
// against a PUE1 disc and PUE1 recordings.
// pux-vehicle-replay-check <disc> <town .ccf relative to the disc> <vehicle folder/stem> <recording.pxr>
//
// A recording of the original game (pxrec; docs/dev/replay.md) replayed in our
// engine for the player's car: the car is built (src/vehicle/build.h) at the
// town's spawn point that puts it where the recording starts, then before each
// of its updates the recorded controls (VEHIN's +0x104..+0x123: throttle,
// brake, steering, axes, zoom) are written into it and the ported vehicle_update runs. Compared, update by update, with
// what the original's car did: the forces it applied (FORCE records: ApplyForce,
// ApplyImpulse, StaticCollision from Pickup.exe's code) and its state after each
// EulerODE (ODE records). The other cars are not simulated (an AI car touching
// the player's ends the comparison's meaning), and the native build computes in
// float (decision B), so the report gives how long the replay stays bit-exact
// and how the position error grows after that.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "cc/gttexture.h"
#include "cc/release.h"
#include "cc/loaded.h"
#include "cc/room.h"
#include "cc/native/platform.h"
#include "formats/ccf.h"
#include "formats/files.h"
#include "vehicle/build.h"
#include "vehicle/env_base.h"

using namespace pux::pue1::vehicle;

namespace {

struct Event {  // a FORCE record: kind, two vectors, the last argument
    uint32_t kind;
    float a[3], b[3];
    uint32_t last;
    bool operator==(const Event& o) const { return !std::memcmp(this, &o, sizeof *this); }
};
struct Step {
    uint8_t controls[0x30];
    std::vector<Event> events;
    std::vector<float> ode;  // dt then the 13 state floats, after EulerODE
};

// The player's updates in a recording: the car whose controls are all 0 or 1.
bool read_player(const std::string& path, std::vector<Step>& steps, uint32_t& car_addr) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<uint8_t> d;
    uint8_t buf[1 << 16];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) d.insert(d.end(), buf, buf + n);
    std::fclose(f);
    if (d.size() < 4 || std::memcmp(d.data(), "PXR1", 4)) return false;
    struct Rec {
        uint8_t type;
        uint32_t value;
        const uint8_t* p;
        unsigned size;
    };
    std::vector<Rec> recs;
    std::map<uint32_t, bool> digital;  // car -> every control value 0 or 1 so far
    for (size_t pos = 4; pos + 8 <= d.size();) {
        Rec r{d[pos], 0, nullptr, unsigned(d[pos + 2]) | unsigned(d[pos + 3]) << 8};
        std::memcpy(&r.value, &d[pos + 4], 4);
        r.p = &d[pos + 8];
        pos += 8 + r.size;
        if (pos > d.size()) break;
        recs.push_back(r);
        if (r.type == 11) {
            bool& ok = digital.try_emplace(r.value, true).first->second;
            for (int i = 0; i < 6; ++i) {
                float v;
                std::memcpy(&v, r.p + 4 * i, 4);
                if (v != 0.0f && v != 1.0f) ok = false;
            }
        }
    }
    car_addr = 0;
    for (const auto& [c, ok] : digital)
        if (ok) car_addr = c;
    if (!car_addr) return false;
    const uint32_t body = car_addr + 0x1150;
    for (const Rec& r : recs) {
        if (r.type == 11 && r.value == car_addr) {
            steps.push_back({});
            std::memcpy(steps.back().controls, r.p, 0x30);
        } else if (!steps.empty() && r.value == body) {
            if (r.type == 10 && r.size == sizeof(Event)) {
                Event e;
                std::memcpy(&e, r.p, sizeof e);
                steps.back().events.push_back(e);
            } else if (r.type == 8 && steps.back().ode.empty()) {
                steps.back().ode.resize(r.size / 4);
                std::memcpy(steps.back().ode.data(), r.p, r.size);
            }
        }
    }
    return !steps.empty();
}

struct Observer : pux::cc::PhysObserver {
    CcRigidBody* body = nullptr;
    std::vector<Event> events;
    std::vector<float> ode;
    void step(CcODE& o, float dt) override {
        if (&o != static_cast<CcODE*>(body) || !ode.empty()) return;
        ode.push_back(dt);
        const float* s = &body->pos.x;  // pos, quaternion, momentum, angular momentum
        ode.insert(ode.end(), s, s + 13);
    }
    void force(CcRigidBody& b, int kind, const CcCoord3d& a, const CcCoord3d& c, unsigned last) override {
        if (&b != body) return;
        Event e{uint32_t(kind), {a.x, a.y, a.z}, {c.x, c.y, c.z}, last};
        events.push_back(e);
    }
};

}  // namespace

static int check_main(int argc, char** argv) {
    pux::cc::g_pue1 = true;  // PUE1's engine (src/cc/release.h)
    if (argc != 5) {
        std::fprintf(stderr, "usage: %s <disc> <town .ccf relative to the disc> <vehicle folder/stem> <recording.pxr>\n", argv[0]);
        return 2;
    }
    std::vector<Step> steps;
    uint32_t car_addr = 0;
    if (!read_player(argv[4], steps, car_addr)) return std::fprintf(stderr, "%s: no player car found\n", argv[4]), 2;
    const std::string vehicle = argv[3];
    const std::string folder = vehicle.substr(0, vehicle.find('/')), stem = vehicle.substr(vehicle.find('/') + 1);

    char* path = new char[4096];
    std::snprintf(path, 4096, "%s/%s", argv[1], argv[2]);
    CcWorld* world = new CcWorld;
    CcLoadedScene* loaded = world->LoadScene(path, new GtTextureGroup(nullptr), 0, nullptr);
    if (!loaded) return std::fprintf(stderr, "%s: LoadScene failed\n", path), 2;
    const auto data = pux::read_file(path);
    const auto scene = pux::ccf::parse(data, argv[2]);
    static VehicleRecord rec;
    if (!load_vehicle_record(argv[1], folder.c_str(), stem.c_str(), rec)) return std::fprintf(stderr, "cannot load %s\n", argv[3]), 2;

    // The spawn point that puts the car nearest the first recorded state.
    const float* first = steps.front().ode.empty() ? nullptr : &steps.front().ode[1];
    if (!first) return std::fprintf(stderr, "no state for the first update\n"), 2;
    Car* car = nullptr;
    double best = 1e30;
    std::string best_name;
    for (const auto& n : scene.nulls) {
        auto mk = pux::ccf::marker(n);
        if (!mk || mk->kind != pux::ccf::MarkerKind::Spawn) continue;
        SpawnPoint sp;
        sp.pos = {n.srt.t[0], n.srt.t[1], n.srt.t[2]};
        sp.room = loaded->GetRoomByReference(int(n.room));
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c) sp.rot.m[r * 3 + c] = n.srt.rot[size_t(r)][size_t(c)];
        sp.rot.scale = sp.rot.inv_scale2 = 1;
        Car* c = new Car;
        CarBuildParams params;
        params.level_room = world;
        params.spawn = &sp;
        build_car<float>(*c, rec, params);
        const double dx = double(c->body.pos.x) - first[0], dz = double(c->body.pos.z) - first[2];
        if (dx * dx + dz * dz < best) best = dx * dx + dz * dz, car = c, best_name = n.name.name;
    }
    if (!car) return std::fprintf(stderr, "no spawn point\n"), 2;
    static Driver driver;
    car->driver = &driver;
    car->player = true;
    std::printf("player car %08x, %zu updates; %s at spawn %s (%.2f m from the first recorded position)\n", car_addr, steps.size(), rec.model,
                best_name.c_str(), std::sqrt(best));

    Observer obs;
    obs.body = &car->body;
    pux::cc::g_phys_observer = &obs;
    EnvBase env;
    size_t exact_states = 0, exact_forces = 0, first_state_diff = SIZE_MAX, first_force_diff = SIZE_MAX;
    double err_at[4] = {-1, -1, -1, -1};  // position error after 1, 5, 10, 20 s
    size_t over_1cm = SIZE_MAX, over_1m = SIZE_MAX;
    for (size_t k = 0; k < steps.size(); ++k) {
        const Step& s = steps[k];
        std::memcpy(car->raw + 0x104, s.controls, 0x20);  // the controls only; +0x124..+0x133 are the update's own state
        field<int32_t>(*car, 0x40) = 1000;
        field<float>(*car, 0x50) = s.ode.empty() ? 0.01f : s.ode[0];
        obs.events.clear(), obs.ode.clear();
        vehicle_update<float>(*car, env);
        const bool forces_same = obs.events == s.events;
        exact_forces += forces_same;
        if (!forces_same && first_force_diff == SIZE_MAX) {
            first_force_diff = k;
            std::printf("  forces differ first at update %zu: ours %zu, the original's %zu\n", k, obs.events.size(), s.events.size());
            for (size_t i = 0; i < std::max(obs.events.size(), s.events.size()) && i < 8; ++i) {
                auto show = [](const char* who, const std::vector<Event>& v, size_t i) {
                    if (i >= v.size()) return std::printf("    %s -\n", who), void();
                    const Event& e = v[i];
                    std::printf("    %s kind %u (%.6g %.6g %.6g) (%.6g %.6g %.6g) %u\n", who, e.kind, double(e.a[0]), double(e.a[1]), double(e.a[2]),
                                double(e.b[0]), double(e.b[1]), double(e.b[2]), e.last);
                };
                show("ours", obs.events, i), show("orig", s.events, i);
            }
        }
        if (s.ode.size() == 14 && obs.ode.size() == 14) {
            const bool same = !std::memcmp(obs.ode.data(), s.ode.data(), 14 * 4);
            exact_states += same;
            if (!same && first_state_diff == SIZE_MAX) {
                first_state_diff = k;
                std::printf("  state differs first at update %zu (controls throttle %g brake %g left %g right %g):\n", k, double(field<float>(*car, 0x104)),
                            double(field<float>(*car, 0x108)), double(field<float>(*car, 0x10c)), double(field<float>(*car, 0x110)));
                static const char* names[14] = {"dt", "pos.x", "pos.y", "pos.z", "q.w", "q.x", "q.y", "q.z", "P.x", "P.y", "P.z", "L.x", "L.y", "L.z"};
                for (int i = 0; i < 14; ++i)
                    if (std::memcmp(&obs.ode[size_t(i)], &s.ode[size_t(i)], 4))
                        std::printf("    %-5s ours %.9g, the original's %.9g\n", names[i], double(obs.ode[size_t(i)]), double(s.ode[size_t(i)]));
            }
            double e = 0;
            for (int i = 1; i <= 3; ++i) e += (double(obs.ode[size_t(i)]) - s.ode[size_t(i)]) * (double(obs.ode[size_t(i)]) - s.ode[size_t(i)]);
            e = std::sqrt(e);
            if (e > 0.01 && over_1cm == SIZE_MAX) over_1cm = k;
            if (e > 1 && over_1m == SIZE_MAX) over_1m = k;
            const size_t marks[4] = {100, 500, 1000, 2000};
            for (int m = 0; m < 4; ++m)
                if (k + 1 == marks[m]) err_at[m] = e;
        }
    }
    pux::cc::g_phys_observer = nullptr;
    auto at = [](size_t k) { return k == SIZE_MAX ? std::string("never") : "update " + std::to_string(k) + " (" + std::to_string(double(k) / 100) + " s)"; };
    std::printf("states bit-exact: %zu of %zu; first difference: %s\n", exact_states, steps.size(), at(first_state_diff).c_str());
    std::printf("forces bit-exact: %zu of %zu updates; first difference: %s\n", exact_forces, steps.size(), at(first_force_diff).c_str());
    std::printf("position error over 1 cm from %s, over 1 m from %s\n", at(over_1cm).c_str(), at(over_1m).c_str());
    std::printf("position error after 1 s %.3g m, 5 s %.3g m, 10 s %.3g m, 20 s %.3g m\n", err_at[0], err_at[1], err_at[2], err_at[3]);
    return 0;
}

// On a stack inside the arena, as pux-game runs the game: the check keeps the
// original's objects on its stack, and their pointers are 32-bit arena offsets
// (src/cc/native/stack.cpp; Linux and macOS x86-64 have their stacks far away).
int main(int argc, char** argv) {
    struct Args {
        int argc;
        char** argv;
        int r;
    } a{argc, argv, 0};
    pux::cc::native::run_on_stack(
        [](void* p) {
            auto* a = static_cast<Args*>(p);
            a->r = check_main(a->argc, a->argv);
        },
        &a, 64ul << 20);
    return a.r;
}
