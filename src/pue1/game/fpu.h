// The x87 conversions the game logic needs, per value type X (as src/cc's
// ccmath_impl.h): long double in the substitution build (80-bit x87 under the
// game's precision control: bit-identical), float natively (each result the
// exact value rounded once to float, which is what the x87 gives at the
// game's 24-bit precision).
#pragma once

#ifdef CC_PORTABLE
#include <cmath>
#endif

#include "cc/ccmath_impl.h"
#include "game/core.h"

namespace pux::pue1::game {

using pux::cc::F;

// PUE1's compare idioms (Visual C++ 6.0 build 8447; PT-BR's 9044 tests the parity
// flag too, so there a NaN takes the other branch; 10.4.5, docs/port/pue1.md):
// fcom/fcomp; fnstsw; `test ah, 0x40; jne/je` is "equal or unordered" (C3).
namespace fpu {
template <class T>
inline bool eq_or_unordered(T a, T b) { return !(a < b) && !(a > b); }
}  // namespace fpu

// fild qword; fmul qword [0x43c528] (1e-5); fstp dword: 10 µs ticks to seconds.
template <class X>
float ticks_to_seconds(i64 ticks);
// fild qword a; fild qword b; fdiv; the quotient kept in X.
template <class X>
X ratio(i64 a, i64 b);

#ifdef CC_PORTABLE
namespace detail {
// The double p plus a residual e (exact, or only its sign) rounded once to
// float (src/engine/scheduler.cpp, checked against the original).
inline float round_once(double p, double e) {
    const float f = static_cast<float>(p);
    if (static_cast<double>(f) == p || e == 0) return f;
    const float lo = static_cast<double>(f) < p ? f : std::nextafter(f, -INFINITY);
    const float hi = static_cast<double>(f) < p ? std::nextafter(f, INFINITY) : f;
    if (p != (static_cast<double>(lo) + static_cast<double>(hi)) * 0.5) return f;
    return e > 0 ? hi : lo;
}
}  // namespace detail

template <>
inline float ticks_to_seconds<float>(i64 ticks) {
    const double x = static_cast<double>(ticks);
    const double p = x * 1e-5;
    return detail::round_once(p, std::fma(x, 1e-5, -p));
}
template <>
inline float ratio<float>(i64 a, i64 b) {
    const double x = static_cast<double>(a), y = static_cast<double>(b);
    const double q = x / y;
    const double r = std::fma(-q, y, x);
    return detail::round_once(q, (r > 0) == (y > 0) ? (r == 0 ? 0 : 1) : -1);
}
#endif

// fldln2; fxch; fyl2x: the natural logarithm, as the sound code takes it
// (0x4099c0: volumes in hundredths of a decibel, the 2D pan's log2).
template <class X>
X ln(X v);
#ifdef CC_PORTABLE
template <>
inline float ln<float>(float v) {
    return static_cast<float>(std::log(static_cast<double>(v)));
}
#else
template <>
inline long double ln<long double>(long double v) {
    long double r;
    __asm__("fldln2\n\tfxch %%st(1)\n\tfyl2x" : "=t"(r) : "0"(v));
    return r;
}
#endif

#ifndef CC_PORTABLE
template <>
inline float ticks_to_seconds<long double>(i64 ticks) {
    return F(static_cast<long double>(ticks) * static_cast<long double>(1e-5));
}
template <>
inline long double ratio<long double>(i64 a, i64 b) {
    return static_cast<long double>(a) / static_cast<long double>(b);
}
#endif

}  // namespace pux::pue1::game
