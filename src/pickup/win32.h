// The Win32 functions the standalone Pickup.exe (PUX_STANDALONE, src/pickup)
// calls directly, declared here because the build has no Windows SDK. They
// resolve through import libraries made from src/pickup/defs/*.def. Handles,
// structures and callbacks are plain words and pointers; src/game/sys.h and
// crt.h wrap them in the game's own types (sys::Msg is MSG, sys::WndClassEx
// WNDCLASSEXA, crt::FindData WIN32_FIND_DATAA, ...).
#pragma once

#ifndef PUX_STANDALONE
#error "pickup/win32.h is for the standalone build (PUX_STANDALONE)"
#endif

#define PUX_WINAPI extern "C" __declspec(dllimport) __attribute__((stdcall))

// kernel32.dll
PUX_WINAPI int QueryPerformanceCounter(long long* v);
PUX_WINAPI int QueryPerformanceFrequency(long long* v);
PUX_WINAPI void Sleep(unsigned long ms);
PUX_WINAPI unsigned long GetTickCount();
PUX_WINAPI void GetSystemTimeAsFileTime(void* filetime);  // the relay client's clock (7.8): pxrec does not hook it
PUX_WINAPI int GetVersionExA(void* info);
PUX_WINAPI unsigned GetDriveTypeA(const char* root);
PUX_WINAPI int SetEnvironmentVariableA(const char* name, const char* value);
PUX_WINAPI unsigned long GetEnvironmentVariableA(const char* name, char* out, unsigned long size);
PUX_WINAPI void* LoadLibraryA(const char* name);
PUX_WINAPI void* LoadLibraryExA(const char* name, void* file, unsigned long flags);
PUX_WINAPI void* GetProcAddress(void* module, const char* name);
PUX_WINAPI int FreeLibrary(void* module);
PUX_WINAPI void* GetModuleHandleA(const char* name);
PUX_WINAPI unsigned long GetModuleFileNameA(void* module, char* out, unsigned long size);
PUX_WINAPI int CreateDirectoryA(const char* path, void* security);
PUX_WINAPI void* FindFirstFileA(const char* pattern, void* data);
PUX_WINAPI int FindNextFileA(void* find, void* data);
PUX_WINAPI int FindClose(void* find);
PUX_WINAPI void OutputDebugStringA(const char* s);
PUX_WINAPI char* GetCommandLineA();
PUX_WINAPI void GetStartupInfoA(void* info);
PUX_WINAPI __attribute__((noreturn)) void ExitProcess(unsigned code);

// user32.dll
PUX_WINAPI int PeekMessageA(void* msg, void* wnd, unsigned first, unsigned last, unsigned remove);
PUX_WINAPI int PostMessageA(void* wnd, unsigned msg, unsigned wparam, long lparam);
PUX_WINAPI int GetMessageA(void* msg, void* wnd, unsigned first, unsigned last);
PUX_WINAPI int TranslateMessage(const void* msg);
PUX_WINAPI long DispatchMessageA(const void* msg);
PUX_WINAPI void PostQuitMessage(int code);
PUX_WINAPI long DefWindowProcA(void* wnd, unsigned msg, unsigned wparam, long lparam);
PUX_WINAPI int SetWindowTextA(void* wnd, const char* text);
PUX_WINAPI void* CreateDialogParamA(void* instance, const char* templ, void* parent, void* proc, long param);
PUX_WINAPI int ShowWindow(void* wnd, int cmd);
PUX_WINAPI int UpdateWindow(void* wnd);
PUX_WINAPI int DestroyWindow(void* wnd);
PUX_WINAPI void* LoadIconA(void* instance, const char* name);
PUX_WINAPI void* LoadCursorA(void* instance, const char* name);
PUX_WINAPI unsigned short RegisterClassExA(const void* wc);
PUX_WINAPI int UnregisterClassA(const char* name, void* instance);
PUX_WINAPI int GetSystemMetrics(int index);
PUX_WINAPI void* CreateWindowExA(unsigned long ex_style, const char* cls, const char* title, unsigned long style, int x, int y,
                                 int w, int h, void* parent, void* menu, void* instance, void* param);
PUX_WINAPI void* SetActiveWindow(void* wnd);
PUX_WINAPI int MessageBoxA(void* wnd, const char* text, const char* caption, unsigned type);

// shell32.dll
PUX_WINAPI void* ShellExecuteA(void* wnd, const char* verb, const char* file, const char* params, const char* dir, int show);
PUX_WINAPI int ShellExecuteExA(void* info);

// dinput.dll
PUX_WINAPI long DirectInputCreateA(void* instance, unsigned long version, void** out, void* outer);
PUX_WINAPI long DirectSoundCreate(const void* guid, void** out, void* outer);  // dsound.dll

// winmm.dll: MCI and the mixer (the CD music)
PUX_WINAPI unsigned long mciSendCommandA(unsigned long id, unsigned msg, unsigned long flags, void* params);
PUX_WINAPI unsigned mixerGetControlDetailsA(void* mixer, void* details, unsigned long flags);
PUX_WINAPI unsigned mixerGetLineControlsA(void* mixer, void* controls, unsigned long flags);
PUX_WINAPI unsigned mixerGetLineInfoA(void* mixer, void* line, unsigned long flags);
PUX_WINAPI unsigned mixerSetControlDetails(void* mixer, void* details, unsigned long flags);
PUX_WINAPI unsigned waveOutOpen(void** wave, unsigned device, const void* format, unsigned long callback, unsigned long instance,
                                unsigned long flags);
PUX_WINAPI unsigned waveOutPrepareHeader(void* wave, void* header, unsigned size);
PUX_WINAPI unsigned waveOutWrite(void* wave, void* header, unsigned size);
// kernel32.dll: the CD music's output thread (src/pickup/cd.cpp)
PUX_WINAPI void* CreateThread(void* security, unsigned long stack, unsigned long(__attribute__((stdcall)) * start)(void*),
                              void* param, unsigned long flags, unsigned long* id);
PUX_WINAPI void* CreateEventA(void* security, int manual, int initial, const char* name);
PUX_WINAPI unsigned long WaitForSingleObject(void* handle, unsigned long ms);

// kernel32.dll: the network links' threads and critical sections (src/game/net*.h)
PUX_WINAPI int TerminateThread(void* thread, unsigned long code);
PUX_WINAPI int CloseHandle(void* handle);
PUX_WINAPI void InitializeCriticalSection(void* cs);
PUX_WINAPI void DeleteCriticalSection(void* cs);
PUX_WINAPI void EnterCriticalSection(void* cs);
PUX_WINAPI void LeaveCriticalSection(void* cs);
// wsock32.dll: Winsock 1.1, by name (src/pickup/defs/wsock32.def)
PUX_WINAPI int WSAStartup(unsigned short version, void* data);
PUX_WINAPI unsigned socket(int af, int type, int protocol);
PUX_WINAPI int bind(unsigned s, const void* addr, int len);
PUX_WINAPI int setsockopt(unsigned s, int level, int name, const void* value, int len);
PUX_WINAPI int sendto(unsigned s, const void* buf, int len, int flags, const void* to, int tolen);
PUX_WINAPI int recvfrom(unsigned s, void* buf, int len, int flags, void* from, int* fromlen);
PUX_WINAPI int closesocket(unsigned s);
PUX_WINAPI int select(int nfds, void* readfds, void* writefds, void* exceptfds, const void* timeout);  // the relay client's wait (7.8)
PUX_WINAPI void* gethostbyname(const char* name);
PUX_WINAPI void* gethostbyaddr(const void* addr, int len, int type);
PUX_WINAPI unsigned long inet_addr(const char* text);
PUX_WINAPI char* inet_ntoa(unsigned in);  // struct in_addr, by value
PUX_WINAPI unsigned short htons(unsigned short v);
PUX_WINAPI unsigned short ntohs(unsigned short v);
// rpcrt4.dll: the server GUID a host makes
PUX_WINAPI long UuidCreate(void* uuid);

#undef PUX_WINAPI

// msvcrt.dll
extern "C" long __cdecl time(long* t);  // XP's msvcrt: a 32-bit time_t

namespace pux::pickup {

// The original Pickup.exe kept beside ours as PickupOriginal.exe: its .rdata
// and .data are the game's initialized data (exe::load, src/pickup/exe.cpp),
// and it is loaded as a data file for its resources (the renderer dialog),
// which our exe does not carry. Set by the entry (src/pickup/entry.cpp).
extern void* g_original_resources;

}  // namespace pux::pickup
