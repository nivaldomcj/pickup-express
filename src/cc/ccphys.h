// Cc.dll's rigid-body integrator: CcODE and CcRigidBody, layouts and exported
// members as the original (docs/port/cc-replacement.md, "Step 3.1"). Definitions in
// ccphys.cpp, arithmetic in ccphys_impl.h.
//
// CcODE (12 bytes): vftable {Derive, PostODE} (pure), count of state floats
// (+4), byte offset of the state array from `this` (+8). EulerODE/RungeODE
// integrate the `count` floats at this + offset with the virtual Derive.
//
// CcRigidBody (0xf0 bytes), state = 13 floats at +0x40:
//   +0x0c  (padding; not copied)       +0x10  mass (double)
//   +0x18  inertia (body; AddMassive*) +0x3c  angular damping (L' = torque - k L)
//   +0x40  position     +0x4c  orientation (quaternion, w first)
//   +0x5c  momentum P   +0x68  angular momentum L
//   +0x74  R (from the quaternion)     +0x98  R * inertia * R^T
//   +0xbc  velocity     +0xc8  angular velocity
//   +0xd4  force        +0xe0  torque  +0xec  (copied, not used here)
#pragma once

#include "ptr32.h"

#include "ccmath.h"

CC_LAYOUT_BEGIN

class CcODE {
public:
    CcODE();
    CcODE(const CcODE& b);
    CcODE& operator=(const CcODE& b);
    void EulerODE(float dt);
    void RungeODE(float dt);

protected:
    virtual void Derive(float* const y, float* const ydot) = 0;
    virtual void PostODE() = 0;

public:
    int count;         // +0x04
    int state_offset;  // +0x08
};

class CcRigidBody : public CcODE {
public:
    CcRigidBody();
    CcRigidBody(const CcRigidBody& b);
    CcRigidBody& operator=(CcRigidBody& b);
    void ResetForceAndTorque();
    void AddMassiveBlock(CcCoord3d& size, float mass);
    void AddMassiveParticle(float x, float y, float z, float mass);
    void CalcAuxiliary();
    void ApplyForceOnly(CcCoord3d& f, int local);
    void ApplyTorqueOnly(CcCoord3d& t);
    void ApplyForce(CcCoord3d& f, CcCoord3d& p, int local);
    void ApplyImpulse(CcCoord3d& j, CcCoord3d& p, int local);
    CcCoord3d GetPointVel(CcCoord3d& r);
    void StaticCollision(CcCoord3d& p, CcCoord3d& n, float restitution);

protected:
    void Derive(float* const y, float* const ydot) override;
    void PostODE() override;

public:
    int pad_0c;                // +0x0c
    double mass;               // +0x10
    Cc3Matrix inertia;         // +0x18
    float angular_damping;     // +0x3c
    CcCoord3d pos;             // +0x40  state[0..2]
    CcQuaternion rot;          // +0x4c  state[3..6]
    CcCoord3d momentum;        // +0x5c  state[7..9]
    CcCoord3d ang_momentum;    // +0x68  state[10..12]
    Cc3Matrix R;               // +0x74
    Cc3Matrix inv_inertia;     // +0x98
    CcCoord3d vel;             // +0xbc
    CcCoord3d omega;           // +0xc8
    CcCoord3d force;           // +0xd4
    CcCoord3d torque;          // +0xe0
    int unknown_ec;            // +0xec
};

// CcConstraint (4 bytes): head of a list of CcConstraintPlane (28 bytes):
// normal (+0), owner (+0xc), next (+0x10), prev (+0x14), and +0x18, the link
// AttemptMove chains the planes a move goes into through. Used to clip a
// movement against walls (docs/port/cc-replacement.md, "Step 3.2").
class CcConstraintPlane;

class CcConstraint {
public:
    CcConstraint();
    ~CcConstraint();  // = ClearPlanes (one function in the original)
    CcConstraint& operator=(const CcConstraint& b);
    void ClearPlanes();
    void AddPlane(CcCoord3d& n);
    CcCoord3d AttemptMove(CcCoord3d v);

    Ptr32<CcConstraintPlane> head;
};

class CcConstraintPlane {
public:
    explicit CcConstraintPlane(CcConstraint* owner);
    ~CcConstraintPlane();
    CcConstraintPlane& operator=(const CcConstraintPlane& b);
    bool Overrides(CcConstraintPlane* other, CcCoord3d& v);

    CcCoord3d n;                      // +0x00
    Ptr32<CcConstraint> owner;              // +0x0c
    Ptr32<CcConstraintPlane> next;          // +0x10
    Ptr32<CcConstraintPlane> prev;          // +0x14
    Ptr32<CcConstraintPlane> active_next;   // +0x18 (AttemptMove)
};

static_assert(sizeof(CcConstraint) == 4);
static_assert(sizeof(CcConstraintPlane) == 0x1c);
static_assert(sizeof(CcODE) == 12 + pux::cc::kVptrExtra);
static_assert(sizeof(CcRigidBody) == 0xf0 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcRigidBody, mass) == 0x10 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcRigidBody, angular_damping) == 0x3c + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcRigidBody, pos) == 0x40 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcRigidBody, R) == 0x74 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcRigidBody, torque) == 0xe0 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcRigidBody, unknown_ec) == 0xec + pux::cc::kVptrExtra);

#ifdef CC_PORTABLE
namespace pux::cc {
// Native builds only: an observer of the physics calls made from outside
// Cc.dll's own code, for the replay checks that compare them with pxrec's
// records (kinds as pxrec's: 1 ApplyForce, 2 ApplyImpulse, 3 StaticCollision,
// whose own impulse is not reported; step after each EulerODE).
struct PhysObserver {
    virtual void step(CcODE& o, float dt) = 0;
    virtual void force(CcRigidBody& b, int kind, const CcCoord3d& a, const CcCoord3d& c, unsigned last) = 0;
};
extern PhysObserver* g_phys_observer;
}  // namespace pux::cc
#endif

CC_LAYOUT_END
