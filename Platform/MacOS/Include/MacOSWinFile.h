#pragma once

#include <windows.h>

#include <Utility/wchar_compat.h>

#include <cerrno>
#include <string>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#define MB_ERR_INVALID_CHARS 0x00000008
#define WC_NO_BEST_FIT_CHARS 0x00000400
#define WC_ERR_INVALID_CHARS 0x00000080

#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define FILE_SHARE_READ 0x00000001
#define FILE_SHARE_WRITE 0x00000002
#define FILE_SHARE_DELETE 0x00000004
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3

#define STD_OUTPUT_HANDLE ((DWORD)-11)

#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_PATH_NOT_FOUND 3L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_INVALID_DATA 13L
#define ERROR_ALREADY_EXISTS 183L

inline std::string WideToUtf8(LPCWSTR text) {
    const int size = text == nullptr ? 0 : WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return std::string();

    std::string utf8(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, &utf8[0], size, nullptr, nullptr);
    utf8.resize(size - 1);
    return utf8;
}

inline DWORD ErrorFromErrno(int error) {
    switch (error) {
        case 0: return ERROR_SUCCESS;
        case ENOENT: return ERROR_FILE_NOT_FOUND;
        case ENOTDIR: return ERROR_PATH_NOT_FOUND;
        case EEXIST: return ERROR_ALREADY_EXISTS;
        default: return ERROR_ACCESS_DENIED;
    }
}

inline BOOL CreateDirectoryW(LPCWSTR path, void* security) {
    return CreateDirectory(WideToUtf8(path).c_str(), security);
}

inline BOOL DeleteFileW(LPCWSTR path) {
    return DeleteFile(WideToUtf8(path).c_str());
}

inline BOOL MoveFileExW(LPCWSTR existingPath, LPCWSTR newPath, DWORD flags) {
    return MoveFileExA(WideToUtf8(existingPath).c_str(), WideToUtf8(newPath).c_str(), flags);
}

inline DWORD GetFileAttributesW(LPCWSTR path) {
    return GetFileAttributesA(WideToUtf8(path).c_str());
}

inline DWORD GetModuleFileNameW(HMODULE module, wchar_t* path, DWORD capacity) {
    char utf8[MAX_PATH];
    if (GetModuleFileNameA(module, utf8, MAX_PATH) == 0) return 0;

    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, path, (int)capacity);
    return length > 0 ? (DWORD)(length - 1) : 0;
}

inline DWORD GetCurrentDirectoryW(DWORD capacity, wchar_t* path) {
    char utf8[MAX_PATH];
    if (GetCurrentDirectoryA(MAX_PATH, utf8) == 0) return 0;

    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, path, (int)capacity);
    return length > 0 ? (DWORD)(length - 1) : 0;
}

inline DWORD GetFullPathNameW(LPCWSTR path, DWORD capacity, wchar_t* buffer, wchar_t** filePart) {
    if (filePart) *filePart = nullptr;
    if (path == nullptr || path[0] == L'\0') return 0;

    std::wstring full = path;
    if (full[0] != L'\\' && full[0] != L'/') {
        wchar_t cwd[MAX_PATH];
        const DWORD length = GetCurrentDirectoryW(MAX_PATH, cwd);
        if (length == 0) return 0;
        full = std::wstring(cwd, length) + L'\\' + full;
    }
    if (full.size() >= capacity) return (DWORD)full.size() + 1;

    full.copy(buffer, full.size());
    buffer[full.size()] = L'\0';
    return (DWORD)full.size();
}

inline int OpenFlags(DWORD access, DWORD disposition) {
    const bool canRead = (access & GENERIC_READ) != 0;
    const bool canWrite = (access & GENERIC_WRITE) != 0;
    const int mode = !canWrite ? O_RDONLY : canRead ? O_RDWR : O_WRONLY;
    if (disposition == CREATE_NEW) return mode | O_CREAT | O_EXCL | O_CLOEXEC;
    if (disposition == CREATE_ALWAYS) return mode | O_CREAT | O_TRUNC | O_CLOEXEC;
    return mode | O_CLOEXEC;
}

inline HANDLE CreateFileW(LPCWSTR path, DWORD access, DWORD, void*, DWORD disposition, DWORD, HANDLE) {
    std::string native = WideToUtf8(path);
    ConvertToNativePath(&native[0]);

    const int descriptor = open(native.c_str(), OpenFlags(access, disposition), 0644);
    SetLastError(descriptor == -1 ? ErrorFromErrno(errno) : ERROR_SUCCESS);
    return (HANDLE)(intptr_t)descriptor;
}

inline int FileDescriptor(HANDLE file) { return (int)(intptr_t)file; }

inline HANDLE GetStdHandle(DWORD handle) {
    return handle == STD_OUTPUT_HANDLE ? (HANDLE)(intptr_t)STDOUT_FILENO : INVALID_HANDLE_VALUE;
}

inline BOOL GetFileSizeEx(HANDLE file, LARGE_INTEGER* size) {
    struct stat info;
    if (fstat(FileDescriptor(file), &info) != 0) return FALSE;
    size->QuadPart = info.st_size;
    return TRUE;
}

inline BOOL ReadFile(HANDLE file, void* buffer, DWORD size, DWORD* bytesRead, void*) {
    const ssize_t count = read(FileDescriptor(file), buffer, size);
    *bytesRead = count > 0 ? (DWORD)count : 0;
    return count >= 0;
}

inline BOOL WriteFile(HANDLE file, const void* buffer, DWORD size, DWORD* bytesWritten, void*) {
    const ssize_t count = write(FileDescriptor(file), buffer, size);
    *bytesWritten = count > 0 ? (DWORD)count : 0;
    return count >= 0;
}

inline BOOL FlushFileBuffers(HANDLE file) { return fsync(FileDescriptor(file)) == 0; }

inline BOOL CloseHandle(HANDLE file) { return close(FileDescriptor(file)) == 0; }
