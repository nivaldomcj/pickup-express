// The native platform layer under src/cc (native/crt_names.h, platform.cpp).
#pragma once

class GtDevice;
struct HWND__;

namespace pux::cc::native {

// A renderer built into the program. GtEnumDevices and GtOpenDevice find it
// as the plugin file `file` ("gt*.dll", lowercase), with its dllName,
// dllVer and dllCreate; FreeLibrary of it does nothing.
using DeviceCreate = GtDevice* (*)(void* lib, HWND__* wnd);
void add_device(const char* file, const char* name, unsigned version, DeviceCreate create);

}  // namespace pux::cc::native
