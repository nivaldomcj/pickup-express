// Cc.dll's maths classes: layouts and exported members, as the original
// exports them (docs/port/cc-replacement.md, "Maths classes"). The member
// declarations produce the original mangled names; their definitions in
// ccmath.cpp follow the original x87 code (ccmath_impl.h).
//
// Layouts (from the original code; sizes from the copy operators):
//   CcCoord3d     12 bytes  x, y, z
//   Cc3Matrix     36 bytes  m[9]: SetCol(i) writes m[3i..3i+2], SetRow(i) m[i], m[i+3], m[i+6]
//   CcMatrixRot   44 bytes  m[9] (3 rows of 3, a rotation times `scale`),
//                           scale (+0x24), inv_scale2 = 1/scale^2 (+0x28)
//   CcSRT         56 bytes  a CcMatrixRot, then the translation t (+0x2c)
//   CcQuaternion  16 bytes  q[4] (q[0] is w: Reset sets 1, 0, 0, 0)
//   CcAxisRot     16 bytes  x, y, z angles (radians), order (+0xc; 0 = Z, X, Y; else Y, X, Z)
#pragma once

#include "ptr32.h"

CC_LAYOUT_BEGIN

class Cc3Matrix;
class CcMatrixRot;
class CcQuaternion;
class CcAxisRot;
class CcSRT;

// No member functions of its own are exported; it stays a trivial
// aggregate so passing it by value matches the original (three floats).
class CcCoord3d {
public:
    float x, y, z;

    CcCoord3d ChangeBase(CcSRT* from, CcSRT* to);
    CcCoord3d ChangeBase(CcMatrixRot* from, CcMatrixRot* to);
    void RotateByVector(CcCoord3d axis, float angle);
};

class Cc3Matrix {
public:
    float m[9];

    Cc3Matrix operator*(Cc3Matrix& b);
    Cc3Matrix& operator=(Cc3Matrix& b);
    Cc3Matrix operator!();  // inverse (Gauss-Jordan); *this unchanged
    Cc3Matrix Invert();     // *this = inverse, also returned
    void Identity(float v);
    void SetRow(int i, float a, float b, float c);
    void SetCol(int i, float a, float b, float c);
    Cc3Matrix Transpose();
    CcCoord3d operator*(CcCoord3d& v);
    void OrthoNormalize();

protected:
    void MultiplyRow(int i, float f);
    void AddRow(int src, float f, int dst);
};

class CcMatrixRot {
public:
    float m[9];
    float scale;
    float inv_scale2;

    CcMatrixRot& operator=(const CcMatrixRot& b);
    void Reset();
    void FastNormalize();
    void ScaleBy(float f);
    void ScaleTo(float f);
    void RotateByXAxis(float a);
    void RotateByYAxis(float a);
    void RotateByZAxis(float a);
    void RotateByAxisRot(CcAxisRot& r);
    void RotateByVector(CcCoord3d axis, float angle);
    void RotateByMatrixRot(CcMatrixRot& b);
    void ConvertToBase(CcMatrixRot& b);
    void FromAxisRot(CcAxisRot& r);
    void FromAxisRot(CcAxisRot& r, float s);
    void FromQuat(CcQuaternion& q);
    void FromQuat(CcQuaternion& q, float s);
    void Invert();
    void OrthoNormalize();
    float GetAxisRotation(CcCoord3d& axis);  // returns asin(...) unrounded in ST(0)
    CcMatrixRot operator~();
    CcMatrixRot& operator=(Cc3Matrix& b);
    bool operator==(CcMatrixRot& b);
    CcMatrixRot Transpose();
};

class CcSRT {
public:
    float m[9];
    float scale;
    float inv_scale2;
    CcCoord3d t;

    CcSRT& operator=(const CcSRT& b);
    CcSRT& operator=(Cc3Matrix& b);
    void CopyMatrixRot(CcMatrixRot& b);
    void InheritParentSRT(CcSRT& parent, CcSRT& local);
    void InheritParentSRT(CcSRT& parent, CcMatrixRot& rot, CcCoord3d& pos);
};

class CcQuaternion {
public:
    float q[4];

    CcQuaternion& operator=(const CcQuaternion& b);
    void Reset();
    void Set(float w, float x, float y, float z);
    void ApplyQuaternion(CcQuaternion& b);
    void Normalize();
    Cc3Matrix TransformToMatrix();
    CcQuaternion operator*(float s);
    CcQuaternion operator+(CcQuaternion& b);
    CcQuaternion Mix(CcQuaternion& b, float t);
    float operator*(CcQuaternion& b);  // dot product, unrounded in ST(0)
    void FromMatrix(CcMatrixRot& m);
};

class CcAxisRot {
public:
    float x, y, z;
    int order;

    CcAxisRot();
    CcAxisRot& operator=(const CcAxisRot& b);
    void Set(float x, float y, float z);
    void FromDirection(CcCoord3d& d);
    void FromMatrixRot(CcMatrixRot& m);
};

static_assert(sizeof(CcCoord3d) == 12);
static_assert(sizeof(Cc3Matrix) == 36);
static_assert(sizeof(CcMatrixRot) == 44);
static_assert(sizeof(CcSRT) == 56);
static_assert(sizeof(CcQuaternion) == 16);
static_assert(sizeof(CcAxisRot) == 16);

CC_LAYOUT_END
