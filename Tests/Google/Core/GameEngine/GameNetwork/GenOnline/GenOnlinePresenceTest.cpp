#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlinePresence.h"

TEST(GenOnlinePresence, OnlinePlayerShowsAwayWhileIdle)
{
	EXPECT_EQ(GenOnlinePresence::EffectiveStatus("online", true), "idle");
	EXPECT_EQ(GenOnlinePresence::EffectiveStatus("online", false), "online");
}

TEST(GenOnlinePresence, ChosenStatusOtherThanOnlineStaysWhileIdle)
{
	EXPECT_EQ(GenOnlinePresence::EffectiveStatus("invisible", true), "invisible");
	EXPECT_EQ(GenOnlinePresence::EffectiveStatus("do_not_disturb", true), "do_not_disturb");
	EXPECT_EQ(GenOnlinePresence::EffectiveStatus("idle", false), "idle");
}
