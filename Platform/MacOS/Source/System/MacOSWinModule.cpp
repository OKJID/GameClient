#include <windows.h>

#include <dlfcn.h>

#include <algorithm>
#include <string>

namespace
{
using NormalizeFn = int32_t (*)(const void*, const char16_t*, int32_t, char16_t*, int32_t, int*);

void* OpenIcu()
{
    static void* icu = dlopen("/usr/lib/libicucore.A.dylib", RTLD_LAZY);
    return icu;
}

std::u16string ToUtf16(const wchar_t* text, int32_t length)
{
    std::u16string utf16;
    for (int32_t i = 0; i < length; ++i)
    {
        const uint32_t codePoint = (uint32_t)text[i];
        if (codePoint < 0x10000)
        {
            utf16 += (char16_t)codePoint;
            continue;
        }
        utf16 += (char16_t)(0xD7C0 + (codePoint >> 10));
        utf16 += (char16_t)(0xDC00 + (codePoint & 0x3FF));
    }
    return utf16;
}

int32_t NormalizeWide(const void* normalizer, const wchar_t* source, int32_t length, wchar_t* result, int32_t capacity, int* error)
{
    static const NormalizeFn normalize = (NormalizeFn)dlsym(OpenIcu(), "unorm2_normalize");
    const std::u16string utf16 = ToUtf16(source, length);
    std::u16string normalized((size_t)capacity, u'\0');
    const int32_t size = normalize(normalizer, utf16.data(), (int32_t)utf16.size(), normalized.data(), capacity, error);
    std::copy_n(normalized.begin(), std::clamp(size, 0, capacity), result);
    return size;
}
}

HMODULE LoadLibraryExW(LPCWSTR fileName, HANDLE, DWORD)
{
    return wcscmp(fileName, L"icu.dll") == 0 ? OpenIcu() : nullptr;
}

FARPROC GetProcAddress(HMODULE module, LPCSTR name)
{
    if (module == nullptr)
    {
        return nullptr;
    }
    if (strcmp(name, "unorm2_normalize") == 0)
    {
        return (FARPROC)NormalizeWide;
    }
    return (FARPROC)dlsym(module, name);
}
