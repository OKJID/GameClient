#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

using namespace GenOnlineRealtime;

typedef RejectedTokenPolicy::Step Step;

static RestOutcome Refused()
{
	return MakeRestOutcome(true, 401, "");
}

TEST(GenOnlineRejectedToken, ARefusedTokenIsRenewed)
{
	RejectedTokenPolicy policy;
	EXPECT_EQ(policy.OnAnswer(Refused(), "a", "a", false), Step::Renew);
	EXPECT_FALSE(policy.IsRejected("a"));
}

TEST(GenOnlineRejectedToken, ATokenRenewedMeanwhileOnlyResends)
{
	RejectedTokenPolicy policy;
	EXPECT_EQ(policy.OnAnswer(Refused(), "a", "b", false), Step::Resend);
	EXPECT_FALSE(policy.IsRejected("b"));
}

TEST(GenOnlineRejectedToken, ASecondRefusalFinishes)
{
	RejectedTokenPolicy policy;
	EXPECT_EQ(policy.OnAnswer(Refused(), "b", "b", true), Step::Finish);
	EXPECT_TRUE(policy.IsRejected("b"));
	// Other calls with the refused token do not renew it either.
	EXPECT_EQ(policy.OnAnswer(Refused(), "b", "b", false), Step::Finish);
}

TEST(GenOnlineRejectedToken, AResentCallNeverSendsAThirdTime)
{
	RejectedTokenPolicy policy;
	EXPECT_EQ(policy.OnAnswer(Refused(), "b", "c", true), Step::Finish);
	EXPECT_FALSE(policy.IsRejected("c"));
}

TEST(GenOnlineRejectedToken, AFailedRenewalHoldsUntilANewToken)
{
	RejectedTokenPolicy policy;
	policy.OnRenewFailed("a");
	EXPECT_TRUE(policy.IsRejected("a"));
	EXPECT_EQ(policy.OnAnswer(Refused(), "a", "a", false), Step::Finish);
	EXPECT_FALSE(policy.IsRejected("b"));
	EXPECT_EQ(policy.OnAnswer(Refused(), "b", "b", false), Step::Renew);
}

TEST(GenOnlineRejectedToken, ASuccessClearsTheRefusal)
{
	RejectedTokenPolicy policy;
	policy.OnRenewFailed("a");
	EXPECT_EQ(policy.OnAnswer(MakeRestOutcome(true, 204, ""), "a", "a", false), Step::Finish);
	EXPECT_FALSE(policy.IsRejected("a"));
}

TEST(GenOnlineRejectedToken, OtherFailuresKeepTheToken)
{
	RejectedTokenPolicy policy;
	EXPECT_EQ(policy.OnAnswer(MakeRestOutcome(true, 403, ""), "a", "a", false), Step::Finish);
	EXPECT_EQ(policy.OnAnswer(MakeRestOutcome(true, 500, ""), "a", "a", false), Step::Finish);
	EXPECT_EQ(policy.OnAnswer(MakeRestOutcome(false, 0, ""), "a", "a", false), Step::Finish);
	EXPECT_EQ(policy.OnAnswer(MakeRestOutcome(true, 401, "{\"error\":\"session.not_registered\"}"), "a", "a", false), Step::Finish);
	EXPECT_FALSE(policy.IsRejected("a"));
}

TEST(GenOnlineRejectedToken, NoTokenIsNeverRejected)
{
	RejectedTokenPolicy policy;
	EXPECT_EQ(policy.OnAnswer(Refused(), "", "", false), Step::Finish);
	EXPECT_FALSE(policy.IsRejected(""));
}
