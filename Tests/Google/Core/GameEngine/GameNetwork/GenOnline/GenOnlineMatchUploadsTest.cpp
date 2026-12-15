#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineMatchUploads.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

#include <cstdint>
#include <string>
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

TEST(GenOnlineMatchUploads, WaitsForPendingUploadsUpToTheDrainLimit)
{
	EXPECT_TRUE(KeepDraining(true, false, 1000, 1000));
	EXPECT_TRUE(KeepDraining(true, false, 1000, 1000 + DrainLimitMS - 1));
	EXPECT_FALSE(KeepDraining(true, false, 1000, 1000 + DrainLimitMS));
}

TEST(GenOnlineMatchUploads, StopsDrainingWhenTheUploadsEndOrThePlayerSkips)
{
	EXPECT_FALSE(KeepDraining(false, false, 1000, 1001));
	EXPECT_FALSE(KeepDraining(true, true, 1000, 1001));
}

static PendingUploadRecord MakeRecord(uint64_t matchID, int64_t createdAt)
{
	PendingUploadRecord record;
	record.matchID = matchID;
	record.userID = 42;
	record.environment = "live";
	record.createdAt = createdAt;
	record.resultBody = R"({"won":true,"duration_s":600})";
	record.replayPath = R"(C:\Replays\Last Replay.rep)";
	record.replayStamp = "1024:133000000000000000";
	return record;
}

TEST(GenOnlineMatchUploads, KeepsEveryFieldOfAPendingRecordThroughTheFile)
{
	const PendingUploadRecord record = MakeRecord(18446744073709551000ull, 1795850000);
	PendingUploadRecord read;
	ASSERT_TRUE(PendingRecordFromText(PendingRecordToText(record), read));
	EXPECT_EQ(read.matchID, record.matchID);
	EXPECT_EQ(read.userID, record.userID);
	EXPECT_EQ(read.environment, record.environment);
	EXPECT_EQ(read.createdAt, record.createdAt);
	EXPECT_EQ(read.resultBody, record.resultBody);
	EXPECT_EQ(read.replayPath, record.replayPath);
	EXPECT_EQ(read.replayStamp, record.replayStamp);
}

TEST(GenOnlineMatchUploads, KeepsAPendingRecordPathWithNonASCIIBytes)
{
	PendingUploadRecord record = MakeRecord(7, 1795850000);
	// 0xE9 is a letter in the ANSI code pages and an invalid lone byte in UTF-8.
	record.replayPath = "C:\\Users\\Ren\xE9\\Replays\\Last Replay.rep";
	std::string text;
	ASSERT_NO_THROW(text = PendingRecordToText(record));
	PendingUploadRecord read;
	ASSERT_TRUE(PendingRecordFromText(text, read));
	EXPECT_EQ(read.replayPath, record.replayPath);
}

TEST(GenOnlineMatchUploads, RefusesAPendingRecordThatIsMalformed)
{
	PendingUploadRecord read;
	EXPECT_FALSE(PendingRecordFromText("", read));
	EXPECT_FALSE(PendingRecordFromText("{not json", read));
	EXPECT_FALSE(PendingRecordFromText("[]", read));
	EXPECT_FALSE(PendingRecordFromText(R"({"match_id":0,"user_id":42,"environment":"live","created_at":1,"result":"{}"})", read));
	EXPECT_FALSE(PendingRecordFromText(R"({"match_id":7,"user_id":42,"environment":"live","created_at":1})", read));
	EXPECT_FALSE(PendingRecordFromText(R"({"match_id":"7","user_id":42,"environment":"live","created_at":1,"result":"{}"})", read));

	EXPECT_TRUE(PendingRecordFromText(R"({"match_id":7,"user_id":42,"environment":"live","created_at":1,"result":"{}"})", read));
	EXPECT_TRUE(read.replayPath.empty());
}

TEST(GenOnlineMatchUploads, KeepsPendingStatsBesideTheirRecordUnderItsName)
{
	const std::filesystem::path record = std::filesystem::path("pending_uploads") / "1953161328640.json";
	const std::filesystem::path stats = GenOnlineMatchUploads::PendingStatsPath(record);
	EXPECT_EQ(stats, std::filesystem::path("pending_uploads") / "1953161328640.stats.json.gz");
	// The scan for records takes the .json files only, so it never reads the stats as a record.
	EXPECT_NE(stats.extension(), record.extension());
}

TEST(GenOnlineMatchUploads, ExpiresAPendingRecordAfterADay)
{
	const int64_t createdAt = 1795850000;
	EXPECT_FALSE(IsPendingRecordExpired(MakeRecord(7, createdAt), createdAt));
	EXPECT_FALSE(IsPendingRecordExpired(MakeRecord(7, createdAt), createdAt + PendingRecordLifetimeSeconds - 1));
	EXPECT_TRUE(IsPendingRecordExpired(MakeRecord(7, createdAt), createdAt + PendingRecordLifetimeSeconds));
	EXPECT_TRUE(IsPendingRecordExpired(MakeRecord(7, createdAt), createdAt - 1));
}

TEST(GenOnlineMatchUploads, ResumesTheNewestRecordOfThePlayerAndEnvironment)
{
	const int64_t now = 1795850000;
	std::vector<PendingUploadRecord> records = { MakeRecord(1, now - 600), MakeRecord(2, now - 60), MakeRecord(3, now - 30), MakeRecord(4, now - PendingRecordLifetimeSeconds) };
	records[2].userID = 43;
	EXPECT_EQ(NewestResumableRecord(records, 42, "live", now), 1);

	records[1].environment = "test";
	EXPECT_EQ(NewestResumableRecord(records, 42, "live", now), 0);
	EXPECT_EQ(NewestResumableRecord(records, 42, "dev", now), -1);
	EXPECT_EQ(NewestResumableRecord(std::vector<PendingUploadRecord>(), 42, "live", now), -1);
}

TEST(GenOnlineMatchUploads, TellsTheServiceWhetherTheResultHasAStatsFile)
{
	GenOnlineRealtime::MatchResultBody body;
	EXPECT_FALSE(nlohmann::json(body).at("stats_file").get<bool>());
	body.stats_file = true;
	EXPECT_TRUE(nlohmann::json(body).at("stats_file").get<bool>());
}

TEST(GenOnlineMatchUploads, SendsTheMatchIDOfMatchLoadedAsADecimalString)
{
	GenOnlineRealtime::MatchLoadedRequest request;
	request.match_id = std::to_string(18446744073709551000ull);
	EXPECT_STREQ(GenOnlineRealtime::MatchLoadedRequest::METHOD, "MatchLoaded");
	EXPECT_EQ(nlohmann::json(request).dump(), R"({"match_id":"18446744073709551000"})");
}

TEST(GenOnlineMatchUploads, WaitsForTheShowTransitionOfTheScoreScreenBeforeItsCapture)
{
	EXPECT_EQ(DecideScoreScreenCapture(true, false, false, false), ScoreScreenCapture::Wait);
	EXPECT_EQ(DecideScoreScreenCapture(true, true, false, false), ScoreScreenCapture::Wait);
	EXPECT_EQ(DecideScoreScreenCapture(true, true, true, false), ScoreScreenCapture::Capture);
}

TEST(GenOnlineMatchUploads, CapturesTheScoreScreenAsItClosesWhenItWasDrawn)
{
	EXPECT_EQ(DecideScoreScreenCapture(true, true, false, true), ScoreScreenCapture::Capture);
	EXPECT_EQ(DecideScoreScreenCapture(true, true, true, true), ScoreScreenCapture::Capture);
}

TEST(GenOnlineMatchUploads, MissesTheScoreScreenCaptureWhenItClosesBeforeAnyDraw)
{
	EXPECT_EQ(DecideScoreScreenCapture(true, false, false, true), ScoreScreenCapture::Missed);
}

TEST(GenOnlineMatchUploads, DoesNothingForAScoreScreenWithoutAPendingCapture)
{
	EXPECT_EQ(DecideScoreScreenCapture(false, false, false, false), ScoreScreenCapture::None);
	EXPECT_EQ(DecideScoreScreenCapture(false, true, true, true), ScoreScreenCapture::None);
}

TEST(GenOnlineMatchUploads, ReadsTheLoadScreenTargetOfTheResultAnswer)
{
	const auto result = nlohmann::json::parse(R"({"screenshot_url":"s","replay_url":"r","loadscreen_url":"l","loadscreen_fields":{"key":"k"},"loadscreen_expires_at":"2026-11-28T12:00:00Z"})").get<GenOnlineRealtime::MatchResultResponse>();
	ASSERT_TRUE(result.loadscreen_url.has_value());
	EXPECT_EQ(*result.loadscreen_url, "l");
	ASSERT_TRUE(result.loadscreen_fields.has_value());
	EXPECT_EQ(result.loadscreen_fields->at("key"), "k");
	EXPECT_EQ(result.loadscreen_expires_at, std::optional<std::string>("2026-11-28T12:00:00Z"));
}

TEST(GenOnlineMatchUploads, ReadsAResultAnswerWithoutALoadScreenTarget)
{
	const auto result = nlohmann::json::parse(R"({"screenshot_url":"s","replay_url":"r"})").get<GenOnlineRealtime::MatchResultResponse>();
	EXPECT_FALSE(result.loadscreen_url.has_value());
	EXPECT_FALSE(result.loadscreen_fields.has_value());
	EXPECT_FALSE(result.loadscreen_expires_at.has_value());
}

TEST(GenOnlineMatchUploads, NamesTheServiceReasonOfACaptureThatCannotUpload)
{
	EXPECT_STREQ(CaptureFailureReason(0), "read_failed");
	EXPECT_STREQ(CaptureFailureReason(UploadMaxBytes + 1), "size_limit");
	EXPECT_EQ(CaptureFailureReason(UploadMaxBytes), nullptr);
	EXPECT_EQ(CaptureFailureReason(1), nullptr);
}

TEST(GenOnlineMatchUploads, TriesTheSignedURLFirstUntilTheBucketCouldNotBeReached)
{
	EXPECT_EQ(UploadRouteOrder(3, false), (std::vector<int>{ -1, 0, 1, 2 }));
	EXPECT_EQ(UploadRouteOrder(3, true), (std::vector<int>{ 0, 1, 2, -1 }));
	EXPECT_EQ(UploadRouteOrder(0, true), (std::vector<int>{ -1 }));
}

TEST(GenOnlineMatchUploads, AnUploadThatNeverConnectedTriesTheNextRouteWhateverTimeItTook)
{
	EXPECT_TRUE(ShouldTryNextUploadRoute(0, false, 600000, 600000));
	EXPECT_TRUE(ShouldTryNextUploadRoute(0, false, 10000, 600000));
}

TEST(GenOnlineMatchUploads, AnUploadThatConnectedTriesTheNextRouteOnlyWithinItsTimeout)
{
	EXPECT_TRUE(ShouldTryNextUploadRoute(0, true, 5000, 600000));
	EXPECT_FALSE(ShouldTryNextUploadRoute(0, true, 600000, 600000));
	EXPECT_TRUE(ShouldTryNextUploadRoute(0, true, 600000, 0));
}

TEST(GenOnlineMatchUploads, AnAnswerEndsTheRoutes)
{
	EXPECT_FALSE(ShouldTryNextUploadRoute(204, true, 100, 600000));
	EXPECT_FALSE(ShouldTryNextUploadRoute(403, true, 100, 600000));
	EXPECT_FALSE(ShouldTryNextUploadRoute(503, false, 100, 600000));
}

TEST(GenOnlineMatchUploads, ALaterRouteGetsWhatIsLeftOfTheTimeout)
{
	EXPECT_EQ(UploadRouteTimeoutMS(600000, 10000), 590000);
	EXPECT_EQ(UploadRouteTimeoutMS(600000, 600000), 0);
	EXPECT_EQ(UploadRouteTimeoutMS(600000, 700000), 0);
	EXPECT_EQ(UploadRouteTimeoutMS(-1, 10000), -1);
}

TEST(GenOnlineMatchUploads, TellsTheErrorDocumentOfTheBucketFromTheAnswerOfAProxy)
{
	const std::string signature = "<?xml version='1.0' encoding='UTF-8'?>\n<Error><Code>SignatureDoesNotMatch</Code><Message>The request signature we calculated does not match</Message></Error>";
	const std::string form = "<?xml version='1.0' encoding='UTF-8'?>\n<Error><Code>MalformedPOSTRequest</Code></Error>";
	const std::string crowdsec = "{\"error\":\"Access blocked\"}";
	EXPECT_TRUE(IsBucketErrorBody(signature));
	EXPECT_FALSE(IsBucketErrorBody(crowdsec));
	EXPECT_FALSE(IsBucketErrorBody(""));

	// The refusal of the bucket is about the signed URL and is not tried elsewhere.
	EXPECT_FALSE(IsProxyOwnAnswer(403, signature));
	EXPECT_FALSE(IsProxyOwnAnswer(400, form));
	EXPECT_FALSE(IsProxyOwnAnswer(204, ""));

	// A block or a rate limit of the proxy, or no answer at all, sends the upload on to the next route.
	EXPECT_TRUE(IsProxyOwnAnswer(403, crowdsec));
	EXPECT_TRUE(IsProxyOwnAnswer(403, ""));
	EXPECT_TRUE(IsProxyOwnAnswer(429, ""));
	EXPECT_TRUE(IsProxyOwnAnswer(0, ""));
}
