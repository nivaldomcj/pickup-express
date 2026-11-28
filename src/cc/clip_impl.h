// The split all three clippers share (clip.cpp, shape.cpp): what the
// original's CcDistClip, CcClippingRect and CcClippingShape ProcessPoly do
// once they know which corners are outside the stage's plane (a, b, c). All
// inside goes on whole, all outside is dropped; otherwise the crossing edges
// are cut, out corner first, into three stack vertices (cut(out, in, dst,
// out index, in index)) and the inside part goes on as one or two triangles
// (go(x, y, z)), in the original's order and winding.
#pragma once

#include "clip.h"

template <class Cut, class Go>
inline void clip_split(CcPolyVertex& v1, CcPolyVertex& v2, CcPolyVertex& v3, bool a, bool b, bool c, Cut cut, Go go) {
    if (!a) {
        if (!b && !c) {
            go(v1, v2, v3);
            return;
        }
    } else if (b && c) {
        return;
    }
    CcPolyVertex p1, p2, p3;  // cuts of v1-v2, v2-v3, v3-v1
    if (a != b) {
        if (a) cut(v1, v2, p1, 0, 1);
        else cut(v2, v1, p1, 1, 0);
    }
    if (b != c) {
        if (b) cut(v2, v3, p2, 1, 2);
        else cut(v3, v2, p2, 2, 1);
    }
    if (c != a) {
        if (c) cut(v3, v1, p3, 2, 0);
        else cut(v1, v3, p3, 0, 2);
    }
    if (!a) {
        if (!b) {  // v3 out
            go(v2, p2, p3);
            go(v1, v2, p3);
        } else if (!c) {  // v2 out
            go(v1, p1, p2);
            go(v3, v1, p2);
        } else {  // v2, v3 out
            go(v1, p1, p3);
        }
    } else if (b) {  // v1, v2 out
        go(v3, p3, p2);
    } else if (c) {  // v1, v3 out
        go(p1, v2, p2);
    } else {  // v1 out
        go(p1, v2, v3);
        go(p1, v3, p3);
    }
}
