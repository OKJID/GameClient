#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineGlobalStats, ReadsTheMatchAndQueueCounts)
{
	GlobalStatsResponse global;
	ASSERT_TRUE(MakeRestOutcome(true, 200,
		"{\"players\":41,\"lobbies\":9,\"factions\":[{\"side\":2,\"matches\":12,\"wins\":6}],\"players_in_match\":18,\"matches_today\":127,"
		"\"quickmatch_queue\":{\"players\":5,\"playlists\":[{\"playlist_id\":1,\"players\":4},{\"playlist_id\":2,\"players\":1},{\"playlist_id\":3,\"players\":0}]}}").Data(global));
	EXPECT_EQ(global.players, 41);
	EXPECT_EQ(global.lobbies, 9);
	ASSERT_EQ(global.factions.size(), 1u);
	EXPECT_EQ(global.factions[0].matches, 12);
	EXPECT_EQ(global.players_in_match, std::optional<int64_t>(18));
	EXPECT_EQ(global.matches_today, std::optional<int64_t>(127));
	ASSERT_TRUE(global.quickmatch_queue.has_value());
	EXPECT_EQ(global.quickmatch_queue->players, 5);
}

TEST(GenOnlineGlobalStats, AnOlderServiceLeavesTheNewCountsUnknown)
{
	GlobalStatsResponse global;
	ASSERT_TRUE(MakeRestOutcome(true, 200, "{\"players\":3,\"lobbies\":1,\"factions\":[]}").Data(global));
	EXPECT_EQ(global.players, 3);
	EXPECT_EQ(global.lobbies, 1);
	EXPECT_FALSE(global.players_in_match.has_value());
	EXPECT_FALSE(global.matches_today.has_value());
	EXPECT_FALSE(global.quickmatch_queue.has_value());
}
