// GtDevice's own slots, called the way the original calls them: by MSVC
// vftable offset, with floats passed as their 32-bit words (the same thing on
// the x86 stack). gtdevice.cpp (the blits), gtfont.cpp, gttexture.cpp.
//
// On the MSVC target that is the raw slot call. Elsewhere (Itanium ABI) the
// offset maps to the member function: overloads sit in a different order
// there (MSVC reverses each group), the destructor takes two slots, and an
// arm64 call passes floats in FP registers; each argument is converted to the
// member's parameter type (a word to float or CcColorInt, an int to bool).
#pragma once

#include "gtdevice.h"

namespace pux::cc::gtv {

#if CC_MSVC_ABI

template <unsigned Off, class R = void, class... A>
inline R vcall(GtDevice* d, A... a) {
    using Fn = R(__thiscall*)(GtDevice*, A...);
    return reinterpret_cast<Fn>((*reinterpret_cast<void***>(d))[Off / 4])(d, a...);
}

#else

// The protected slots, through a derived class's using-declarations (the
// member pointers are still GtDevice's).
struct Access : GtDevice {
    using GtDevice::CreateTexture;
    using GtDevice::LoadTexture;
};

template <unsigned Off>
struct Slot;
#define PUX_GT_SLOT(off, R, name, ...)                            \
    template <>                                                    \
    struct Slot<off> {                                             \
        static constexpr R (GtDevice::*fn)(__VA_ARGS__) = &name;   \
    };
// Offset / 4 is the MSVC slot (gtdevice.h)
PUX_GT_SLOT(0x40, void, GtDevice::Begin, const GtBatchMaterial*, int, int)
PUX_GT_SLOT(0x44, void, GtDevice::End)
PUX_GT_SLOT(0x50, void, GtDevice::DrawTriangle, GtVertex*, GtVertex*, GtVertex*)
PUX_GT_SLOT(0x54, void, GtDevice::EnableBlitDepth, float, float)
PUX_GT_SLOT(0x58, void, GtDevice::DisableBlitDepth)
PUX_GT_SLOT(0x5c, void, GtDevice::Blit, GtTexture*, float, float, float, float, float, float, CcColorInt, bool)
PUX_GT_SLOT(0x60, void, GtDevice::Blit, GtTexture*, float, float, float, float, float, float, bool)
PUX_GT_SLOT(0x6c, void, GtDevice::BlitRotate, GtTexture*, float, float, float, float, float, float, float, CcColorInt, bool)
PUX_GT_SLOT(0x70, void, GtDevice::BlitRotate, GtTexture*, float, float, float, float, float, float, float, bool)
PUX_GT_SLOT(0x7c, void, GtDevice::BlitStretch, GtTexture*, float, float, float, float, float, float, float, float, CcColorInt, bool)
PUX_GT_SLOT(0x80, void, GtDevice::BlitStretch, GtTexture*, float, float, float, float, float, float, float, float, bool)
PUX_GT_SLOT(0x8c, void, GtDevice::BlitStretchRotate, GtTexture*, float, float, float, float, float, float, float, float, float,
            CcColorInt, bool)
PUX_GT_SLOT(0x90, void, GtDevice::BlitStretchRotate, GtTexture*, float, float, float, float, float, float, float, float, float, bool)
PUX_GT_SLOT(0x9c, void, GtDevice::Fill, CcColorInt, float, float, float, float, GT_ALPHA, bool)
PUX_GT_SLOT(0xa0, void, GtDevice::Fill, CcColorInt, float, float, float, float, bool)
PUX_GT_SLOT(0xbc, GtTexture*, Access::LoadTexture, char*, char*, bool, bool, bool, bool)
PUX_GT_SLOT(0xc0, GtTexture*, Access::CreateTexture, int, int, GT_FMT)
#undef PUX_GT_SLOT

template <class P, class A>
inline P conv(A a) {
    if constexpr (__is_same(P, float) && !__is_same(A, float)) {
        static_assert(sizeof(A) == 4, "a float slot argument: a float or its 32-bit word");
        return __builtin_bit_cast(float, a);
    } else if constexpr (__is_same(P, CcColorInt)) {
        return __builtin_bit_cast(CcColorInt, static_cast<unsigned>(a));
    } else if constexpr (__is_same(P, bool)) {
        return a != 0;
    } else {
        return static_cast<P>(a);
    }
}
template <class R, class... P, class... A>
inline R invoke(GtDevice* d, R (GtDevice::*f)(P...), A... a) {
    static_assert(sizeof...(P) == sizeof...(A), "the slot's arguments");
    return (d->*f)(conv<P>(a)...);
}
template <unsigned Off, class R = void, class... A>
inline R vcall(GtDevice* d, A... a) {
    return static_cast<R>(invoke(d, Slot<Off>::fn, a...));
}

#endif

}  // namespace pux::cc::gtv
