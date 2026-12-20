#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeDirectMessages.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeGroups.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

using namespace GenOnlineRealtime;

namespace
{

Group ClanGroup()
{
	return nlohmann::json::parse(R"({
		"id": 7, "name": "Arctic Wolves", "owner_id": 1, "created_at": "2026-12-01T10:00:00Z",
		"kind": "clan", "tag": "WOLF", "description": "We win", "officers": [2, 3], "member_limit": 25,
		"members": [
			{"id": 1, "name": "Alpha", "badges": [], "clan": {"id": 7, "tag": "WOLF"}},
			{"id": 2, "name": "Bravo", "badges": [], "clan": {"id": 7, "tag": "WOLF"}},
			{"id": 4, "name": "Delta", "badges": [], "clan": {"id": 7, "tag": "WOLF"}}
		]})").get<Group>();
}

Conversation SnapshotConversation(const std::string& channel, int unread)
{
	Conversation conversation;
	conversation.channel_id = channel;
	conversation.unread = unread;
	return conversation;
}

} // namespace

TEST(GenOnlineGroups, MemberWithoutAClanStillParses)
{
	const Member member = nlohmann::json::parse(R"({"id": 5, "name": "Echo", "badges": []})").get<Member>();
	EXPECT_FALSE(member.clan.has_value());
	EXPECT_EQ(ClanTagText(member), "");
}

TEST(GenOnlineGroups, MemberClanParsesAndShowsItsTag)
{
	const Member member = nlohmann::json::parse(R"({"id": 5, "name": "Echo", "badges": [], "clan": {"id": 12, "tag": "ABC"}})").get<Member>();
	ASSERT_TRUE(member.clan.has_value());
	EXPECT_EQ(member.clan->id, 12);
	EXPECT_EQ(member.clan->tag, "ABC");
	EXPECT_EQ(ClanTagText(member), "ABC");
}

TEST(GenOnlineGroups, FriendEntryCarriesTheClanOfItsMember)
{
	const FriendEntry entry = nlohmann::json::parse(R"({"id": 5, "name": "Echo", "badges": [], "online": true, "activity": "menu", "channel_id": null, "clan": {"id": 1, "tag": "GO"}})").get<FriendEntry>();
	ASSERT_TRUE(entry.clan.has_value());
	EXPECT_EQ(entry.clan->tag, "GO");
}

TEST(GenOnlineGroups, GroupOfAnOlderServiceIsAFriendChat)
{
	const Group group = nlohmann::json::parse(R"({"id": 3, "name": null, "owner_id": 1, "members": [], "created_at": "2026-12-01T10:00:00Z"})").get<Group>();
	EXPECT_EQ(group.Kind(), "chat");
	EXPECT_FALSE(group.IsClan());
	EXPECT_FALSE(group.IsStaff());
	EXPECT_FALSE(group.tag.has_value());
	EXPECT_FALSE(group.officers.has_value());
	EXPECT_FALSE(group.member_limit.has_value());
	EXPECT_FALSE(group.roles.has_value());
}

TEST(GenOnlineGroups, ClanGroupParsesEveryNewField)
{
	const Group group = ClanGroup();
	EXPECT_TRUE(group.IsClan());
	EXPECT_EQ(*group.tag, "WOLF");
	EXPECT_EQ(*group.description, "We win");
	EXPECT_EQ(*group.officers, (std::vector<int64_t>{ 2, 3 }));
	EXPECT_EQ(*group.member_limit, 25);
	EXPECT_EQ(group.members.size(), 3u);
}

TEST(GenOnlineGroups, StaffGroupListsItsRoles)
{
	const Group group = nlohmann::json::parse(R"({"id": 1, "name": "Staff", "owner_id": 1, "members": [], "created_at": "x", "kind": "staff", "member_limit": 0, "roles": ["admin", "moderator"]})").get<Group>();
	EXPECT_TRUE(group.IsStaff());
	EXPECT_EQ(*group.roles, (std::vector<std::string>{ "admin", "moderator" }));
}

TEST(GenOnlineGroups, ConversationsWithoutInvitesStillParse)
{
	const ConversationsEvent event = nlohmann::json::parse(R"({"conversations": [], "groups": []})").get<ConversationsEvent>();
	EXPECT_FALSE(event.invites.has_value());
}

TEST(GenOnlineGroups, FriendWithoutMessagesSortsByTheStartOfTheFriendship)
{
	const ConversationsEvent event = nlohmann::json::parse(R"({"conversations": [
		{"channel_id": "dm:5", "unread": 0, "last": null, "peer": {"id": 5, "name": "Five", "badges": []}, "since": "2026-12-01T10:00:00Z"},
		{"channel_id": "group:3", "unread": 0, "last": null}], "groups": []})").get<ConversationsEvent>();
	ASSERT_EQ(event.conversations.size(), 2u);
	EXPECT_EQ(event.conversations[0].Activity(), "2026-12-01T10:00:00Z");
	EXPECT_EQ(event.conversations[1].Activity(), "");

	DirectMessageUnread unread;
	unread.ApplySnapshot(event);
	EXPECT_TRUE(unread.HasConversation(5));
	unread.Forget(5);
	EXPECT_FALSE(unread.HasConversation(5));
}

TEST(GenOnlineGroups, ConversationsCarryTheOpenInvites)
{
	const ConversationsEvent event = nlohmann::json::parse(R"({"conversations": [], "groups": [], "invites": [
		{"group_id": 7, "name": "Arctic Wolves", "tag": "WOLF", "invited_by": {"id": 1, "name": "Alpha", "badges": []}, "expires_at": "2026-12-08T10:00:00Z"}]})").get<ConversationsEvent>();
	ASSERT_TRUE(event.invites.has_value());
	ASSERT_EQ(event.invites->size(), 1u);
	EXPECT_EQ((*event.invites)[0].group_id, 7);
	EXPECT_EQ(*(*event.invites)[0].tag, "WOLF");
	EXPECT_EQ((*event.invites)[0].invited_by.name, "Alpha");
}

TEST(GenOnlineGroups, InviteEventsParse)
{
	const GroupInviteCreateEvent created = nlohmann::json::parse(R"({"invite": {"group_id": 7, "name": "Arctic Wolves", "tag": "WOLF", "invited_by": {"id": 1, "name": "Alpha", "badges": []}, "expires_at": "x"}})").get<GroupInviteCreateEvent>();
	EXPECT_EQ(created.invite.group_id, 7);
	const GroupInviteRemoveEvent removed = nlohmann::json::parse(R"({"group_id": 7, "reason": "declined"})").get<GroupInviteRemoveEvent>();
	EXPECT_EQ(removed.group_id, 7);
	EXPECT_EQ(removed.reason, "declined");
	EXPECT_STREQ(GroupInviteCreateEvent::EVENT, "GroupInviteCreate");
	EXPECT_STREQ(GroupInviteRemoveEvent::EVENT, "GroupInviteRemove");
}

TEST(GenOnlineGroups, GroupConversationIdsRouteToGroupKeys)
{
	EXPECT_EQ(ConversationKey("group:7"), GroupConversationKey(7));
	EXPECT_TRUE(IsGroupConversationKey(ConversationKey("group:7")));
	EXPECT_EQ(GroupIdOfKey(ConversationKey("group:7")), 7);
	EXPECT_EQ(ConversationChannel(GroupConversationKey(7)), "group:7");
	EXPECT_EQ(GroupMessageChannel(7), "group:7");
}

TEST(GenOnlineGroups, DirectConversationIdsKeepTheirPeer)
{
	EXPECT_EQ(ConversationKey("dm:42"), 42);
	EXPECT_FALSE(IsGroupConversationKey(ConversationKey("dm:42")));
	EXPECT_EQ(ConversationChannel(42), "dm:42");
	EXPECT_EQ(ConversationChannel(42), DirectMessageChannel(42));
	EXPECT_EQ(GroupIdOfKey(42), -1);
}

TEST(GenOnlineGroups, OtherOrBrokenChannelsHaveNoConversation)
{
	EXPECT_EQ(ConversationKey("channel:3"), -1);
	EXPECT_EQ(ConversationKey("lobby:3"), -1);
	EXPECT_EQ(ConversationKey("group:"), -1);
	EXPECT_EQ(ConversationKey("group:0"), -1);
	EXPECT_EQ(ConversationKey("group:12x"), -1);
	EXPECT_EQ(ConversationKey("group:99999999999999999999"), -1);
	EXPECT_EQ(ConversationKey("dm:"), -1);
}

TEST(GenOnlineGroups, UnreadSnapshotCountsGroupsNextToDirectChats)
{
	ConversationsEvent event;
	event.conversations = { SnapshotConversation("dm:5", 2), SnapshotConversation("group:3", 4), SnapshotConversation("group:9", 0) };
	DirectMessageUnread unread;
	EXPECT_EQ(unread.ApplySnapshot(event), 2);

	EXPECT_EQ(unread.Unread(5), 2);
	EXPECT_EQ(unread.Unread(GroupConversationKey(3)), 4);
	EXPECT_EQ(unread.Unread(GroupConversationKey(9)), 0);
	EXPECT_TRUE(unread.HasConversation(GroupConversationKey(9)));
}

TEST(GenOnlineGroups, ReadMarkerClearsAGroupConversation)
{
	ConversationsEvent event;
	event.conversations = { SnapshotConversation("group:3", 4) };
	DirectMessageUnread unread;
	unread.ApplySnapshot(event);

	ReadMarkerEvent marker;
	marker.channel_id = "group:3";
	EXPECT_TRUE(unread.ApplyReadMarker(marker));
	EXPECT_EQ(unread.Unread(GroupConversationKey(3)), 0);
	marker.channel_id = "lobby:3";
	EXPECT_FALSE(unread.ApplyReadMarker(marker));
}

TEST(GenOnlineGroups, GroupConversationKeepsItsLinesUnderItsOwnChannel)
{
	DirectConversation conversation(ConversationChannel(GroupConversationKey(3)));
	EXPECT_EQ(conversation.ChannelID(), "group:3");
	ChatMessage message;
	message.id = "m1";
	message.channel_id = "group:3";
	message.type = "chat";
	message.author.id = 5;
	message.author.name = "Echo";
	message.content = "hello";
	DirectChatLine line;
	ASSERT_TRUE(conversation.AddLive(message, line));
	EXPECT_EQ(conversation.Lines().size(), 1u);
	message.id = "m2";
	message.channel_id = "dm:5";
	EXPECT_FALSE(conversation.AddLive(message, line));
}

TEST(GenOnlineGroups, OwnerOfficerAndMemberRanksComeFromTheGroup)
{
	const Group group = ClanGroup();
	EXPECT_EQ(RankOf(group, 1), GroupRank::Owner);
	EXPECT_EQ(RankOf(group, 2), GroupRank::Officer);
	EXPECT_EQ(RankOf(group, 4), GroupRank::Member);
	EXPECT_TRUE(IsMemberOf(group, 4));
	EXPECT_FALSE(IsMemberOf(group, 99));
}

TEST(GenOnlineGroups, GroupLineIsRefusedOnlyWhenAnotherMemberIsInTheRunningMatch)
{
	const Group group = ClanGroup();
	EXPECT_TRUE(BlocksGroupMessageInMatch(true, {1, 4, 50}, group, 1));
	EXPECT_FALSE(BlocksGroupMessageInMatch(true, {1, 50}, group, 1));
	EXPECT_FALSE(BlocksGroupMessageInMatch(false, {1, 4}, group, 1));
}

TEST(GenOnlineGroups, TitleIsTheNameOrTheOtherMembers)
{
	Group group = ClanGroup();
	EXPECT_EQ(GroupTitle(group, 1), "Arctic Wolves");
	group.name = Nullable<std::string>();
	EXPECT_EQ(GroupTitle(group, 1), "Bravo, Delta");
	group.members.clear();
	EXPECT_EQ(GroupTitle(group, 1), "Group chat");
}

TEST(GenOnlineGroups, MemberButtonsFollowTheRanks)
{
	// The owner may do everything to anyone else.
	ClanMemberActions ownerOnMember = ClanMemberActionsFor(GroupRank::Owner, GroupRank::Member, false);
	EXPECT_TRUE(ownerOnMember.kick);
	EXPECT_TRUE(ownerOnMember.promote);
	EXPECT_FALSE(ownerOnMember.demote);
	EXPECT_TRUE(ownerOnMember.transfer);
	ClanMemberActions ownerOnOfficer = ClanMemberActionsFor(GroupRank::Owner, GroupRank::Officer, false);
	EXPECT_TRUE(ownerOnOfficer.kick);
	EXPECT_FALSE(ownerOnOfficer.promote);
	EXPECT_TRUE(ownerOnOfficer.demote);

	// An officer kicks members only.
	ClanMemberActions officerOnMember = ClanMemberActionsFor(GroupRank::Officer, GroupRank::Member, false);
	EXPECT_TRUE(officerOnMember.kick);
	EXPECT_FALSE(officerOnMember.promote);
	EXPECT_FALSE(officerOnMember.transfer);
	ClanMemberActions officerOnOfficer = ClanMemberActionsFor(GroupRank::Officer, GroupRank::Officer, false);
	EXPECT_FALSE(officerOnOfficer.kick);
	EXPECT_FALSE(ClanMemberActionsFor(GroupRank::Officer, GroupRank::Owner, false).kick);

	// A member has no buttons, and nobody acts on themselves.
	ClanMemberActions memberOnMember = ClanMemberActionsFor(GroupRank::Member, GroupRank::Member, false);
	EXPECT_FALSE(memberOnMember.kick || memberOnMember.promote || memberOnMember.demote || memberOnMember.transfer);
	ClanMemberActions ownerOnSelf = ClanMemberActionsFor(GroupRank::Owner, GroupRank::Owner, true);
	EXPECT_FALSE(ownerOnSelf.kick || ownerOnSelf.promote || ownerOnSelf.demote || ownerOnSelf.transfer);
}

TEST(GenOnlineGroups, ClanButtonsFollowTheRanks)
{
	const ClanActions owner = ClanActionsFor(GroupRank::Owner);
	EXPECT_TRUE(owner.invite && owner.revoke && owner.leave && owner.disband);
	const ClanActions officer = ClanActionsFor(GroupRank::Officer);
	EXPECT_TRUE(officer.invite && officer.revoke && officer.leave);
	EXPECT_FALSE(officer.disband);
	const ClanActions member = ClanActionsFor(GroupRank::Member);
	EXPECT_FALSE(member.invite || member.revoke || member.disband);
	EXPECT_TRUE(member.leave);
}

TEST(GenOnlineGroups, FriendChatsAddAndLeaveButStaffChatsDoNotLeave)
{
	Group chat = nlohmann::json::parse(R"({"id": 3, "name": null, "owner_id": 1, "members": [], "created_at": "x"})").get<Group>();
	EXPECT_TRUE(ChatGroupActionsFor(chat, 1).addFriends);
	EXPECT_FALSE(ChatGroupActionsFor(chat, 2).addFriends);
	EXPECT_TRUE(ChatGroupActionsFor(chat, 2).leave);
	chat.kind = "staff";
	EXPECT_FALSE(ChatGroupActionsFor(chat, 1).addFriends);
	EXPECT_FALSE(ChatGroupActionsFor(chat, 1).leave);
}

TEST(GenOnlineGroups, ClanTagShapeIsTwoToFiveLettersOrDigits)
{
	EXPECT_TRUE(ClanTagLooksValid("GO"));
	EXPECT_TRUE(ClanTagLooksValid("Wolf5"));
	EXPECT_FALSE(ClanTagLooksValid("A"));
	EXPECT_FALSE(ClanTagLooksValid("TOOLONG"));
	EXPECT_FALSE(ClanTagLooksValid("A B"));
	EXPECT_FALSE(ClanTagLooksValid("A-B"));
	EXPECT_FALSE(ClanTagLooksValid(""));
}

TEST(GenOnlineGroups, FindClanSkipsFriendAndStaffChats)
{
	Group chat = ClanGroup();
	chat.kind = "chat";
	Group clan = ClanGroup();
	clan.id = 8;
	const std::vector<Group> groups = { chat, clan };
	ASSERT_NE(FindClan(groups), nullptr);
	EXPECT_EQ(FindClan(groups)->id, 8);
	EXPECT_EQ(FindClan({ chat }), nullptr);
}

TEST(GenOnlineGroups, RestPathsFollowTheContract)
{
	EXPECT_EQ(RestGroupsPath(), "/api/v1/groups");
	EXPECT_EQ(RestGroupPath(7), "/api/v1/groups/7");
	EXPECT_EQ(RestGroupClanPath(7), "/api/v1/groups/7/clan");
	EXPECT_EQ(RestGroupMembersPath(7), "/api/v1/groups/7/members");
	EXPECT_EQ(RestGroupMemberPath(7, 9), "/api/v1/groups/7/members/9");
	EXPECT_EQ(RestGroupMemberRankPath(7, 9), "/api/v1/groups/7/members/9/rank");
	EXPECT_EQ(RestGroupInvitesPath(7), "/api/v1/groups/7/invites");
	EXPECT_EQ(RestGroupInvitePath(7, 9), "/api/v1/groups/7/invites/9");
	EXPECT_EQ(RestGroupOwnerPath(7), "/api/v1/groups/7/owner");
	EXPECT_EQ(RestGroupMemberLimitPath(7), "/api/v1/groups/7/member_limit");
	EXPECT_EQ(RestGroupRolesPath(7), "/api/v1/groups/7/roles");
	EXPECT_EQ(RestMyGroupInvitePath(7), "/api/v1/me/group_invites/7");
	EXPECT_EQ(RestMyGroupInviteAcceptPath(7), "/api/v1/me/group_invites/7/accept");
}

TEST(GenOnlineGroups, RestBodiesWriteTheContractFields)
{
	ClanCreateBody clan;
	clan.name = "Arctic Wolves";
	clan.tag = "WOLF";
	const nlohmann::json clanJson = clan;
	EXPECT_EQ(clanJson["kind"], "clan");
	EXPECT_EQ(clanJson["tag"], "WOLF");
	EXPECT_FALSE(clanJson.contains("description"));

	GroupRankBody rank;
	rank.rank = "officer";
	EXPECT_EQ(nlohmann::json(rank)["rank"], "officer");
	GroupOwnerBody owner;
	owner.user_id = 9;
	EXPECT_EQ(nlohmann::json(owner)["user_id"], 9);
}

TEST(GenOnlineGroups, EveryRankPairFollowsTheClanRules)
{
	const GroupRank ranks[] = { GroupRank::Member, GroupRank::Officer, GroupRank::Owner };
	for (GroupRank viewer : ranks)
	{
		for (GroupRank target : ranks)
		{
			const ClanMemberActions actions = ClanMemberActionsFor(viewer, target, false);
			const bool bTargetIsOwner = target == GroupRank::Owner;
			EXPECT_EQ(actions.kick, !bTargetIsOwner && (viewer == GroupRank::Owner || (viewer == GroupRank::Officer && target == GroupRank::Member)));
			EXPECT_EQ(actions.promote, viewer == GroupRank::Owner && target == GroupRank::Member);
			EXPECT_EQ(actions.demote, viewer == GroupRank::Owner && target == GroupRank::Officer);
			EXPECT_EQ(actions.transfer, viewer == GroupRank::Owner && !bTargetIsOwner);
			const ClanMemberActions onSelf = ClanMemberActionsFor(viewer, target, true);
			EXPECT_FALSE(onSelf.kick || onSelf.promote || onSelf.demote || onSelf.transfer);
		}
	}
}

TEST(GenOnlineGroups, ClanTabShowsForAMemberAnInviteOrTheCreatePermission)
{
	EXPECT_TRUE(ClanTabVisible(true, 0, false));
	EXPECT_TRUE(ClanTabVisible(false, 2, false));
	EXPECT_TRUE(ClanTabVisible(false, 0, true));
	EXPECT_FALSE(ClanTabVisible(false, 0, false));
}

TEST(GenOnlineGroups, ClanRosterListsOwnerOfficersThenMembers)
{
	const Group clan = ClanGroup();
	EXPECT_LT(ClanRosterOrder(RankOf(clan, 1)), ClanRosterOrder(RankOf(clan, 2)));
	EXPECT_LT(ClanRosterOrder(RankOf(clan, 2)), ClanRosterOrder(RankOf(clan, 4)));
}

TEST(GenOnlineGroups, ClanTopRowForAPlayerWithoutAClanOrCreateRightsIsNone)
{
	// A pending invite is all such a player has. The row decision never needs a clan to look at.
	EXPECT_EQ(ClanTopRowOf(false, false, GroupRank::Member), ClanTopRow::None);
	EXPECT_EQ(ClanTopRowOf(false, false, GroupRank::Owner), ClanTopRow::None);
}

TEST(GenOnlineGroups, ClanTopRowCreatesInvitesOrIsEmptyByRank)
{
	EXPECT_EQ(ClanTopRowOf(false, true, GroupRank::Member), ClanTopRow::Create);
	EXPECT_EQ(ClanTopRowOf(true, true, GroupRank::Owner), ClanTopRow::Invite);
	EXPECT_EQ(ClanTopRowOf(true, false, GroupRank::Officer), ClanTopRow::Invite);
	EXPECT_EQ(ClanTopRowOf(true, false, GroupRank::Member), ClanTopRow::None);
}

TEST(GenOnlineGroups, OnlyFriendsWithoutAClanOrAnOpenInviteCanBeInvited)
{
	ClanInviteCandidate friendOpen;
	friendOpen.isFriend = true;
	EXPECT_TRUE(CanInviteToClan(friendOpen));

	ClanInviteCandidate stranger = friendOpen;
	stranger.isFriend = false;
	EXPECT_FALSE(CanInviteToClan(stranger));

	ClanInviteCandidate inAClan = friendOpen;
	inAClan.inClan = true;
	EXPECT_FALSE(CanInviteToClan(inAClan));

	ClanInviteCandidate alreadyInvited = friendOpen;
	alreadyInvited.invited = true;
	EXPECT_FALSE(CanInviteToClan(alreadyInvited));
}
