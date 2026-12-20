#pragma once

#include "WWLib/bittype.h"

#include <cmath>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
// GenOnline @fix bobtista 17/11/2026 Provide GetTickCount as windows.h does on Windows.
#include "Utility/time_compat.h"
#include <locale.h>
#if defined(__APPLE__)
#include <xlocale.h>
#endif

#ifndef CALLBACK
#define CALLBACK
#endif

#ifndef WINAPI
#define WINAPI
#endif

#ifndef __stdcall
#define __stdcall
#endif

#ifndef __cdecl
#define __cdecl
#endif

#ifndef __fastcall
#define __fastcall
#endif

// MSVC string-comparison spellings. POSIX has the same APIs without the
// underscore.
#include <strings.h>
#ifndef _stricmp
#define _stricmp strcasecmp
#endif
#ifndef _strnicmp
#define _strnicmp strncasecmp
#endif
#ifndef stricmp
#define stricmp strcasecmp
#endif
#ifndef strnicmp
#define strnicmp strncasecmp
#endif
#ifndef _wcsicmp
#define _wcsicmp wcscasecmp
#endif

// MSVC float-control register API (no-op on non-Win; the engine uses these to
// pin x87 precision, which doesn't apply on macOS/Linux x86_64/arm64 builds
// since SSE/scalar math has fixed precision).
#ifndef _MCW_RC
#define _MCW_RC   0x00000300
#endif
#ifndef _RC_NEAR
#define _RC_NEAR  0x00000000
#endif
#ifndef _RC_DOWN
#define _RC_DOWN  0x00000100
#endif
#ifndef _RC_UP
#define _RC_UP    0x00000200
#endif
#ifndef _RC_CHOP
#define _RC_CHOP  0x00000300
#endif
#ifndef _MCW_PC
#define _MCW_PC   0x00030000
#endif
#ifndef _PC_24
#define _PC_24    0x00020000
#endif
#ifndef _PC_53
#define _PC_53    0x00010000
#endif
#ifndef _PC_64
#define _PC_64    0x00000000
#endif
#ifndef _MCW_EM
#define _MCW_EM   0x0008001f
#endif

inline void _fpreset() {}
inline unsigned int _controlfp(unsigned int /*newctrl*/, unsigned int /*mask*/) { return 0; }
inline int _controlfp_s(unsigned int *current, unsigned int /*newctrl*/, unsigned int /*mask*/) { if (current) *current = 0; return 0; }
inline unsigned int _statusfp() { return 0; }
inline void _clearfp() {}

// _wtoi is the wide-char companion to atoi; provide a wcstol-based shim.
#include <cwchar>
#include <cwctype>
inline int _wtoi(const wchar_t *str)
{
    if (str == nullptr)
    {
        return 0;
    }
    return static_cast<int>(::wcstol(str, nullptr, 10));
}

// itoa is non-standard; some Win headers expose it. Provide a snprintf-backed
// version so legacy callers keep working.
#include <cstdio>
// GenOnline @bugfix bobtista 01/08/2026 Take the destination as an array reference so the
// bound comes from the caller's buffer instead of an assumed 16 bytes. glibc's _FORTIFY_SOURCE
// compares the snprintf bound against the known object size and aborts the process when the
// bound is larger, so the fixed 16 killed every caller with a smaller buffer - notably the
// char suffix[8] in OpenContain's transport exit path, which aborted on every unload.
template <size_t N>
inline char *itoa(int value, char (&buffer)[N], int radix)
{
    if (radix == 16)
    {
        std::snprintf(buffer, N, "%x", value);
    }
    else if (radix == 8)
    {
        std::snprintf(buffer, N, "%o", value);
    }
    else
    {
        std::snprintf(buffer, N, "%d", value);
    }
    return buffer;
}

// MSVC integer-size keywords. Westwood code spells 64-bit integers as
// `__int64` / `unsigned __int64`. Map to long long on non-Windows.
#ifndef __int64
#define __int64 long long
#endif

#ifndef _int64
#define _int64 long long
#endif

#ifndef __forceinline
#define __forceinline inline __attribute__((always_inline))
#endif

#ifndef DECLARE_HANDLE
#define DECLARE_HANDLE(name) typedef void *name
#endif

typedef void *HANDLE;
typedef HANDLE HWND;
typedef HANDLE HINSTANCE;
typedef HANDLE HDC;
typedef HANDLE HGDIOBJ;
typedef HANDLE HBITMAP;
typedef HANDLE HFONT;
typedef HANDLE HKEY;
typedef HANDLE HMODULE;
// FARPROC must be a function pointer type so consumers can call through it.
typedef int (*FARPROC)();

#ifndef HMONITOR_DECLARED
#define HMONITOR_DECLARED
DECLARE_HANDLE(HMONITOR);
#endif

typedef long LONG;
typedef int INT;
typedef float FLOAT;
// TheSuperHackers @bugfix bobtista 05/12/2026 HRESULT is 32-bit so FAILED sees the sign bit of error codes on LP64.
typedef int32_t HRESULT;
typedef void VOID;
typedef void *LPVOID;
typedef void *PVOID;
typedef const void *LPCVOID;
typedef const char *LPCSTR;
typedef char *LPSTR;
typedef BYTE *PBYTE;
typedef BYTE *LPBYTE;
typedef DWORD *LPDWORD;
typedef wchar_t *LPWSTR;
typedef const wchar_t *LPCWSTR;
typedef size_t SIZE_T;
typedef uintptr_t UINT_PTR;
typedef uintptr_t ULONG_PTR;
typedef uintptr_t DWORD_PTR;
typedef intptr_t INT_PTR;
typedef intptr_t LONG_PTR;

typedef struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME;

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

#ifndef WS_POPUP
#define WS_OVERLAPPED 0x00000000L
#define WS_POPUP 0x80000000L
#define WS_VISIBLE 0x10000000L
#define WS_CAPTION 0x00C00000L
#define WS_SYSMENU 0x00080000L
#define WS_THICKFRAME 0x00040000L
#define WS_MINIMIZEBOX 0x00020000L
#define WS_MAXIMIZEBOX 0x00010000L
#define WS_OVERLAPPEDWINDOW (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)
#endif

typedef union _LARGE_INTEGER {
    struct {
        DWORD LowPart;
        LONG HighPart;
    };
    long long QuadPart;
} LARGE_INTEGER;

typedef LONG *LPLONG;
typedef char CHAR;
typedef CHAR *LPCH;
typedef CHAR *PSTR;
// Win message-handler parameter types.
typedef uintptr_t WPARAM;
typedef intptr_t  LPARAM;
typedef intptr_t  LRESULT;
// PBITMAPINFO / PBITMAPINFOHEADER — pointer aliases the Win SDK adds.
struct tagBITMAPINFO;
struct tagBITMAPINFOHEADER;
typedef struct tagBITMAPINFO *PBITMAPINFO;
typedef struct tagBITMAPINFO *LPBITMAPINFO;
typedef struct tagBITMAPINFOHEADER *PBITMAPINFOHEADER;
typedef struct tagBITMAPINFOHEADER *LPBITMAPINFOHEADER;
inline int IsIconic(HWND) { return 0; }
typedef HANDLE HCURSOR;
inline HCURSOR SetCursor(HCURSOR) { return nullptr; }
typedef struct tagPOINT POINT;
inline int GetCursorPos(POINT *) { return 1; }
inline int ScreenToClient(HWND, POINT *) { return 1; }
inline int ClientToScreen(HWND, POINT *) { return 1; }
inline HANDLE GetProcessHeap() { return nullptr; }
inline void *HeapAlloc(HANDLE, DWORD, size_t bytes) { return std::calloc(1, bytes); }
inline int HeapFree(HANDLE, DWORD, void *p) { std::free(p); return 1; }
#ifndef HEAP_ZERO_MEMORY
#define HEAP_ZERO_MEMORY 0x00000008
#endif
typedef void *HLOCAL;
inline void *LocalAlloc(unsigned int /*flags*/, size_t bytes) { return std::calloc(1, bytes); }
inline void *LocalFree(void *p) { std::free(p); return nullptr; }
#ifndef LPTR
#define LPTR 0x40
#endif

// Win file API constants/stubs for screenshot helper paths.
#ifndef GENERIC_READ
#define GENERIC_READ  0x80000000
#endif
#ifndef GENERIC_WRITE
#define GENERIC_WRITE 0x40000000
#endif
#ifndef CREATE_ALWAYS
#define CREATE_ALWAYS 2
#endif
#ifndef OPEN_EXISTING
#define OPEN_EXISTING 3
#endif
#ifndef FILE_ATTRIBUTE_NORMAL
#define FILE_ATTRIBUTE_NORMAL 0x80
#endif
inline HANDLE CreateFile(const char *, DWORD, DWORD, void *, DWORD, DWORD, void *) { return nullptr; }
inline HANDLE CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, void *) { return nullptr; }
inline int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *) { return 0; }
inline int ReadFile(HANDLE, void *, DWORD, DWORD *, void *) { return 0; }

// IDispatch stub for COM calls in W3DWebBrowser.cpp (Win-only path).
struct IDispatch;
typedef IDispatch *LPDISPATCH;
#ifndef OPTIONAL
#define OPTIONAL
#endif

inline unsigned int GetDoubleClickTime() { return 500; }
// GenOnline @bugfix bobtista 30/04/2026 The non-Win entry point
// (SDL3Main.cpp) populates g_compatCommandLine with the argv joined by
// spaces so the engine's parseCommandLine helpers (which expect the
// Win32 GetCommandLineA single-string format) see the actual flags.
// Without this every -headless / -replay / -xres flag silently became
// a no-op on macOS, leaving audio + rendering in their default modes.
extern const char *g_compatCommandLine;
inline const char *GetCommandLineA() { return g_compatCommandLine != nullptr ? g_compatCommandLine : ""; }
// GenOnline @fix bobtista 11/09/2026 The Windows CRT declares __argc and __argv in
// stdlib.h. SDL3Main.cpp defines them on POSIX for the command-line parser.
extern int __argc;
extern char **__argv;
// GenOnline @bugfix bobtista 12/11/2026 Return an empty string instead of leaving the buffer
// uninitialized. Callers parse the buffer without checking the result, and the compiler turned
// the uninitialized read in LogClass::LogClass into a trap that crashed before main.
inline DWORD GetModuleFileName(HMODULE, char *filename, DWORD size)
{
    if (filename != nullptr && size > 0) {
        filename[0] = '\0';
    }
    return 0;
}
inline DWORD GetModuleFileNameA(HMODULE module, char *filename, DWORD size) { return GetModuleFileName(module, filename, size); }
inline void GetLocalTime(SYSTEMTIME *t)
{
    if (t == nullptr) {
        return;
    }

    struct timeval tv;
    if (gettimeofday(&tv, nullptr) != 0) {
        *t = SYSTEMTIME{};
        return;
    }

    struct tm local_tm;
    if (localtime_r(&tv.tv_sec, &local_tm) == nullptr) {
        *t = SYSTEMTIME{};
        return;
    }

    t->wYear = static_cast<WORD>(local_tm.tm_year + 1900);
    t->wMonth = static_cast<WORD>(local_tm.tm_mon + 1);
    t->wDayOfWeek = static_cast<WORD>(local_tm.tm_wday);
    t->wDay = static_cast<WORD>(local_tm.tm_mday);
    t->wHour = static_cast<WORD>(local_tm.tm_hour);
    t->wMinute = static_cast<WORD>(local_tm.tm_min);
    t->wSecond = static_cast<WORD>(local_tm.tm_sec);
    t->wMilliseconds = static_cast<WORD>(tv.tv_usec / 1000);
}
inline DWORD GetLastError() { return static_cast<DWORD>(errno); }
inline void SetLastError(DWORD code) { errno = static_cast<int>(code); }

#include <time.h>
inline int QueryPerformanceFrequency(LARGE_INTEGER *freq)
{
    if (freq == nullptr) { return 0; }
    freq->QuadPart = 1000000000LL;
    return 1;
}
inline int QueryPerformanceCounter(LARGE_INTEGER *cnt)
{
    if (cnt == nullptr) { return 0; }
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    cnt->QuadPart = static_cast<long long>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
    return 1;
}

// Win file enumeration API. Adapted from fbraz3/GeneralsX file_compat.h.
#include "file_compat.h"

// Include the winsock shim for everyone — many engine TUs use socket types
// without explicitly including <winsock.h>, relying on <windows.h> to pull
// it in transitively (which it does with WIN32_LEAN_AND_MEAN cleared).
#include "winsock.h"

// OSVERSIONINFO + GetVersionEx stubs. Adapted from GeneralsX windows_compat.h.
typedef struct _OSVERSIONINFO {
    DWORD dwOSVersionInfoSize;
    DWORD dwMajorVersion;
    DWORD dwMinorVersion;
    DWORD dwBuildNumber;
    DWORD dwPlatformId;
    char szCSDVersion[128];
} OSVERSIONINFO;

inline int GetVersionEx(OSVERSIONINFO * /*info*/) { return 0; }

typedef struct _MEMORYSTATUS {
    DWORD dwLength;
    DWORD dwMemoryLoad;
    DWORD dwTotalPhys;
    DWORD dwAvailPhys;
    DWORD dwTotalPageFile;
    DWORD dwAvailPageFile;
    DWORD dwTotalVirtual;
    DWORD dwAvailVirtual;
} MEMORYSTATUS, *LPMEMORYSTATUS;

inline void GlobalMemoryStatus(MEMORYSTATUS *m)
{
    if (m == nullptr)
    {
        return;
    }
    *m = MEMORYSTATUS{};
    m->dwLength = sizeof(*m);
}

// Win virtual-key codes (subset that engine GUI uses).
#ifndef VK_BACK
#define VK_BACK     0x08
#endif
#ifndef VK_TAB
#define VK_TAB      0x09
#endif
#ifndef VK_RETURN
#define VK_RETURN   0x0D
#endif
#ifndef VK_SHIFT
#define VK_SHIFT    0x10
#endif
#ifndef VK_CONTROL
#define VK_CONTROL  0x11
#endif
#ifndef VK_ESCAPE
#define VK_ESCAPE   0x1B
#endif
#ifndef VK_SPACE
#define VK_SPACE    0x20
#endif
#ifndef VK_DELETE
#define VK_DELETE   0x2E
#endif
#ifndef VK_INSERT
#define VK_INSERT   0x2D
#endif
#ifndef VK_F1
#define VK_F1       0x70
#endif
#ifndef VK_F2
#define VK_F2       0x71
#endif
#ifndef VK_F3
#define VK_F3       0x72
#endif
#ifndef VK_F4
#define VK_F4       0x73
#endif
#ifndef VK_F5
#define VK_F5       0x74
#endif
#ifndef VK_F6
#define VK_F6       0x75
#endif
#ifndef VK_F7
#define VK_F7       0x76
#endif
#ifndef VK_F8
#define VK_F8       0x77
#endif
#ifndef VK_F9
#define VK_F9       0x78
#endif
#ifndef VK_F10
#define VK_F10      0x79
#endif
inline short GetAsyncKeyState(int) { return 0; }

#ifndef LOCALE_SYSTEM_DEFAULT
#define LOCALE_SYSTEM_DEFAULT 0x0800
#endif
#ifndef LOCALE_USER_DEFAULT
#define LOCALE_USER_DEFAULT 0x0400
#endif
#ifndef DATE_SHORTDATE
#define DATE_SHORTDATE 0x0001
#endif
#ifndef DATE_LONGDATE
#define DATE_LONGDATE 0x0002
#endif
#ifndef TIME_NOSECONDS
#define TIME_NOSECONDS 0x0002
#endif
#ifndef TIME_FORCE24HOURFORMAT
#define TIME_FORCE24HOURFORMAT 0x0008
#endif
#ifndef TIME_NOTIMEMARKER
#define TIME_NOTIMEMARKER 0x0004
#endif
#ifndef VER_PLATFORM_WIN32_WINDOWS
#define VER_PLATFORM_WIN32_WINDOWS 1
#endif
#ifndef VER_PLATFORM_WIN32_NT
#define VER_PLATFORM_WIN32_NT 2
#endif

// Formats with strftime in the user's LC_TIME locale. Returns the length including the terminator, or 0 on failure.
inline int FormatSystemTime(const SYSTEMTIME *time, const char *format, char *buf, int bufsize)
{
    if (buf == nullptr || bufsize <= 0) { return 0; }
    buf[0] = '\0';

    SYSTEMTIME now;
    if (time == nullptr) {
        GetLocalTime(&now);
        time = &now;
    }

    struct tm t = {};
    t.tm_year = time->wYear - 1900;
    t.tm_mon = time->wMonth - 1;
    t.tm_mday = time->wDay;
    t.tm_wday = time->wDayOfWeek;
    t.tm_hour = time->wHour;
    t.tm_min = time->wMinute;
    t.tm_sec = time->wSecond;
    t.tm_isdst = -1;

    size_t length;
    locale_t locale = newlocale(LC_TIME_MASK, "", (locale_t)0);
    if (locale != (locale_t)0) {
        length = strftime_l(buf, bufsize, format, &t, locale);
        freelocale(locale);
    } else {
        length = strftime(buf, bufsize, format, &t);
    }
    if (length == 0) {
        buf[0] = '\0';
        return 0;
    }
    return static_cast<int>(length) + 1;
}
inline int FormatSystemTimeW(const SYSTEMTIME *time, const char *format, wchar_t *buf, int bufsize)
{
    if (buf == nullptr || bufsize <= 0) { return 0; }
    char narrow[256];
    int length = FormatSystemTime(time, format, narrow, bufsize < 256 ? bufsize : 256);
    for (int i = 0; i < length; ++i) {
        buf[i] = static_cast<wchar_t>(static_cast<unsigned char>(narrow[i]));
    }
    if (length == 0) { buf[0] = L'\0'; }
    return length;
}
inline const char *GetTimeFormatString(unsigned long flags)
{
    return (flags & TIME_NOSECONDS) ? "%H:%M" : "%H:%M:%S";
}
inline int GetTimeFormat(unsigned long, unsigned long flags, const SYSTEMTIME *time, const char *, char *buf, int bufsize)
{
    return FormatSystemTime(time, GetTimeFormatString(flags), buf, bufsize);
}
inline int GetDateFormatW(unsigned long, unsigned long, const SYSTEMTIME *time, const wchar_t *, wchar_t *buf, int bufsize)
{
    return FormatSystemTimeW(time, "%x", buf, bufsize);
}
inline int GetTimeFormatW(unsigned long, unsigned long flags, const SYSTEMTIME *time, const wchar_t *, wchar_t *buf, int bufsize)
{
    return FormatSystemTimeW(time, GetTimeFormatString(flags), buf, bufsize);
}

// Win critical section types backed by pthread_mutex.
#include <pthread.h>
typedef pthread_mutex_t CRITICAL_SECTION;
inline void InitializeCriticalSection(CRITICAL_SECTION *cs)
{
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(cs, &attr);
    pthread_mutexattr_destroy(&attr);
}
inline void DeleteCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_destroy(cs); }
inline void EnterCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_lock(cs); }
inline void LeaveCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_unlock(cs); }
inline int CopyFileA(const char *, const char *, int) { return 0; }
inline int SetWindowText(HWND, const char *) { return 0; }
inline int SetWindowTextW(HWND, const wchar_t *) { return 0; }
inline int SetWindowTextA(HWND, const char *) { return 0; }
typedef HANDLE HKL;
inline HKL GetKeyboardLayout(DWORD) { return nullptr; }

// Win threading. Stubbed; pthread is the real backend on POSIX, but the
// engine's thread-spawning paths are limited (network lobby pings, etc.).
typedef DWORD (*LPTHREAD_START_ROUTINE)(void *);
inline HANDLE CreateThread(void *, DWORD, LPTHREAD_START_ROUTINE, void *, DWORD, DWORD *) { return nullptr; }
inline int TerminateThread(HANDLE, DWORD) { return 0; }
inline int WaitForSingleObject(HANDLE, DWORD) { return 0; }
#ifndef INFINITE
#define INFINITE 0xFFFFFFFFu
#endif
#ifndef WAIT_OBJECT_0
#define WAIT_OBJECT_0 0
#endif
#ifndef WAIT_TIMEOUT
#define WAIT_TIMEOUT 258
#endif

// GlobalAlloc / GlobalFree — Win heap APIs, mapped to malloc/free.
#ifndef GMEM_FIXED
#define GMEM_FIXED 0
#endif
#ifndef GMEM_ZEROINIT
#define GMEM_ZEROINIT 0x40
#endif
inline void *GlobalAlloc(unsigned int flags, size_t bytes)
{
    void *p = std::malloc(bytes);
    if (p && (flags & GMEM_ZEROINIT))
    {
        std::memset(p, 0, bytes);
    }
    return p;
}
inline void *GlobalFree(void *p) { std::free(p); return nullptr; }
inline size_t GlobalSize(void * /*p*/) { return 0; }
inline void *GlobalReAlloc(void *p, size_t bytes, unsigned int /*flags*/) { return std::realloc(p, bytes); }

inline int AddFontResource(const char *) { return 0; }
inline int AddFontResourceA(const char *) { return 0; }
inline int RemoveFontResource(const char *) { return 0; }
inline int RemoveFontResourceA(const char *) { return 0; }
inline HANDLE CreateMutex(void *, int, const char *) { return nullptr; }
inline HANDLE CreateMutexW(void *, int, const wchar_t *) { return nullptr; }
inline HANDLE CreateMutexA(void *, int, const char *) { return nullptr; }
inline int CloseHandle(HANDLE) { return 0; }
#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
// POSIX file and text functions take UTF-8.
inline UINT GetACP() { return CP_UTF8; }
#ifndef ERROR_ALREADY_EXISTS
#define ERROR_ALREADY_EXISTS 183
#endif
#ifndef ERROR_FILE_NOT_FOUND
#define ERROR_FILE_NOT_FOUND 2
#endif
#ifndef ERROR_PATH_NOT_FOUND
#define ERROR_PATH_NOT_FOUND 3
#endif
#ifndef ERROR_INVALID_DATA
#define ERROR_INVALID_DATA 13
#endif
#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS 0
#endif

inline int MessageBox(HWND, const char *, const char *, unsigned long) { return 0; }
inline int MessageBoxA(HWND, const char *, const char *, unsigned long) { return 0; }
inline int MessageBoxW(HWND, const wchar_t *, const wchar_t *, unsigned long) { return 0; }
inline int ShowWindow(HWND, int) { return 0; }
inline DWORD GetModuleFileNameW(HMODULE, wchar_t *filename, DWORD size)
{
    if (filename != nullptr && size > 0) {
        filename[0] = L'\0';
    }
    return 0;
}

#ifndef MB_OK
#define MB_OK              0x00000000
#endif
#ifndef MB_OKCANCEL
#define MB_OKCANCEL        0x00000001
#endif
#ifndef MB_YESNO
#define MB_YESNO           0x00000004
#endif
#ifndef MB_ABORTRETRYIGNORE
#define MB_ABORTRETRYIGNORE 0x00000002
#endif
#ifndef MB_ICONERROR
#define MB_ICONERROR       0x00000010
#endif
#ifndef MB_ICONSTOP
#define MB_ICONSTOP        MB_ICONERROR
#endif
#ifndef MB_ICONWARNING
#define MB_ICONWARNING     0x00000030
#endif
#ifndef MB_ICONINFORMATION
#define MB_ICONINFORMATION 0x00000040
#endif
#ifndef MB_TOPMOST
#define MB_TOPMOST         0x00040000
#endif
#ifndef MB_SYSTEMMODAL
#define MB_SYSTEMMODAL     0x00001000
#endif
#ifndef MB_TASKMODAL
#define MB_TASKMODAL       0x00002000
#endif
#ifndef MB_APPLMODAL
#define MB_APPLMODAL       0x00000000
#endif
#ifndef MB_DEFBUTTON3
#define MB_DEFBUTTON3      0x00000200
#endif

#ifndef IDOK
#define IDOK     1
#endif
#ifndef IDCANCEL
#define IDCANCEL 2
#endif
#ifndef IDABORT
#define IDABORT  3
#endif
#ifndef IDRETRY
#define IDRETRY  4
#endif
#ifndef IDIGNORE
#define IDIGNORE 5
#endif
#ifndef IDYES
#define IDYES    6
#endif
#ifndef IDNO
#define IDNO     7
#endif

inline void DebugBreak() {}

#ifndef SW_HIDE
#define SW_HIDE            0
#endif
#ifndef SW_SHOWNORMAL
#define SW_SHOWNORMAL      1
#endif
#ifndef SW_SHOW
#define SW_SHOW            5
#endif
#ifndef SW_SHOWNA
#define SW_SHOWNA          8
#endif

typedef struct _EXCEPTION_RECORD EXCEPTION_RECORD;
typedef struct _CONTEXT CONTEXT;
typedef struct _EXCEPTION_POINTERS {
    EXCEPTION_RECORD *ExceptionRecord;
    CONTEXT          *ContextRecord;
} EXCEPTION_POINTERS, *LPEXCEPTION_POINTERS;

#ifndef __max
#define __max(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef __min
#define __min(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef _stat
#define _stat stat
#endif
#ifndef _S_IFDIR
#define _S_IFDIR S_IFDIR
#endif

#ifndef CreateDirectory
inline int CreateDirectory(const char *p, void * /*attrs*/)
{
    const std::string normalized = NormalizeWin32PathForHost(p);
    return mkdir(normalized.c_str(), 0755) == 0;
}
inline int CreateDirectoryA(const char *p, void * /*attrs*/)
{
    const std::string normalized = NormalizeWin32PathForHost(p);
    return mkdir(normalized.c_str(), 0755) == 0;
}
#endif

typedef struct tagPOINT {
    LONG x;
    LONG y;
} POINT;

typedef struct tagSIZE {
    LONG cx;
    LONG cy;
} SIZE;

typedef struct tagPOINTFLOAT {
    FLOAT x;
    FLOAT y;
} POINTFLOAT;

typedef struct tagRECT {
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT;

typedef RECT *LPRECT;
typedef const RECT *LPCRECT;

typedef struct tagMONITORINFO {
    DWORD cbSize;
    RECT rcMonitor;
    RECT rcWork;
    DWORD dwFlags;
} MONITORINFO;

typedef struct tagPALETTEENTRY {
    BYTE peRed;
    BYTE peGreen;
    BYTE peBlue;
    BYTE peFlags;
} PALETTEENTRY;

// TheSuperHackers @bugfix bobtista 05/12/2026 Match the 14 and 40 byte BMP file layouts on LP64.
#pragma pack(push, 2)
typedef struct tagBITMAPFILEHEADER {
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1;
    WORD bfReserved2;
    DWORD bfOffBits;
} BITMAPFILEHEADER;
#pragma pack(pop)
static_assert(sizeof(BITMAPFILEHEADER) == 14, "BITMAPFILEHEADER must match the BMP file layout");

typedef struct tagBITMAPINFOHEADER {
    DWORD biSize;
    int32_t biWidth;
    int32_t biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    int32_t biXPelsPerMeter;
    int32_t biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;
static_assert(sizeof(BITMAPINFOHEADER) == 40, "BITMAPINFOHEADER must match the BMP file layout");

typedef struct tagRGBQUAD {
    BYTE rgbBlue;
    BYTE rgbGreen;
    BYTE rgbRed;
    BYTE rgbReserved;
} RGBQUAD;

typedef struct tagBITMAPINFO {
    BITMAPINFOHEADER bmiHeader;
    RGBQUAD bmiColors[1];
} BITMAPINFO;

typedef struct tagTEXTMETRIC {
    LONG tmHeight;
    LONG tmAscent;
    LONG tmDescent;
    LONG tmInternalLeading;
    LONG tmExternalLeading;
    LONG tmAveCharWidth;
    LONG tmMaxCharWidth;
    LONG tmWeight;
    LONG tmOverhang;
    LONG tmDigitizedAspectX;
    LONG tmDigitizedAspectY;
    wchar_t tmFirstChar;
    wchar_t tmLastChar;
    wchar_t tmDefaultChar;
    wchar_t tmBreakChar;
    BYTE tmItalic;
    BYTE tmUnderlined;
    BYTE tmStruckOut;
    BYTE tmPitchAndFamily;
    BYTE tmCharSet;
} TEXTMETRIC;

typedef struct tagLOGFONTA {
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    char lfFaceName[32];
} LOGFONTA;

typedef LOGFONTA LOGFONT;

typedef struct _GLYPHMETRICSFLOAT {
    FLOAT gmfBlackBoxX;
    FLOAT gmfBlackBoxY;
    POINTFLOAT gmfptGlyphOrigin;
    FLOAT gmfCellIncX;
    FLOAT gmfCellIncY;
} GLYPHMETRICSFLOAT;

typedef GLYPHMETRICSFLOAT *LPGLYPHMETRICSFLOAT;

typedef struct _RGNDATAHEADER {
    DWORD dwSize;
    DWORD iType;
    DWORD nCount;
    DWORD nRgnSize;
    RECT rcBound;
} RGNDATAHEADER;

typedef struct _RGNDATA {
    RGNDATAHEADER rdh;
    char Buffer[1];
} RGNDATA;

#ifndef GUID_DEFINED
#define GUID_DEFINED
typedef struct GUID {
    unsigned long Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} GUID;
#endif

#ifndef CONST
#define CONST const
#endif

#ifndef FAR
#define FAR
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef TRUE
#define TRUE 1
#endif

#ifndef S_OK
#define S_OK ((HRESULT)0L)
#endif

#ifndef S_FALSE
#define S_FALSE ((HRESULT)1L)
#endif

#ifndef E_UNEXPECTED
#define E_UNEXPECTED ((HRESULT)0x8000FFFFL)
#endif

#ifndef E_NOTIMPL
#define E_NOTIMPL ((HRESULT)0x80004001L)
#endif

#ifndef E_NOINTERFACE
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#endif

#ifndef E_POINTER
#define E_POINTER ((HRESULT)0x80004003L)
#endif

#ifndef E_ABORT
#define E_ABORT ((HRESULT)0x80004004L)
#endif

#ifndef E_FAIL
#define E_FAIL ((HRESULT)0x80004005L)
#endif

#ifndef E_ACCESSDENIED
#define E_ACCESSDENIED ((HRESULT)0x80070005L)
#endif

#ifndef E_HANDLE
#define E_HANDLE ((HRESULT)0x80070006L)
#endif

#ifndef E_OUTOFMEMORY
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#endif

#ifndef E_INVALIDARG
#define E_INVALIDARG ((HRESULT)0x80070057L)
#endif

#ifndef FAILED
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#endif

#ifndef SUCCEEDED
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#endif

#ifndef MAKE_HRESULT
#define MAKE_HRESULT(sev, fac, code) \
    ((HRESULT)(((unsigned long)(sev) << 31) | ((unsigned long)(fac) << 16) | ((unsigned long)(code))))
#endif

#ifndef SEVERITY_SUCCESS
#define SEVERITY_SUCCESS 0
#endif

#ifndef SEVERITY_ERROR
#define SEVERITY_ERROR 1
#endif

#ifndef FACILITY_NULL
#define FACILITY_NULL 0
#endif

#ifndef FACILITY_RPC
#define FACILITY_RPC 1
#endif

#ifndef FACILITY_DISPATCH
#define FACILITY_DISPATCH 2
#endif

#ifndef FACILITY_STORAGE
#define FACILITY_STORAGE 3
#endif

#ifndef FACILITY_ITF
#define FACILITY_ITF 4
#endif

#ifndef FACILITY_WIN32
#define FACILITY_WIN32 7
#endif

#ifndef LOWORD
#define LOWORD(l) ((WORD)((DWORD_PTR)(l) & 0xFFFF))
#endif

#ifndef HIWORD
#define HIWORD(l) ((WORD)((DWORD_PTR)(l) >> 16))
#endif

#ifndef LOBYTE
#define LOBYTE(w) ((BYTE)((WORD)(w) & 0xFF))
#endif

#ifndef HIBYTE
#define HIBYTE(w) ((BYTE)((WORD)(w) >> 8))
#endif

#ifndef WINVER
#define WINVER 0x0600
#endif

#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#ifndef GWL_STYLE
#define GWL_STYLE (-16)
#endif

#ifndef SWP_NOZORDER
#define SWP_NOZORDER 0x0004
#endif

#ifndef MONITOR_DEFAULTTOPRIMARY
#define MONITOR_DEFAULTTOPRIMARY 0x00000001
#endif

#ifndef HWND_TOPMOST
#define HWND_TOPMOST ((HWND)(intptr_t)-1)
#endif

#ifndef HWND_NOTOPMOST
#define HWND_NOTOPMOST ((HWND)(intptr_t)-2)
#endif

#ifndef SWP_NOSIZE
#define SWP_NOSIZE 0x0001
#define SWP_NOMOVE 0x0002
#define SWP_NOACTIVATE 0x0010
#define SWP_FRAMECHANGED 0x0020
#endif

#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800
#endif

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
#endif

#ifndef BI_RGB
#define BI_RGB 0
#endif

#ifndef DIB_RGB_COLORS
#define DIB_RGB_COLORS 0
#endif

#ifndef ETO_OPAQUE
#define ETO_OPAQUE 0x0002
#endif

#ifndef FW_NORMAL
#define FW_NORMAL 400
#endif

#ifndef FW_SEMIBOLD
#define FW_SEMIBOLD 600
#endif
#ifndef FW_BOLD
#define FW_BOLD 700
#endif

#ifndef DEFAULT_CHARSET
#define DEFAULT_CHARSET 1
#endif

#ifndef OUT_DEFAULT_PRECIS
#define OUT_DEFAULT_PRECIS 0
#endif

#ifndef CLIP_DEFAULT_PRECIS
#define CLIP_DEFAULT_PRECIS 0
#endif

#ifndef ANTIALIASED_QUALITY
#define ANTIALIASED_QUALITY 4
#endif

#ifndef VARIABLE_PITCH
#define VARIABLE_PITCH 2
#endif

#ifndef RGB
#define RGB(r, g, b) ((DWORD)(((BYTE)(r)) | ((WORD)((BYTE)(g)) << 8) | (((DWORD)(BYTE)(b)) << 16)))
#endif

static inline char *_strdup(const char *src)
{
    // GenOnline @bugfix bobtista 23/07/2026 Match Windows _strdup semantics: return NULL for NULL input.
    // BSD/glibc strdup(NULL) dereferences NULL and crashes.
    if (src == nullptr)
    {
        return nullptr;
    }
    return ::strdup(src);
}

static inline char *lstrcat(char *dst, const char *src)
{
    return ::strcat(dst, src);
}

static inline char *lstrcpy(char *dst, const char *src)
{
    return ::strcpy(dst, src);
}

static inline char *lstrcpyn(char *dst, const char *src, int max_len)
{
    if (max_len <= 0) {
        return dst;
    }

    ::strncpy(dst, src, static_cast<size_t>(max_len) - 1);
    dst[max_len - 1] = '\0';
    return dst;
}

static inline int lstrlen(const char *src)
{
    return static_cast<int>(::strlen(src));
}

static inline int lstrcmpi(const char *lhs, const char *rhs)
{
    return ::strcasecmp(lhs, rhs);
}

static inline char *strupr(char *src)
{
    if (src == nullptr) {
        return nullptr;
    }

    for (char *cursor = src; *cursor != '\0'; ++cursor) {
        *cursor = static_cast<char>(::toupper(static_cast<unsigned char>(*cursor)));
    }

    return src;
}

// GenOnline @fix bobtista 29/04/2026 GetCurrentDirectory and GetFileAttributes are provided by file_compat.h.

static inline HMODULE LoadLibrary(const char *path)
{
    return ::dlopen(path, RTLD_NOW | RTLD_LOCAL);
}

static inline HMODULE LoadLibraryA(const char *path) { return LoadLibrary(path); }
static inline HMODULE LoadLibraryEx(const char *path, HANDLE, DWORD) { return LoadLibrary(path); }
static inline FARPROC GetProcAddress(HMODULE module, const char *name)
{
    return reinterpret_cast<FARPROC>(::dlsym(module, name));
}

static inline int FreeLibrary(HMODULE module)
{
    return (module != nullptr && ::dlclose(module) == 0) ? TRUE : FALSE;
}

static inline BOOL GetClientRect(HWND, LPRECT rect)
{
    if (rect == nullptr) {
        return FALSE;
    }

    rect->left = 0;
    rect->top = 0;
    rect->right = 0;
    rect->bottom = 0;
    return TRUE;
}

static inline LONG GetWindowLong(HWND, int)
{
    return 0;
}

static inline LONG_PTR GetWindowLongPtr(HWND, int)
{
    return 0;
}

static inline LONG_PTR SetWindowLongPtr(HWND, int, LONG_PTR)
{
    return 0;
}

static inline BOOL AdjustWindowRect(LPRECT, DWORD, BOOL)
{
    return TRUE;
}

// GenOnline @fix bobtista 14/08/2026 Machine and user identity, backed by gethostname
// and getlogin_r. The size is reported back the way each Win32 call documents it: excluding the
// terminator for GetComputerName, including it for GetUserName. Callers pass either DWORD* or
// unsigned long*, which are the same type on Win32 but not here, so both are accepted.
#define MAX_COMPUTERNAME_LENGTH 31
#define UNLEN 256

template <typename SizeType>
static inline BOOL GetComputerNameA(char *buffer, SizeType *size)
{
    if (buffer == nullptr || size == nullptr || *size == 0) {
        return FALSE;
    }

    if (gethostname(buffer, (size_t)*size) != 0) {
        return FALSE;
    }

    buffer[*size - 1] = '\0';
    *size = (SizeType)strlen(buffer);
    return TRUE;
}

template <typename SizeType>
static inline BOOL GetComputerName(char *buffer, SizeType *size)
{
    return GetComputerNameA(buffer, size);
}

template <typename SizeType>
static inline BOOL GetUserNameA(char *buffer, SizeType *size)
{
    if (buffer == nullptr || size == nullptr || *size == 0) {
        return FALSE;
    }

    if (getlogin_r(buffer, (size_t)*size) != 0) {
        return FALSE;
    }

    buffer[*size - 1] = '\0';
    *size = (SizeType)strlen(buffer) + 1;
    return TRUE;
}

template <typename SizeType>
static inline BOOL GetUserName(char *buffer, SizeType *size)
{
    return GetUserNameA(buffer, size);
}

static inline BOOL SetWindowPos(HWND, HWND, int, int, int, int, unsigned int)
{
    return TRUE;
}

static inline HMONITOR MonitorFromWindow(HWND, DWORD)
{
    return nullptr;
}

static inline BOOL GetMonitorInfo(HMONITOR, MONITORINFO *info)
{
    if (info == nullptr) {
        return FALSE;
    }

    info->rcMonitor.left = 0;
    info->rcMonitor.top = 0;
    info->rcMonitor.right = 1920;
    info->rcMonitor.bottom = 1080;
    info->rcWork = info->rcMonitor;
    return TRUE;
}

static inline void ZeroMemory(void *ptr, size_t size)
{
    ::memset(ptr, 0, size);
}

static inline HWND GetDesktopWindow()
{
    return nullptr;
}

static inline HDC GetDC(HWND)
{
    return nullptr;
}

static inline int ReleaseDC(HWND, HDC)
{
    return 1;
}

static inline BOOL SetDeviceGammaRamp(HDC, LPCVOID)
{
    return TRUE;
}

static inline BOOL ExtTextOutW(HDC, int, int, unsigned int, const RECT *, const wchar_t *, unsigned int, const int *)
{
    return TRUE;
}

static inline BOOL GetTextExtentPoint32W(HDC, const wchar_t *, int len, SIZE *size)
{
    if (size == nullptr) {
        return FALSE;
    }

    size->cx = len;
    size->cy = 1;
    return TRUE;
}

static inline int MulDiv(int number, int numerator, int denominator)
{
    return (denominator != 0) ? static_cast<int>((static_cast<long long>(number) * numerator) / denominator) : 0;
}

static inline HFONT CreateFont(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, const char *)
{
    return reinterpret_cast<HFONT>(1);
}

static inline HBITMAP CreateDIBSection(HDC, const BITMAPINFO *, unsigned int, void **bits, HANDLE, DWORD)
{
    if (bits != nullptr) {
        *bits = nullptr;
    }
    return reinterpret_cast<HBITMAP>(1);
}

static inline HDC CreateCompatibleDC(HDC)
{
    return reinterpret_cast<HDC>(1);
}

static inline HGDIOBJ SelectObject(HDC, HGDIOBJ object)
{
    return object;
}

static inline DWORD SetBkColor(HDC, DWORD color)
{
    return color;
}

static inline DWORD SetTextColor(HDC, DWORD color)
{
    return color;
}

static inline BOOL GetTextMetrics(HDC, TEXTMETRIC *metric)
{
    if (metric == nullptr) {
        return FALSE;
    }

    ZeroMemory(metric, sizeof(TEXTMETRIC));
    metric->tmHeight = 1;
    metric->tmAscent = 1;
    metric->tmAveCharWidth = 1;
    return TRUE;
}

static inline BOOL DeleteObject(HGDIOBJ)
{
    return TRUE;
}

static inline BOOL DeleteDC(HDC)
{
    return TRUE;
}

static inline int _isnan(double value)
{
    return std::isnan(value) ? 1 : 0;
}

static inline int _finite(double value)
{
    return std::isfinite(value) ? 1 : 0;
}

// GenOnline @fix bobtista 03/12/2026 Win32 names used by the Generals Online client code.
#ifndef _snprintf
#define _snprintf snprintf
#endif

static inline int memcpy_s(void *dest, size_t destSize, const void *src, size_t count)
{
    if (count > destSize)
    {
        return ERANGE;
    }
    ::memcpy(dest, src, count);
    return 0;
}

static inline void SecureZeroMemory(void *ptr, size_t size)
{
    volatile unsigned char *bytes = static_cast<volatile unsigned char *>(ptr);
    while (size--)
    {
        *bytes++ = 0;
    }
}

#ifndef IS_HIGH_SURROGATE
#define IS_HIGH_SURROGATE(wch) (((wch) & 0xFC00) == 0xD800)
#endif
#ifndef IS_LOW_SURROGATE
#define IS_LOW_SURROGATE(wch) (((wch) & 0xFC00) == 0xDC00)
#endif

static inline BOOL IsDBCSLeadByte(unsigned char)
{
    return FALSE;
}

#ifndef LF_FACESIZE
#define LF_FACESIZE 32
#endif

#define GetCurrentDirectoryA GetCurrentDirectory

static inline DWORD GetEnvironmentVariableA(const char *name, char *buffer, DWORD size)
{
    const char *value = getenv(name);
    if (value == nullptr)
    {
        return 0;
    }
    const size_t length = strlen(value);
    if (buffer == nullptr || length + 1 > size)
    {
        return static_cast<DWORD>(length + 1);
    }
    memcpy(buffer, value, length + 1);
    return static_cast<DWORD>(length);
}
#define DeleteFileA DeleteFile

#ifndef MOVEFILE_REPLACE_EXISTING
#define MOVEFILE_REPLACE_EXISTING 0x00000001
#endif
#ifndef MOVEFILE_WRITE_THROUGH
#define MOVEFILE_WRITE_THROUGH 0x00000008
#endif

static inline BOOL MoveFileExA(const char *from, const char *to, DWORD)
{
    return ::rename(from, to) == 0 ? TRUE : FALSE;
}

#define _set_se_translator(translator) ((void)(translator))

// GenOnline @fix bobtista 03/12/2026 libc++ has no utc_clock yet. The client uses it for elapsed times and
// timestamps, so the system clock stands in. It runs without leap seconds, about 27 seconds behind utc_clock.
#include <chrono>
#if !defined(__cpp_lib_chrono) || __cpp_lib_chrono < 201907L
namespace std
{
namespace chrono
{
typedef system_clock utc_clock;
}
}
#endif

static inline unsigned long long GetTickCount64()
{
    return static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

typedef union _ULARGE_INTEGER {
    struct {
        DWORD LowPart;
        DWORD HighPart;
    };
    unsigned long long QuadPart;
} ULARGE_INTEGER;

// FILETIME counts 100 ns intervals since 1601-01-01 UTC.
inline void GetSystemTimeAsFileTime(FILETIME *fileTime)
{
    const unsigned long long ticks = static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count()) * 10ull + 116444736000000000ull;
    fileTime->dwLowDateTime = static_cast<DWORD>(ticks);
    fileTime->dwHighDateTime = static_cast<DWORD>(ticks >> 32);
}

inline int localtime_s(struct tm *result, const time_t *time) { return localtime_r(time, result) != nullptr ? 0 : EINVAL; }
inline int gmtime_s(struct tm *result, const time_t *time) { return gmtime_r(time, result) != nullptr ? 0 : EINVAL; }
inline time_t _mkgmtime(struct tm *time) { return timegm(time); }

inline void *_aligned_malloc(size_t size, size_t alignment)
{
    void *block = nullptr;
    return posix_memalign(&block, alignment < sizeof(void *) ? sizeof(void *) : alignment, size) == 0 ? block : nullptr;
}
inline void _aligned_free(void *block) { free(block); }

inline HWND GetForegroundWindow() { return nullptr; }

#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
// Opens a document or URL with the desktop handler. Only the open verb is supported.
inline HINSTANCE ShellExecuteA(HWND, const char *operation, const char *file, const char *, const char *, int)
{
    if (file == nullptr || (operation != nullptr && strcmp(operation, "open") != 0))
        return reinterpret_cast<HINSTANCE>(static_cast<intptr_t>(2));
#if defined(__APPLE__)
    const char *opener = "open";
#else
    const char *opener = "xdg-open";
#endif
    char *const arguments[] = { const_cast<char *>(opener), const_cast<char *>(file), nullptr };
    pid_t child = 0;
    if (posix_spawnp(&child, opener, nullptr, nullptr, arguments, environ) != 0)
        return reinterpret_cast<HINSTANCE>(static_cast<intptr_t>(2));
    int status = 0;
    waitpid(child, &status, 0);
    return reinterpret_cast<HINSTANCE>(static_cast<intptr_t>(33));
}

typedef unsigned long long ULONGLONG;
typedef long long LONGLONG;
inline DWORD GetCurrentProcessId() { return static_cast<DWORD>(getpid()); }
inline BOOL SetEnvironmentVariableA(const char *name, const char *value) { return (value != nullptr ? setenv(name, value, 1) : unsetenv(name)) == 0; }

// Converts with the time zone of the process. A given time zone is not supported.
inline BOOL SystemTimeToTzSpecificLocalTime(const void *timeZone, const SYSTEMTIME *utcTime, SYSTEMTIME *localTime)
{
    if (timeZone != nullptr || utcTime == nullptr || localTime == nullptr)
        return FALSE;
    struct tm utc = {};
    utc.tm_year = utcTime->wYear - 1900;
    utc.tm_mon = utcTime->wMonth - 1;
    utc.tm_mday = utcTime->wDay;
    utc.tm_hour = utcTime->wHour;
    utc.tm_min = utcTime->wMinute;
    utc.tm_sec = utcTime->wSecond;
    const time_t seconds = timegm(&utc);
    struct tm local = {};
    if (seconds == (time_t)-1 || localtime_r(&seconds, &local) == nullptr)
        return FALSE;
    localTime->wYear = (WORD)(local.tm_year + 1900);
    localTime->wMonth = (WORD)(local.tm_mon + 1);
    localTime->wDayOfWeek = (WORD)local.tm_wday;
    localTime->wDay = (WORD)local.tm_mday;
    localTime->wHour = (WORD)local.tm_hour;
    localTime->wMinute = (WORD)local.tm_min;
    localTime->wSecond = (WORD)local.tm_sec;
    localTime->wMilliseconds = utcTime->wMilliseconds;
    return TRUE;
}

// Only formats without %s, %c and %[ match, those take a buffer size argument under sscanf_s.
#ifndef sscanf_s
#define sscanf_s sscanf
#endif
