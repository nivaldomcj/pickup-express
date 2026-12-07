// Cc.dll's polygon paints (polypaint.h), following the original's code
// (addresses below; docs/port/cc-replacement.md, "Step 4.5.3").
#include "polypaint.h"

#include "ccmath_impl.h"
#include "runtime.h"
#include "x87mem.h"

extern "C" {
// msvcrt's float-to-integer conversion (truncates; takes ST(0)).
extern void* const cc_imp_ftol __asm__("__imp___ftol");
}

namespace {
using X = pux::cc::Real;
using pux::cc::F;

inline int ftol(X v) {
#ifdef CC_PORTABLE
    return pux::cc::x87::ftol_portable(v);
#else
    int r;
    __asm__ volatile("call *%1" : "=a"(r) : "m"(cc_imp_ftol), "t"(v) : "edx", "ecx", "st", "memory");
    return r;
#endif
}
inline void put(float& d, const float& s) { __builtin_memcpy(&d, &s, 4); }
inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
// A channel byte (truncated x 255, the low byte of _ftol's result).
inline unsigned char to_byte(float f) { return static_cast<unsigned char>(ftol(X(f) * 255.0f)); }
// A byte as a float: / 255 (times the float 1/255).
inline float from_byte(unsigned char b) { return F(X(int(b)) * __builtin_bit_cast(float, 0x3b808081u)); }
// The bytes b, g, r (a) of a CcColorFlt(A) (alpha first, as the original).
inline void flt_bytes(unsigned char* d, const CcColorFlt& c) {
    d[3] = 0;
    d[2] = to_byte(c.r);
    d[1] = to_byte(c.g);
    d[0] = to_byte(c.b);
}
inline void flta_bytes(unsigned char* d, const CcColorFltA& c) {
    d[3] = to_byte(c.a);
    d[2] = to_byte(c.r);
    d[1] = to_byte(c.g);
    d[0] = to_byte(c.b);
}
inline void bytes_rgb(CcPolyVertex& v, const unsigned char* d) {
    v.gt.r = from_byte(d[2]);
    v.gt.g = from_byte(d[1]);
    v.gt.b = from_byte(d[0]);
}
inline void bytes_rgba(CcPolyVertex& v, const unsigned char* d) {
    v.gt.a = from_byte(d[3]);
    bytes_rgb(v, d);
}
}  // namespace

// 0x1000d1e0, 0x1000d1f0, 0x10009f30
CcPolyPaint::CcPolyPaint() {}
CcPolyPaint::CcPolyPaint(const CcPolyPaint&) {}
CcPolyPaint& CcPolyPaint::operator=(const CcPolyPaint&) { return *this; }

// 0x10013f60
CcPolyPaintFlat::CcPolyPaintFlat(CcColorFlt& c) { flt_bytes(bgra, c); }
// 0x10013fb0
CcPolyPaintFlat::CcPolyPaintFlat(CcColorInt& c) { put_u(bgra, &c); }
// 0x1000d230, 0x1000d250
CcPolyPaintFlat::CcPolyPaintFlat(const CcPolyPaintFlat& o) : CcPolyPaint(o) { put_u(bgra, o.bgra); }
CcPolyPaintFlat& CcPolyPaintFlat::operator=(const CcPolyPaintFlat& o) {
    put_u(bgra, o.bgra);
    return *this;
}
// 0x10013fd0
void CcPolyPaintFlat::PaintPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    bytes_rgb(c, bgra), bytes_rgb(b, bgra), bytes_rgb(a, bgra);
}
// 0x10014040
void CcPolyPaintFlat::PaintPolyA(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    bytes_rgba(c, bgra), bytes_rgba(b, bgra), bytes_rgba(a, bgra);
}
// 0x100140d0
int CcPolyPaintFlat::GetPaintType() { return 1; }

// 0x100140e0
CcPolyPaintTri::CcPolyPaintTri(CcColorInt& a, CcColorInt& b, CcColorInt& c) {
    put_u(bgra[0], &a), put_u(bgra[1], &b), put_u(bgra[2], &c);
}
// 0x10014110
CcPolyPaintTri::CcPolyPaintTri(CcColorFlt& a, CcColorFlt& b, CcColorFlt& c) {
    flt_bytes(bgra[0], a), flt_bytes(bgra[1], b), flt_bytes(bgra[2], c);
}
// 0x100141d0
CcPolyPaintTri::CcPolyPaintTri(CcColorFltA& a, CcColorFltA& b, CcColorFltA& c) {
    flta_bytes(bgra[0], a), flta_bytes(bgra[1], b), flta_bytes(bgra[2], c);
}
// 0x1000d280, 0x10004820
CcPolyPaintTri::CcPolyPaintTri(const CcPolyPaintTri& o) : CcPolyPaint(o) {
    for (int k = 0; k < 3; ++k) put_u(bgra[k], o.bgra[k]);
}
CcPolyPaintTri& CcPolyPaintTri::operator=(const CcPolyPaintTri& o) {
    for (int k = 0; k < 3; ++k) put_u(bgra[k], o.bgra[k]);
    return *this;
}
// 0x100142c0
void CcPolyPaintTri::PaintPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    bytes_rgb(a, bgra[0]), bytes_rgb(b, bgra[1]), bytes_rgb(c, bgra[2]);
}
// 0x100143a0
void CcPolyPaintTri::PaintPolyA(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    bytes_rgba(a, bgra[0]), bytes_rgba(b, bgra[1]), bytes_rgba(c, bgra[2]);
}
// 0x100144c0
int CcPolyPaintTri::GetPaintType() { return 3; }

// 0x100144d0
CcPolyPaintTriF::CcPolyPaintTriF(CcColorInt& a, CcColorInt& b, CcColorInt& c) {
    const CcColorInt* const in[3] = {&a, &b, &c};
    for (int k = 0; k < 3; ++k) {
        const unsigned char* const d = reinterpret_cast<const unsigned char*>(in[k]);
        rgba[k][3] = from_byte(d[3]);
        rgba[k][0] = from_byte(d[2]);
        rgba[k][1] = from_byte(d[1]);
        rgba[k][2] = from_byte(d[0]);
    }
}
// 0x100145f0
CcPolyPaintTriF::CcPolyPaintTriF(CcColorFlt& a, CcColorFlt& b, CcColorFlt& c) {
    const CcColorFlt* const in[3] = {&a, &b, &c};
    for (int k = 0; k < 3; ++k) {
        const unsigned zero = 0;
        put_u(&rgba[k][3], &zero);
        put(rgba[k][0], in[k]->r), put(rgba[k][1], in[k]->g), put(rgba[k][2], in[k]->b);
    }
}
// 0x10014650
CcPolyPaintTriF::CcPolyPaintTriF(CcColorFltA& a, CcColorFltA& b, CcColorFltA& c) {
    const CcColorFltA* const in[3] = {&a, &b, &c};
    for (int k = 0; k < 3; ++k) put(rgba[k][0], in[k]->r), put(rgba[k][1], in[k]->g), put(rgba[k][2], in[k]->b), put(rgba[k][3], in[k]->a);
}
// 0x1000d360, 0x1000d3d0
CcPolyPaintTriF::CcPolyPaintTriF(const CcPolyPaintTriF& o) : CcPolyPaint(o) {
    for (int k = 0; k < 12; ++k) put_u(&rgba[0][0] + k, &o.rgba[0][0] + k);
}
CcPolyPaintTriF& CcPolyPaintTriF::operator=(const CcPolyPaintTriF& o) {
    for (int k = 0; k < 12; ++k) put_u(&rgba[0][0] + k, &o.rgba[0][0] + k);
    return *this;
}
// 0x100146c0
void CcPolyPaintTriF::PaintPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    CcPolyVertex* const v[3] = {&a, &b, &c};
    for (int k = 0; k < 3; ++k) put_u(&v[k]->gt.r, &rgba[k][0]), put_u(&v[k]->gt.g, &rgba[k][1]), put_u(&v[k]->gt.b, &rgba[k][2]);
}
// 0x10014710
void CcPolyPaintTriF::PaintPolyA(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    CcPolyVertex* const v[3] = {&a, &b, &c};
    for (int k = 0; k < 3; ++k)
        put_u(&v[k]->gt.r, &rgba[k][0]), put_u(&v[k]->gt.g, &rgba[k][1]), put_u(&v[k]->gt.b, &rgba[k][2]),
            put_u(&v[k]->gt.a, &rgba[k][3]);
}
// 0x10014780
int CcPolyPaintTriF::GetPaintType() { return 4; }
