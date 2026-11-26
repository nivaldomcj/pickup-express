// Cc.dll's rigid-body integrator, exported with the original names
// (ccphys.h); arithmetic in ccphys_impl.h with 80-bit x87 values.
#include "ccphys.h"

#include "ccphys_impl.h"
#include "probe.h"

using P = pux::cc::Phys<long double>;

// ---- CcODE ----------------------------------------------------------------

CcODE::CcODE() : count(0) { CC_PROBE(OdeCtor); }  // state_offset is not set
CcODE::CcODE(const CcODE& b) : count(b.count), state_offset(b.state_offset) { CC_PROBE(OdeCopyCtor); }
CcODE& CcODE::operator=(const CcODE& b) {
    CC_PROBE(OdeAssign);
    count = b.count;
    state_offset = b.state_offset;
    return *this;
}
void CcODE::EulerODE(float dt) {
    CC_PROBE(OdeEuler);
    P::euler(*this, dt, [this](float* y, float* yd) { Derive(y, yd); }, [this] { PostODE(); });
}
void CcODE::RungeODE(float dt) {
    CC_PROBE(OdeRunge);
    P::runge(*this, dt, [this](float* y, float* yd) { Derive(y, yd); }, [this] { PostODE(); });
}

// ---- CcRigidBody ----------------------------------------------------------

CcRigidBody::CcRigidBody() {
    CC_PROBE(RbCtor);
    P::rb_construct(*this);
}
CcRigidBody::CcRigidBody(const CcRigidBody& b) : CcODE(b) {
    CC_PROBE(RbCopyCtor);
    P::rb_copy(*this, b);
}
CcRigidBody& CcRigidBody::operator=(CcRigidBody& b) {
    CC_PROBE(RbAssign);
    P::rb_copy(*this, b);
    return *this;
}
void CcRigidBody::ResetForceAndTorque() {
    CC_PROBE(RbResetForce);
    P::rb_reset_force(*this);
}
void CcRigidBody::AddMassiveBlock(CcCoord3d& size, float m) {
    CC_PROBE(RbAddBlock);
    P::rb_add_block(*this, size, m);
}
void CcRigidBody::AddMassiveParticle(float x, float y, float z, float m) {
    CC_PROBE(RbAddParticle);
    P::rb_add_particle(*this, x, y, z, m);
}
void CcRigidBody::PostODE() {
    CC_PROBE(RbPostODE);
    P::rb_post(*this);
}
void CcRigidBody::Derive(float* const y, float* const ydot) {
    CC_PROBE(RbDerive);
    P::rb_derive(*this, y, ydot);
}
void CcRigidBody::CalcAuxiliary() {
    CC_PROBE(RbCalcAux);
    P::rb_calc_aux(*this);
}
void CcRigidBody::ApplyForceOnly(CcCoord3d& f, int local) {
    CC_PROBE(RbForceOnly);
    P::rb_force_only(*this, f, local);
}
void CcRigidBody::ApplyTorqueOnly(CcCoord3d& t) {
    CC_PROBE(RbTorqueOnly);
    P::rb_torque_only(*this, t);
}
void CcRigidBody::ApplyForce(CcCoord3d& f, CcCoord3d& p, int local) {
    CC_PROBE(RbForce);
    P::rb_force(*this, f, p, local);
}
void CcRigidBody::ApplyImpulse(CcCoord3d& j, CcCoord3d& p, int local) {
    CC_PROBE(RbImpulse);
    P::rb_impulse(*this, j, p, local);
}
CcCoord3d CcRigidBody::GetPointVel(CcCoord3d& r) {
    CC_PROBE(RbPointVel);
    return P::rb_point_vel(*this, r);
}
void CcRigidBody::StaticCollision(CcCoord3d& p, CcCoord3d& n, float restitution) {
    CC_PROBE(RbStaticCollision);
    P::rb_static_collision(*this, p, n, restitution, [this](CcCoord3d& j, CcCoord3d& q) { ApplyImpulse(j, q, 0); });
}
