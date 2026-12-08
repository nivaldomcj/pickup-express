// Cc.dll's GtTexture, GtTextureReference, GtTexturePath and GtTextureGroup
// (gttexture.h), following the original's code (addresses below;
// docs/port/cc-replacement.md, "Step 4.6.3"; docs/engine/engine-cc.md, "Textures and fonts").
#include "gttexture.h"

#include "ccmath_impl.h"
#include "probe.h"
#include "release.h"
#include "x87mem.h"
#include "gtvcall.h"

extern "C" {
void __cdecl free(void* p);
char* __cdecl _strdup(const char* s);
int __cdecl _stricmp(const char* a, const char* b);
int __cdecl sprintf(char* buf, const char* fmt, ...);
int __cdecl vsprintf(char* buf, const char* fmt, __builtin_va_list ap);
extern void* const cc_imp_ftol_tex __asm__("__imp___ftol");
}

inline void* operator new(decltype(sizeof 0), void* p) noexcept { return p; }

namespace {
using X = pux::cc::Real;
using pux::cc::pue1;
namespace nf = pux::cc::nf;

inline int ftol(X v) {  // msvcrt's _ftol: truncation, ST(0) popped
#ifdef CC_PORTABLE
    return pux::cc::x87::ftol_portable(v);
#else
    int r;
    __asm__ volatile("call *%1" : "=a"(r) : "m"(cc_imp_ftol_tex), "t"(v) : "edx", "ecx", "st", "memory");
    return r;
#endif
}
// The device's list of textures (GtDevice + 0x3c) and its vftable.
inline Ptr32<GtTexture>& textures_of(GtDevice* d) { return vfield<Ptr32<GtTexture>>(d, 0x3c); }
inline void* slot(GtDevice* d, unsigned off) { return (*reinterpret_cast<void***>(d))[off / 4]; }  // MSVC target; else gtvcall.h
// A load the compiler can't see through (the original's reads of 0 and 0xc).
inline GtTextureReference* load_at(unsigned a) {
    __asm__("" : "+r"(a));
    return *reinterpret_cast<GtTextureReference* volatile*>(a);
}
// this, which the original tests for 0.
template <class T> inline T* self(T* p) {
    __asm__("" : "+r"(p));
    return p;
}
inline void copy_words(void* d, const void* s, int n) {
    for (int i = 0; i < n; ++i) static_cast<volatile unsigned*>(d)[i] = static_cast<const unsigned*>(s)[i];
}
}  // namespace

// ---- GtTexture (0x84) ---------------------------------------------------------------

GtTexture::GtTexture(GtDevice* d) {  // 0x100455a0
    device = d;
    next = textures_of(d);
    if (next) next->prev = this;
    textures_of(device) = this;
    prev = nullptr;
    refs = nullptr;
    name = nullptr, filename = nullptr;
    scaled_h = scaled_w = 0;
    orig_h = orig_w = 0;
    unknown_78[0] = unknown_78[1] = unknown_78[2] = 0;
}
GtTexture::GtTexture(const GtTexture& b) : GtImage(b) {  // 0x100054c0
    copy_words(&next, &b.next, (0x84 - 0x50) / 4);
}
GtTexture& GtTexture::operator=(const GtTexture& b) {  // 0x10005610
    GtImage::operator=(b);
    copy_words(&next, &b.next, (0x84 - 0x50) / 4);
    return *this;
}
GtTexture::~GtTexture() {  // 0x10045600
    if (!prev) textures_of(device) = next;
    else prev->next = next;
    if (next) next->prev = prev;
    if (name) free(name);
    if (filename) free(filename);
}
void GtTexture::NotifyUpdate() {}  // 0x10005490
char* GtTexture::GetName() {  // 0x10045660
    GtTexture* t = self(this);
    return t ? t->name : nullptr;
}
char* GtTexture::GetFilename() {  // 0x10045670
    GtTexture* t = self(this);
    return t ? t->filename : nullptr;
}
GtTextureReference* GtTexture::GetNextReference(GtTextureReference* r) {  // 0x10045680
    if (!r) return load_at(0xc);
    return refs;
}
int GtTexture::GetOriginalWidth(int level) {  // 0x100456a0
    if (level < 0 || levels <= level) return 0;
    return orig_w >> (level & 0x1f);
}
int GtTexture::GetOriginalHeight(int level) {  // 0x100456c0
    if (level < 0 || levels <= level) return 0;
    return orig_h >> (level & 0x1f);
}
bool GtTexture::LoadAs(GT_FMT f) {  // 0x100456e0
    if (!GtImage::LoadAs(filename, f, true, false)) return false;
    scaled_w = orig_w = width;
    scaled_h = orig_h = height;
    return true;
}
void GtTexture::Scale(float f) {  // 0x10045720
    if (nf::eq(X(f), X(1.0f))) return;  // PUE1 0x100460e0: a NaN returns
    const int h = ftol(X(height) * f);
    const int w = ftol(X(width) * f);
    Resize(w, h, true);
    scaled_w = width, scaled_h = height;
    orig_w = ftol(X(orig_w) * f);
    orig_h = ftol(X(orig_h) * f);
    NotifyUpdate();
}
bool GtTexture::Resize(int w, int h, bool filter) {  // 0x10045790
    const bool r = GtImage::Resize(w, h, filter);
    if (filter) scaled_w = width, scaled_h = height;
    return r;
}

// ---- GtTextureReference (0x18) ------------------------------------------------------

GtTextureReference::GtTextureReference(GtTextureGroup* g, GtTexture* t) {  // 0x100457c0
    group = g;
    next = g->refs;
    if (next) next->prev = this;
    group->refs = this;
    prev = nullptr;
    texture = t;
    tnext = t->refs;
    if (tnext) tnext->tprev = this;
    texture->refs = this;
    tprev = nullptr;
}
GtTextureReference::~GtTextureReference() {  // 0x10045800
    CC_PROBE(GtTextureRefDelete);
    if (tnext) tnext->tprev = tprev;
    if (!tprev) texture->refs = tnext;
    else tprev->tnext = tnext;
    GtTexture* t = self(raw(texture));
    if (!t->refs && t) delete t;  // the vftable's deleting destructor (1)
    if (next) next->prev = prev;
    if (!prev) group->refs = next;
    else prev->next = next;
}
GtTextureReference& GtTextureReference::operator=(const GtTextureReference& b) {  // 0x10005a90
    copy_words(this, &b, 6);
    return *this;
}
GtTexture* GtTextureReference::GetTexture() {  // 0x10045860
    GtTextureReference* r = self(this);
    return r ? r->texture : nullptr;
}

// ---- GtTexturePath (0x10) -----------------------------------------------------------

GtTexturePath::GtTexturePath(GtTextureGroup* g, char* p) {  // 0x10045c10
    group = g;
    next = nullptr;
    prev = g->paths;
    if (prev) {
        while (prev->next) prev = prev->next;
        prev->next = this;
    } else {
        g->paths = this;
    }
    path = _strdup(p);
}
GtTexturePath::~GtTexturePath() {  // 0x10045c60
    if (next) next->prev = prev;
    if (prev) prev->next = next;
    else group->paths = next;
    if (path) free(path);
}
GtTexturePath& GtTexturePath::operator=(const GtTexturePath& b) {  // 0x100053f0
    copy_words(this, &b, 4);
    return *this;
}

// ---- GtTextureGroup (0x18) ----------------------------------------------------------

GtTextureReference* GtTextureGroup::make_reference(GtTexture* t) {
    void* m = ::operator new(0x18);
    return m ? new (m) GtTextureReference(this, t) : nullptr;
}

GtTextureGroup::GtTextureGroup(GtDevice* d) {  // 0x10045870
    unknown_0 = 0, unknown_4 = 0;
    device = d;
    refs = nullptr, paths = nullptr;
    flip_h = flip_v = rotate_a = rotate_b = false;
}
GtTextureGroup::~GtTextureGroup() {  // 0x100458a0
    while (GtTextureReference* r = refs) delete r;
    while (GtTexturePath* p = paths) delete p;
}
GtTextureGroup& GtTextureGroup::operator=(const GtTextureGroup& b) {  // 0x10005a90
    copy_words(this, &b, 6);
    return *this;
}
void GtTextureGroup::AddSearchPath(char* fmt, ...) {  // 0x10045920
    char buf[1024];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    __builtin_va_end(ap);
    for (GtTexturePath* p = paths; p; p = p->next)
        if (!_stricmp(p->path, buf)) return;
    if (void* m = ::operator new(0x10)) new (m) GtTexturePath(this, buf);
}
void GtTextureGroup::SetFlipParameters(bool h, bool v) { flip_h = h, flip_v = v; }      // 0x100459d0
void GtTextureGroup::SetRotateParameters(bool a, bool b) { rotate_a = a, rotate_b = b; }  // 0x100459f0
void GtTextureGroup::ResetParameters() { flip_h = flip_v = rotate_a = rotate_b = false; }  // 0x10045a10
GtTextureReference* GtTextureGroup::LoadTexture(char* fmt, ...) {  // 0x10045a20
    CC_PROBE(GtTextureLoadTexture);
    char name[260], file[260];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(name, fmt, ap);
    __builtin_va_end(ap);
    unsigned crc = 0;
    for (GtTexturePath* p = paths;; p = p->next) {
        if (!p) return nullptr;
        sprintf(file, "%s\\%s.gti", static_cast<char*>(p->path), name);  // (natively a Ptr32: converted for the ellipsis)
        for (GtTexture* t = textures_of(device); t; t = t->next)
            if (!_stricmp(t->filename, file)) return make_reference(t);
        GtImage img;
        if (img.IsValid(file)) {
            crc = img.LoadChecksum(file);
            break;
        }
    }
    if (!crc) return nullptr;
    for (GtTexture* t = textures_of(device); t; t = t->next)
        if (t->GetChecksum() == crc) return make_reference(t);
#if CC_MSVC_ABI
    using Load = GtTexture*(__thiscall*)(GtDevice*, char*, char*, bool, bool, bool, bool);
    GtTexture* t = reinterpret_cast<Load>(slot(device, 0xbc))(device, name, file, flip_h, flip_v, rotate_a, rotate_b);
#else
    GtTexture* t = pux::cc::gtv::vcall<0xbc, GtTexture*>(device, name, file, flip_h, flip_v, rotate_a, rotate_b);
#endif
    return t ? make_reference(t) : nullptr;
}
GtTextureReference* GtTextureGroup::CreateTexture(int w, int h, GT_FMT f) {  // 0x10045b70
#if CC_MSVC_ABI
    using Create = GtTexture*(__thiscall*)(GtDevice*, int, int, GT_FMT);
    GtTexture* t = reinterpret_cast<Create>(slot(device, 0xc0))(device, w, h, f);
#else
    GtTexture* t = pux::cc::gtv::vcall<0xc0, GtTexture*>(device, w, h, f);
#endif
    return t ? make_reference(t) : nullptr;
}
void GtTextureGroup::Flush() {  // 0x10045bc0
    while (GtTextureReference* r = refs) delete r;
}
GtTextureReference* GtTextureGroup::GetNextReference(GtTextureReference* r) {  // 0x10045bf0
    if (!r) return load_at(0);
    return refs;
}
