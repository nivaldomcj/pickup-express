// The few Win32, WGL and OpenGL 1.x declarations gtModern uses.
//
// Declared by hand so the plugin builds from macOS/Linux with only clang-cl and
// lld-link: no Windows SDK, no MSVC CRT. Import libraries come from the .def
// files in defs/ (see CMakeLists.txt). Values are the documented Win32/GL ones.
#pragma once

#include <stddef.h>
#include <stdint.h>

#define WINAPI __stdcall
#define WIN_IMPORT extern "C" __declspec(dllimport)

typedef int BOOL;
typedef unsigned long DWORD;
typedef void* HANDLE;
typedef struct HINSTANCE__* HINSTANCE;
typedef HINSTANCE HMODULE;
typedef struct HWND__* HWND;
typedef struct HDC__* HDC;
typedef struct HGLRC__* HGLRC;
typedef struct HMONITOR__* HMONITOR;
typedef intptr_t (WINAPI* FARPROC)();

struct RECT { long left, top, right, bottom; };
struct POINT { long x, y; };
struct MONITORINFO { DWORD cbSize; RECT rcMonitor; RECT rcWork; DWORD dwFlags; };

struct PIXELFORMATDESCRIPTOR {
  uint16_t nSize, nVersion;
  DWORD dwFlags;
  uint8_t iPixelType, cColorBits, cRedBits, cRedShift, cGreenBits, cGreenShift, cBlueBits,
      cBlueShift, cAlphaBits, cAlphaShift, cAccumBits, cAccumRedBits, cAccumGreenBits,
      cAccumBlueBits, cAccumAlphaBits, cDepthBits, cStencilBits, cAuxBuffers, iLayerType,
      bReserved;
  DWORD dwLayerMask, dwVisibleMask, dwDamageMask;
};
static_assert(sizeof(PIXELFORMATDESCRIPTOR) == 40);

enum : DWORD {
  PFD_DOUBLEBUFFER = 0x1, PFD_DRAW_TO_WINDOW = 0x4, PFD_SUPPORT_OPENGL = 0x20,
  DLL_PROCESS_ATTACH = 1,
  GWL_STYLE = (DWORD)-16, GWL_EXSTYLE = (DWORD)-20,
  WS_POPUP = 0x80000000, WS_VISIBLE = 0x10000000, WS_CAPTION = 0x00C00000,
  WS_SYSMENU = 0x00080000, WS_MINIMIZEBOX = 0x00020000, WS_OVERLAPPED = 0,
  SWP_NOZORDER = 0x4, SWP_NOACTIVATE = 0x10, SWP_FRAMECHANGED = 0x20, SWP_SHOWWINDOW = 0x40,
  MONITOR_DEFAULTTONEAREST = 2,
  MB_ICONWARNING = 0x30,
};

// kernel32
WIN_IMPORT void WINAPI OutputDebugStringA(const char*);
WIN_IMPORT DWORD WINAPI GetModuleFileNameA(HMODULE, char*, DWORD);
WIN_IMPORT void* WINAPI AddVectoredExceptionHandler(unsigned long first, void* handler);
WIN_IMPORT BOOL WINAPI QueryPerformanceCounter(int64_t*);
WIN_IMPORT BOOL WINAPI QueryPerformanceFrequency(int64_t*);
WIN_IMPORT void WINAPI Sleep(DWORD ms);
WIN_IMPORT HMODULE WINAPI GetModuleHandleA(const char*);
WIN_IMPORT FARPROC WINAPI GetProcAddress(HMODULE, const char*);
// user32
WIN_IMPORT HDC WINAPI GetDC(HWND);
WIN_IMPORT int WINAPI ReleaseDC(HWND, HDC);
WIN_IMPORT BOOL WINAPI GetClientRect(HWND, RECT*);
WIN_IMPORT BOOL WINAPI AdjustWindowRectEx(RECT*, DWORD, BOOL, DWORD);
WIN_IMPORT long WINAPI GetWindowLongA(HWND, int);
WIN_IMPORT long WINAPI SetWindowLongA(HWND, int, long);
WIN_IMPORT BOOL WINAPI SetWindowPos(HWND, HWND, int, int, int, int, unsigned);
WIN_IMPORT HMONITOR WINAPI MonitorFromWindow(HWND, DWORD);
WIN_IMPORT BOOL WINAPI GetMonitorInfoA(HMONITOR, MONITORINFO*);
WIN_IMPORT BOOL WINAPI SetForegroundWindow(HWND);
WIN_IMPORT HWND WINAPI GetForegroundWindow();
WIN_IMPORT int WINAPI ShowCursor(BOOL);
WIN_IMPORT int WINAPI MessageBoxA(HWND, const char*, const char*, unsigned);
// gdi32
WIN_IMPORT int WINAPI ChoosePixelFormat(HDC, const PIXELFORMATDESCRIPTOR*);
WIN_IMPORT BOOL WINAPI SetPixelFormat(HDC, int, const PIXELFORMATDESCRIPTOR*);
WIN_IMPORT int WINAPI GetPixelFormat(HDC);
WIN_IMPORT BOOL WINAPI SwapBuffers(HDC);
WIN_IMPORT int WINAPI GetDeviceCaps(HDC, int);
enum { LOGPIXELSX = 88, VREFRESH = 116 };
// opengl32: WGL
WIN_IMPORT HGLRC WINAPI wglCreateContext(HDC);
WIN_IMPORT BOOL WINAPI wglDeleteContext(HGLRC);
WIN_IMPORT BOOL WINAPI wglMakeCurrent(HDC, HGLRC);
WIN_IMPORT FARPROC WINAPI wglGetProcAddress(const char*);

// opengl32: OpenGL 1.1
typedef unsigned GLenum;
typedef unsigned GLbitfield;
typedef unsigned GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef double GLdouble;
typedef unsigned char GLboolean;
typedef unsigned char GLubyte;

enum : GLenum {
  GL_DEPTH_BUFFER_BIT = 0x100, GL_COLOR_BUFFER_BIT = 0x4000,
  GL_POINTS = 0, GL_LINES = 1, GL_TRIANGLES = 4,
  GL_NEVER = 0x200, GL_LEQUAL = 0x203, GL_ALWAYS = 0x207,
  GL_ZERO = 0, GL_ONE = 1, GL_SRC_COLOR = 0x300, GL_SRC_ALPHA = 0x302,
  GL_ONE_MINUS_SRC_ALPHA = 0x303, GL_ONE_MINUS_DST_COLOR = 0x307,
  GL_DEPTH_TEST = 0xB71, GL_BLEND = 0xBE2, GL_TEXTURE_2D = 0xDE1, GL_CULL_FACE = 0xB44,
  GL_DITHER = 0xBD0, GL_FOG = 0xB60, GL_LIGHTING = 0xB50, GL_SCISSOR_TEST = 0xC11,
  GL_FLAT = 0x1D00, GL_SMOOTH = 0x1D01,
  GL_PROJECTION = 0x1701, GL_MODELVIEW = 0x1700,
  GL_UNSIGNED_BYTE = 0x1401, GL_FLOAT = 0x1406,
  GL_UNSIGNED_SHORT_5_6_5 = 0x8363, GL_UNSIGNED_SHORT_4_4_4_4_REV = 0x8365,
  GL_RGB = 0x1907, GL_RGBA = 0x1908, GL_RGB8 = 0x8051, GL_RGBA8 = 0x8058, GL_BGRA = 0x80E1,
  GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_MIN_FILTER = 0x2801,
  GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803,
  GL_LINEAR = 0x2601, GL_NEAREST = 0x2600, GL_LINEAR_MIPMAP_LINEAR = 0x2703,
  GL_REPEAT = 0x2901, GL_CLAMP_TO_EDGE = 0x812F,
  GL_GENERATE_MIPMAP = 0x8191, GL_TEXTURE_MAX_LEVEL = 0x813D,
  GL_TEXTURE_ENV = 0x2300, GL_TEXTURE_ENV_MODE = 0x2200, GL_MODULATE = 0x2100,
  GL_VERTEX_ARRAY = 0x8074, GL_COLOR_ARRAY = 0x8076, GL_TEXTURE_COORD_ARRAY = 0x8078,
  GL_UNPACK_ALIGNMENT = 0xCF5, GL_PACK_ALIGNMENT = 0xD05, GL_UNPACK_ROW_LENGTH = 0xCF2,
  GL_VENDOR = 0x1F00, GL_RENDERER = 0x1F01, GL_VERSION = 0x1F02,
  GL_MAX_TEXTURE_SIZE = 0xD33, GL_BACK = 0x405,
};

WIN_IMPORT void WINAPI glClear(GLbitfield);
WIN_IMPORT void WINAPI glClearColor(GLfloat, GLfloat, GLfloat, GLfloat);
WIN_IMPORT void WINAPI glClearDepth(GLdouble);
WIN_IMPORT void WINAPI glViewport(GLint, GLint, GLsizei, GLsizei);
WIN_IMPORT void WINAPI glScissor(GLint, GLint, GLsizei, GLsizei);
WIN_IMPORT void WINAPI glMatrixMode(GLenum);
WIN_IMPORT void WINAPI glLoadIdentity();
WIN_IMPORT void WINAPI glOrtho(GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble);
WIN_IMPORT void WINAPI glEnable(GLenum);
WIN_IMPORT void WINAPI glDisable(GLenum);
WIN_IMPORT void WINAPI glBlendFunc(GLenum, GLenum);
WIN_IMPORT void WINAPI glDepthFunc(GLenum);
WIN_IMPORT void WINAPI glDepthMask(GLboolean);
WIN_IMPORT void WINAPI glShadeModel(GLenum);
WIN_IMPORT void WINAPI glGenTextures(GLsizei, GLuint*);
WIN_IMPORT void WINAPI glDeleteTextures(GLsizei, const GLuint*);
WIN_IMPORT void WINAPI glBindTexture(GLenum, GLuint);
WIN_IMPORT void WINAPI glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum,
                                    const void*);
WIN_IMPORT void WINAPI glTexParameteri(GLenum, GLenum, GLint);
WIN_IMPORT void WINAPI glTexEnvi(GLenum, GLenum, GLint);
WIN_IMPORT void WINAPI glPixelStorei(GLenum, GLint);
WIN_IMPORT void WINAPI glEnableClientState(GLenum);
WIN_IMPORT void WINAPI glDisableClientState(GLenum);
WIN_IMPORT void WINAPI glVertexPointer(GLint, GLenum, GLsizei, const void*);
WIN_IMPORT void WINAPI glColorPointer(GLint, GLenum, GLsizei, const void*);
WIN_IMPORT void WINAPI glTexCoordPointer(GLint, GLenum, GLsizei, const void*);
WIN_IMPORT void WINAPI glDrawArrays(GLenum, GLint, GLsizei);
WIN_IMPORT void WINAPI glCopyTexSubImage2D(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei,
                                           GLsizei);
WIN_IMPORT void WINAPI glGetTexImage(GLenum, GLint, GLenum, GLenum, void*);
WIN_IMPORT void WINAPI glReadPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);
WIN_IMPORT void WINAPI glReadBuffer(GLenum);
WIN_IMPORT const GLubyte* WINAPI glGetString(GLenum);
WIN_IMPORT void WINAPI glGetIntegerv(GLenum, GLint*);
WIN_IMPORT GLenum WINAPI glGetError();

// msvcrt.dll (the same C runtime Cc.dll and the original plugins use, so
// memory freed by Cc.dll, e.g. GtTexture's name strings, comes from one heap).
extern "C" {
__declspec(dllimport) void* __cdecl malloc(size_t);
__declspec(dllimport) void __cdecl free(void*);
__declspec(dllimport) char* __cdecl _strdup(const char*);
__declspec(dllimport) void* __cdecl memcpy(void*, const void*, size_t);
__declspec(dllimport) void* __cdecl memset(void*, int, size_t);
__declspec(dllimport) int __cdecl _vsnprintf(char*, size_t, const char*, __builtin_va_list);
__declspec(dllimport) char* __cdecl getenv(const char*);
__declspec(dllimport) int __cdecl atoi(const char*);
struct FILE;
__declspec(dllimport) FILE* __cdecl fopen(const char*, const char*);
__declspec(dllimport) int __cdecl fputs(const char*, FILE*);
__declspec(dllimport) size_t __cdecl fwrite(const void*, size_t, size_t, FILE*);
__declspec(dllimport) int __cdecl fflush(FILE*);
__declspec(dllimport) int __cdecl fclose(FILE*);
}
