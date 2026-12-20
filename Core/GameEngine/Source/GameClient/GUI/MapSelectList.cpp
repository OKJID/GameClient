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

// FILE: MapSelectList.cpp ////////////////////////////////////////////////////////////////////////
// GenOnline @feature arcticdolphin 08/11/2026 Search, filters and favourites for the map select popups.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/GameState.h"
#include "Common/GOUIColors.h"
#include "Common/GlobalData.h"
#include "Common/NameKeyGenerator.h"
#include "Common/SkirmishBattleHonors.h"
#include "Common/UserPreferences.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetRadioButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/Mouse.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/Image.h"
#include "GameClient/MapPreviewIcons.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/MapSelectList.h"
#include "GameClient/MapUtil.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GUIUtil.h"

#include <wctype.h>

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
static MapSelectList *s_activeList = nullptr;
static GameWinInputFunc s_listboxInput = nullptr;
static GameWinDrawFunc s_listboxDraw = nullptr;

static const char *const s_sourceWindowNames[MAP_SOURCE_COUNT] =
{
	"ButtonTabMapsAll",
	"ButtonTabMapsOfficial",
	"ButtonTabMapsUser",
	"ButtonTabMapsFavourites",
	"ButtonTabMapsQuickMatch"
};

// GenOnline @feature arcticdolphin 22/11/2026 Sorting header buttons over the name, players and size columns, in MapSelectSortColumn order.
struct MapSelectHeader
{
	const char *m_window;
	const char *m_label;
	const WideChar *m_text;
};
static const MapSelectHeader s_headers[MAP_SORT_COUNT] =
{
	{ "ButtonHeaderPlayers", "GUI:GOHeaderPlayers", L"Players" },
	{ "ButtonHeaderMap", "GUI:GOHeaderName", L"Name" },
	{ "ButtonHeaderSize", "GUI:GOHeaderSize", L"Size" },
};

// A playlist answer that arrives after its list closed or reopened is dropped.
static UnsignedInt s_listGeneration = 0;

// GenOnline @feature arcticdolphin 09/11/2026 Map names and details take the text and muted colours of the GO UI colour table.
static Color nameColor()
{
	return GOUIColor(GOUICOLOR_TEXT, GameMakeColor(255, 255, 255, 255));
}

static Color detailColor()
{
	return GOUIColor(GOUICOLOR_MUTED, GameMakeColor(192, 192, 192, 255));
}

// GenOnline @feature arcticdolphin 08/11/2026 Legend row under the preview with the token icon and count of each category.
struct MapLegendItem
{
	const Image *m_image;
	DisplayString *m_count;
};
// GenOnline @feature arcticdolphin 11/12/2026 Each legend window keeps its own map, so the map select and the setup under it show their own.
// shortcut: a fixed number of legend windows, the oldest is reused, raise it when more legends can show at once.
struct MapLegendSlot
{
	GameWindow *m_window;
	std::vector<MapLegendItem> m_items;
	DisplayString *m_name; ///< map name over the icons, nullptr when the legend has no name line
};
static MapLegendSlot s_legendSlots[4];
static Int s_nextLegendSlot = 0;

// GenOnline @feature arcticdolphin 08/11/2026 Map count drawn right aligned on the inner right edge of the dialog.
static DisplayString *s_countString = nullptr;

// GenOnline @feature arcticdolphin 26/11/2026 An empty list says why it is empty in the middle of the list.
static DisplayString *s_emptyString = nullptr;
// An empty list caused by the search offers to clear it below the reason.
static DisplayString *s_clearSearchString = nullptr;
static IRegion2D s_clearSearchRect = { { 0, 0 }, { 0, 0 } };

MapSelectFilter::MapSelectFilter()
	: m_numPlayers(0)
	, m_source(MAP_SOURCE_ALL)
	, m_sortColumn(MAP_SORT_PLAYERS)
	, m_sortDescending(FALSE)
{
}

MapSelectOptions::MapSelectOptions()
	: m_includeSoloUserMaps(FALSE)
	, m_showMedals(FALSE)
	, m_officialOnly(FALSE)
	, m_maxPlayers(GENONLINE_RETAIL_SLOTS)
{
}

MapSelectSize getMapSizeClass( const MapMetaData &mapData )
{
	const Real width = mapData.m_extent.hi.x - mapData.m_extent.lo.x;
	const Real height = mapData.m_extent.hi.y - mapData.m_extent.lo.y;
	const Real extent = std::max(width, height);
	if (extent < MAP_SIZE_MEDIUM_MIN_EXTENT)
		return MAP_SIZE_SMALL;
	if (extent < MAP_SIZE_LARGE_MIN_EXTENT)
		return MAP_SIZE_MEDIUM;
	return MAP_SIZE_LARGE;
}

AsciiString getMapFavouriteKey( const AsciiString &mapPath )
{
	AsciiString key = TheGameState ? TheGameState->realMapPathToPortableMapPath(mapPath) : mapPath;
	key.toLower();
	return key;
}

Bool isMapFavourite( const AsciiString &mapPath )
{
	return GenOnlineServicesManager::Settings.Maps_IsFavourite(std::string(getMapFavouriteKey(mapPath).str()));
}

void setMapFavourite( const AsciiString &mapPath, Bool favourite )
{
	GenOnlineServicesManager::Settings.Maps_SetFavourite(std::string(getMapFavouriteKey(mapPath).str()), favourite != FALSE);
}

static GameWindow *findLayoutWindow( const char *layoutName, const char *windowName )
{
	AsciiString fullName;
	fullName.format("%s:%s", layoutName, windowName);
	return TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey(fullName));
}

Bool isRetailMapSelectLayout( const char *layoutName )
{
	return findLayoutWindow(layoutName, "ListboxMap") != nullptr && findLayoutWindow(layoutName, "TextEntryMapSearch") == nullptr;
}

// The LAN menu shows the rows again after the map select windows are gone, so the hiding is remembered.
static Bool s_setupRowsHidden = FALSE;

void showSetupRowsBehindRetailMapSelect( Bool show, const char *mapSelectLayout, const char *setupLayout, const char *setupParent )
{
	const Bool rowsChange = show ? s_setupRowsHidden : isRetailMapSelectLayout(mapSelectLayout);
	s_setupRowsHidden = !show && rowsChange;
	if (!rowsChange)
		return;

	static const char *rowGadgets[] =
		{ "StaticTextTeam", "StaticTextFaction", "StaticTextColor", "TextEntryMapDisplay", "ButtonSelectMap", "ButtonStart", nullptr };
	static const char *perPlayerRowGadgets[] = { "ComboBoxTeam", "ComboBoxColor", "ComboBoxPlayerTemplate", nullptr };
	ShowUnderlyingGUIElements(show, setupLayout, setupParent, rowGadgets, perPlayerRowGadgets);
}

static UnicodeString lowered( const UnicodeString &text )
{
	UnicodeString out;
	for (Int i = 0; i < text.getLength(); ++i)
	{
		out.concat((WideChar)towlower(text.getCharAt(i)));
	}
	return out;
}

static UnicodeString mapFileName( const AsciiString &path )
{
	const char *leaf = strrchr(path.str(), '\\');
	UnicodeString name;
	name.translate(AsciiString(leaf ? leaf + 1 : path.str()));
	return name;
}

static UnicodeString sizeClassText( MapSelectSize size )
{
	switch (size)
	{
		case MAP_SIZE_SMALL:
			return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapSizeSmall", L"Small");
		case MAP_SIZE_MEDIUM:
			return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapSizeMedium", L"Medium");
		default:
			return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapSizeLarge", L"Large");
	}
}

static MapLegendSlot *findLegendSlot( GameWindow *window )
{
	for (Int i = 0; i < ARRAY_SIZE(s_legendSlots); ++i)
	{
		if (s_legendSlots[i].m_window == window)
			return &s_legendSlots[i];
	}
	return nullptr;
}

static void clearLegendSlot( MapLegendSlot &slot )
{
	for (size_t i = 0; i < slot.m_items.size(); ++i)
	{
		if (slot.m_items[i].m_count != nullptr)
			TheDisplayStringManager->freeDisplayString(slot.m_items[i].m_count);
	}
	slot.m_items.clear();
	if (slot.m_name != nullptr)
		TheDisplayStringManager->freeDisplayString(slot.m_name);
	slot.m_name = nullptr;
}

// Draws the legend row centred in the window: icons as tall as the row, each followed by its count, under the map name when it has one.
static void drawMapLegend( GameWindow *window, WinInstanceData *instData )
{
	const MapLegendSlot *slot = findLegendSlot(window);
	if (slot == nullptr)
		return;

	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Color textColor = window->winGetEnabledTextColor();
	const Color dropColor = window->winGetEnabledTextBorderColor();

	// the map name sits under the icons, as on the setup screens
	if (slot->m_name != nullptr)
	{
		Int nameWidth = 0;
		Int nameHeight = 0;
		slot->m_name->getSize(&nameWidth, &nameHeight);
		slot->m_name->draw(nameWidth < width ? x + (width - nameWidth) / 2 : x, y + height - nameHeight, textColor, dropColor);
		height -= nameHeight + 2;
	}

	const Int count = (Int)slot->m_items.size();
	if (count == 0 || height <= 0)
		return;
	const Int iconSize = height;
	Int textGap = height / 6 > 2 ? height / 6 : 2;
	Int itemGap = height / 2 > 4 ? height / 2 : 4;

	Int i;
	Int contentWidth = 0;
	for (i = 0; i < count; ++i)
	{
		Int textWidth = 0;
		Int textHeight = 0;
		slot->m_items[i].m_count->getSize(&textWidth, &textHeight);
		contentWidth += iconSize + textWidth;
	}

	// too wide: drop the spacing between items, then between icon and count, then clip
	if (contentWidth + count * textGap + (count - 1) * itemGap > width)
		itemGap = 0;
	if (contentWidth + count * textGap > width)
		textGap = 0;
	const Int rowWidth = contentWidth + count * textGap + (count - 1) * itemGap;

	const Int right = x + width;
	Int cursor = rowWidth < width ? x + (width - rowWidth) / 2 : x;

	for (i = 0; i < count; ++i)
	{
		Int textWidth = 0;
		Int textHeight = 0;
		slot->m_items[i].m_count->getSize(&textWidth, &textHeight);
		if (cursor + iconSize + textGap + textWidth > right)
			break;

		if (slot->m_items[i].m_image != nullptr)
			TheDisplay->drawImage(slot->m_items[i].m_image, cursor, y, cursor + iconSize, y + iconSize);
		cursor += iconSize + textGap;

		slot->m_items[i].m_count->draw(cursor, y + (height - textHeight) / 2, textColor, dropColor);
		cursor += textWidth + itemGap;
	}
}

void GenOnlineMapLegendSet( GameWindow *legend, const AsciiString &mapPath, Bool withName )
{
	if (legend == nullptr)
		return;
	MapLegendSlot *slot = findLegendSlot(legend);
	if (slot == nullptr)
	{
		slot = &s_legendSlots[s_nextLegendSlot];
		s_nextLegendSlot = (s_nextLegendSlot + 1) % ARRAY_SIZE(s_legendSlots);
		clearLegendSlot(*slot);
		slot->m_window = legend;
	}
	clearLegendSlot(*slot);
	GadgetStaticTextSetText(legend, UnicodeString::TheEmptyString);
	legend->winSetDrawFunc(drawMapLegend);
	if (mapPath.isEmpty())
		return;

	// the name and the counts take the font of the map name of the setup screens
	GameFont *textFont = TheHeaderTemplateManager->getFontFromTemplate("GOLabelRegular");
	if (textFont == nullptr)
		textFont = legend->winGetFont();

	const MapMetaData *mapData = TheMapCache->findMap(mapPath);
	if (withName && mapData != nullptr)
	{
		slot->m_name = TheDisplayStringManager->newDisplayString();
		if (slot->m_name != nullptr)
		{
			slot->m_name->setFont(textFont);
			slot->m_name->setText(mapData->m_displayName);
		}
	}

	// the per-type names stay in the preview marker tooltips
	MapPreviewLegend entries;
	if (!getMapPreviewLegend(mapPath, entries))
		return;
	for (size_t i = 0; i < entries.size(); ++i)
	{
		MapLegendItem item;
		item.m_image = entries[i].m_image;
		item.m_count = TheDisplayStringManager->newDisplayString();
		if (item.m_count == nullptr)
			continue;
		UnicodeString countText;
		countText.format(L"%d", entries[i].m_count);
		item.m_count->setFont(textFont);
		item.m_count->setText(countText);
		slot->m_items.push_back(item);
	}
}

static GameWindow *findNamedWindow( GameWindow *window, const char *suffix )
{
	for (; window != nullptr; window = window->winGetNext())
	{
		if (window->winGetInstanceData()->m_decoratedNameString.endsWith(suffix))
			return window;
		GameWindow *child = findNamedWindow(window->winGetChild(), suffix);
		if (child != nullptr)
			return child;
	}
	return nullptr;
}

void GenOnlineMapLegendShowForPreview( GameWindow *mapWindow, const AsciiString &mapPath )
{
	if (mapWindow == nullptr)
		return;
	GameWindow *root = mapWindow;
	while (root->winGetParent() != nullptr)
		root = root->winGetParent();
	GenOnlineMapLegendSet(findNamedWindow(root->winGetChild(), ":StaticTextMapSymbols"), mapPath, FALSE);
}

static void clearCountString()
{
	if (s_countString != nullptr)
		TheDisplayStringManager->freeDisplayString(s_countString);
	s_countString = nullptr;
}

// Static text has no right alignment, so the count draws its own text against the right edge of the window.
static void drawMapCount( GameWindow *window, WinInstanceData *instData )
{
	if (s_countString == nullptr)
		return;

	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);

	Int textWidth = 0;
	Int textHeight = 0;
	s_countString->getSize(&textWidth, &textHeight);
	const Int left = textWidth < width ? x + width - textWidth : x;
	s_countString->draw(left, y + (height - textHeight) / 2, window->winGetEnabledTextColor(), window->winGetEnabledTextBorderColor());
}

static void clearEmptyString()
{
	if (s_emptyString != nullptr)
		TheDisplayStringManager->freeDisplayString(s_emptyString);
	s_emptyString = nullptr;
	if (s_clearSearchString != nullptr)
		TheDisplayStringManager->freeDisplayString(s_clearSearchString);
	s_clearSearchString = nullptr;
}

static Bool clearSearchHit( Int mouseX, Int mouseY )
{
	return s_clearSearchString != nullptr && mouseX >= s_clearSearchRect.lo.x && mouseX < s_clearSearchRect.hi.x
		&& mouseY >= s_clearSearchRect.lo.y && mouseY < s_clearSearchRect.hi.y;
}

static void drawMapSelectContentSides( GameWindow *listbox );

// The list draws as usual and an empty list adds its reason, wrapped and centred in the muted colour.
static void drawMapSelectListbox( GameWindow *window, WinInstanceData *instData )
{
	if (s_listboxDraw != nullptr)
		s_listboxDraw(window, instData);
	drawMapSelectContentSides(window);

	if (s_emptyString == nullptr || s_activeList == nullptr || s_activeList->getListbox() != window || GadgetListBoxGetNumEntries(window) > 0)
		return;

	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Int inset = GameWindowManager::winScaleLayoutSize(TEXT_X_OFFSET) * 2;
	if (s_emptyString->getFont() != window->winGetFont())
		s_emptyString->setFont(window->winGetFont());
	s_emptyString->setWordWrap(std::max(1, width - inset * 2));
	s_emptyString->setWordWrapCentered(TRUE);
	Int textWidth = 0;
	Int textHeight = 0;
	s_emptyString->getSize(&textWidth, &textHeight);
	Int linkHeight = 0;
	if (s_clearSearchString != nullptr)
	{
		if (s_clearSearchString->getFont() != window->winGetFont())
			s_clearSearchString->setFont(window->winGetFont());
		Int linkWidth = 0;
		s_clearSearchString->getSize(&linkWidth, &linkHeight);
		const Int linkY = y + (height - textHeight - linkHeight) / 2 + textHeight + linkHeight / 2;
		s_clearSearchRect.lo.x = x + (width - linkWidth) / 2;
		s_clearSearchRect.lo.y = linkY;
		s_clearSearchRect.hi.x = s_clearSearchRect.lo.x + linkWidth;
		s_clearSearchRect.hi.y = linkY + linkHeight;
		const MouseIO *mouse = TheMouse->getMouseStatus();
		s_clearSearchString->draw(s_clearSearchRect.lo.x, linkY, GenOnlineKitTextColor(clearSearchHit(mouse->pos.x, mouse->pos.y)), GameMakeColor(0, 0, 0, 255));
		linkHeight += linkHeight / 2;
	}
	s_emptyString->draw(x + (width - textWidth) / 2, y + (height - textHeight - linkHeight) / 2, detailColor(), GameMakeColor(0, 0, 0, 255));
}

// The source tabs and the list share one content frame, so the rows between them keep the outer lines of the list.
static void drawMapSelectContentSides( GameWindow *listbox )
{
	if (s_activeList == nullptr)
		return;
	Int x, y, width, height;
	listbox->winGetScreenPosition(&x, &y);
	listbox->winGetSize(&width, &height);
	const Int top = s_activeList->getContentTop();
	if (top < y)
		GadgetListBoxDrawKitLines(x, top, width, y - top, TRUE, FALSE, TRUE, FALSE);
}

struct MapSelectRowSort
{
	struct Entry
	{
		AsciiString m_path;
		UnicodeString m_name;
		Int m_numPlayers;
		Real m_extent;
		Bool m_favourite;
	};

	MapSelectRowSort( MapSelectSortColumn column, Bool descending ) : m_column(column), m_descending(descending) {}

	// The chosen column decides in the chosen direction, ties fall back to the name ascending and then the path so the order never depends on the cache.
	bool operator()( const Entry &a, const Entry &b ) const
	{
		Int order = 0;
		switch (m_column)
		{
			case MAP_SORT_PLAYERS:
				order = a.m_numPlayers - b.m_numPlayers;
				break;
			case MAP_SORT_SIZE:
				order = (a.m_extent < b.m_extent) ? -1 : (a.m_extent > b.m_extent ? 1 : 0);
				break;
			default:
				order = a.m_name.compareNoCase(b.m_name);
				break;
		}
		if (order != 0)
			return m_descending ? order > 0 : order < 0;
		const Int byName = a.m_name.compareNoCase(b.m_name);
		if (byName != 0)
			return byName < 0;
		return a.m_path.compare(b.m_path) < 0;
	}

	MapSelectSortColumn m_column;
	Bool m_descending;
};

// The headers draw like every other sortable list header. The map header spans the star column, so its label starts over the names.
static void drawMapSelectHeader( GameWindow *window, WinInstanceData *instData )
{
	GameWindow *listbox = s_activeList != nullptr ? s_activeList->getListbox() : nullptr;
	if (listbox == nullptr)
		return;
	Int x, y, width, height, listX, listY, listWidth, listHeight;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	listbox->winGetScreenPosition(&listX, &listY);
	listbox->winGetSize(&listWidth, &listHeight);
	GadgetListBoxDrawHeaderCell(window, instData, s_activeList->getHeaderLabelInset(window), s_activeList->getHeaderArrow(window), x <= listX, x + width >= listX + listWidth);
}

// Moves a window to a screen position inside its parent.
static void setScreenPosition( GameWindow *window, Int x, Int y )
{
	Int parentX = 0;
	Int parentY = 0;
	GameWindow *parentWindow = window->winGetParent();
	if (parentWindow != nullptr)
		parentWindow->winGetScreenPosition(&parentX, &parentY);
	window->winSetPosition(x - parentX, y - parentY);
}

static Int computeMedal( const SkirmishBattleHonors *honors, const AsciiString &path, const MapMetaData &mapData )
{
	const Int numBrutal = honors->getEnduranceMedal(path.str(), SLOT_BRUTAL_AI);
	if (numBrutal)
	{
		return (numBrutal == mapData.m_numPlayers - 1) ? 4 : 3;
	}
	if (honors->getEnduranceMedal(path.str(), SLOT_MED_AI))
		return 2;
	if (honors->getEnduranceMedal(path.str(), SLOT_EASY_AI))
		return 1;
	return 0;
}

static const Image *medalImage( Int medal )
{
	switch (medal)
	{
		case 1:
			return TheMappedImageCollection->findImageByName("Star-Bronze");
		case 2:
			return TheMappedImageCollection->findImageByName("Star-Silver");
		case 3:
			return TheMappedImageCollection->findImageByName("Star-Gold");
		case 4:
		{
			const Image *image = TheMappedImageCollection->findImageByName("RedYell_Star");
			return image ? image : TheMappedImageCollection->findImageByName("Star-Gold");
		}
		default:
			return nullptr;
	}
}

static Int cellImageSize( GameWindow *listbox, Int column, const Image *image )
{
	// GenOnline @tweak arcticdolphin 08/11/2026 The art size is in layout units, so it grows with the screen like the map icons.
	Int size = GameWindowManager::winScaleLayoutSize( image ? image->getImageWidth() : 10 );
	size = std::min(size, GadgetListBoxGetColumnWidth(listbox, column));
	size = std::min(size, TheWindowManager->winFontHeight(listbox->winGetFont()));
	return std::max(size, 1);
}

// Clicks in the star column toggle the favourite instead of selecting the row.
static WindowMsgHandledType mapSelectListboxInput( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	if ((msg == GWM_LEFT_DOWN || msg == GWM_LEFT_UP) && s_activeList != nullptr && s_activeList->getListbox() == window
		&& GadgetListBoxGetNumEntries(window) == 0 && clearSearchHit((Int)(mData1 & 0xFFFF), (Int)(mData1 >> 16)))
	{
		if (msg == GWM_LEFT_UP)
		{
			GenOnlinePlayKitClick();
			s_activeList->clearSearch();
		}
		return MSG_HANDLED;
	}
	if (msg == GWM_LEFT_UP && s_activeList != nullptr && s_activeList->getListbox() == window)
	{
		Int row = -1;
		Int column = -1;
		GadgetListBoxGetEntryBasedOnXY(window, (Int)(mData1 & 0xFFFF), (Int)(mData1 >> 16), row, column);
		if (row >= 0 && row < GadgetListBoxGetNumEntries(window) && column == MapSelectList::STAR_COLUMN)
		{
			s_activeList->toggleFavouriteAtRow(row);
			return MSG_HANDLED;
		}
	}

	if (s_listboxInput != nullptr)
		return s_listboxInput(window, msg, mData1, mData2);
	return MSG_IGNORED;
}

MapSelectList::MapSelectList()
	: m_parent(nullptr)
	, m_listbox(nullptr)
	, m_search(nullptr)
	, m_players(nullptr)
	, m_count(nullptr)
	, m_legend(nullptr)
	, m_systemMapsButton(nullptr)
	, m_userMapsButton(nullptr)
	, m_retailLayout(FALSE)
	, m_filter(nullptr)
	, m_includeSoloUserMaps(FALSE)
	, m_showMedals(FALSE)
	, m_officialOnly(FALSE)
	, m_maxPlayers(GENONLINE_RETAIL_SLOTS)
	, m_ignoreEvents(FALSE)
	, m_contentTop(0)
{
	for (Int i = 0; i < MAP_SOURCE_COUNT; ++i)
	{
		m_sources[i] = nullptr;
	}
	for (Int i = 0; i < MAP_SORT_COUNT; ++i)
	{
		m_headers[i] = nullptr;
	}
}

MapSelectList::~MapSelectList()
{
	if (s_activeList == this)
		s_activeList = nullptr;
}

GameWindow *MapSelectList::findChild( const char *name ) const
{
	AsciiString fullName;
	fullName.format("%s:%s", m_layoutName.str(), name);
	return TheWindowManager->winGetWindowFromId(m_parent, TheNameKeyGenerator->nameToKey(fullName));
}

void MapSelectList::init( GameWindow *parent, const char *layoutName, const MapSelectOptions &options, MapSelectFilter *filter, const AsciiString &mapToSelect )
{
	m_parent = parent;
	m_layoutName = layoutName;
	m_filter = filter;
	m_includeSoloUserMaps = options.m_includeSoloUserMaps;
	m_showMedals = options.m_showMedals;
	m_officialOnly = options.m_officialOnly;
	m_maxPlayers = options.m_maxPlayers;
	if (m_filter->m_numPlayers > m_maxPlayers)
		m_filter->m_numPlayers = 0;
	m_rows.clear();

	m_listbox = findChild("ListboxMap");
	if (isRetailMapSelectLayout(layoutName))
	{
		initRetail(mapToSelect);
		return;
	}

	m_search = findChild("TextEntryMapSearch");
	GenOnlineMakeKitSearchField(m_search, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOSearchMapsHint", L"Search maps..."));
	m_players = findChild("ComboBoxMapPlayers");
	m_count = findChild("StaticTextMapCount");
	m_legend = findChild("StaticTextMapLegend");
	for (Int i = 0; i < MAP_SOURCE_COUNT; ++i)
	{
		m_sources[i] = findChild(s_sourceWindowNames[i]);
	}
	for (Int i = 0; i < MAP_SORT_COUNT; ++i)
	{
		m_headers[i] = findChild(s_headers[i].m_window);
		if (m_headers[i])
		{
			GadgetButtonSetText(m_headers[i], TheGameText->FETCH_OR_SUBSTITUTE(s_headers[i].m_label, s_headers[i].m_text));
			m_headers[i]->winSetDrawFunc(drawMapSelectHeader);
		}
	}
	++s_listGeneration;

	if (m_officialOnly && m_filter->m_source == MAP_SOURCE_USER)
		m_filter->m_source = MAP_SOURCE_OFFICIAL;

	m_ignoreEvents = TRUE;

	if (m_players)
	{
		GadgetComboBoxReset(m_players);
		// each entry names its filter, so the combo needs no label: "Any players", "4 players"
		Int index = GadgetComboBoxAddEntry(m_players, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapAnyPlayers", L"Any players"), nameColor());
		GadgetComboBoxSetItemData(m_players, index, (void *)0);
		for (Int numPlayers = 2; numPlayers <= m_maxPlayers; ++numPlayers)
		{
			UnicodeString text;
			text.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapNumPlayers", L"%d players").str(), numPlayers);
			index = GadgetComboBoxAddEntry(m_players, text, nameColor());
			GadgetComboBoxSetItemData(m_players, index, (void *)numPlayers);
		}
	}

	if (m_sources[MAP_SOURCE_ALL])
		GadgetButtonSetText(m_sources[MAP_SOURCE_ALL], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsAll", L"All"));
	if (m_sources[MAP_SOURCE_OFFICIAL])
		GadgetButtonSetText(m_sources[MAP_SOURCE_OFFICIAL], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsOfficial", L"Official"));
	if (m_sources[MAP_SOURCE_USER])
	{
		GadgetButtonSetText(m_sources[MAP_SOURCE_USER], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsUser", L"User"));
		m_sources[MAP_SOURCE_USER]->winEnable(!m_officialOnly);
	}
	if (m_sources[MAP_SOURCE_FAVOURITES])
		GadgetButtonSetText(m_sources[MAP_SOURCE_FAVOURITES], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsFavourites", L"Favourites"));
	if (m_sources[MAP_SOURCE_QUICKMATCH])
		GadgetButtonSetText(m_sources[MAP_SOURCE_QUICKMATCH], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsQuickMatch", L"QuickMatch"));
	refreshQuickMatchPool();

	// GenOnline @feature arcticdolphin 08/11/2026 The map select is a dialog with its own title.
	GameWindow *title = findChild("StaticTextTitle");
	if (title)
		GadgetStaticTextSetText(title, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOSelectMap", L"Select map"));

	if (m_search)
		GadgetTextEntrySetText(m_search, m_filter->m_search);

	syncControls();

	GenOnlineMapLegendSet(m_legend, AsciiString::TheEmptyString, TRUE);

	clearCountString();
	if (m_count)
		m_count->winSetDrawFunc(drawMapCount);

	clearEmptyString();
	if (m_listbox)
	{
		GameWinInputFunc current = m_listbox->winGetInputFunc();
		if (current != mapSelectListboxInput)
		{
			s_listboxInput = current;
			m_listbox->winSetInputFunc(mapSelectListboxInput);
		}
		GameWinDrawFunc currentDraw = m_listbox->winGetDrawFunc();
		if (currentDraw != drawMapSelectListbox)
		{
			s_listboxDraw = currentDraw;
			m_listbox->winSetDrawFunc(drawMapSelectListbox);
		}
	}
	s_activeList = this;

	// Favourites of maps that left the map folders drop out, unless the cache is empty and knows no maps at all.
	if (TheMapCache && TheMapCache->begin() != TheMapCache->end())
	{
		std::set<std::string> existing;
		for (MapCache::const_iterator it = TheMapCache->begin(); it != TheMapCache->end(); ++it)
			existing.insert(std::string(getMapFavouriteKey(it->first).str()));
		GenOnlineServicesManager::Settings.Maps_PruneFavourites(existing);
	}

	m_ignoreEvents = FALSE;

	alignHeaders();
	repopulate(mapToSelect);

	// typing searches at once, and Esc still reaches the input callback of the dialog through the parents
	if (m_search)
		TheWindowManager->winSetFocus(m_search);
}

void MapSelectList::shutdown()
{
	if (s_activeList == this)
		s_activeList = nullptr;

	m_parent = nullptr;
	m_listbox = nullptr;
	m_search = nullptr;
	m_players = nullptr;
	m_count = nullptr;
	if (m_legend != nullptr)
		GenOnlineMapLegendSet(m_legend, AsciiString::TheEmptyString, TRUE);
	m_legend = nullptr;
	m_systemMapsButton = nullptr;
	m_userMapsButton = nullptr;
	m_retailLayout = FALSE;
	m_retailMapToSelect.clear();
	clearCountString();
	clearEmptyString();
	for (Int i = 0; i < MAP_SOURCE_COUNT; ++i)
	{
		m_sources[i] = nullptr;
	}
	for (Int i = 0; i < MAP_SORT_COUNT; ++i)
	{
		m_headers[i] = nullptr;
	}
	++s_listGeneration;
	if (m_filter)
	{
		// The filter resets each time the window closes, only the sort order is kept.
		m_filter->m_search = UnicodeString::TheEmptyString;
		m_filter->m_numPlayers = 0;
		m_filter->m_source = MAP_SOURCE_ALL;
	}
	m_filter = nullptr;
	m_rows.clear();
	m_quickMatchPool.clear();
}

Int MapSelectList::getHeaderLabelInset(const GameWindow *header) const
{
	if (m_listbox == nullptr || header == nullptr || header != m_headers[MAP_SORT_NAME])
		return 0;
	Int inset = 0;
	for (Int c = 0; c < nameColumn(); ++c)
		inset += GadgetListBoxGetColumnWidth(m_listbox, c);
	return inset;
}

MapSelectSortColumn MapSelectList::sortColumn() const
{
	const Bool hasSizeColumn = m_listbox != nullptr && nameColumn() + 2 < GadgetListBoxGetNumColumns(m_listbox);
	return m_filter->m_sortColumn == MAP_SORT_SIZE && !hasSizeColumn ? MAP_SORT_PLAYERS : m_filter->m_sortColumn;
}

Int MapSelectList::getHeaderArrow(const GameWindow *header) const
{
	if (m_filter == nullptr || header == nullptr || header != m_headers[sortColumn()])
		return 0;
	return m_filter->m_sortDescending ? 2 : 1;
}

// Snaps the header buttons onto the list top over the columns as the engine sized them, a column the list lacks hides its header.
// The map header also covers the star and medal columns and the last header reaches over the scroll bar, so the strip spans the list.
void MapSelectList::alignHeaders()
{
	if (!m_listbox)
		return;

	Int listX, listY, listWidth, listHeight;
	m_listbox->winGetScreenPosition(&listX, &listY);
	m_listbox->winGetSize(&listWidth, &listHeight);
	const Int numColumns = GadgetListBoxGetNumColumns(m_listbox);
	static const MapSelectSortColumn screenOrder[MAP_SORT_COUNT] = { MAP_SORT_NAME, MAP_SORT_PLAYERS, MAP_SORT_SIZE };
	static const Int columnOffset[MAP_SORT_COUNT] = { 0, 1, 2 };
	GameWindow *last = nullptr;
	Int lastLeft = 0;
	for (Int i = 0; i < MAP_SORT_COUNT; ++i)
	{
		GameWindow *header = m_headers[screenOrder[i]];
		if (header == nullptr)
			continue;
		const Int column = nameColumn() + columnOffset[i];
		const Int width = column < numColumns ? GadgetListBoxGetColumnWidth(m_listbox, column) : 0;
		if (width <= 0)
		{
			header->winHide(TRUE);
			continue;
		}
		Int left = 0;
		for (Int c = 0; c < column; ++c)
			left += GadgetListBoxGetColumnWidth(m_listbox, c);
		const Int start = (screenOrder[i] == MAP_SORT_NAME) ? 0 : left;
		Int headerWidth, headerHeight;
		header->winGetSize(&headerWidth, &headerHeight);
		setScreenPosition(header, listX + start, listY - headerHeight);
		header->winSetSize(left + width - start, headerHeight);
		last = header;
		lastLeft = start;
	}
	if (last != nullptr)
	{
		Int headerWidth, headerHeight;
		last->winGetSize(&headerWidth, &headerHeight);
		last->winSetSize(listWidth - lastLeft, headerHeight);
	}

	// The source tabs span the list, the line under them is the top of the content that the search row and the list share.
	m_contentTop = listY;
	if (m_sources[0] != nullptr)
	{
		Int tabX, tabY, tabWidth, tabHeight;
		m_sources[0]->winGetScreenPosition(&tabX, &tabY);
		m_sources[0]->winGetSize(&tabWidth, &tabHeight);
		m_contentTop = tabY + tabHeight;
		GenOnlineJoinKitTabs(m_sources, MAP_SOURCE_COUNT, listX, listX + listWidth, m_contentTop);
	}
}

void MapSelectList::clearSearch()
{
	if (m_search)
		GadgetTextEntrySetText(m_search, UnicodeString::TheEmptyString);
	m_filter->m_search = UnicodeString::TheEmptyString;
	repopulate(getSelectedMap());
}

// The 1v1 pool is the map list of the quickmatch playlist for two players, a map with Custom set lives in the user map folder.
void MapSelectList::refreshQuickMatchPool()
{
	m_quickMatchPool.clear();
	GenOnlineMatchmakingInterface *pMatchmaking = GenOnlineServicesManager::GetInterface<GenOnlineMatchmakingInterface>();
	if (pMatchmaking != nullptr)
	{
		for (const PlaylistEntry &playlist : pMatchmaking->GetCachedPlaylists())
		{
			if (playlist.DesiredPlayers != 2)
				continue;
			for (const PlaylistMapEntry &map : playlist.Maps)
			{
				std::string path = map.Custom
					? std::format("{}maps\\{}\\{}.map", TheGlobalData->getPath_UserData().str(), map.Path, map.Path)
					: std::format("maps\\{}\\{}.map", map.Path, map.Path);
				std::transform(path.begin(), path.end(), path.begin(), [](unsigned char c) { return (char)tolower(c); });
				m_quickMatchPool.insert(path);
			}
		}
	}

	if (m_sources[MAP_SOURCE_QUICKMATCH])
		m_sources[MAP_SOURCE_QUICKMATCH]->winEnable(!m_quickMatchPool.empty());

	// the playlists come from the service once per session, a list opened before that asks for them and fills in when they arrive
	if (m_quickMatchPool.empty() && pMatchmaking != nullptr && m_sources[MAP_SOURCE_QUICKMATCH] != nullptr)
	{
		const UnsignedInt generation = s_listGeneration;
		MapSelectList *list = this;
		pMatchmaking->RetrievePlaylists([generation, list](std::vector<PlaylistEntry>)
			{
				if (generation != s_listGeneration || s_activeList != list)
					return;
				list->refreshQuickMatchPool();
				if (!list->m_quickMatchPool.empty() && list->m_filter != nullptr && list->m_filter->m_source == MAP_SOURCE_QUICKMATCH)
					list->repopulate(list->getSelectedMap());
			});
	}
}

void MapSelectList::syncControls()
{
	if (m_players)
	{
		Int pos = 0;
		if (m_filter->m_numPlayers >= 2 && m_filter->m_numPlayers <= m_maxPlayers)
			pos = m_filter->m_numPlayers - 1;
		GadgetComboBoxSetSelectedPos(m_players, pos);
	}

	syncSourceTabEnds();
}

void MapSelectList::syncSourceTabEnds()
{
	for (Int i = 0; i < MAP_SOURCE_COUNT; ++i)
	{
		if (m_sources[i])
		{
			GadgetCheckLikeButtonSetVisualCheck(m_sources[i], i == (Int)m_filter->m_source);
			GenOnlineSetKitTabEnds(m_sources[i], i > 0, i == (Int)m_filter->m_source - 1);
		}
	}
}

Bool MapSelectList::passesScreen( const AsciiString &path, const MapMetaData &mapData, Bool isOfficial ) const
{
	if (mapData.m_displayName.isEmpty())
		return FALSE;

	if (m_officialOnly && !isOfficial)
		return FALSE;

	if (!GenOnlineMapFitsSlots(mapData.m_numPlayers, m_maxPlayers))
		return FALSE;

	// skirmish also lists the single player maps of the user map folder
	if (!mapData.m_isMultiplayer && !(m_includeSoloUserMaps && !isOfficial))
		return FALSE;

#if RTS_ZEROHOUR
	//Patch 1.03 -- Purposely filter out these broken maps that exist in Generals.
	if( !path.compare( "maps\\armored fury\\armored fury.map" ) ||
		!path.compare( "maps\\scorched earth\\scorched earth.map" ) )
	{
		return FALSE;
	}
#endif

	return TRUE;
}

Bool MapSelectList::passesFilter( const AsciiString &path, const MapMetaData &mapData, Bool isOfficial, Bool isFavourite, const UnicodeString &needle ) const
{
	switch (m_filter->m_source)
	{
		case MAP_SOURCE_OFFICIAL:
			if (!isOfficial)
				return FALSE;
			break;
		case MAP_SOURCE_USER:
			if (isOfficial)
				return FALSE;
			break;
		case MAP_SOURCE_FAVOURITES:
			if (!isFavourite)
				return FALSE;
			break;
		case MAP_SOURCE_QUICKMATCH:
			if (m_quickMatchPool.find(std::string(path.str())) == m_quickMatchPool.end())
				return FALSE;
			break;
		default:
			break;
	}

	if (m_filter->m_numPlayers > 0 && mapData.m_numPlayers != m_filter->m_numPlayers)
		return FALSE;

	if (!needle.isEmpty())
	{
		if (wcsstr(lowered(mapData.m_displayName).str(), needle.str()) == nullptr &&
			wcsstr(lowered(mapFileName(path)).str(), needle.str()) == nullptr)
		{
			return FALSE;
		}
	}

	return TRUE;
}

Int MapSelectList::setStarCell( Int row, Bool isFavourite )
{
	const Image *on = TheMappedImageCollection->findImageByName("GOMapFavouriteOn");
	const Image *off = TheMappedImageCollection->findImageByName("GOMapFavouriteOff");
	if (on != nullptr && off != nullptr)
	{
		const Image *image = isFavourite ? on : off;
		const Int size = cellImageSize(m_listbox, STAR_COLUMN, image);
		return GadgetListBoxAddEntryImage(m_listbox, image, row, STAR_COLUMN, size, size, TRUE);
	}

	// text star until the kit images exist
	return GadgetListBoxAddEntryText(m_listbox, isFavourite ? UnicodeString(L"*") : UnicodeString(L" "), nameColor(), row, STAR_COLUMN);
}

void MapSelectList::updateCount( Int shown, Int total )
{
	if (!m_count)
		return;

	UnicodeString text;
	text.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapCount", L"%d of %d maps").str(), shown, total);
	GadgetStaticTextSetText(m_count, text);

	if (s_countString == nullptr)
		s_countString = TheDisplayStringManager->newDisplayString();
	if (s_countString != nullptr)
	{
		s_countString->setFont(m_count->winGetFont());
		s_countString->setText(text);
	}
}

// The reason names the filter to clear, or the source that has no maps.
void MapSelectList::updateEmptyText()
{
	if (!m_rows.empty())
	{
		clearEmptyString();
		return;
	}

	UnicodeString text;
	if (!m_filter->m_search.isEmpty())
	{
		GameWindow *tab = m_sources[m_filter->m_source];
		const UnicodeString tabName = tab != nullptr ? tab->winGetText() : UnicodeString::TheEmptyString;
		text.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsEmptySearch", L"No maps match your search in %ls.").str(), tabName.str());
	}
	else if (m_filter->m_numPlayers > 0)
		text = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsEmptyFilter", L"No maps match the search or the player count.");
	else if (m_filter->m_source == MAP_SOURCE_FAVOURITES)
		text = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsEmptyFavourites", L"No favourite maps yet. Click the star of a map or right click it to add it.");
	else if (m_filter->m_source == MAP_SOURCE_QUICKMATCH)
		text = m_quickMatchPool.empty()
			? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsEmptyQuickMatchLoading", L"The QuickMatch maps are not loaded yet.")
			: TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsEmptyQuickMatch", L"None of the QuickMatch maps are installed.");
	else if (m_filter->m_source == MAP_SOURCE_USER)
		text = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsEmptyUser", L"No user maps are installed.");
	else
		text = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsEmpty", L"No maps found.");

	if (s_emptyString == nullptr)
		s_emptyString = TheDisplayStringManager->newDisplayString();
	if (s_emptyString != nullptr)
		s_emptyString->setText(text);

	if (m_filter->m_search.isEmpty())
	{
		if (s_clearSearchString != nullptr)
			TheDisplayStringManager->freeDisplayString(s_clearSearchString);
		s_clearSearchString = nullptr;
		return;
	}
	if (s_clearSearchString == nullptr)
		s_clearSearchString = TheDisplayStringManager->newDisplayString();
	if (s_clearSearchString != nullptr)
		s_clearSearchString->setText(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapsClearSearch", L"Clear search"));
}

void MapSelectList::repopulate( const AsciiString &mapToSelect )
{
	if (!m_listbox || !m_filter || !TheMapCache)
		return;

	AsciiString selectKey = mapToSelect;
	selectKey.toLower();

	AsciiString officialDir = TheMapCache->getMapDir();
	officialDir.toLower();
	AsciiString userDir = TheGlobalData->getPath_UserData();
	userDir.concat(TheMapCache->getMapDir());
	userDir.toLower();

	const UnicodeString needle = lowered(m_filter->m_search);
	std::vector<MapSelectRowSort::Entry> entries;
	Int total = 0;
	MapCache::const_iterator it = TheMapCache->begin();
	for (; it != TheMapCache->end(); ++it)
	{
		const AsciiString &path = it->first;
		const MapMetaData &mapData = it->second;
		const Bool inUserDir = path.startsWithNoCase(userDir.str());
		const Bool inOfficialDir = !inUserDir && path.startsWithNoCase(officialDir.str());
		if (!inUserDir && !inOfficialDir)
			continue;
		if (!passesScreen(path, mapData, inOfficialDir))
			continue;
		++total;

		const Bool favourite = isMapFavourite(path);
		if (!passesFilter(path, mapData, inOfficialDir, favourite, needle))
			continue;

		MapSelectRowSort::Entry entry;
		entry.m_path = path;
		entry.m_name = mapData.m_displayName;
		entry.m_numPlayers = mapData.m_numPlayers;
		entry.m_extent = std::max(mapData.m_extent.hi.x - mapData.m_extent.lo.x, mapData.m_extent.hi.y - mapData.m_extent.lo.y);
		entry.m_favourite = favourite;
		entries.push_back(entry);
	}
	std::sort(entries.begin(), entries.end(), MapSelectRowSort(sortColumn(), m_filter->m_sortDescending));

	SkirmishBattleHonors *honors = m_showMedals ? new SkirmishBattleHonors : nullptr;

	const Int count = (Int)entries.size();
	m_rows.clear();
	m_rows.reserve(count);
	for (Int entryIndex = 0; entryIndex < count; ++entryIndex)
	{
		Row row;
		row.m_path = entries[entryIndex].m_path;
		const MapMetaData &mapData = TheMapCache->find(row.m_path)->second;
		row.m_medal = (honors && mapData.m_isMultiplayer) ? computeMedal(honors, row.m_path, mapData) : -1;
		m_rows.push_back(row);
	}
	delete honors;

	const Int nameCol = nameColumn();
	const Int numColumns = GadgetListBoxGetNumColumns(m_listbox);
	Int selection = count > 0 ? 0 : -1;

	GadgetListBoxReset(m_listbox);
	GadgetListBoxSetListLength(m_listbox, std::max(count, 1));
	{
		GadgetListBoxBatchAddScope batch(m_listbox);
		for (Int i = 0; i < count; ++i)
		{
			const MapSelectRowSort::Entry &entry = entries[i];
			const MapMetaData &mapData = TheMapCache->find(entry.m_path)->second;

			const Int index = setStarCell(-1, entry.m_favourite);
			if (index < 0)
				break;

			if (m_showMedals && numColumns > 1)
			{
				const Image *medal = medalImage(m_rows[i].m_medal);
				const Int size = cellImageSize(m_listbox, 1, medal);
				GadgetListBoxAddEntryImage(m_listbox, medal, index, 1, size, size, TRUE);
				GadgetListBoxSetItemData(m_listbox, (void *)m_rows[i].m_medal, index, 1);
			}

			if (nameCol < numColumns)
				GadgetListBoxAddEntryText(m_listbox, entry.m_name, nameColor(), index, nameCol);

			if (nameCol + 1 < numColumns)
			{
				UnicodeString players;
				players.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMapNumPlayers", L"%d players").str(), entry.m_numPlayers);
				GadgetListBoxAddEntryText(m_listbox, players, detailColor(), index, nameCol + 1);
			}

			if (nameCol + 2 < numColumns)
				GadgetListBoxAddEntryText(m_listbox, sizeClassText(getMapSizeClass(mapData)), detailColor(), index, nameCol + 2);

			// the row owns a stable copy of the map path, the cache may change while the list is up
			GadgetListBoxSetItemData(m_listbox, (void *)m_rows[i].m_path.str(), index);

			if (entry.m_path == selectKey)
				selection = index;
		}
	}

	updateCount(count, total);
	updateEmptyText();

	GadgetListBoxSetSelected(m_listbox, selection);

	if (selection >= 0)
	{
		Int topIndex = GadgetListBoxGetTopVisibleEntry(m_listbox);
		Int bottomIndex = GadgetListBoxGetBottomVisibleEntry(m_listbox);
		Int rowsOnScreen = bottomIndex - topIndex;

		if (selection < topIndex || selection >= bottomIndex)
		{
			GadgetListBoxSetTopVisibleEntry(m_listbox, std::max(0, selection - std::max(1, rowsOnScreen / 2)));
		}
	}
}

MapSelectMsgResult MapSelectList::handleSystemMessage( UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	if (m_ignoreEvents || !m_filter || !m_listbox)
		return MAP_SELECT_MSG_IGNORED;

	GameWindow *control = (GameWindow *)mData1;
	if (control == nullptr)
		return MAP_SELECT_MSG_IGNORED;

	if (m_retailLayout)
		return handleRetailMessage(msg, control);

	switch (msg)
	{
		case GEM_UPDATE_TEXT:
		{
			if (control != m_search)
				break;
			UnicodeString search = GadgetTextEntryGetText(m_search);
			search.trim();
			if (search.compare(m_filter->m_search) != 0)
			{
				m_filter->m_search = search;
				repopulate(getSelectedMap());
			}
			return MAP_SELECT_MSG_HANDLED;
		}

		case GCM_SELECTED:
		{
			if (control != m_players)
				break;
			Int pos = -1;
			GadgetComboBoxGetSelectedPos(control, &pos);
			if (pos < 0)
				return MAP_SELECT_MSG_HANDLED;
			m_filter->m_numPlayers = (Int)(intptr_t)GadgetComboBoxGetItemData(control, pos);
			repopulate(getSelectedMap());
			return MAP_SELECT_MSG_HANDLED;
		}

		case GBM_SELECTED:
		{
			// the active column flips its direction, another column starts ascending
			for (Int i = 0; i < MAP_SORT_COUNT; ++i)
			{
				if (control == m_headers[i] && m_headers[i] != nullptr)
				{
					if (sortColumn() == (MapSelectSortColumn)i)
						m_filter->m_sortDescending = !m_filter->m_sortDescending;
					else
					{
						m_filter->m_sortColumn = (MapSelectSortColumn)i;
						m_filter->m_sortDescending = FALSE;
					}
					repopulate(getSelectedMap());
					return MAP_SELECT_MSG_HANDLED;
				}
			}
			for (Int i = 0; i < MAP_SOURCE_COUNT; ++i)
			{
				if (control == m_sources[i] && m_sources[i] != nullptr)
				{
					// The search and the player filter stay, the new source starts at its top with no map chosen.
					m_filter->m_source = (MapSelectSource)i;
					syncSourceTabEnds();
					repopulate(AsciiString::TheEmptyString);
					GadgetListBoxSetTopVisibleEntry(m_listbox, 0);
					return MAP_SELECT_MSG_SOURCE_CHANGED;
				}
			}
			break;
		}

		case GLM_RIGHT_CLICKED:
		{
			if (control != m_listbox)
				break;
			const RightClickStruct *rc = (const RightClickStruct *)mData2;
			if (rc != nullptr && rc->pos >= 0)
				toggleFavouriteAtRow(rc->pos);
			return MAP_SELECT_MSG_HANDLED;
		}
	}

	return MAP_SELECT_MSG_IGNORED;
}

void MapSelectList::initRetail( const AsciiString &mapToSelect )
{
	m_retailLayout = TRUE;
	m_retailMapToSelect = mapToSelect;
	m_systemMapsButton = findChild("RadioButtonSystemMaps");
	m_userMapsButton = findChild("RadioButtonUserMaps");

	LANPreferences pref;
	Bool systemMaps = pref.usesSystemMapDir();
	const MapMetaData *mapData = TheMapCache ? TheMapCache->findMap(mapToSelect) : nullptr;
	if (mapData)
		systemMaps = mapData->m_isOfficial;

	GameWindow *selectedButton = systemMaps ? m_systemMapsButton : m_userMapsButton;
	if (selectedButton)
		GadgetRadioSetSelection(selectedButton, FALSE);

	populateRetail(systemMaps);
}

void MapSelectList::populateRetail( Bool systemMaps )
{
	if (systemMaps)
	{
		populateMapListbox(m_listbox, TRUE, TRUE, m_retailMapToSelect);
		return;
	}

	if (!m_includeSoloUserMaps)
	{
		populateMapListbox(m_listbox, FALSE, TRUE, m_retailMapToSelect);
		return;
	}

	populateMapListbox(m_listbox, FALSE, FALSE, m_retailMapToSelect);
	populateMapListboxNoReset(m_listbox, FALSE, TRUE, m_retailMapToSelect);
}

MapSelectMsgResult MapSelectList::handleRetailMessage( UnsignedInt msg, GameWindow *control )
{
	if (msg != GBM_SELECTED)
		return MAP_SELECT_MSG_IGNORED;

	const Bool systemMaps = control == m_systemMapsButton;
	if (!systemMaps && control != m_userMapsButton)
		return MAP_SELECT_MSG_IGNORED;

	if (TheMapCache)
		TheMapCache->updateCache();
	populateRetail(systemMaps);
	return MAP_SELECT_MSG_HANDLED;
}

void MapSelectList::toggleFavouriteAtRow( Int row )
{
	if (!m_listbox || row < 0 || row >= (Int)m_rows.size())
		return;

	const AsciiString &path = m_rows[row].m_path;
	const Bool favourite = !isMapFavourite(path);
	setMapFavourite(path, favourite);
	setStarCell(row, favourite);
}

void MapSelectList::refreshLegend( const AsciiString &mapPath )
{
	// The title names the selected map, because the list row of a long name is cut and may be scrolled away.
	GameWindow *title = findChild("StaticTextTitle");
	if (title)
	{
		UnicodeString text = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOSelectMap", L"Select map");
		const MapMetaData *mapData = mapPath.isEmpty() ? nullptr : TheMapCache->findMap(mapPath);
		if (mapData)
		{
			text.concat(L": ");
			text.concat(mapData->m_displayName);
		}
		GadgetStaticTextSetText(title, text);
	}
	GenOnlineMapLegendSet(m_legend, mapPath, TRUE);
}

AsciiString MapSelectList::getMapAtRow( Int row ) const
{
	if (row < 0 || row >= (Int)m_rows.size())
		return AsciiString::TheEmptyString;
	return m_rows[row].m_path;
}

AsciiString MapSelectList::getSelectedMap() const
{
	if (!m_listbox)
		return AsciiString::TheEmptyString;
	Int selected = -1;
	GadgetListBoxGetSelected(m_listbox, &selected);
	return getMapAtRow(selected);
}
