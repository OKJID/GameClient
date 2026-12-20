#pragma once

#include "Common/GOUIColors.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeMenuTextColor.h"

// The text colour of an entry of a kit menu, popup or button: the kit text and hover colours, and for a danger entry the error red, a lighter red under the mouse.
inline Color GenOnlineMenuTextColor(Bool danger, Bool hovered)
{
	return GenOnlineRealtime::MenuTextColor(danger != FALSE, hovered != FALSE, GenOnlineKitTextColor(FALSE), GenOnlineKitTextColor(TRUE),
		GOUIColor(GOUICOLOR_ERROR, GameMakeColor(255, 94, 94, 255)), GameMakeColor(255, 140, 140, 255));
}
