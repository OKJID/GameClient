/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// The communicator: a window that drops from the communicator button of the dock with the local player and the Messages,
// Friends and Clan tabs. Messages is a conversation list beside the open conversation. A player under the mouse shows the mini
// profile hover card and a click on a player opens the menu of actions. It is the buddy overlay layout, whose one window this
// file draws and drives.

#include "PreRTS.h"

#include "GameClient/GenOnlineChatWrap.h"
#include "GameClient/GenOnlineMenuColor.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/GenOnlineDockChat.h"
#include "GameClient/GenOnlineInGamePanel.h"
#include "GameClient/GenOnlineMenus.h"
#include "GameClient/GenOnlineMiniProfile.h"
#include "GameClient/GenOnlineSanctionDialog.h"
#include "GameClient/GenOnlineUserSection.h"

#include "Common/GOUIColors.h"
#include "Common/PlayerTemplate.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/Image.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MessageBox.h"
#include "GameClient/Mouse.h"
#include "GameClient/WindowLayout.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineOpenWindows.h"
#include "GameNetwork/GenOnline/GenOnlineLobbyInterface.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/GenOnlineRoomsInterface.h"
#include "GameNetwork/GenOnline/GenOnlineSocialInterface.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeFriendGroups.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeLobbyInviteCard.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeNameTag.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeWindowPlacement.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <unordered_set>
#include <vector>

namespace
{

// 800x600 layout units at the sizes of the menus (20 unit controls, 24 unit tabs, 10 and 8 point text), every size and gap a multiple of 4 like the layout grid, with the window keeping its right edge on the communicator button and its top under the dock.
constexpr Int WINDOW_WIDTH = 400;
constexpr Int LIST_WIDTH = 172;
constexpr Int CONVERSATION_HEADER = 32;
constexpr Int NEW_CHAT_ROW = 28;
constexpr Int CLAN_HEADER = 40;
constexpr Int INVITE_CARD = 48;
// A display this narrow shows the list or the conversation, never both.
constexpr Int NARROW_DISPLAY_WIDTH = 1024;
constexpr Int WINDOW_HEIGHT = 424;
constexpr Int WINDOW_MIN_BOTTOM_GAP = 8;
constexpr Int DOCK_GAP = 4;
constexpr Int PAD = 8;
constexpr Int HEADER = 32;
constexpr Int TABS = 24;
constexpr Int SEARCH = 20;
constexpr Int TAG_WIDTH = 56;
constexpr Int BUTTON_GAP = 4;
constexpr Int GROUP = 20;
constexpr Int ROW = 28;
constexpr Int FOOTER = 20;
constexpr Int BUTTON_HEIGHT = 20;
constexpr Int EMBLEM = 20;
constexpr Int HEADER_EMBLEM = 20;
constexpr Int REFRESH_MS = 500;
constexpr Int CARD_MATCHES = 3;
constexpr Int MENU_ROW = 20;
constexpr Int SCROLL_COLUMN = 21; ///< in screen pixels like the kit list scroll bar

enum HitKind
{
	HIT_CLOSE,
	HIT_TAB,
	HIT_ACTION,
	HIT_GROUP,
	HIT_ROW,
	HIT_BUTTON,
	HIT_MENU_ITEM,
	HIT_CONVERSATION,
	HIT_BACK,
	HIT_MANAGE_ITEM,
	HIT_SCROLL_UP,
	HIT_SCROLL_DOWN,
	HIT_SCROLL_TRACK
};

enum ButtonAction
{
	BUTTON_NONE,
	BUTTON_JOIN,
	BUTTON_INVITE,
	BUTTON_MESSAGE,
	BUTTON_ADD,
	BUTTON_ACCEPT,
	BUTTON_DENY,
	BUTTON_CANCEL,
	BUTTON_UNBLOCK,
	BUTTON_PROFILE,
	BUTTON_REMOVE,
	BUTTON_BLOCK,
	BUTTON_KICK,
	BUTTON_MUTE,
	BUTTON_BAN,
	// Group buttons. The first block sits on rows, the second one above the list.
	BUTTON_OPEN_CHAT,
	BUTTON_LEAVE,
	BUTTON_ADD_MEMBERS,
	BUTTON_CLAN_KICK,
	BUTTON_PROMOTE,
	BUTTON_DEMOTE,
	BUTTON_TRANSFER,
	BUTTON_DISBAND,
	BUTTON_CLAN_INVITE,
	BUTTON_REVOKE,
	BUTTON_ACCEPT_INVITE,
	BUTTON_DECLINE_INVITE,
	BUTTON_PICK,
	BUTTON_NEW_GROUP,
	BUTTON_SORT,
	BUTTON_CREATE_GROUP,
	BUTTON_ADD_PICKED,
	BUTTON_CANCEL_PICK,
	BUTTON_CREATE_CLAN,
	BUTTON_INVITE_PICK,
	BUTTON_MANAGE,
	BUTTON_INVITE_JOIN,
	BUTTON_INVITE_DISMISS
};

enum ButtonStyle
{
	STYLE_PLAIN,
	STYLE_RED
};

enum GroupID
{
	GROUP_NONE,
	GROUP_OFFLINE,
	GROUP_REQUESTS,
	GROUP_RECENT,
	GROUP_BLOCKED,
	GROUP_COUNT
};

// The lists the tabs show. The first three are the tabs, the Friends view is the Players tab, and the friend picker replaces the
// Messages list while a new chat is made.
enum View
{
	VIEW_MESSAGES = GENONLINE_COMMUNICATOR_MESSAGES,
	VIEW_FRIENDS = GENONLINE_COMMUNICATOR_FRIENDS,
	VIEW_CLAN = GENONLINE_COMMUNICATOR_CLAN,
	VIEW_RECENT,
	VIEW_BLOCKED,
	VIEW_PICKER,
	VIEW_COUNT
};

struct Rect
{
	Int left = 0, top = 0, right = 0, bottom = 0;

	Bool contains(Int x, Int y) const
	{
		return x >= left && x < right && y >= top && y < bottom;
	}
};

struct Hit
{
	Rect rect;
	HitKind kind;
	int64_t user;
	Int value;
	int64_t group = 0;
};

struct RowButton
{
	ButtonAction action = BUTTON_NONE;
	ButtonStyle style = STYLE_PLAIN;
};

// One line of a tab list: a group heading or a player.
struct Item
{
	Bool heading = FALSE;
	std::wstring label;
	Int count = 0;
	GroupID group = GROUP_NONE;
	int64_t user = -1;
	std::wstring name;
	std::wstring activity;
	std::string dot;
	Int unread = 0;
	int64_t lobby = -1;
	// The group of a chat, clan or invite row. A member row of the clan carries both the group and the user.
	int64_t groupID = 0;
	// A conversation row of the Messages list: the key is the DM peer or the group key and the kind a GenOnlineRealtime::ConversationKind.
	Bool conversation = FALSE;
	int64_t key = -1;
	Int kind = 0;
	// A conversation the service refuses in the running match is drawn dimmed.
	Bool dim = FALSE;
	Bool picked = FALSE;
	// The sort position of a clan member: owner, officers, then members.
	Int order = 0;
	RowButton buttons[3];
};

// The friend picker of the Messages tab: a new chat when addTo is 0, else more friends for that friend chat.
struct Pick
{
	Bool active = FALSE;
	int64_t addTo = 0;
	// The friends to invite to the clan, on the Clan tab.
	Bool clanInvite = FALSE;
	std::unordered_set<int64_t> chosen;
};

// What the yes button of the confirmation does. The message box callbacks take no arguments.
struct Confirm
{
	ButtonAction action = BUTTON_NONE;
	int64_t group = 0;
	int64_t user = 0;
};

// The entries above the list and the buttons right of them, which depend on the tab.
struct TopRow
{
	Bool present = FALSE;
	const char *hintKey = nullptr;
	const WideChar *hintText = nullptr;
	Bool tag = FALSE;
	std::vector<ButtonAction> buttons;
};

GameWindow *s_parent = nullptr;
GameWindow *s_search = nullptr;
GameWindow *s_tag = nullptr;
// The third entry filters the conversation list by name and shows on the Messages tab only.
GameWindow *s_filter = nullptr;
Bool s_filterShown = FALSE;
const char *s_hintKey = nullptr;
Pick s_pick;
Confirm s_confirm;
DisplayString *s_textName = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;
Bool s_active = FALSE;
Bool s_dirty = TRUE;
// Which folding sections of the Friends tab are open, kept for the session. The defaults are set on the first build.
Bool s_groupOpen[GROUP_COUNT] = {};
Bool s_groupOpenReady = FALSE;
Int s_tab = GENONLINE_COMMUNICATOR_MESSAGES;
Int s_openTab = GENONLINE_COMMUNICATOR_MESSAGES;
int64_t s_openKey = -1;
// The view of the Friends tab: the friends, or one of the lists its more menu opens.
Int s_blockedCount = 0;
Int s_recentCount = 0;
Bool s_manageOpen = FALSE;
// The height of the clan header, which the entry row of the Clan tab sits under.
Int s_topRowShift = 0;
// The position the player dragged the window to, kept in settings.client.json. Until then the window sits under the dock.
Bool s_moved = FALSE;
Int s_posX = 0;
Int s_posY = 0;
// The newest lobby invite of the open conversation, shown as a card above its history.
struct InviteCard
{
	Bool present = FALSE;
	int64_t lobbyID = 0;
	GenOnlineRealtime::LobbyInviteCard card;
};
InviteCard s_card;
Bool s_dragging = FALSE;
Int s_dragOffsetX = 0;
Int s_dragOffsetY = 0;
// The conversation shown in the right pane, -1 for none. A narrow display shows the conversation only while s_showConversation is set.
int64_t s_selected = -1;
Bool s_selectedSeen = FALSE;
Bool s_showConversation = FALSE;
Int s_first[VIEW_COUNT] = {};
// The scroll track of each list as last drawn, so the mouse can drag its thumb.
struct ScrollTrack
{
	Int top = 0;
	Int travel = 0;
	Int thumbTop = 0;
	Int thumbHeight = 0;
	Int hidden = 0;
};
ScrollTrack s_scrollTrack[VIEW_COUNT];
// The list whose scroll thumb the mouse holds, -1 while none, and the height of the grab point inside the thumb.
Int s_scrollDragView = -1;
Int s_scrollDragOffset = 0;
// The player whose action menu is open and the screen point it opens at, -1 while no menu is open.
int64_t s_menuUser = -1;
int64_t s_menuGroup = 0;
Int s_menuX = 0;
Int s_menuY = 0;
// Covers the screen while a menu is open, because a menu reaches past the communicator and a window gets no clicks outside its own rect.
GameWindow *s_menuWindow = nullptr;
std::vector<Item> s_items[VIEW_COUNT];
std::vector<Hit> s_hits;
std::unordered_set<int64_t> s_statsRequested;
Int s_friendsTotal = 0;
Int s_friendsOnline = 0;
Int s_requestsReceived = 0;
Int s_messagesUnread = 0;
Int s_conversations = 0;
Int s_invitesOpen = 0;
std::chrono::steady_clock::time_point s_lastRefresh;

Int currentView()
{
	return (s_tab == GENONLINE_COMMUNICATOR_MESSAGES || s_tab == GENONLINE_COMMUNICATOR_CLAN) && s_pick.active ? VIEW_PICKER : s_tab;
}

Bool narrowLayout()
{
	return static_cast<Int>(TheDisplay->getWidth()) <= NARROW_DISPLAY_WIDTH;
}

// The rows of a tab start below these heights, so the list area depends on the tab.
Int listTop(Int top)
{
	return top + GameWindowManager::winScaleRounded(HEADER + TABS, TheDisplay->getHeight(), 600);
}

Int scaleX(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getWidth(), 800);
}

Int scaleY(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getHeight(), 600);
}

Color muted()
{
	return GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
}

Color lineColor()
{
	return GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
}

// The lobby shows through the window.
static Color windowFill()
{
	return GOUIColor(GOUICOLOR_WINDOW_FILL, GameMakeColor(0, 0, 0, 230));
}

Color stripFill()
{
	UnsignedByte red, green, blue, alpha;
	GameGetColorComponents(GOUIColor(GOUICOLOR_FIELD_FILL, GameMakeColor(12, 16, 42, 255)), &red, &green, &blue, &alpha);
	return GameMakeColor(red, green, blue, 232);
}

const Color WHITE = GameMakeColor(255, 255, 255, 255);
const Color RED = GameMakeColor(255, 74, 74, 255);
const Color BLACK = GameMakeColor(0, 0, 0, 255);

DisplayString *newString(const char *headerTemplate)
{
	DisplayString *string = TheDisplayStringManager->newDisplayString();
	GameFont *font = TheHeaderTemplateManager->getFontFromTemplate(headerTemplate);
	if (font != nullptr)
	{
		string->setFont(font);
	}
	string->setWordWrap(0);
	return string;
}

void freeString(DisplayString *&string)
{
	if (string != nullptr)
	{
		TheDisplayStringManager->freeDisplayString(string);
		string = nullptr;
	}
}

// Content starts inside the kit frame, whose line is several pixels thick at high resolutions.
Int frameInset()
{
	return (std::max)(1, GadgetListBoxGetKitScrollLineWidth());
}

Int textWidth(DisplayString *string, const UnicodeString &text)
{
	Int width, height;
	string->setText(text);
	string->getSize(&width, &height);
	return width;
}

Int textHeight(DisplayString *string)
{
	Int width, height;
	string->getSize(&width, &height);
	return height;
}

// Draws the text centred on the row between top and bottom, clipped at the limit.
void drawText(DisplayString *string, const UnicodeString &text, Int x, Int top, Int bottom, Int limit, Color color)
{
	Int width, height;
	string->setText(text);
	string->getSize(&width, &height);
	const Int y = top + (bottom - top - height) / 2;
	IRegion2D clip;
	clip.lo.x = x;
	clip.lo.y = y - height;
	clip.hi.x = limit;
	clip.hi.y = y + 2 * height;
	string->setClipRegion(&clip);
	string->draw(x, y, color, BLACK);
}

// The text cut to the width with a trailing ellipsis, so a long title ends before the buttons beside it.
UnicodeString fitted(DisplayString *string, const UnicodeString &text, Int width)
{
	if (textWidth(string, text) <= width)
	{
		return text;
	}
	std::wstring cut(text.str());
	while (!cut.empty() && textWidth(string, UnicodeString((cut + L"...").c_str())) > width)
	{
		cut.pop_back();
	}
	return UnicodeString((cut + L"...").c_str());
}

std::wstring lowered(std::wstring text)
{
	std::transform(text.begin(), text.end(), text.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
	return text;
}

std::wstring upper(std::wstring text)
{
	std::transform(text.begin(), text.end(), text.begin(), [](wchar_t c) { return static_cast<wchar_t>(towupper(c)); });
	return text;
}

std::wstring searchText()
{
	if (s_search == nullptr)
	{
		return std::wstring();
	}
	UnicodeString text = GadgetTextEntryGetText(s_search);
	text.trim();
	return text.str();
}

std::wstring filterText()
{
	if (s_filter == nullptr)
	{
		return std::wstring();
	}
	UnicodeString text = GadgetTextEntryGetText(s_filter);
	text.trim();
	return text.str();
}

void requestStats(const std::vector<int64_t> &users)
{
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (pStats == nullptr)
	{
		return;
	}
	std::vector<int64_t> missing;
	for (int64_t user : users)
	{
		PSPlayerStats stats;
		if (user > 0 && !s_statsRequested.contains(user) && !pStats->getPlayerStatsFromCache(user, &stats))
		{
			s_statsRequested.insert(user);
			missing.push_back(user);
		}
	}
	if (!missing.empty())
	{
		pStats->findPlayerStatsByBatch(missing, [](bool) { s_dirty = TRUE; });
	}
}

// The portrait of a player as the dock draws it.
void drawEmblem(int64_t user, Int x, Int y, Int size)
{
	const Image *portrait = GenOnlinePortraitImage(user);
	if (portrait != nullptr)
	{
		TheWindowManager->winDrawImage(portrait, x, y, x + size, y + size);
	}
}

void drawEmblemWithDot(int64_t user, const std::string &dot, Int x, Int y, Int size)
{
	drawEmblem(user, x, y, size);
	if (!dot.empty())
	{
		GenOnlineDrawPresenceBadge(dot.c_str(), x + size, y + size, scaleY(8));
	}
}

void drawBadge(Int right, Int top, Int bottom, Int count)
{
	UnicodeString text;
	text.format(count > 99 ? L"99+" : L"%d", count);
	const Int height = textHeight(s_textTiny) + scaleY(2);
	const Int width = (std::max)(height, textWidth(s_textTiny, text) + scaleX(6));
	const Int left = right - width;
	const Int badgeTop = top + (bottom - top - height) / 2;
	TheWindowManager->winFillRect(RED, 1.0f, left + 1, badgeTop, left + width - 1, badgeTop + height);
	TheWindowManager->winFillRect(RED, 1.0f, left, badgeTop + 1, left + width, badgeTop + height - 1);
	drawText(s_textTiny, text, left + (width - textWidth(s_textTiny, text)) / 2, badgeTop, badgeTop + height, left + width, WHITE);
}

Int badgeWidth(Int count)
{
	UnicodeString text;
	text.format(count > 99 ? L"99+" : L"%d", count);
	return (std::max)(textHeight(s_textTiny) + scaleY(2), textWidth(s_textTiny, text) + scaleX(6));
}

UnicodeString buttonLabel(ButtonAction action, int64_t user)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	switch (action)
	{
	case BUTTON_JOIN: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOJoin", L"Join");
	case BUTTON_INVITE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOInviteToGame", L"Invite");
	case BUTTON_MESSAGE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMessage", L"Message");
	case BUTTON_ADD: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOAddFriend", L"Add friend");
	case BUTTON_ACCEPT: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUserAccept", L"Accept");
	case BUTTON_DENY: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFriendDecline", L"Decline");
	case BUTTON_CANCEL: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCancelRequest", L"Cancel");
	case BUTTON_UNBLOCK: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUnblock", L"Unblock");
	case BUTTON_PROFILE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfile", L"Profile");
	case BUTTON_REMOVE:
		return social != nullptr && social->IsUserFriend(user) ? UnicodeString(L"Remove friend") : TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOAddFriend", L"Add friend");
	case BUTTON_BLOCK:
		return UnicodeString(social != nullptr && social->IsUserIgnored(user) ? L"Unblock" : L"Block");
	case BUTTON_KICK: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOKick", L"Kick");
	case BUTTON_MUTE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMute", L"Mute");
	case BUTTON_BAN: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOBan", L"Ban");
	case BUTTON_OPEN_CHAT: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOGroupChat", L"Chat");
	case BUTTON_LEAVE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOGroupLeave", L"Leave");
	case BUTTON_ADD_MEMBERS: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOGroupAddFriends", L"Add friends");
	case BUTTON_CLAN_KICK: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOKick", L"Kick");
	case BUTTON_PROMOTE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanPromote", L"Promote");
	case BUTTON_DEMOTE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanDemote", L"Demote");
	case BUTTON_TRANSFER: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanTransfer", L"Make owner");
	case BUTTON_DISBAND: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanDisband", L"Disband");
	case BUTTON_INVITE_PICK: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanInviteFriend", L"Invite a friend");
	case BUTTON_CLAN_INVITE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanInvite", L"Invite");
	case BUTTON_REVOKE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanRevoke", L"Revoke");
	case BUTTON_ACCEPT_INVITE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUserAccept", L"Accept");
	case BUTTON_DECLINE_INVITE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanDecline", L"Decline");
	case BUTTON_PICK: return s_pick.chosen.contains(user) ? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOGroupChosen", L"Chosen") : TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOGroupChoose", L"Choose");
	case BUTTON_NEW_GROUP: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChatNew", L"+ New chat");
	case BUTTON_SORT:
		switch (GenOnlineServicesManager::Settings.Social_ConversationSort())
		{
		case 1: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChatSortOnline", L"Sort: Online");
		case 2: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChatSortName", L"Sort: Name");
		default: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChatSortRecent", L"Sort: Recent");
		}
	case BUTTON_INVITE_JOIN: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOJoin", L"Join");
	case BUTTON_INVITE_DISMISS: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOInviteDismiss", L"Dismiss");
	case BUTTON_MANAGE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanManage", L"Manage");
	case BUTTON_CREATE_GROUP: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChatStart", L"Start chat");
	case BUTTON_ADD_PICKED: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOGroupAddPicked", L"Add");
	case BUTTON_CANCEL_PICK: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOGroupCancel", L"Cancel");
	case BUTTON_CREATE_CLAN: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanCreate", L"Create clan");
	default: return UnicodeString::TheEmptyString;
	}
}

// Removing a friend and blocking take something away, so their buttons read as destructive.
Bool isStaffAction(ButtonAction action)
{
	return action == BUTTON_KICK || action == BUTTON_MUTE || action == BUTTON_BAN;
}

Bool isGroupAction(ButtonAction action)
{
	return action >= BUTTON_OPEN_CHAT && action <= BUTTON_PICK;
}

// Promoting, demoting, kicking and handing over a clan work on one member of the clan.
Bool isClanAction(ButtonAction action)
{
	return action == BUTTON_CLAN_KICK || action == BUTTON_PROMOTE || action == BUTTON_DEMOTE || action == BUTTON_TRANSFER;
}

Bool isDestructive(ButtonAction action, int64_t user)
{
	if (isStaffAction(action) || action == BUTTON_CLAN_KICK || action == BUTTON_LEAVE || action == BUTTON_DISBAND || action == BUTTON_REVOKE || action == BUTTON_DECLINE_INVITE)
	{
		return TRUE;
	}
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr)
	{
		return FALSE;
	}
	return (action == BUTTON_REMOVE && social->IsUserFriend(user)) || (action == BUTTON_BLOCK && !social->IsUserIgnored(user));
}

void drawButton(const Rect &rect, const UnicodeString &label, ButtonStyle style, Bool hot)
{
	GenOnlineDrawKitButton(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, hot);
	// A destructive action keeps its red text under the mouse.
	const Color text = GenOnlineMenuTextColor(style == STYLE_RED, hot);
	drawText(s_textSmall, label, rect.left + (rect.right - rect.left - textWidth(s_textSmall, label)) / 2, rect.top, rect.bottom, rect.right, text);
}

Int buttonWidth(const UnicodeString &label)
{
	return textWidth(s_textSmall, label) + scaleX(14);
}

// The newest recent match the player was part of, nullptr when none.
const RecentMatch *lastMatchWith(GenOnlineSocialInterface *social, int64_t user)
{
	for (const RecentMatch &match : social->GetRecentMatches())
	{
		for (const RecentMatchPlayer &player : match.players)
		{
			if (player.user_id == user)
			{
				return &match;
			}
		}
	}
	return nullptr;
}

// "today", "yesterday" or the date of a moment in milliseconds since the epoch.
std::wstring dayText(int64_t millis, Bool withTime)
{
	const std::time_t then = static_cast<std::time_t>(millis / 1000);
	const std::time_t now = std::time(nullptr);
	std::tm thenLocal = {};
	std::tm nowLocal = {};
	localtime_s(&thenLocal, &then);
	localtime_s(&nowLocal, &now);
	std::tm thenDay = thenLocal;
	std::tm nowDay = nowLocal;
	thenDay.tm_hour = thenDay.tm_min = thenDay.tm_sec = 0;
	nowDay.tm_hour = nowDay.tm_min = nowDay.tm_sec = 0;
	const Int days = static_cast<Int>(std::llround(std::difftime(std::mktime(&nowDay), std::mktime(&thenDay)) / 86400.0));
	wchar_t buffer[32];
	if (days == 0)
	{
		swprintf(buffer, 32, withTime ? L"today %02d:%02d" : L"today", thenLocal.tm_hour, thenLocal.tm_min);
	}
	else if (days == 1)
	{
		swprintf(buffer, 32, L"yesterday");
	}
	else
	{
		swprintf(buffer, 32, L"%02d/%02d", thenLocal.tm_mday, thenLocal.tm_mon + 1);
	}
	return buffer;
}

std::wstring resultText(Int result)
{
	return result > 0 ? L"Win" : result < 0 ? L"Loss" : L"No result";
}

// Inviting needs a custom lobby in setup and a friend who is online.
Bool canInvite(const FriendsEntry &entry)
{
	GenOnlineLobbyInterface *pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	return pLobby != nullptr && pLobby->IsInLobby() && TheGenOnlineGame != nullptr && !TheGenOnlineGame->isGameInProgress()
		&& !TheGenOnlineGame->isQMGame() && entry.online && entry.activity != "in_game" && entry.activity != "lobby";
}

// shortcut: the service tells no lobby per friend, so Join only finds a lobby the friend hosts in the watched game list. Use a lobby field of the friend presence once the service sends one.
const LobbyEntry *hostedLobby(int64_t user)
{
	GenOnlineLobbyInterface *pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	if (pLobby == nullptr)
	{
		return nullptr;
	}
	for (const LobbyEntry &lobby : pLobby->m_vecLobbies)
	{
		if (lobby.owner == user && lobby.lobby_type == ELobbyType::CustomGame)
		{
			return &lobby;
		}
	}
	return nullptr;
}

Bool canJoin(const LobbyEntry &lobby)
{
	GenOnlineLobbyInterface *pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	return pLobby != nullptr && !pLobby->IsInLobby() && !(TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress())
		&& !lobby.passworded && lobby.current_players < lobby.max_players;
}

std::string friendDot(const FriendsEntry &entry)
{
	return GenOnlineFriendDot(entry);
}

Item heading(const WideChar *label, Int count, GroupID group = GROUP_NONE)
{
	Item item;
	item.heading = TRUE;
	item.label = label;
	item.count = count;
	item.group = group;
	return item;
}

Item playerItem(int64_t user, const std::wstring &name, const std::wstring &activity, const std::string &dot)
{
	Item item;
	item.user = user;
	item.name = name;
	item.activity = activity;
	item.dot = dot;
	return item;
}

void sortByName(std::vector<Item> &items)
{
	std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b)
		{
			if (a.unread != b.unread)
			{
				return a.unread > b.unread;
			}
			return lowered(a.name) < lowered(b.name);
		});
}

// The typed name filter of the Friends tab, lowered, empty while none is typed or another tab is open.
std::wstring friendsFilter()
{
	return s_tab == GENONLINE_COMMUNICATOR_FRIENDS ? lowered(searchText()) : std::wstring();
}

Bool matchesFilter(const std::wstring &filter, const std::wstring &name)
{
	return filter.empty() || lowered(name).find(filter) != std::wstring::npos;
}

// Appends a folding section to the friends: its heading when it lists, its rows when it is expanded.
void appendSection(std::vector<Item> &items, const WideChar *label, GroupID group, Int count, const std::vector<Item> &rows, const std::wstring &filter)
{
	const GenOnlineRealtime::FriendsSectionView view = GenOnlineRealtime::FriendsSectionViewOf(!filter.empty(), s_groupOpen[group], rows.size());
	if (!view.shown)
	{
		return;
	}
	items.push_back(heading(label, count, group));
	if (view.expanded)
	{
		items.insert(items.end(), rows.begin(), rows.end());
	}
}

void buildRequests(GenOnlineSocialInterface *social, std::vector<int64_t> &users);

void setSectionDefaults()
{
	using GenOnlineRealtime::FriendsSection;
	if (s_groupOpenReady)
	{
		return;
	}
	s_groupOpenReady = TRUE;
	s_groupOpen[GROUP_REQUESTS] = GenOnlineRealtime::FriendsSectionDefaultExpanded(FriendsSection::Requests);
	s_groupOpen[GROUP_OFFLINE] = GenOnlineRealtime::FriendsSectionDefaultExpanded(FriendsSection::Offline);
	s_groupOpen[GROUP_RECENT] = GenOnlineRealtime::FriendsSectionDefaultExpanded(FriendsSection::Recent);
	s_groupOpen[GROUP_BLOCKED] = GenOnlineRealtime::FriendsSectionDefaultExpanded(FriendsSection::Blocked);
}

void buildFriends(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	setSectionDefaults();
	std::vector<Item> &items = s_items[VIEW_FRIENDS];
	buildRequests(social, users);
	const std::wstring filter = friendsFilter();

	if (!filter.empty())
	{
		std::vector<Item> found;
		for (const GenOnlineRealtime::Member &member : social->GetFoundPlayers())
		{
			if (social->IsUserFriend(member.id))
			{
				continue;
			}
			Item item = playerItem(member.id, from_utf8(member.name), L"Player", std::string());
			if (social->IsUserPendingRequest(member.id))
			{
				item.activity = L"Wants to be your friend";
				item.buttons[0] = { BUTTON_ACCEPT, STYLE_PLAIN };
			}
			else if (!social->IsUserIgnored(member.id))
			{
				item.buttons[0] = { BUTTON_ADD, STYLE_PLAIN };
			}
			users.push_back(member.id);
			found.push_back(item);
		}
		if (!found.empty())
		{
			items.push_back(heading(L"SEARCH RESULTS", (Int)found.size()));
			items.insert(items.end(), found.begin(), found.end());
		}
	}

}

// One expandable row on top of the Players tab. Its rows answer the requests received and cancel the ones sent.
void buildRequests(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	std::vector<Item> &items = s_items[VIEW_FRIENDS];
	const std::wstring filter = friendsFilter();
	const std::unordered_map<int64_t, FriendsEntry> received = social->GetCachedRequestsList();
	const std::unordered_map<int64_t, FriendsEntry> sent = social->GetCachedSentRequestsList();
	s_requestsReceived = (Int)received.size();
	std::vector<Item> receivedRows;
	for (const auto &pair : received)
	{
		const std::wstring name = from_utf8(pair.second.display_name);
		if (!matchesFilter(filter, name))
		{
			continue;
		}
		Item item = playerItem(pair.first, name, L"Wants to be your friend", friendDot(pair.second));
		const RecentMatch *match = lastMatchWith(social, pair.first);
		if (match != nullptr)
		{
			item.activity = L"Played with you in " + from_utf8(match->map_name) + L" \u00B7 " + dayText(match->ended_at, FALSE);
		}
		item.buttons[0] = { BUTTON_ACCEPT, STYLE_PLAIN };
		item.buttons[1] = { BUTTON_DENY, STYLE_PLAIN };
		users.push_back(pair.first);
		receivedRows.push_back(item);
	}
	sortByName(receivedRows);
	std::vector<Item> rows = receivedRows;
	std::vector<Item> sentRows;
	for (const auto &pair : sent)
	{
		const std::wstring name = from_utf8(pair.second.display_name);
		if (!matchesFilter(filter, name))
		{
			continue;
		}
		Item item = playerItem(pair.first, name, L"Waiting for an answer", std::string());
		item.buttons[0] = { BUTTON_CANCEL, STYLE_PLAIN };
		users.push_back(pair.first);
		sentRows.push_back(item);
	}
	sortByName(sentRows);
	rows.insert(rows.end(), sentRows.begin(), sentRows.end());
	appendSection(items, L"REQUESTS", GROUP_REQUESTS, (Int)receivedRows.size(), rows, filter);
}

void buildRecent(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	std::vector<Item> &items = s_items[VIEW_RECENT];
	const std::unordered_map<int64_t, FriendsEntry> friends = social->GetCachedFriendsList();
	std::unordered_set<int64_t> seen;
	for (const RecentMatch &match : social->GetRecentMatches())
	{
		Item title = heading(L"", 0);
		title.label = upper(from_utf8(match.map_name.empty() ? std::string("Unknown map") : match.map_name)) + L" \u00B7 " + upper(dayText(match.ended_at, TRUE)) + L" \u00B7 " + upper(resultText(match.result));
		title.count = -1;
		items.push_back(title);
		for (const RecentMatchPlayer &player : match.players)
		{
			seen.insert(player.user_id);
			auto friendEntry = friends.find(player.user_id);
			Item item = playerItem(player.user_id, from_utf8(player.display_name), player.ally ? L"Ally" : L"Opponent", friendEntry != friends.end() ? friendDot(friendEntry->second) : std::string());
			if (social->IsUserFriend(player.user_id))
			{
				item.activity += L" \u00B7 friend";
			}
			else if (social->IsUserPendingRequest(player.user_id))
			{
				item.activity += L" \u00B7 requested to be your friend";
				item.buttons[0] = { BUTTON_ACCEPT, STYLE_PLAIN };
			}
			else if (social->GetCachedSentRequestsList().contains(player.user_id))
			{
				item.activity += L" \u00B7 request sent";
			}
			else if (social->IsUserIgnored(player.user_id))
			{
				item.activity += L" \u00B7 blocked";
			}
			else
			{
				item.buttons[0] = { BUTTON_ADD, STYLE_PLAIN };
			}
			if (!social->IsUserIgnored(player.user_id))
			{
				item.buttons[1] = { BUTTON_BLOCK, STYLE_RED };
			}
			else
			{
				item.buttons[1] = { BUTTON_BLOCK, STYLE_PLAIN };
			}
			users.push_back(player.user_id);
			items.push_back(item);
		}
	}
	s_recentCount = (Int)seen.size();
}

void buildBlocked(GenOnlineSocialInterface *social)
{
	std::vector<Item> &items = s_items[VIEW_BLOCKED];
	s_blockedCount = (Int)social->GetCachedBlockedList().size();
	for (const auto &pair : social->GetCachedBlockedList())
	{
		Item item = playerItem(pair.first, from_utf8(pair.second.display_name), L"Blocked", std::string());
		item.buttons[0] = { BUTTON_UNBLOCK, STYLE_PLAIN };
		items.push_back(item);
	}
	sortByName(items);
}

const WideChar *rankText(GenOnlineRealtime::GroupRank rank)
{
	return rank == GenOnlineRealtime::GroupRank::Owner ? L"Owner" : rank == GenOnlineRealtime::GroupRank::Officer ? L"Officer" : L"Member";
}

// A row of a chat, a clan or an invite has no user of its own.
Item groupItem(int64_t group, const std::wstring &name, const std::wstring &activity)
{
	Item item;
	item.user = 0;
	item.groupID = group;
	item.name = name;
	item.activity = activity;
	return item;
}

std::wstring memberCount(size_t count)
{
	return std::to_wstring(count) + (count == 1 ? L" member" : L" members");
}

// The friends to tick for a new friend chat, for the friends to add to an existing one, or for the friends to invite to the clan.
void buildPicker(GenOnlineSocialInterface *social, std::vector<int64_t> &users, std::vector<Item> &items)
{
	const GenOnlineRealtime::Group *target = s_pick.addTo != 0 && !s_pick.clanInvite ? social->FindGroup(s_pick.addTo) : nullptr;
	std::vector<Item> online, offline;
	for (const auto &pair : social->GetCachedFriendsList())
	{
		const FriendsEntry &entry = pair.second;
		if (target != nullptr && GenOnlineRealtime::IsMemberOf(*target, entry.user_id))
		{
			continue;
		}
		if (s_pick.clanInvite)
		{
			GenOnlineRealtime::ClanInviteCandidate candidate;
			candidate.id = entry.user_id;
			candidate.isFriend = TRUE;
			candidate.inClan = !GenOnlineRealtimeBridge::ClanTagOf(entry.user_id).empty();
			candidate.invited = social->GetSentClanInvites().contains(entry.user_id);
			if (!GenOnlineRealtime::CanInviteToClan(candidate))
			{
				continue;
			}
		}
		Item item = playerItem(entry.user_id, from_utf8(entry.display_name), entry.online ? L"Online" : L"Offline", friendDot(entry));
		item.picked = s_pick.chosen.contains(entry.user_id);
		item.buttons[0] = { BUTTON_PICK, STYLE_PLAIN };
		users.push_back(entry.user_id);
		(entry.online ? online : offline).push_back(item);
	}
	sortByName(online);
	sortByName(offline);
	items.push_back(heading(L"CHOSEN FRIENDS", (Int)s_pick.chosen.size()));
	items.insert(items.end(), online.begin(), online.end());
	items.insert(items.end(), offline.begin(), offline.end());
}

std::wstring conversationActivity(const GenOnlineRealtime::ConversationEntry &entry)
{
	using GenOnlineRealtime::ConversationKind;
	std::wstring text;
	if (entry.kind == ConversationKind::Dm)
	{
		text = entry.online ? L"Online" : L"Offline";
	}
	else if (entry.kind == ConversationKind::Staff)
	{
		text = L"Staff chat";
	}
	else
	{
		text = memberCount(entry.members.size());
	}
	if (entry.blockedInMatch)
	{
		text += L" \x00B7 in match";
	}
	return text;
}

// A friend row joins the lobby the friend hosts, or invites the friend to the lobby the local player hosts.
void addFriendButtons(Item &item, const FriendsEntry &entry)
{
	const LobbyEntry *lobby = entry.online && entry.activity == "lobby" ? hostedLobby(entry.user_id) : nullptr;
	if (lobby != nullptr)
	{
		wchar_t count[24];
		swprintf(count, 24, L" \x00B7 %d/%d", lobby->current_players, lobby->max_players);
		item.activity = L"In lobby " + from_utf8(lobby->name) + count;
	}
	if (lobby != nullptr && canJoin(*lobby))
	{
		item.lobby = lobby->lobbyID;
		item.buttons[0] = { BUTTON_JOIN, STYLE_PLAIN };
	}
	else if (canInvite(entry))
	{
		item.buttons[0] = { BUTTON_INVITE, STYLE_PLAIN };
	}
}

// Every friend has a conversation, an empty one until the first message. A click opens the chat, a right click opens the actions.
void buildMessages(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	std::vector<Item> &items = s_items[VIEW_MESSAGES];
	s_messagesUnread = 0;
	const std::unordered_map<int64_t, FriendsEntry> friends = social->GetCachedFriendsList();
	s_friendsTotal = (Int)friends.size();
	s_friendsOnline = 0;
	for (const auto &pair : friends)
	{
		s_friendsOnline += pair.second.online ? 1 : 0;
	}
	const std::wstring filter = lowered(filterText());
	Int conversations = 0;
	for (const GenOnlineRealtime::ConversationEntry &entry : GenOnlineGetConversationList())
	{
		s_messagesUnread += entry.unread > 0 ? 1 : 0;
		++conversations;
		if (!matchesFilter(filter, from_utf8(entry.name)))
		{
			continue;
		}
		Item item;
		item.conversation = TRUE;
		item.key = entry.key;
		item.kind = static_cast<Int>(entry.kind);
		item.name = from_utf8(entry.name);
		item.activity = conversationActivity(entry);
		item.unread = entry.unread;
		item.dim = entry.blockedInMatch;
		if (entry.kind == GenOnlineRealtime::ConversationKind::Dm)
		{
			item.user = entry.key;
			item.dot = entry.online ? "online" : "offline";
			users.push_back(entry.key);
			const auto friendEntry = friends.find(entry.key);
			if (friendEntry != friends.end())
			{
				item.dot = friendDot(friendEntry->second);
				if (!entry.blockedInMatch)
				{
					item.activity = GenOnlineFriendStatusText(friendEntry->second);
				}
				addFriendButtons(item, friendEntry->second);
			}
		}
		else if (entry.kind == GenOnlineRealtime::ConversationKind::Clan)
		{
			GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
			const GenOnlineRealtime::Group *clan = social != nullptr ? social->GetClan() : nullptr;
			item.label = clan != nullptr ? from_utf8(clan->tag.value_or(std::string())) : std::wstring();
		}
		items.push_back(item);
	}
	s_conversations = conversations;
	// The list arrives newest activity first, and a stable sort keeps that order inside each group.
	switch (GenOnlineServicesManager::Settings.Social_ConversationSort())
	{
	case 1:
		std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return (a.dot == "offline") < (b.dot == "offline"); });
		break;
	case 2:
		std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return lowered(a.name) < lowered(b.name); });
		break;
	default:
		break;
	}
}

void buildClan(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	std::vector<Item> &items = s_items[VIEW_CLAN];
	const std::vector<GenOnlineRealtime::GroupInvite> &invites = social->GetGroupInvites();
	s_invitesOpen = (Int)invites.size();
	const GenOnlineRealtime::Group *clan = social->GetClan();
	if (clan == nullptr)
	{
		if (!invites.empty())
		{
			items.push_back(heading(L"CLAN INVITES", (Int)invites.size()));
		}
		for (const GenOnlineRealtime::GroupInvite &invite : invites)
		{
			Item item = groupItem(invite.group_id, from_utf8(invite.name.value_or(std::string())), from_utf8(invite.tag.value_or(std::string())) + L" \u00B7 invited by " + from_utf8(invite.invited_by.name));
			item.buttons[0] = { BUTTON_ACCEPT_INVITE, STYLE_PLAIN };
			item.buttons[1] = { BUTTON_DECLINE_INVITE, STYLE_RED };
			items.push_back(item);
		}
		return;
	}

	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const int64_t self = auth != nullptr ? auth->GetUserID() : -1;
	const GenOnlineRealtime::GroupRank myRank = GenOnlineRealtime::RankOf(*clan, self);
	const GenOnlineRealtime::ClanActions actions = GenOnlineRealtime::ClanActionsFor(myRank);

	const std::unordered_map<int64_t, FriendsEntry> friends = social->GetCachedFriendsList();
	std::vector<Item> members;
	for (const GenOnlineRealtime::Member &member : clan->members)
	{
		const GenOnlineRealtime::GroupRank rank = GenOnlineRealtime::RankOf(*clan, member.id);
		std::string dot = member.status.value_or(std::string());
		std::wstring presence;
		auto friendEntry = friends.find(member.id);
		if (friendEntry != friends.end())
		{
			dot = friendDot(friendEntry->second);
		}
		if (dot == "offline")
		{
			presence = L" \u00B7 Offline";
		}
		else if (!dot.empty())
		{
			presence = dot == "idle" ? L" \u00B7 Away" : dot == "do_not_disturb" ? L" \u00B7 Do not disturb" : L" \u00B7 Online";
		}
		Item item = playerItem(member.id, from_utf8(member.name), std::wstring(rankText(rank)) + presence, dot);
		item.groupID = clan->id;
		item.order = GenOnlineRealtime::ClanRosterOrder(rank);
		const GenOnlineRealtime::ClanMemberActions memberActions = GenOnlineRealtime::ClanMemberActionsFor(myRank, rank, member.id == self);
		if (memberActions.promote)
		{
			item.buttons[0] = { BUTTON_PROMOTE, STYLE_PLAIN };
		}
		else if (memberActions.demote)
		{
			item.buttons[0] = { BUTTON_DEMOTE, STYLE_PLAIN };
		}
		if (memberActions.kick)
		{
			item.buttons[1] = { BUTTON_CLAN_KICK, STYLE_RED };
		}
		users.push_back(member.id);
		members.push_back(item);
	}
	std::stable_sort(members.begin(), members.end(), [](const Item &a, const Item &b)
		{
			return a.order != b.order ? a.order < b.order : lowered(a.name) < lowered(b.name);
		});
	const WideChar *rankHeadings[] = { L"OWNER", L"OFFICERS", L"MEMBERS" };
	for (Int order = 0; order < 3; ++order)
	{
		const Int count = (Int)std::count_if(members.begin(), members.end(), [order](const Item &member) { return member.order == order; });
		if (count == 0)
		{
			continue;
		}
		items.push_back(heading(rankHeadings[order], count));
		std::copy_if(members.begin(), members.end(), std::back_inserter(items), [order](const Item &member) { return member.order == order; });
	}

	if (actions.revoke && !social->GetSentClanInvites().empty())
	{
		items.push_back(heading(L"INVITES SENT", (Int)social->GetSentClanInvites().size()));
		for (const auto &sent : social->GetSentClanInvites())
		{
			Item item = playerItem(sent.first, from_utf8(sent.second), L"Waiting for an answer", std::string());
			item.groupID = clan->id;
			item.buttons[0] = { BUTTON_REVOKE, STYLE_RED };
			items.push_back(item);
		}
	}
}

// What the right pane header shows about the selected conversation.
struct ConversationInfo
{
	Bool valid = FALSE;
	Bool group = FALSE;
	Bool dim = FALSE;
	std::wstring name;
	std::string dot;
	std::wstring sub;
	int64_t user = 0;
	RowButton buttons[2];
	int64_t groupID = 0;
};

ConversationInfo conversationInfo(int64_t key)
{
	ConversationInfo info;
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (key <= 0 || social == nullptr)
	{
		return info;
	}
	const int64_t self = auth != nullptr ? auth->GetUserID() : -1;
	const Item *row = nullptr;
	for (const Item &item : s_items[VIEW_MESSAGES])
	{
		if (item.key == key)
		{
			row = &item;
		}
	}
	if (GenOnlineRealtime::IsGroupConversationKey(key))
	{
		const GenOnlineRealtime::Group *group = social->FindGroup(GenOnlineRealtime::GroupIdOfKey(key));
		if (group == nullptr)
		{
			return info;
		}
		info.valid = TRUE;
		info.group = TRUE;
		info.groupID = group->id;
		info.name = from_utf8(GenOnlineRealtime::GroupTitle(*group, self));
		std::wstring names;
		for (const GenOnlineRealtime::Member &member : group->members)
		{
			if (member.id != self)
			{
				names += (names.empty() ? L"" : L", ") + from_utf8(member.name);
			}
		}
		info.sub = memberCount(group->members.size()) + (names.empty() ? L"" : L": " + names);
		if (group->IsStaff())
		{
			// The service sends a staff group without its members, who follow the linked roles.
			std::wstring roles;
			for (const std::string &role : group->roles.value_or(std::vector<std::string>()))
			{
				roles += (roles.empty() ? L": " : L", ") + from_utf8(role);
			}
			info.sub = L"Staff chat" + roles;
		}
		info.dim = row != nullptr && row->dim;
		const GenOnlineRealtime::ChatGroupActions actions = GenOnlineRealtime::ChatGroupActionsFor(*group, self);
		if (actions.addFriends)
		{
			info.buttons[0] = { BUTTON_ADD_MEMBERS, STYLE_PLAIN };
		}
		if (actions.leave && !group->IsClan())
		{
			info.buttons[1] = { BUTTON_LEAVE, STYLE_RED };
		}
	}
	else
	{
		if (row == nullptr && !social->CanChatWith(key))
		{
			return info;
		}
		UnicodeString name;
		UnicodeString status;
		GenOnlineGetConversationPeer(key, name, info.dot, status);
		info.valid = TRUE;
		info.user = key;
		info.name = name.str();
		info.sub = status.str();
		info.dim = row != nullptr ? row->dim : GenOnlineIsPrivateMessageBlockedInMatch(key) != FALSE;
		info.buttons[0] = { BUTTON_PROFILE, STYLE_PLAIN };
	}
	if (info.dim)
	{
		info.sub = info.group ? GenOnlineRealtime::MATCH_GROUP_MESSAGE_TEXT : GenOnlineRealtime::MATCH_PRIVATE_MESSAGE_TEXT;
	}
	return info;
}

// The friends and requests are copied under a lock, so the lists are built at most twice a second or after a change.
void refresh()
{
	const auto now = std::chrono::steady_clock::now();
	if (!s_dirty && now - s_lastRefresh < std::chrono::milliseconds(REFRESH_MS))
	{
		return;
	}
	s_dirty = FALSE;
	s_lastRefresh = now;
	for (std::vector<Item> &items : s_items)
	{
		items.clear();
	}
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr)
	{
		return;
	}
	std::vector<int64_t> users;
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (auth != nullptr)
	{
		users.push_back(auth->GetUserID());
	}
	buildFriends(social, users);
	buildMessages(social, users);
	if (s_pick.active)
	{
		buildPicker(social, users, s_items[VIEW_PICKER]);
	}
	buildClan(social, users);
	buildRecent(social, users);
	buildBlocked(social);
	requestStats(users);
	// The recent players and the blocked players fold under the requests of the Players tab, collapsed until the player opens them.
	const std::wstring filter = friendsFilter();
	std::vector<Item> &friendItems = s_items[VIEW_FRIENDS];
	for (const Int view : { (Int)VIEW_RECENT, (Int)VIEW_BLOCKED })
	{
		std::vector<Item> rows;
		Int players = 0;
		for (const Item &item : s_items[view])
		{
			if (item.heading)
			{
				rows.push_back(item);
				continue;
			}
			if (matchesFilter(filter, item.name))
			{
				rows.push_back(item);
				++players;
			}
		}
		// A match title without a player under it is dropped.
		std::vector<Item> kept;
		for (size_t i = 0; i < rows.size(); ++i)
		{
			if (rows[i].heading && (i + 1 == rows.size() || rows[i + 1].heading))
			{
				continue;
			}
			kept.push_back(rows[i]);
		}
		if (view == VIEW_RECENT)
		{
			appendSection(friendItems, L"RECENT PLAYERS", GROUP_RECENT, s_recentCount, players > 0 ? kept : std::vector<Item>(), filter);
		}
		else
		{
			appendSection(friendItems, L"BLOCKED", GROUP_BLOCKED, s_blockedCount, players > 0 ? kept : std::vector<Item>(), filter);
		}
	}
	s_card = InviteCard();
	GenOnlineRealtime::DirectChatLine inviteLine;
	if (s_selected > 0 && !GenOnlineRealtime::IsGroupConversationKey(s_selected) && social->GetLatestLobbyInvite(s_selected, inviteLine))
	{
		s_card.present = TRUE;
		s_card.lobbyID = inviteLine.inviteLobbyID;
		s_card.card = inviteLine.invite;
	}
	if (s_selected >= 0)
	{
		if (conversationInfo(s_selected).valid)
		{
			s_selectedSeen = TRUE;
		}
		else if (s_selectedSeen)
		{
			s_selected = -1;
			s_selectedSeen = FALSE;
			s_showConversation = FALSE;
		}
	}
}

void closeMenu()
{
	s_menuUser = -1;
	s_menuGroup = 0;
}

std::wstring playerName(int64_t user)
{
	for (const std::vector<Item> &items : s_items)
	{
		for (const Item &item : items)
		{
			if (!item.heading && item.user == user)
			{
				return item.name;
			}
		}
	}
	UnicodeString name;
	std::string dot;
	UnicodeString status;
	GenOnlineGetConversationPeer(user, name, dot, status);
	return name.str();
}

// The open view comes first, because a clan member also shows in the Friends tab.
const Item *findItem(int64_t user)
{
	for (const Item &item : s_items[currentView()])
	{
		if (!item.heading && item.user == user)
		{
			return &item;
		}
	}
	for (const std::vector<Item> &items : s_items)
	{
		for (const Item &item : items)
		{
			if (!item.heading && item.user == user)
			{
				return &item;
			}
		}
	}
	return nullptr;
}

void clearEntries();

// Shows a conversation in the right pane of the Messages tab. A narrow display switches from the list to it.
void selectConversation(int64_t key)
{
	s_tab = GENONLINE_COMMUNICATOR_MESSAGES;
	s_pick = Pick();
	s_selected = key;
	s_selectedSeen = FALSE;
	s_showConversation = TRUE;
	clearEntries();
	s_dirty = TRUE;
}

void openConversation(int64_t user)
{
	selectConversation(user);
}

void inviteFriend(int64_t user)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr)
	{
		return;
	}
	const std::wstring name = playerName(user);
	social->InviteToLobby(user, [name](std::wstring failure)
		{
			const std::wstring text = failure.empty() ? L"Invite sent to " + name + L"." : failure;
			GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(text.c_str()), false);
		});
}

void runButton(ButtonAction action, int64_t user, int64_t lobby)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr || user <= 0)
	{
		return;
	}
	s_dirty = TRUE;
	switch (action)
	{
	case BUTTON_JOIN:
	{
		UnicodeString failure;
		if (!GenOnlineJoinInvitedLobby(lobby, &failure) && !failure.isEmpty())
		{
			GenOnlineShowNotificationBox(AsciiString::TheEmptyString, failure, false);
		}
		return;
	}
	case BUTTON_INVITE:
		inviteFriend(user);
		return;
	case BUTTON_MESSAGE:
		openConversation(user);
		return;
	case BUTTON_ADD:
		GenOnlineRequestBuddyAdd((Int)user, AsciiString(to_utf8(playerName(user)).c_str()));
		return;
	case BUTTON_ACCEPT:
		social->AcceptPendingRequest(user);
		return;
	case BUTTON_DENY:
		social->RejectPendingRequest(user);
		return;
	case BUTTON_CANCEL:
		social->CancelSentRequest(user);
		return;
	case BUTTON_UNBLOCK:
		social->UnignoreUser(user);
		return;
	case BUTTON_PROFILE:
		GenOnlineSetLookAtPlayer(user, UnicodeString(playerName(user).c_str()));
		GameSpyOpenOverlay(GSOVERLAY_PLAYERINFO);
		return;
	case BUTTON_REMOVE:
		if (social->IsUserFriend(user))
		{
			social->RemoveFriend(user);
		}
		else if (social->IsUserPendingRequest(user))
		{
			social->AcceptPendingRequest(user);
		}
		else
		{
			GenOnlineRequestBuddyAdd((Int)user, AsciiString(to_utf8(playerName(user)).c_str()));
		}
		return;
	case BUTTON_BLOCK:
		if (social->IsUserIgnored(user))
		{
			social->UnignoreUser(user);
		}
		else
		{
			social->IgnoreUser(user);
		}
		GenOnlinePopulateLobbyPlayerListbox();
		return;
	case BUTTON_KICK:
	case BUTTON_MUTE:
	case BUTTON_BAN:
	{
		const GenOnlineRealtime::SanctionType type = action == BUTTON_KICK ? GenOnlineRealtime::SanctionType::Kick
			: action == BUTTON_MUTE ? GenOnlineRealtime::SanctionType::Mute : GenOnlineRealtime::SanctionType::Ban;
		GenOnlineOpenPlaceSanctionDialog(type, user, UnicodeString(playerName(user).c_str()));
		return;
	}
	default:
		return;
	}
}

// The Add friend button adds a found player of exactly the typed name, or Name#tag, else it searches for the name.
void addTypedPlayer()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	const std::wstring text = searchText();
	if (social == nullptr || s_search == nullptr)
	{
		return;
	}
	if (text.empty())
	{
		TheWindowManager->winSetFocus(s_search);
		return;
	}
	const GenOnlineRealtime::NameAndTag typed = GenOnlineRealtime::SplitNameTag(to_utf8(text));
	for (const GenOnlineRealtime::Member &member : social->GetFoundPlayers())
	{
		if (lowered(from_utf8(member.name)) == lowered(from_utf8(typed.name)) && GenOnlineRealtime::MatchesTypedTag(member.tag, typed.tag)
			&& !social->IsUserFriend(member.id) && !social->IsUserIgnored(member.id))
		{
			GenOnlineRequestBuddyAdd((Int)member.id, AsciiString(member.name.c_str()));
			GadgetTextEntrySetText(s_search, UnicodeString::TheEmptyString);
			s_dirty = TRUE;
			return;
		}
	}
	social->FindPlayers(to_utf8(text));
}

std::wstring tagText()
{
	if (s_tag == nullptr)
	{
		return std::wstring();
	}
	UnicodeString text = GadgetTextEntryGetText(s_tag);
	text.trim();
	return text.str();
}

// The two entries serve every tab, so a tab or mode change starts them empty.
void clearEntries()
{
	if (s_search != nullptr)
	{
		GadgetTextEntrySetText(s_search, UnicodeString::TheEmptyString);
	}
	if (s_tag != nullptr)
	{
		GadgetTextEntrySetText(s_tag, UnicodeString::TheEmptyString);
	}
}

void showNotice(const WideChar *text)
{
	GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(text), false);
}

void createTypedClan()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	const std::wstring name = searchText();
	const std::string tag = to_utf8(tagText());
	if (social == nullptr || s_search == nullptr)
	{
		return;
	}
	if (name.empty())
	{
		TheWindowManager->winSetFocus(s_search);
		return;
	}
	if (!GenOnlineRealtime::ClanTagLooksValid(tag))
	{
		showNotice(L"A clan tag has 2 to 5 letters or digits.");
		return;
	}
	social->CreateClan(to_utf8(name), tag);
	clearEntries();
	s_dirty = TRUE;
}

// The Invite a friend button opens the friend picker of the clan.
void startClanInvitePicker()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	const GenOnlineRealtime::Group *clan = social != nullptr ? social->GetClan() : nullptr;
	if (clan == nullptr)
	{
		return;
	}
	s_pick = Pick();
	s_pick.active = TRUE;
	s_pick.clanInvite = TRUE;
	s_pick.addTo = clan->id;
	clearEntries();
	s_first[VIEW_PICKER] = 0;
	s_dirty = TRUE;
}

void startPicker(int64_t addTo)
{
	s_tab = GENONLINE_COMMUNICATOR_MESSAGES;
	s_pick = Pick();
	s_pick.active = TRUE;
	s_pick.addTo = addTo;
	clearEntries();
	s_first[VIEW_PICKER] = 0;
	s_dirty = TRUE;
}

// Creates the friend chat of the ticked friends, or adds them to the chat the picker was opened for.
void finishPicker()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr || !s_pick.active)
	{
		return;
	}
	if (s_pick.chosen.empty())
	{
		showNotice(L"Tick at least one friend.");
		return;
	}
	const std::vector<int64_t> chosen(s_pick.chosen.begin(), s_pick.chosen.end());
	const int64_t addTo = s_pick.addTo;
	const Bool clanInvite = s_pick.clanInvite;
	const std::string name = to_utf8(searchText());
	s_pick = Pick();
	clearEntries();
	s_dirty = TRUE;
	if (clanInvite)
	{
		for (int64_t friendID : chosen)
		{
			social->InviteToClan(addTo, friendID, to_utf8(playerName(friendID)));
		}
	}
	else if (addTo != 0)
	{
		social->AddToFriendGroup(addTo, chosen);
	}
	else if (chosen.size() == 1)
	{
		selectConversation(chosen.front());
	}
	else
	{
		social->CreateFriendGroup(chosen, name);
	}
}

// Enter in the main entry does what the button beside it does.
void submitEntry()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	switch (s_tab)
	{
	case GENONLINE_COMMUNICATOR_FRIENDS:
	{
		const std::wstring text = searchText();
		if (social != nullptr && !text.empty())
		{
			social->FindPlayers(to_utf8(text));
		}
		return;
	}
	case GENONLINE_COMMUNICATOR_MESSAGES:
		finishPicker();
		return;
	case GENONLINE_COMMUNICATOR_CLAN:
		if (social != nullptr && social->GetClan() == nullptr)
		{
			createTypedClan();
		}
		return;
	default:
		return;
	}
}

void openGroupChat(int64_t group)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr || social->FindGroup(group) == nullptr)
	{
		return;
	}
	selectConversation(GenOnlineRealtime::GroupConversationKey(group));
}

void confirmed()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const Confirm confirm = s_confirm;
	s_confirm = Confirm();
	if (social == nullptr || auth == nullptr)
	{
		return;
	}
	if (confirm.action == BUTTON_DISBAND)
	{
		social->DisbandGroup(confirm.group);
	}
	else if (confirm.action == BUTTON_LEAVE)
	{
		social->RemoveGroupMember(confirm.group, auth->GetUserID());
	}
	else if (confirm.action == BUTTON_TRANSFER)
	{
		social->TransferClan(confirm.group, confirm.user);
	}
	s_dirty = TRUE;
}

// A clan cannot be taken back, so leaving it, disbanding it and handing it over ask first.
void askConfirm(ButtonAction action, int64_t group, int64_t user)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	const GenOnlineRealtime::Group *clan = social != nullptr ? social->FindGroup(group) : nullptr;
	if (clan == nullptr)
	{
		return;
	}
	s_confirm = { action, group, user };
	const UnicodeString clanName(from_utf8(social->GetGroupTitle(group)).c_str());
	UnicodeString body;
	if (action == BUTTON_DISBAND)
	{
		body = TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOClanDisbandConfirm", L"Disband %ls? Every member leaves and the clan is gone.", clanName.str());
	}
	else if (action == BUTTON_TRANSFER)
	{
		body = TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOClanTransferConfirm", L"Make %ls the owner of %ls?", playerName(user).c_str(), clanName.str());
	}
	else
	{
		body = TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOClanLeaveConfirm", L"Leave %ls?", clanName.str());
	}
	MessageBoxYesNo(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanConfirmTitle", L"Clan"), body, confirmed, nullptr);
}

void runGroupAction(ButtonAction action, int64_t group, int64_t user)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (social == nullptr || auth == nullptr)
	{
		return;
	}
	s_dirty = TRUE;
	switch (action)
	{
	case BUTTON_OPEN_CHAT:
		openGroupChat(group);
		return;
	case BUTTON_LEAVE:
	{
		const GenOnlineRealtime::Group *target = social->FindGroup(group);
		if (target != nullptr && target->IsClan())
		{
			askConfirm(BUTTON_LEAVE, group, 0);
		}
		else
		{
			social->RemoveGroupMember(group, auth->GetUserID());
		}
		return;
	}
	case BUTTON_ADD_MEMBERS:
		startPicker(group);
		return;
	case BUTTON_CLAN_KICK:
		social->RemoveGroupMember(group, user);
		return;
	case BUTTON_PROMOTE:
		social->SetClanRank(group, user, true);
		return;
	case BUTTON_DEMOTE:
		social->SetClanRank(group, user, false);
		return;
	case BUTTON_TRANSFER:
		askConfirm(BUTTON_TRANSFER, group, user);
		return;
	case BUTTON_DISBAND:
		askConfirm(BUTTON_DISBAND, group, 0);
		return;
	case BUTTON_REVOKE:
		social->RevokeClanInvite(group, user);
		return;
	case BUTTON_ACCEPT_INVITE:
		social->AnswerGroupInvite(group, true);
		return;
	case BUTTON_DECLINE_INVITE:
		social->AnswerGroupInvite(group, false);
		return;
	case BUTTON_PICK:
		if (!s_pick.chosen.erase(user))
		{
			s_pick.chosen.insert(user);
		}
		return;
	default:
		return;
	}
}

void runTopAction(ButtonAction action)
{
	switch (action)
	{
	case BUTTON_ADD:
		addTypedPlayer();
		return;
	case BUTTON_NEW_GROUP:
		startPicker(0);
		return;
	case BUTTON_SORT:
		GenOnlineServicesManager::Settings.Social_SetConversationSort((GenOnlineServicesManager::Settings.Social_ConversationSort() + 1) % 3);
		s_first[VIEW_MESSAGES] = 0;
		s_dirty = TRUE;
		return;
	case BUTTON_INVITE_JOIN:
	case BUTTON_INVITE_DISMISS:
	{
		GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
		if (!s_card.present || social == nullptr)
		{
			return;
		}
		if (action == BUTTON_INVITE_JOIN)
		{
			UnicodeString failure;
			if (!GenOnlineJoinInvite(s_selected, s_card.lobbyID, &failure))
			{
				if (!failure.isEmpty())
				{
					showNotice(failure.str());
				}
				return;
			}
		}
		else
		{
			social->MarkLobbyInviteActed(s_selected, s_card.lobbyID);
		}
		s_card.card.acted = TRUE;
		s_dirty = TRUE;
		return;
	}
	case BUTTON_MANAGE:
		GenOnlineHidePlayerCard();
		s_manageOpen = !s_manageOpen;
		return;
	case BUTTON_CANCEL_PICK:
		s_pick = Pick();
		clearEntries();
		s_dirty = TRUE;
		return;
	case BUTTON_CREATE_GROUP:
	case BUTTON_ADD_PICKED:
	case BUTTON_CLAN_INVITE:
		finishPicker();
		return;
	case BUTTON_CREATE_CLAN:
		createTypedClan();
		return;
	case BUTTON_INVITE_PICK:
		startClanInvitePicker();
		return;
	default:
		return;
	}
}

std::string utcNowIso()
{
	const std::time_t now = std::time(nullptr);
	std::tm utc = {};
	gmtime_s(&utc, &now);
	char buffer[32];
	std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &utc);
	return buffer;
}

Rect windowRect()
{
	Int right = 0;
	Int dockBottom = 0;
	if (!GenOnlineDockGetCommunicatorAnchor(&right, &dockBottom))
	{
		right = scaleX(759);
		dockBottom = scaleY(36);
	}
	const Int minTop = dockBottom + scaleY(DOCK_GAP);
	const Int displayWidth = static_cast<Int>(TheDisplay->getWidth());
	const Int displayHeight = static_cast<Int>(TheDisplay->getHeight());
	const Int width = (std::min)(scaleX(WINDOW_WIDTH), right);
	const Int height = (std::min)(scaleY(WINDOW_HEIGHT), displayHeight - scaleY(WINDOW_MIN_BOTTOM_GAP) - minTop);
	Rect rect;
	if (s_moved)
	{
		const GenOnlineRealtime::WindowPoint point = GenOnlineRealtime::ClampWindowPosition(s_posX, s_posY, width, height, displayWidth, displayHeight, minTop);
		s_posX = point.x;
		s_posY = point.y;
		rect.left = point.x;
		rect.top = point.y;
		rect.right = point.x + width;
		rect.bottom = point.y + height;
		return rect;
	}
	rect.right = right;
	rect.top = minTop;
	rect.bottom = minTop + height;
	rect.left = (std::max)(0, right - width);
	return rect;
}

Int itemHeight(const Item &item)
{
	return scaleY(item.heading ? GROUP : ROW);
}

UnicodeString styledName(int64_t user, const std::wstring &name, Bool dim);

void drawHeader(const Rect &window, Int mouseX, Int mouseY)
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const Int pad = scaleX(PAD);
	const Int top = window.top;
	const Int bottom = top + scaleY(HEADER);
	TheWindowManager->winFillRect(stripFill(), 1.0f, window.left + frameInset(), top + frameInset(), window.right - frameInset(), bottom);
	const Int emblem = scaleY(HEADER_EMBLEM);
	const int64_t self = auth != nullptr ? auth->GetUserID() : -1;
	const std::wstring name = auth != nullptr ? auth->GetDisplayNameW() : std::wstring();
	drawEmblemWithDot(self, GenOnlineServicesManager::Settings.Social_PresenceStatus(), window.left + pad, top + (bottom - top - emblem) / 2, emblem);

	const Int closeSize = scaleY(16);
	Hit close = { { window.right - pad - closeSize, top + (bottom - top - closeSize) / 2, window.right - pad, top + (bottom - top + closeSize) / 2 }, HIT_CLOSE, -1, 0 };
	s_hits.push_back(close);
	TheWindowManager->winDrawImage(TheMappedImageCollection->findImageByName(close.rect.contains(mouseX, mouseY) ? "XbuttonHilite" : "XbuttonEnabled"), close.rect.left, close.rect.top, close.rect.right, close.rect.bottom);

	const Int textLeft = window.left + pad + emblem + scaleX(6);
	const UnicodeString styled = styledName(self, name, FALSE);
	drawText(s_textName, styled, textLeft, top, bottom, close.rect.left - pad, WHITE);
	const UnicodeString ownTag = GenOnlineTagText(self);
	if (!ownTag.isEmpty())
	{
		drawText(s_textName, ownTag, textLeft + textWidth(s_textName, styled), top, bottom, close.rect.left - pad, muted());
	}
}

Bool clanTabVisible()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	return social != nullptr && GenOnlineRealtime::ClanTabVisible(social->GetClan() != nullptr, social->GetGroupInvites().size(), GenOnlineRealtimeBridge::HasPermission(GenOnlineRealtime::PERMISSION_CLANS_CREATE));
}

void drawTabs(const Rect &window, Int mouseX, Int mouseY)
{
	const Int top = window.top + scaleY(HEADER);
	const Int bottom = top + scaleY(TABS);
	const Int stripLeft = window.left + frameInset();
	const Int stripRight = window.right - frameInset();
	struct TabSpec
	{
		const char *key;
		const WideChar *text;
		Int badge;
	};
	const TabSpec specs[GENONLINE_COMMUNICATOR_TABS] = {
		{ "GUI:GOMessagesTab", L"Messages", s_messagesUnread },
		{ "GUI:GOPlayersTab", L"Players", s_requestsReceived },
		{ "GUI:GOClanTab", L"Clan", s_invitesOpen },
	};
	// The tabs join into one strip that shares its seams, the rule of the options menu tabs. The Clan tab hides while it has nothing to show.
	std::vector<Int> shown = { GENONLINE_COMMUNICATOR_MESSAGES, GENONLINE_COMMUNICATOR_FRIENDS };
	if (clanTabVisible())
	{
		shown.push_back(GENONLINE_COMMUNICATOR_CLAN);
	}
	const Int count = (Int)shown.size();
	for (Int i = 0; i < count; ++i)
	{
		const Int tab = shown[i];
		const Int tabLeft = stripLeft + (stripRight - stripLeft) * i / count;
		const Int tabRight = stripLeft + (stripRight - stripLeft) * (i + 1) / count;
		Hit hit = { { tabLeft, top, tabRight, bottom }, HIT_TAB, -1, tab };
		s_hits.push_back(hit);
		const Bool open = tab == s_tab;
		const UnicodeString label = TheGameText->FETCH_OR_SUBSTITUTE(specs[tab].key, specs[tab].text);
		const Int badgeCount = specs[tab].badge;
		const Int badge = badgeCount > 0 ? badgeWidth(badgeCount) + scaleX(3) : 0;
		const Int labelWidth = textWidth(s_textSmall, label);
		const Int left = hit.rect.left + (hit.rect.right - hit.rect.left - labelWidth - badge) / 2;
		const Bool lit = !open && hit.rect.contains(mouseX, mouseY);
		GenOnlineDrawKitStripTab(tabLeft, top, tabRight - tabLeft, bottom - top, i == 0, open, i + 1 < count && shown[i + 1] == s_tab, lit);
		drawText(s_textSmall, label, left, top, bottom, hit.rect.right, GenOnlineKitTextColor(lit));
		if (badge > 0)
		{
			drawBadge(left + labelWidth + badge, top, bottom, badgeCount);
		}
	}
}

// The name of a player as chat lines show it: the role box, the dim clan tag and the bold name.
UnicodeString styledName(int64_t user, const std::wstring &name, Bool dim)
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineRealtime::Member member;
	member.id = user;
	member.name = to_utf8(name);
	member.badges = GenOnlineRealtimeBridge::BadgesOf(user);
	std::string clan = GenOnlineRealtimeBridge::ClanTagOf(user);
	clan.erase(std::remove_if(clan.begin(), clan.end(), [](char c) { return c == '[' || c == ']'; }), clan.end());
	if (!clan.empty())
	{
		GenOnlineRealtime::ClanRef ref;
		ref.tag = clan;
		member.clan = ref;
	}
	GenOnlineChatLineParts parts;
	GenOnlineRealtimeBridge::FillChatAuthor(parts, member, auth != nullptr && auth->GetUserID() == user);
	if (dim)
	{
		parts.nameColor = muted();
	}
	return GenOnlineChatName(parts);
}

void drawRow(const Item &item, const Rect &row, Int mouseX, Int mouseY)
{
	const Int pad = scaleX(PAD);
	const Bool selected = (item.user == s_menuUser && item.user > 0) || item.picked;
	const Bool hot = row.contains(mouseX, mouseY);
	if (selected || hot)
	{
		GenOnlineDrawKitRow(row.left, row.top, row.right, row.bottom, hot);
	}
	s_hits.push_back({ row, HIT_ROW, item.user, 0, item.groupID });

	const Int emblem = scaleY(EMBLEM);
	drawEmblemWithDot(item.user, item.dot, row.left + pad, row.top + (row.bottom - row.top - emblem) / 2, emblem);

	// The buttons sit right aligned, the unread count left of them.
	Int right = row.right - pad;
	const Int buttonTop = row.top + (row.bottom - row.top - scaleY(BUTTON_HEIGHT)) / 2;
	for (Int i = 2; i >= 0; --i)
	{
		const RowButton &button = item.buttons[i];
		if (button.action == BUTTON_NONE)
		{
			continue;
		}
		const UnicodeString label = buttonLabel(button.action, item.user);
		Hit hit = { { right - buttonWidth(label), buttonTop, right, buttonTop + scaleY(BUTTON_HEIGHT) }, HIT_BUTTON, item.user, button.action, item.groupID };
		s_hits.push_back(hit);
		drawButton(hit.rect, label, button.style, hit.rect.contains(mouseX, mouseY));
		right = hit.rect.left - scaleX(4);
	}
	if (item.unread > 0)
	{
		drawBadge(right, row.top, row.bottom, item.unread);
		right -= badgeWidth(item.unread) + scaleX(4);
	}

	const Int textLeft = row.left + pad + emblem + scaleX(6);
	// The name and activity lines are centred as one block with a gap between them.
	s_textName->setText(UnicodeString(item.name.c_str()));
	s_textSmall->setText(UnicodeString(item.activity.c_str()));
	const Int nameHeight = textHeight(s_textName);
	const Int activityHeight = textHeight(s_textSmall);
	const Int gap = scaleY(1);
	const Int blockTop = row.top + (row.bottom - row.top - nameHeight - gap - activityHeight) / 2;
	const Bool dim = item.dot == "offline";
	const UnicodeString title = styledName(item.user, item.name, dim);
	drawText(s_textName, title, textLeft, blockTop, blockTop + nameHeight, right, hot ? GenOnlineKitTextColor(TRUE) : WHITE);
	const UnicodeString tag = GenOnlineTagText(item.user);
	if (!tag.isEmpty())
	{
		drawText(s_textName, tag, textLeft + textWidth(s_textName, title), blockTop, blockTop + nameHeight, right, muted());
	}
	drawText(s_textSmall, UnicodeString(item.activity.c_str()), textLeft, blockTop + nameHeight + gap, blockTop + nameHeight + gap + activityHeight, right, hot ? GenOnlineKitTextColor(TRUE) : muted());
}

void drawHeading(const Item &item, const Rect &row, Int mouseX, Int mouseY)
{
	const Int pad = scaleX(PAD);
	std::wstring text = item.label;
	if (item.count >= 0)
	{
		text += L" \u00B7 " + std::to_wstring(item.count);
	}
	Int textLeft = row.left + pad;
	const Bool folds = item.group != GROUP_NONE;
	if (folds)
	{
		s_hits.push_back({ row, HIT_GROUP, -1, item.group });
		const Bool collapsed = !s_groupOpen[item.group];
		const Int chevron = row.bottom - row.top - scaleY(2);
		GenOnlineDrawDockIcon(collapsed ? "GODockChevronRight" : "GODockChevronDown", row.contains(mouseX, mouseY), textLeft, row.top + scaleY(1), chevron);
		textLeft += chevron + scaleX(2);
	}
	drawText(s_textSmall, UnicodeString(text.c_str()), textLeft, row.top, row.bottom, row.right - pad, folds && row.contains(mouseX, mouseY) ? GenOnlineKitTextColor(TRUE) : item.group == GROUP_REQUESTS && item.count > 0 ? WHITE : muted());
}

// A framed box with a short label, the icon of a conversation that is no single player.
void drawKindIcon(const Item &item, Int x, Int y, Int size)
{
	using GenOnlineRealtime::ConversationKind;
	if (item.kind == static_cast<Int>(ConversationKind::Dm))
	{
		drawEmblemWithDot(item.user, item.dot, x, y, size);
		return;
	}
	Color fill = GameMakeColor(24, 44, 120, 255);
	Color frame = GameMakeColor(37, 52, 255, 255);
	std::wstring label = L"GRP";
	if (item.kind == static_cast<Int>(ConversationKind::Clan))
	{
		fill = GameMakeColor(16, 70, 44, 255);
		frame = GameMakeColor(60, 200, 120, 255);
		label = item.label.empty() ? std::wstring(L"CLAN") : item.label.substr(0, 4);
	}
	else if (item.kind == static_cast<Int>(ConversationKind::Staff))
	{
		fill = GameMakeColor(70, 30, 90, 255);
		frame = GameMakeColor(180, 100, 220, 255);
		label = L"STF";
	}
	TheWindowManager->winFillRect(fill, 1.0f, x, y, x + size, y + size);
	GadgetListBoxDrawKitFrame(frame, x, y, size, size);
	const UnicodeString text(label.c_str());
	drawText(s_textTiny, text, x + (size - textWidth(s_textTiny, text)) / 2, y, y + size, x + size, item.dim ? muted() : WHITE);
}

void drawConversationRow(const Item &item, const Rect &row, Int mouseX, Int mouseY)
{
	const Int pad = scaleX(PAD);
	const Bool selected = item.key == s_selected;
	const Bool hot = row.contains(mouseX, mouseY);
	// The open conversation has the full row art, a row under the mouse only the faint one.
	if (selected || hot)
	{
		GenOnlineDrawKitRow(row.left, row.top, row.right, row.bottom, selected);
	}
	s_hits.push_back({ row, HIT_CONVERSATION, item.key, 0 });

	const Int emblem = scaleY(EMBLEM);
	drawKindIcon(item, row.left + pad, row.top + (row.bottom - row.top - emblem) / 2, emblem);
	Int right = row.right - pad;
	const Int buttonTop = row.top + (row.bottom - row.top - scaleY(BUTTON_HEIGHT)) / 2;
	for (Int i = 2; i >= 0; --i)
	{
		const RowButton &button = item.buttons[i];
		if (button.action == BUTTON_NONE)
		{
			continue;
		}
		const UnicodeString label = buttonLabel(button.action, item.user);
		Hit hit = { { right - buttonWidth(label), buttonTop, right, buttonTop + scaleY(BUTTON_HEIGHT) }, HIT_BUTTON, item.user, button.action, item.groupID };
		s_hits.push_back(hit);
		drawButton(hit.rect, label, button.style, hit.rect.contains(mouseX, mouseY));
		right = hit.rect.left - scaleX(4);
	}
	if (item.unread > 0)
	{
		drawBadge(right, row.top, row.bottom, item.unread);
		right -= badgeWidth(item.unread) + scaleX(4);
	}
	const Int textLeft = row.left + pad + emblem + scaleX(6);
	s_textName->setText(UnicodeString(item.name.c_str()));
	s_textSmall->setText(UnicodeString(item.activity.c_str()));
	const Int nameHeight = textHeight(s_textName);
	const Int activityHeight = textHeight(s_textSmall);
	const Int gap = scaleY(1);
	const Int blockTop = row.top + (row.bottom - row.top - nameHeight - gap - activityHeight) / 2;
	const UnicodeString title = item.kind == static_cast<Int>(GenOnlineRealtime::ConversationKind::Dm) ? styledName(item.user, item.name, item.dim) : UnicodeString(item.name.c_str());
	drawText(s_textName, title, textLeft, blockTop, blockTop + nameHeight, right, item.dim ? muted() : selected ? GenOnlineKitTextColor(TRUE) : WHITE);
	if (item.kind == static_cast<Int>(GenOnlineRealtime::ConversationKind::Dm))
	{
		const UnicodeString tag = GenOnlineTagText(item.user);
		if (!tag.isEmpty())
		{
			drawText(s_textName, tag, textLeft + textWidth(s_textName, title), blockTop, blockTop + nameHeight, right, muted());
		}
	}
	drawText(s_textSmall, UnicodeString(item.activity.c_str()), textLeft, blockTop + nameHeight + gap, blockTop + nameHeight + gap + activityHeight, right, item.dim ? muted() : selected ? GenOnlineKitTextColor(TRUE) : muted());
}

// A kit image stretched over the column width, its height following the image shape but at most the limit.
Int drawKitCap(const Image *image, Int x, Int y, Int width, Int limit, Bool fromBottom)
{
	Int height = image->getImageWidth() > 0 ? (image->getImageHeight() * width + image->getImageWidth() / 2) / image->getImageWidth() : width;
	height = (std::min)(height, limit);
	const Int top = fromBottom ? y - height : y;
	TheWindowManager->winDrawImage(image, x, top, x + width, top + height);
	return height;
}

void drawKitPill(KitScrollImage first, Int x, Int top, Int width, Int bottom)
{
	const Int half = (bottom - top) / 2;
	const Int capTop = drawKitCap(GadgetListBoxGetKitScrollImage(first), x, top, width, half, FALSE);
	const Int capBottom = drawKitCap(GadgetListBoxGetKitScrollImage(static_cast<KitScrollImage>(first + 2)), x, bottom, width, half, TRUE);
	if (bottom - capBottom > top + capTop)
	{
		TheWindowManager->winDrawImage(GadgetListBoxGetKitScrollImage(static_cast<KitScrollImage>(first + 1)), x, top + capTop, x + width, bottom - capBottom);
	}
}

// The scroll column of the lobby lists: a frame line, then the arrow cells and the thumb box between them, like the kit list scroll bar.
void drawScrollColumn(Int view, Int left, Int top, Int bottom, Int first, Int visible, Int total, Int mouseX, Int mouseY)
{
	const Int width = SCROLL_COLUMN;
	const Int line = GadgetListBoxGetKitScrollLineWidth();
	GadgetListBoxDrawKitLines(left - line, top, line, bottom - top, TRUE, FALSE, FALSE, FALSE);
	const Rect up = { left, top, left + width, top + width };
	const Rect down = { left, bottom - width, left + width, bottom };
	s_hits.push_back({ up, HIT_SCROLL_UP, -1, 0 });
	s_hits.push_back({ down, HIT_SCROLL_DOWN, -1, 0 });
	Int cellX, cellWidth;
	GadgetListBoxGetKitScrollSpan(KIT_SCROLL_SPAN_CONTENT, left, width, &cellX, &cellWidth);
	Int chevronX, chevronWidth;
	GadgetListBoxGetKitScrollSpan(KIT_SCROLL_SPAN_CHEVRON, left, width, &chevronX, &chevronWidth);
	const Rect arrows[2] = { up, down };
	for (Int i = 0; i < 2; ++i)
	{
		const Bool atEnd = i == 0 ? first <= 0 : first + visible >= total;
		const Int state = atEnd ? 3 : arrows[i].contains(mouseX, mouseY) ? 1 : 0;
		// The cell sits on the thumb side of its button like the list scroll bar cells.
		const Int cellTop = i == 0 ? up.bottom - cellWidth : down.top;
		TheWindowManager->winDrawImage(GadgetListBoxGetKitScrollImage(static_cast<KitScrollImage>(KIT_SCROLL_CELL + state)), cellX, cellTop, cellX + cellWidth, cellTop + cellWidth);
		const Int base = i == 0 ? KIT_SCROLL_UP : KIT_SCROLL_DOWN;
		const Image *image = GadgetListBoxGetKitScrollImage(static_cast<KitScrollImage>(base + state));
		const Int chevronHeight = image->getImageWidth() > 0 ? (std::min)(cellWidth, (image->getImageHeight() * chevronWidth + image->getImageWidth() / 2) / image->getImageWidth()) : chevronWidth;
		const Int chevronY = cellTop + (cellWidth - chevronHeight) / 2;
		TheWindowManager->winDrawImage(image, chevronX, chevronY, chevronX + chevronWidth, chevronY + chevronHeight);
	}
	const Int trackTop = up.bottom + 1;
	const Int trackBottom = down.top - 1;
	if (trackBottom <= trackTop)
	{
		return;
	}
	const Int track = trackBottom - trackTop;
	const Int thumbHeight = (std::min)(track, (std::max)(cellWidth, track * visible / total));
	const Int travel = track - thumbHeight;
	const Int hidden = total - visible;
	const Int thumbTop = trackTop + (hidden > 0 ? travel * first / hidden : 0);
	const Bool hot = s_scrollDragView == view || (mouseX >= left && mouseX < left + width && mouseY >= trackTop && mouseY < trackBottom);
	Int thumbX, thumbWidth;
	GadgetListBoxGetKitScrollSpan(KIT_SCROLL_SPAN_THUMB, left, width, &thumbX, &thumbWidth);
	drawKitPill(hot ? KIT_SCROLL_THUMB_HILITE_TOP : KIT_SCROLL_THUMB_TOP, thumbX, thumbTop, thumbWidth, thumbTop + thumbHeight);
	s_scrollTrack[view] = { trackTop, travel, thumbTop, thumbHeight, hidden };
	s_hits.push_back({ { left, trackTop, left + width, trackBottom }, HIT_SCROLL_TRACK, -1, view });
}

// Moves the dragged list so its thumb follows the mouse, keeping the grab point under it.
void scrollDragTo(Int mouseY)
{
	const ScrollTrack &track = s_scrollTrack[s_scrollDragView];
	if (track.travel <= 0 || track.hidden <= 0)
	{
		return;
	}
	const Int offset = std::clamp(mouseY - s_scrollDragOffset - track.top, 0, track.travel);
	s_first[s_scrollDragView] = (offset * track.hidden + track.travel / 2) / track.travel;
}

void drawList(const Rect &listArea, Int view, Int mouseX, Int mouseY)
{
	Rect area = listArea;
	const Int top = area.top;
	const Int bottom = area.bottom;
	std::vector<Item> &items = s_items[view];
	if (items.empty())
	{
		const WideChar *empty[VIEW_COUNT] = {
			L"No conversations yet. Start a new chat.",
			L"No requests, recent players or blocked players yet.",
			L"You are not in a clan. Create one above or wait for an invite.",
			L"The players of your next games show here.",
			L"Nobody is blocked",
			L"No friends to choose yet.",
		};
		if (view == VIEW_MESSAGES && !filterText().empty())
		{
			drawText(s_textSmall, UnicodeString(L"No conversation matches the search."), area.left + scaleX(PAD), top + scaleY(4), top + scaleY(4 + ROW), area.right - scaleX(PAD), muted());
			return;
		}
		const Bool bClanInviteOnly = view == VIEW_CLAN && !GenOnlineRealtimeBridge::HasPermission(GenOnlineRealtime::PERMISSION_CLANS_CREATE);
		drawText(s_textSmall, UnicodeString(bClanInviteOnly ? L"You are not in a clan. A clan invite shows here." : empty[view]), area.left + scaleX(PAD), top + scaleY(4), top + scaleY(4 + ROW), area.right - scaleX(PAD), muted());
		return;
	}

	// The first row scrolls no further than the last row reaching the bottom.
	const Int height = bottom - top - scaleY(2);
	Int maxFirst = (Int)items.size();
	Int used = 0;
	while (maxFirst > 0 && used + itemHeight(items[maxFirst - 1]) <= height)
	{
		used += itemHeight(items[maxFirst - 1]);
		--maxFirst;
	}
	s_first[view] = std::clamp(s_first[view], 0, maxFirst);
	const Bool scrolls = maxFirst > 0 && GadgetListBoxHasKitScrollBar();
	if (scrolls)
	{
		area.right -= SCROLL_COLUMN;
	}

	Int y = top + scaleY(2);
	for (Int i = s_first[view]; i < (Int)items.size(); ++i)
	{
		const Item &item = items[i];
		const Int rowHeight = itemHeight(item);
		if (y + rowHeight > bottom)
		{
			break;
		}
		const Rect row = { area.left, y, area.right, y + rowHeight };
		if (item.heading)
		{
			drawHeading(item, row, mouseX, mouseY);
		}
		else if (item.conversation)
		{
			drawConversationRow(item, row, mouseX, mouseY);
		}
		else
		{
			drawRow(item, row, mouseX, mouseY);
		}
		y += rowHeight;
	}
	if (scrolls)
	{
		const Int total = (Int)items.size();
		drawScrollColumn(view, area.right, top, bottom, s_first[view], total - maxFirst, total, mouseX, mouseY);
	}
}

void drawFooter(const Rect &window)
{
	const Int pad = scaleX(PAD);
	const Int top = window.bottom - scaleY(FOOTER);
	TheWindowManager->winFillRect(lineColor(), 1.0f, window.left, top, window.right, top + frameInset());
	std::wstring left;
	std::wstring right;
	switch (currentView())
	{
	case VIEW_MESSAGES:
		left = std::to_wstring(s_conversations) + (s_conversations == 1 ? L" conversation \u00B7 " : L" conversations \u00B7 ") + std::to_wstring(s_friendsOnline) + L" of " + std::to_wstring(s_friendsTotal) + L" friends online";
		break;
	case VIEW_PICKER:
		left = L"Tick the friends for the chat";
		break;
	case VIEW_FRIENDS:
		left = std::to_wstring(s_requestsReceived) + (s_requestsReceived == 1 ? L" friend request" : L" friend requests");
		right = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCommunicatorActionsHint", L"Click a player for actions").str();
		break;
	case VIEW_CLAN:
	{
		GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
		const GenOnlineRealtime::Group *clan = social != nullptr ? social->GetClan() : nullptr;
		if (clan != nullptr)
		{
			left = std::to_wstring(clan->members.size()) + L" of " + std::to_wstring(clan->member_limit.value_or(0)) + L" members";
		}
		break;
	}
	default:
		break;
	}
	drawText(s_textTiny, UnicodeString(left.c_str()), window.left + pad, top, window.bottom, window.right - pad, muted());
	if (!right.empty())
	{
		const UnicodeString text(right.c_str());
		drawText(s_textTiny, text, window.right - pad - textWidth(s_textTiny, text), top, window.bottom, window.right - pad, muted());
	}
}

TopRow topRow()
{
	TopRow row;
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	switch (currentView())
	{
	case VIEW_FRIENDS:
		row.present = TRUE;
		row.hintKey = "GUI:GOFriendAddHint";
		row.hintText = L"Add a friend as Name#tag";
		row.buttons = { BUTTON_ADD };
		break;
	case VIEW_PICKER:
		row.present = TRUE;
		if (s_pick.addTo == 0)
		{
			row.hintKey = "GUI:GOGroupNameHint";
			row.hintText = L"Name (optional)";
		}
		row.buttons = { s_pick.addTo == 0 ? BUTTON_CREATE_GROUP : BUTTON_ADD_PICKED, BUTTON_CANCEL_PICK };
		break;
	case VIEW_CLAN:
	{
		const GenOnlineRealtime::Group *clan = social != nullptr ? social->GetClan() : nullptr;
		const GenOnlineRealtime::GroupRank rank = clan != nullptr && auth != nullptr ? GenOnlineRealtime::RankOf(*clan, auth->GetUserID()) : GenOnlineRealtime::GroupRank::Member;
		const GenOnlineRealtime::ClanTopRow kind = GenOnlineRealtime::ClanTopRowOf(clan != nullptr, GenOnlineRealtimeBridge::HasPermission(GenOnlineRealtime::PERMISSION_CLANS_CREATE), rank);
		if (kind == GenOnlineRealtime::ClanTopRow::Create)
		{
			row.present = TRUE;
			row.hintKey = "GUI:GOClanNameHint";
			row.hintText = L"Clan name";
			row.tag = TRUE;
			row.buttons = { BUTTON_CREATE_CLAN };
		}
		else if (kind == GenOnlineRealtime::ClanTopRow::Invite)
		{
			// Only friends can be invited, so the row is a button that opens the friend picker.
			row.present = TRUE;
			row.buttons = s_pick.active ? std::vector<ButtonAction>{ BUTTON_CLAN_INVITE, BUTTON_CANCEL_PICK } : std::vector<ButtonAction>{ BUTTON_INVITE_PICK };
		}
		break;
	}
	default:
		break;
	}
	return row;
}

// The entries are child windows that draw over the window.
void layoutSearch(const Rect &window)
{
	if (s_search == nullptr)
	{
		return;
	}
	const TopRow row = topRow();
	const Bool shown = row.hintText != nullptr;
	const Bool tagShown = shown && row.tag;
	s_search->winHide(!shown);
	if (s_tag != nullptr)
	{
		s_tag->winHide(!tagShown);
	}
	if (!shown)
	{
		return;
	}
	if (s_hintKey != row.hintKey)
	{
		s_hintKey = row.hintKey;
		s_search->winSetText(TheGameText->FETCH_OR_SUBSTITUTE(row.hintKey, row.hintText));
	}
	const Int pad = scaleX(PAD);
	const Int gap = scaleX(BUTTON_GAP);
	Int width = window.right - window.left - 2 * pad;
	for (ButtonAction action : row.buttons)
	{
		width -= buttonWidth(buttonLabel(action, 0)) + gap;
	}
	if (tagShown)
	{
		width -= scaleX(TAG_WIDTH) + gap;
	}
	const Int top = scaleY(HEADER + TABS) + scaleY(PAD) + s_topRowShift;
	s_search->winSetPosition(pad, top);
	s_search->winSetSize(width, scaleY(SEARCH));
	if (tagShown && s_tag != nullptr)
	{
		s_tag->winSetPosition(pad + width + gap, top);
		s_tag->winSetSize(scaleX(TAG_WIDTH), scaleY(SEARCH));
	}
}

// The buttons sit right aligned on the row of the entries, the first one leftmost.
void drawTopRow(const Rect &window, Int mouseX, Int mouseY)
{
	const TopRow row = topRow();
	const Int pad = scaleX(PAD);
	const Int top = window.top + scaleY(HEADER + TABS) + scaleY(PAD) + s_topRowShift;
	Int right = window.right - pad;
	for (Int i = (Int)row.buttons.size() - 1; i >= 0; --i)
	{
		const ButtonAction action = row.buttons[i];
		const UnicodeString label = buttonLabel(action, 0);
		const Rect rect = { right - buttonWidth(label), top, right, top + scaleY(SEARCH) };
		s_hits.push_back({ rect, HIT_ACTION, 0, action });
		drawButton(rect, label, STYLE_PLAIN, rect.contains(mouseX, mouseY));
		right = rect.left - scaleX(BUTTON_GAP);
	}
}

void drawPlayerMenu(Int mouseX, Int mouseY);

// The lobby invite of the conversation as a card: the lobby, its map and players, Join and Dismiss. It greys out once the invite was acted on or expired.
// Returns the height the card takes, gaps included.
Int drawInviteCard(const Rect &conv, Int top, Int mouseX, Int mouseY)
{
	using GenOnlineRealtime::LobbyInviteState;
	const Int pad = scaleX(PAD);
	const Int cardHeight = scaleY(INVITE_CARD);
	const Int gap = scaleY(4);
	const LobbyInviteState state = GenOnlineRealtime::LobbyInviteStateOf(s_card.card, utcNowIso());
	const Bool pending = state == LobbyInviteState::Pending;
	const Rect card = { conv.left + pad, top + gap, conv.right - pad, top + gap + cardHeight };
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_FIELD_FILL, GameMakeColor(12, 16, 42, 255)), 1.0f, card.left, card.top, card.right, card.bottom);
	GadgetListBoxDrawKitFrame(pending ? GOUIColor(GOUICOLOR_LINE_HILITE, GameMakeColor(37, 52, 255, 255)) : lineColor(), card.left, card.top, card.right - card.left, card.bottom - card.top);

	Int right = card.right - pad;
	if (pending)
	{
		const Int buttonTop = card.top + (cardHeight - scaleY(BUTTON_HEIGHT)) / 2;
		for (ButtonAction action : { BUTTON_INVITE_DISMISS, BUTTON_INVITE_JOIN })
		{
			const UnicodeString label = buttonLabel(action, 0);
			const Rect button = { right - buttonWidth(label), buttonTop, right, buttonTop + scaleY(BUTTON_HEIGHT) };
			s_hits.push_back({ button, HIT_ACTION, 0, action });
			drawButton(button, label, STYLE_PLAIN, button.contains(mouseX, mouseY));
			right = button.left - scaleX(4);
		}
	}
	const WideChar *stateText = state == LobbyInviteState::Expired ? L"Expired" : state == LobbyInviteState::Acted ? L"Answered" : L"";
	std::wstring details = from_utf8(s_card.card.mapName.empty() ? std::string("Unknown map") : s_card.card.mapName) + L" \x00B7 " + std::to_wstring(s_card.card.players) + L"/" + std::to_wstring(s_card.card.maxPlayers) + L" players";
	if (!pending)
	{
		details += L" \x00B7 " + std::wstring(stateText);
	}
	const UnicodeString title = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOLobbyInviteTitle", L"Game invite");
	s_textName->setText(UnicodeString(L"A"));
	s_textSmall->setText(UnicodeString(L"A"));
	const Int lineGap = scaleY(1);
	const Int heading = textHeight(s_textSmall);
	const Int nameHeight = textHeight(s_textName);
	const Int block = heading + lineGap + nameHeight + lineGap + heading;
	Int y = card.top + (cardHeight - block) / 2;
	const Int textLeft = card.left + pad;
	drawText(s_textSmall, title, textLeft, y, y + heading, right, muted());
	y += heading + lineGap;
	drawText(s_textName, UnicodeString(from_utf8(s_card.card.lobbyName).c_str()), textLeft, y, y + nameHeight, right, pending ? WHITE : muted());
	y += nameHeight + lineGap;
	drawText(s_textSmall, UnicodeString(details.c_str()), textLeft, y, y + heading, right, muted());
	return cardHeight + 2 * gap;
}

void drawConversation(const Rect &window, const Rect &conv, const ConversationInfo &info, Int mouseX, Int mouseY, Bool paneAllowed)
{
	const Int pad = scaleX(PAD);
	const Int headerHeight = scaleY(CONVERSATION_HEADER);
	const Int headerBottom = conv.top + headerHeight;
	TheWindowManager->winFillRect(stripFill(), 1.0f, conv.left, conv.top, conv.right, headerBottom);
	TheWindowManager->winFillRect(lineColor(), 1.0f, conv.left, headerBottom - frameInset(), conv.right, headerBottom);
	Int left = conv.left + pad;
	Int right = conv.right - pad;
	if (narrowLayout())
	{
		const Int size = scaleY(BUTTON_HEIGHT);
		const Rect back = { left, conv.top + (headerHeight - size) / 2, left + size + scaleX(6), conv.top + (headerHeight + size) / 2 };
		s_hits.push_back({ back, HIT_BACK, -1, 0 });
		drawButton(back, UnicodeString(L"<"), STYLE_PLAIN, back.contains(mouseX, mouseY));
		left = back.right + scaleX(6);
	}
	const Int buttonTop = conv.top + (headerHeight - scaleY(BUTTON_HEIGHT)) / 2;
	for (Int i = 1; i >= 0; --i)
	{
		const RowButton &button = info.buttons[i];
		if (button.action == BUTTON_NONE)
		{
			continue;
		}
		const UnicodeString label = buttonLabel(button.action, info.user);
		Hit hit = { { right - buttonWidth(label), buttonTop, right, buttonTop + scaleY(BUTTON_HEIGHT) }, HIT_BUTTON, info.user, button.action, info.groupID };
		s_hits.push_back(hit);
		drawButton(hit.rect, label, button.style, hit.rect.contains(mouseX, mouseY));
		right = hit.rect.left - scaleX(4);
	}
	s_textName->setText(UnicodeString(info.name.c_str()));
	s_textSmall->setText(UnicodeString(info.sub.c_str()));
	const Int nameHeight = textHeight(s_textName);
	const Int subHeight = textHeight(s_textSmall);
	const Int gap = scaleY(1);
	const Int blockTop = conv.top + (headerHeight - nameHeight - gap - subHeight) / 2;
	Int nameLeft = left;
	if (!info.group)
	{
		const Int portrait = scaleY(EMBLEM);
		drawEmblemWithDot(info.user, info.dot, nameLeft, conv.top + (headerHeight - portrait) / 2, portrait);
		nameLeft += portrait + scaleX(6);
	}
	const UnicodeString title = fitted(s_textName, info.group ? UnicodeString(info.name.c_str()) : styledName(info.user, info.name, FALSE), right - nameLeft);
	drawText(s_textName, title, nameLeft, blockTop, blockTop + nameHeight, right, WHITE);
	if (!info.group)
	{
		const UnicodeString tag = GenOnlineTagText(info.user);
		if (!tag.isEmpty())
		{
			drawText(s_textName, tag, nameLeft + textWidth(s_textName, title), blockTop, blockTop + nameHeight, right, muted());
		}
	}
	const Color subColor = info.dim ? GOUIColor(GOUICOLOR_ERROR, GameMakeColor(255, 94, 94, 255)) : muted();
	drawText(s_textSmall, fitted(s_textSmall, UnicodeString(info.sub.c_str()), right - nameLeft), nameLeft, blockTop + nameHeight + gap, blockTop + nameHeight + gap + subHeight, right, subColor);
	Int paneTop = headerBottom;
	if (s_card.present)
	{
		paneTop += drawInviteCard(conv, headerBottom, mouseX, mouseY);
	}
	if (paneAllowed)
	{
		GenOnlineConversationPaneShow(s_parent, s_selected, conv.left - window.left, paneTop - window.top, conv.right - conv.left, conv.bottom - paneTop);
	}
	else
	{
		GenOnlineConversationPaneHide();
	}
}

// The list on the left and the open conversation on the right. A narrow display shows one of them.
void drawMessagesTab(const Rect &window, Int top, Int bottom, Int mouseX, Int mouseY, Bool paneAllowed)
{
	const Int inset = frameInset();
	const Int pad = scaleX(PAD);
	const Rect body = { window.left + inset, top, window.right - inset, bottom };
	const ConversationInfo info = conversationInfo(s_selected);
	const Bool narrow = narrowLayout();
	const Bool showConversation = info.valid && (!narrow || s_showConversation);
	const Bool showList = !narrow || !showConversation;
	Rect list = body;
	Rect conv = body;
	if (!narrow)
	{
		list.right = body.left + scaleX(LIST_WIDTH);
		conv.left = list.right + frameInset();
		TheWindowManager->winFillRect(lineColor(), 1.0f, list.right, body.top, conv.left, body.bottom);
	}
	if (showList)
	{
		const Int newChatHeight = scaleY(NEW_CHAT_ROW);
		const UnicodeString sortLabel = buttonLabel(BUTTON_SORT, 0);
		const Rect sort = { list.right - pad - buttonWidth(sortLabel), list.top + scaleY(4), list.right - pad, list.top + newChatHeight - scaleY(4) };
		const Rect button = { list.left + pad, sort.top, sort.left - scaleX(BUTTON_GAP), sort.bottom };
		s_hits.push_back({ button, HIT_ACTION, 0, BUTTON_NEW_GROUP });
		drawButton(button, buttonLabel(BUTTON_NEW_GROUP, 0), STYLE_PLAIN, button.contains(mouseX, mouseY));
		s_hits.push_back({ sort, HIT_ACTION, 0, BUTTON_SORT });
		drawButton(sort, sortLabel, STYLE_PLAIN, sort.contains(mouseX, mouseY));
		Int listTop = list.top + newChatHeight;
		if (s_filter != nullptr)
		{
			s_filterShown = TRUE;
			s_filter->winSetPosition(list.left + pad - window.left, listTop - window.top);
			s_filter->winSetSize(list.right - list.left - 2 * pad, scaleY(SEARCH));
			listTop += scaleY(SEARCH) + scaleY(4);
		}
		drawList({ list.left, listTop, list.right, list.bottom }, VIEW_MESSAGES, mouseX, mouseY);
	}
	if (showConversation)
	{
		drawConversation(window, conv, info, mouseX, mouseY, paneAllowed);
		return;
	}
	GenOnlineConversationPaneHide();
	if (!narrow)
	{
		const UnicodeString hint = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChatSelectHint", L"Select a conversation or start a new chat.");
		drawText(s_textSmall, hint, conv.left + pad, conv.top + scaleY(4), conv.top + scaleY(4 + ROW), conv.right - pad, muted());
	}
}

struct PopupItem
{
	Int value;
	std::wstring text;
	Bool red;
};

// A small menu that hangs from the button of an action, right aligned to it.
void drawPopupMenu(ButtonAction anchorAction, const std::vector<PopupItem> &entries, HitKind kind, int64_t group, Int mouseX, Int mouseY)
{
	Rect anchor;
	for (const Hit &hit : s_hits)
	{
		if (hit.kind == HIT_ACTION && hit.value == anchorAction)
		{
			anchor = hit.rect;
		}
	}
	const Int row = scaleY(MENU_ROW);
	const Int pad = scaleX(PAD);
	Int width = 0;
	for (const PopupItem &entry : entries)
	{
		width = (std::max)(width, textWidth(s_textName, UnicodeString(entry.text.c_str())));
	}
	width += 2 * pad;
	const Int height = (Int)entries.size() * row + 2 * frameInset();
	const Int left = (std::max)(0, anchor.right - width);
	const Int top = anchor.bottom + scaleY(2);
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(lineColor(), left, top, width, height);
	for (Int i = 0; i < (Int)entries.size(); ++i)
	{
		Hit hit = { { left + frameInset(), top + frameInset() + i * row, left + width - frameInset(), top + frameInset() + (i + 1) * row }, kind, -1, entries[i].value, group };
		s_hits.insert(s_hits.begin(), hit);
		const Bool hot = hit.rect.contains(mouseX, mouseY);
		if (hot)
		{
			GenOnlineDrawKitRow(hit.rect.left, hit.rect.top, hit.rect.right, hit.rect.bottom, TRUE);
		}
		drawText(s_textName, UnicodeString(entries[i].text.c_str()), hit.rect.left + pad - frameInset(), hit.rect.top, hit.rect.bottom, hit.rect.right, GenOnlineMenuTextColor(entries[i].red, hot));
	}
}

// What the rank of the local player may do to the clan as a whole.
void drawManageMenu(Int mouseX, Int mouseY)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const GenOnlineRealtime::Group *clan = social != nullptr ? social->GetClan() : nullptr;
	if (clan == nullptr || auth == nullptr)
	{
		return;
	}
	const GenOnlineRealtime::ClanActions actions = GenOnlineRealtime::ClanActionsFor(GenOnlineRealtime::RankOf(*clan, auth->GetUserID()));
	std::vector<PopupItem> entries;
	if (actions.leave)
	{
		entries.push_back({ BUTTON_LEAVE, buttonLabel(BUTTON_LEAVE, 0).str(), FALSE });
	}
	if (actions.disband)
	{
		entries.push_back({ BUTTON_DISBAND, buttonLabel(BUTTON_DISBAND, 0).str(), TRUE });
	}
	drawPopupMenu(BUTTON_MANAGE, entries, HIT_MANAGE_ITEM, clan->id, mouseX, mouseY);
}

// The tag, the name and the size of the clan above its roster, with the chat and the management menu.
Int drawClanHeader(const Rect &window, Int top, Int mouseX, Int mouseY)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const GenOnlineRealtime::Group *clan = social != nullptr ? social->GetClan() : nullptr;
	const Int height = scaleY(CLAN_HEADER);
	if (clan == nullptr || auth == nullptr)
	{
		return 0;
	}
	const Int pad = scaleX(PAD);
	const Int inset = frameInset();
	TheWindowManager->winFillRect(stripFill(), 1.0f, window.left + inset, top, window.right - inset, top + height);
	TheWindowManager->winFillRect(lineColor(), 1.0f, window.left + inset, top + height - inset, window.right - inset, top + height);
	Item icon;
	icon.kind = static_cast<Int>(GenOnlineRealtime::ConversationKind::Clan);
	icon.label = from_utf8(clan->tag.value_or(std::string()));
	const Int size = scaleY(EMBLEM + 6);
	drawKindIcon(icon, window.left + pad, top + (height - size) / 2, size);

	Int right = window.right - pad;
	const Int buttonTop = top + (height - scaleY(BUTTON_HEIGHT)) / 2;
	struct Entry
	{
		ButtonAction action;
		HitKind kind;
	};
	for (const Entry &entry : { Entry{ BUTTON_MANAGE, HIT_ACTION }, Entry{ BUTTON_OPEN_CHAT, HIT_BUTTON } })
	{
		const UnicodeString label = buttonLabel(entry.action, 0);
		Hit hit = { { right - buttonWidth(label), buttonTop, right, buttonTop + scaleY(BUTTON_HEIGHT) }, entry.kind, 0, entry.action, clan->id };
		s_hits.push_back(hit);
		drawButton(hit.rect, label, STYLE_PLAIN, hit.rect.contains(mouseX, mouseY));
		right = hit.rect.left - scaleX(4);
	}
	const Int textLeft = window.left + pad + size + scaleX(6);
	std::wstring sub = std::to_wstring(clan->members.size()) + L" of " + std::to_wstring(clan->member_limit.value_or(0)) + L" members";
	if (clan->description.has_value() && !clan->description->empty())
	{
		sub += L" \u00B7 " + from_utf8(*clan->description);
	}
	s_textName->setText(UnicodeString(L"A"));
	s_textSmall->setText(UnicodeString(L"A"));
	const Int nameHeight = textHeight(s_textName);
	const Int subHeight = textHeight(s_textSmall);
	const Int gap = scaleY(1);
	const Int blockTop = top + (height - nameHeight - gap - subHeight) / 2;
	drawText(s_textName, UnicodeString(from_utf8(GenOnlineRealtime::GroupTitle(*clan, auth->GetUserID())).c_str()), textLeft, blockTop, blockTop + nameHeight, right, WHITE);
	drawText(s_textSmall, UnicodeString(sub.c_str()), textLeft, blockTop + nameHeight + gap, blockTop + nameHeight + gap + subHeight, right, muted());
	return height;
}

void drawCommunicator(GameWindow *window, WinInstanceData *)
{
	if (s_textName == nullptr)
	{
		return;
	}
	refresh();
	// A hidden Clan tab cannot stay open, for example after the player left the clan.
	if (s_tab == GENONLINE_COMMUNICATOR_CLAN && !clanTabVisible())
	{
		s_tab = GENONLINE_COMMUNICATOR_MESSAGES;
	}
	const Rect rect = windowRect();
	window->winSetPosition(rect.left, rect.top);
	window->winSetSize(rect.right - rect.left, rect.bottom - rect.top);
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	s_topRowShift = s_tab == GENONLINE_COMMUNICATOR_CLAN && social != nullptr && social->GetClan() != nullptr ? scaleY(CLAN_HEADER) : 0;
	layoutSearch(rect);

	const MouseIO *mouse = TheMouse->getMouseStatus();
	s_hits.clear();
	s_filterShown = FALSE;
	TheWindowManager->winFillRect(windowFill(), 1.0f, rect.left, rect.top, rect.right, rect.bottom);
	GadgetListBoxDrawKitFrame(lineColor(), rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
	// The status menu and the player menu lie over the tabs and rows, so nothing under them lights while one is open.
	const Bool menuOpen = s_menuUser > 0 || s_manageOpen;
	const Int underX = menuOpen ? -1 : mouse->pos.x;
	const Int underY = menuOpen ? -1 : mouse->pos.y;
	drawHeader(rect, mouse->pos.x, mouse->pos.y);
	drawTabs(rect, underX, underY);
	Int top = listTop(rect.top);
	const Int bottom = rect.bottom - scaleY(FOOTER);
	if (s_tab == GENONLINE_COMMUNICATOR_MESSAGES && !s_pick.active)
	{
		drawMessagesTab(rect, top, bottom, underX, underY, TRUE);
	}
	else
	{
		GenOnlineConversationPaneHide();
		if (s_tab == GENONLINE_COMMUNICATOR_CLAN)
		{
			top += drawClanHeader(rect, top, underX, underY);
		}
		if (topRow().present)
		{
			drawTopRow(rect, underX, underY);
			top += scaleY(SEARCH + 2 * PAD);
		}
		drawList({ rect.left + frameInset(), top, rect.right - frameInset(), bottom }, currentView(), underX, underY);
	}
	if (s_filter != nullptr)
	{
		s_filter->winHide(!s_filterShown);
	}
	drawFooter(rect);
}

// The actions of the row buttons come first, then the actions every player has. A row button that already adds,
// accepts or unblocks the player keeps the menu from listing the same action twice.
std::vector<ButtonAction> menuActions(int64_t user)
{
	std::vector<ButtonAction> actions;
	const Item *item = findItem(user);
	if (item != nullptr)
	{
		for (const RowButton &button : item->buttons)
		{
			if (button.action != BUTTON_NONE)
			{
				actions.push_back(button.action);
			}
		}
	}
	auto has = [&actions](ButtonAction action) { return std::find(actions.begin(), actions.end(), action) != actions.end(); };
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	const Bool blocked = social != nullptr && social->IsUserIgnored(user);
	if (!blocked && !has(BUTTON_MESSAGE))
	{
		actions.push_back(BUTTON_MESSAGE);
	}
	actions.push_back(BUTTON_PROFILE);
	if (!blocked && !has(BUTTON_ADD) && !has(BUTTON_ACCEPT) && !has(BUTTON_CANCEL))
	{
		actions.push_back(BUTTON_REMOVE);
	}
	if (!has(BUTTON_UNBLOCK))
	{
		actions.push_back(BUTTON_BLOCK);
	}
	const GenOnlineRealtime::StaffMenu staff = GenOnlineStaffMenuFor(user);
	if (staff.kick)
	{
		actions.push_back(BUTTON_KICK);
	}
	if (staff.mute)
	{
		actions.push_back(BUTTON_MUTE);
	}
	if (staff.ban)
	{
		actions.push_back(BUTTON_BAN);
	}
	// The clan actions the service allows the local rank to do to this member.
	const GenOnlineRealtime::Group *clan = social != nullptr && s_menuGroup > 0 ? social->FindGroup(s_menuGroup) : nullptr;
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (clan != nullptr && auth != nullptr && GenOnlineRealtime::IsMemberOf(*clan, user))
	{
		const GenOnlineRealtime::ClanMemberActions clanActions = GenOnlineRealtime::ClanMemberActionsFor(GenOnlineRealtime::RankOf(*clan, auth->GetUserID()), GenOnlineRealtime::RankOf(*clan, user), user == auth->GetUserID());
		if (clanActions.promote && !has(BUTTON_PROMOTE))
		{
			actions.push_back(BUTTON_PROMOTE);
		}
		if (clanActions.demote && !has(BUTTON_DEMOTE))
		{
			actions.push_back(BUTTON_DEMOTE);
		}
		if (clanActions.transfer)
		{
			actions.push_back(BUTTON_TRANSFER);
		}
		if (clanActions.kick && !has(BUTTON_CLAN_KICK))
		{
			actions.push_back(BUTTON_CLAN_KICK);
		}
	}
	return actions;
}

void drawPlayerMenu(Int mouseX, Int mouseY)
{
	const std::vector<ButtonAction> actions = menuActions(s_menuUser);
	const Int row = scaleY(MENU_ROW);
	const Int pad = scaleX(PAD);
	Int width = 0;
	for (ButtonAction action : actions)
	{
		width = (std::max)(width, textWidth(s_textName, buttonLabel(action, s_menuUser)));
	}
	width += 2 * pad;
	// The card of the player sits above the entries, the same card the other player menus show.
	GenOnlinePlayerCardInfo card;
	card.user = s_menuUser;
	card.name = UnicodeString(playerName(s_menuUser).c_str());
	const Item *cardItem = findItem(s_menuUser);
	if (cardItem != nullptr)
	{
		card.presence = cardItem->dot;
		card.activity = UnicodeString(cardItem->activity.c_str());
	}
	width = (std::max)(width, GenOnlinePlayerCardHeaderWidth() + 2 * frameInset());
	const Int cardHeight = GenOnlineDrawPlayerCardHeader(card, 0, 0, width - 2 * frameInset(), FALSE) + frameInset();
	const Int height = cardHeight + (Int)actions.size() * row + 2 * frameInset();
	// The menu opens at the click and stays on screen.
	const Int left = std::clamp<Int>(s_menuX, 0, (std::max)(0, (Int)TheDisplay->getWidth() - width));
	const Int top = std::clamp<Int>(s_menuY, 0, (std::max)(0, (Int)TheDisplay->getHeight() - height));
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(lineColor(), left, top, width, height);
	GenOnlineDrawPlayerCardHeader(card, left + frameInset(), top + frameInset(), width - 2 * frameInset(), TRUE);
	TheWindowManager->winFillRect(lineColor(), 1.0f, left + frameInset(), top + cardHeight, left + width - frameInset(), top + cardHeight + frameInset());
	const Int entriesTop = top + cardHeight;
	for (Int i = 0; i < (Int)actions.size(); ++i)
	{
		Hit hit = { { left + frameInset(), entriesTop + frameInset() + i * row, left + width - frameInset(), entriesTop + frameInset() + (i + 1) * row }, HIT_MENU_ITEM, s_menuUser, actions[i] };
		// The menu lies over the list, so its entries are hit tested first.
		s_hits.insert(s_hits.begin(), hit);
		const Bool hot = hit.rect.contains(mouseX, mouseY);
		if (hot)
		{
			GenOnlineDrawKitRow(hit.rect.left, hit.rect.top, hit.rect.right, hit.rect.bottom, TRUE);
		}
		// A line sets the staff actions apart from the actions every player has.
		if (i > 0 && (isStaffAction(actions[i]) || isClanAction(actions[i])) && !(isStaffAction(actions[i - 1]) || isClanAction(actions[i - 1])))
		{
			TheWindowManager->winFillRect(lineColor(), 1.0f, hit.rect.left, hit.rect.top, hit.rect.right, hit.rect.top + frameInset());
		}
		const Color color = GenOnlineMenuTextColor(isDestructive(actions[i], s_menuUser), hot);
		drawText(s_textName, buttonLabel(actions[i], s_menuUser), hit.rect.left + pad - frameInset(), hit.rect.top, hit.rect.bottom, hit.rect.right, color);
	}
}

void openMenu(int64_t user, Int x, Int y, int64_t group = 0)
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	// The local player has no actions on their own row.
	if (user <= 0 || (auth != nullptr && auth->GetUserID() == user))
	{
		return;
	}
	GenOnlineHidePlayerCard();
	s_menuUser = user;
	s_menuGroup = group;
	s_menuX = x;
	s_menuY = y;
}

// The window draws after the communicator, so the entries of the menu go in front of the hits the communicator collected in the same frame.
void drawMenuWindow(GameWindow *, WinInstanceData *)
{
	const MouseIO *mouse = TheMouse->getMouseStatus();
	if (s_manageOpen)
	{
		drawManageMenu(mouse->pos.x, mouse->pos.y);
	}
	if (s_menuUser > 0)
	{
		drawPlayerMenu(mouse->pos.x, mouse->pos.y);
	}
}

WindowMsgHandledType menuWindowInput(GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	return s_parent != nullptr ? GenOnlineBuddyOverlayInput(s_parent, msg, mData1, mData2) : MSG_IGNORED;
}

void destroyMenuWindow()
{
	if (s_menuWindow != nullptr)
	{
		TheWindowManager->winDestroy(s_menuWindow);
		s_menuWindow = nullptr;
	}
}

// Runs from the layout update, since the window list must not change while it is drawn or while a click walks it.
void updateMenuWindow()
{
	const Bool wanted = s_parent != nullptr && (s_menuUser > 0 || s_manageOpen);
	if (!wanted)
	{
		destroyMenuWindow();
		return;
	}
	if (s_menuWindow != nullptr)
	{
		return;
	}
	s_menuWindow = TheWindowManager->winCreate(nullptr, WIN_STATUS_ENABLED | WIN_STATUS_ABOVE | WIN_STATUS_NO_FOCUS, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(), nullptr, nullptr);
	if (s_menuWindow != nullptr)
	{
		s_menuWindow->winSetDrawFunc(drawMenuWindow);
		s_menuWindow->winSetInputFunc(menuWindowInput);
		s_menuWindow->winBringToTop();
	}
}

const Hit *hitAt(Int x, Int y)
{
	for (const Hit &hit : s_hits)
	{
		if (hit.rect.contains(x, y))
		{
			// A row lies under its buttons, which come later in the list, so a button wins over its row.
			if (hit.kind == HIT_ROW || hit.kind == HIT_CONVERSATION)
			{
				for (const Hit &button : s_hits)
				{
					if (button.kind == HIT_BUTTON && button.user == hit.user && button.rect.contains(x, y))
					{
						return &button;
					}
				}
			}
			return &hit;
		}
	}
	return nullptr;
}

// The games of this session the local player shared with the player, for the hover card.
void addRecentMatches(int64_t user, std::vector<GenOnlineProfileLine> &lines)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr)
	{
		return;
	}
	Int shown = 0;
	for (const RecentMatch &match : social->GetRecentMatches())
	{
		Bool together = FALSE;
		for (const RecentMatchPlayer &player : match.players)
		{
			together = together || player.user_id == user;
		}
		if (!together)
		{
			continue;
		}
		const std::wstring label = resultText(match.result) + L" \u00B7 " + from_utf8(match.map_name);
		lines.push_back({ UnicodeString(label.c_str()), UnicodeString(dayText(match.ended_at, FALSE).c_str()) });
		if (++shown >= CARD_MATCHES)
		{
			return;
		}
	}
}

// A player row under the mouse shows the hover card, unless a menu lies over the rows.
void rowTooltip(GameWindow *window, WinInstanceData *, UnsignedInt mouse)
{
	const Int x = LOLONGTOSHORT(mouse);
	const Int y = HILONGTOSHORT(mouse);
	const Hit *hit = s_menuUser > 0 ? nullptr : hitAt(x, y);
	if (hit == nullptr || (hit->kind != HIT_ROW && hit->kind != HIT_BUTTON) || hit->user <= 0)
	{
		GenOnlineHidePlayerCard();
		return;
	}
	const int64_t user = hit->user;
	Rect row = hit->rect;
	for (const Hit &candidate : s_hits)
	{
		if (candidate.kind == HIT_ROW && candidate.user == user && candidate.rect.contains(x, y))
		{
			row = candidate.rect;
		}
	}
	GenOnlinePlayerCardInfo info;
	info.user = user;
	info.name = UnicodeString(playerName(user).c_str());
	const Item *item = findItem(user);
	if (item != nullptr)
	{
		info.presence = item->dot;
		info.activity = UnicodeString(item->activity.c_str());
	}
	addRecentMatches(user, info.lines);
	GenOnlineShowPlayerCard(info, row.left, row.top, row.right, row.bottom);
}

void clickAt(Int x, Int y)
{
	const Hit *found = hitAt(x, y);
	if (found == nullptr)
	{
		closeMenu();
		s_manageOpen = FALSE;
		return;
	}
	const Hit hit = *found;
	if (s_menuUser > 0 && hit.kind != HIT_MENU_ITEM)
	{
		closeMenu();
		return;
	}
	if (s_manageOpen && hit.kind != HIT_MANAGE_ITEM)
	{
		s_manageOpen = FALSE;
		return;
	}
	switch (hit.kind)
	{
	case HIT_CLOSE:
		GameSpyCloseOverlay(GSOVERLAY_BUDDY);
		return;
	case HIT_TAB:
		if (hit.value != s_tab)
		{
			s_pick = Pick();
			s_manageOpen = FALSE;
			clearEntries();
			TheWindowManager->winSetFocus(s_parent);
		}
		s_tab = hit.value;
		s_dirty = TRUE;
		return;
	case HIT_CONVERSATION:
		selectConversation(hit.user);
		return;
	case HIT_BACK:
		s_showConversation = FALSE;
		return;
	case HIT_SCROLL_UP:
		s_first[currentView()] = (std::max)(0, s_first[currentView()] - 1);
		return;
	case HIT_SCROLL_DOWN:
		// drawList clamps the first row to the end of the list.
		++s_first[currentView()];
		return;
	case HIT_MANAGE_ITEM:
		s_manageOpen = FALSE;
		runGroupAction(static_cast<ButtonAction>(hit.value), hit.group, 0);
		return;
	case HIT_ACTION:
		runTopAction(static_cast<ButtonAction>(hit.value));
		return;
	case HIT_GROUP:
		s_groupOpen[hit.value] = !s_groupOpen[hit.value];
		s_dirty = TRUE;
		return;
	case HIT_ROW:
		if (s_pick.active && hit.user > 0)
		{
			runGroupAction(BUTTON_PICK, 0, hit.user);
		}
		else if (hit.user > 0 && currentView() == VIEW_MESSAGES)
		{
			openConversation(hit.user);
		}
		else if (hit.user > 0)
		{
			openMenu(hit.user, x, y, hit.group);
		}
		else if (hit.group > 0)
		{
			openGroupChat(hit.group);
		}
		return;
	case HIT_MENU_ITEM:
	{
		const int64_t menuGroup = s_menuGroup;
		closeMenu();
		if (isGroupAction(static_cast<ButtonAction>(hit.value)))
		{
			runGroupAction(static_cast<ButtonAction>(hit.value), menuGroup, hit.user);
			return;
		}
		const Item *item = findItem(hit.user);
		runButton(static_cast<ButtonAction>(hit.value), hit.user, item != nullptr ? item->lobby : -1);
		return;
	}
	case HIT_BUTTON:
	{
		if (isGroupAction(static_cast<ButtonAction>(hit.value)))
		{
			runGroupAction(static_cast<ButtonAction>(hit.value), hit.group, hit.user);
			return;
		}
		const Item *item = findItem(hit.user);
		runButton(static_cast<ButtonAction>(hit.value), hit.user, item != nullptr ? item->lobby : -1);
		return;
	}
	default:
		return;
	}
}

} // namespace

Bool GenOnlineJoinInvitedLobby(int64_t lobbyID, UnicodeString *failure)
{
	GenOnlineLobbyInterface *pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	if (pLobby == nullptr || lobbyID <= 0)
	{
		return FALSE;
	}
	if (pLobby->IsInLobby() || (TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress()))
	{
		*failure = UnicodeString(L"Leave your current game to join this one.");
		return FALSE;
	}
	if (GenOnlineLobbyMenuIsActive() || GenOnlineWelcomeMenuOpenLobby())
	{
		GenOnlineLobbyMenuJoinInvite(lobbyID);
		GameSpyCloseOverlay(GSOVERLAY_BUDDY);
		GenOnlineDockCloseWindows();
		return TRUE;
	}
	*failure = UnicodeString(L"Open the game list to join this game.");
	return FALSE;
}

Bool GenOnlineJoinInvite(int64_t peer, int64_t lobbyID, UnicodeString *failure)
{
	if (!GenOnlineJoinInvitedLobby(lobbyID, failure))
	{
		return FALSE;
	}
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social != nullptr)
	{
		social->MarkLobbyInviteActed(peer, lobbyID);
	}
	s_dirty = TRUE;
	return TRUE;
}

void GenOnlineOpenCommunicator(Int tab, int64_t conversationKey)
{
	// In a match only a conversation opens, and it opens in the in-game panel.
	if (GenOnlineInGamePanelIsAvailable())
	{
		if (conversationKey >= 0)
		{
			GenOnlineInGamePanelOpenConversation(conversationKey);
		}
		return;
	}
	if (s_active)
	{
		if (conversationKey >= 0)
		{
			selectConversation(conversationKey);
		}
		else
		{
			s_tab = tab;
			s_dirty = TRUE;
		}
		return;
	}
	s_openTab = tab;
	s_openKey = conversationKey;
	GameSpyOpenOverlay(GSOVERLAY_BUDDY);
}

void GenOnlineUpdateBuddyInfo(bool bIsAutoRefresh, bool bUseCache)
{
	s_dirty = TRUE;
}

void GenOnlineRefreshIgnoreList()
{
	s_dirty = TRUE;
}

void GenOnlineBuddyOverlayInit(WindowLayout *layout, void *userData)
{
	GenOnlineDockCloseWindows();
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social != nullptr)
	{
		social->RegisterForRealtimeServiceUpdates();
		social->ClearGlobalNotificatations();
		// The callbacks only mark the lists for a rebuild, so they stay safe after the window went.
		social->RegisterForCallback_NewFriendRequest([](std::string) { s_dirty = TRUE; });
		social->RegisterForCallback_OnChatMessage([](int64_t, uint32_t, UnicodeString) { s_dirty = TRUE; });
		social->RegisterForCallback_OnConversationReloaded([](int64_t) { s_dirty = TRUE; });
		social->RegisterForCallback_OnChatLineReplaced([](int64_t, uint32_t, UnicodeString) {});
	}

	s_parent = layout->getFirstWindow();
	s_textName = newString("GOLabelRegular");
	s_textSmall = newString("GOLabelSmall");
	s_textTiny = newString("GOLabelSmall");
	s_moved = FALSE;
	s_dragging = FALSE;
	const Int savedX = GenOnlineServicesManager::Settings.Social_CommunicatorX();
	const Int savedY = GenOnlineServicesManager::Settings.Social_CommunicatorY();
	if (savedX >= 0 && savedY >= 0)
	{
		const Rect fresh = windowRect();
		if (GenOnlineRealtime::SavedWindowPositionUsable(savedX, savedY, fresh.right - fresh.left, fresh.bottom - fresh.top, static_cast<Int>(TheDisplay->getWidth()), static_cast<Int>(TheDisplay->getHeight()), fresh.top))
		{
			s_moved = TRUE;
			s_posX = savedX;
			s_posY = savedY;
		}
	}
	s_tab = s_openTab;
	s_openTab = GENONLINE_COMMUNICATOR_MESSAGES;
	s_manageOpen = FALSE;
	s_selected = -1;
	s_selectedSeen = FALSE;
	s_showConversation = FALSE;
	s_menuUser = -1;
	s_menuGroup = 0;
	s_menuWindow = nullptr;
	s_pick = Pick();
	s_dirty = TRUE;
	s_scrollDragView = -1;
	for (Int &first : s_first)
	{
		first = 0;
	}

	if (s_parent != nullptr)
	{
		s_parent->winSetDrawFunc(drawCommunicator);
		s_parent->winSetTooltipFunc(rowTooltip);
		GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOTextEntry");
		WinInstanceData instance;
		instance.init();
		instance.m_style = GWS_ENTRY_FIELD;
		EntryData entryData;
		memset(&entryData, 0, sizeof(entryData));
		entryData.maxTextLen = 32;
		s_search = TheWindowManager->gogoGadgetTextEntry(s_parent, WIN_STATUS_ENABLED | WIN_STATUS_IMAGE, 0, 0, scaleX(100), scaleY(SEARCH), &instance, &entryData, font, FALSE);
		if (s_search != nullptr)
		{
			if (font != nullptr)
			{
				GadgetTextEntrySetFont(s_search, font);
			}
			GenOnlineSetKitTextEntryArt(s_search);
			s_search->winSetEnabledTextColors(WHITE, BLACK);
			s_search->winSetHiliteTextColors(WHITE, BLACK);
			s_search->winSetDisabledTextColors(WHITE, BLACK);
			GenOnlineMakeKitSearchField(s_search, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFindOrAddPlayer", L"Find or add a player"));
			s_hintKey = "GUI:GOFindOrAddPlayer";
		}
		// The second entry holds the tag of a new clan and stays hidden on every other tab.
		entryData.maxTextLen = 5;
		s_tag = TheWindowManager->gogoGadgetTextEntry(s_parent, WIN_STATUS_ENABLED | WIN_STATUS_IMAGE, 0, 0, scaleX(TAG_WIDTH), scaleY(SEARCH), &instance, &entryData, font, FALSE);
		if (s_tag != nullptr)
		{
			if (font != nullptr)
			{
				GadgetTextEntrySetFont(s_tag, font);
			}
			GenOnlineSetKitTextEntryArt(s_tag);
			s_tag->winSetEnabledTextColors(WHITE, BLACK);
			s_tag->winSetHiliteTextColors(WHITE, BLACK);
			s_tag->winSetDisabledTextColors(WHITE, BLACK);
			GenOnlineSetKitFieldHint(s_tag, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOClanTagHint", L"Tag"));
			s_tag->winHide(TRUE);
		}
		entryData.maxTextLen = 32;
		s_filter = TheWindowManager->gogoGadgetTextEntry(s_parent, WIN_STATUS_ENABLED | WIN_STATUS_IMAGE, 0, 0, scaleX(100), scaleY(SEARCH), &instance, &entryData, font, FALSE);
		if (s_filter != nullptr)
		{
			if (font != nullptr)
			{
				GadgetTextEntrySetFont(s_filter, font);
			}
			GenOnlineSetKitTextEntryArt(s_filter);
			s_filter->winSetEnabledTextColors(WHITE, BLACK);
			s_filter->winSetHiliteTextColors(WHITE, BLACK);
			s_filter->winSetDisabledTextColors(WHITE, BLACK);
			GenOnlineMakeKitSearchField(s_filter, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChatSearchHint", L"Search conversations"));
			s_filter->winHide(TRUE);
		}
		const Rect rect = windowRect();
		s_parent->winSetPosition(rect.left, rect.top);
		s_parent->winSetSize(rect.right - rect.left, rect.bottom - rect.top);
		layoutSearch(rect);
	}

	layout->hide(FALSE);
	layout->bringForward();
	TheWindowManager->winSetFocus(s_parent);
	s_active = TRUE;
	if (s_openKey >= 0)
	{
		selectConversation(s_openKey);
		s_openKey = -1;
	}
}

void GenOnlineBuddyOverlayShutdown(WindowLayout *layout, void *userData)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social != nullptr)
	{
		social->DeregisterForRealtimeServiceUpdates();
	}
	closeMenu();
	destroyMenuWindow();
	GenOnlineConversationPaneHide();
	GenOnlineHidePlayerCard();
	GenOnlineCloseRightClickMenus();
	freeString(s_textName);
	freeString(s_textSmall);
	freeString(s_textTiny);
	s_search = nullptr;
	s_tag = nullptr;
	s_filter = nullptr;
	s_hintKey = nullptr;
	s_pick = Pick();
	s_parent = nullptr;
	s_hits.clear();
	s_dragging = FALSE;
	s_active = FALSE;
	layout->hide(TRUE);
}

void GenOnlineBuddyOverlayUpdate(WindowLayout *layout, void *userData)
{
	GenOnlineServicesManager *pOnlineServicesManager = GenOnlineServicesManager::GetInstance();
	if (pOnlineServicesManager == nullptr || pOnlineServicesManager->IsPendingFullTeardown())
	{
		GameSpyCloseOverlay(GSOVERLAY_BUDDY);
		return;
	}
	updateMenuWindow();
}

WindowMsgHandledType GenOnlineBuddyOverlayInput(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	const MouseIO *mouse = TheMouse->getMouseStatus();
	switch (msg)
	{
	case GWM_CHAR:
		if (mData1 == KEY_ESC)
		{
			if (BitIsSet(mData2, KEY_STATE_UP))
			{
				GameSpyCloseOverlay(GSOVERLAY_BUDDY);
			}
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
	{
		const Rect rect = windowRect();
		const Hit *pressed = hitAt(mouse->pos.x, mouse->pos.y);
		if (msg == GWM_LEFT_DOWN && s_menuUser <= 0 && !s_manageOpen && pressed != nullptr && pressed->kind == HIT_SCROLL_TRACK)
		{
			// A press on the thumb keeps its grab point, a press beside it centres the thumb on the mouse.
			const ScrollTrack &track = s_scrollTrack[pressed->value];
			const Bool onThumb = mouse->pos.y >= track.thumbTop && mouse->pos.y < track.thumbTop + track.thumbHeight;
			s_scrollDragView = pressed->value;
			s_scrollDragOffset = onThumb ? mouse->pos.y - track.thumbTop : track.thumbHeight / 2;
			scrollDragTo(mouse->pos.y);
			TheWindowManager->winCapture(window);
			GenOnlinePlayKitClick();
			return MSG_HANDLED;
		}
		if (msg == GWM_LEFT_DOWN && s_menuUser <= 0 && pressed == nullptr
			&& mouse->pos.x >= rect.left && mouse->pos.x < rect.right && mouse->pos.y >= rect.top && mouse->pos.y < rect.top + scaleY(HEADER))
		{
			// The title bar is the handle, the close button and the status pill keep their clicks.
			s_dragging = TRUE;
			s_dragOffsetX = mouse->pos.x - rect.left;
			s_dragOffsetY = mouse->pos.y - rect.top;
			TheWindowManager->winCapture(window);
			return MSG_HANDLED;
		}
		if (pressed != nullptr)
		{
			GenOnlinePlayKitClick();
		}
		return MSG_HANDLED;
	}
	case GWM_LEFT_DRAG:
		if (s_scrollDragView >= 0)
		{
			scrollDragTo(mouse->pos.y);
			return MSG_HANDLED;
		}
		if (s_dragging)
		{
			s_moved = TRUE;
			s_posX = mouse->pos.x - s_dragOffsetX;
			s_posY = mouse->pos.y - s_dragOffsetY;
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	case GWM_LEFT_UP:
		if (s_scrollDragView >= 0)
		{
			s_scrollDragView = -1;
			TheWindowManager->winRelease(window);
			return MSG_HANDLED;
		}
		if (s_dragging)
		{
			s_dragging = FALSE;
			TheWindowManager->winRelease(window);
			if (s_moved)
			{
				const Rect rect = windowRect();
				GenOnlineServicesManager::Settings.Social_SetCommunicatorPosition(rect.left, rect.top);
			}
			return MSG_HANDLED;
		}
		clickAt(mouse->pos.x, mouse->pos.y);
		return MSG_HANDLED;
	case GWM_RIGHT_UP:
	{
		// A friend without a row button, such as an offline friend, is only a direct conversation row keyed by the user id of the friend.
		closeMenu();
		s_manageOpen = FALSE;
		const Hit *hit = hitAt(mouse->pos.x, mouse->pos.y);
		const Bool playerHit = hit != nullptr && (hit->kind == HIT_ROW || hit->kind == HIT_BUTTON
			|| (hit->kind == HIT_CONVERSATION && !GenOnlineRealtime::IsGroupConversationKey(hit->user)));
		if (playerHit && hit->user > 0)
		{
			openMenu(hit->user, mouse->pos.x, mouse->pos.y, hit->group);
		}
		return MSG_HANDLED;
	}
	case GWM_WHEEL_UP:
		s_first[currentView()] = (std::max)(0, s_first[currentView()] - 1);
		return MSG_HANDLED;
	case GWM_WHEEL_DOWN:
		// drawList clamps the first row to the end of the list.
		++s_first[currentView()];
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

WindowMsgHandledType GenOnlineBuddyOverlaySystem(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_INPUT_FOCUS:
		// The window takes the keyboard so Escape reaches it.
		if (mData1 == TRUE)
		{
			*(Bool *)mData2 = TRUE;
		}
		return MSG_HANDLED;
	case GEM_UPDATE_TEXT:
		if (reinterpret_cast<GameWindow *>(mData1) == s_search && s_search != nullptr)
		{
			s_first[currentView()] = 0;
			s_dirty = TRUE;
			return MSG_HANDLED;
		}
		if (reinterpret_cast<GameWindow *>(mData1) == s_filter && s_filter != nullptr)
		{
			s_first[VIEW_MESSAGES] = 0;
			s_dirty = TRUE;
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	case GEM_EDIT_DONE:
		if (reinterpret_cast<GameWindow *>(mData1) == s_search && s_search != nullptr)
		{
			submitEntry();
			return MSG_HANDLED;
		}
		if (reinterpret_cast<GameWindow *>(mData1) == s_tag && s_tag != nullptr)
		{
			createTypedClan();
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	}
	return MSG_IGNORED;
}

Bool GenOnlineCommunicatorMenuOpen()
{
	return s_menuUser > 0 || s_manageOpen;
}

Bool GenOnlineCommunicatorOwnsWindow(GameWindow *window)
{
	if (GenOnlineDockIsCommunicatorButton(window) || (window != nullptr && window == s_menuWindow))
	{
		return TRUE;
	}
	for (; window != nullptr && s_parent != nullptr; window = window->winGetParent())
	{
		if (window == s_parent)
		{
			return TRUE;
		}
	}
	return FALSE;
}

bool GenOnlineCommunicatorCardOpen()
{
	return GenOnlinePlayerCardShown();
}
