#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeObserverChat.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineObserverChat, PlayerHidesLineOfObserverWithoutPermission)
{
	EXPECT_FALSE(ShowsMatchChatLine(false, true, false));
}

TEST(GenOnlineObserverChat, PlayerSeesLineOfObserverWithPermission)
{
	EXPECT_TRUE(ShowsMatchChatLine(false, true, true));
}

TEST(GenOnlineObserverChat, ObserverSeesEveryLine)
{
	EXPECT_TRUE(ShowsMatchChatLine(true, true, false));
	EXPECT_TRUE(ShowsMatchChatLine(true, false, false));
}

TEST(GenOnlineObserverChat, PlayerSeesLineOfPlayer)
{
	EXPECT_TRUE(ShowsMatchChatLine(false, false, false));
}
