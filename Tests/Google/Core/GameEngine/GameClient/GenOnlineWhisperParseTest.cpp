#include <gtest/gtest.h>

#include "GameClient/GUI/ChatCompletionSets.h"

namespace
{
struct Parsed
{
	bool ok;
	std::wstring command;
	std::wstring name;
	std::wstring body;
};

Parsed Parse(const std::wstring& text)
{
	Parsed parsed;
	parsed.ok = ParseWhisperCommand(text, parsed.command, parsed.name, parsed.body);
	return parsed;
}
}

TEST(GenOnlineWhisperParse, WhisperWithNameAndText)
{
	const Parsed parsed = Parse(L"/w Alice hello there");
	EXPECT_TRUE(parsed.ok);
	EXPECT_EQ(parsed.command, L"w");
	EXPECT_EQ(parsed.name, L"Alice");
	EXPECT_EQ(parsed.body, L"hello there");
}

TEST(GenOnlineWhisperParse, WhisperWithNameOnly)
{
	for (const wchar_t* text : { L"/w Alice", L"/w Alice ", L"/w Alice   " })
	{
		const Parsed parsed = Parse(text);
		EXPECT_TRUE(parsed.ok);
		EXPECT_EQ(parsed.command, L"w");
		EXPECT_EQ(parsed.name, L"Alice");
		EXPECT_TRUE(parsed.body.empty());
	}
}

TEST(GenOnlineWhisperParse, WhisperWithoutNameHasNoName)
{
	const Parsed parsed = Parse(L"/w");
	EXPECT_TRUE(parsed.ok);
	EXPECT_EQ(parsed.command, L"w");
	EXPECT_TRUE(parsed.name.empty());
	EXPECT_TRUE(parsed.body.empty());
}

TEST(GenOnlineWhisperParse, ReplyWithAndWithoutText)
{
	Parsed parsed = Parse(L"/r on my way");
	EXPECT_TRUE(parsed.ok);
	EXPECT_EQ(parsed.command, L"r");
	EXPECT_TRUE(parsed.name.empty());
	EXPECT_EQ(parsed.body, L"on my way");

	parsed = Parse(L"/r");
	EXPECT_TRUE(parsed.ok);
	EXPECT_EQ(parsed.command, L"r");
	EXPECT_TRUE(parsed.body.empty());
}

TEST(GenOnlineWhisperParse, ExtraSpacesAreSkipped)
{
	const Parsed parsed = Parse(L"/w   Alice    hello   there  ");
	EXPECT_TRUE(parsed.ok);
	EXPECT_EQ(parsed.name, L"Alice");
	EXPECT_EQ(parsed.body, L"hello   there");
}

TEST(GenOnlineWhisperParse, CommandIsCaseInsensitive)
{
	const Parsed parsed = Parse(L"/W Alice hi");
	EXPECT_TRUE(parsed.ok);
	EXPECT_EQ(parsed.command, L"w");
	EXPECT_EQ(parsed.name, L"Alice");
	EXPECT_EQ(parsed.body, L"hi");
	EXPECT_TRUE(Parse(L"/R hi").ok);
}

TEST(GenOnlineWhisperParse, OtherTextIsNotAWhisper)
{
	EXPECT_FALSE(Parse(L"").ok);
	EXPECT_FALSE(Parse(L"hello").ok);
	EXPECT_FALSE(Parse(L"w Alice hi").ok);
	EXPECT_FALSE(Parse(L"/host").ok);
	EXPECT_FALSE(Parse(L"/we Alice hi").ok);
	EXPECT_FALSE(Parse(L"/ w Alice").ok);
}
