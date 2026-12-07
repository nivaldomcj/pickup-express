// The native renderer device of the port: a GtDevice (src/cc/gtdevice.h) that
// draws with OpenGL into an SDL3 window, so the game draws through its own
// path (src/cc's render lists, fonts and blits -> the device's slots), as
// decided in docs/project/stack-research.md ("Decisions for milestone 4").
//
// Ported from gtModern.dll (src/gtmodern/gtmodern.cpp, docs/port/gtmodern.md), our
// OpenGL plugin for the original 32-bit game, which copies gtDirect3D's
// drawing (addresses in gtmodern.cpp and gtgl.cpp are in gtDirect3D.dll).
// Fixed-function OpenGL 1.x/2.1 (a legacy 2.1 context on macOS), the GL
// functions loaded through SDL.
//
// Use:
//   pux::render::gl_window_attributes();        // before SDL_CreateWindow
//   SDL_Window* w = SDL_CreateWindow("...", 640, 480, SDL_WINDOW_OPENGL);
//   pux::render::register_gl_device(w);         // "gtgl.dll", dllName "OpenGL"
//   GtDevice* d = GtOpenDevice(file, nullptr);  // file = pux::render::kGlDeviceFile
//   d->SetMode(640, 480, false);                // sizes the window, creates the context
//
// GtOpenDevice's window argument stays null: GtDevice keeps it in a Ptr32
// field (+0x38), and an SDL window is not in src/cc's arena. The device takes
// its window from register_gl_device instead.
#pragma once

#include <SDL3/SDL_video.h>

#include <cstdint>

#include "cc/clip.h"
#include "cc/gtdevice.h"
#include "cc/gtimage.h"
#include "cc/gttexture.h"

namespace pux::render {

inline constexpr char kGlDeviceFile[] = "gtgl.dll";
inline constexpr char kGlDeviceName[] = "OpenGL";

// The SDL GL attributes the device's context needs (legacy 2.1, 24-bit depth,
// double buffer); call before creating the window, which needs SDL_WINDOW_OPENGL.
void gl_window_attributes();

// Registers the device with src/cc's plugin loader (native::add_device). It
// draws into window; with context set it uses that context (made current in
// SetMode, never destroyed), else it creates its own in the first SetMode.
void register_gl_device(SDL_Window* window, SDL_GLContext context = nullptr);
// Called after every frame the device presents (frame: 1, 2, ...), with the
// frame just shown readable by ReadScreen: a debugging aid of the native game
// (src/game_main: scripted input and screenshots).
using PresentHook = void (*)(GtDevice* device, unsigned frame);
void set_present_hook(PresentHook hook);
// A hidden window (runs without a person, src/game_main PUX_HIDDEN): the
// device then never goes fullscreen nor moves the window, whatever SetMode asks.
void set_hidden(bool hidden);

class GlDevice;

// gtDirect3D's texture: the image reduced to 16 bits per pixel, padded to a
// power of two, uploaded on first use and after NotifyUpdate.
class GlTexture : public GtTexture {
public:
    explicit GlTexture(GtDevice* d) : GtTexture(d) {}
    ~GlTexture() override;
    void NotifyUpdate() override { dirty = true; }

    bool Load(bool flip_a, bool flip_b, bool rotate, bool clockwise);
    void Bind();

    bool has_alpha = false;
    bool usage_logged = false;  // "alpha texture drawn with blend mode n" logged once
    float scale_u = 1.0f, scale_v = 1.0f;  // original size / padded size
    unsigned gl = 0;
    bool dirty = true;
};

class GlDevice : public GtDevice {
public:
    GlDevice(void* lib, HWND__* wnd, SDL_Window* window, SDL_GLContext context);
    ~GlDevice() override { Shutdown(); }

    bool SetMode(int w, int h, bool fullscreen) override;
    bool Init() override;
    void Shutdown() override;
    void Activate() override {}
    void Deactivate() override {}
    void Clear() override;
    void Present() override;
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wignored-qualifiers"  // as GtDevice declares them
    const float GetXCorrection() override { return 0.0f; }
    const float GetYCorrection() override { return 0.0f; }
    const float GetUCorrection() override { return 0.5f; }
    const float GetVCorrection() override { return 0.5f; }
#pragma GCC diagnostic pop
    void Begin(const GtBatchMaterial* m, int zmode, int primitive) override;
    void End() override;
    void DrawPoint(GtVertex* a) override;
    void DrawLine(GtVertex* a, GtVertex* b) override;
    void DrawTriangle(GtVertex* a, GtVertex* b, GtVertex* c) override;
    GT_FMT GetScreenFormat() override { return GT_FMT_ARGB8888; }
    GtImage* ReadScreen(GtImage* into) override;
    bool WriteScreen(GtImage* image, int x, int y) override;

    bool has_context() const { return context_ != nullptr; }
    SDL_Window* window() const { return window_; }

protected:
    GtTexture* LoadTexture(char* name, char* file, bool flip_a, bool flip_b, bool rotate, bool clockwise) override;
    GtTexture* CreateTexture(int w, int h, GT_FMT fmt) override;

private:
    static constexpr int kMaxBatch = 3 * 4096;  // vertices per draw call
    struct Vertex {
        float x, y, z, w;  // homogeneous: (sx, sy, z, 1) * w so GL interpolates perspective-correctly
        std::uint8_t r, g, b, a;
        float u, v;
    };

    bool CreateContext();
    void PlaceWindow(bool fullscreen);
    void ClientSize(int* w, int* h) const;
    void SetupViewport();
    void ImageRect(int cw, int ch, int* x, int* y, int* w, int* h) const;
    void Upscale();
    void RestoreFrame();
    void Pace();
    void DumpFrame();
    void Add(const GtVertex* v);
    void Flush();
    void Quad(const float q[6][4]);  // six corners (x, y, u, v), white

    SDL_Window* window_;
    SDL_GLContext context_ = nullptr;
    bool own_context_;        // created here (destroyed in Shutdown)
    SDL_GLContext given_;     // register_gl_device's context, or null
    bool fullscreen_ = false;
    bool in_batch_ = false;
    int primitive_ = 0;  // 1 points, 2 lines, 3 triangles
    GT_ALPHA alpha_ = GT_ALPHA_NONE;
    GlTexture* texture_ = nullptr;
    unsigned screen_tex_ = 0;  // WriteScreen
    // Default: the frame is drawn at the game's resolution in the back buffer's
    // bottom-left corner (native_), so every pixel is what gtDirect3D draws, then
    // copied to present_tex_ and scaled to the window in Present.
    // GTGL_HIRES=1 draws straight at window size instead.
    bool hires_ = false;
    bool native_ = false;
    unsigned present_tex_ = 0;
    int present_w_ = 0, present_h_ = 0;
    // Frame pacing: the original presents with Flip(DDFLIP_WAIT), i.e. vsync.
    int vsync_ = 1;         // GTGL_VSYNC
    int cap_ = 0;           // frame cap (GTGL_FPS, or the refresh rate when vsync has no effect)
    bool cap_auto_ = true;  // no GTGL_FPS given
    double tick_ = 0.0;               // seconds per performance-counter count
    double next_ = 0.0, mark_ = 0.0;  // seconds
    unsigned mark_frame_ = 0, fps_ = 0;
    int refresh_ = 60;  // display refresh rate (Hz)
    int count_ = 0;
    // Per-frame counts (logged for the first frames and then every 500th).
    unsigned frame_ = 0, batches_ = 0, triangles_ = 0, writes_ = 0, clears_ = 0, partial_logged_ = 0;
    Vertex batch_[kMaxBatch];
};

}  // namespace pux::render
