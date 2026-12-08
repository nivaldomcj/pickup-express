// Cc.dll's maths, following the original MSVC 6 x87 code operation by
// operation (docs/port/cc-replacement.md, "Maths classes"; addresses below are the
// original Cc.dll's).
//
// X is the type of the values the original keeps on the x87 stack:
//   long double (80-bit x87, -mlong-double-80): our Cc.dll. The FPU's precision
//     control rounds every operation as it does for the original, so the
//     results are bit-identical whatever precision the game runs at.
//   double, float (SSE): what a portable port gets; the harness
//     (src/cc/test/ccdiff.cpp) measures how far they drift from the original.
// A value the original stores to a float variable (fstp dword) is rounded with
// F(); everything else stays in X. All arithmetic must happen in X: write
// X(a) * b, never a * b on two floats. Sums are written with the original's
// grouping; IEEE addition and multiplication are commutative but not associative.
//
// fsin, fcos and fpatan return 64-bit results whatever the precision control;
// the double and float variants round them to X.
#pragma once

#include "ccmath.h"
#include "release.h"
#include "ptrig.h"

namespace pux::cc {

// On x87, LLVM drops a float rounding while the value stays in a register
// (it relies on the precision control), so a temporary the original stores
// with fstp dword would keep its extra bits and exponent range. The volatile
// store forces the round trip through memory, as in the original.
inline float F(long double v) {
    volatile float f = (float)v;
    return f;
}
inline float F(double v) { return (float)v; }
inline float F(float v) { return v; }
// A float store PUE1's Cc.dll makes where PT-BR's keeps the value at 80 bits
// (src/cc/release.h): rounded in PUE1 only.
template <class T> inline T F1(T v) { return pue1() ? T(F(v)) : v; }
// x == c as each release compares it after `fcom c`: PT-BR's test ah,0x44 / jnp is an
// ordered equality, PUE1's test ah,0x40 / jne takes a NaN as equal too.
template <class A, class B> inline bool same(A x, B c) { return pue1() ? p1::eq(x, c) : x == c; }

// The value type of the code that is not templated (the display side: render
// path and Gt*), and of the templates' instances in our sources: the x87's
// 80 bits in the drop-in Cc.dll, float in the native port (CC_PORTABLE;
// docs/port/cc-replacement.md, "Decision"). CC_PORTABLE builds have no x87 code.
#ifdef CC_PORTABLE
using Real = float;
#else
using Real = long double;
#endif

template <class X>
struct Fpu;

#ifndef CC_PORTABLE
template <>
struct Fpu<long double> {
    using X = long double;
    static X sqrt(X v) { __asm__("fsqrt" : "+t"(v)); return v; }
    // fchs: LLVM may fold a negation into a subtraction, which changes the
    // sign of a NaN result; the original negates with fchs.
    static X neg(X v) { __asm__("fchs" : "+t"(v)); return v; }
    // An opaque copy: keeps LLVM from rewriting a - (b / c) * d as
    // a + ((-b) / c) * d, which flips the sign of a NaN result.
    static X keep(X v) { __asm__("" : "+t"(v)); return v; }
    static X sin(X v) { __asm__("fsin" : "+t"(v)); return v; }
    static X cos(X v) { __asm__("fcos" : "+t"(v)); return v; }
    // A sine or cosine as the code keeps it (Trig) and a value times it: fsin and
    // fcos return 64 bits whatever the precision control, and the multiplication
    // rounds the product once.
    using Trig = X;
    static Trig sin_t(X v) { return sin(v); }
    static Trig cos_t(X v) { return cos(v); }
    static X trig_mul(X a, Trig t) { return a * t; }
    // fpatan: atan2(y, x)
    static X atan2(X y, X x) {
        X r;
        __asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)");
        return r;
    }
};
#endif

template <>
struct Fpu<double> {
    static double sqrt(double v) { return __builtin_sqrt(v); }
    static double neg(double v) { return -v; }
    static double keep(double v) { return v; }
#ifdef CC_PORTABLE
    static double sin(double v) { return ptrig::sin(v); }
    static double cos(double v) { return ptrig::cos(v); }
    static double atan2(double y, double x) { return ptrig::atan2(y, x); }
#else  // the x87's, rounded to double (the test's double variant)
    static double sin(double v) { return (double)Fpu<long double>::sin(v); }
    static double cos(double v) { return (double)Fpu<long double>::cos(v); }
    static double atan2(double y, double x) { return (double)Fpu<long double>::atan2(y, x); }
#endif
    using Trig = double;
    static Trig sin_t(double v) { return sin(v); }
    static Trig cos_t(double v) { return cos(v); }
    static double trig_mul(double a, Trig t) { return a * t; }
};

template <>
struct Fpu<float> {
    static float sqrt(float v) { return __builtin_sqrtf(v); }
    static float neg(float v) { return -v; }
    static float keep(float v) { return v; }
    static float sin(float v) { return (float)ptrig::sin(v); }  // portable (ptrig.h), rounded once
    static float cos(float v) { return (float)ptrig::cos(v); }
    static float atan2(float y, float x) { return (float)ptrig::atan2(y, x); }  // portable (ptrig.h), rounded once
    // The sine and cosine kept in double, and each product with one computed in
    // double and rounded to float once, as the x87 rounds fsin's 64-bit result
    // times a value once at 24-bit precision (docs/port/cc-replacement.md, "x87 vs SSE").
    // The sine and cosine are the portable ones (ptrig.h), as in the native port.
    using Trig = double;
    static Trig sin_t(float v) { return ptrig::sin(v); }
    static Trig cos_t(float v) { return ptrig::cos(v); }
    static float trig_mul(float a, Trig t) { return (float)((double)a * t); }
};

// 0x10001990, 0x100019b0, 0x100053f0 (shared with other classes): dword copies.
template <class T>
inline T& copy_dwords(T& dst, const T& src) {
    auto* d = reinterpret_cast<volatile unsigned*>(&dst);
    auto* s = reinterpret_cast<const unsigned*>(&src);
    for (unsigned i = 0; i < sizeof(T) / 4; ++i) d[i] = s[i];
    return dst;
}

template <class X>
struct Math {
    using Fp = Fpu<X>;

    // ---- Cc3Matrix ------------------------------------------------------

    // 0x100262c0 operator*(Cc3Matrix&): r[3i+j] = (b[3i]a[j] + b[3i+2]a[j+6]) + a[j+3]b[3i+1]
    static Cc3Matrix mat3_mul(const Cc3Matrix& a, const Cc3Matrix& b) {
        Cc3Matrix r;
        for (int j = 0; j < 3; ++j)
            for (int i = 0; i < 3; ++i)
                r.m[3 * i + j] =
                    F((X(b.m[3 * i]) * a.m[j] + X(b.m[3 * i + 2]) * a.m[j + 6]) + X(a.m[j + 3]) * b.m[3 * i + 1]);
        return r;
    }

    // 0x100266f0
    static void mat3_multiply_row(Cc3Matrix& a, int i, float f) {
        for (int k = 0; k < 9; k += 3) a.m[i + k] = F(X(f) * a.m[i + k]);
    }

    // 0x10026720
    static void mat3_add_row(Cc3Matrix& a, int src, float f, int dst) {
        for (int k = 0; k < 9; k += 3) a.m[dst + k] = F(X(f) * a.m[src + k] + a.m[dst + k]);
    }

    // 0x10026370 operator!: Gauss-Jordan on a copy, column by column, with
    // the first two columns' identity updates constant-folded the way MSVC
    // did (0 * r instead of the stored zero, no "+ 0"). Stops (returning the
    // partial result) when a pivot is exactly zero.
    static Cc3Matrix mat3_inverse(const Cc3Matrix& self) {
        Cc3Matrix a = self;
        Cc3Matrix I;
        float* A = a.m;
        float* N = I.m;
        for (int k = 0; k < 9; ++k) N[k] = 0;
        N[0] = N[4] = N[8] = 1.0f;
        // PUE1 0x100268a0: a NaN pivot reads as zero (p1::eq), and N[3], N[6] get
        // the constant 0 (PT-BR's r * 0 is a NaN for an infinite r)
        if (pue1() ? p1::eq(A[0], 0.0f) : A[0] == 0) return I;
        {
            const X r = X(1.0f) / A[0];
            A[0] = F(X(A[0]) * r);
            A[3] = F(X(A[3]) * r);
            A[6] = F(X(A[6]) * r);
            N[0] = F(r);
            const X z = pue1() ? X(0.0f) : r * X(0.0f);
            N[3] = F(z);
            N[6] = F(z);
        }
        {
            const X f = Fp::neg(A[1]);
            A[1] = F(X(A[0]) * f + A[1]);
            A[4] = F(X(A[3]) * f + A[4]);
            A[7] = F(X(A[6]) * f + A[7]);
            N[1] = F(X(N[0]) * f);
            N[4] = F(X(N[3]) * f + X(1.0f));
            N[7] = F(X(N[6]) * f);
        }
        {
            const X f = Fp::neg(A[2]);
            A[2] = F(X(A[0]) * f + A[2]);
            A[5] = F(X(A[3]) * f + A[5]);
            A[8] = F(X(A[6]) * f + A[8]);
            N[2] = F(X(N[0]) * f);
            N[5] = F(X(N[3]) * f);
            N[8] = F(X(N[6]) * f + X(1.0f));
        }
        if (pue1() ? p1::eq(A[4], 0.0f) : A[4] == 0) return I;
        {
            const X r = X(1.0f) / A[4];
            A[1] = F(X(A[1]) * r);
            A[4] = F(X(A[4]) * r);
            A[7] = F(X(A[7]) * r);
            N[1] = F(X(N[1]) * r);
            N[4] = F(X(N[4]) * r);
            N[7] = F(X(N[7]) * r);
        }
        {
            const X f = Fp::neg(A[5]);
            A[2] = F(X(A[1]) * f + A[2]);
            A[5] = F(X(A[4]) * f + A[5]);
            A[8] = F(X(A[7]) * f + A[8]);
            N[2] = F(X(N[1]) * f + N[2]);
            N[5] = F(X(N[4]) * f + N[5]);
            N[8] = F(X(N[7]) * f + N[8]);
        }
        if (pue1() ? p1::eq(A[8], 0.0f) : A[8] == 0) return I;
        const float r = F(X(1.0f) / A[8]);
        A[2] = F(X(A[2]) * r);
        A[5] = F(X(A[5]) * r);
        A[8] = F(X(A[8]) * r);
        mat3_multiply_row(I, 2, r);
        float g = F(Fp::neg(A[7]));
        mat3_add_row(a, 2, g, 1);
        mat3_add_row(I, 2, g, 1);
        g = F(Fp::neg(A[6]));
        mat3_add_row(a, 2, g, 0);
        mat3_add_row(I, 2, g, 0);
        g = F(Fp::neg(A[3]));
        mat3_add_row(a, 1, g, 0);
        mat3_add_row(I, 1, g, 0);
        return I;
    }

    // 0x10026810 operator*(CcCoord3d&)
    static CcCoord3d mat3_mul_vec(const Cc3Matrix& a, const CcCoord3d& v) {
        const float* m = a.m;
        CcCoord3d r;
        r.x = F((X(m[1]) * v.y + X(m[2]) * v.z) + X(v.x) * m[0]);
        r.y = F((X(m[4]) * v.y + X(m[3]) * v.x) + X(m[5]) * v.z);
        r.z = F((X(m[7]) * v.y + X(m[6]) * v.x) + X(m[8]) * v.z);
        return r;
    }

    // 0x10026890 Cc3Matrix::OrthoNormalize, 0x10027970 CcMatrixRot::OrthoNormalize
    // (the same code; CcMatrixRot's also resets scale): normalise row 2,
    // make row 0 orthogonal to it and normalise it, row 1 = row 2 x row 0.
    static void ortho_normalize(float* m) {
        X n = (X(m[6]) * m[6] + X(m[7]) * m[7]) + X(m[8]) * m[8];
        if (!same(n, X(1.0f))) {  // PUE1 0x10026dd0, 0x10027f00: a NaN is left alone
            const X inv = X(1.0f) / Fp::sqrt(n);
            m[6] = F(inv * m[6]);
            m[7] = F(inv * m[7]);
            m[8] = F(inv * m[8]);
        }
        const X d = (X(m[2]) * m[8] + X(m[0]) * m[6]) + X(m[1]) * m[7];
        const float t0 = F(X(m[0]) - d * m[6]);
        m[0] = t0;
        const float t1 = F(X(m[1]) - d * m[7]);
        m[1] = t1;
        const X u2 = X(m[2]) - d * m[8];  // stored rounded, kept unrounded
        m[2] = F(u2);
        n = (u2 * u2 + X(t1) * t1) + X(t0) * t0;
        if (!same(n, X(1.0f))) {
            const X inv = X(1.0f) / Fp::sqrt(n);
            m[0] = F(X(t0) * inv);
            m[1] = F(X(t1) * inv);
            m[2] = F(u2 * inv);
        }
    }
    static void ortho_cross(float* m) {
        m[3] = F(X(m[2]) * m[7] - X(m[8]) * m[1]);
        m[4] = F(X(m[8]) * m[0] - X(m[2]) * m[6]);
        m[5] = F(X(m[1]) * m[6] - X(m[7]) * m[0]);
    }
    static void mat3_ortho_normalize(Cc3Matrix& a) {
        ortho_normalize(a.m);
        ortho_cross(a.m);
    }

    // ---- CcCoord3d ------------------------------------------------------

    // 0x100269a0 ChangeBase(CcSRT* from, CcSRT* to): to^-1 * (from * v)
    static CcCoord3d coord_change_base_srt(const CcCoord3d& v, const CcSRT& f, const CcSRT& g) {
        const X wx = ((X(f.m[6]) * v.z + X(f.m[3]) * v.y) + X(f.m[0]) * v.x) + f.t.x;
        const X wy = F1(((X(f.m[7]) * v.z + X(f.m[1]) * v.x) + X(f.m[4]) * v.y) + f.t.y);  // PUE1 0x10026ee0 stores it
        const float wz = F(((X(f.m[8]) * v.z + X(f.m[2]) * v.x) + X(f.m[5]) * v.y) + f.t.z);
        const X px = pue1() ? wx - g.t.x : X(F(wx - g.t.x));  // PUE1 keeps it
        const X py = wy - g.t.y;
        const X pz = X(wz) - g.t.z;
        CcCoord3d r;
        r.x = F(((pz * g.m[2] + py * g.m[1]) + px * g.m[0]) * g.inv_scale2);
        r.y = F(((pz * g.m[5] + py * g.m[4]) + px * g.m[3]) * g.inv_scale2);
        r.z = F(((pz * g.m[8] + py * g.m[7]) + px * g.m[6]) * g.inv_scale2);
        return r;
    }

    // 0x10026b40 ChangeBase(CcMatrixRot* from, CcMatrixRot* to)
    static CcCoord3d coord_change_base_rot(const CcCoord3d& v, const CcMatrixRot& f, const CcMatrixRot& g) {
        const X a = (X(f.m[6]) * v.z + X(f.m[3]) * v.y) + X(f.m[0]) * v.x;
        const X b = F1((X(f.m[7]) * v.z + X(f.m[1]) * v.x) + X(f.m[4]) * v.y);  // PUE1 0x10027080 stores it first
        const float cf = F((X(f.m[8]) * v.z + X(f.m[2]) * v.x) + X(f.m[5]) * v.y);
        const float af = F(a);
        const float bf = F(b);
        CcCoord3d r;
        r.x = F(((X(cf) * g.m[2] + b * g.m[1]) + a * g.m[0]) * g.inv_scale2);
        r.y = F(((X(af) * g.m[3] + X(cf) * g.m[5]) + b * g.m[4]) * g.inv_scale2);
        r.z = F(((X(bf) * g.m[7] + X(af) * g.m[6]) + X(cf) * g.m[8]) * g.inv_scale2);
        return r;
    }

    // One row (or point) p rotated about the unit axis a by (c, s), as
    // 0x10026c20 and 0x10027180 do it: p' = (p - q)c - (p x a)s + q with
    // q = a (a . p), and a . p and each q component rounded to float.
    static void rotate_about(float* p, float ax, float ay, float az, typename Fp::Trig c, typename Fp::Trig s) {
        const X p0 = p[0], p1 = p[1], p2 = p[2];
        const float d = F((X(az) * p2 + p1 * ay) + p0 * ax);
        float q = F(X(ax) * d);
        p[0] = F((Fp::trig_mul(p0 - q, c) - Fp::trig_mul(p2 * ay - p1 * az, s)) + q);
        q = F(X(ay) * d);
        p[1] = F((Fp::trig_mul(p1 - q, c) - Fp::trig_mul(p0 * az - p2 * ax, s)) + q);
        q = F(X(az) * d);
        p[2] = F((Fp::trig_mul(p2 - q, c) - Fp::trig_mul(p1 * ax - p0 * ay, s)) + q);
    }

    // Normalises the axis the way both RotateByVector do; false for a zero axis.
    static bool unit_axis(CcCoord3d& a) {
        const X n = (X(a.z) * a.z + X(a.y) * a.y) + X(a.x) * a.x;
        const float nf = F(n);
        if (same(n, 0)) return false;  // PUE1 0x10027160, 0x100276f0: a NaN axis too
        if (!same(nf, 1.0f)) {
            const X inv = X(1.0) / Fp::sqrt(nf);
            a.x = F(X(a.x) * inv);
            a.y = F(X(a.y) * inv);
            a.z = F(X(a.z) * inv);
        }
        return true;
    }

    // 0x10026c20
    static void coord_rotate_by_vector(CcCoord3d& p, CcCoord3d a, float angle) {
        if (!unit_axis(a)) return;
        const typename Fp::Trig c = Fp::cos_t(angle), s = Fp::sin_t(angle);
        rotate_about(&p.x, a.x, a.y, a.z, c, s);
    }

    // ---- CcMatrixRot ----------------------------------------------------

    // 0x10026d50 (also the start of FromAxisRot)
    static void rot_reset(CcMatrixRot& m) {
        for (int k = 0; k < 9; ++k) m.m[k] = (k % 4 == 0) ? 1.0f : 0.0f;
        m.scale = 1.0f;
        m.inv_scale2 = 1.0f;
    }

    // 0x10026d80: each row normalised unless its squared length is exactly 1.
    static void rot_fast_normalize(CcMatrixRot& m) {
        for (int r = 0; r < 9; r += 3) {
            float* p = m.m + r;
            const X n = (X(p[0]) * p[0] + X(p[1]) * p[1]) + X(p[2]) * p[2];
            if (!same(n, X(1.0f))) {  // PUE1 0x100272c0
                const X inv = X(1.0f) / Fp::sqrt(n);
                p[0] = F(inv * p[0]);
                p[1] = F(inv * p[1]);
                p[2] = F(inv * p[2]);
            }
        }
        m.scale = 1.0f;
        m.inv_scale2 = 1.0f;
    }

    // 0x10026e80 (inlined in FromAxisRot(r, s) and Invert): the new scale
    // is kept unrounded for 1/scale^2.
    static void rot_scale_by(CcMatrixRot& m, float f) {
        for (int k = 0; k < 9; ++k) m.m[k] = F(X(f) * m.m[k]);
        const X p = X(f) * m.scale;
        m.scale = F(p);
        m.inv_scale2 = F(X(1.0f) / (p * p));
    }

    // 0x10026f00
    static void rot_scale_to(CcMatrixRot& m, float f) {
        const X k = X(f) / m.scale;
        for (int i = 0; i < 9; ++i) m.m[i] = F(k * m.m[i]);
        const X p = k * m.scale;
        m.scale = F(p);
        m.inv_scale2 = F(X(1.0f) / (p * p));
    }

    // 0x10026f70, 0x10026ff0, 0x10027060: in each row, elements u and w
    // become u c + w s and w c - u s.
    static void rot_axis(CcMatrixRot& m, float a, int u, int w) {
        const typename Fp::Trig c = Fp::cos_t(a), s = Fp::sin_t(a);
        for (int r = 0; r < 9; r += 3) {
            const X pu = m.m[r + u], pw = m.m[r + w];
            const X nw = Fp::trig_mul(pw, c) - Fp::trig_mul(pu, s);
            const X nu = Fp::trig_mul(pu, c) + Fp::trig_mul(pw, s);
            m.m[r + u] = F(nu);
            m.m[r + w] = F(nw);
        }
    }
    static void rot_x(CcMatrixRot& m, float a) { rot_axis(m, a, 1, 2); }
    static void rot_y(CcMatrixRot& m, float a) { rot_axis(m, a, 0, 2); }
    static void rot_z(CcMatrixRot& m, float a) { rot_axis(m, a, 0, 1); }

    // 0x100270d0: zero angles are skipped.
    static void rot_by_axis_rot(CcMatrixRot& m, const CcAxisRot& r) {
        // PUE1 0x10027610: a NaN angle is skipped too
        if (r.order != 0) {
            if (!same(r.y, 0)) rot_y(m, r.y);
            if (!same(r.x, 0)) rot_x(m, r.x);
            if (!same(r.z, 0)) rot_z(m, r.z);
        } else {
            if (!same(r.z, 0)) rot_z(m, r.z);
            if (!same(r.x, 0)) rot_x(m, r.x);
            if (!same(r.y, 0)) rot_y(m, r.y);
        }
    }

    // 0x10027180
    static void rot_by_vector(CcMatrixRot& m, CcCoord3d a, float angle) {
        if (!unit_axis(a)) return;
        const typename Fp::Trig c = Fp::cos_t(angle), s = Fp::sin_t(angle);
        for (int r = 0; r < 9; r += 3) rotate_about(m.m + r, a.x, a.y, a.z, c, s);
    }

    // 0x10027400: each row (a row vector) times b; the sums group the three
    // products differently per element (k_j = row[j] * b[3j + column]).
    static void rot_by_matrix(CcMatrixRot& a, const CcMatrixRot& b) {
        const float* B = b.m;
        float* A = a.m;
        auto k = [&](int row, int j, int col) { return X(A[row + j]) * B[3 * j + col]; };
        X n1 = (k(0, 1, 1) + k(0, 2, 1)) + k(0, 0, 1);
        X n2 = (k(0, 1, 2) + k(0, 2, 2)) + k(0, 0, 2);
        X n0 = (k(0, 0, 0) + k(0, 2, 0)) + k(0, 1, 0);
        A[0] = F(n0), A[1] = F(n1), A[2] = F(n2);
        n1 = (k(3, 2, 1) + k(3, 0, 1)) + k(3, 1, 1);
        n2 = (k(3, 2, 2) + k(3, 1, 2)) + k(3, 0, 2);
        n0 = (k(3, 2, 0) + k(3, 1, 0)) + k(3, 0, 0);
        A[3] = F(n0), A[4] = F(n1), A[5] = F(n2);
        n1 = (k(6, 1, 1) + k(6, 0, 1)) + k(6, 2, 1);
        n2 = (k(6, 2, 2) + k(6, 1, 2)) + k(6, 0, 2);
        n0 = (k(6, 0, 0) + k(6, 2, 0)) + k(6, 1, 0);
        A[6] = F(n0), A[7] = F(n1), A[8] = F(n2);
        a.scale = F(X(b.scale) * a.scale);
        a.inv_scale2 = F(X(b.inv_scale2) * a.inv_scale2);
    }

    // 0x10027500: each row times b's transpose, divided by b's scale^2.
    static void rot_convert_to_base(CcMatrixRot& a, const CcMatrixRot& b) {
        const float* B = b.m;
        for (int r = 0; r < 9; r += 3) {
            const X r0 = a.m[r], r1 = a.m[r + 1], r2 = a.m[r + 2];
            a.m[r] = F(((r0 * B[0] + r2 * B[2]) + r1 * B[1]) * b.inv_scale2);
            a.m[r + 1] = F(((r0 * B[3] + r2 * B[5]) + r1 * B[4]) * b.inv_scale2);
            a.m[r + 2] = F(((r0 * B[6] + r2 * B[8]) + r1 * B[7]) * b.inv_scale2);
        }
        a.scale = F((X(b.inv_scale2) * b.scale) * a.scale);
        a.inv_scale2 = F(X(b.scale) * a.inv_scale2);
    }

    // 0x100276f0, 0x100277d0. Unscaled: the products as the original
    // ordered them (fadd st, st doubles).
    static void rot_from_quat(CcMatrixRot& m, const CcQuaternion& quat) {
        const float* q = quat.q;
        m.scale = 1.0f;
        m.inv_scale2 = 1.0f;
        auto two = [](X v) { return v + v; };
        m.m[0] = F(X(1.0f) - two(X(q[2]) * q[2] + X(q[3]) * q[3]));
        m.m[1] = F(two(X(q[1]) * q[2] + X(q[0]) * q[3]));
        m.m[2] = F(two(X(q[1]) * q[3] - X(q[0]) * q[2]));
        m.m[3] = F(two(X(q[1]) * q[2] - X(q[0]) * q[3]));
        m.m[4] = F(X(1.0f) - two(X(q[1]) * q[1] + X(q[3]) * q[3]));
        m.m[5] = F(two(X(q[1]) * q[0] + X(q[3]) * q[2]));
        m.m[6] = F(two(X(q[1]) * q[3] + X(q[0]) * q[2]));
        m.m[7] = F(two(X(q[3]) * q[2] - X(q[1]) * q[0]));
        m.m[8] = F(X(1.0f) - two(X(q[1]) * q[1] + X(q[2]) * q[2]));
    }
    static void rot_from_quat_scaled(CcMatrixRot& m, const CcQuaternion& quat, float s) {
        const float* q = quat.q;
        m.inv_scale2 = F(X(1.0f) / (X(s) * s));
        m.scale = s;
        auto two = [](X v) { return v + v; };
        m.m[0] = F((X(1.0f) - two(X(q[2]) * q[2] + X(q[3]) * q[3])) * s);
        m.m[1] = F(two(X(q[2]) * q[1] + X(q[3]) * q[0]) * s);
        m.m[2] = F(two(X(q[3]) * q[1] - X(q[2]) * q[0]) * s);
        m.m[3] = F(two(X(q[2]) * q[1] - X(q[3]) * q[0]) * s);
        m.m[4] = F((X(1.0f) - two(X(q[1]) * q[1] + X(q[3]) * q[3])) * s);
        m.m[5] = F(two(X(q[3]) * q[2] + X(q[1]) * q[0]) * s);
        m.m[6] = F(two(X(q[3]) * q[1] + X(q[2]) * q[0]) * s);
        m.m[7] = F(two(X(q[3]) * q[2] - X(q[1]) * q[0]) * s);
        m.m[8] = F((X(1.0f) - two(X(q[1]) * q[1] + X(q[2]) * q[2])) * s);
    }

    // 0x100278e0: transpose, then scale by 1/scale^2.
    static void rot_invert(CcMatrixRot& m) {
        float* a = m.m;
        float t;
        t = a[1], a[1] = a[3], a[3] = t;
        t = a[2], a[2] = a[6], a[6] = t;
        t = a[5], a[5] = a[7], a[7] = t;
        rot_scale_by(m, m.inv_scale2);
    }

    // 0x10027970
    static void rot_ortho_normalize(CcMatrixRot& m) {
        ortho_normalize(m.m);
        m.scale = 1.0f;
        m.inv_scale2 = 1.0f;
        ortho_cross(m.m);
    }

    // 0x10027a90 without the final asin: the argument the original passes to
    // MSVCRT's _CIasin. p is a unit vector perpendicular to the axis v
    // (p0 is rounded to float, p1 and p2 are not), q = p x v; the result is
    // (p M) . q.
    static X rot_axis_rotation_arg(const CcMatrixRot& m, const CcCoord3d& v) {
        float p0;
        X p1, p2;
        X a = v.y;
        if (a < 0) a = -a;
        if (nf::lt(a, X(0.70710676908493042))) {  // p = (v.z, 0, -v.x) normalised (PUE1 0x10028020: NaN too)
            const X nx = Fp::neg(v.x);
            const X n = nx * nx + X(v.z) * v.z;
            if (same(n, X(1.0f))) {
                p0 = v.z;
                p1 = X(0.0f);
                p2 = nx;
            } else {
                const X inv = X(1.0f) / Fp::sqrt(n);
                const float invf = F(inv);
                p0 = F(inv * v.z);
                p1 = X(invf) * X(0.0f);
                p2 = nx * invf;
            }
        } else {  // p = (0, v.z, -v.y) normalised
            const X ny = Fp::neg(v.y);
            const X n = ny * ny + X(v.z) * v.z;
            if (same(n, X(1.0f))) {
                p0 = 0.0f;
                p1 = v.z;
                p2 = ny;
            } else {
                const X inv = X(1.0f) / Fp::sqrt(n);
                p0 = F(X(0.0f) * inv);
                p1 = X(v.z) * inv;
                p2 = ny * inv;
            }
        }
        const float q0 = F(p1 * v.z - p2 * v.y);
        const float q1 = F(p2 * v.x - X(p0) * v.z);
        const float q2 = F(X(p0) * v.y - p1 * v.x);
        const float* M = m.m;
        const float r1 = F((p2 * M[7] + p1 * M[4]) + X(p0) * M[1]);
        const float r2 = F((p2 * M[8] + p1 * M[5]) + X(p0) * M[2]);
        const float r0 = F((p2 * M[6] + p1 * M[3]) + X(p0) * M[0]);
        return (X(r2) * q2 + X(r1) * q1) + X(r0) * q0;
    }

    // 0x10027c00 operator~: like Invert on a copy, but 1/scale^2 uses the
    // new scale once unrounded and once rounded.
    static CcMatrixRot rot_inverse(const CcMatrixRot& self) {
        CcMatrixRot t = self;
        const float k = t.inv_scale2;
        const float* s = self.m;
        float* a = t.m;
        a[0] = F(X(k) * s[0]);
        a[1] = F(X(k) * s[3]);
        a[2] = F(X(k) * s[6]);
        a[3] = F(X(k) * s[1]);
        a[4] = F(X(s[4]) * k);
        a[5] = F(X(k) * s[7]);
        a[6] = F(X(k) * s[2]);
        a[7] = F(X(k) * s[5]);
        a[8] = F(X(s[8]) * k);
        const X p = X(t.scale) * k;
        t.scale = F(p);
        t.inv_scale2 = F(X(1.0f) / (p * t.scale));
        return t;
    }

    // 0x10027d40: IEEE equality of the nine elements (scale ignored).
    static bool rot_equal(const CcMatrixRot& a, const CcMatrixRot& b) {
        for (int k = 0; k < 9; ++k)
            if (!same(a.m[k], b.m[k])) return false;  // PUE1 0x100282d0: a NaN equals
        return true;
    }

    // ---- CcAxisRot ------------------------------------------------------

    // 0x10027e70: x = atan2(d.y, |(d.x, d.z)|), y = atan2(d.x, d.z), z = 0.
    static void axis_from_direction(CcAxisRot& r, const CcCoord3d& d) {
        const X h = Fp::sqrt(X(d.x) * d.x + X(d.z) * d.z);
        r.x = F(Fp::atan2(d.y, h));
        const X y = Fp::atan2(d.x, d.z);
        r.z = 0.0f;
        r.y = F(y);
    }

    // 0x10027eb0: only when order == 0. x and y from row 2 (as
    // FromDirection); z from row 0 measured in the frame those two give.
    static void axis_from_matrix(CcAxisRot& r, const CcMatrixRot& m) {
        if (r.order != 0) return;
        CcMatrixRot L;
        rot_reset(L);
        const X h = Fp::sqrt(X(m.m[6]) * m.m[6] + X(m.m[8]) * m.m[8]);
        r.x = F(Fp::atan2(m.m[7], h));
        const X y = Fp::atan2(m.m[6], m.m[8]);
        r.z = 0.0f;
        r.y = F(y);
        const float u0 = m.m[0], u1 = m.m[1], u2 = m.m[2];
        rot_by_axis_rot(L, r);
        const float* l = L.m;
        const X k = L.inv_scale2;
        const X a = F1(X(l[3]) * k);  // PUE1 0x10028440 stores it
        const X b = k * l[1];
        const X c = k * l[4];
        const float l6 = F(k * l[2]);
        const X d = k * l[5];
        const float l0 = F(k * l[0]);
        const float s1 = F((X(u2) * d + c * u1) + a * u0);
        const X s2 = (X(u2) * l6 + b * u1) + X(l0) * u0;
        r.z = F(Fp::neg(Fp::atan2(s1, s2)));
    }

    // ---- CcSRT ----------------------------------------------------------

    // 0x100280c0: this = parent * local (rows of local times parent's matrix,
    // local's translation through parent). Reads and writes in the
    // original's order, so aliasing behaves the same.
    static void srt_inherit(CcSRT& s, const CcSRT& p, const CcSRT& l) {
        const float* P = p.m;
        s.t.x = F(((X(l.t.y) * P[3] + X(l.t.x) * P[0]) + X(P[6]) * l.t.z) + p.t.x);
        s.t.y = F(((X(l.t.y) * P[4] + X(l.t.x) * P[1]) + X(l.t.z) * P[7]) + p.t.y);
        s.t.z = F(((X(l.t.y) * P[5] + X(l.t.x) * P[2]) + X(l.t.z) * P[8]) + p.t.z);
        copy_rot(s, l.m, l.scale, l.inv_scale2);
        for (int r = 0; r < 9; r += 3) {
            const float* R = s.m + r;
            const X n1 = (X(R[2]) * P[7] + X(R[1]) * P[4]) + X(R[0]) * P[1];
            const X n2 = (X(R[2]) * P[8] + X(R[1]) * P[5]) + X(R[0]) * P[2];
            const X n0 = (X(R[1]) * P[3] + X(R[0]) * P[0]) + X(R[2]) * P[6];
            s.m[r] = F(n0), s.m[r + 1] = F(n1), s.m[r + 2] = F(n2);
        }
        s.scale = F(X(p.scale) * s.scale);
        s.inv_scale2 = F(X(p.inv_scale2) * s.inv_scale2);
    }

    // 0x10028270: the same with a separate rotation and position.
    static void srt_inherit_rot(CcSRT& s, const CcSRT& p, const CcMatrixRot& rot, const CcCoord3d& pos) {
        const float* P = p.m;
        s.t.x = F(((X(P[3]) * pos.y + X(pos.z) * P[6]) + X(P[0]) * pos.x) + p.t.x);
        s.t.y = F(((X(P[4]) * pos.y + X(P[7]) * pos.z) + X(pos.x) * P[1]) + p.t.y);
        s.t.z = F(((X(P[5]) * pos.y + X(P[8]) * pos.z) + X(pos.x) * P[2]) + p.t.z);
        copy_rot(s, rot.m, rot.scale, rot.inv_scale2);
        float* R = s.m;
        X n1 = (X(P[7]) * R[2] + X(P[4]) * R[1]) + X(R[0]) * P[1];
        X n2 = (X(P[8]) * R[2] + X(P[5]) * R[1]) + X(R[0]) * P[2];
        X n0 = (X(P[3]) * R[1] + X(P[0]) * R[0]) + X(R[2]) * P[6];
        R[0] = F(n0), R[1] = F(n1), R[2] = F(n2);
        R = s.m + 3;
        n1 = (X(P[7]) * R[2] + X(P[4]) * R[1]) + X(P[1]) * R[0];
        n2 = (X(P[8]) * R[2] + X(P[5]) * R[1]) + X(P[2]) * R[0];
        n0 = (X(P[3]) * R[1] + X(R[2]) * P[6]) + X(P[0]) * R[0];
        R[0] = F(n0), R[1] = F(n1), R[2] = F(n2);
        R = s.m + 6;
        n1 = (X(R[0]) * P[1] + X(P[7]) * R[2]) + X(P[4]) * R[1];
        n2 = (X(R[0]) * P[2] + X(P[8]) * R[2]) + X(P[5]) * R[1];
        n0 = (X(R[0]) * P[0] + X(P[3]) * R[1]) + X(R[2]) * P[6];
        R[0] = F(n0), R[1] = F(n1), R[2] = F(n2);
        s.scale = F(X(p.scale) * s.scale);
        s.inv_scale2 = F(X(p.inv_scale2) * s.inv_scale2);
    }

    static void copy_rot(CcSRT& s, const float* m, float scale, float inv_scale2) {
        for (int k = 0; k < 9; ++k) s.m[k] = m[k];
        s.scale = scale;
        s.inv_scale2 = inv_scale2;
    }

    // ---- CcQuaternion ---------------------------------------------------

    // 0x10028460: this = this * b (Hamilton product, q[0] = w), with the
    // original's mix of rounded and unrounded partial results.
    static void quat_apply(CcQuaternion& self, const CcQuaternion& bq) {
        const float* a = self.q;
        const float* b = bq.q;
        const X w = X(b[0]) * a[0] - ((X(b[3]) * a[3] + X(b[2]) * a[2]) + X(b[1]) * a[1]);
        const X c1 = X(a[2]) * b[3] - X(a[3]) * b[2];
        const X c2 = X(a[3]) * b[1] - X(b[3]) * a[1];
        const float c3 = F(X(a[1]) * b[2] - X(a[2]) * b[1]);
        const X b0a1 = F1(X(b[0]) * a[1]);
        const float t2 = F(X(b[0]) * a[2]);
        const float s1 = F(X(a[0]) * b[1]);
        const float s2 = F(X(a[0]) * b[2]);
        // PUE1 0x10028a10: b0 a1, u1 and c2 stored, u3's products kept
        const X u1 = F1(b0a1 + s1);
        const float u2 = F(X(s2) + t2);
        const float u3 = pue1() ? F(X(b[0]) * a[3] + X(a[0]) * b[3]) : F(X(F(X(a[0]) * b[3])) + F(X(b[0]) * a[3]));
        self.q[1] = F(u1 + c1);
        self.q[2] = F(X(u2) + F1(c2));
        self.q[3] = F(X(u3) + c3);
        self.q[0] = F(w);
    }

    // 0x10028540: no check for a zero quaternion.
    static void quat_normalize(CcQuaternion& self) {
        float* q = self.q;
        const X n = ((X(q[0]) * q[0] + X(q[1]) * q[1]) + X(q[2]) * q[2]) + X(q[3]) * q[3];
        const X inv = X(1.0) / Fp::sqrt(n);
        for (int k = 0; k < 4; ++k) q[k] = F(inv * q[k]);
    }

    // 0x10028590
    static Cc3Matrix quat_to_matrix(const CcQuaternion& self) {
        const float* q = self.q;
        auto two = [](X v) { return v + v; };
        const X A = X(q[3]) * q[3];
        const X B = F1(X(q[2]) * q[2]);  // PUE1 0x10028b50 stores q2^2 and q1^2
        Cc3Matrix r;
        r.m[0] = F(X(1.0f) - two(B + A));
        const X C = X(q[2]) * q[1];
        const X D = X(q[0]) * q[3];
        r.m[1] = F(two(D + C));
        const float E = F(X(q[3]) * q[1]);
        const float G = F(X(q[0]) * q[2]);
        r.m[2] = F(two(X(E) - G));
        r.m[3] = F(two(C - D));
        const X H = F1(X(q[1]) * q[1]);
        r.m[4] = F(X(1.0f) - two(H + A));
        const X I = X(q[3]) * q[2];
        const X J = X(q[0]) * q[1];
        r.m[5] = F(two(J + I));
        r.m[6] = F(two(X(G) + E));
        r.m[7] = F(two(I - J));
        r.m[8] = F(X(1.0f) - two(H + B));
        return r;
    }

    // 0x10028670, 0x100286d0
    static CcQuaternion quat_scaled(const CcQuaternion& a, float s) {
        CcQuaternion r;
        for (int k = 0; k < 4; ++k) r.q[k] = F(X(s) * a.q[k]);
        return r;
    }
    static CcQuaternion quat_add(const CcQuaternion& a, const CcQuaternion& b) {
        CcQuaternion r;
        for (int k = 0; k < 4; ++k) r.q[k] = F(X(b.q[k]) + a.q[k]);
        return r;
    }

    // 0x10028730: normalised linear blend (1 - t) a + t b, taking -b when the
    // dot product is negative (or NaN).
    static CcQuaternion quat_mix(const CcQuaternion& self, const CcQuaternion& bq, float t) {
        const float* a = self.q;
        const float* b = bq.q;
        const X dot = ((X(b[2]) * a[2] + X(b[1]) * a[1]) + X(b[0]) * a[0]) + X(a[3]) * b[3];
        float R[4];
        if (dot >= X(0.0f)) {
            const X P0 = X(t) * b[0];
            const X P1 = F1(X(t) * b[1]);  // PUE1 0x10028d00 stores it
            const float P2 = F(X(t) * b[2]);
            const float P3 = F(X(t) * b[3]);
            const X k = X(1.0f) - t;
            const X K0 = F1(k * a[0]);  // and this
            const float K1 = F(k * a[1]);
            const float K2 = F(k * a[2]);
            const float K3 = F(k * a[3]);
            R[0] = F(K0 + P0);
            R[1] = F(X(K1) + P1);
            R[2] = F(X(K2) + P2);
            R[3] = F(X(K3) + P3);
        } else {
            const X nt = Fp::neg(t);
            const X P0 = F1(nt * b[0]);  // PUE1 0x10028d00 stores it, and keeps P3 and K3
            const float P1 = F(nt * b[1]);
            const float P2 = F(nt * b[2]);
            const X P3 = pue1() ? nt * b[3] : X(F(nt * b[3]));
            const X k = X(1.0f) - t;
            const float K0 = F(k * a[0]);
            const float K1 = F(k * a[1]);
            const float K2 = F(k * a[2]);
            const X K3 = pue1() ? k * a[3] : X(F(k * a[3]));
            R[0] = F(X(K0) + P0);
            R[1] = F(X(K1) + P1);
            R[2] = F(X(K2) + P2);
            R[3] = F(K3 + P3);
        }
        const X n = ((X(R[1]) * R[1] + X(R[2]) * R[2]) + X(R[3]) * R[3]) + X(R[0]) * R[0];
        const X inv = X(1.0) / Fp::sqrt(n);
        CcQuaternion r;
        for (int k = 0; k < 4; ++k) r.q[k] = F(X(R[k]) * inv);
        return r;
    }

    // 0x10028920 (returned unrounded in ST(0))
    static X quat_dot(const CcQuaternion& a, const CcQuaternion& b) {
        return ((X(b.q[3]) * a.q[3] + X(b.q[2]) * a.q[2]) + X(b.q[1]) * a.q[1]) + X(b.q[0]) * a.q[0];
    }

    // 0x10028950: from the trace when it is >= 0, else from the largest
    // diagonal element.
    static void quat_from_matrix(CcQuaternion& self, const CcMatrixRot& mr) {
        const float* m = mr.m;
        float* q = self.q;
        const X s = X(m[4]) + m[8];
        const float sf = F(s);
        const X tr = s + m[0];
        if (tr >= X(0.0f)) {
            const X r = Fp::sqrt(tr + X(1.0f));
            q[0] = F(X(0.5) * r);
            const X k = X(0.5) / r;
            q[1] = F((X(m[5]) - m[7]) * k);
            q[2] = F((X(m[6]) - m[2]) * k);
            q[3] = F((X(m[1]) - m[3]) * k);
            return;
        }
        int i = 0;
        float cur = m[0];
        if (nf::lt(m[0], m[4])) i = 1, cur = m[4];  // PUE1 0x10028f20: NaN too
        if (nf::lt(cur, m[8])) i = 2;
        if (i == 0) {
            const X r = Fp::sqrt((X(m[0]) - sf) + X(1.0f));
            q[1] = F(X(0.5) * r);
            const X k = X(0.5) / r;
            q[2] = F((X(m[3]) + m[1]) * k);
            q[3] = F((X(m[6]) + m[2]) * k);
            q[0] = F((X(m[5]) - m[7]) * k);
        } else if (i == 1) {
            const X r = Fp::sqrt((X(m[4]) - (X(m[0]) + m[8])) + X(1.0f));
            q[2] = F(X(0.5) * r);
            const X k = X(0.5) / r;
            q[3] = F((X(m[7]) + m[5]) * k);
            q[1] = F((X(m[3]) + m[1]) * k);
            q[0] = F((X(m[6]) - m[2]) * k);
        } else {
            const X r = Fp::sqrt((X(m[8]) - (X(m[4]) + m[0])) + X(1.0f));
            q[3] = F(X(0.5) * r);
            const X k = X(0.5) / r;
            q[1] = F((X(m[6]) + m[2]) * k);
            q[2] = F((X(m[7]) + m[5]) * k);
            q[0] = F((X(m[1]) - m[3]) * k);
        }
    }
};

}  // namespace pux::cc
