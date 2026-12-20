#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineChatFilter.h"

using GenOnlineChatFilter::FiltersLine;
using GenOnlineChatFilter::Level;
using GenOnlineChatFilter::LevelFromSettings;
using GenOnlineChatFilter::UsesRetailWords;

namespace
{
	Level FromChat(const char* chat)
	{
		return LevelFromSettings(nlohmann::json::parse(std::string(R"({"chat": )") + chat + "}"));
	}
}

TEST(GenOnlineChatFilter, StandardWhenTheKeyIsMissing)
{
	EXPECT_EQ(LevelFromSettings(nlohmann::json::object()), Level::Standard);
	EXPECT_EQ(FromChat("{}"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"duration_seconds_until_fade_out": 30})"), Level::Standard);
}

TEST(GenOnlineChatFilter, ReadsTheFourLevels)
{
	EXPECT_EQ(FromChat(R"({"filter_level": "off"})"), Level::Off);
	EXPECT_EQ(FromChat(R"({"filter_level": "extreme"})"), Level::Extreme);
	EXPECT_EQ(FromChat(R"({"filter_level": "standard"})"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"filter_level": "strict"})"), Level::Strict);
}

TEST(GenOnlineChatFilter, AnInvalidValueGivesStandard)
{
	EXPECT_EQ(FromChat(R"({"filter_level": "loud"})"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"filter_level": "Strict"})"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"filter_level": ""})"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"filter_level": true})"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"filter_level": 0})"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"filter_level": null})"), Level::Standard);
	EXPECT_EQ(FromChat("true"), Level::Standard);
	EXPECT_EQ(FromChat(R"(["off"])"), Level::Standard);
	EXPECT_EQ(LevelFromSettings(nlohmann::json::parse(R"({"filter_level": "off"})")), Level::Standard);
}

TEST(GenOnlineChatFilter, TheOldInboundKeyIsNotRead)
{
	EXPECT_EQ(FromChat(R"({"filter_inbound": false})"), Level::Standard);
	EXPECT_EQ(FromChat(R"({"filter_inbound": true})"), Level::Standard);
}

TEST(GenOnlineChatFilter, LevelNamesReadBack)
{
	for (const Level level : { Level::Off, Level::Extreme, Level::Standard, Level::Strict })
	{
		Level read = Level::Standard;
		EXPECT_TRUE(GenOnlineChatFilterList::ReadLevel(GenOnlineChatFilterList::LevelName(level), read, true));
		EXPECT_EQ(read, level);
	}
	Level read = Level::Strict;
	EXPECT_FALSE(GenOnlineChatFilterList::ReadLevel("off", read, false));
	EXPECT_EQ(read, Level::Strict);
}

TEST(GenOnlineChatFilter, FiltersOnlyTextOfOtherPlayersUnlessOff)
{
	EXPECT_TRUE(FiltersLine(Level::Extreme, false));
	EXPECT_TRUE(FiltersLine(Level::Standard, false));
	EXPECT_TRUE(FiltersLine(Level::Strict, false));
	EXPECT_FALSE(FiltersLine(Level::Standard, true));
	EXPECT_FALSE(FiltersLine(Level::Off, false));
	EXPECT_FALSE(FiltersLine(Level::Off, true));
}

TEST(GenOnlineChatFilter, RetailWordsStandInAtStandardAndStrictBeforeAnyServiceList)
{
	EXPECT_TRUE(UsesRetailWords(Level::Standard, false));
	EXPECT_TRUE(UsesRetailWords(Level::Strict, false));
	EXPECT_FALSE(UsesRetailWords(Level::Extreme, false));
	EXPECT_FALSE(UsesRetailWords(Level::Off, false));
	EXPECT_FALSE(UsesRetailWords(Level::Standard, true));
	EXPECT_FALSE(UsesRetailWords(Level::Strict, true));
}
