#pragma once

#include <windows.h>

struct DATA_BLOB {
    DWORD cbData;
    BYTE* pbData;
};

BOOL CryptProtectData(DATA_BLOB* input, LPCWSTR description, DATA_BLOB* entropy, void* reserved, void* prompt, DWORD flags, DATA_BLOB* output);
BOOL CryptUnprotectData(DATA_BLOB* input, LPWSTR* description, DATA_BLOB* entropy, void* reserved, void* prompt, DWORD flags, DATA_BLOB* output);
