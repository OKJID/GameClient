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

namespace
{

std::wstring Text(const char* code, const nlohmann::json& params = nlohmann::json::object())
{
	return GenOnlineRealtimeBridge::FailureText(code, params);
}

} // namespace

TEST(GenOnlineFailureText, ChatBlockedNamesTheCategory)
{
	EXPECT_EQ(Text("chat.blocked", {{"category", "extreme"}}), L"Your message was not sent because it contains a word that is never allowed in chat.");
	EXPECT_EQ(Text("chat.blocked", {{"category", "custom"}}), L"Your message was not sent because it breaks the chat rules.");
	EXPECT_EQ(Text("chat.blocked"), L"Your message was not sent because it breaks the chat rules.");
	EXPECT_EQ(Text("chat.blocked", {{"category", "slur"}}), L"Your message was not sent because it breaks the chat rules.");
	EXPECT_EQ(Text("chat.blocked", {{"category", "new_kind"}}), L"Your message was not sent because it breaks the chat rules.");
}

TEST(GenOnlineFailureText, ChatBlockedShowsTheStaffMessage)
{
	EXPECT_EQ(Text("chat.blocked", {{"category", "custom"}, {"message", "Links to other servers are not allowed."}}),
		L"Your message was not sent. Links to other servers are not allowed.");
	EXPECT_EQ(Text("chat.blocked", {{"category", "extreme"}, {"message", ""}}), L"Your message was not sent because it contains a word that is never allowed in chat.");
	EXPECT_EQ(Text("chat.blocked", {{"category", "custom"}, {"message", "Gr\xC3\xBC\xC3\x9F" "e."}}), std::wstring(L"Your message was not sent. Gr") + wchar_t(0x00FC) + wchar_t(0x00DF) + L"e.");
}

TEST(GenOnlineFailureText, NameReservedNamesTheCategory)
{
	EXPECT_EQ(Text("name.reserved", {{"category", "slur"}}), L"That name is not allowed because it contains a slur. Please choose another name.");
	EXPECT_EQ(Text("name.reserved", {{"category", "sexual"}}), L"That name is not allowed because it contains sexual content. Please choose another name.");
	EXPECT_EQ(Text("name.reserved", {{"category", "insult"}}), L"That name is not allowed because it contains an insult. Please choose another name.");
	EXPECT_EQ(Text("name.reserved", {{"category", "profanity"}}), L"That name is not allowed because it contains profanity. Please choose another name.");
	EXPECT_EQ(Text("name.reserved", {{"category", "impersonation"}}), L"That name is not allowed because it could be mistaken for staff or another known player. Please choose another name.");
	EXPECT_EQ(Text("name.reserved", {{"category", "reserved"}}), L"That name is reserved. Please choose another name.");
	EXPECT_EQ(Text("name.reserved", {{"category", "other"}}), L"That name is not allowed. Please choose another name.");
	EXPECT_EQ(Text("name.reserved"), L"That name is not allowed. Please choose another name.");
}

TEST(GenOnlineFailureText, ClanRefusalsAreReadable)
{
	EXPECT_EQ(Text("group.not_officer"), L"Only officers and the owner of the clan can do that.");
	EXPECT_EQ(Text("group.invite_limit"), L"The clan has too many open invites. Wait for answers or revoke one first.");
	EXPECT_EQ(Text("group.invite_missing"), L"That invite no longer exists.");
	EXPECT_EQ(Text("clan.already_member"), L"Already in a clan. A player can be in one clan at a time.");
	EXPECT_EQ(Text("clan.invite_not_friends"), L"You can only invite friends to your clan.");
	EXPECT_EQ(Text("clan.tag_invalid"), L"A clan tag has 2 to 5 letters or digits.");
	EXPECT_EQ(Text("clan.tag_taken"), L"That clan tag is already taken.");
}

TEST(GenOnlineFailureText, ClanAccountTooNewNamesTheDays)
{
	EXPECT_EQ(Text("clan.account_too_new", {{"days", 7}}), L"Your account must be 7 days old before you can create a clan.");
	EXPECT_EQ(Text("clan.account_too_new"), L"Your account is too new to create a clan.");
}

TEST(GenOnlineFailureText, ClanTagReservedReadsLikeAReservedName)
{
	EXPECT_EQ(Text("clan.tag_reserved", {{"category", "reserved"}}), L"That tag is reserved. Please choose another tag.");
	EXPECT_EQ(Text("clan.tag_reserved", {{"category", "slur"}}), L"That tag is not allowed because it contains a slur. Please choose another tag.");
	EXPECT_EQ(Text("clan.tag_reserved", {{"category", "impersonation"}}), L"That tag is not allowed because it could be mistaken for staff or another known player. Please choose another tag.");
	EXPECT_EQ(Text("clan.tag_reserved"), L"That tag is not allowed. Please choose another tag.");
	EXPECT_EQ(Text("clan.tag_reserved", {{"message", "Staff tags are kept."}}), L"That tag is not allowed. Staff tags are kept.");
}

TEST(GenOnlineFailureText, NameReservedShowsTheStaffMessageAndNeverAWord)
{
	EXPECT_EQ(Text("name.reserved", {{"category", "impersonation"}, {"message", "Clan tags of staff are not allowed."}}),
		L"That name is not allowed. Clan tags of staff are not allowed.");
	EXPECT_EQ(Text("name.reserved", {{"category", "slur"}, {"word", "badword"}}), L"That name is not allowed because it contains a slur. Please choose another name.");
}

TEST(GenOnlineFailureText, ParamsFillTheText)
{
	EXPECT_EQ(Text("chat.too_long", {{"max", 140}}), L"Your message is too long. Messages can have up to 140 characters.");
	EXPECT_EQ(Text("chat.too_long"), L"Your message is too long. Messages can have up to 140 characters.");
	EXPECT_EQ(Text("chat.rate_limited", {{"retry_after_ms", 2500}}), L"You are sending messages too quickly. Please wait 3 seconds.");
	EXPECT_EQ(Text("chat.rate_limited", {{"retry_after_ms", 400}}), L"You are sending messages too quickly. Please wait 1 second.");
	EXPECT_EQ(Text("chat.rate_limited"), L"You are sending messages too quickly. Please wait a moment.");
	EXPECT_EQ(Text("rate_limited", {{"retry_after_ms", 10000}}), L"You are sending reports too quickly. Please wait 10 seconds.");
	EXPECT_EQ(Text("rate_limited"), L"You are sending reports too quickly. Please wait a moment.");
	EXPECT_EQ(Text("chat.muted", {{"expires_at", nullptr}}), L"You are muted and cannot send messages.");
	EXPECT_EQ(Text("name.length", {{"min", 3}, {"max", 16}}), L"Your new name must be between 3 and 16 characters.");
	EXPECT_EQ(Text("group.full", {{"max", 8}}), L"The group is full. Groups can have up to 8 members.");
	EXPECT_EQ(Text("social.friend_list_full", {{"max", 200}}), L"Cannot send the friend request. A friends list is full. Lists can have up to 200 friends.");
	EXPECT_EQ(Text("social.friend_list_full"), L"Cannot send the friend request. A friends list is full.");
	EXPECT_EQ(Text("moderation.reason_too_long", {{"max", 500}}), L"The reason is too long. It can have up to 500 characters.");
	EXPECT_EQ(Text("moderation.reason_too_long"), L"The reason is too long. Please shorten it.");
	EXPECT_EQ(Text("lobby.not_ready", {{"missing", nlohmann::json::array({1, 2})}}), L"2 players are not ready yet.");
	EXPECT_EQ(Text("lobby.not_ready", {{"missing", nlohmann::json::array({7})}}), L"1 player is not ready yet.");
	EXPECT_EQ(Text("lobby.not_ready"), L"Not all players are ready yet.");
	EXPECT_EQ(Text("not_found", {{"what", "user"}}), L"That player could not be found.");
	EXPECT_EQ(Text("not_found", {{"what", "match"}}), L"That match could not be found.");
	EXPECT_EQ(Text("not_found", {{"what", "lobby"}}), L"That game could not be found. It may have closed.");
	EXPECT_EQ(Text("not_found", {{"what", "friend_request"}}), L"That friend request no longer exists.");
	EXPECT_EQ(Text("not_found"), L"That player could not be found.");
	EXPECT_EQ(Text("not_found", {{"what", "route"}}), L"Something went wrong. Please try again.");
	EXPECT_EQ(Text("invalid_argument", {{"field", "name"}}), L"That name is not accepted.");
	EXPECT_EQ(Text("invalid_argument", {{"field", "text"}}), L"That message cannot be sent.");
}

TEST(GenOnlineFailureText, EveryServiceCodeHasItsText)
{
	const struct
	{
		const char* code;
		const wchar_t* text;
	} cases[] = {
		{ "forbidden", L"You are not allowed to do that." },
		{ "session.not_registered", L"Your online session is not ready yet. Please wait a moment and try again." },
		{ "moderation.banned", L"You are banned from Generals Online." },
		{ "chat.muted", L"You are muted and cannot send messages." },
		{ "chat.room_locked", L"This room is locked. Only staff can post in it." },
		{ "chat.not_friends", L"You can only send messages to your friends." },
		{ "agreements.owed", L"Please accept the current Generals Online agreements first. Sign in again to see them." },
		{ "channel.unavailable", L"That room is not available." },
		{ "report.duplicate", L"You already reported that." },
		{ "match.result_closed", L"The time to report the result of this match is over." },
		{ "group.full", L"The group is full." },
		{ "group.not_owner", L"Only the group owner can do that." },
		{ "group.not_member", L"You are not a member of that group." },
		{ "name.invalid_characters", L"Your new name contains characters that are not allowed." },
		{ "name.whitespace", L"Your new name cannot start or end with a space or contain double spaces." },
		{ "name.taken", L"That name is already taken." },
		{ "name.managed", L"Your name is managed by Generals Online and cannot be changed here." },
		{ "name.unavailable", L"Names cannot be changed right now. Please try again later." },
		{ "lobby.full", L"This game is full." },
		{ "lobby.wrong_password", L"The password is wrong. Please check it and try again." },
		{ "lobby.not_host", L"Only the host can change this." },
		{ "lobby.not_member", L"You are not in that game." },
		{ "lobby.already_started", L"The game has already started." },
		{ "lobby.not_in_setup", L"Friends can only be invited while the game is in setup." },
		{ "lobby.already_member", L"This player is already in your game." },
		{ "lobby.blocked", L"You cannot join this game because of a block between you and a player in it." },
		{ "lobby.banned", L"The host has kept you out of this game." },
		{ "lobby.invite_pending", L"This player already has an invite to your game." },
		{ "lobby.invite_offline", L"This player is not in the game right now." },
		{ "lobby.friends_only", L"Only friends of the host can join this game." },
		{ "lobby.not_matched", L"Only matched players can join this quick match game." },
		{ "lobby.anticheat_mismatch", L"This game requires Easy Anti-Cheat." },
		{ "lobby.anticheat_required", L"Anti-cheat is not running. Start the game through the Generals Online launcher." },
		{ "lobby.easy_anticheat_unavailable", L"Easy Anti-Cheat is not running. Start the game through the Generals Online launcher." },
		{ "lobby.build_mismatch", L"This game runs a different game version." },
		{ "lobby.slot_occupied", L"That slot is already taken." },
		{ "lobby.mesh_incomplete", L"Not all players could connect to each other. Please try again." },
		{ "lobby.army_selection_disabled", L"This playlist plays random armies, so the army cannot be changed." },
		{ "matchmaking.not_queued", L"You are not searching for a match." },
		{ "matchmaking.already_queued", L"You are already searching for a match." },
		{ "matchmaking.invalid_playlist", L"That playlist is not available." },
		{ "matchmaking.too_few_maps", L"Select more maps." },
		{ "matchmaking.stats_unavailable", L"Your rating could not be loaded. Please try again later." },
		{ "social.blocked", L"That player cannot be added." },
		{ "moderation.target_offline", L"That player is not online." },
		{ "moderation.target_outranks", L"You cannot do that to a player of equal or higher rank." },
		{ "unauthorized", L"Your sign-in is no longer valid. Please sign in again." },
		{ "session.game_required", L"This needs a game session. Please sign in again." },
		{ "service.unavailable", L"The online service is busy right now. Please try again in a moment." },
		{ "conflict", L"Something changed at the same time. Please try again." },
		{ "linked_account.invalid_proof", L"The linked account could not be verified. Please try again." },
		{ "linked_account.mismatch", L"That linked account belongs to another Generals Online account." },
		{ "linked_account.in_use", L"Another player has already linked that account." },
		{ "linked_account.locked", L"This linked account is locked and cannot be changed." },
		{ "appeal.not_allowed", L"This sanction cannot be appealed." },
		{ "appeal.exists", L"You have already appealed this sanction." },
		{ "appeal.decided", L"This appeal has already been decided." },
	};
	for (const auto& entry : cases)
	{
		EXPECT_EQ(Text(entry.code), entry.text) << entry.code;
	}
}

TEST(GenOnlineFailureText, UnknownCodesGetAReadableTextWithoutTheCode)
{
	EXPECT_EQ(Text("something.new"), L"Something went wrong. Please try again.");
	EXPECT_EQ(Text("matchmaking.new_rule"), L"Something went wrong. Please try again.");
	EXPECT_EQ(Text("method_not_allowed"), L"Something went wrong. Please try again.");
	GenOnlineRealtime::RestOutcome outcome;
	outcome.delivered = true;
	outcome.status = 500;
	EXPECT_EQ(GenOnlineRealtimeBridge::FailureText(outcome), L"Something went wrong. Please try again.");
}

TEST(GenOnlineFailureText, NamesAFriendRequestTheServiceNoLongerHas)
{
	GenOnlineRealtime::RestOutcome gone;
	gone.delivered = true;
	gone.status = 404;
	gone.error.code = "not_found";
	gone.error.params = {{"what", "friend_request"}};
	EXPECT_TRUE(GenOnlineRealtime::IsMissingFriendRequest(gone));

	GenOnlineRealtime::RestOutcome otherMissing = gone;
	otherMissing.error.params = {{"what", "user"}};
	EXPECT_FALSE(GenOnlineRealtime::IsMissingFriendRequest(otherMissing));

	GenOnlineRealtime::RestOutcome undelivered = gone;
	undelivered.delivered = false;
	EXPECT_FALSE(GenOnlineRealtime::IsMissingFriendRequest(undelivered));
}
