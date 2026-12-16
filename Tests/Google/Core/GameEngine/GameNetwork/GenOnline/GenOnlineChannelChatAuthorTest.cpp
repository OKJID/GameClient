#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeChannelChat.h"

using namespace GenOnlineRealtime;

namespace
{
	ChatMessage Message(const std::string& id, int64_t author)
	{
		ChatMessage message;
		message.id = id;
		message.channel_id = "channel:1";
		message.type = "chat";
		message.author.id = author;
		return message;
	}

	int64_t AuthorOf(const ChannelChatLog& log, uint32_t key)
	{
		std::string messageID;
		int64_t author = 0;
		return log.MessageOf(key, messageID, author) ? author : -1;
	}
}

TEST(GenOnlineChannelChatAuthor, HistoryLinesKeepTheirOwnAuthors)
{
	ChannelChatLog log;
	log.Start("channel:1");
	ChannelHistoryEvent history;
	history.channel_id = "channel:1";
	history.messages = { Message("1", 11), Message("2", 22), Message("3", 11) };
	const ChannelChatUpdate update = log.AddHistory(history);
	ASSERT_EQ(update.shown.size(), 3u);
	EXPECT_EQ(AuthorOf(log, update.shown[0].key), 11);
	EXPECT_EQ(AuthorOf(log, update.shown[1].key), 22);
	EXPECT_EQ(AuthorOf(log, update.shown[2].key), 11);
}

TEST(GenOnlineChannelChatAuthor, LiveLineAfterTheHistoryKeepsItsAuthor)
{
	ChannelChatLog log;
	log.Start("channel:1");
	ChannelHistoryEvent history;
	history.channel_id = "channel:1";
	history.messages = { Message("1", 11) };
	log.AddHistory(history);
	const std::vector<ChannelChatLine> lines = log.AddLive(Message("2", 22));
	ASSERT_EQ(lines.size(), 1u);
	EXPECT_EQ(AuthorOf(log, lines[0].key), 22);
}

TEST(GenOnlineChannelChatAuthor, UnknownLineHasNoAuthor)
{
	ChannelChatLog log;
	log.Start("channel:1");
	EXPECT_EQ(AuthorOf(log, 0), -1);
	EXPECT_EQ(AuthorOf(log, 999), -1);
}

TEST(GenOnlineChannelChatAuthor, DeletedMessageKeepsItsLineAsAPlaceholder)
{
	ChannelChatLog log;
	log.Start("channel:1");
	ChannelHistoryEvent history;
	history.channel_id = "channel:1";
	ChatMessage shown = Message("1", 11);
	shown.content = "secret";
	shown.created_at = "2026-12-03T19:50:00Z";
	history.messages = { shown };
	const ChannelChatUpdate first = log.AddHistory(history);
	ASSERT_EQ(first.shown.size(), 1u);

	const std::optional<ChannelChatLine> deleted = log.Remove("channel:1", "1");
	ASSERT_TRUE(deleted.has_value());
	EXPECT_EQ(deleted->key, first.shown[0].key);
	EXPECT_TRUE(deleted->message.IsDeleted());
	EXPECT_EQ(deleted->message.author.id, 11);
	EXPECT_EQ(deleted->message.created_at, "2026-12-03T19:50:00Z");
	EXPECT_TRUE(deleted->message.content.empty());
	// The line has no message any more, so its context menu offers nothing.
	EXPECT_EQ(AuthorOf(log, first.shown[0].key), -1);
	EXPECT_FALSE(log.Remove("channel:1", "1").has_value());
}

TEST(GenOnlineChannelChatAuthor, TombstoneInHistoryTurnsAShownLineIntoAPlaceholder)
{
	ChannelChatLog log;
	log.Start("channel:1");
	ChannelHistoryEvent history;
	history.channel_id = "channel:1";
	history.messages = { Message("1", 11) };
	const ChannelChatUpdate first = log.AddHistory(history);
	ASSERT_EQ(first.shown.size(), 1u);

	log.Start("channel:1");
	ChatMessage tombstone;
	tombstone.id = "1";
	tombstone.channel_id = "channel:1";
	tombstone.deleted = true;
	ChatMessage unseen = tombstone;
	unseen.id = "2";
	history.messages = { tombstone, unseen };
	const ChannelChatUpdate second = log.AddHistory(history);
	EXPECT_TRUE(second.shown.empty());
	ASSERT_EQ(second.deleted.size(), 1u);
	EXPECT_EQ(second.deleted[0].key, first.shown[0].key);
	EXPECT_EQ(second.deleted[0].message.author.id, 11);
}

TEST(GenOnlineChannelChatAuthor, ATranslationReplacesTheShownLineOfItsMessageAndKeepsItsAuthor)
{
	ChannelChatLog log;
	log.Start("channel:1");
	ChannelHistoryEvent history;
	history.channel_id = "channel:1";
	log.AddHistory(history);
	const std::vector<ChannelChatLine> lines = log.AddLive(Message("7", 22));
	ASSERT_EQ(lines.size(), 1u);

	const std::optional<ChannelChatLine> translated = log.Translated("channel:1", "7", "[FR] Hello");
	ASSERT_TRUE(translated.has_value());
	EXPECT_EQ(translated->key, lines[0].key);
	EXPECT_TRUE(translated->translated);
	EXPECT_EQ(translated->message.content, "[FR] Hello");
	EXPECT_EQ(translated->message.author.id, 22);

	EXPECT_FALSE(log.Translated("channel:2", "7", "[FR] Hello").has_value());
	EXPECT_FALSE(log.Translated("channel:1", "8", "[FR] Hello").has_value());
	log.Remove("channel:1", "7");
	EXPECT_FALSE(log.Translated("channel:1", "7", "[FR] Hello").has_value());
}
