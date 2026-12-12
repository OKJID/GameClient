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

TEST(GenOnlineSignInDiscovery, LiveReadsDiscoveryFromItsSignInHost)
{
	EXPECT_EQ(ServiceConnection::SignInDiscoveryURL("https://api.generals.online"), "https://login.generals.online/.well-known/openid-configuration");
	EXPECT_EQ(ServiceConnection::SignInDiscoveryURL("https://api.go.oldanal.com"), "https://login.generals.online/.well-known/openid-configuration");
}

TEST(GenOnlineSignInDiscovery, OtherServicesReadDiscoveryFromTheirOwnOrigin)
{
	EXPECT_EQ(ServiceConnection::SignInDiscoveryURL("https://api-test.generals.online"), "https://api-test.generals.online/.well-known/openid-configuration");
	EXPECT_EQ(ServiceConnection::SignInDiscoveryURL("https://play.example.org"), "https://play.example.org/.well-known/openid-configuration");
}

TEST(GenOnlineSignInDiscovery, LiveAcceptsTheEndpointsOfItsSignInHost)
{
	OpenIdConfiguration configuration;
	std::string error;
	const std::string login = "https://login.generals.online";
	EXPECT_TRUE(ParseOpenIdConfiguration(Discovery("https://login.generals.online/", login), login, ServiceConnection::SignInIssuer("https://api.generals.online"), configuration, error)) << error;
	EXPECT_EQ(configuration.authorization_endpoint, "https://login.generals.online/oauth/authorize");
}

static OpenIdConfiguration ParseNamed(const std::string& nameJson)
{
	const std::string origin = "https://play.example.org";
	std::string body = Discovery(origin, origin);
	body.insert(body.size() - 1, R"(,"service_name":)" + nameJson);
	OpenIdConfiguration configuration;
	std::string error;
	EXPECT_TRUE(ParseOpenIdConfiguration(body, origin, ServiceConnection::SignInIssuer(origin), configuration, error)) << error;
	return configuration;
}

TEST(GenOnlineSignInDiscovery, ReadsTheServiceName)
{
	EXPECT_EQ(ParseNamed(R"("Generals Online")").service_name, "Generals Online");
}

TEST(GenOnlineSignInDiscovery, DropsAServiceNameItCannotShow)
{
	EXPECT_EQ(ParseNamed(R"("line\nbreak")").service_name, "");
	EXPECT_EQ(ParseNamed("\"" + std::string(SERVICE_NAME_MAX_BYTES + 1, 'x') + "\"").service_name, "");
	EXPECT_EQ(ParseNamed("42").service_name, "");
}

TEST(GenOnlineSignInCallbackPage, EscapesTheServiceName)
{
	const std::string page = CallbackPage(true, "You're signed in", "Close this tab.", "<b>Evil</b> & co");
	EXPECT_EQ(page.find("<b>Evil"), std::string::npos);
	EXPECT_NE(page.find("&lt;b&gt;Evil&lt;/b&gt; &amp; co"), std::string::npos);
	EXPECT_NE(page.find("class=\"ok\""), std::string::npos);
}

TEST(GenOnlineSignInCallbackPage, LeavesTheBrandOutWithoutAName)
{
	const std::string page = CallbackPage(false, "Sign-in didn't finish", "Try again.", "");
	EXPECT_EQ(page.find("class=\"brand\""), std::string::npos);
	EXPECT_NE(page.find("<title>Sign-in didn&#39;t finish</title>"), std::string::npos);
	EXPECT_NE(page.find("class=\"fail\""), std::string::npos);
}
