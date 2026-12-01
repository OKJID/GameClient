#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineClientFile.h"

TEST(GenOnlineClientFileGameFolder, ReadsTheFolderOfEachGame)
{
	const nlohmann::json settings = nlohmann::json::parse(R"({
		"data": {"include": [], "game_folders": {"zerohour": "C:/Games/Zero Hour", "generals": "C:/Games/Generals"}}
	})");

	EXPECT_EQ(GenOnlineClientFile::GameFolder(settings, "zerohour"), "C:/Games/Zero Hour");
	EXPECT_EQ(GenOnlineClientFile::GameFolder(settings, "generals"), "C:/Games/Generals");
}

TEST(GenOnlineClientFileGameFolder, MissingOrWrongTypesGiveNoFolder)
{
	EXPECT_EQ(GenOnlineClientFile::GameFolder(nlohmann::json::object(), "zerohour"), "");
	EXPECT_EQ(GenOnlineClientFile::GameFolder(nlohmann::json::parse(R"({"data": []})"), "zerohour"), "");
	EXPECT_EQ(GenOnlineClientFile::GameFolder(nlohmann::json::parse(R"({"data": {"game_folders": "C:/Games"}})"), "zerohour"), "");
	EXPECT_EQ(GenOnlineClientFile::GameFolder(nlohmann::json::parse(R"({"data": {"game_folders": {"zerohour": 5}}})"), "zerohour"), "");
	EXPECT_EQ(GenOnlineClientFile::GameFolder(nlohmann::json::parse(R"({"data": {"game_folders": {"generals": "C:/Games"}}})"), "zerohour"), "");
	EXPECT_EQ(GenOnlineClientFile::GameFolder(nlohmann::json::parse(R"({"data": {"game_folders": {}}})"), nullptr), "");
}

TEST(GenOnlineClientFileGameFolder, AnOverlayReplacesTheFileFolder)
{
	const nlohmann::json file = nlohmann::json::parse(R"({"data": {"game_folders": {"zerohour": "C:/A", "generals": "C:/B"}}})");
	const nlohmann::json overlay = nlohmann::json::parse(R"({"data": {"game_folders": {"zerohour": "D:/C"}}})");
	const nlohmann::json merged = GenOnlineClientFile::MergeOverlay(file, overlay);

	EXPECT_EQ(GenOnlineClientFile::GameFolder(merged, "zerohour"), "D:/C");
	EXPECT_EQ(GenOnlineClientFile::GameFolder(merged, "generals"), "C:/B");
}
