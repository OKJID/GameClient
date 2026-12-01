#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/GenOnline/GenOnlineGameFolder.h"

#include "Common/CommandLine.h"
#include "Common/Registry.h"
#include "Common/WorkingDirectory.h"
#include "GameNetwork/GenOnline/GenOnlineClientFile.h"

#include <windows.h>

namespace
{
	std::wstring Widen(const std::string& utf8)
	{
		if (utf8.empty())
		{
			return std::wstring();
		}
		const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.c_str(), (int)utf8.size(), nullptr, 0);
		if (length <= 0)
		{
			return std::wstring();
		}
		std::wstring wide(length, L'\0');
		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.c_str(), (int)utf8.size(), &wide[0], length);
		return wide;
	}

	// The engine opens its files through the ANSI file functions, so a folder the code page cannot represent is not usable.
	bool ToAnsi(const std::wstring& wide, std::string& ansi)
	{
		if (wide.empty())
		{
			return false;
		}
		BOOL usedDefault = FALSE;
		const int length = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, &usedDefault);
		if (length <= 0 || usedDefault)
		{
			return false;
		}
		ansi.assign(length, '\0');
		WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.c_str(), (int)wide.size(), &ansi[0], length, nullptr, &usedDefault);
		return !usedDefault;
	}

	const wchar_t* MarkerOf(const char* game)
	{
		return strcmp(game, "generals") == 0 ? L"INI.big" : L"INIZH.big";
	}

	bool HasMarker(const std::wstring& folder, const char* game)
	{
		if (folder.empty())
		{
			return false;
		}
		std::wstring path = folder;
		if (path.back() != L'\\' && path.back() != L'/')
		{
			path += L'\\';
		}
		path += MarkerOf(game);
		const DWORD attributes = GetFileAttributesW(path.c_str());
		return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
	}

	std::wstring ExecutableFolder()
	{
		wchar_t buffer[MAX_PATH];
		const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
		if (length == 0 || length >= MAX_PATH)
		{
			return std::wstring();
		}
		std::wstring path(buffer, length);
		const size_t slash = path.find_last_of(L"\\/");
		return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
	}

	std::wstring RegistryInstallFolder()
	{
		AsciiString installPath;
		if (!GetStringFromRegistry("", "InstallPath", installPath) || installPath.isEmpty())
		{
			return std::wstring();
		}
		const int length = MultiByteToWideChar(CP_ACP, 0, installPath.str(), -1, nullptr, 0);
		if (length <= 1)
		{
			return std::wstring();
		}
		std::wstring wide(length - 1, L'\0');
		MultiByteToWideChar(CP_ACP, 0, installPath.str(), -1, &wide[0], length);
		return wide;
	}

	// Only the default Steam library is checked, a game in another library is found through the launcher or the registry.
	std::wstring SteamFolder(const char* game)
	{
		wchar_t steamPath[MAX_PATH];
		DWORD size = sizeof(steamPath);
		if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, steamPath, &size) != ERROR_SUCCESS)
		{
			return std::wstring();
		}
		std::wstring folder = std::wstring(steamPath) + L"\\steamapps\\common\\Command & Conquer Generals - Zero Hour";
		if (strcmp(game, "generals") == 0)
		{
			folder += L"\\ZH_Generals";
		}
		for (wchar_t& c : folder)
		{
			if (c == L'/')
			{
				c = L'\\';
			}
		}
		return folder;
	}

	bool UseFolder(const std::wstring& folder, const char* game)
	{
		std::string ansi;
		return HasMarker(folder, game) && ToAnsi(folder, ansi) && rts::WorkingDirectory::setCustomWorkingDirectory(ansi.c_str());
	}
}

namespace GenOnlineGameFolder
{
	const char* RunningGameKey()
	{
#if RTS_ZEROHOUR
		return "zerohour";
#else
		return "generals";
#endif
	}

	std::string Configured(const char* game)
	{
		const std::wstring path = GenOnlineClientFile::DefaultPath();
		nlohmann::json document = nlohmann::json::object();
		if (!path.empty())
		{
			const GenOnlineClientFile::ReadResult file = GenOnlineClientFile::Read(path, {});
			if (file.status == GenOnlineClientFile::ReadStatus::Ok || file.status == GenOnlineClientFile::ReadStatus::Newer)
			{
				document = file.document;
			}
		}
		for (const std::string& value : CommandLine::getSettingsOverlays())
		{
			nlohmann::json overlay;
			std::string reason;
			if (GenOnlineClientFile::ParseOverlay(value, overlay, reason))
			{
				document = GenOnlineClientFile::MergeOverlay(document, overlay);
			}
		}
		return GenOnlineClientFile::GameFolder(document, game);
	}

	bool HasArchives(const std::string& folderUtf8, const char* game)
	{
		return HasMarker(Widen(folderUtf8), game);
	}

	const char* ChooseWorkingDirectory()
	{
		const char* game = RunningGameKey();
		if (UseFolder(ExecutableFolder(), game))
		{
			return "executable folder";
		}
		if (UseFolder(Widen(Configured(game)), game))
		{
			return "settings.client.json";
		}
		if (UseFolder(RegistryInstallFolder(), game))
		{
			return "registry";
		}
		if (UseFolder(SteamFolder(game), game))
		{
			return "Steam";
		}
		return nullptr;
	}
}
