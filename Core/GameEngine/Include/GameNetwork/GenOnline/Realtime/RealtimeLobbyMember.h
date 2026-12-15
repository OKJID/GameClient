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

namespace GenOnlineRealtime
{

// Applies a MemberUpdate to the slot of that player. The update arrives once per session of the player, so the slot keeps its
// own client and status. False when the player has no slot or nothing changed.
inline bool UpdateLobbySlotMember(LobbyState& lobby, const Member& member)
{
	for (LobbySlot& slot : lobby.slots)
	{
		if (!slot.member.has_value() || slot.member->id != member.id)
		{
			continue;
		}
		if (slot.member->name == member.name && slot.member->tag == member.tag && slot.member->badges == member.badges)
		{
			return false;
		}
		slot.member->name = member.name;
		slot.member->tag = member.tag;
		slot.member->badges = member.badges;
		return true;
	}
	return false;
}

} // namespace GenOnlineRealtime
