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

#include <cctype>
#include <optional>
#include <string>

namespace GenOnlineRealtime
{

// The service sends the tag as four digits such as "0042", and Name#tag is unique where the name alone is not.
inline std::string NameTagSuffix(const std::optional<std::string>& tag)
{
	return tag.has_value() && !tag->empty() ? "#" + *tag : std::string();
}

struct NameAndTag
{
	std::string name;
	// Empty when the text names no tag.
	std::string tag;
};

// Splits typed text at its last '#' when only digits follow it, so "Name#42" and "Name#0042" name the same tag.
inline NameAndTag SplitNameTag(const std::string& text)
{
	NameAndTag result;
	result.name = text;
	const size_t hash = text.rfind('#');
	if (hash == std::string::npos || hash + 1 >= text.size() || text.size() - hash - 1 > 4)
	{
		return result;
	}
	for (size_t i = hash + 1; i < text.size(); ++i)
	{
		if (!std::isdigit((unsigned char)text[i]))
		{
			return result;
		}
	}
	result.name = text.substr(0, hash);
	result.tag = std::string(4 - (text.size() - hash - 1), '0') + text.substr(hash + 1);
	return result;
}

// True when a member's tag fits the typed tag, always true when none was typed.
inline bool MatchesTypedTag(const std::optional<std::string>& memberTag, const std::string& typedTag)
{
	return typedTag.empty() || (memberTag.has_value() && *memberTag == typedTag);
}

} // namespace GenOnlineRealtime
