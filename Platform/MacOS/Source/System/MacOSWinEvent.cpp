#include <windows.h>

#include <sys/event.h>

namespace
{
constexpr uintptr_t EventIdentifier = 1;

bool SubmitChange(int queue, uint16_t flags, uint32_t filterFlags)
{
    struct kevent change;
    EV_SET(&change, EventIdentifier, EVFILT_USER, flags, filterFlags, 0, nullptr);
    return kevent(queue, &change, 1, nullptr, 0, nullptr) == 0;
}
}

HANDLE CreateEventW(void*, BOOL isManualReset, BOOL isSignaled, LPCWSTR)
{
    const int queue = kqueue();
    if (queue == -1)
    {
        SetLastError(ErrorFromErrno(errno));
        return nullptr;
    }

    const uint16_t resetFlag = isManualReset ? 0 : EV_CLEAR;
    SubmitChange(queue, EV_ADD | resetFlag, isSignaled ? NOTE_TRIGGER : 0);
    return (HANDLE)(intptr_t)queue;
}

BOOL SetEvent(HANDLE event)
{
    return SubmitChange(FileDescriptor(event), 0, NOTE_TRIGGER);
}

DWORD WaitForSingleObject(HANDLE event, DWORD milliseconds)
{
    const timespec timeout = { (time_t)(milliseconds / 1000), (long)(milliseconds % 1000) * 1000000 };
    struct kevent signaled;
    const int count = kevent(FileDescriptor(event), nullptr, 0, &signaled, 1, milliseconds == INFINITE ? nullptr : &timeout);
    if (count < 0)
    {
        return WAIT_FAILED;
    }
    return count > 0 ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}
