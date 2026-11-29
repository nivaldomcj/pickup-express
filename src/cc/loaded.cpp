// Cc.dll's CcLoadableEntity, CcLoadedEntity and its records, CcLoadedScene,
// CcBlueprint and CcObjectContainer (loaded.h), following the original code
// (docs/cc-replacement.md, "Step 4.4.2"). Addresses below are the original
// Cc.dll's. Meshes, objects, materials, lights and sprites are reached through
// their exports and fixed field offsets (written when they were still the
// original's).
#include "loaded.h"

#include "ccstring.h"
#include "ph.h"
#include "probe.h"
#include "runtime.h"
#include "srtnode.h"
#include "room.h"
#include "sprite.h"

extern "C" {
char* __cdecl _strdup(const char* s);
void __cdecl free(void* p);
// Ours, by name (object.cpp, light.cpp, mesh.cpp).
void __thiscall cc_object_ctor(void* self) __asm__("??0CcObject@@QAE@XZ");
void __thiscall cc_object_dtor(void* self) __asm__("??1CcObject@@UAE@XZ");
int __thiscall cc_object_set_mesh(void* self, CcMesh* m) __asm__("?SetMesh@CcObject@@QAEHPAVCcMesh@@@Z");
void* __thiscall cc_object_add_to_room(void* self, CcRoom* r) __asm__("?AddToRoom@CcObject@@QAEPAV1@PAVCcRoom@@@Z");
void* __thiscall cc_light_clone(CcLight* self, CcRoom* r) __asm__("?Clone@CcLight@@QAEPAV1@PAVCcRoom@@@Z");
bool __thiscall cc_material_eq(CcMaterial* self, CcMaterial* b) __asm__("??8CcMaterial@@QAE_NAAV0@@Z");
void __thiscall cc_material_dtor(CcMaterial* self) __asm__("??1CcMaterial@@QAE@XZ");
// Ours (sprite.cpp).
extern const void* const cc_sprite_vftable[] __asm__("??_7CcSprite@@6B@");
}

namespace {

inline char* at(void* p, unsigned off) { return static_cast<char*>(p) + off; }
template <class T>
inline T& field(void* p, unsigned off) {
    return *reinterpret_cast<T*>(at(p, off));
}
template <class T>
inline void keep_store(Ptr32<T>& f, T* v) {  // kept even when the object is freed right after
    store_volatile(f, v);
}
inline void mov32(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}

// The entity a record belongs to: its CcLoadableEntity minus the offset.
template <class T>
T* owner_of(CcLoadedEntity* e, unsigned off) {
    if (!e || !e->owner) return nullptr;
    return reinterpret_cast<T*>(at(e->owner, 0u - off));
}

}  // namespace

// ---- CcLoadableEntity (4) ------------------------------------------------------------

CcLoadableEntity::CcLoadableEntity() : entity(nullptr) { CC_PROBE(LoadableCtor); }  // 0x100483d0
// 0x1001cbd0: the record unlinked from its list, its owner pointer cleared, deleted.
CcLoadableEntity::~CcLoadableEntity() {
    CC_PROBE(LoadableDtor);
    if (CcLoadedEntity* e = entity) {
        e->~CcLoadedEntity();
        ::operator delete(e);
    }
}
CcLoadableEntity& CcLoadableEntity::operator=(const CcLoadableEntity& b) {  // 0x10020750
    CC_PROBE(LoadableAssign);
    entity = b.entity;
    return *this;
}

// ---- CcLoadedEntity (0x18) --------------------------------------------------------------

CcLoadedEntity::CcLoadedEntity() : prev(nullptr), head(nullptr), owner(nullptr), name(nullptr), next(nullptr) {
    CC_PROBE(LoadedEntityCtor);  // 0x1001d9c0: the reference is left as it was
}
// 0x1001d9e0 (and 0x1000c550, every record's destructor)
CcLoadedEntity::~CcLoadedEntity() {
    CC_PROBE(LoadedEntityDtor);
    if (head) {
        if (next) next->prev = prev;
        if (prev) prev->next = next;
        else *head = next;
    }
    if (owner) owner->entity = nullptr;
}
CcLoadedEntity& CcLoadedEntity::operator=(const CcLoadedEntity& b) {  // 0x10005a90
    CC_PROBE(LoadedEntityAssign);
    for (int i = 0; i < 6; ++i) mov32(reinterpret_cast<unsigned*>(this) + i, reinterpret_cast<const unsigned*>(&b) + i);
    return *this;
}
void CcLoadedEntity::Link(Ptr32<CcLoadedEntity>* h) {  // 0x1001da20: at the head
    CC_PROBE(LoadedEntityLink);
    head = h;
    next = *h;
    if (next) next->prev = this;
    prev = nullptr;
    *h = this;
}

// ---- the records -------------------------------------------------------------------------

namespace {
// The common constructor body (0x1001daa0 and the others): the entity's
// previous record deleted (not for materials), this one put in its place and
// at the head of the scene's list.
void attach(CcLoadedEntity* e, CcLoadableEntity* owner, CcName* name, Ptr32<CcLoadedEntity>* list, bool replace) {
    e->owner = owner;
    if (replace && owner->entity) {
        CcLoadedEntity* old = owner->entity;
        // inlined ~CcLoadableEntity of the old record
        if (old->head) {
            if (old->next) old->next->prev = old->prev;
            if (old->prev) old->prev->next = old->next;
            else *old->head = old->next;
        }
        if (old->owner) old->owner->entity = nullptr;
        ::operator delete(old);
    }
    e->owner->entity = e;
    e->name = name;
    e->head = list;
    e->next = *list;
    if (e->next) e->next->prev = e;
    e->prev = nullptr;
    *list = e;
}
template <class T>
CcLoadableEntity* base_of(T* p, unsigned off) {  // null stays null (a base conversion)
    return p ? reinterpret_cast<CcLoadableEntity*>(at(p, off)) : nullptr;
}
}  // namespace

// 0x1001da40: the name at material + 0x2c (computed even for a null material).
CcLoadedMaterial::CcLoadedMaterial(CcLoadedScene* s, CcMaterial* m, int ref) {
    CC_PROBE(LoadedMaterialCtor);
    reference = ref;
    attach(this, base_of(m, 0x10), reinterpret_cast<CcName*>(at(m, 0x2c)), &s->materials, false);
}
CcLoadedMesh::CcLoadedMesh(CcLoadedScene* s, CcMesh* m, int ref) {  // 0x1001daa0
    CC_PROBE(LoadedMeshCtor);
    reference = ref;
    attach(this, base_of(m, 0x100), reinterpret_cast<CcName*>(at(m, 0xf8)), &s->meshes, true);
}
CcLoadedObject::CcLoadedObject(CcLoadedScene* s, CcObject* o, int ref) {  // 0x1001db40
    CC_PROBE(LoadedObjectCtor);
    reference = ref;
    attach(this, base_of(o, 0x100), reinterpret_cast<CcName*>(at(o, 0xf8)), &s->objects, true);
}
CcLoadedRoom::CcLoadedRoom(CcLoadedScene* s, CcRoom* r, int ref) {  // 0x1001dbe0
    CC_PROBE(LoadedRoomCtor);
    reference = ref;
    attach(this, base_of(r, 0x20), reinterpret_cast<CcName*>(at(r, 0x48)), &s->rooms, true);
}
CcLoadedNull::CcLoadedNull(CcLoadedScene* s, CcNull* n, int ref) {  // 0x1001dc80
    CC_PROBE(LoadedNullCtor);
    reference = ref;
    attach(this, base_of(n, 0x100), reinterpret_cast<CcName*>(at(n, 0xf8)), &s->nulls, true);
}
CcLoadedLight::CcLoadedLight(CcLoadedScene* s, CcLight* l, int ref) {  // 0x1001dd20
    CC_PROBE(LoadedLightCtor);
    reference = ref;
    attach(this, base_of(l, 0x100), reinterpret_cast<CcName*>(at(l, 0xf8)), &s->lights, true);
}
// 0x1001ddc0: the name from the blueprint's node (after the old record went).
CcLoadedBlueprint::CcLoadedBlueprint(CcLoadedScene* s, CcBlueprint* b, int ref) {
    CC_PROBE(LoadedBlueprintCtor);
    reference = ref;
    CcLoadableEntity* o = base_of(b, 4);
    owner = o;
    if (CcLoadedEntity* old = o->entity) {
        if (old->head) {
            if (old->next) old->next->prev = old->prev;
            if (old->prev) old->prev->next = old->next;
            else *old->head = old->next;
        }
        if (old->owner) old->owner->entity = nullptr;
        ::operator delete(old);
    }
    owner->entity = this;
    name = b->GetName();
    head = &s->blueprints;
    next = *head;
    if (next) next->prev = this;
    prev = nullptr;
    *head = this;
}
CcLoadedMaterial::~CcLoadedMaterial() { CC_PROBE(LoadedMaterialDtor); }
CcLoadedMesh::~CcLoadedMesh() { CC_PROBE(LoadedMeshDtor); }
CcLoadedObject::~CcLoadedObject() { CC_PROBE(LoadedObjectDtor); }
CcLoadedRoom::~CcLoadedRoom() { CC_PROBE(LoadedRoomDtor); }
CcLoadedNull::~CcLoadedNull() { CC_PROBE(LoadedNullDtor); }
CcLoadedLight::~CcLoadedLight() { CC_PROBE(LoadedLightDtor); }
CcLoadedBlueprint::~CcLoadedBlueprint() { CC_PROBE(LoadedBlueprintDtor); }
#define CC_RECORD_ASSIGN(T, id)                    \
    T& T::operator=(const T& b) {                  \
        CC_PROBE(id);                              \
        CcLoadedEntity::operator=(b);              \
        return *this;                              \
    }
CC_RECORD_ASSIGN(CcLoadedMaterial, LoadedMaterialAssign)
CC_RECORD_ASSIGN(CcLoadedMesh, LoadedMeshAssign)
CC_RECORD_ASSIGN(CcLoadedObject, LoadedObjectAssign)
CC_RECORD_ASSIGN(CcLoadedRoom, LoadedRoomAssign)
CC_RECORD_ASSIGN(CcLoadedNull, LoadedNullAssign)
CC_RECORD_ASSIGN(CcLoadedLight, LoadedLightAssign)
CC_RECORD_ASSIGN(CcLoadedBlueprint, LoadedBlueprintAssign)
#undef CC_RECORD_ASSIGN

// ---- CcLoadedScene (0x2c) ------------------------------------------------------------------

// 0x1001cc60: at the head of the world's list (world + 0x78).
CcLoadedScene::CcLoadedScene(CcWorld* w, char* n) {
    CC_PROBE(LoadedSceneCtor);
    world = w;
    CcLoadedScene*& list = field<CcLoadedScene*>(w, 0x78);
    next = list;
    if (next) next->prev = this;
    prev = nullptr;
    field<CcLoadedScene*>(world, 0x78) = this;
    name = _strdup(n);
    objects = meshes = materials = rooms = nulls = lights = blueprints = nullptr;
}
// 0x1001ccb0: out of the world's list, the name freed, then every record
// (objects, meshes, lights, nulls, materials, rooms, blueprints).
CcLoadedScene::~CcLoadedScene() {
    CC_PROBE(LoadedSceneDtor);
    if (next) next->prev = prev;
    if (!prev) field<CcLoadedScene*>(world, 0x78) = next;
    else prev->next = next;
    if (name) free(name);
    Ptr32<CcLoadedEntity>* const lists[7] = {&objects, &meshes, &lights, &nulls, &materials, &rooms, &blueprints};
    for (Ptr32<CcLoadedEntity>* l : lists)
        while (CcLoadedEntity* e = *l) {
            e->~CcLoadedEntity();
            ::operator delete(e);
        }
}
CcLoadedScene& CcLoadedScene::operator=(const CcLoadedScene& b) {  // 0x10001990
    CC_PROBE(LoadedSceneAssign);
    for (int i = 0; i < 11; ++i) mov32(reinterpret_cast<unsigned*>(this) + i, reinterpret_cast<const unsigned*>(&b) + i);
    return *this;
}

namespace {
inline CcMaterial* next_material(CcMaterial* m) {  // the material after m in its scene's list
    CcLoadedEntity* e = field<CcLoadableEntity>(m, 0x10).entity->next;
    return owner_of<CcMaterial>(e, 0x10);
}
}  // namespace

// 0x1001cea0. Every material's name is freed (CcName::Free); each later
// material equal to it is replaced by it in the meshes' polygons
// (polygon + 0x14 in the list at mesh + 0x11c) and the lights (+0x130), and
// deleted. A first walk over the list and a last one (GetNextMaterial) do
// nothing.
void CcLoadedScene::OptimizeMaterials() {
    CC_PROBE(LoadedSceneOptimizeMaterials);
    if (materials && materials->owner)
        for (CcMaterial* m = owner_of<CcMaterial>(materials, 0x10); m;) m = next_material(m);
    CcMaterial* a = materials ? owner_of<CcMaterial>(materials, 0x10) : nullptr;
    while (a) {
        reinterpret_cast<CcName*>(at(a, 0x2c))->Free();
        CcMaterial* b = next_material(a);
        while (b) {
            CcLoadedEntity* e = b ? field<CcLoadableEntity>(b, 0x10).entity->next : materials;
            CcMaterial* c = owner_of<CcMaterial>(e, 0x10);
            if (cc_material_eq(a, b)) {
                for (CcMesh* m = owner_of<CcMesh>(meshes, 0x100); m;) {
                    for (void** p = field<void**>(m, 0x11c); p; p = static_cast<void**>(*p))
                        if (p[5] == b) p[5] = a;
                    m = owner_of<CcMesh>(field<CcLoadableEntity>(m, 0x100).entity->next, 0x100);
                }
                for (CcLight* l = owner_of<CcLight>(lights, 0x100); l;) {
                    if (field<CcMaterial*>(l, 0x130) == b) field<CcMaterial*>(l, 0x130) = a;
                    l = owner_of<CcLight>(field<CcLoadableEntity>(l, 0x100).entity->next, 0x100);
                }
                if (b) {
                    cc_material_dtor(b);
                    ::operator delete(b);
                }
            }
            b = c;
        }
        a = next_material(a);
    }
    for (CcMaterial* m = GetNextMaterial(nullptr); m; m = GetNextMaterial(m)) {}
}

// The walks: the entity after p (or the first), through its record.
#define CC_GET_NEXT(T, Fn, list, off, id)                                                   \
    T* CcLoadedScene::Fn(T* p) {                                                            \
        CC_PROBE(id);                                                                       \
        CcLoadedEntity* e = p ? field<CcLoadableEntity>(p, off).entity->next : list;        \
        return owner_of<T>(e, off);                                                         \
    }
CC_GET_NEXT(CcMesh, GetNextMesh, meshes, 0x100, LoadedSceneGetNextMesh)
CC_GET_NEXT(CcObject, GetNextObject, objects, 0x100, LoadedSceneGetNextObject)
CC_GET_NEXT(CcMaterial, GetNextMaterial, materials, 0x10, LoadedSceneGetNextMaterial)
CC_GET_NEXT(CcRoom, GetNextRoom, rooms, 0x20, LoadedSceneGetNextRoom)
CC_GET_NEXT(CcNull, GetNextNull, nulls, 0x100, LoadedSceneGetNextNull)
CC_GET_NEXT(CcLight, GetNextLight, lights, 0x100, LoadedSceneGetNextLight)
CC_GET_NEXT(CcBlueprint, GetNextBlueprint, blueprints, 4, LoadedSceneGetNextBlueprint)
#undef CC_GET_NEXT

// The lookups: the first record with that name (and prefix) or reference.
#define CC_GET_BY(T, Kind, list, off)                                                        \
    T* CcLoadedScene::Get##Kind##ByName(char* s) {                                           \
        CC_PROBE(LoadedSceneGet##Kind##ByName);                                              \
        return owner_of<T>(GetEntityByName(list, s), off);                                   \
    }                                                                                        \
    T* CcLoadedScene::Get##Kind##ByName(char* s, char* pfx) {                                \
        CC_PROBE(LoadedSceneGet##Kind##ByNamePrefix);                                        \
        return owner_of<T>(GetEntityByName(list, s, pfx), off);                              \
    }                                                                                        \
    T* CcLoadedScene::Get##Kind##ByReference(int r) {                                        \
        CC_PROBE(LoadedSceneGet##Kind##ByReference);                                         \
        return owner_of<T>(GetEntityByReference(list, r), off);                              \
    }
CC_GET_BY(CcMesh, Mesh, meshes, 0x100)
CC_GET_BY(CcObject, Object, objects, 0x100)
CC_GET_BY(CcMaterial, Material, materials, 0x10)
CC_GET_BY(CcRoom, Room, rooms, 0x20)
CC_GET_BY(CcNull, Null, nulls, 0x100)
CC_GET_BY(CcLight, Light, lights, 0x100)
CC_GET_BY(CcBlueprint, Blueprint, blueprints, 4)
#undef CC_GET_BY

// 0x1001d710, 0x1001d800, 0x1001d8b0: the first list with a match decides.
CcNamedSrtNode* CcLoadedScene::GetSrtNodeByName(char* s, char* pfx) {
    CC_PROBE(LoadedSceneGetSrtNodeByNamePrefix);
    CcLoadedEntity* const order[4] = {nulls, objects, lights, meshes};
    for (CcLoadedEntity* l : order)
        if (CcLoadedEntity* e = GetEntityByName(l, s, pfx)) return owner_of<CcNamedSrtNode>(e, 0x100);
    return nullptr;
}
CcNamedSrtNode* CcLoadedScene::GetSrtNodeByName(char* s) {
    CC_PROBE(LoadedSceneGetSrtNodeByName);
    CcLoadedEntity* const order[4] = {nulls, objects, lights, meshes};
    for (CcLoadedEntity* l : order)
        if (CcLoadedEntity* e = GetEntityByName(l, s)) return owner_of<CcNamedSrtNode>(e, 0x100);
    return nullptr;
}
CcNamedSrtNode* CcLoadedScene::GetSrtNodeByReference(int r) {
    CC_PROBE(LoadedSceneGetSrtNodeByReference);
    CcLoadedEntity* const order[4] = {nulls, objects, lights, meshes};
    for (CcLoadedEntity* l : order)
        if (CcLoadedEntity* e = GetEntityByReference(l, r)) return owner_of<CcNamedSrtNode>(e, 0x100);
    return nullptr;
}
CcLoadedEntity* CcLoadedScene::GetEntityByName(CcLoadedEntity* e, char* s) {  // 0x1001d930
    CC_PROBE(LoadedSceneGetEntityByName);
    while (e && !e->name->CmpName(s)) e = e->next;
    return e;
}
CcLoadedEntity* CcLoadedScene::GetEntityByName(CcLoadedEntity* e, char* s, char* pfx) {  // 0x1001d960
    CC_PROBE(LoadedSceneGetEntityByNamePrefix);
    while (e && (!e->name->CmpName(s) || !e->name->CmpPrefix(pfx))) e = e->next;
    return e;
}
CcLoadedEntity* CcLoadedScene::GetEntityByReference(CcLoadedEntity* e, int r) {  // 0x1001d9a0
    CC_PROBE(LoadedSceneGetEntityByReference);
    while (e && e->reference != r) e = e->next;
    return e;
}

// ---- CcBlueprint (0x20) --------------------------------------------------------------------

// 0x1001e7c0, 0x1001e810, 0x1001e860: at the head of the world's list (world + 0x5c).
static void blueprint_link(CcBlueprint* b) {
    CcBlueprint*& list = field<CcBlueprint*>(b->world, 0x5c);
    b->next = list;
    if (b->next) b->next->prev = b;
    b->prev = nullptr;
    field<CcBlueprint*>(b->world, 0x5c) = b;
}
CcBlueprint::CcBlueprint(CcMesh* m, CcWorld* w) : world(w), mesh(m), null(nullptr), light(nullptr) {
    CC_PROBE(BlueprintCtorMesh);
    blueprint_link(this);
}
CcBlueprint::CcBlueprint(CcNull* n, CcWorld* w) : world(w), mesh(nullptr), null(n), light(nullptr) {
    CC_PROBE(BlueprintCtorNull);
    blueprint_link(this);
}
CcBlueprint::CcBlueprint(CcLight* l, CcWorld* w) : world(w), mesh(nullptr), null(nullptr), light(l) {
    CC_PROBE(BlueprintCtorLight);
    blueprint_link(this);
}
CcBlueprint::CcBlueprint(const CcBlueprint& b)  // 0x1000a630
    : loadable(b.loadable), next(b.next), prev(b.prev), world(b.world), mesh(b.mesh), null(b.null), light(b.light) {
    CC_PROBE(BlueprintCopyCtor);
}
CcBlueprint& CcBlueprint::operator=(const CcBlueprint& b) {  // 0x1000a680
    CC_PROBE(BlueprintAssign);
    for (int i = 1; i < 8; ++i) mov32(reinterpret_cast<unsigned*>(this) + i, reinterpret_cast<const unsigned*>(&b) + i);
    return *this;
}
// 0x1001e8b0: out of the world's list, then the loaded record (~CcLoadableEntity).
CcBlueprint::~CcBlueprint() {
    CC_PROBE(BlueprintDtor);
    UnLink();
}
void CcBlueprint::Link() {  // 0x1001e8f0
    CC_PROBE(BlueprintLink);
    blueprint_link(this);
}
__attribute__((noinline)) void CcBlueprint::UnLink() {  // 0x1001e910
    CC_PROBE(BlueprintUnLink);
    if (next) next->prev = prev;
    if (prev) prev->next = next;
    else field<CcBlueprint*>(world, 0x5c) = next;
}
void CcBlueprint::Delete() {  // 0x1001e940
    CC_PROBE(BlueprintDelete);
    if (mesh) pux::cc::vdelete(mesh);
    else if (null) pux::cc::vdelete(null);
    else if (light) pux::cc::vdelete(light);
}
CcBlueprint* CcBlueprint::GetFirst() {  // 0x1001e970
    CC_PROBE(BlueprintGetFirst);
    return field<CcBlueprint*>(world, 0x5c);
}
CcBlueprint* CcBlueprint::GetNext() {  // 0x10041a30
    CC_PROBE(BlueprintGetNext);
    return next;
}
CcBlueprint* CcBlueprint::GetPrev() {  // 0x10001520
    CC_PROBE(BlueprintGetPrev);
    return prev;
}
CcMesh* CcBlueprint::GetMesh() {  // 0x1001e980
    CC_PROBE(BlueprintGetMesh);
    return mesh;
}
CcNull* CcBlueprint::GetNull() {  // 0x1001e990
    CC_PROBE(BlueprintGetNull);
    return null;
}
CcLight* CcBlueprint::GetLight() {  // 0x1001e9a0
    CC_PROBE(BlueprintGetLight);
    return light;
}
CcNamedSrtNode* CcBlueprint::GetNode() {  // 0x1001e9b0
    CC_PROBE(BlueprintGetNode);
    if (mesh) return ptr_as<CcNamedSrtNode>(mesh);
    if (null) return null;
    return ptr_as<CcNamedSrtNode>(light);
}
CcName* CcBlueprint::GetName() {  // 0x1001e9d0: the node's name
    CC_PROBE(BlueprintGetName);
    void* n = mesh ? static_cast<void*>(mesh) : null ? static_cast<void*>(null) : static_cast<void*>(light);
    return n ? reinterpret_cast<CcName*>(at(n, 0xf8)) : nullptr;
}
// 0x1001e9f0. A mesh's instance is a new object: a temporary CcObject on the
// stack (the original's class) gets the mesh and is added to the room. With
// recurse, the template's children that have blueprints are instanced too
// and parented to the instance, whose +0xf0 byte is cleared.
CcNamedSrtNode* CcBlueprint::MakeInstance(CcRoom* r, bool recurse) {
    CC_PROBE(BlueprintMakeInstance);
    CcSrtNode* inst = nullptr;
    if (mesh) {
        alignas(4) unsigned char obj[0x16c];
        cc_object_ctor(obj);
        cc_object_set_mesh(obj, mesh);
        inst = static_cast<CcSrtNode*>(cc_object_add_to_room(obj, r));
        cc_object_dtor(obj);
    } else if (null) {
        inst = null->Clone(r);
    } else if (light) {
        inst = static_cast<CcSrtNode*>(cc_light_clone(light, r));
    }
    if (recurse) {
        CcSrtNode* t = mesh ? ptr_as<CcSrtNode>(mesh) : null ? static_cast<CcSrtNode*>(null)
                                                                         : ptr_as<CcSrtNode>(light);
        for (CcSrtNode* c = t->child; c; c = c->next) {
            inst->unknown_f0 = false;
            if (CcBlueprint* b = static_cast<CcNamedSrtNode*>(c)->GetBlueprint()) b->MakeInstance(r, true)->SetParent(inst);
        }
    }
    return static_cast<CcNamedSrtNode*>(inst);
}

// ---- CcObjectContainer (0x1c) --------------------------------------------------------------

CcObjectContainer::CcObjectContainer() {  // 0x1000da70
    CC_PROBE(ObjectContainerCtor);
    for (Ptr32<void>& l : list) l = nullptr;
}
// 0x1000da90. Each object deleted through its vftable leaves its list on its
// own; the sprites (list 4) get ~CcSprite inlined (sprite.cpp): out of
// their room's list (room + 0x14) unless flagged, fields reset, freed.
CcObjectContainer::~CcObjectContainer() {
    CC_PROBE(ObjectContainerDtor);
    for (int k = 1; k < 7; ++k) {
        if (k == 4) {
            // The sprite as words, as the original's inlined destructor writes it; on
            // 64-bit the words after the vtable pointer are kVptrWords later, and the
            // pointer words (prev 0xc, next 0xd, room 0xe) are arena offsets.
            while (unsigned* s = static_cast<unsigned*>(load_volatile(list[4]))) {
                unsigned* const w = s + kVptrWords;  // w[i] = the original's word i (i >= 1)
                set_vptr(s, cc_sprite_vftable);
                if (w[0xe] && !*reinterpret_cast<unsigned char*>(w + 0x13)) {
                    if (w[0xc]) at_off<unsigned>(ptr_from_bits<CcSprite>(w[0xc]), 0x34) = w[0xd];
                    if (w[0xd]) at_off<unsigned>(ptr_from_bits<CcSprite>(w[0xd]), 0x30) = w[0xc];
                    else at_off<unsigned>(ptr_from_bits<CcRoom>(w[0xe]), 0x14) = w[0xc];
                    w[0xe] = 0;
                }
                volatile unsigned* v = w;
                v[9] = 0;
                v[10] = 0;
                v[0xb] = 0;
                v[0x18] = 0;
                v[0x19] = 0x3f800000;
                v[0x1a] = 0;
                v[0x11] = 0x40a00000;
                v[0x12] = 0x40a00000;
                reinterpret_cast<volatile unsigned char*>(w)[0x5d] = 1;
                reinterpret_cast<volatile unsigned char*>(w)[0x4c] = 1;
                reinterpret_cast<volatile unsigned char*>(w)[0x5c] = 0;
                v[0xe] = 0;
                v[0xc] = 0;
                v[0xd] = 0;
                v[0xf] = 0;
                v[0x1f] = 0;
                v[0x10] = 0x40e24630;
                ::operator delete(s);
            }
            continue;
        }
        while (void* p = load_volatile(list[k])) pux::cc::vdelete(p);
    }
}
CcObjectContainer& CcObjectContainer::operator=(const CcObjectContainer& b) {  // 0x10002480
    CC_PROBE(ObjectContainerAssign);
    for (int i = 0; i < 7; ++i) mov32(&list[i], &b.list[i]);
    return *this;
}
