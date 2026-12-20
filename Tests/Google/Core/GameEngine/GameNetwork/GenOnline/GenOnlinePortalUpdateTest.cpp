#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeChannelChat.h"

using namespace GenOnlineRealtime;

TEST(GenOnlinePortalUpdate, MotdUpdateCarriesTheFormattedMessage)
{
	const MotdUpdateEvent event = nlohmann::json::parse(R"({"motd": "\\FFFF0000Welcome\n12 players online"})").get<MotdUpdateEvent>();
	ASSERT_TRUE(event.motd.has_value());
	EXPECT_EQ(*event.motd, "\\FFFF0000Welcome\n12 players online");
	EXPECT_STREQ(MotdUpdateEvent::EVENT, "MotdUpdate");
}

TEST(GenOnlinePortalUpdate, MotdUpdateWithoutMotdClearsTheMessage)
{
	EXPECT_FALSE(nlohmann::json::parse("{}").get<MotdUpdateEvent>().motd.has_value());
	EXPECT_FALSE(nlohmann::json::parse(R"({"motd": null})").get<MotdUpdateEvent>().motd.has_value());
}

TEST(GenOnlinePortalUpdate, ChannelsUpdateKeepsTheOrderOfTheService)
{
	const ChannelsUpdateEvent event = nlohmann::json::parse(R"({"channels": [
		{"id": 0, "name": "Lobby", "parent_id": null, "show_all_matches": true},
		{"id": 4, "name": "Lobby 1", "parent_id": 0, "show_all_matches": false},
		{"id": 2, "name": "Ranked", "show_all_matches": false}
	]})").get<ChannelsUpdateEvent>();
	EXPECT_STREQ(ChannelsUpdateEvent::EVENT, "ChannelsUpdate");
	ASSERT_EQ(event.channels.size(), 3u);
	EXPECT_EQ(event.channels[0].id, 0);
	EXPECT_TRUE(event.channels[0].parent_id.isNull);
	EXPECT_TRUE(event.channels[0].show_all_matches);
	EXPECT_EQ(event.channels[1].name, "Lobby 1");
	EXPECT_FALSE(event.channels[1].parent_id.isNull);
	EXPECT_EQ(event.channels[1].parent_id.value, 0);
	EXPECT_EQ(event.channels[2].id, 2);
	EXPECT_TRUE(event.channels[2].parent_id.isNull);
}

TEST(GenOnlinePortalUpdate, ChannelIndexFindsAKeptRoomAndMissesAGoneRoom)
{
	const ChannelsUpdateEvent event = nlohmann::json::parse(R"({"channels": [
		{"id": 0, "name": "Lobby", "parent_id": null, "show_all_matches": true},
		{"id": 4, "name": "Lobby 1", "parent_id": 0, "show_all_matches": false}
	]})").get<ChannelsUpdateEvent>();
	EXPECT_EQ(ChannelIndex(event.channels, 0), 0);
	EXPECT_EQ(ChannelIndex(event.channels, 4), 1);
	EXPECT_EQ(ChannelIndex(event.channels, 7), -1);
	EXPECT_EQ(ChannelIndex({}, 0), -1);
}

TEST(GenOnlinePortalUpdate, FetchedHistoryShowsLikeTheHistoryOfAJoin)
{
	const GetHistoryResult result = nlohmann::json::parse(R"({"messages": [
		{"id": "m1", "channel_id": "channel:4", "created_at": "2026-11-28T10:00:00Z", "type": "chat", "author": {"id": 9, "name": "Alpha", "badges": []}, "content": "one"},
		{"id": "m2", "channel_id": "channel:4", "created_at": "2026-11-28T10:01:00Z", "type": "chat", "author": {"id": 9, "name": "Alpha", "badges": []}, "content": "two"}
	], "has_more": true})").get<GetHistoryResult>();

	ChannelChatLog log;
	log.Start("channel:4");
	const ChannelHistoryEvent history = HistoryOf("channel:4", result);
	EXPECT_EQ(history.channel_id, "channel:4");
	EXPECT_TRUE(history.has_more);
	const ChannelChatUpdate update = log.AddHistory(history);
	ASSERT_EQ(update.shown.size(), 2u);
	EXPECT_EQ(update.shown[0].message.content, "one");
	EXPECT_EQ(update.shown[1].message.content, "two");
	EXPECT_FALSE(log.IsAwaitingHistory());
	EXPECT_GT(CHANNEL_HISTORY_LIMIT, 0);
}
