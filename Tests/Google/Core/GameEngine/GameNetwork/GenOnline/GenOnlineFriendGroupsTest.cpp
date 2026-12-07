#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeFriendGroups.h"

using namespace GenOnlineRealtime;

namespace
{

FriendsEntry Friend(bool online, const char* activity, const char* status = "online")
{
	FriendsEntry entry;
	entry.online = online;
	entry.activity = activity;
	entry.status = status;
	return entry;
}

} // namespace

TEST(GenOnlineFriendGroups, LobbyAndRunningGameAreInGame)
{
	EXPECT_EQ(FriendGroupOf(Friend(true, "lobby")), FriendGroup::InGame);
	EXPECT_EQ(FriendGroupOf(Friend(true, "in_game")), FriendGroup::InGame);
}

TEST(GenOnlineFriendGroups, OtherOnlineFriendsAreOnlineWhateverTheirStatus)
{
	EXPECT_EQ(FriendGroupOf(Friend(true, "")), FriendGroup::Online);
	EXPECT_EQ(FriendGroupOf(Friend(true, "menus", "idle")), FriendGroup::Online);
	EXPECT_EQ(FriendGroupOf(Friend(true, "", "do_not_disturb")), FriendGroup::Online);
}

TEST(GenOnlineFriendGroups, OfflineFriendsStayOfflineWhateverTheirLastActivity)
{
	EXPECT_EQ(FriendGroupOf(Friend(false, "in_game")), FriendGroup::Offline);
	EXPECT_EQ(FriendGroupOf(Friend(false, "")), FriendGroup::Offline);
}

TEST(GenOnlineFriendGroups, SectionsListRequestsFirstAndBlockedLast)
{
	const std::vector<FriendsSection> all = FriendsSectionOrder(true, true, true);
	const std::vector<FriendsSection> expected = { FriendsSection::Requests, FriendsSection::InGame, FriendsSection::Online, FriendsSection::Offline, FriendsSection::Recent, FriendsSection::Blocked };
	EXPECT_EQ(all, expected);
}

TEST(GenOnlineFriendGroups, SectionsWithoutContentLeaveTheList)
{
	const std::vector<FriendsSection> bare = FriendsSectionOrder(false, false, false);
	const std::vector<FriendsSection> expected = { FriendsSection::InGame, FriendsSection::Online, FriendsSection::Offline };
	EXPECT_EQ(bare, expected);
}

TEST(GenOnlineFriendGroups, OnlyTheFrequentSectionsStartExpanded)
{
	EXPECT_TRUE(FriendsSectionDefaultExpanded(FriendsSection::Requests));
	EXPECT_TRUE(FriendsSectionDefaultExpanded(FriendsSection::InGame));
	EXPECT_TRUE(FriendsSectionDefaultExpanded(FriendsSection::Online));
	EXPECT_FALSE(FriendsSectionDefaultExpanded(FriendsSection::Offline));
	EXPECT_FALSE(FriendsSectionDefaultExpanded(FriendsSection::Recent));
	EXPECT_FALSE(FriendsSectionDefaultExpanded(FriendsSection::Blocked));
}

TEST(GenOnlineFriendGroups, FilterShowsMatchesOfFoldedSectionsAndHidesTheOthers)
{
	EXPECT_TRUE(FriendsSectionViewOf(true, false, 2).expanded);
	EXPECT_TRUE(FriendsSectionViewOf(true, false, 2).shown);
	EXPECT_FALSE(FriendsSectionViewOf(true, true, 0).shown);
	EXPECT_FALSE(FriendsSectionViewOf(true, true, 0).expanded);
	EXPECT_TRUE(FriendsSectionViewOf(false, false, 3).shown);
	EXPECT_FALSE(FriendsSectionViewOf(false, false, 3).expanded);
	EXPECT_TRUE(FriendsSectionViewOf(false, true, 3).expanded);
	EXPECT_FALSE(FriendsSectionViewOf(false, true, 0).shown);
}
