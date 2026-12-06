#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/LinkHealth.h"

using namespace GenOnlineLinkHealth;
using namespace GenOnlineRealtime;

namespace
{
	LinkReport Link(int64_t peer, int rttMs, float loss = -1.0f, int jitter = -1, const char* transport = "direct", bool connected = true)
	{
		return MakeReport(peer, rttMs, loss, jitter, transport, connected);
	}

	const char* HEALTH_JSON =
		"{\"lobby_id\":4,\"players\":[{\"user_id\":1,\"bars\":4,\"relayed\":true,\"links\":["
		"{\"user_id\":2,\"bars\":4,\"rtt_ms\":180,\"loss_percent\":3,\"transport\":\"relay\",\"connected\":true},"
		"{\"user_id\":3,\"bars\":5,\"rtt_ms\":30,\"jitter_ms\":4,\"transport\":\"direct\",\"connected\":true}]}]}";
}

TEST(GenOnlineLinkHealth, SummaryOfALinkLeavesOutWhatIsUnknown)
{
	const nlohmann::json json = nlohmann::json(Link(7, 45));

	EXPECT_EQ(json["user_id"], 7);
	EXPECT_EQ(json["rtt_ms"], 45);
	EXPECT_EQ(json["transport"], "direct");
	EXPECT_TRUE(json["connected"].get<bool>());
	EXPECT_FALSE(json.contains("loss_percent"));
	EXPECT_FALSE(json.contains("jitter_ms"));

	const nlohmann::json measured = nlohmann::json(Link(7, 45, 2.5f, 12));
	EXPECT_EQ(measured["loss_percent"], 2.5);
	EXPECT_EQ(measured["jitter_ms"], 12);
}

TEST(GenOnlineLinkHealth, RequestCarriesTheMethodAndTheLinks)
{
	ReportLinkHealthRequest request;
	request.links.push_back(Link(2, 40));
	request.links.push_back(Link(3, 300, 0.0f, -1, "turn"));

	const nlohmann::json json = nlohmann::json(request);

	EXPECT_STREQ(ReportLinkHealthRequest::METHOD, "ReportLinkHealth");
	EXPECT_FALSE(ReportLinkHealthRequest::EXPECTS_RESULT);
	ASSERT_EQ(json["links"].size(), 2u);
	EXPECT_EQ(json["links"][1]["transport"], "turn");
}

TEST(GenOnlineLinkHealth, TransportNamesFollowTheRoute)
{
	EXPECT_STREQ(WireTransport(false, false), "direct");
	EXPECT_STREQ(WireTransport(false, true), "direct");
	EXPECT_STREQ(WireTransport(true, true), "relay");
	EXPECT_STREQ(WireTransport(true, false), "turn");
}

TEST(GenOnlineLinkHealth, BarsFollowTheWorstOfRoundTripLossAndJitter)
{
	EXPECT_EQ(Bars(Link(2, 40)), 5);
	EXPECT_EQ(Bars(Link(2, 151)), 4);
	EXPECT_EQ(Bars(Link(2, 501)), 1);
	EXPECT_EQ(Bars(Link(2, 40, 2.0f)), 4);
	EXPECT_EQ(Bars(Link(2, 40, 0.0f, 61)), 3);
	EXPECT_EQ(Bars(Link(2, 40, 0.0f, 0, "direct", false)), BARS_DISCONNECTED);
}

TEST(GenOnlineLinkHealth, ReporterSendsOnABarChangeAndEveryReportInterval)
{
	Reporter reporter;
	EXPECT_FALSE(reporter.Due({}, 0));
	EXPECT_TRUE(reporter.Due({ Link(2, 40) }, 1000));
	EXPECT_FALSE(reporter.Due({ Link(2, 60) }, 2000));
	EXPECT_TRUE(reporter.Due({ Link(2, 400) }, 3000));
	EXPECT_FALSE(reporter.Due({ Link(2, 410) }, 4000));
	EXPECT_TRUE(reporter.Due({ Link(2, 410) }, 3000 + REPORT_INTERVAL_MS));
	EXPECT_TRUE(reporter.Due({ Link(2, 410), Link(3, 40) }, 3000 + REPORT_INTERVAL_MS + 1000));

	reporter.Reset();
	EXPECT_TRUE(reporter.Due({ Link(2, 410) }, 3000 + REPORT_INTERVAL_MS + 2000));
}

TEST(GenOnlineLinkHealth, ParsesTheHealthEvent)
{
	const LobbyHealthEvent event = nlohmann::json::parse(HEALTH_JSON).get<LobbyHealthEvent>();

	EXPECT_STREQ(LobbyHealthEvent::EVENT, "LobbyHealth");
	EXPECT_EQ(event.lobby_id, 4);
	ASSERT_EQ(event.players.size(), 1u);
	EXPECT_EQ(event.players[0].bars, 4);
	EXPECT_TRUE(event.players[0].relayed);
	ASSERT_EQ(event.players[0].links.size(), 2u);
	EXPECT_EQ(event.players[0].links[0].loss_percent, std::optional<double>(3.0));
	EXPECT_FALSE(event.players[0].links[0].jitter_ms.has_value());
	EXPECT_EQ(event.players[0].links[1].jitter_ms, std::optional<int32_t>(4));
}

TEST(GenOnlineLinkHealth, BoardKnowsOnlyTheLobbyOfItsLastEvent)
{
	Board board;
	EXPECT_EQ(board.Find(4, 1), nullptr);

	board.Apply(nlohmann::json::parse(HEALTH_JSON).get<LobbyHealthEvent>());

	ASSERT_NE(board.Find(4, 1), nullptr);
	EXPECT_EQ(board.Find(4, 1)->bars, 4);
	EXPECT_EQ(board.Find(4, 2), nullptr);
	EXPECT_EQ(board.Find(5, 1), nullptr);

	board.Clear();
	EXPECT_EQ(board.Find(4, 1), nullptr);
}

TEST(GenOnlineLinkHealth, CardStartsWithTheOwnLinkThenTheLinksOfThePlayer)
{
	const LobbyHealthEvent event = nlohmann::json::parse(HEALTH_JSON).get<LobbyHealthEvent>();
	OwnLink own;
	own.known = true;
	own.connected = true;
	own.rttMs = 45;
	own.transport = "direct";
	own.bars = 5;
	auto nameOf = [](int64_t id) { return id == 2 ? std::wstring(L"Delta") : std::wstring(L"Echo"); };

	// the viewer is user 9, so the links of player 1 to both others are listed
	const std::vector<CardLine> lines = CardLines(event.players[0], 9, L"Alpha", own, nameOf);

	ASSERT_EQ(lines.size(), 3u);
	EXPECT_EQ(lines[0].label, L"You to Alpha");
	EXPECT_EQ(lines[0].value, L"45 ms, direct");
	EXPECT_EQ(lines[0].bars, 5);
	EXPECT_EQ(lines[1].label, L"Alpha to Delta");
	EXPECT_EQ(lines[1].value, L"180 ms, relayed, 3% loss");
	EXPECT_EQ(lines[1].bars, 4);
	EXPECT_EQ(lines[2].label, L"Alpha to Echo");
	EXPECT_EQ(lines[2].value, L"30 ms, direct");
	EXPECT_EQ(lines[2].bars, 5);
}

TEST(GenOnlineLinkHealth, CardOfTheViewerSkipsTheOwnLineAndTheLinkToTheViewer)
{
	const LobbyHealthEvent event = nlohmann::json::parse(HEALTH_JSON).get<LobbyHealthEvent>();
	auto nameOf = [](int64_t) { return std::wstring(L"Name"); };

	const std::vector<CardLine> own = CardLines(event.players[0], 1, L"Alpha", OwnLink(), nameOf);
	ASSERT_EQ(own.size(), 2u);
	EXPECT_EQ(own[0].label, L"You to Name");

	const std::vector<CardLine> other = CardLines(event.players[0], 2, L"Alpha", OwnLink(), nameOf);
	ASSERT_EQ(other.size(), 2u);
	EXPECT_EQ(other[0].label, L"You to Alpha");
	EXPECT_EQ(other[0].value, L"Measuring");
	EXPECT_EQ(other[0].bars, -1);
	EXPECT_EQ(other[1].label, L"Alpha to Name");
	EXPECT_EQ(other[1].value, L"30 ms, direct");
}

TEST(GenOnlineLinkHealth, CardNamesAnUnconnectedLink)
{
	PlayerHealth health;
	health.user_id = 1;
	PlayerLink link;
	link.user_id = 2;
	link.connected = false;
	health.links.push_back(link);
	OwnLink own;
	own.known = true;
	own.connected = false;
	auto nameOf = [](int64_t) { return std::wstring(L"Delta"); };

	const std::vector<CardLine> lines = CardLines(health, 9, L"Alpha", own, nameOf);

	ASSERT_EQ(lines.size(), 2u);
	EXPECT_EQ(lines[0].value, L"Not connected");
	EXPECT_EQ(lines[0].bars, 0);
	EXPECT_EQ(lines[1].label, L"Alpha to Delta");
	EXPECT_EQ(lines[1].value, L"Not connected");
	EXPECT_EQ(lines[1].bars, 0);
}

TEST(GenOnlineLinkHealth, StartTooltipNamesWhoTheHostWaitsFor)
{
	EXPECT_EQ(WaitingForText({}), L"");
	EXPECT_EQ(WaitingForText({ L"Delta" }), L"Waiting for Delta");
	EXPECT_EQ(WaitingForText({ L"Delta", L"Echo" }), L"Waiting for Delta, Echo");
}
