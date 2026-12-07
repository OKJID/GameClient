#pragma once

#include <windows.h>

#include <Utility/time_compat.h>
#include <Utility/wchar_compat.h>

#include <cerrno>
#include <ctime>

#ifndef _LARGE_INTEGER_DEFINED
#define _LARGE_INTEGER_DEFINED
typedef union _LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; long long QuadPart; } LARGE_INTEGER;
#endif

typedef union _ULARGE_INTEGER { struct { DWORD LowPart; DWORD HighPart; }; unsigned long long QuadPart; } ULARGE_INTEGER;

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

constexpr unsigned long long FILETIME_TICKS_PER_SECOND = 10000000ULL;
constexpr unsigned long long FILETIME_TICKS_AT_UNIX_EPOCH = 116444736000000000ULL;

inline unsigned long long GetTickCount64() {
    return clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1000000ULL;
}

inline BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency) {
    frequency->QuadPart = 1000000000LL;
    return TRUE;
}

inline BOOL QueryPerformanceCounter(LARGE_INTEGER* counter) {
    counter->QuadPart = (long long)clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    return TRUE;
}

inline unsigned long long FileTimeToTicks(const FILETIME& fileTime) {
    return ((unsigned long long)fileTime.dwHighDateTime << 32) | fileTime.dwLowDateTime;
}

inline FILETIME TicksToFileTime(unsigned long long ticks) {
    FILETIME fileTime;
    fileTime.dwLowDateTime = (DWORD)ticks;
    fileTime.dwHighDateTime = (DWORD)(ticks >> 32);
    return fileTime;
}

inline void GetSystemTimeAsFileTime(FILETIME* fileTime) {
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    *fileTime = TicksToFileTime(FILETIME_TICKS_AT_UNIX_EPOCH +
        (unsigned long long)now.tv_sec * FILETIME_TICKS_PER_SECOND + (unsigned long long)now.tv_nsec / 100);
}

inline void TmToSystemTime(const struct tm& source, WORD milliseconds, SYSTEMTIME* target) {
    target->wYear = (WORD)(source.tm_year + 1900);
    target->wMonth = (WORD)(source.tm_mon + 1);
    target->wDayOfWeek = (WORD)source.tm_wday;
    target->wDay = (WORD)source.tm_mday;
    target->wHour = (WORD)source.tm_hour;
    target->wMinute = (WORD)source.tm_min;
    target->wSecond = (WORD)source.tm_sec;
    target->wMilliseconds = milliseconds;
}

inline BOOL FileTimeToSystemTime(const FILETIME* fileTime, SYSTEMTIME* systemTime) {
    const unsigned long long ticks = FileTimeToTicks(*fileTime);
    if (ticks < FILETIME_TICKS_AT_UNIX_EPOCH) return FALSE;

    const unsigned long long unixTicks = ticks - FILETIME_TICKS_AT_UNIX_EPOCH;
    const time_t seconds = (time_t)(unixTicks / FILETIME_TICKS_PER_SECOND);
    struct tm utc;
    if (gmtime_r(&seconds, &utc) == nullptr) return FALSE;

    TmToSystemTime(utc, (WORD)(unixTicks % FILETIME_TICKS_PER_SECOND / 10000), systemTime);
    return TRUE;
}

inline BOOL FileTimeToLocalFileTime(const FILETIME* fileTime, FILETIME* localFileTime) {
    const unsigned long long ticks = FileTimeToTicks(*fileTime);
    if (ticks < FILETIME_TICKS_AT_UNIX_EPOCH) return FALSE;

    const time_t seconds = (time_t)((ticks - FILETIME_TICKS_AT_UNIX_EPOCH) / FILETIME_TICKS_PER_SECOND);
    struct tm local;
    if (localtime_r(&seconds, &local) == nullptr) return FALSE;

    *localFileTime = TicksToFileTime(ticks + (long long)local.tm_gmtoff * (long long)FILETIME_TICKS_PER_SECOND);
    return TRUE;
}

inline BOOL SystemTimeToTzSpecificLocalTime(const void*, const SYSTEMTIME* utcTime, SYSTEMTIME* localTime) {
    struct tm utc = {};
    utc.tm_year = utcTime->wYear - 1900;
    utc.tm_mon = utcTime->wMonth - 1;
    utc.tm_mday = utcTime->wDay;
    utc.tm_hour = utcTime->wHour;
    utc.tm_min = utcTime->wMinute;
    utc.tm_sec = utcTime->wSecond;

    const time_t seconds = timegm(&utc);
    struct tm local;
    if (localtime_r(&seconds, &local) == nullptr) return FALSE;

    TmToSystemTime(local, utcTime->wMilliseconds, localTime);
    return TRUE;
}

inline time_t _mkgmtime(struct tm* utc) { return timegm(utc); }

inline int localtime_s(struct tm* local, const time_t* seconds) {
    return localtime_r(seconds, local) != nullptr ? 0 : errno;
}

inline int gmtime_s(struct tm* utc, const time_t* seconds) {
    return gmtime_r(seconds, utc) != nullptr ? 0 : errno;
}

#define LOCALE_USER_DEFAULT 0x0400
#define DATE_SHORTDATE 0x00000001
#define TIME_NOSECONDS 0x00000002
#define TIME_NOTIMEMARKER 0x00000004
#define TIME_FORCE24HOURFORMAT 0x00000008

inline int FormatSystemTimeW(const SYSTEMTIME* time, const char* format, wchar_t* buffer, int capacity) {
    if (time == nullptr || buffer == nullptr || capacity <= 0) return 0;

    struct tm moment = {};
    moment.tm_year = time->wYear - 1900;
    moment.tm_mon = time->wMonth - 1;
    moment.tm_mday = time->wDay;
    moment.tm_wday = time->wDayOfWeek;
    moment.tm_hour = time->wHour;
    moment.tm_min = time->wMinute;
    moment.tm_sec = time->wSecond;
    moment.tm_isdst = -1;

    char utf8[128];
    if (strftime(utf8, sizeof(utf8), format, &moment) == 0) return 0;

    return MultiByteToWideChar(CP_UTF8, 0, utf8, -1, buffer, capacity);
}

inline int GetDateFormatW(DWORD, DWORD, const SYSTEMTIME* time, LPCWSTR, wchar_t* buffer, int capacity) {
    return FormatSystemTimeW(time, "%x", buffer, capacity);
}

inline int GetTimeFormatW(DWORD, DWORD flags, const SYSTEMTIME* time, LPCWSTR, wchar_t* buffer, int capacity) {
    return FormatSystemTimeW(time, (flags & TIME_NOSECONDS) ? "%H:%M" : "%H:%M:%S", buffer, capacity);
}
