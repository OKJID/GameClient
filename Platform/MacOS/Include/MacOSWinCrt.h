#pragma once

#include <windows.h>

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

#define _TRUNCATE ((size_t)-1)

#define LOWORD(value) (static_cast<WORD>(static_cast<DWORD_PTR>(value) & 0xffff))
#define HIWORD(value) (static_cast<WORD>((static_cast<DWORD_PTR>(value) >> 16) & 0xffff))

inline int _finite(double value) { return __builtin_isfinite(value); }

inline int _wtoi(const wchar_t* text) { return (int)wcstol(text, nullptr, 10); }

inline int memcpy_s(void* destination, size_t destinationSize, const void* source, size_t count) {
    if (count == 0) return 0;
    if (destination == nullptr) return EINVAL;
    if (source == nullptr || count > destinationSize) {
        memset(destination, 0, destinationSize);
        return source == nullptr ? EINVAL : ERANGE;
    }
    memcpy(destination, source, count);
    return 0;
}

inline int _snprintf_s(char* buffer, size_t bufferSize, size_t count, const char* format, ...) {
    const size_t limit = count < bufferSize ? count + 1 : bufferSize;
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(buffer, limit, format, args);
    va_end(args);
    return length >= 0 && (size_t)length < limit ? length : -1;
}

inline void SecureZeroMemory(void* memory, size_t size) {
    volatile unsigned char* bytes = (volatile unsigned char*)memory;
    while (size-- > 0) *bytes++ = 0;
}

inline BOOL DeleteFileA(LPCSTR fileName) { return DeleteFile(fileName); }
inline BOOL CreateDirectoryA(LPCSTR path, void* security) { return CreateDirectory(path, security); }

inline void* _aligned_malloc(size_t size, size_t alignment) {
    void* memory = nullptr;
    return posix_memalign(&memory, alignment, size) == 0 ? memory : nullptr;
}

inline void _aligned_free(void* memory) { free(memory); }

inline DWORD GetCurrentProcessId() { return (DWORD)getpid(); }

inline void LocalFree(void* memory) { free(memory); }

struct _EXCEPTION_POINTERS;
typedef LONG (WINAPI* LPTOP_LEVEL_EXCEPTION_FILTER)(_EXCEPTION_POINTERS*);
inline LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER) { return nullptr; }

inline DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buffer, DWORD size) {
    const char* value = getenv(name);
    if (value == nullptr) return 0;

    const DWORD length = (DWORD)strlen(value);
    if (length >= size) return length + 1;
    memcpy(buffer, value, length + 1);
    return length;
}
