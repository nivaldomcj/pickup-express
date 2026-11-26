// Entry point of our Cc.dll. No CRT is linked (/NODEFAULTLIB): no static
// constructors, no exceptions, no RTTI. The original's own initialisation
// runs in CcOrig.dll, loaded by the Windows loader through the forwarders.
#include "probe.h"

extern "C" {
int _fltused = 0;  // referenced by any object file that uses floating point

int __stdcall DllMainCRTStartup(void*, unsigned long reason, void*) {
    if (reason == 0) pux::cc::probe::write_log();  // DLL_PROCESS_DETACH
    return 1;
}
}
