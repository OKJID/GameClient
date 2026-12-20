#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeConnectionTimeline.h"

using GenOnlineRealtime::ConnectionTimeline;

TEST(GenOnlineConnectionTimeline, KeepsTheConnectedStateThroughADisconnect)
{
	ConnectionTimeline direct;
	direct.Add("connecting", 4);
	direct.Add("connected_direct", 1728);
	direct.Add("disconnected", 600000);
	EXPECT_EQ(direct.LastConnectedState(), "connected_direct");

	ConnectionTimeline relay;
	relay.Add("connecting", 5);
	relay.Add("connected_direct", 900);
	relay.Add("connected_relay", 3111);
	relay.Add("disconnected", 50709);
	EXPECT_EQ(relay.LastConnectedState(), "connected_relay");

	ConnectionTimeline failed;
	failed.Add("connecting", 1);
	failed.Add("finding_route", 300);
	failed.Add("disconnected", 10883);
	EXPECT_EQ(failed.LastConnectedState(), "") << "an attempt that never connected stays disconnected";
}
