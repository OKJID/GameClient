#pragma once
#include <string>
#include <vector>

// The folder holding the retail archives of a game. The client lives outside that folder, so a start without -setCwd finds it here.
namespace GenOnlineGameFolder
{
	// "zerohour" or "generals", the key of the running game in data.game_folders of settings.client.json.
	const char* RunningGameKey();

	// The data.game_folders entry of the game from settings.client.json and the -settings overlays, in UTF-8. Empty when none is set.
	std::string Configured(const char* game);

	// Empty when the folder is valid Generals data, else the reason it is not. INI.big, Textures.big, W3D.big, Terrain.big and Maps.big must
	// all be present, and the folder must hold no Zero Hour archives and must not be or contain the Zero Hour folder. Only presence is checked.
	std::string GeneralsFolderRejection(const std::wstring& folder, const std::wstring& zeroHourFolder);

	struct GeneralsCandidate
	{
		const char* source;
		std::wstring folder;
	};

	// The Generals folders to try, best first. Zero Hour prefers its ZH_Generals folder, Generals prefers its own folder and takes the Steam ZH_Generals last.
	std::vector<GeneralsCandidate> GeneralsFolderOrder(bool zeroHour, const std::wstring& gameFolder, const std::wstring& configured, const std::wstring& registry, const std::wstring& steam);

	// The index of the first valid candidate with its path in the system code page, or -1. Every rejected candidate adds a line to SelectionLog().
	int PickGeneralsFolder(const std::vector<GeneralsCandidate>& order, const std::wstring& zeroHourFolder, std::string& ansi);

	// Picks the Generals data folder for Zero Hour and returns its index in the order, or -1. Index 0 is the ZH_Generals folder of the game folder, which the caller mounts.
	int FindGeneralsFolderForZeroHour(std::string& ansi, const char*& source);

	const std::vector<std::string>& SelectionLog();

	// Sets the working directory to the first valid folder of the running game: the folder of the executable, the configured folder,
	// the install path in the registry, then the default Steam library. Generals data must pass GeneralsFolderRejection. Returns the
	// name of the source it used, or nullptr when no folder is valid and the working directory is left alone.
	const char* ChooseWorkingDirectory();
}
