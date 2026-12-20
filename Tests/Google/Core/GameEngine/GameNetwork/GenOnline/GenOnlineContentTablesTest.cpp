#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineContentTables.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

#include <string>

using namespace GenOnlineContentTables;

TEST(GenOnlineContentTables, RowOrderDoesNotChangeTheHash)
{
	EXPECT_EQ(HashRows({ { "B", 2 }, { "A", 1 }, { "C", 3 } }), HashRows({ { "A", 1 }, { "B", 2 }, { "C", 3 } }));
}

TEST(GenOnlineContentTables, FieldsNamesAndRowsChangeTheHash)
{
	const uint32_t base = HashRows({ { "A", 1 }, { "B", 2 } });
	EXPECT_NE(base, HashRows({ { "A", 1 }, { "B", 3 } }));
	EXPECT_NE(base, HashRows({ { "A", 1 }, { "C", 2 } }));
	EXPECT_NE(base, HashRows({ { "A", 1 } }));
	EXPECT_NE(HashRows({ { "AB", 1 }, { "C", 2 } }), HashRows({ { "A", 1 }, { "BC", 2 } }));
}

TEST(GenOnlineContentTables, UnknownOrUnloadedTablesHashNothing)
{
	uint32_t hash = 7;
	EXPECT_FALSE(HashTable("NoSuchTable", hash));
	EXPECT_FALSE(HashTable("AudioEvent", hash));
	EXPECT_FALSE(HashTable("ParticleSystem", hash));
	EXPECT_EQ(hash, 7u);
}

TEST(GenOnlineContentProbe, DigestOfNonceAndRowsMatchesTheFixedVector)
{
	const std::string nonce("\x01\x02\x03\x04", 4);
	const Rows rows = { { "B", 2 }, { "A", 1 } };
	EXPECT_EQ(ProbeDigest(nonce, CanonicalBytes(rows, 0, 1)), "24cb3913007a4ed9c276aafa5f47323f10eb4400772ba0e51494460b99df75db");
	EXPECT_EQ(ProbeDigest(nonce, CanonicalBytes(rows, 1, 2)), "1c18964874ed4ad6b0280e9b28b86e1c0be467a35814c71769d778db5deb06ba");
	const std::string otherNonce("\x01\x02\x03\x05", 4);
	const std::string bytes = CanonicalBytes(rows, 0, 1);
	const std::string a = ProbeDigest(otherNonce, bytes);
	const std::string b = ProbeDigest(nonce, bytes);
	EXPECT_NE(a, b);
}

TEST(GenOnlineContentProbe, SlicesPartitionTheSortedRows)
{
	const Rows rows = { { "C", 3 }, { "A", 1 }, { "B", 2 } };
	EXPECT_EQ(CanonicalBytes(rows, 0, 1).size(), 3u * (4u + 1u + 4u));
	EXPECT_EQ(CanonicalBytes(rows, 0, 2), CanonicalBytes({ { "A", 1 }, { "C", 3 } }, 0, 1));
	EXPECT_EQ(CanonicalBytes(rows, 1, 2), CanonicalBytes({ { "B", 2 } }, 0, 1));
	EXPECT_TRUE(CanonicalBytes(rows, 5, 8).empty());
}

TEST(GenOnlineContentProbe, UnloadedOrInvalidSelectorsGiveNoAnswer)
{
	std::string hash = "keep";
	EXPECT_FALSE(ContentProbeHash("AQIDBA==", "AudioEvent", 0, 4, hash));
	EXPECT_FALSE(ContentProbeHash("AQIDBA==", "NoSuchTable", 0, 4, hash));
	EXPECT_FALSE(ContentProbeHash("AQIDBA==", "AudioEvent", 4, 4, hash));
	EXPECT_FALSE(ContentProbeHash("AQIDBA==", "AudioEvent", 0, 0, hash));
	EXPECT_FALSE(ContentProbeHash("", "AudioEvent", 0, 4, hash));
	EXPECT_EQ(hash, "keep");
}

TEST(GenOnlineContentProbe, RequestReadsTheNonceAndSelector)
{
	const GenOnlineRealtime::ContentProbeRequestEvent event = nlohmann::json::parse(R"({"probe_id":"c-1","nonce":"AQIDBA==","selector":{"table":"AudioEvent","part":1,"parts":4}})").get<GenOnlineRealtime::ContentProbeRequestEvent>();
	EXPECT_EQ(event.probe_id, "c-1");
	EXPECT_EQ(event.nonce, "AQIDBA==");
	EXPECT_EQ(event.selector.table, "AudioEvent");
	EXPECT_EQ(event.selector.part, 1);
	EXPECT_EQ(event.selector.parts, 4);
}

TEST(GenOnlineContentProbe, ResponseCarriesTheIdAndHash)
{
	GenOnlineRealtime::ContentProbeResponseRequest response;
	response.probe_id = "c-1";
	response.hash = "ab";
	EXPECT_EQ(nlohmann::json(response).dump(), "{\"hash\":\"ab\",\"probe_id\":\"c-1\"}");
	EXPECT_STREQ(GenOnlineRealtime::ContentProbeResponseRequest::METHOD, "ContentProbeResponse");
}
