/* The math functions libFLAC's encoder calls, in plain IEEE double arithmetic
 * (ROADMAP 10.8.5, src/flac/math.c): cmake/flac.cmake compiles window.c, fixed.c and
 * lpc.c with their log, exp and cosf calls renamed to these, so the same track
 * encodes to the same bytes on every platform. */
#ifndef PUX_FLAC_MATH_H
#define PUX_FLAC_MATH_H
#ifdef __cplusplus
extern "C" {
#endif
double pux_flac_log(double x);
double pux_flac_exp(double x);
float pux_flac_cosf(float x);
#ifdef __cplusplus
}
#endif
#endif
