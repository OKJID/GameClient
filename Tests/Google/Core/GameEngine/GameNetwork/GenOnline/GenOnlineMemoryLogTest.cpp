#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineMemoryLog.h"

TEST(GenOnlineMemoryLog, LineGivesTheUseInMegabytes)
{
	GenOnlineMemoryUse use;
	use.inUseBytes = 1234ull * 1024 * 1024;
	use.peakInUseBytes = 1500ull * 1024 * 1024;
	use.addressSpaceBytes = 4095ull * 1024 * 1024;
	use.addressSpaceFreeBytes = 2100ull * 1024 * 1024;
	use.largestFreeBlockBytes = 512ull * 1024 * 1024;
	EXPECT_EQ("[Memory] in use 1234 MB (peak 1500 MB), address space free 2100 of 4095 MB, largest free block 512 MB", GenOnlineFormatMemoryUse(use));
}

TEST(GenOnlineMemoryLog, LineIsDueAtTheStartAndOncePerInterval)
{
	EXPECT_TRUE(GenOnlineMemoryLogIsDue(5000, 0));
	EXPECT_FALSE(GenOnlineMemoryLogIsDue(5000 + GENONLINE_MEMORY_LOG_INTERVAL_MS - 1, 5000));
	EXPECT_TRUE(GenOnlineMemoryLogIsDue(5000 + GENONLINE_MEMORY_LOG_INTERVAL_MS, 5000));
}

#if defined(_WIN32)
TEST(GenOnlineMemoryLog, ReadingAnAllocationRaisesTheUse)
{
	const GenOnlineMemoryUse before = GenOnlineReadMemoryUse();
	EXPECT_GT(before.inUseBytes, 0u);
	EXPECT_GE(before.peakInUseBytes, before.inUseBytes);
	EXPECT_LE(before.addressSpaceFreeBytes, before.addressSpaceBytes);
#if !defined(_WIN64)
	EXPECT_GT(before.largestFreeBlockBytes, 0u);
	EXPECT_LE(before.largestFreeBlockBytes, before.addressSpaceFreeBytes);
#endif

	const SIZE_T size = 64 * 1024 * 1024;
	void* block = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	ASSERT_NE(nullptr, block);
	const GenOnlineMemoryUse after = GenOnlineReadMemoryUse();
	VirtualFree(block, 0, MEM_RELEASE);
	EXPECT_GE(after.inUseBytes, before.inUseBytes + size / 2);
	EXPECT_LE(after.addressSpaceFreeBytes + size / 2, before.addressSpaceFreeBytes);
}
#endif
