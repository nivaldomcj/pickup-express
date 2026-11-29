// pux-vehicle-drive-check <disc> [town scene, default Towns/Country/country-express.ccf] [vehicle folder/stem, default Cars/City]
//
// The whole native chain without a window: the town loaded by src/cc, a car
// built from its .vcfg and model (src/vehicle/build.h) at the town's first
// spawn point, and the ported vehicle code run by the ported scheduler at
// 100 Hz: throttle for 7 s (left from 1.5 s, right from 4 s), then braking. Prints the car's state every second and fails on NaN, on a car
// that never moves, or on one that falls through the ground. (A sanity check
// of the integration; the port's faithfulness is pux-vehicle-snapshot-check's.)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "cc/gttexture.h"
#include "cc/loaded.h"
#include "cc/room.h"
#include "engine/scheduler.h"
#include "formats/ccf.h"
#include "formats/files.h"
#include "vehicle/build.h"
#include "vehicle/controls.h"
#include "vehicle/env_base.h"

using namespace pux::vehicle;

namespace {

struct CarTask : pux::engine::Task {
    Car* car = nullptr;
    EnvBase* env = nullptr;
    void update() override {
        // The task base's fields the update reads: ticks per step (+0x40) and dt (+0x50).
        field<int32_t>(*car, 0x40) = int32_t(last_delta);
        field<float>(*car, 0x50) = delta;
        vehicle_update<float>(*car, *env);
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <disc> [town scene] [vehicle folder/stem]\n", argv[0]);
        return 2;
    }
    const std::string disc = argv[1];
    const std::string scene_rel = argc > 2 ? argv[2] : "Towns/Country/country-express.ccf";
    const std::string vehicle = argc > 3 ? argv[3] : "Cars/City";
    const std::string folder = vehicle.substr(0, vehicle.find('/')), stem = vehicle.substr(vehicle.find('/') + 1);

    // The town: src/cc for the physics, src/formats for the spawn points.
    char* path = new char[4096];
    std::snprintf(path, 4096, "%s/%s", disc.c_str(), scene_rel.c_str());
    CcWorld* world = new CcWorld;
    CcLoadedScene* loaded = world->LoadScene(path, new GtTextureGroup(nullptr), 0, nullptr);
    if (!loaded) return std::fprintf(stderr, "%s: LoadScene failed\n", path), 1;
    const auto data = pux::read_file(path);
    const auto scene = pux::ccf::parse(data, scene_rel);
    const pux::ccf::Node* spawn = nullptr;
    for (const auto& n : scene.nulls)
        if (auto m = pux::ccf::marker(n); m && m->kind == pux::ccf::MarkerKind::Spawn) {
            spawn = &n;
            break;
        }
    if (!spawn) return std::fprintf(stderr, "no spawn point in %s\n", path), 1;

    // The car.
    static VehicleRecord rec;
    if (!load_vehicle_record(disc.c_str(), folder.c_str(), stem.c_str(), rec)) return std::fprintf(stderr, "cannot load %s\n", vehicle.c_str()), 1;
    SpawnPoint sp;
    sp.pos = {spawn->srt.t[0], spawn->srt.t[1], spawn->srt.t[2]};
    sp.room = loaded->GetRoomByReference(int(spawn->room));
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) sp.rot.m[r * 3 + c] = spawn->srt.rot[size_t(r)][size_t(c)];
    sp.rot.scale = 1, sp.rot.inv_scale2 = 1;
    Car* car = new Car;
    CarBuildParams params;
    params.level_room = world;
    params.spawn = &sp;
    build_car<float>(*car, rec, params);
    static Driver driver;  // after the build, which resets the car
    car->driver = &driver;
    std::printf("%s at %s (%.2f, %.2f, %.2f), room %s; %d wheels, mass %.0f\n", rec.model, spawn->name.name.c_str(), double(sp.pos.x),
                double(sp.pos.y), double(sp.pos.z), sp.room ? "found" : "MISSING", car->nwheels, double(field<float>(*car, 0xe0)));

    EnvBase env;
    pux::engine::Scheduler sched;
    sched.reset(0, 100000);
    CarTask task;
    task.car = car, task.env = &env;
    sched.add_body(&task);
    const CcCoord3d start = car->body.pos;
    double travelled = 0, lowest = start.y;
    bool bad = false;
    for (int frame = 1; frame <= 12 * 60; ++frame) {  // 60 frames per second
        const float sec = float(frame - 1) / 60;
        set_throttle(*car, sec < 7 ? 1.0f : 0.0f);
        set_left(*car, sec >= 1.5f && sec < 4 ? 1.0f : 0.0f);
        set_right(*car, sec >= 4 && sec < 7 ? 1.0f : 0.0f);
        set_brake(*car, sec >= 7 ? 1.0f : 0.0f);
        const CcCoord3d before = car->body.pos;
        sched.tick(int64_t(frame) * 100000 / 60, false);
        const CcCoord3d& p = car->body.pos;
        const double dx = double(p.x) - before.x, dy = double(p.y) - before.y, dz = double(p.z) - before.z;
        travelled += std::sqrt(dx * dx + dy * dy + dz * dz);
        lowest = std::min(lowest, double(p.y));
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) bad = true;
        if (frame == 60 * 3) {  // turning left: which axis of R the velocity follows (diagnostic)
            const float* m = car->body.R.m;
            const CcCoord3d v = car->body.vel;
            const double n = std::sqrt(double(v.x) * v.x + double(v.z) * v.z);
            std::printf("  turning: velocity (%.3f, %.3f), R row 2 (%.3f, %.3f), R column 2 (%.3f, %.3f)\n", v.x / n, v.z / n, double(m[6]), double(m[8]), double(m[2]), double(m[8]));
        }
        if (frame % 60 == 0)
            std::printf("  t=%2ds pos (%8.2f, %6.2f, %8.2f) speed %6.2f m/s gear %d fuel %.2f wheels on ground %d%d%d%d\n", frame / 60,
                        double(p.x), double(p.y), double(p.z), double(field<float>(*car, 0x148)), field<int32_t>(*car, 0x134),
                        double(field<float>(*car, 0x1128)), car->wheels[0].raw[0x14], car->wheels[1].raw[0x14], car->wheels[2].raw[0x14],
                        car->wheels[3].raw[0x14]);
    }
    const bool fell = lowest < start.y - 20;
    std::printf("travelled %.1f m, lowest y %.2f (start %.2f)%s%s\n", travelled, lowest, double(start.y), bad ? ", NaN" : "", fell ? ", FELL" : "");
    const bool ok = !bad && !fell && travelled > 5;
    std::printf(ok ? "ok\n" : "FAILED\n");
    return ok ? 0 : 1;
}
