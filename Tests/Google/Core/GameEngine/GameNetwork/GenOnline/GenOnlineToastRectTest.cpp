#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeToastRect.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineToastRect, IsCentredAtTheTopOfTheScreen)
{
	const ToastRect rect = PlaceToast(1600, 400, 40, 10, 1000, 5000, 200);
	EXPECT_EQ(rect.left, 600);
	EXPECT_EQ(rect.right, 1000);
	EXPECT_EQ(rect.top, 10);
	EXPECT_EQ(rect.bottom, 50);
}

TEST(GenOnlineToastRect, StartsFullyHiddenAboveTheScreen)
{
	const ToastRect rect = PlaceToast(1600, 400, 40, 10, 0, 5000, 200);
	EXPECT_EQ(rect.top, -40);
	EXPECT_EQ(rect.bottom, 0);
}

TEST(GenOnlineToastRect, IsFullyShownAfterTheSlideIn)
{
	EXPECT_EQ(PlaceToast(1600, 400, 40, 10, 200, 5000, 200).top, 10);
	EXPECT_EQ(PlaceToast(1600, 400, 40, 10, 5200, 5000, 200).top, 10);
}

TEST(GenOnlineToastRect, SlidesInMonotonicallyAndEasesOut)
{
	const int quarter = PlaceToast(1600, 400, 40, 10, 50, 5000, 200).top;
	const int half = PlaceToast(1600, 400, 40, 10, 100, 5000, 200).top;
	EXPECT_GT(quarter, -40);
	EXPECT_GT(half, quarter);
	EXPECT_GT(half, -15);
}

TEST(GenOnlineToastRect, IsHiddenAgainAtTheEnd)
{
	const ToastRect leaving = PlaceToast(1600, 400, 40, 10, 5300, 5000, 200);
	EXPECT_LT(leaving.top, 10);
	EXPECT_GT(leaving.top, -40);
	EXPECT_EQ(PlaceToast(1600, 400, 40, 10, 5400, 5000, 200).top, -40);
	EXPECT_EQ(PlaceToast(1600, 400, 40, 10, 9000, 5000, 200).top, -40);
}

TEST(GenOnlineToastRect, FadesWithTheSlide)
{
	EXPECT_FLOAT_EQ(ToastShown(0, 5000, 200), 0.0f);
	EXPECT_GT(ToastShown(100, 5000, 200), 0.5f);
	EXPECT_FLOAT_EQ(ToastShown(200, 5000, 200), 1.0f);
	EXPECT_FLOAT_EQ(ToastShown(5200, 5000, 200), 1.0f);
	EXPECT_LT(ToastShown(5300, 5000, 200), 1.0f);
	EXPECT_FLOAT_EQ(ToastShown(5400, 5000, 200), 0.0f);
}
