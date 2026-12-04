#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeProtocol.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineRealtimeTimeout, PendingInvocationFailsAtItsDeadline)
{
	InvocationTracker tracker;
	int calls = 0;
	std::string error;
	const std::string id = tracker.Add([&](bool succeeded, const nlohmann::json&, const std::string& text)
	{
		++calls;
		EXPECT_FALSE(succeeded);
		error = text;
	}, 1000 + INVOCATION_TIMEOUT_MS);

	tracker.ExpireDue(1000 + INVOCATION_TIMEOUT_MS - 1);
	EXPECT_EQ(calls, 0);

	tracker.ExpireDue(1000 + INVOCATION_TIMEOUT_MS);
	EXPECT_EQ(calls, 1);
	EXPECT_EQ(error, "timeout");

	Record late;
	late.invocationId = id;
	late.hasResult = true;
	EXPECT_FALSE(tracker.Complete(late));
	EXPECT_EQ(calls, 1);
}

TEST(GenOnlineRealtimeTimeout, CompletedInvocationDoesNotExpire)
{
	InvocationTracker tracker;
	int calls = 0;
	const std::string id = tracker.Add([&](bool succeeded, const nlohmann::json&, const std::string&)
	{
		++calls;
		EXPECT_TRUE(succeeded);
	}, 5000);

	Record completion;
	completion.invocationId = id;
	completion.hasResult = true;
	completion.result = nlohmann::json::object();
	EXPECT_TRUE(tracker.Complete(completion));

	tracker.ExpireDue(10000);
	EXPECT_EQ(calls, 1);
}

TEST(GenOnlineRealtimeTimeout, ConnectionLossStillFailsEveryPendingInvocation)
{
	InvocationTracker tracker;
	int calls = 0;
	tracker.Add([&](bool, const nlohmann::json&, const std::string& text) { ++calls; EXPECT_EQ(text, "connection lost"); }, 5000);
	tracker.Add([&](bool, const nlohmann::json&, const std::string& text) { ++calls; EXPECT_EQ(text, "connection lost"); }, 9000);
	tracker.FailAll("connection lost");
	EXPECT_EQ(calls, 2);
	tracker.ExpireDue(20000);
	EXPECT_EQ(calls, 2);
}
