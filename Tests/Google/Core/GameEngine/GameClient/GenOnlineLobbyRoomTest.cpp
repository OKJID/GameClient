#include <gtest/gtest.h>

#include "GameClient/GenOnlineLobbyRoom.h"

TEST(GenOnlineRosterGroup, PutsAPlayerInTheFirstGroupThatFits)
{
	EXPECT_EQ(GenOnlineRosterGroupOf(true, true, true), ROSTER_FRIENDS);
	EXPECT_EQ(GenOnlineRosterGroupOf(false, true, true), ROSTER_CLAN);
	EXPECT_EQ(GenOnlineRosterGroupOf(false, false, true), ROSTER_STAFF);
	EXPECT_EQ(GenOnlineRosterGroupOf(false, false, false), ROSTER_EVERYONE);
}
