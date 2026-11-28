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

// The communicator: a window that rises from the communicator button of the dock with the local player, the Friends,
// Requests, Recent and Blocked tabs and a profile card beside it for the selected player. It is the buddy overlay
// layout, whose one window this file draws and drives.

#include "PreRTS.h"

#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/GenOnlineDockChat.h"
#include "GameClient/GenOnlineMenus.h"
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
#include "GameClient/Mouse.h"
#include "GameClient/WindowLayout.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineSocialInterface.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <unordered_set>
#include <vector>

namespace
{

// 800x600 layout units. The window keeps its right edge on the communicator button and its bottom on the dock.
constexpr Int WINDOW_WIDTH = 268;
constexpr Int WINDOW_HEIGHT = 430;
constexpr Int WINDOW_MIN_TOP = 44;
constexpr Int CARD_WIDTH = 140;
constexpr Int CARD_HEIGHT = 300;
constexpr Int CARD_GAP = 4;
// The gap clears the unread badge that sticks out above the dock chat button.
constexpr Int DOCK_GAP = 6;
constexpr Int PAD = 8;
constexpr Int HEADER = 34;
constexpr Int TABS = 22;
constexpr Int SEARCH = 20;
constexpr Int ADD_WIDTH = 52;
constexpr Int GROUP = 18;
constexpr Int ROW = 32;
constexpr Int FOOTER = 16;
constexpr Int BUTTON_HEIGHT = 16;
constexpr Int EMBLEM = 22;
constexpr Int HEADER_EMBLEM = 22;
constexpr Int STATUS_ROW = 14;
constexpr Int REFRESH_MS = 500;
constexpr Int CARD_MATCHES = 4;

enum HitKind
{
	HIT_CLOSE,
	HIT_PRESENCE,
	HIT_PRESENCE_ITEM,
	HIT_TAB,
	HIT_ADD,
	HIT_GROUP,
	HIT_ROW,
	HIT_BUTTON,
	HIT_CARD_BUTTON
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
	BUTTON_BLOCK
};

enum ButtonStyle
{
	STYLE_PLAIN,
	STYLE_RED
};

enum GroupID
{
	GROUP_NONE,
	GROUP_OFFLINE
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
	RowButton buttons[2];
};

struct StatusSpec
{
	const char *value;
	const char *key;
	const WideChar *text;
};

const StatusSpec STATUSES[] = {
	{ "online", "GUI:GOPresenceOnline", L"Online" },
	{ "idle", "GUI:GOPresenceAway", L"Away" },
	{ "do_not_disturb", "GUI:GOPresenceDoNotDisturb", L"Do not disturb" },
	{ "invisible", "GUI:GOPresenceAppearOffline", L"Appear offline" },
};
constexpr Int STATUS_COUNT = 4;

GameWindow *s_parent = nullptr;
GameWindow *s_search = nullptr;
GameWindow *s_card = nullptr;
DisplayString *s_textName = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;
Bool s_active = FALSE;
Bool s_dirty = TRUE;
Bool s_presenceOpen = FALSE;
Bool s_offlineCollapsed = TRUE;
Int s_tab = GENONLINE_COMMUNICATOR_FRIENDS;
Int s_openTab = GENONLINE_COMMUNICATOR_FRIENDS;
Int s_first[GENONLINE_COMMUNICATOR_TABS] = {};
int64_t s_selected = -1;
std::vector<Item> s_items[GENONLINE_COMMUNICATOR_TABS];
std::vector<Hit> s_hits;
std::vector<Hit> s_cardHits;
std::unordered_set<int64_t> s_statsRequested;
Int s_friendsTotal = 0;
Int s_friendsOnline = 0;
Int s_requestsReceived = 0;
std::chrono::steady_clock::time_point s_lastRefresh;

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

const PlayerTemplate *favouriteTemplate(const PSPlayerStats &stats)
{
	const Int favourite = GenOnlineGetFavoriteSide(stats);
	return favourite > 0 && ThePlayerTemplateStore != nullptr ? ThePlayerTemplateStore->getNthPlayerTemplate(favourite) : nullptr;
}

// The stats of a player from the cache. A player without cached stats is asked for once in the next batch.
Bool cachedStats(int64_t user, PSPlayerStats &stats)
{
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	return pStats != nullptr && user > 0 && pStats->getPlayerStatsFromCache(user, &stats);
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

Int sumOf(const PerGeneralMap &map)
{
	Int total = 0;
	for (const auto &entry : map)
	{
		total += entry.second;
	}
	return total;
}

// The emblem of a faction is a framed box with its short name, a player without a favourite army shows the first letter of the name.
void drawEmblem(int64_t user, const std::wstring &name, Int x, Int y, Int size)
{
	PSPlayerStats stats;
	const PlayerTemplate *side = cachedStats(user, stats) ? favouriteTemplate(stats) : nullptr;
	const AsciiString baseSide = side != nullptr ? side->getBaseSide() : AsciiString::TheEmptyString;
	Color fill = GameMakeColor(20, 24, 48, 255);
	Color frame = lineColor();
	Color text = muted();
	UnicodeString label(name.empty() ? L"?" : name.substr(0, 1).c_str());
	if (baseSide.compareNoCase("America") == 0)
	{
		fill = GameMakeColor(24, 44, 120, 255);
		frame = GameMakeColor(98, 109, 250, 255);
		text = WHITE;
		label = UnicodeString(L"USA");
	}
	else if (baseSide.compareNoCase("China") == 0)
	{
		fill = GameMakeColor(110, 20, 20, 255);
		frame = GameMakeColor(220, 60, 60, 255);
		text = GameMakeColor(255, 120, 120, 255);
		label = UnicodeString(L"CHN");
	}
	else if (baseSide.compareNoCase("GLA") == 0)
	{
		fill = GameMakeColor(90, 70, 10, 255);
		frame = GameMakeColor(200, 160, 40, 255);
		text = GameMakeColor(255, 194, 15, 255);
		label = UnicodeString(L"GLA");
	}
	TheWindowManager->winFillRect(fill, 1.0f, x, y, x + size, y + size);
	GadgetListBoxDrawKitFrame(frame, x, y, size, size);
	drawText(s_textTiny, label, x + (size - textWidth(s_textTiny, label)) / 2, y, y + size, x + size, text);
}

void drawEmblemWithDot(int64_t user, const std::wstring &name, const std::string &dot, Int x, Int y, Int size)
{
	drawEmblem(user, name, x, y, size);
	if (!dot.empty())
	{
		const Int dotSize = scaleY(7);
		TheWindowManager->winFillRect(BLACK, 1.0f, x + size - dotSize, y + size - dotSize, x + size + 1, y + size + 1);
		GenOnlineDrawPresenceDot(dot.c_str(), x + size - dotSize, y + size - dotSize, dotSize);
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
	case BUTTON_DENY: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODeny", L"Deny");
	case BUTTON_CANCEL: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCancelRequest", L"Cancel");
	case BUTTON_UNBLOCK: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUnblock", L"Unblock");
	case BUTTON_PROFILE: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfile", L"Profile");
	case BUTTON_REMOVE:
		return social != nullptr && social->IsUserFriend(user) ? UnicodeString(L"Remove friend") : TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOAddFriend", L"Add friend");
	case BUTTON_BLOCK:
		return UnicodeString(social != nullptr && social->IsUserIgnored(user) ? L"Unblock" : L"Block");
	default: return UnicodeString::TheEmptyString;
	}
}

// Removing a friend and blocking take something away, so their buttons read as destructive.
Bool isDestructive(ButtonAction action, int64_t user)
{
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
	const Color text = style == STYLE_RED ? GOUIColor(GOUICOLOR_ERROR, GameMakeColor(255, 94, 94, 255)) : GenOnlineKitTextColor(hot);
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
	return entry.online ? (entry.status.empty() ? std::string("online") : entry.status) : std::string("offline");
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

void buildFriends(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	std::vector<Item> &items = s_items[GENONLINE_COMMUNICATOR_FRIENDS];
	const std::wstring filter = lowered(searchText());
	auto matches = [&filter](const std::wstring &name) { return filter.empty() || lowered(name).find(filter) != std::wstring::npos; };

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

	std::vector<Item> playing, online, away, offline;
	s_friendsTotal = 0;
	s_friendsOnline = 0;
	for (const auto &pair : social->GetCachedFriendsList())
	{
		const FriendsEntry &entry = pair.second;
		++s_friendsTotal;
		s_friendsOnline += entry.online ? 1 : 0;
		const std::wstring name = from_utf8(entry.display_name);
		if (!matches(name))
		{
			continue;
		}
		users.push_back(entry.user_id);
		Item item = playerItem(entry.user_id, name, from_utf8(entry.presence), friendDot(entry));
		item.unread = social->GetNumberUnreadChatMessagesForUser(entry.user_id);
		const LobbyEntry *lobby = entry.online && entry.activity == "lobby" ? hostedLobby(entry.user_id) : nullptr;
		if (lobby != nullptr)
		{
			wchar_t count[24];
			swprintf(count, 24, L" \u00B7 %d/%d", lobby->current_players, lobby->max_players);
			item.activity = L"In lobby " + from_utf8(lobby->name) + count;
		}
		if (!entry.online)
		{
			item.activity = L"Offline";
		}
		else if (entry.status == "idle")
		{
			item.activity = item.activity.empty() ? std::wstring(L"Away") : L"Away \u00B7 " + item.activity;
		}
		else if (entry.status == "do_not_disturb")
		{
			item.activity = item.activity.empty() ? std::wstring(L"Do not disturb") : L"Do not disturb \u00B7 " + item.activity;
		}
		else if (item.activity.empty())
		{
			item.activity = L"Online";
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

		if (!entry.online)
		{
			offline.push_back(item);
		}
		else if (entry.activity == "in_game" || entry.activity == "lobby")
		{
			playing.push_back(item);
		}
		else if (entry.status == "idle")
		{
			away.push_back(item);
		}
		else
		{
			online.push_back(item);
		}
	}
	const struct
	{
		const WideChar *label;
		std::vector<Item> *rows;
		GroupID group;
	} groups[] = {
		{ L"IN A GAME", &playing, GROUP_NONE },
		{ L"ONLINE", &online, GROUP_NONE },
		{ L"AWAY", &away, GROUP_NONE },
		{ L"OFFLINE", &offline, GROUP_OFFLINE },
	};
	for (const auto &group : groups)
	{
		if (group.rows->empty())
		{
			continue;
		}
		sortByName(*group.rows);
		items.push_back(heading(group.label, (Int)group.rows->size(), group.group));
		// A search shows the offline friends it finds even while their group is collapsed.
		if (group.group == GROUP_OFFLINE && s_offlineCollapsed && filter.empty())
		{
			continue;
		}
		items.insert(items.end(), group.rows->begin(), group.rows->end());
	}
}

void buildRequests(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	std::vector<Item> &items = s_items[GENONLINE_COMMUNICATOR_REQUESTS];
	const std::unordered_map<int64_t, FriendsEntry> received = social->GetCachedRequestsList();
	const std::unordered_map<int64_t, FriendsEntry> sent = social->GetCachedSentRequestsList();
	s_requestsReceived = (Int)received.size();
	if (!received.empty())
	{
		items.push_back(heading(L"RECEIVED", (Int)received.size()));
		std::vector<Item> rows;
		for (const auto &pair : received)
		{
			Item item = playerItem(pair.first, from_utf8(pair.second.display_name), L"Wants to be your friend", friendDot(pair.second));
			const RecentMatch *match = lastMatchWith(social, pair.first);
			if (match != nullptr)
			{
				item.activity = L"Played with you in " + from_utf8(match->map_name) + L" \u00B7 " + dayText(match->ended_at, FALSE);
			}
			item.buttons[0] = { BUTTON_ACCEPT, STYLE_PLAIN };
			item.buttons[1] = { BUTTON_DENY, STYLE_PLAIN };
			users.push_back(pair.first);
			rows.push_back(item);
		}
		sortByName(rows);
		items.insert(items.end(), rows.begin(), rows.end());
	}
	if (!sent.empty())
	{
		items.push_back(heading(L"SENT", (Int)sent.size()));
		std::vector<Item> rows;
		for (const auto &pair : sent)
		{
			Item item = playerItem(pair.first, from_utf8(pair.second.display_name), L"Waiting for an answer", std::string());
			item.buttons[0] = { BUTTON_CANCEL, STYLE_PLAIN };
			users.push_back(pair.first);
			rows.push_back(item);
		}
		sortByName(rows);
		items.insert(items.end(), rows.begin(), rows.end());
	}
}

void buildRecent(GenOnlineSocialInterface *social, std::vector<int64_t> &users)
{
	std::vector<Item> &items = s_items[GENONLINE_COMMUNICATOR_RECENT];
	for (const RecentMatch &match : social->GetRecentMatches())
	{
		Item title = heading(L"", 0);
		title.label = upper(from_utf8(match.map_name.empty() ? std::string("Unknown map") : match.map_name)) + L" \u00B7 " + upper(dayText(match.ended_at, TRUE)) + L" \u00B7 " + upper(resultText(match.result));
		title.count = -1;
		items.push_back(title);
		for (const RecentMatchPlayer &player : match.players)
		{
			Item item = playerItem(player.user_id, from_utf8(player.display_name), player.ally ? L"Ally" : L"Opponent", std::string());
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
			users.push_back(player.user_id);
			items.push_back(item);
		}
	}
}

void buildBlocked(GenOnlineSocialInterface *social)
{
	std::vector<Item> &items = s_items[GENONLINE_COMMUNICATOR_BLOCKED];
	for (const auto &pair : social->GetCachedBlockedList())
	{
		Item item = playerItem(pair.first, from_utf8(pair.second.display_name), L"Blocked", std::string());
		item.buttons[0] = { BUTTON_UNBLOCK, STYLE_PLAIN };
		items.push_back(item);
	}
	sortByName(items);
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
	buildRequests(social, users);
	buildRecent(social, users);
	buildBlocked(social);
	requestStats(users);
}

void closeCard()
{
	if (s_card != nullptr)
	{
		TheWindowManager->winDestroy(s_card);
		s_card = nullptr;
	}
	s_cardHits.clear();
	s_selected = -1;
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

const Item *findItem(int64_t user)
{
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

void openConversation(int64_t user)
{
	// The conversation window is a dock window too, so the communicator sinks for it.
	GameSpyCloseOverlay(GSOVERLAY_BUDDY);
	GenOnlineDockOpenConversation(user, true);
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
	default:
		return;
	}
}

// The Add friend button adds a found player of exactly the typed name, else it searches for the name.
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
	for (const GenOnlineRealtime::Member &member : social->GetFoundPlayers())
	{
		if (lowered(from_utf8(member.name)) == lowered(text) && !social->IsUserFriend(member.id) && !social->IsUserIgnored(member.id))
		{
			GenOnlineRequestBuddyAdd((Int)member.id, AsciiString(member.name.c_str()));
			GadgetTextEntrySetText(s_search, UnicodeString::TheEmptyString);
			s_dirty = TRUE;
			return;
		}
	}
	social->FindPlayers(to_utf8(text));
}

Rect windowRect()
{
	Int right = 0;
	Int dockTop = 0;
	if (!GenOnlineDockGetCommunicatorAnchor(&right, &dockTop))
	{
		right = scaleX(759);
		dockTop = scaleY(564);
	}
	Rect rect;
	rect.right = right;
	rect.bottom = dockTop - scaleY(DOCK_GAP);
	rect.left = (std::max)(0, right - scaleX(WINDOW_WIDTH));
	rect.top = (std::max)(scaleY(WINDOW_MIN_TOP), rect.bottom - scaleY(WINDOW_HEIGHT));
	return rect;
}

Int itemHeight(const Item &item)
{
	return scaleY(item.heading ? GROUP : ROW);
}

void drawHeader(const Rect &window, Int mouseX, Int mouseY)
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const Int pad = scaleX(PAD);
	const Int top = window.top;
	const Int bottom = top + scaleY(HEADER);
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_FIELD_FILL, GameMakeColor(12, 16, 42, 255)), 1.0f, window.left + frameInset(), top + frameInset(), window.right - frameInset(), bottom);
	const Int emblem = scaleY(HEADER_EMBLEM);
	const int64_t self = auth != nullptr ? auth->GetUserID() : -1;
	const std::wstring name = auth != nullptr ? auth->GetDisplayNameW() : std::wstring();
	drawEmblem(self, name, window.left + pad, top + (bottom - top - emblem) / 2, emblem);

	const Int closeSize = scaleY(16);
	Hit close = { { window.right - pad - closeSize, top + (bottom - top - closeSize) / 2, window.right - pad, top + (bottom - top + closeSize) / 2 }, HIT_CLOSE, -1, 0 };
	s_hits.push_back(close);
	TheWindowManager->winDrawImage(TheMappedImageCollection->findImageByName(close.rect.contains(mouseX, mouseY) ? "XbuttonHilite" : "XbuttonEnabled"), close.rect.left, close.rect.top, close.rect.right, close.rect.bottom);

	const Int textLeft = window.left + pad + emblem + scaleX(6);
	const Int middle = top + (bottom - top) / 2;
	drawText(s_textName, UnicodeString(name.c_str()), textLeft, top + scaleY(2), middle, close.rect.left - pad, WHITE);

	// The presence pill opens the status menu below the header.
	const std::string &status = GenOnlineServicesManager::Settings.Social_PresenceStatus();
	UnicodeString statusLabel = TheGameText->FETCH_OR_SUBSTITUTE(STATUSES[0].key, STATUSES[0].text);
	for (const StatusSpec &spec : STATUSES)
	{
		if (status == spec.value)
		{
			statusLabel = TheGameText->FETCH_OR_SUBSTITUTE(spec.key, spec.text);
		}
	}
	const Int dot = scaleY(7);
	const Int arrowSize = scaleY(10);
	Hit pill = { { textLeft, middle, textLeft + dot + scaleX(4) + textWidth(s_textSmall, statusLabel) + scaleX(2) + arrowSize + scaleX(4), bottom - scaleY(3) }, HIT_PRESENCE, -1, 0 };
	s_hits.push_back(pill);
	const Bool pillHot = s_presenceOpen || pill.rect.contains(mouseX, mouseY);
	if (pillHot)
	{
		GenOnlineDrawKitButton(pill.rect.left, pill.rect.top, pill.rect.right - pill.rect.left, pill.rect.bottom - pill.rect.top, TRUE);
	}
	GenOnlineDrawPresenceDot(status.c_str(), pill.rect.left + scaleX(2), pill.rect.top + (pill.rect.bottom - pill.rect.top - dot) / 2, dot);
	const Int labelLeft = pill.rect.left + scaleX(2) + dot + scaleX(4);
	drawText(s_textSmall, statusLabel, labelLeft, pill.rect.top, pill.rect.bottom, pill.rect.right, pillHot ? GenOnlineKitTextColor(TRUE) : muted());
	GenOnlineDrawDockIcon("GODockChevronDown", pillHot, labelLeft + textWidth(s_textSmall, statusLabel) + scaleX(2), pill.rect.top + (pill.rect.bottom - pill.rect.top - arrowSize) / 2, arrowSize);
}

void drawTabs(const Rect &window, Int mouseX, Int mouseY)
{
	const Int top = window.top + scaleY(HEADER);
	const Int bottom = top + scaleY(TABS);
	const Int stripLeft = window.left + frameInset();
	const Int stripRight = window.right - frameInset();
	const Int width = (stripRight - stripLeft) / GENONLINE_COMMUNICATOR_TABS;
	// The strip line runs under all tabs, the open tab covers its part with the accent line.
	TheWindowManager->winFillRect(lineColor(), 1.0f, stripLeft, bottom - frameInset(), stripRight, bottom);
	struct TabSpec
	{
		const char *key;
		const WideChar *text;
	};
	const TabSpec specs[GENONLINE_COMMUNICATOR_TABS] = {
		{ "GUI:GOFriendsTab", L"Friends" },
		{ "GUI:GORequestsTab", L"Requests" },
		{ "GUI:GORecentTab", L"Recent" },
		{ "GUI:GOBlockedTab", L"Blocked" },
	};
	for (Int tab = 0; tab < GENONLINE_COMMUNICATOR_TABS; ++tab)
	{
		const Int tabLeft = stripLeft + tab * width;
		Hit hit = { { tabLeft, top, tab == GENONLINE_COMMUNICATOR_TABS - 1 ? stripRight : tabLeft + width, bottom }, HIT_TAB, -1, tab };
		s_hits.push_back(hit);
		const Bool open = tab == s_tab;
		const UnicodeString label = TheGameText->FETCH_OR_SUBSTITUTE(specs[tab].key, specs[tab].text);
		const Int badge = tab == GENONLINE_COMMUNICATOR_REQUESTS && s_requestsReceived > 0 ? badgeWidth(s_requestsReceived) + scaleX(3) : 0;
		const Int labelWidth = textWidth(s_textSmall, label);
		const Int left = hit.rect.left + (hit.rect.right - hit.rect.left - labelWidth - badge) / 2;
		const Bool lit = !open && hit.rect.contains(mouseX, mouseY);
		GenOnlineDrawKitTab(hit.rect.left, top, hit.rect.right - hit.rect.left, bottom - top, open, lit);
		drawText(s_textSmall, label, left, top, bottom, hit.rect.right, GenOnlineKitTextColor(lit));
		if (badge > 0)
		{
			drawBadge(left + labelWidth + badge, top, bottom, s_requestsReceived);
		}
	}
}

void drawRow(const Item &item, const Rect &row, Int mouseX, Int mouseY)
{
	const Int pad = scaleX(PAD);
	const Bool selected = item.user == s_selected;
	const Bool hot = row.contains(mouseX, mouseY);
	if (selected || hot)
	{
		GenOnlineDrawKitRow(row.left, row.top, row.right, row.bottom, hot);
	}
	s_hits.push_back({ row, HIT_ROW, item.user, 0 });

	const Int emblem = scaleY(EMBLEM);
	drawEmblemWithDot(item.user, item.name, item.dot, row.left + pad, row.top + (row.bottom - row.top - emblem) / 2, emblem);

	// The buttons sit right aligned, the unread count left of them.
	Int right = row.right - pad;
	const Int buttonTop = row.top + (row.bottom - row.top - scaleY(BUTTON_HEIGHT)) / 2;
	for (Int i = 1; i >= 0; --i)
	{
		const RowButton &button = item.buttons[i];
		if (button.action == BUTTON_NONE)
		{
			continue;
		}
		const UnicodeString label = buttonLabel(button.action, item.user);
		Hit hit = { { right - buttonWidth(label), buttonTop, right, buttonTop + scaleY(BUTTON_HEIGHT) }, HIT_BUTTON, item.user, button.action };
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
	drawText(s_textName, UnicodeString(item.name.c_str()), textLeft, blockTop, blockTop + nameHeight, right, hot ? GenOnlineKitTextColor(TRUE) : item.dot == "offline" ? muted() : WHITE);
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
	if (item.group == GROUP_OFFLINE)
	{
		s_hits.push_back({ row, HIT_GROUP, -1, item.group });
		const Int chevron = row.bottom - row.top - scaleY(2);
		GenOnlineDrawDockIcon(s_offlineCollapsed ? "GODockChevronRight" : "GODockChevronDown", row.contains(mouseX, mouseY), textLeft, row.top + scaleY(1), chevron);
		textLeft += chevron + scaleX(2);
	}
	drawText(s_textSmall, UnicodeString(text.c_str()), textLeft, row.top, row.bottom, row.right - pad, item.group == GROUP_OFFLINE && row.contains(mouseX, mouseY) ? GenOnlineKitTextColor(TRUE) : muted());
}

void drawList(const Rect &window, Int top, Int mouseX, Int mouseY)
{
	const Int bottom = window.bottom - scaleY(FOOTER);
	std::vector<Item> &items = s_items[s_tab];
	if (items.empty())
	{
		const WideChar *empty[GENONLINE_COMMUNICATOR_TABS] = {
			L"No friends yet. Find a player above to add them.",
			L"No friend requests",
			L"The players of your next games show here.",
			L"Nobody is blocked",
		};
		drawText(s_textSmall, UnicodeString(empty[s_tab]), window.left + scaleX(PAD), top + scaleY(4), top + scaleY(4 + ROW), window.right - scaleX(PAD), muted());
		return;
	}

	// The first row scrolls no further than the last row reaching the bottom.
	const Int area = bottom - top - scaleY(2);
	Int maxFirst = (Int)items.size();
	Int used = 0;
	while (maxFirst > 0 && used + itemHeight(items[maxFirst - 1]) <= area)
	{
		used += itemHeight(items[maxFirst - 1]);
		--maxFirst;
	}
	s_first[s_tab] = std::clamp(s_first[s_tab], 0, maxFirst);

	Int y = top + scaleY(2);
	for (Int i = s_first[s_tab]; i < (Int)items.size(); ++i)
	{
		const Item &item = items[i];
		const Int height = itemHeight(item);
		if (y + height > bottom)
		{
			break;
		}
		const Rect row = { window.left + frameInset(), y, window.right - frameInset(), y + height };
		if (item.heading)
		{
			drawHeading(item, row, mouseX, mouseY);
		}
		else
		{
			drawRow(item, row, mouseX, mouseY);
		}
		y += height;
	}
	if (maxFirst > 0)
	{
		// A thin bar on the right shows where the visible rows sit in the list.
		const Int total = (Int)items.size();
		const Int barTop = top + (bottom - top) * s_first[s_tab] / total;
		const Int barBottom = (std::min)(bottom, barTop + (std::max)(scaleY(10), (bottom - top) * (total - maxFirst) / total));
		TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_LINE_HILITE, GameMakeColor(98, 109, 250, 255)), 1.0f, window.right - frameInset() - scaleX(3), barTop, window.right - frameInset() - scaleX(1), barBottom);
	}
}

void drawFooter(const Rect &window)
{
	const Int pad = scaleX(PAD);
	const Int top = window.bottom - scaleY(FOOTER);
	TheWindowManager->winDrawLine(lineColor(), 1.0f, window.left, top, window.right, top);
	std::wstring left;
	std::wstring right;
	switch (s_tab)
	{
	case GENONLINE_COMMUNICATOR_FRIENDS:
		left = std::to_wstring(s_friendsTotal) + (s_friendsTotal == 1 ? L" friend \u00B7 " : L" friends \u00B7 ") + std::to_wstring(s_friendsOnline) + L" online";
		right = L"Click a player for more";
		break;
	case GENONLINE_COMMUNICATOR_RECENT:
		left = L"Players from your last 10 games";
		break;
	case GENONLINE_COMMUNICATOR_BLOCKED:
		left = L"Blocked players cannot message you";
		break;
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

void drawPresenceMenu(const Rect &window, Int mouseX, Int mouseY)
{
	Rect anchor;
	for (const Hit &hit : s_hits)
	{
		if (hit.kind == HIT_PRESENCE)
		{
			anchor = hit.rect;
		}
	}
	const Int row = scaleY(STATUS_ROW);
	const Int pad = scaleX(4);
	const Int dot = scaleY(7);
	Int width = 0;
	for (const StatusSpec &spec : STATUSES)
	{
		width = (std::max)(width, textWidth(s_textSmall, TheGameText->FETCH_OR_SUBSTITUTE(spec.key, spec.text)));
	}
	width += dot + 4 * pad;
	const Rect menu = { anchor.left, anchor.bottom + scaleY(2), (std::min)(window.right - pad, anchor.left + width), anchor.bottom + scaleY(2) + STATUS_COUNT * row + 2 * pad };
	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 250), 1.0f, menu.left, menu.top, menu.right, menu.bottom);
	GadgetListBoxDrawKitFrame(lineColor(), menu.left, menu.top, menu.right - menu.left, menu.bottom - menu.top);
	const std::string &current = GenOnlineServicesManager::Settings.Social_PresenceStatus();
	for (Int i = 0; i < STATUS_COUNT; ++i)
	{
		Hit hit = { { menu.left + frameInset(), menu.top + pad + i * row, menu.right - frameInset(), menu.top + pad + (i + 1) * row }, HIT_PRESENCE_ITEM, -1, i };
		// The menu lies over the list, so its entries are hit tested first.
		s_hits.insert(s_hits.begin(), hit);
		const Bool isCurrent = current == STATUSES[i].value;
		const Bool hot = hit.rect.contains(mouseX, mouseY);
		if (isCurrent || hot)
		{
			GenOnlineDrawKitRow(hit.rect.left, hit.rect.top, hit.rect.right, hit.rect.bottom, hot);
		}
		GenOnlineDrawPresenceDot(STATUSES[i].value, hit.rect.left + pad, hit.rect.top + (row - dot) / 2, dot);
		drawText(s_textSmall, TheGameText->FETCH_OR_SUBSTITUTE(STATUSES[i].key, STATUSES[i].text), hit.rect.left + 2 * pad + dot, hit.rect.top, hit.rect.bottom, hit.rect.right, GenOnlineKitTextColor(hot));
	}
}

void layoutSearch(const Rect &window)
{
	if (s_search == nullptr)
	{
		return;
	}
	// The field is a child window and draws over the window, so it hides while the presence menu lies over it.
	const Bool shown = s_tab == GENONLINE_COMMUNICATOR_FRIENDS && !s_presenceOpen;
	s_search->winHide(!shown);
	const Int pad = scaleX(PAD);
	const Int top = scaleY(HEADER + TABS) + scaleY(PAD);
	s_search->winSetPosition(pad, top);
	s_search->winSetSize(window.right - window.left - 3 * pad - scaleX(ADD_WIDTH), scaleY(SEARCH));
}

void drawSearchRow(const Rect &window, Int mouseX, Int mouseY)
{
	const Int pad = scaleX(PAD);
	// The button takes the top and height of the field beside it.
	Int x, y, width, height;
	s_search->winGetScreenPosition(&x, &y);
	s_search->winGetSize(&width, &height);
	const Hit add = { { window.right - pad - scaleX(ADD_WIDTH), y, window.right - pad, y + height }, HIT_ADD, -1, 0 };
	s_hits.push_back(add);
	drawButton(add.rect, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOAddFriend", L"Add friend"), STYLE_PLAIN, add.rect.contains(mouseX, mouseY));
}

// The search field draws after the window, so its grey hint is drawn by the field itself.
GameWinDrawFunc s_searchDraw = nullptr;
DisplayString *s_searchHint = nullptr;

void drawSearchField(GameWindow *window, WinInstanceData *instData)
{
	if (s_searchDraw != nullptr)
	{
		s_searchDraw(window, instData);
	}
	if (s_searchHint == nullptr || GadgetTextEntryGetText(window).getLength() > 0)
	{
		return;
	}
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	drawText(s_searchHint, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFindOrAddPlayer", L"Find or add a player"), x + GameWindowManager::winScaleLayoutSize(7), y, y + height, x + width, muted());
}

void drawCommunicator(GameWindow *window, WinInstanceData *)
{
	if (s_textName == nullptr)
	{
		return;
	}
	refresh();
	const Rect rect = windowRect();
	window->winSetPosition(rect.left, rect.top);
	window->winSetSize(rect.right - rect.left, rect.bottom - rect.top);
	layoutSearch(rect);

	const MouseIO *mouse = TheMouse->getMouseStatus();
	s_hits.clear();
	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 245), 1.0f, rect.left, rect.top, rect.right, rect.bottom);
	GadgetListBoxDrawKitFrame(lineColor(), rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
	// The status menu lies over the tabs and rows, so nothing under it lights while it is open.
	const Int underX = s_presenceOpen ? -1 : mouse->pos.x;
	const Int underY = s_presenceOpen ? -1 : mouse->pos.y;
	drawHeader(rect, mouse->pos.x, mouse->pos.y);
	drawTabs(rect, underX, underY);
	Int top = listTop(rect.top);
	if (s_tab == GENONLINE_COMMUNICATOR_FRIENDS && s_search != nullptr)
	{
		drawSearchRow(rect, underX, underY);
		top += scaleY(SEARCH + 2 * PAD);
	}
	drawList(rect, top, underX, underY);
	drawFooter(rect);
	if (s_presenceOpen)
	{
		drawPresenceMenu(rect, mouse->pos.x, mouse->pos.y);
	}
}

void drawCard(GameWindow *window, WinInstanceData *)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr || s_selected < 0 || s_textName == nullptr)
	{
		return;
	}
	const Rect main = windowRect();
	Rect card;
	card.right = main.left - scaleX(CARD_GAP);
	card.left = (std::max)(0, card.right - scaleX(CARD_WIDTH));
	card.bottom = main.bottom;
	card.top = (std::max)(main.top, card.bottom - scaleY(CARD_HEIGHT));
	window->winSetPosition(card.left, card.top);
	window->winSetSize(card.right - card.left, card.bottom - card.top);

	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Int pad = scaleX(PAD);
	const Item *item = findItem(s_selected);
	const std::wstring name = item != nullptr ? item->name : playerName(s_selected);
	s_cardHits.clear();
	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 245), 1.0f, card.left, card.top, card.right, card.bottom);
	GadgetListBoxDrawKitFrame(lineColor(), card.left, card.top, card.right - card.left, card.bottom - card.top);

	// The header shows the emblem, the name and the activity line of the player.
	const Int headerBottom = card.top + scaleY(HEADER);
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_FIELD_FILL, GameMakeColor(12, 16, 42, 255)), 1.0f, card.left + frameInset(), card.top + frameInset(), card.right - frameInset(), headerBottom);
	const Int emblem = scaleY(HEADER_EMBLEM);
	drawEmblem(s_selected, name, card.left + pad, card.top + (scaleY(HEADER) - emblem) / 2, emblem);
	const Int textLeft = card.left + pad + emblem + scaleX(6);
	const Int middle = card.top + scaleY(HEADER) / 2;
	drawText(s_textName, UnicodeString(name.c_str()), textLeft, card.top + scaleY(2), middle, card.right - pad, WHITE);
	if (item != nullptr)
	{
		Int x = textLeft;
		if (!item->dot.empty())
		{
			const Int dot = scaleY(6);
			GenOnlineDrawPresenceDot(item->dot.c_str(), x, middle + (headerBottom - middle - dot) / 2, dot);
			x += dot + scaleX(3);
		}
		drawText(s_textTiny, UnicodeString(item->activity.c_str()), x, middle, headerBottom, card.right - pad, muted());
	}

	// The stats row: rating, wins and win rate, from the stats the player info popup shows.
	PSPlayerStats stats;
	const Bool hasStats = cachedStats(s_selected, stats);
	const Int wins = hasStats ? sumOf(stats.wins) : 0;
	const Int games = hasStats ? wins + sumOf(stats.losses) + sumOf(stats.discons) + sumOf(stats.desyncs) : 0;
	const Int statsTop = headerBottom + scaleY(4);
	const Int statsMiddle = statsTop + scaleY(14);
	const Int statsBottom = statsMiddle + scaleY(10);
	const Int column = (card.right - card.left) / 3;
	const std::wstring values[3] = {
		hasStats ? std::to_wstring(stats.elo_rating) : std::wstring(L"-"),
		hasStats ? std::to_wstring(wins) : std::wstring(L"-"),
		hasStats && games > 0 ? std::to_wstring(wins * 100 / games) + L"%" : std::wstring(L"-"),
	};
	const WideChar *labels[3] = { L"RATING", L"WINS", L"WIN RATE" };
	for (Int i = 0; i < 3; ++i)
	{
		const Int left = card.left + i * column;
		const UnicodeString value(values[i].c_str());
		const UnicodeString label(labels[i]);
		drawText(s_textName, value, left + (column - textWidth(s_textName, value)) / 2, statsTop, statsMiddle, left + column, WHITE);
		drawText(s_textTiny, label, left + (column - textWidth(s_textTiny, label)) / 2, statsMiddle, statsBottom, left + column, muted());
	}
	Int y = statsBottom + scaleY(5);
	TheWindowManager->winDrawLine(lineColor(), 1.0f, card.left, y, card.right, y);
	y += scaleY(4);

	const Int line = scaleY(12);
	drawText(s_textTiny, UnicodeString(L"FAVOURITE ARMY"), card.left + pad, y, y + line, card.right - pad, muted());
	y += line;
	const PlayerTemplate *favourite = hasStats ? favouriteTemplate(stats) : nullptr;
	if (favourite != nullptr)
	{
		const auto side = stats.games.find(GenOnlineGetFavoriteSide(stats));
		const Int asSide = side != stats.games.end() ? side->second : 0;
		const Int allGames = (std::max)(1, sumOf(stats.games));
		const UnicodeString share((std::to_wstring(asSide * 100 / allGames) + L"% of games").c_str());
		drawText(s_textSmall, favourite->getDisplayName(), card.left + pad, y, y + line, card.right - pad - textWidth(s_textTiny, share) - pad, WHITE);
		drawText(s_textTiny, share, card.right - pad - textWidth(s_textTiny, share), y, y + line, card.right - pad, muted());
	}
	else
	{
		drawText(s_textSmall, UnicodeString(hasStats ? L"None yet" : L"Loading..."), card.left + pad, y, y + line, card.right - pad, muted());
	}
	y += line + scaleY(6);

	// The recent matches are the games of this session the local player shared with the player.
	drawText(s_textTiny, UnicodeString(L"RECENT MATCHES"), card.left + pad, y, y + line, card.right - pad, muted());
	y += line;
	Int shown = 0;
	for (const RecentMatch &match : social->GetRecentMatches())
	{
		Bool together = FALSE;
		for (const RecentMatchPlayer &player : match.players)
		{
			together = together || player.user_id == s_selected;
		}
		if (!together || shown >= CARD_MATCHES)
		{
			continue;
		}
		const UnicodeString result(resultText(match.result).c_str());
		const UnicodeString when(dayText(match.ended_at, FALSE).c_str());
		const Int resultWidth = scaleX(28);
		drawText(s_textTiny, result, card.left + pad, y, y + line, card.left + pad + resultWidth, match.result > 0 ? GameMakeColor(56, 224, 122, 255) : match.result < 0 ? RED : muted());
		drawText(s_textTiny, when, card.right - pad - textWidth(s_textTiny, when), y, y + line, card.right - pad, muted());
		drawText(s_textTiny, UnicodeString(from_utf8(match.map_name).c_str()), card.left + pad + resultWidth, y, y + line, card.right - 2 * pad - textWidth(s_textTiny, when), WHITE);
		y += line;
		++shown;
	}
	if (shown == 0)
	{
		drawText(s_textTiny, UnicodeString(L"No recent games together"), card.left + pad, y, y + line, card.right - pad, muted());
	}

	// Message and Profile over Remove friend and Block, on the bottom of the card.
	const Int buttonHeight = scaleY(BUTTON_HEIGHT + 2);
	const Int gap = scaleX(4);
	const Int cell = (card.right - card.left - 2 * pad - gap) / 2;
	const ButtonAction buttons[4] = { BUTTON_MESSAGE, BUTTON_PROFILE, BUTTON_REMOVE, BUTTON_BLOCK };
	for (Int i = 0; i < 4; ++i)
	{
		const Int left = card.left + pad + (i % 2) * (cell + gap);
		const Int top = card.bottom - pad - (2 - i / 2) * buttonHeight - (1 - i / 2) * gap;
		Hit hit = { { left, top, left + cell, top + buttonHeight }, HIT_CARD_BUTTON, s_selected, buttons[i] };
		s_cardHits.push_back(hit);
		drawButton(hit.rect, buttonLabel(buttons[i], s_selected), isDestructive(buttons[i], s_selected) ? STYLE_RED : STYLE_PLAIN, hit.rect.contains(mouse->pos.x, mouse->pos.y));
	}
}

WindowMsgHandledType inputCard(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const Hit &hit : s_cardHits)
		{
			if (hit.rect.contains(mouse->pos.x, mouse->pos.y))
			{
				const Hit chosen = hit;
				runButton(static_cast<ButtonAction>(chosen.value), chosen.user, -1);
				break;
			}
		}
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

void selectPlayer(int64_t user)
{
	if (user == s_selected || user <= 0)
	{
		closeCard();
		return;
	}
	closeCard();
	s_selected = user;
	s_card = TheWindowManager->winCreate(nullptr, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, scaleX(CARD_WIDTH), scaleY(CARD_HEIGHT), nullptr, nullptr);
	if (s_card == nullptr)
	{
		s_selected = -1;
		return;
	}
	s_card->winSetInputFunc(inputCard);
	s_card->winSetDrawFunc(drawCard);
	s_card->winBringToTop();
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (pStats != nullptr)
	{
		pStats->findPlayerStatsByID(user, [](bool, PSPlayerStats) { s_dirty = TRUE; }, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);
	}
}

const Hit *hitAt(Int x, Int y)
{
	for (const Hit &hit : s_hits)
	{
		if (hit.rect.contains(x, y))
		{
			// A row lies under its buttons, which come later in the list, so a button wins over its row.
			if (hit.kind == HIT_ROW)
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

void clickAt(Int x, Int y)
{
	const Hit *found = hitAt(x, y);
	if (found == nullptr)
	{
		s_presenceOpen = FALSE;
		return;
	}
	const Hit hit = *found;
	if (s_presenceOpen && hit.kind != HIT_PRESENCE_ITEM)
	{
		s_presenceOpen = FALSE;
		return;
	}
	switch (hit.kind)
	{
	case HIT_CLOSE:
		GameSpyCloseOverlay(GSOVERLAY_BUDDY);
		return;
	case HIT_PRESENCE:
		s_presenceOpen = !s_presenceOpen;
		return;
	case HIT_PRESENCE_ITEM:
	{
		s_presenceOpen = FALSE;
		GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
		if (social != nullptr)
		{
			social->SetLocalPresenceStatus(STATUSES[hit.value].value);
		}
		return;
	}
	case HIT_TAB:
		s_tab = hit.value;
		s_dirty = TRUE;
		return;
	case HIT_ADD:
		addTypedPlayer();
		return;
	case HIT_GROUP:
		s_offlineCollapsed = !s_offlineCollapsed;
		s_dirty = TRUE;
		return;
	case HIT_ROW:
		selectPlayer(hit.user);
		return;
	case HIT_BUTTON:
	{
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

void GenOnlineOpenCommunicator(Int tab, int64_t peerUserID)
{
	int right, top;
	if (peerUserID >= 0 && GenOnlineDockGetCommunicatorAnchor(&right, &top))
	{
		GenOnlineDockOpenConversation(peerUserID, true);
		return;
	}
	if (s_active)
	{
		s_tab = tab;
		s_dirty = TRUE;
		return;
	}
	s_openTab = tab;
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
		social->RegisterForCallback_OnChatLineRemoved([](int64_t, uint32_t) {});
	}

	s_parent = layout->getFirstWindow();
	s_textName = newString("GOLabelRegular");
	s_textSmall = newString("GOLabelSmall");
	s_textTiny = newString("GOLabelTiny");
	s_searchHint = newString("GOLabelSmall");
	s_tab = s_openTab;
	s_openTab = GENONLINE_COMMUNICATOR_FRIENDS;
	s_selected = -1;
	s_presenceOpen = FALSE;
	s_dirty = TRUE;
	for (Int &first : s_first)
	{
		first = 0;
	}

	if (s_parent != nullptr)
	{
		s_parent->winSetDrawFunc(drawCommunicator);
		GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOLabelSmall");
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
			s_searchDraw = s_search->winGetDrawFunc();
			s_search->winSetDrawFunc(drawSearchField);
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
}

void GenOnlineBuddyOverlayShutdown(WindowLayout *layout, void *userData)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social != nullptr)
	{
		social->DeregisterForRealtimeServiceUpdates();
	}
	closeCard();
	GenOnlineCloseRightClickMenus();
	freeString(s_textName);
	freeString(s_textSmall);
	freeString(s_textTiny);
	freeString(s_searchHint);
	s_search = nullptr;
	s_searchDraw = nullptr;
	s_parent = nullptr;
	s_hits.clear();
	s_presenceOpen = FALSE;
	s_active = FALSE;
	layout->hide(TRUE);
}

void GenOnlineBuddyOverlayUpdate(WindowLayout *layout, void *userData)
{
	GenOnlineServicesManager *pOnlineServicesManager = GenOnlineServicesManager::GetInstance();
	if (pOnlineServicesManager == nullptr || pOnlineServicesManager->IsPendingFullTeardown())
	{
		GameSpyCloseOverlay(GSOVERLAY_BUDDY);
	}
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
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		clickAt(mouse->pos.x, mouse->pos.y);
		return MSG_HANDLED;
	case GWM_RIGHT_UP:
	{
		// A right click selects the player like a left click, so the card stays the one place for player actions.
		s_presenceOpen = FALSE;
		const Hit *hit = hitAt(mouse->pos.x, mouse->pos.y);
		if (hit != nullptr && (hit->kind == HIT_ROW || hit->kind == HIT_BUTTON) && hit->user > 0)
		{
			selectPlayer(hit->user);
		}
		return MSG_HANDLED;
	}
	case GWM_WHEEL_UP:
		s_first[s_tab] = (std::max)(0, s_first[s_tab] - 1);
		return MSG_HANDLED;
	case GWM_WHEEL_DOWN:
		// drawList clamps the first row to the end of the list.
		++s_first[s_tab];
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
			s_first[GENONLINE_COMMUNICATOR_FRIENDS] = 0;
			s_dirty = TRUE;
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	case GEM_EDIT_DONE:
		if (reinterpret_cast<GameWindow *>(mData1) == s_search && s_search != nullptr)
		{
			GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
			const std::wstring text = searchText();
			if (social != nullptr && !text.empty())
			{
				social->FindPlayers(to_utf8(text));
			}
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	}
	return MSG_IGNORED;
}
