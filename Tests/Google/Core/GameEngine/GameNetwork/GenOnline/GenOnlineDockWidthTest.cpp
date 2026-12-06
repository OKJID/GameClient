#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeDockWidth.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineDockWidth, ButtonHugsItsContentWithEvenEndPadding)
{
	EXPECT_EQ(DockButtonWidth(12, 36, 6, 60, 28, 456), 12 + 36 + 6 + 60 + 6 + 28 + 12);
}

TEST(GenOnlineDockWidth, LongNameIsCappedAndLeavesTheRestAsNameRoom)
{
	EXPECT_EQ(DockButtonWidth(12, 36, 6, 400, 28, 456), 456);
	EXPECT_EQ(DockNameRoom(12, 36, 6, 28, 456), 456 - 100);
	EXPECT_EQ(DockNameRoom(12, 36, 6, 28, 50), 0);
}
