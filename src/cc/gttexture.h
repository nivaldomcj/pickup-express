// Cc.dll's textures and fonts: GtTexture (an image a device made, in the
// device's list), GtTextureReference (a texture used by a group),
// GtTextureGroup (references and search paths), GtTexturePath, and GtFont
// (bitmap glyphs from a text file, drawn through the device). Layouts and
// exported members as the original (docs/port/cc-replacement.md, "Step 4.6.3";
// docs/engine/engine-cc.md, "Textures and fonts"). Definitions in gttexture.cpp and
// gtfont.cpp.
#pragma once

#include "ptr32.h"

#include "gtimage.h"

CC_LAYOUT_BEGIN

class GtDevice;  // the renderer's device (step 4.6.4): its textures at +0x3c
class GtTextureGroup;
class GtTextureReference;

class GtTexture : public GtImage {
    friend class GtTextureReference;

public:
    GtTexture(const GtTexture& b);  // all fields (the list links too)
    GtTexture& operator=(const GtTexture& b);
    char* GetName();      // 0 for no texture
    char* GetFilename();  // 0 for no texture
    // Null: reads address 0xc (a crash); else the first reference, whatever r.
    GtTextureReference* GetNextReference(GtTextureReference* r);
    int GetOriginalWidth(int level);   // as loaded, through Scale; 0 outside the levels
    int GetOriginalHeight(int level);
    virtual void Scale(float f);   // slot 2: Resize (filtered) and the original sizes by f
    virtual void NotifyUpdate();   // slot 3: nothing here

protected:
    GtTexture(GtDevice* d);  // first in d's list
    virtual ~GtTexture();    // slot 4 (deleting): out of the list, name and file freed
    bool LoadAs(GT_FMT f);   // the file in f (checksum checked); the sizes kept
    bool Resize(int w, int h, bool filter) override;  // filtered: the scaled size kept

public:
    Ptr32<GtTexture> next;           // +0x50 the device's list (device + 0x3c)
    Ptr32<GtTexture> prev;           // +0x54
    Ptr32<GtDevice> device;          // +0x58
    Ptr32<GtTextureReference> refs;  // +0x5c
    int scaled_w, scaled_h;    // +0x60 after LoadAs, a filtered Resize, Scale
    int orig_w, orig_h;        // +0x68 after LoadAs, scaled by Scale
    Ptr32<char> name;                // +0x70 malloc'd (freed by the destructor)
    Ptr32<char> filename;            // +0x74 malloc'd
    unsigned unknown_78[3];    // +0x78 zeroed
};

// A group's use of a texture: in the group's list and in the texture's.
class GtTextureReference {
public:
    // Out of both lists; the texture deleted when it has no reference left.
    ~GtTextureReference();
    GtTextureReference& operator=(const GtTextureReference& b);
    GtTexture* GetTexture();  // 0 for no reference

protected:
    GtTextureReference(GtTextureGroup* g, GtTexture* t);  // first in both lists
    friend class GtTextureGroup;

public:
    Ptr32<GtTextureReference> next;   // +0x00 the group's list (group + 0x10)
    Ptr32<GtTextureReference> prev;   // +0x04
    Ptr32<GtTextureGroup> group;      // +0x08
    Ptr32<GtTextureReference> tnext;  // +0x0c the texture's list (texture + 0x5c)
    Ptr32<GtTextureReference> tprev;  // +0x10
    Ptr32<GtTexture> texture;         // +0x14
};

// A search path of a group (in its list, last).
class GtTexturePath {
public:
    GtTexturePath& operator=(const GtTexturePath& b);

protected:
    GtTexturePath(GtTextureGroup* g, char* path);  // appended, the path _strdup'd
    ~GtTexturePath();                              // unlinked, the path freed
    friend class GtTextureGroup;

public:
    Ptr32<GtTexturePath> next;    // +0x00
    Ptr32<GtTexturePath> prev;    // +0x04
    Ptr32<GtTextureGroup> group;  // +0x08
    Ptr32<char> path;             // +0x0c
};

class GtTextureGroup {
public:
    GtTextureGroup(GtDevice* d);
    ~GtTextureGroup();  // the references (Flush), then the paths
    GtTextureGroup& operator=(const GtTextureGroup& b);
    void AddSearchPath(char* fmt, ...);  // unless already there (_stricmp)
    void SetFlipParameters(bool h, bool v);
    void SetRotateParameters(bool a, bool b);
    void ResetParameters();
    // "<path>\<name>.gti" in each path: a device texture of that file, else
    // the first valid .gti; then a device texture with its checksum, else
    // the device's LoadTexture (vftable +0xbc). A new reference, or 0.
    GtTextureReference* LoadTexture(char* fmt, ...);
    GtTextureReference* CreateTexture(int w, int h, GT_FMT f);  // the device's (+0xc0)
    void Flush();  // deletes every reference
    // Null: reads address 0 (a crash); else the first reference, whatever r.
    GtTextureReference* GetNextReference(GtTextureReference* r);

    unsigned unknown_0, unknown_4;  // +0x00 zeroed
    Ptr32<GtDevice> device;               // +0x08
    bool flip_h, flip_v;            // +0x0c passed to the device's LoadTexture
    bool rotate_a, rotate_b;        // +0x0e
    Ptr32<GtTextureReference> refs;       // +0x10
    Ptr32<GtTexturePath> paths;           // +0x14

private:
    GtTextureReference* make_reference(GtTexture* t);  // operator new(0x18), 0 if it fails
};

static_assert(sizeof(GtTexture) == 0x84 + pux::cc::kVptrExtra && sizeof(GtTextureReference) == 0x18);
static_assert(sizeof(GtTexturePath) == 0x10 && sizeof(GtTextureGroup) == 0x18);

enum GTFONTALIGN { GTFONTALIGN_START, GTFONTALIGN_CENTRE, GTFONTALIGN_END };

// A bitmap font: up to 256 glyphs (GtFontChar: x, y, w, h in its texture,
// the reference) read from a text file, drawn with the device's blits.
// The measures (GetStringWidth, GetStringHeight, GetLineWidth,
// GetLineHeight) return their ST(0) unrounded, so they are defined in
// gtfont.cpp as functions returning long double under the mangled names.
class GtFont {
    friend struct CcNative;  // native/syms.cpp: the export names of protected members
public:
    GtFont(GtDevice* d, char* path);  // a texture group with path (as a format) as its search path
    ~GtFont();
    GtFont& operator=(const GtFont& b);  // all 0x420 bytes
    void Align(GTFONTALIGN h, GTFONTALIGN v);
    void Scale(float s);
    void EnableSubpixel();  // no flooring of the positions
    int Load(char* file);   // the glyphs out, the group flushed, then Read
    void Unload();
    void SetColor(CcColorInt c);
    // Prints at x, y: codes 1-7 set the colour, 10 starts a line; the
    // settings (scale, alignment, subpixel, colour) are reset afterwards.
    void Printf(float x, float y, char* fmt, ...);
    void Print(float x, float y, char* s);
    void PrintDepthf(float x, float y, float a, float b, char* fmt, ...);  // device +0x54(a, b), Print, +0x58
    void PrintDepth(float x, float y, float a, float b, char* s);
    int GetStringRows(char* fmt, ...);

protected:
    float PutChar(float x, float y, int c);  // the advance from x
    char* ReadLine(char* p, char* end, char* line);
    bool Read(char* file);

public:
    Ptr32<GtDevice> device;          // +0x000
    Ptr32<GtTextureGroup> group;     // +0x004
    bool subpixel;             // +0x008
    unsigned char pad_9[3];
    float scale;               // +0x00c
    GTFONTALIGN halign;        // +0x010
    GTFONTALIGN valign;        // +0x014
    CcColorInt colour;         // +0x018 0xffffffff: plain blits
    int hspace;                // +0x01c added to every advance
    Ptr32<GtFontChar> chars[256];    // +0x020
};

static_assert(sizeof(GtFont) == 0x420);

CC_LAYOUT_END
