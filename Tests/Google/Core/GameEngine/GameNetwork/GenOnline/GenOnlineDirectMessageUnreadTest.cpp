#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeDirectMessages.h"

using namespace GenOnlineRealtime;

namespace
{
	Conversation SnapshotConversation(int64_t peer, int unread)
	{
		Conversation conversation;
		conversation.channel_id = DirectMessageChannel(peer);
		conversation.unread = unread;
		return conversation;
	}
}

TEST(GenOnlineDirectMessageUnread, UnreadConversationsWithoutATabGetOne)
{
	ConversationsEvent event;
	event.conversations = { SnapshotConversation(5, 2), SnapshotConversation(6, 0), SnapshotConversation(7, 1) };
	Conversation group;
	group.channel_id = "group:3";
	group.unread = 4;
	event.conversations.push_back(group);
	DirectMessageUnread unread;
	unread.ApplySnapshot(event);

	EXPECT_EQ(UnreadPeersWithoutTab(unread, {}), (std::vector<int64_t>{ 5, 7 }));
	EXPECT_EQ(UnreadPeersWithoutTab(unread, { 7 }), (std::vector<int64_t>{ 5 }));
	EXPECT_TRUE(UnreadPeersWithoutTab(unread, { 5, 7 }).empty());

	unread.Clear(5);
	EXPECT_EQ(UnreadPeersWithoutTab(unread, {}), (std::vector<int64_t>{ 7 }));
}
