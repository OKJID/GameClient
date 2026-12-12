#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeReportOutcome.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineReportOutcome, EventReadsEveryField)
{
	const ReportOutcomeEvent event = nlohmann::json::parse(
		"{\"report_id\":41,\"category\":\"cheating\",\"reported_at\":\"2026-12-07T10:00:00Z\",\"outcome\":\"action_taken\",\"decided_at\":\"2026-12-08T09:30:00Z\"}")
		.get<ReportOutcomeEvent>();
	EXPECT_EQ(std::string(ReportOutcomeEvent::EVENT), "ReportOutcome");
	EXPECT_EQ(event.report_id, 41);
	EXPECT_EQ(event.category, "cheating");
	EXPECT_EQ(event.reported_at, "2026-12-07T10:00:00Z");
	EXPECT_EQ(event.outcome, "action_taken");
	EXPECT_EQ(event.decided_at, "2026-12-08T09:30:00Z");
}

TEST(GenOnlineReportOutcome, MyReportsReadsDecidedAndOpenReports)
{
	EXPECT_EQ(RestMyReportsPath(), "/api/v1/me/reports");
	const MyReportsResponse response = nlohmann::json::parse(
		"{\"reports\":["
		"{\"id\":43,\"category\":\"name\",\"reported_at\":\"2026-12-08T11:00:00Z\",\"outcome\":\"open\"},"
		"{\"id\":42,\"category\":\"chat\",\"reported_at\":\"2026-12-07T12:00:00Z\",\"outcome\":\"open\",\"decided_at\":null},"
		"{\"id\":41,\"category\":\"cheating\",\"reported_at\":\"2026-12-07T10:00:00Z\",\"outcome\":\"no_action\",\"decided_at\":\"2026-12-08T09:30:00Z\"}]}")
		.get<MyReportsResponse>();
	ASSERT_EQ(response.reports.size(), 3u);
	EXPECT_EQ(response.reports[0].id, 43);
	EXPECT_FALSE(response.reports[0].decided_at.has_value());
	EXPECT_FALSE(response.reports[1].decided_at.has_value());
	EXPECT_EQ(response.reports[2].outcome, "no_action");
	EXPECT_EQ(response.reports[2].decided_at, std::optional<std::string>("2026-12-08T09:30:00Z"));
}

TEST(GenOnlineReportOutcome, OutcomeKinds)
{
	EXPECT_EQ(ReportOutcomeKindOf("open"), ReportOutcomeKind::Open);
	EXPECT_EQ(ReportOutcomeKindOf("action_taken"), ReportOutcomeKind::ActionTaken);
	EXPECT_EQ(ReportOutcomeKindOf("no_action"), ReportOutcomeKind::NoAction);
	EXPECT_EQ(ReportOutcomeKindOf("escalated"), ReportOutcomeKind::Unknown);
}

TEST(GenOnlineReportOutcome, CategoryLabels)
{
	EXPECT_EQ(ReportCategoryLabel("cheating"), "Cheating");
	EXPECT_EQ(ReportCategoryLabel("name"), "Offensive name");
	EXPECT_EQ(ReportCategoryLabel("spam"), "spam");
}

TEST(GenOnlineReportOutcome, DateIsTheLocalDay)
{
	EXPECT_EQ(ReportDateText("2026-12-07T10:00:00Z", nullptr), "2026-12-07");
	EXPECT_EQ(ReportDateText("2026-12-07T23:30:00Z", [](const std::string&) { return std::string("2026-12-08 00:30"); }), "2026-12-08");
}

TEST(GenOnlineReportOutcome, EachReportShowsOnce)
{
	ReportOutcomeQueue queue;
	queue.Add(41, "first");
	queue.Add(41, "first");
	queue.Add(42, "second");
	EXPECT_EQ(queue.Next(false), nullptr);

	const ModerationWarning* first = queue.Next(true);
	ASSERT_NE(first, nullptr);
	EXPECT_EQ(first->sanctionID, 41);
	EXPECT_EQ(queue.Next(true), nullptr);
	queue.Close();

	queue.Add(41, "first");
	const ModerationWarning* second = queue.Next(true);
	ASSERT_NE(second, nullptr);
	EXPECT_EQ(second->sanctionID, 42);
	queue.Close();
	EXPECT_EQ(queue.Next(true), nullptr);
}

TEST(GenOnlineReportOutcome, IgnoresAMissingReportID)
{
	ReportOutcomeQueue queue;
	queue.Add(0, "text");
	EXPECT_EQ(queue.Next(true), nullptr);
}

TEST(GenOnlineReportOutcome, SignOutForgetsTheShownReports)
{
	ReportOutcomeQueue queue;
	queue.Add(41, "first");
	ASSERT_NE(queue.Next(true), nullptr);
	queue.Clear();
	queue.Add(41, "first");
	EXPECT_NE(queue.Next(true), nullptr);
}
