#include <gtest/gtest.h>

#include "GameClient/GenOnlineStaleSelection.h"

using namespace GenOnlineStaleSelection;

TEST(GenOnlineStaleSelection, KeepsASelectionWhileTheButtonIsDown)
{
	int frames = 0;
	for (int i = 0; i < 100; ++i)
	{
		frames = CountFrames(frames, true, false);
		EXPECT_FALSE(IsStale(frames));
	}
}

TEST(GenOnlineStaleSelection, KeepsASelectionInTheFrameOfItsRelease)
{
	// The release reaches the selection later in the same frame and clears its hold on the button.
	int frames = CountFrames(0, true, true);
	EXPECT_FALSE(IsStale(frames));
	frames = CountFrames(frames, false, true);
	EXPECT_EQ(frames, 0);
	EXPECT_FALSE(IsStale(frames));
}

TEST(GenOnlineStaleSelection, EndsASelectionWhoseReleaseNeverArrives)
{
	int frames = CountFrames(0, true, true);
	frames = CountFrames(frames, true, true);
	EXPECT_TRUE(IsStale(frames));
}

TEST(GenOnlineStaleSelection, StartsAgainWhenTheButtonGoesDown)
{
	int frames = CountFrames(0, true, true);
	frames = CountFrames(frames, true, false);
	EXPECT_EQ(frames, 0);
	frames = CountFrames(frames, true, true);
	EXPECT_FALSE(IsStale(frames));
}

TEST(GenOnlineStaleSelection, IgnoresAButtonThatIsUpWithoutASelection)
{
	int frames = 0;
	for (int i = 0; i < 100; ++i)
	{
		frames = CountFrames(frames, false, true);
		EXPECT_FALSE(IsStale(frames));
	}
}
