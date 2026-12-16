#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/ServiceEndpointPolicy.h"

using namespace ServiceConnection;

TEST(GenOnlineMatchDataProxy, AFormURLKeepsItsPath)
{
	EXPECT_EQ(ThroughMatchDataProxy("https://s3.de.io.cloud.ovh.net/genonline-matchdata-live", "matchdata.go.oldanal.com"),
		"https://matchdata.go.oldanal.com/genonline-matchdata-live");
}

TEST(GenOnlineMatchDataProxy, APresignedURLKeepsItsPathAndQueryByteForByte)
{
	const std::string query = "?X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=key%2F20261215%2Fde%2Fs3%2Faws4_request&X-Amz-Signature=ab%7Ecd";
	EXPECT_EQ(ThroughMatchDataProxy("https://s3.de.io.cloud.ovh.net/genonline-matchdata-test/probes/1/shot.jpg" + query, "matchdata.go.killtoll.dad"),
		"https://matchdata.go.killtoll.dad/genonline-matchdata-test/probes/1/shot.jpg" + query);
}

TEST(GenOnlineMatchDataProxy, OtherBucketsAndSchemesAreNotProxied)
{
	EXPECT_EQ(ThroughMatchDataProxy("https://s3.de.io.cloud.ovh.net/another-bucket/file", "matchdata.go.oldanal.com"), "");
	EXPECT_EQ(ThroughMatchDataProxy("http://s3.de.io.cloud.ovh.net/genonline-matchdata-live", "matchdata.go.oldanal.com"), "");
	EXPECT_EQ(ThroughMatchDataProxy("https://s3.de.io.cloud.ovh.net", "matchdata.go.oldanal.com"), "");
	EXPECT_EQ(ThroughMatchDataProxy("https://s3.de.io.cloud.ovh.net/genonline-matchdata-live", ""), "");
}

TEST(GenOnlineMatchDataProxy, EveryMirrorDomainHasAProxy)
{
	const std::vector<std::string> hosts = MatchDataProxyHosts();
	ASSERT_EQ(hosts.size(), 3u);
	for (const std::string& host : hosts)
		EXPECT_EQ(host.rfind("matchdata.go.", 0), 0u) << host;
}
