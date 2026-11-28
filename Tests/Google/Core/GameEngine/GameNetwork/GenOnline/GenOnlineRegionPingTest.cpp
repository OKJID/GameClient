#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineRegionPing.h"

using namespace GenOnlineRegionPing;
using GenOnlineRealtime::PingBeacon;

static PingBeacon Beacon(const std::string& region, const std::string& host, int port)
{
	PingBeacon beacon;
	beacon.region = region;
	beacon.host = host;
	beacon.port = port;
	return beacon;
}

TEST(GenOnlineRegionPing, ReadsTheBeaconsOfReady)
{
	const nlohmann::json json = nlohmann::json::parse(R"({"region":"te-east-1","host":"beacon.test","port":7000})");
	const PingBeacon beacon = json.get<PingBeacon>();
	EXPECT_EQ(beacon.region, "te-east-1");
	EXPECT_EQ(beacon.host, "beacon.test");
	EXPECT_EQ(beacon.port, 7000);
}

TEST(GenOnlineRegionPing, KeepsValidBeacons)
{
	const std::vector<PingBeacon> beacons = ValidBeacons({ Beacon("te-east-1", "beacon.test", 7000), Beacon("ts-far-west-2", "b-2.beacon.test", 1) });
	ASSERT_EQ(beacons.size(), 2u);
	EXPECT_EQ(beacons[1].region, "ts-far-west-2");
}

TEST(GenOnlineRegionPing, DropsInvalidRegions)
{
	EXPECT_TRUE(ValidBeacons({ Beacon("test-1", "beacon.test", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("test-east-1", "beacon.test", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("Te-east-1", "beacon.test", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east-12", "beacon.test", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east", "beacon.test", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("te-" + std::string(28, 'a') + "-1", "beacon.test", 7000) }).empty());
	EXPECT_EQ(ValidBeacons({ Beacon("te-" + std::string(27, 'a') + "-1", "beacon.test", 7000) }).size(), 1u);
}

TEST(GenOnlineRegionPing, DropsInvalidHostsAndPorts)
{
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east-1", "", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east-1", "beacon test", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east-1", "beacon_1.test", 7000) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east-1", std::string(254, 'a'), 7000) }).empty());
	EXPECT_EQ(ValidBeacons({ Beacon("te-east-1", std::string(253, 'a'), 7000) }).size(), 1u);
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east-1", "beacon.test", 0) }).empty());
	EXPECT_TRUE(ValidBeacons({ Beacon("te-east-1", "beacon.test", 65536) }).empty());
	EXPECT_EQ(ValidBeacons({ Beacon("te-east-1", "beacon.test", 65535) }).size(), 1u);
}

TEST(GenOnlineRegionPing, DropsDuplicateRegionsAndKeepsAtMost20)
{
	const std::vector<PingBeacon> unique = ValidBeacons({ Beacon("te-east-1", "a.test", 1), Beacon("te-east-1", "b.test", 1) });
	ASSERT_EQ(unique.size(), 1u);
	EXPECT_EQ(unique[0].host, "a.test");

	std::vector<PingBeacon> many;
	for (int i = 0; i < 40; ++i)
		many.push_back(Beacon("te-r" + std::string(1, (char)('a' + i % 26)) + std::string(1, (char)('a' + i / 26)) + "-1", "beacon.test", 7000));
	EXPECT_EQ(ValidBeacons(many).size(), (size_t)MAX_BEACONS);
}

TEST(GenOnlineRegionPing, TakesTheMedianOfTheReplies)
{
	EXPECT_EQ(Median({}), -1);
	EXPECT_EQ(Median({ 40 }), 40);
	EXPECT_EQ(Median({ 90, 10, 30 }), 30);
	EXPECT_EQ(Median({ 10, 31, 20, 400 }), 26);
	EXPECT_EQ(Median({ 50, 20, 30, 10, 40 }), 30);
}

TEST(GenOnlineRegionPing, ReportsOnlyWithTwoRegions)
{
	EXPECT_FALSE(ShouldReport({}, { { "te-east-1", 20 } }));
	EXPECT_TRUE(ShouldReport({}, { { "te-east-1", 20 }, { "te-west-1", 80 } }));
}

TEST(GenOnlineRegionPing, ReportsOnlyAChangeOverTenMilliseconds)
{
	const LatencyMap sent = { { "te-east-1", 20 }, { "te-west-1", 80 } };
	EXPECT_FALSE(ShouldReport(sent, sent));
	EXPECT_FALSE(ShouldReport(sent, { { "te-east-1", 30 }, { "te-west-1", 70 } }));
	EXPECT_TRUE(ShouldReport(sent, { { "te-east-1", 31 }, { "te-west-1", 80 } }));
	EXPECT_TRUE(ShouldReport(sent, { { "te-east-1", 20 }, { "te-west-1", 69 } }));
}

TEST(GenOnlineRegionPing, ReportsAChangedRegionSet)
{
	const LatencyMap sent = { { "te-east-1", 20 }, { "te-west-1", 80 } };
	EXPECT_TRUE(ShouldReport(sent, { { "te-east-1", 20 }, { "te-north-1", 80 } }));
	EXPECT_TRUE(ShouldReport(sent, { { "te-east-1", 20 }, { "te-west-1", 80 }, { "te-north-1", 50 } }));
}

TEST(GenOnlineRegionPing, MeasuresAfterReadyAndEveryFifteenMinutes)
{
	EXPECT_TRUE(IsMeasurementDue(true, 1000, -1, false));
	EXPECT_FALSE(IsMeasurementDue(false, 1000, -1, false));
	EXPECT_FALSE(IsMeasurementDue(false, 1000 + MEASURE_INTERVAL_MS - 1, 1000, false));
	EXPECT_TRUE(IsMeasurementDue(false, 1000 + MEASURE_INTERVAL_MS, 1000, false));
}

TEST(GenOnlineRegionPing, NeverMeasuresWhileAMatchRuns)
{
	EXPECT_FALSE(IsMeasurementDue(true, 1000, -1, true));
	EXPECT_FALSE(IsMeasurementDue(false, 1000 + MEASURE_INTERVAL_MS, 1000, true));
}

TEST(GenOnlineRegionPing, MatchesRepliesBySequence)
{
	const std::string payload = Payload(4294967295u);
	EXPECT_LT(payload.size(), 32u);
	uint32_t sequence = 0;
	ASSERT_TRUE(ParsePayload(payload.data(), payload.size(), sequence));
	EXPECT_EQ(sequence, 4294967295u);
	ASSERT_TRUE(ParsePayload(Payload(7).data(), Payload(7).size(), sequence));
	EXPECT_EQ(sequence, 7u);
	EXPECT_FALSE(ParsePayload("hello", 5, sequence));
	EXPECT_FALSE(ParsePayload("GenOnlinePing x", 15, sequence));
	EXPECT_FALSE(ParsePayload("GenOnlinePing ", 14, sequence));
	EXPECT_FALSE(ParsePayload("GenOnlinePing 42949672950", 25, sequence));
}
