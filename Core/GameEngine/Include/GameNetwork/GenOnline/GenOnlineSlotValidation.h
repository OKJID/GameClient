#pragma once

#include "GameNetwork/GenOnline/GenOnlineDefines.h"

#include <cmath>

// Lobby slot values skip ParseAsciiStringToGameInfo, so they get its bounds here and an out of range value becomes unset.
inline int GenOnlineSlotValueOrUnset(int value, int end)
{
	return (value >= 0 && value < end) ? value : -1;
}

// A typed lobby camera height outside the range the service accepts moves to the nearest end of that range, and a height
// inside it moves to the nearest multiple of ten.
inline int GenOnlineLobbyCameraHeightInRange(int height)
{
	if (height < GENONLINE_MIN_LOBBY_CAMERA_ZOOM)
	{
		return GENONLINE_MIN_LOBBY_CAMERA_ZOOM;
	}
	if (height > GENONLINE_MAX_LOBBY_CAMERA_ZOOM)
	{
		return GENONLINE_MAX_LOBBY_CAMERA_ZOOM;
	}
	return (height + 5) / 10 * 10;
}

// One step of the camera height goes to the next multiple of ten in that direction. The tolerance keeps a height a hair off
// a multiple from stepping to that same multiple.
inline float GenOnlineCameraHeightStep(float height, int direction)
{
	const float tens = height / 10.0f;
	return direction > 0 ? (std::floor(tens + 0.01f) + 1.0f) * 10.0f : (std::ceil(tens - 0.01f) - 1.0f) * 10.0f;
}
