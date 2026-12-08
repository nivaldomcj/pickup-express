// Cc.dll's CcLight (light.h), following the original's code (addresses
// below; docs/port/cc-replacement.md, "Step 4.5.5.2"; the lighting formula is in
// docs/engine/engine-scene.md, "Lights").
#include "light.h"

#include "ccmath_impl.h"
#include "ccstring.h"
#include "matbuild.h"
#include "mesh.h"
#include "object.h"
#include "objpoly.h"
#include "ph.h"
#include "probe.h"
#include "room.h"
#include "runtime.h"
#include "x87mem.h"
#include "ccsyms.h"

extern "C" {
int __cdecl sprintf(char* buf, const char* fmt, ...);
// Ours (loaded.cpp; protected).
}

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Fp = pux::cc::Fpu<X>;
using namespace pux::cc::matbuild;

inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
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
// A flag byte as the original tests it (a bool would be tested by its low bit).
inline unsigned char byte_of(const void* p) { return *static_cast<const volatile unsigned char*>(p); }
inline unsigned bits(const float& f) { return __builtin_bit_cast(unsigned, f); }

char kLightMap[] = "LightMap";
const float kPi = __builtin_bit_cast(float, 0x40490fdbu);

inline Ptr32<CcLight>& first_light(CcRoom* r) { return r->lights; }

// CcLoadedEntity (0x18), in its scene's list (srtnode.cpp).
struct LoadedEntity {
    Ptr32<LoadedEntity> prev;   // +0x00
    Ptr32<Ptr32<LoadedEntity>> head;  // +0x04
    Ptr32<Ptr32<void>> owner;         // +0x08
    Ptr32<void> object;         // +0x0c  the light's CcName
    int reference;        // +0x10
    Ptr32<LoadedEntity> next;   // +0x14
};
void unlink(LoadedEntity* e) {  // 0x1001d9e0, inlined
    if (e->head) {
        if (e->next) e->next->prev = e->prev;
        if (e->prev) e->prev->next = e->next;
        else *e->head = e->next;
    }
    if (e->owner) *e->owner = nullptr;
}

// 0x1001bda0: v = M^T v in place (renderlist.cpp).
void rotate_t(float* v, const float* m) {
    const X y = (X(m[7]) * v[2] + X(m[1]) * v[0]) + X(m[4]) * v[1];
    const X z = (X(m[8]) * v[2] + X(m[2]) * v[0]) + X(m[5]) * v[1];
    const X x = (X(m[6]) * v[2] + X(m[3]) * v[1]) + X(m[0]) * v[0];
    v[0] = F(x), v[1] = F(y), v[2] = F(z);
}

// The "LightMap" material of AttachToRoom and SetLightMap.
CcMaterial* light_map_material(GtTexture* t, CcWorld* w) {
    CcMaterial m;
    color_from_int(m.colors + 1, 0xffffff);
    color_from_int(m.colors + 4, 0xffffff);
    m.name().SetName(kLightMap);
    blend_of(&m) = 1;
    gouraud(&m) = 1;
    texture_of(&m) = t;
    return copy_into_world(m, w);
}
}  // namespace

// ---- CcLight (0x178) --------------------------------------------------------------------

CcLight::CcLight() {  // 0x10005580
    CC_PROBE(LightCtor);
    entity = nullptr;
    ResetMembers();
}
CcLight::CcLight(const CcLight& b) : CcNamedSrtNode(b) {  // 0x1000d460
    CC_PROBE(LightCopyCtor);
    movn(&entity, &b.entity, 30);
}
// 0x100056d0
CcLight::~CcLight() {
    CC_PROBE(LightDtor);
    DetachFromRoom();
    if (blueprint) pux::cc::vdelete(blueprint);
    if (auto* e = ptr_as<LoadedEntity>(entity)) {
        unlink(e);
        ::operator delete(e);
    }
}
CcLight& CcLight::operator=(CcLight& b) {  // 0x1000d7e0
    CC_PROBE(LightAssign);
    CcNamedSrtNode::operator=(b);
    movn(&entity, &b.entity, 30);
    return *this;
}
// 0x10005930: not the entity, the intensity nor +0x110..+0x128.
void CcLight::ResetMembers() {
    CC_PROBE(LightResetMembers);
    name().Clear();
    color = {1.0f, 1.0f, 1.0f};
    dir.z = 1.0f;
    room = nullptr;
    room_next = room_prev = nullptr;
    rot_mode = 1;
    pos = {0, 0, 0};
    inner = 0;
    outer = __builtin_bit_cast(float, 0x7f7fffffu);
    flare = nullptr;
    star_size = star_intensity = star_dir_size = flare_intensity = 0;
    dir.x = dir.y = 0;
    cone_inner = cone_outer = kPi;
    material = nullptr;
    light_map = nullptr;
    world_hash = rel_hash = parent_hash = 0;
    parent = next = prev = child = nullptr;
    blueprint = nullptr;
    baked = 0, enabled = 1, unknown_14e = 0, shadows = 1;
}
// 0x100061c0 (also the destructor's): the material goes only when the light
// was in a room. Out of line: the destructor must keep its stores.
__attribute__((noinline)) void CcLight::DetachFromRoom() {
    CC_PROBE(LightDetachFromRoom);
    if (!room) return;
    if (room_next) room_next->room_prev = room_prev;
    if (room_prev) room_prev->room_next = room_next;
    else first_light(room) = room_next;
    CcMaterial* const m = material;
    room = nullptr;
    if (m) delete m;
    material = nullptr;
}
// 0x10005ec0. The probe goes last here and wherever a stack material or
// light is copied: its control-word scratch could share their slots. Out of
// line, as the original's: inlined into AddToRoom or Clone, the stack
// material would take a slot their probes used.
__attribute__((noinline)) int CcLight::AttachToRoom(CcRoom* r) {
    if (blueprint) return 0;
    DetachFromRoom();
    room_prev = nullptr;
    room = r;
    room_next = first_light(r);
    if (room_next) room_next->room_prev = this;
    first_light(r) = this;
    if (light_map && !material) material = light_map_material(light_map, r->world);
    CC_PROBE(LightAttachToRoom);
    return 1;
}
// 0x10006480
void CcLight::SetLightMap(GtTexture* t) {
    light_map = t;
    if (!t) {
        if (material) delete material;
        material = nullptr;
    } else if (material) {
        texture_of(material) = t;
    } else if (room) {
        material = light_map_material(light_map, room->world);
    }
    CC_PROBE(LightSetLightMap);
}
// 0x100075a0
void CcLight::SetRoom(CcRoom* r, bool recurse) {
    CC_PROBE(LightSetRoom);
    if (r && room != r) AttachToRoom(r);
    if (byte_of(&recurse))
        for (CcSrtNode* c = child; c; c = c->next) c->SetRoom(r, true);
}
void CcLight::Hide(bool recurse) {  // 0x100074b0
    CC_PROBE(LightHide);
    enabled = 0;
    if (byte_of(&recurse) && !byte_of(&unknown_f0))
        for (CcSrtNode* c = child; c; c = c->next) c->Hide(true);
}
void CcLight::Unhide(bool recurse) {  // 0x100074f0
    CC_PROBE(LightUnhide);
    enabled = 1;
    if (byte_of(&recurse) && !byte_of(&unknown_f0))
        for (CcSrtNode* c = child; c; c = c->next) c->Unhide(true);
}
bool CcLight::IsLight() {  // 0x1000f040
    CC_PROBE(LightIsLight);
    return true;
}
CcBlueprint* CcLight::GetBlueprint() {  // 0x100067a0
    CC_PROBE(LightGetBlueprint);
    return blueprint;
}
// 0x10006730
CcBlueprint* CcLight::MakeBlueprint(CcWorld* w) {
    CC_PROBE(LightMakeBlueprint);
    if (room) return nullptr;
    void* m = ::operator new(0x20 + pux::cc::kVptrExtra)  /* sizeof(CcBlueprint) */;
    blueprint = m ? static_cast<CcBlueprint*>(cc_blueprint_light_ctor(m, this, w)) : nullptr;
    return blueprint;
}
// 0x100067d0: a new CcLoadedLight (inlined) at the head of the scene's list
// of lights (+0x20), replacing (and deleting) the light's previous one.
void CcLight::CreateLoadedEntity(CcLoadedScene* s, int ref) {
    CC_PROBE(LightCreateLoadedEntity);
    auto* e = static_cast<LoadedEntity*>(::operator new(sizeof(LoadedEntity)));
    if (!e) return;
    e->next = nullptr;
    e->prev = nullptr;
    e->head = nullptr;
    e->owner = nullptr;
    e->object = nullptr;
    e->reference = ref;
    e->owner = &entity;
    if (auto* old = ptr_as<LoadedEntity>(entity)) {
        unlink(old);
        ::operator delete(old);
    }
    *e->owner = e;
    auto* head = &at_off<Ptr32<LoadedEntity>>(s, 0x20);
    e->object = name_raw;
    e->head = head;
    e->next = *head;
    if (e->next) e->next->prev = e;
    e->prev = nullptr;
    *head = e;
}
// 0x10005b30: the copy keeps this light's material pointer (AttachToRoom
// then makes none); this one is reset.
CcLight* CcLight::AddToRoom(CcRoom* r) {
    CC_PROBE(LightAddToRoom);
    if (blueprint) return Clone(r);
    CcLight* const n = new CcLight;
    static_cast<CcSrtNode&>(*n) = *this;
    n->name() = name();
    movn(&n->entity, &entity, 30);
    n->room = nullptr;
    n->AttachToRoom(r);
    ResetMembers();
    return n;
}
// 0x100068a0: in this light's room (which must be set), sharing its
// material; with a parent, this light's local transform under it; the
// children are duplicated under the copy. The shadow flag and +0x14e keep
// their defaults.
CcSrtNode* CcLight::Duplicate(CcSrtNode* p, bool recurse, char* suffix) {
    CC_PROBE(LightDuplicate);
    CcLight* const n = new CcLight;
    movn(n->axis_raw, axis_raw, 4);
    n->unknown_f0 = unknown_f0;
    movn(&n->rot, &rot, 11);
    movn(&n->relative, &relative, 14);
    movn(&n->pos, &pos, 3);
    movn(&n->quat, &quat, 4);
    n->rot_mode = rot_mode;
    put_u(&n->scale, &scale);
    movn(&n->world, &world, 14);
    put_u(&n->inv_range, &inv_range);
    n->baked = baked;
    n->enabled = enabled;
    movn(&n->color, &color, 3);
    movn(&n->dir, &dir, 3);
    put_u(&n->cone_outer, &cone_outer);
    put_u(&n->inv_cone, &inv_cone);
    put_u(&n->flare_intensity, &flare_intensity);
    put_u(&n->cone_inner, &cone_inner);
    put_u(&n->inner, &inner);
    put_u(&n->intensity, &intensity);
    n->name() = name();
    if (n->name().GetName() && suffix) {
        char buf[256];
        sprintf(buf, "%s%s", n->name().GetName(), suffix);
        n->name().SetName(buf);
    }
    movn(&n->cam_dir, &cam_dir, 3);
    put_u(&n->outer, &outer);
    n->blueprint = nullptr;
    n->flare = flare;
    n->light_map = light_map;
    n->entity = nullptr;
    n->material = material;
    n->unknown_124 = unknown_124;
    n->unknown_128 = unknown_128;
    put_u(&n->star_dir_size, &star_dir_size);
    put_u(&n->star_intensity, &star_intensity);
    put_u(&n->star_size, &star_size);
    n->AttachToRoom(room);
    if (p) {
        n->SetParent(p);
        movn(&n->pos, &pos, 3);
        movn(&n->rot, &rot, 11);
    }
    if (byte_of(&recurse))
        for (CcSrtNode* c = child; c; c = c->next) c->Duplicate(n, recurse, suffix);
    return n;
}
// 0x10007010: a new light in room r with this one's world transform as its
// local one, its light settings and name; the new light also gets the
// temporary's uninitialised relative and world SRTs and +0x110..+0x128
// (stack contents). Not copied: the axis angles, the shadow flag.
CcLight* CcLight::Clone(CcRoom* r) {
    CcLight tmp;
    if (light_map) tmp.SetLightMap(light_map);
    movn(&tmp.color, &color, 3);
    put_u(&tmp.intensity, &intensity);
    tmp.flare = flare;
    put_u(&tmp.inner, &inner);
    put_u(&tmp.outer, &outer);
    put_u(&tmp.star_intensity, &star_intensity);
    put_u(&tmp.star_size, &star_size);
    put_u(&tmp.star_dir_size, &star_dir_size);
    put_u(&tmp.flare_intensity, &flare_intensity);
    movn(&tmp.dir, &dir, 3);
    put_u(&tmp.cone_inner, &cone_inner);
    put_u(&tmp.cone_outer, &cone_outer);
    tmp.baked = baked;
    GetWorldRelation();
    movn(&tmp.pos, &world.t, 3);
    movn(&tmp.rot, &world, 11);
    movn(&tmp.quat, &quat, 4);
    tmp.rot_mode = rot_mode;
    put_u(&tmp.scale, &scale);
    tmp.name() = name();
    tmp.enabled = enabled;
    CcLight* n;
    if (!tmp.blueprint) {
        n = new CcLight;
        *n = tmp;
        n->room = nullptr;
        n->AttachToRoom(r);
        tmp.ResetMembers();
    } else {
        n = tmp.Clone(r);
    }
    CC_PROBE(LightClone);
    return n;
}
// 0x10006350
void CcLight::GetCameraRelation(CcCamera* c) {
    CC_PROBE(LightGetCameraRelation);
    if (!GetNodeRelation(reinterpret_cast<CcSrtNode*>(c))) return;
    if (pux::cc::nf::lt(cone_inner, kPi)) {  // PUE1 0x10006400: NaN flip
        movn(&cam_dir, &dir, 3);
        rotate_t(&cam_dir.x, relative.m);
    }
}

// 0x10007650: d = the light (relative: PaintRoom's copy of the world
// transform) minus p; nothing when the light is off, n . d < 0 (or NaN) or
// |d| reaches the range.
void CcLight::LitPoint(CcCoord3d& p, CcCoord3d& n, CcColorFlt& c) {
    if (!byte_of(&enabled)) return;
    const X dx = X(relative.t.x) - p.x, dy = X(relative.t.y) - p.y, dz = X(relative.t.z) - p.z;
    const X nd = (dz * n.z + dy * n.y) + dx * n.x;
    const float ndf = F(nd);
    if (!(nd >= 0.0f)) return;
    const X s = (dz * dz + dy * dy) + dx * dx;
    const X o = outer;
    if (!pux::cc::nf::lt(s, o * o)) return;  // PUE1 0x10007660: a NaN goes on
    const float df = F(Fp::sqrt(s));
    X f = X(ndf) / df;
    if (bits(outer) != 0x7f7fffffu && X(df) > inner) f = f * ((X(outer) - df) * inv_range);
    // kept: LLVM would compute 1 - f * colour as 1 + (-f) * colour, and the
    // fchs flips the sign of a NaN.
    f = Fp::keep(f * intensity);
    c.r = F((1.0f - f * color.r) * c.r);
    c.g = F((1.0f - f * color.g) * c.g);
    c.b = F((1.0f - f * color.b) * c.b);
}

// 0x10007890: the range and cone factors, the intensity clamped to 1, then
// each object of r's list.
void CcLight::PaintRoom(CcRoom* r, bool shadows_on) {
    CC_PROBE(LightPaintRoom);
    if (!byte_of(&baked) || !byte_of(&enabled)) return;
    GetWorldRelation();
    rel_hash = 0;
    movn(&relative, &world, 14);
    if (intensity > 1.0f) intensity = 1.0f;
    inv_range = F(X(1.0f) / (X(outer) - inner));
    if (pux::cc::nf::lt(cone_outer, kPi)) inv_cone = F(X(1.0f) / (X(cone_outer) - cone_inner));  // PUE1 0x100078c0
    for (CcObject* o = field<Ptr32<CcObject>>(r, 8); o; o = field<Ptr32<CcObject>>(o, 0x104)) PaintObject(o, shadows_on);
}

namespace {
// The shadow test of one sample point (PaintObject): a segment from the
// light to p through the world's BSPs (no portals, no dynamic BSPs). 0: out
// of range (no light at all), 1: lit (no hit, or one within 0.1 of p), 2:
// shadowed.
int shadow_test(PhLine& l, CcLight* L, const float* p) {
    movn(&l.start, &L->world.t, 3);
    movn(&l.end, p, 3);
    {
        const X dx = X(p[0]) - l.start.x, dy = X(p[1]) - l.start.y, dz = X(p[2]) - l.start.z;
        const X s = (dz * dz + dy * dy) + dx * dx;
        const X o = L->outer;
        if (!(o * o > s)) return 0;
    }
    if (!l.GetBspCollision()) return 1;
    if (pux::cc::pue1()) {  // 0x10007a50: y, z and 1 - t rounded, x's step not
        const X ex = X(l.end.x) - l.start.x;
        const float ey = F(X(l.end.y) - l.start.y), ez = F(X(l.end.z) - l.start.z);
        const float k = F(1.0f - X(l.t));
        const X xk = ex * k, yk = X(ey) * k, zk = X(ez) * k;
        const X r = (zk * zk + yk * yk) + xk * xk;
        return pux::cc::nf::lt(r, __builtin_bit_cast(float, 0x3c23d70bu)) ? 1 : 2;
    }
    const X ex = X(l.end.x) - l.start.x, ey = X(l.end.y) - l.start.y;
    const float ez = F(X(l.end.z) - l.start.z);
    const float k = F(1.0f - X(l.t));
    const float xk = F(ex * k);
    const X yk = ey * k, zk = X(ez) * k;
    const X r = (zk * zk + yk * yk) + X(xk) * xk;
    return pux::cc::nf::lt(r, __builtin_bit_cast(float, 0x3c23d70bu)) ? 1 : 2;  // PUE1: a NaN is lit
}
// A new PhLine for PaintObject's shadow tests.
void shadow_line(PhLine& l, CcLight* L) {
    l.dynamic = false;
    l.follow = false;
    l.room = raw(L->room->world);
}
// 1 - x, rounded or not.
inline X one_minus(X x) { return X(1.0f) - x; }
// PUE1's light into one corner's colour (0x10007a50): 1 - (1 - a) d, then 1 - a (1 -
// c), every step rounded but red's (its whole chain unrounded).
void mix_pue1(float* a, const float* d, float* c) {
    a[0] = F(one_minus(one_minus(a[0]) * d[0]));
    c[0] = F(one_minus(one_minus(c[0]) * a[0]));
    for (int k = 1; k < 3; ++k) {
        a[k] = F(one_minus(F(X(F(one_minus(a[k]))) * d[k])));
        c[k] = F(one_minus(F(X(a[k]) * F(one_minus(c[k])))));
    }
}
}  // namespace

// 0x10007a10: frozen objects only. The object's vertices go to world space
// (into its CcObjVertex list), then each polygon of a painted material gets
// a new CcPolyPaint (its old paint, or the material colour, lit by this
// light; see engine-scene.md, "Lights").
void CcLight::PaintObject(CcObject* o, bool shadows_on) {
    CC_PROBE(LightPaintObject);
    if (!byte_of(&o->is_static) || !o->mesh) return;
    o->GetWorldRelation();
    CcMesh* const mesh = o->mesh;
    const float* const w = o->world.m;
    for (int i = 0; i < mesh->nvertices; ++i) {
        const float* v = field<Ptr32<Ptr32<float>>>(mesh, 0x128)[i];
        float* ov = ptr_as<float>(o->vertices[i]);
        if (pux::cc::pue1())  // 0x10007a50: x summed x, z, y
            ov[0] = F(((X(v[0]) * w[0] + X(v[2]) * w[6]) + X(v[1]) * w[3]) + o->world.t.x);
        else
            ov[0] = F(((X(v[2]) * w[6] + X(w[0]) * v[0]) + X(v[1]) * w[3]) + o->world.t.x);
        ov[1] = F(((X(v[2]) * w[7] + X(v[1]) * w[4]) + X(v[0]) * w[1]) + o->world.t.y);
        ov[2] = F(((X(v[2]) * w[8] + X(v[1]) * w[5]) + X(v[0]) * w[2]) + o->world.t.z);
        field<unsigned char>(o->vertices[i], 0x14) = 0;
        field<unsigned char>(o->vertices[i], 0x15) = 0;
    }
    const bool shadowing = byte_of(&shadows) && byte_of(&shadows_on);
    for (int pi = 0; pi < mesh->npolygons; ++pi) {
        CcPolygon* const mp = field<Ptr32<Ptr32<CcPolygon>>>(mesh, 0x124)[pi];
        CcMaterial* const mat = field<Ptr32<CcMaterial>>(mp, 0x14);
        CcPolyVertex V[3];
        if (!mat->unknown_50) continue;
        float a[3], b[3], c[3], nrm[3];
        movn(a, o->vertices[field<int>(mp, 8)], 3);
        movn(b, o->vertices[field<int>(mp, 0xc)], 3);
        movn(c, o->vertices[field<int>(mp, 0x10)], 3);
        {  // the face normal: (c - a) x (b - a), c - a's x and y rounded
            const X e1x = X(b[0]) - a[0], e1y = X(b[1]) - a[1], e1z = X(b[2]) - a[2];
            const float e2x = F(X(c[0]) - a[0]), e2y = F(X(c[1]) - a[1]);
            const X e2z = X(c[2]) - a[2];
            nrm[0] = F(e2y * e1z - e2z * e1y);
            nrm[1] = F(e2z * e1x - e2x * e1z);
            nrm[2] = F(e2x * e1y - e2y * e1x);
            const X l2 = (X(nrm[2]) * nrm[2] + X(nrm[1]) * nrm[1]) + X(nrm[0]) * nrm[0];
            if (pux::cc::nf::ne(l2, X(1.0f))) {  // PUE1 0x10007a50: NaN flips here and below
                const X k = X(1.0f) / Fp::sqrt(l2);
                nrm[0] = F(nrm[0] * k);
                nrm[1] = F(nrm[1] * k);
                nrm[2] = F(k * nrm[2]);
            }
        }
        if (CcPolyPaint* const old = field<Ptr32<CcPolyPaint>>(mp, 0x18)) {  // the corners' colours from the old paint
            old->PaintPolyA(V[0], V[1], V[2]);
            ::operator delete(field<Ptr32<CcPolyPaint>>(mp, 0x18));
            field<Ptr32<CcPolyPaint>>(mp, 0x18) = nullptr;
        } else {  // else the material's
            V[2].gt.a = fpu(mat->colors[0]);
            V[1].gt.a = fpu(mat->colors[0]);
            V[0].gt.a = fpu(mat->colors[0]);
            for (int k = 0; k < 3; ++k) {
                put_u(&(&V[2].gt.r)[k], &mat->colors[1 + k]);
                put_u(&(&V[1].gt.r)[k], &mat->colors[1 + k]);
                put_u(&(&V[0].gt.r)[k], &mat->colors[1 + k]);
            }
        }
        const float* const D = mat->colors + 4;  // the diffuse factors
        if (!byte_of(&mat->flag)) {  // flat: one sample at the centroid
            float acc[3] = {1.0f, 1.0f, 1.0f};
            float P[3];
            if (pux::cc::pue1()) {  // y and z's sums rounded, x's not
                const X third = __builtin_bit_cast(float, 0x3eaaaaabu);
                const float sy = F(X(F(X(b[1]) + a[1])) + c[1]);
                const float sz = F(X(F(X(b[2]) + a[2])) + c[2]);
                P[0] = F(((X(b[0]) + a[0]) + c[0]) * third);
                P[1] = F(X(sy) * third);
                P[2] = F(X(sz) * third);
            } else {
                const float sz = F(X(b[2]) + a[2]);
                const float sx = F((X(b[0]) + a[0]) + c[0]);
                const X sy = (X(b[1]) + a[1]) + c[1];
                const X third = __builtin_bit_cast(float, 0x3eaaaaabu);
                P[0] = F(sx * third);
                P[1] = F(sy * third);
                P[2] = F((X(sz) + c[2]) * third);
            }
            int lit = 1;
            if (shadowing) {
                PhLine l;
                shadow_line(l, this);
                lit = shadow_test(l, this, P);
            }
            if (lit == 1) LitPoint(*reinterpret_cast<CcCoord3d*>(P), *reinterpret_cast<CcCoord3d*>(nrm), *reinterpret_cast<CcColorFlt*>(acc));
            if (pux::cc::pue1()) {
                float* const C = &V[0].gt.r;
                mix_pue1(acc, D, C);
                for (int k = 0; k < 3; ++k)
                    if (C[k] > 1.0f) C[k] = 1.0f;
                for (int k = 0; k < 3; ++k)
                    if (pux::cc::nf::lt(C[k], 0.0f)) C[k] = 0.0f;
            } else {
                const X t0 = one_minus(acc[0]), t1 = one_minus(acc[1]);
                acc[2] = F(one_minus(acc[2]));
                acc[0] = F(t0 * D[0]);
                const X u1 = t1 * D[1], u2 = X(acc[2]) * D[2];
                acc[0] = F(one_minus(acc[0]));
                acc[1] = F(one_minus(u1));
                const X wb = one_minus(u2);
                float* const C = &V[0].gt.r;
                const X p0 = one_minus(C[0]), p1 = one_minus(C[1]);
                C[2] = F(one_minus(C[2]));
                C[0] = F(acc[0] * p0);
                const X gp = acc[1] * p1;
                C[2] = F(wb * C[2]);
                C[0] = F(one_minus(C[0]));
                C[1] = F(one_minus(gp));
                C[2] = F(one_minus(C[2]));
                for (int k = 0; k < 3; ++k)
                    if (C[k] > 1.0f) C[k] = 1.0f;
                for (int k = 0; k < 3; ++k)
                    if (pux::cc::nf::lt(C[k], 0.0f)) C[k] = 0.0f;
            }
            field<Ptr32<CcPolyPaint>>(mp, 0x18) = new CcPolyPaintFlat(*reinterpret_cast<CcColorFlt*>(&V[0].gt.r));
            continue;
        }
        // Gouraud: the three corners, each with its own accumulator.
        float acc[3][3] = {{1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};
        const float* const P[3] = {a, b, c};
        const int kind = mat->unknown_50;
        if (kind == 1 || kind == 2) {
            float vn[3][3];
            const float* N[3] = {nrm, nrm, nrm};
            if (kind == 1) {  // the mesh vertex normals into world space (rotation x scale x 1/scale^2)
                for (int k = 0; k < 3; ++k) {
                    float* q = vn[k];
                    q[0] = q[1] = q[2] = 0;
                    const float* const src = field<Ptr32<float>>(field<Ptr32<Ptr32<float>>>(mesh, 0x128)[field<int>(mp, 8 + 4 * k)], 0x10);
                    N[k] = q;
                    if (!src) continue;
                    movn(q, src, 3);
                    const X y = (X(q[2]) * w[7] + X(q[1]) * w[4]) + X(q[0]) * w[1];
                    const X z = (X(q[2]) * w[8] + X(q[1]) * w[5]) + X(q[0]) * w[2];
                    const X s = X(o->world.inv_scale2) * o->world.scale;
                    const X x = (X(q[2]) * w[6] + X(q[1]) * w[3]) + X(q[0]) * w[0];
                    if (pux::cc::pue1()) {  // the scale and z's sum rounded
                        const float sf = F(s), zf = F(z);
                        q[0] = F(x * sf);
                        q[1] = F(X(sf) * y);
                        q[2] = F(X(sf) * zf);
                        continue;
                    }
                    q[0] = F(x * s);
                    q[1] = F(s * y);
                    q[2] = F(s * z);
                }
            }
            if (shadowing) {
                PhLine l;
                shadow_line(l, this);
                for (int k = 0; k < 3; ++k)
                    if (shadow_test(l, this, P[k]) == 1)
                        LitPoint(*reinterpret_cast<CcCoord3d*>(const_cast<float*>(P[k])),
                                 *reinterpret_cast<CcCoord3d*>(const_cast<float*>(N[k])), *reinterpret_cast<CcColorFlt*>(acc[k]));
            } else {
                for (int k = 0; k < 3; ++k)
                    LitPoint(*reinterpret_cast<CcCoord3d*>(const_cast<float*>(P[k])),
                             *reinterpret_cast<CcCoord3d*>(const_cast<float*>(N[k])), *reinterpret_cast<CcColorFlt*>(acc[k]));
            }
        }
        if (pux::cc::pue1()) {
            float* const Cs[3] = {&V[0].gt.r, &V[1].gt.r, &V[2].gt.r};
            for (int j = 0; j < 3; ++j) {
                float* const C = Cs[j];
                if (j == 0) mix_pue1(acc[0], D, C);
                else
                    for (int k = 0; k < 3; ++k) {
                        acc[j][k] = F(one_minus(F(X(F(one_minus(acc[j][k]))) * D[k])));
                        C[k] = F(one_minus(F(X(acc[j][k]) * F(one_minus(C[k])))));
                    }
            }
            for (float* C : Cs) {
                for (int k = 0; k < 3; ++k)
                    if (C[k] > 1.0f) C[k] = 1.0f;
                for (int k = 0; k < 3; ++k)
                    if (pux::cc::nf::lt(C[k], 0.0f)) C[k] = 0.0f;
            }
        } else {  // into the corners' colours, each value rounded where the original stores it
            float* const C0 = &V[0].gt.r;
            float* const C1 = &V[1].gt.r;
            float* const C2 = &V[2].gt.r;
            float* const A0 = acc[0];
            float* const A1 = acc[1];
            float* const A2 = acc[2];
            const X t1 = one_minus(A0[0]), t2 = one_minus(A0[1]);
            A0[2] = F(one_minus(A0[2]));
            for (int k = 0; k < 3; ++k) A1[k] = F(one_minus(A1[k]));
            for (int k = 0; k < 3; ++k) A2[k] = F(one_minus(A2[k]));
            A0[0] = F(t1 * D[0]);
            const X u2 = t2 * D[1], u3 = X(A0[2]) * D[2];
            for (int k = 0; k < 3; ++k) A1[k] = F(A1[k] * X(D[k]));
            for (int k = 0; k < 3; ++k) A2[k] = F(A2[k] * X(D[k]));
            A0[0] = F(one_minus(A0[0]));
            A0[1] = F(one_minus(u2));
            const X w0 = one_minus(u3);
            const X q1 = one_minus(A1[0]);
            A1[1] = F(one_minus(A1[1]));
            A1[2] = F(one_minus(A1[2]));
            for (int k = 0; k < 3; ++k) A2[k] = F(one_minus(A2[k]));
            const X p1 = one_minus(C0[0]), p2 = one_minus(C0[1]);
            C0[2] = F(one_minus(C0[2]));
            for (int k = 0; k < 3; ++k) C1[k] = F(one_minus(C1[k]));
            for (int k = 0; k < 3; ++k) C2[k] = F(one_minus(C2[k]));
            C0[0] = F(A0[0] * p1);
            C0[1] = F(A0[1] * p2);
            C0[2] = F(w0 * C0[2]);
            const X x1 = q1 * C1[0], x2 = X(A1[1]) * C1[1];
            C1[2] = F(A1[2] * X(C1[2]));
            for (int k = 0; k < 3; ++k) C2[k] = F(A2[k] * X(C2[k]));
            for (int k = 0; k < 3; ++k) C0[k] = F(one_minus(C0[k]));
            C1[0] = F(one_minus(x1));
            C1[1] = F(one_minus(x2));
            C1[2] = F(one_minus(C1[2]));
            for (int k = 0; k < 3; ++k) C2[k] = F(one_minus(C2[k]));
            float* const Cs[3] = {C0, C1, C2};
            for (float* C : Cs) {
                for (int k = 0; k < 3; ++k)
                    if (C[k] > 1.0f) C[k] = 1.0f;
                for (int k = 0; k < 3; ++k)
                    if (pux::cc::nf::lt(C[k], 0.0f)) C[k] = 0.0f;
            }
        }
        field<Ptr32<CcPolyPaint>>(mp, 0x18) = new CcPolyPaintTriF(*reinterpret_cast<CcColorFltA*>(&V[0].gt.r),
                                                            *reinterpret_cast<CcColorFltA*>(&V[1].gt.r),
                                                            *reinterpret_cast<CcColorFltA*>(&V[2].gt.r));
    }
}

// 0x10005ab0: the result stays in ST(0) unrounded, as the original's: 1 for an
// infinite range (+0x148 = FLT_MAX) or a distance not beyond +0x144 (or NaN),
// else (range - d) * +0x110.
#ifdef CC_PORTABLE
float CcLight::GetAttenuationAtDist(float d) {
    if (__builtin_bit_cast(unsigned, field<float>(this, 0x148)) == 0x7f7fffffu) return 1.0f;
    if (!(d > field<float>(this, 0x144))) return 1.0f;
    return (field<float>(this, 0x148) - d) * field<float>(this, 0x110);
}
#else
__asm__(R"(
    .intel_syntax noprefix
    .text
    .globl "?GetAttenuationAtDist@CcLight@@UAEMM@Z"
"?GetAttenuationAtDist@CcLight@@UAEMM@Z":
    cmp dword ptr [ecx + 0x148], 0x7f7fffff
    je 1f
    fld dword ptr [esp + 4]
    fcomp dword ptr [ecx + 0x144]
    fnstsw ax
    and eax, 0x4100
    jne 1f
    fld dword ptr [ecx + 0x148]
    fsub dword ptr [esp + 4]
    fmul dword ptr [ecx + 0x110]
    ret 4
1:
    fld1
    ret 4
    .att_syntax prefix
)");
#endif
