#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeDirectMessages.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineMatchPrivateMessage, RefusesMemberOfTheRunningMatch)
{
	const std::vector<int64_t> matchUsers = { 11, 22, 33 };
	EXPECT_TRUE(BlocksPrivateMessageInMatch(true, matchUsers, 22));
}

TEST(GenOnlineMatchPrivateMessage, AllowsUserOutsideTheMatch)
{
	const std::vector<int64_t> matchUsers = { 11, 22, 33 };
	EXPECT_FALSE(BlocksPrivateMessageInMatch(true, matchUsers, 44));
}

TEST(GenOnlineMatchPrivateMessage, AllowsEveryoneOutsideAMatch)
{
	const std::vector<int64_t> matchUsers = { 11, 22, 33 };
	EXPECT_FALSE(BlocksPrivateMessageInMatch(false, matchUsers, 22));
}

TEST(GenOnlineMatchPrivateMessage, ServiceReasonHasTheSameText)
{
	EXPECT_STREQ(REASON_CHAT_SAME_MATCH, "chat.same_match");
	EXPECT_STRNE(MATCH_PRIVATE_MESSAGE_TEXT, L"");
}
