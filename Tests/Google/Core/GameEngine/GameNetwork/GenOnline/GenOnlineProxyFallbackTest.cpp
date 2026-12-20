#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/ServiceConnectionPolicy.h"

using namespace ServiceConnection;

static ProxyRoute Proxy(const std::string& url)
{
	return {url, false, true};
}

TEST(GenOnlineProxyFallback, AutomaticPolicyErrorUsesDirectAccess)
{
	ResolvedProxyPolicy failed;
	failed.error = "Unable to download the PAC script.";
	failed.failurePhase = "proxy-pac";
	failed.nativeError = 12167;
	const ResolvedProxyPolicy result = WithDirectFallback(failed, "automatic");
	EXPECT_TRUE(result.error.empty());
	EXPECT_TRUE(result.failurePhase.empty());
	ASSERT_EQ(result.routes.size(), 1u);
	EXPECT_TRUE(result.routes.front().direct);
	EXPECT_EQ(result.fallbackReason, "The system proxy policy failed (Unable to download the PAC script.); using direct access.");
	EXPECT_EQ(result.nativeError, 12167u);
	EXPECT_EQ(result.source, "Direct");
}

TEST(GenOnlineProxyFallback, AutomaticProxyRoutesEndWithDirectAccess)
{
	ResolvedProxyPolicy policy;
	policy.routes = {Proxy("http://proxy.example:8080")};
	const ResolvedProxyPolicy result = WithDirectFallback(policy, "automatic");
	ASSERT_EQ(result.routes.size(), 2u);
	EXPECT_EQ(result.routes.front().url, "http://proxy.example:8080");
	EXPECT_TRUE(result.routes.back().direct);
}

TEST(GenOnlineProxyFallback, AutomaticPolicyWithDirectRouteIsUnchanged)
{
	ResolvedProxyPolicy policy;
	policy.routes = {Proxy("http://proxy.example:8080"), ProxyRoute()};
	EXPECT_EQ(WithDirectFallback(policy, "automatic").routes.size(), 2u);
}

TEST(GenOnlineProxyFallback, CustomProxyNeverFallsBack)
{
	ResolvedProxyPolicy policy;
	policy.routes = {Proxy("http://proxy.example:8080")};
	EXPECT_EQ(WithDirectFallback(policy, "custom").routes.size(), 1u);
	ResolvedProxyPolicy failed;
	failed.error = "Invalid proxy address.";
	const ResolvedProxyPolicy result = WithDirectFallback(failed, "custom");
	EXPECT_EQ(result.error, "Invalid proxy address.");
	EXPECT_TRUE(result.routes.empty());
}

TEST(GenOnlineProxyFallback, EarlierRoutesLeaveTimeForTheNext)
{
	EXPECT_EQ(RouteConnectTimeoutMs(30000, false), 5000);
	EXPECT_EQ(RouteConnectTimeoutMs(3000, false), 1500);
	EXPECT_EQ(RouteConnectTimeoutMs(5000, false), 2500);
	EXPECT_EQ(RouteConnectTimeoutMs(30000, true), 30000);
}

TEST(GenOnlineProxyFallback, ConnectTimeoutTriesTheNextRoute)
{
	EXPECT_TRUE(IsPreConnectionFailure(CURLE_OPERATION_TIMEDOUT));
	EXPECT_TRUE(IsPreConnectionFailure(CURLE_COULDNT_CONNECT));
	EXPECT_TRUE(IsPreConnectionFailure(CURLE_COULDNT_RESOLVE_PROXY));
	EXPECT_TRUE(IsPreConnectionFailure(CURLE_COULDNT_RESOLVE_HOST));
	EXPECT_FALSE(IsPreConnectionFailure(CURLE_SSL_CONNECT_ERROR));
}
