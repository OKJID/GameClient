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

#include "GameNetwork/GenOnline/Realtime/RealtimeFriendRoster.h"

#include <cstddef>
#include <vector>

namespace GenOnlineRealtime
{

// The groups of the Friends tab in the order they are listed.
enum class FriendGroup
{
	InGame,
	Online,
	Offline
};

// A friend in a lobby or a running game is in game, any other online friend is online whatever the status, and the rest are offline.
inline FriendGroup FriendGroupOf(const FriendsEntry& entry)
{
	if (!entry.online)
	{
		return FriendGroup::Offline;
	}
	return entry.activity == "in_game" || entry.activity == "lobby" ? FriendGroup::InGame : FriendGroup::Online;
}

// The sections of the Friends tab in the order they are listed. Requests, recent players and blocked players only list when there are any.
enum class FriendsSection
{
	Requests,
	InGame,
	Online,
	Offline,
	Recent,
	Blocked
};

inline std::vector<FriendsSection> FriendsSectionOrder(bool bHasRequests, bool bHasRecent, bool bHasBlocked)
{
	std::vector<FriendsSection> sections;
	if (bHasRequests)
	{
		sections.push_back(FriendsSection::Requests);
	}
	sections.push_back(FriendsSection::InGame);
	sections.push_back(FriendsSection::Online);
	sections.push_back(FriendsSection::Offline);
	if (bHasRecent)
	{
		sections.push_back(FriendsSection::Recent);
	}
	if (bHasBlocked)
	{
		sections.push_back(FriendsSection::Blocked);
	}
	return sections;
}

// The requests and the friends that are playing or online start open, the rarely needed sections start collapsed.
inline bool FriendsSectionDefaultExpanded(FriendsSection section)
{
	return section == FriendsSection::Requests || section == FriendsSection::InGame || section == FriendsSection::Online;
}

// Whether a section of the Friends tab lists and shows its rows. A typed name filter shows the matches of every section open or folded and hides a section
// without matches. Without a filter a section lists when it has rows and follows the open state the player left it in.
struct FriendsSectionView
{
	bool shown = false;
	bool expanded = false;
};

inline FriendsSectionView FriendsSectionViewOf(bool bFiltering, bool bRememberedOpen, size_t matches)
{
	FriendsSectionView view;
	view.shown = matches > 0;
	view.expanded = view.shown && (bFiltering || bRememberedOpen);
	return view;
}

} // namespace GenOnlineRealtime
