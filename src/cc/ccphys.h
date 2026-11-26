// Cc.dll's rigid-body integrator: CcODE and CcRigidBody, layouts and exported
// members as the original (docs/cc-replacement.md, "Step 3a"). Definitions in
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

#include "ccmath.h"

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

static_assert(sizeof(CcODE) == 12);
static_assert(sizeof(CcRigidBody) == 0xf0);
static_assert(__builtin_offsetof(CcRigidBody, mass) == 0x10);
static_assert(__builtin_offsetof(CcRigidBody, angular_damping) == 0x3c);
static_assert(__builtin_offsetof(CcRigidBody, pos) == 0x40);
static_assert(__builtin_offsetof(CcRigidBody, R) == 0x74);
static_assert(__builtin_offsetof(CcRigidBody, torque) == 0xe0);
static_assert(__builtin_offsetof(CcRigidBody, unknown_ec) == 0xec);
