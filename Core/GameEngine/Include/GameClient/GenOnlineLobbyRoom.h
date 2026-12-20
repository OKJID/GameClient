#pragma once

// The groups of the room roster in the order the roster shows them.
enum GenOnlineRosterGroup
{
	ROSTER_FRIENDS,
	ROSTER_CLAN,
	ROSTER_STAFF,
	ROSTER_EVERYONE,
	ROSTER_GROUP_COUNT
};

// A player shows once, in the first group that fits.
inline GenOnlineRosterGroup GenOnlineRosterGroupOf(bool isFriend, bool sameClan, bool isStaff)
{
	if (isFriend)
	{
		return ROSTER_FRIENDS;
	}
	if (sameClan)
	{
		return ROSTER_CLAN;
	}
	if (isStaff)
	{
		return ROSTER_STAFF;
	}
	return ROSTER_EVERYONE;
}
