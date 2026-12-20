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

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace GenOnlineRealtime
{

// The highest staff rank of the badges, 0 for no badges. Empty when a badge has no rank, as from an older service, so the rank is unknown.
inline std::optional<int64_t> StaffRankOf(const BadgeMap& definitions, const std::vector<std::string>& badges)
{
	int64_t rank = 0;
	for (const std::string& badge : badges)
	{
		auto it = definitions.find(badge);
		if (it == definitions.end() || !it->second.rank.has_value())
		{
			return std::nullopt;
		}
		rank = (std::max)(rank, *it->second.rank);
	}
	return rank;
}

// Staff act only on a user of a strictly lower rank, as the service checks. An unknown rank leaves the check to the service.
inline bool MayModerateRank(const std::optional<int64_t>& actorRank, const std::optional<int64_t>& targetRank)
{
	return !actorRank.has_value() || !targetRank.has_value() || *actorRank > *targetRank;
}

inline int BadgeHexDigit(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

// Reads a #rrggbb colour into the packed ARGB value of GameMakeColor with full alpha.
inline bool ParseHexColor(const std::string& text, int& color)
{
	if (text.size() != 7 || text[0] != '#')
	{
		return false;
	}
	int channels[3];
	for (int i = 0; i < 3; ++i)
	{
		const int high = BadgeHexDigit(text[1 + i * 2]);
		const int low = BadgeHexDigit(text[2 + i * 2]);
		if (high < 0 || low < 0)
		{
			return false;
		}
		channels[i] = high * 16 + low;
	}
	color = static_cast<int>((255u << 24) | (static_cast<unsigned>(channels[0]) << 16) | (static_cast<unsigned>(channels[1]) << 8) | static_cast<unsigned>(channels[2]));
	return true;
}

// The colour of the first listed badge with a valid colour, skipping unknown badge ids.
inline bool FirstBadgeColor(const BadgeMap& definitions, const std::vector<std::string>& badges, int& color)
{
	for (const std::string& badge : badges)
	{
		auto it = definitions.find(badge);
		if (it != definitions.end() && ParseHexColor(it->second.color, color))
		{
			return true;
		}
	}
	return false;
}

// The tag text of the first listed badge that has one, skipping unknown badge ids, or an empty string.
inline std::string FirstBadgeTag(const BadgeMap& definitions, const std::vector<std::string>& badges)
{
	for (const std::string& badge : badges)
	{
		auto it = definitions.find(badge);
		if (it != definitions.end() && !it->second.text.empty())
		{
			return it->second.text;
		}
	}
	return std::string();
}

// The text of a role tag box: the ASCII letters and digits of the badge tag in capitals, so "★★GO STAFF★★" reads "GO STAFF".
inline std::string RoleTagText(const std::string& tag)
{
	std::string text;
	for (char c : tag)
	{
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
		{
			text += (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
		}
		else if (c == ' ' && !text.empty() && text.back() != ' ')
		{
			text += ' ';
		}
	}
	while (!text.empty() && text.back() == ' ')
	{
		text.pop_back();
	}
	return text;
}

// "[TAG] Name", or the bare name without a tag.
inline std::string NameWithTag(const std::string& tag, const std::string& name)
{
	return tag.empty() ? name : "[" + tag + "] " + name;
}

} // namespace GenOnlineRealtime
