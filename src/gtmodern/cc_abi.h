// Cc.dll classes as a renderer plugin sees them (MSVC 6 C++ ABI, 32-bit x86).
//
// Our declarations must produce exactly the mangled names Cc.dll exports and
// exactly its vtable layouts, because the plugin subclasses GtDevice and
// GtTexture and Cc.dll / Pickup.exe call through those vtables. Sources:
// docs/engine/renderer-plugin.md (49-slot GtDevice table) and docs/engine/engine-cc.md.
// Checked at build time by static_asserts below and after linking by
// tools/re/gtmodern_check.py (vtable slots against Cc.dll's own vftable).
//
// MSVC vtable order: new virtuals in declaration order, except that overloads
// of one name are grouped at the first one's position in *reverse*
// declaration order (clang's Microsoft ABI does the same). That is why the
// Blit/Fill overloads below are declared in the opposite order to the slots.
#pragma once

#include <stddef.h>
#include <stdint.h>

#define CC_IMPORT __declspec(dllimport)

struct HINSTANCE__;
struct HWND__;

enum GT_FMT {
  GT_FMT_NONE = 0,
  GT_FMT_P8 = 3,
  GT_FMT_RGB565 = 5,    // 16-bit word: R 0xf800, G 0x07e0, B 0x001f
  GT_FMT_ARGB4444 = 6,  // 16-bit word: A 0xf000, R 0x0f00, G 0x00f0, B 0x000f
  GT_FMT_RGB888 = 7,
  GT_FMT_ARGB8888 = 8,  // little-endian dword 0xAARRGGBB = bytes B, G, R, A
};

// Blend modes (Begin, Fill). docs/engine/renderer-plugin.md "Blend mode".
enum GT_ALPHA {
  GT_ALPHA_OPAQUE = 0,
  GT_ALPHA_SCREEN = 1,    // INVDESTCOLOR, ONE
  GT_ALPHA_MULTIPLY = 2,  // ZERO, SRCCOLOR
  GT_ALPHA_BLEND = 3,     // SRCALPHA, INVSRCALPHA
};

class CcColorInt {
 public:
  uint32_t argb;
};

class CcPolyVertex;
class GtVertex;  // Cc.dll's class; its fields are read through GtVertexData
class GtImage;
class GtTexture;
class GtDevice;

// GtVertex fields as the D3D plugins read them (conversion at gtDirect3D
// 0x10004800 / 0x10004930). Coordinates are already projected to screen pixels.
struct GtVertexData {
  uint32_t unk00;
  uint8_t projected;  // +0x04: colour/uv below are also given pre-multiplied by rhw
  uint8_t pad05[3];
  float x, y;         // +0x08 screen position, pixels
  float z;            // +0x10 (unused: the plugin writes 1 - rhw)
  float r, g, b, a;   // +0x14 0..1
  float rw, gw, bw, aw;  // +0x24 colour * rhw
  float u, v;         // +0x34 0..1 over the texture's original size
  float uw, vw;       // +0x3c u * rhw, v * rhw
  float rhw;          // +0x44 1 / w
};
static_assert(offsetof(GtVertexData, rhw) == 0x44);

// First argument of Begin (slot 16); probably Cc.dll's GtMaterial.
struct GtMaterialData {
  uint8_t gouraud;  // +0: SHADEMODE GOURAUD if set, else FLAT
  uint8_t pad01[3];
  GT_ALPHA alpha;   // +4
  GtTexture* texture;  // +8, may be null
  uint32_t unk0c;
};

class CC_IMPORT CcPolyProcess {
 public:
  virtual void ProcessPoly(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int) = 0;  // slot 0
  virtual bool DiscardPoly(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&);         // slot 1
};

// 0x50 bytes. Field names are ours (from GtImage::Create / Map / ctor).
class CC_IMPORT GtImage {
 public:
  GtImage();
  ~GtImage();  // not virtual in Cc.dll
  virtual bool Save(char* file);                  // slot 0
  virtual bool Resize(int w, int h, bool scale);  // slot 1

  bool Create(int w, int h, GT_FMT fmt);
  bool Map(void* pixels, int w, int h, GT_FMT fmt);
  bool FormatAvailable(char* file, GT_FMT fmt);
  bool LoadAs(char* file, GT_FMT fmt, bool a, bool b);
  void Free();
  GT_FMT GetFormat();
  int GetWidth(int level);
  int GetHeight(int level);
  int GetPitch(int level);
  int GetMipmapLevels();
  void* GetImagePtr(int level);
  int GetPixelSize();  // bits
  bool Convert(GT_FMT fmt, bool alphaChange);  // false: refuse to add/drop alpha
  void Flip(bool a, bool b);
  void Rotate(bool dir);
  bool Optimize();

  GT_FMT format_;        // +0x04
  int mipLevels_;        // +0x08
  int paletteEntries_;   // +0x0c
  CcColorInt* palette_;  // +0x10
  int width_;            // +0x14
  int height_;           // +0x18
  uint8_t flag1c_;       // +0x1c (1 after construction)
  uint8_t mapped_;       // +0x1d
  uint8_t pad1e_[2];
  int unk20_;            // +0x20 (CreateTexture sets -1)
  void* levels_[9];      // +0x24
  int unk48_, unk4c_;
};

// 0x84 bytes: GtImage + linked-list node in the device's texture list.
class CC_IMPORT GtTexture : public GtImage {
 public:
  virtual void Scale(float);   // slot 2
  virtual void NotifyUpdate();  // slot 3: pixels changed, re-upload
  char* GetName();
  char* GetFilename();

 protected:
  GtTexture(GtDevice* device);
  virtual ~GtTexture();  // slot 4 (deleting destructor)
  bool Resize(int w, int h, bool scale) override;
  bool LoadAs(GT_FMT fmt);  // loads filename_ in this format

 public:
  GtTexture* next_;     // +0x50 (GtDevice::GetNextTexture)
  GtTexture* prev_;     // +0x54
  GtDevice* device_;    // +0x58
  int unk5c_, unk60_, unk64_;
  int origWidth_;       // +0x68 size before padding (Blit uses it)
  int origHeight_;      // +0x6c
  char* name_;          // +0x70 malloc'd, freed by ~GtTexture
  char* filename_;      // +0x74 malloc'd, freed by ~GtTexture
  int unk78_, unk7c_, unk80_;
};

// 0x58 bytes, 49 virtual slots. Slots marked "ours" are pure in Cc.dll and
// named by us; the others carry Cc.dll's exported names.
class CC_IMPORT GtDevice : public CcPolyProcess {
 public:
  void Release();
  GtTexture* GetNextTexture(GtTexture* prev);

  void ProcessPoly(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int) override;  // slot 0
  virtual bool SetMode(int w, int h, bool fullscreen) = 0;  // 2 (ours)
  virtual bool Init() = 0;                                  // 3 (ours)
  virtual void Shutdown() = 0;                              // 4 (ours)
  virtual void Activate() = 0;                              // 5 (ours)
  virtual void Deactivate() = 0;                            // 6 (ours)
  virtual void Clear() = 0;                                 // 7
  virtual void Present() = 0;                               // 8 (ours)
  virtual const float GetXCorrection();                     // 9
  virtual const float GetYCorrection();                     // 10
  virtual const float GetUCorrection();                     // 11
  virtual const float GetVCorrection();                     // 12
  virtual void FogEnable(CcColorInt colour, float density);  // 13
  virtual void FogDisable();                                // 14
  virtual void SetZRange(float zNear, float zFar);          // 15
  virtual void Begin(const GtMaterialData* m, int zmode, int primitive) = 0;  // 16 (ours)
  virtual void End() = 0;                                   // 17 (ours)
  virtual void DrawPoint(GtVertex* a) = 0;                  // 18 (ours)
  virtual void DrawLine(GtVertex* a, GtVertex* b) = 0;      // 19 (ours)
  virtual void DrawTriangle(GtVertex* a, GtVertex* b, GtVertex* c) = 0;  // 20 (ours)
  virtual void EnableBlitDepth(float, float);               // 21
  virtual void DisableBlitDepth();                          // 22
  // slots 23..26 (reverse of declaration)
  virtual void Blit(GtTexture*, float, float, bool);
  virtual void Blit(GtTexture*, float, float, CcColorInt, bool);
  virtual void Blit(GtTexture*, float, float, float, float, float, float, bool);
  virtual void Blit(GtTexture*, float, float, float, float, float, float, CcColorInt, bool);
  // 27..30
  virtual void BlitRotate(GtTexture*, float, float, float, bool);
  virtual void BlitRotate(GtTexture*, float, float, float, CcColorInt, bool);
  virtual void BlitRotate(GtTexture*, float, float, float, float, float, float, float, bool);
  virtual void BlitRotate(GtTexture*, float, float, float, float, float, float, float, CcColorInt,
                          bool);
  // 31..34
  virtual void BlitStretch(GtTexture*, float, float, float, float, bool);
  virtual void BlitStretch(GtTexture*, float, float, float, float, CcColorInt, bool);
  virtual void BlitStretch(GtTexture*, float, float, float, float, float, float, float, float,
                           bool);
  virtual void BlitStretch(GtTexture*, float, float, float, float, float, float, float, float,
                           CcColorInt, bool);
  // 35..38
  virtual void BlitStretchRotate(GtTexture*, float, float, float, float, float, bool);
  virtual void BlitStretchRotate(GtTexture*, float, float, float, float, float, CcColorInt, bool);
  virtual void BlitStretchRotate(GtTexture*, float, float, float, float, float, float, float,
                                 float, float, bool);
  virtual void BlitStretchRotate(GtTexture*, float, float, float, float, float, float, float,
                                 float, float, CcColorInt, bool);
  // 39..40
  virtual void Fill(CcColorInt, float, float, float, float, bool);
  virtual void Fill(CcColorInt, float, float, float, float, GT_ALPHA, bool);
  virtual GT_FMT GetScreenFormat();                          // 41
  virtual GtImage* ReadScreen(GtImage* into);                // 42
  virtual bool WriteScreen(GtImage* image, int x, int y);    // 43
  virtual void SetClipWindow(float x0, float y0, float x1, float y1);  // 44
  virtual void ResetClipWindow();                            // 45

 protected:
  GtDevice(HINSTANCE__* instance, HWND__* window);
  virtual ~GtDevice();  // 46 (deleting destructor)
  virtual GtTexture* LoadTexture(char* name, char* file, bool flipA, bool flipB, bool rotate,
                                 bool rotateDir) = 0;  // 47 (ours)
  virtual GtTexture* CreateTexture(int w, int h, GT_FMT fmt);  // 48
  void FlushTextures();  // deletes every texture in the list

 public:
  uint8_t pad04_[8];
  int width_;            // +0x0c set by SetMode
  int height_;           // +0x10
  float widthF_;         // +0x14
  float heightF_;        // +0x18
  float zNear_;          // +0x1c 0.01
  float zFar_;           // +0x20 200
  float clipX0_, clipX1_, clipY0_, clipY1_;  // +0x24 (SetClipWindow)
  HINSTANCE__* module_;  // +0x34 FreeLibrary'd by Release()
  HWND__* window_;       // +0x38
  GtTexture* textures_;  // +0x3c list head
  void* list40_;         // +0x40 second list, also deleted by ~GtDevice
  float blitZ_;          // +0x44 (EnableBlitDepth)
  float blitRhw_;        // +0x48 1.0
  uint8_t fogOn_;        // +0x4c
  uint8_t pad4d_[3];
  CcColorInt fogColour_;  // +0x50
  float fogDensity_;     // +0x54
};

static_assert(sizeof(GtImage) == 0x50);
static_assert(sizeof(GtTexture) == 0x84);
static_assert(sizeof(GtDevice) == 0x58);
static_assert(offsetof(GtTexture, origWidth_) == 0x68);
static_assert(offsetof(GtDevice, textures_) == 0x3c);
static_assert(offsetof(GtDevice, fogDensity_) == 0x54);
