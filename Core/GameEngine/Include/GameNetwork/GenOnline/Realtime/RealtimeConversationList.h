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

#include "GameNetwork/GenOnline/Realtime/RealtimeDirectMessages.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeGroups.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace GenOnlineRealtime
{

enum class ConversationKind
{
	Dm,
	Group,
	Clan,
	Staff
};

// A direct conversation as the social interface knows it. The activity is the ISO 8601 UTC time of the newest line, which sorts as text.
struct ConversationDmInput
{
	int64_t peer = 0;
	std::string name;
	int unread = 0;
	std::string lastActivity;
	bool online = false;
	std::string status;
};

struct ConversationGroupInput
{
	Group group;
	int unread = 0;
	std::string lastActivity;
};

struct ConversationInputs
{
	int64_t self = 0;
	bool matchInProgress = false;
	std::vector<ConversationDmInput> dms;
	std::vector<ConversationGroupInput> groups;
};

// One row of the conversation list. The key is the DM peer or the group key with bit 62.
struct ConversationEntry
{
	int64_t key = 0;
	ConversationKind kind = ConversationKind::Dm;
	std::string name;
	int unread = 0;
	// Direct conversations only.
	bool online = false;
	// True when the service refuses a line here because a member plays or watches the same running match. It only dims the row.
	bool blockedInMatch = false;
	std::string status;
	std::string lastActivity;
	std::vector<Member> members;
};

constexpr const char* CONVERSATION_STATUS_IN_MATCH = "in match";

inline std::string ConversationSortName(const std::string& name)
{
	std::string lowered = name;
	std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return lowered;
}

// Direct, friend, clan and staff conversations as one list, newest activity first. A conversation with no activity sorts last.
// The match user ids are the players and observers of the running match, which dim the conversations the service would refuse.
inline std::vector<ConversationEntry> BuildConversationList(const ConversationInputs& inputs, const std::vector<int64_t>& matchUserIds)
{
	std::vector<ConversationEntry> entries;
	for (const ConversationDmInput& dm : inputs.dms)
	{
		ConversationEntry entry;
		entry.key = dm.peer;
		entry.kind = ConversationKind::Dm;
		entry.name = dm.name;
		entry.unread = dm.unread;
		entry.online = dm.online;
		entry.status = dm.status;
		entry.lastActivity = dm.lastActivity;
		entry.blockedInMatch = BlocksPrivateMessageInMatch(inputs.matchInProgress, matchUserIds, dm.peer);
		entries.push_back(entry);
	}
	for (const ConversationGroupInput& input : inputs.groups)
	{
		const Group& group = input.group;
		ConversationEntry entry;
		entry.key = GroupConversationKey(group.id);
		entry.kind = group.IsClan() ? ConversationKind::Clan : group.IsStaff() ? ConversationKind::Staff : ConversationKind::Group;
		entry.name = GroupTitle(group, inputs.self);
		entry.unread = input.unread;
		entry.lastActivity = input.lastActivity.empty() ? group.created_at : input.lastActivity;
		entry.members = group.members;
		entry.blockedInMatch = BlocksGroupMessageInMatch(inputs.matchInProgress, matchUserIds, group, inputs.self);
		entries.push_back(entry);
	}
	for (ConversationEntry& entry : entries)
	{
		if (entry.blockedInMatch)
		{
			entry.status = CONVERSATION_STATUS_IN_MATCH;
		}
	}
	std::stable_sort(entries.begin(), entries.end(), [](const ConversationEntry& a, const ConversationEntry& b)
		{
			if (a.lastActivity != b.lastActivity)
			{
				return a.lastActivity > b.lastActivity;
			}
			if (a.unread != b.unread)
			{
				return a.unread > b.unread;
			}
			const std::string nameA = ConversationSortName(a.name);
			const std::string nameB = ConversationSortName(b.name);
			return nameA != nameB ? nameA < nameB : a.key < b.key;
		});
	return entries;
}

} // namespace GenOnlineRealtime
