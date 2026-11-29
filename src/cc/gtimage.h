// Cc.dll's GtImage (an image of mip levels in one GT_FMT, with a palette),
// layout and exported members as the original (docs/cc-replacement.md,
// "Step 4.6.2"; docs/engine-cc.md, "Images"). Definitions in gtimage.cpp;
// the file functions are step 4.6.2.2 (Save, the vftable's slot 0, is still
// CcOrig.dll's).
#pragma once

#include "gt.h"
#include "srtnode.h"  // CcColorInt

class GtImage {
public:
    GtImage();
    GtImage(const GtImage& b);  // fields copied, levels shared
    ~GtImage();                 // Free
    GtImage& operator=(const GtImage& b);

    virtual bool Save(char* file);                  // slot 0
    virtual bool Resize(int w, int h, bool filter);  // slot 1: tiled or cropped, or filtered as ARGB8888

    bool Create(int w, int h, GT_FMT f);
    bool Map(void* pixels, int w, int h, GT_FMT f);  // not owned: most changes refuse it
    void Free();
    unsigned GetChecksum();  // the CRC-32 of the ARGB8888 pixels, kept
    void SetFormat(GT_FMT f);  // only to one with the same pixel size
    bool IsAlpha();
    bool IsPalette();
    GT_FMT GetFormat();
    int GetWidth(int level);
    int GetHeight(int level);
    int GetPitch(int level);
    int GetMipmapLevels();
    void* GetImagePtr(int level);
    int GetPixelSize();  // bits
    int GetImageSize(int level);  // bytes; a negative level n: the first -n levels together
    CcColorInt* GetPalettePtr();
    int GetPaletteEntries();
    int CreateMipmapLevels(int n);  // up to 9, each above 4 pixels and a power-of-two fraction
    bool Optimize();  // P8 and AP88: the unused palette entries out, the rest by brightness
    void Merge();     // all levels in one block
    void Split();     // each level its own block
    void Flip(bool horizontal, bool vertical);
    void Rotate(bool clockwise);
    bool Convert(GT_FMT f, bool force);
    bool Convert(GT_FMT f, int colours, bool force);
    GtImage* Duplicate();
    GtImage* Duplicate(int x0, int y0, int x1, int y1);
    void CopyFrom(GT_FMT f, void* pixels, int w, int h, int pitch);  // into level 0

protected:
    unsigned GetCRC();
    int GetPaletteSize();
    bool IsAlpha(GT_FMT f);
    bool IsPalette(GT_FMT f);
    bool ConvertToARGB8888();
    bool ConvertTo(GT_FMT f, int colours);
    CcColorInt GetPixel(GT_FMT f, void* pixels, int x, int y, int pitch);
    void SetPixel(GT_FMT f, void* pixels, int x, int y, int pitch, CcColorInt c);

public:
    GT_FMT format;            // +0x04
    int levels;               // +0x08
    int palette_size;         // +0x0c entries
    CcColorInt* palette;      // +0x10 b, g, r, (a)
    int width, height;        // +0x14
    unsigned char merged;     // +0x1c levels in one block
    unsigned char mapped;     // +0x1d pixels not ours
    unsigned char pad_1e[2];
    unsigned checksum;        // +0x20 0: not computed
    unsigned char* level[9];  // +0x24
    int unknown_48, unknown_4c;
};

static_assert(sizeof(GtImage) == 0x50);
