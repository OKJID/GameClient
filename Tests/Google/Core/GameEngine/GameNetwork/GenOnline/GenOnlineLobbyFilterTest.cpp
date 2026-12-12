#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineLobbyFilter.h"

static GenOnlineLobbyFilterFacts OpenGame()
{
	GenOnlineLobbyFilterFacts facts;
	facts.currentPlayers = 2;
	facts.maxPlayers = 4;
	facts.game = "zerohour";
	return facts;
}

TEST(GenOnlineLobbyFilter, NoToggleListsEveryGameOfTheLocalGame)
{
	GenOnlineLobbyFilterFacts full = OpenGame();
	full.currentPlayers = 4;
	full.passworded = true;
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(GenOnlineLobbyFilter(), full, "zerohour"));
	EXPECT_EQ(GenOnlineLobbyFilter().ActiveCount(), 0);
}

TEST(GenOnlineLobbyFilter, EachToggleHidesItsGames)
{
	GenOnlineLobbyFilter filter;
	filter.openSlots = true;
	GenOnlineLobbyFilterFacts full = OpenGame();
	full.currentPlayers = 4;
	EXPECT_FALSE(GenOnlineLobbyPassesFilter(filter, full, "zerohour"));
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "zerohour"));

	filter = GenOnlineLobbyFilter();
	filter.hidePassworded = true;
	GenOnlineLobbyFilterFacts locked = OpenGame();
	locked.passworded = true;
	EXPECT_FALSE(GenOnlineLobbyPassesFilter(filter, locked, "zerohour"));

	filter = GenOnlineLobbyFilter();
	filter.anticheatOnly = true;
	GenOnlineLobbyFilterFacts eac = OpenGame();
	eac.easyAnticheat = true;
	EXPECT_FALSE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "zerohour"));
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, eac, "zerohour"));

	filter = GenOnlineLobbyFilter();
	filter.rankedOnly = true;
	GenOnlineLobbyFilterFacts ranked = OpenGame();
	ranked.ranked = true;
	EXPECT_FALSE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "zerohour"));
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, ranked, "zerohour"));

	filter = GenOnlineLobbyFilter();
	filter.sameGame = true;
	EXPECT_FALSE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "generals"));
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "zerohour"));
}

TEST(GenOnlineLobbyFilter, AnUnknownGameNeverHidesAGame)
{
	GenOnlineLobbyFilter filter;
	filter.sameGame = true;
	GenOnlineLobbyFilterFacts unknown = OpenGame();
	unknown.game.clear();
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, unknown, "zerohour"));
}

TEST(GenOnlineLobbyFilter, TheSettingsKeepEveryToggle)
{
	GenOnlineLobbyFilter filter;
	filter.openSlots = true;
	filter.rankedOnly = true;
	EXPECT_EQ(GenOnlineLobbyFilter::FromJson(filter.ToJson()), filter);
	EXPECT_EQ(filter.ActiveCount(), 2);
}

TEST(GenOnlineLobbyFilter, TheDefaultShowsOnlyGamesOfTheLocalGame)
{
	GenOnlineLobbyFilter filter;
	EXPECT_EQ(filter.ActiveCount(), 0);
	EXPECT_FALSE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "generals"));
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "zerohour"));

	filter.sameGame = false;
	EXPECT_EQ(filter.ActiveCount(), 1);
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, OpenGame(), "generals"));
	EXPECT_EQ(GenOnlineLobbyFilter::FromJson(filter.ToJson()), filter);
}

TEST(GenOnlineLobbyFilter, AnUnreadableValueKeepsItsDefault)
{
	const nlohmann::json json = { {"open_slots", "yes"}, {"hide_passworded", true}, {"max_latency", -40} };
	const GenOnlineLobbyFilter filter = GenOnlineLobbyFilter::FromJson(json);
	EXPECT_FALSE(filter.openSlots);
	EXPECT_TRUE(filter.hidePassworded);
	EXPECT_EQ(filter.ActiveCount(), 1);
	EXPECT_EQ(GenOnlineLobbyFilter::FromJson(nlohmann::json::array()), GenOnlineLobbyFilter());
}

TEST(GenOnlineLobbyFilter, TheKindOfGameIsReadFromItsName)
{
	EXPECT_EQ(GenOnlineLobbyDetectMode("3v3 Defcon Pros++++"), GENONLINE_LOBBY_MODE_TEAM);
	EXPECT_EQ(GenOnlineLobbyDetectMode("TW 3 VS 3 Pro Rouls"), GENONLINE_LOBBY_MODE_TEAM);
	EXPECT_EQ(GenOnlineLobbyDetectMode("2x2 casino"), GENONLINE_LOBBY_MODE_TEAM);
	EXPECT_EQ(GenOnlineLobbyDetectMode("2on2 no rush"), GENONLINE_LOBBY_MODE_TEAM);
	EXPECT_EQ(GenOnlineLobbyDetectMode("2v2v2 mayhem"), GENONLINE_LOBBY_MODE_TEAM);
	EXPECT_EQ(GenOnlineLobbyDetectMode("1v1 10k"), GENONLINE_LOBBY_MODE_1V1);
	EXPECT_EQ(GenOnlineLobbyDetectMode("1 vs 1 pros only"), GENONLINE_LOBBY_MODE_1V1);
	EXPECT_EQ(GenOnlineLobbyDetectMode("1v1v1 quick"), GENONLINE_LOBBY_MODE_FFA);
	EXPECT_EQ(GenOnlineLobbyDetectMode("6ffa no rules stream"), GENONLINE_LOBBY_MODE_FFA);
	EXPECT_EQ(GenOnlineLobbyDetectMode("Free For All"), GENONLINE_LOBBY_MODE_FFA);
	EXPECT_EQ(GenOnlineLobbyDetectMode("[A.O.D] wave 20"), GENONLINE_LOBBY_MODE_AOD);
	EXPECT_EQ(GenOnlineLobbyDetectMode("come play", "[AOD] Sneak Attack v4 (5)"), GENONLINE_LOBBY_MODE_AOD);
}

TEST(GenOnlineLobbyFilter, ANameWithoutAKindHasNone)
{
	EXPECT_EQ(GenOnlineLobbyDetectMode("Generals Online Lobby"), GENONLINE_LOBBY_MODE_ALL);
	EXPECT_EQ(GenOnlineLobbyDetectMode("max 10v10 fun"), GENONLINE_LOBBY_MODE_ALL);
	EXPECT_EQ(GenOnlineLobbyDetectMode("patch v1.04 only"), GENONLINE_LOBBY_MODE_ALL);
	EXPECT_EQ(GenOnlineLobbyDetectMode("Fast PLAY", "Twilight Flame (8)"), GENONLINE_LOBBY_MODE_ALL);
	EXPECT_EQ(GenOnlineLobbyDetectMode(""), GENONLINE_LOBBY_MODE_ALL);
}

TEST(GenOnlineLobbyFilter, AChosenKindHidesTheOtherGames)
{
	GenOnlineLobbyFilterFacts team = OpenGame();
	team.name = "3v3 no rules";
	GenOnlineLobbyFilterFacts unknown = OpenGame();
	unknown.name = "fun";

	GenOnlineLobbyFilter filter;
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, unknown, "zerohour"));
	filter.mode = GENONLINE_LOBBY_MODE_TEAM;
	EXPECT_EQ(filter.ActiveCount(), 1);
	EXPECT_TRUE(GenOnlineLobbyPassesFilter(filter, team, "zerohour"));
	EXPECT_FALSE(GenOnlineLobbyPassesFilter(filter, unknown, "zerohour"));
	EXPECT_EQ(GenOnlineLobbyFilter::FromJson(filter.ToJson()), filter);
	EXPECT_EQ(GenOnlineLobbyFilter::FromJson({ {"mode", "nonsense"} }).mode, GENONLINE_LOBBY_MODE_ALL);
}
