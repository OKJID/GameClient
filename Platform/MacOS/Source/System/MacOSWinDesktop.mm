#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <IOKit/ps/IOPSKeys.h>
#import <IOKit/ps/IOPowerSources.h>

#include "MacOSDisplayManager.h"
#include "MacOSNativeWindow.h"
#include "MacOSWinDesktop.h"

#include <Utility/time_compat.h>

static const CGKeyCode KEY_CODE_ESCAPE = 53;
static const short KEY_STATE_DOWN = (short)0x8000;
static const BYTE AC_LINE_OFFLINE = 0;
static const BYTE AC_LINE_ONLINE = 1;
static const BYTE BATTERY_FLAG_NONE = 128;
static const BYTE SYSTEM_STATUS_BATTERY_SAVER = 1;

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

void MacOS_BringWindowToFront(HWND hwnd)
{
	NSWindow *window = (__bridge NSWindow *)MacOS_ResolveNativeWindow(hwnd);
	if (window.isMiniaturized)
	{
		[window deminiaturize:nil];
	}

	[NSApp activateIgnoringOtherApps:YES];
	[window makeKeyAndOrderFront:nil];
}

bool MacOS_OpenWebPage(const char *url)
{
	NSURL *page = url != nullptr ? [NSURL URLWithString:@(url)] : nil;
	NSString *scheme = page.scheme.lowercaseString;
	if (![scheme isEqualToString:@"https"] && ![scheme isEqualToString:@"http"])
	{
		return false;
	}

	return [NSWorkspace.sharedWorkspace openURL:page];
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

HMONITOR MonitorFromWindow(HWND, DWORD)
{
	return (HMONITOR)(uintptr_t)CGMainDisplayID();
}

int GetMonitorInfoA(HMONITOR monitor, MONITORINFO *info)
{
	if (monitor == nullptr || info == nullptr)
	{
		return FALSE;
	}

	const DisplayMode desktop = MacOSDisplayManager::instance().getCurrentDesktopMode();
	info->rcMonitor = { 0, 0, desktop.w, desktop.h };
	info->rcWork = info->rcMonitor;
	return TRUE;
}

int EnumDisplaySettingsA(LPCSTR, DWORD mode, DEVMODEA *settings)
{
	if (mode != ENUM_CURRENT_SETTINGS || settings == nullptr)
	{
		return FALSE;
	}

	const DisplayMode desktop = MacOSDisplayManager::instance().getCurrentDesktopMode();
	settings->dmPelsWidth = desktop.w;
	settings->dmPelsHeight = desktop.h;
	settings->dmDisplayFrequency = desktop.hz;
	return TRUE;
}

HANDLE AddFontMemResourceEx(const void *fontData, DWORD fontDataSize, void *, DWORD *fontCount)
{
	CFDataRef data = CFDataCreate(nullptr, (const UInt8 *)fontData, fontDataSize);
	CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
	CGFontRef font = CGFontCreateWithDataProvider(provider);
	CGDataProviderRelease(provider);
	CFRelease(data);

	const bool isRegistered = font != nullptr && CTFontManagerRegisterGraphicsFont(font, nullptr);
	*fontCount = isRegistered ? 1 : 0;
	if (isRegistered)
	{
		return (HANDLE)font;
	}

	CGFontRelease(font);
	return nullptr;
}

int RemoveFontMemResourceEx(HANDLE font)
{
	CGFontRef graphicsFont = (CGFontRef)font;
	const bool isUnregistered = CTFontManagerUnregisterGraphicsFont(graphicsFont, nullptr);
	CGFontRelease(graphicsFont);
	return isUnregistered;
}

int GetLastInputInfo(LASTINPUTINFO *info)
{
	if (info == nullptr)
	{
		return FALSE;
	}

	const CFTimeInterval idleSeconds = CGEventSourceSecondsSinceLastEventType(
		kCGEventSourceStateCombinedSessionState, kCGAnyInputEventType);
	info->dwTime = GetTickCount() - (DWORD)(idleSeconds * 1000.0);
	return TRUE;
}

int GetSystemPowerStatus(SYSTEM_POWER_STATUS *status)
{
	if (status == nullptr)
	{
		return FALSE;
	}

	CFTypeRef snapshot = IOPSCopyPowerSourcesInfo();
	if (snapshot == nullptr)
	{
		return FALSE;
	}

	CFArrayRef sources = IOPSCopyPowerSourcesList(snapshot);
	const bool hasBattery = sources != nullptr && CFArrayGetCount(sources) > 0;
	CFStringRef provider = IOPSGetProvidingPowerSourceType(snapshot);
	const bool isOnBattery = provider != nullptr && CFEqual(provider, CFSTR(kIOPMBatteryPowerKey));

	status->ACLineStatus = isOnBattery ? AC_LINE_OFFLINE : AC_LINE_ONLINE;
	status->BatteryFlag = hasBattery ? 0 : BATTERY_FLAG_NONE;
	status->SystemStatusFlag = NSProcessInfo.processInfo.lowPowerModeEnabled ? SYSTEM_STATUS_BATTERY_SAVER : 0;

	if (sources != nullptr)
	{
		CFRelease(sources);
	}
	CFRelease(snapshot);
	return TRUE;
}
