#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeModerationWarning.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineModerationWarning, NoticeCarriesTheSanctionID)
{
	const ModerationNoticeEvent notice = nlohmann::json::parse("{\"action\":\"warn\",\"reason\":\"mind your language\",\"sanction_id\":5}").get<ModerationNoticeEvent>();
	EXPECT_EQ(notice.action, "warn");
	EXPECT_EQ(notice.reason, std::optional<std::string>("mind your language"));
	EXPECT_EQ(notice.sanction_id, std::optional<int64_t>(5));

	const ModerationNoticeEvent mute = nlohmann::json::parse("{\"action\":\"mute\"}").get<ModerationNoticeEvent>();
	EXPECT_FALSE(mute.sanction_id.has_value());
}

TEST(GenOnlineModerationWarning, AcknowledgeSendsTheSanctionID)
{
	AcknowledgeWarningRequest request;
	request.sanction_id = 5;
	EXPECT_EQ(nlohmann::json(request).dump(), "{\"sanction_id\":5}");
}

TEST(GenOnlineModerationWarning, ShowsOneDialogAtATimeInArrivalOrder)
{
	ModerationWarningQueue queue;
	queue.Add(5, "first");
	queue.Add(7, "second");

	const ModerationWarning* first = queue.Next(true);
	ASSERT_NE(first, nullptr);
	EXPECT_EQ(first->sanctionID, 5);
	EXPECT_EQ(first->reason, "first");
	EXPECT_EQ(queue.Next(true), nullptr);

	EXPECT_EQ(queue.Close(), 5);
	const ModerationWarning* second = queue.Next(true);
	ASSERT_NE(second, nullptr);
	EXPECT_EQ(second->sanctionID, 7);
	EXPECT_EQ(queue.Close(), 7);
	EXPECT_EQ(queue.Next(true), nullptr);
}

TEST(GenOnlineModerationWarning, WaitsUntilTheMenusCanShowIt)
{
	ModerationWarningQueue queue;
	queue.Add(5, "reason");
	EXPECT_EQ(queue.Next(false), nullptr);
	ASSERT_NE(queue.Next(true), nullptr);
}

TEST(GenOnlineModerationWarning, ResentWarningShowsOnce)
{
	ModerationWarningQueue queue;
	queue.Add(5, "reason");
	queue.Add(5, "reason");
	ASSERT_NE(queue.Next(true), nullptr);
	queue.Add(5, "reason");
	EXPECT_EQ(queue.Close(), 5);
	EXPECT_EQ(queue.Next(true), nullptr);
}

TEST(GenOnlineModerationWarning, IgnoresAMissingSanctionID)
{
	ModerationWarningQueue queue;
	queue.Add(0, "reason");
	EXPECT_EQ(queue.Next(true), nullptr);
}

TEST(GenOnlineModerationWarning, SignOutDropsTheAcknowledgementOfAnOpenDialog)
{
	ModerationWarningQueue queue;
	queue.Add(5, "first");
	queue.Add(7, "second");
	ASSERT_NE(queue.Next(true), nullptr);
	queue.Clear();
	EXPECT_EQ(queue.Close(), 0);
	EXPECT_EQ(queue.Next(true), nullptr);
}
