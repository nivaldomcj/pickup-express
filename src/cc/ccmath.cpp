// Cc.dll's maths classes, exported with the original names (ccmath.h). The
// arithmetic is in ccmath_impl.h, instantiated here with 80-bit x87 values so
// the FPU's precision control rounds it as it rounds the original.
#include "ccmath.h"

#include "ccmath_impl.h"
#include "probe.h"

using pux::cc::copy_dwords;
using M = pux::cc::Math<pux::cc::Real>;

// ---- Cc3Matrix ----------------------------------------------------------

Cc3Matrix Cc3Matrix::operator*(Cc3Matrix& b) {
    CC_PROBE(Mat3MulMat3);
    return M::mat3_mul(*this, b);
}
Cc3Matrix& Cc3Matrix::operator=(Cc3Matrix& b) {
    CC_PROBE(Mat3Assign);
    return copy_dwords(*this, b);
}
Cc3Matrix Cc3Matrix::operator!() {
    CC_PROBE(Mat3Inverse);
    return M::mat3_inverse(*this);
}
Cc3Matrix Cc3Matrix::Invert() {
    CC_PROBE(Mat3Invert);
    const Cc3Matrix r = M::mat3_inverse(*this);
    copy_dwords(*this, r);
    return *this;
}
void Cc3Matrix::Identity(float v) {
    CC_PROBE(Mat3Identity);
    for (int k = 0; k < 9; ++k) m[k] = 0;
    m[0] = m[4] = m[8] = v;
}
void Cc3Matrix::MultiplyRow(int i, float f) {
    CC_PROBE(Mat3MultiplyRow);
    M::mat3_multiply_row(*this, i, f);
}
void Cc3Matrix::AddRow(int src, float f, int dst) {
    CC_PROBE(Mat3AddRow);
    M::mat3_add_row(*this, src, f, dst);
}
void Cc3Matrix::SetRow(int i, float a, float b, float c) {
    CC_PROBE(Mat3SetRow);
    m[i] = a, m[i + 3] = b, m[i + 6] = c;
}
void Cc3Matrix::SetCol(int i, float a, float b, float c) {
    CC_PROBE(Mat3SetCol);
    m[3 * i] = a, m[3 * i + 1] = b, m[3 * i + 2] = c;
}
Cc3Matrix Cc3Matrix::Transpose() {
    CC_PROBE(Mat3Transpose);
    Cc3Matrix r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[3 * i + j] = m[3 * j + i];
    return r;
}
CcCoord3d Cc3Matrix::operator*(CcCoord3d& v) {
    CC_PROBE(Mat3MulVec);
    return M::mat3_mul_vec(*this, v);
}
void Cc3Matrix::OrthoNormalize() {
    CC_PROBE(Mat3OrthoNormalize);
    M::mat3_ortho_normalize(*this);
}

// ---- CcCoord3d ----------------------------------------------------------

CcCoord3d CcCoord3d::ChangeBase(CcSRT* from, CcSRT* to) {
    CC_PROBE(CoordChangeBaseSRT);
    return M::coord_change_base_srt(*this, *from, *to);
}
CcCoord3d CcCoord3d::ChangeBase(CcMatrixRot* from, CcMatrixRot* to) {
    CC_PROBE(CoordChangeBaseRot);
    return M::coord_change_base_rot(*this, *from, *to);
}
void CcCoord3d::RotateByVector(CcCoord3d axis, float angle) {
    CC_PROBE(CoordRotateByVector);
    M::coord_rotate_by_vector(*this, axis, angle);
}

// ---- CcMatrixRot --------------------------------------------------------

CcMatrixRot& CcMatrixRot::operator=(const CcMatrixRot& b) {
    CC_PROBE(RotAssign);
    return copy_dwords(*this, b);
}
void CcMatrixRot::Reset() {
    CC_PROBE(RotReset);
    M::rot_reset(*this);
}
void CcMatrixRot::FastNormalize() {
    CC_PROBE(RotFastNormalize);
    M::rot_fast_normalize(*this);
}
void CcMatrixRot::ScaleBy(float f) {
    CC_PROBE(RotScaleBy);
    M::rot_scale_by(*this, f);
}
void CcMatrixRot::ScaleTo(float f) {
    CC_PROBE(RotScaleTo);
    M::rot_scale_to(*this, f);
}
void CcMatrixRot::RotateByXAxis(float a) {
    CC_PROBE(RotX);
    M::rot_x(*this, a);
}
void CcMatrixRot::RotateByYAxis(float a) {
    CC_PROBE(RotY);
    M::rot_y(*this, a);
}
void CcMatrixRot::RotateByZAxis(float a) {
    CC_PROBE(RotZ);
    M::rot_z(*this, a);
}
void CcMatrixRot::RotateByAxisRot(CcAxisRot& r) {
    CC_PROBE(RotByAxisRot);
    M::rot_by_axis_rot(*this, r);
}
void CcMatrixRot::RotateByVector(CcCoord3d axis, float angle) {
    CC_PROBE(RotByVector);
    M::rot_by_vector(*this, axis, angle);
}
void CcMatrixRot::RotateByMatrixRot(CcMatrixRot& b) {
    CC_PROBE(RotByMatrixRot);
    M::rot_by_matrix(*this, b);
}
void CcMatrixRot::ConvertToBase(CcMatrixRot& b) {
    CC_PROBE(RotConvertToBase);
    M::rot_convert_to_base(*this, b);
}
void CcMatrixRot::FromAxisRot(CcAxisRot& r) {
    CC_PROBE(RotFromAxisRot);
    M::rot_reset(*this);
    M::rot_by_axis_rot(*this, r);
}
void CcMatrixRot::FromAxisRot(CcAxisRot& r, float s) {
    CC_PROBE(RotFromAxisRotScaled);
    M::rot_reset(*this);
    M::rot_by_axis_rot(*this, r);
    M::rot_scale_by(*this, s);
}
void CcMatrixRot::FromQuat(CcQuaternion& q) {
    CC_PROBE(RotFromQuat);
    M::rot_from_quat(*this, q);
}
void CcMatrixRot::FromQuat(CcQuaternion& q, float s) {
    CC_PROBE(RotFromQuatScaled);
    M::rot_from_quat_scaled(*this, q, s);
}
void CcMatrixRot::Invert() {
    CC_PROBE(RotInvert);
    M::rot_invert(*this);
}
void CcMatrixRot::OrthoNormalize() {
    CC_PROBE(RotOrthoNormalize);
    M::rot_ortho_normalize(*this);
}
CcMatrixRot CcMatrixRot::operator~() {
    CC_PROBE(RotInverse);
    return M::rot_inverse(*this);
}
CcMatrixRot& CcMatrixRot::operator=(Cc3Matrix& b) {
    CC_PROBE(RotAssignMat3);
    for (int k = 0; k < 9; ++k) m[k] = b.m[k];
    scale = inv_scale2 = 1.0f;
    M::rot_ortho_normalize(*this);
    return *this;
}
bool CcMatrixRot::operator==(CcMatrixRot& b) {
    CC_PROBE(RotEqual);
    return M::rot_equal(*this, b);
}
CcMatrixRot CcMatrixRot::Transpose() {
    CC_PROBE(RotTranspose);
    CcMatrixRot r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[3 * i + j] = m[3 * j + i];
    r.scale = scale;
    r.inv_scale2 = inv_scale2;
    return r;
}

// ---- CcAxisRot ----------------------------------------------------------

CcAxisRot::CcAxisRot() : order(0) { CC_PROBE(AxisCtor); }
CcAxisRot& CcAxisRot::operator=(const CcAxisRot& b) {
    CC_PROBE(AxisAssign);
    return copy_dwords(*this, b);
}
void CcAxisRot::Set(float ax, float ay, float az) {
    CC_PROBE(AxisSet);
    x = ax, y = ay, z = az;
}
void CcAxisRot::FromDirection(CcCoord3d& d) {
    CC_PROBE(AxisFromDirection);
    M::axis_from_direction(*this, d);
}
void CcAxisRot::FromMatrixRot(CcMatrixRot& mr) {
    CC_PROBE(AxisFromMatrixRot);
    M::axis_from_matrix(*this, mr);
}

// ---- CcSRT --------------------------------------------------------------

CcSRT& CcSRT::operator=(const CcSRT& b) {
    CC_PROBE(SRTAssign);
    return copy_dwords(*this, b);
}
CcSRT& CcSRT::operator=(Cc3Matrix& b) {  // no OrthoNormalize, unlike CcMatrixRot's
    CC_PROBE(SRTAssignMat3);
    for (int k = 0; k < 9; ++k) m[k] = b.m[k];
    scale = inv_scale2 = 1.0f;
    return *this;
}
void CcSRT::CopyMatrixRot(CcMatrixRot& b) {
    CC_PROBE(SRTCopyMatrixRot);
    M::copy_rot(*this, b.m, b.scale, b.inv_scale2);
}
void CcSRT::InheritParentSRT(CcSRT& parent, CcSRT& local) {
    CC_PROBE(SRTInherit);
    M::srt_inherit(*this, parent, local);
}
void CcSRT::InheritParentSRT(CcSRT& parent, CcMatrixRot& rot, CcCoord3d& pos) {
    CC_PROBE(SRTInheritRot);
    M::srt_inherit_rot(*this, parent, rot, pos);
}

// ---- CcQuaternion -------------------------------------------------------

CcQuaternion& CcQuaternion::operator=(const CcQuaternion& b) {
    CC_PROBE(QuatAssign);
    return copy_dwords(*this, b);
}
void CcQuaternion::Reset() {
    CC_PROBE(QuatReset);
    q[0] = 1.0f, q[1] = q[2] = q[3] = 0;
}
void CcQuaternion::Set(float w, float x, float y, float z) {
    CC_PROBE(QuatSet);
    q[0] = w, q[1] = x, q[2] = y, q[3] = z;
}
void CcQuaternion::ApplyQuaternion(CcQuaternion& b) {
    CC_PROBE(QuatApply);
    M::quat_apply(*this, b);
}
void CcQuaternion::Normalize() {
    CC_PROBE(QuatNormalize);
    M::quat_normalize(*this);
}
Cc3Matrix CcQuaternion::TransformToMatrix() {
    CC_PROBE(QuatToMatrix);
    return M::quat_to_matrix(*this);
}
CcQuaternion CcQuaternion::operator*(float s) {
    CC_PROBE(QuatScaled);
    return M::quat_scaled(*this, s);
}
CcQuaternion CcQuaternion::operator+(CcQuaternion& b) {
    CC_PROBE(QuatAdd);
    return M::quat_add(*this, b);
}
CcQuaternion CcQuaternion::Mix(CcQuaternion& b, float t) {
    CC_PROBE(QuatMix);
    return M::quat_mix(*this, b, t);
}
void CcQuaternion::FromMatrix(CcMatrixRot& mr) {
    CC_PROBE(QuatFromMatrix);
    M::quat_from_matrix(*this, mr);
}

// ---- float results left unrounded in ST(0) ------------------------------
//
// The original returns these straight off the x87 stack, so the caller sees
// the extended value. A C++ function declared `float` would round it, so the
// exports are assembly stubs around helpers that return long double:
//   float CcQuaternion::operator*(CcQuaternion&)    dot product
//   float CcMatrixRot::GetAxisRotation(CcCoord3d&)  _CIasin(argument), as the original

extern "C" pux::cc::Real __fastcall cc_quat_dot(CcQuaternion* a, CcQuaternion* b) {
    CC_PROBE(QuatDot);
    return M::quat_dot(*a, *b);
}
extern "C" pux::cc::Real __fastcall cc_axis_rotation_arg(CcMatrixRot* m, CcCoord3d* v) {
    CC_PROBE(RotGetAxisRotation);
    return M::rot_axis_rotation_arg(*m, *v);
}

#ifdef CC_PORTABLE
// The native port: plain functions, the result rounded to float on return
// (asin as msvcrt computes it at 24-bit precision; ptrig.h).
float CcQuaternion::operator*(CcQuaternion& b) { return cc_quat_dot(this, &b); }
float CcMatrixRot::GetAxisRotation(CcCoord3d& axis) {
    return float(pux::cc::ptrig::asin_pc24(float(cc_axis_rotation_arg(this, &axis))));
}
#else
__asm__(R"(
    .intel_syntax noprefix
    .text
    .globl "??DCcQuaternion@@QAEMAAV0@@Z"
"??DCcQuaternion@@QAEMAAV0@@Z":
    mov edx, dword ptr [esp + 4]
    call "@cc_quat_dot@8"
    ret 4

    .globl "?GetAxisRotation@CcMatrixRot@@QAEMAAVCcCoord3d@@@Z"
"?GetAxisRotation@CcMatrixRot@@QAEMAAVCcCoord3d@@@Z":
    mov edx, dword ptr [esp + 4]
    call "@cc_axis_rotation_arg@8"
    call dword ptr [__imp___CIasin]
    ret 4
    .att_syntax prefix
)");
#endif
