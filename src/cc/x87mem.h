// x87 steps whose float operand is read from memory, as the original's code
// reads it (Cc.dll x87 build only; docs/port/cc-replacement.md, "Step 4.6.4").
//
// The operand form decides NaN results. A signalling NaN read by fadd/fsub/
// fmul from memory meets the other operand still signalling, and the x87 then
// returns the other operand's quiet NaN; loaded first with fld, it is already
// quiet, and the NaN with the larger significand wins. So where the original
// computes with raw inputs (arguments, vertex and device fields), ours must
// use the same form: ld() where it loads, add/sub/mul where it reads the
// operand from memory. Values both already on the stack can be combined in C.
#pragma once

#include "ptrig.h"

namespace pux::cc::x87 {

// What the x87 does to a float it loads (fld): a signalling NaN comes back
// quiet. The portable code applies it where the original copies a float
// through the FPU.
inline float quiet(float v) {
    unsigned b = __builtin_bit_cast(unsigned, v);
    if ((b & 0x7f800000u) == 0x7f800000u && (b & 0x007fffffu)) b |= 0x00400000u;
    return __builtin_bit_cast(float, b);
}
// msvcrt's _ftol: truncation towards zero to 64 bits (fistp with the chop
// mode), the low 32 bits returned; NaN or beyond the 64-bit range gives the
// integer indefinite, whose low half is 0.
inline int ftol_portable(double v) {
    if (!(v > -9223372036854775808.0 && v < 9223372036854775808.0)) return 0;
    return int(unsigned((unsigned long long)(long long)v));
}
// fptan (the 1 popped): 64 bits whatever the precision control, kept in
// double here.
inline double tan_portable(double v) { return ptrig::sin(v) / ptrig::cos(v); }
#ifdef CC_PORTABLE
// The native port: plain float steps (the operand form only matters for the
// x87's signalling NaNs).
using X = float;
inline X ld(const float& m) { return m; }
inline X add(X s, const float& m) { return s + m; }
inline X sub(X s, const float& m) { return s - m; }
inline X mul(X s, const float& m) { return s * m; }
#else
using X = long double;

inline X ld(const float& m) {
    X r;
    __asm__("flds %1" : "=t"(r) : "m"(m));
    return r;
}
inline X add(X s, const float& m) {
    __asm__("fadds %1" : "+t"(s) : "m"(m));
    return s;
}
inline X sub(X s, const float& m) {
    __asm__("fsubs %1" : "+t"(s) : "m"(m));
    return s;
}
inline X mul(X s, const float& m) {
    __asm__("fmuls %1" : "+t"(s) : "m"(m));
    return s;
}
#endif
// (b - a) * t + c, each operand from memory: GtVertex::ClipFrom's and
// GtDevice::ClipLine's interpolation.
inline X lerp(const float& b, const float& a, const float& t, const float& c) { return add(mul(sub(ld(b), a), t), c); }
}  // namespace pux::cc::x87
