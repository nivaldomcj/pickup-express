// The arena of the 64-bit port (ptr32.h; docs/project/stack-research.md, "Decisions
// for milestone 3"): every pointer src/cc keeps in a Ptr32 field is a 32-bit
// offset from arena::g_base.
//
// g_base is the first byte of the program's own image, a link-time constant
// set before any static initializer runs, so the image's statics (the
// original's static pools, globals, string literals) are inside the arena as
// they are. The heap is a region reserved just above the image; it serves
// src/cc's malloc family (platform.cpp) and the global operator new. What is
// left outside is the stack and other libraries' memory: a Ptr32 of such a
// pointer is a fatal error (outside), so tests find each case.
#if __SIZEOF_POINTER__ == 4
// A 32-bit target (the web build, wasm32; ROADMAP 10.7.2): Ptr32<T> is T*, every
// pointer fits the original's 32-bit fields as it is, so there is no arena: its
// functions are the C library's heap, 16-byte aligned as the 64-bit arena's blocks.
#include <cstdlib>

using size_t_ = decltype(sizeof 0);

namespace pux::cc::arena {
void* alloc(size_t_ n) { return std::aligned_alloc(16, n ? (n + 15) & ~size_t_(15) : 16); }
void free(void* p) { std::free(p); }
}  // namespace pux::cc::arena

extern "C" void* cc_realloc(void* p, size_t_ n) { return std::realloc(p, n); }

#else

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/mman.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <new>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_vm.h>
extern "C" const char _mh_execute_header[];  // the main image's Mach-O header
#define PUX_IMAGE_START _mh_execute_header
#elif defined(_WIN32)
// The image's first byte. The program is linked to load low and at a fixed
// address (CMakeLists.txt: 0x10000, no ASLR), so that the stacks Windows
// gives its threads, and the heap below, lie within 4 GB above it.
extern "C" const char __ImageBase[];
#define PUX_IMAGE_START __ImageBase
#elif defined(__linux__)
extern "C" const char __executable_start[];  // GNU ld, lld
#define PUX_IMAGE_START __executable_start
#else
#error "the arena needs the start of the program's image"
#endif

using size_t_ = decltype(sizeof 0);

namespace pux::cc::arena {

char* g_base = const_cast<char*>(PUX_IMAGE_START);

namespace {

constexpr unsigned long long kWindow = 1ull << 32;  // what a 32-bit offset reaches
constexpr size_t_ kStep = size_t_(64) << 20;        // candidate addresses, from 64 MB above g_base
constexpr size_t_ kAlign = 16;
constexpr size_t_ kSmall = 4096;  // sizes up to here have a free list per 16 bytes

struct Header {  // before every block
    size_t_ size;  // usable bytes, a multiple of 16
    size_t_ pad;
};
struct Free {
    Free* next;
};

// Never destroyed: objects with static storage (in any translation unit) may
// still free arena memory after this file's statics are gone.
std::mutex& lock_of() {
    alignas(std::mutex) static unsigned char storage[sizeof(std::mutex)];
    static std::mutex* m = new (storage) std::mutex;
    return *m;
}
char* g_heap;  // the reserved region
char* g_top;   // the first byte never handed out
char* g_end;
Free* g_small[kSmall / kAlign + 1];
Free* g_large;  // freed blocks above kSmall, any order

[[noreturn]] void fatal(const char* what) {
    std::fprintf(stderr, "arena: %s\n", what);
    std::abort();
}

// Memory at exactly a, or false when anything is mapped there already.
bool map_at(char* a, size_t_ n) {
#if defined(_WIN32)
    // Reserved and committed at once: Windows hands out the pages on first touch.
    return VirtualAlloc(a, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) == a;
#elif defined(__APPLE__)
    mach_vm_address_t addr = reinterpret_cast<mach_vm_address_t>(a);
    return mach_vm_allocate(mach_task_self(), &addr, n, VM_FLAGS_FIXED) == KERN_SUCCESS;
#else
    void* p = mmap(a, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == MAP_FAILED) return false;
    if (p != a) {  // a kernel without MAP_FIXED_NOREPLACE took it as a hint
        munmap(p, n);
        return false;
    }
    return true;
#endif
}

// The heap: the largest of a few sizes that fits somewhere above the image and
// within the 4 GB window (macOS arm64: below the dyld shared cache at
// 0x180000000, so about 1.5 GB). Pages come on first touch.
void reserve() {
    const auto base = reinterpret_cast<unsigned long long>(g_base);
    const size_t_ sizes[] = {size_t_(1536) << 20, size_t_(1024) << 20, size_t_(768) << 20, size_t_(512) << 20};
    for (size_t_ n : sizes) {
        for (unsigned long long a = (base + kStep + kStep - 1) & ~(kStep - 1); a + n - base <= kWindow; a += kStep) {
            char* const c = reinterpret_cast<char*>(a);
            if (!map_at(c, n)) continue;
            g_heap = g_top = c;
            g_end = c + n;
            return;
        }
    }
    std::fprintf(stderr, "arena: no room for a heap within 4 GB of the image at %p\n", static_cast<void*>(g_base));
    std::abort();
}

size_t_ round_up(size_t_ n) { return n ? (n + kAlign - 1) & ~(kAlign - 1) : kAlign; }

}  // namespace

[[noreturn]] void outside(const void* p) {
    std::fprintf(stderr, "Ptr32: %p is outside the arena (base %p, 4 GB): a stack object or another library's memory\n", p,
                 static_cast<void*>(g_base));
    std::abort();
}

void* alloc(size_t_ n) {
    const size_t_ size = round_up(n);
    std::lock_guard<std::mutex> lock(lock_of());
    if (!g_heap) reserve();
    if (size <= kSmall) {
        if (Free* f = g_small[size / kAlign]) {
            g_small[size / kAlign] = f->next;
            return f;
        }
    } else {
        // first fit among the freed large blocks, up to twice the size
        for (Free** l = &g_large; *l; l = &(*l)->next) {
            Header* h = reinterpret_cast<Header*>(*l) - 1;
            if (h->size >= size && h->size <= 2 * size) {
                Free* f = *l;
                *l = f->next;
                return f;
            }
        }
    }
    if (static_cast<size_t_>(g_end - g_top) < size + sizeof(Header)) fatal("out of memory");
    Header* h = reinterpret_cast<Header*>(g_top);
    h->size = size;
    g_top += sizeof(Header) + size;
    return h + 1;
}

void free(void* p) {
    if (!p) return;
    Header* h = static_cast<Header*>(p) - 1;
    Free* f = static_cast<Free*>(p);
    std::lock_guard<std::mutex> lock(lock_of());
    if (h->size <= kSmall) {
        f->next = g_small[h->size / kAlign];
        g_small[h->size / kAlign] = f;
    } else {
        f->next = g_large;
        g_large = f;
    }
}

size_t_ size_of(const void* p) { return (static_cast<const Header*>(p) - 1)->size; }

}  // namespace pux::cc::arena

namespace arena = pux::cc::arena;

extern "C" void* cc_realloc(void* p, size_t_ n) {
    if (!p) return arena::alloc(n);
    const size_t_ old = arena::size_of(p);
    if (n <= old) return p;
    void* q = arena::alloc(n);
    std::memcpy(q, p, old);
    arena::free(p);
    return q;
}

// Every C++ object of the program comes from the arena, src/cc's and the
// engine's alike (the original's objects are created on both sides).
void* operator new(size_t_ n) { return arena::alloc(n); }
void* operator new[](size_t_ n) { return arena::alloc(n); }
void* operator new(size_t_ n, const std::nothrow_t&) noexcept { return arena::alloc(n); }
void* operator new[](size_t_ n, const std::nothrow_t&) noexcept { return arena::alloc(n); }
void operator delete(void* p) noexcept { arena::free(p); }
void operator delete[](void* p) noexcept { arena::free(p); }
void operator delete(void* p, size_t_) noexcept { arena::free(p); }
void operator delete[](void* p, size_t_) noexcept { arena::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { arena::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { arena::free(p); }

#endif  // __SIZEOF_POINTER__ == 4
