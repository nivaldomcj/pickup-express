// Portable sine and cosine in double, with the same results on every IEEE
// platform (x86 SSE2, ARM, WebAssembly): plain double arithmetic in a fixed
// order, nothing from the platform's libm. The native port uses them where the
// original used the x87 fsin and fcos (docs/cc-replacement.md, "x87 vs SSE").
// Build with fused multiply-add contraction off (-ffp-contract=off), or the
// results stop being the same everywhere.
//
// The argument reduction and the polynomial kernels follow fdlibm (Sun
// Microsystems, 1993): Cody-Waite reduction by pi/2 split in three parts,
// accurate for |x| up to about 2^19 * pi/2; beyond that (which no game angle
// reaches) the result loses accuracy, as the x87's own reduction does in a
// different way. From 2^63 on, the x87's rule (the argument back unchanged). The kernels' coefficients and the split pi/2 are fdlibm's:
//
//   Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//   Developed at SunPro, a Sun Microsystems, Inc. business.
//   Permission to use, copy, modify, and distribute this software is freely
//   granted, provided that this notice is preserved.
#pragma once

namespace pux::cc::ptrig {

// |x| <= pi/4: sin(x + y), y the reduction's tail.
inline double ksin(double x, double y, bool tail) {
    const double S1 = -1.66666666666666324348e-01, S2 = 8.33333333332248946124e-03,
                 S3 = -1.98412698298579493134e-04, S4 = 2.75573137070700676789e-06,
                 S5 = -2.50507602534068634195e-08, S6 = 1.58969099521155010221e-10;
    const double z = x * x, v = z * x;
    const double r = S2 + z * (S3 + z * (S4 + z * (S5 + z * S6)));
    if (!tail) return x + v * (S1 + z * r);
    return x - ((z * (0.5 * y - v * r) - y) - v * S1);
}
// |x| <= pi/4: cos(x + y).
inline double kcos(double x, double y) {
    const double C1 = 4.16666666666666019037e-02, C2 = -1.38888888888741095749e-03,
                 C3 = 2.48015872894767294178e-05, C4 = -2.75573143513906633035e-07,
                 C5 = 2.08757232129817482790e-09, C6 = -1.13596475577881948265e-11;
    const double z = x * x;
    const double r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));
    const double hz = 0.5 * z, w = 1.0 - hz;
    return w + (((1.0 - w) - hz) + (z * r - x * y));
}

// x = n * pi/2 + (y0 + y1), |y0 + y1| <= about pi/4; returns n mod 4.
inline int reduce(double x, double& y0, double& y1) {
    const double invpio2 = 6.36619772367581382433e-01;
    const double pio2_1 = 1.57079632673412561417e+00, pio2_1t = 6.07710050650619224932e-11;
    const double pio2_2 = 6.07710050630396597660e-11, pio2_2t = 2.02226624879595063154e-21;
    const double pio2_3 = 2.02226624871116645580e-21, pio2_3t = 8.47842766036889956997e-32;
    const double fn = __builtin_floor(x * invpio2 + 0.5);  // nearest; floor is exact on every IEEE platform
    double r = x - fn * pio2_1;
    double w = fn * pio2_1t;
    y0 = r - w;
    // Two more steps when the first left too few good bits (fdlibm's test on the exponents).
    auto expo = [](double d) { return int((__builtin_bit_cast(unsigned long long, d) >> 52) & 0x7ff); };
    const int j = expo(x);
    if (j - expo(y0) > 16) {
        double t = r;
        w = fn * pio2_2;
        r = t - w;
        w = fn * pio2_2t - ((t - r) - w);
        y0 = r - w;
        if (j - expo(y0) > 49) {
            t = r;
            w = fn * pio2_3;
            r = t - w;
            w = fn * pio2_3t - ((t - r) - w);
            y0 = r - w;
        }
    }
    y1 = (r - y0) - w;
    const long long n = (long long)fn;
    return int(n & 3);
}

inline bool finite(double x) { return ((__builtin_bit_cast(unsigned long long, x) >> 52) & 0x7ff) != 0x7ff; }
inline double fabs(double x) { return __builtin_bit_cast(double, __builtin_bit_cast(unsigned long long, x) & 0x7fffffffffffffffull); }

// As the x87's fsin and fcos: an argument of 2^63 or more in size is returned
// unchanged (the instruction leaves it and sets C2), an infinity gives NaN.
constexpr double kX87Limit = 9223372036854775808.0;  // 2^63

inline double sin(double x) {
    if (!finite(x)) return x - x;  // NaN for an infinity, the NaN itself for a NaN
    if (fabs(x) >= kX87Limit) return x;
    if (fabs(x) <= 7.85398163397448278999e-01) return fabs(x) < 7.4505805969238281e-09 ? x : ksin(x, 0.0, false);
    double y0, y1;
    switch (reduce(x, y0, y1)) {
    case 0: return ksin(y0, y1, true);
    case 1: return kcos(y0, y1);
    case 2: return -ksin(y0, y1, true);
    default: return -kcos(y0, y1);
    }
}
inline double cos(double x) {
    if (!finite(x)) return x - x;
    if (fabs(x) >= kX87Limit) return x;
    if (fabs(x) <= 7.85398163397448278999e-01) return fabs(x) < 7.4505805969238281e-09 ? 1.0 : kcos(x, 0.0);
    double y0, y1;
    switch (reduce(x, y0, y1)) {
    case 0: return kcos(y0, y1);
    case 1: return -ksin(y0, y1, true);
    case 2: return -kcos(y0, y1);
    default: return ksin(y0, y1, true);
    }
}

}  // namespace pux::cc::ptrig
