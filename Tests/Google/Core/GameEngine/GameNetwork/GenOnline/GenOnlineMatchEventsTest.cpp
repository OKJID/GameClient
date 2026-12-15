#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineMatchEvents.h"

TEST(GenOnlineMatchEvents, ReasonPrefersTheLeaversOwnLeave)
{
	EXPECT_STREQ(GenOnlineRemovalReason(true, true, true, true), "left");
	EXPECT_STREQ(GenOnlineRemovalReason(false, true, true, true), "voted_out");
	EXPECT_STREQ(GenOnlineRemovalReason(false, false, true, true), "connection_closed");
	EXPECT_STREQ(GenOnlineRemovalReason(false, false, false, true), "timed_out");
	EXPECT_STREQ(GenOnlineRemovalReason(false, false, false, false), "removed_by_router");
}

TEST(GenOnlineMatchEvents, APlayerIsRemovedOnce)
{
	GenOnlineMatchEventLog log;
	log.Reset(7);
	EXPECT_TRUE(log.AddRemoval(100, 11, "left"));
	EXPECT_FALSE(log.AddRemoval(160, 11, "timed_out"));
	EXPECT_TRUE(log.AddRemoval(160, 22, "voted_out"));
	const std::vector<GenOnlineMatchEvent> events = log.TakeUnsent();
	ASSERT_EQ(events.size(), 2u);
	EXPECT_EQ(events[0].seq, 1);
	EXPECT_EQ(events[0].reason, "left");
	EXPECT_EQ(events[1].seq, 2);
	EXPECT_EQ(events[1].subjectUserID, 22);
}

TEST(GenOnlineMatchEvents, AVoteCountsOncePerFrameAndPair)
{
	GenOnlineMatchEventLog log;
	log.Reset(7);
	EXPECT_TRUE(log.AddVote(100, 11, 22));
	EXPECT_FALSE(log.AddVote(100, 11, 22));
	EXPECT_TRUE(log.AddVote(100, 33, 22));
	EXPECT_TRUE(log.AddVote(400, 11, 22));
	EXPECT_EQ(log.Size(), 3u);
}

TEST(GenOnlineMatchEvents, OnlyNewEventsAreTaken)
{
	GenOnlineMatchEventLog log;
	log.Reset(7);
	EXPECT_FALSE(log.HasUnsent());
	log.AddDesync(900);
	EXPECT_FALSE(log.AddDesync(901));
	EXPECT_EQ(log.TakeUnsent().size(), 1u);
	EXPECT_FALSE(log.HasUnsent());
	log.AddRemoval(950, 11, "left");
	const std::vector<GenOnlineMatchEvent> events = log.TakeUnsent();
	ASSERT_EQ(events.size(), 1u);
	EXPECT_EQ(events[0].seq, 2);
}

TEST(GenOnlineMatchEvents, AVoteFloodLeavesRoomForRemovals)
{
	GenOnlineMatchEventLog log;
	log.Reset(7);
	for (uint32_t frame = 0; frame < 1000; ++frame)
	{
		log.AddVote(frame, 11, 22);
	}
	EXPECT_EQ(log.Size(), GenOnlineMatchEventLog::MAX_VOTES);
	EXPECT_TRUE(log.AddRemoval(2000, 22, "voted_out"));
	EXPECT_TRUE(log.AddDesync(2001));
}

TEST(GenOnlineMatchEvents, ANewMatchStartsEmpty)
{
	GenOnlineMatchEventLog log;
	log.Reset(7);
	log.AddDesync(900);
	log.Reset(8);
	EXPECT_EQ(log.MatchID(), 8u);
	EXPECT_EQ(log.Size(), 0u);
	EXPECT_TRUE(log.AddDesync(10));
}
