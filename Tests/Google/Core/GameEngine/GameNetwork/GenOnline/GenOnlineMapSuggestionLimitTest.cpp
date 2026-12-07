#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineMapSuggestionLimit.h"

TEST(GenOnlineMapSuggestionLimit, TheFirstSuggestionIsAllowed)
{
	GenOnlineMapSuggestionLimit limit;
	EXPECT_EQ(limit.WaitMs(0), 0);
	EXPECT_TRUE(limit.TryTake(0));
}

TEST(GenOnlineMapSuggestionLimit, ASecondSuggestionWaitsTenSeconds)
{
	GenOnlineMapSuggestionLimit limit;
	limit.TryTake(0);
	EXPECT_EQ(limit.WaitMs(4000), 6000);
	EXPECT_FALSE(limit.TryTake(4000));
	EXPECT_TRUE(limit.TryTake(10000));
}

TEST(GenOnlineMapSuggestionLimit, AtMostThreeSuggestionsFitInAMinute)
{
	GenOnlineMapSuggestionLimit limit;
	EXPECT_TRUE(limit.TryTake(0));
	EXPECT_TRUE(limit.TryTake(10000));
	EXPECT_TRUE(limit.TryTake(20000));
	EXPECT_EQ(limit.WaitMs(30000), 30000);
	EXPECT_FALSE(limit.TryTake(30000));
	EXPECT_TRUE(limit.TryTake(60000));
}

TEST(GenOnlineMapSuggestionLimit, TheServiceRefusalSetsTheWait)
{
	GenOnlineMapSuggestionLimit limit;
	limit.HoldFor(1000, 25000);
	EXPECT_EQ(limit.WaitMs(1000), 25000);
	EXPECT_FALSE(limit.TryTake(20000));
	EXPECT_TRUE(limit.TryTake(26000));
}
