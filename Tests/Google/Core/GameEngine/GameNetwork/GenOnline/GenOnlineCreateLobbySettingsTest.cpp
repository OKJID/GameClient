#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineCreateLobbySettings.h"

TEST(GenOnlineCreateLobbySettings, SendsEveryChoiceOfTheHost)
{
	GenOnlineLobbyChoices choices;
	choices.startingCash = 20000;
	choices.limitSuperweapons = true;
	choices.vanillaTeams = true;
	choices.trackStats = true;
	choices.allowObservers = true;
	choices.maxCameraHeight = 450;

	const nlohmann::json json = GenOnlineCreateLobbySettings(choices);
	EXPECT_EQ(json.at("starting_cash"), 20000);
	EXPECT_EQ(json.at("limit_superweapons"), true);
	EXPECT_EQ(json.at("vanilla_teams"), true);
	EXPECT_EQ(json.at("track_stats"), true);
	EXPECT_EQ(json.at("allow_observers"), true);
	EXPECT_EQ(json.at("max_camera_height"), 450);
}

TEST(GenOnlineCreateLobbySettings, SendsAnUnlimitedLobbyWhenTheHostLimitsNothing)
{
	const nlohmann::json json = GenOnlineCreateLobbySettings(GenOnlineLobbyChoices());
	EXPECT_EQ(json.at("limit_superweapons"), false);
	EXPECT_EQ(json.at("vanilla_teams"), false);
	EXPECT_EQ(json.at("allow_observers"), false);
}
