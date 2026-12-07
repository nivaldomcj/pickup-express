// gtModern.dll: an OpenGL renderer plugin for the original PickUp Express.
//
// Drop-in replacement for gtDirect3D.dll (docs/engine/renderer-plugin.md): Pickup.exe
// loads it with "-driver gtModern" through Cc.dll's GtOpenDevice. Cc.dll does
// all transform, clipping and projection; the plugin receives screen-space
// vertices (x, y in pixels, rhw = 1/w) in batches and draws them. This first
// version uses fixed-function OpenGL 1.x because it maps 1:1 onto the D3D7
// pipeline the game was tuned on (pre-transformed vertices, texture x diffuse,
// four blend modes) and works on every Windows driver and in Wine.
//
// Behaviour copied from gtDirect3D (addresses are in that DLL):
//   - vertex conversion 0x10004800/0x10004930: colour bytes = trunc(c * 255),
//     alpha 255 in blend modes 0 and 1, z = 1 - rhw, uv * texture scale;
//   - Begin 0x100030f0: z modes, blend modes, texture alpha;
//   - texture loading 0x10005960: format choice (16-bit ARGB4444 / RGB565),
//     flip/rotate, power-of-two pad;
//   - corrections: X/Y 0, U/V 0.5 (half texel), Clear to black, z = 1.
#include "cc_abi.h"
#include "win32.h"

void Log(const char* fmt, ...);                           // runtime.cpp
void Format(char* out, size_t size, const char* fmt, ...);  // runtime.cpp
void InstallCrashLog();                                     // runtime.cpp

namespace {

// GTMODERN_TRACE=<n>: log the first n calls into the plugin (not the
// per-vertex ones), to see what the game was doing before a problem.
bool Tracing() {
  static int left = -1;
  if (left < 0) {
    const char* e = getenv("GTMODERN_TRACE");
    left = e ? atoi(e) : 0;
  }
  return left > 0 && left--;
}
#define TRACE(...) \
  do {             \
    if (Tracing()) Log(__VA_ARGS__); \
  } while (0)

constexpr int kMaxBatch = 3 * 4096;  // vertices per draw call

struct GlVertex {
  float x, y, z, w;  // homogeneous: (sx, sy, z, 1) * w so GL interpolates perspective-correctly
  uint8_t r, g, b, a;
  float u, v;
};

int NextPow2Min8(int n) {  // gtDirect3D 0x10005bf0
  int p = 8;
  while (p < n) p *= 2;
  return p;
}

inline uint8_t ToByte(float c) { return (uint8_t)(int)(c * 255.0f); }  // ftol truncates

class GlDevice;

class GlTexture : public GtTexture {
 public:
  explicit GlTexture(GtDevice* d) : GtTexture(d) {}
  ~GlTexture() override;
  void NotifyUpdate() override { dirty_ = true; }

  bool Load(bool flipA, bool flipB, bool rotate, bool rotateDir);
  void Bind();

  bool hasAlpha_ = false;
  bool usageLogged_ = false;  // "alpha texture drawn with blend mode n" logged once
  float scaleU_ = 1.0f, scaleV_ = 1.0f;  // original size / padded size
  GLuint gl_ = 0;
  bool dirty_ = true;
};

class GlDevice : public GtDevice {
 public:
  GlDevice(HINSTANCE inst, HWND wnd) : GtDevice(inst, wnd) {}
  ~GlDevice() override { Shutdown(); }

  bool SetMode(int w, int h, bool fullscreen) override;
  bool Init() override;
  void Shutdown() override;
  void Activate() override { TRACE("Activate\n"); }
  void Deactivate() override { TRACE("Deactivate\n"); }
  void Clear() override;
  void Present() override;
  const float GetXCorrection() override { return 0.0f; }
  const float GetYCorrection() override { return 0.0f; }
  const float GetUCorrection() override { return 0.5f; }
  const float GetVCorrection() override { return 0.5f; }
  void Begin(const GtMaterialData* m, int zmode, int primitive) override;
  void End() override;
  void DrawPoint(GtVertex* a) override;
  void DrawLine(GtVertex* a, GtVertex* b) override;
  void DrawTriangle(GtVertex* a, GtVertex* b, GtVertex* c) override;
  GT_FMT GetScreenFormat() override { return GT_FMT_ARGB8888; }
  GtImage* ReadScreen(GtImage* into) override;
  bool WriteScreen(GtImage* image, int x, int y) override;

  bool HasContext() const { return rc_ != nullptr; }

 protected:
  GtTexture* LoadTexture(char* name, char* file, bool flipA, bool flipB, bool rotate,
                         bool rotateDir) override;
  GtTexture* CreateTexture(int w, int h, GT_FMT fmt) override;

 private:
  bool CreateContext();
  void PlaceWindow(bool fullscreen);
  void LogDpi();
  void SetupViewport();
  void ImageRect(int cw, int ch, int* x, int* y, int* w, int* h) const;
  void Upscale();
  void RestoreFrame();
  void Pace();
  void TakeFocus();
  void Add(const GtVertex* v);
  void Flush();

  HDC dc_ = nullptr;
  HGLRC rc_ = nullptr;
  bool fullscreen_ = false;
  bool inBatch_ = false;
  int primitive_ = 0;  // 1 points, 2 lines, 3 triangles
  GT_ALPHA alpha_ = GT_ALPHA_OPAQUE;
  GlTexture* texture_ = nullptr;
  GLuint screenTex_ = 0;  // WriteScreen
  // Default: the frame is drawn at the game's resolution in the back buffer's
  // bottom-left corner (native_), so every pixel is what gtDirect3D draws, then
  // copied to presentTex_ and scaled to the window in Present.
  // GTMODERN_HIRES=1 draws straight at window size instead (sharper 3D, but
  // filtered 2D: seams at texture tile edges).
  bool hires_ = false;
  bool native_ = false;
  GLuint presentTex_ = 0;
  int presentW_ = 0, presentH_ = 0;
  // Frame pacing: the original presents with Flip(DDFLIP_WAIT), i.e. vsync.
  int vsync_ = 1;        // GTMODERN_VSYNC
  int cap_ = 0;          // frame cap (GTMODERN_FPS, or 60 when vsync has no effect)
  bool capAuto_ = true;  // no GTMODERN_FPS given
  double tick_ = 0.0;               // seconds per QueryPerformanceCounter count
  double next_ = 0.0, mark_ = 0.0;  // seconds (doubles: no 64-bit division helpers)
  unsigned markFrame_ = 0, fps_ = 0;
  int refresh_ = 60;  // display refresh rate (Hz), for telling a working vsync apart
  int count_ = 0;
  unsigned triangles_ = 0;
  // Diagnostics: per-frame counts (logged for the first frames and then every
  // 500th) and optional frame dumps, GTMODERN_SHOT=<frame>[,<frame>...] ->
  // gtModern-<frame>.tga in the game folder.
  unsigned frame_ = 0, batches_ = 0, writes_ = 0, clears_ = 0, partialLogged_ = 0;
  void DumpFrame();
  GlVertex batch_[kMaxBatch];
};

GlDevice* g_device = nullptr;  // for GlTexture's destructor (GL context check)

// ---------------------------------------------------------------- textures

GlTexture::~GlTexture() {
  TRACE("~GlTexture %s\n", name_);
  if (gl_ && g_device && g_device->HasContext()) glDeleteTextures(1, &gl_);
}

// gtDirect3D's texture format choice (0x10005960, list lookup 0x10004080 by
// colour bits): P8 if the card has palettized textures (no card since ~2001,
// nor VMware's); else, for an image with alpha, the card's first of 12-bit
// (ARGB4444), 24-bit (ARGB8888), 8-bit (ARGB8332) colour formats; without
// alpha, 16-bit (RGB565), 15-bit (RGB555), 24-bit, 8-bit. Every card that
// runs D3D7 offers ARGB4444 and RGB565, so the game's textures are 16-bit:
// that is the original look (measured on XP: 16 levels per channel). We do
// the same reduction with Cc.dll's own Convert; GTMODERN_TEXTURES=32 keeps
// the images' full 8 bits per channel instead.
bool FullColourTextures() {
  const char* e = getenv("GTMODERN_TEXTURES");
  return e && e[0] == '3';
}

bool GlTexture::Load(bool flipA, bool flipB, bool rotate, bool rotateDir) {
  GT_FMT fmt;
  if (FormatAvailable(filename_, GT_FMT_ARGB8888)) {
    fmt = GT_FMT_ARGB8888;
    hasAlpha_ = true;
  } else if (FormatAvailable(filename_, GT_FMT_RGB888)) {
    fmt = GT_FMT_RGB888;
  } else if (FormatAvailable(filename_, GT_FMT_P8)) {
    fmt = GT_FMT_P8;
  } else {
    Log("texture %s: no usable format in %s\n", name_, filename_);
    return false;
  }
  if (!LoadAs(fmt)) {
    Log("texture %s: LoadAs(%d) failed\n", name_, (int)fmt);
    return false;
  }
  TRACE("  loaded fmt %d %dx%d mips %d\n", (int)format_, width_, height_, mipLevels_);
  // gtDirect3D converts with alphaChange = false (same alpha-ness); P8-only
  // images (no true-colour copy) need true to reach ARGB8888.
  const GT_FMT target = FullColourTextures() ? GT_FMT_ARGB8888
                        : hasAlpha_          ? GT_FMT_ARGB4444
                                             : GT_FMT_RGB565;
  if (!Convert(target, target == GT_FMT_ARGB8888)) {
    Log("texture %s: Convert %d -> %d failed (%dx%d)\n", name_, (int)format_, (int)target,
        width_, height_);
    return false;
  }
  TRACE("  converted\n");
  Flip(flipA, flipB);
  if (rotate) Rotate(rotateDir);
  TRACE("  flipped\n");
  // Pad (not scale) to a power of two, at least 8, like the D3D plugin; the
  // uv scale keeps the original image area. Limit: 2048 (any GL 2.x card).
  int w = GetWidth(0), h = GetHeight(0);
  while (w > 2048 || h > 2048) { w /= 2; h /= 2; }
  if (w != GetWidth(0) || h != GetHeight(0)) Resize(w, h, true);
  Resize(NextPow2Min8(GetWidth(0)), NextPow2Min8(GetHeight(0)), false);
  TRACE("  resized %dx%d\n", width_, height_);
  Optimize();
  TRACE("  optimized\n");
  scaleU_ = (float)origWidth_ / (float)width_;
  scaleV_ = (float)origHeight_ / (float)height_;
  dirty_ = true;
  return true;
}

void GlTexture::Bind() {
  TRACE("Bind %s gl=%u dirty=%d %dx%d\n", name_, gl_, dirty_, width_, height_);
  if (!gl_) glGenTextures(1, &gl_);
  glBindTexture(GL_TEXTURE_2D, gl_);
  if (!dirty_) return;
  dirty_ = false;
  if (format_ != GT_FMT_ARGB8888 && format_ != GT_FMT_ARGB4444 && format_ != GT_FMT_RGB565 &&
      !Convert(GT_FMT_ARGB8888, true))
    return;
  // 16-bit data goes up as is: GL expands 4- and 5/6-bit channels to 8 bits
  // the way D3D hardware does (x * 255 / max, i.e. bit replication).
  GLenum format = GL_BGRA, type = GL_UNSIGNED_BYTE;
  int bytes = 4;
  if (format_ == GT_FMT_ARGB4444) {
    type = GL_UNSIGNED_SHORT_4_4_4_4_REV;  // B bits 0-3 ... A bits 12-15
    bytes = 2;
  } else if (format_ == GT_FMT_RGB565) {
    format = GL_RGB;
    type = GL_UNSIGNED_SHORT_5_6_5;  // R in the top 5 bits
    bytes = 2;
  }
  const int levels = GetMipmapLevels();
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, levels <= 1);
  if (levels > 1) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, levels - 1);
  // An RGB internal format makes texture alpha 1, so alpha comes from the
  // vertex: the D3D plugin's ALPHAOP = DISABLE for textures without alpha.
  const GLint internal = hasAlpha_ ? GL_RGBA8 : GL_RGB8;
  for (int l = 0; l < (levels > 0 ? levels : 1); ++l) {
    glPixelStorei(GL_UNPACK_ROW_LENGTH, GetPitch(l) / bytes);
    glTexImage2D(GL_TEXTURE_2D, l, internal, GetWidth(l), GetHeight(l), 0, format, type,
                 GetImagePtr(l));
  }
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

GtTexture* GlDevice::LoadTexture(char* name, char* file, bool flipA, bool flipB, bool rotate,
                                 bool rotateDir) {
  TRACE("LoadTexture %s %s %d%d%d%d\n", name, file, flipA, flipB, rotate, rotateDir);
  GlTexture* t = new GlTexture(this);
  t->name_ = _strdup(name);
  t->filename_ = _strdup(file);
  if (!t->Load(flipA, flipB, rotate, rotateDir)) {
    Log("LoadTexture %s (%s) failed\n", name, file);
    delete t;
    return nullptr;
  }
  return t;
}

GtTexture* GlDevice::CreateTexture(int w, int h, GT_FMT fmt) {
  TRACE("CreateTexture %dx%d %d\n", w, h, (int)fmt);
  GlTexture* t = new GlTexture(this);
  t->name_ = _strdup("$Internal");
  t->filename_ = _strdup("$Internal");
  t->unk20_ = -1;
  if (!t->Create(NextPow2Min8(w), NextPow2Min8(h), fmt)) {
    delete t;
    return nullptr;
  }
  t->origWidth_ = w;
  t->origHeight_ = h;
  t->hasAlpha_ = true;
  t->scaleU_ = (float)w / (float)t->width_;
  t->scaleV_ = (float)h / (float)t->height_;
  Log("CreateTexture %dx%d fmt %d\n", w, h, (int)fmt);
  return t;
}

// ---------------------------------------------------------------- device

bool GlDevice::Init() {
  Log("Init\n");
  return true;
}

bool GlDevice::CreateContext() {
  dc_ = GetDC(window_);
  if (!dc_) return false;
  if (!GetPixelFormat(dc_)) {
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.cColorBits = 32;
    pfd.cAlphaBits = 8;
    pfd.cDepthBits = 24;
    const int pf = ChoosePixelFormat(dc_, &pfd);
    if (!pf || !SetPixelFormat(dc_, pf, &pfd)) {
      Log("no OpenGL pixel format\n");
      return false;
    }
  }
  rc_ = wglCreateContext(dc_);
  if (!rc_ || !wglMakeCurrent(dc_, rc_)) {
    Log("wglCreateContext failed\n");
    return false;
  }
  Log("GL: %s | %s | %s\n", (const char*)glGetString(GL_VENDOR),
      (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
  const char* e = getenv("GTMODERN_VSYNC");
  vsync_ = e ? atoi(e) : 1;
  typedef BOOL(WINAPI * SwapIntervalFn)(int);
  if (auto swap = (SwapIntervalFn)wglGetProcAddress("wglSwapIntervalEXT"))
    Log("vsync: wglSwapIntervalEXT(%d) %s\n", vsync_, swap(vsync_) ? "ok" : "failed");
  else
    Log("vsync: no wglSwapIntervalEXT\n");
  e = getenv("GTMODERN_FPS");
  capAuto_ = !e;
  cap_ = e ? atoi(e) : 0;
  refresh_ = GetDeviceCaps(dc_, VREFRESH);
  if (refresh_ <= 1) refresh_ = 60;  // 0/1 = "hardware default"
  Log("display: %d Hz\n", refresh_);
  LogDpi();
  int64_t freq = 0;
  QueryPerformanceFrequency(&freq);
  tick_ = freq > 0 ? 1.0 / (double)freq : 0.0;
  e = getenv("GTMODERN_HIRES");
  hires_ = e && e[0] == '1';
  return true;
}

// Display scaling (8.7). Pickup.exe is not DPI-aware: at 125% Windows gives
// its window a virtual 96 DPI desktop (1536x864 for 1920x1080) and stretches
// the result. Started with __COMPAT_LAYER=HighDpiAware the window is
// system-aware and sees the real pixels. The window was created before the
// plugin loaded, and its awareness can't change after that, so this only
// reports it. The awareness functions are Windows 10 1607 and later (looked up,
// so the plugin still loads on XP); the monitor size works everywhere.
void GlDevice::LogDpi() {
  MONITORINFO mi = {};
  mi.cbSize = sizeof(mi);
  GetMonitorInfoA(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &mi);
  const char* aware = "unknown (before Windows 10 1607)";
  typedef void*(WINAPI * ContextFn)(HWND);
  typedef int(WINAPI * AwarenessFn)(void*);
  const HMODULE user32 = GetModuleHandleA("user32.dll");
  auto context = (ContextFn)GetProcAddress(user32, "GetWindowDpiAwarenessContext");
  auto awareness = (AwarenessFn)GetProcAddress(user32, "GetAwarenessFromDpiAwarenessContext");
  if (context && awareness) {
    static const char* const names[] = {"unaware", "system-aware", "per-monitor-aware"};
    const int a = awareness(context(window_));
    aware = a >= 0 && a <= 2 ? names[a] : "invalid";
  }
  Log("DPI: window %s, %d DPI seen, monitor %ldx%ld\n", aware, GetDeviceCaps(dc_, LOGPIXELSX),
      mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top);
}

// Windowed: client area = mode size x GTMODERN_SCALE (default 2). Fullscreen:
// a borderless window over the whole monitor (no display mode change); the
// picture is scaled and letterboxed in SetupViewport.
void GlDevice::PlaceWindow(bool fullscreen) {
  if (fullscreen) {
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoA(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &mi);
    SetWindowLongA(window_, (int)GWL_STYLE, (long)(WS_POPUP | WS_VISIBLE));
    SetWindowPos(window_, nullptr, mi.rcMonitor.left, mi.rcMonitor.top,
                 mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                 SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    TakeFocus();
    return;
  }
  // The largest whole-number scale up to GTMODERN_SCALE whose window fits the
  // monitor's work area (a 640x480 game at x2 does not fit a 1024x768 desktop).
  const char* e = getenv("GTMODERN_SCALE");
  int scale = e ? atoi(e) : 2;
  if (scale < 1) scale = 1;
  const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE;
  const DWORD exStyle = (DWORD)GetWindowLongA(window_, (int)GWL_EXSTYLE);
  SetWindowLongA(window_, (int)GWL_STYLE, (long)style);
  MONITORINFO mi = {};
  mi.cbSize = sizeof(mi);
  GetMonitorInfoA(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &mi);
  const RECT& work = mi.rcWork;
  RECT r;
  for (;; --scale) {
    r = {0, 0, width_ * scale, height_ * scale};
    AdjustWindowRectEx(&r, style, 0, exStyle);
    if (scale == 1 || (r.right - r.left <= work.right - work.left &&
                       r.bottom - r.top <= work.bottom - work.top))
      break;
  }
  const int ww = r.right - r.left, wh = r.bottom - r.top;
  int x = work.left + (work.right - work.left - ww) / 2;
  int y = work.top + (work.bottom - work.top - wh) / 2;
  if (x < work.left) x = work.left;
  if (y < work.top) y = work.top;
  SetWindowPos(window_, nullptr, x, y, ww, wh, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
  Log("window: %dx%d client (x%d)\n", width_ * scale, height_ * scale, scale);
  TakeFocus();
}

// The game acquires its keyboard and other input devices in its WM_ACTIVATE
// handler (Pickup.exe 0x414090). gtDirect3D's fullscreen mode (DirectDraw
// exclusive) brings the window to the foreground; our window has to ask, or on
// Windows 10/11 it can start inactive and the first key press only activates it.
void GlDevice::TakeFocus() {
  SetForegroundWindow(window_);
  Log("foreground: %s\n", GetForegroundWindow() == window_ ? "yes" : "no");
}

// Where the game's w x h picture goes in a cw x ch client area: as large as
// fits with its aspect, centred.
void GlDevice::ImageRect(int cw, int ch, int* x, int* y, int* w, int* h) const {
  int vw = cw, vh = cw * height_ / width_;
  if (vh > ch) {
    vh = ch;
    vw = ch * width_ / height_;
  }
  *x = (cw - vw) / 2;
  *y = (ch - vh) / 2;
  *w = vw;
  *h = vh;
}

// Viewport and projection for the game's drawing: at game resolution in the
// bottom-left corner (native_, scaled later by Upscale), or straight to the
// letterboxed window area (GTMODERN_HIRES=1, or a window smaller than the mode).
void GlDevice::SetupViewport() {
  RECT c;
  GetClientRect(window_, &c);
  const int cw = c.right - c.left, ch = c.bottom - c.top;
  if (cw <= 0 || ch <= 0 || width_ <= 0 || height_ <= 0) return;
  native_ = !hires_ && cw >= width_ && ch >= height_;
  if (native_) {
    glViewport(0, 0, width_, height_);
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
  glOrtho(-0.5, width_ - 0.5, height_ - 0.5, -0.5, 0.0, -1.0);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
}

// x87 precision control, as Direct3D leaves it. gtDirect3D sets its cooperative
// level without DDSCL_FPUPRESERVE, so creating its device switches the FPU to
// single precision, and the whole game (Cc.dll's maths and physics, Pickup.exe)
// then computes at 24-bit precision; OpenGL leaves the Windows default, 53-bit
// (docs/port/cc-replacement.md, "Probe"). GTMODERN_FPU=24 (default), 53 or 64 sets
// the precision bits; GTMODERN_FPU=keep leaves the control word alone.
static void SetFpuPrecision() {
  static int pc = -1;  // precision-control bits 8-9: 0 = 24-bit, 2 = 53-bit, 3 = 64-bit
  if (pc == -1) {
    pc = 0;
    if (const char* e = getenv("GTMODERN_FPU")) {
      if (e[0] == 'k') pc = -2;
      else if (e[0] == '5') pc = 2;
      else if (e[0] == '6') pc = 3;
    }
  }
  if (pc < 0) return;
  unsigned short cw;
  __asm__ volatile("fnstcw %0" : "=m"(cw));
  const unsigned short set = (unsigned short)((cw & ~0x0300) | (pc << 8));
  if (set != cw) __asm__ volatile("fldcw %0" : : "m"(set));
  Log("x87 control word %04x -> %04x\n", cw, set);
}

bool GlDevice::SetMode(int w, int h, bool fullscreen) {
  Log("SetMode %dx%d %s\n", w, h, fullscreen ? "fullscreen" : "windowed");
  SetFpuPrecision();
  if (rc_ && w == width_ && h == height_ && fullscreen == fullscreen_) return true;
  width_ = w;
  height_ = h;
  widthF_ = (float)w;
  heightF_ = (float)h;
  fullscreen_ = fullscreen;
  PlaceWindow(fullscreen);
  if (!rc_ && !CreateContext()) return false;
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
  glVertexPointer(4, GL_FLOAT, sizeof(GlVertex), &batch_[0].x);
  glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(GlVertex), &batch_[0].r);
  glTexCoordPointer(2, GL_FLOAT, sizeof(GlVertex), &batch_[0].u);
  SetupViewport();
  ResetClipWindow();  // as the D3D plugin does after a mode change
  return true;
}

void GlDevice::Shutdown() {
  TRACE("Shutdown\n");
  if (!rc_) return;
  FlushTextures();  // deletes every GtTexture while the context still exists
  if (screenTex_) glDeleteTextures(1, &screenTex_);
  if (presentTex_) glDeleteTextures(1, &presentTex_);
  screenTex_ = presentTex_ = 0;
  presentW_ = presentH_ = 0;
  wglMakeCurrent(nullptr, nullptr);
  wglDeleteContext(rc_);
  rc_ = nullptr;
  ReleaseDC(window_, dc_);
  dc_ = nullptr;
  Log("Shutdown\n");
}

void GlDevice::Clear() {
  TRACE("Clear\n");
  if (!rc_) return;
  SetupViewport();  // follows window resizes
  ++clears_;
  glDepthMask(1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void GlDevice::Present() {
  TRACE("Present\n");
  if (!rc_) return;
  if (inBatch_) End();
  ++frame_;
  if (frame_ <= 3 || frame_ % 500 == 0)
    Log("frame %u: %u batches, %u triangles, %u screen writes, %u fps, GL error %u\n", frame_,
        batches_, triangles_, writes_, fps_, glGetError());
  if (frame_ <= 3) Log("  foreground: %s\n", GetForegroundWindow() == window_ ? "yes" : "no");
  // Small frames that draw over the previous one (no Clear, no full-screen
  // picture), e.g. a loading screen that only adds its progress bar. (Race
  // frames don't clear either, but they draw hundreds of batches.)
  if (!clears_ && !writes_ && batches_ < 50 && partialLogged_ < 20) {
    ++partialLogged_;
    Log("frame %u draws over the previous frame (no Clear or WriteScreen): %u batches\n", frame_,
        batches_);
  }
  DumpFrame();
  if (native_) Upscale();
  SwapBuffers(dc_);
  Pace();
  if (native_) RestoreFrame();
  triangles_ = batches_ = writes_ = clears_ = 0;
}

// After a swap the back buffer's contents are undefined (and Upscale cleared
// them). DirectDraw's surfaces keep their pixels, and a screen that only draws
// what changed relies on that, so put the frame just shown back where the game
// draws: the bottom-left corner, 1:1 from presentTex_. Then restore the game's
// projection.
void GlDevice::RestoreFrame() {
  if (presentTex_) {
    glViewport(0, 0, width_, height_);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindTexture(GL_TEXTURE_2D, presentTex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    texture_ = nullptr;
    const float su = (float)width_ / presentW_, sv = (float)height_ / presentH_;
    const float q[6][4] = {{0, 0, 0, 0}, {1, 0, su, 0}, {1, 1, su, sv},
                           {0, 0, 0, 0}, {1, 1, su, sv}, {0, 1, 0, sv}};
    for (int i = 0; i < 6; ++i) {
      GlVertex& d = batch_[i];
      d = {q[i][0], q[i][1], 0.0f, 1.0f, 255, 255, 255, 255, q[i][2], q[i][3]};
    }
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glEnable(GL_DEPTH_TEST);
  }
  SetupViewport();
}

// Scale the frame drawn at game resolution (bottom-left corner of the back
// buffer) to the window: copy it to a texture, clear, draw one quad.
// GTMODERN_FILTER=nearest|linear; default nearest at whole-number scales.
void GlDevice::Upscale() {
  RECT c;
  GetClientRect(window_, &c);
  const int cw = c.right - c.left, ch = c.bottom - c.top;
  if (!presentTex_) glGenTextures(1, &presentTex_);
  glBindTexture(GL_TEXTURE_2D, presentTex_);
  const int tw = NextPow2Min8(width_), th = NextPow2Min8(height_);
  if (tw != presentW_ || th != presentH_) {
    presentW_ = tw;
    presentH_ = th;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, tw, th, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
  }
  glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width_, height_);
  int x, y, w, h;
  ImageRect(cw, ch, &x, &y, &w, &h);
  const char* e = getenv("GTMODERN_FILTER");
  const bool nearest = e ? e[0] == 'n' : (w % width_ == 0 && h % height_ == 0);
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
  const float su = (float)width_ / tw, sv = (float)height_ / th;
  const float q[6][4] = {{0, 0, 0, 0}, {1, 0, su, 0}, {1, 1, su, sv},
                         {0, 0, 0, 0}, {1, 1, su, sv}, {0, 1, 0, sv}};
  for (int i = 0; i < 6; ++i) {
    GlVertex& d = batch_[i];
    d = {q[i][0], q[i][1], 0.0f, 1.0f, 255, 255, 255, 255, q[i][2], q[i][3]};
  }
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glEnable(GL_DEPTH_TEST);
}

// Measure the frame rate (fps_, every 120 frames). If vsync was asked for but
// frames come clearly faster than the display refreshes (VMware's driver
// ignores the swap interval), cap at the refresh rate like a vsync-locked
// display. A 165 Hz screen running at 165 fps is vsync working, not a reason to
// cap. GTMODERN_FPS=n sets the cap (0 = none).
void GlDevice::Pace() {
  if (tick_ <= 0.0) return;
  int64_t count;
  QueryPerformanceCounter(&count);
  double now = (double)count * tick_;
  if (frame_ - markFrame_ >= 120) {
    if (mark_ > 0.0 && now > mark_) fps_ = (unsigned)(int)((double)(frame_ - markFrame_) / (now - mark_));
    mark_ = now;
    markFrame_ = frame_;
    if (capAuto_ && !cap_ && vsync_ > 0 && (int)fps_ > refresh_ + refresh_ / 4 + 5) {
      cap_ = refresh_;
      Log("vsync has no effect (%u fps on a %d Hz display): capping at %d fps\n", fps_, refresh_,
          cap_);
    }
  }
  if (cap_ <= 0) return;
  const double period = 1.0 / cap_;
  next_ += period;
  if (next_ < now - period) next_ = now;  // fell behind: don't try to catch up
  for (;;) {
    QueryPerformanceCounter(&count);
    const double left = next_ - (double)count * tick_;
    if (left <= 0.0) break;
    Sleep(left > 0.016 ? 1 : 0);  // Sleep(1) can take a whole 15.6 ms timer tick
  }
}

void GlDevice::DumpFrame() {
  const char* list = getenv("GTMODERN_SHOT");
  if (!list) return;
  bool want = false;
  for (const char* p = list; *p;) {
    if ((unsigned)atoi(p) == frame_) want = true;
    while (*p && *p != ',') ++p;
    if (*p == ',') ++p;
  }
  if (!want) return;
  // The frame at game resolution (native_), else the whole client area.
  RECT c;
  GetClientRect(window_, &c);
  const int w = native_ ? width_ : c.right - c.left, h = native_ ? height_ : c.bottom - c.top;
  uint8_t* px = (uint8_t*)malloc((size_t)w * h * 4);
  if (!px) return;
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadBuffer(GL_BACK);
  glReadPixels(0, 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, px);
  // Uncompressed 32-bit TGA, bottom-up rows (what GL returns).
  uint8_t hdr[18] = {0, 0, 2};
  hdr[12] = (uint8_t)w; hdr[13] = (uint8_t)(w >> 8);
  hdr[14] = (uint8_t)h; hdr[15] = (uint8_t)(h >> 8);
  hdr[16] = 32; hdr[17] = 8;
  char name[64];
  Format(name, sizeof(name), "gtModern-%04u.tga", frame_);
  if (FILE* f = fopen(name, "wb")) {
    fwrite(hdr, 1, sizeof(hdr), f);
    fwrite(px, 1, (size_t)w * h * 4, f);
    fclose(f);
    Log("wrote %s (%dx%d)\n", name, w, h);
  }
  free(px);
}

// ---------------------------------------------------------------- batches

void GlDevice::Begin(const GtMaterialData* m, int zmode, int primitive) {
  TRACE("Begin mat=%p tex=%p alpha=%d z=%d prim=%d\n", (const void*)m, m ? (void*)m->texture : nullptr, m ? (int)m->alpha : -1, zmode, primitive);
  if (!rc_ || inBatch_) return;
  inBatch_ = true;
  ++batches_;
  primitive_ = primitive;
  count_ = 0;
  switch (zmode) {  // gtDirect3D jump table 0x10003508
    case 1: glDepthFunc(GL_LEQUAL); glDepthMask(1); break;
    case 2: glDepthFunc(GL_ALWAYS); glDepthMask(1); break;
    case 3: glDepthFunc(GL_LEQUAL); glDepthMask(0); break;
    case 4: glDepthFunc(GL_ALWAYS); glDepthMask(0); break;
    default: break;
  }
  glShadeModel(m && m->gouraud ? GL_SMOOTH : GL_FLAT);
  alpha_ = m ? m->alpha : GT_ALPHA_OPAQUE;
  switch (alpha_) {  // gtDirect3D jump table 0x10003518
    case GT_ALPHA_SCREEN: glEnable(GL_BLEND); glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE); break;
    case GT_ALPHA_MULTIPLY: glEnable(GL_BLEND); glBlendFunc(GL_ZERO, GL_SRC_COLOR); break;
    case GT_ALPHA_BLEND: glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); break;
    default: glDisable(GL_BLEND); break;
  }
  texture_ = (primitive == 3 && m) ? static_cast<GlTexture*>(m->texture) : nullptr;
  if (texture_) {
    // Which blend mode the engine draws textures that have alpha with: mode 0
    // means the alpha is ignored (gtDirect3D never enables alpha testing).
    if (texture_->hasAlpha_ && !texture_->usageLogged_) {
      texture_->usageLogged_ = true;
      Log("alpha texture %s drawn with blend mode %d\n", texture_->name_, (int)alpha_);
    }
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    texture_->Bind();
  } else {
    glDisable(GL_TEXTURE_2D);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
  }
}

void GlDevice::Add(const GtVertex* gv) {
  const GtVertexData& s = *reinterpret_cast<const GtVertexData*>(gv);
  GlVertex& d = batch_[count_++];
  const float rhw = s.rhw > 0.0f ? s.rhw : 1.0f;
  const float w = 1.0f / rhw;
  d.x = s.x * w;
  d.y = s.y * w;
  d.z = (1.0f - s.rhw) * w;
  d.w = w;
  const bool opaque = alpha_ == GT_ALPHA_OPAQUE || alpha_ == GT_ALPHA_SCREEN;
  if (s.projected) {
    d.r = ToByte(s.rw * w);
    d.g = ToByte(s.gw * w);
    d.b = ToByte(s.bw * w);
    d.a = opaque ? 255 : ToByte(s.aw * w);
  } else {
    d.r = ToByte(s.r);
    d.g = ToByte(s.g);
    d.b = ToByte(s.b);
    d.a = opaque ? 255 : ToByte(s.a);
  }
  if (texture_) {
    const float u = s.projected ? s.uw * w : s.u;
    const float v = s.projected ? s.vw * w : s.v;
    d.u = u * texture_->scaleU_;
    d.v = v * texture_->scaleV_;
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
  if (!inBatch_) return;
  Flush();
  inBatch_ = false;
}

void GlDevice::DrawPoint(GtVertex* a) {
  if (!inBatch_ || primitive_ != 1) return;
  if (count_ + 1 > kMaxBatch) Flush();
  Add(a);
}

void GlDevice::DrawLine(GtVertex* a, GtVertex* b) {
  if (!inBatch_ || primitive_ != 2) return;
  if (count_ + 2 > kMaxBatch) Flush();
  Add(a);
  Add(b);
}

void GlDevice::DrawTriangle(GtVertex* a, GtVertex* b, GtVertex* c) {
  if (!inBatch_ || primitive_ != 3) return;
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
  TRACE("WriteScreen %p %d %d\n", (void*)image, x, y);
  if (!rc_ || !image) return false;
  if (image->GetFormat() != GT_FMT_ARGB8888 && !image->Convert(GT_FMT_ARGB8888, true))
    return false;
  if (inBatch_) End();
  ++writes_;
  const int w = image->GetWidth(0), h = image->GetHeight(0);
  if (!screenTex_) glGenTextures(1, &screenTex_);
  glBindTexture(GL_TEXTURE_2D, screenTex_);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, 0);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, image->GetPitch(0) / 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE,
               image->GetImagePtr(0));
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glDisable(GL_BLEND);
  glDepthFunc(GL_ALWAYS);
  glDepthMask(0);
  texture_ = nullptr;
  // Quad corners at pixel edges: -0.5 undoes the half-pixel shift of the projection.
  const float x0 = x - 0.5f, y0 = y - 0.5f, x1 = x0 + w, y1 = y0 + h;
  const float q[6][4] = {{x0, y0, 0, 0}, {x1, y0, 1, 0}, {x1, y1, 1, 1},
                         {x0, y0, 0, 0}, {x1, y1, 1, 1}, {x0, y1, 0, 1}};
  for (int i = 0; i < 6; ++i) {
    GlVertex& d = batch_[i];
    d = {q[i][0], q[i][1], 0.0f, 1.0f, 255, 255, 255, 255, q[i][2], q[i][3]};
  }
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glDepthMask(1);
  return true;
}

// Screenshots: gtDirect3D locks the primary surface, i.e. the last presented
// frame. Native mode keeps exactly that frame in presentTex_; otherwise read
// the back buffer (nearest pixel when the window is scaled).
GtImage* GlDevice::ReadScreen(GtImage* into) {
  TRACE("ReadScreen %p\n", (void*)into);
  if (!rc_ || !into || width_ <= 0) return nullptr;
  if (presentTex_ && !hires_) {
    uint8_t* tex = (uint8_t*)malloc((size_t)presentW_ * presentH_ * 4);
    if (!tex) return nullptr;
    glBindTexture(GL_TEXTURE_2D, presentTex_);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, tex);
    if (texture_) glBindTexture(GL_TEXTURE_2D, texture_->gl_);  // in case a batch is open
    into->Create(width_, height_, GT_FMT_ARGB8888);
    uint8_t* dst = (uint8_t*)into->GetImagePtr(0);
    const int pitch = into->GetPitch(0);
    for (int y = 0; y < height_; ++y)  // texture rows are bottom-up
      memcpy(dst + y * pitch, tex + (size_t)(height_ - 1 - y) * presentW_ * 4, (size_t)width_ * 4);
    free(tex);
    return into;
  }
  RECT c;
  GetClientRect(window_, &c);
  const int cw = c.right - c.left, ch = c.bottom - c.top;
  uint8_t* full = (uint8_t*)malloc((size_t)cw * ch * 4);
  if (!full) return nullptr;
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadBuffer(GL_BACK);
  glReadPixels(0, 0, cw, ch, GL_BGRA, GL_UNSIGNED_BYTE, full);
  into->Create(width_, height_, GT_FMT_ARGB8888);
  int vw = cw, vh = cw * height_ / width_;
  if (vh > ch) { vh = ch; vw = ch * width_ / height_; }
  const int ox = (cw - vw) / 2, oy = (ch - vh) / 2;
  uint8_t* dst = (uint8_t*)into->GetImagePtr(0);
  const int pitch = into->GetPitch(0);
  for (int y = 0; y < height_; ++y) {
    const int sy = ch - 1 - (oy + y * vh / height_);  // GL rows are bottom-up
    for (int x = 0; x < width_; ++x) {
      const int sx = ox + x * vw / width_;
      memcpy(dst + y * pitch + x * 4, full + ((size_t)sy * cw + sx) * 4, 4);
    }
  }
  free(full);
  return into;
}

}  // namespace

// ---------------------------------------------------------------- exports

extern "C" {
__declspec(dllexport) char dllName[] = "Modern (OpenGL)";
__declspec(dllexport) int dllVer = 0x10b;  // GtOpenDevice refuses anything else

__declspec(dllexport) GtDevice* __cdecl dllCreate(HINSTANCE inst, HWND wnd) {
  InstallCrashLog();
  Log("dllCreate hwnd=%p\n", (void*)wnd);
  g_device = new GlDevice(inst, wnd);
  return g_device;
}
}
