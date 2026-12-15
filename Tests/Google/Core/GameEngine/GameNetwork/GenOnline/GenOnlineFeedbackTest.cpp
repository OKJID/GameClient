#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineFeedback.h"

using namespace GenOnlineFeedback;

static Report Filled()
{
	Report report;
	report.category = CATEGORY_BALANCE;
	report.faction = FACTION_GLA;
	report.description = "  Toxin tractors melt infantry too fast.  ";
	report.clientVersion = "2026.12.4";
	report.game = "zerohour";
	report.exeCrc = 0x7165B2A5u;
	report.iniCrc = 0x37971BE8u;
	return report;
}

TEST(GenOnlineFeedback, AReportOutsideAMatchLeavesTheMatchOut)
{
	const nlohmann::json body = RequestBody(Filled());
	EXPECT_EQ(body["category"], "balance");
	EXPECT_EQ(body["faction"], "gla");
	EXPECT_EQ(body["description"], "Toxin tractors melt infantry too fast.");
	EXPECT_EQ(body["game"], "zerohour");
	EXPECT_EQ(body["exe_crc"].get<uint32_t>(), 0x7165B2A5u);
	EXPECT_EQ(body["ini_crc"].get<uint32_t>(), 0x37971BE8u);
	EXPECT_FALSE(body.contains("match_id"));
	EXPECT_FALSE(body.contains("frame"));
	EXPECT_FALSE(body.contains("map"));
}

TEST(GenOnlineFeedback, AReportInAMatchCarriesItsContext)
{
	Report report = Filled();
	report.matchID = 4242;
	report.frame = 54000;
	report.map = "Defcon 12 v3";
	report.army = "Toxin General";
	const nlohmann::json body = RequestBody(report);
	EXPECT_EQ(body["match_id"].get<uint64_t>(), 4242u);
	EXPECT_EQ(body["frame"].get<uint32_t>(), 54000u);
	EXPECT_EQ(body["map"], "Defcon 12 v3");
	EXPECT_EQ(body["army"], "Toxin General");
}

TEST(GenOnlineFeedback, ChecksTheCategoryAndDescription)
{
	Report report = Filled();
	EXPECT_EQ(Check(report), Input::Ok);
	report.category = -1;
	EXPECT_EQ(Check(report), Input::NoCategory);
	report = Filled();
	report.description = "   ";
	EXPECT_EQ(Check(report), Input::NoDescription);
	report.description = std::string(MaxDescriptionLength, 'x');
	EXPECT_EQ(Check(report), Input::Ok);
	report.description += "x";
	EXPECT_EQ(Check(report), Input::DescriptionTooLong);
}

TEST(GenOnlineFeedback, CountsCharactersNotBytes)
{
	Report report = Filled();
	std::string text;
	for (int i = 0; i < MaxDescriptionLength; ++i)
		text += "\xC3\xA9";
	report.description = text;
	EXPECT_EQ(Check(report), Input::Ok);
}

TEST(GenOnlineFeedback, MapNameDropsFoldersAndExtension)
{
	EXPECT_EQ(MapName("Maps\\Defcon 12 v3\\Defcon 12 v3.map"), "Defcon 12 v3");
	EXPECT_EQ(MapName("maps/four corners/four corners.map"), "four corners");
	EXPECT_EQ(MapName("Snowflake"), "Snowflake");
}

TEST(GenOnlineFeedback, KeysMatchTheService)
{
	EXPECT_STREQ(CategoryKey(CATEGORY_BUG), "bug");
	EXPECT_STREQ(CategoryKey(CATEGORY_FEEDBACK), "feedback");
	EXPECT_STREQ(FactionKey(FACTION_USA), "usa");
	EXPECT_STREQ(FactionKey(FACTION_NONE), "none");
	EXPECT_STREQ(FactionKey(99), "none");
}

TEST(GenOnlineFeedback, TheSideOfAPlayerGivesItsFaction)
{
	EXPECT_EQ(FactionOfSide("America"), FACTION_USA);
	EXPECT_EQ(FactionOfSide("China"), FACTION_CHINA);
	EXPECT_EQ(FactionOfSide("GLA"), FACTION_GLA);
	EXPECT_EQ(FactionOfSide("gla"), FACTION_GLA);
	EXPECT_EQ(FactionOfSide("Observer"), FACTION_NONE);
	EXPECT_EQ(FactionOfSide("Civilian"), FACTION_NONE);
	EXPECT_EQ(FactionOfSide(""), FACTION_NONE);
	EXPECT_EQ(FactionOfSide(nullptr), FACTION_NONE);
}
