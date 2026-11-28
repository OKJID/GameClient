#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/MeshReconnectPolicy.h"

#include <string>

using namespace MeshReconnectPolicy;

TEST(GenOnlineMeshReconnect, SilenceCountsFromConnectWithoutPackets)
{
	EXPECT_EQ(SilentMs(10000, 0, 8000), 2000);
	EXPECT_EQ(SilentMs(10000, 9000, 8000), 1000);
	EXPECT_EQ(SilentMs(10000, 6000, 8000), 2000);
	EXPECT_EQ(SilentMs(10000, 6000, 8000, 9500), 500);
}

static GenOnlineRealtime::ConnectionStep Step(int attempt, const char* transport, bool relay)
{
	GenOnlineRealtime::ConnectionStep step;
	step.attempt = attempt;
	step.transport = transport;
	step.relay = relay;
	return step;
}

TEST(GenOnlineMeshReconnect, DirectStepOnRelayedRouteFailsOutsideMatch)
{
	EXPECT_TRUE(RejectsRelayedConnect(Step(1, GenOnlineRealtime::GNS_TRANSPORT, false), true, false));
}

TEST(GenOnlineMeshReconnect, MatchKeepsRelayedDirectStep)
{
	EXPECT_FALSE(RejectsRelayedConnect(Step(1, GenOnlineRealtime::GNS_TRANSPORT, false), true, true));
}

TEST(GenOnlineMeshReconnect, DirectRouteAndRelayStepsAreKept)
{
	EXPECT_FALSE(RejectsRelayedConnect(Step(1, GenOnlineRealtime::GNS_TRANSPORT, false), false, false));
	EXPECT_FALSE(RejectsRelayedConnect(Step(3, GenOnlineRealtime::GNS_TRANSPORT, true), true, false));
	EXPECT_FALSE(RejectsRelayedConnect(Step(2, "eos", false), true, false));
	EXPECT_FALSE(RejectsRelayedConnect(GenOnlineRealtime::ConnectionStep(), true, false));
}

TEST(GenOnlineMeshReconnect, PendingRequestsKeepTheLatestPerPeer)
{
	PendingSignallingRequests pending;
	EXPECT_TRUE(pending.IsEmpty());
	pending.Put(7, std::nullopt);
	pending.Put(5, 1);
	pending.Put(7, 2);

	const std::vector<PendingSignallingRequests::Request> requests = pending.Take();
	ASSERT_EQ(requests.size(), 2u);
	EXPECT_EQ(requests[0].first, 5);
	EXPECT_EQ(requests[0].second, std::optional<int>(1));
	EXPECT_EQ(requests[1].first, 7);
	EXPECT_EQ(requests[1].second, std::optional<int>(2));
	EXPECT_TRUE(pending.IsEmpty());
}

TEST(GenOnlineMeshReconnect, PendingRequestsClear)
{
	PendingSignallingRequests pending;
	pending.Put(7, std::nullopt);
	pending.Clear();
	EXPECT_TRUE(pending.IsEmpty());
	EXPECT_TRUE(pending.Take().empty());
}
