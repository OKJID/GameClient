#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineLanLobby.h"

#include <algorithm>

#include "GameClient/GadgetListBox.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "Common/NameKeyGenerator.h"
#include "GameClient/GenOnlineListView.h"
#include "GameClient/GenOnlineLobbyDockMenu.h"
#include "GameClient/GenOnlineMiniProfile.h"
#include "GameClient/GenOnlineTextEntryEdit.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/MapUtil.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/LANGameInfo.h"

namespace
{
// The hover card of a LAN game: its map, settings and the players and AI in its slots.
void gameTooltip(GameWindow *window, WinInstanceData *, UnsignedInt mouse)
{
	Int row = -1, column = -1;
	GadgetListBoxGetEntryBasedOnXY(window, LOLONGTOSHORT(mouse), HILONGTOSHORT(mouse), row, column);
	LANGameInfo *game = GenOnlineLanGameAtRow(window, row);
	if (game == nullptr)
	{
		return;
	}

	std::vector<GenOnlineProfileLine> lines;
	auto add = [&lines](const UnicodeString &label, const UnicodeString &value, Bool bright = FALSE, Bool section = FALSE)
	{
		GenOnlineProfileLine line;
		line.label = label;
		line.value = value;
		line.bright = bright;
		line.section = section;
		lines.push_back(line);
	};

	UnicodeString value;
	add(UnicodeString(L"SETTINGS"), UnicodeString::TheEmptyString, FALSE, TRUE);
	value.format(L"$%u", (unsigned)game->getStartingCash().countMoney());
	add(UnicodeString(L"Starting cash"), value);
	add(UnicodeString(L"Superweapons"), UnicodeString(game->getSuperweaponRestriction() ? L"Limited" : L"Unlimited"));

	Int players = 0;
	UnicodeString host;
	std::vector<UnicodeString> names;
	for (Int i = 0; i < MAX_SLOTS; ++i)
	{
		const GameSlot *slot = game->getConstSlot(i);
		if (slot == nullptr)
		{
			continue;
		}
		if (slot->isHuman())
		{
			names.push_back(slot->getName());
			if (host.isEmpty())
			{
				host = slot->getName();
			}
			++players;
		}
		else if (slot->isAI())
		{
			const SlotState state = slot->getState();
			names.push_back(TheGameText->fetch(state == SLOT_EASY_AI ? "GUI:EasyAI" : state == SLOT_MED_AI ? "GUI:MediumAI" : "GUI:HardAI"));
			++players;
		}
	}
	value.format(L"PLAYERS  %d", players);
	add(value, UnicodeString::TheEmptyString, FALSE, TRUE);
	for (const UnicodeString &name : names)
	{
		add(name, UnicodeString::TheEmptyString, TRUE);
	}

	UnicodeString subtitle;
	const MapMetaData *map = TheMapCache != nullptr ? TheMapCache->findMap(game->getMap()) : nullptr;
	if (map != nullptr)
	{
		subtitle = map->m_displayName;
	}
	else
	{
		subtitle.translate(game->getMap().reverseFind('\\') ? game->getMap().reverseFind('\\') + 1 : game->getMap().str());
	}
	UnicodeString detail;
	detail.format(L"Hosted by %ls", host.str());

	Int left, top, width, height;
	window->winGetScreenPosition(&left, &top);
	window->winGetSize(&width, &height);
	TheMouse->setCursorTooltip(UnicodeString::TheEmptyString);
	GenOnlineShowGameCard((int64_t)game->getIP(0), game->getName(), subtitle, detail,
		map != nullptr ? getMapPreviewImage(map->m_fileName) : nullptr, lines, left, top, left + width, top + height);
}
}

void GenOnlineLanLobbyInit(GameWindow *nameEntry, GameWindow *games, GameWindow *players, GameWindow *chat, GameWindow *chatEntry,
	GameWindow *chatSend)
{
	if (nameEntry != nullptr)
	{
		GenOnlineTextEntrySetClearButton(nameEntry, TRUE);
	}
	// the clear button lives in the name field, the cards replace Game Info and the dock handles replace the headings
	for (const char *name : { "LanLobbyMenu.wnd:ButtonClear", "LanLobbyMenu.wnd:StaticTextGameInfo", "LanLobbyMenu.wnd:StaticTextGameInfoHeading",
		"LanLobbyMenu.wnd:StaticTextGames", "LanLobbyMenu.wnd:StaticTextPlayers" })
	{
		if (GameWindow *window = TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey(name)))
		{
			window->winHide(TRUE);
		}
	}
	if (games != nullptr)
	{
		games->winSetTooltipFunc(gameTooltip);
	}
	static const GenOnlineListColumn columns[] = {
		{ "GUI:GOHeaderName", L"Game" }, { "GUI:GOHeaderMap", L"Map" }, { "GUI:GOHeaderPlayers", L"Players" } };
	GenOnlineListViewAttach(games, columns, ARRAY_SIZE(columns), "GUI:GOSearchGamesHint", L"Search games...", FALSE);
	GenOnlineLobbyDockWindows dock;
	dock.gameList = games;
	dock.gameListBox = games;
	dock.gameListHead = GenOnlineListViewStrip();
	dock.players = players;
	dock.chat = chat;
	dock.chatEntry = chatEntry;
	dock.chatSend = chatSend;
	GenOnlineLobbyDockCreate(dock);
}

namespace
{
GameWindow *const *s_readyBoxes = nullptr;
Int s_readyBoxCount = 0;

// The accept button of a LAN setup row draws the ready box of the online setup: a crown for the host, a tick once ready.
void drawReadyBox(GameWindow *window, WinInstanceData *)
{
	LANGameInfo *game = TheLAN != nullptr ? TheLAN->GetMyGame() : nullptr;
	for (Int i = 0; game != nullptr && i < s_readyBoxCount; ++i)
	{
		const GameSlot *slot = game->getConstSlot(i);
		if (s_readyBoxes[i] != window || slot == nullptr || !slot->isHuman())
		{
			continue;
		}
		Int left, top, width, height;
		window->winGetScreenPosition(&left, &top);
		window->winGetSize(&width, &height);
		const Int box = (std::min)(width, height);
		GenOnlineDrawReadyBox(left, top + (height - box) / 2, box, i == 0, slot->isAccepted());
		return;
	}
}
}

void GenOnlineLanReadyBoxes(GameWindow *const *buttons, Int count)
{
	s_readyBoxes = buttons;
	s_readyBoxCount = count;
	for (Int i = 0; i < count; ++i)
	{
		if (buttons[i] != nullptr)
		{
			buttons[i]->winSetDrawFunc(drawReadyBox);
		}
	}
}

LANGameInfo *GenOnlineLanGameAtRow(GameWindow *games, Int row)
{
	if (games == nullptr || row < 0 || TheLAN == nullptr)
	{
		return nullptr;
	}
	// a sorted or searched list keeps each game in its row's item data; only a game the LAN still knows counts
	LANGameInfo *game = static_cast<LANGameInfo *>(GadgetListBoxGetItemData(games, row));
	for (Int i = 0; game != nullptr; ++i)
	{
		LANGameInfo *known = TheLAN->LookupGameByListOffset(i);
		if (known == nullptr || known == game)
		{
			return known;
		}
	}
	return nullptr;
}

void GenOnlineLanLobbyShutdown()
{
	GenOnlineListViewDetach();
	GenOnlineLobbyDockDestroy();
}
