#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeWindowPlacement.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineWindowPlacement, DragIsClampedInsideTheScreenAndBelowTheDockBand)
{
	WindowPoint point = ClampWindowPosition(-50, 5, 400, 300, 1920, 1080, 90);
	EXPECT_EQ(point.x, 0);
	EXPECT_EQ(point.y, 90);
	point = ClampWindowPosition(1800, 1000, 400, 300, 1920, 1080, 90);
	EXPECT_EQ(point.x, 1520);
	EXPECT_EQ(point.y, 780);
	point = ClampWindowPosition(500, 400, 400, 300, 1920, 1080, 90);
	EXPECT_EQ(point.x, 500);
	EXPECT_EQ(point.y, 400);
}

TEST(GenOnlineWindowPlacement, WindowLargerThanTheScreenSticksToTheTopLeft)
{
	const WindowPoint point = ClampWindowPosition(300, 300, 2000, 1200, 1920, 1080, 90);
	EXPECT_EQ(point.x, 0);
	EXPECT_EQ(point.y, 90);
}

TEST(GenOnlineWindowPlacement, SavedPositionIsKeptWhileTheWindowFitsOnTheScreen)
{
	const WindowPoint point = ResolveWindowPosition(true, 300, 200, 400, 300, 1920, 1080, 90, 1500, 90);
	EXPECT_EQ(point.x, 300);
	EXPECT_EQ(point.y, 200);
}

TEST(GenOnlineWindowPlacement, SavedPositionOffTheScreenResetsToTheDefault)
{
	WindowPoint point = ResolveWindowPosition(true, 1700, 200, 400, 300, 1280, 720, 60, 800, 60);
	EXPECT_EQ(point.x, 800);
	EXPECT_EQ(point.y, 60);
	point = ResolveWindowPosition(true, 300, 30, 400, 300, 1280, 720, 60, 800, 60);
	EXPECT_EQ(point.y, 60);
	point = ResolveWindowPosition(false, 0, 0, 400, 300, 1280, 720, 60, 800, 60);
	EXPECT_EQ(point.x, 800);
}
