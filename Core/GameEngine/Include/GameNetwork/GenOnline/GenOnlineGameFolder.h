#pragma once
#include <string>

// The folder holding the retail archives of a game. The client lives outside that folder, so a start without -setCwd finds it here.
namespace GenOnlineGameFolder
{
	// "zerohour" or "generals", the key of the running game in data.game_folders of settings.client.json.
	const char* RunningGameKey();

	// The data.game_folders entry of the game from settings.client.json and the -settings overlays, in UTF-8. Empty when none is set.
	std::string Configured(const char* game);

	// TRUE when the folder holds the main INI archive of the game.
	bool HasArchives(const std::string& folderUtf8, const char* game);

	// Sets the working directory to the first folder that holds the archives of the running game: the folder of the executable, the
	// configured folder, the install path in the registry, then the default Steam library. Returns the name of the source it used, or
	// nullptr when no folder holds them and the working directory is left alone.
	const char* ChooseWorkingDirectory();
}
