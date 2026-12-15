#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/RunAheadCeiling.h"

namespace
{

const float FrameMs = 1000.0f / 60.0f;
const int Floor = 5;
const int Cap = 64;

// A match whose latency needs 204 ms may run up to 408 ms of input delay, not the 1067 ms of the cap.
TEST(GenOnlineRunAheadCeiling, CeilingIsThePercentOfTheLatencyEstimate)
{
	EXPECT_EQ(RunAheadLatencyCeiling(200, 204.0f, FrameMs, Floor, Cap), 25);
	EXPECT_EQ(RunAheadLatencyCeiling(150, 204.0f, FrameMs, Floor, Cap), 19);
}

// A low latency match keeps room for the cover of recurring spikes.
TEST(GenOnlineRunAheadCeiling, CeilingKeepsTheHeadroomAboveTheFloor)
{
	EXPECT_EQ(RunAheadLatencyCeiling(200, 75.0f, FrameMs, Floor, Cap), Floor + RUN_AHEAD_CEILING_HEADROOM_FRAMES);
}

TEST(GenOnlineRunAheadCeiling, CeilingNeverExceedsTheCap)
{
	EXPECT_EQ(RunAheadLatencyCeiling(200, 900.0f, FrameMs, Floor, Cap), Cap);
	EXPECT_EQ(RunAheadLatencyCeiling(200, 204.0f, FrameMs, Floor, 20), 20);
}

// Without a setting or a measured latency the cap is the only limit, as before.
TEST(GenOnlineRunAheadCeiling, CeilingIsOffWithoutPercentOrLatency)
{
	EXPECT_EQ(RunAheadLatencyCeiling(0, 204.0f, FrameMs, Floor, Cap), Cap);
	EXPECT_EQ(RunAheadLatencyCeiling(200, 0.0f, FrameMs, Floor, Cap), Cap);
}

TEST(GenOnlineRunAheadCeiling, StepLeavesARunAheadUnderTheCeilingAlone)
{
	EXPECT_EQ(RunAheadStepToCeiling(20, 18, 25), 18);
	EXPECT_EQ(RunAheadStepToCeiling(20, 25, 25), 25);
}

TEST(GenOnlineRunAheadCeiling, StepStopsARaiseAtTheCeiling)
{
	EXPECT_EQ(RunAheadStepToCeiling(20, 44, 25), 25);
}

// A ceiling that falls under the run ahead in force brings it down a third of the excess per decision.
TEST(GenOnlineRunAheadCeiling, StepLowersARunAheadAboveTheCeilingGradually)
{
	EXPECT_EQ(RunAheadStepToCeiling(64, 64, 25), 51);
	EXPECT_EQ(RunAheadStepToCeiling(51, 60, 25), 42);
	EXPECT_EQ(RunAheadStepToCeiling(27, 27, 25), 25);
	EXPECT_EQ(RunAheadStepToCeiling(64, 30, 25), 30);

	int runAhead = 64;
	int decisions = 0;
	while (runAhead > 25 && decisions < 100)
	{
		runAhead = RunAheadStepToCeiling(runAhead, runAhead, 25);
		++decisions;
	}
	EXPECT_EQ(runAhead, 25);
	EXPECT_LE(decisions, 8);
}

}
