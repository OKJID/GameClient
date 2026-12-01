/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

///////////////////////////////////////////////////////////////////////////////

#pragma once

#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

#include <cstdint>
#include <string>

namespace GenOnlineRealtime
{

inline constexpr const char* PERMISSION_KICK = "moderation.kick";
inline constexpr const char* PERMISSION_MUTE = "moderation.mute";
inline constexpr const char* PERMISSION_BAN = "moderation.ban";
// Staff who may look up a player see the user ID of that player.
inline constexpr const char* PERMISSION_INSPECT_PLAYERS = "players.inspect";

// A user ID is an account detail: a player card shows it only to staff who may inspect players.
inline bool ShowsUserIDOnCard(bool canInspectPlayers)
{
	return canInspectPlayers;
}

// A persona shows its user ID to its own player and to staff who may inspect players.
inline bool ShowsUserIDOnPersona(int64_t personaUserID, int64_t localUserID, bool canInspectPlayers)
{
	return canInspectPlayers || (personaUserID > 0 && personaUserID == localUserID);
}

// The service refuses a longer reason with moderation.reason_too_long.
inline constexpr size_t SANCTION_REASON_MAX = 512;

enum class SanctionType { Kick, Mute, Ban };

inline const char* SanctionTypeName(SanctionType type)
{
	switch (type)
	{
	case SanctionType::Mute: return "mute";
	case SanctionType::Ban: return "ban";
	default: return "kick";
	}
}

struct StaffMenu
{
	bool kick = false;
	bool mute = false;
	bool ban = false;

	bool Any() const { return kick || mute || ban; }
};

// Each staff action shows for the permission that allows it, never on the local player. The service checks the rank of the target.
inline StaffMenu StaffMenuFor(int64_t targetID, int64_t localUserID, bool canKick, bool canMute, bool canBan)
{
	StaffMenu menu;
	if (targetID <= 0 || targetID == localUserID)
	{
		return menu;
	}
	menu.kick = canKick;
	menu.mute = canMute;
	menu.ban = canBan;
	return menu;
}

struct SanctionDuration
{
	const char* label;
	// 0 is permanent.
	int64_t seconds;
};

// The duration choices of the portal.
inline constexpr SanctionDuration MUTE_DURATIONS[] = {
	{ "1 hour", 3600 }, { "1 day", 86400 }, { "7 days", 604800 }, { "30 days", 2592000 }, { "90 days", 7776000 } };
inline constexpr SanctionDuration BAN_DURATIONS[] = {
	{ "1 day", 86400 }, { "7 days", 604800 }, { "30 days", 2592000 }, { "Permanent", 0 } };
inline constexpr int SANCTION_DURATION_MAX_COUNT = 5;

inline int SanctionDurationCount(SanctionType type)
{
	switch (type)
	{
	case SanctionType::Mute: return (int)(sizeof(MUTE_DURATIONS) / sizeof(MUTE_DURATIONS[0]));
	case SanctionType::Ban: return (int)(sizeof(BAN_DURATIONS) / sizeof(BAN_DURATIONS[0]));
	default: return 0;
	}
}

inline const SanctionDuration& SanctionDurationAt(SanctionType type, int index)
{
	return type == SanctionType::Ban ? BAN_DURATIONS[index] : MUTE_DURATIONS[index];
}

enum class SanctionInput { Ok, ReasonRequired, ReasonTooLong, BadDuration };

inline std::string TrimmedReason(const std::string& reason)
{
	const size_t first = reason.find_first_not_of(" \t\r\n");
	if (first == std::string::npos)
	{
		return std::string();
	}
	return reason.substr(first, reason.find_last_not_of(" \t\r\n") - first + 1);
}

// A ban needs a reason, as the service requires. A kick takes no duration, a mute and a ban take one of their choices.
inline SanctionInput BuildSanctionBody(SanctionType type, int durationIndex, const std::string& reason, const std::optional<SanctionContext>& context, SanctionBody& body)
{
	const std::string trimmed = TrimmedReason(reason);
	if (type == SanctionType::Ban && trimmed.empty())
	{
		return SanctionInput::ReasonRequired;
	}
	if (trimmed.size() > SANCTION_REASON_MAX)
	{
		return SanctionInput::ReasonTooLong;
	}
	const int count = SanctionDurationCount(type);
	if (count > 0 && (durationIndex < 0 || durationIndex >= count))
	{
		return SanctionInput::BadDuration;
	}
	body = SanctionBody();
	body.type = SanctionTypeName(type);
	if (count > 0 && SanctionDurationAt(type, durationIndex).seconds > 0)
	{
		body.duration_s = SanctionDurationAt(type, durationIndex).seconds;
	}
	if (!trimmed.empty())
	{
		body.reason = trimmed;
	}
	body.context = context;
	return SanctionInput::Ok;
}

// The match of the diplomacy menu and the score screen, none without a match id.
inline std::optional<SanctionContext> MatchSanctionContext(int64_t matchID)
{
	if (matchID <= 0)
	{
		return std::nullopt;
	}
	SanctionContext context;
	context.match_id = std::to_string(matchID);
	return context;
}

// The lobby the local player shares with the target, else the room they share, else none.
inline std::optional<SanctionContext> PlaceSanctionContext(int64_t lobbyID, bool targetInLobby, int roomID, bool targetInRoom)
{
	SanctionContext context;
	if (lobbyID > 0 && targetInLobby)
	{
		context.lobby_id = lobbyID;
		return context;
	}
	if (roomID >= 0 && targetInRoom)
	{
		context.channel_id = roomID;
		return context;
	}
	return std::nullopt;
}

inline std::string RestPlayerSanctionsPath(int64_t userID)
{
	return "/api/v1/players/" + std::to_string(userID) + "/sanctions";
}

// The notice after the service accepted the sanction.
inline std::string SanctionDoneText(SanctionType type, int durationIndex, const std::string& name)
{
	switch (type)
	{
	case SanctionType::Mute:
		return name + " is muted for " + SanctionDurationAt(type, durationIndex).label + ".";
	case SanctionType::Ban:
		if (SanctionDurationAt(type, durationIndex).seconds == 0)
		{
			return name + " is banned permanently.";
		}
		return name + " is banned for " + SanctionDurationAt(type, durationIndex).label + ".";
	default:
		return name + " is kicked.";
	}
}

} // namespace GenOnlineRealtime
