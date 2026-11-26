// Entry point of our Cc.dll. No CRT is linked (/NODEFAULTLIB): no static
// constructors, no exceptions, no RTTI. The original's own initialisation
// runs in CcOrig.dll, loaded by the Windows loader through the forwarders;
// what its CRT does for the classes that are ours (the PhCollided* pools'
// static constructors and atexit destructors) is done here.
#include "ph.h"
#include "probe.h"

extern "C" {
int _fltused = 0;  // referenced by any object file that uses floating point

int __stdcall DllMainCRTStartup(void*, unsigned long reason, void*) {
    if (reason == 1) pux::cc::pools_init();  // DLL_PROCESS_ATTACH
    if (reason == 0) {                       // DLL_PROCESS_DETACH
        pux::cc::probe::write_log();
        pux::cc::pools_exit();
    }
    return 1;
}
}
