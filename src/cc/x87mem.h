// x87 steps whose float operand is read from memory, as the original's code
// reads it (Cc.dll x87 build only; docs/cc-replacement.md, "Step 4.6.4").
//
// The operand form decides NaN results. A signalling NaN read by fadd/fsub/
// fmul from memory meets the other operand still signalling, and the x87 then
// returns the other operand's quiet NaN; loaded first with fld, it is already
// quiet, and the NaN with the larger significand wins. So where the original
// computes with raw inputs (arguments, vertex and device fields), ours must
// use the same form: ld() where it loads, add/sub/mul where it reads the
// operand from memory. Values both already on the stack can be combined in C.
#pragma once

namespace pux::cc::x87 {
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
// (b - a) * t + c, each operand from memory: GtVertex::ClipFrom's and
// GtDevice::ClipLine's interpolation.
inline X lerp(const float& b, const float& a, const float& t, const float& c) { return add(mul(sub(ld(b), a), t), c); }
}  // namespace pux::cc::x87
