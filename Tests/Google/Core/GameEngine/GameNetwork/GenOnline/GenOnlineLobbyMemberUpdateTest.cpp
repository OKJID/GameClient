#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeLobbyMember.h"

using namespace GenOnlineRealtime;

namespace
{
	LobbyState TwoPlayerLobby()
	{
		LobbyState lobby;
		lobby.id = 7;
		for (int64_t id : { 11, 22 })
		{
			LobbySlot slot;
			slot.index = (int)lobby.slots.size();
			slot.state = "player";
			Member member;
			member.id = id;
			member.name = "Player" + std::to_string(id);
			member.client = std::string("game");
			slot.member = member;
			lobby.slots.push_back(slot);
		}
		LobbySlot open;
		open.index = 2;
		open.state = "open";
		lobby.slots.push_back(open);
		return lobby;
	}
}

TEST(GenOnlineLobbyMemberUpdate, RenameReachesTheSlot)
{
	LobbyState lobby = TwoPlayerLobby();
	Member renamed;
	renamed.id = 22;
	renamed.name = "NewName";
	renamed.tag = std::string("0042");
	renamed.client = std::string("launcher");

	EXPECT_TRUE(UpdateLobbySlotMember(lobby, renamed));
	EXPECT_EQ(lobby.slots[1].member->name, "NewName");
	EXPECT_EQ(lobby.slots[1].member->tag, std::optional<std::string>("0042"));
	EXPECT_EQ(lobby.slots[1].member->client, std::optional<std::string>("game"));
	EXPECT_EQ(lobby.slots[0].member->name, "Player11");
}

TEST(GenOnlineLobbyMemberUpdate, IgnoresStrangersAndRepeats)
{
	LobbyState lobby = TwoPlayerLobby();
	Member stranger;
	stranger.id = 33;
	stranger.name = "Someone";
	EXPECT_FALSE(UpdateLobbySlotMember(lobby, stranger));

	Member renamed = *lobby.slots[0].member;
	renamed.name = "Renamed";
	EXPECT_TRUE(UpdateLobbySlotMember(lobby, renamed));
	EXPECT_FALSE(UpdateLobbySlotMember(lobby, renamed));
}
