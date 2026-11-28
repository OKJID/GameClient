#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeHubSession.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineRealtimeEventLog, LogsEachEventNameAndCollapsesRepeatsWithinASecond)
{
	EventNameLog log;
	EXPECT_EQ(log.Note("LobbyListUpsert", 0), (std::vector<std::string>{ "Event LobbyListUpsert" }));
	EXPECT_TRUE(log.Note("LobbyListUpsert", 300).empty());
	EXPECT_TRUE(log.Note("LobbyListUpsert", 900).empty());
	EXPECT_EQ(log.Note("ChannelMembers", 950), (std::vector<std::string>{ "Event ChannelMembers" }));
	EXPECT_EQ(log.Note("LobbyListUpsert", 1200), (std::vector<std::string>{ "Event LobbyListUpsert repeated 2 more times", "Event LobbyListUpsert" }));
	EXPECT_EQ(log.Flush(), (std::vector<std::string>{}));

	EXPECT_TRUE(log.Note("LobbyListUpsert", 1300).empty());
	EXPECT_EQ(log.Flush(), (std::vector<std::string>{ "Event LobbyListUpsert repeated 1 more times" }));
}

TEST(GenOnlineRealtimeEventLog, NamesAnEventWithoutHandlerOnce)
{
	EventNameLog log;
	EXPECT_EQ(log.NoHandler("Mystery"), std::optional<std::string>("Event Mystery has no handler"));
	EXPECT_FALSE(log.NoHandler("Mystery").has_value());
}
