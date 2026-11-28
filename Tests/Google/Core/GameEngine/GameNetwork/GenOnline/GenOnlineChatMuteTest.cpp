#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeChatMute.h"

using namespace GenOnlineRealtime;

namespace
{
	const int64_t EXPIRY_MS = 1795860930000;

	std::string Bracketed(const std::string& utcText)
	{
		return "<" + utcText + ">";
	}
}

TEST(GenOnlineChatMute, ReadsServiceTimes)
{
	EXPECT_EQ(UtcTextToEpochMs("1970-01-01T00:00:00Z"), std::optional<int64_t>(0));
	EXPECT_EQ(UtcTextToEpochMs("2026-11-28T10:15:30Z"), std::optional<int64_t>(EXPIRY_MS));
	EXPECT_EQ(UtcTextToEpochMs("2026-11-28T10:15:30.250Z"), std::optional<int64_t>(EXPIRY_MS));
	EXPECT_FALSE(UtcTextToEpochMs("tomorrow").has_value());
	EXPECT_FALSE(UtcTextToEpochMs("2026-13-28T10:15:30Z").has_value());
	EXPECT_FALSE(UtcTextToEpochMs("").has_value());
}

TEST(GenOnlineChatMute, MutedUntilFieldSetsTheMute)
{
	EXPECT_FALSE(ChatMuteFromField(std::nullopt).IsActive(0));
	EXPECT_FALSE(ChatMuteFromField(std::string()).IsActive(0));

	const ChatMute mute = ChatMuteFromField(std::string("2026-11-28T10:15:30Z"));
	EXPECT_TRUE(mute.IsActive(EXPIRY_MS - 1));
	EXPECT_FALSE(mute.IsActive(EXPIRY_MS));
}

TEST(GenOnlineChatMute, NoticesMuteAndUnmuteTheLocalPlayer)
{
	ModerationNoticeEvent mute;
	mute.action = "mute";
	mute.expires_at = "2026-11-28T10:15:30Z";
	ChatMute own = OwnChatMuteAfterNotice(ChatMute(), mute);
	EXPECT_TRUE(own.IsActive(EXPIRY_MS - 1));
	EXPECT_FALSE(own.IsActive(EXPIRY_MS));

	ModerationNoticeEvent kick;
	kick.action = "kick";
	EXPECT_TRUE(OwnChatMuteAfterNotice(own, kick).IsActive(EXPIRY_MS - 1));

	ModerationNoticeEvent unmute;
	unmute.action = "unmute";
	EXPECT_FALSE(OwnChatMuteAfterNotice(own, unmute).IsActive(0));

	ModerationNoticeEvent openEnded;
	openEnded.action = "mute";
	const ChatMute unknownEnd = OwnChatMuteAfterNotice(ChatMute(), openEnded);
	EXPECT_TRUE(unknownEnd.IsActive(INT64_MAX - 1));
	EXPECT_FALSE(unknownEnd.until.has_value());
}

TEST(GenOnlineChatMute, MuteNoticeKeepsItsRoomLine)
{
	ModerationNoticeEvent mute;
	mute.action = "mute";
	mute.expires_at = "2026-11-28T10:15:30Z";
	EXPECT_EQ(ModerationNoticeText(mute, Bracketed), "A moderator muted you until <2026-11-28T10:15:30Z>.");
}

TEST(GenOnlineChatMute, BlockedSendSaysUntilWhen)
{
	EXPECT_EQ(MutedSendText(ChatMuteFromField(std::string("2026-11-28T10:15:30Z")), Bracketed), "You are muted until <2026-11-28T10:15:30Z>.");
	EXPECT_EQ(MutedSendText(ChatMuteUntil(std::nullopt), Bracketed), "You are muted.");
}

TEST(GenOnlineChatMute, OwnMuteBlocksOnlyOnlineSends)
{
	const ChatMute mute = ChatMuteFromField(std::string("2026-11-28T10:15:30Z"));
	EXPECT_TRUE(BlocksOwnMatchChat(true, mute, EXPIRY_MS - 1));
	EXPECT_FALSE(BlocksOwnMatchChat(true, mute, EXPIRY_MS));
	EXPECT_FALSE(BlocksOwnMatchChat(false, mute, EXPIRY_MS - 1));
	EXPECT_FALSE(BlocksOwnMatchChat(true, ChatMute(), 0));
}

TEST(GenOnlineChatMute, LinesOfMutedPlayersAreDroppedInOnlineGames)
{
	ChatMuteList mutes;
	mutes.Set(7, ChatMuteFromField(std::string("2026-11-28T10:15:30Z")));
	EXPECT_TRUE(DropsIncomingMatchChat(true, false, 7, mutes, EXPIRY_MS - 1));
	EXPECT_FALSE(DropsIncomingMatchChat(true, false, 7, mutes, EXPIRY_MS));
	EXPECT_FALSE(DropsIncomingMatchChat(false, false, 7, mutes, EXPIRY_MS - 1));
	EXPECT_FALSE(DropsIncomingMatchChat(true, true, 7, mutes, EXPIRY_MS - 1));
	EXPECT_FALSE(DropsIncomingMatchChat(true, false, 8, mutes, EXPIRY_MS - 1));

	mutes.Set(7, ChatMuteFromField(std::nullopt));
	EXPECT_FALSE(DropsIncomingMatchChat(true, false, 7, mutes, EXPIRY_MS - 1));

	mutes.Set(9, ChatMuteUntil(std::nullopt));
	mutes.Clear();
	EXPECT_FALSE(DropsIncomingMatchChat(true, false, 9, mutes, 0));
}

TEST(GenOnlineChatMute, ScopeNamesFollowTheContract)
{
	EXPECT_STREQ(MatchChatScopeName(MatchChatScope::Everyone), "everyone");
	EXPECT_STREQ(MatchChatScopeName(MatchChatScope::Allies), "allies");
	EXPECT_STREQ(MatchChatScopeName(MatchChatScope::Self), "self");
}

TEST(GenOnlineChatMute, RecipientsAreTheOtherPlayersOfTheMask)
{
	const std::vector<int64_t> slotUsers = { 11, 12, -1, 14, 15 };
	const int mask = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3);
	EXPECT_EQ(MatchChatRecipients(MatchChatScope::Everyone, mask, slotUsers, 0), (std::vector<int64_t>{ 12, 14 }));
	EXPECT_EQ(MatchChatRecipients(MatchChatScope::Allies, (1 << 0) | (1 << 4), slotUsers, 0), (std::vector<int64_t>{ 15 }));
	EXPECT_TRUE(MatchChatRecipients(MatchChatScope::Self, mask, slotUsers, 0).empty());
	EXPECT_EQ(MatchChatRecipients(MatchChatScope::Everyone, 1 << 9, slotUsers, 0), std::vector<int64_t>());
}

TEST(GenOnlineChatMute, MirrorTextIsTrimmedAndCapped)
{
	EXPECT_EQ(MatchChatText("  gg wp \t"), "gg wp");
	EXPECT_EQ(MatchChatText("   "), "");
	EXPECT_EQ(MatchChatText(std::string(200, 'a')), std::string(140, 'a'));

	std::string umlauts;
	for (int i = 0; i < 150; ++i)
	{
		umlauts += "\xC3\xBC";
	}
	const std::string capped = MatchChatText(umlauts);
	EXPECT_EQ(capped.size(), 280u);
	EXPECT_EQ(capped, umlauts.substr(0, 280));
}

TEST(GenOnlineChatMute, MirrorBodyAndPathFollowTheContract)
{
	MatchChatBody body;
	ASSERT_TRUE(BuildMatchChatBody(MatchChatScope::Allies, " hi ", (1 << 0) | (1 << 1), { 11, 12 }, 0, body));
	EXPECT_EQ(nlohmann::json(body).dump(), "{\"recipient_user_ids\":[12],\"scope\":\"allies\",\"text\":\"hi\"}");
	EXPECT_FALSE(BuildMatchChatBody(MatchChatScope::Everyone, "  ", 1, { 11 }, 0, body));
	EXPECT_EQ(RestMatchChatPath(42), "/api/v1/matches/42/chat");

	MatchChatResponse response;
	ASSERT_TRUE(MakeRestOutcome(true, 200, "{\"message_id\":\"9007199254740993\"}").Data(response));
	EXPECT_EQ(response.message_id, "9007199254740993");
}

TEST(GenOnlineChatMute, MirrorFailuresAreNamedForTheLog)
{
	EXPECT_EQ(MatchChatFailureText(MakeRestOutcome(false, 0, std::string())), "the service could not be reached");
	EXPECT_EQ(MatchChatFailureText(MakeRestOutcome(true, 429, "{\"error\":\"chat.rate_limited\",\"params\":{\"retry_after_ms\":1500}}")), "chat.rate_limited retry_after_ms 1500");
	EXPECT_EQ(MatchChatFailureText(MakeRestOutcome(true, 403, "{\"error\":\"chat.muted\",\"params\":{\"expires_at\":\"2026-11-28T10:15:30Z\"}}")), "chat.muted");
	EXPECT_EQ(MatchChatFailureText(MakeRestOutcome(true, 404, "{\"error\":\"not_found\",\"params\":{\"what\":\"match\"}}")), "not_found match");
	EXPECT_EQ(MatchChatFailureText(MakeRestOutcome(true, 400, "{\"error\":\"chat.too_long\",\"params\":{\"max\":140}}")), "chat.too_long max 140");
	EXPECT_EQ(MatchChatFailureText(MakeRestOutcome(true, 400, "{\"error\":\"invalid\",\"params\":{\"field\":\"recipient_user_ids\"}}")), "invalid recipient_user_ids");
	EXPECT_EQ(MatchChatFailureText(MakeRestOutcome(true, 502, "oops")), "status 502");
}

TEST(GenOnlineChatMute, WireTypesReadTheMuteFields)
{
	const LobbySlot slot = nlohmann::json::parse(
		"{\"index\":1,\"state\":\"player\",\"ready\":false,\"has_map\":true,\"side\":-1,\"color\":-1,\"team\":null,\"start_position\":-1,\"muted_until\":\"2026-11-28T10:15:30Z\"}").get<LobbySlot>();
	EXPECT_EQ(slot.muted_until, std::optional<std::string>("2026-11-28T10:15:30Z"));

	const LobbyMemberMuteEvent muted = nlohmann::json::parse("{\"lobby_id\":3,\"user_id\":7,\"muted_until\":\"2026-11-28T10:15:30Z\"}").get<LobbyMemberMuteEvent>();
	EXPECT_EQ(muted.lobby_id, 3);
	EXPECT_EQ(muted.user_id, 7);
	EXPECT_EQ(muted.muted_until, std::optional<std::string>("2026-11-28T10:15:30Z"));
	EXPECT_STREQ(LobbyMemberMuteEvent::EVENT, "LobbyMemberMute");

	const LobbyMemberMuteEvent unmuted = nlohmann::json::parse("{\"lobby_id\":3,\"user_id\":7}").get<LobbyMemberMuteEvent>();
	EXPECT_FALSE(unmuted.muted_until.has_value());

	MeChatMuteResponse me;
	ASSERT_TRUE(MakeRestOutcome(true, 200, "{\"id\":7,\"display_name\":\"x\",\"muted_until\":\"2026-11-28T10:15:30Z\"}").Data(me));
	EXPECT_EQ(me.muted_until, std::optional<std::string>("2026-11-28T10:15:30Z"));
	ASSERT_TRUE(MakeRestOutcome(true, 200, "{\"id\":7}").Data(me));
	EXPECT_FALSE(me.muted_until.has_value());

	const ModerationNoticeEvent unmute = nlohmann::json::parse("{\"action\":\"unmute\"}").get<ModerationNoticeEvent>();
	EXPECT_EQ(unmute.action, "unmute");
}

TEST(GenOnlineChatMute, MirrorLimitAllowsTwentyLinesPerRollingTenSeconds)
{
	MatchChatMirrorLimit limit;
	for (int i = 0; i < 20; ++i)
	{
		EXPECT_EQ(limit.Admit(1000 + i), MirrorAdmission::Allowed);
	}
	EXPECT_EQ(limit.Admit(1100), MirrorAdmission::StartsDropping);
	EXPECT_EQ(limit.Admit(1200), MirrorAdmission::Dropped);
	EXPECT_EQ(limit.Admit(10999), MirrorAdmission::Dropped);

	// The first line leaves the window at 11000, which frees exactly one slot.
	EXPECT_EQ(limit.Admit(11000), MirrorAdmission::Allowed);
	EXPECT_EQ(limit.Admit(11000), MirrorAdmission::StartsDropping);
	EXPECT_EQ(limit.Admit(11000), MirrorAdmission::Dropped);

	// A dropped burst logs again only after the limit recovered.
	EXPECT_EQ(limit.Admit(60000), MirrorAdmission::Allowed);
	for (int i = 0; i < 19; ++i)
	{
		EXPECT_EQ(limit.Admit(60001), MirrorAdmission::Allowed);
	}
	EXPECT_EQ(limit.Admit(60002), MirrorAdmission::StartsDropping);
}
