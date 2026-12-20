#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeConversationList.h"

using namespace GenOnlineRealtime;

namespace
{

Group MakeGroup(int64_t id, const char* kind, const char* name, std::vector<int64_t> members)
{
	Group group;
	group.id = id;
	group.owner_id = 1;
	group.created_at = "2026-01-01T00:00:00Z";
	group.kind = std::string(kind);
	if (name != nullptr)
	{
		group.name.isNull = false;
		group.name.value = name;
	}
	for (int64_t member : members)
	{
		Member m;
		m.id = member;
		m.name = "P" + std::to_string(member);
		group.members.push_back(m);
	}
	return group;
}

ConversationDmInput MakeDm(int64_t peer, const char* name, const char* activity, int unread = 0)
{
	ConversationDmInput dm;
	dm.peer = peer;
	dm.name = name;
	dm.lastActivity = activity;
	dm.unread = unread;
	return dm;
}

ConversationGroupInput MakeGroupInput(const Group& group, const char* activity, int unread = 0)
{
	ConversationGroupInput input;
	input.group = group;
	input.lastActivity = activity;
	input.unread = unread;
	return input;
}

} // namespace

TEST(GenOnlineConversationList, MergesEveryKindNewestFirst)
{
	ConversationInputs inputs;
	inputs.self = 1;
	inputs.dms.push_back(MakeDm(5, "Echo", "2026-12-01T10:00:00Z"));
	inputs.groups.push_back(MakeGroupInput(MakeGroup(7, "clan", "Wolves", { 1, 2 }), "2026-12-02T10:00:00Z", 3));
	inputs.groups.push_back(MakeGroupInput(MakeGroup(8, "staff", "Staff", { 1 }), "2026-11-30T10:00:00Z"));
	inputs.groups.push_back(MakeGroupInput(MakeGroup(9, "chat", nullptr, { 1, 2, 3 }), "2026-12-01T12:00:00Z"));

	const std::vector<ConversationEntry> list = BuildConversationList(inputs, {});

	ASSERT_EQ(list.size(), 4u);
	EXPECT_EQ(list[0].kind, ConversationKind::Clan);
	EXPECT_EQ(list[0].key, GroupConversationKey(7));
	EXPECT_EQ(list[0].unread, 3);
	EXPECT_EQ(list[1].kind, ConversationKind::Group);
	EXPECT_EQ(list[1].name, "P2, P3");
	EXPECT_EQ(list[2].kind, ConversationKind::Dm);
	EXPECT_EQ(list[2].key, 5);
	EXPECT_EQ(list[3].kind, ConversationKind::Staff);
}

TEST(GenOnlineConversationList, EmptyActivitySortsLastAndTiesUseUnreadThenName)
{
	ConversationInputs inputs;
	inputs.self = 1;
	inputs.dms.push_back(MakeDm(2, "Zulu", "2026-12-01T10:00:00Z"));
	inputs.dms.push_back(MakeDm(3, "Alpha", "2026-12-01T10:00:00Z"));
	inputs.dms.push_back(MakeDm(4, "Busy", "2026-12-01T10:00:00Z", 2));
	inputs.dms.push_back(MakeDm(5, "Never", ""));

	const std::vector<ConversationEntry> list = BuildConversationList(inputs, {});

	ASSERT_EQ(list.size(), 4u);
	EXPECT_EQ(list[0].name, "Busy");
	EXPECT_EQ(list[1].name, "Alpha");
	EXPECT_EQ(list[2].name, "Zulu");
	EXPECT_EQ(list[3].name, "Never");
}

TEST(GenOnlineConversationList, MatchDimsDmsAndGroupsOfMatchUsersOnly)
{
	ConversationInputs inputs;
	inputs.self = 1;
	inputs.matchInProgress = true;
	inputs.dms.push_back(MakeDm(2, "InMatch", "2026-12-01T10:00:00Z"));
	inputs.dms.push_back(MakeDm(3, "Outside", "2026-12-01T09:00:00Z"));
	inputs.groups.push_back(MakeGroupInput(MakeGroup(7, "chat", "With2", { 1, 2 }), "2026-12-01T08:00:00Z"));
	inputs.groups.push_back(MakeGroupInput(MakeGroup(8, "chat", "Without", { 1, 3 }), "2026-12-01T07:00:00Z"));

	const std::vector<ConversationEntry> list = BuildConversationList(inputs, { 1, 2 });

	ASSERT_EQ(list.size(), 4u);
	EXPECT_TRUE(list[0].blockedInMatch);
	EXPECT_EQ(list[0].status, CONVERSATION_STATUS_IN_MATCH);
	EXPECT_FALSE(list[1].blockedInMatch);
	EXPECT_TRUE(list[2].blockedInMatch);
	EXPECT_FALSE(list[3].blockedInMatch);
}

TEST(GenOnlineConversationList, NothingIsBlockedWithoutARunningMatch)
{
	ConversationInputs inputs;
	inputs.self = 1;
	inputs.dms.push_back(MakeDm(2, "Friend", "2026-12-01T10:00:00Z"));

	const std::vector<ConversationEntry> list = BuildConversationList(inputs, { 2 });

	ASSERT_EQ(list.size(), 1u);
	EXPECT_FALSE(list[0].blockedInMatch);
}

TEST(GenOnlineConversationList, GroupWithoutMessagesUsesItsCreationTime)
{
	ConversationInputs inputs;
	inputs.self = 1;
	inputs.dms.push_back(MakeDm(2, "Old", "2025-01-01T00:00:00Z"));
	inputs.groups.push_back(MakeGroupInput(MakeGroup(7, "chat", "New", { 1, 2 }), ""));

	const std::vector<ConversationEntry> list = BuildConversationList(inputs, {});

	EXPECT_EQ(list[0].name, "New");
}
