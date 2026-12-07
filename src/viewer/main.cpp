// PickUp Express town viewer (milestone 1): loads .ccf scenes and .gti
// textures straight from the player's extracted disc and flies a free camera.
//
// usage: pux-viewer <disc-dir> [scene]
//   scene: "country" / "downtown-stunt" / ... (Towns\<t>\<t>-<variant>.ccf,
//   variant defaults to "express") or a path to any .ccf (cars, packages).
// Controls: docs/port/viewer.md
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "formats/files.h"
#include "formats/reader.h"
#include "viewer/gl.h"
#include "viewer/hud.h"
#include "viewer/scene_gpu.h"

namespace fs = std::filesystem;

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
    p.m[0] = f / aspect;
    p.m[5] = f;
    p.m[10] = (zf + zn) / (zn - zf);
    p.m[11] = -1;
    p.m[14] = 2 * zf * zn / (zn - zf);
    return p;
}

// camera looking along (yaw, pitch); yaw 0 = -z in GL space (+z in the game)
Mat4 view_matrix(const viewer::Vec3& eye, float yaw, float pitch) {
    const float cp = std::cos(pitch), sp = std::sin(pitch), cy = std::cos(yaw), sy = std::sin(yaw);
    const viewer::Vec3 fwd{sy * cp, sp, -cy * cp};
    const viewer::Vec3 right{cy, 0, sy};
    const viewer::Vec3 up{right[1] * fwd[2] - right[2] * fwd[1], right[2] * fwd[0] - right[0] * fwd[2],
                          right[0] * fwd[1] - right[1] * fwd[0]};
    Mat4 v;
    for (int i = 0; i < 3; ++i) {
        v.m[i * 4 + 0] = right[i];
        v.m[i * 4 + 1] = up[i];
        v.m[i * 4 + 2] = -fwd[i];
    }
    auto dot = [](const viewer::Vec3& a, const viewer::Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    v.m[12] = -dot(right, eye);
    v.m[13] = -dot(up, eye);
    v.m[14] = dot(fwd, eye);
    v.m[15] = 1;
    return v;
}

// All scenes worth flying around: towns first, then everything else.
std::vector<fs::path> list_scenes(const fs::path& root) {
    std::vector<fs::path> towns, others;
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        if (!e.is_regular_file() || pux::name_key_utf8(e.path().extension().string()) != ".ccf") continue;
        const std::string stem = pux::name_key_utf8(e.path().stem().string());
        if (stem == "backdrop") continue;
        (stem.find('-') != std::string::npos ? towns : others).push_back(e.path());
    }
    std::sort(towns.begin(), towns.end());
    std::sort(others.begin(), others.end());
    towns.insert(towns.end(), others.begin(), others.end());
    return towns;
}

fs::path resolve_scene(const fs::path& root, const std::string& arg) {
    if (fs::is_regular_file(arg)) return arg;
    std::string town = arg, variant = "express";
    if (auto dash = arg.find('-'); dash != std::string::npos) {
        town = arg.substr(0, dash);
        variant = arg.substr(dash + 1);
    }
    if (auto p = pux::find_path(root, "Towns/" + town + "/" + town + "-" + variant + ".ccf")) return *p;
    throw pux::FormatError("scene not found: " + arg + " (try country, downtown-stunt, a .ccf path)");
}

struct Camera {
    viewer::Vec3 eye{};
    float yaw = 0, pitch = -0.6f;
};

Camera overview(const viewer::SceneGpu& s) {
    const auto lo = s.bounds_min(), hi = s.bounds_max();
    Camera c;
    const float cx = (lo[0] + hi[0]) / 2, cz = (lo[2] + hi[2]) / 2;
    const float size = std::max(hi[0] - lo[0], hi[2] - lo[2]);
    c.eye = {cx, hi[1] + size * 0.45f, cz + size * 0.6f};  // south of the centre, looking north
    c.yaw = 0;
    c.pitch = -0.65f;
    return c;
}

// Uncompressed (stored-deflate) PNG of an RGBA framebuffer read bottom-up.
bool write_png(const std::string& path, int w, int h, const std::vector<uint8_t>& bottom_up) {
    auto crc = [](const uint8_t* d, size_t n, uint32_t c = 0xFFFFFFFFu) {
        for (size_t i = 0; i < n; ++i) {
            c ^= d[i];
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
        }
        return c;
    };
    std::vector<uint8_t> raw;
    for (int y = h - 1; y >= 0; --y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) {
            const uint8_t* p = &bottom_up[(size_t(y) * w + x) * 4];
            raw.insert(raw.end(), {p[0], p[1], p[2]});
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t i = 0; i < raw.size(); i += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - i);
        z.push_back(i + n == raw.size() ? 1 : 0);
        z.insert(z.end(), {uint8_t(n), uint8_t(n >> 8), uint8_t(~n), uint8_t(~n >> 8)});
        z.insert(z.end(), raw.begin() + long(i), raw.begin() + long(i + n));
    }
    const uint32_t adler = (b << 16) | a;
    z.insert(z.end(), {uint8_t(adler >> 24), uint8_t(adler >> 16), uint8_t(adler >> 8), uint8_t(adler)});
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    auto put32 = [&](uint32_t v) { uint8_t be[4] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)}; std::fwrite(be, 1, 4, f); };
    auto chunk = [&](const char* type, const std::vector<uint8_t>& d) {
        put32(uint32_t(d.size()));
        std::vector<uint8_t> td(type, type + 4);
        td.insert(td.end(), d.begin(), d.end());
        std::fwrite(td.data(), 1, td.size(), f);
        put32(~crc(td.data(), td.size()));
    };
    std::fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    chunk("IHDR", {uint8_t(w >> 24), uint8_t(w >> 16), uint8_t(w >> 8), uint8_t(w), uint8_t(h >> 24),
                   uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), 8, 2, 0, 0, 0});
    chunk("IDAT", z);
    chunk("IEND", {});
    std::fclose(f);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    // --shot <file.png> [x y z yaw pitch]: render one frame, save it, exit (for checks)
    std::vector<std::string> args(argv + 1, argv + argc);
    std::string shot;
    std::vector<float> shot_cam;
    if (auto it = std::find(args.begin(), args.end(), "--shot"); it != args.end() && it + 1 != args.end()) {
        shot = *(it + 1);
        auto rest = it + 2;
        for (; rest != args.end() && shot_cam.size() < 5; ++rest) shot_cam.push_back(std::stof(*rest));
        args.erase(it, rest);
    }
    if (args.empty() || args.size() > 2) {
        std::fprintf(stderr, "usage: %s <disc-dir> [country|downtown-stunt|...|file.ccf] [--shot out.png [x y z yaw pitch]]\n", argv[0]);
        return 2;
    }
    const fs::path root = args[0];
    std::vector<fs::path> scenes;
    size_t current = 0;
    try {
        scenes = list_scenes(root);
        const fs::path first = resolve_scene(root, args.size() == 2 ? args[1] : "country");
        auto it = std::find(scenes.begin(), scenes.end(), first);
        if (it == scenes.end()) { scenes.insert(scenes.begin(), first); current = 0; }
        else current = size_t(it - scenes.begin());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window* win = SDL_CreateWindow("PickUp Express viewer", 1280, 800,
                                       SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!win) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) {
        std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetSwapInterval(1);
    if (const char* missing = gl::load()) {
        std::fprintf(stderr, "OpenGL function missing: %s\n", missing);
        return 1;
    }
    std::printf("OpenGL %s, %s\n", reinterpret_cast<const char*>(gl::glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(gl::glGetString(GL_RENDERER)));

    std::unique_ptr<viewer::Hud> hud;
    try {
        hud = std::make_unique<viewer::Hud>(root, "font150");
    } catch (const std::exception& e) {
        std::fprintf(stderr, "no HUD: %s\n", e.what());
    }
    bool show_hud = true;
    std::unique_ptr<viewer::SceneGpu> scene;
    Camera cam;
    auto load = [&](size_t i) {
        const Uint64 t0 = SDL_GetTicks();
        try {
            scene = std::make_unique<viewer::SceneGpu>(root, scenes[i]);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "%s\n", e.what());
            return false;
        }
        for (const auto& w : scene->warnings) std::fprintf(stderr, "warning: %s\n", w.c_str());
        std::printf("%s: %zu triangles, %zu markers, %zu AI links (%.0f ms), loaded in %llu ms\n",
                    scenes[i].string().c_str(), scene->triangles(), scene->marker_count(), scene->ai_links(),
                    scene->ai_graph_ms(), static_cast<unsigned long long>(SDL_GetTicks() - t0));
        cam = overview(*scene);
        current = i;
        return true;
    };
    if (!load(current)) return 1;

    // PUX_VIEWER_FLAGS for --shot: letters toggle like the keys (e.g. "n" = AI points on)
    viewer::DrawFlags flags;
    if (const char* fl = SDL_getenv("PUX_VIEWER_FLAGS"))
        for (const char* c = fl; *c; ++c) {
            if (*c == 'l') flags.vertex_light = !flags.vertex_light;
            if (*c == 'p') flags.portals = !flags.portals;
            if (*c == 'o') flags.lod = !flags.lod;
            if (*c == 'f') flags.wireframe = !flags.wireframe;
            if (*c == 'm') flags.markers = !flags.markers;
            if (*c == 'n') flags.ai_points = !flags.ai_points;
            if (*c == 'i') flags.hidden = !flags.hidden;
            if (*c == 'c') flags.cull = !flags.cull;
            if (*c == 'b') flags.backdrop = !flags.backdrop;
            if (*c == 'r') flags.rooms = !flags.rooms;
        }
    if (shot_cam.size() == 5) {
        cam.eye = {shot_cam[0], shot_cam[1], -shot_cam[2]};  // game coordinates in, GL space here
        cam.yaw = shot_cam[3];
        cam.pitch = shot_cam[4];
    }
    bool running = true, mouse_look = false;
    Uint64 last = SDL_GetTicksNS(), fps_t0 = last;
    int frames = 0;
    float fps = 0;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_EVENT_QUIT: running = false; break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if (ev.button.button == SDL_BUTTON_RIGHT) { mouse_look = true; SDL_SetWindowRelativeMouseMode(win, true); }
                    break;
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    if (ev.button.button == SDL_BUTTON_RIGHT) { mouse_look = false; SDL_SetWindowRelativeMouseMode(win, false); }
                    break;
                case SDL_EVENT_MOUSE_MOTION:
                    if (mouse_look) {
                        cam.yaw += ev.motion.xrel * 0.003f;
                        cam.pitch = std::clamp(cam.pitch - ev.motion.yrel * 0.003f, -1.55f, 1.55f);
                    }
                    break;
                case SDL_EVENT_KEY_DOWN:
                    switch (ev.key.key) {
                        case SDLK_ESCAPE: running = false; break;
                        case SDLK_L: flags.vertex_light = !flags.vertex_light; break;
                        case SDLK_P: flags.portals = !flags.portals; break;
                        case SDLK_O: flags.lod = !flags.lod; break;
                        case SDLK_F: flags.wireframe = !flags.wireframe; break;
                        case SDLK_M: flags.markers = !flags.markers; break;
                        case SDLK_H: show_hud = !show_hud; break;
                        case SDLK_N: flags.ai_points = !flags.ai_points; break;
                        case SDLK_I: flags.hidden = !flags.hidden; break;
                        case SDLK_C: flags.cull = !flags.cull; break;
                        case SDLK_B: flags.backdrop = !flags.backdrop; break;
                        case SDLK_R: flags.rooms = !flags.rooms; break;
                        case SDLK_HOME: cam = overview(*scene); break;
                        case SDLK_PAGEDOWN: load((current + 1) % scenes.size()); break;
                        case SDLK_PAGEUP: load((current + scenes.size() - 1) % scenes.size()); break;
                        default: break;
                    }
                    break;
                default: break;
            }
        }

        const Uint64 now = SDL_GetTicksNS();
        const float dt = float(double(now - last) * 1e-9);
        last = now;
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const float speed = (keys[SDL_SCANCODE_LSHIFT] ? 120.0f : 30.0f) * dt;
        const float cy = std::cos(cam.yaw), sy = std::sin(cam.yaw), cp = std::cos(cam.pitch), sp = std::sin(cam.pitch);
        const viewer::Vec3 fwd{sy * cp, sp, -cy * cp}, right{cy, 0, sy};
        auto move = [&](const viewer::Vec3& d, float s) { for (int i = 0; i < 3; ++i) cam.eye[i] += d[i] * s; };
        if (keys[SDL_SCANCODE_W]) move(fwd, speed);
        if (keys[SDL_SCANCODE_S]) move(fwd, -speed);
        if (keys[SDL_SCANCODE_D]) move(right, speed);
        if (keys[SDL_SCANCODE_A]) move(right, -speed);
        if (keys[SDL_SCANCODE_E] || keys[SDL_SCANCODE_SPACE]) cam.eye[1] += speed;
        if (keys[SDL_SCANCODE_Q] || keys[SDL_SCANCODE_LCTRL]) cam.eye[1] -= speed;
        if (keys[SDL_SCANCODE_LEFT]) cam.yaw -= 1.5f * dt;
        if (keys[SDL_SCANCODE_RIGHT]) cam.yaw += 1.5f * dt;
        if (keys[SDL_SCANCODE_UP]) cam.pitch = std::min(cam.pitch + 1.0f * dt, 1.55f);
        if (keys[SDL_SCANCODE_DOWN]) cam.pitch = std::max(cam.pitch - 1.0f * dt, -1.55f);

        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(win, &w, &h);
        gl::glViewport(0, 0, w, h);
        gl::glClearColor(0.45f, 0.62f, 0.85f, 1.0f);
        gl::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        gl::glEnable(GL_DEPTH_TEST);
        const Mat4 vp = mul(perspective(60.0f, float(w) / float(std::max(h, 1)), 0.25f, 4000.0f),
                            view_matrix(cam.eye, cam.yaw, cam.pitch));
        scene->draw(vp.m, cam.eye, fwd, w, h, flags);
        if (hud && show_hud) {
            // the original UI is 640x480: scale the game font by whole steps of that
            const float s = std::max(1.0f, std::floor(float(h) / 480.0f));
            char line[512];
            const std::string room = scene->last_room();
            char room_line[160] = "";
            if (!room.empty())
                std::snprintf(room_line, sizeof room_line, "   room %s, %zu visits", room.c_str(),
                              scene->last_room_visits());
            std::snprintf(line, sizeof line, "%s\n\x07%zu / %zu triangles   %.0f fps%s\n%s%s%s%s%s%s%s%s",
                          scenes[current].filename().string().c_str(), scene->last_drawn_triangles(),
                          scene->triangles(), double(fps), room_line, flags.markers ? "\x02Markers  " : "",
                          flags.ai_points ? "\x03" "AI  " : "", flags.vertex_light ? "" : "\x04No light  ",
                          flags.lod ? "" : "\x06LOD off  ", flags.hidden ? "\x05Hidden shown  " : "",
                          flags.cull ? "" : "\x05No culling  ", flags.backdrop ? "" : "\x05No backdrop  ",
                          flags.rooms ? "" : "\x05No rooms");
            hud->draw(viewer::to_latin1(line), 8 * s, 6 * s, s, w, h);
        }
        if (!shot.empty()) {
            std::vector<uint8_t> px(size_t(w) * h * 4);
            gl::glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            const bool ok = write_png(shot, w, h, px);
            std::printf("%s %s (%dx%d, %zu triangles drawn)\n", ok ? "wrote" : "FAILED to write", shot.c_str(), w,
                        h, scene->last_drawn_triangles());
            running = false;
        }
        SDL_GL_SwapWindow(win);

        ++frames;
        if (now - fps_t0 > 500'000'000) {
            fps = float(frames * 1e9 / double(now - fps_t0));
            frames = 0;
            fps_t0 = now;
            char title[512];
            std::snprintf(title, sizeof title, "PickUp Express viewer - %s - %zu/%zu tris - %.0f fps%s%s%s",
                          scenes[current].filename().string().c_str(), scene->last_drawn_triangles(),
                          scene->triangles(), double(fps), flags.vertex_light ? "" : " - no light",
                          flags.portals ? " - portals" : "", flags.lod ? "" : " - LOD off");
            SDL_SetWindowTitle(win, title);
        }
    }
    // Every GL object goes while the context is still there: Mesa crashed in the
    // HUD's glDelete* calls after SDL_GL_DestroyContext (Debian VM, 8.6); macOS's
    // OpenGL let it pass.
    scene.reset();
    hud.reset();
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
