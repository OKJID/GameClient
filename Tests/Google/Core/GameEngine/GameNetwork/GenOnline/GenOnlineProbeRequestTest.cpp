#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineProbeRequest, WithoutFieldsStaysAPlainUrl)
{
	const ProbeRequestEvent event = nlohmann::json::parse(R"({"probe_id":"p1","url":"https://s3.test/put"})").get<ProbeRequestEvent>();
	EXPECT_EQ(event.probe_id, "p1");
	EXPECT_EQ(event.url, "https://s3.test/put");
	EXPECT_FALSE(event.fields.has_value());
}

TEST(GenOnlineProbeRequest, WithFieldsCarriesTheSignedForm)
{
	const ProbeRequestEvent event = nlohmann::json::parse(R"({"probe_id":"p2","url":"https://s3.test/bucket","fields":{"key":"screenshots/a.jpg","acl":"public-read"}})").get<ProbeRequestEvent>();
	ASSERT_TRUE(event.fields.has_value());
	EXPECT_EQ(event.fields->at("key"), "screenshots/a.jpg");
	EXPECT_EQ(event.fields->at("acl"), "public-read");
}

TEST(GenOnlineProbeRequest, NullFieldsReadAsEmpty)
{
	const ProbeRequestEvent event = nlohmann::json::parse(R"({"probe_id":"p3","url":"u","fields":null})").get<ProbeRequestEvent>();
	EXPECT_FALSE(event.fields.has_value());
}
