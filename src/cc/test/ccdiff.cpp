// ccdiff: differential test of our Cc.dll against the original, on Windows
// (the XP VM). Run it in a folder with both DLLs: the original renamed
// CcOrig.dll and ours as Cc.dll (docs/port/cc-replacement.md, "Differential test").
//
//   ccdiff [iterations per function and mode] [filter] [-v]
//
// For each implemented export and each x87 precision control (24, 53 and
// 64 bits) it feeds the same random inputs to:
//   orig    CcOrig.dll's function (the reference)
//   dll     our Cc.dll's export (80-bit x87, ccmath_impl.h with long double):
//           must match bit for bit
//   double  ccmath_impl.h compiled here with SSE double intermediates
//   float   the same with SSE float intermediates
// and compares every output: the object, the arguments, the returned object,
// the ST(0) value of float functions (all 80 bits for dll, rounded to float
// for the SSE variants), bool and this/sret pointer results. It also checks
// that every call leaves the x87 stack empty.
//
// The SSE variants show what a portable port gets; "ulp" is the largest
// distance in float steps over all outputs (NaN vs NaN counts as 0).
#include "../ccmath_impl.h"
#include "../ccphys_impl.h"

using namespace pux::cc;

typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long i64;
typedef unsigned int size_t;

extern "C" {
int _fltused = 0;
__declspec(dllimport) void* __stdcall LoadLibraryA(const char*);
__declspec(dllimport) void* __stdcall GetProcAddress(void*, const char*);
__declspec(dllimport) char* __stdcall GetCommandLineA();
__declspec(dllimport) u32 __stdcall SetErrorMode(u32);
__declspec(dllimport) void* __stdcall SetUnhandledExceptionFilter(void*);
__declspec(dllimport) int __cdecl printf(const char*, ...);
__declspec(dllimport) int __cdecl fflush(void*);
__declspec(dllimport) void __cdecl exit(int);
__declspec(dllimport) void* __cdecl memcpy(void*, const void*, size_t);
__declspec(dllimport) void* __cdecl memset(void*, int, size_t);
__declspec(dllimport) int __cdecl memcmp(const void*, const void*, size_t);
__declspec(dllimport) int __cdecl atoi(const char*);
__declspec(dllimport) char* __cdecl strstr(const char*, const char*);
__declspec(dllimport) void __cdecl _CIasin();

// call_thiscall(fn, this, args, n, st0): pushes args[n-1] .. args[0], calls
// fn with ECX = this, then stores ST(0) (80 bits) to st0 if not null.
// Returns EAX. The callee pops its arguments (thiscall).
u32 __cdecl call_thiscall(const void* fn, void* self, const u32* args, int n, void* st0);
}

__asm__(R"(
    .intel_syntax noprefix
    .text
    .globl _call_thiscall
_call_thiscall:
    push ebp
    mov ebp, esp
    push ebx
    push esi
    push edi
    mov ecx, dword ptr [ebp + 20]
    mov esi, dword ptr [ebp + 16]
.Lpush:
    test ecx, ecx
    jz .Lcall
    dec ecx
    push dword ptr [esi + 4*ecx]
    jmp .Lpush
.Lcall:
    mov ecx, dword ptr [ebp + 12]
    call dword ptr [ebp + 8]
    mov edx, dword ptr [ebp + 24]
    test edx, edx
    jz .Ldone
    fstp tbyte ptr [edx]
.Ldone:
    lea esp, [ebp - 12]
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret
    .att_syntax prefix
)");

// ---- FPU ------------------------------------------------------------------

// The filter: substrings separated by '|', any of which may match.
static bool filter_hit(const char* label, const char* filter) {
    for (const char* f = filter;;) {
        const char* e = f;
        while (*e && *e != '|') ++e;
        for (const char* l = label; *l; ++l) {
            const char* x = l;
            const char* y = f;
            while (y < e && *x == *y) ++x, ++y;
            if (y == e) return true;
        }
        if (!*e) return false;
        f = e + 1;
    }
}
static void set_cw(unsigned short cw) { __asm__ volatile("fldcw %0" : : "m"(cw)); }
static unsigned short fpu_tags() {  // tag word: 0xffff = x87 stack empty
    u32 env[7];
    __asm__ volatile("fnstenv %0" : "=m"(env));
    __asm__ volatile("fldcw %0" : : "m"(*(unsigned short*)&env[0]));  // fnstenv masks exceptions
    return (unsigned short)env[2];
}
static void fpu_reset(unsigned short cw) {
    __asm__ volatile("fninit");
    set_cw(cw);
}

// asin through MSVCRT's _CIasin, as GetAxisRotation does (argument and
// result in ST(0)).
static long double ci_asin(long double v) {
    __asm__ volatile("call *%1" : "+t"(v) : "r"(&_CIasin) : "eax", "ecx", "edx", "memory");
    return v;
}

// ---- random inputs --------------------------------------------------------

static u64 g_rng = 0x9e3779b97f4a7c15ull;
static u32 rnd() {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return (u32)(g_rng >> 16);
}
static double unit() { return (rnd() & 0xffffff) / 16777216.0; }  // [0, 1)
static float uniform(double a, double b) { return (float)(a + (b - a) * unit()); }
static float bits(u32 b) {
    float f;
    memcpy(&f, &b, 4);
    return f;
}
static u32 bits_of(float f) {
    u32 b;
    memcpy(&b, &f, 4);
    return b;
}

// -nospecial: gen_float and gen_angle give no special values, and special()
// (which the tests also call directly, to inject them) gives an ordinary one,
// to tell what the portable float variants miss on ordinary inputs from what
// the x87's range does.
static bool g_no_special;
// A random triangle's vertex indices. PUE1's Cc.dll crashes building a BSP from a
// degenerate polygon (CcBspPoly::Split, 0x10020506: a NaN size reads as "below the
// minimum", the polygon is deleted and then read; PT-BR's code keeps it), so for
// PUE1 the three are distinct (docs/port/pue1.md).
static void pick_tri(int nv, int& a, int& b, int& c) {
    a = (int)(rnd() % (u32)nv), b = (int)(rnd() % (u32)nv), c = (int)(rnd() % (u32)nv);
#ifdef PUX_PUE1
    if (nv >= 3)
        while (a == b || b == c || a == c) a = (int)(rnd() % (u32)nv), b = (int)(rnd() % (u32)nv), c = (int)(rnd() % (u32)nv);
#endif
}
// A crash inside one case: the original's Cc.dll can crash on inputs its game never
// gives it (PUE1's CcBspPoly::Split deletes a half whose vftable an overrun of the
// other half's vertices wrote over, where PT-BR's keeps it: docs/port/pue1.md). guarded()
// runs a case; an access violation in it goes back there (a vectored handler, before
// any SEH frame, jumps out; the SEH chain and the x87 state are put back) and the case
// counts as crashed. The tests skip a case the original crashes in, and count it.
extern "C" __declspec(dllimport) void* __stdcall AddVectoredExceptionHandler(u32, long(__stdcall*)(void*));
static void* g_guard_buf[5];
static bool g_guarded;
static u32 g_guard_seh;
static u32 g_crash_eip;  // where the last guarded crash happened
static long __stdcall guard_veh(void* info) {
    const u32* rec = *(const u32* const*)info;
    if (!g_guarded || rec[0] != 0xc0000005u) return 0;  // EXCEPTION_CONTINUE_SEARCH
    g_guarded = false;
    g_crash_eip = rec[3];
    __builtin_longjmp(g_guard_buf, 1);
}
static void guard_cleanup();  // each test's global state after a crash (end of this file)
static u32 g_crash_skips;     // cases the original crashed in, per precision
static bool g_verbose_crashes;  // -v
template <class F>
static bool guarded(F&& f) {
    static bool installed;
    if (!installed) installed = AddVectoredExceptionHandler(1, &guard_veh) != nullptr;
    __asm__ volatile("movl %%fs:0, %0" : "=r"(g_guard_seh));
    if (__builtin_setjmp(g_guard_buf)) {
        __asm__ volatile("movl %0, %%fs:0" : : "r"(g_guard_seh) : "memory");
        __asm__ volatile("fninit");
        guard_cleanup();
        return false;
    }
    g_guarded = true;
    f();
    g_guarded = false;
    return true;
}
// The original's run of a case: false (the case skipped, counted) if it crashed.
template <class F>
static bool guard_orig(F&& f) {
    if (guarded(f)) return true;
    ++g_crash_skips;
    if (g_verbose_crashes) printf("\n  (a case skipped: the original crashed at %08x)\n", g_crash_eip);
    return false;
}
// Ours: a crash leaves its result empty, which differs from the original's.
template <class F>
static void guard_ours(F&& f) {
    guarded(f);
}

static float special() {
    if (g_no_special) return uniform(-2, 2);
    static const u32 k[] = {0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x40000000,
                            0x7f800000, 0xff800000, 0x7fc00000, 0x00000001, 0x00800000, 0x3f3504f3,
                            0x7149f2ca, 0xf149f2ca, 0x0001c3f8};
    return bits(k[rnd() % (sizeof(k) / 4)]);
}
static float gen_float() {
    const u32 r = rnd() % (g_no_special ? 95 : 100);
    if (r < 60) return uniform(-2, 2);
    if (r < 78) return uniform(-200, 200);
    if (r < 85) return uniform(-1e-3, 1e-3);
    if (r < 95) return (float)((int)(rnd() % 33) - 16) / 8.0f;  // exact small values
    return special();
}
static float gen_angle() {
    const u32 r = rnd() % (g_no_special ? 97 : 100);
    if (r < 10) return 0.0f;
    if (r < 90) return uniform(-6.2831853, 6.2831853);
    if (r < 97) return uniform(-1e4, 1e4);
    return special();
}

static void gen_rotation(float* m, double s) {  // s * (rotation from a random unit quaternion)
    double q[4], n = 0;
    for (int k = 0; k < 4; ++k) q[k] = unit() * 2 - 1, n += q[k] * q[k];
    if (n < 1e-6) q[0] = n = 1;
    n = __builtin_sqrt(n);
    for (int k = 0; k < 4; ++k) q[k] /= n;
    const double w = q[0], x = q[1], y = q[2], z = q[3];
    const double r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y),
                         2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x),
                         2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)};
    for (int k = 0; k < 9; ++k) m[k] = (float)(r[k] * s);
}

enum Kind { K_NONE, K_COORD, K_MAT3, K_ROT, K_SRT, K_QUAT, K_AXIS, K_ODE, K_RB, K_STATE, K_CON, K_PLANE };
static const int kWords[] = {0, 3, 9, 11, 14, 4, 4, 3, 60, 13, 1, 7};

// Objects with a vftable: before a call each DLL's object gets that DLL's
// vftable; afterwards both are replaced by a token so the bytes compare.
static const u32 kTokenOde = 0x0de0de00, kTokenRb = 0x0b0d1e00;
static u32 g_vft[2][2];  // [orig, ours][CcODE, CcRigidBody]

static void unit_quat(float* q) {
    double v[4], len = 0;
    for (int i = 0; i < 4; ++i) v[i] = unit() * 2 - 1, len += v[i] * v[i];
    len = __builtin_sqrt(len) + 1e-9;
    for (int i = 0; i < 4; ++i) q[i] = (float)(v[i] / len);
}

// A rigid body (60 words): count 13, state offset 0x40 always (EulerODE and
// Derive use them to find the state), mostly plausible values.
static void gen_rigid_body(float* o) {
    for (int i = 0; i < 60; ++i) o[i] = gen_float();
    const u32 r = rnd() % 100;
    const int count = 13, offset = 0x40;
    memcpy(&o[1], &count, 4);
    memcpy(&o[2], &offset, 4);
    double mass = r < 85 ? 0.5 + 3000 * unit() : (r < 92 ? (double)gen_float() : 1.0);
    memcpy(&o[4], &mass, 8);
    if (r < 80) {  // inverse inertia: positive diagonal, small off-diagonal, symmetric
        for (int i = 0; i < 9; ++i) o[6 + i] = uniform(-1e-3, 1e-3);
        for (int i = 0; i < 3; ++i) o[6 + 4 * i] = uniform(1e-4, 1);
        o[6 + 3] = o[6 + 1], o[6 + 6] = o[6 + 2], o[6 + 7] = o[6 + 5];
        o[15] = uniform(0, 3);  // angular damping
        for (int i = 16; i < 19; ++i) o[i] = uniform(-500, 500);
        unit_quat(&o[19]);
        for (int i = 23; i < 26; ++i) o[i] = uniform(-3e4, 3e4);
        for (int i = 26; i < 29; ++i) o[i] = uniform(-100, 100);
        gen_rotation(&o[29], 1);
        for (int i = 53; i < 56; ++i) o[i] = uniform(-1e4, 1e4);
        for (int i = 56; i < 59; ++i) o[i] = uniform(-1e3, 1e3);
    }
}

static void gen_object(Kind k, float* o) {
    const int n = kWords[k];
    for (int i = 0; i < n; ++i) o[i] = gen_float();
    const u32 r = rnd() % 100;
    switch (k) {
    case K_COORD:
        if (r < 30) {
            double v[3], len = 0;
            for (int i = 0; i < 3; ++i) v[i] = unit() * 2 - 1, len += v[i] * v[i];
            len = __builtin_sqrt(len) + 1e-9;
            for (int i = 0; i < 3; ++i) o[i] = (float)(v[i] / len);
        }
        break;
    case K_MAT3:
        if (r < 50) gen_rotation(o, 1);
        break;
    case K_ROT:
    case K_SRT:
        if (r < 60) {
            const double s = (r < 30) ? 1.0 : 0.25 + 3 * unit();
            gen_rotation(o, s);
            o[9] = (float)s;
            o[10] = (float)(1 / (s * s));
        }
        if (k == K_SRT && r < 80)
            for (int i = 11; i < 14; ++i) o[i] = uniform(-500, 500);
        break;
    case K_QUAT:
        if (r < 60) {
            float m[9];
            (void)m;
            double q[4], len = 0;
            for (int i = 0; i < 4; ++i) q[i] = unit() * 2 - 1, len += q[i] * q[i];
            len = __builtin_sqrt(len) + 1e-9;
            for (int i = 0; i < 4; ++i) o[i] = (float)(q[i] / len);
        }
        break;
    case K_AXIS:
        for (int i = 0; i < 3; ++i) o[i] = (rnd() % 4 == 0) ? 0.0f : gen_angle();
        {
            const u32 ord = rnd() % 8;
            int v = ord < 4 ? 0 : ord < 7 ? 1 : (int)rnd();
            memcpy(&o[3], &v, 4);
        }
        break;
    case K_ODE:
        for (int i = 1; i < 3; ++i) o[i] = bits(rnd());
        break;
    case K_RB:
        gen_rigid_body(o);
        break;
    case K_STATE:
        if (r < 80) {
            for (int i = 0; i < 3; ++i) o[i] = uniform(-500, 500);
            unit_quat(&o[3]);
            for (int i = 7; i < 10; ++i) o[i] = uniform(-3e4, 3e4);
            for (int i = 10; i < 13; ++i) o[i] = uniform(-100, 100);
        }
        break;
    default:
        break;
    }
}

// ---- tests ----------------------------------------------------------------

enum ArgType { A_NONE, A_OBJ, A_SELF, A_FLOAT, A_SCALE, A_T01, A_ANGLE, A_INT3, A_COORDVAL,
               A_STATE, A_OUTPTR, A_DT, A_FLAG, A_MASS };
enum Ret { R_VOID, R_SRET, R_ST0, R_BOOL, R_SELF };

struct Arg {
    ArgType type;
    Kind kind;
};

struct alignas(16) Call {
    float self[64];
    float obj[4][64];
    float f[4];
    int i[4];
    float out[16];
    unsigned char st0[16];
    u32 eax;
    int leak;
};

template <class T>
static T& S(Call& c) { return *reinterpret_cast<T*>(c.self); }
template <class T>
static T& O(Call& c, int k) { return *reinterpret_cast<T*>(c.obj[k]); }
template <class T>
static T& R(Call& c) { return *reinterpret_cast<T*>(c.out); }
template <class T>
static T* P(Call& c, int k) { return reinterpret_cast<T*>(c.obj[k]); }

typedef void (*PortFn)(Call&);

struct Test {
    const char* name;  // export
    const char* label;
    Kind self;
    Arg args[4];
    Ret ret;
    Kind ret_kind;
    PortFn port_double, port_float;
};

static void set_st0(Call& c, long double v) { memcpy(c.st0, &v, 10); }

#define PORT(id, ...)                         \
    template <class X>                        \
    static void id(Call& c) {                 \
        using MM = Math<X>;                   \
        (void)sizeof(MM);                     \
        __VA_ARGS__;                          \
    }
#define PORTS(id) &id<double>, &id<float>

// Cc3Matrix
PORT(p_m3mul, copy_dwords(R<Cc3Matrix>(c), MM::mat3_mul(S<Cc3Matrix>(c), O<Cc3Matrix>(c, 0))))
PORT(p_m3assign, copy_dwords(S<Cc3Matrix>(c), O<Cc3Matrix>(c, 0)))
PORT(p_m3inverse, copy_dwords(R<Cc3Matrix>(c), MM::mat3_inverse(S<Cc3Matrix>(c))))
PORT(p_m3invert, copy_dwords(S<Cc3Matrix>(c), MM::mat3_inverse(S<Cc3Matrix>(c)));
     copy_dwords(R<Cc3Matrix>(c), S<Cc3Matrix>(c)))
PORT(p_m3identity, float* m = S<Cc3Matrix>(c).m; for (int k = 0; k < 9; ++k) m[k] = 0;
     m[0] = m[4] = m[8] = c.f[0])
PORT(p_m3mulrow, MM::mat3_multiply_row(S<Cc3Matrix>(c), c.i[0], c.f[1]))
PORT(p_m3addrow, MM::mat3_add_row(S<Cc3Matrix>(c), c.i[0], c.f[1], c.i[2]))
PORT(p_m3setrow, float* m = S<Cc3Matrix>(c).m; int i = c.i[0]; m[i] = c.f[1], m[i + 3] = c.f[2], m[i + 6] = c.f[3])
PORT(p_m3setcol, float* m = S<Cc3Matrix>(c).m; int i = c.i[0];
     m[3 * i] = c.f[1], m[3 * i + 1] = c.f[2], m[3 * i + 2] = c.f[3])
PORT(p_m3transpose, for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j)
         R<Cc3Matrix>(c).m[3 * i + j] = S<Cc3Matrix>(c).m[3 * j + i])
PORT(p_m3mulvec, copy_dwords(R<CcCoord3d>(c), MM::mat3_mul_vec(S<Cc3Matrix>(c), O<CcCoord3d>(c, 0))))
PORT(p_m3ortho, MM::mat3_ortho_normalize(S<Cc3Matrix>(c)))
// CcCoord3d
PORT(p_cbsrt, copy_dwords(R<CcCoord3d>(c), MM::coord_change_base_srt(S<CcCoord3d>(c), O<CcSRT>(c, 0), O<CcSRT>(c, 1))))
PORT(p_cbrot,
     copy_dwords(R<CcCoord3d>(c), MM::coord_change_base_rot(S<CcCoord3d>(c), O<CcMatrixRot>(c, 0), O<CcMatrixRot>(c, 1))))
PORT(p_crotvec, MM::coord_rotate_by_vector(S<CcCoord3d>(c), O<CcCoord3d>(c, 0), c.f[1]))
// CcMatrixRot
PORT(p_rassign, copy_dwords(S<CcMatrixRot>(c), O<CcMatrixRot>(c, 0)))
PORT(p_rreset, MM::rot_reset(S<CcMatrixRot>(c)))
PORT(p_rfastnorm, MM::rot_fast_normalize(S<CcMatrixRot>(c)))
PORT(p_rscaleby, MM::rot_scale_by(S<CcMatrixRot>(c), c.f[0]))
PORT(p_rscaleto, MM::rot_scale_to(S<CcMatrixRot>(c), c.f[0]))
PORT(p_rx, MM::rot_x(S<CcMatrixRot>(c), c.f[0]))
PORT(p_ry, MM::rot_y(S<CcMatrixRot>(c), c.f[0]))
PORT(p_rz, MM::rot_z(S<CcMatrixRot>(c), c.f[0]))
PORT(p_raxisrot, MM::rot_by_axis_rot(S<CcMatrixRot>(c), O<CcAxisRot>(c, 0)))
PORT(p_rvec, MM::rot_by_vector(S<CcMatrixRot>(c), O<CcCoord3d>(c, 0), c.f[1]))
PORT(p_rmat, MM::rot_by_matrix(S<CcMatrixRot>(c), O<CcMatrixRot>(c, 0)))
PORT(p_rmatself, MM::rot_by_matrix(S<CcMatrixRot>(c), S<CcMatrixRot>(c)))
PORT(p_rbase, MM::rot_convert_to_base(S<CcMatrixRot>(c), O<CcMatrixRot>(c, 0)))
PORT(p_rbaseself, MM::rot_convert_to_base(S<CcMatrixRot>(c), S<CcMatrixRot>(c)))
PORT(p_rfromaxis, MM::rot_reset(S<CcMatrixRot>(c)); MM::rot_by_axis_rot(S<CcMatrixRot>(c), O<CcAxisRot>(c, 0)))
PORT(p_rfromaxiss, MM::rot_reset(S<CcMatrixRot>(c)); MM::rot_by_axis_rot(S<CcMatrixRot>(c), O<CcAxisRot>(c, 0));
     MM::rot_scale_by(S<CcMatrixRot>(c), c.f[1]))
PORT(p_rfromquat, MM::rot_from_quat(S<CcMatrixRot>(c), O<CcQuaternion>(c, 0)))
PORT(p_rfromquats, MM::rot_from_quat_scaled(S<CcMatrixRot>(c), O<CcQuaternion>(c, 0), c.f[1]))
PORT(p_rinvert, MM::rot_invert(S<CcMatrixRot>(c)))
PORT(p_rortho, MM::rot_ortho_normalize(S<CcMatrixRot>(c)))
// The float variant (the native port's arithmetic) takes the portable asin.
PORT(p_raxisang, const X arg = MM::rot_axis_rotation_arg(S<CcMatrixRot>(c), O<CcCoord3d>(c, 0));
     set_st0(c, sizeof(X) == 4 ? (long double)pux::cc::ptrig::asin_pc24((float)arg) : ci_asin(arg)))
PORT(p_rinverse, copy_dwords(R<CcMatrixRot>(c), MM::rot_inverse(S<CcMatrixRot>(c))))
PORT(p_rassign3, CcMatrixRot& m = S<CcMatrixRot>(c); for (int k = 0; k < 9; ++k) m.m[k] = O<Cc3Matrix>(c, 0).m[k];
     m.scale = m.inv_scale2 = 1.0f; MM::rot_ortho_normalize(m))
PORT(p_requal, c.eax = MM::rot_equal(S<CcMatrixRot>(c), O<CcMatrixRot>(c, 0)))
PORT(p_rtranspose, CcMatrixRot& r = R<CcMatrixRot>(c); const CcMatrixRot& m = S<CcMatrixRot>(c);
     for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.m[3 * i + j] = m.m[3 * j + i];
     r.scale = m.scale; r.inv_scale2 = m.inv_scale2)
// CcAxisRot
PORT(p_actor, S<CcAxisRot>(c).order = 0)
PORT(p_aassign, copy_dwords(S<CcAxisRot>(c), O<CcAxisRot>(c, 0)))
PORT(p_aset, CcAxisRot& a = S<CcAxisRot>(c); a.x = c.f[0], a.y = c.f[1], a.z = c.f[2])
PORT(p_adir, MM::axis_from_direction(S<CcAxisRot>(c), O<CcCoord3d>(c, 0)))
PORT(p_amat, MM::axis_from_matrix(S<CcAxisRot>(c), O<CcMatrixRot>(c, 0)))
// CcSRT
PORT(p_sassign, copy_dwords(S<CcSRT>(c), O<CcSRT>(c, 0)))
PORT(p_sassign3, CcSRT& s = S<CcSRT>(c); for (int k = 0; k < 9; ++k) s.m[k] = O<Cc3Matrix>(c, 0).m[k];
     s.scale = s.inv_scale2 = 1.0f)
PORT(p_scopy, CcMatrixRot& m = O<CcMatrixRot>(c, 0); MM::copy_rot(S<CcSRT>(c), m.m, m.scale, m.inv_scale2))
PORT(p_sinherit, MM::srt_inherit(S<CcSRT>(c), O<CcSRT>(c, 0), O<CcSRT>(c, 1)))
PORT(p_sinheritself, MM::srt_inherit(S<CcSRT>(c), S<CcSRT>(c), O<CcSRT>(c, 1)))
PORT(p_sinheritrot, MM::srt_inherit_rot(S<CcSRT>(c), O<CcSRT>(c, 0), O<CcMatrixRot>(c, 1), O<CcCoord3d>(c, 2)))
// CcQuaternion
PORT(p_qassign, copy_dwords(S<CcQuaternion>(c), O<CcQuaternion>(c, 0)))
PORT(p_qreset, float* q = S<CcQuaternion>(c).q; q[0] = 1.0f, q[1] = q[2] = q[3] = 0)
PORT(p_qset, float* q = S<CcQuaternion>(c).q; for (int k = 0; k < 4; ++k) q[k] = c.f[k])
PORT(p_qapply, MM::quat_apply(S<CcQuaternion>(c), O<CcQuaternion>(c, 0)))
PORT(p_qapplyself, MM::quat_apply(S<CcQuaternion>(c), S<CcQuaternion>(c)))
PORT(p_qnorm, MM::quat_normalize(S<CcQuaternion>(c)))
PORT(p_qmatrix, copy_dwords(R<Cc3Matrix>(c), MM::quat_to_matrix(S<CcQuaternion>(c))))
PORT(p_qscaled, copy_dwords(R<CcQuaternion>(c), MM::quat_scaled(S<CcQuaternion>(c), c.f[0])))
PORT(p_qadd, copy_dwords(R<CcQuaternion>(c), MM::quat_add(S<CcQuaternion>(c), O<CcQuaternion>(c, 0))))
PORT(p_qmix, copy_dwords(R<CcQuaternion>(c), MM::quat_mix(S<CcQuaternion>(c), O<CcQuaternion>(c, 0), c.f[1])))
PORT(p_qdot, set_st0(c, MM::quat_dot(S<CcQuaternion>(c), O<CcQuaternion>(c, 0))))
PORT(p_qfrommat, MM::quat_from_matrix(S<CcQuaternion>(c), O<CcMatrixRot>(c, 0)))

// Everything here must be constant-initialised: no CRT, so no static constructors.
struct RawConWord {
    u32 head;
};

// CcODE, CcRigidBody
template <class X>
static void rb_euler(CcRigidBody& b, float dt) {
    using PP = Phys<X>;
    PP::euler(b, dt, [&](float* y, float* yd) { PP::rb_derive(b, y, yd); }, [&] { PP::rb_post(b); });
}
template <class X>
static void rb_runge(CcRigidBody& b, float dt) {
    using PP = Phys<X>;
    PP::runge(b, dt, [&](float* y, float* yd) { PP::rb_derive(b, y, yd); }, [&] { PP::rb_post(b); });
}
template <class X>
static void rb_collide(CcRigidBody& b, CcCoord3d& p, CcCoord3d& n, float e) {
    using PP = Phys<X>;
    PP::rb_static_collision(b, p, n, e, [&](CcCoord3d& j, CcCoord3d& q) { PP::rb_impulse(b, j, q, 0); });
}
#define RB S<CcRigidBody>(c)
#define PH Phys<X>
static void set_token(Call& c, u32 t) { memcpy(c.self, &t, 4); }
PORT(p_odector, set_token(c, kTokenOde); S<CcODE>(c).count = 0)
PORT(p_odecopy, set_token(c, kTokenOde); S<CcODE>(c).count = O<CcODE>(c, 0).count;
     S<CcODE>(c).state_offset = O<CcODE>(c, 0).state_offset)
PORT(p_odeassign, S<CcODE>(c).count = O<CcODE>(c, 0).count; S<CcODE>(c).state_offset = O<CcODE>(c, 0).state_offset)
PORT(p_euler, rb_euler<X>(RB, c.f[0]))
PORT(p_runge, rb_runge<X>(RB, c.f[0]))
PORT(p_rbctor, set_token(c, kTokenRb); PH::rb_construct(RB))
PORT(p_rbcopy, set_token(c, kTokenRb); PH::rb_copy(RB, O<CcRigidBody>(c, 0)))
PORT(p_rbassign, PH::rb_copy(RB, O<CcRigidBody>(c, 0)))
PORT(p_rbreset, PH::rb_reset_force(RB))
PORT(p_rbblock, PH::rb_add_block(RB, O<CcCoord3d>(c, 0), c.f[1]))
PORT(p_rbparticle, PH::rb_add_particle(RB, c.f[0], c.f[1], c.f[2], c.f[3]))
PORT(p_rbpost, PH::rb_post(RB))
PORT(p_rbderive, PH::rb_derive(RB, &c.self[16], c.out))
PORT(p_rbderive2, PH::rb_derive(RB, c.obj[0], c.out))
PORT(p_rbaux, PH::rb_calc_aux(RB))
PORT(p_rbforceonly, PH::rb_force_only(RB, O<CcCoord3d>(c, 0), c.i[1]))
PORT(p_rbtorque, PH::rb_torque_only(RB, O<CcCoord3d>(c, 0)))
PORT(p_rbforce, PH::rb_force(RB, O<CcCoord3d>(c, 0), O<CcCoord3d>(c, 1), c.i[2]))
PORT(p_rbimpulse, PH::rb_impulse(RB, O<CcCoord3d>(c, 0), O<CcCoord3d>(c, 1), c.i[2]))
PORT(p_rbpointvel, R<CcCoord3d>(c) = PH::rb_point_vel(RB, O<CcCoord3d>(c, 0)))
PORT(p_conctor, S<RawConWord>(c).head = 0)
PORT(p_conassign, S<RawConWord>(c).head = O<RawConWord>(c, 0).head)
PORT(p_planeassign, for (int k = 0; k < 7; ++k) c.self[k] = c.obj[0][k])
PORT(p_rbcollide, rb_collide<X>(RB, O<CcCoord3d>(c, 0), O<CcCoord3d>(c, 1), c.f[2]))

static constexpr Arg kN = {A_NONE, K_NONE};
static constexpr Arg obj(Kind k) { return {A_OBJ, k}; }
static constexpr Arg kF = {A_FLOAT, K_NONE}, kScale = {A_SCALE, K_NONE}, kT = {A_T01, K_NONE},
                 kAng = {A_ANGLE, K_NONE}, kI = {A_INT3, K_NONE}, kCV = {A_COORDVAL, K_COORD},
                 kSelf = {A_SELF, K_NONE}, kState = {A_STATE, K_NONE}, kOut = {A_OUTPTR, K_NONE},
                 kDt = {A_DT, K_NONE}, kFlag = {A_FLAG, K_NONE}, kMass = {A_MASS, K_NONE};

static constexpr Test kTests[] = {
    {"??DCc3Matrix@@QAE?AV0@AAV0@@Z", "Cc3Matrix::operator*(Cc3Matrix&)", K_MAT3, {obj(K_MAT3)}, R_SRET, K_MAT3, PORTS(p_m3mul)},
    {"??4Cc3Matrix@@QAEAAV0@AAV0@@Z", "Cc3Matrix::operator=", K_MAT3, {obj(K_MAT3)}, R_SELF, K_NONE, PORTS(p_m3assign)},
    {"??7Cc3Matrix@@QAE?AV0@XZ", "Cc3Matrix::operator!", K_MAT3, {kN}, R_SRET, K_MAT3, PORTS(p_m3inverse)},
    {"?Invert@Cc3Matrix@@QAE?AV1@XZ", "Cc3Matrix::Invert", K_MAT3, {kN}, R_SRET, K_MAT3, PORTS(p_m3invert)},
    {"?Identity@Cc3Matrix@@QAEXM@Z", "Cc3Matrix::Identity", K_MAT3, {kF}, R_VOID, K_NONE, PORTS(p_m3identity)},
    {"?MultiplyRow@Cc3Matrix@@IAEXHM@Z", "Cc3Matrix::MultiplyRow", K_MAT3, {kI, kF}, R_VOID, K_NONE, PORTS(p_m3mulrow)},
    {"?AddRow@Cc3Matrix@@IAEXHMH@Z", "Cc3Matrix::AddRow", K_MAT3, {kI, kF, kI}, R_VOID, K_NONE, PORTS(p_m3addrow)},
    {"?SetRow@Cc3Matrix@@QAEXHMMM@Z", "Cc3Matrix::SetRow", K_MAT3, {kI, kF, kF, kF}, R_VOID, K_NONE, PORTS(p_m3setrow)},
    {"?SetCol@Cc3Matrix@@QAEXHMMM@Z", "Cc3Matrix::SetCol", K_MAT3, {kI, kF, kF, kF}, R_VOID, K_NONE, PORTS(p_m3setcol)},
    {"?Transpose@Cc3Matrix@@QAE?AV1@XZ", "Cc3Matrix::Transpose", K_MAT3, {kN}, R_SRET, K_MAT3, PORTS(p_m3transpose)},
    {"??DCc3Matrix@@QAE?AVCcCoord3d@@AAV1@@Z", "Cc3Matrix::operator*(CcCoord3d&)", K_MAT3, {obj(K_COORD)}, R_SRET, K_COORD, PORTS(p_m3mulvec)},
    {"?OrthoNormalize@Cc3Matrix@@QAEXXZ", "Cc3Matrix::OrthoNormalize", K_MAT3, {kN}, R_VOID, K_NONE, PORTS(p_m3ortho)},
    {"?ChangeBase@CcCoord3d@@QAE?AV1@PAVCcSRT@@0@Z", "CcCoord3d::ChangeBase(CcSRT*)", K_COORD, {obj(K_SRT), obj(K_SRT)}, R_SRET, K_COORD, PORTS(p_cbsrt)},
    {"?ChangeBase@CcCoord3d@@QAE?AV1@PAVCcMatrixRot@@0@Z", "CcCoord3d::ChangeBase(CcMatrixRot*)", K_COORD, {obj(K_ROT), obj(K_ROT)}, R_SRET, K_COORD, PORTS(p_cbrot)},
    {"?RotateByVector@CcCoord3d@@QAEXV1@M@Z", "CcCoord3d::RotateByVector", K_COORD, {kCV, kAng}, R_VOID, K_NONE, PORTS(p_crotvec)},
    {"??4CcMatrixRot@@QAEAAV0@ABV0@@Z", "CcMatrixRot::operator=", K_ROT, {obj(K_ROT)}, R_SELF, K_NONE, PORTS(p_rassign)},
    {"?Reset@CcMatrixRot@@QAEXXZ", "CcMatrixRot::Reset", K_ROT, {kN}, R_VOID, K_NONE, PORTS(p_rreset)},
    {"?FastNormalize@CcMatrixRot@@QAEXXZ", "CcMatrixRot::FastNormalize", K_ROT, {kN}, R_VOID, K_NONE, PORTS(p_rfastnorm)},
    {"?ScaleBy@CcMatrixRot@@QAEXM@Z", "CcMatrixRot::ScaleBy", K_ROT, {kScale}, R_VOID, K_NONE, PORTS(p_rscaleby)},
    {"?ScaleTo@CcMatrixRot@@QAEXM@Z", "CcMatrixRot::ScaleTo", K_ROT, {kScale}, R_VOID, K_NONE, PORTS(p_rscaleto)},
    {"?RotateByXAxis@CcMatrixRot@@QAEXM@Z", "CcMatrixRot::RotateByXAxis", K_ROT, {kAng}, R_VOID, K_NONE, PORTS(p_rx)},
    {"?RotateByYAxis@CcMatrixRot@@QAEXM@Z", "CcMatrixRot::RotateByYAxis", K_ROT, {kAng}, R_VOID, K_NONE, PORTS(p_ry)},
    {"?RotateByZAxis@CcMatrixRot@@QAEXM@Z", "CcMatrixRot::RotateByZAxis", K_ROT, {kAng}, R_VOID, K_NONE, PORTS(p_rz)},
    {"?RotateByAxisRot@CcMatrixRot@@QAEXAAVCcAxisRot@@@Z", "CcMatrixRot::RotateByAxisRot", K_ROT, {obj(K_AXIS)}, R_VOID, K_NONE, PORTS(p_raxisrot)},
    {"?RotateByVector@CcMatrixRot@@QAEXVCcCoord3d@@M@Z", "CcMatrixRot::RotateByVector", K_ROT, {kCV, kAng}, R_VOID, K_NONE, PORTS(p_rvec)},
    {"?RotateByMatrixRot@CcMatrixRot@@QAEXAAV1@@Z", "CcMatrixRot::RotateByMatrixRot", K_ROT, {obj(K_ROT)}, R_VOID, K_NONE, PORTS(p_rmat)},
    {"?RotateByMatrixRot@CcMatrixRot@@QAEXAAV1@@Z", "CcMatrixRot::RotateByMatrixRot(self)", K_ROT, {kSelf}, R_VOID, K_NONE, PORTS(p_rmatself)},
    {"?ConvertToBase@CcMatrixRot@@QAEXAAV1@@Z", "CcMatrixRot::ConvertToBase", K_ROT, {obj(K_ROT)}, R_VOID, K_NONE, PORTS(p_rbase)},
    {"?ConvertToBase@CcMatrixRot@@QAEXAAV1@@Z", "CcMatrixRot::ConvertToBase(self)", K_ROT, {kSelf}, R_VOID, K_NONE, PORTS(p_rbaseself)},
    {"?FromAxisRot@CcMatrixRot@@QAEXAAVCcAxisRot@@@Z", "CcMatrixRot::FromAxisRot", K_ROT, {obj(K_AXIS)}, R_VOID, K_NONE, PORTS(p_rfromaxis)},
    {"?FromAxisRot@CcMatrixRot@@QAEXAAVCcAxisRot@@M@Z", "CcMatrixRot::FromAxisRot(scaled)", K_ROT, {obj(K_AXIS), kScale}, R_VOID, K_NONE, PORTS(p_rfromaxiss)},
    {"?FromQuat@CcMatrixRot@@QAEXAAVCcQuaternion@@@Z", "CcMatrixRot::FromQuat", K_ROT, {obj(K_QUAT)}, R_VOID, K_NONE, PORTS(p_rfromquat)},
    {"?FromQuat@CcMatrixRot@@QAEXAAVCcQuaternion@@M@Z", "CcMatrixRot::FromQuat(scaled)", K_ROT, {obj(K_QUAT), kScale}, R_VOID, K_NONE, PORTS(p_rfromquats)},
    {"?Invert@CcMatrixRot@@QAEXXZ", "CcMatrixRot::Invert", K_ROT, {kN}, R_VOID, K_NONE, PORTS(p_rinvert)},
    {"?OrthoNormalize@CcMatrixRot@@QAEXXZ", "CcMatrixRot::OrthoNormalize", K_ROT, {kN}, R_VOID, K_NONE, PORTS(p_rortho)},
    {"?GetAxisRotation@CcMatrixRot@@QAEMAAVCcCoord3d@@@Z", "CcMatrixRot::GetAxisRotation", K_ROT, {obj(K_COORD)}, R_ST0, K_NONE, PORTS(p_raxisang)},
    {"??SCcMatrixRot@@QAE?AV0@XZ", "CcMatrixRot::operator~", K_ROT, {kN}, R_SRET, K_ROT, PORTS(p_rinverse)},
    {"??4CcMatrixRot@@QAEAAV0@AAVCc3Matrix@@@Z", "CcMatrixRot::operator=(Cc3Matrix&)", K_ROT, {obj(K_MAT3)}, R_SELF, K_NONE, PORTS(p_rassign3)},
    {"??8CcMatrixRot@@QAE_NAAV0@@Z", "CcMatrixRot::operator==", K_ROT, {obj(K_ROT)}, R_BOOL, K_NONE, PORTS(p_requal)},
    {"?Transpose@CcMatrixRot@@QAE?AV1@XZ", "CcMatrixRot::Transpose", K_ROT, {kN}, R_SRET, K_ROT, PORTS(p_rtranspose)},
    {"??0CcAxisRot@@QAE@XZ", "CcAxisRot::CcAxisRot", K_AXIS, {kN}, R_SELF, K_NONE, PORTS(p_actor)},
    {"??4CcAxisRot@@QAEAAV0@ABV0@@Z", "CcAxisRot::operator=", K_AXIS, {obj(K_AXIS)}, R_SELF, K_NONE, PORTS(p_aassign)},
    {"?Set@CcAxisRot@@QAEXMMM@Z", "CcAxisRot::Set", K_AXIS, {kF, kF, kF}, R_VOID, K_NONE, PORTS(p_aset)},
    {"?FromDirection@CcAxisRot@@QAEXAAVCcCoord3d@@@Z", "CcAxisRot::FromDirection", K_AXIS, {obj(K_COORD)}, R_VOID, K_NONE, PORTS(p_adir)},
    {"?FromMatrixRot@CcAxisRot@@QAEXAAVCcMatrixRot@@@Z", "CcAxisRot::FromMatrixRot", K_AXIS, {obj(K_ROT)}, R_VOID, K_NONE, PORTS(p_amat)},
    {"??4CcSRT@@QAEAAV0@ABV0@@Z", "CcSRT::operator=", K_SRT, {obj(K_SRT)}, R_SELF, K_NONE, PORTS(p_sassign)},
    {"??4CcSRT@@QAEAAV0@AAVCc3Matrix@@@Z", "CcSRT::operator=(Cc3Matrix&)", K_SRT, {obj(K_MAT3)}, R_SELF, K_NONE, PORTS(p_sassign3)},
    {"?CopyMatrixRot@CcSRT@@QAEXAAVCcMatrixRot@@@Z", "CcSRT::CopyMatrixRot", K_SRT, {obj(K_ROT)}, R_VOID, K_NONE, PORTS(p_scopy)},
    {"?InheritParentSRT@CcSRT@@QAEXAAV1@0@Z", "CcSRT::InheritParentSRT(CcSRT&)", K_SRT, {obj(K_SRT), obj(K_SRT)}, R_VOID, K_NONE, PORTS(p_sinherit)},
    {"?InheritParentSRT@CcSRT@@QAEXAAV1@0@Z", "CcSRT::InheritParentSRT(self, CcSRT&)", K_SRT, {kSelf, obj(K_SRT)}, R_VOID, K_NONE, PORTS(p_sinheritself)},
    {"?InheritParentSRT@CcSRT@@QAEXAAV1@AAVCcMatrixRot@@AAVCcCoord3d@@@Z", "CcSRT::InheritParentSRT(CcMatrixRot&)", K_SRT, {obj(K_SRT), obj(K_ROT), obj(K_COORD)}, R_VOID, K_NONE, PORTS(p_sinheritrot)},
    {"??4CcQuaternion@@QAEAAV0@ABV0@@Z", "CcQuaternion::operator=", K_QUAT, {obj(K_QUAT)}, R_SELF, K_NONE, PORTS(p_qassign)},
    {"?Reset@CcQuaternion@@QAEXXZ", "CcQuaternion::Reset", K_QUAT, {kN}, R_VOID, K_NONE, PORTS(p_qreset)},
    {"?Set@CcQuaternion@@QAEXMMMM@Z", "CcQuaternion::Set", K_QUAT, {kF, kF, kF, kF}, R_VOID, K_NONE, PORTS(p_qset)},
    {"?ApplyQuaternion@CcQuaternion@@QAEXAAV1@@Z", "CcQuaternion::ApplyQuaternion", K_QUAT, {obj(K_QUAT)}, R_VOID, K_NONE, PORTS(p_qapply)},
    {"?ApplyQuaternion@CcQuaternion@@QAEXAAV1@@Z", "CcQuaternion::ApplyQuaternion(self)", K_QUAT, {kSelf}, R_VOID, K_NONE, PORTS(p_qapplyself)},
    {"?Normalize@CcQuaternion@@QAEXXZ", "CcQuaternion::Normalize", K_QUAT, {kN}, R_VOID, K_NONE, PORTS(p_qnorm)},
    {"?TransformToMatrix@CcQuaternion@@QAE?AVCc3Matrix@@XZ", "CcQuaternion::TransformToMatrix", K_QUAT, {kN}, R_SRET, K_MAT3, PORTS(p_qmatrix)},
    {"??DCcQuaternion@@QAE?AV0@M@Z", "CcQuaternion::operator*(float)", K_QUAT, {kF}, R_SRET, K_QUAT, PORTS(p_qscaled)},
    {"??HCcQuaternion@@QAE?AV0@AAV0@@Z", "CcQuaternion::operator+", K_QUAT, {obj(K_QUAT)}, R_SRET, K_QUAT, PORTS(p_qadd)},
    {"?Mix@CcQuaternion@@QAE?AV1@AAV1@M@Z", "CcQuaternion::Mix", K_QUAT, {obj(K_QUAT), kT}, R_SRET, K_QUAT, PORTS(p_qmix)},
    {"??DCcQuaternion@@QAEMAAV0@@Z", "CcQuaternion::operator*(CcQuaternion&)", K_QUAT, {obj(K_QUAT)}, R_ST0, K_NONE, PORTS(p_qdot)},
    {"?FromMatrix@CcQuaternion@@QAEXAAVCcMatrixRot@@@Z", "CcQuaternion::FromMatrix", K_QUAT, {obj(K_ROT)}, R_VOID, K_NONE, PORTS(p_qfrommat)},
    {"??0CcODE@@QAE@XZ", "CcODE::CcODE", K_ODE, {kN}, R_SELF, K_NONE, PORTS(p_odector)},
    {"??0CcODE@@QAE@ABV0@@Z", "CcODE::CcODE(const CcODE&)", K_ODE, {obj(K_ODE)}, R_SELF, K_NONE, PORTS(p_odecopy)},
    {"??4CcODE@@QAEAAV0@ABV0@@Z", "CcODE::operator=", K_ODE, {obj(K_ODE)}, R_SELF, K_NONE, PORTS(p_odeassign)},
    {"?EulerODE@CcODE@@QAEXM@Z", "CcODE::EulerODE (rigid body)", K_RB, {kDt}, R_VOID, K_NONE, PORTS(p_euler)},
    {"?RungeODE@CcODE@@QAEXM@Z", "CcODE::RungeODE (rigid body)", K_RB, {kDt}, R_VOID, K_NONE, PORTS(p_runge)},
    {"??0CcRigidBody@@QAE@XZ", "CcRigidBody::CcRigidBody", K_RB, {kN}, R_SELF, K_NONE, PORTS(p_rbctor)},
    {"??0CcRigidBody@@QAE@ABV0@@Z", "CcRigidBody::CcRigidBody(const&)", K_RB, {obj(K_RB)}, R_SELF, K_NONE, PORTS(p_rbcopy)},
    {"??4CcRigidBody@@QAEAAV0@AAV0@@Z", "CcRigidBody::operator=", K_RB, {obj(K_RB)}, R_SELF, K_NONE, PORTS(p_rbassign)},
    {"?ResetForceAndTorque@CcRigidBody@@QAEXXZ", "CcRigidBody::ResetForceAndTorque", K_RB, {kN}, R_VOID, K_NONE, PORTS(p_rbreset)},
    {"?AddMassiveBlock@CcRigidBody@@QAEXAAVCcCoord3d@@M@Z", "CcRigidBody::AddMassiveBlock", K_RB, {obj(K_COORD), kMass}, R_VOID, K_NONE, PORTS(p_rbblock)},
    {"?AddMassiveParticle@CcRigidBody@@QAEXMMMM@Z", "CcRigidBody::AddMassiveParticle", K_RB, {kF, kF, kF, kMass}, R_VOID, K_NONE, PORTS(p_rbparticle)},
    {"?PostODE@CcRigidBody@@MAEXXZ", "CcRigidBody::PostODE", K_RB, {kN}, R_VOID, K_NONE, PORTS(p_rbpost)},
    {"?Derive@CcRigidBody@@MAEXQAM0@Z", "CcRigidBody::Derive(own state)", K_RB, {kState, kOut}, R_VOID, K_NONE, PORTS(p_rbderive)},
    {"?Derive@CcRigidBody@@MAEXQAM0@Z", "CcRigidBody::Derive(other state)", K_RB, {obj(K_STATE), kOut}, R_VOID, K_NONE, PORTS(p_rbderive2)},
    {"?CalcAuxiliary@CcRigidBody@@QAEXXZ", "CcRigidBody::CalcAuxiliary", K_RB, {kN}, R_VOID, K_NONE, PORTS(p_rbaux)},
    {"?ApplyForceOnly@CcRigidBody@@QAEXAAVCcCoord3d@@H@Z", "CcRigidBody::ApplyForceOnly", K_RB, {obj(K_COORD), kFlag}, R_VOID, K_NONE, PORTS(p_rbforceonly)},
    {"?ApplyTorqueOnly@CcRigidBody@@QAEXAAVCcCoord3d@@@Z", "CcRigidBody::ApplyTorqueOnly", K_RB, {obj(K_COORD)}, R_VOID, K_NONE, PORTS(p_rbtorque)},
    {"?ApplyForce@CcRigidBody@@QAEXAAVCcCoord3d@@0H@Z", "CcRigidBody::ApplyForce", K_RB, {obj(K_COORD), obj(K_COORD), kFlag}, R_VOID, K_NONE, PORTS(p_rbforce)},
    {"?ApplyImpulse@CcRigidBody@@QAEXAAVCcCoord3d@@0H@Z", "CcRigidBody::ApplyImpulse", K_RB, {obj(K_COORD), obj(K_COORD), kFlag}, R_VOID, K_NONE, PORTS(p_rbimpulse)},
    {"?GetPointVel@CcRigidBody@@QAE?AVCcCoord3d@@AAV2@@Z", "CcRigidBody::GetPointVel", K_RB, {obj(K_COORD)}, R_SRET, K_COORD, PORTS(p_rbpointvel)},
    {"??0CcConstraint@@QAE@XZ", "CcConstraint::CcConstraint", K_CON, {kN}, R_SELF, K_NONE, PORTS(p_conctor)},
    {"??4CcConstraint@@QAEAAV0@ABV0@@Z", "CcConstraint::operator=", K_CON, {obj(K_CON)}, R_SELF, K_NONE, PORTS(p_conassign)},
    {"??4CcConstraintPlane@@QAEAAV0@ABV0@@Z", "CcConstraintPlane::operator=", K_PLANE, {obj(K_PLANE)}, R_SELF, K_NONE, PORTS(p_planeassign)},
    {"?StaticCollision@CcRigidBody@@QAEXAAVCcCoord3d@@0M@Z", "CcRigidBody::StaticCollision", K_RB, {obj(K_COORD), obj(K_COORD), kT}, R_VOID, K_NONE, PORTS(p_rbcollide)},
};
static const int kNumTests = sizeof(kTests) / sizeof(kTests[0]);

// ---- running and comparing ------------------------------------------------

static void gen_call(const Test& t, Call& c) {
    memset(&c, 0, sizeof c);
    gen_object(t.self, c.self);
    for (int k = 0; k < 4; ++k) {
        const Arg& a = t.args[k];
        switch (a.type) {
        case A_OBJ:
        case A_COORDVAL:
            gen_object(a.kind, c.obj[k]);
            break;
        case A_FLOAT: c.f[k] = gen_float(); break;
        case A_SCALE: c.f[k] = (rnd() % 10 < 8) ? uniform(0.1, 4) : gen_float(); break;
        case A_T01: c.f[k] = (rnd() % 10 < 8) ? uniform(0, 1) : gen_float(); break;
        case A_ANGLE: c.f[k] = gen_angle(); break;
        case A_INT3: c.i[k] = (int)(rnd() % 3); break;
        case A_DT: c.f[k] = (rnd() % 10 < 9) ? uniform(0.0005, 0.05) : gen_float(); break;
        case A_FLAG: c.i[k] = (int)(rnd() % 2); break;
        case A_MASS: c.f[k] = (rnd() % 10 < 9) ? uniform(0.1, 2000) : gen_float(); break;
        default: break;
        }
    }
    // operator==: equal (or nearly) matrices too
    if (t.ret == R_BOOL && rnd() % 3 == 0) {
        memcpy(c.obj[0], c.self, 44);
        if (rnd() % 2) c.obj[0][rnd() % 9] = gen_float();
    }
    for (int k = 0; k < 16; ++k) c.out[k] = bits(0xcdcdcdcd);  // sret canary
}

static void call_dll(const void* fn, const Test& t, Call& c) {
    u32 args[16];
    int n = 0;
    if (t.ret == R_SRET) args[n++] = (u32)c.out;
    for (int k = 0; k < 4; ++k) {
        const Arg& a = t.args[k];
        switch (a.type) {
        case A_OBJ: args[n++] = (u32)c.obj[k]; break;
        case A_SELF: args[n++] = (u32)c.self; break;
        case A_FLOAT:
        case A_SCALE:
        case A_T01:
        case A_ANGLE:
        case A_DT:
        case A_MASS: args[n++] = bits_of(c.f[k]); break;
        case A_INT3:
        case A_FLAG: args[n++] = (u32)c.i[k]; break;
        case A_STATE: args[n++] = (u32)&c.self[16]; break;
        case A_OUTPTR: args[n++] = (u32)c.out; break;
        case A_COORDVAL:
            for (int j = 0; j < 3; ++j) args[n++] = bits_of(c.obj[k][j]);
            break;
        default: break;
        }
    }
    c.eax = call_thiscall(fn, c.self, args, n, t.ret == R_ST0 ? c.st0 : nullptr);
    if (t.ret == R_BOOL) c.eax &= 0xff;
    if (t.ret == R_SELF) c.eax = c.eax == (u32)c.self;
    if (t.ret == R_SRET) c.eax = c.eax == (u32)c.out;
}

static i64 ord(u32 b) { return (b & 0x80000000u) ? -(i64)(b & 0x7fffffffu) : (i64)b; }
static i64 ulp(u32 a, u32 b) {
    const bool na = (a & 0x7fffffff) > 0x7f800000, nb = (b & 0x7fffffff) > 0x7f800000;
    if (na || nb) return (na && nb) ? 0 : (i64)1 << 32;
    const i64 d = ord(a) - ord(b);
    return d < 0 ? -d : d;
}
static float st0_float(const unsigned char* st0) {
    long double v;
    memcpy(&v, st0, 10);
    return (float)v;
}

// Words compared per test: self, objects (when the call may write them), sret.
struct Diff {
    bool exact;
    i64 max_ulp;
};
static Diff compare(const Test& t, const Call& a, const Call& b, bool full_st0) {
    Diff d = {true, 0};
    auto words = [&](const float* x, const float* y, int n) {
        for (int k = 0; k < n; ++k) {
            const u32 p = bits_of(x[k]), q = bits_of(y[k]);
            if (p != q) {
                d.exact = false;
                const i64 u = ulp(p, q);
                if (u > d.max_ulp) d.max_ulp = u;
            }
        }
    };
    words(a.self, b.self, 64);
    for (int k = 0; k < 4; ++k) words(a.obj[k], b.obj[k], 64);
    words(a.out, b.out, 16);
    if (t.ret == R_ST0) {
        if (full_st0) {
            if (memcmp(a.st0, b.st0, 10)) {
                d.exact = false;
                const i64 u = ulp(bits_of(st0_float(a.st0)), bits_of(st0_float(b.st0)));
                if (u > d.max_ulp) d.max_ulp = u;
            }
        } else {
            const float x = st0_float(a.st0), y = st0_float(b.st0);
            words(&x, &y, 1);
        }
    }
    if (t.ret == R_BOOL || t.ret == R_SELF || t.ret == R_SRET)
        if (a.eax != b.eax) d.exact = false, d.max_ulp = (i64)1 << 32;
    return d;
}

struct Stat {
    u32 n, exact, over1, leaks;
    i64 max_ulp;
};
static void add(Stat& s, const Diff& d) {
    ++s.n;
    if (d.exact) ++s.exact;
    if (d.max_ulp > 1) ++s.over1;
    if (d.max_ulp > s.max_ulp) s.max_ulp = d.max_ulp;
}

static void dump(const char* what, const Call& c, const Test& t) {
    printf("    %-6s self", what);
    for (int k = 0; k < kWords[t.self]; ++k) printf(" %08x", bits_of(c.self[k]));
    if (t.ret == R_SRET) {
        printf("  ret");
        for (int k = 0; k < kWords[t.ret_kind]; ++k) printf(" %08x", bits_of(c.out[k]));
    }
    if (t.ret == R_ST0) {
        printf("  st0 ");
        for (int k = 9; k >= 0; --k) printf("%02x", c.st0[k]);
    }
    if (t.ret == R_BOOL || t.ret == R_SELF || t.ret == R_SRET) printf("  eax %u", c.eax);
    printf("\n");
}
static void dump_inputs(const Call& c, const Test& t) {
    printf("    in     self");
    for (int k = 0; k < kWords[t.self]; ++k) printf(" %08x", bits_of(c.self[k]));
    for (int k = 0; k < 4; ++k) {
        const Arg& a = t.args[k];
        if (a.type == A_OBJ || a.type == A_COORDVAL) {
            printf("  arg%d", k);
            for (int j = 0; j < kWords[a.kind]; ++j) printf(" %08x", bits_of(c.obj[k][j]));
        } else if (a.type == A_INT3 || a.type == A_FLAG) {
            printf("  arg%d %d", k, c.i[k]);
        } else if (a.type != A_NONE && a.type != A_SELF && a.type != A_STATE && a.type != A_OUTPTR) {
            printf("  arg%d %08x", k, bits_of(c.f[k]));
        }
    }
    printf("\n");
}

static const char* next_arg(const char*& p, char* buf) {
    while (*p == ' ') ++p;
    if (!*p) return nullptr;
    int n = 0;
    const bool q = *p == '"';
    if (q) ++p;
    while (*p && (q ? *p != '"' : *p != ' ') && n < 255) buf[n++] = *p++;
    if (q && *p) ++p;
    buf[n] = 0;
    return buf;
}

static void normalize_vft(Call& c) {
    u32 w;
    memcpy(&w, c.self, 4);
    for (int d = 0; d < 2; ++d) {
        if (w == g_vft[d][0]) w = kTokenOde;
        if (w == g_vft[d][1]) w = kTokenRb;
    }
    memcpy(c.self, &w, 4);
}

#include "sim.inc"
#include "constraint.inc"
#include "line.inc"
#include "collided.inc"
#include "sphere.inc"
#include "obb.inc"
#include "polylist.inc"
#include "mesh.inc"
#include "strings.inc"
#include "streams.inc"
#include "srtnode.inc"
#include "bspbuild.inc"
#include "loadscene.inc"
#include "geometry.inc"
#include "objects.inc"
#include "rooms.inc"
#include "clip.inc"
#include "shape.inc"
#include "polypaint.inc"
#include "objpoly.inc"
#include "renderlist.inc"
#include "projector.inc"
#include "sprite.inc"
#include "lens.inc"
#include "camera.inc"
#include "gtformat.inc"
#include "gtimage.inc"
#include "gtfile.inc"
#include "gttexture.inc"
#include "gtdevice.inc"
#include "loadtest.inc"
#include "scenemath.inc"

static void guard_cleanup() {
    g_arena_on = false;
    room_test::room_restore();
}

// A crash: the exception code and address (EXCEPTION_POINTERS ->
// EXCEPTION_RECORD: code at +0, address at +0xc), then the process ends.
static long __stdcall crash_report(void* info) {
    const u32* rec = *(const u32* const*)info;
    const unsigned char* ctx = ((const unsigned char* const*)info)[1];  // x86 CONTEXT
    const auto reg = [&](int off) { return *(const u32*)(ctx + off); };
    printf("\ncrash: exception %08x at %08x (address %08x)\n", rec[0], rec[3], rec[4] >= 2 ? rec[6] : 0);
    printf("  eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x ebp %08x esp %08x\n", reg(0xb0), reg(0xa4),
           reg(0xac), reg(0xa8), reg(0xa0), reg(0x9c), reg(0xb4), reg(0xc4));
    fflush(nullptr);
    return 1;  // EXCEPTION_EXECUTE_HANDLER
}

static int run() {
    SetErrorMode(0x0003);  // SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX: a crash ends the process
    SetUnhandledExceptionFilter((void*)&crash_report);   // after printing where
    int iterations = 20000, examples = 0;
    const char* filter = nullptr;
    static char filter_buf[256];
    {
        const char* p = GetCommandLineA();
        char buf[256];
        next_arg(p, buf);  // program name
        while (next_arg(p, buf)) {
            if (buf[0] == '-' && buf[1] == 'v') examples = 3, g_verbose_crashes = true;
            else if (buf[0] == '-' && buf[1] == 'n') g_no_special = true;
            else if (buf[0] >= '0' && buf[0] <= '9') iterations = atoi(buf);
            else {
                memcpy(filter_buf, buf, 256);
                filter = filter_buf;
            }
        }
    }
    printf("loading CcOrig.dll\n");
    fflush(nullptr);
    void* orig = LoadLibraryA("CcOrig.dll");
    printf("loading Cc.dll\n");
    fflush(nullptr);
    void* ours = LoadLibraryA("Cc.dll");
    if (!orig || !ours) {
        printf("needs CcOrig.dll (the original) and Cc.dll (ours) in this folder\n");
        return 2;
    }
    g_vft[0][0] = (u32)GetProcAddress(orig, "??_7CcODE@@6B@");
    g_vft[0][1] = (u32)GetProcAddress(orig, "??_7CcRigidBody@@6B@");
    g_vft[1][0] = (u32)GetProcAddress(ours, "??_7CcODE@@6B@");
    g_vft[1][1] = (u32)GetProcAddress(ours, "??_7CcRigidBody@@6B@");
    static const struct {
        unsigned short cw;
        const char* name;
    } kModes[] = {{0x027f, "pc53"}, {0x007f, "pc24"}, {0x037f, "pc64"}};
    printf("ccdiff: %d calls per function and precision mode\n", iterations);
    fflush(nullptr);
    int failures = 0;
    for (const auto& mode : kModes) {
        printf("\n== %s (x87 control word %04x)\n", mode.name, mode.cw);
        printf("%-42s %8s %12s %22s %22s\n", "function", "calls", "dll", "double: exact >1ulp max",
               "float: exact >1ulp max");
        for (int ti = 0; ti < kNumTests; ++ti) {
            const Test& t = kTests[ti];
            if (filter && !filter_hit(t.label, filter)) continue;
            const void* fo = GetProcAddress(orig, t.name);
            const void* fn = GetProcAddress(ours, t.name);
            if (!fo || !fn) {
                printf("%-42s missing export\n", t.label);
                ++failures;
                continue;
            }
            if (fo == fn) {
                printf("%-42s forwarded (not ours yet)\n", t.label);
                continue;
            }
            printf("%-42s ", t.label);
            fflush(nullptr);
            g_rng = 0x9e3779b97f4a7c15ull ^ ((u64)ti << 32) ^ mode.cw;
            Stat sd = {}, s2 = {}, s1 = {};
            int shown = 0;
            for (int it = 0; it < iterations; ++it) {
                static Call in, a, b, x, y;  // static: no __chkstk without a CRT
                gen_call(t, in);
                a = in, b = in, x = in, y = in;
                const int cls = t.self == K_ODE ? 0 : t.self == K_RB ? 1 : -1;
                if (cls >= 0) {
                    memcpy(a.self, &g_vft[0][cls], 4);
                    memcpy(b.self, &g_vft[1][cls], 4);
                    set_token(x, cls ? kTokenRb : kTokenOde);
                    set_token(y, cls ? kTokenRb : kTokenOde);
                }
                set_cw(mode.cw);
                call_dll(fo, t, a);
                if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(mode.cw);
                call_dll(fn, t, b);
                if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(mode.cw);
                t.port_double(x);
                t.port_float(y);
                set_cw(mode.cw);
                normalize_vft(a);
                normalize_vft(b);
                if (t.ret == R_SELF) x.eax = y.eax = 1;
                if (t.ret == R_SRET) x.eax = y.eax = 1;
                const Diff dd = compare(t, a, b, true);
                add(sd, dd);
                add(s2, compare(t, a, x, false));
                add(s1, compare(t, a, y, false));
                if (!dd.exact && shown < examples) {
                    ++shown;
                    printf("  mismatch %d:\n", it);
                    dump_inputs(in, t);
                    dump("orig", a, t);
                    dump("dll", b, t);
                }
            }
            char dll[32];
            if (sd.exact == sd.n && !sd.leaks)
                memcpy(dll, "exact", 6);
            else
                ++failures, dll[0] = 0;
            if (!dll[0]) {
                char* p = dll;
                const char* s = "DIFF ";
                while (*s) *p++ = *s++;
                u32 v = sd.n - sd.exact, div = 1000000000;
                bool started = false;
                for (; div; div /= 10) {
                    const u32 dgt = v / div;
                    if (dgt || started || div == 1) *p++ = (char)('0' + dgt), started = true;
                    v %= div;
                }
                if (sd.leaks) *p++ = '!';
                *p = 0;
            }
            printf("%8u %12s %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d\n", sd.n, dll,
                   100.0 * s2.exact / s2.n, s2.over1, s2.max_ulp, 100.0 * s1.exact / s1.n, s1.over1,
                   s1.max_ulp);
            fflush(nullptr);
        }
        if (!filter || filter_hit("simulation", filter)) failures += run_simulations(orig, ours, mode.cw);
        failures += run_constraints(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_collided(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_lines(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_spheres(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_obbs(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_polylists(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_meshes(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_strings(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_streams(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_srtnodes(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_bsp(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_loaded(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_geometry(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_objects(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_rooms(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_clip(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_shapes(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_paints(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_objpolys(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_renderlist(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_projectors(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_sprites(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_lens(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_camera(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_gtformat(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_gtimage(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_gtfile(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_gttexture(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_gtdevice(orig, ours, mode.cw, iterations, filter, examples);
        failures += run_scenemath(mode.cw, iterations, filter, examples);
        failures += run_helpers(mode.cw, iterations, filter);
        if (mode.cw == 0x027f) failures += run_load(orig, ours, examples, filter);  // no float maths to speak of
        if (g_crash_skips) printf("\n%u cases skipped: the original crashed in them\n", g_crash_skips);
        g_crash_skips = 0;
    }
    printf("\n%s\n", failures ? "FAIL: our Cc.dll differs from the original" : "OK: our Cc.dll matches the original bit for bit");
    return failures ? 1 : 0;
}

// msvcrt buffers stdout when it is a pipe (as over SSH); exit() flushes it.
extern "C" void mainCRTStartup() { exit(run()); }
