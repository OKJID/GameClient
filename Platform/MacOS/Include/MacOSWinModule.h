#pragma once

#include <windows.h>

#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800

#define IS_HIGH_SURROGATE(character) ((character) >= 0xD800 && (character) <= 0xDBFF)
#define IS_LOW_SURROGATE(character) ((character) >= 0xDC00 && (character) <= 0xDFFF)

inline HMODULE GetModuleHandleW(LPCWSTR) { return nullptr; }

HMODULE LoadLibraryExW(LPCWSTR fileName, HANDLE file, DWORD flags);
FARPROC GetProcAddress(HMODULE module, LPCSTR name);
