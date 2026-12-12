#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeHubSession.h"

using namespace GenOnlineRealtime;

struct ReadyOrderTestEvent
{
	static constexpr const char* EVENT = "LobbyState";
	int value = 0;
};

inline void from_json(const nlohmann::json& j, ReadyOrderTestEvent& event)
{
	event.value = j.at("value").get<int>();
}

namespace
{
struct Harness
{
	std::vector<std::string> order;
	std::vector<DisconnectAction> disconnects;
	std::unique_ptr<HubSession> session;

	Harness()
	{
		HubSession::Callbacks callbacks;
		callbacks.sendText = [](const std::string&) { return true; };
		callbacks.onReady = [this](const ReadyEvent&) { order.push_back("Ready"); };
		callbacks.onDisconnected = [this](DisconnectAction action, const std::string&) { disconnects.push_back(action); };
		session = std::make_unique<HubSession>(callbacks);
		session->On<ReadyOrderTestEvent>([this](const ReadyOrderTestEvent& event) { order.push_back("LobbyState " + std::to_string(event.value)); });
		session->OnTransportOpen(0);
		Receive(std::string("{}"));
	}

	void Receive(const std::string& record)
	{
		const std::string text = record + RECORD_SEPARATOR;
		session->OnTransportText(text.data(), text.size(), 0);
	}

	void ReceiveEvent(const std::string& target, const nlohmann::json& argument)
	{
		nlohmann::json record = { { "type", 1 }, { "target", target }, { "arguments", nlohmann::json::array({ argument }) } };
		Receive(record.dump());
	}

	void ReceiveReady()
	{
		ReadyEvent ready;
		ready.protocol_version = PROTOCOL_VERSION;
		ready.session_type = "game";
		ReceiveEvent(ReadyEvent::EVENT, nlohmann::json(ready));
	}
};
}

TEST(GenOnlineRealtimeReadyOrder, EventBeforeReadyIsDeliveredAfterReady)
{
	Harness harness;
	harness.ReceiveEvent("LobbyState", { { "value", 1 } });
	EXPECT_TRUE(harness.order.empty());
	EXPECT_TRUE(harness.disconnects.empty());

	harness.ReceiveReady();
	EXPECT_EQ(harness.order, (std::vector<std::string>{ "Ready", "LobbyState 1" }));
	EXPECT_EQ(harness.session->GetState(), HubSession::State::Ready);
	EXPECT_TRUE(harness.disconnects.empty());
}

TEST(GenOnlineRealtimeReadyOrder, ReadyFirstStillWorks)
{
	Harness harness;
	harness.ReceiveReady();
	harness.ReceiveEvent("LobbyState", { { "value", 2 } });
	EXPECT_EQ(harness.order, (std::vector<std::string>{ "Ready", "LobbyState 2" }));
	EXPECT_TRUE(harness.disconnects.empty());
}

TEST(GenOnlineRealtimeReadyOrder, TooManyEventsBeforeReadyEndTheConnection)
{
	Harness harness;
	for (size_t i = 0; i <= MAX_EVENTS_BEFORE_READY; ++i)
		harness.ReceiveEvent("LobbyState", { { "value", 3 } });
	EXPECT_EQ(harness.disconnects, (std::vector<DisconnectAction>{ DisconnectAction::ReturnToLogin }));
	EXPECT_TRUE(harness.order.empty());
}

TEST(GenOnlineRealtimeReadyOrder, ProtocolFailureReconnectsDuringAMatch)
{
	EXPECT_TRUE(ReconnectsDuringMatch(DisconnectAction::ReturnToLogin, "malformed record: record is not a JSON object"));
	EXPECT_TRUE(ReconnectsDuringMatch(DisconnectAction::ReturnToLogin, "protocol.error"));
	EXPECT_FALSE(ReconnectsDuringMatch(DisconnectAction::ReturnToLogin, "moderation.banned"));
	EXPECT_FALSE(ReconnectsDuringMatch(DisconnectAction::ReturnToLogin, "moderation.kicked"));
	EXPECT_FALSE(ReconnectsDuringMatch(DisconnectAction::StopSignedInElsewhere, "session.superseded"));
}
