// The parts of the crash log every system shares (crash.cpp), for the
// system's handler (crash_posix.cpp, crash_windows.cpp).
#pragma once

#include <cstddef>
#include <cstdint>

#include "crash/crash.h"

namespace pux::crash::detail {

// A report built in a static buffer: no allocation, safe in a signal handler.
struct Out {
    static constexpr size_t kSize = 48 * 1024;
    char buf[kSize];
    size_t n = 0;
    void s(const char* t);
    void s(const char* t, size_t len);
    void ch(char c);
    void hex(uint64_t v, int digits = 0);  // 0x..., at least `digits` digits
    void dec(uint64_t v, int digits = 0);  // zero-padded to `digits`
};
extern Out g_out;

// The program's own functions, read at install from its symbol table and
// sorted by address; names demangled.
struct Symbol {
    uintptr_t addr;
    uintptr_t size;  // 0: up to the next symbol
    uint32_t name;   // offset into the names
};
void add_symbol(uintptr_t addr, uintptr_t size, const char* name);
void sort_symbols();  // after the last add
// The symbol holding pc, its name and pc's offset into it; false when none does.
bool find_symbol(uintptr_t pc, const char** name, uintptr_t* offset);
size_t symbol_count();

extern char g_header[1024];
extern char g_folder[1024];  // UTF-8, with a trailing separator
extern After g_after;

// crash-YYYYMMDD-HHMMSS.log (UTC, from the clock now) into name (32 bytes).
void file_name(char* name);

// The report's tail: the noted reason and the last lines, oldest first.
void write_tail(Out& o);

// A frame's line: "  #i 0x... name + 0x.. (module + 0x..)"; module may be null.
// Frame 0 is where the fault was; the others are return addresses.
void write_frame(Out& o, int i, uintptr_t pc, const char* module, uintptr_t module_base);

// The system's part of install (crash_posix.cpp, crash_windows.cpp).
void install_system();

}  // namespace pux::crash::detail
