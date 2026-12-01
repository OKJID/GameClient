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
#include "GameClient/GenOnlineMenus.h"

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
#include "GameClient/Mouse.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineSocialInterface.h"

#include <algorithm>
#include <chrono>
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeStaffActions.h"

namespace
{

// 800x600 layout units.
constexpr Int CARD_WIDTH = 200;
constexpr Int CARD_GAP = 6;
// Keeps the card clear of the cursor arrow.
constexpr Int CURSOR_CLEARANCE = 12;
constexpr Int PAD = 8;
constexpr Int PERSONA = 40;
constexpr Int LINE = 13;
constexpr Int SHOW_DELAY_MS = 350;

const Color WHITE = GameMakeColor(255, 255, 255, 255);
const Color BLACK = GameMakeColor(0, 0, 0, 255);

GenOnlinePlayerCardInfo s_info;
IRegion2D s_hot = {};
std::chrono::steady_clock::time_point s_since;
DisplayString *s_textName = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;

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

// The facts the player tooltips of the online menus showed, in the order they showed them.
std::vector<GenOnlineProfileLine> statLines(const PSPlayerStats &stats)
{
	return {
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRatedGames", L"Rated games"), number(stats.elo_num_matches) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileWins", L"Wins"), number(sumOf(stats.wins)) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileLosses", L"Losses"), number(sumOf(stats.losses)) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileDisconnects", L"Disconnects"), number(sumOf(stats.discons) + sumOf(stats.desyncs)) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileWinStreak", L"Win streak"), streak(stats.winsInARow, stats.maxWinsInARow) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileLossStreak", L"Loss streak"), streak(stats.lossesInARow, stats.maxLossesInARow) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileDisconnectStreak", L"Disconnect streak"), number(stats.disconsInARow) },
		{ TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileFavouriteArmy", L"Favourite army"), favouriteArmy(stats) },
	};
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

void drawLines(const std::vector<GenOnlineProfileLine> &lines, Int left, Int right, Int &y)
{
	const Int line = scaleY(LINE);
	for (const GenOnlineProfileLine &entry : lines)
	{
		const Int valueWidth = textWidth(s_textSmall, entry.value);
		drawText(s_textSmall, entry.label, left, y, y + line, right - valueWidth - scaleX(6), muted());
		drawText(s_textSmall, entry.value, right - valueWidth, y, y + line, right, WHITE);
		y += line;
	}
}

// Draws the card at the given top left and returns its height, so the first pass can measure it off screen.
Int drawCardAt(Int left, Int top, Bool paint)
{
	const Int width = scaleX(CARD_WIDTH);
	const Int pad = scaleX(PAD);
	const Int right = left + width;
	const Int persona = scaleY(PERSONA);
	PSPlayerStats stats;
	const Bool hasStats = cachedStats(s_info.user, stats);

	Int y = top + pad + persona + scaleY(6);
	const Int statsTop = y;
	y += scaleY(28);
	std::vector<GenOnlineProfileLine> lines = hasStats ? statLines(stats) : std::vector<GenOnlineProfileLine>{ { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOLoading", L"Loading..."), UnicodeString::TheEmptyString } };
	const Int linesTop = y + scaleY(4);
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

	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 245), 1.0f, left, top, right, top + height);
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	GadgetListBoxDrawKitFrame(line, left, top, width, height);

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

	GenOnlineDrawProfileStats(hasStats ? &stats : nullptr, s_textName, s_textTiny, left, statsTop, right);
	TheWindowManager->winDrawLine(line, 1.0f, left, linesTop - scaleY(2), right, linesTop - scaleY(2));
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

void drawCard(GameWindow *window, WinInstanceData *)
{
	if (s_textName == nullptr)
	{
		return;
	}
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Bool inside = mouse->pos.x >= s_hot.lo.x && mouse->pos.x < s_hot.hi.x && mouse->pos.y >= s_hot.lo.y && mouse->pos.y < s_hot.hi.y;
	if (!inside)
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
	const Int width = scaleX(CARD_WIDTH);
	const Int height = drawCardAt(0, 0, FALSE);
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
	drawCardAt(left, top, TRUE);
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
	const Int wins = stats != nullptr ? sumOf(stats->wins) : 0;
	const Int games = stats != nullptr ? wins + sumOf(stats->losses) + sumOf(stats->discons) + sumOf(stats->desyncs) : 0;
	UnicodeString values[3] = { UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-") };
	if (stats != nullptr)
	{
		values[0].format(L"%d", stats->elo_rating);
		values[1].format(L"%d", stats->monthly_elo_rating);
		if (games > 0)
		{
			values[2].format(L"%d%%", wins * 100 / games);
		}
	}
#if defined(WORLD_SERIES_CLIENT)
	const UnicodeString labels[3] = { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRating", L"RATING"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileWeeklyRating", L"WS RATING"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileWinRate", L"WIN RATE") };
#else
	const UnicodeString labels[3] = { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRating", L"RATING"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileMonthlyRating", L"MONTHLY"), TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileWinRate", L"WIN RATE") };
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

void GenOnlineShowPlayerCard(const GenOnlinePlayerCardInfo &info, Int left, Int top, Int right, Int bottom)
{
	if (info.user <= 0)
	{
		GenOnlineHidePlayerCard();
		return;
	}
	GameWindow *card = findCard();
	const Bool samePlayer = card != nullptr && !card->winIsHidden() && s_info.user == info.user;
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
	if (card == nullptr)
	{
		card = TheWindowManager->winCreate(nullptr, WIN_STATUS_ENABLED | WIN_STATUS_NO_INPUT | WIN_STATUS_NO_FOCUS, 0, 0, scaleX(CARD_WIDTH), scaleY(PERSONA), nullptr, nullptr);
		if (card == nullptr)
		{
			return;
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
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (pStats != nullptr)
	{
		pStats->findPlayerStatsByID(info.user, [](bool, PSPlayerStats) {}, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);
	}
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
}
