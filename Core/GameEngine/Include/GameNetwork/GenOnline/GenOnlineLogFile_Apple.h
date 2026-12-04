#pragma once

#include "Common/System/NativeFileSystem.h"

#include <sys/sysctl.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstdlib>
#include <string>
#include <vector>

inline uint64_t GetLogFileSize(const std::string& strPath)
{
	return NativeFileSystem::exists(strPath) ? NativeFileSystem::file_size(strPath) : 0;
}

inline std::string ReadSystemText(const char* name)
{
	size_t size = 0;
	if (sysctlbyname(name, nullptr, &size, nullptr, 0) != 0 || size <= 1)
	{
		return "unknown";
	}
	std::string text(size, '\0');
	if (sysctlbyname(name, &text[0], &size, nullptr, 0) != 0)
	{
		return "unknown";
	}
	text.resize(size - 1);
	return text;
}

inline std::string GetPhysicalMemoryForLog()
{
	uint64_t bytes = 0;
	size_t size = sizeof(bytes);
	if (sysctlbyname("hw.memsize", &bytes, &size, nullptr, 0) != 0)
	{
		return "unknown";
	}
	return std::to_string(bytes / (1024ull * 1024ull)) + " MB";
}

inline std::string GetProcessStartUtcTimestamp()
{
	int request[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid() };
	struct kinfo_proc process = {};
	size_t size = sizeof(process);
	if (sysctl(request, 4, &process, &size, nullptr, 0) != 0 || size == 0)
	{
		return GetUtcTimestampNow();
	}
	const struct timeval start = process.kp_proc.p_starttime;
	const unsigned long long ticks = (unsigned long long)start.tv_sec * FILETIME_TICKS_PER_SECOND + (unsigned long long)start.tv_usec * 10;
	return FormatUtcTimestamp(TicksToFileTime(FILETIME_TICKS_AT_UNIX_EPOCH + ticks));
}

inline std::string GetLocaleForLog()
{
	const char* language = getenv("LANG");
	return language != nullptr ? language : "unknown";
}

inline std::vector<std::string> GetSystemInfoLogLines()
{
	std::vector<std::string> lines;
	lines.push_back(std::string("Executable: ") + getprogname());
	lines.push_back("macOS: " + ReadSystemText("kern.osproductversion") + " build " + ReadSystemText("kern.osversion"));
	lines.push_back("CPU: " + ReadSystemText("machdep.cpu.brand_string") + " (" + std::to_string(sysconf(_SC_NPROCESSORS_ONLN)) + " logical processors)");
	lines.push_back("Physical RAM: " + GetPhysicalMemoryForLog());
	lines.push_back("Locale: " + GetLocaleForLog());
	lines.push_back("Process start (UTC): " + GetProcessStartUtcTimestamp());
	lines.push_back("Local UTC offset: " + GetLocalUtcOffsetString());
	return lines;
}
