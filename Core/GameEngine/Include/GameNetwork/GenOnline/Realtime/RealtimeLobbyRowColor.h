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

#include <cstdint>

namespace GenOnlineRealtime
{

// The name colour of a player in the room list. It depends only on the player, so every client draws a player the same way: a role keeps its role colour, anyone else
// takes the room chat colour, and an idle player is dimmed. Ignoring a player is the viewer's own choice and only applies without a role.
inline uint32_t LobbyRowNameColor(bool bHasRoleColor, uint32_t roleColor, bool bIgnoredByViewer, bool bIdle, uint32_t chatColor, uint32_t ignoredColor, uint32_t idleColor)
{
	if (bIdle)
	{
		return idleColor;
	}
	if (bHasRoleColor)
	{
		return roleColor;
	}
	return bIgnoredByViewer ? ignoredColor : chatColor;
}

} // namespace GenOnlineRealtime
