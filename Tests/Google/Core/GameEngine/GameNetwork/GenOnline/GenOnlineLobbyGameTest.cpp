#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

template <class T>
static T WithGame(const char* game)
{
	nlohmann::json json = T();
	if (game != nullptr)
		json["game"] = game;
	else
		json.erase("game");
	return json.get<T>();
}

TEST(GenOnlineLobbyGame, TheLobbyListEntryReadsTheGameOfTheHost)
{
	EXPECT_EQ(WithGame<GenOnlineRealtime::LobbySummary>("generals").game, std::optional<std::string>("generals"));
	EXPECT_EQ(WithGame<GenOnlineRealtime::LobbySummary>(nullptr).game, std::nullopt);
}

TEST(GenOnlineLobbyGame, TheLobbyStateReadsTheGameOfTheHost)
{
	EXPECT_EQ(WithGame<GenOnlineRealtime::LobbyState>("zerohour").game, std::optional<std::string>("zerohour"));
	EXPECT_EQ(WithGame<GenOnlineRealtime::LobbyState>(nullptr).game, std::nullopt);
}
