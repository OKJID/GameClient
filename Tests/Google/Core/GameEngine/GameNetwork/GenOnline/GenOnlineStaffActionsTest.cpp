#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeStaffActions.h"

#include <string>

using namespace GenOnlineRealtime;

TEST(GenOnlineStaffActions, EachActionShowsForItsPermission)
{
	StaffMenu all = StaffMenuFor(7, 3, true, true, true);
	EXPECT_TRUE(all.kick && all.mute && all.ban);

	StaffMenu muteOnly = StaffMenuFor(7, 3, false, true, false);
	EXPECT_FALSE(muteOnly.kick);
	EXPECT_TRUE(muteOnly.mute);
	EXPECT_FALSE(muteOnly.ban);
	EXPECT_TRUE(muteOnly.Any());

	EXPECT_FALSE(StaffMenuFor(7, 3, false, false, false).Any());
}

TEST(GenOnlineStaffActions, NeverOnTheLocalPlayerOrWithoutAUser)
{
	EXPECT_FALSE(StaffMenuFor(3, 3, true, true, true).Any());
	EXPECT_FALSE(StaffMenuFor(0, 3, true, true, true).Any());
	EXPECT_FALSE(StaffMenuFor(-1, 3, true, true, true).Any());
}

TEST(GenOnlineStaffActions, KickSendsNoDuration)
{
	SanctionBody body;
	ASSERT_EQ(BuildSanctionBody(SanctionType::Kick, -1, "  spam  ", body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"reason\":\"spam\",\"type\":\"kick\"}");

	ASSERT_EQ(BuildSanctionBody(SanctionType::Kick, -1, "   ", body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"type\":\"kick\"}");
	EXPECT_EQ(RestPlayerSanctionsPath(7), "/api/v1/players/7/sanctions");
}

TEST(GenOnlineStaffActions, MuteSendsTheChosenDuration)
{
	ASSERT_EQ(SanctionDurationCount(SanctionType::Mute), 5);
	SanctionBody body;
	ASSERT_EQ(BuildSanctionBody(SanctionType::Mute, 1, "", body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"duration_s\":86400,\"type\":\"mute\"}");
	EXPECT_EQ(BuildSanctionBody(SanctionType::Mute, 5, "", body), SanctionInput::BadDuration);
	EXPECT_EQ(BuildSanctionBody(SanctionType::Mute, -1, "", body), SanctionInput::BadDuration);
}

TEST(GenOnlineStaffActions, BanNeedsAReasonAndPermanentSendsNoDuration)
{
	ASSERT_EQ(SanctionDurationCount(SanctionType::Ban), 4);
	SanctionBody body;
	EXPECT_EQ(BuildSanctionBody(SanctionType::Ban, 0, " ", body), SanctionInput::ReasonRequired);
	ASSERT_EQ(BuildSanctionBody(SanctionType::Ban, 3, "cheating", body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"reason\":\"cheating\",\"type\":\"ban\"}");
	ASSERT_EQ(BuildSanctionBody(SanctionType::Ban, 2, "cheating", body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"duration_s\":2592000,\"reason\":\"cheating\",\"type\":\"ban\"}");
}

TEST(GenOnlineStaffActions, ReasonKeepsTheServiceLimit)
{
	SanctionBody body;
	EXPECT_EQ(BuildSanctionBody(SanctionType::Kick, -1, std::string(SANCTION_REASON_MAX, 'a'), body), SanctionInput::Ok);
	EXPECT_EQ(BuildSanctionBody(SanctionType::Kick, -1, std::string(SANCTION_REASON_MAX + 1, 'a'), body), SanctionInput::ReasonTooLong);
}

TEST(GenOnlineStaffActions, DoneTextNamesThePlayerAndDuration)
{
	EXPECT_EQ(SanctionDoneText(SanctionType::Kick, -1, "Alpha"), "Alpha is kicked.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Mute, 0, "Alpha"), "Alpha is muted for 1 hour.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Ban, 3, "Alpha"), "Alpha is banned permanently.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Ban, 1, "Alpha"), "Alpha is banned for 7 days.");
}
