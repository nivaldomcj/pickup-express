// Pointer fields that keep the original's 32-bit layout on every target
// (docs/stack-research.md, "Decisions for milestone 3": 32-bit pointers in an
// arena).
//
// The classes copy the original Cc.dll's layout: 4-byte pointers at fixed
// offsets, which the code relies on (raw offsets, dword copies, pointers kept
// in 32-bit words). On a 32-bit target (the drop-in Cc.dll, wasm32) Ptr32<T> is
// T* and nothing changes. On a 64-bit target it holds a 32-bit offset from the
// base of one 4 GB region, the arena, from which every game object is
// allocated (the native engine's global operator new uses it): converting a
// pointer from outside the arena is a fatal error, so the tests find what still
// lives elsewhere.
//
// Classes with virtual functions get the compiler's vtable pointer, 8 bytes on
// 64-bit: with 4-byte packing their fields move by kVptrExtra, and the offset
// helpers and layout checks add it.
#pragma once

namespace pux::cc {

#if __SIZEOF_POINTER__ == 4

template <class T>
using Ptr32 = T*;
constexpr unsigned kVptrExtra = 0;

#else

namespace arena {
extern char* g_base;  // the arena's first byte; offset 0 is never allocated
[[noreturn]] void outside(const void* p);
void* alloc(decltype(sizeof 0) n);
void free(void* p);
}  // namespace arena

template <class T>
class Ptr32 {
public:
    Ptr32() = default;  // trivial: a field the original leaves unset stays unset
    Ptr32(decltype(nullptr)) : off_(0) {}
    Ptr32(T* p) : off_(encode(p)) {}
    Ptr32& operator=(T* p) {
        off_ = encode(p);
        return *this;
    }
    operator T*() const { return off_ ? reinterpret_cast<T*>(arena::g_base + off_) : nullptr; }
    T* operator->() const { return *this; }
    template <class U = T>
        requires(!__is_void(U))
    U& operator*() const {
        return *static_cast<U*>(*this);
    }
    unsigned bits() const { return off_; }  // the 32-bit word the original stores

private:
    static unsigned encode(const void* p) {
        if (!p) return 0;
        const char* c = static_cast<const char*>(p);
        const unsigned long long d = static_cast<unsigned long long>(c - arena::g_base);
        if (c < arena::g_base || d >> 32) arena::outside(p);
        return static_cast<unsigned>(d);
    }
    unsigned off_;
};
static_assert(sizeof(Ptr32<int>) == 4);
constexpr unsigned kVptrExtra = __SIZEOF_POINTER__ - 4;

#endif

// Helpers that read the same on every target: the plain pointer (raw), a cast of
// a pointer field to another pointer type (ptr_as, a reinterpret/static cast on
// the plain pointer), and the 32-bit word the original keeps for a pointer
// (ptr_bits; the arena offset on 64-bit).
#if __SIZEOF_POINTER__ == 4
template <class T>
inline T* raw(T* p) {
    return p;
}
template <class U, class T>
inline U* ptr_as(T* p) {
    return reinterpret_cast<U*>(p);
}
template <class T>
inline unsigned ptr_bits(T* p) {
    return reinterpret_cast<unsigned>(p);
}
template <class T>
inline T* ptr_from_bits(unsigned b) {
    return reinterpret_cast<T*>(b);
}
#else
template <class T>
inline T* raw(T* p) {
    return p;
}
template <class T>
inline T* raw(const Ptr32<T>& p) {
    return p;
}
template <class U, class T>
inline U* ptr_as(T* p) {
    return reinterpret_cast<U*>(const_cast<void*>(static_cast<const void*>(p)));
}
template <class U, class T>
inline U* ptr_as(const Ptr32<T>& p) {
    return ptr_as<U>(static_cast<T*>(p));
}
template <class T>
inline unsigned ptr_bits(T* p) {
    return Ptr32<T>(p).bits();
}
template <class T>
inline unsigned ptr_bits(const Ptr32<T>& p) {
    return p.bits();
}
template <class T>
inline T* ptr_from_bits(unsigned b) {
    return b ? reinterpret_cast<T*>(arena::g_base + b) : nullptr;
}
#endif

// Objects built word by word, as the original's inlined constructors do: the
// vtable pointer (a full pointer), the words after it (kVptrWords later on
// 64-bit) and a vtable slot's byte offset.
constexpr unsigned kVptrWords = kVptrExtra / 4;
inline void set_vptr(void* o, const void* vft) { *static_cast<const void**>(o) = vft; }
constexpr unsigned vslot(unsigned n) { return n * static_cast<unsigned>(sizeof(void*)); }

// A store into a pointer field that the compiler must keep (the destructors end
// with one even when the object is freed right after).
template <class T>
inline void store_volatile(Ptr32<T>& field, T* v) {
#if __SIZEOF_POINTER__ == 4
    *reinterpret_cast<T* volatile*>(&field) = v;
#else
    *reinterpret_cast<volatile unsigned*>(&field) = ptr_bits(v);
#endif
}

// The matching load.
template <class T>
inline T* load_volatile(const Ptr32<T>& field) {
#if __SIZEOF_POINTER__ == 4
    return *reinterpret_cast<T* const volatile*>(&field);
#else
    return ptr_from_bits<T>(*reinterpret_cast<const volatile unsigned*>(&field));
#endif
}

// A field at one of the original's byte offsets in an object of class O: on
// 64-bit, past the vtable pointer of a class that has one, kVptrExtra later.
// (CcCustomObject's second vtable pointer is not handled here.)
template <class O>
constexpr unsigned vshift(unsigned off) {
    return (__is_polymorphic(O) && off >= 4) ? kVptrExtra : 0;
}
template <class T, class O>
inline T& at_off(O* o, unsigned off) {
    return *reinterpret_cast<T*>(reinterpret_cast<char*>(o) + off + vshift<O>(off));
}

}  // namespace pux::cc

using pux::cc::Ptr32;
using pux::cc::at_off;
using pux::cc::load_volatile;
using pux::cc::ptr_as;
using pux::cc::store_volatile;
using pux::cc::kVptrWords;
using pux::cc::set_vptr;
using pux::cc::vslot;
using pux::cc::ptr_bits;
using pux::cc::ptr_from_bits;
using pux::cc::raw;

// Class headers open and close their declarations with these: 4-byte packing on
// 64-bit (so the 8-byte vtable pointer only shifts the fields, without
// padding), nothing on 32-bit (MSVC's default packing, the original's layout).
#if __SIZEOF_POINTER__ == 4
#define CC_LAYOUT_BEGIN
#define CC_LAYOUT_END
#else
#define CC_LAYOUT_BEGIN _Pragma("pack(push, 4)")
#define CC_LAYOUT_END _Pragma("pack(pop)")
#endif
