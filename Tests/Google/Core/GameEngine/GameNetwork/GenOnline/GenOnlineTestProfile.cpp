#include <gtest/gtest.h>

#include <windows.h>

#include <filesystem>
#include <string>

#include "GameNetwork/GenOnline/GenOnlineClientFile.h"

namespace
{
	// Runs before main, so no test reads or writes the GenOnline folder of the player.
	struct TestProfileFolder
	{
		std::filesystem::path folder;

		TestProfileFolder()
		{
			std::error_code ec;
			folder = std::filesystem::temp_directory_path(ec) / ("genonline-googletest-" + std::to_string(GetCurrentProcessId()));
			std::filesystem::create_directories(folder, ec);
			GenOnlineClientFile::SetRootFolderOverride(folder.wstring());
		}

		~TestProfileFolder()
		{
			std::error_code ec;
			std::filesystem::remove_all(folder, ec);
		}
	};

	TestProfileFolder s_testProfileFolder;
}

TEST(GenOnlineTestProfile, KeepsTheGenOnlineFolderOutOfTheProfileOfThePlayer)
{
	const std::filesystem::path root = GenOnlineClientFile::RootFolder();
	EXPECT_EQ(root, s_testProfileFolder.folder);
	EXPECT_EQ(std::filesystem::path(GenOnlineClientFile::DefaultPath()), root / "settings.client.json");
}
