#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineClientFile.h"

TEST(GenOnlineClientFileOverlay, RemovesOnlyTheKeysTheOverlaySets)
{
	nlohmann::json settings = nlohmann::json::parse(R"({
		"plugins": {"anticheat": ["genonline_anticheat"]},
		"social": {"presence_status": "invisible", "notification_friend_comes_online_menus": true},
		"camera": {"min_height": 300}
	})");
	const nlohmann::json overlay = nlohmann::json::parse(R"({
		"plugins": [{"name": "genonline_eos", "anticheat": true}],
		"social": {"notification_friend_comes_online_menus": false}
	})");

	GenOnlineClientFile::RemoveOverlayKeys(settings, overlay);

	EXPECT_FALSE(settings.contains("plugins"));
	EXPECT_EQ(settings["social"]["presence_status"], "invisible");
	EXPECT_FALSE(settings["social"].contains("notification_friend_comes_online_menus"));
	EXPECT_EQ(settings["camera"]["min_height"], 300);
}

TEST(GenOnlineClientFileOverlay, EmptyOverlayKeepsEverything)
{
	nlohmann::json settings = nlohmann::json::parse(R"({"social": {"presence_status": "idle"}})");
	const nlohmann::json before = settings;
	GenOnlineClientFile::RemoveOverlayKeys(settings, nlohmann::json::object());
	EXPECT_EQ(settings, before);
}

TEST(GenOnlineClientFileOverlay, SaveKeepsTheFileValueOfAnOverlayKey)
{
	const nlohmann::json file = nlohmann::json::parse(R"({"camera": {"min_height": 500, "zoom_factor": 1.0}, "plugins": {"anticheat": []}})");
	const nlohmann::json overlay = nlohmann::json::parse(R"({"camera": {"min_height": 300}, "plugins": [{"name": "genonline_eos"}]})");
	// the save replaced the whole camera section with the settings minus the overlay keys
	nlohmann::json updated = nlohmann::json::parse(R"({"camera": {"zoom_factor": 1.5}, "plugins": {"anticheat": []}})");

	GenOnlineClientFile::RestoreOverlayKeys(updated, file, overlay);

	EXPECT_EQ(updated["camera"]["min_height"], 500);
	EXPECT_EQ(updated["camera"]["zoom_factor"], 1.5);
	EXPECT_EQ(updated["plugins"], file["plugins"]);
}

TEST(GenOnlineClientFileOverlay, SaveDropsAnOverlayKeyTheFileNeverHad)
{
	const nlohmann::json file = nlohmann::json::parse(R"({"camera": {"zoom_factor": 1.0}})");
	const nlohmann::json overlay = nlohmann::json::parse(R"({"camera": {"min_height": 300}, "debug": {"enabled": true}})");
	nlohmann::json updated = nlohmann::json::parse(R"({"camera": {"zoom_factor": 1.0, "min_height": 300}, "debug": {"enabled": true}})");

	GenOnlineClientFile::RestoreOverlayKeys(updated, file, overlay);

	EXPECT_FALSE(updated["camera"].contains("min_height"));
	EXPECT_FALSE(updated["debug"].contains("enabled"));
}
