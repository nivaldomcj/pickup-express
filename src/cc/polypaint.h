// Cc.dll's polygon paints: the baked colours of a polygon's corners (.ccf
// chunk 0xF090), which CcObjPolygon::Render copies into the device vertices
// through PaintPoly (rgb) or PaintPolyA (rgba). Layouts and exported members
// as the original (docs/port/cc-replacement.md, "Step 4.5.3"; docs/engine/engine-scene.md,
// "Lights"). Definitions in polypaint.cpp.
#pragma once

#include "ptr32.h"

#include "clip.h"
#include "srtnode.h"  // CcColorInt

CC_LAYOUT_BEGIN

class CcColorFlt {  // r, g, b in [0, 1]
public:
    float r, g, b;
};
class CcColorFltA {
public:
    float r, g, b, a;
};

class CcPolyPaint {
public:
    CcPolyPaint();
    CcPolyPaint(const CcPolyPaint& b);
    CcPolyPaint& operator=(const CcPolyPaint& b);
    virtual void PaintPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) = 0;   // slot 0
    virtual void PaintPolyA(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) = 0;  // slot 1
    virtual int GetPaintType() = 0;                                                  // slot 2
};

// One colour for the whole polygon (8): bytes b, g, r, a (a CcColorInt).
class CcPolyPaintFlat : public CcPolyPaint {
public:
    CcPolyPaintFlat(CcColorFlt& c);  // truncated x 255, alpha 0
    CcPolyPaintFlat(CcColorInt& c);
    CcPolyPaintFlat(const CcPolyPaintFlat& b);
    CcPolyPaintFlat& operator=(const CcPolyPaintFlat& b);
    void PaintPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;
    void PaintPolyA(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;
    int GetPaintType() override;  // 1

    unsigned char bgra[4];  // +0x04
};

// One colour per corner, as bytes (0x10).
class CcPolyPaintTri : public CcPolyPaint {
public:
    CcPolyPaintTri(CcColorInt& a, CcColorInt& b, CcColorInt& c);
    CcPolyPaintTri(CcColorFlt& a, CcColorFlt& b, CcColorFlt& c);     // alpha 0
    CcPolyPaintTri(CcColorFltA& a, CcColorFltA& b, CcColorFltA& c);
    CcPolyPaintTri(const CcPolyPaintTri& b);
    CcPolyPaintTri& operator=(const CcPolyPaintTri& b);
    void PaintPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;
    void PaintPolyA(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;
    int GetPaintType() override;  // 3

    unsigned char bgra[3][4];  // +0x04
};

// One colour per corner, as floats (0x34).
class CcPolyPaintTriF : public CcPolyPaint {
public:
    CcPolyPaintTriF(CcColorInt& a, CcColorInt& b, CcColorInt& c);   // bytes / 255
    CcPolyPaintTriF(CcColorFlt& a, CcColorFlt& b, CcColorFlt& c);   // alpha 0
    CcPolyPaintTriF(CcColorFltA& a, CcColorFltA& b, CcColorFltA& c);
    CcPolyPaintTriF(const CcPolyPaintTriF& b);
    CcPolyPaintTriF& operator=(const CcPolyPaintTriF& b);
    void PaintPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;
    void PaintPolyA(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;
    int GetPaintType() override;  // 4

    float rgba[3][4];  // +0x04
};

static_assert(sizeof(CcPolyPaintFlat) == 8 + pux::cc::kVptrExtra);
static_assert(sizeof(CcPolyPaintTri) == 0x10 + pux::cc::kVptrExtra);
static_assert(sizeof(CcPolyPaintTriF) == 0x34 + pux::cc::kVptrExtra);

CC_LAYOUT_END
