#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineStatsRequests.h"

TEST(GenOnlineStatsRequests, AsksForAPlayerWithoutFreshStatsOnce)
{
	GenOnlineStatsRequests requests;
	EXPECT_TRUE(requests.ShouldRequest(7, false, 0));
	requests.NoteRequested(7, 0);
	EXPECT_FALSE(requests.ShouldRequest(7, false, 0));
}

TEST(GenOnlineStatsRequests, NeverAsksForFreshStats)
{
	GenOnlineStatsRequests requests;
	EXPECT_FALSE(requests.ShouldRequest(7, true, 3));
}

TEST(GenOnlineStatsRequests, AsksAgainOnceTheCachedStatsChanged)
{
	GenOnlineStatsRequests requests;
	requests.NoteRequested(7, 2);
	// A match marks the stats of its players stale, which moves the version of their cache.
	EXPECT_TRUE(requests.ShouldRequest(7, false, 3));
	requests.NoteRequested(7, 3);
	EXPECT_FALSE(requests.ShouldRequest(7, false, 3));
}

TEST(GenOnlineStatsRequests, ClearForgetsEveryRequest)
{
	GenOnlineStatsRequests requests;
	requests.NoteRequested(7, 2);
	requests.NoteRequested(8, 2);
	requests.Clear();
	EXPECT_TRUE(requests.ShouldRequest(7, false, 2));
	EXPECT_TRUE(requests.ShouldRequest(8, false, 2));
}
