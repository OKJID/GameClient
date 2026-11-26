#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"

TEST(GenOnlineFailureText, LobbyRefusalsAreReadable)
{
	const nlohmann::json none = nlohmann::json::object();
	EXPECT_EQ(GenOnlineRealtimeBridge::FailureText("lobby.not_host", none), L"Only the host can change this.");
	EXPECT_EQ(GenOnlineRealtimeBridge::FailureText("lobby.already_started", none), L"The game has already started.");
	EXPECT_EQ(GenOnlineRealtimeBridge::FailureText("invalid_argument", nlohmann::json{{"field", "color"}}), L"That colour is already taken.");
	EXPECT_EQ(GenOnlineRealtimeBridge::FailureText("invalid_argument", nlohmann::json{{"field", "slots.color"}}), L"That colour is already taken.");
	EXPECT_EQ(GenOnlineRealtimeBridge::FailureText("invalid_argument", none), L"That value is not accepted.");
}
