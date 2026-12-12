#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

using namespace GenOnlineRealtime;

namespace
{
std::string Members(int first, int count)
{
	std::string list = "[";
	for (int i = 0; i < count; ++i)
	{
		list += std::string(i == 0 ? "" : ",") + "{\"id\":" + std::to_string(first + i) + ",\"name\":\"p\",\"badges\":[]}";
	}
	return list + "]";
}

FriendsEvent Friends(const std::string& outgoing, const std::string& blocked, const std::string& tail)
{
	return nlohmann::json::parse("{\"friends\":[],\"incoming\":[],\"outgoing\":" + outgoing + ",\"blocked\":" + blocked + tail + "}").get<FriendsEvent>();
}
}

// A service without parts sends the whole snapshot in one event.
TEST(GenOnlineSnapshotParts, AnEventWithoutPartFieldsIsTheWholeSnapshot)
{
	SnapshotJoiner<FriendsEvent> joiner;
	const FriendsEvent* whole = joiner.Offer(Friends(Members(1, 2), Members(10, 3), ""));
	ASSERT_NE(whole, nullptr);
	EXPECT_EQ(whole->outgoing.size(), 2u);
	EXPECT_EQ(whole->blocked.size(), 3u);
}

TEST(GenOnlineSnapshotParts, PartsJoinInOrderAndOnlyTheLastOneCompletes)
{
	SnapshotJoiner<FriendsEvent> joiner;
	EXPECT_EQ(joiner.Offer(Friends(Members(1, 100), "[]", ",\"more\":true")), nullptr);
	EXPECT_EQ(joiner.Offer(Friends(Members(101, 60), Members(500, 40), ",\"part\":1,\"more\":true")), nullptr);
	const FriendsEvent* whole = joiner.Offer(Friends("[]", Members(540, 7), ",\"part\":2"));
	ASSERT_NE(whole, nullptr);
	ASSERT_EQ(whole->outgoing.size(), 160u);
	EXPECT_EQ(whole->outgoing.back().id, 160);
	ASSERT_EQ(whole->blocked.size(), 47u);
	EXPECT_EQ(whole->blocked.front().id, 500);
	EXPECT_EQ(whole->blocked.back().id, 546);
}

// A reconnect during a snapshot starts the next one at part 0.
TEST(GenOnlineSnapshotParts, ANewFirstPartDropsTheUnfinishedSnapshot)
{
	SnapshotJoiner<FriendsEvent> joiner;
	EXPECT_EQ(joiner.Offer(Friends(Members(1, 100), "[]", ",\"more\":true")), nullptr);
	const FriendsEvent* whole = joiner.Offer(Friends(Members(1, 5), "[]", ""));
	ASSERT_NE(whole, nullptr);
	EXPECT_EQ(whole->outgoing.size(), 5u);
}

// A snapshot with a missing part is not shown, since it would list fewer players than the service holds.
TEST(GenOnlineSnapshotParts, AMissingPartDropsTheSnapshot)
{
	SnapshotJoiner<FriendsEvent> joiner;
	EXPECT_EQ(joiner.Offer(Friends(Members(1, 100), "[]", ",\"more\":true")), nullptr);
	EXPECT_EQ(joiner.Offer(Friends(Members(201, 100), "[]", ",\"part\":2,\"more\":true")), nullptr);
	EXPECT_EQ(joiner.Offer(Friends(Members(301, 5), "[]", ",\"part\":3")), nullptr);
}

TEST(GenOnlineSnapshotParts, ConversationsAndChannelMembersJoinToo)
{
	SnapshotJoiner<ConversationsEvent> conversations;
	EXPECT_EQ(conversations.Offer(nlohmann::json::parse("{\"conversations\":[],\"groups\":[],\"more\":true}").get<ConversationsEvent>()), nullptr);
	const ConversationsEvent* joined = conversations.Offer(nlohmann::json::parse("{\"conversations\":[],\"groups\":[],\"invites\":[],\"part\":1}").get<ConversationsEvent>());
	ASSERT_NE(joined, nullptr);
	EXPECT_TRUE(joined->invites.has_value());

	SnapshotJoiner<ChannelMembersEvent> members;
	EXPECT_EQ(members.Offer(nlohmann::json::parse("{\"channel_id\":3,\"members\":" + Members(1, 100) + ",\"more\":true}").get<ChannelMembersEvent>()), nullptr);
	const ChannelMembersEvent* channel = members.Offer(nlohmann::json::parse("{\"channel_id\":3,\"members\":" + Members(101, 4) + ",\"part\":1}").get<ChannelMembersEvent>());
	ASSERT_NE(channel, nullptr);
	EXPECT_EQ(channel->channel_id, 3);
	EXPECT_EQ(channel->members.size(), 104u);
}
