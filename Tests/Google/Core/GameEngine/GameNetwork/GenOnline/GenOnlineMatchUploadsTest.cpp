#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineMatchUploads.h"

#include <cstdint>
#include <vector>

using namespace GenOnlineMatchUploads;

TEST(GenOnlineMatchUploads, PacksThirtyTwoBitRowsToRGBAndSkipsThePitchPadding)
{
	// Two pixels per row in BGRX order, a pitch of 12 bytes leaves 4 padding bytes per row.
	const std::vector<uint8_t> surface = {
		1, 2, 3, 0, 4, 5, 6, 0, 99, 99, 99, 99,
		7, 8, 9, 0, 10, 11, 12, 0, 99, 99, 99, 99,
	};
	const std::vector<uint8_t> rgb = SurfaceToRGB(surface.data(), surface.size(), 2, 2, 12, SurfacePixelFormat::BGRX8888);
	const std::vector<uint8_t> expected = { 3, 2, 1, 6, 5, 4, 9, 8, 7, 12, 11, 10 };
	EXPECT_EQ(rgb, expected);
}

TEST(GenOnlineMatchUploads, PacksTwentyFourBitRowsToRGB)
{
	const std::vector<uint8_t> surface = { 1, 2, 3, 4, 5, 6 };
	const std::vector<uint8_t> rgb = SurfaceToRGB(surface.data(), surface.size(), 2, 1, 6, SurfacePixelFormat::BGR888);
	const std::vector<uint8_t> expected = { 3, 2, 1, 6, 5, 4 };
	EXPECT_EQ(rgb, expected);
}

TEST(GenOnlineMatchUploads, ExpandsSixteenBitPixelsToFullRange)
{
	// R5G6B5 little endian: white, pure red, pure green, pure blue.
	const std::vector<uint8_t> surface = { 0xFF, 0xFF, 0x00, 0xF8, 0xE0, 0x07, 0x1F, 0x00 };
	const std::vector<uint8_t> rgb = SurfaceToRGB(surface.data(), surface.size(), 4, 1, 8, SurfacePixelFormat::RGB565);
	const std::vector<uint8_t> expected = { 255, 255, 255, 255, 0, 0, 0, 255, 0, 0, 0, 255 };
	EXPECT_EQ(rgb, expected);

	// X1R5G5B5 little endian: pure red, pure green, pure blue, the top bit is ignored.
	const std::vector<uint8_t> surface555 = { 0x00, 0xFC, 0xE0, 0x83, 0x1F, 0x80 };
	const std::vector<uint8_t> rgb555 = SurfaceToRGB(surface555.data(), surface555.size(), 3, 1, 6, SurfacePixelFormat::XRGB1555);
	const std::vector<uint8_t> expected555 = { 255, 0, 0, 0, 255, 0, 0, 0, 255 };
	EXPECT_EQ(rgb555, expected555);
}

TEST(GenOnlineMatchUploads, RefusesASurfaceThatIsTooSmallOrUnsupported)
{
	const std::vector<uint8_t> surface(19, 0);
	EXPECT_TRUE(SurfaceToRGB(surface.data(), surface.size(), 2, 2, 12, SurfacePixelFormat::BGRX8888).empty());
	EXPECT_TRUE(SurfaceToRGB(surface.data(), surface.size(), 4, 2, 12, SurfacePixelFormat::BGRX8888).empty());
	EXPECT_TRUE(SurfaceToRGB(surface.data(), surface.size(), 2, 2, 12, SurfacePixelFormat::Unsupported).empty());
	EXPECT_TRUE(SurfaceToRGB(nullptr, 0, 0, 0, 0, SurfacePixelFormat::BGRX8888).empty());

	// The last row needs only its pixels, not a full pitch.
	const std::vector<uint8_t> tight(12 + 8, 0);
	EXPECT_EQ(SurfaceToRGB(tight.data(), tight.size(), 2, 2, 12, SurfacePixelFormat::BGRX8888).size(), 12u);
}

TEST(GenOnlineMatchUploads, RetriesStorageErrorsAndTimeoutsWithTheSameURL)
{
	EXPECT_EQ(ClassifyUploadStatus(500, false), UploadRetry::Backoff);
	EXPECT_EQ(ClassifyUploadStatus(503, true), UploadRetry::Backoff);
	EXPECT_EQ(ClassifyUploadStatus(408, false), UploadRetry::Backoff);
	EXPECT_EQ(ClassifyUploadStatus(0, false), UploadRetry::Backoff);
	EXPECT_EQ(ClassifyUploadStatus(-1, true), UploadRetry::Backoff);
}

TEST(GenOnlineMatchUploads, AsksForAFreshURLWhenTheStorageRefusesTheSignature)
{
	EXPECT_EQ(ClassifyUploadStatus(403, false), UploadRetry::FreshURL);
	EXPECT_EQ(ClassifyUploadStatus(403, true), UploadRetry::FreshURL);
	EXPECT_EQ(ClassifyUploadStatus(400, true), UploadRetry::FreshURL);
}

TEST(GenOnlineMatchUploads, DoesNotRetrySuccessOrOtherRefusals)
{
	EXPECT_EQ(ClassifyUploadStatus(200, false), UploadRetry::None);
	EXPECT_EQ(ClassifyUploadStatus(204, true), UploadRetry::None);
	EXPECT_EQ(ClassifyUploadStatus(400, false), UploadRetry::None);
	EXPECT_EQ(ClassifyUploadStatus(404, false), UploadRetry::None);
	EXPECT_EQ(ClassifyUploadStatus(413, true), UploadRetry::None);
}

TEST(GenOnlineMatchUploads, DoublesTheBackoffForEachAttempt)
{
	EXPECT_EQ(BackoffDelayMS(1), 2000);
	EXPECT_EQ(BackoffDelayMS(2), 4000);
	EXPECT_EQ(BackoffDelayMS(3), 8000);
	EXPECT_EQ(BackoffDelayMS(0), 2000);
	EXPECT_EQ(BackoffDelayMS(40), 32000);
}

TEST(GenOnlineMatchUploads, RefreshesAURLThatExpiresBeforeTheUploadCanFinish)
{
	EXPECT_TRUE(ShouldRefreshBeforeUpload(10000, 1000));
	EXPECT_TRUE(ShouldRefreshBeforeUpload(60000, 8 * 1024 * 1024));
	EXPECT_FALSE(ShouldRefreshBeforeUpload(120000, 1024 * 1024));
	EXPECT_FALSE(ShouldRefreshBeforeUpload(INT64_MAX, 8 * 1024 * 1024));
}

TEST(GenOnlineMatchUploads, GivesEachFileItsOwnRefreshBudgetPerMatch)
{
	RefreshBudget replay;
	RefreshBudget stats;
	EXPECT_TRUE(replay.TryUse(7, 2));
	EXPECT_TRUE(replay.TryUse(7, 2));
	EXPECT_FALSE(replay.TryUse(7, 2));

	EXPECT_TRUE(stats.TryUse(7, 2));

	// A new match starts with the whole budget again.
	EXPECT_TRUE(replay.TryUse(8, 2));
	EXPECT_TRUE(replay.TryUse(8, 2));
	EXPECT_FALSE(replay.TryUse(8, 2));
}
