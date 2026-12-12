// The crash log on Windows (crash.h): the unhandled-exception filter, and a
// SIGABRT handler for abort(); the stack walked from the exception's context
// with x64's unwind tables; the program's functions from the COFF symbol table
// of its .exe (llvm-mingw's linker keeps one unless stripped).
#if defined(_WIN32)
#include <windows.h>

#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "crash/crash_impl.h"

namespace pux::crash::detail {
namespace {

wchar_t g_wfolder[1024];

const char* exception_name(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "EXCEPTION_ACCESS_VIOLATION (a bad memory access)";
    case EXCEPTION_STACK_OVERFLOW: return "EXCEPTION_STACK_OVERFLOW";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case EXCEPTION_BREAKPOINT: return "EXCEPTION_BREAKPOINT (a trap)";
    case EXCEPTION_IN_PAGE_ERROR: return "EXCEPTION_IN_PAGE_ERROR";
    case EXCEPTION_PRIV_INSTRUCTION: return "EXCEPTION_PRIV_INSTRUCTION";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "EXCEPTION_DATATYPE_MISALIGNMENT";
    default: return "an exception";
    }
}

// The .exe's COFF symbol table: functions in executable sections.
void read_symbols() {
    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return;
    std::ifstream f(path, std::ios::binary);
    std::vector<char> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (file.size() < 0x40) return;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || size_t(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS64) > file.size()) return;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(file.data() + dos->e_lfanew);
    const IMAGE_FILE_HEADER& fh = nt->FileHeader;
    if (!fh.PointerToSymbolTable || !fh.NumberOfSymbols) return;
    const size_t syms_at = fh.PointerToSymbolTable, strings_at = syms_at + size_t(fh.NumberOfSymbols) * 18;
    if (strings_at + 4 > file.size()) return;
    const auto* sections = IMAGE_FIRST_SECTION(nt);
    const uintptr_t image = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    char name[9];
    for (DWORD i = 0; i < fh.NumberOfSymbols; ++i) {
        const auto* s = reinterpret_cast<const IMAGE_SYMBOL*>(file.data() + syms_at + size_t(i) * 18);
        const DWORD aux = s->NumberOfAuxSymbols;
        const int sec = s->SectionNumber;
        if (sec > 0 && sec <= fh.NumberOfSections && (sections[sec - 1].Characteristics & IMAGE_SCN_MEM_EXECUTE) &&
            (s->StorageClass == IMAGE_SYM_CLASS_EXTERNAL || s->StorageClass == IMAGE_SYM_CLASS_STATIC)) {
            const char* text;
            if (s->N.Name.Short) {
                std::memcpy(name, s->N.ShortName, 8);
                name[8] = 0;
                text = name;
            } else {
                const size_t at = strings_at + s->N.Name.Long;
                text = at < file.size() ? file.data() + at : nullptr;
            }
            // Section symbols (".text") and labels without a name of their own are no functions.
            if (text && text[0] != '.' && !(s->StorageClass == IMAGE_SYM_CLASS_STATIC && aux))
                add_symbol(image + sections[sec - 1].VirtualAddress + s->Value, 0, text);
        }
        i += aux;
    }
}

void module_of(uintptr_t pc, char* name, size_t size, uintptr_t* base) {
    name[0] = 0;
    *base = 0;
    HMODULE m = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(pc), &m))
        return;
    wchar_t w[MAX_PATH];
    const DWORD n = GetModuleFileNameW(m, w, MAX_PATH);
    if (!n) return;
    const wchar_t* b = w;
    for (DWORD i = 0; i < n; ++i)
        if (w[i] == L'\\' || w[i] == L'/') b = w + i + 1;
    if (!WideCharToMultiByte(CP_UTF8, 0, b, -1, name, int(size), nullptr, nullptr)) name[0] = 0;
    *base = reinterpret_cast<uintptr_t>(m);
}

void write_stack(Out& o, CONTEXT c) {
    o.s("\nstack (the newest first):\n");
    char module[MAX_PATH];
    for (int i = 0; i < 64; ++i) {
#if defined(_M_X64) || defined(__x86_64__)
        const DWORD64 pc = c.Rip;
#else
        const DWORD64 pc = 0;
#endif
        if (!pc) break;
        uintptr_t base;
        module_of(uintptr_t(pc), module, sizeof module, &base);
        write_frame(o, i, uintptr_t(pc), module[0] ? module : nullptr, base);
#if defined(_M_X64) || defined(__x86_64__)
        DWORD64 image = 0;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(pc, &image, nullptr);
        if (f) {
            void* handler_data;
            DWORD64 frame;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, pc, f, &c, &handler_data, &frame, nullptr);
        } else {  // a leaf function: the return address on top of the stack
            if (!c.Rsp) break;
            c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp);
            c.Rsp += 8;
        }
#else
        break;
#endif
    }
}

void write_report(Out& o) {
    write_tail(o);
    char name[40];
    file_name(name);
    wchar_t wpath[1100];
    size_t k = std::wcslen(g_wfolder);
    std::memcpy(wpath, g_wfolder, k * sizeof(wchar_t));
    for (const char* p = name; *p; ++p) wpath[k++] = wchar_t(*p);
    wpath[k] = 0;
    char path[sizeof g_folder + sizeof name];
    std::strcpy(path, g_folder);
    std::strcat(path, name);
    CreateDirectoryW(g_wfolder, nullptr);  // made only when there is a report
    HANDLE h = CreateFileW(wpath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    DWORD w;
    if (h != INVALID_HANDLE_VALUE) {
        WriteFile(h, o.buf, DWORD(o.n), &w, nullptr);
        FlushFileBuffers(h);
        CloseHandle(h);
        if (err && err != INVALID_HANDLE_VALUE) {
            const char m[] = "PickUp Express crashed: a report was written to ";
            WriteFile(err, m, sizeof m - 1, &w, nullptr);
            WriteFile(err, path, DWORD(std::strlen(path)), &w, nullptr);
            WriteFile(err, "\n", 1, &w, nullptr);
        }
        if (g_after) g_after(path);
    } else if (err && err != INVALID_HANDLE_VALUE) {
        const char m[] = "PickUp Express crashed, and its report could not be written:\n";
        WriteFile(err, m, sizeof m - 1, &w, nullptr);
        WriteFile(err, o.buf, DWORD(o.n), &w, nullptr);
    }
}

std::atomic<bool> g_crashed{false};

LONG WINAPI filter(EXCEPTION_POINTERS* ep) {
    if (g_crashed.exchange(true)) return EXCEPTION_EXECUTE_HANDLER;
    Out& o = g_out;
    o.s(g_header);
    const EXCEPTION_RECORD* r = ep->ExceptionRecord;
    o.s("\nfault: ");
    o.s(exception_name(r->ExceptionCode));
    o.s(" (");
    o.hex(r->ExceptionCode, 8);
    o.s(") at code ");
    o.hex(uintptr_t(r->ExceptionAddress));
    const char* name;
    uintptr_t off;
    if (find_symbol(uintptr_t(r->ExceptionAddress), &name, &off)) {
        o.s(" in ");
        o.s(name);
        o.s(" + ");
        o.hex(off);
    }
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2) {
        o.s(r->ExceptionInformation[0] == 0 ? ", reading " : r->ExceptionInformation[0] == 1 ? ", writing " : ", executing ");
        o.hex(r->ExceptionInformation[1]);
    }
    o.ch('\n');
    write_stack(o, *ep->ContextRecord);
    write_report(o);
    // The process ends with the exception's code; our message replaces Windows' own box.
    return EXCEPTION_EXECUTE_HANDLER;
}

void on_abort(int) {
    if (g_crashed.exchange(true)) return;
    CONTEXT c;
    RtlCaptureContext(&c);
    Out& o = g_out;
    o.s(g_header);
    o.s("\nfault: SIGABRT (aborted)\n");
    write_stack(o, c);
    write_report(o);
    std::signal(SIGABRT, SIG_DFL);  // abort() goes on: exit code 3
}

}  // namespace

void install_system() {
    read_symbols();
    sort_symbols();
    std::wstring w(1024, L'\0');
    const int n = MultiByteToWideChar(CP_UTF8, 0, g_folder, -1, w.data(), int(w.size()));
    if (n > 0) std::memcpy(g_wfolder, w.data(), size_t(n) * sizeof(wchar_t));
    for (wchar_t* p = g_wfolder; *p; ++p)
        if (*p == L'/') *p = L'\\';
    // Room for the filter after a stack overflow (on this thread: the game's).
    ULONG guarantee = 64 * 1024;
    SetThreadStackGuarantee(&guarantee);
    SetUnhandledExceptionFilter(filter);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    std::signal(SIGABRT, on_abort);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
}

}  // namespace pux::crash::detail
#endif
