// Cc.dll's GtImage (an image of mip levels in one GT_FMT, with a palette),
// and the two file readers, GtTga and GtPict; layouts and exported members as
// the original (docs/port/cc-replacement.md, "Step 4.6.2"; docs/engine/engine-cc.md,
// "Images", "Image files"). Definitions in gtimage.cpp (the core) and
// gtfile.cpp (the files).
#pragma once

#include "ptr32.h"

#include "gt.h"
#include "srtnode.h"  // CcColorInt

CC_LAYOUT_BEGIN

class CcChunkReadStream;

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
    bool IsValid(char* file);                    // a .gti header
    bool FormatAvailable(char* file, GT_FMT f);  // an image chunk in f
    unsigned LoadChecksum(char* file);           // saved, or computed from the ARGB8888 chunk
    bool LoadAs(char* file, GT_FMT f, bool check, bool any);
    bool SaveChecksum(char* file);

protected:
    unsigned GetCRC();
    int GetPaletteSize();
    bool IsAlpha(GT_FMT f);
    bool IsPalette(GT_FMT f);
    bool ConvertToARGB8888();
    bool ConvertTo(GT_FMT f, int colours);
    CcColorInt GetPixel(GT_FMT f, void* pixels, int x, int y, int pitch);
    void SetPixel(GT_FMT f, void* pixels, int x, int y, int pitch, CcColorInt c);
    // The file helpers: in (reading) and out (writing), nothing without a file.
    int ReadInt();
    short ReadShort();
    char ReadChar();
    void ReadBlock(void* dst, int n);
    int GetPos();
    void SetPos(int pos);
    int GetSize();
    void WriteInt(int v);
    void WriteShort(short v);
    void WriteChar(char v);
    void WriteBlock(void* src, int n);
    void CopyInt();
    void CopyShort();
    void CopyChar();
    void CopyBlock(int n);

public:
    GT_FMT format;            // +0x04
    int levels;               // +0x08
    int palette_size;         // +0x0c entries
    Ptr32<CcColorInt> palette;      // +0x10 b, g, r, (a)
    int width, height;        // +0x14
    unsigned char merged;     // +0x1c levels in one block
    unsigned char mapped;     // +0x1d pixels not ours
    unsigned char pad_1e[2];
    unsigned checksum;        // +0x20 0: not computed
    Ptr32<unsigned char> level[9];  // +0x24
    Ptr32<CcFileT> in;                 // +0x48 the file being read
    Ptr32<CcFileT> out;                // +0x4c the file being written
};

static_assert(sizeof(GtImage) == 0x50 + pux::cc::kVptrExtra);

// TGA files: colour-mapped, true-colour and grey, raw or run-length; saved as
// run-length 24- or 32-bit.
class GtTga : public GtImage {
public:
    GtTga();
    GtTga(const GtTga& b);
    ~GtTga();
    GtTga& operator=(const GtTga& b);
    bool Save(char* file) override;
    bool Load(char* file);

protected:
    void ReadPacked();
    void WritePacked();
};

// Softimage .pic files (read only): RGB and alpha channel packets, raw or
// mixed run-length.
class GtPict : public GtImage {
public:
    GtPict();
    GtPict(const GtPict& b);
    ~GtPict();
    GtPict& operator=(const GtPict& b);
    int Load(char* file);

protected:
    void ReadChannels(CcChunkReadStream& s);
    void ReadPacked(CcChunkReadStream& s, unsigned char* dst, int count, int n, int skip);
    void ReadRaw(CcChunkReadStream& s, unsigned char* dst, int count, int n, int skip);
};

static_assert(sizeof(GtTga) == 0x50 + pux::cc::kVptrExtra && sizeof(GtPict) == 0x50 + pux::cc::kVptrExtra);

CC_LAYOUT_END
