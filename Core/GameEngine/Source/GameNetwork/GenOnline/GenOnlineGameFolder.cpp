#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/GenOnline/GenOnlineGameFolder.h"

#include "Common/CommandLine.h"
#include "Common/Registry.h"
#include "Common/WorkingDirectory.h"
#include "GameNetwork/GenOnline/GenOnlineClientFile.h"

#include <windows.h>
#if !defined(_WIN32) && !defined(__APPLE__)
#include <filesystem>
#include <strings.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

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
#if !defined(_WIN32) && !defined(__APPLE__)
		// POSIX file functions take UTF-8, which holds every folder name.
		ansi = std::filesystem::path(wide).string();
		return true;
#endif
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

	bool FileIn(const std::wstring& folder, const wchar_t* name)
	{
		if (folder.empty())
		{
			return false;
		}
#if !defined(_WIN32) && !defined(__APPLE__)
		std::error_code error;
		if (std::filesystem::is_regular_file(std::filesystem::path(folder) / name, error))
		{
			return true;
		}
		// Match the name without case like Windows does: Steam ships maps.big where the check asks for Maps.big.
		// Compare the native bytes: a wide conversion throws on a file name that is not valid UTF-8.
		const std::filesystem::path wanted(name);
		std::filesystem::directory_iterator it(std::filesystem::path(folder), error);
		for (; !error && it != std::filesystem::directory_iterator(); it.increment(error))
		{
			if (strcasecmp(it->path().filename().c_str(), wanted.c_str()) == 0 && it->is_regular_file(error))
			{
				return true;
			}
		}
		return false;
#else
		std::wstring path = folder;
		if (path.back() != L'\\' && path.back() != L'/')
		{
			path += L'\\';
		}
		path += name;
		const DWORD attributes = GetFileAttributesW(path.c_str());
		return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
#endif
	}

	std::wstring Normalized(const std::wstring& folder)
	{
#if !defined(_WIN32)
		std::error_code error;
		const std::filesystem::path absolute = std::filesystem::absolute(std::filesystem::path(folder), error);
		std::wstring full = error ? folder : absolute.lexically_normal().wstring();
#else
		wchar_t buffer[MAX_PATH];
		const DWORD length = GetFullPathNameW(folder.c_str(), MAX_PATH, buffer, nullptr);
		std::wstring full = (length > 0 && length < MAX_PATH) ? std::wstring(buffer, length) : folder;
#endif
		while (full.size() > 3 && (full.back() == L'\\' || full.back() == L'/'))
		{
			full.pop_back();
		}
		for (wchar_t& c : full)
		{
			c = c == L'/' ? L'\\' : static_cast<wchar_t>(towlower(c));
		}
		return full;
	}

	std::string Narrow(const std::wstring& wide)
	{
		const int length = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
		std::string utf8(length > 0 ? length : 0, '\0');
		if (length > 0)
		{
			WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), &utf8[0], length, nullptr, nullptr);
		}
		return utf8;
	}

	std::vector<std::string>& Log()
	{
		static std::vector<std::string> lines;
		return lines;
	}

	std::wstring ExecutableFolder()
	{
#if !defined(_WIN32) && !defined(__APPLE__)
		std::error_code error;
#if defined(__APPLE__)
		char buffer[4096];
		uint32_t size = sizeof(buffer);
		if (_NSGetExecutablePath(buffer, &size) != 0)
		{
			return std::wstring();
		}
		const std::filesystem::path executable = std::filesystem::canonical(buffer, error);
#else
		const std::filesystem::path executable = std::filesystem::canonical("/proc/self/exe", error);
#endif
		return error ? std::wstring() : executable.parent_path().wstring();
#else
		wchar_t buffer[MAX_PATH];
		const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
		if (length == 0 || length >= MAX_PATH)
		{
			return std::wstring();
		}
		std::wstring path(buffer, length);
		const size_t slash = path.find_last_of(L"\\/");
		return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
#endif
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
#if !defined(_WIN32) && !defined(__APPLE__)
		// Steam ships the game for Windows only, so there is no native Steam folder to check.
		(void)game;
		return std::wstring();
#else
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
#endif
	}

	bool UseZeroHourFolder(const std::wstring& folder)
	{
		std::string ansi;
		return FileIn(folder, L"INIZH.big") && ToAnsi(folder, ansi) && rts::WorkingDirectory::setCustomWorkingDirectory(ansi.c_str());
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

	std::string GeneralsFolderRejection(const std::wstring& folder, const std::wstring& zeroHourFolder)
	{
		if (!zeroHourFolder.empty())
		{
			const std::wstring candidate = Normalized(folder);
			const std::wstring zeroHour = Normalized(zeroHourFolder);
			if (candidate == zeroHour)
			{
				return "same as the Zero Hour folder";
			}
			if (zeroHour.compare(0, candidate.size() + 1, candidate + L"\\") == 0)
			{
				return "contains the Zero Hour folder";
			}
		}
		if (FileIn(folder, L"INIZH.big") || FileIn(folder, L"W3DZH.big"))
		{
			return "contains Zero Hour archives";
		}
		for (const wchar_t* required : {L"INI.big", L"Textures.big", L"W3D.big", L"Terrain.big", L"Maps.big"})
		{
			if (!FileIn(folder, required))
			{
				return "missing " + Narrow(required);
			}
		}
		return std::string();
	}

	std::vector<GeneralsCandidate> GeneralsFolderOrder(bool zeroHour, const std::wstring& gameFolder, const std::wstring& configured, const std::wstring& registry, const std::wstring& steam)
	{
		std::vector<GeneralsCandidate> order;
		if (zeroHour)
		{
#if defined(_WIN32)
			order.push_back({"ZH_Generals folder", gameFolder.empty() ? gameFolder : gameFolder + L"\\ZH_Generals"});
#else
			// a backslash is part of the name off Windows, so join with the native separator
			order.push_back({"ZH_Generals folder", gameFolder.empty() ? gameFolder : (std::filesystem::path(gameFolder) / L"ZH_Generals").wstring()});
#endif
		}
		else
		{
			order.push_back({"executable folder", gameFolder});
		}
		order.push_back({"settings.client.json", configured});
		order.push_back({"registry", registry});
		order.push_back({"Steam", steam});
		return order;
	}

	int PickGeneralsFolder(const std::vector<GeneralsCandidate>& order, const std::wstring& zeroHourFolder, std::string& ansi)
	{
		for (size_t i = 0; i < order.size(); ++i)
		{
			if (order[i].folder.empty())
			{
				continue;
			}
			const std::string reason = ToAnsi(order[i].folder, ansi) ? GeneralsFolderRejection(order[i].folder, zeroHourFolder) : "not representable in the system code page";
			if (reason.empty())
			{
				return static_cast<int>(i);
			}
			Log().push_back(std::string("Generals folder rejected, ") + order[i].source + " " + Narrow(order[i].folder) + ": " + reason);
		}
		ansi.clear();
		return -1;
	}

	const std::vector<std::string>& SelectionLog()
	{
		return Log();
	}

	int FindGeneralsFolderForZeroHour(std::string& ansi, const char*& source)
	{
#if !defined(_WIN32)
		std::error_code error;
		const std::filesystem::path cwd = std::filesystem::current_path(error);
		const std::wstring gameFolder = error ? std::wstring() : cwd.wstring();
#else
		wchar_t cwd[MAX_PATH];
		const DWORD length = GetCurrentDirectoryW(MAX_PATH, cwd);
		const std::wstring gameFolder = (length > 0 && length < MAX_PATH) ? std::wstring(cwd, length) : std::wstring();
#endif
		AsciiString installPath;
		std::wstring registry;
		if (GetStringFromGeneralsRegistry("", "InstallPath", installPath) && !installPath.isEmpty())
		{
			const int wideLength = MultiByteToWideChar(CP_ACP, 0, installPath.str(), -1, nullptr, 0);
			if (wideLength > 1)
			{
				registry.assign(wideLength - 1, L'\0');
				MultiByteToWideChar(CP_ACP, 0, installPath.str(), -1, &registry[0], wideLength);
			}
		}
		const std::vector<GeneralsCandidate> order = GeneralsFolderOrder(true, gameFolder, Widen(Configured("generals")), registry, SteamFolder("generals"));
		const int index = PickGeneralsFolder(order, gameFolder, ansi);
		source = index >= 0 ? order[index].source : nullptr;
		return index;
	}

	const char* ChooseWorkingDirectory()
	{
		const char* game = RunningGameKey();
		if (strcmp(game, "generals") == 0)
		{
			const std::vector<GeneralsCandidate> order = GeneralsFolderOrder(false, ExecutableFolder(), Widen(Configured(game)), RegistryInstallFolder(), SteamFolder(game));
			std::string ansi;
			const int index = PickGeneralsFolder(order, std::wstring(), ansi);
			return index >= 0 && rts::WorkingDirectory::setCustomWorkingDirectory(ansi.c_str()) ? order[index].source : nullptr;
		}
		if (UseZeroHourFolder(ExecutableFolder()))
		{
			return "executable folder";
		}
		if (UseZeroHourFolder(Widen(Configured(game))))
		{
			return "settings.client.json";
		}
		if (UseZeroHourFolder(RegistryInstallFolder()))
		{
			return "registry";
		}
		if (UseZeroHourFolder(SteamFolder(game)))
		{
			return "Steam";
		}
		return nullptr;
	}
}
