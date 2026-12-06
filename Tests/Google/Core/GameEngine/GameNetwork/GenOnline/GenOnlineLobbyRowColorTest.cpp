#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeLobbyRowColor.h"

using namespace GenOnlineRealtime;

namespace
{
constexpr uint32_t CHAT = 100;
constexpr uint32_t IGNORED = 200;
constexpr uint32_t IDLE = 300;
constexpr uint32_t ROLE = 400;
}

TEST(GenOnlineLobbyRowColor, PlayerWithoutARoleDrawsTheChatColourOnEveryClient)
{
	// The local player and another player are the same input, so no client draws them apart.
	EXPECT_EQ(LobbyRowNameColor(false, 0, false, false, CHAT, IGNORED, IDLE), CHAT);
}

TEST(GenOnlineLobbyRowColor, RoleKeepsItsColourEvenForAnIgnoredPlayer)
{
	EXPECT_EQ(LobbyRowNameColor(true, ROLE, false, false, CHAT, IGNORED, IDLE), ROLE);
	EXPECT_EQ(LobbyRowNameColor(true, ROLE, true, false, CHAT, IGNORED, IDLE), ROLE);
}

TEST(GenOnlineLobbyRowColor, IgnoredWithoutARoleAndIdleDim)
{
	EXPECT_EQ(LobbyRowNameColor(false, 0, true, false, CHAT, IGNORED, IDLE), IGNORED);
	EXPECT_EQ(LobbyRowNameColor(false, 0, false, true, CHAT, IGNORED, IDLE), IDLE);
	EXPECT_EQ(LobbyRowNameColor(true, ROLE, false, true, CHAT, IGNORED, IDLE), IDLE);
}
