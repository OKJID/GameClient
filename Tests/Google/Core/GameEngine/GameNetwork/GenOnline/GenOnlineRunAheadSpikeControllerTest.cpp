#include <gtest/gtest.h>

#include "Lib/BaseType.h"
#include "GameNetwork/ConnectionStats.h"

#if defined(GENONLINE)
namespace
{

const Real FrameMs = 1000.0f / 60.0f;
const Int Margin = 1;
const Int Floor = 5;
const Int Cap = 64;
const Int WindowMs = 1000;
const Int CalmRunAhead = 21;

// Feeds calm windows at the run ahead in force until the baseline is trusted.
time_t warmUp(RunAheadSpikeController &controller)
{
	time_t now = 100000;
	for (Int i = 0; i < 6; ++i)
	{
		now += WindowMs;
		const RunAheadSpikeController::Decision d = controller.onWindow(now, WindowMs, CalmRunAhead, CalmRunAhead, FALSE, 0, 0.0f, CalmRunAhead, Margin, FrameMs, Floor, Cap, TRUE, FALSE);
		EXPECT_EQ(d.runAhead, CalmRunAhead);
	}
	return now;
}

// Runs the same window until the controller adopts a level shift and returns its decision.
RunAheadSpikeController::Decision runUntilShift(RunAheadSpikeController &controller, time_t now, Int need, Int cushionNeed, Bool stalled, Int stallMs)
{
	RunAheadSpikeController::Decision d;
	d.runAhead = CalmRunAhead;
	d.reason = RunAheadSpikeController::REASON_HOLD;
	for (Int i = 0; i < 10 && d.reason != RunAheadSpikeController::REASON_CONGESTION; ++i)
	{
		now += WindowMs;
		d = controller.onWindow(now, WindowMs, need, cushionNeed, stalled, stallMs, 0.0f, CalmRunAhead, Margin, FrameMs, Floor, Cap, TRUE, FALSE);
	}
	return d;
}

// Waits of 600 ms for a player whose frames arrive just in time are a slow producer, the delay rises by 100 ms at most.
TEST(GenOnlineRunAheadSpikeController, LevelShiftAdoptsOnlyAShortPartOfAStall)
{
	RunAheadSpikeController controller;
	controller.reset();
	const time_t now = warmUp(controller);

	const Int stallMs = 600;
	const Int stallFrames = 36;
	const Int cushionNeed = CalmRunAhead + Margin;
	const Int need = CalmRunAhead + stallFrames + Margin;
	const RunAheadSpikeController::Decision d = runUntilShift(controller, now, need, cushionNeed, TRUE, stallMs);

	ASSERT_EQ(d.reason, RunAheadSpikeController::REASON_CONGESTION);
	EXPECT_GT(d.runAhead, CalmRunAhead);
	EXPECT_LE(d.runAhead, CalmRunAhead + Margin + 6);
}

// Frames that arrive ten frames short for two seconds are a slower network, the level follows them in full.
TEST(GenOnlineRunAheadSpikeController, LevelShiftFollowsACushionShortfallInFull)
{
	RunAheadSpikeController controller;
	controller.reset();
	const time_t now = warmUp(controller);

	const Int need = CalmRunAhead + 10;
	const RunAheadSpikeController::Decision d = runUntilShift(controller, now, need, need, FALSE, 0);

	ASSERT_EQ(d.reason, RunAheadSpikeController::REASON_CONGESTION);
	EXPECT_EQ(d.runAhead, need);
}

// A stall with a cushion shortfall larger than the bound keeps the shortfall, the bound limits the stall term only.
TEST(GenOnlineRunAheadSpikeController, LevelShiftKeepsACushionShortfallAboveTheStallBound)
{
	RunAheadSpikeController controller;
	controller.reset();
	const time_t now = warmUp(controller);

	const Int cushionNeed = CalmRunAhead + 15;
	const Int need = CalmRunAhead + 36 + Margin;
	const RunAheadSpikeController::Decision d = runUntilShift(controller, now, need, cushionNeed, TRUE, 600);

	ASSERT_EQ(d.reason, RunAheadSpikeController::REASON_CONGESTION);
	EXPECT_EQ(d.runAhead, cushionNeed);
}

}
#endif
