#pragma once

#include "GameNetwork/GenOnline/GenOnlineDefines.h"

// Lobby slot values skip ParseAsciiStringToGameInfo, so they get its bounds here and an out of range value becomes unset.
inline int GenOnlineSlotValueOrUnset(int value, int end)
{
	return (value >= 0 && value < end) ? value : -1;
}

// A typed lobby camera height outside the range the service accepts moves to the nearest end of that range.
inline int GenOnlineLobbyCameraHeightInRange(int height)
{
	if (height < GENONLINE_MIN_LOBBY_CAMERA_ZOOM)
	{
		return GENONLINE_MIN_LOBBY_CAMERA_ZOOM;
	}
	return height > GENONLINE_MAX_LOBBY_CAMERA_ZOOM ? GENONLINE_MAX_LOBBY_CAMERA_ZOOM : height;
}
