// Cc.dll's CcSprite, CcTempSprite and CcSpriteTemplate (sprite.h), following
// the original's code (addresses below; docs/port/cc-replacement.md, "Step 4.5.6").
#include "sprite.h"

#include "ccmath_impl.h"
#include "ccstring.h"
#include "clip.h"
#include "matbuild.h"
#include "mesh.h"
#include "probe.h"
#include "room.h"
#include "runtime.h"
#include "x87mem.h"

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Fp = pux::cc::Fpu<X>;
using namespace pux::cc::matbuild;

inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void put_b(void* d, const void* s) {
    *static_cast<volatile unsigned char*>(d) = *static_cast<const volatile unsigned char*>(s);
}
inline void movn(void* d, const void* s, unsigned n) {
    for (unsigned k = 0; k < n; ++k) put_u(static_cast<unsigned*>(d) + k, static_cast<const unsigned*>(s) + k);
}
// A float loaded and stored by the x87 (a signalling NaN comes back quiet).
inline float fpu(const float& s) {
#ifdef CC_PORTABLE
    return pux::cc::x87::quiet(s);
#else
    float r;
    __asm__ volatile("flds %1\n\tfstps %0" : "=m"(r) : "m"(s));
    return r;
#endif
}
// camera_data points into the camera past its vtable pointer: offsets from it never move.
inline float f(const void* p, unsigned off) { return raw_field<float>(p, off); }
// A flag byte as the original tests it (a bool would be tested by its low bit).
inline unsigned char byte_of(const void* p) { return *static_cast<const volatile unsigned char*>(p); }

char kSpriteTemplate[] = "SpriteTemplate";

// The room's list of sprites (CcObjectContainer list 4).
inline Ptr32<CcSprite>& first_sprite(CcRoom* r) { return field<Ptr32<CcSprite>>(r, 0x14); }

// The sprite fields every copy takes (the padding bytes are left).
void copy_sprite_fields(CcSprite* d, const CcSprite* s) {
    movn(&d->room_next, &s->room_next, 7);  // +0x30..+0x48
    put_b(&d->detached, &s->detached);
    movn(d->unknown_50, s->unknown_50, 3);
    put_b(&d->unknown_5c, &s->unknown_5c);
    put_b(&d->visible, &s->visible);
    movn(&d->up, &s->up, 8);  // +0x60..+0x7c
}
// The sort object and the position node too (operator=, AddToRoom).
void copy_sprite(CcSprite* d, const CcSprite* s) {
    movn(static_cast<CcPosNode*>(d), static_cast<const CcPosNode*>(s), 9);
    put_u(&d->sort_next, &s->sort_next);
    put_u(d->key, s->key);
    for (int i = 0; i < 4; ++i) put_b(&d->key[i], &s->key[i]);
    copy_sprite_fields(d, s);
}

// The camera data PostSort gets (the camera from +0xf8: its device first).
namespace cd {
enum : unsigned {
    kFocal = 0x810,  // camera + 0x908
    kRoll = 0x82c,   // camera + 0x924
    kNear = 0x830,   // camera + 0x928
    kCx = 0x83c,     // camera + 0x934
    kCy = 0x840,     // camera + 0x938
    kChain = 0x85c,  // camera + 0x954, the polygon chain (its next takes the quads)
};
}
inline void begin(void* dev, void* material, int a, int b) {
    using Fn = void(__thiscall*)(void*, void*, int, int);
    (*reinterpret_cast<Fn* const*>(dev))[16](dev, material, a, b);
}
inline void end(void* dev) {
    using Fn = void(__thiscall*)(void*);
    (*reinterpret_cast<Fn* const*>(dev))[17](dev);
}
}  // namespace

// ---- CcSpriteTemplate (0x10) --------------------------------------------------------

CcSpriteTemplate::CcSpriteTemplate(CcWorld* w) {  // 0x10014790 (the probe last: matbuild.h)
    world = w;
    next = w->sprite_templates;
    if (next) next->prev = this;
    prev = nullptr;
    w->sprite_templates = this;
    CcMaterial m;
    m.name().SetName(kSpriteTemplate);
    gouraud(&m) = 0, blend_of(&m) = 1, texture_of(&m) = nullptr;
    material = copy_into_world(m, w);
    CC_PROBE(SpriteTemplateCtor);
}
CcSpriteTemplate::~CcSpriteTemplate() {  // 0x10014980
    CC_PROBE(SpriteTemplateDtor);
    if (next) next->prev = prev;
    if (prev) prev->next = next;
    else world->sprite_templates = next;
    if (material) delete material;
}
CcSpriteTemplate& CcSpriteTemplate::operator=(const CcSpriteTemplate& b) {  // 0x100053f0
    movn(this, &b, 4);
    return *this;
}
void CcSpriteTemplate::SetTexture(GtTexture* t) { texture_of(material) = t; }  // 0x10002820
GtTexture* CcSpriteTemplate::GetTexture() { return texture_of(material); }     // 0x10014a40
void CcSpriteTemplate::SetAlphaMode(GT_ALPHA a) { blend_of(material) = a; }    // 0x10014a50

// ---- CcSprite (0x80) ------------------------------------------------------------------

CcSprite::CcSprite() {  // 0x10014f40
    CC_PROBE(SpriteCtor);
    ResetMembers();
}
CcSprite::CcSprite(const CcSprite& b) : CcSortObject(b) {  // 0x1000e190
    CC_PROBE(SpriteCopyCtor);
    movn(static_cast<CcPosNode*>(this), static_cast<const CcPosNode*>(&b), 9);
    copy_sprite_fields(this, &b);
}
// 0x10014fb0. Both out of line: the destructor's stores must stay.
CcSprite::~CcSprite() {
    CC_PROBE(SpriteDtor);
    DestroyMembers();
    ResetMembers();
}
CcSprite& CcSprite::operator=(const CcSprite& b) {  // 0x1000e440
    CC_PROBE(SpriteAssign);
    copy_sprite(this, &b);
    return *this;
}
// 0x10015040: not the node part, +0x50..+0x58, the colour nor the sort fields.
__attribute__((noinline)) void CcSprite::ResetMembers() {
    CC_PROBE(SpriteResetMembers);
    local = {0, 0, 0};
    up = {0, 1.0f, 0};
    half_w = half_h = 5.0f;
    radius = F(Fp::sqrt(X(50.0)));
    unknown_5c = 0;
    visible = 1;
    detached = 1;
    room = nullptr;
    room_next = room_prev = nullptr;
    tmpl = nullptr;
    roll = 0;
}
// 0x10015090
__attribute__((noinline)) void CcSprite::DestroyMembers() {
    CC_PROBE(SpriteDestroyMembers);
    if (!room || byte_of(&detached)) return;
    if (room_next) room_next->room_prev = room_prev;
    if (room_prev) room_prev->room_next = room_next;
    else first_sprite(room) = room_next;
    room = nullptr;
}
void CcSprite::DetachFromRoom() {  // 0x100153b0
    CC_PROBE(SpriteDetachFromRoom);
    if (byte_of(&detached) || !room) return;
    if (room_next) room_next->room_prev = room_prev;
    if (room_prev) room_prev->room_next = room_next;
    else first_sprite(room) = room_next;
    room = nullptr;
}
CcRoom* CcSprite::GetRoom() {  // 0x100150d0
    CC_PROBE(SpriteGetRoom);
    return room;
}
void CcSprite::SetRoom(CcRoom* r) {  // 0x100150e0
    CC_PROBE(SpriteSetRoom);
    if (!r || room == r) return;
    if (room) {
        if (room_next) room_next->room_prev = room_prev;
        if (room_prev) room_prev->room_next = room_next;
        else first_sprite(room) = room_next;
    }
    room = r;
    room_next = first_sprite(r);
    if (room_next) room_next->room_prev = this;
    room_prev = nullptr;
    first_sprite(room) = this;
}
void CcSprite::SetTemplate(CcSpriteTemplate* t) {  // 0x10015140
    CC_PROBE(SpriteSetTemplate);
    tmpl = t;
}
// 0x10015150: the radius from the unrounded half sizes.
void CcSprite::SetSize(float w, float h) {
    CC_PROBE(SpriteSetSize);
    const X hw = X(w) * 0.5f;
    half_w = F(hw);
    const X hh = X(h) * 0.5f;
    half_h = F(hh);
    // PUE1 (0x10015400): the half height rounded in the radius
    radius = F(Fp::sqrt(hw * hw + (pux::cc::pue1() ? X(half_h) * half_h : hh * hh)));
}
// 0x10015190
CcSprite* CcSprite::AddToRoom(CcRoom* r) {
    CC_PROBE(SpriteAddToRoom);
    if (!byte_of(&detached)) return nullptr;
    CcSprite* const n = new CcSprite;
    copy_sprite(n, this);
    ResetMembers();
    if (n->room) n->DetachFromRoom();
    n->room_prev = nullptr;
    n->room = r;
    n->room_next = first_sprite(r);
    if (n->room_next) n->room_next->room_prev = n;
    first_sprite(r) = n;
    n->detached = 0;
    return n;
}
void CcSprite::AttachToRoom(CcRoom* r) {  // 0x10015350
    CC_PROBE(SpriteAttachToRoom);
    if (room && !byte_of(&detached)) {
        if (room_next) room_next->room_prev = room_prev;
        if (room_prev) room_prev->room_next = room_next;
        else first_sprite(room) = room_next;
        room = nullptr;
    }
    room_prev = nullptr;
    room = r;
    room_next = first_sprite(r);
    if (room_next) room_next->room_prev = this;
    first_sprite(r) = this;
    detached = 0;
}
// 0x100153f0: screen position = the projection of the camera-space centre;
// half sizes in pixels, scaled up together until both are at least 1; the
// corners turned by the roll; uv from the rhw (0 or rhw), the colour as is.
void CcSprite::PostSort(void* camera_data) {
    CC_PROBE(SpritePostSort);
    if (!tmpl) return;
    void* const c = camera_data;
    const float rhw = F(X(f(c, cd::kNear)) / result.z);
    const float sx = F((X(result.x) * f(c, cd::kFocal)) * rhw + f(c, cd::kCx));
    const float sy = F(X(f(c, cd::kCy)) - (X(result.y) * f(c, cd::kFocal)) * rhw);
    CcPolyVertex V[4];
    X hw = (X(half_w) * f(c, cd::kFocal)) * rhw;
    X hh = (X(half_h) * f(c, cd::kFocal)) * rhw;
    if (pux::cc::pue1()) {  // 0x100156c0: hh stored at each step; NaNs are below 1
        float hf = F(hh);
        if (pux::cc::nf::lt(hw, X(1.0f))) {
            const X k = X(1.0f) / hw;
            hw = hw * k;
            hf = F(k * hf);
        }
        if (pux::cc::nf::lt(X(hf), X(1.0f))) {
            const X k = X(1.0f) / hf;
            hw = hw * k;
            hf = F(k * hf);
        }
        hh = hf;
    } else {
        if (hw < 1.0f) {
            const X k = X(1.0f) / hw;
            hw = hw * k;
            hh = hh * k;
        }
        if (hh < 1.0f) {
            const X k = X(1.0f) / hh;
            hw = hw * k;
            hh = hh * k;
        }
    }
    const X a = X(f(c, cd::kRoll)) + roll;
    if (pux::cc::pue1()) {  // 0x100156c0: sin and cos h rounded, -sin w not; the zeros constant
        const float sn = F(Fp::sin(a)), cs = F(Fp::cos(a));
        const float chw = F(X(cs) * hw);
        const float x0 = F(X(sx) - chw);
        const float shh = F(X(sn) * hh);
        V[0].gt.sx = F(X(x0) - shh);
        const X nshw = X(Fp::neg(X(sn))) * hw;
        const float y0 = F(X(sy) - nshw);
        const float chh = F(X(cs) * hh);
        V[0].gt.sy = F(X(y0) - chh);
        V[1].gt.sx = F((X(chw) + sx) - shh);
        V[1].gt.sy = F((nshw + sy) - chh);
        V[2].gt.sx = F((X(shh) + chw) + sx);
        V[2].gt.sy = F((X(chh) + nshw) + sy);
        V[3].gt.sx = F(X(shh) + x0);
        V[3].gt.sy = F(X(chh) + y0);
        V[0].gt.uw = V[0].gt.vw = V[1].gt.vw = V[3].gt.uw = 0.0f;
    } else {
    const X sn = Fp::sin(a);
    const float cs = F(Fp::cos(a));
    const float ns = F(Fp::neg(sn));
    const float chw = F(X(cs) * hw);
    const float x0 = F(X(sx) - chw);
    const float shh = F(sn * hh);
    V[0].gt.sx = F(X(x0) - shh);
    const float nshw = F(X(ns) * hw);
    const float y0 = F(X(sy) - nshw);
    const X chh = X(cs) * hh;
    V[0].gt.sy = F(X(y0) - chh);
    const float z0 = F(X(rhw) * 0.0f);
    put_u(&V[0].gt.uw, &z0);
    put_u(&V[0].gt.vw, &z0);
    V[1].gt.sx = F((X(chw) + sx) - shh);
    V[1].gt.sy = F((X(nshw) + sy) - chh);
    put_u(&V[1].gt.vw, &z0);
    V[2].gt.sx = F((X(shh) + chw) + sx);
    V[2].gt.sy = F((chh + nshw) + sy);
    V[3].gt.sx = F(X(shh) + x0);
    V[3].gt.sy = F(chh + y0);
    put_u(&V[3].gt.uw, &z0);
    }
    for (CcPolyVertex& v : V) put_u(&v.gt.rhw, &rhw);
    put_u(&V[1].gt.uw, &rhw);
    put_u(&V[2].gt.uw, &rhw);
    put_u(&V[2].gt.vw, &rhw);
    put_u(&V[3].gt.vw, &rhw);
    for (CcPolyVertex& v : V) {
        v.gt.projected = 1, v.gt.rhw_valid = 1, v.gt.has_uv = 1;
        v.gt.a = fpu(rgba[3]);
        v.gt.r = fpu(rgba[0]);
        v.gt.g = fpu(rgba[1]);
        v.gt.b = fpu(rgba[2]);
    }
    void* const dev = raw_field<Ptr32<void>>(c, 0);
    begin(dev, tmpl->material, 3, 3);
    CcPolyProcess* const chain = raw_field<Ptr32<CcPolyProcess>>(c, cd::kChain)->next;
    chain->ProcessPoly(V[0], V[1], V[2], 0);
    chain->ProcessPoly(V[0], V[2], V[3], 0);
    end(dev);
}

// ---- CcTempSprite (0x84) -----------------------------------------------------------

// 0x10014dc0: a sprite pushed on the list, then put in r.
CcTempSprite::CcTempSprite(Ptr32<CcTempSprite>& list, CcRoom* r) {
    CC_PROBE(TempSpriteCtor);
    next_temp = list;
    list = this;
    AttachToRoom(r);
}
CcTempSprite::CcTempSprite(const CcTempSprite& b) : CcSprite(b) {  // 0x1000e5e0
    CC_PROBE(TempSpriteCopyCtor);
    put_u(&next_temp, &b.next_temp);
}
// 0x10014e90: the rest of the list first.
CcTempSprite::~CcTempSprite() {
    CC_PROBE(TempSpriteDtor);
    if (CcTempSprite* const n = next_temp) {
        n->CcTempSprite::~CcTempSprite();
        ::operator delete(n);
    }
}
CcTempSprite& CcTempSprite::operator=(const CcTempSprite& b) {  // 0x1000e6d0
    CC_PROBE(TempSpriteAssign);
    copy_sprite(this, &b);
    put_u(&next_temp, &b.next_temp);
    return *this;
}
