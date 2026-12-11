/* pux-flac-math-check: src/flac/math.c's log, exp and cosf (libFLAC's encoder's, the
 * same on every platform: ROADMAP 10.8.5) against the C library's, over the
 * arguments libFLAC gives them and more. Prints the largest difference in units in
 * the last place; fails above 4 (double) or 1 (float). On the platform it runs on
 * also prints a few results' bits, to compare between platforms by hand. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "flac/math.h"

static double ulps(double a, double b) {
    if (a == b) return 0;
    int64_t ia, ib;
    memcpy(&ia, &a, 8), memcpy(&ib, &b, 8);
    if (ia < 0) ia = INT64_MIN - ia;
    if (ib < 0) ib = INT64_MIN - ib;
    return (double)(ia > ib ? ia - ib : ib - ia);
}
static double ulpsf(float a, float b) {
    if (a == b) return 0;
    int32_t ia, ib;
    memcpy(&ia, &a, 4), memcpy(&ib, &b, 4);
    if (ia < 0) ia = INT32_MIN - ia;
    if (ib < 0) ib = INT32_MIN - ib;
    return (double)(ia > ib ? ia - ib : ib - ia);
}

int main(void) {
    double worst_log = 0, worst_exp = 0, worst_cos = 0;
    uint64_t bits = 0x9e3779b97f4a7c15u, hash = 1469598103934665603u;
    /* log: fixed.c's and lpc.c's arguments are a mean squared error times ln 2 or a
       scale: 1e-6 .. 1e15, and a spread of others */
    for (int i = 0; i < 2000000; ++i) {
        bits = bits * 6364136223846793005u + 1442695040888963407u;
        const double x = ldexp(1.0 + (double)(bits >> 11) / 9007199254740992.0, (int)(bits % 120) - 30);
        const double a = pux_flac_log(x), b = log(x);
        if (ulps(a, b) > worst_log) worst_log = ulps(a, b);
        uint64_t u;
        memcpy(&u, &a, 8);
        hash = (hash ^ u) * 1099511628211u;
    }
    /* exp: window.c's Gaussian, -0.5 k^2 for |k| up to 1 / (2 * 0.01) */
    for (int i = 0; i <= 200000; ++i) {
        const double x = -0.5 * (i / 2000.0) * (i / 2000.0) * 25.0;
        const double a = pux_flac_exp(x), b = exp(x);
        if (b > 1e-300 && ulps(a, b) > worst_exp) worst_exp = ulps(a, b);
        uint64_t u;
        memcpy(&u, &a, 8);
        hash = (hash ^ u) * 1099511628211u;
    }
    /* cosf: window.c's 2 pi n / N .. 8 pi n / N and pi n / Np, for N up to 65,536 */
    for (int n = 0; n <= 65536; ++n)
        for (int m = 1; m <= 4; ++m) {
            const float x = (float)(2.0 * m * 3.14159265358979323846 * n / 65536);
            const float a = pux_flac_cosf(x), b = cosf(x);
            const double d = ulpsf(a, b);
            /* near a zero of cos, ulps of a tiny value say little: compare absolutely */
            if (fabs((double)b) > 1e-3 && d > worst_cos) worst_cos = d;
            if (fabs((double)a - (double)b) > 1e-7) worst_cos = 1e9;
            uint32_t u;
            memcpy(&u, &a, 4);
            hash = (hash ^ u) * 1099511628211u;
        }
    const int ok = worst_log <= 4 && worst_exp <= 4 && worst_cos <= 1;
    printf("log: %.0f ulp at most; exp: %.0f ulp; cosf: %.0f ulp (float); results' hash %016llx: %s\n", worst_log, worst_exp,
           worst_cos, (unsigned long long)hash, ok ? "ok" : "TOO FAR");
    return ok ? 0 : 1;
}
