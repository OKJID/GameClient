#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeAnticheatReport.h"

#include <string>
#include <vector>

using namespace GenOnlineRealtime;

TEST(GenOnlineAnticheatReport, ActionRequiredKeepsTheFullUserIdAndCodes)
{
	ReportAnticheatEventRequest request = BuildActionRequiredReport(5000000000LL, 1, 6, "client violation");
	SetAnticheatReportPlace(request, 77, 9000000000000000000LL);
	EXPECT_EQ(std::string(ReportAnticheatEventRequest::METHOD), "ReportAnticheatEvent");
	EXPECT_FALSE(ReportAnticheatEventRequest::EXPECTS_RESULT);
	EXPECT_EQ(nlohmann::json(request).dump(), "{\"action\":1,\"details\":\"client violation\",\"kind\":\"action_required\",\"match_id\":\"9000000000000000000\",\"reason_code\":6,\"target_user_id\":5000000000}");
}

TEST(GenOnlineAnticheatReport, LobbyBeforeTheMatchSendsTheLobbyOnly)
{
	ReportAnticheatEventRequest request = BuildActionRequiredReport(7, 1, 6, nullptr);
	SetAnticheatReportPlace(request, 77, 0);
	EXPECT_EQ(nlohmann::json(request).dump(), "{\"action\":1,\"details\":\"\",\"kind\":\"action_required\",\"lobby_id\":77,\"reason_code\":6,\"target_user_id\":7}");
}

TEST(GenOnlineAnticheatReport, IntegrityViolationNamesNoTargetAndNoPlaceOutsideALobby)
{
	ReportAnticheatEventRequest request = BuildIntegrityViolationReport(9, "forbidden module");
	SetAnticheatReportPlace(request, -1, 0);
	EXPECT_EQ(nlohmann::json(request).dump(), "{\"details\":\"forbidden module\",\"kind\":\"integrity_violation\",\"violation_type\":9}");
}

TEST(GenOnlineAnticheatReport, DetailsStayValidUtf8WithinTheLimit)
{
	EXPECT_EQ(AnticheatDetailsText(nullptr), "");
	EXPECT_EQ(AnticheatDetailsText(std::string(600, 'a').c_str()).size(), ANTICHEAT_DETAILS_MAX_BYTES);
	// A two byte character that would cross the limit is dropped whole.
	EXPECT_EQ(AnticheatDetailsText("ab\xC3\xA9", 3), "ab");
	EXPECT_EQ(AnticheatDetailsText("ab\xC3\xA9", 4), "ab\xC3\xA9");
	EXPECT_EQ(AnticheatDetailsText("a\xFF" "b\xC3"), "a?b?");
	EXPECT_NO_THROW(nlohmann::json(BuildIntegrityViolationReport(1, "\xFF\xFE")).dump());
}

TEST(GenOnlineAnticheatReport, OutboxDropsIdenticalReportsWithinTenSeconds)
{
	AnticheatReportOutbox outbox;
	const ReportAnticheatEventRequest first = BuildActionRequiredReport(7, 1, 6, "x");
	EXPECT_TRUE(outbox.Add(first, 1000));
	EXPECT_FALSE(outbox.Add(first, 1000 + ANTICHEAT_REPORT_DEDUPE_MS - 1));
	EXPECT_TRUE(outbox.Add(BuildActionRequiredReport(8, 1, 6, "x"), 1001));
	EXPECT_TRUE(outbox.Add(first, 1000 + ANTICHEAT_REPORT_DEDUPE_MS));
	EXPECT_EQ(outbox.Size(), 3u);
}

TEST(GenOnlineAnticheatReport, OutboxHoldsReportsUntilTheHubTakesThem)
{
	AnticheatReportOutbox outbox;
	outbox.Add(BuildIntegrityViolationReport(1, "a"), 0);
	outbox.Add(BuildIntegrityViolationReport(2, "b"), 0);

	outbox.Flush([](const ReportAnticheatEventRequest&) { return false; });
	EXPECT_EQ(outbox.Size(), 2u);

	std::vector<int> sent;
	outbox.Flush([&sent](const ReportAnticheatEventRequest& request) { sent.push_back(*request.violation_type); return true; });
	EXPECT_EQ(sent, (std::vector<int>{ 1, 2 }));
	EXPECT_EQ(outbox.Size(), 0u);
}

TEST(GenOnlineAnticheatReport, OutboxIsBounded)
{
	AnticheatReportOutbox outbox;
	for (size_t i = 0; i < ANTICHEAT_REPORT_QUEUE_MAX; ++i)
	{
		EXPECT_TRUE(outbox.Add(BuildActionRequiredReport(static_cast<int64_t>(i) + 1, 1, 5, ""), 0));
	}
	EXPECT_FALSE(outbox.Add(BuildActionRequiredReport(9999, 1, 5, ""), 0));
}
