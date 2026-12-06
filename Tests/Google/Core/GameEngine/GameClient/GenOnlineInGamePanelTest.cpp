#include <gtest/gtest.h>

#include "GameClient/GenOnlineInGamePanel.h"

TEST(GenOnlineInGamePanel, KeyOpensClosedPanelOnItsTab)
{
	const GenOnlineInGamePanelState closed = { FALSE, GENONLINE_PANEL_COMMUNICATOR };
	const GenOnlineInGamePanelState next = GenOnlineInGamePanelPressTab(closed, GENONLINE_PANEL_DIPLOMACY);
	EXPECT_TRUE(next.open);
	EXPECT_EQ(next.tab, GENONLINE_PANEL_DIPLOMACY);
}

TEST(GenOnlineInGamePanel, KeyOfAnotherTabSwitchesOpenPanel)
{
	const GenOnlineInGamePanelState open = { TRUE, GENONLINE_PANEL_COMMUNICATOR };
	const GenOnlineInGamePanelState next = GenOnlineInGamePanelPressTab(open, GENONLINE_PANEL_QUICK_OPTIONS);
	EXPECT_TRUE(next.open);
	EXPECT_EQ(next.tab, GENONLINE_PANEL_QUICK_OPTIONS);
}

TEST(GenOnlineInGamePanel, KeyOfOpenTabClosesPanel)
{
	const GenOnlineInGamePanelState open = { TRUE, GENONLINE_PANEL_DIPLOMACY, TRUE };
	EXPECT_FALSE(GenOnlineInGamePanelPressTab(open, GENONLINE_PANEL_DIPLOMACY).open);
}

TEST(GenOnlineInGamePanel, ClosedPanelKeepsNoOpenTabAfterClose)
{
	GenOnlineInGamePanelState state = { FALSE, GENONLINE_PANEL_COMMUNICATOR };
	state = GenOnlineInGamePanelPressTab(state, GENONLINE_PANEL_QUICK_OPTIONS);
	state = GenOnlineInGamePanelPressTab(state, GENONLINE_PANEL_QUICK_OPTIONS);
	EXPECT_FALSE(state.open);
	state = GenOnlineInGamePanelPressTab(state, GENONLINE_PANEL_QUICK_OPTIONS);
	EXPECT_TRUE(state.open);
	EXPECT_EQ(state.tab, GENONLINE_PANEL_QUICK_OPTIONS);
}

TEST(GenOnlineInGamePanel, FocusSkipsRowsThatTakeNoFocus)
{
	const Bool focusable[] = { FALSE, TRUE, FALSE, TRUE };
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 4, -1, 1), 1);
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 4, 1, 1), 3);
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 4, 3, -1), 1);
}

TEST(GenOnlineInGamePanel, FocusAboveFirstRowGoesToTabs)
{
	const Bool focusable[] = { FALSE, TRUE, TRUE };
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 3, 1, -1), -1);
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 3, -1, -1), -1);
}

TEST(GenOnlineInGamePanel, FocusStaysOnLastRow)
{
	const Bool focusable[] = { TRUE, TRUE, FALSE };
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 3, 1, 1), 1);
}

TEST(GenOnlineInGamePanel, FocusStaysOnTabsWithoutRows)
{
	const Bool focusable[] = { FALSE, FALSE };
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 2, -1, 1), -1);
	EXPECT_EQ(GenOnlineInGamePanelStepFocus(focusable, 0, -1, 1), -1);
}

TEST(GenOnlineInGamePanel, PlaceKeepsThePositionWhenTheContentFits)
{
	const GenOnlineInGamePanelPlacement place = GenOnlineInGamePanelPlace(100, 50, 200, 40, 500, 600);
	EXPECT_EQ(place.top, 100);
	EXPECT_EQ(place.pageHeight, 200);
}

TEST(GenOnlineInGamePanel, PlaceMovesUpForContentThatDoesNotFitBelow)
{
	const GenOnlineInGamePanelPlacement place = GenOnlineInGamePanelPlace(400, 50, 200, 40, 500, 600);
	EXPECT_EQ(place.top, 250);
	EXPECT_EQ(place.pageHeight, 200);
}

TEST(GenOnlineInGamePanel, PlaceScrollsContentTallerThanTheSpace)
{
	const GenOnlineInGamePanelPlacement place = GenOnlineInGamePanelPlace(100, 50, 900, 40, 500, 600);
	EXPECT_EQ(place.top, 0);
	EXPECT_EQ(place.pageHeight, 450);
}

TEST(GenOnlineInGamePanel, PlaceBelowTheLimitReachesTheScreenBottom)
{
	const GenOnlineInGamePanelPlacement place = GenOnlineInGamePanelPlace(480, 50, 60, 40, 500, 600);
	EXPECT_EQ(place.top, 480);
	EXPECT_EQ(place.pageHeight, 60);
}

TEST(GenOnlineInGamePanel, PlaceGivesTheSameSizeAfterATabChange)
{
	const GenOnlineInGamePanelPlacement chat = GenOnlineInGamePanelPlace(400, 50, 60, 40, 500, 600);
	const GenOnlineInGamePanelPlacement options = GenOnlineInGamePanelPlace(400, 50, 300, 40, 500, 600);
	const GenOnlineInGamePanelPlacement fresh = GenOnlineInGamePanelPlace(100, 50, 300, 40, 500, 600);
	EXPECT_EQ(chat.pageHeight, 60);
	EXPECT_EQ(options.pageHeight, fresh.pageHeight);
}

TEST(GenOnlineInGamePanel, PlayerWritesToAllAndAllies)
{
	GenOnlineMatchChatTarget targets[3];
	ASSERT_EQ(GenOnlineInGamePanelMatchChatTargets(TRUE, FALSE, FALSE, targets), 2);
	EXPECT_EQ(targets[0], GENONLINE_MATCH_CHAT_ALL);
	EXPECT_EQ(targets[1], GENONLINE_MATCH_CHAT_ALLIES);
}

TEST(GenOnlineInGamePanel, ObserverWritesToObservers)
{
	GenOnlineMatchChatTarget targets[3];
	ASSERT_EQ(GenOnlineInGamePanelMatchChatTargets(TRUE, TRUE, FALSE, targets), 1);
	EXPECT_EQ(targets[0], GENONLINE_MATCH_CHAT_OBSERVERS);
}

TEST(GenOnlineInGamePanel, MarkedObserverWritesToAll)
{
	GenOnlineMatchChatTarget targets[3];
	ASSERT_EQ(GenOnlineInGamePanelMatchChatTargets(TRUE, TRUE, TRUE, targets), 1);
	EXPECT_EQ(targets[0], GENONLINE_MATCH_CHAT_ALL);
}

TEST(GenOnlineInGamePanel, NoMatchChatWithoutOtherPlayers)
{
	GenOnlineMatchChatTarget targets[3];
	EXPECT_EQ(GenOnlineInGamePanelMatchChatTargets(FALSE, FALSE, FALSE, targets), 0);
}

namespace
{
	Int charWidths(const std::wstring& text)
	{
		return (Int)text.size();
	}
}

TEST(GenOnlineInGamePanel, WrapBreaksAtSpaces)
{
	const std::vector<std::wstring> lines = GenOnlineInGamePanelWrap(L"one two three four", 9, charWidths);
	ASSERT_EQ(lines.size(), 3u);
	EXPECT_EQ(lines[0], L"one two");
	EXPECT_EQ(lines[1], L"three");
	EXPECT_EQ(lines[2], L"four");
}

TEST(GenOnlineInGamePanel, WrapKeepsAShortLine)
{
	const std::vector<std::wstring> lines = GenOnlineInGamePanelWrap(L"hello", 9, charWidths);
	ASSERT_EQ(lines.size(), 1u);
	EXPECT_EQ(lines[0], L"hello");
}

TEST(GenOnlineInGamePanel, WrapGivesALongWordItsOwnLine)
{
	const std::vector<std::wstring> lines = GenOnlineInGamePanelWrap(L"a verylongwordhere b", 6, charWidths);
	ASSERT_EQ(lines.size(), 3u);
	EXPECT_EQ(lines[0], L"a");
	EXPECT_EQ(lines[1], L"verylongwordhere");
	EXPECT_EQ(lines[2], L"b");
}

TEST(GenOnlineInGamePanel, PlayerStatesMatchTheRetailDiplomacyScreen)
{
	EXPECT_EQ(GenOnlineInGamePanelPlayerState(TRUE, TRUE, FALSE), GENONLINE_PLAYER_ALIVE);
	EXPECT_EQ(GenOnlineInGamePanelPlayerState(TRUE, FALSE, FALSE), GENONLINE_PLAYER_DEFEATED);
	EXPECT_EQ(GenOnlineInGamePanelPlayerState(TRUE, FALSE, TRUE), GENONLINE_PLAYER_OBSERVER);
	EXPECT_EQ(GenOnlineInGamePanelPlayerState(FALSE, TRUE, FALSE), GENONLINE_PLAYER_LEFT);
	EXPECT_EQ(GenOnlineInGamePanelPlayerState(FALSE, FALSE, TRUE), GENONLINE_PLAYER_OBSERVER_LEFT);
}

TEST(GenOnlineInGamePanel, OpenPanelTakesTheKeyboardBackFromOtherWindows)
{
	EXPECT_TRUE(GenOnlineInGamePanelTakesKeyboard(TRUE, GENONLINE_KEYBOARD_NOBODY, FALSE));
	EXPECT_TRUE(GenOnlineInGamePanelTakesKeyboard(TRUE, GENONLINE_KEYBOARD_OTHER_WINDOW, FALSE));
}

TEST(GenOnlineInGamePanel, OpenPanelLeavesTheKeyboardToTextFieldsAndModalScreens)
{
	EXPECT_FALSE(GenOnlineInGamePanelTakesKeyboard(TRUE, GENONLINE_KEYBOARD_TEXT_FIELD, FALSE));
	EXPECT_FALSE(GenOnlineInGamePanelTakesKeyboard(TRUE, GENONLINE_KEYBOARD_NOBODY, TRUE));
	EXPECT_FALSE(GenOnlineInGamePanelTakesKeyboard(TRUE, GENONLINE_KEYBOARD_PANEL, FALSE));
	EXPECT_FALSE(GenOnlineInGamePanelTakesKeyboard(FALSE, GENONLINE_KEYBOARD_NOBODY, FALSE));
}

TEST(GenOnlineInGamePanel, ReleaseActsOnlyAfterItsPressReachedThePanel)
{
	const UnsignedByte enter = 0x1C;
	const UnsignedByte up = 0xC8;
	UnsignedByte pressed = 0;
	// The press went to the chat line, so the release that reaches the panel opens nothing.
	EXPECT_FALSE(GenOnlineInGamePanelReleaseActs(pressed, enter, FALSE));
	EXPECT_FALSE(GenOnlineInGamePanelReleaseActs(pressed, enter, TRUE));
	EXPECT_FALSE(GenOnlineInGamePanelReleaseActs(pressed, enter, TRUE));
	EXPECT_TRUE(GenOnlineInGamePanelReleaseActs(pressed, enter, FALSE));
	EXPECT_FALSE(GenOnlineInGamePanelReleaseActs(pressed, enter, FALSE));
	// The release of another key keeps the pending press.
	EXPECT_FALSE(GenOnlineInGamePanelReleaseActs(pressed, enter, TRUE));
	EXPECT_FALSE(GenOnlineInGamePanelReleaseActs(pressed, up, FALSE));
	EXPECT_TRUE(GenOnlineInGamePanelReleaseActs(pressed, enter, FALSE));
}

TEST(GenOnlineInGamePanel, KeyOfOpenTabTakesTheKeyboardBackInsteadOfClosing)
{
	const GenOnlineInGamePanelState open = { TRUE, GENONLINE_PANEL_DIPLOMACY, FALSE };
	const GenOnlineInGamePanelState next = GenOnlineInGamePanelPressTab(open, GENONLINE_PANEL_DIPLOMACY);
	EXPECT_TRUE(next.open);
	EXPECT_TRUE(next.keyboard);
	EXPECT_EQ(next.tab, GENONLINE_PANEL_DIPLOMACY);
}

TEST(GenOnlineInGamePanel, KeyOfOpenTabClosesThePanelThatHasTheKeyboard)
{
	const GenOnlineInGamePanelState open = { TRUE, GENONLINE_PANEL_DIPLOMACY, TRUE };
	EXPECT_FALSE(GenOnlineInGamePanelPressTab(open, GENONLINE_PANEL_DIPLOMACY).open);
}
