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
}
