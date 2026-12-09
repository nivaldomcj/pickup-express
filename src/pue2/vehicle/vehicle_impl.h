// The port of Pickup.exe's vehicle code (docs/game/vehicle.md), following the
// original's x87 assembly operation by operation, with the conventions of
// src/cc/ccmath_impl.h and ccphys_impl.h:
//
// - X is the type of values the original keeps on the x87 stack (float in the
//   native port, CC_PORTABLE; long double where an x87 build wants it); F()
//   rounds where the original stores a float (fstp dword), D() a double.
//   Operations happen in the original's order, with its operands (a constant
//   loaded as f64 stays a double constant; fcom/fcomp comparisons on the
//   unrounded value where the original compares before storing).
// - The game's fields are read and written at the original's offsets through
//   field<T>(car, off) (vehicle.h); the rigid body is src/cc's CcRigidBody, and
//   Cc.dll's classes (PhLine, PhSphere, PhOBB, PhCollidedPolyList, CcConstraint,
//   CcPosition, CcSrtNode...) are called directly: the native build links
//   src/cc.
// - What belongs to the rest of the game goes through Env, a class the caller
//   supplies (the native engine, the snapshot harness). Each part documents the
//   Env members it calls at the top of its header, named env.<part>_... when
//   only that part uses them.
//
// The parts (one header each) and the original functions they port:
//
//   update.h   0x433d00 the 100 Hz update (vftable 0x43cba0 slot 2)
//   collide.h  0x436eb0 collision, 0x437370 contact response (slot +0x40),
//              0x437830 on-collide (slot +0x44), and the car's own slots the
//              collision code calls (sphere, OBB, velocity, mass, move,
//              impulse...: slots.h)
//   wheels.h   0x437b10 wheel forces
#pragma once

#include "vehicle/vehicle.h"

class PhCollidedPolyList;

namespace pux::pue2::vehicle {

// 0x433d00: one step of the car (dt at +0x50, ticks at +0x40, as the scheduler
// set them).
template <class X, class Env>
void vehicle_update(Car& car, Env& env);

// 0x436eb0: against the other dynamic objects, then the world.
template <class X, class Env>
void vehicle_collide(Car& car, Env& env);

// 0x437370 (slot +0x40): the response to a world contact, given the polygons
// PhSphere::GetBspCollision found (PhSphere::GetPolyList); ends with the wheels.
template <class X, class Env>
void vehicle_contact(Car& car, Env& env, PhCollidedPolyList* polys);

// 0x437b10: the wheel forces (polys: as vehicle_contact got them); false
// when a wheel touched a kill surface.
template <class X, class Env>
bool vehicle_wheels(Car& car, Env& env, PhCollidedPolyList* polys);

}  // namespace pux::pue2::vehicle

#include "vehicle/slots.h"
#include "vehicle/update.h"
#include "vehicle/collide.h"
#include "vehicle/wheels.h"
