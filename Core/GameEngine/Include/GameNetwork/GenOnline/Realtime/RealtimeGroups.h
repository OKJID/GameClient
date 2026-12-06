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
#include <cstdint>
#include <string>
#include <vector>

namespace GenOnlineRealtime
{

// The service creates a clan only for a holder of this permission.
inline constexpr const char* PERMISSION_CLANS_CREATE = "clans.create";

enum class GroupRank
{
	Member,
	Officer,
	Owner
};

// The rank of a user in a group: the owner id of the group, a listed officer or a plain member.
inline GroupRank RankOf(const Group& group, int64_t userID)
{
	if (group.owner_id == userID)
	{
		return GroupRank::Owner;
	}
	if (group.officers.has_value() && std::find(group.officers->begin(), group.officers->end(), userID) != group.officers->end())
	{
		return GroupRank::Officer;
	}
	return GroupRank::Member;
}

inline bool IsMemberOf(const Group& group, int64_t userID)
{
	for (const Member& member : group.members)
	{
		if (member.id == userID)
		{
			return true;
		}
	}
	return false;
}

constexpr const wchar_t* MATCH_GROUP_MESSAGE_TEXT = L"Group chat with players in this match is disabled.";

// The service refuses a group line from a running match with chat.same_match when another member plays or watches that match.
inline bool BlocksGroupMessageInMatch(bool bMatchInProgress, const std::vector<int64_t>& matchUsers, const Group& group, int64_t self)
{
	if (!bMatchInProgress)
	{
		return false;
	}
	for (const Member& member : group.members)
	{
		if (member.id != self && std::find(matchUsers.begin(), matchUsers.end(), member.id) != matchUsers.end())
		{
			return true;
		}
	}
	return false;
}

// The title of a group conversation: its name, else the names of the other members.
inline std::string GroupTitle(const Group& group, int64_t selfID)
{
	if (!group.name.isNull && !group.name.value.empty())
	{
		return group.name.value;
	}
	std::string title;
	for (const Member& member : group.members)
	{
		if (member.id == selfID || member.name.empty())
		{
			continue;
		}
		title += (title.empty() ? "" : ", ") + member.name;
	}
	return title.empty() ? std::string("Group chat") : title;
}

// What the viewer may do to one clan member. The service enforces the same rules.
struct ClanMemberActions
{
	bool kick = false;
	bool promote = false;
	bool demote = false;
	bool transfer = false;
};

// Officers kick members. The owner kicks anyone, promotes members, demotes officers and hands the clan over.
inline ClanMemberActions ClanMemberActionsFor(GroupRank viewer, GroupRank target, bool bTargetIsSelf)
{
	ClanMemberActions actions;
	if (bTargetIsSelf || target == GroupRank::Owner)
	{
		return actions;
	}
	actions.kick = viewer == GroupRank::Owner || (viewer == GroupRank::Officer && target == GroupRank::Member);
	actions.promote = viewer == GroupRank::Owner && target == GroupRank::Member;
	actions.demote = viewer == GroupRank::Owner && target == GroupRank::Officer;
	actions.transfer = viewer == GroupRank::Owner;
	return actions;
}

// What the viewer may do to the clan as a whole.
struct ClanActions
{
	bool invite = false;
	bool revoke = false;
	bool leave = false;
	bool disband = false;
};

inline ClanActions ClanActionsFor(GroupRank viewer)
{
	ClanActions actions;
	actions.invite = viewer != GroupRank::Member;
	actions.revoke = actions.invite;
	actions.leave = true;
	actions.disband = viewer == GroupRank::Owner;
	return actions;
}

// What the viewer may do to a friend chat or a staff chat. A staff chat audience follows the roles, so nobody leaves it.
struct ChatGroupActions
{
	bool addFriends = false;
	bool leave = false;
};

inline ChatGroupActions ChatGroupActionsFor(const Group& group, int64_t selfID)
{
	ChatGroupActions actions;
	actions.addFriends = !group.IsClan() && !group.IsStaff() && group.owner_id == selfID;
	actions.leave = !group.IsStaff();
	return actions;
}

// A friend the clan owner or an officer may invite: a friend who is in no clan and has no open invite from this clan.
struct ClanInviteCandidate
{
	int64_t id = 0;
	bool isFriend = false;
	bool inClan = false;
	bool invited = false;
};

inline bool CanInviteToClan(const ClanInviteCandidate& candidate)
{
	return candidate.isFriend && !candidate.inClan && !candidate.invited;
}

// The entry row above the Clan list: creating a clan for a player without one who holds the permission, inviting for a clan member whose rank may invite,
// and no row for anyone else, such as a player without a clan and without the permission who only has invites to answer.
enum class ClanTopRow
{
	None,
	Create,
	Invite
};

inline ClanTopRow ClanTopRowOf(bool bHasClan, bool bMayCreate, GroupRank rank)
{
	if (!bHasClan)
	{
		return bMayCreate ? ClanTopRow::Create : ClanTopRow::None;
	}
	return ClanActionsFor(rank).invite ? ClanTopRow::Invite : ClanTopRow::None;
}

// The Clan tab shows for a clan member, for a player with a clan invite waiting and for a holder of the create permission. Nobody else has anything to do there.
inline bool ClanTabVisible(bool bInClan, size_t openInvites, bool bMayCreate)
{
	return bInClan || openInvites > 0 || bMayCreate;
}

// The roster lists the owner first, then the officers, then the members.
inline int ClanRosterOrder(GroupRank rank)
{
	return rank == GroupRank::Owner ? 0 : rank == GroupRank::Officer ? 1 : 2;
}

// A clan tag has 2 to 5 ASCII letters or digits. The service checks it again with the reserved words.
inline bool ClanTagLooksValid(const std::string& tag)
{
	if (tag.size() < 2 || tag.size() > 5)
	{
		return false;
	}
	for (char c : tag)
	{
		const bool bLetter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
		if (!bLetter && (c < '0' || c > '9'))
		{
			return false;
		}
	}
	return true;
}

// The clan tag of a player as shown before the name without brackets, so a name typed with brackets cannot pass for it.
inline std::string ClanTagText(const Member& member)
{
	if (!member.clan.has_value() || member.clan->tag.empty())
	{
		return std::string();
	}
	return member.clan->tag;
}

// The groups of the snapshot or event that are clans, at most one for the player.
inline const Group* FindClan(const std::vector<Group>& groups)
{
	for (const Group& group : groups)
	{
		if (group.IsClan())
		{
			return &group;
		}
	}
	return nullptr;
}

} // namespace GenOnlineRealtime
