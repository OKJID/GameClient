#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeDirectMessages.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeLobbyInviteCard.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineLobbyInviteCard, OpenInviteIsPendingUntilItExpires)
{
	LobbyInviteCard card;
	card.expiresAt = "2026-12-02T10:05:00Z";
	EXPECT_EQ(LobbyInviteStateOf(card, "2026-12-02T10:00:00Z"), LobbyInviteState::Pending);
	EXPECT_EQ(LobbyInviteStateOf(card, "2026-12-02T10:05:00Z"), LobbyInviteState::Expired);
	EXPECT_EQ(LobbyInviteStateOf(card, "2026-12-02T11:00:00Z"), LobbyInviteState::Expired);
}

TEST(GenOnlineLobbyInviteCard, ActedBeatsExpiredAndNoExpiryNeverExpires)
{
	LobbyInviteCard card;
	card.acted = true;
	card.expiresAt = "2026-12-02T10:05:00Z";
	EXPECT_EQ(LobbyInviteStateOf(card, "2026-12-03T00:00:00Z"), LobbyInviteState::Acted);
	LobbyInviteCard open;
	EXPECT_EQ(LobbyInviteStateOf(open, "2030-01-01T00:00:00Z"), LobbyInviteState::Pending);
}

TEST(GenOnlineLobbyInviteCard, NoteKeepsTheCardAndMarksItActed)
{
	DirectConversation conversation(DirectMessageChannel(5));
	LobbyInviteCard card;
	card.lobbyName = "Alpine Assault";
	card.players = 1;
	card.maxPlayers = 2;
	conversation.AddNote(L"invite", 77, card);
	ASSERT_EQ(conversation.Lines().size(), 1u);
	EXPECT_EQ(conversation.Lines()[0].invite.lobbyName, "Alpine Assault");
	EXPECT_FALSE(conversation.Lines()[0].invite.acted);
	EXPECT_TRUE(conversation.MarkInviteActed(77));
	EXPECT_TRUE(conversation.Lines()[0].invite.acted);
	EXPECT_FALSE(conversation.MarkInviteActed(78));
}
