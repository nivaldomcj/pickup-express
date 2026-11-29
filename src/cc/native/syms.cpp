// Native definitions of the export names our classes call each other by
// (ccsyms.h): on the MSVC target they are the exports themselves; here each
// one calls the class's member. Not compiled into the drop-in Cc.dll.
#include <new>

#include "../ccsyms.h"
#include "../gttexture.h"
#include "../light.h"
#include "../loaded.h"
#include "../mesh.h"
#include "../object.h"
#include "../objpoly.h"
#include "../polypaint.h"
#include "../room.h"
#include "../sprite.h"
#include "../srtnode.h"

extern "C" pux::cc::Real cc_object_get_current_radius(CcObject* o);  // object.cpp

namespace {
template <class To, class From>
To bits_as(From v) {
    return __builtin_bit_cast(To, v);
}
}  // namespace

// Friend of the classes whose protected members have export names we call.
struct CcNative {
    static void* blueprint(void* self, CcMesh* m, CcWorld* w) { return new (self) CcBlueprint(m, w); }
    static void* blueprint(void* self, CcNull* n, CcWorld* w) { return new (self) CcBlueprint(n, w); }
    static void* blueprint(void* self, CcLight* l, CcWorld* w) { return new (self) CcBlueprint(l, w); }
    static void detach_from_mesh(CcObject* o) { o->DetachFromMesh(); }
    static void camera_relation(CcProjector* p, CcCamera* c) { p->GetCameraRelation(c); }
    static float put_char(GtFont* f, float x, float y, int c) { return f->PutChar(x, y, c); }
};

extern "C" {

// The destructors are called without the virtual dispatch, as the exports are.
void cc_object_ctor(void* self) { new (self) CcObject; }
void cc_object_dtor(void* self) { static_cast<CcObject*>(self)->CcObject::~CcObject(); }
int cc_object_set_mesh(void* self, CcMesh* m) { return static_cast<CcObject*>(self)->SetMesh(m); }
void* cc_object_add_to_room(void* self, CcRoom* r) { return static_cast<CcObject*>(self)->AddToRoom(r); }
void cc_object_detach_from_mesh(CcObject* o) { CcNative::detach_from_mesh(o); }
pux::cc::Real cc_current_radius(char* o) { return cc_object_get_current_radius(reinterpret_cast<CcObject*>(o)); }
bool cc_world_relation(char* node) { return reinterpret_cast<CcSrtNode*>(node)->GetWorldRelation(); }

void* cc_light_ctor(void* self) { return new (self) CcLight; }
void cc_light_dtor(void* self) { static_cast<CcLight*>(self)->CcLight::~CcLight(); }
CcLight* cc_light_add_to_room(void* self, CcRoom* r) { return static_cast<CcLight*>(self)->AddToRoom(r); }
CcBlueprint* cc_light_make_blueprint(void* self, CcWorld* w) { return static_cast<CcLight*>(self)->MakeBlueprint(w); }
void cc_light_set_light_map(void* self, GtTexture* t) { static_cast<CcLight*>(self)->SetLightMap(t); }
void* cc_light_clone(CcLight* self, CcRoom* r) { return self->Clone(r); }
void cc_light_paint_room(CcLight* l, CcRoom* r, bool rebuild) { l->PaintRoom(r, rebuild); }
void cc_projector_camera_relation(void* p, CcCamera* c) { CcNative::camera_relation(static_cast<CcProjector*>(p), c); }
void cc_projector_dtor(CcProjector* p) { p->~CcProjector(); }
CcLensFlare* cc_lens_flare_create(CcWorld* w, GtTexture* a, GtTexture* b) { return CcLensFlare::Create(w, a, b); }
void cc_lens_flare_dtor(CcLensFlare* l) { l->~CcLensFlare(); }
GtTexture* cc_flare_star(CcLensFlare* f) { return f->GetStarTexture(); }
GtTexture* cc_flare_flare(CcLensFlare* f) { return f->GetFlareTexture(); }

void* cc_blueprint_mesh_ctor(void* self, CcMesh* m, CcWorld* w) { return CcNative::blueprint(self, m, w); }
void* cc_blueprint_ctor(void* self, CcNull* n, CcWorld* w) { return CcNative::blueprint(self, n, w); }
void* cc_blueprint_light_ctor(void* self, CcLight* l, CcWorld* w) { return CcNative::blueprint(self, l, w); }

bool cc_material_eq(CcMaterial* self, CcMaterial* b) { return *self == *b; }
void cc_material_dtor(CcMaterial* self) { self->~CcMaterial(); }

int cc_portal_type(CcObjPolygon* p) { return static_cast<int>(p->GetPortalType()); }
CcRoom* cc_portal_room(CcObjPolygon* p) { return p->GetPortalRoom(); }
bool cc_object_visible(CcObjPolygon* p) { return p->GetObjectVisible(); }

void cc_temp_sprite_dtor(CcTempSprite* s) { s->~CcTempSprite(); }

void* cc_paint_flat_ctor(void* self, float* c) { return new (self) CcPolyPaintFlat(*reinterpret_cast<CcColorFlt*>(c)); }
void* cc_paint_tri_ctor(void* self, float* a, float* b, float* c) {
    return new (self) CcPolyPaintTri(*reinterpret_cast<CcColorFlt*>(a), *reinterpret_cast<CcColorFlt*>(b), *reinterpret_cast<CcColorFlt*>(c));
}
void* cc_paint_trif_ctor(void* self, float* a, float* b, float* c) {
    return new (self) CcPolyPaintTriF(*reinterpret_cast<CcColorFlt*>(a), *reinterpret_cast<CcColorFlt*>(b), *reinterpret_cast<CcColorFlt*>(c));
}

// The format is expanded here and passed on whole ("%s"): the member is variadic too.
GtTextureReference* cc_load_texture(GtTextureGroup* g, char* fmt, ...) {
    char buf[1024];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    __builtin_vsnprintf(buf, sizeof buf, fmt, ap);
    __builtin_va_end(ap);
    char pct_s[] = "%s";
    return g->LoadTexture(pct_s, buf);
}
GtTexture* cc_texture_of(GtTextureReference* r) { return r->GetTexture(); }
char* cc_texture_name(GtTexture* t) { return t->GetName(); }
void gtfont_print(GtFont* f, unsigned x, unsigned y, char* s) { f->Print(bits_as<float>(x), bits_as<float>(y), s); }
float gtfont_put_char(GtFont* f, float x, unsigned y, int c) { return CcNative::put_char(f, x, bits_as<float>(y), c); }

}  // extern "C"
