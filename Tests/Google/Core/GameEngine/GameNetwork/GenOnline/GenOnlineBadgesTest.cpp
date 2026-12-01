#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeBadges.h"

using namespace GenOnlineRealtime;

namespace
{
BadgeMap Definitions()
{
	BadgeMap map;
	map["owner"].text = "";
	map["owner"].color = "#ff0000";
	map["admin"].text = "ADM";
	map["admin"].color = "#00FF00";
	map["mod"].text = "MOD";
	map["mod"].color = "red";
	return map;
}
}

TEST(GenOnlineBadges, TagComesFromTheFirstBadgeWithText)
{
	EXPECT_EQ(FirstBadgeTag(Definitions(), { "owner", "admin", "mod" }), "ADM");
	EXPECT_EQ(FirstBadgeTag(Definitions(), { "mod", "admin" }), "MOD");
}

TEST(GenOnlineBadges, ColourComesFromTheFirstValidColour)
{
	int color = 0;
	ASSERT_TRUE(FirstBadgeColor(Definitions(), { "mod", "admin" }, color));
	EXPECT_EQ(color, static_cast<int>(0xFF00FF00u));
	ASSERT_TRUE(FirstBadgeColor(Definitions(), { "owner", "admin" }, color));
	EXPECT_EQ(color, static_cast<int>(0xFFFF0000u));
}

TEST(GenOnlineBadges, UnknownIdsAreSkipped)
{
	int color = 0;
	EXPECT_EQ(FirstBadgeTag(Definitions(), { "ghost", "mod" }), "MOD");
	ASSERT_TRUE(FirstBadgeColor(Definitions(), { "ghost", "admin" }, color));
	EXPECT_EQ(color, static_cast<int>(0xFF00FF00u));
}

TEST(GenOnlineBadges, EmptyMapGivesNothing)
{
	int color = 0;
	EXPECT_EQ(FirstBadgeTag(BadgeMap(), { "admin" }), "");
	EXPECT_FALSE(FirstBadgeColor(BadgeMap(), { "admin" }, color));
	EXPECT_FALSE(FirstBadgeColor(Definitions(), {}, color));
}

TEST(GenOnlineBadges, BadColoursAreSkipped)
{
	int color = 0;
	EXPECT_FALSE(FirstBadgeColor(Definitions(), { "mod" }, color));
	EXPECT_FALSE(ParseHexColor("#ff00", color));
	EXPECT_FALSE(ParseHexColor("ff0000x", color));
	EXPECT_FALSE(ParseHexColor("#gg0000", color));
}

TEST(GenOnlineBadges, NameWithTagBracketsTheTag)
{
	EXPECT_EQ(NameWithTag("ADM", "Bob"), "[ADM] Bob");
	EXPECT_EQ(NameWithTag("", "Bob"), "Bob");
}

TEST(GenOnlineBadges, RoleTagTextKeepsLettersInCapitals)
{
	EXPECT_EQ(RoleTagText("\xE2\x98\x85\xE2\x98\x85GO STAFF\xE2\x98\x85\xE2\x98\x85"), "GO STAFF");
	EXPECT_EQ(RoleTagText("mod"), "MOD");
	EXPECT_EQ(RoleTagText("\xE2\x98\x85"), "");
}
