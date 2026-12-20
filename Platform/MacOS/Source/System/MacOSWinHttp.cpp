#include <winhttp.h>

#define Byte MacByte
#include <CFNetwork/CFNetwork.h>
#include <CoreFoundation/CoreFoundation.h>
#undef Byte

#include <string>
#include <vector>

namespace
{
constexpr CFTimeInterval PacTimeoutSeconds = 5.0;
constexpr INTERNET_SCHEME HttpScheme = 1;
constexpr INTERNET_SCHEME SocksScheme = 4;
constexpr LPCWSTR AutoDetectURL = L"http://wpad/wpad.dat";

struct ProxyRoute
{
    bool isProxy = false;
    INTERNET_SCHEME scheme = 0;
    std::wstring host;
    INTERNET_PORT port = 0;
};

struct WinHttpObject
{
    WINHTTP_STATUS_CALLBACK callback = nullptr;
    DWORD_PTR context = 0;
    std::vector<ProxyRoute> routes;
    std::vector<WINHTTP_PROXY_RESULT_ENTRY> entries;
};

struct PacResolution
{
    CFArrayRef proxies = nullptr;
    bool isFinished = false;
};

std::wstring ToText(CFTypeRef value)
{
    if (value == nullptr || CFGetTypeID(value) != CFStringGetTypeID())
    {
        return std::wstring();
    }

    CFStringRef source = (CFStringRef)value;
    const CFRange range = CFRangeMake(0, CFStringGetLength(source));
    std::wstring text((size_t)range.length, L'\0');
    CFIndex usedBytes = 0;
    CFStringGetBytes(source, range, kCFStringEncodingUTF32LE, 0, false, (UInt8*)text.data(), (CFIndex)(text.size() * sizeof(wchar_t)), &usedBytes);
    text.resize((size_t)usedBytes / sizeof(wchar_t));
    return text;
}

int ToNumber(CFTypeRef value)
{
    int number = 0;
    if (value != nullptr && CFGetTypeID(value) == CFNumberGetTypeID())
    {
        CFNumberGetValue((CFNumberRef)value, kCFNumberIntType, &number);
    }
    return number;
}

CFURLRef CreateURL(LPCWSTR text)
{
    const CFIndex size = (CFIndex)(wcslen(text) * sizeof(wchar_t));
    CFStringRef string = CFStringCreateWithBytes(nullptr, (const UInt8*)text, size, kCFStringEncodingUTF32LE, false);
    if (string == nullptr)
    {
        return nullptr;
    }

    CFURLRef url = CFURLCreateWithString(nullptr, string, nullptr);
    CFRelease(string);
    return url;
}

bool IsEnabled(CFDictionaryRef settings, CFStringRef key)
{
    return ToNumber(CFDictionaryGetValue(settings, key)) != 0;
}

std::wstring ReadServer(CFDictionaryRef settings, CFStringRef enableKey, CFStringRef hostKey, CFStringRef portKey)
{
    const std::wstring host = ToText(CFDictionaryGetValue(settings, hostKey));
    if (!IsEnabled(settings, enableKey) || host.empty())
    {
        return std::wstring();
    }

    const int port = ToNumber(CFDictionaryGetValue(settings, portKey));
    return port > 0 ? host + L":" + std::to_wstring(port) : host;
}

std::wstring DescribeServer(LPCWSTR protocol, const std::wstring& server, const std::wstring& socksServer)
{
    if (!server.empty())
    {
        return std::wstring(protocol) + L"=" + server + L";";
    }
    return socksServer.empty() ? std::wstring() : std::wstring(protocol) + L"=socks5h://" + socksServer + L";";
}

std::wstring ReadProxyList(CFDictionaryRef settings)
{
    const std::wstring http = ReadServer(settings, kCFNetworkProxiesHTTPEnable, kCFNetworkProxiesHTTPProxy, kCFNetworkProxiesHTTPPort);
    const std::wstring https = ReadServer(settings, kCFNetworkProxiesHTTPSEnable, kCFNetworkProxiesHTTPSProxy, kCFNetworkProxiesHTTPSPort);
    const std::wstring socks = ReadServer(settings, kCFNetworkProxiesSOCKSEnable, kCFNetworkProxiesSOCKSProxy, kCFNetworkProxiesSOCKSPort);
    return DescribeServer(L"http", http, socks) + DescribeServer(L"https", https, socks);
}

std::wstring ReadBypassList(CFDictionaryRef settings)
{
    std::wstring bypass = IsEnabled(settings, kCFNetworkProxiesExcludeSimpleHostnames) ? L"<local>;" : L"";
    CFArrayRef exceptions = (CFArrayRef)CFDictionaryGetValue(settings, kCFNetworkProxiesExceptionsList);
    const CFIndex count = exceptions != nullptr ? CFArrayGetCount(exceptions) : 0;
    for (CFIndex i = 0; i < count; ++i)
    {
        bypass += ToText(CFArrayGetValueAtIndex(exceptions, i)) + L";";
    }
    return bypass;
}

LPWSTR CopyText(const std::wstring& text)
{
    return text.empty() ? nullptr : wcsdup(text.c_str());
}

void FinishPac(void* context, CFArrayRef proxies, CFErrorRef)
{
    PacResolution* resolution = (PacResolution*)context;
    resolution->proxies = proxies != nullptr ? (CFArrayRef)CFRetain(proxies) : nullptr;
    resolution->isFinished = true;
    CFRunLoopStop(CFRunLoopGetCurrent());
}

PacResolution RunPac(CFURLRef pacURL, CFURLRef destination)
{
    PacResolution resolution;
    CFStreamClientContext context = { 0, &resolution, nullptr, nullptr, nullptr };
    CFRunLoopSourceRef source = CFNetworkExecuteProxyAutoConfigurationURL(pacURL, destination, FinishPac, &context);
    CFStringRef mode = CFSTR("com.generals-online.pac");
    CFRunLoopAddSource(CFRunLoopGetCurrent(), source, mode);
    CFRunLoopRunInMode(mode, PacTimeoutSeconds, false);
    CFRunLoopSourceInvalidate(source);
    CFRelease(source);
    return resolution;
}

ProxyRoute DescribeRoute(CFDictionaryRef proxy)
{
    ProxyRoute route;
    CFStringRef type = (CFStringRef)CFDictionaryGetValue(proxy, kCFProxyTypeKey);
    if (CFEqual(type, kCFProxyTypeNone))
    {
        return route;
    }

    route.isProxy = true;
    route.scheme = CFEqual(type, kCFProxyTypeSOCKS) ? SocksScheme : HttpScheme;
    route.host = ToText(CFDictionaryGetValue(proxy, kCFProxyHostNameKey));
    route.port = (INTERNET_PORT)ToNumber(CFDictionaryGetValue(proxy, kCFProxyPortNumberKey));
    return route;
}

DWORD ResolvePac(LPCWSTR pacAddress, LPCWSTR destinationAddress, std::vector<ProxyRoute>& routes)
{
    CFURLRef pacURL = CreateURL(pacAddress);
    CFURLRef destination = CreateURL(destinationAddress);
    const bool isValid = pacURL != nullptr && destination != nullptr;
    const PacResolution resolution = isValid ? RunPac(pacURL, destination) : PacResolution{ nullptr, true };
    if (pacURL != nullptr)
    {
        CFRelease(pacURL);
    }
    if (destination != nullptr)
    {
        CFRelease(destination);
    }
    if (resolution.proxies == nullptr)
    {
        return resolution.isFinished ? ERROR_WINHTTP_UNABLE_TO_DOWNLOAD_SCRIPT : ERROR_WINHTTP_TIMEOUT;
    }

    for (CFIndex i = 0; i < CFArrayGetCount(resolution.proxies); ++i)
    {
        routes.push_back(DescribeRoute((CFDictionaryRef)CFArrayGetValueAtIndex(resolution.proxies, i)));
    }
    CFRelease(resolution.proxies);
    return ERROR_SUCCESS;
}
}

HINTERNET WinHttpOpen(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD)
{
    return new WinHttpObject;
}

BOOL WinHttpCloseHandle(HINTERNET handle)
{
    WinHttpObject* object = (WinHttpObject*)handle;
    if (object->callback != nullptr)
    {
        object->callback(handle, object->context, WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING, &handle, sizeof(handle));
    }
    delete object;
    return TRUE;
}

BOOL WinHttpSetTimeouts(HINTERNET, int, int, int, int)
{
    return TRUE;
}

BOOL WinHttpSetOption(HINTERNET handle, DWORD option, LPVOID value, DWORD valueSize)
{
    if (option != WINHTTP_OPTION_CONTEXT_VALUE || valueSize != sizeof(DWORD_PTR))
    {
        return FALSE;
    }
    ((WinHttpObject*)handle)->context = *(DWORD_PTR*)value;
    return TRUE;
}

WINHTTP_STATUS_CALLBACK WinHttpSetStatusCallback(HINTERNET handle, WINHTTP_STATUS_CALLBACK callback, DWORD, DWORD_PTR)
{
    WinHttpObject* object = (WinHttpObject*)handle;
    WINHTTP_STATUS_CALLBACK previous = object->callback;
    object->callback = callback;
    return previous;
}

BOOL WinHttpGetIEProxyConfigForCurrentUser(WINHTTP_CURRENT_USER_IE_PROXY_CONFIG* config)
{
    CFDictionaryRef settings = CFNetworkCopySystemProxySettings();
    if (settings == nullptr)
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }

    const bool hasPac = IsEnabled(settings, kCFNetworkProxiesProxyAutoConfigEnable);
    config->fAutoDetect = IsEnabled(settings, kCFNetworkProxiesProxyAutoDiscoveryEnable);
    config->lpszAutoConfigUrl = hasPac ? CopyText(ToText(CFDictionaryGetValue(settings, kCFNetworkProxiesProxyAutoConfigURLString))) : nullptr;
    config->lpszProxy = CopyText(ReadProxyList(settings));
    config->lpszProxyBypass = CopyText(ReadBypassList(settings));
    CFRelease(settings);
    return TRUE;
}

DWORD WinHttpCreateProxyResolver(HINTERNET session, HINTERNET* resolver)
{
    WinHttpObject* object = new WinHttpObject;
    object->callback = ((WinHttpObject*)session)->callback;
    *resolver = object;
    return ERROR_SUCCESS;
}

DWORD WinHttpGetProxyForUrlEx(HINTERNET resolver, LPCWSTR url, WINHTTP_AUTOPROXY_OPTIONS* options, DWORD_PTR)
{
    std::vector<ProxyRoute>& routes = ((WinHttpObject*)resolver)->routes;
    const bool isAutoDetected = (options->dwFlags & WINHTTP_AUTOPROXY_AUTO_DETECT) != 0 && ResolvePac(AutoDetectURL, url, routes) == ERROR_SUCCESS;
    if (isAutoDetected)
    {
        return ERROR_SUCCESS;
    }
    if ((options->dwFlags & WINHTTP_AUTOPROXY_CONFIG_URL) == 0)
    {
        return ERROR_WINHTTP_AUTODETECTION_FAILED;
    }
    return ResolvePac(options->lpszAutoConfigUrl, url, routes);
}

DWORD WinHttpGetProxyResult(HINTERNET resolver, WINHTTP_PROXY_RESULT* result)
{
    WinHttpObject* object = (WinHttpObject*)resolver;
    for (ProxyRoute& route : object->routes)
    {
        object->entries.push_back({ route.isProxy, FALSE, route.scheme, route.host.data(), route.port });
    }
    result->cEntries = (DWORD)object->entries.size();
    result->pEntries = object->entries.data();
    return ERROR_SUCCESS;
}

void WinHttpFreeProxyResult(WINHTTP_PROXY_RESULT* result)
{
    *result = {};
}
