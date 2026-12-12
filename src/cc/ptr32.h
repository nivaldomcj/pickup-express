// Pointer fields that keep the original's 32-bit layout on every target
// (docs/project/stack-research.md, "Decisions for milestone 3": 32-bit pointers in an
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

#include "ccabi.h"

namespace pux::cc {

// Type tests without <type_traits>: the 32-bit builds (pxgame.dll, our Pickup.exe) are
// freestanding, with no C++ library to include (10.4.2: <type_traits> here, for GCC,
// had stopped them building since 2026-12-04); clang and GCC both take these.
namespace traits {
template <class T>
inline constexpr bool is_void = false;
template <>
inline constexpr bool is_void<void> = true;
template <class A, class B>
inline constexpr bool is_same = false;
template <class A>
inline constexpr bool is_same<A, A> = true;
// The type without const and volatile (GCC before 13 has no __remove_cv).
template <class T>
struct remove_cv_t {
    using type = T;
};
template <class T>
struct remove_cv_t<const T> {
    using type = T;
};
template <class T>
struct remove_cv_t<volatile T> {
    using type = T;
};
template <class T>
struct remove_cv_t<const volatile T> {
    using type = T;
};
template <class T>
using remove_cv = typename remove_cv_t<T>::type;
}  // namespace traits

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

// The offsets are computed on integers, not by pointer arithmetic between the
// arena's base and an object (ROADMAP 10.11): to the compiler a pointer made as
// g_base + off can only point into what g_base points at, never into a block
// operator new returned, so GCC's points-to analysis (-ftree-pta, -fipa-modref)
// took stores into a fresh block (OpenChunk's header) as dead and dropped them.
// A pointer turned into an integer escapes, and one made from an integer may
// point anywhere: what the arena's pointers are.
//
// A 32-bit word to a pointer: 0 is null. The barrier keeps a null null when
// the caller calls a method on it, as the original does on some objects that
// test this for 0 (GtDevice::Release from the game's shutdown): without it the
// compiler may take the call as proof that the word is not 0 and drop the
// test, and the method gets the arena's base for this (8.1.5: the Windows
// build crashed so at its first start-up).
template <class T>
inline T* decode(unsigned off) {
    T* p = off ? reinterpret_cast<T*>(reinterpret_cast<__UINTPTR_TYPE__>(arena::g_base) + off) : nullptr;
    __asm__("" : "+r"(p));
    return p;
}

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
    operator T*() const { return decode<T>(off_); }
    T* operator->() const { return *this; }
    template <class U = T>
        requires(!traits::is_void<traits::remove_cv<U>>)
    U& operator*() const {
        return *static_cast<U*>(*this);
    }
    unsigned bits() const { return off_; }  // the 32-bit word the original stores

private:
    static unsigned encode(const void* p) {
        if (!p) return 0;
        const auto c = reinterpret_cast<__UINTPTR_TYPE__>(p), base = reinterpret_cast<__UINTPTR_TYPE__>(arena::g_base);
        const unsigned long long d = static_cast<unsigned long long>(c - base);
        if (c < base || d >> 32) arena::outside(p);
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
    return decode<T>(b);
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
// 64-bit, past the vtable pointer of a class that has one, kVptrExtra later,
// and past a second vtable pointer (SecondVptr: CcCustomObject's at 0xf8)
// kVptrExtra more. On 64-bit an untyped object (void, char) is a compile
// error: the offset's meaning depends on the class, so the call must say it.
template <class O>
struct SecondVptr {
    static constexpr unsigned at = 0;
};
template <class O>
constexpr unsigned vshift(unsigned off) {
    if constexpr (kVptrExtra == 0) {
        (void)off;
        return 0;
    } else {
        using B = traits::remove_cv<O>;
        static_assert(!(traits::is_void<B> || traits::is_same<B, char> || traits::is_same<B, unsigned char>),
                      "a raw offset into an untyped object: give the object's class");
        unsigned s = (__is_polymorphic(B) && off >= 4) ? kVptrExtra : 0;
        if (SecondVptr<B>::at && off >= SecondVptr<B>::at + 4) s += kVptrExtra;
        return s;
    }
}
template <class T, class O>
inline T& at_off(O* o, unsigned off) {
    return *reinterpret_cast<T*>(reinterpret_cast<char*>(const_cast<traits::remove_cv<O>*>(o)) + off + vshift<O>(off));
}
// The accessors the sources use: field<T>(object, offset), at(object, offset).
template <class T, class O>
inline T& field(O* o, unsigned off) {
    return at_off<T>(o, off);
}
template <class O>
inline char* at(O* o, unsigned off) {
    return reinterpret_cast<char*>(const_cast<traits::remove_cv<O>*>(o)) + off + vshift<O>(off);
}
#if __SIZEOF_POINTER__ != 4
template <class T, class O>
inline T& field(const Ptr32<O>& o, unsigned off) {
    return at_off<T>(static_cast<O*>(o), off);
}
template <class O>
inline char* at(const Ptr32<O>& o, unsigned off) {
    return at(static_cast<O*>(o), off);
}
#endif
// A flag byte at one of the original's offsets, read as the original tests it
// (volatile: a bool would be tested by its low bit only).
template <class O>
inline unsigned char byte_of(O* o, unsigned off) {
    return *reinterpret_cast<const volatile unsigned char*>(at(o, off));
}
#if __SIZEOF_POINTER__ != 4
template <class O>
inline unsigned char byte_of(const Ptr32<O>& o, unsigned off) {
    return byte_of(static_cast<O*>(o), off);
}
#endif

// A field of an object whose class has one vtable pointer, at offset 0, for
// code that only has a forward declaration of the class (CcObject, CcMesh,
// CcRoom in the collision views): kVptrExtra later past the vtable pointer.
template <class T>
inline T& vfield(const void* p, unsigned off) {
    return *reinterpret_cast<T*>(const_cast<char*>(static_cast<const char*>(p)) + off + (off >= 4 ? kVptrExtra : 0));
}
inline char* vat(const void* p, unsigned off) {
    return const_cast<char*>(static_cast<const char*>(p)) + off + (off >= 4 ? kVptrExtra : 0);
}

// A field at a byte offset that never moves: raw storage, and classes without a
// vtable reached through an untyped pointer (the caller vouches for it).
template <class T>
inline T& raw_field(void* p, unsigned off) {
    return *reinterpret_cast<T*>(static_cast<char*>(p) + off);
}
template <class T>
inline T& raw_field(const void* p, unsigned off) {
    return *reinterpret_cast<T*>(const_cast<char*>(static_cast<const char*>(p)) + off);
}

}  // namespace pux::cc

using pux::cc::Ptr32;
using pux::cc::at;
using pux::cc::at_off;
using pux::cc::field;
using pux::cc::raw_field;
using pux::cc::vat;
using pux::cc::vfield;
using pux::cc::byte_of;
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
