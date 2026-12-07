#include "GameNetwork/GenOnline/GenOnlineSlots.h"
#include "GameNetwork/GameInfo.h"
#include "Common/FileSystem.h"
#include "Common/MultiplayerSettings.h"

static int s_networkSlotCount = GENONLINE_RETAIL_SLOTS;

int GenOnlineNetworkSlotCount()
{
	return s_networkSlotCount;
}

void GenOnlineSetNetworkSlotCount(int slots)
{
	s_networkSlotCount = GenOnlineIsSlotCount(slots) ? slots : GENONLINE_RETAIL_SLOTS;
}

AsciiString GenOnlineLayoutForGame(const char *layout, const GameInfo *game)
{
	const Int slots = game ? game->getSlotCount() : GENONLINE_RETAIL_SLOTS;
	char name[_MAX_PATH];
	if (!GenOnlineSlotLayoutName(name, sizeof(name), layout, slots) || strcmp(name, layout) == 0)
		return AsciiString(layout);

	// A screen without a 12 row variant keeps its layout and shows the rows it has.
	char path[_MAX_PATH + 8];
	snprintf(path, sizeof(path), "Window\\%s", name);
	for (char *c = path; *c != '\0'; ++c)
	{
		if (*c == '/')
			*c = '\\';
	}
	if (TheFileSystem == nullptr || !TheFileSystem->doesFileExist(path))
		return AsciiString(layout);
	return AsciiString(name);
}

Int GenOnlineColorCount(const GameInfo *game)
{
	const Int colors = TheMultiplayerSettings->getNumColors();
	if (game != nullptr && GenOnlineIsWideSlotCount(game->getSlotCount()))
		return colors;
	return min(colors, (Int)GENONLINE_RETAIL_SLOTS);
}
