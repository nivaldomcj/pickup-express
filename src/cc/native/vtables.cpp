// The Itanium vftables of the classes whose objects our code builds word by
// word (ccsyms.h): the address point, two entries (offset to top, RTTI) past
// the vtable symbol. Includes no class header, so this file never emits or
// defines those vtables itself.
extern "C" {
extern const void* const _ZTV8CcSprite[];
extern const void* const _ZTV12CcObjPolygon[];
extern const void* const _ZTV15CcProjectorPoly[];
extern const void* const _ZTV15CcPolyPaintFlat[];
extern const void* const _ZTV14CcPolyPaintTri[];
extern const void* const _ZTV15CcPolyPaintTriF[];

extern const void* const* const cc_sprite_vftable = _ZTV8CcSprite + 2;
extern const void* const* const cc_objpolygon_vftable = _ZTV12CcObjPolygon + 2;
extern const void* const* const cc_projector_poly_vftable = _ZTV15CcProjectorPoly + 2;
extern const void* const* const cc_paint_flat_vftable = _ZTV15CcPolyPaintFlat + 2;
extern const void* const* const cc_paint_tri_vftable = _ZTV14CcPolyPaintTri + 2;
extern const void* const* const cc_paint_trif_vftable = _ZTV15CcPolyPaintTriF + 2;
}
