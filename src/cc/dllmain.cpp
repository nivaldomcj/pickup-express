// Our Cc.dll: a drop-in replacement for PickUp Express's engine DLL, built
// class by class (docs/cc-replacement.md). Exports not implemented here are
// forwarded to the original (CcOrig.dll) by the generated .def file.
//
// No C runtime: the entry point only reports success. The original's own
// initialisation runs when the loader resolves the first forwarder and loads
// CcOrig.dll.
extern "C" int __stdcall DllMainCRTStartup(void*, unsigned long, void*) { return 1; }
