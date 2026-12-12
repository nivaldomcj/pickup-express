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

// A fatal error: the message (printf's format) written to stderr and handed to
// the fail hook (pux-game's: the crash log's reason, src/crash), then abort().
[[noreturn]] void fail(const char* fmt, ...);
using FailHook = void (*)(const char* text);
void set_fail_hook(FailHook hook);

}  // namespace pux::cc::native

namespace pux::cc::native {

// Whether p lies in the arena's 4 GB window (ptr32.h).
bool in_arena(const void* p);

// fn(arg) on a stack of `size` bytes inside the arena, on the calling thread
// (stack.cpp): the original's code keeps pointers to its stack objects in
// 32-bit fields. Called directly when the thread's stack is inside already.
void run_on_stack(void (*fn)(void*), void* arg, unsigned long size);

}  // namespace pux::cc::native
