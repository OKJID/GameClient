#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeBadges.h"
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
	ASSERT_EQ(SanctionDurationCount(SanctionType::Ban), 5);
	SanctionBody body;
	EXPECT_EQ(BuildSanctionBody(SanctionType::Ban, 0, " ", std::nullopt, body), SanctionInput::ReasonRequired);
	ASSERT_EQ(BuildSanctionBody(SanctionType::Ban, 4, "cheating", std::nullopt, body), SanctionInput::Ok);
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
	EXPECT_EQ(SanctionDoneText(SanctionType::Ban, 4, "Alpha"), "Alpha is banned permanently.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Mute, SANCTION_CUSTOM_DURATION, "Alpha", 43200), "Alpha is muted for 12 hours.");
	EXPECT_EQ(SanctionDoneText(SanctionType::Ban, SANCTION_CUSTOM_DURATION, "Alpha", 1209600), "Alpha is banned for 2 weeks.");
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

TEST(GenOnlineStaffActions, ATypedDurationReadsCommonUnits)
{
	EXPECT_EQ(ParseSanctionDuration("45m"), 2700);
	EXPECT_EQ(ParseSanctionDuration(" 12h "), 43200);
	EXPECT_EQ(ParseSanctionDuration("3d"), 259200);
	EXPECT_EQ(ParseSanctionDuration("3 Days"), 259200);
	EXPECT_EQ(ParseSanctionDuration("2w"), 1209600);
	EXPECT_EQ(ParseSanctionDuration("6mo"), 15552000);
	EXPECT_EQ(ParseSanctionDuration("1y"), 31536000);
	EXPECT_EQ(ParseSanctionDuration("10y"), SANCTION_DURATION_MAX_S);
}

TEST(GenOnlineStaffActions, ATypedDurationOutsideTheServiceRangeIsRefused)
{
	EXPECT_EQ(ParseSanctionDuration(""), -1);
	EXPECT_EQ(ParseSanctionDuration("3"), -1);
	EXPECT_EQ(ParseSanctionDuration("d"), -1);
	EXPECT_EQ(ParseSanctionDuration("0m"), -1);
	EXPECT_EQ(ParseSanctionDuration("11y"), -1);
	EXPECT_EQ(ParseSanctionDuration("99999999999999999999d"), -1);
	EXPECT_EQ(ParseSanctionDuration("3 fortnights"), -1);
}

TEST(GenOnlineStaffActions, ATypedDurationIsSentAsIs)
{
	SanctionBody body;
	ASSERT_EQ(BuildSanctionBody(SanctionType::Mute, SANCTION_CUSTOM_DURATION, "", std::nullopt, body, 43200), SanctionInput::Ok);
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"duration_s\":43200,\"type\":\"mute\"}");
	EXPECT_EQ(BuildSanctionBody(SanctionType::Mute, SANCTION_CUSTOM_DURATION, "", std::nullopt, body, -1), SanctionInput::BadDuration);
	EXPECT_EQ(BuildSanctionBody(SanctionType::Ban, SANCTION_CUSTOM_DURATION, "cheating", std::nullopt, body, 0), SanctionInput::BadDuration);
}

TEST(GenOnlineStaffActions, NoActionOnATargetOfEqualOrHigherRank)
{
	EXPECT_FALSE(StaffMenuFor(7, 3, true, true, true, false).Any());
	EXPECT_TRUE(StaffMenuFor(7, 3, true, true, true, true).Any());

	BadgeMap badges;
	badges["admin"].rank = 90;
	badges["moderator"].rank = 50;
	badges["supporter"].rank = 0;
	EXPECT_FALSE(MayModerateRank(StaffRankOf(badges, { "moderator" }), StaffRankOf(badges, { "admin" })));
	EXPECT_FALSE(MayModerateRank(StaffRankOf(badges, { "moderator" }), StaffRankOf(badges, { "moderator" })));
	EXPECT_TRUE(MayModerateRank(StaffRankOf(badges, { "admin" }), StaffRankOf(badges, { "moderator", "supporter" })));
	EXPECT_TRUE(MayModerateRank(StaffRankOf(badges, { "moderator" }), StaffRankOf(badges, {})));
}

TEST(GenOnlineStaffActions, AnUnknownRankLeavesTheCheckToTheService)
{
	BadgeMap badges;
	badges["admin"];
	badges["moderator"].rank = 50;
	EXPECT_FALSE(StaffRankOf(badges, { "admin" }).has_value());
	EXPECT_FALSE(StaffRankOf(badges, { "retired" }).has_value());
	EXPECT_TRUE(MayModerateRank(StaffRankOf(badges, { "moderator" }), StaffRankOf(badges, { "admin" })));
	EXPECT_TRUE(MayModerateRank(std::nullopt, 50));
}

TEST(GenOnlineStaffActions, UnmuteLiftsTheActiveMute)
{
	SanctionsResponse response;
	Sanction ban;
	ban.id = 4;
	ban.type = "ban";
	Sanction lifted;
	lifted.id = 5;
	lifted.type = "mute";
	lifted.lifted_at = Nullable<std::string>(std::string("2026-12-01T10:00:00Z"));
	Sanction mute;
	mute.id = 6;
	mute.type = "mute";
	response.sanctions = { ban, lifted, mute };
	ASSERT_TRUE(ActiveMuteOf(response).has_value());
	EXPECT_EQ(ActiveMuteOf(response)->id, 6);
	EXPECT_EQ(RestSanctionPath(6), "/api/v1/sanctions/6");
	EXPECT_EQ(RestPlayerActiveSanctionsPath(9), "/api/v1/players/9/sanctions?active=true");
	response.sanctions = { ban, lifted };
	EXPECT_FALSE(ActiveMuteOf(response).has_value());
}
