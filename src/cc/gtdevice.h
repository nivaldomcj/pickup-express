// Cc.dll's GtDevice, the renderer plugins' base class (docs/engine/renderer-plugin.md),
// and GtOpenDevice / GtEnumDevices, which load the plugins. Layout, vftable
// and exported members as the original (docs/port/cc-replacement.md, "Step 4.6.4";
// docs/engine/engine-cc.md, "GtDevice base"). Definitions in gtdevice.cpp.
#pragma once

#include "ptr32.h"

#include "clip.h"  // CcPolyProcess, CcPolyVertex, GtVertex
#include "srtnode.h"  // CcColorInt
#include "gt.h"

CC_LAYOUT_BEGIN

struct HINSTANCE__;
struct HWND__;
class GtImage;
class GtTexture;

// What Begin gets (0x10): BlitStretch's and Fill's batches.
struct GtBatchMaterial {
    unsigned char gouraud;  // +0x00
    GT_ALPHA alpha;         // +0x04
    Ptr32<GtTexture> texture;     // +0x08
    unsigned unknown_c;     // +0x0c 0
};

// The device (0x58). The plugins derive from it and implement the pure
// slots (2-8, 16-20, 47: here stubs that call _purecall, as the original's
// vftable entries do; declared pure, the class would be abstract and clang
// would make its deleting destructor a trap); the blits, the clip window and the defaults are Cc.dll's. Every
// blit ends in BlitStretch (slot 31) or the rotated BlitStretchRotate
// (slot 35): two triangles, clipped to the window, in one batch. A blit's
// last bool skips the X/Y/U/V corrections (slots 9-12).
class GtDevice : public CcPolyProcess {
public:
    GtDevice(const GtDevice& b);  // all fields
    GtDevice& operator=(const GtDevice& b);
    void Release();  // the deleting destructor, then FreeLibrary of the plugin
    GtTexture* GetNextTexture(GtTexture* t);  // the device's list from the start (0) or after t

    void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) override;  // slot 0: DrawTriangle
    virtual bool SetMode(int w, int h, bool fullscreen);  // pure  // 2
    virtual bool Init();  // pure                                  // 3
    virtual void Shutdown();  // pure                              // 4
    virtual void Activate();  // pure                              // 5
    virtual void Deactivate();  // pure                            // 6
    virtual void Clear();  // pure                                 // 7
    virtual void Present();  // pure                               // 8
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wignored-qualifiers"  // the const is in the mangled names
    virtual const float GetXCorrection();                     // 9: 0 here
    virtual const float GetYCorrection();                     // 10
    virtual const float GetUCorrection();                     // 11
    virtual const float GetVCorrection();                     // 12
#pragma clang diagnostic pop
    virtual void FogEnable(CcColorInt c, float density);      // 13: stored only
    virtual void FogDisable();                                // 14
    virtual void SetZRange(float n, float f);                 // 15: stored only
    virtual void Begin(const GtBatchMaterial* m, int zmode, int primitive);  // pure  // 16
    virtual void End();  // pure                                                      // 17
    virtual void DrawPoint(GtVertex* a);  // pure                                     // 18
    virtual void DrawLine(GtVertex* a, GtVertex* b);  // pure                         // 19
    virtual void DrawTriangle(GtVertex* a, GtVertex* b, GtVertex* c);  // pure        // 20
    virtual void EnableBlitDepth(float z, float rhw);  // 21: blits at z (when above 0)
    virtual void DisableBlitDepth();                   // 22
    // The overloads sit in the vftable in reverse order (23-26, ...).
    virtual void Blit(GtTexture* t, float x, float y, bool raw);
    virtual void Blit(GtTexture* t, float x, float y, CcColorInt c, bool raw);
    virtual void Blit(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, bool raw);
    virtual void Blit(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, CcColorInt c, bool raw);
    virtual void BlitRotate(GtTexture* t, float x, float y, float angle, bool raw);
    virtual void BlitRotate(GtTexture* t, float x, float y, float angle, CcColorInt c, bool raw);
    virtual void BlitRotate(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, float angle, bool raw);
    virtual void BlitRotate(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, float angle, CcColorInt c,
                            bool raw);
    virtual void BlitStretch(GtTexture* t, float x, float y, float w, float h, bool raw);
    virtual void BlitStretch(GtTexture* t, float x, float y, float w, float h, CcColorInt c, bool raw);
    virtual void BlitStretch(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, bool raw);
    virtual void BlitStretch(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, CcColorInt c,
                             bool raw);
    virtual void BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float angle, bool raw);
    virtual void BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float angle, CcColorInt c, bool raw);
    virtual void BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                                   float angle, bool raw);
    virtual void BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                                   float angle, CcColorInt c, bool raw);
    virtual void Fill(CcColorInt c, float x, float y, float w, float h, bool raw);  // 40: blend 0, raw passed as 0
    virtual void Fill(CcColorInt c, float x, float y, float w, float h, GT_ALPHA alpha, bool raw);  // 39: no corrections
    virtual GT_FMT GetScreenFormat();           // 41: GT_FMT_NONE here
    virtual GtImage* ReadScreen(GtImage* img);  // 42: 0 here
    virtual bool WriteScreen(GtImage* img, int x, int y);  // 43: false here
    virtual void SetClipWindow(float x0, float y0, float x1, float y1);  // 44: corrected, then kept on the screen
    virtual void ResetClipWindow();                                      // 45: the screen

protected:
    GtDevice(HINSTANCE__* lib, HWND__* wnd);
    virtual ~GtDevice();  // 46 (deleting): the objects at +0x40, then the textures
    virtual GtTexture* LoadTexture(char* name, char* file, bool flip_a, bool flip_b, bool rotate, bool clockwise);  // pure  // 47
    virtual GtTexture* CreateTexture(int w, int h, GT_FMT f);  // 48: 0 here
    void FlushTextures();  // deletes every texture
    void ClipPoly(GtVertex& a, GtVertex& b, GtVertex& c, int plane);  // planes 0-3 of the window, then DrawTriangle
    void ClipLine(GtVertex& a, GtVertex& b, GtVertex& dst, int plane);  // a -> b cut at the plane into dst

public:
    int mode_w, mode_h;        // +0x0c
    float screen_w, screen_h;  // +0x14
    float z_near, z_far;       // +0x1c 0.01, 200
    float clip_x0, clip_x1;    // +0x24
    float clip_y0, clip_y1;    // +0x2c
    Ptr32<HINSTANCE__> lib;          // +0x34 the plugin (Release frees it)
    Ptr32<HWND__> wnd;               // +0x38
    Ptr32<GtTexture> textures;       // +0x3c
    Ptr32<void> objects;             // +0x40 deleted by the destructor (vftable slot 4, deleting)
    float blit_z, blit_rhw;    // +0x44 0, 1
    bool fog;                  // +0x4c
    unsigned char pad_4d[3];
    CcColorInt fog_colour;     // +0x50 0xffffff
    float fog_density;         // +0x54
};

static_assert(sizeof(GtDevice) == 0x58 + pux::cc::kVptrExtra && sizeof(GtBatchMaterial) == 0x10);

// The plugins: gt*.dll next to the game (not *_profile.dll, *_debug.dll) with
// dllName, dllVer (0x10b) and dllCreate(HINSTANCE, HWND).
bool GtEnumDevices(bool (*cb)(char* file, char* name, void* user), void* user);
GtDevice* GtOpenDevice(char* file, HWND__* wnd);

CC_LAYOUT_END
