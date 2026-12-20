#include <gtest/gtest.h>

#include "GameClient/GenOnlineChatWrap.h"

TEST(GenOnlineSlotChatColour, SlotColourColoursOnlyTheName)
{
	GenOnlineChatLineParts parts;
	parts.nameColor = 111;
	GenOnlineApplySlotChatColor(parts, 3, 8, 333, FALSE, 777);
	EXPECT_EQ(parts.nameColor, 333);
}

TEST(GenOnlineSlotChatColour, RandomSlotShowsTheNameInTheDefaultColour)
{
	GenOnlineChatLineParts parts;
	parts.nameColor = 111;
	GenOnlineApplySlotChatColor(parts, -1, 8, 333, FALSE, 777);
	EXPECT_EQ(parts.nameColor, 777);
}

TEST(GenOnlineSlotChatColour, ColourOutsideTheListShowsTheDefaultColour)
{
	GenOnlineChatLineParts parts;
	parts.nameColor = 111;
	GenOnlineApplySlotChatColor(parts, 8, 8, 333, FALSE, 777);
	EXPECT_EQ(parts.nameColor, 777);
}

TEST(GenOnlineSlotChatColour, ObserverShowsTheDefaultColourEvenWithASlotColour)
{
	GenOnlineChatLineParts parts;
	GenOnlineApplySlotChatColor(parts, 3, 8, 333, TRUE, 777);
	EXPECT_EQ(parts.nameColor, 777);
}

TEST(GenOnlineSlotChatColour, RoleKeepsItsOwnColour)
{
	GenOnlineChatLineParts parts;
	parts.roleColor = 444;
	GenOnlineApplySlotChatColor(parts, 0, 8, 333, FALSE, 777);
	EXPECT_EQ(parts.roleColor, 444);
}

TEST(GenOnlineRoomChatColour, NameIsTheChatColourAndTextIsWhite)
{
	GenOnlineChatLineParts parts;
	parts.nameColor = 111;
	Color line = 222;
	GenOnlineApplyRoomChatColor(parts, line, 555, 999);
	EXPECT_EQ(parts.nameColor, 555);
	EXPECT_EQ(line, 999);
}

TEST(GenOnlineRoomChatColour, OwnAndOtherLinesShareOneColour)
{
	GenOnlineChatLineParts own;
	own.nameColor = 777;
	GenOnlineChatLineParts other;
	other.nameColor = 888;
	Color ownLine = 1;
	Color otherLine = 2;
	GenOnlineApplyRoomChatColor(own, ownLine, 555, 999);
	GenOnlineApplyRoomChatColor(other, otherLine, 555, 999);
	EXPECT_EQ(ownLine, otherLine);
	EXPECT_EQ(own.nameColor, other.nameColor);
}

TEST(GenOnlineRoomChatColour, RoleKeepsTheNameColour)
{
	GenOnlineChatLineParts parts;
	parts.role = UnicodeString(L"MOD");
	parts.nameColor = 444;
	Color line = 222;
	GenOnlineApplyRoomChatColor(parts, line, 555, 999);
	EXPECT_EQ(line, 999);
	EXPECT_EQ(parts.nameColor, 444);
}
