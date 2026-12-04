#pragma once

#include <windows.h>

#define WAIT_OBJECT_0 0x00000000L
#define WAIT_TIMEOUT 258L
#define WAIT_FAILED ((DWORD)0xFFFFFFFF)

#define ERROR_IO_PENDING 997L
#define ERROR_TIMEOUT 1460L

HANDLE CreateEventW(void* security, BOOL isManualReset, BOOL isSignaled, LPCWSTR name);
BOOL SetEvent(HANDLE event);
DWORD WaitForSingleObject(HANDLE event, DWORD milliseconds);
