#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeChannelChat.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeChatMute.h"

using namespace GenOnlineRealtime;

namespace
{
	std::string Bracketed(const std::string& utcText)
	{
		return "<" + utcText + ">";
	}

	ChannelInfo Room(std::optional<int64_t> slowModeSeconds, std::optional<bool> locked)
	{
		ChannelInfo room;
		room.id = 3;
		room.name = "Main";
		room.slow_mode_s = slowModeSeconds;
		room.locked = locked;
		return room;
	}
}

TEST(GenOnlineLiveControls, ChannelInfoReadsTheRoomRules)
{
	const ChannelInfo ruled = nlohmann::json::parse(
		"{\"id\":3,\"name\":\"Main\",\"parent_id\":1,\"show_all_matches\":false,\"slow_mode_s\":30,\"locked\":true}").get<ChannelInfo>();
	EXPECT_EQ(SlowModeSeconds(ruled), 30);
	EXPECT_TRUE(IsRoomLocked(ruled));

	const ChannelInfo open = nlohmann::json::parse("{\"id\":3,\"name\":\"Main\",\"parent_id\":null,\"show_all_matches\":false}").get<ChannelInfo>();
	EXPECT_EQ(SlowModeSeconds(open), 0);
	EXPECT_FALSE(IsRoomLocked(open));
	EXPECT_EQ(RoomRulesTag(open), "");
	EXPECT_EQ(RoomRulesText(open), "");
}

TEST(GenOnlineLiveControls, RoomRulesNameTheLockAndTheInterval)
{
	EXPECT_EQ(RoomRulesTag(Room(30, std::nullopt)), " (slow mode 30 seconds)");
	EXPECT_EQ(RoomRulesTag(Room(std::nullopt, true)), " (locked)");
	EXPECT_EQ(RoomRulesTag(Room(120, true)), " (locked, slow mode 2 minutes)");
	EXPECT_EQ(RoomRulesTag(Room(std::nullopt, false)), "");
	EXPECT_EQ(SlowModeIntervalText(1), "1 second");
	EXPECT_EQ(SlowModeIntervalText(90), "90 seconds");
	EXPECT_EQ(SlowModeIntervalText(3600), "1 hour");
	EXPECT_EQ(RoomRulesText(Room(60, true)), "This room is locked. Only staff can post in it. This room is in slow mode. You can post once every 1 minute.");
}

TEST(GenOnlineLiveControls, RulesChangeShowsOnlyWhatChanged)
{
	const ChannelInfo open = Room(std::nullopt, std::nullopt);
	EXPECT_EQ(RoomRulesChangeText(open, open), "");
	EXPECT_EQ(RoomRulesChangeText(open, Room(std::nullopt, false)), "");
	EXPECT_EQ(RoomRulesChangeText(open, Room(std::nullopt, true)), "This room is now locked. Only staff can post in it.");
	EXPECT_EQ(RoomRulesChangeText(Room(std::nullopt, true), open), "This room is no longer locked.");
	EXPECT_EQ(RoomRulesChangeText(open, Room(30, std::nullopt)), "This room is now in slow mode. You can post once every 30 seconds.");
	EXPECT_EQ(RoomRulesChangeText(Room(30, true), Room(30, true)), "");
	EXPECT_EQ(RoomRulesChangeText(Room(30, true), Room(10, true)), "This room is now in slow mode. You can post once every 10 seconds.");
	EXPECT_EQ(RoomRulesChangeText(Room(30, true), open), "This room is no longer locked. This room is no longer in slow mode.");
}

TEST(GenOnlineLiveControls, RoomMuteLeavesEveryOtherChatOpen)
{
	const ModerationNoticeEvent roomMute = nlohmann::json::parse(
		"{\"action\":\"mute\",\"reason\":\"spam\",\"expires_at\":\"2026-12-09T00:00:00Z\",\"channel_id\":\"channel:7\"}").get<ModerationNoticeEvent>();
	EXPECT_EQ(roomMute.channel_id, std::optional<std::string>("channel:7"));
	EXPECT_FALSE(OwnChatMuteAfterNotice(ChatMute(), roomMute).IsActive(0));

	const ChatMute serviceMute = ChatMuteUntil(std::string("2026-12-09T00:00:00Z"));
	const ModerationNoticeEvent roomUnmute = nlohmann::json::parse("{\"action\":\"unmute\",\"channel_id\":\"channel:7\"}").get<ModerationNoticeEvent>();
	EXPECT_TRUE(OwnChatMuteAfterNotice(serviceMute, roomUnmute).IsActive(0));

	const ModerationNoticeEvent serviceNotice = nlohmann::json::parse("{\"action\":\"mute\"}").get<ModerationNoticeEvent>();
	EXPECT_FALSE(serviceNotice.channel_id.has_value());
}

TEST(GenOnlineLiveControls, RoomMuteNoticeNamesTheRoom)
{
	ModerationNoticeEvent mute;
	mute.action = "mute";
	mute.reason = "spam";
	mute.expires_at = "2026-12-09T00:00:00Z";
	mute.channel_id = "channel:7";
	EXPECT_EQ(RoomModerationNoticeText(mute, "Main", Bracketed), "A moderator muted you in Main until <2026-12-09T00:00:00Z>: spam");

	ModerationNoticeEvent unmute;
	unmute.action = "unmute";
	unmute.channel_id = "channel:7";
	EXPECT_EQ(RoomModerationNoticeText(unmute, "Main", Bracketed), "A moderator lifted your mute in Main.");

	ChannelInfo room = Room(std::nullopt, std::nullopt);
	room.id = 7;
	EXPECT_EQ(ChannelNameOf({ room }, "channel:7"), "Main");
}
