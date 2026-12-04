#pragma once

#include <string>

namespace GenOnlinePresence
{
// A player who chose online shows as away after this long without mouse or keyboard input, and online again on the next input.
constexpr unsigned long AUTO_AWAY_MS = 10 * 60 * 1000;

// The status the service gets: the chosen one, or idle while an online player is away.
inline std::string EffectiveStatus(const std::string& chosen, bool bAway)
{
	return bAway && chosen == "online" ? std::string("idle") : chosen;
}

// The place of a status in a room list is online first, then do not disturb, then idle, and a member without a status keeps the online place.
inline int RoomListRank(const std::string& status)
{
	if (status == "do_not_disturb")
		return 1;
	if (status == "idle")
		return 2;
	return 0;
}
}
