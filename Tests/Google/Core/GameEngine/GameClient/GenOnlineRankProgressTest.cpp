#include <gtest/gtest.h>

#include "GameClient/GenOnlineRankProgress.h"

namespace
{

const Int kThresholds[] = { 0, 5, 20, 60, 150 };
const Int kCount = 5;

}

TEST(GenOnlineRankProgress, ZeroPointsStartAtTheFirstRank)
{
	const GenOnlineRankProgress progress = GenOnlineRankProgressOf(0, kThresholds, kCount);
	EXPECT_EQ(progress.rank, 0);
	EXPECT_EQ(progress.next, 5);
	EXPECT_FLOAT_EQ(progress.fraction, 0.0f);
	EXPECT_EQ(GenOnlineRankProgressText(progress, L"Corporal"), L"0 / 5 to Corporal");
}

TEST(GenOnlineRankProgress, MidRankShowsThePointsOverTheNextThreshold)
{
	const GenOnlineRankProgress progress = GenOnlineRankProgressOf(30, kThresholds, kCount);
	EXPECT_EQ(progress.rank, 2);
	EXPECT_EQ(progress.next, 60);
	EXPECT_FLOAT_EQ(progress.fraction, 0.5f);
	EXPECT_EQ(GenOnlineRankProgressText(progress, L"Lieutenant"), L"30 / 60 to Lieutenant");
}

TEST(GenOnlineRankProgress, ExactlyOnAThresholdPromotes)
{
	const GenOnlineRankProgress progress = GenOnlineRankProgressOf(5, kThresholds, kCount);
	EXPECT_EQ(progress.rank, 1);
	EXPECT_EQ(progress.next, 20);
	EXPECT_FLOAT_EQ(progress.fraction, 0.25f);
	EXPECT_EQ(GenOnlineRankProgressOf(4, kThresholds, kCount).rank, 0);
}

TEST(GenOnlineRankProgress, TopRankShowsThePointsAlone)
{
	const GenOnlineRankProgress progress = GenOnlineRankProgressOf(900, kThresholds, kCount);
	EXPECT_EQ(progress.rank, 4);
	EXPECT_EQ(progress.next, 0);
	EXPECT_FLOAT_EQ(progress.fraction, 1.0f);
	EXPECT_EQ(GenOnlineRankProgressText(progress, L""), L"900");
}

TEST(GenOnlineRankProgress, PointsFollowTheWeightsAndNeverGoNegative)
{
	GenOnlineRankWeights weights;
	weights.win = 2.0f;
	weights.lost = 1.0f;
	weights.hourOnline = 1.0f;
	weights.soloCampaigns = 10.0f;
	weights.disconnect = -3.0f;
	GenOnlineRankStatTotals totals;
	totals.wins = 4;
	totals.losses = 6;
	totals.duration = 7200;
	totals.soloCampaigns = TRUE;
	EXPECT_EQ(GenOnlineRankPoints(totals, weights), 8 + 6 + 120 + 10);
	totals = GenOnlineRankStatTotals();
	totals.disconnects = 5;
	EXPECT_EQ(GenOnlineRankPoints(totals, weights), 0);
}
