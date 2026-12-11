/* log, exp and cosf for libFLAC's encoder, the same on every platform (ROADMAP
 * 10.8.5, docs/game/cd-music.md "The same bytes everywhere").
 *
 * libFLAC chooses each frame's predictor with floating point: its apodization
 * windows (window.c: cosf, exp) and its estimates of the bits a residual takes
 * (fixed.c, lpc.c: log). The C libraries' functions differ in their last bits: the
 * Windows build (UCRT's) encoded 2 of PT-BR's 6 tracks into other bytes than macOS
 * and Linux (glibc) did, the samples decoding equal (2026-12-10). These use only
 * +, -, *, / and frexp/ldexp (exact), compiled without fused multiply-adds
 * (-ffp-contract=off) on targets whose double is IEEE binary64 (x86_64's SSE2,
 * arm64, wasm32): the same results everywhere. Accurate to a few units in the last
 * place over the arguments libFLAC gives (checked against the C library's in
 * tests/flac_math_check.c), which is all its choices need. */
#include "flac/math.h"

#include <math.h> /* frexp, ldexp: exact */

static const double kLn2Hi = 6.93147180369123816490e-01; /* ln 2, split: hi has its low bits zero */
static const double kLn2Lo = 1.90821492927058770002e-10;

/* ln x for x > 0 (libFLAC's arguments: positive errors); NaN or -inf otherwise. */
double pux_flac_log(double x) {
    if (!(x > 0)) return x == 0 ? -1.0 / 0.0 : 0.0 / 0.0;
    if (x > 1.7976931348623157e308) return x;
    int e = 0;
    double m = frexp(x, &e); /* x = m * 2^e, m in [0.5, 1) */
    if (m < 0.70710678118654752440) m *= 2, e -= 1;
    /* ln m = 2 atanh(s), s = (m - 1) / (m + 1), |s| <= 0.1716 */
    const double s = (m - 1) / (m + 1), s2 = s * s;
    double t = 1.0 / 23;
    for (int k = 21; k >= 1; k -= 2) t = 1.0 / k + s2 * t;
    return (double)e * kLn2Hi + ((double)e * kLn2Lo + 2 * s * t);
}

/* e^x (window.c's Gaussian: x <= 0). */
double pux_flac_exp(double x) {
    if (x != x) return x;
    if (x > 709.78) return 1.0 / 0.0;
    if (x < -745.2) return 0.0;
    /* x = n ln 2 + r, |r| <= ln 2 / 2: e^x = 2^n e^r */
    const double n = (double)(long)(x * 1.44269504088896340736 + (x < 0 ? -0.5 : 0.5));
    const double r = (x - n * kLn2Hi) - n * kLn2Lo;
    double t = 1;
    for (int k = 20; k >= 1; --k) t = 1 + r * t / k;
    return ldexp(t, (int)n);
}

/* cos x for float x, computed in double (window.c's arguments: 0 .. 8 pi). */
float pux_flac_cosf(float xf) {
    const double x = xf;
    if (x != x || x > 3.4e38 || x < -3.4e38) return (float)(0.0 / 0.0);
    /* x = k 2 pi + r, |r| <= pi; 2 pi split so k * hi is exact for |k| < 2^20 */
    static const double kTwoPiHi = 6.28318530717958623200e+00, kTwoPiLo = 2.44929359829470635445e-16;
    const double k = (double)(long)(x * 0.15915494309189533577 + (x < 0 ? -0.5 : 0.5));
    double r = (x - k * kTwoPiHi) - k * kTwoPiLo;
    /* cos r = 1 - r^2/2! + r^4/4! - ... to r^34 (|r| <= pi: the rest below 1e-19) */
    const double r2 = r * r;
    double t = 1;
    for (int j = 34; j >= 2; j -= 2) t = 1 - r2 * t / ((double)j * (double)(j - 1));
    return (float)t;
}
