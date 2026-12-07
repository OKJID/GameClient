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

#include <string>

namespace GenOnlineRealtime
{

// What a lobby invite tells, kept with its note so the conversation can show it as a card.
struct LobbyInviteCard
{
	std::string lobbyName;
	std::string mapName;
	int players = 0;
	int maxPlayers = 0;
	// ISO 8601 UTC time the service stops accepting the invite, empty when it sent none.
	std::string expiresAt;
	// The player joined or dismissed the invite.
	bool acted = false;
};

enum class LobbyInviteState
{
	Pending,
	Acted,
	Expired
};

// ISO 8601 UTC times sort as text. An invite without an expiry stays open until it is acted on.
inline LobbyInviteState LobbyInviteStateOf(const LobbyInviteCard& card, const std::string& nowIso)
{
	if (card.acted)
	{
		return LobbyInviteState::Acted;
	}
	if (!card.expiresAt.empty() && !nowIso.empty() && card.expiresAt <= nowIso)
	{
		return LobbyInviteState::Expired;
	}
	return LobbyInviteState::Pending;
}

} // namespace GenOnlineRealtime
