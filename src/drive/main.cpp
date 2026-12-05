// pux-drive: drive a car around a town in our engine (milestone 3).
//
//   pux-drive <disc-dir> [town, default country] [vehicle folder/stem, default Cars/City] [--shot out.png seconds]
//
// The town is drawn by the viewer's renderer and simulated by src/cc (loaded
// natively); the car is built from its .vcfg and model and runs the ported
// vehicle code (src/vehicle) under the ported scheduler at 100 Hz, fed by the
// real clock. Keys as the game's (0x41fa70): Up or A throttle, Down or Z brake
// (reverse when stopped), Left / Right steering, Space horn, keypad - / +
// camera distance; R respawns, Esc quits. The camera is a simple chase camera,
// not yet the game's (0x43a2b0). No other cars, packages or HUD of the game yet
// (milestone 4).
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "cc/gttexture.h"
#include "cc/loaded.h"
#include "cc/room.h"
#include "engine/scheduler.h"
#include "formats/ccf.h"
#include "formats/files.h"
#include "vehicle/build.h"
#include "vehicle/controls.h"
#include "vehicle/env_base.h"
#include "viewer/gl.h"
#include "viewer/hud.h"
#include "viewer/scene_gpu.h"

namespace fs = std::filesystem;
using namespace pux::vehicle;

namespace {

struct Mat4 {
    float m[16] = {};  // column-major
};
Mat4 mul(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
            r.m[c * 4 + rr] = s;
        }
    return r;
}
Mat4 perspective(float fovy_deg, float aspect, float zn, float zf) {
    const float f = 1.0f / std::tan(fovy_deg * 3.14159265f / 360.0f);
    Mat4 p;
    p.m[0] = f / aspect, p.m[5] = f, p.m[10] = (zf + zn) / (zn - zf), p.m[11] = -1, p.m[14] = 2 * zf * zn / (zn - zf);
    return p;
}
using V3 = viewer::Vec3;
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 norm(const V3& a) {
    const float l = std::sqrt(dot(a, a));
    return l > 0 ? V3{a[0] / l, a[1] / l, a[2] / l} : V3{0, 0, -1};
}
// A camera at eye looking at target (GL space).
Mat4 look_at(const V3& eye, const V3& target) {
    const V3 f = norm(sub(target, eye)), r = norm(cross(f, {0, 1, 0})), u = cross(r, f);
    Mat4 v;
    for (int i = 0; i < 3; ++i) v.m[i * 4 + 0] = r[i], v.m[i * 4 + 1] = u[i], v.m[i * 4 + 2] = -f[i];
    v.m[12] = -dot(r, eye), v.m[13] = -dot(u, eye), v.m[14] = dot(f, eye), v.m[15] = 1;
    return v;
}
V3 to_gl(const CcCoord3d& p) { return {p.x, p.y, -p.z}; }  // game -> GL (z negated, as the renderer loads)

// The car's model transform in GL space: the body's axes are R's rows (world =
// Rᵀ·local), the model's origin is the body's position minus Rᵀ·record+0x9c,
// and the model's vertices are placed relative to its "root" node (the
// blueprint the game instances), at root in the file.
Mat4 car_model(Car& car, const V3& root) {
    const float* m = car.body.R.m;
    const float cx = rec<float>(car, 0x9c), cy = rec<float>(car, 0xa0), cz = rec<float>(car, 0xa4);
    CcCoord3d o = car.body.pos;
    o.x -= m[0] * cx + m[3] * cy + m[6] * cz;
    o.y -= m[1] * cx + m[4] * cy + m[7] * cz;
    o.z -= m[2] * cx + m[5] * cy + m[8] * cz;
    Mat4 t;  // S · [Rᵀ | o] · S with S = diag(1, 1, -1)
    const float s[3] = {1, 1, -1};
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) t.m[c * 4 + r] = s[r] * m[c * 3 + r] * s[c];
    t.m[12] = o.x, t.m[13] = o.y, t.m[14] = -o.z, t.m[15] = 1;
    const V3 rg = {root[0], root[1], -root[2]};  // then minus the root, in GL space
    for (int r = 0; r < 3; ++r) t.m[12 + r] -= t.m[r] * rg[0] + t.m[4 + r] * rg[1] + t.m[8 + r] * rg[2];
    return t;
}

struct DriveEnv : EnvBase {
    Car* car = nullptr;
    SpawnPoint spawn;
    bool respawn = false;
    void restart(Car&, float mode) {
        if (mode == 0.0f) respawn = true;  // the game's restart: back to the start (after the step)
    }
};

struct CarTask : pux::engine::Task {
    Car* car = nullptr;
    DriveEnv* env = nullptr;
    void update() override {
        field<int32_t>(*car, 0x40) = int32_t(last_delta);  // the task base's fields the update reads
        field<float>(*car, 0x50) = delta;
        vehicle_update<float>(*car, *env);
        if (env->respawn) env->respawn = false, car_spawn<float>(*car, &env->spawn);
    }
};

// SDL keys to the DirectInput codes the game's handler uses.
int dik(SDL_Scancode s) {
    switch (s) {
    case SDL_SCANCODE_UP: return DIK_UP;
    case SDL_SCANCODE_DOWN: return DIK_DOWN;
    case SDL_SCANCODE_LEFT: return DIK_LEFT;
    case SDL_SCANCODE_RIGHT: return DIK_RIGHT;
    case SDL_SCANCODE_A: return DIK_A;
    case SDL_SCANCODE_Z: return DIK_Z;
    case SDL_SCANCODE_SPACE: return DIK_SPACE;
    case SDL_SCANCODE_KP_MINUS: return DIK_SUBTRACT;
    case SDL_SCANCODE_KP_PLUS: return DIK_ADD;
    default: return 0;
    }
}

bool write_ppm(const std::string& path, int w, int h, const std::vector<uint8_t>& bottom_up) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; --y)
        for (int x = 0; x < w; ++x) std::fwrite(&bottom_up[(size_t(y) * w + x) * 4], 1, 3, f);
    std::fclose(f);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    std::string shot;
    float shot_after = 3;
    if (auto it = std::find(args.begin(), args.end(), "--shot"); it != args.end() && it + 2 <= args.end() - 1) {
        shot = *(it + 1), shot_after = std::stof(*(it + 2));
        args.erase(it, it + 3);
    }
    if (args.empty()) {
        std::fprintf(stderr, "usage: %s <disc-dir> [town, e.g. country, downtown-stunt] [vehicle folder/stem] [--shot out.ppm seconds]\n", argv[0]);
        return 2;
    }
    const fs::path root = args[0];
    std::string town = args.size() > 1 ? args[1] : "country", variant = "express";
    if (auto d = town.find('-'); d != std::string::npos) variant = town.substr(d + 1), town = town.substr(0, d);
    const std::string vehicle = args.size() > 2 ? args[2] : "Cars/City";
    const std::string folder = vehicle.substr(0, vehicle.find('/')), stem = vehicle.substr(vehicle.find('/') + 1);
    const auto scene_path = pux::find_path(root, "Towns/" + town + "/" + town + "-" + variant + ".ccf");
    const auto model_path = pux::find_path(root, "Vehicles/" + folder + "/" + stem + ".ccf");
    if (!scene_path || !model_path) return std::fprintf(stderr, "town or vehicle not found\n"), 2;

    // The simulation: the town in src/cc, the car, its spawn point.
    char* path = new char[4096];  // in the arena: the loader may keep it
    std::snprintf(path, 4096, "%s", scene_path->string().c_str());
    CcWorld* world = new CcWorld;
    CcLoadedScene* loaded = world->LoadScene(path, new GtTextureGroup(nullptr), 0, nullptr);
    if (!loaded) return std::fprintf(stderr, "%s: LoadScene failed\n", path), 1;
    const auto data = pux::read_file(*scene_path);
    const auto scene = pux::ccf::parse(data, scene_path->filename().string());
    DriveEnv env;
    bool have_spawn = false;
    for (const auto& n : scene.nulls)
        if (auto mk = pux::ccf::marker(n); mk && mk->kind == pux::ccf::MarkerKind::Spawn) {
            env.spawn.pos = {n.srt.t[0], n.srt.t[1], n.srt.t[2]};
            env.spawn.room = loaded->GetRoomByReference(int(n.room));
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c) env.spawn.rot.m[r * 3 + c] = n.srt.rot[size_t(r)][size_t(c)];
            env.spawn.rot.scale = env.spawn.rot.inv_scale2 = 1;
            have_spawn = true;
            break;
        }
    if (!have_spawn) return std::fprintf(stderr, "no spawn point\n"), 1;
    static VehicleRecord rec;
    if (!load_vehicle_record(root.string().c_str(), folder.c_str(), stem.c_str(), rec)) return std::fprintf(stderr, "cannot load %s\n", vehicle.c_str()), 1;
    Car* car = new Car;
    CarBuildParams params;
    params.level_room = world;
    params.spawn = &env.spawn;
    build_car<float>(*car, rec, params);
    static Driver driver;
    car->driver = &driver;
    car->player = true;
    env.car = car;

    // The window and the renderer.
    if (!SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()), 1;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window* win = SDL_CreateWindow("PickUp Express - drive", 1280, 800, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!win) return std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()), 1;
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) return std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError()), 1;
    SDL_GL_SetSwapInterval(shot.empty() ? 1 : 0);  // a screenshot run must not wait for a display's vsync
    if (const char* missing = gl::load()) return std::fprintf(stderr, "OpenGL: %s missing\n", missing), 1;
    auto town_gpu = std::make_unique<viewer::SceneGpu>(root, *scene_path);
    auto car_gpu = std::make_unique<viewer::SceneGpu>(root, *model_path);
    V3 model_root{0, 0, 0};  // the model's "root" node in the file
    {
        const auto mdata = pux::read_file(*model_path);
        const auto model = pux::ccf::parse(mdata, model_path->filename().string());
        for (const auto* list : {&model.nulls, &model.null_blueprints})
            for (const auto& n : *list)
                if (pux::name_key_utf8(n.name.name) == "root") model_root = {n.srt.t[0], n.srt.t[1], n.srt.t[2]};
    }
    std::unique_ptr<viewer::Hud> hud;
    try {
        hud = std::make_unique<viewer::Hud>(root, "font150");
    } catch (...) {
    }
    viewer::DrawFlags town_flags, car_flags;
    town_flags.markers = false;
    car_flags.markers = car_flags.rooms = car_flags.backdrop = false;
    car_flags.cull = false;

    // The clock: the scheduler gets the performance counter, as the game gets QPC.
    pux::engine::Scheduler sched;
    sched.reset(int64_t(SDL_GetPerformanceCounter()), int64_t(SDL_GetPerformanceFrequency()));
    CarTask task;
    task.car = car, task.env = &env;
    sched.add_body(&task);

    float distance = 6.0f;
    V3 cam = sub(to_gl(car->body.pos), {0, -2.5f, -distance});
    const Uint64 t0 = SDL_GetTicksNS();
    bool running = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) running = false;
            if ((ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_KEY_UP) && !ev.key.repeat) {
                const bool down = ev.type == SDL_EVENT_KEY_DOWN;
                if (down && ev.key.scancode == SDL_SCANCODE_ESCAPE) running = false;
                if (down && ev.key.scancode == SDL_SCANCODE_R) car_spawn<float>(*car, &env.spawn);
                if (int k = dik(ev.key.scancode)) apply_key(*car, k, down);
            }
        }
        if (!shot.empty()) {  // scripted for a screenshot: throttle, then a left turn
            const float s = float(double(SDL_GetTicksNS() - t0) * 1e-9);
            set_throttle(*car, 1.0f);
            set_left(*car, s > shot_after * 0.6f ? 1.0f : 0.0f);
        }
        sched.tick(int64_t(SDL_GetPerformanceCounter()), false);

        // Chase camera: behind the car along its forward axis (R's third row), smoothed.
        const float* m = car->body.R.m;
        const V3 fwd = norm(V3{m[6], 0, -m[8]});
        const V3 target = sub(to_gl(car->body.pos), {0, -1.0f, 0});
        const V3 want = {target[0] - fwd[0] * distance, target[1] + 1.5f, target[2] - fwd[2] * distance};
        const float k = std::min(1.0f, sched.frame_delta() * 5.0f);
        for (int i = 0; i < 3; ++i) cam[i] += (want[i] - cam[i]) * k;
        distance = std::clamp(distance + (field<float>(*car, 0x120) - field<float>(*car, 0x11c)) * sched.frame_delta() * 5.0f, 3.0f, 20.0f);

        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(win, &w, &h);
        gl::glViewport(0, 0, w, h);
        gl::glClearColor(0.45f, 0.62f, 0.85f, 1.0f);
        gl::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        gl::glEnable(GL_DEPTH_TEST);
        const Mat4 proj = perspective(60.0f, float(w) / float(std::max(h, 1)), 0.25f, 4000.0f);
        const Mat4 vp = mul(proj, look_at(cam, target));
        const V3 view_dir = norm(sub(target, cam));
        town_gpu->draw(vp.m, cam, view_dir, w, h, town_flags);
        // The car's renderer picks LODs from the eye: give it the eye in the model's space.
        const Mat4 model = car_model(*car, model_root);
        const V3 rel = sub(cam, {model.m[12], model.m[13], model.m[14]});
        V3 eye_m, dir_m;
        for (int c = 0; c < 3; ++c) {
            const V3 axis = {model.m[c * 4], model.m[c * 4 + 1], model.m[c * 4 + 2]};
            eye_m[size_t(c)] = dot(axis, rel), dir_m[size_t(c)] = dot(axis, view_dir);
        }
        const Mat4 mvp = mul(vp, model);
        car_gpu->draw(mvp.m, eye_m, dir_m, w, h, car_flags);
        if (hud) {
            const float s = std::max(1.0f, std::floor(float(h) / 480.0f));
            char line[256];
            std::snprintf(line, sizeof line, "%s\n\x07%.0f km/h   gear %d   fuel %.0f%%", rec.model, double(std::fabs(field<float>(*car, 0x148)) * 3.6f),
                          field<int32_t>(*car, 0x134) + 1, double(field<float>(*car, 0x1128)));
            hud->draw(viewer::to_latin1(line), 8 * s, 6 * s, s, w, h);
        }
        if (!shot.empty() && double(SDL_GetTicksNS() - t0) * 1e-9 > shot_after) {
            std::vector<uint8_t> px(size_t(w) * h * 4);
            gl::glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            std::printf("%s %s; car at (%.1f, %.1f, %.1f), %.1f m/s\n", write_ppm(shot, w, h, px) ? "wrote" : "FAILED to write", shot.c_str(),
                        double(car->body.pos.x), double(car->body.pos.y), double(car->body.pos.z), double(field<float>(*car, 0x148)));
            running = false;
        }
        if (running) SDL_GL_SwapWindow(win);
    }
    car_gpu.reset();
    town_gpu.reset();
    hud.reset();  // its GL objects while the context is still there (as the viewer, 8.6)
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
