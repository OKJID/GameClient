/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////
// Author: Chris Huybregts, November 2001
// Description: Lan Lobby Menu
///////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineMenus.h"
#include "GameClient/GenOnlineFeedbackDialog.h"
#include "GameClient/GenOnlineMiniProfile.h"
#include "GameClient/GenOnlineRankProgress.h"
#include "GameClient/GenOnlineMotd.h"
#include "GameClient/GenOnlineMotdImages.h"
#include "GameClient/GenOnlineUserSection.h"

#include "gamespy/peer/peer.h"

#include "Common/GameEngine.h"
#include "Common/GOUIColors.h"
#include "Common/GameSpyMiscPreferences.h"
#include "Common/CustomMatchPreferences.h"
#include "Common/GlobalData.h"
#include "Common/UserPreferences.h"
#include "Common/PlayerTemplate.h"

#include "GameClient/AnimateWindowManager.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/Image.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/GameText.h"
#include "GameClient/Shell.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/MessageBox.h"
#include "GameClient/GameWindowTransitions.h"

#include "GameNetwork/FirewallHelper.h"
#include "GameNetwork/GameSpyOverlay.h"

#include "GameNetwork/GameSpy/BuddyDefs.h"
#include "GameNetwork/GameSpy/BuddyThread.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/PeerThread.h"
#include "GameNetwork/GameSpy/PersistentStorageDefs.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GameSpy/ThreadUtils.h"
#include "GameNetwork/GameSpy/MainMenuUtils.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
static Bool isShuttingDown = FALSE;
static Bool buttonPushed = FALSE;
static const char *nextScreen = nullptr;

// window ids ------------------------------------------------------------------------------
static NameKeyType parentWOLWelcomeID = NAMEKEY_INVALID;
static NameKeyType buttonBackID = NAMEKEY_INVALID;
static NameKeyType buttonQuickMatchID = NAMEKEY_INVALID;
static NameKeyType buttonLobbyID = NAMEKEY_INVALID;
static NameKeyType buttonBuddiesID = NAMEKEY_INVALID;
static NameKeyType buttonLadderID = NAMEKEY_INVALID;
static NameKeyType buttonMyInfoID = NAMEKEY_INVALID;

static NameKeyType listboxInfoID = NAMEKEY_INVALID;
static NameKeyType buttonOptionsID = NAMEKEY_INVALID;
// Window Pointers ------------------------------------------------------------------------
static GameWindow *parentWOLWelcome = nullptr;
static GameWindow *buttonBack = nullptr;
static GameWindow *buttonQuickMatch = nullptr;
static GameWindow *buttonLobby = nullptr;
static GameWindow *buttonBuddies = nullptr;
static GameWindow *buttonLadder = nullptr;
static GameWindow *buttonMyInfo = nullptr;
static GameWindow *buttonbuttonOptions = nullptr;
static WindowLayout *welcomeLayout = nullptr;
static Bool s_welcomeOpen = FALSE;
static GameWindow *listboxInfo = nullptr;

static GameWindow *staticTextServerName = nullptr;
static GameWindow *staticTextLastUpdated = nullptr;

static GameWindow *staticTextLadderWins = nullptr;
static GameWindow *staticTextLadderLosses = nullptr;
static GameWindow *staticTextLadderRank = nullptr;
static GameWindow *staticTextLadderPoints = nullptr;
static GameWindow *staticTextLadderDisconnects = nullptr;

static GameWindow *staticTextHighscoreWins = nullptr;
static GameWindow *staticTextHighscoreLosses = nullptr;
static GameWindow *staticTextHighscoreRank = nullptr;
static GameWindow *staticTextHighscorePoints = nullptr;

static UnicodeString gServerName;
void GenOnlineUpdateServerDisplay(UnicodeString serverName)
{
	if (staticTextServerName)
	{
		GadgetStaticTextSetText(staticTextServerName, serverName);
	}
	gServerName = serverName;
}


//-------------------------------------------------------------------------------------------------
/** The rank card of the left column: the rank image, the way to the next rank, the games and the ratings. */
//-------------------------------------------------------------------------------------------------
static DisplayString *s_cardRegular = nullptr;
static DisplayString *s_cardSmall = nullptr;
static DisplayString *s_cardTiny = nullptr;
static DisplayString *s_cardLarge = nullptr;

static DisplayString *newCardString(const char *headerTemplate)
{
	DisplayString *string = TheDisplayStringManager->newDisplayString();
	if (GameFont *font = TheHeaderTemplateManager->getFontFromTemplate(headerTemplate))
		string->setFont(font);
	string->setWordWrap(0);
	return string;
}

static void freeCardStrings()
{
	DisplayString **strings[] = { &s_cardRegular, &s_cardSmall, &s_cardTiny, &s_cardLarge };
	for (DisplayString **string : strings)
	{
		if (*string != nullptr)
		{
			TheDisplayStringManager->freeDisplayString(*string);
			*string = nullptr;
		}
	}
}

static Int cardX(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getWidth(), 800);
}

static Int cardY(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getHeight(), 600);
}

static Int cardTextHeight(DisplayString *string)
{
	Int width, height;
	string->getSize(&width, &height);
	return height;
}

static void drawCardText(DisplayString *string, const UnicodeString &text, Int x, Int y, Int limit, Color color)
{
	Int width, height;
	string->setText(text);
	string->getSize(&width, &height);
	IRegion2D clip;
	clip.lo.x = x;
	clip.lo.y = y - height;
	clip.hi.x = limit;
	clip.hi.y = y + 2 * height;
	string->setClipRegion(&clip);
	string->draw(x, y, color, GameMakeColor(0, 0, 0, 255));
}

static Int sumOfGames(const PerGeneralMap &map)
{
	Int total = 0;
	for (PerGeneralMap::const_iterator it = map.begin(); it != map.end(); ++it)
		total += it->second;
	return total;
}

// A bar of the kit slider art, three pieces with end caps as wide as half the bar is high.
static void drawCardBar(Int left, Int top, Int width, Int height, const char *leftName, const char *centerName, const char *rightName)
{
	const Image *leftImage = TheMappedImageCollection->findImageByName(leftName);
	const Image *centerImage = TheMappedImageCollection->findImageByName(centerName);
	const Image *rightImage = TheMappedImageCollection->findImageByName(rightName);
	if (width <= 0 || leftImage == nullptr || centerImage == nullptr || rightImage == nullptr)
		return;
	const Int cap = (std::min)(height / 2, width / 2);
	TheWindowManager->winDrawImage(leftImage, left, top, left + cap, top + height);
	TheWindowManager->winDrawImage(centerImage, left + cap, top, left + width - cap, top + height);
	TheWindowManager->winDrawImage(rightImage, left + width - cap, top, left + width, top + height);
}

static void drawRankCard(GameWindow *window, WinInstanceData *)
{
	if (s_cardRegular == nullptr || s_cardSmall == nullptr || s_cardTiny == nullptr)
		return;

	PSPlayerStats stats;
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	const Bool hasStats = auth != nullptr && pStats != nullptr && pStats->getPlayerStatsFromCache(auth->GetUserID(), &stats) && stats.id != 0;

	Int left, top, width, height;
	window->winGetScreenPosition(&left, &top);
	window->winGetSize(&width, &height);
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	const Color muted = GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
	const Color white = GameMakeColor(255, 255, 255, 255);
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_PANEL_FILL, GameMakeColor(0, 0, 0, 126)), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(line, left, top, width, height);

	const Int padding = cardX(8);
	const Int persona = cardY(40);
	const Int gap = cardY(4);
	GenOnlineDrawPersona(hasStats ? &stats : nullptr, left + padding, top + padding, persona);

	// The rank and the way to the next one beside the persona.
	GenOnlineRankProgress progress;
	if (TheRankPointValues != nullptr)
		progress = GenOnlineRankProgressOf(hasStats ? GenOnlineCalculateRank(stats) : 0, TheRankPointValues->m_ranks, MAX_RANKS);
	AsciiString key;
	key.format("GUI:GSRank%d", progress.rank);
	const Int textLeft = left + padding + persona + cardX(8);
	const Int textRight = left + width - padding;
	Int y = top + padding;
	drawCardText(s_cardRegular, TheGameText->fetch(key), textLeft, y, textRight, white);
	y += cardTextHeight(s_cardRegular) + gap;
	const Int barHeight = (std::max)(4, cardY(6));
	const Int fillWidth = static_cast<Int>((textRight - textLeft) * progress.fraction);
	// The track is dark with a line around it, because the slider track art has the colour of a full bar at this size.
	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 255), 1.0f, textLeft, y, textRight, y + barHeight);
	TheWindowManager->winOpenRect(line, 1.0f, textLeft, y, textRight, y + barHeight);
	if (fillWidth > 0)
		drawCardBar(textLeft, y, fillWidth, barHeight, "GOSliderFillLeft", "GOSliderFillCenter", "GOSliderFillRight");
	y += barHeight + gap;
	std::wstring nextName;
	if (progress.next > 0)
	{
		key.format("GUI:GSRank%d", progress.rank + 1);
		nextName = TheGameText->fetch(key).str();
	}

	const Int wins = hasStats ? sumOfGames(stats.wins) : 0;
	const Int losses = hasStats ? sumOfGames(stats.losses) : 0;
	const Int disconnects = hasStats ? sumOfGames(stats.discons) + sumOfGames(stats.desyncs) : 0;
	UnicodeString record;
	record.format(L"%d W  %d L", wins, losses);
	if (disconnects > 0)
	{
		UnicodeString dropped;
		dropped.format(L"  %d D", disconnects);
		record.concat(dropped);
	}
	// The record sits at the right end of the progress line, and the progress text clips short of it.
	Int recordWidth, recordHeight;
	s_cardSmall->setText(record);
	s_cardSmall->getSize(&recordWidth, &recordHeight);
	const Int recordLeft = (std::max)(textLeft, textRight - recordWidth);
	drawCardText(s_cardSmall, UnicodeString(GenOnlineRankProgressText(progress, nextName).c_str()), textLeft, y, recordLeft - cardX(8), muted);
	drawCardText(s_cardSmall, record, recordLeft, y, textRight, white);
	y = (std::max)(y + recordHeight, top + padding + persona) + 2 * gap;

	// Both stat rows share three columns inside the padding, split by hairlines like the online counts.
	const Int statsLeft = left + padding;
	const Int statsRight = left + width - padding;
	TheWindowManager->winDrawLine(line, 1.0f, statsLeft, y, statsRight, y);
	y += 2 * gap;
	const Int statsTop = y;
	y = GenOnlineDrawProfileStats(hasStats ? &stats : nullptr, s_cardRegular, s_cardTiny, statsLeft, y, statsRight) + 2 * gap;

	// The second row holds the record of all games, as the first holds the ranked one.
	const Int games = wins + losses;
	UnicodeString values[3] = { UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-") };
	if (hasStats && games > 0)
	{
		values[0].format(L"%d%%", (wins * 100) / games);
		values[1].format(L"%d", games);
		values[2].format(L"%d", stats.maxWinsInARow);
	}
	const UnicodeString labels[3] = { UnicodeString(L"WIN RATE"), UnicodeString(L"GAMES"), UnicodeString(L"BEST STREAK") };
	const Int column = (statsRight - statsLeft) / 3;
	const Int labelTop = y + cardTextHeight(s_cardRegular);
	for (Int i = 0; i < 3; ++i)
	{
		const Int columnLeft = statsLeft + i * column;
		Int valueWidth, valueHeight, labelWidth, labelHeight;
		s_cardRegular->setText(values[i]);
		s_cardRegular->getSize(&valueWidth, &valueHeight);
		s_cardTiny->setText(labels[i]);
		s_cardTiny->getSize(&labelWidth, &labelHeight);
		drawCardText(s_cardRegular, values[i], columnLeft + (column - valueWidth) / 2, y, columnLeft + column, white);
		drawCardText(s_cardTiny, labels[i], columnLeft + (column - labelWidth) / 2, labelTop, columnLeft + column, muted);
	}
	const Int statsBottom = labelTop + cardTextHeight(s_cardTiny);
	for (Int i = 1; i < 3; ++i)
		TheWindowManager->winDrawLine(line, 1.0f, statsLeft + i * column, statsTop, statsLeft + i * column, statsBottom);
}

static GlobalStats s_globalStats;

// The row under the title holds the logo at its left and the online counts, which read like the stats of the rank card, in
// equal cells across the rest of the row.
static void drawCounts(GameWindow *window, WinInstanceData *)
{
	if (s_cardRegular == nullptr || s_cardTiny == nullptr)
		return;
	Int left, top, width, height;
	window->winGetScreenPosition(&left, &top);
	window->winGetSize(&width, &height);
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_PANEL_FILL, GameMakeColor(0, 0, 0, 126)), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(line, left, top, width, height);

	const Int padding = cardX(8);
	Int statsLeft = left + padding;
	const Image *logo = TheMappedImageCollection->findImageByName("GOLoadLogo");
	if (logo != nullptr && logo->getImageHeight() > 0)
	{
		const Int logoHeight = height - 2 * cardY(4);
		const Int logoWidth = logoHeight * logo->getImageWidth() / logo->getImageHeight();
		const Int logoTop = top + (height - logoHeight) / 2;
		TheWindowManager->winDrawImage(logo, statsLeft, logoTop, statsLeft + logoWidth, logoTop + logoHeight);
		statsLeft += logoWidth + padding;
	}

	constexpr Int COUNTS = 4;
	const Int counts[COUNTS] = { s_globalStats.playersOnline, s_globalStats.lobbies, s_globalStats.playersInMatch, s_globalStats.matchesToday };
	const UnicodeString labels[COUNTS] = { UnicodeString(L"ONLINE"), UnicodeString(L"LOBBIES"), UnicodeString(L"IN MATCH"), UnicodeString(L"MATCHES TODAY") };
	const Int cell = (left + width - padding - statsLeft) / COUNTS;
	for (Int i = 0; i < COUNTS; ++i)
	{
		const Int cellLeft = statsLeft + i * cell;
		GenOnlineDrawCountStat(s_cardLarge != nullptr ? s_cardLarge : s_cardRegular, s_cardTiny, counts[i], labels[i], cellLeft, top, cellLeft + cell, top + height);
		const Int rule = height / 4;
		TheWindowManager->winDrawLine(line, 1.0f, cellLeft, top + rule, cellLeft, top + height - rule);
	}
}

// A count in at most four characters: 905, 6.5k, 104k.
static UnicodeString shortCount(Int count)
{
	UnicodeString text;
	const Int tenths = (count + 50) / 100;
	if (count < 1000)
		text.format(L"%d", count);
	else if (tenths < 100)
		text.format(L"%d.%dk", tenths / 10, tenths % 10);
	else
		text.format(L"%dk", (count + 500) / 1000);
	return text;
}

// An army cell: the general's medal, the win rate over the wins and games of the day.
static void drawArmyCell(GameWindow *window, WinInstanceData *)
{
	if (s_cardRegular == nullptr || s_cardTiny == nullptr)
		return;
	Int index = -1;
	for (size_t i = 0; i < s_globalStats.matches.size() && i < s_globalStats.wins.size(); ++i)
	{
		AsciiString wndName;
		wndName.format("WOLWelcomeMenu.wnd:Percent%s", g_mapServiceIndexToPlayerTemplateString[(int)i].c_str());
		if (window->winGetWindowId() == (Int)NAMEKEY(wndName))
		{
			index = (Int)i;
			break;
		}
	}
	Int left, top, width, height;
	window->winGetScreenPosition(&left, &top);
	window->winGetSize(&width, &height);

	const Int icon = height - cardY(14);
	if (const Image *medal = window->winGetEnabledImage(1))
		TheWindowManager->winDrawImage(medal, left + cardX(4), top + (height - icon) / 2, left + cardX(4) + icon, top + (height + icon) / 2);

	const Int wins = index >= 0 ? (Int)s_globalStats.wins[index] : 0;
	const Int matches = index >= 0 ? (Int)s_globalStats.matches[index] : 0;
	UnicodeString rate(L"--");
	UnicodeString games(L"no games");
	if (matches > 0)
	{
		rate.format(L"%d%%", (wins * 100) / matches);
		games.format(L"%s / %s", shortCount(wins).str(), shortCount(matches).str());
	}
	// The strings are shared with the rank card, which leaves its own clip region on them.
	IRegion2D clip;
	clip.lo.x = left;
	clip.lo.y = top;
	clip.hi.x = left + width;
	clip.hi.y = top + height;
	s_cardRegular->setClipRegion(&clip);
	s_cardTiny->setClipRegion(&clip);
	s_cardRegular->setText(rate);
	s_cardTiny->setText(games);
	Int rateWidth, rateHeight, gamesWidth, gamesHeight;
	s_cardRegular->getSize(&rateWidth, &rateHeight);
	s_cardTiny->getSize(&gamesWidth, &gamesHeight);
	const Int textLeft = left + cardX(4) + icon + cardX(8);
	const Int textTop = top + (height - rateHeight - gamesHeight) / 2;
	const Color drop = GameMakeColor(0, 0, 0, 255);
	s_cardRegular->draw(textLeft, textTop, GameMakeColor(255, 255, 255, 255), drop);
	s_cardTiny->draw(textLeft, textTop + rateHeight, GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255)), drop);
}

static void enableControls( Bool state )
{
	if (buttonQuickMatch)
		buttonQuickMatch->winEnable(state);
	if (buttonLobby)
		buttonLobby->winEnable(state);
}

//-------------------------------------------------------------------------------------------------
/** This is called when a shutdown is complete for this menu */
//-------------------------------------------------------------------------------------------------
static void shutdownComplete( WindowLayout *layout )
{
	freeCardStrings();

	isShuttingDown = FALSE;

	// hide the layout
	layout->hide( TRUE );

	// our shutdown is complete
	TheShell->shutdownComplete( layout, (nextScreen != nullptr) );

	if (nextScreen != nullptr)
	{
		TheShell->push(nextScreen);
	}

	nextScreen = nullptr;

}

//-------------------------------------------------------------------------------------------------
/** Handle Num Players Online data */
//-------------------------------------------------------------------------------------------------

static Int s_shownMOTDRevision = -1;

static void updateNumPlayersOnline()
{
	s_shownMOTDRevision = GenOnlineServicesManager::GetInstance() == nullptr ? -1 : GenOnlineServicesManager::GetInstance()->GetMOTDRevision();
	if (listboxInfo)
	{
		GadgetListBoxReset(listboxInfo);
		AsciiString motd = GenOnlineServicesManager::GetInstance() == nullptr ? AsciiString() : AsciiString(GenOnlineServicesManager::GetInstance()->GetMOTD().c_str());
		std::vector<GenOnlineMotdRow> rows;
		GenOnlineMotdRows(motd, GameSpyColor[GSCOLOR_MOTD], rows);
		std::vector<std::string> imageIds;
		for (const GenOnlineMotdRow &row : rows)
		{
			GadgetListBoxAddEntryText(listboxInfo, row.text, row.color, -1, -1);
			if (!row.imageId.isEmpty())
				imageIds.push_back(row.imageId.str());
		}

		GenOnlineMotdImages::Prune(imageIds);
		const Int revision = s_shownMOTDRevision;
		for (size_t i = 0; i < rows.size(); ++i)
		{
			if (rows[i].imageId.isEmpty())
				continue;
			const Int rowIndex = (Int)i;
			GenOnlineMotdImages::Request(rows[i].imageId.str(), [revision, rowIndex](const Image *image, Int width, Int height)
				{
					// The row only belongs to the image while the same message shows in the open screen.
					if (!s_welcomeOpen || listboxInfo == nullptr || s_shownMOTDRevision != revision || rowIndex >= GadgetListBoxGetNumEntries(listboxInfo))
						return;
					Int fitWidth, fitHeight;
					GenOnlineMotdImages::FitWidth(width, height, GadgetListBoxGetColumnWidth(listboxInfo, 0) - 2, fitWidth, fitHeight);
					GadgetListBoxAddEntryImage(listboxInfo, image, rowIndex, 0, fitHeight, fitWidth);
				});
		}
	}
}

//-------------------------------------------------------------------------------------------------
/** Handle Overall Stats data */
//-------------------------------------------------------------------------------------------------
static std::map<AsciiString,float> s_winStats;
static float s_totalWinPercent = 0;




static void updateOverallStats()
{
	GenOnlineStatsInterface* pStatsInterface = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (pStatsInterface == nullptr)
	{
		return;
	}

	pStatsInterface->GetGlobalStats([=](GlobalStats stats)
		{
			// The army cells and the counts draw from these every frame.
			s_globalStats = stats;
		});

	return;
	UnicodeString percStr;
	AsciiString wndName;
	GameWindow* pWin;

	if( s_totalWinPercent <= 0 )
		s_totalWinPercent = 1;  //prevent divide by zero

	std::map<AsciiString,float>::iterator it;
	for( it = s_winStats.begin();  it != s_winStats.end();  ++it )
	{
		int percent = REAL_TO_INT(100.0f * (it->second / s_totalWinPercent));
		percStr.format( TheGameText->fetch("GUI:WinPercent"), percent );
		wndName.format( "WOLWelcomeMenu.wnd:Percent%s", it->first.str() );
		pWin = TheWindowManager->winGetWindowFromId( nullptr, NAMEKEY(wndName) );
		GadgetCheckBoxSetText( pWin, percStr );
//x		DEBUG_LOG(("Initialized win percent: %s -> %s %f=%s", wndName.str(), it->first.str(), it->second, percStr.str() ));
	}
}


//-------------------------------------------------------------------------------------------------
/** Handle player stats */
//-------------------------------------------------------------------------------------------------

void GenOnlineUpdateLocalPlayerStats()
{
	GameWindow *welcomeParent = TheWindowManager->winGetWindowFromId( nullptr, NAMEKEY("WOLWelcomeMenu.wnd:WOLWelcomeMenuParent") );

	if (welcomeParent)
	{
		GenOnlinePopulatePlayerInfoWindows( "WOLWelcomeMenu.wnd" );
	}
	else
	{
		GenOnlinePopulatePlayerInfoWindows( "WOLQuickMatchMenu.wnd" );
	}
}

static Bool raiseMessageBoxes = FALSE;
//-------------------------------------------------------------------------------------------------
/** Initialize the WOL Welcome Menu */
//-------------------------------------------------------------------------------------------------
void GenOnlineWelcomeMenuInit( WindowLayout *layout, void *userData )
{
	updateNumPlayersOnline();

	nextScreen = nullptr;
	buttonPushed = FALSE;
	isShuttingDown = FALSE;
	s_welcomeOpen = TRUE;

	welcomeLayout = layout;

	//TheWOL->reset();

	parentWOLWelcomeID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:WOLWelcomeMenuParent" );
	buttonBackID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonBack" );
	parentWOLWelcome = TheWindowManager->winGetWindowFromId( nullptr, parentWOLWelcomeID );
	buttonBack = TheWindowManager->winGetWindowFromId( nullptr,  buttonBackID);
	buttonOptionsID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonOptions" );
	buttonbuttonOptions = TheWindowManager->winGetWindowFromId( nullptr,  buttonOptionsID);
	listboxInfoID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:InfoListbox" );

	listboxInfo = TheWindowManager->winGetWindowFromId( nullptr,  listboxInfoID);

	staticTextServerName = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextServerName" ));
	staticTextLastUpdated = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLastUpdated" ));

	staticTextLadderWins = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderWins" ));
	staticTextLadderLosses = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderLosses" ));
	staticTextLadderPoints = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderPoints" ));
	staticTextLadderRank = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderRank" ));
	staticTextLadderDisconnects = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextDisconnects" ));

	staticTextHighscoreWins = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscoreWins" ));
	staticTextHighscoreLosses = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscoreLosses" ));
	staticTextHighscorePoints = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscorePoints" ));
	staticTextHighscoreRank = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscoreRank" ));

	if (staticTextServerName)
	{
		GadgetStaticTextSetText(staticTextServerName, gServerName);
	}

	GameWindow *staticTextTitle = TheWindowManager->winGetWindowFromId(parentWOLWelcome, NAMEKEY("WOLWelcomeMenu.wnd:StaticTextTitle"));

	if (staticTextTitle)
	{
		UnicodeString title;

		GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
		if (pAuthInterface != nullptr)
		{
			title.format(L"Welcome back, %s", pAuthInterface->GetDisplayNameW().c_str());
			GadgetStaticTextSetText(staticTextTitle, title);
		}
	}

	if (GameWindow *staticTextCommunity = TheWindowManager->winGetWindowFromId(parentWOLWelcome, NAMEKEY("WOLWelcomeMenu.wnd:StaticTextCommunity")))
	{
		GadgetStaticTextSetText(staticTextCommunity, UnicodeString(L"Today by army"));
	}

	freeCardStrings();
	s_cardRegular = newCardString("GOLabelRegular");
	s_cardSmall = newCardString("GOLabelSmall");
	s_cardTiny = newCardString("GOLabelTiny");
	s_cardLarge = newCardString("GOArial14Template");
	for (const auto &army : g_mapServiceIndexToPlayerTemplateString)
	{
		AsciiString wndName;
		wndName.format("WOLWelcomeMenu.wnd:Percent%s", army.second.c_str());
		if (GameWindow *cell = TheWindowManager->winGetWindowFromId(parentWOLWelcome, NAMEKEY(wndName)))
			cell->winSetDrawFunc(drawArmyCell);
	}
	if (GameWindow *card = TheWindowManager->winGetWindowFromId(parentWOLWelcome, NAMEKEY("WOLWelcomeMenu.wnd:RankCard")))
		card->winSetDrawFunc(drawRankCard);
	if (GameWindow *countsWindow = TheWindowManager->winGetWindowFromId(parentWOLWelcome, NAMEKEY("WOLWelcomeMenu.wnd:StaticTextNumPlayersOnline")))
		countsWindow->winSetDrawFunc(drawCounts);
	GenOnlineAuthInterface *cardAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineStatsInterface *cardStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (cardAuth != nullptr && cardStats != nullptr)
		cardStats->findPlayerStatsByID(cardAuth->GetUserID(), [](bool, PSPlayerStats) {}, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);

	// Clear some defaults


	//DEBUG_ASSERTCRASH(listboxInfo, ("No control found!"));

	buttonQuickMatchID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonQuickMatch" );
	buttonQuickMatch = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonQuickMatchID );

	buttonLobbyID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonCustomMatch" );
	buttonLobby = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonLobbyID );

	buttonBuddiesID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonBuddies" );
	buttonBuddies = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonBuddiesID );

	buttonMyInfoID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonMyInfo" );
	buttonMyInfo = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonMyInfoID );

	buttonLadderID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonLadder" );
	buttonLadder = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonLadderID );

	// Show Menu
	layout->hide( FALSE );

	// Set Keyboard to Main Parent
	TheWindowManager->winSetFocus( parentWOLWelcome );


	enableControls( true );
	TheShell->showShellMap(TRUE);


	updateNumPlayersOnline();
	updateOverallStats();
	GenOnlineUpdateLocalPlayerStats();

	raiseMessageBoxes = TRUE;
	TheTransitionHandler->setGroup("WOLWelcomeMenuFade");

	GenOnlineUserSectionShow(parentWOLWelcome);

    // Update the communicator button anytime we get notifications
    GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
    if (pSocialInterface != nullptr)
    {
        // notifiactions callback
        pSocialInterface->RegisterForCallback_OnNumberGlobalNotificationsChanged([](int numNotifications)
            {
                GameWindow* button = TheWindowManager->winGetWindowFromId(nullptr, buttonBuddiesID);
                if (button != nullptr)
                {
                    UnicodeString buttonText;
                    if (numNotifications > 0)
                    {
                        buttonText.format(L"%s [%d]", TheGameText->fetch("GUI:Buddies").str(), numNotifications);
                    }
                    else
                    {
                        buttonText.format(L"%s", TheGameText->fetch("GUI:Buddies").str());
                    }
					button->winSetText(buttonText);
                }
            });

        // And also initialize it
        if (buttonBuddies != nullptr && pSocialInterface->GetNumTotalNotifications() > 0)
        {
            UnicodeString buttonText;
            buttonText.format(L"%s [%d]", TheGameText->fetch("GUI:Buddies").str(), pSocialInterface->GetNumTotalNotifications());
            buttonBuddies->winSetText(buttonText);
        }
    }
}

//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu shutdown method */
//-------------------------------------------------------------------------------------------------
// A lobby invite opens the game list from the welcome screen as its Custom Match button does.
Bool GenOnlineWelcomeMenuOpenLobby()
{
	if (!s_welcomeOpen || isShuttingDown || buttonPushed)
	{
		return FALSE;
	}
	buttonPushed = TRUE;
	nextScreen = "Menus/GenOnlineCustomLobby.wnd";
	TheShell->pop();
	return TRUE;
}

void GenOnlineWelcomeMenuShutdown( WindowLayout *layout, void *userData )
{
	s_welcomeOpen = FALSE;
	GenOnlineUserSectionHide();
	listboxInfo = nullptr;
	buttonBuddies = nullptr;

	GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocialInterface != nullptr)
	{
		pSocialInterface->RegisterForCallback_OnNumberGlobalNotificationsChanged(nullptr);
	}

	delete TheFirewallHelper;
	TheFirewallHelper = nullptr;

	isShuttingDown = TRUE;

	// if we are shutting down for an immediate pop, skip the animations
	Bool popImmediate = *(Bool *)userData;
	if( popImmediate )
	{

		shutdownComplete( layout );
		return;

	}

	TheShell->reverseAnimatewindow();
	TheTransitionHandler->reverse("WOLWelcomeMenuFade");


	RaiseGSMessageBox();
}


//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu update method */
//-------------------------------------------------------------------------------------------------
void GenOnlineWelcomeMenuUpdate( WindowLayout * layout, void *userData)
{
	// We'll only be successful if we've requested to
	if(isShuttingDown && TheShell->isAnimFinished() && TheTransitionHandler->isFinished())
		shutdownComplete(layout);

	// The bottom row has a free place between Lobby and the main menu button.
	GenOnlineUpdateMenuFeedbackButton(buttonQuickMatch, buttonBack, 2, 3);

	if (raiseMessageBoxes)
	{
		RaiseGSMessageBox();
		raiseMessageBoxes = FALSE;
	}

	// TODO_GENONLINE: We do this in multiple UIs, we should actually just do it in one place and send an event to every other screen
	if (GenOnlineServicesManager::GetInstance() != nullptr && GenOnlineServicesManager::GetInstance()->IsPendingFullTeardown())
	{
		GenOnlineServicesManager::GetInstance()->ConsumePendingFullTeardown();

		buttonPushed = TRUE;

		TheShell->pop();

		// Killing the websocket connection logs out, so no logout call is needed.
		TearDownGenOnline();
	}

	GenOnlineHandleBuddyResponses();

	// A MotdUpdate of the service replaces the message while the screen shows.
	if (s_welcomeOpen && GenOnlineServicesManager::GetInstance() != nullptr && GenOnlineServicesManager::GetInstance()->GetMOTDRevision() != s_shownMOTDRevision)
	{
		updateNumPlayersOnline();
	}
}

//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType GenOnlineWelcomeMenuInput( GameWindow *window, UnsignedInt msg,
																			 WindowMsgData mData1, WindowMsgData mData2 )
{
	switch( msg )
	{

		// --------------------------------------------------------------------------------------------
		case GWM_CHAR:
		{
			UnsignedByte key = mData1;
			UnsignedByte state = mData2;
			if (buttonPushed)
				break;

			switch( key )
			{

				// ----------------------------------------------------------------------------------------
				case KEY_ESC:
				{

					//
					// send a simulated selected event to the parent window of the
					// back/exit button
					//
					if( BitIsSet( state, KEY_STATE_UP ) )
					{
						TheWindowManager->winSendSystemMsg( window, GBM_SELECTED,
																							(WindowMsgData)buttonBack, buttonBackID );

					}

					// don't let key fall through anywhere else
					return MSG_HANDLED;

				}

			}

		}

	}

	return MSG_IGNORED;
}

//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu window system callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType GenOnlineWelcomeMenuSystem( GameWindow *window, UnsignedInt msg,
														 WindowMsgData mData1, WindowMsgData mData2 )
{
	UnicodeString txtInput;

	switch( msg )
	{


		case GWM_CREATE:
			{

				break;
			}

		case GWM_DESTROY:
			{
				break;
			}

		case GWM_INPUT_FOCUS:
			{
				// if we're givin the opportunity to take the keyboard focus we must say we want it
				if( mData1 == TRUE )
					*(Bool *)mData2 = TRUE;

				return MSG_HANDLED;
			}

		case GBM_SELECTED:
			{
				if (buttonPushed)
					break;

				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();
				// Send feedback sits in a free place of the bottom row and opens the feedback screen.
				if (GenOnlineIsMenuFeedbackButton(control))
				{
					GenOnlineOpenFeedbackDialog();
					break;
				}

				if ( controlID == buttonBackID )
				{
					//DEBUG_ASSERTCRASH(TheGameSpyChat->getPeer(), ("No GameSpy Peer object!"));
					//TheGameSpyChat->disconnectFromChat();

					// Killing the websocket connection logs out, so no logout call is needed.
					// The teardown runs here once, because a pending one makes the update callback pop this screen again and restart its exit animation.
					GenOnlineServicesManager::RequestFullTeardown(EGOTearDownReason::USER_REQUESTED_SILENT);
					GenOnlineServicesManager::GetInstance()->ConsumePendingFullTeardown();

					DEBUG_LOG(("Tearing down GenOnline from WOLWelcomeMenuSystem(GBM_SELECTED)\n"));

					buttonPushed = TRUE;

					TheShell->pop();
					TearDownGenOnline();

					/// @todo: log out instead of disconnecting
					//TheWOL->addCommand( WOL::WOLCOMMAND_LOGOUT );
					/**
					closeAllOverlays();
					TheShell->pop();
					delete TheWOL;
					TheWOL = nullptr;
					delete TheWOLGame;
					TheWOLGame = nullptr;
					**/

				}
				else if (controlID == buttonOptionsID)
				{
					GameSpyOpenOverlay( GSOVERLAY_OPTIONS );
				}
				else if (controlID == buttonQuickMatchID)
				{
					GameSpyMiscPreferences mPref;
					if ((TheDisplay->getWidth() != 800 || TheDisplay->getHeight() != 600) && mPref.getQuickMatchResLocked())
					{
						GSMessageBoxOk(TheGameText->fetch("GUI:GSErrorTitle"), TheGameText->fetch("GUI:QuickMatch800x600"));
					}
					else
					{
						buttonPushed = TRUE;
						nextScreen = "Menus/GenOnlineQuickMatchMenu.wnd";
						TheShell->pop();
					}
				}
				else if (controlID == buttonMyInfoID )
				{
					// TODO_GENONLINE: This needs work for unicode once we support this
					GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
					if (pAuthInterface != nullptr)
					{
						GenOnlineSetLookAtPlayer(pAuthInterface->GetUserID(), UnicodeString(pAuthInterface->GetDisplayNameW().c_str()));
						GameSpyToggleOverlay(GSOVERLAY_PLAYERINFO);
					}
				}
				else if (controlID == buttonLobbyID)
				{
					//TheGameSpyChat->clearGroupRoomList();
					//peerListGroupRooms(TheGameSpyChat->getPeer(), ListGroupRoomsCallback, nullptr, PEERTrue);

					buttonPushed = TRUE;
					nextScreen = "Menus/GenOnlineCustomLobby.wnd";
					TheShell->pop();


				}
				else if (controlID == buttonBuddiesID)
				{
					GameSpyToggleOverlay( GSOVERLAY_BUDDY );
				}
				else if (controlID == buttonLadderID)
				{
					TheShell->push("Menus/WOLLadderScreen.wnd");
				}
				break;
			}

		case GEM_EDIT_DONE:
			{
				break;
			}
		default:
			return MSG_IGNORED;

	}

	return MSG_HANDLED;
}
