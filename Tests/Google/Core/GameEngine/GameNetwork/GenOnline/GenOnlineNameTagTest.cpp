#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeBadges.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeNameTag.h"

#include <string>

using namespace GenOnlineRealtime;

TEST(GenOnlineNameTag, MemberReadsTheTag)
{
	Member member = nlohmann::json::parse("{\"id\":7,\"name\":\"Alpha\",\"tag\":\"0042\",\"badges\":[]}").get<Member>();
	EXPECT_EQ(member.tag, std::optional<std::string>("0042"));
	EXPECT_EQ(NameTagSuffix(member.tag), "#0042");

	Member untagged = nlohmann::json::parse("{\"id\":7,\"name\":\"Alpha\",\"badges\":[]}").get<Member>();
	EXPECT_FALSE(untagged.tag.has_value());
	EXPECT_EQ(NameTagSuffix(untagged.tag), "");
}

TEST(GenOnlineNameTag, SplitsTypedNameAndTag)
{
	EXPECT_EQ(SplitNameTag("Alpha#0042").name, "Alpha");
	EXPECT_EQ(SplitNameTag("Alpha#0042").tag, "0042");
	EXPECT_EQ(SplitNameTag("Alpha#42").tag, "0042");
	EXPECT_EQ(SplitNameTag("Alpha").name, "Alpha");
	EXPECT_EQ(SplitNameTag("Alpha").tag, "");
	// Text after the last '#' that is no tag stays part of the name.
	EXPECT_EQ(SplitNameTag("Al#pha").name, "Al#pha");
	EXPECT_EQ(SplitNameTag("Alpha#").name, "Alpha#");
	EXPECT_EQ(SplitNameTag("Alpha#12345").tag, "");
}

TEST(GenOnlineNameTag, TypedTagMustMatch)
{
	EXPECT_TRUE(MatchesTypedTag(std::string("0042"), "0042"));
	EXPECT_FALSE(MatchesTypedTag(std::string("0043"), "0042"));
	EXPECT_FALSE(MatchesTypedTag(std::nullopt, "0042"));
	EXPECT_TRUE(MatchesTypedTag(std::nullopt, ""));
}

TEST(GenOnlineNameTag, RolePrefixComesBeforeTheNameAndTheTagAfter)
{
	EXPECT_EQ(NameWithTag("GM", std::string()), "[GM] ");
	EXPECT_EQ(NameWithTag("GM", "ArcticDolphin") + NameTagSuffix(std::string("5100")), "[GM] ArcticDolphin#5100");
	EXPECT_EQ(NameWithTag(std::string(), "ArcticDolphin") + NameTagSuffix(std::nullopt), "ArcticDolphin");
}
