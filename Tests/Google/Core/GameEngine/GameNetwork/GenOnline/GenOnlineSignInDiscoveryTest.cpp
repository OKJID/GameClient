#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeSignIn.h"
#include "GameNetwork/GenOnline/ServiceEndpointPolicy.h"

using namespace GenOnlineRealtime;

static std::string Discovery(const std::string& issuer, const std::string& origin)
{
	return R"({"issuer":")" + issuer + R"(","authorization_endpoint":")" + origin + R"(/oauth/authorize","token_endpoint":")" + origin + R"(/oauth/token"})";
}

static bool Parse(const std::string& issuer, const std::string& origin, std::string& error)
{
	OpenIdConfiguration configuration;
	return ParseOpenIdConfiguration(Discovery(issuer, origin), origin, ServiceConnection::SignInIssuer(origin), configuration, error);
}

TEST(GenOnlineSignInDiscovery, LiveAcceptsItsSignInHostAsIssuer)
{
	std::string error;
	EXPECT_TRUE(Parse("https://login.generals.online/", "https://api.generals.online", error)) << error;
	EXPECT_TRUE(Parse("https://login.generals.online/", "https://api.go.oldanal.com", error)) << error;
}

TEST(GenOnlineSignInDiscovery, LiveRefusesItsOwnOriginAsIssuer)
{
	std::string error;
	EXPECT_FALSE(Parse("https://api.generals.online/", "https://api.generals.online", error));
	EXPECT_EQ(error, "discovery issuer does not match the service origin");
}

TEST(GenOnlineSignInDiscovery, TestKeepsItsOwnOriginAsIssuer)
{
	std::string error;
	EXPECT_TRUE(Parse("https://api-test.generals.online/", "https://api-test.generals.online", error)) << error;
	EXPECT_FALSE(Parse("https://login.generals.online/", "https://api-test.generals.online", error));
	EXPECT_EQ(error, "discovery issuer does not match the service origin");
}

TEST(GenOnlineSignInDiscovery, CustomServerKeepsItsOwnOriginAsIssuer)
{
	std::string error;
	EXPECT_TRUE(Parse("https://play.example.org", "https://play.example.org", error)) << error;
	EXPECT_FALSE(Parse("https://login.generals.online/", "https://play.example.org", error));
}
