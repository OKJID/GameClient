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

#include "PreRTS.h"

#include "GameClient/GenOnlineMiniProfile.h"
#include "GameClient/GenOnlineContextMenu.h"
#include "GameClient/GenOnlineMenus.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeHoverCardRule.h"

#include "Common/GOUIColors.h"
#include "Common/PlayerTemplate.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/Image.h"
#include "GameClient/MapPreviewIcons.h"
#include "GameClient/MapUtil.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineSocialInterface.h"

#include <algorithm>
#include <chrono>
#include "GameNetwork/GenOnline/ConnectionRating.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeStaffActions.h"

namespace
{

// 800x600 layout units.
constexpr Int CARD_WIDTH = 164;
// A card with connection lines is wider so a link label, its value and its bars fit on one line.
constexpr Int CONNECTION_CARD_WIDTH = 252;
constexpr Int GAME_CARD_WIDTH = 220;
constexpr Int MAP_CARD_WIDTH = 140;
// The start position ring on the map card, as large as the ring of the setup screens.
constexpr Int MAP_CARD_START_RING = 15;
constexpr Int SECTION_GAP = 6;
constexpr Int CARD_GAP = 8;
// Keeps the card clear of the cursor arrow.
constexpr Int CURSOR_CLEARANCE = 12;
constexpr Int PAD = 6;
constexpr Int PERSONA = 36;
constexpr Int LINE = 10;
constexpr Int SHOW_DELAY_MS = 350;

const Color WHITE = GameMakeColor(255, 255, 255, 255);
const Color BLACK = GameMakeColor(0, 0, 0, 255);

GenOnlinePlayerCardInfo s_info;
// A game card keeps its title in s_info.name, its subtitle in s_info.activity and its details in s_info.lines.
Bool s_game = FALSE;
int64_t s_gameID = 0;
const Image *s_gameMap = nullptr;
// A map card shows the map of s_mapName.
Bool s_map = FALSE;
AsciiString s_mapName;
UnicodeString s_gameDetail;
IRegion2D s_hot = {};
std::chrono::steady_clock::time_point s_since;
DisplayString *s_textName = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;
// The player whose stats a menu header requested last, so the header does not ask again every frame.
int64_t s_headerStatsUser = 0;

Int scaleX(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getWidth(), 800);
}

Int scaleY(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getHeight(), 600);
}

// The card is found by its id because a reset of the window manager can destroy it without telling this file.
Int cardID()
{
	return NAMEKEY("GenOnlineMiniProfile:Card");
}

GameWindow *findCard()
{
	return TheWindowManager->winGetWindowFromId(nullptr, cardID());
}

Color muted()
{
	return GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
}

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

// Draws the text centred between top and bottom, clipped at the limit.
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

Int sumOf(const PerGeneralMap &map)
{
	Int total = 0;
	for (const auto &entry : map)
	{
		total += entry.second;
	}
	return total;
}

Bool cachedStats(int64_t user, PSPlayerStats &stats)
{
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	return pStats != nullptr && user > 0 && pStats->getPlayerStatsFromCache(user, &stats) && stats.id != 0;
}

UnicodeString number(Int value)
{
	UnicodeString text;
	text.format(L"%d", value);
	return text;
}

UnicodeString streak(Int current, Int best)
{
	UnicodeString text;
	text.format(L"%d (best %d)", current, best);
	return text;
}

UnicodeString favouriteArmy(const PSPlayerStats &stats)
{
	const Int favourite = GenOnlineGetFavoriteSide(stats);
	if (favourite < 0)
	{
		return TheGameText->fetch("GUI:None");
	}
	if (favourite == 0)
	{
		return TheGameText->fetch("GUI:Random");
	}
	const PlayerTemplate *side = ThePlayerTemplateStore != nullptr ? ThePlayerTemplateStore->getNthPlayerTemplate(favourite) : nullptr;
	return side != nullptr ? side->getDisplayName() : TheGameText->fetch("GUI:None");
}

// Every tracked game counts, so the win rate divides by the games including disconnects and desyncs.
Int gamesOf(const PSPlayerStats &stats)
{
	return sumOf(stats.wins) + sumOf(stats.losses) + sumOf(stats.discons) + sumOf(stats.desyncs);
}

UnicodeString winRate(const PSPlayerStats &stats)
{
	const Int games = gamesOf(stats);
	UnicodeString text(L"-");
	if (games > 0)
	{
		text.format(L"%d%%", sumOf(stats.wins) * 100 / games);
	}
	return text;
}

// The wins, the losses and the share of games won on one line.
UnicodeString record(const PSPlayerStats &stats)
{
	UnicodeString text;
	text.format(L"%d W  %d L  %s", sumOf(stats.wins), sumOf(stats.losses), winRate(stats).str());
	return text;
}

// The labels the retail string table already has come from it, so they show in every language of the game.
std::vector<GenOnlineProfileLine> statLines(const PSPlayerStats &stats)
{
	return {
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:Games", L"Games"), number(gamesOf(stats)) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRecord", L"Record"), record(stats) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:WinStreak", L"Win Streak"), streak(stats.winsInARow, stats.maxWinsInARow) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:LossStreak", L"Loss Streak"), streak(stats.lossesInARow, stats.maxLossesInARow) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileDisconnectStreak", L"Disconnect Streak"), streak(stats.disconsInARow, stats.maxDisconsInARow) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:FavoriteSide", L"Favorite Army"), favouriteArmy(stats) },
	};
}

UnicodeString rankedHeader()
{
	return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRanked", L"RANKED");
}

UnicodeString allGamesHeader()
{
	return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileAllGames", L"ALL GAMES");
}

// What the local player is to the player of the card, shown under the name.
UnicodeString relation(int64_t user, Color *color)
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	*color = muted();
	if (auth != nullptr && auth->GetUserID() == user)
	{
		return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileYou", L"You");
	}
	if (social == nullptr)
	{
		return UnicodeString::TheEmptyString;
	}
	if (social->IsUserIgnored(user))
	{
		*color = GameMakeColor(255, 74, 74, 255);
		return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileBlocked", L"Blocked");
	}
	return social->IsUserFriend(user) ? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileFriend", L"Friend") : UnicodeString::TheEmptyString;
}

Bool showsUserID()
{
	return GenOnlineRealtime::ShowsUserIDOnCard(GenOnlineRealtimeBridge::HasPermission(GenOnlineRealtime::PERMISSION_INSPECT_PLAYERS));
}

Int cardWidth()
{
	if (s_map)
	{
		return scaleX(MAP_CARD_WIDTH);
	}
	if (s_game)
	{
		return scaleX(GAME_CARD_WIDTH);
	}
	const Bool connection = std::any_of(s_info.lines.begin(), s_info.lines.end(), [](const GenOnlineProfileLine &entry) { return entry.bars > 0; });
	return scaleX(connection ? CONNECTION_CARD_WIDTH : CARD_WIDTH);
}

void drawLines(const std::vector<GenOnlineProfileLine> &lines, Int left, Int right, Int &y)
{
	const Int line = scaleY(LINE);
	const Int start = y;
	for (const GenOnlineProfileLine &entry : lines)
	{
		if (entry.warning)
		{
			drawText(s_textSmall, entry.label, left, y, y + line, right, GOUIColor(GOUICOLOR_ERROR, GameMakeColor(255, 74, 74, 255)));
			y += line;
			continue;
		}
		if (entry.section)
		{
			y += scaleY(SECTION_GAP);
			// The first section sits right under the header rule, so it draws no rule of its own.
			if (y - scaleY(SECTION_GAP) != start)
			{
				TheWindowManager->winDrawLine(GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255)), 1.0f, left, y - scaleY(3), right, y - scaleY(3));
			}
			drawText(s_textTiny, entry.label, left, y, y + line, right, muted());
			y += line;
			continue;
		}
		Int valueRight = right;
		if (entry.bars > 0)
		{
			const Int size = (Int)(line * 0.6f);
			ConnectionRating::DrawBars(right - size, y + (line - size) / 2, size, entry.bars - 1);
			valueRight -= size + scaleX(6);
		}
		const Int valueWidth = textWidth(s_textSmall, entry.value);
		drawText(s_textSmall, entry.label, left, y, y + line, valueRight - valueWidth - scaleX(6), entry.bright ? WHITE : muted());
		drawText(s_textSmall, entry.value, valueRight - valueWidth, y, y + line, valueRight, WHITE);
		y += line;
	}
}

// Draws the card at the given top left and returns its height so the first pass can measure it off screen, and a menu header passes its own width and draws no frame.
Int drawCardAt(Int left, Int top, Bool paint, Int fixedWidth = 0, Bool framed = TRUE)
{
	const Int width = fixedWidth > 0 ? fixedWidth : cardWidth();
	const Int pad = scaleX(PAD);
	const Int right = left + width;
	const Int persona = scaleY(PERSONA);
	PSPlayerStats stats;
	const Bool hasStats = cachedStats(s_info.user, stats);

	Int y = top + pad + persona + scaleY(6);
	// A player without ranked games has no ranked numbers to show, so the card leaves the block out.
	const Bool ranked = hasStats && stats.elo_num_matches > 0;
	const Int rankedTop = y;
	const Int statsTop = rankedTop + scaleY(LINE);
	if (ranked)
	{
		// GenOnlineDrawProfileStats draws 26 units under its top.
		y = statsTop + scaleY(26);
	}
	std::vector<GenOnlineProfileLine> lines = hasStats ? statLines(stats) : std::vector<GenOnlineProfileLine>{ { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOLoading", L"Loading..."), UnicodeString::TheEmptyString } };
	const Int allGamesTop = y + scaleY(5);
	const Int linesTop = allGamesTop + scaleY(LINE);
	y = linesTop + (Int)lines.size() * scaleY(LINE);
	const Int extraTop = y + scaleY(4);
	if (!s_info.lines.empty())
	{
		y = extraTop + scaleY(4) + (Int)s_info.lines.size() * scaleY(LINE);
	}
	const Bool userID = showsUserID();
	if (userID)
	{
		y += scaleY(LINE);
	}
	const Int height = y + pad - top;
	if (!paint)
	{
		return height;
	}

	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	if (framed)
	{
		TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), 1.0f, left, top, right, top + height);
		GadgetListBoxDrawKitFrame(line, left, top, width, height);
	}

	GenOnlineDrawPersona(hasStats ? &stats : nullptr, left + pad, top + pad, persona);
	const Int textLeft = left + pad + persona + scaleX(8);
	const Int row = persona / 3;
	Int lineTop = top + pad;
	UnicodeString name = GenOnlineRolePrefix(s_info.user);
	name.concat(s_info.name);
	Color nameColor = WHITE;
	GenOnlineRoleColor(s_info.user, &nameColor);
	drawText(s_textName, name, textLeft, lineTop, lineTop + row, right - pad, nameColor);
	const UnicodeString tag = GenOnlineTagText(s_info.user);
	if (!tag.isEmpty())
	{
		drawText(s_textName, tag, textLeft + textWidth(s_textName, name), lineTop, lineTop + row, right - pad, GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255)));
	}
	lineTop += row;
	Int x = textLeft;
	if (!s_info.presence.empty())
	{
		const Int dot = scaleY(7);
		GenOnlineDrawPresenceDot(s_info.presence.c_str(), x, lineTop + (row - dot) / 2, dot);
		x += dot + scaleX(4);
	}
	Color relationColor;
	const UnicodeString relationText = relation(s_info.user, &relationColor);
	const UnicodeString &second = s_info.activity.isEmpty() ? relationText : s_info.activity;
	drawText(s_textSmall, second, x, lineTop, lineTop + row, right - pad, s_info.activity.isEmpty() ? relationColor : muted());
	lineTop += row;
	if (hasStats)
	{
		const Image *rankImage;
		const Image *generalImage;
		UnicodeString rankName;
		GenOnlineGetPersona(stats, &rankImage, &generalImage, &rankName);
		if (!s_info.activity.isEmpty() && !relationText.isEmpty())
		{
			rankName.concat(L" \x00B7 ");
			rankName.concat(relationText);
		}
		drawText(s_textSmall, rankName, textLeft, lineTop, lineTop + row, right - pad, muted());
	}

	if (ranked)
	{
		drawText(s_textTiny, rankedHeader(), left + pad, rankedTop, rankedTop + scaleY(LINE), right - pad, muted());
		GenOnlineDrawProfileStats(&stats, s_textName, s_textTiny, left, statsTop, right);
	}
	TheWindowManager->winDrawLine(line, 1.0f, left, allGamesTop - scaleY(3), right, allGamesTop - scaleY(3));
	drawText(s_textTiny, allGamesHeader(), left + pad, allGamesTop, linesTop, right - pad, muted());
	Int linesY = linesTop;
	drawLines(lines, left + pad, right - pad, linesY);
	if (!s_info.lines.empty())
	{
		TheWindowManager->winDrawLine(line, 1.0f, left, extraTop, right, extraTop);
		linesY = extraTop + scaleY(4);
		drawLines(s_info.lines, left + pad, right - pad, linesY);
	}
	if (userID)
	{
		UnicodeString id;
		id.format(L"%lld", s_info.user);
		drawLines({ { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileUserID", L"GenID"), id } }, left + pad, right - pad, linesY);
	}
	return height;
}

Int drawGameCardAt(Int left, Int top, Bool paint)
{
	const Int width = cardWidth();
	const Int pad = scaleX(PAD);
	const Int right = left + width;
	const Int row = scaleY(LINE + 3);
	const Int titleTop = top + pad;
	const Int mapSize = s_gameMap != nullptr ? 3 * row : 0;
	const Int linesTop = titleTop + 3 * row + scaleY(6);
	const Int sections = (Int)std::count_if(s_info.lines.begin(), s_info.lines.end(), [](const GenOnlineProfileLine &entry) { return entry.section; });
	const Int height = linesTop + (Int)s_info.lines.size() * scaleY(LINE) + sections * scaleY(SECTION_GAP) + pad - top;
	if (!paint)
	{
		return height;
	}
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), 1.0f, left, top, right, top + height);
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	GadgetListBoxDrawKitFrame(line, left, top, width, height);
	const Int textRight = right - pad - (mapSize > 0 ? mapSize + pad : 0);
	if (s_gameMap != nullptr)
	{
		TheWindowManager->winDrawImage(s_gameMap, right - pad - mapSize, titleTop, right - pad, titleTop + mapSize);
	}
	drawText(s_textName, s_info.name, left + pad, titleTop, titleTop + row, textRight, WHITE);
	drawText(s_textSmall, s_info.activity, left + pad, titleTop + row, titleTop + 2 * row, textRight, muted());
	drawText(s_textSmall, s_gameDetail, left + pad, titleTop + 2 * row, titleTop + 3 * row, textRight, muted());
	TheWindowManager->winDrawLine(line, 1.0f, left, linesTop - scaleY(3), right, linesTop - scaleY(3));
	Int y = linesTop;
	drawLines(s_info.lines, left + pad, right - pad, y);
	return height;
}

Int drawMapCardAt(Int left, Int top, Bool paint)
{
	const MapMetaData *map = TheMapCache != nullptr && !s_mapName.isEmpty() ? TheMapCache->findMap(s_mapName) : nullptr;
	const Int width = cardWidth();
	const Int pad = scaleX(PAD);
	const Int right = left + width;
	const Int row = scaleY(LINE + 3);
	const Int titleTop = top + pad;
	const Int mapTop = titleTop + 2 * row + scaleY(4);
	const Int mapSide = width - 2 * pad;
	MapPreviewLegend legend;
	getMapPreviewLegend(s_mapName, legend);
	const Int legendTop = mapTop + mapSide + scaleY(5);
	const Int height = (legend.empty() ? mapTop + mapSide : legendTop + row) + pad - top;
	if (!paint || map == nullptr)
	{
		return height;
	}
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), 1.0f, left, top, right, top + height);
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	GadgetListBoxDrawKitFrame(line, left, top, width, height);

	UnicodeString name = map->m_displayName;
	if (name.isEmpty())
	{
		name.translate(s_mapName);
	}
	drawText(s_textName, name, left + pad, titleTop, titleTop + row, right - pad, WHITE);
	drawText(s_textSmall, TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOMapCardPlayers", L"%d players", map->m_numPlayers), left + pad, titleTop + row, titleTop + 2 * row, right - pad, muted());

	// The map keeps its shape inside a square, the rest of the square stays dark like the setup screens.
	const Int mapLeft = left + pad;
	TheWindowManager->winFillRect(GameMakeColor(0, 0, 0, 255), 1.0f, mapLeft, mapTop, mapLeft + mapSide, mapTop + mapSide);
	ICoord2D ul, lr;
	findDrawPositions(mapLeft, mapTop, mapSide, mapSide, map->m_extent, &ul, &lr);
	const Image *preview = getMapPreviewImage(s_mapName);
	if (preview != nullptr)
	{
		TheWindowManager->winDrawImage(preview, ul.x, ul.y, lr.x, lr.y);
	}
	else
	{
		TheWindowManager->winFillRect(line, 1.0f, ul.x, ul.y, lr.x, lr.y);
	}

	const Int markerSize = getMapPreviewMarkerSize();
	MapPreviewMarkerList markers;
	collectMapPreviewMarkers(map, ul, lr.x - ul.x, lr.y - ul.y, markerSize, markers);
	for (MapPreviewMarkerList::const_iterator it = markers.begin(); it != markers.end(); ++it)
	{
		const Image *icon = getMapPreviewCategoryImage(it->m_category, it->m_isTech);
		if (icon != nullptr)
		{
			TheDisplay->drawImage(icon, it->m_pos.x, it->m_pos.y, it->m_pos.x + markerSize, it->m_pos.y + markerSize);
		}
	}

	const Image *ring = TheMappedImageCollection->findImageByName("PlayerStart");
	const Int ringSize = GameWindowManager::winScaleLayoutSize(MAP_CARD_START_RING);
	const Real extentWidth = map->m_extent.hi.x - map->m_extent.lo.x;
	const Real extentHeight = map->m_extent.hi.y - map->m_extent.lo.y;
	for (Int i = 0; i < map->m_numPlayers && extentWidth > 0.0f && extentHeight > 0.0f; ++i)
	{
		AsciiString waypoint;
		waypoint.format("Player_%d_Start", i + 1);
		WaypointMap::const_iterator found = map->m_waypoints.find(waypoint);
		if (found == map->m_waypoints.end())
		{
			continue;
		}
		const Int x = ul.x + REAL_TO_INT((found->second.x - map->m_extent.lo.x) / extentWidth * (lr.x - ul.x)) - ringSize / 2;
		const Int y = ul.y + REAL_TO_INT((1.0f - (found->second.y - map->m_extent.lo.y) / extentHeight) * (lr.y - ul.y)) - ringSize / 2;
		if (ring != nullptr)
		{
			TheDisplay->drawImage(ring, x, y, x + ringSize, y + ringSize);
		}
		UnicodeString slot;
		slot.format(L"%d", i + 1);
		const Int slotWidth = textWidth(s_textTiny, slot);
		drawText(s_textTiny, slot, x + (ringSize - slotWidth) / 2, y, y + ringSize, x + ringSize + slotWidth, WHITE);
	}

	// The icon counts sit in one centred row under the map, as under the setup screen previews.
	if (!legend.empty())
	{
		const Int iconSize = row - scaleY(2);
		const Int textGap = scaleX(2);
		const Int itemGap = scaleX(7);
		Int rowWidth = 0;
		for (size_t i = 0; i < legend.size(); ++i)
		{
			rowWidth += iconSize + textGap + textWidth(s_textSmall, number(legend[i].m_count)) + (i > 0 ? itemGap : 0);
		}
		Int x = rowWidth < mapSide ? mapLeft + (mapSide - rowWidth) / 2 : mapLeft;
		for (size_t i = 0; i < legend.size(); ++i)
		{
			if (i > 0)
			{
				x += itemGap;
			}
			const UnicodeString count = number(legend[i].m_count);
			const Int countWidth = textWidth(s_textSmall, count);
			if (x + iconSize + textGap + countWidth > right - pad)
			{
				break;
			}
			if (legend[i].m_image != nullptr)
			{
				TheDisplay->drawImage(legend[i].m_image, x, legendTop + (row - iconSize) / 2, x + iconSize, legendTop + (row + iconSize) / 2);
			}
			x += iconSize + textGap;
			drawText(s_textSmall, count, x, legendTop, legendTop + row, right - pad, WHITE);
			x += countWidth;
		}
	}
	return height;
}

void drawCard(GameWindow *window, WinInstanceData *)
{
	if (s_textName == nullptr || GenOnlineRealtime::ShouldHideHoverCard(GenOnlineAnyPlayerMenuOpen() != FALSE, TRUE))
	{
		return;
	}
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Bool inside = mouse->pos.x >= s_hot.lo.x && mouse->pos.x < s_hot.hi.x && mouse->pos.y >= s_hot.lo.y && mouse->pos.y < s_hot.hi.y;
	// A held scroll thumb moves over the rows of its list, which would otherwise keep the card of a row open.
	GameWindow *grabbed = TheWindowManager->winGetGrabWindow();
	const Bool scrolling = grabbed != nullptr && (BitIsSet(grabbed->winGetStyle(), GWS_VERT_SLIDER)
		|| (grabbed->winGetParent() != nullptr && BitIsSet(grabbed->winGetParent()->winGetStyle(), GWS_VERT_SLIDER)));
	if (!inside || scrolling)
	{
		// The window is only hidden here, because destroying it unlinks it while the window list is being drawn.
		window->winHide(TRUE);
		return;
	}
	if (std::chrono::steady_clock::now() - s_since < std::chrono::milliseconds(SHOW_DELAY_MS))
	{
		return;
	}

	// The card follows the cursor like a tooltip, below and right of it, and flips to the other side where the screen ends.
	const Int width = cardWidth();
	const Int height = s_map ? drawMapCardAt(0, 0, FALSE) : (s_game ? drawGameCardAt(0, 0, FALSE) : drawCardAt(0, 0, FALSE));
	const Int gap = scaleX(CARD_GAP);
	const Int cursor = scaleX(CURSOR_CLEARANCE);
	Int left = mouse->pos.x + cursor;
	if (left + width > (Int)TheDisplay->getWidth())
	{
		left = (std::max)(0, mouse->pos.x - gap - width);
	}
	Int top = mouse->pos.y + cursor;
	if (top + height > (Int)TheDisplay->getHeight())
	{
		top = (std::max)(0, mouse->pos.y - gap - height);
	}
	window->winSetPosition(left, top);
	window->winSetSize(width, height);
	if (s_map)
	{
		drawMapCardAt(left, top, TRUE);
	}
	else if (s_game)
	{
		drawGameCardAt(left, top, TRUE);
	}
	else
	{
		drawCardAt(left, top, TRUE);
	}
}

Bool openCard()
{
	GameWindow *card = findCard();
	if (card == nullptr)
	{
		card = TheWindowManager->winCreate(nullptr, WIN_STATUS_ENABLED | WIN_STATUS_NO_INPUT | WIN_STATUS_NO_FOCUS, 0, 0, scaleX(CARD_WIDTH), scaleY(PERSONA), nullptr, nullptr);
		if (card == nullptr)
		{
			return FALSE;
		}
		card->winSetWindowId(cardID());
		card->winSetDrawFunc(drawCard);
	}
	if (s_textName == nullptr)
	{
		s_textName = newString("GOLabelRegular");
		s_textSmall = newString("GOLabelSmall");
		s_textTiny = newString("GOLabelTiny");
	}
	card->winHide(FALSE);
	card->winBringToTop();
	return TRUE;
}

} // namespace

void GenOnlineDrawPersona(const PSPlayerStats *stats, Int x, Int y, Int size)
{
	const Image *rankImage = TheMappedImageCollection->findImageByName("NewPlayer");
	const Image *generalImage = nullptr;
	if (stats != nullptr)
	{
		UnicodeString rankName;
		GenOnlineGetPersona(*stats, &rankImage, &generalImage, &rankName);
	}
	if (rankImage != nullptr)
	{
		TheWindowManager->winDrawImage(rankImage, x, y, x + size, y + size);
	}
	if (generalImage != nullptr)
	{
		// The general image overlaps the lower right of the rank, as the welcome screen stacks the two.
		const Int half = size / 2;
		TheWindowManager->winDrawImage(generalImage, x + size - half, y + size - half, x + size, y + size);
	}
}

Int GenOnlineDrawProfileStats(const PSPlayerStats *stats, DisplayString *value, DisplayString *label, Int left, Int top, Int right)
{
	UnicodeString values[3] = { UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-") };
	if (stats != nullptr)
	{
		// A player without a quick match has only the starting rating, which is no rating yet.
		if (stats->elo_num_matches > 0)
		{
			values[0].format(L"%d", stats->elo_rating);
			values[1].format(L"%d", stats->monthly_elo_rating);
		}
		values[2].format(L"%d", stats->elo_num_matches);
	}
#if defined(WORLD_SERIES_CLIENT)
	const UnicodeString labels[3] = { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRating", L"RATING"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileWeeklyRating", L"WS RATING"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRankedGames", L"RANKED GAMES") };
#else
	const UnicodeString labels[3] = { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRating", L"RATING"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileMonthlyRating", L"MONTHLY"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRankedGames", L"RANKED GAMES") };
#endif
	const Int middle = top + scaleY(16);
	const Int bottom = middle + scaleY(10);
	const Int column = (right - left) / 3;
	for (Int i = 0; i < 3; ++i)
	{
		const Int columnLeft = left + i * column;
		const UnicodeString text(labels[i]);
		drawText(value, values[i], columnLeft + (column - textWidth(value, values[i])) / 2, top, middle, columnLeft + column, WHITE);
		drawText(label, text, columnLeft + (column - textWidth(label, text)) / 2, middle, bottom, columnLeft + column, muted());
	}
	return bottom;
}

void GenOnlineDrawCountStat(DisplayString *value, DisplayString *label, Int count, const UnicodeString &labelText, Int left, Int top, Int right, Int bottom)
{
	UnicodeString valueText(L"-");
	if (count >= 0)
	{
		valueText.format(L"%d", count);
	}
	const Int valueWidth = textWidth(value, valueText);
	const Int valueHeight = textHeight(value);
	const Int labelWidth = textWidth(label, labelText);
	const Int labelHeight = textHeight(label);
	const Int y = top + (bottom - top - valueHeight - labelHeight) / 2;
	drawText(value, valueText, left + (right - left - valueWidth) / 2, y, y + valueHeight, right, WHITE);
	drawText(label, labelText, left + (right - left - labelWidth) / 2, y + valueHeight, y + valueHeight + labelHeight, right, muted());
}

// A card whose menu knows no presence shows the one of the friends list or the own status, with the same dot and wording as the user section and the player lists.
static void FillCardPresence(GenOnlinePlayerCardInfo &info)
{
	if (!info.activity.isEmpty())
	{
		return;
	}
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (auth != nullptr && auth->GetUserID() == info.user && info.presence.empty())
	{
		const std::string &status = GenOnlineServicesManager::Settings.Social_PresenceStatus();
		info.presence = status;
		info.activity = status == "idle" ? UnicodeString(L"Away") : status == "do_not_disturb" ? UnicodeString(L"Do not disturb") : status == "invisible" ? UnicodeString(L"Invisible") : UnicodeString(L"Online");
		return;
	}
	if (social == nullptr)
	{
		return;
	}
	const std::unordered_map<int64_t, FriendsEntry> friends = social->GetCachedFriendsList();
	auto entry = friends.find(info.user);
	if (entry != friends.end())
	{
		info.presence = GenOnlineFriendDot(entry->second);
		info.activity = UnicodeString(GenOnlineFriendStatusText(entry->second).c_str());
		return;
	}
	// A player who is no friend has the status of the room roster, which a menu passes as the presence.
	if (!info.presence.empty())
	{
		info.activity = info.presence == "idle" ? UnicodeString(L"Away") : info.presence == "do_not_disturb" ? UnicodeString(L"Do not disturb") : info.presence == "offline" ? UnicodeString(L"Offline") : UnicodeString(L"Online");
	}
}

Int GenOnlinePlayerCardHeaderWidth()
{
	return scaleX(CARD_WIDTH);
}

Int GenOnlineDrawPlayerCardHeader(const GenOnlinePlayerCardInfo &shown, Int left, Int top, Int width, Bool paint)
{
	GenOnlinePlayerCardInfo info = shown;
	FillCardPresence(info);
	if (s_textName == nullptr)
	{
		s_textName = newString("GOLabelRegular");
		s_textSmall = newString("GOLabelSmall");
		s_textTiny = newString("GOLabelTiny");
	}
	if (s_headerStatsUser != info.user)
	{
		s_headerStatsUser = info.user;
		GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
		if (pStats != nullptr)
		{
			pStats->findPlayerStatsByID(info.user, [](bool, PSPlayerStats) {}, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);
		}
	}
	const GenOnlinePlayerCardInfo savedInfo = s_info;
	const Bool savedGame = s_game;
	s_info = info;
	s_game = FALSE;
	const Int height = drawCardAt(left, top, paint, width, FALSE);
	s_info = savedInfo;
	s_game = savedGame;
	return height;
}

void GenOnlineShowPlayerCard(const GenOnlinePlayerCardInfo &shown, Int left, Int top, Int right, Int bottom)
{
	GenOnlinePlayerCardInfo info = shown;
	if (!GenOnlineRealtime::ShouldShowHoverCard(GenOnlineAnyPlayerMenuOpen() != FALSE, shown.user > 0))
	{
		GenOnlineHidePlayerCard();
		return;
	}
	FillCardPresence(info);
	if (info.user <= 0)
	{
		GenOnlineHidePlayerCard();
		return;
	}
	GameWindow *card = findCard();
	const Bool samePlayer = card != nullptr && !card->winIsHidden() && !s_game && !s_map && s_info.user == info.user;
	s_game = FALSE;
	s_map = FALSE;
	s_info = info;
	s_hot.lo.x = left;
	s_hot.lo.y = top;
	s_hot.hi.x = right;
	s_hot.hi.y = bottom;
	if (samePlayer)
	{
		return;
	}
	s_since = std::chrono::steady_clock::now();
	if (!openCard())
	{
		return;
	}
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (pStats != nullptr)
	{
		pStats->findPlayerStatsByID(info.user, [](bool, PSPlayerStats) {}, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);
	}
}

void GenOnlineShowGameCard(int64_t gameID, const UnicodeString &title, const UnicodeString &subtitle, const UnicodeString &detail, const Image *map,
	const std::vector<GenOnlineProfileLine> &lines, Int left, Int top, Int right, Int bottom)
{
	if (GenOnlineAnyPlayerMenuOpen())
	{
		GenOnlineHidePlayerCard();
		return;
	}
	GameWindow *card = findCard();
	const Bool sameGame = card != nullptr && !card->winIsHidden() && s_game && s_gameID == gameID;
	s_map = FALSE;
	s_game = TRUE;
	s_gameID = gameID;
	s_gameMap = map;
	s_gameDetail = detail;
	s_info = GenOnlinePlayerCardInfo();
	s_info.name = title;
	s_info.activity = subtitle;
	s_info.lines = lines;
	s_hot.lo.x = left;
	s_hot.lo.y = top;
	s_hot.hi.x = right;
	s_hot.hi.y = bottom;
	if (sameGame)
	{
		return;
	}
	s_since = std::chrono::steady_clock::now();
	openCard();
}

void GenOnlineShowMapCard(const AsciiString &mapName, Int left, Int top, Int right, Int bottom)
{
	GameWindow *card = findCard();
	const Bool shown = card != nullptr && !card->winIsHidden() && s_map;
	if (mapName.isEmpty())
	{
		// The card hides itself on its next draw, as destroying it here could unlink it while the window list is drawn.
		if (shown)
		{
			s_hot = IRegion2D();
		}
		return;
	}
	if (GenOnlineAnyPlayerMenuOpen())
	{
		GenOnlineHidePlayerCard();
		return;
	}
	s_hot.lo.x = left;
	s_hot.lo.y = top;
	s_hot.hi.x = right;
	s_hot.hi.y = bottom;
	const Bool sameMap = shown && s_mapName.compareNoCase(mapName) == 0;
	s_mapName = mapName;
	if (sameMap)
	{
		return;
	}
	// Moving from one map to the next keeps the card up, only a new hover waits the show delay.
	const Bool keepTiming = shown;
	s_game = FALSE;
	s_map = TRUE;
	s_info = GenOnlinePlayerCardInfo();
	if (!keepTiming)
	{
		s_since = std::chrono::steady_clock::now();
	}
	openCard();
}

void GenOnlineShowPlayerCardNow(const GenOnlinePlayerCardInfo &info, Int left, Int top, Int right, Int bottom)
{
	GenOnlineShowPlayerCard(info, left, top, right, bottom);
	s_since = std::chrono::steady_clock::now() - std::chrono::milliseconds(SHOW_DELAY_MS);
}

Bool GenOnlinePlayerCardShown()
{
	GameWindow *card = findCard();
	return card != nullptr && !card->winIsHidden() && std::chrono::steady_clock::now() - s_since >= std::chrono::milliseconds(SHOW_DELAY_MS);
}

void GenOnlineHidePlayerCard()
{
	GameWindow *card = findCard();
	if (card != nullptr)
	{
		TheWindowManager->winDestroy(card);
	}
	freeString(s_textName);
	freeString(s_textSmall);
	freeString(s_textTiny);
	s_info = GenOnlinePlayerCardInfo();
	s_game = FALSE;
	s_gameMap = nullptr;
	s_map = FALSE;
	s_mapName.clear();
}
