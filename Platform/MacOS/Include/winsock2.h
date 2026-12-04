#pragma once

#include <winsock.h>

#include <cerrno>

#include <sys/ioctl.h>
#include <sys/select.h>

#ifndef MAKEWORD
#define MAKEWORD(low, high) ((WORD)(((BYTE)(low)) | ((WORD)((BYTE)(high))) << 8))
#endif

#ifndef WSAEWOULDBLOCK
#define WSAEWOULDBLOCK EWOULDBLOCK
#endif

struct WSADATA {};

inline int WSAStartup(WORD, WSADATA*) { return 0; }
inline int WSACleanup() { return 0; }

#ifndef WSAGetLastError
inline int WSAGetLastError() { return errno; }
#endif

inline int ioctlsocket(SOCKET socket, unsigned long request, u_long* value) {
    int argument = (int)*value;
    return ioctl(socket, request, &argument);
}
