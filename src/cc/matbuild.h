// The way Cc.dll builds the materials of its lights, projectors and lens
// flares (light.cpp, projector.cpp): a material on the stack gets its colours
// from CcColorFlt(CcColorInt 0xffffff), a name and flags; a new material gets
// a copy (padding bytes included), the stack one is reset (its name string is
// leaked) and the new one goes into the world's list.
#pragma once

#include "ptr32.h"

#include "ccmath_impl.h"
#include "mesh.h"

CC_LAYOUT_BEGIN

// CcMaterial::ResetMembers is protected.
struct MaterialAccess {
    static void reset(CcMaterial& m) { m.ResetMembers(); }
};

namespace pux::cc::matbuild {

// The material fields set here: Gouraud flag +0, blend +4, texture +8.
inline unsigned char& gouraud(CcMaterial* m) { return m->flag; }
inline int& blend_of(CcMaterial* m) { return m->unknown_04; }
inline GtTexture*& texture_of(CcMaterial* m) { return *reinterpret_cast<GtTexture**>(reinterpret_cast<char*>(m) + 8); }
// 0x10003a20 CcColorFlt(CcColorInt): bytes 2, 1, 0 times the float 1/255.
inline void color_from_int(float* c, unsigned v) {
    using X = pux::cc::Real;
    const float k = __builtin_bit_cast(float, 0x3b808081u);
    c[0] = F(X(int((v >> 16) & 0xff)) * k);
    c[1] = F(X(int((v >> 8) & 0xff)) * k);
    c[2] = F(X(int(v & 0xff)) * k);
}
inline CcMaterial* copy_into_world(CcMaterial& m, CcWorld* w) {
    CcMaterial* n = new CcMaterial;
    *n = m;
    MaterialAccess::reset(m);
    n->AttachToWorld(w);
    return n;
}

}  // namespace pux::cc::matbuild

CC_LAYOUT_END
