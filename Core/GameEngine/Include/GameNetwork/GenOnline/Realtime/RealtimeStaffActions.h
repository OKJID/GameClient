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

// Each staff action shows for the permission that allows it, never on the local player nor on a target of equal or higher rank.
inline StaffMenu StaffMenuFor(int64_t targetID, int64_t localUserID, bool canKick, bool canMute, bool canBan, bool mayModerateTarget = true)
{
	StaffMenu menu;
	if (targetID <= 0 || targetID == localUserID || !mayModerateTarget)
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
	{ "1 day", 86400 }, { "7 days", 604800 }, { "30 days", 2592000 }, { "90 days", 7776000 }, { "Permanent", 0 } };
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

// The service takes a duration in whole minutes from one minute to ten years.
inline constexpr int64_t SANCTION_DURATION_MIN_S = 60;
inline constexpr int64_t SANCTION_DURATION_MAX_S = 315360000;
// The duration index of a typed duration instead of one of the choices.
inline constexpr int SANCTION_CUSTOM_DURATION = -2;

// Reads a typed duration such as 45m, 12h, 3d, 2w, 6mo, 1y or 3 days, where a month is 30 days and a year 365 days.
// Returns -1 for text that is not a duration the service takes.
inline int64_t ParseSanctionDuration(const std::string& text)
{
	const std::string trimmed = TrimmedReason(text);
	size_t i = 0;
	int64_t value = 0;
	while (i < trimmed.size() && trimmed[i] >= '0' && trimmed[i] <= '9')
	{
		value = value * 10 + (trimmed[i] - '0');
		if (value > SANCTION_DURATION_MAX_S)
		{
			return -1;
		}
		++i;
	}
	if (i == 0)
	{
		return -1;
	}
	std::string unit = TrimmedReason(trimmed.substr(i));
	for (char& c : unit)
	{
		c = (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
	}
	static const struct
	{
		const char* name;
		int64_t seconds;
	} UNITS[] = { { "m", 60 }, { "min", 60 }, { "mins", 60 }, { "minute", 60 }, { "minutes", 60 }, { "h", 3600 }, { "hour", 3600 },
		{ "hours", 3600 }, { "d", 86400 }, { "day", 86400 }, { "days", 86400 }, { "w", 604800 }, { "week", 604800 }, { "weeks", 604800 },
		{ "mo", 2592000 }, { "month", 2592000 }, { "months", 2592000 }, { "y", 31536000 }, { "year", 31536000 }, { "years", 31536000 } };
	for (const auto& entry : UNITS)
	{
		if (unit == entry.name)
		{
			if (value > SANCTION_DURATION_MAX_S / entry.seconds)
			{
				return -1;
			}
			const int64_t seconds = value * entry.seconds;
			return seconds >= SANCTION_DURATION_MIN_S ? seconds : -1;
		}
	}
	return -1;
}

// Names a duration in its largest whole unit, such as 2 weeks or 90 minutes.
inline std::string SanctionDurationLabel(int64_t seconds)
{
	static const struct
	{
		int64_t seconds;
		const char* one;
		const char* many;
	} UNITS[] = { { 31536000, "year", "years" }, { 604800, "week", "weeks" }, { 86400, "day", "days" }, { 3600, "hour", "hours" }, { 60, "minute", "minutes" } };
	for (const auto& entry : UNITS)
	{
		if (seconds > 0 && seconds % entry.seconds == 0)
		{
			const int64_t count = seconds / entry.seconds;
			return std::to_string(count) + " " + (count == 1 ? entry.one : entry.many);
		}
	}
	return std::to_string(seconds) + " seconds";
}

// The choice at durationIndex, or the typed customSeconds for SANCTION_CUSTOM_DURATION.
inline SanctionDuration SanctionDurationChoice(SanctionType type, int durationIndex, int64_t customSeconds)
{
	if (durationIndex == SANCTION_CUSTOM_DURATION)
	{
		return { nullptr, customSeconds };
	}
	return SanctionDurationAt(type, durationIndex);
}

inline std::string SanctionDurationChoiceLabel(const SanctionDuration& duration)
{
	return duration.label != nullptr ? std::string(duration.label) : SanctionDurationLabel(duration.seconds);
}

// A ban needs a reason, as the service requires. A kick takes no duration, a mute and a ban take one of their choices.
// SANCTION_CUSTOM_DURATION takes customSeconds, which must be a duration the service takes.
inline SanctionInput BuildSanctionBody(SanctionType type, int durationIndex, const std::string& reason, const std::optional<SanctionContext>& context, SanctionBody& body,
	int64_t customSeconds = -1)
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
	const bool custom = durationIndex == SANCTION_CUSTOM_DURATION;
	if (count > 0 && (custom ? customSeconds < SANCTION_DURATION_MIN_S || customSeconds > SANCTION_DURATION_MAX_S || customSeconds % 60 != 0
		: durationIndex < 0 || durationIndex >= count))
	{
		return SanctionInput::BadDuration;
	}
	body = SanctionBody();
	body.type = SanctionTypeName(type);
	if (count > 0 && SanctionDurationChoice(type, durationIndex, customSeconds).seconds > 0)
	{
		body.duration_s = SanctionDurationChoice(type, durationIndex, customSeconds).seconds;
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

inline std::string RestPlayerActiveSanctionsPath(int64_t userID)
{
	return RestPlayerSanctionsPath(userID) + "?active=true";
}

// DELETE lifts an active mute or ban.
inline std::string RestSanctionPath(int64_t sanctionID)
{
	return "/api/v1/sanctions/" + std::to_string(sanctionID);
}

// The active mute among the sanctions of a player, which the unmute lifts.
inline std::optional<Sanction> ActiveMuteOf(const SanctionsResponse& response)
{
	for (const Sanction& sanction : response.sanctions)
	{
		if (sanction.type == "mute" && sanction.lifted_at.isNull)
		{
			return sanction;
		}
	}
	return std::nullopt;
}

// The notice after the service accepted the sanction.
inline std::string SanctionDoneText(SanctionType type, int durationIndex, const std::string& name, int64_t customSeconds = -1)
{
	switch (type)
	{
	case SanctionType::Mute:
		return name + " is muted for " + SanctionDurationChoiceLabel(SanctionDurationChoice(type, durationIndex, customSeconds)) + ".";
	case SanctionType::Ban:
		if (SanctionDurationChoice(type, durationIndex, customSeconds).seconds == 0)
		{
			return name + " is banned permanently.";
		}
		return name + " is banned for " + SanctionDurationChoiceLabel(SanctionDurationChoice(type, durationIndex, customSeconds)) + ".";
	default:
		return name + " is kicked.";
	}
}

} // namespace GenOnlineRealtime
