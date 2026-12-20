#include <gtest/gtest.h>

#include "Common/ArchiveFileSystem.h"
#include "GameNetwork/GenOnline/GenOnlineGameFolder.h"

#include <windows.h>

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace
{
	class GameFolderRule : public testing::Test
	{
	protected:
		void SetUp() override
		{
			m_root = fs::temp_directory_path() / L"genonline_game_folder_rule";
			fs::remove_all(m_root);
			fs::create_directories(m_root);
		}

		void TearDown() override { fs::remove_all(m_root); }

		std::wstring Make(const wchar_t* name, std::initializer_list<const wchar_t*> files)
		{
			const fs::path folder = m_root / name;
			fs::create_directories(folder);
			for (const wchar_t* file : files)
			{
				std::ofstream(folder / file).put('x');
			}
			return folder.wstring();
		}

		std::wstring Complete(const wchar_t* name)
		{
			return Make(name, {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big"});
		}

		fs::path m_root;
	};
}

TEST_F(GameFolderRule, ACompleteFolderIsValid)
{
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(Complete(L"complete"), L""), "");
}

TEST_F(GameFolderRule, EachMissingArchiveRejectsTheFolder)
{
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(Make(L"a", {L"INI.big", L"W3D.big", L"Terrain.big", L"Maps.big"}), L""), "missing Textures.big");
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(Make(L"b", {L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big"}), L""), "missing INI.big");
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(Make(L"c", {}), L""), "missing INI.big");
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection((m_root / L"absent").wstring(), L""), "missing INI.big");
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(L"", L""), "missing INI.big");
}

TEST_F(GameFolderRule, OnlyThePresenceOfTexturesBigIsChecked)
{
	const std::wstring folder = Make(L"empty_textures", {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big"});
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(folder, L""), "");
}

TEST_F(GameFolderRule, AMergedFolderIsRejected)
{
	const std::wstring merged = Make(L"merged", {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big", L"INIZH.big"});
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(merged, L""), "contains Zero Hour archives");
	const std::wstring w3d = Make(L"merged_w3d", {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big", L"W3DZH.big"});
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(w3d, L""), "contains Zero Hour archives");
}

TEST_F(GameFolderRule, TheZeroHourFolderItselfIsRejected)
{
	const std::wstring zeroHour = Make(L"zh", {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big"});
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(zeroHour, zeroHour + L"\\"), "same as the Zero Hour folder");
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(m_root.wstring(), zeroHour), "contains the Zero Hour folder");
}

TEST_F(GameFolderRule, ANonAsciiFolderIsNotRepresentable)
{
	const std::wstring folder = Complete((std::wstring(L"cjk") + static_cast<wchar_t>(0x4E2D) + static_cast<wchar_t>(0x6587)).c_str());
	std::string ansi;
	const std::vector<GenOnlineGameFolder::GeneralsCandidate> order = {{"settings.client.json", folder}};
	const size_t logged = GenOnlineGameFolder::SelectionLog().size();
	if (GetACP() == CP_UTF8 || GetACP() == 936 || GetACP() == 950)
	{
		GTEST_SKIP() << "The system code page represents the folder";
	}
	EXPECT_EQ(GenOnlineGameFolder::PickGeneralsFolder(order, L"", ansi), -1);
	ASSERT_EQ(GenOnlineGameFolder::SelectionLog().size(), logged + 1);
	EXPECT_NE(GenOnlineGameFolder::SelectionLog().back().find("not representable in the system code page"), std::string::npos);
}

TEST_F(GameFolderRule, ZeroHourPrefersItsZhGeneralsFolder)
{
	const std::wstring game = Make(L"zh_install", {});
	Make(L"zh_install/ZH_Generals", {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big"});
	const std::wstring configured = Complete(L"configured");

	const auto order = GenOnlineGameFolder::GeneralsFolderOrder(true, game, configured, Complete(L"registry"), Complete(L"steam"));
	std::string ansi;
	EXPECT_EQ(GenOnlineGameFolder::PickGeneralsFolder(order, game, ansi), 0) << GenOnlineGameFolder::SelectionLog().back();
	EXPECT_STREQ(order[0].source, "ZH_Generals folder");
}

TEST_F(GameFolderRule, ArchiveNamesMatchWithoutCase)
{
	// Steam installs maps.big; on a case sensitive file system the folder must still pass
	const std::wstring folder = Make(L"lower", {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"maps.big"});
	EXPECT_EQ(GenOnlineGameFolder::GeneralsFolderRejection(folder, std::wstring()), "");
}

TEST_F(GameFolderRule, ZeroHourFallsThroughInvalidSources)
{
	const std::wstring game = Make(L"/zh_install", {});
	const std::wstring stale = Make(L"stale", {L"INI.big"});
	const std::wstring merged = Make(L"merged", {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big", L"INIZH.big"});
	const std::wstring registry = Complete(L"registry");

	auto order = GenOnlineGameFolder::GeneralsFolderOrder(true, game, stale, registry, Complete(L"steam"));
	std::string ansi;
	int index = GenOnlineGameFolder::PickGeneralsFolder(order, game, ansi);
	ASSERT_EQ(index, 2);
	EXPECT_STREQ(order[index].source, "registry");

	order = GenOnlineGameFolder::GeneralsFolderOrder(true, game, merged, stale, Complete(L"steam"));
	index = GenOnlineGameFolder::PickGeneralsFolder(order, game, ansi);
	ASSERT_EQ(index, 3);
	EXPECT_STREQ(order[index].source, "Steam");

	order = GenOnlineGameFolder::GeneralsFolderOrder(true, game, merged, stale, stale);
	EXPECT_EQ(GenOnlineGameFolder::PickGeneralsFolder(order, game, ansi), -1);
}

TEST_F(GameFolderRule, GeneralsPrefersItsOwnFolderAndTakesZhGeneralsLast)
{
	const std::wstring exe = Complete(L"generals_exe");
	const std::wstring steam = Complete(L"steam_zh_generals");
	std::string ansi;

	auto order = GenOnlineGameFolder::GeneralsFolderOrder(false, exe, Complete(L"configured"), Complete(L"registry"), steam);
	EXPECT_EQ(GenOnlineGameFolder::PickGeneralsFolder(order, L"", ansi), 0);

	order = GenOnlineGameFolder::GeneralsFolderOrder(false, Make(L"empty", {}), L"", Make(L"empty2", {}), steam);
	const int index = GenOnlineGameFolder::PickGeneralsFolder(order, L"", ansi);
	ASSERT_EQ(index, 3);
	EXPECT_STREQ(order[index].source, "Steam");

	order = GenOnlineGameFolder::GeneralsFolderOrder(false, Make(L"empty", {}), Complete(L"configured"), Complete(L"registry"), steam);
	EXPECT_EQ(GenOnlineGameFolder::PickGeneralsFolder(order, L"", ansi), 1);
}

TEST(GameFolderScan, TheGameFolderScanRecognisesZhGeneralsArchives)
{
	EXPECT_TRUE(ArchiveFileSystem::isGeneralsArchivePath("ZH_Generals/INI.big", FALSE));
	EXPECT_TRUE(ArchiveFileSystem::isGeneralsArchivePath("zh_generals/Maps.big", FALSE));
	EXPECT_FALSE(ArchiveFileSystem::isGeneralsArchivePath("INIZH.big", FALSE));
	EXPECT_FALSE(ArchiveFileSystem::isGeneralsArchivePath("Maps/Custom.big", FALSE));
}

TEST(GameFolderScan, TheMountLogNamesTheTierOfEveryPriority)
{
	EXPECT_STREQ(ArchiveFileSystem::getPriorityTierName(ARCHIVE_PRIORITY_RETAIL, TRUE), "retail Zero Hour");
	EXPECT_STREQ(ArchiveFileSystem::getPriorityTierName(ARCHIVE_PRIORITY_RETAIL, FALSE), "retail Generals");
	EXPECT_STREQ(ArchiveFileSystem::getPriorityTierName(ARCHIVE_PRIORITY_RETAIL_GENERALS, TRUE), "retail Generals");
	EXPECT_STREQ(ArchiveFileSystem::getPriorityTierName(ARCHIVE_PRIORITY_GAME_FOLDER, TRUE), "game folder mod");
	EXPECT_STREQ(ArchiveFileSystem::getPriorityTierName(ARCHIVE_PRIORITY_GAME_FOLDER_GENERALS, TRUE), "Generals folder mod");
	EXPECT_STREQ(ArchiveFileSystem::getPriorityTierName(ARCHIVE_PRIORITY_MOD + 5, TRUE), "mod");
	EXPECT_STREQ(ArchiveFileSystem::getPriorityTierName(ARCHIVE_PRIORITY_EXCLUDED, TRUE), "excluded");
}

TEST(GameFolderScan, TheMountSummaryIsOneLinePerFolder)
{
	EXPECT_EQ(ArchiveFileSystem::formatMountSummary("", 12, 0, 0, "retail Zero Hour"), "Mounted game folder: 12 archives, 12 retail Zero Hour");
	EXPECT_EQ(ArchiveFileSystem::formatMountSummary("D:/Generals/", 0, 0, 0, ""), "Mounted D:/Generals/: 0 archives");
	EXPECT_EQ(ArchiveFileSystem::formatMountSummary("mods/", 0, 2, 1, ""), "Mounted mods/: 2 archives, 2 not retail, 1 excluded");
}
