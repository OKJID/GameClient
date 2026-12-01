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

TEST(GenOnlineStaffActions, AUserIDShowsOnlyToItsPlayerAndToStaffWhoInspectPlayers)
{
	EXPECT_FALSE(ShowsUserIDOnCard(false));
	EXPECT_TRUE(ShowsUserIDOnCard(true));
	EXPECT_TRUE(ShowsUserIDOnPersona(7, 7, false));
	EXPECT_FALSE(ShowsUserIDOnPersona(8, 7, false));
	EXPECT_TRUE(ShowsUserIDOnPersona(8, 7, true));
	EXPECT_FALSE(ShowsUserIDOnPersona(-1, -1, false));
}

TEST(GenOnlineStaffActions, KickSendsNoDuration)
{
	SanctionBody body;
	ASSERT_EQ(BuildSanctionBody(SanctionType::Kick, -1, "  spam  ", std::nullopt, body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"reason\":\"spam\",\"type\":\"kick\"}");

	ASSERT_EQ(BuildSanctionBody(SanctionType::Kick, -1, "   ", std::nullopt, body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"type\":\"kick\"}");
	EXPECT_EQ(RestPlayerSanctionsPath(7), "/api/v1/players/7/sanctions");
}

TEST(GenOnlineStaffActions, MuteSendsTheChosenDuration)
{
	ASSERT_EQ(SanctionDurationCount(SanctionType::Mute), 5);
	SanctionBody body;
	ASSERT_EQ(BuildSanctionBody(SanctionType::Mute, 1, "", std::nullopt, body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"duration_s\":86400,\"type\":\"mute\"}");
	EXPECT_EQ(BuildSanctionBody(SanctionType::Mute, 5, "", std::nullopt, body), SanctionInput::BadDuration);
	EXPECT_EQ(BuildSanctionBody(SanctionType::Mute, -1, "", std::nullopt, body), SanctionInput::BadDuration);
}

TEST(GenOnlineStaffActions, BanNeedsAReasonAndPermanentSendsNoDuration)
{
	ASSERT_EQ(SanctionDurationCount(SanctionType::Ban), 4);
	SanctionBody body;
	EXPECT_EQ(BuildSanctionBody(SanctionType::Ban, 0, " ", std::nullopt, body), SanctionInput::ReasonRequired);
	ASSERT_EQ(BuildSanctionBody(SanctionType::Ban, 3, "cheating", std::nullopt, body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"reason\":\"cheating\",\"type\":\"ban\"}");
	ASSERT_EQ(BuildSanctionBody(SanctionType::Ban, 2, "cheating", std::nullopt, body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"duration_s\":2592000,\"reason\":\"cheating\",\"type\":\"ban\"}");
}

TEST(GenOnlineStaffActions, ReasonKeepsTheServiceLimit)
{
	SanctionBody body;
	EXPECT_EQ(BuildSanctionBody(SanctionType::Kick, -1, std::string(SANCTION_REASON_MAX, 'a'), std::nullopt, body), SanctionInput::Ok);
	EXPECT_EQ(BuildSanctionBody(SanctionType::Kick, -1, std::string(SANCTION_REASON_MAX + 1, 'a'), std::nullopt, body), SanctionInput::ReasonTooLong);
}

TEST(GenOnlineStaffActions, DoneTextNamesThePlayerAndDuration)
{
	EXPECT_EQ(SanctionDoneText(SanctionType::Kick, -1, "Alpha"), "Alpha is kicked.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Mute, 0, "Alpha"), "Alpha is muted for 1 hour.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Ban, 3, "Alpha"), "Alpha is banned permanently.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Ban, 1, "Alpha"), "Alpha is banned for 7 days.");
}

TEST(GenOnlineStaffActions, ContextNamesWhereTheActionWasTaken)
{
	SanctionBody body;
	ASSERT_EQ(BuildSanctionBody(SanctionType::Kick, -1, "", MatchSanctionContext(42), body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"context\":{\"match_id\":\"42\"},\"type\":\"kick\"}");
	EXPECT_FALSE(MatchSanctionContext(0).has_value());

	ASSERT_EQ(BuildSanctionBody(SanctionType::Kick, -1, "", PlaceSanctionContext(9, true, 2, true), body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"context\":{\"lobby_id\":9},\"type\":\"kick\"}");
	ASSERT_EQ(BuildSanctionBody(SanctionType::Kick, -1, "", PlaceSanctionContext(9, false, 2, true), body), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"context\":{\"channel_id\":2},\"type\":\"kick\"}");
	EXPECT_FALSE(PlaceSanctionContext(-1, false, 2, false).has_value());
	EXPECT_FALSE(PlaceSanctionContext(-1, true, -1, true).has_value());
}

TEST(GenOnlineStaffActions, RoomContextSendsTheChannelIdAsANumber)
{
	SanctionBody body;
	ASSERT_EQ(BuildSanctionBody(SanctionType::Mute, 0, "", PlaceSanctionContext(-1, false, 7, true), body), SanctionInput::Ok);
	const nlohmann::json json = body;
	ASSERT_TRUE(json["context"]["channel_id"].is_number_integer());
	EXPECT_EQ(json["context"]["channel_id"].get<int64_t>(), 7);
}
