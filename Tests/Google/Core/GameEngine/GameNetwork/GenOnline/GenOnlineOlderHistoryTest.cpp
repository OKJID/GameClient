#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeChannelChat.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeDirectMessages.h"

using namespace GenOnlineRealtime;

namespace
{
	ChatMessage Message(const std::string& id, const std::string& channel)
	{
		ChatMessage message;
		message.id = id;
		message.channel_id = channel;
		message.type = "chat";
		message.author.id = 11;
		return message;
	}

	ChannelHistoryEvent History(const std::string& channel, std::vector<std::string> ids, bool hasMore)
	{
		ChannelHistoryEvent history;
		history.channel_id = channel;
		history.has_more = hasMore;
		for (const std::string& id : ids)
		{
			history.messages.push_back(Message(id, channel));
		}
		return history;
	}

	GetHistoryResult PageResult(const std::string& channel, std::vector<std::string> ids, bool hasMore)
	{
		const ChannelHistoryEvent history = History(channel, ids, hasMore);
		GetHistoryResult result;
		result.messages = history.messages;
		result.has_more = history.has_more;
		return result;
	}
}

TEST(GenOnlineOlderHistory, ChannelOlderPageMergesAboveAndDropsDuplicates)
{
	ChannelChatLog log;
	log.Start("channel:1");
	log.AddHistory(History("channel:1", { "3", "4", "5" }, true));
	ASSERT_TRUE(log.CanLoadOlder());

	const std::optional<GetHistoryRequest> request = log.BeginOlder();
	ASSERT_TRUE(request.has_value());
	EXPECT_EQ(request->channel_id, "channel:1");
	ASSERT_TRUE(request->before.has_value());
	EXPECT_EQ(*request->before, "3");
	EXPECT_EQ(request->limit, ChannelChatLog::OLDER_PAGE);
	EXPECT_FALSE(log.BeginOlder().has_value());

	const ChannelChatUpdate update = log.AddOlder(History("channel:1", { "1", "2", "3" }, true));
	ASSERT_EQ(update.shown.size(), 2u);
	EXPECT_EQ(update.shown[0].message.id, "1");
	EXPECT_EQ(update.shown[0].olderRow, 0);
	EXPECT_EQ(update.shown[1].message.id, "2");
	EXPECT_EQ(update.shown[1].olderRow, 1);
	EXPECT_FALSE(update.shown[0].live);

	const std::optional<GetHistoryRequest> next = log.BeginOlder();
	ASSERT_TRUE(next.has_value());
	EXPECT_EQ(*next->before, "1");
}

TEST(GenOnlineOlderHistory, ChannelStopsWhenTheServiceHasNoMore)
{
	ChannelChatLog log;
	log.Start("channel:1");
	log.AddHistory(History("channel:1", { "3", "4" }, true));
	ASSERT_TRUE(log.BeginOlder().has_value());
	log.AddOlder(History("channel:1", { "1", "2" }, false));
	EXPECT_FALSE(log.CanLoadOlder());
}

TEST(GenOnlineOlderHistory, ChannelWithoutMoreHistoryNeverAsks)
{
	ChannelChatLog log;
	log.Start("channel:1");
	log.AddHistory(History("channel:1", { "3" }, false));
	EXPECT_FALSE(log.BeginOlder().has_value());
}

TEST(GenOnlineOlderHistory, ChannelFailedRequestWaitsForTheNextHistory)
{
	ChannelChatLog log;
	log.Start("channel:1");
	log.AddHistory(History("channel:1", { "3", "4" }, true));
	ASSERT_TRUE(log.BeginOlder().has_value());
	log.OlderFailed();
	EXPECT_FALSE(log.CanLoadOlder());
	log.AddHistory(History("channel:1", { "4", "5" }, true));
	EXPECT_TRUE(log.CanLoadOlder());
	// A repeated history keeps the start of the older pages.
	EXPECT_EQ(*log.BeginOlder()->before, "3");
}

TEST(GenOnlineOlderHistory, ChannelOlderPageOfAnotherChannelIsIgnored)
{
	ChannelChatLog log;
	log.Start("channel:1");
	log.AddHistory(History("channel:1", { "3" }, true));
	ASSERT_TRUE(log.BeginOlder().has_value());
	log.Start("channel:2");
	EXPECT_TRUE(log.AddOlder(History("channel:1", { "1", "2" }, true)).shown.empty());
}

TEST(GenOnlineOlderHistory, ConversationOlderPageGoesAboveTheLines)
{
	DirectConversation conversation("dm:1");
	EXPECT_FALSE(conversation.CanLoadOlder());
	conversation.AddHistory(PageResult("dm:1", { "3", "4", "5" }, true));
	ASSERT_TRUE(conversation.CanLoadOlder());

	const std::optional<GetHistoryRequest> request = conversation.BeginOlder();
	ASSERT_TRUE(request.has_value());
	EXPECT_EQ(request->channel_id, "dm:1");
	EXPECT_EQ(*request->before, "3");

	EXPECT_EQ(conversation.AddOlder(PageResult("dm:1", { "1", "2", "3" }, false)), 2u);
	const std::vector<DirectChatLine>& lines = conversation.Lines();
	ASSERT_EQ(lines.size(), 5u);
	for (size_t i = 0; i < lines.size(); ++i)
	{
		EXPECT_EQ(lines[i].message.id, std::to_string(i + 1));
	}
	EXPECT_FALSE(conversation.CanLoadOlder());
}
