#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineMapVotes.h"

TEST(GenOnlineMapVotes, CountsOneEntryPerMapWithMostVotesFirst)
{
	const std::vector<GenOnlineMapVoteCount> counts = GenOnlineTallyMapVotes({
		{ "Tournament Desert", "maps\\tournament desert\\tournament desert.map" },
		{ "Defcon 6", "maps\\defcon 6\\defcon 6.map" },
		{ "Defcon 6", "MAPS\\Defcon 6\\Defcon 6.map" },
	});
	ASSERT_EQ(counts.size(), 2u);
	EXPECT_EQ(counts[0].name, "Defcon 6");
	EXPECT_EQ(counts[0].votes, 2);
	EXPECT_EQ(counts[1].name, "Tournament Desert");
	EXPECT_EQ(counts[1].votes, 1);
}

TEST(GenOnlineMapVotes, TieKeepsTheFirstVotedMapFirst)
{
	const std::vector<GenOnlineMapVoteCount> counts = GenOnlineTallyMapVotes({
		{ "B", "b.map" },
		{ "A", "a.map" },
	});
	ASSERT_EQ(counts.size(), 2u);
	EXPECT_EQ(counts[0].name, "B");
	EXPECT_EQ(counts[1].name, "A");
}

TEST(GenOnlineMapVotes, PlayersWithoutAVoteAreSkipped)
{
	EXPECT_TRUE(GenOnlineTallyMapVotes({ { "", "" }, { "", "" } }).empty());
}
