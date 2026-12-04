#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>

#include "MacOSNativeWindow.h"
#include "MacOSWinDesktop.h"

static const CGKeyCode KEY_CODE_ESCAPE = 53;
static const short KEY_STATE_DOWN = (short)0x8000;

HWND GetForegroundWindow()
{
	if (![NSApp isActive])
	{
		return nullptr;
	}

	return (__bridge HWND)[NSApp keyWindow];
}

int IsIconic(HWND hwnd)
{
	NSWindow *window = (__bridge NSWindow *)MacOS_ResolveNativeWindow(hwnd);
	return window != nil && window.isMiniaturized;
}

short GetAsyncKeyState(int virtualKey)
{
	if (virtualKey != VK_ESCAPE)
	{
		return 0;
	}

	const bool isDown = CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, KEY_CODE_ESCAPE);
	return isDown ? KEY_STATE_DOWN : 0;
}
