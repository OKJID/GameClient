#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeMatchReport.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeNoticeText.h"

#include <string>

using namespace GenOnlineRealtime;

TEST(GenOnlineMatchReport, OffersTheServiceCategoriesInOrder)
{
	const char* const ids[MATCH_REPORT_CATEGORY_COUNT] = { "chat", "cheating", "griefing", "name", "harassment", "other" };
	for (int i = 0; i < MATCH_REPORT_CATEGORY_COUNT; ++i)
	{
		EXPECT_STREQ(MatchReportCategoryAt(i).id, ids[i]);
		EXPECT_STRNE(MatchReportCategoryAt(i).label, "");
	}
}

TEST(GenOnlineMatchReport, ShowsOnlyForOtherHumanPlayersOfAnOnlineGame)
{
	EXPECT_TRUE(ShowsMatchReport(true, false, true, false, 7, false));
	// offline, LAN and skirmish games
	EXPECT_FALSE(ShowsMatchReport(false, false, true, false, 7, false));
	EXPECT_FALSE(ShowsMatchReport(true, true, true, false, 7, false));
	// AI players
	EXPECT_FALSE(ShowsMatchReport(true, false, false, false, 7, false));
	EXPECT_FALSE(ShowsMatchReport(true, false, true, true, 7, false));
	// a slot without a service user
	EXPECT_FALSE(ShowsMatchReport(true, false, true, false, 0, false));
	EXPECT_FALSE(ShowsMatchReport(true, false, true, false, -1, false));
	EXPECT_FALSE(ShowsMatchReport(true, false, true, false, 7, true));
}

TEST(GenOnlineMatchReport, BodyNamesThePlayerCategoryAndMatch)
{
	ReportBody body;
	ASSERT_TRUE(BuildMatchReportBody(7, 1, 42, body));
	EXPECT_EQ(nlohmann::json(body).dump(), std::string("{\"category\":\"cheating\",\"match_id\":42,\"reason\":\"") + MatchReportCategoryAt(1).label + "\",\"user_id\":7}");
	EXPECT_EQ(RestReportsPath(), "/api/v1/reports");

	ReportBody noMatch;
	ASSERT_TRUE(BuildMatchReportBody(7, 5, 0, noMatch));
	EXPECT_FALSE(noMatch.match_id.has_value());
	EXPECT_EQ(noMatch.category, std::optional<std::string>("other"));

	ReportBody rejected;
	EXPECT_FALSE(BuildMatchReportBody(0, 0, 42, rejected));
	EXPECT_FALSE(BuildMatchReportBody(7, -1, 42, rejected));
	EXPECT_FALSE(BuildMatchReportBody(7, MATCH_REPORT_CATEGORY_COUNT, 42, rejected));
}

TEST(GenOnlineMatchReport, OneReportPerPlayerAndMatch)
{
	MatchReportLedger ledger;
	EXPECT_FALSE(ledger.Has(42, 7));
	EXPECT_TRUE(ledger.Claim(42, 7));
	EXPECT_TRUE(ledger.Has(42, 7));
	EXPECT_FALSE(ledger.Claim(42, 7));
	EXPECT_TRUE(ledger.Claim(42, 8));
	EXPECT_TRUE(ledger.Claim(43, 7));
	ledger.Release(42, 7);
	EXPECT_FALSE(ledger.Has(42, 7));
	EXPECT_TRUE(ledger.Claim(42, 7));
}

TEST(GenOnlineMatchReport, FailedReportsCanBeSentAgain)
{
	EXPECT_TRUE(KeepsMatchReportClaim(MakeRestOutcome(true, 201, "{\"report_id\":5}")));
	EXPECT_TRUE(KeepsMatchReportClaim(MakeRestOutcome(true, 409, "{\"error\":\"report.duplicate\",\"params\":{}}")));
	EXPECT_FALSE(KeepsMatchReportClaim(MakeRestOutcome(false, 0, std::string())));
	EXPECT_FALSE(KeepsMatchReportClaim(MakeRestOutcome(true, 429, "{\"error\":\"rate_limited\",\"params\":{\"retry_after_ms\":1000}}")));
	EXPECT_FALSE(KeepsMatchReportClaim(MakeRestOutcome(true, 400, "{\"error\":\"invalid\",\"params\":{\"field\":\"match_id\"}}")));
}

TEST(GenOnlineMatchReport, ResultLinesAreReadable)
{
	EXPECT_STREQ(MatchReportSentText(), "Report sent. Staff will review it.");
	EXPECT_EQ(RuleFailureText("report.duplicate", nlohmann::json::object(), TimeTextFormatter()), "You already reported that.");
}

TEST(GenOnlineMatchReport, BlockShowsForOtherHumansAlsoAfterAReport)
{
	EXPECT_TRUE(ShowsMatchBlock(true, false, true, false, 7));
	EXPECT_FALSE(ShowsMatchBlock(false, false, true, false, 7));
	EXPECT_FALSE(ShowsMatchBlock(true, true, true, false, 7));
	EXPECT_FALSE(ShowsMatchBlock(true, false, false, false, 7));
	EXPECT_FALSE(ShowsMatchBlock(true, false, true, true, 7));
	EXPECT_FALSE(ShowsMatchBlock(true, false, true, false, 0));
	EXPECT_STREQ(MatchBlockLabel(false), L"Block");
	EXPECT_STREQ(MatchBlockLabel(true), L"Unblock");
}
