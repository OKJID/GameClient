#include <gtest/gtest.h>

#include "GameClient/GenOnlineScrollScale.h"

using namespace GenOnlineScrollScale;

TEST(GenOnlineScrollScale, IsOneAtTheStartHeight)
{
	EXPECT_FLOAT_EQ(HeightScale(232.0f, 232.0f), 1.0f);
	EXPECT_FLOAT_EQ(HeightScale(310.0f, 310.0f), 1.0f);
}

TEST(GenOnlineScrollScale, FollowsTheHeightOverTheStartHeight)
{
	EXPECT_FLOAT_EQ(HeightScale(620.0f, 310.0f), 2.0f);
	EXPECT_FLOAT_EQ(HeightScale(155.0f, 310.0f), 0.5f);
}

TEST(GenOnlineScrollScale, TreatsAHeightBelowOneAsOne)
{
	EXPECT_FLOAT_EQ(HeightScale(0.0f, 100.0f), 0.01f);
	EXPECT_FLOAT_EQ(HeightScale(-5.0f, 100.0f), 0.01f);
}

TEST(GenOnlineScrollScale, IsOneWithoutAStartHeight)
{
	EXPECT_FLOAT_EQ(HeightScale(500.0f, 0.0f), 1.0f);
	EXPECT_FLOAT_EQ(HeightScale(500.0f, -1.0f), 1.0f);
}
