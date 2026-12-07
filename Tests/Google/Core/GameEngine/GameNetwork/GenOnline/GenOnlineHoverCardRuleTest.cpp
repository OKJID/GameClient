#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeHoverCardRule.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineHoverCardRule, CardShowsOnHoverWithoutAMenu)
{
	EXPECT_TRUE(ShouldShowHoverCard(false, true));
	EXPECT_FALSE(ShouldShowHoverCard(false, false));
}

TEST(GenOnlineHoverCardRule, NoCardWhileAMenuIsOpenAndHoverWorksAgainAfterwards)
{
	EXPECT_FALSE(ShouldShowHoverCard(true, true));
	EXPECT_TRUE(ShouldShowHoverCard(false, true));
}

TEST(GenOnlineHoverCardRule, OpenCardClosesWhenAMenuOpens)
{
	EXPECT_TRUE(ShouldHideHoverCard(true, true));
	EXPECT_FALSE(ShouldHideHoverCard(true, false));
	EXPECT_FALSE(ShouldHideHoverCard(false, true));
}
