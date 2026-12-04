#pragma once

#include <windows.h>

#define MONITOR_DEFAULTTOPRIMARY 0x00000001
#define MONITOR_DEFAULTTONEAREST 0x00000002
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#define CCHDEVICENAME 32

typedef struct tagMONITORINFO {
    DWORD cbSize;
    RECT rcMonitor;
    RECT rcWork;
    DWORD dwFlags;
} MONITORINFO;

typedef struct tagMONITORINFOEXA : public MONITORINFO {
    char szDevice[CCHDEVICENAME];
} MONITORINFOEXA;

typedef struct _devicemodeA {
    WORD dmSize;
    DWORD dmPelsWidth;
    DWORD dmPelsHeight;
    DWORD dmDisplayFrequency;
} DEVMODEA;

typedef struct tagLASTINPUTINFO {
    UINT cbSize;
    DWORD dwTime;
} LASTINPUTINFO;

typedef struct _SYSTEM_POWER_STATUS {
    BYTE ACLineStatus;
    BYTE BatteryFlag;
    BYTE BatteryLifePercent;
    BYTE SystemStatusFlag;
} SYSTEM_POWER_STATUS;

// Objective-C++ sees BOOL as bool, so the results are declared as the int that Win32 defines.
HWND GetForegroundWindow();
int IsIconic(HWND hwnd);
void MacOS_BringWindowToFront(HWND hwnd);
short GetAsyncKeyState(int virtualKey);

HMONITOR MonitorFromWindow(HWND hwnd, DWORD flags);
int GetMonitorInfoA(HMONITOR monitor, MONITORINFO* info);
#define GetMonitorInfo GetMonitorInfoA
int EnumDisplaySettingsA(LPCSTR deviceName, DWORD mode, DEVMODEA* settings);

HANDLE AddFontMemResourceEx(const void* fontData, DWORD fontDataSize, void* reserved, DWORD* fontCount);
int RemoveFontMemResourceEx(HANDLE font);

int GetLastInputInfo(LASTINPUTINFO* info);
int GetSystemPowerStatus(SYSTEM_POWER_STATUS* status);
