// Forced into every src/cc source on native builds (-include; CMakeLists.txt).
//
// The sources declare the C runtime and Win32 functions they use themselves,
// with the original's 32-bit signatures (fread with unsigned sizes, FILE*
// kept in Ptr32 fields, gt*.dll plugins). Here those names become the native
// platform layer's (platform.cpp), which keeps exactly those signatures:
// memory comes from the arena, a FILE is an arena handle around the host's,
// and the renderer plugins are built into the program (platform.h).
// Functions whose declarations already match the host (memcpy, strstr,
// sprintf, floor...) keep their names.
#pragma once

#define FILE CcFile
#define fopen cc_fopen
#define fclose cc_fclose
#define fprintf cc_fprintf
#define fread cc_fread
#define fwrite cc_fwrite
#define fseek cc_fseek
#define ftell cc_ftell

#define malloc cc_malloc
#define calloc cc_calloc
#define realloc cc_realloc
#define free cc_free
#define qsort cc_qsort

#define _strdup cc_strdup
#define _stricmp cc_stricmp
#define _strlwr cc_strlwr
#define _purecall cc_purecall

#define LoadLibraryA cc_LoadLibraryA
#define GetProcAddress cc_GetProcAddress
#define FreeLibrary cc_FreeLibrary
#define FindFirstFileA cc_FindFirstFileA
#define FindNextFileA cc_FindNextFileA
#define FindClose cc_FindClose
#define MessageBoxA cc_MessageBoxA
#define OutputDebugStringA cc_OutputDebugStringA
