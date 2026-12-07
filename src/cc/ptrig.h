// Portable sine, cosine, atan2 and asin in double, with the same results on every IEEE
// platform (x86 SSE2, ARM, WebAssembly): plain double arithmetic in a fixed
// order, nothing from the platform's libm. The native port uses them where the
// original used the x87 fsin and fcos (docs/port/cc-replacement.md, "x87 vs SSE").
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

namespace detail {
inline unsigned hi(double x) { return unsigned(__builtin_bit_cast(unsigned long long, x) >> 32); }
inline unsigned lo(double x) { return unsigned(__builtin_bit_cast(unsigned long long, x)); }
inline double with_lo(double x, unsigned l) {
    return __builtin_bit_cast(double, (__builtin_bit_cast(unsigned long long, x) & 0xffffffff00000000ull) | l);
}
}  // namespace detail

// fdlibm's atan.
inline double atan(double x) {
    const double atanhi[4] = {4.63647609000806093515e-01, 7.85398163397448278999e-01, 9.82793723247329054082e-01,
                              1.57079632679489655800e+00};
    const double atanlo[4] = {2.26987774529616870924e-17, 3.06161699786838301793e-17, 1.39033110312309984516e-17,
                              6.12323399573676603587e-17};
    const double aT[11] = {3.33333333333329318027e-01,  -1.99999999998764832476e-01, 1.42857142725034663711e-01,
                           -1.11111104054623557880e-01, 9.09088713343650656196e-02,  -7.69187620504482999495e-02,
                           6.66107313738753120669e-02,  -5.83357013379057348645e-02, 4.97687799461593236017e-02,
                           -3.65315727442169155270e-02, 1.62858201153657823623e-02};
    const unsigned hx = detail::hi(x), ix = hx & 0x7fffffff;
    int id;
    if (ix >= 0x44100000) {  // |x| >= 2^66
        if (ix > 0x7ff00000 || (ix == 0x7ff00000 && detail::lo(x) != 0)) return x + x;  // NaN
        return (hx >> 31) ? -atanhi[3] - atanlo[3] : atanhi[3] + atanlo[3];
    }
    if (ix < 0x3fdc0000) {  // |x| < 0.4375
        if (ix < 0x3e400000) return x;  // |x| < 2^-27
        id = -1;
    } else {
        x = fabs(x);
        if (ix < 0x3ff30000) {  // |x| < 1.1875
            if (ix < 0x3fe60000) id = 0, x = (2.0 * x - 1.0) / (2.0 + x);
            else id = 1, x = (x - 1.0) / (x + 1.0);
        } else {
            if (ix < 0x40038000) id = 2, x = (x - 1.5) / (1.0 + 1.5 * x);
            else id = 3, x = -1.0 / x;
        }
    }
    const double z = x * x, w = z * z;
    const double s1 = z * (aT[0] + w * (aT[2] + w * (aT[4] + w * (aT[6] + w * (aT[8] + w * aT[10])))));
    const double s2 = w * (aT[1] + w * (aT[3] + w * (aT[5] + w * (aT[7] + w * aT[9]))));
    if (id < 0) return x - x * (s1 + s2);
    const double r = atanhi[id] - ((x * (s1 + s2) - atanlo[id]) - x);
    return (hx >> 31) ? -r : r;
}

// fdlibm's atan2(y, x): the angle of (x, y), as the x87's fpatan computes it.
inline double atan2(double y, double x) {
    const double tiny = 1.0e-300, pi_o_4 = 7.8539816339744827900e-01, pi_o_2 = 1.5707963267948965580e+00,
                 pi = 3.1415926535897931160e+00, pi_lo = 1.2246467991473531772e-16;
    const unsigned hx = detail::hi(x), lx = detail::lo(x), hy = detail::hi(y), ly = detail::lo(y);
    const unsigned ix = hx & 0x7fffffff, iy = hy & 0x7fffffff;
    if ((ix | ((lx | (0u - lx)) >> 31)) > 0x7ff00000 || (iy | ((ly | (0u - ly)) >> 31)) > 0x7ff00000) return x + y;  // NaN
    if (hx == 0x3ff00000 && lx == 0) return atan(y);  // x = 1
    const int m = int(((hy >> 31) & 1) | ((hx >> 30) & 2));  // 2 * sign(x) + sign(y)
    if ((iy | ly) == 0) {  // y = 0
        switch (m) {
        case 0: case 1: return y;
        case 2: return pi + tiny;
        default: return -pi - tiny;
        }
    }
    if ((ix | lx) == 0) return (hy >> 31) ? -pi_o_2 - tiny : pi_o_2 + tiny;  // x = 0
    if (ix == 0x7ff00000) {  // x infinite
        if (iy == 0x7ff00000) {
            switch (m) {
            case 0: return pi_o_4 + tiny;
            case 1: return -pi_o_4 - tiny;
            case 2: return 3.0 * pi_o_4 + tiny;
            default: return -3.0 * pi_o_4 - tiny;
            }
        }
        switch (m) {
        case 0: return 0.0;
        case 1: return -0.0;
        case 2: return pi + tiny;
        default: return -pi - tiny;
        }
    }
    if (iy == 0x7ff00000) return (hy >> 31) ? -pi_o_2 - tiny : pi_o_2 + tiny;  // y infinite
    const int k = (int(iy) - int(ix)) >> 20;
    double z;
    if (k > 60) z = pi_o_2 + 0.5 * pi_lo;  // |y / x| > 2^60
    else if ((hx >> 31) && k < -60) z = 0.0;  // |y| / x < -2^-60
    else z = atan(fabs(y / x));
    switch (m) {
    case 0: return z;
    case 1: return -z;
    case 2: return pi - (z - pi_lo);
    default: return (z - pi_lo) - pi;
    }
}

// fdlibm's asin.
inline double asin(double x) {
    const double pio2_hi = 1.57079632679489655800e+00, pio2_lo = 6.12323399573676603587e-17,
                 pio4_hi = 7.85398163397448278999e-01;
    const double pS0 = 1.66666666666666657415e-01, pS1 = -3.25565818622400915405e-01, pS2 = 2.01212532134862925881e-01,
                 pS3 = -4.00555345006794114027e-02, pS4 = 7.91534994289814532176e-04, pS5 = 3.47933107596021167570e-05;
    const double qS1 = -2.40339491173441421878e+00, qS2 = 2.02094576023350569471e+00, qS3 = -6.88283971605453293030e-01,
                 qS4 = 7.70381505559019352791e-02;
    const unsigned hx = detail::hi(x), ix = hx & 0x7fffffff;
    auto pq = [&](double t, double& p, double& q) {
        p = t * (pS0 + t * (pS1 + t * (pS2 + t * (pS3 + t * (pS4 + t * pS5)))));
        q = 1.0 + t * (qS1 + t * (qS2 + t * (qS3 + t * qS4)));
    };
    if (ix >= 0x3ff00000) {  // |x| >= 1
        if (ix == 0x3ff00000 && detail::lo(x) == 0) return x * pio2_hi + x * pio2_lo;
        return (x - x) / (x - x);  // NaN
    }
    double p, q;
    if (ix < 0x3fe00000) {  // |x| < 0.5
        if (ix < 0x3e400000) return x;
        const double t = x * x;
        pq(t, p, q);
        return x + x * (p / q);
    }
    const double w = 1.0 - fabs(x), t = w * 0.5;
    pq(t, p, q);
    const double s = __builtin_sqrt(t);
    double r;
    if (ix >= 0x3fef3333) {  // |x| > 0.975
        r = pio2_hi - (2.0 * (s + s * (p / q)) - pio2_lo);
    } else {
        const double hs = detail::with_lo(s, 0);
        const double c = (t - hs * hs) / (s + hs);
        const double pp = 2.0 * s * (p / q) - (pio2_lo - 2.0 * c);
        const double qq = pio4_hi - 2.0 * hs;
        r = pio4_hi - (pp - qq);
    }
    return (hx >> 31) ? -r : r;
}

// asin as the game got it: MSVCRT's asin (and _CIasin) keeps the caller's
// precision control, so at the reference 24-bit precision it computes
// fpatan(x, sqrt((1 + x) * (1 - x))) with the sum, the difference, the product
// and the square root each rounded to float, and only fpatan in full; |x| = 1
// gives +-pi/2, |x| > 1 NaN. The result is fpatan's, unrounded (here double).
inline double asin_pc24(float x) {
    const float ax = __builtin_bit_cast(float, __builtin_bit_cast(unsigned, x) & 0x7fffffffu);
    if (!(ax < 1.0f)) {
        if (ax == 1.0f) return x < 0 ? -1.57079632679489661923 : 1.57079632679489661923;
        return (double(x) - double(x)) / (double(x) - double(x));  // NaN (a NaN argument stays NaN)
    }
    const float a = 1.0f + x, b = 1.0f - x;
    const float m = a * b;
    const float r = __builtin_sqrtf(m);
    return atan2(double(x), double(r));
}

// acos as the game got it (msvcrt's acos and _CIacos, 0x77c4ca60 in the XP VM's
// msvcrt.dll): fpatan(sqrt((1 + x) * (1 - x)), x), the steps before fpatan rounded
// at the caller's 24-bit precision; +1 gives 0, -1 pi, beyond NaN.
inline double acos_pc24(float x) {
    const float ax = __builtin_bit_cast(float, __builtin_bit_cast(unsigned, x) & 0x7fffffffu);
    if (!(ax < 1.0f)) {
        if (ax == 1.0f) return x < 0 ? 3.14159265358979323846 : 0.0;
        return (double(x) - double(x)) / (double(x) - double(x));
    }
    const float a = 1.0f + x, b = 1.0f - x;
    const float m = a * b;
    return atan2(double(__builtin_sqrtf(m)), double(x));
}

}  // namespace pux::cc::ptrig
