#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeChatTranslations.h"

using namespace GenOnlineRealtime;

namespace
{
	MessageTranslationEvent Translation(const std::string& channelID, const std::string& messageID, int64_t authorID, const std::string& content, const std::string& english)
	{
		MessageTranslationEvent event;
		event.channel_id = channelID;
		event.message_id = messageID;
		event.author_id = authorID;
		event.content = content;
		event.language = "fr";
		event.translation = english;
		return event;
	}
}

TEST(GenOnlineChatTranslations, ARoomOrLobbyLineIsFoundByItsMessageID)
{
	ChatTranslationStore store;
	store.Add(Translation("channel:5", "41", 300, "Bonjour", "Hello"));
	store.Add(Translation("lobby:12", "42", 300, "Merci", "Thanks"));

	ASSERT_NE(store.ForMessage("41"), nullptr);
	EXPECT_EQ(*store.ForMessage("41"), "Hello");
	EXPECT_EQ(*store.ForMessage("42"), "Thanks");
	EXPECT_EQ(store.ForMessage("43"), nullptr);
}

TEST(GenOnlineChatTranslations, AMatchLineIsFoundByItsAuthorAndTrimmedText)
{
	ChatTranslationStore store;
	store.Add(Translation("match:9", "77", 300, "Bien joué", "Well played"));

	ASSERT_NE(store.ForMatchLine(300, "  Bien joué "), nullptr);
	EXPECT_EQ(*store.ForMatchLine(300, "Bien joué"), "Well played");
	EXPECT_EQ(store.ForMatchLine(301, "Bien joué"), nullptr);
	EXPECT_EQ(store.ForMessage("77"), nullptr);
}

TEST(GenOnlineChatTranslations, KeepsOnlyTheNewestAndForgetsOnClear)
{
	ChatTranslationStore store;
	for (size_t i = 0; i <= ChatTranslationStore::MAX_KEPT; ++i)
	{
		store.Add(Translation("channel:5", std::to_string(i), 300, "Bonjour", "Hello"));
	}
	EXPECT_EQ(store.ForMessage("0"), nullptr);
	EXPECT_NE(store.ForMessage(std::to_string(ChatTranslationStore::MAX_KEPT)), nullptr);

	store.Add(Translation("channel:5", "x", 300, "Bonjour", ""));
	EXPECT_EQ(store.ForMessage("x"), nullptr);

	store.Clear();
	EXPECT_EQ(store.ForMessage(std::to_string(ChatTranslationStore::MAX_KEPT)), nullptr);
}
