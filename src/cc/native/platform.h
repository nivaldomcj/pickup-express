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

// How the sources' fopen opens a path (returning the host's FILE*, or null):
// by default as given; the native game maps the original's paths relative to
// its folder ("Characters\\benny128.gti") to the host's (src/game_main).
using OpenFile = void* (*)(const char* path, const char* mode);
void set_open_file(OpenFile open);

}  // namespace pux::cc::native
