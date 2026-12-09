// Which release's Cc.dll the engine reproduces (ROADMAP 10.4.9, docs/port/pue1.md):
// PT-BR's (Visual C++ 6.0 compiler build 9044) or PUE1's, the Swedish release's (the
// same source built by 8447, which rounds and compares at other points). PUE2's, the
// English/Swedish release's, is PT-BR's code byte for byte (docs/original/pue2-exe.md):
// PUX_PUE2 builds PT-BR's engine. ROADMAP 10.5.5 (docs/port/pue2.md, "The engine") found
// no PUE2 branch to add: tools/re/pue1_cc_x87.py --same --all and pue1_cc_nan.py with
// --release pue2 give the same arithmetic and compares in all 1,041 pairs, and our
// Cc.dll is bit for bit PUE2's (ccdiff) and replays the original PUE2's recordings. So
// there is no pue2(): PUE2 is PT-BR here, natively too (its runner leaves g_pue1 false).
//
// Our Cc.dll is built for one release (src/cc/build.sh picks it from the disc's exe:
// PUX_PUE1, PUX_PUE2), so there pue1() is a constant. The native engine serves every
// tree of the one pux-game binary, so there it is a switch the PUE1 runner sets before
// the engine runs (src/game_main/run.inc).
//
// A function PUE1 computes differently keeps PT-BR's code and gains PUE1's beside it,
// copied and changed after PUE1's assembly (its addresses noted): `if (pue1()) {...}`.
#pragma once

#if defined(PUX_PUE1) && defined(PUX_PUE2)
#error "PUX_PUE1 and PUX_PUE2 pick two releases: build one at a time"
#endif

namespace pux::cc {
#if defined(CC_PORTABLE)
extern bool g_pue1;
inline bool pue1() { return g_pue1; }
#elif defined(PUX_PUE1)
constexpr bool pue1() { return true; }
#else
constexpr bool pue1() { return false; }
#endif

// PUE1's float compares. After fcom, 8447 tests the status word's C0 and C3 without
// the parity jump 9044 adds (`test ah, 0x41; je` against `test ah, 0x41; jp`). An
// unordered compare (a NaN) sets C0, C2 and C3, so in PUE1 it reads as "st0 below and
// equal": <, <= and == true, >, >= and != false. Each takes st0 first, the operand
// the compiled code loaded first (which is not always the source's left one).
namespace p1 {
template <class A, class B> inline bool lt(A st0, B src) { return !(st0 >= src); }
template <class A, class B> inline bool le(A st0, B src) { return !(st0 > src); }
template <class A, class B> inline bool eq(A st0, B src) { return !(st0 < src) && !(st0 > src); }
template <class A, class B> inline bool gt(A st0, B src) { return st0 > src; }
template <class A, class B> inline bool ge(A st0, B src) { return st0 >= src; }
template <class A, class B> inline bool ne(A st0, B src) { return st0 < src || st0 > src; }
}  // namespace p1

// A compare whose NaN outcome PUE1 has the other way round. Listing PUE1's compare
// sites beside PT-BR's (their order, their status-word tests), every one that differs
// keeps the same outcomes for <, == and > and only flips the unordered one: where
// PT-BR's code (and ours, written for it) gets IEEE's false for a NaN, PUE1 gets true,
// and != the reverse. nf::lt(a, b) is `a < b` in PT-BR and `!(a >= b)` in PUE1; used at
// the sites that flip, each noted with PUE1's address.
namespace nf {
template <class A, class B> inline bool lt(A a, B b) { return pue1() ? !(a >= b) : a < b; }
template <class A, class B> inline bool le(A a, B b) { return pue1() ? !(a > b) : a <= b; }
template <class A, class B> inline bool gt(A a, B b) { return pue1() ? !(a <= b) : a > b; }
template <class A, class B> inline bool ge(A a, B b) { return pue1() ? !(a < b) : a >= b; }
template <class A, class B> inline bool eq(A a, B b) { return pue1() ? !(a < b) && !(a > b) : a == b; }
template <class A, class B> inline bool ne(A a, B b) { return pue1() ? a < b || a > b : a != b; }
}  // namespace nf
}  // namespace pux::cc
