#pragma once

// The memory use of the game for its log, because a 32-bit process dies without a trace when it runs out of address space.

#include <cstdint>
#include <cstdio>
#include <string>

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#endif

constexpr uint64_t GENONLINE_MEMORY_LOG_INTERVAL_MS = 60000;

struct GenOnlineMemoryUse
{
	uint64_t inUseBytes = 0;			///< the memory the process has committed for itself
	uint64_t peakInUseBytes = 0;
	uint64_t addressSpaceBytes = 0;
	uint64_t addressSpaceFreeBytes = 0;
	uint64_t largestFreeBlockBytes = 0;	///< an allocation larger than this fails even with more address space free
};

inline std::string GenOnlineFormatMemoryUse(const GenOnlineMemoryUse& use)
{
	const auto megabytes = [](uint64_t bytes) { return static_cast<unsigned long long>(bytes / (1024 * 1024)); };
	char line[160];
	snprintf(line, sizeof(line), "[Memory] in use %llu MB (peak %llu MB), address space free %llu of %llu MB, largest free block %llu MB",
		megabytes(use.inUseBytes), megabytes(use.peakInUseBytes), megabytes(use.addressSpaceFreeBytes), megabytes(use.addressSpaceBytes), megabytes(use.largestFreeBlockBytes));
	return line;
}

inline bool GenOnlineMemoryLogIsDue(uint64_t nowMs, uint64_t lastMs)
{
	return lastMs == 0 || nowMs - lastMs >= GENONLINE_MEMORY_LOG_INTERVAL_MS;
}

inline GenOnlineMemoryUse GenOnlineReadMemoryUse()
{
	GenOnlineMemoryUse use;
#if defined(_WIN32)
	PROCESS_MEMORY_COUNTERS_EX counters = {};
	counters.cb = sizeof(counters);
	if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters)))
	{
		use.inUseBytes = counters.PrivateUsage;
		use.peakInUseBytes = counters.PeakPagefileUsage;
	}
	MEMORYSTATUSEX status = {};
	status.dwLength = sizeof(status);
	if (GlobalMemoryStatusEx(&status))
	{
		use.addressSpaceBytes = status.ullTotalVirtual;
		use.addressSpaceFreeBytes = status.ullAvailVirtual;
	}
#if !defined(_WIN64)
	// A 64-bit process never runs out of address space, and a walk of all of it takes too long.
	SYSTEM_INFO system = {};
	GetSystemInfo(&system);
	const char* address = static_cast<const char*>(system.lpMinimumApplicationAddress);
	const char* const end = static_cast<const char*>(system.lpMaximumApplicationAddress);
	MEMORY_BASIC_INFORMATION region = {};
	while (address < end && VirtualQuery(address, &region, sizeof(region)) == sizeof(region) && region.RegionSize != 0)
	{
		if (region.State == MEM_FREE && region.RegionSize > use.largestFreeBlockBytes)
			use.largestFreeBlockBytes = region.RegionSize;
		address = static_cast<const char*>(region.BaseAddress) + region.RegionSize;
	}
#endif
#endif
	return use;
}

void GenOnlineMemoryLogTick();	///< called every frame, writes the memory use to the log once per interval
