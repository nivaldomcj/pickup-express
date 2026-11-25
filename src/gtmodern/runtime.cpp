// The little C++ runtime gtModern needs, on top of msvcrt.dll.
//
// The plugin links no CRT library (/NODEFAULTLIB): no static constructors, no
// exceptions, no RTTI. Heap memory comes from msvcrt.dll's malloc/free, the
// heap Cc.dll uses too, because Cc.dll frees some of the plugin's allocations
// (GtTexture name strings) and the plugin deletes objects Cc.dll created.
#include "win32.h"

extern "C" {
int _fltused = 0;  // referenced by any object file that uses floating point

int WINAPI DllMainCRTStartup(HINSTANCE, DWORD, void*) { return 1; }

int __cdecl _purecall() { return 0; }
}

void* operator new(size_t n) { return malloc(n); }
void* operator new[](size_t n) { return malloc(n); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }

void Format(char* out, size_t size, const char* fmt, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  _vsnprintf(out, size - 1, fmt, ap);
  __builtin_va_end(ap);
  out[size - 1] = 0;
}

// Log to gtModern.log next to the game. Opened on first
// use; GTMODERN_LOG=0 turns it off.
void Log(const char* fmt, ...) {
  static FILE* file = nullptr;
  static bool tried = false;
  if (!tried) {
    tried = true;
    const char* e = getenv("GTMODERN_LOG");
    if (!e || e[0] != '0') file = fopen("gtModern.log", "w");
  }
  char line[512];
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  _vsnprintf(line, sizeof(line) - 1, fmt, ap);
  __builtin_va_end(ap);
  line[sizeof(line) - 1] = 0;
  // (no OutputDebugStringA: under Wine every call is a raised exception)
  if (file) {
    fputs(line, file);
    fflush(file);
  }
}

// GTMODERN_CRASHLOG=1: log the first faults the process raises (code, address,
// registers, stack words) to gtModern.log, for debugging under Wine where
// attaching winedbg to a 32-bit process does not work.
namespace {
struct ExceptionPointers {
  uint32_t* record;   // EXCEPTION_RECORD: code, flags, next, address, nparams, info[]
  uint8_t* context;   // x86 CONTEXT
};
long WINAPI CrashHandler(ExceptionPointers* ep) {
  static int left = 8;
  const uint32_t code = ep->record[0];
  if (code == 0x40010006 || code == 0x406d1388 || code == 0x4001000A || left <= 0) return 0;
  --left;
  const uint8_t* c = ep->context;
  auto reg = [c](int off) { return *(const uint32_t*)(c + off); };
  Log("EXCEPTION %08x at %08x (info %08x %08x)\n", code, ep->record[3], ep->record[5],
      ep->record[6]);
  Log("  eip %08x esp %08x ebp %08x eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x\n",
      reg(0xb8), reg(0xc4), reg(0xb4), reg(0xb0), reg(0xa4), reg(0xac), reg(0xa8), reg(0xa0),
      reg(0x9c));
  // FLOATING_SAVE_AREA at CONTEXT+0x1c: control, status (TOP = bits 11..13), tag words
  Log("  x87 cw %04x sw %04x (top %u) tw %04x\n", reg(0x1c) & 0xffff, reg(0x20) & 0xffff,
      (reg(0x20) >> 11) & 7, reg(0x24) & 0xffff);
  const uint32_t esp = reg(0xc4);
  if (esp > 0x10000 && esp < 0x7fff0000) {
    const uint32_t* st = (const uint32_t*)esp;
    for (int i = 0; i < 48; i += 8)
      Log("  [esp+%02x] %08x %08x %08x %08x %08x %08x %08x %08x\n", i * 4, st[i], st[i + 1],
          st[i + 2], st[i + 3], st[i + 4], st[i + 5], st[i + 6], st[i + 7]);
  }
  return 0;  // EXCEPTION_CONTINUE_SEARCH
}
}  // namespace

void InstallCrashLog() {
  const char* e = getenv("GTMODERN_CRASHLOG");
  if (e && e[0] == '1') AddVectoredExceptionHandler(1, (void*)CrashHandler);
}
