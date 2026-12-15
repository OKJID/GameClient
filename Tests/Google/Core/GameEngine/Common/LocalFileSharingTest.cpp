#include <gtest/gtest.h>

#if defined(_WIN32)
#include <windows.h>

#include "Win32Device/Common/Win32LocalFileSystem.h"

#include <filesystem>
#include <fstream>
#include <string>

// The replay is opened like this when a match starts.
static const Int REPLAY_ACCESS = File::WRITE | File::BINARY | File::DENYWRITE;

class LocalFileSharing : public ::testing::Test
{
protected:
	void SetUp() override
	{
		m_path = (std::filesystem::temp_directory_path() / ("LocalFileSharing_" + std::to_string(GetCurrentProcessId()) + ".rep")).string();
		std::ofstream(m_path) << "last replay";
	}

	void TearDown() override
	{
		std::error_code error;
		std::filesystem::remove(m_path, error);
	}

	HANDLE openOutside(DWORD access) const
	{
		return CreateFileA(m_path.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
	}

	std::string m_path;
	Win32LocalFileSystem m_fileSystem;
};

TEST_F(LocalFileSharing, AReaderDoesNotStopTheReplayFromBeingWritten)
{
	const HANDLE reader = openOutside(GENERIC_READ);
	ASSERT_NE(INVALID_HANDLE_VALUE, reader);
	File* file = m_fileSystem.openFile(m_path.c_str(), REPLAY_ACCESS);
	ASSERT_NE(nullptr, file);
	EXPECT_EQ(4, file->write("data", 4));
	file->close();
	CloseHandle(reader);
	EXPECT_EQ(4u, std::filesystem::file_size(m_path));
}

TEST_F(LocalFileSharing, TheReplayCanBeReadButNotWrittenWhileItIsOpen)
{
	File* file = m_fileSystem.openFile(m_path.c_str(), REPLAY_ACCESS);
	ASSERT_NE(nullptr, file);
	const HANDLE reader = openOutside(GENERIC_READ);
	EXPECT_NE(INVALID_HANDLE_VALUE, reader);
	CloseHandle(reader);
	EXPECT_EQ(INVALID_HANDLE_VALUE, openOutside(GENERIC_WRITE));
	EXPECT_EQ(nullptr, m_fileSystem.openFile(m_path.c_str(), REPLAY_ACCESS));
	file->close();
}
#endif
