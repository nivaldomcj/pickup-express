// The original's fixed pools: arrays of slots in its .bss, handed out in
// order by a class operator new and given back by its operator delete (no
// bounds check, no free list). Shared by the clipping shapes (shape.cpp) and
// the render path (objpoly.cpp; docs/port/cc-replacement.md, "Step 4.5").
#pragma once

#include "ptr32.h"

CC_LAYOUT_BEGIN

namespace pux::cc::pool {

struct Counter {
    int live;  // objects alive; at 0 the pool starts over
    int top;   // slots in use below the next one
    int max;   // high-water mark (never read)
};

// operator new: the next slot.
inline void* take(Ptr32<unsigned char>& next, unsigned size, Counter& c) {
    ++c.live;
    if (++c.top > c.max) c.max = c.top;
    unsigned char* p = next;
    next = p + size;
    return p;
}
// operator delete: the last one out resets the pool; the top slot is popped.
inline void give(void* p, Ptr32<unsigned char>& next, unsigned char* base, unsigned size, Counter& c) {
    if (--c.live == 0) {
        next = base;
        c.top = 0;
        return;
    }
    unsigned char* n = next;
    if (p == n - size) next = n - size, --c.top;
}

// The render path's pools, in the original's .bss order, so that an overflow
// runs into the same neighbour. The original constructs every slot at load
// (the polygons' vftables and next 0, the affecting nodes' zeros) and
// destroys them at exit (the affecting nodes deleting the rest of their
// lists); nothing reads a slot before its operator new and constructor, so
// ours are left as they are.
struct RenderPools {
    alignas(4) unsigned char projector_polys[0x1000][0x54 + pux::cc::kVptrExtra];  // 0x10059250  CcProjectorPoly
    unsigned char affecting_lights[0x1000][8];               // 0x100ad250  CcAffectingLight (step 4.5.4.2)
    unsigned char affecting_projectors[0x100][8];            // 0x100b5250  CcAffectingProjector (step 4.5.4.2)
    unsigned char lens_effects[0x100][0x2c];                 // 0x100b5a50  CcLensEffect (step 4.5.7)
    unsigned char texlayer_polys[0x1000][0x68 + pux::cc::kVptrExtra];              // 0x100b8650  CcTexLayerPoly
    unsigned world_list;  // 0x10120650: the original's list of worlds (ours is g_worlds, room.cpp)
    Counter projector_poly;      // 0x10120654
    Counter texlayer_poly;       // 0x10120660
    Counter lens_effect;         // 0x1012066c (step 4.5.7)
    Counter affecting_light;     // 0x10120678
    Counter affecting_projector; // 0x10120684
};
extern RenderPools g_render;

// The next slots (the original's .data 0x10058088..0x10058090, same order).
struct RenderNext {
    Ptr32<unsigned char> projector_poly;
    Ptr32<unsigned char> texlayer_poly;
    Ptr32<unsigned char> lens_effect;  // step 4.5.7
};
extern RenderNext g_render_next;
// The affecting lights' and projectors' next slots (.data 0x1005810c, 0x10058110).
struct AffectingNext {
    Ptr32<unsigned char> light;
    Ptr32<unsigned char> projector;
};
extern AffectingNext g_affecting_next;

}  // namespace pux::cc::pool

CC_LAYOUT_END
