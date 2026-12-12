// The crash log on Linux and macOS (crash.h): sigaction on an alternate
// stack; the program's functions from its own symbol table (Linux: the ELF
// .symtab of /proc/self/exe, static functions included; macOS: the Mach-O
// symbol table in the loaded image).
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#if !defined(_GNU_SOURCE)
#define _GNU_SOURCE  // REG_RIP, dladdr
#endif
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include "crash/crash_impl.h"

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <sys/ucontext.h>
#else
#include <elf.h>
#include <link.h>
#include <ucontext.h>
#endif

namespace pux::crash::detail {
namespace {

constexpr int kSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP};

const char* signal_name(int sig) {
    switch (sig) {
    case SIGSEGV: return "SIGSEGV (a bad memory access)";
    case SIGBUS: return "SIGBUS (a bad memory access)";
    case SIGILL: return "SIGILL (an illegal instruction)";
    case SIGFPE: return "SIGFPE (an arithmetic error)";
    case SIGABRT: return "SIGABRT (aborted)";
    case SIGTRAP: return "SIGTRAP (a trap)";
    default: return "a signal";
    }
}

uintptr_t pc_of(void* context) {
    if (!context) return 0;
    auto* uc = static_cast<ucontext_t*>(context);
#if defined(__APPLE__) && defined(__aarch64__)
    return uintptr_t(uc->uc_mcontext->__ss.__pc);
#elif defined(__APPLE__) && defined(__x86_64__)
    return uintptr_t(uc->uc_mcontext->__ss.__rip);
#elif defined(__x86_64__)
    return uintptr_t(uc->uc_mcontext.gregs[REG_RIP]);
#elif defined(__aarch64__)
    return uintptr_t(uc->uc_mcontext.pc);
#else
    (void)uc;
    return 0;
#endif
}

#if defined(__APPLE__)
// macOS: the stack from the fault's own registers, along the frame pointers
// (always kept on macOS); backtrace() in the handler loses the faulting frames.
int walk(void* context, uintptr_t* out, int max) {
    if (!context) return 0;
    auto* uc = static_cast<ucontext_t*>(context);
#if defined(__aarch64__)
    const uintptr_t pc = uintptr_t(uc->uc_mcontext->__ss.__pc), lr = uintptr_t(uc->uc_mcontext->__ss.__lr);
    uintptr_t fp = uintptr_t(uc->uc_mcontext->__ss.__fp);
#else
    const uintptr_t pc = uintptr_t(uc->uc_mcontext->__ss.__rip);
    const uintptr_t sp = uintptr_t(uc->uc_mcontext->__ss.__rsp);
    const uintptr_t lr = sp && !(sp & 7) ? *reinterpret_cast<const uintptr_t*>(sp) : 0;  // a leaf's return address, maybe
    uintptr_t fp = uintptr_t(uc->uc_mcontext->__ss.__rbp);
#endif
    constexpr uintptr_t kMask = 0x0000ffffffffffffull;
    int n = 0;
    out[n++] = pc;
    // A function that made no frame (a leaf) returns by the link register:
    // its caller, unless it is the same function's.
    const char* a;
    const char* b;
    uintptr_t off;
    if (lr && n < max && !(find_symbol(lr, &a, &off) && find_symbol(pc, &b, &off) && a == b)) out[n++] = lr & kMask;
    for (int guard = 0; fp && !(fp & 7) && n < max && guard < (1 << 20); ++guard) {  // a recursion: once
        const auto* f = reinterpret_cast<const uintptr_t*>(fp);
        const uintptr_t next = f[0], ret = f[1] & kMask;
        if (!ret) break;
        if (ret != out[n - 1]) out[n++] = ret;
        if (next <= fp || next - fp > (uintptr_t(64) << 20)) break;  // the chain goes up the stack
        fp = next;
    }
    return n;
}

// The main image's symbols, read where dyld mapped them (__LINKEDIT).
void read_symbols() {
    const auto* h = reinterpret_cast<const mach_header_64*>(_dyld_get_image_header(0));
    const intptr_t slide = _dyld_get_image_vmaddr_slide(0);
    if (!h || h->magic != MH_MAGIC_64) return;
    const symtab_command* st = nullptr;
    const segment_command_64* linkedit = nullptr;
    const auto* lc = reinterpret_cast<const load_command*>(h + 1);
    for (uint32_t i = 0; i < h->ncmds; ++i, lc = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(lc) + lc->cmdsize)) {
        if (lc->cmd == LC_SYMTAB) st = reinterpret_cast<const symtab_command*>(lc);
        if (lc->cmd == LC_SEGMENT_64 && !std::strcmp(reinterpret_cast<const segment_command_64*>(lc)->segname, "__LINKEDIT"))
            linkedit = reinterpret_cast<const segment_command_64*>(lc);
    }
    if (!st || !linkedit) return;
    const char* base = reinterpret_cast<const char*>(slide + linkedit->vmaddr - linkedit->fileoff);
    const auto* syms = reinterpret_cast<const nlist_64*>(base + st->symoff);
    const char* names = base + st->stroff;
    for (uint32_t i = 0; i < st->nsyms; ++i) {
        const nlist_64& n = syms[i];
        if ((n.n_type & N_STAB) || (n.n_type & N_TYPE) != N_SECT || n.n_sect != 1) continue;  // section 1: __text
        if (n.n_un.n_strx >= st->strsize) continue;
        add_symbol(uintptr_t(n.n_value + slide), 0, names + n.n_un.n_strx);
    }
}
#else
// The program file's .symtab, moved by where it was loaded (a PIE's bias).
int bias_of_main(dl_phdr_info* info, size_t, void* out) {
    *static_cast<uintptr_t*>(out) = info->dlpi_addr;
    return 1;  // the first is the program
}
void read_symbols() {
    std::ifstream f("/proc/self/exe", std::ios::binary);
    std::vector<char> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (file.size() < sizeof(Elf64_Ehdr)) return;
    const auto* eh = reinterpret_cast<const Elf64_Ehdr*>(file.data());
    if (std::memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0 || eh->e_ident[EI_CLASS] != ELFCLASS64) return;
    if (eh->e_shoff + size_t(eh->e_shnum) * sizeof(Elf64_Shdr) > file.size()) return;
    uintptr_t bias = 0;
    dl_iterate_phdr(bias_of_main, &bias);
    const auto* sh = reinterpret_cast<const Elf64_Shdr*>(file.data() + eh->e_shoff);
    for (int i = 0; i < eh->e_shnum; ++i) {
        if (sh[i].sh_type != SHT_SYMTAB || sh[i].sh_link >= eh->e_shnum) continue;
        const Elf64_Shdr& strs = sh[sh[i].sh_link];
        if (sh[i].sh_offset + sh[i].sh_size > file.size() || strs.sh_offset + strs.sh_size > file.size()) return;
        const auto* syms = reinterpret_cast<const Elf64_Sym*>(file.data() + sh[i].sh_offset);
        const char* names = file.data() + strs.sh_offset;
        for (size_t k = 0; k < sh[i].sh_size / sizeof(Elf64_Sym); ++k) {
            const Elf64_Sym& s = syms[k];
            if (ELF64_ST_TYPE(s.st_info) != STT_FUNC || !s.st_value || s.st_name >= strs.sh_size) continue;
            add_symbol(uintptr_t(s.st_value + bias), uintptr_t(s.st_size), names + s.st_name);
        }
    }
}
#endif

std::atomic<bool> g_crashed{false};

void handler(int sig, siginfo_t* info, void* context) {
    if (g_crashed.exchange(true)) {  // a second fault, or a second thread: the first report is enough
        signal(sig, SIG_DFL);
        raise(sig);
        return;
    }
    Out& o = g_out;
    o.s(g_header);
    o.s("\nfault: ");
    o.s(signal_name(sig));
    if (sig != SIGABRT && info) {
        o.s(" at ");
        o.hex(uintptr_t(info->si_addr));
    }
    const uintptr_t pc = pc_of(context);
    if (pc && sig != SIGABRT) {
        o.s(", code ");
        o.hex(pc);
        const char* name;
        uintptr_t off;
        if (find_symbol(pc, &name, &off)) {
            o.s(" in ");
            o.s(name);
            o.s(" + ");
            o.hex(off);
        }
    }
#if defined(__APPLE__)
    o.s("\n\nstack (the newest first):\n");
    uintptr_t pcs[64];
    const int n = walk(context, pcs, 64);
    void* frames[64];
    for (int i = 0; i < n; ++i) frames[i] = reinterpret_cast<void*>(pcs[i]);
#else
    o.s("\n\nstack (the newest first; the first ones are this report's):\n");
    void* frames[64];
    const int n = backtrace(frames, 64);
#endif
    for (int i = 0; i < n; ++i) {
        Dl_info d{};
        const bool known = dladdr(frames[i], &d) != 0 && d.dli_fname;
        write_frame(o, i, uintptr_t(frames[i]), known ? d.dli_fname : nullptr, known ? uintptr_t(d.dli_fbase) : 0);
    }
    write_tail(o);

    char name[40];
    file_name(name);
    char path[sizeof g_folder + sizeof name];
    const size_t fl = std::strlen(g_folder);
    std::memcpy(path, g_folder, fl);
    std::memcpy(path + fl, name, std::strlen(name) + 1);
    mkdir(g_folder, 0755);  // made only when there is a report
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd < 0) {  // the same second already has one
        std::memcpy(path + std::strlen(path) - 4, "-2.log", 7);
        fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    }
    if (fd >= 0) {
        for (size_t at = 0; at < o.n;) {
            const ssize_t w = write(fd, o.buf + at, o.n - at);
            if (w <= 0) break;
            at += size_t(w);
        }
        fsync(fd);
        close(fd);
        const char m[] = "PickUp Express crashed: a report was written to ";
        (void)!write(2, m, sizeof m - 1);
        (void)!write(2, path, std::strlen(path));
        (void)!write(2, "\n", 1);
        if (g_after) g_after(path);
    } else {
        const char m[] = "PickUp Express crashed, and its report could not be written:\n";
        (void)!write(2, m, sizeof m - 1);
        (void)!write(2, o.buf, o.n);
    }
    // As before: the signal's default action (the exit status, the system's own report).
    signal(sig, SIG_DFL);
    raise(sig);
}

}  // namespace

void install_system() {
    read_symbols();
    sort_symbols();
    // The unwinder loaded now (glibc's backtrace opens libgcc_s on its first call).
    void* warm[2];
    backtrace(warm, 2);
    // An alternate stack, so a stack overflow still gets its report; large,
    // for the message box the program may show from the handler.
    static std::vector<char> alt(1 << 20);
    stack_t ss{};
    ss.ss_sp = alt.data();
    ss.ss_size = alt.size();
    sigaltstack(&ss, nullptr);
    struct sigaction sa{};
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (int sig : kSignals) sigaction(sig, &sa, nullptr);
}

}  // namespace pux::crash::detail
#endif
