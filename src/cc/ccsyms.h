// Calls between our own classes made through the original's export names.
//
// Where the original called another class's out-of-line function, we call it
// by its export name (an __asm__ label on the MSVC target), without the
// class's header and without the compiler inlining it: the drop-in Cc.dll
// keeps the original's calls. On other targets the names are plain C
// functions that native/syms.cpp defines on the classes, and the vftables are
// the Itanium ones (native/vtables.cpp).
#pragma once

#include "ccabi.h"
#include "ccmath_impl.h"  // pux::cc::Real

class CcBlueprint;
class CcCamera;
class CcLensFlare;
class CcLight;
class CcMaterial;
class CcMesh;
class CcNull;
class CcObjPolygon;
class CcObject;
class CcProjector;
class CcRoom;
class CcTempSprite;
class CcWorld;
class GtFont;
class GtTexture;
class GtTextureGroup;
class GtTextureReference;


extern "C" {

// CcObject (object.cpp, loaded.cpp)
void __thiscall cc_object_ctor(void* self) CC_MSVC_NAME("??0CcObject@@QAE@XZ");
void __thiscall cc_object_dtor(void* self) CC_MSVC_NAME("??1CcObject@@UAE@XZ");
int __thiscall cc_object_set_mesh(void* self, CcMesh* m) CC_MSVC_NAME("?SetMesh@CcObject@@QAEHPAVCcMesh@@@Z");
void* __thiscall cc_object_add_to_room(void* self, CcRoom* r) CC_MSVC_NAME("?AddToRoom@CcObject@@QAEPAV1@PAVCcRoom@@@Z");
void __thiscall cc_object_detach_from_mesh(CcObject* o) CC_MSVC_NAME("?DetachFromMesh@CcObject@@IAEXXZ");
pux::cc::Real __thiscall cc_current_radius(char* o) CC_MSVC_NAME("?GetCurrentRadius@CcObject@@QAEMXZ");
bool __thiscall cc_world_relation(char* node) CC_MSVC_NAME("?GetWorldRelation@CcSrtNode@@QAE_NXZ");

// CcLight, CcProjector, CcLensFlare (light.cpp, projector.cpp, lens.cpp)
void* __thiscall cc_light_ctor(void* self) CC_MSVC_NAME("??0CcLight@@QAE@XZ");
void __thiscall cc_light_dtor(void* self) CC_MSVC_NAME("??1CcLight@@UAE@XZ");
CcLight* __thiscall cc_light_add_to_room(void* self, CcRoom* r) CC_MSVC_NAME("?AddToRoom@CcLight@@QAEPAV1@PAVCcRoom@@@Z");
CcBlueprint* __thiscall cc_light_make_blueprint(void* self, CcWorld* w)
    CC_MSVC_NAME("?MakeBlueprint@CcLight@@QAEPAVCcBlueprint@@PAVCcWorld@@@Z");
void __thiscall cc_light_set_light_map(void* self, GtTexture* t) CC_MSVC_NAME("?SetLightMap@CcLight@@QAEXPAVGtTexture@@@Z");
void* __thiscall cc_light_clone(CcLight* self, CcRoom* r) CC_MSVC_NAME("?Clone@CcLight@@QAEPAV1@PAVCcRoom@@@Z");
void __thiscall cc_light_paint_room(CcLight* l, CcRoom* r, bool rebuild) CC_MSVC_NAME("?PaintRoom@CcLight@@QAEXPAVCcRoom@@_N@Z");
void __thiscall cc_projector_camera_relation(void* p, CcCamera* c)
    CC_MSVC_NAME("?GetCameraRelation@CcProjector@@IAEXPAVCcCamera@@@Z");
void __thiscall cc_projector_dtor(CcProjector* p) CC_MSVC_NAME("??1CcProjector@@QAE@XZ");
CcLensFlare* __cdecl cc_lens_flare_create(CcWorld* w, GtTexture* a, GtTexture* b)
    CC_MSVC_NAME("?Create@CcLensFlare@@SAPAV1@PAVCcWorld@@PAVGtTexture@@1@Z");
void __thiscall cc_lens_flare_dtor(CcLensFlare* l) CC_MSVC_NAME("??1CcLensFlare@@QAE@XZ");
GtTexture* __thiscall cc_flare_star(CcLensFlare* f) CC_MSVC_NAME("?GetStarTexture@CcLensFlare@@QAEPAVGtTexture@@XZ");
GtTexture* __thiscall cc_flare_flare(CcLensFlare* f) CC_MSVC_NAME("?GetFlareTexture@CcLensFlare@@QAEPAVGtTexture@@XZ");

// CcBlueprint (loaded.cpp): one constructor per node type; the mesh one is
// called from three files.
void* __thiscall cc_blueprint_mesh_ctor(void* self, CcMesh* m, CcWorld* w)
    CC_MSVC_NAME("??0CcBlueprint@@IAE@PAVCcMesh@@PAVCcWorld@@@Z");
void* __thiscall cc_blueprint_ctor(void* self, CcNull* n, CcWorld* w) CC_MSVC_NAME("??0CcBlueprint@@IAE@PAVCcNull@@PAVCcWorld@@@Z");
void* __thiscall cc_blueprint_light_ctor(void* self, CcLight* l, CcWorld* w)
    CC_MSVC_NAME("??0CcBlueprint@@IAE@PAVCcLight@@PAVCcWorld@@@Z");

// CcMaterial (mesh.cpp)
bool __thiscall cc_material_eq(CcMaterial* self, CcMaterial* b) CC_MSVC_NAME("??8CcMaterial@@QAE_NAAV0@@Z");
void __thiscall cc_material_dtor(CcMaterial* self) CC_MSVC_NAME("??1CcMaterial@@QAE@XZ");

// CcObjPolygon (objpoly.cpp)
int __thiscall cc_portal_type(CcObjPolygon* p) CC_MSVC_NAME("?GetPortalType@CcObjPolygon@@QAE?AW4CC_PORTALTYPE@@XZ");
CcRoom* __thiscall cc_portal_room(CcObjPolygon* p) CC_MSVC_NAME("?GetPortalRoom@CcObjPolygon@@QAEPAVCcRoom@@XZ");
bool __thiscall cc_object_visible(CcObjPolygon* p) CC_MSVC_NAME("?GetObjectVisible@CcObjPolygon@@QAE_NXZ");

// CcTempSprite (sprite.cpp)
void __thiscall cc_temp_sprite_dtor(CcTempSprite* s) CC_MSVC_NAME("??1CcTempSprite@@QAE@XZ");

// CcPolyPaint* (polypaint.cpp); a CcColorFlt is three floats.
void* __thiscall cc_paint_flat_ctor(void* self, float* c) CC_MSVC_NAME("??0CcPolyPaintFlat@@QAE@AAVCcColorFlt@@@Z");
void* __thiscall cc_paint_tri_ctor(void* self, float* a, float* b, float* c) CC_MSVC_NAME("??0CcPolyPaintTri@@QAE@AAVCcColorFlt@@00@Z");
void* __thiscall cc_paint_trif_ctor(void* self, float* a, float* b, float* c)
    CC_MSVC_NAME("??0CcPolyPaintTriF@@QAE@AAVCcColorFlt@@00@Z");

// Textures and fonts (gttexture.cpp, gtfont.cpp). Print and PutChar take
// their floats as 32-bit words, as they sit on the x86 stack.
GtTextureReference* __cdecl cc_load_texture(GtTextureGroup* g, char* fmt, ...)
    CC_MSVC_NAME("?LoadTexture@GtTextureGroup@@QAAPAVGtTextureReference@@PADZZ");
GtTexture* __thiscall cc_texture_of(GtTextureReference* r) CC_MSVC_NAME("?GetTexture@GtTextureReference@@QAEPAVGtTexture@@XZ");
char* __thiscall cc_texture_name(GtTexture* t) CC_MSVC_NAME("?GetName@GtTexture@@QAEPADXZ");
void __thiscall gtfont_print(GtFont* f, unsigned x, unsigned y, char* s) CC_MSVC_NAME("?Print@GtFont@@QAEXMMPAD@Z");
float __thiscall gtfont_put_char(GtFont* f, float x, unsigned y, int c) CC_MSVC_NAME("?PutChar@GtFont@@IAEMMMH@Z");

// The vftables of objects built word by word.
#if CC_MSVC_ABI
extern const void* const cc_sprite_vftable[] __asm__("??_7CcSprite@@6B@");
extern const void* const cc_objpolygon_vftable[] __asm__("??_7CcObjPolygon@@6B@");
extern const void* const cc_projector_poly_vftable[] __asm__("??_7CcProjectorPoly@@6B@");
extern const void* const cc_paint_flat_vftable[] __asm__("??_7CcPolyPaintFlat@@6B@");
extern const void* const cc_paint_tri_vftable[] __asm__("??_7CcPolyPaintTri@@6B@");
extern const void* const cc_paint_trif_vftable[] __asm__("??_7CcPolyPaintTriF@@6B@");
#else
extern const void* const* const cc_sprite_vftable;
extern const void* const* const cc_objpolygon_vftable;
extern const void* const* const cc_projector_poly_vftable;
extern const void* const* const cc_paint_flat_vftable;
extern const void* const* const cc_paint_tri_vftable;
extern const void* const* const cc_paint_trif_vftable;
#endif

}  // extern "C"
