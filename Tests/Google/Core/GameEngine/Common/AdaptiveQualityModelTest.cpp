#include <gtest/gtest.h>

#include "Common/AdaptiveQualityModel.h"

static AdaptiveSecond Second(float p50Ms, float p95Ms, unsigned over, float deadlineMs)
{
	AdaptiveSecond s = {};
	s.frames = 60;
	s.over = over;
	s.p50Ms = p50Ms;
	s.p95Ms = p95Ms;
	s.meanMs = p50Ms;
	s.deadlineMs = deadlineMs;
	return s;
}

static int StepsDown(const AdaptiveSecond& s, int seconds)
{
	AdaptiveQualityModel model;
	int steps = 0;
	for (int t = 0; t < seconds; ++t)
	{
		if (model.onSecond(s, t) == AdaptiveQualityModel::DECISION_DOWN)
		{
			++steps;
		}
	}
	return steps;
}

TEST(AdaptiveQualityModel, AMedianUnderTheSyncedDeadlineKeepsTheLevel)
{
	// a 60 Hz display with vsync, every frame on time, as a player at 4K logged it
	EXPECT_EQ(0, StepsDown(Second(14.5f, 19.5f, 0, 25.0f), 60));
}

TEST(AdaptiveQualityModel, AMedianOverTheFloorStillStepsDownWithoutACapOrSync)
{
	EXPECT_GT(StepsDown(Second(14.5f, 19.5f, 0, 15.0f), 60), 0);
}

TEST(AdaptiveQualityModel, AnUnknownDeadlineUsesTheFloor)
{
	EXPECT_GT(StepsDown(Second(14.5f, 19.5f, 0, 0.0f), 60), 0);
}

TEST(AdaptiveQualityModel, AMedianFarOverTheSyncedDeadlineStillStepsDown)
{
	EXPECT_GT(StepsDown(Second(23.0f, 30.0f, 0, 25.0f), 60), 0);
}

TEST(AdaptiveQualityModel, TheMedianLimitScalesWithTheDeadline)
{
	EXPECT_DOUBLE_EQ(AdaptiveQualityTuning::values().stepDownP50Ms, AdaptiveQualityTuning::stepDownP50LimitMs(0.0));
	EXPECT_DOUBLE_EQ(AdaptiveQualityTuning::values().stepDownP50Ms, AdaptiveQualityTuning::stepDownP50LimitMs(15.0));
	EXPECT_NEAR(22.17, AdaptiveQualityTuning::stepDownP50LimitMs(25.0), 0.01);
}
