// The port's OpenGL device (gtgl.h): gtModern's drawing (src/gtmodern/
// gtmodern.cpp) on an SDL3 window and GL context instead of Win32 and WGL.
//
// Behaviour copied from gtDirect3D through gtModern (addresses are in
// gtDirect3D.dll):
//   - vertex conversion 0x10004800/0x10004930: colour bytes = trunc(c * 255),
//     alpha 255 in blend modes 0 and 1, z = 1 - rhw, uv * texture scale;
//   - Begin 0x100030f0: z modes, blend modes, texture alpha;
//   - texture loading 0x10005960: format choice (16-bit ARGB4444 / RGB565),
//     flip/rotate, power-of-two pad;
//   - corrections: X/Y 0, U/V 0.5 (half texel), Clear to black, z = 1.
// What gtModern adds for a modern display is kept too: drawing at the game's
// resolution and scaling the frame to the window (Upscale), the frame put
// back after a swap (RestoreFrame), vsync with a fallback frame cap (Pace).
//
// Left out from gtModern, being Windows-only: the x87 precision control (the
// port computes in float, SSE), the crash log, the Win32 window placement and
// focus (SDL sizes the window here; showing and focusing it is the program's),
// the per-frame foreground logs.
//
// Options (environment): GTGL_SCALE=n largest window scale (default 2),
// GTGL_HIRES=1, GTGL_FILTER=nearest|linear, GTGL_TEXTURES=32, GTGL_VSYNC=0,
// GTGL_FPS=n, GTGL_LOG=1 (log to stderr), GTGL_TRACE=n, GTGL_SHOT=30,200
// (gtgl-NNNN.tga in the current directory). As gtModern's GTMODERN_* ones
// (docs/port/gtmodern.md, "Options").
#include "render/gtgl.h"

#include <SDL3/SDL_timer.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "cc/native/platform.h"
#if defined(__EMSCRIPTEN__)
#include "render/gtgl_webgl.h"
#include "web/yield.h"
#endif

// GL entry points are loaded at runtime (as src/viewer/gl.h does): SDL's
// typedefs, no static prototypes.
#define SDL_OPENGL_1_NO_PROTOTYPES
#define SDL_OPENGL_1_FUNCTION_TYPEDEFS
#include <SDL3/SDL_opengl.h>

extern "C" char* cc_strdup(const char* s);  // src/cc/native/platform.cpp: an arena copy (GtTexture frees it)

namespace pux::render {

namespace {

// ---------------------------------------------------------------- GL functions

#define PUX_GTGL_FUNCTIONS(X)                                      \
    X(PFNGLBINDTEXTUREPROC, glBindTexture)                         \
    X(PFNGLBLENDFUNCPROC, glBlendFunc)                             \
    X(PFNGLCLEARPROC, glClear)                                     \
    X(PFNGLCLEARCOLORPROC, glClearColor)                           \
    X(PFNGLCLEARDEPTHPROC, glClearDepth)                           \
    X(PFNGLCOLORPOINTERPROC, glColorPointer)                       \
    X(PFNGLCOPYTEXSUBIMAGE2DPROC, glCopyTexSubImage2D)             \
    X(PFNGLDELETETEXTURESPROC, glDeleteTextures)                   \
    X(PFNGLDEPTHFUNCPROC, glDepthFunc)                             \
    X(PFNGLDEPTHMASKPROC, glDepthMask)                             \
    X(PFNGLDISABLEPROC, glDisable)                                 \
    X(PFNGLDISABLECLIENTSTATEPROC, glDisableClientState)           \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays)                           \
    X(PFNGLENABLEPROC, glEnable)                                   \
    X(PFNGLENABLECLIENTSTATEPROC, glEnableClientState)             \
    X(PFNGLGENTEXTURESPROC, glGenTextures)                         \
    X(PFNGLGETERRORPROC, glGetError)                               \
    X(PFNGLGETSTRINGPROC, glGetString)                             \
    X(PFNGLGETTEXIMAGEPROC, glGetTexImage)                         \
    X(PFNGLLOADIDENTITYPROC, glLoadIdentity)                       \
    X(PFNGLMATRIXMODEPROC, glMatrixMode)                           \
    X(PFNGLORTHOPROC, glOrtho)                                     \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei)                         \
    X(PFNGLREADBUFFERPROC, glReadBuffer)                           \
    X(PFNGLREADPIXELSPROC, glReadPixels)                           \
    X(PFNGLSHADEMODELPROC, glShadeModel)                           \
    X(PFNGLTEXCOORDPOINTERPROC, glTexCoordPointer)                 \
    X(PFNGLTEXENVIPROC, glTexEnvi)                                 \
    X(PFNGLTEXIMAGE2DPROC, glTexImage2D)                           \
    X(PFNGLTEXPARAMETERIPROC, glTexParameteri)                     \
    X(PFNGLVERTEXPOINTERPROC, glVertexPointer)                     \
    X(PFNGLVIEWPORTPROC, glViewport)

#define PUX_GTGL_DEFINE(type, name) type name = nullptr;
PUX_GTGL_FUNCTIONS(PUX_GTGL_DEFINE)
#undef PUX_GTGL_DEFINE

// Every function, or the name of the first one missing. The web build's are
// written on WebGL2 (gtgl_webgl.h, ROADMAP 10.7.2).
const char* LoadGl() {
#if defined(__EMSCRIPTEN__)
#define PUX_GTGL_LOAD(type, name) name = reinterpret_cast<type>(&webgl::name);
#else
#define PUX_GTGL_LOAD(type, name)                                  \
    name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));   \
    if (!name) return #name;
#endif
    PUX_GTGL_FUNCTIONS(PUX_GTGL_LOAD)
#undef PUX_GTGL_LOAD
    return nullptr;
}

// ---------------------------------------------------------------- logging

const char* Env(const char* name) { return SDL_getenv(name); }

// GTGL_LOG=1: what gtModern writes to gtModern.log, to stderr. Failures are
// printed always (Warn).
void Log(const char* fmt, ...) {
    static int on = -1;
    if (on < 0) {
        const char* e = Env("GTGL_LOG");
        on = e && e[0] == '1';
    }
    if (!on) return;
    std::va_list ap;
    va_start(ap, fmt);
    std::fputs("gtgl: ", stderr);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
}
void Warn(const char* fmt, ...) {
    std::va_list ap;
    va_start(ap, fmt);
    std::fputs("gtgl: ", stderr);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
}

// GTGL_TRACE=<n>: log the first n calls into the device (not the per-vertex
// ones), to see what the game was doing before a problem.
bool Tracing() {
    static int left = -1;
    if (left < 0) {
        const char* e = Env("GTGL_TRACE");
        left = e ? std::atoi(e) : 0;
    }
    return left > 0 && left--;
}
#define TRACE(...)                                   \
    do {                                             \
        if (Tracing()) Warn(__VA_ARGS__);            \
    } while (0)

int NextPow2Min8(int n) {  // gtDirect3D 0x10005bf0
    int p = 8;
    while (p < n) p *= 2;
    return p;
}

inline std::uint8_t ToByte(float c) { return static_cast<std::uint8_t>(static_cast<int>(c * 255.0f)); }  // ftol truncates

const char* NameOf(GtTexture* t) {
    const char* n = pux::cc::raw(t->name);
    return n ? n : "?";
}

// The device register_gl_device set up (one: src/cc's loader keeps no state
// per registration).
SDL_Window* g_window = nullptr;
SDL_GLContext g_context = nullptr;
PresentHook g_present_hook = nullptr;
bool g_hidden = false;

GtDevice* CreateDevice(void* lib, HWND__* wnd) {  // the plugins' dllCreate
    if (!g_window) {
        Warn("no window (register_gl_device)\n");
        return nullptr;
    }
    Log("dllCreate window %p\n", static_cast<void*>(g_window));
    return new GlDevice(lib, wnd, g_window, g_context);  // in the arena (operator new): Release deletes it
}

}  // namespace

void gl_window_attributes() {
#if defined(__EMSCRIPTEN__)
    // WebGL2 (OpenGL ES 3.0), the fixed function written on it (gtgl_webgl.h);
    // an opaque canvas: the game never blends with the destination's alpha.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, 0);  // legacy (macOS) / compatibility: fixed function
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
#endif
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
}

void set_present_hook(PresentHook hook) { g_present_hook = hook; }
void set_hidden(bool hidden) { g_hidden = hidden; }

void register_gl_device(SDL_Window* window, SDL_GLContext context) {
    g_window = window;
    g_context = context;
    pux::cc::native::add_device(kGlDeviceFile, kGlDeviceName, 0x10b, CreateDevice);  // dllVer 0x10b: GtOpenDevice refuses others
}

// ---------------------------------------------------------------- textures

GlTexture::~GlTexture() {
    TRACE("~GlTexture %s\n", NameOf(this));
    auto* d = static_cast<GlDevice*>(pux::cc::raw(device));
    if (gl && d && d->has_context()) glDeleteTextures(1, &gl);
}

// gtDirect3D's texture format choice (0x10005960, list lookup 0x10004080 by
// colour bits): P8 if the card has palettized textures (no card since ~2001,
// nor VMware's); else, for an image with alpha, the card's first of 12-bit
// (ARGB4444), 24-bit (ARGB8888), 8-bit (ARGB8332) colour formats; without
// alpha, 16-bit (RGB565), 15-bit (RGB555), 24-bit, 8-bit. Every card that
// runs D3D7 offers ARGB4444 and RGB565, so the game's textures are 16-bit:
// that is the original look (measured on XP: 16 levels per channel). We do
// the same reduction with src/cc's Convert; GTGL_TEXTURES=32 keeps the
// images' full 8 bits per channel instead.
static bool FullColourTextures() {
    const char* e = Env("GTGL_TEXTURES");
    return e && e[0] == '3';
}

bool GlTexture::Load(bool flip_a, bool flip_b, bool rotate, bool clockwise) {
    char* const file = filename;
    GT_FMT fmt;
    if (FormatAvailable(file, GT_FMT_ARGB8888)) {
        fmt = GT_FMT_ARGB8888;
        has_alpha = true;
    } else if (FormatAvailable(file, GT_FMT_RGB888)) {
        fmt = GT_FMT_RGB888;
    } else if (FormatAvailable(file, GT_FMT_P8)) {
        fmt = GT_FMT_P8;
    } else {
        Warn("texture %s: no usable format in %s\n", NameOf(this), file);
        return false;
    }
    if (!LoadAs(fmt)) {
        Warn("texture %s: LoadAs(%d) failed\n", NameOf(this), int(fmt));
        return false;
    }
    TRACE("  loaded fmt %d %dx%d mips %d\n", int(format), width, height, levels);
    // gtDirect3D converts with alphaChange = false (same alpha-ness); P8-only
    // images (no true-colour copy) need true to reach ARGB8888.
    const GT_FMT target = FullColourTextures() ? GT_FMT_ARGB8888 : has_alpha ? GT_FMT_ARGB4444 : GT_FMT_RGB565;
    if (!Convert(target, target == GT_FMT_ARGB8888)) {
        Warn("texture %s: Convert %d -> %d failed (%dx%d)\n", NameOf(this), int(format), int(target), width, height);
        return false;
    }
    Flip(flip_a, flip_b);
    if (rotate) Rotate(clockwise);
    // Pad (not scale) to a power of two, at least 8, like the D3D plugin; the
    // uv scale keeps the original image area. Limit: 2048 (any GL 2.x card).
    int w = GetWidth(0), h = GetHeight(0);
    while (w > 2048 || h > 2048) w /= 2, h /= 2;
    if (w != GetWidth(0) || h != GetHeight(0)) Resize(w, h, true);
    Resize(NextPow2Min8(GetWidth(0)), NextPow2Min8(GetHeight(0)), false);
    TRACE("  resized %dx%d\n", width, height);
    Optimize();
    scale_u = float(orig_w) / float(width);
    scale_v = float(orig_h) / float(height);
    dirty = true;
    return true;
}

void GlTexture::Bind() {
    TRACE("Bind %s gl=%u dirty=%d %dx%d\n", NameOf(this), gl, dirty, width, height);
    if (!gl) glGenTextures(1, &gl);
    glBindTexture(GL_TEXTURE_2D, gl);
    if (!dirty) return;
    dirty = false;
    if (format != GT_FMT_ARGB8888 && format != GT_FMT_ARGB4444 && format != GT_FMT_RGB565 && !Convert(GT_FMT_ARGB8888, true))
        return;
    // 16-bit data goes up as is: GL expands 4- and 5/6-bit channels to 8 bits
    // the way D3D hardware does (x * 255 / max, i.e. bit replication).
    GLenum fmt = GL_BGRA, type = GL_UNSIGNED_BYTE;
    int bytes = 4;
    if (format == GT_FMT_ARGB4444) {
        type = GL_UNSIGNED_SHORT_4_4_4_4_REV;  // B bits 0-3 ... A bits 12-15
        bytes = 2;
    } else if (format == GT_FMT_RGB565) {
        fmt = GL_RGB;
        type = GL_UNSIGNED_SHORT_5_6_5;  // R in the top 5 bits
        bytes = 2;
    }
    const int n = GetMipmapLevels();
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, n <= 1);
    if (n > 1) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, n - 1);
    // An RGB internal format makes texture alpha 1, so alpha comes from the
    // vertex: the D3D plugin's ALPHAOP = DISABLE for textures without alpha.
    const GLint internal = has_alpha ? GL_RGBA8 : GL_RGB8;
    for (int l = 0; l < (n > 0 ? n : 1); ++l) {
        glPixelStorei(GL_UNPACK_ROW_LENGTH, GetPitch(l) / bytes);
        glTexImage2D(GL_TEXTURE_2D, l, internal, GetWidth(l), GetHeight(l), 0, fmt, type, GetImagePtr(l));
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

GtTexture* GlDevice::LoadTexture(char* name, char* file, bool flip_a, bool flip_b, bool rotate, bool clockwise) {
    TRACE("LoadTexture %s %s %d%d%d%d\n", name, file, flip_a, flip_b, rotate, clockwise);
    GlTexture* t = new GlTexture(this);
    t->name = cc_strdup(name);
    t->filename = cc_strdup(file);
    if (!t->Load(flip_a, flip_b, rotate, clockwise)) {
        Warn("LoadTexture %s (%s) failed\n", name, file);
        delete t;
        return nullptr;
    }
    return t;
}

GtTexture* GlDevice::CreateTexture(int w, int h, GT_FMT fmt) {
    TRACE("CreateTexture %dx%d %d\n", w, h, int(fmt));
    GlTexture* t = new GlTexture(this);
    t->name = cc_strdup("$Internal");
    t->filename = cc_strdup("$Internal");
    t->checksum = 0xffffffffu;  // as gtDirect3D sets +0x20
    if (!t->Create(NextPow2Min8(w), NextPow2Min8(h), fmt)) {
        delete t;
        return nullptr;
    }
    t->orig_w = w;
    t->orig_h = h;
    t->has_alpha = true;
    t->scale_u = float(w) / float(t->width);
    t->scale_v = float(h) / float(t->height);
    Log("CreateTexture %dx%d fmt %d\n", w, h, int(fmt));
    return t;
}

// ---------------------------------------------------------------- device

GlDevice::GlDevice(void* lib, HWND__* wnd, SDL_Window* window, SDL_GLContext context)
    : GtDevice(static_cast<HINSTANCE__*>(lib), wnd), window_(window), own_context_(false), given_(context) {}

bool GlDevice::Init() {
    Log("Init\n");
    return true;
}

bool GlDevice::CreateContext() {
    if (given_) {
        context_ = given_;
        own_context_ = false;
    } else {
        gl_window_attributes();
        context_ = SDL_GL_CreateContext(window_);
        own_context_ = true;
        if (!context_) {
            Warn("SDL_GL_CreateContext: %s\n", SDL_GetError());
            return false;
        }
    }
    if (!SDL_GL_MakeCurrent(window_, context_)) {
        Warn("SDL_GL_MakeCurrent: %s\n", SDL_GetError());
        Shutdown();
        return false;
    }
    if (const char* missing = LoadGl()) {
        Warn("OpenGL function %s missing (a core-profile context?)\n", missing);
        Shutdown();
        return false;
    }
    Log("GL: %s | %s | %s\n", reinterpret_cast<const char*>(glGetString(GL_VENDOR)),
        reinterpret_cast<const char*>(glGetString(GL_RENDERER)), reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    const char* e = Env("GTGL_VSYNC");
    vsync_ = e ? std::atoi(e) : 1;
    if (own_context_) Log("vsync: SDL_GL_SetSwapInterval(%d) %s\n", vsync_, SDL_GL_SetSwapInterval(vsync_) ? "ok" : SDL_GetError());
    e = Env("GTGL_FPS");
    cap_auto_ = !e;
    cap_ = e ? std::atoi(e) : 0;
    refresh_ = 60;
    if (const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_)))
        if (m->refresh_rate > 1.0f) refresh_ = int(m->refresh_rate + 0.5f);  // 0 = unknown
    Log("display: %d Hz\n", refresh_);
    const Uint64 freq = SDL_GetPerformanceFrequency();
    tick_ = freq > 0 ? 1.0 / double(freq) : 0.0;
    e = Env("GTGL_HIRES");
    hires_ = e && e[0] == '1';
    return true;
}

// Windowed: window = mode size x GTGL_SCALE (default 2), the largest whole
// number that fits the display's usable area. Fullscreen: SDL's desktop
// fullscreen (no display mode change); the picture is scaled and letterboxed
// in SetupViewport.
void GlDevice::PlaceWindow(bool fullscreen) {
#if defined(__EMSCRIPTEN__)
    // The web build: the canvas is the window, always the mode's size x
    // GTGL_SCALE (default 2); the page scales it to fit and has its own
    // fullscreen button (a browser goes fullscreen only on a click).
    (void)fullscreen;
    {
        const char* e = Env("GTGL_SCALE");
        const int scale = g_hidden ? 1 : e && std::atoi(e) > 0 ? std::atoi(e) : 2;
        SDL_SetWindowSize(window_, mode_w * scale, mode_h * scale);
        Log("window: %dx%d (x%d, web)\n", mode_w * scale, mode_h * scale, scale);
        return;
    }
#endif
    if (g_hidden) {
        // A hidden window (set_hidden): never fullscreen (macOS would open a
        // Space for it), never moved; only sized to the mode, 1:1. Synced: X11
        // applies a size later, and until then the frame was drawn at the old
        // one (Linux under Xvfb, 8.1.3: the menus at 512 x 384).
        SDL_SetWindowSize(window_, mode_w, mode_h);
        SDL_SyncWindow(window_);
        Log("window: %dx%d (hidden)\n", mode_w, mode_h);
        return;
    }
    if (fullscreen) {
        SDL_SetWindowFullscreenMode(window_, nullptr);
        SDL_SetWindowFullscreen(window_, true);
        SDL_SyncWindow(window_);
        return;
    }
    SDL_SetWindowFullscreen(window_, false);
    const char* e = Env("GTGL_SCALE");
    int scale = e ? std::atoi(e) : 2;
    if (scale < 1) scale = 1;
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
    SDL_Rect work;
    int top = 0, left = 0, bottom = 0, right = 0;
    SDL_GetWindowBordersSize(window_, &top, &left, &bottom, &right);  // 0 where unknown
    if (SDL_GetDisplayUsableBounds(display, &work)) {
        while (scale > 1 && (mode_w * scale + left + right > work.w || mode_h * scale + top + bottom > work.h)) --scale;
    }
    SDL_SetWindowSize(window_, mode_w * scale, mode_h * scale);
    SDL_SetWindowPosition(window_, int(SDL_WINDOWPOS_CENTERED_DISPLAY(display)), int(SDL_WINDOWPOS_CENTERED_DISPLAY(display)));
    SDL_SyncWindow(window_);
    Log("window: %dx%d (x%d)\n", mode_w * scale, mode_h * scale, scale);
}

// The drawable's size in pixels (a high-density window has more pixels than
// its size in points).
void GlDevice::ClientSize(int* w, int* h) const {
    *w = *h = 0;
    SDL_GetWindowSizeInPixels(window_, w, h);
}

// Where the game's w x h picture goes in a cw x ch client area: as large as
// fits with its aspect, centred.
void GlDevice::ImageRect(int cw, int ch, int* x, int* y, int* w, int* h) const {
    int vw = cw, vh = cw * mode_h / mode_w;
    if (vh > ch) {
        vh = ch;
        vw = ch * mode_w / mode_h;
    }
    *x = (cw - vw) / 2;
    *y = (ch - vh) / 2;
    *w = vw;
    *h = vh;
}

// Viewport and projection for the game's drawing: at game resolution in the
// bottom-left corner (native_, scaled later by Upscale), or straight to the
// letterboxed window area (GTGL_HIRES=1, or a window smaller than the mode).
void GlDevice::SetupViewport() {
    int cw, ch;
    ClientSize(&cw, &ch);
    if (cw <= 0 || ch <= 0 || mode_w <= 0 || mode_h <= 0) return;
    native_ = !hires_ && cw >= mode_w && ch >= mode_h;
    if (native_) {
        glViewport(0, 0, mode_w, mode_h);
    } else {
        int x, y, w, h;
        ImageRect(cw, ch, &x, &y, &w, &h);
        glViewport(x, y, w, h);
    }
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    // Screen pixels -> clip space. D3D7 puts pixel centres on integers, GL on
    // half-integers: shifting by half a pixel reproduces D3D's sampling. z in
    // [0, 1] (the plugin's 1 - rhw) maps to NDC [-1, 1].
#if defined(__EMSCRIPTEN__)
    // WebGL (ANGLE) breaks the tie of a pixel centre exactly on an edge the other
    // way from D3D's top-left rule: a rectangle the menus draw just above the
    // screen, ending on the top row's centres, covered that row (10.7.2). The
    // geometry 1/256 pixel up and left: a centre on a top or left edge is inside,
    // on a bottom or right edge outside, as in D3D.
    constexpr double e = 1.0 / 256;
#else
    constexpr double e = 0.0;
#endif
    glOrtho(-0.5 + e, mode_w - 0.5 + e, mode_h - 0.5 + e, -0.5 + e, 0.0, -1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

bool GlDevice::SetMode(int w, int h, bool fullscreen) {
    Log("SetMode %dx%d %s\n", w, h, fullscreen ? "fullscreen" : "windowed");
    if (context_ && w == mode_w && h == mode_h && fullscreen == fullscreen_) return true;
    mode_w = w;
    mode_h = h;
    screen_w = float(w);
    screen_h = float(h);
    fullscreen_ = fullscreen;
    PlaceWindow(fullscreen);
    if (!context_ && !CreateContext()) return false;
    // Fixed states, as gtDirect3D's SetMode sets them.
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glEnable(GL_DEPTH_TEST);
    glClearDepth(1.0);
    glClearColor(0, 0, 0, 0);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(4, GL_FLOAT, sizeof(Vertex), &batch_[0].x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &batch_[0].r);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &batch_[0].u);
    SetupViewport();
    ResetClipWindow();  // as the D3D plugin does after a mode change
    return true;
}

void GlDevice::Shutdown() {
    TRACE("Shutdown\n");
    if (!context_) return;
    if (glDeleteTextures) {
        FlushTextures();  // deletes every GtTexture while the context still exists
        if (screen_tex_) glDeleteTextures(1, &screen_tex_);
        if (present_tex_) glDeleteTextures(1, &present_tex_);
    }
    screen_tex_ = present_tex_ = 0;
    present_w_ = present_h_ = 0;
    if (own_context_) {
        SDL_GL_MakeCurrent(window_, nullptr);
        SDL_GL_DestroyContext(context_);
    }
    context_ = nullptr;
    Log("Shutdown\n");
}

void GlDevice::Clear() {
    TRACE("Clear\n");
    if (!context_) return;
    SetupViewport();  // follows window resizes
    ++clears_;
    glDepthMask(1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void GlDevice::Present() {
    TRACE("Present\n");
    if (!context_) return;
    if (in_batch_) End();
    ++frame_;
    if (frame_ <= 3 || frame_ % 500 == 0)
        Log("frame %u: %u batches, %u triangles, %u screen writes, %u fps, GL error %u\n", frame_, batches_, triangles_, writes_, fps_,
            glGetError());
    // Small frames that draw over the previous one (no Clear, no full-screen
    // picture), e.g. a loading screen that only adds its progress bar. (Race
    // frames don't clear either, but they draw hundreds of batches.)
    if (!clears_ && !writes_ && batches_ < 50 && partial_logged_ < 20) {
        ++partial_logged_;
        Log("frame %u draws over the previous frame (no Clear or WriteScreen): %u batches\n", frame_, batches_);
    }
    DumpFrame();
    if (native_) Upscale();
    SDL_GL_SwapWindow(window_);
    Pace();
    if (native_) RestoreFrame();
    triangles_ = batches_ = writes_ = clears_ = 0;
    if (g_present_hook) g_present_hook(this, frame_);
}

// Six corners (x, y, u, v) in white into the batch, drawn as two triangles
// with the arrays bound in SetMode.
void GlDevice::Quad(const float q[6][4]) {
    for (int i = 0; i < 6; ++i) batch_[i] = {q[i][0], q[i][1], 0.0f, 1.0f, 255, 255, 255, 255, q[i][2], q[i][3]};
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

// After a swap the back buffer's contents are undefined (and Upscale cleared
// them). DirectDraw's surfaces keep their pixels, and a screen that only draws
// what changed relies on that, so put the frame just shown back where the game
// draws: the bottom-left corner, 1:1 from present_tex_. Then restore the game's
// projection.
void GlDevice::RestoreFrame() {
    if (present_tex_) {
        glViewport(0, 0, mode_w, mode_h);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glBindTexture(GL_TEXTURE_2D, present_tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        texture_ = nullptr;
        const float su = float(mode_w) / float(present_w_), sv = float(mode_h) / float(present_h_);
        const float q[6][4] = {{0, 0, 0, 0}, {1, 0, su, 0}, {1, 1, su, sv}, {0, 0, 0, 0}, {1, 1, su, sv}, {0, 1, 0, sv}};
        Quad(q);
        glEnable(GL_DEPTH_TEST);
    }
    SetupViewport();
}

// Scale the frame drawn at game resolution (bottom-left corner of the back
// buffer) to the window: copy it to a texture, clear, draw one quad.
// GTGL_FILTER=nearest|linear; default nearest at whole-number scales.
void GlDevice::Upscale() {
    int cw, ch;
    ClientSize(&cw, &ch);
    if (!present_tex_) glGenTextures(1, &present_tex_);
    glBindTexture(GL_TEXTURE_2D, present_tex_);
    const int tw = NextPow2Min8(mode_w), th = NextPow2Min8(mode_h);
    if (tw != present_w_ || th != present_h_) {
        present_w_ = tw;
        present_h_ = th;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, tw, th, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, mode_w, mode_h);
    int x, y, w, h;
    ImageRect(cw, ch, &x, &y, &w, &h);
    const char* e = Env("GTGL_FILTER");
    const bool nearest = e ? e[0] == 'n' : (w % mode_w == 0 && h % mode_h == 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
    glViewport(0, 0, cw, ch);
    glClear(GL_COLOR_BUFFER_BIT);  // letterbox bars, and the corner the frame was drawn in
    glViewport(x, y, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    texture_ = nullptr;
    // GL texture rows start at the bottom, like the copied framebuffer rows.
    const float su = float(mode_w) / float(tw), sv = float(mode_h) / float(th);
    const float q[6][4] = {{0, 0, 0, 0}, {1, 0, su, 0}, {1, 1, su, sv}, {0, 0, 0, 0}, {1, 1, su, sv}, {0, 1, 0, sv}};
    Quad(q);
    glEnable(GL_DEPTH_TEST);
}

// Measure the frame rate (fps_, every 120 frames). If vsync was asked for but
// frames come clearly faster than the display refreshes (a driver that ignores
// the swap interval), cap at the refresh rate like a vsync-locked display. A
// 165 Hz screen running at 165 fps is vsync working, not a reason to cap.
// GTGL_FPS=n sets the cap (0 = none).
void GlDevice::Pace() {
#if defined(__EMSCRIPTEN__)
    // The web build: the frame is shown when the page's thread is given back
    // (the swap does nothing there), so the game waits for the browser's next
    // frame here, before RestoreFrame draws into the cleared buffer again.
    pux::web::frame_yield();
#endif
    if (tick_ <= 0.0) return;
    const double now = double(SDL_GetPerformanceCounter()) * tick_;
    if (frame_ - mark_frame_ >= 120) {
        if (mark_ > 0.0 && now > mark_) fps_ = unsigned(double(frame_ - mark_frame_) / (now - mark_));
        mark_ = now;
        mark_frame_ = frame_;
        if (cap_auto_ && !cap_ && vsync_ > 0 && int(fps_) > refresh_ + refresh_ / 4 + 5) {
            cap_ = refresh_;
            Log("vsync has no effect (%u fps on a %d Hz display): capping at %d fps\n", fps_, refresh_, cap_);
        }
    }
    if (cap_ <= 0) return;
    const double period = 1.0 / cap_;
    next_ += period;
    if (next_ < now - period) next_ = now;  // fell behind: don't try to catch up
    const double left = next_ - double(SDL_GetPerformanceCounter()) * tick_;
    if (left > 0.0) SDL_DelayPrecise(Uint64(left * 1e9));
}

// GTGL_SHOT=<frame>[,<frame>...]: those frames as gtgl-<frame>.tga in the
// current directory (the frame at game resolution, else the whole window).
void GlDevice::DumpFrame() {
    const char* list = Env("GTGL_SHOT");
    if (!list) return;
    bool want = false;
    for (const char* p = list; *p;) {
        if (unsigned(std::atoi(p)) == frame_) want = true;
        while (*p && *p != ',') ++p;
        if (*p == ',') ++p;
    }
    if (!want) return;
    int cw, ch;
    ClientSize(&cw, &ch);
    const int w = native_ ? mode_w : cw, h = native_ ? mode_h : ch;
    auto* px = static_cast<std::uint8_t*>(std::malloc(std::size_t(w) * std::size_t(h) * 4));
    if (!px) return;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, px);
    // Uncompressed 32-bit TGA, bottom-up rows (what GL returns).
    std::uint8_t hdr[18] = {0, 0, 2};
    hdr[12] = std::uint8_t(w), hdr[13] = std::uint8_t(w >> 8);
    hdr[14] = std::uint8_t(h), hdr[15] = std::uint8_t(h >> 8);
    hdr[16] = 32, hdr[17] = 8;
    char name[64];
    std::snprintf(name, sizeof name, "gtgl-%04u.tga", frame_);
    if (std::FILE* f = std::fopen(name, "wb")) {
        std::fwrite(hdr, 1, sizeof hdr, f);
        std::fwrite(px, 1, std::size_t(w) * std::size_t(h) * 4, f);
        std::fclose(f);
        Log("wrote %s (%dx%d)\n", name, w, h);
    }
    std::free(px);
}

// ---------------------------------------------------------------- batches

void GlDevice::Begin(const GtBatchMaterial* m, int zmode, int primitive) {
    TRACE("Begin mat=%p alpha=%d z=%d prim=%d\n", static_cast<const void*>(m), m ? int(m->alpha) : -1, zmode, primitive);
    if (!context_ || in_batch_) return;
    in_batch_ = true;
    ++batches_;
    primitive_ = primitive;
    count_ = 0;
    switch (zmode) {  // gtDirect3D jump table 0x10003508
    case 1: glDepthFunc(GL_LEQUAL), glDepthMask(1); break;
    case 2: glDepthFunc(GL_ALWAYS), glDepthMask(1); break;
    case 3: glDepthFunc(GL_LEQUAL), glDepthMask(0); break;
    case 4: glDepthFunc(GL_ALWAYS), glDepthMask(0); break;
    default: break;
    }
    glShadeModel(m && m->gouraud ? GL_SMOOTH : GL_FLAT);
    alpha_ = m ? m->alpha : GT_ALPHA_NONE;
    switch (alpha_) {  // gtDirect3D jump table 0x10003518
    case GT_ALPHA_SCREEN: glEnable(GL_BLEND), glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE); break;
    case GT_ALPHA_MULTIPLY: glEnable(GL_BLEND), glBlendFunc(GL_ZERO, GL_SRC_COLOR); break;
    case GT_ALPHA_BLEND: glEnable(GL_BLEND), glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); break;
    default: glDisable(GL_BLEND); break;
    }
    texture_ = (primitive == 3 && m) ? static_cast<GlTexture*>(static_cast<GtTexture*>(m->texture)) : nullptr;
    if (texture_) {
        // Which blend mode the engine draws textures that have alpha with: mode 0
        // means the alpha is ignored (gtDirect3D never enables alpha testing).
        if (texture_->has_alpha && !texture_->usage_logged) {
            texture_->usage_logged = true;
            Log("alpha texture %s drawn with blend mode %d\n", NameOf(texture_), int(alpha_));
        }
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        texture_->Bind();
    } else {
        glDisable(GL_TEXTURE_2D);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    }
}

void GlDevice::Add(const GtVertex* s) {
    Vertex& d = batch_[count_++];
    const float rhw = s->rhw > 0.0f ? s->rhw : 1.0f;
    const float w = 1.0f / rhw;
    d.x = s->sx * w;
    d.y = s->sy * w;
    d.z = (1.0f - s->rhw) * w;
    d.w = w;
    const bool opaque = alpha_ == GT_ALPHA_NONE || alpha_ == GT_ALPHA_SCREEN;
    if (s->projected) {
        d.r = ToByte(s->rw * w);
        d.g = ToByte(s->gw * w);
        d.b = ToByte(s->bw * w);
        d.a = opaque ? 255 : ToByte(s->aw * w);
    } else {
        d.r = ToByte(s->r);
        d.g = ToByte(s->g);
        d.b = ToByte(s->b);
        d.a = opaque ? 255 : ToByte(s->a);
    }
    if (texture_) {
        const float u = s->projected ? s->uw * w : s->u;
        const float v = s->projected ? s->vw * w : s->v;
        d.u = u * texture_->scale_u;
        d.v = v * texture_->scale_v;
    }
}

void GlDevice::Flush() {
    if (!count_) return;
    const GLenum mode = primitive_ == 1 ? GL_POINTS : primitive_ == 2 ? GL_LINES : GL_TRIANGLES;
    glDrawArrays(mode, 0, count_);
    count_ = 0;
}

void GlDevice::End() {
    TRACE("End %d\n", count_);
    if (!in_batch_) return;
    Flush();
    in_batch_ = false;
}

void GlDevice::DrawPoint(GtVertex* a) {
    if (!in_batch_ || primitive_ != 1) return;
    if (count_ + 1 > kMaxBatch) Flush();
    Add(a);
}

void GlDevice::DrawLine(GtVertex* a, GtVertex* b) {
    if (!in_batch_ || primitive_ != 2) return;
    if (count_ + 2 > kMaxBatch) Flush();
    Add(a);
    Add(b);
}

void GlDevice::DrawTriangle(GtVertex* a, GtVertex* b, GtVertex* c) {
    if (!in_batch_ || primitive_ != 3) return;
    if (count_ + 3 > kMaxBatch) Flush();
    Add(a);
    Add(b);
    Add(c);
    ++triangles_;
}

// ---------------------------------------------------------------- screen

// Full-screen pictures (menus, intro): the image is in GetScreenFormat()
// (ARGB8888); draw it 1:1 at (x, y) over whatever is in the frame.
bool GlDevice::WriteScreen(GtImage* image, int x, int y) {
    TRACE("WriteScreen %p %d %d\n", static_cast<void*>(image), x, y);
    if (!context_ || !image) return false;
    if (image->GetFormat() != GT_FMT_ARGB8888 && !image->Convert(GT_FMT_ARGB8888, true)) return false;
    if (in_batch_) End();
    ++writes_;
    const int w = image->GetWidth(0), h = image->GetHeight(0);
    if (!screen_tex_) glGenTextures(1, &screen_tex_);
    glBindTexture(GL_TEXTURE_2D, screen_tex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, image->GetPitch(0) / 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, image->GetImagePtr(0));
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisable(GL_BLEND);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(0);
    texture_ = nullptr;
    // Quad corners at pixel edges: -0.5 undoes the half-pixel shift of the projection.
    const float x0 = float(x) - 0.5f, y0 = float(y) - 0.5f, x1 = x0 + float(w), y1 = y0 + float(h);
    const float q[6][4] = {{x0, y0, 0, 0}, {x1, y0, 1, 0}, {x1, y1, 1, 1}, {x0, y0, 0, 0}, {x1, y1, 1, 1}, {x0, y1, 0, 1}};
    Quad(q);
    glDepthMask(1);
    return true;
}

// Screenshots: gtDirect3D locks the primary surface, i.e. the last presented
// frame. Native mode keeps exactly that frame in present_tex_; otherwise read
// the back buffer (nearest pixel when the window is scaled).
GtImage* GlDevice::ReadScreen(GtImage* into) {
    TRACE("ReadScreen %p\n", static_cast<void*>(into));
    if (!context_ || !into || mode_w <= 0) return nullptr;
    if (present_tex_ && !hires_) {
        auto* tex = static_cast<std::uint8_t*>(std::malloc(std::size_t(present_w_) * std::size_t(present_h_) * 4));
        if (!tex) return nullptr;
        glBindTexture(GL_TEXTURE_2D, present_tex_);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, tex);
        if (texture_) glBindTexture(GL_TEXTURE_2D, texture_->gl);  // in case a batch is open
        into->Create(mode_w, mode_h, GT_FMT_ARGB8888);
        auto* dst = static_cast<std::uint8_t*>(into->GetImagePtr(0));
        const int pitch = into->GetPitch(0);
        for (int y = 0; y < mode_h; ++y)  // texture rows are bottom-up
            std::memcpy(dst + std::size_t(y) * std::size_t(pitch), tex + std::size_t(mode_h - 1 - y) * std::size_t(present_w_) * 4,
                        std::size_t(mode_w) * 4);
        std::free(tex);
        return into;
    }
    int cw, ch;
    ClientSize(&cw, &ch);
    if (cw <= 0 || ch <= 0) return nullptr;
    auto* full = static_cast<std::uint8_t*>(std::malloc(std::size_t(cw) * std::size_t(ch) * 4));
    if (!full) return nullptr;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, cw, ch, GL_BGRA, GL_UNSIGNED_BYTE, full);
    into->Create(mode_w, mode_h, GT_FMT_ARGB8888);
    int ox, oy, vw, vh;
    ImageRect(cw, ch, &ox, &oy, &vw, &vh);
    auto* dst = static_cast<std::uint8_t*>(into->GetImagePtr(0));
    const int pitch = into->GetPitch(0);
    for (int y = 0; y < mode_h; ++y) {
        const int sy = ch - 1 - (oy + y * vh / mode_h);  // GL rows are bottom-up
        for (int x = 0; x < mode_w; ++x) {
            const int sx = ox + x * vw / mode_w;
            std::memcpy(dst + std::size_t(y) * std::size_t(pitch) + std::size_t(x) * 4,
                        full + (std::size_t(sy) * std::size_t(cw) + std::size_t(sx)) * 4, 4);
        }
    }
    std::free(full);
    return into;
}

}  // namespace pux::render
