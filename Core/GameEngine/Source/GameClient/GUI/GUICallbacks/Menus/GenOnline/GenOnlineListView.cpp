#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineListView.h"

#include <algorithm>
#include <cwctype>
#include <vector>

#include "GameClient/Gadget.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/HeaderTemplate.h"

namespace
{
constexpr Int FIELD = 22;			///< the search field, as tall as the other text fields
constexpr Int GAP = 4;				///< between the search field and the headers
constexpr Int HEADER = 18;			///< the header cells
constexpr Int MAX_COLUMNS = 8;

struct Cell
{
	UnicodeString text;
	Color color = 0;
	void *data = nullptr;
};
struct Row : std::vector<Cell>
{
	explicit Row(size_t columns) : std::vector<Cell>(columns) {}
	UnicodeString extra; ///< searched like the cells but not shown, such as the players of a replay
};
GenOnlineListExtraText s_extraText = nullptr;

GameWindow *s_list = nullptr;
GameWindow *s_strip = nullptr;
GameWindow *s_search = nullptr;
GameWindow *s_headers[MAX_COLUMNS] = {};
Int s_count = 0;
std::vector<Row> s_rows;
Int s_pinned = 0;
Int s_sortColumn = -1;
Bool s_descending = FALSE;
Int s_carvedHeight = 0;		///< the room the strip took from the top of the list

Int scaled(Int value)
{
	return GameWindowManager::winScaleLayoutSize(value);
}

void setScreenRect(GameWindow *window, Int x, Int y, Int width, Int height)
{
	Int parentX = 0, parentY = 0;
	if (window->winGetParent() != nullptr)
	{
		window->winGetParent()->winGetScreenPosition(&parentX, &parentY);
	}
	window->winSetPosition(x - parentX, y - parentY);
	window->winSetSize((std::max)(width, 1), (std::max)(height, 1));
}

// Text order with digit runs compared as numbers, so "9" comes before "10".
Int naturalCompare(const UnicodeString &a, const UnicodeString &b)
{
	const WideChar *p = a.str();
	const WideChar *q = b.str();
	while (*p && *q)
	{
		if (iswdigit(*p) && iswdigit(*q))
		{
			unsigned long long x = 0, y = 0;
			while (iswdigit(*p))
				x = x * 10 + (*p++ - L'0');
			while (iswdigit(*q))
				y = y * 10 + (*q++ - L'0');
			if (x != y)
				return x < y ? -1 : 1;
			continue;
		}
		const wint_t c = towlower(*p++);
		const wint_t d = towlower(*q++);
		if (c != d)
			return c < d ? -1 : 1;
	}
	return *p ? 1 : (*q ? -1 : 0);
}

Bool contains(const UnicodeString &text, const UnicodeString &needle)
{
	const Int n = needle.getLength();
	const Int length = text.getLength();
	for (Int start = 0; start + n <= length; ++start)
	{
		Int i = 0;
		while (i < n && towlower(text.str()[start + i]) == towlower(needle.str()[i]))
			++i;
		if (i == n)
			return TRUE;
	}
	return FALSE;
}

Int compareRows(const Row &a, const Row &b, Int column)
{
	if (column > 0 && a[column].data != nullptr && b[column].data != nullptr)
	{
		const uintptr_t x = (uintptr_t)a[column].data, y = (uintptr_t)b[column].data;
		return x == y ? 0 : (x < y ? -1 : 1);
	}
	return naturalCompare(a[column].text, b[column].text);
}

void snapshot()
{
	s_rows.clear();
	const Int columns = GadgetListBoxGetNumColumns(s_list);
	const Int count = GadgetListBoxGetNumEntries(s_list);
	for (Int r = 0; r < count; ++r)
	{
		Row row(columns);
		for (Int c = 0; c < columns; ++c)
		{
			row[c].text = GadgetListBoxGetTextAndColor(s_list, &row[c].color, r, c);
			row[c].data = GadgetListBoxGetItemData(s_list, r, c);
		}
		if (s_extraText != nullptr)
			row.extra = s_extraText(s_list, r);
		s_rows.push_back(row);
	}
}

// Fills the list from the snapshot with the rows that match the search, in the header's order.
void apply()
{
	if (s_list == nullptr)
		return;
	Int selected = -1;
	GadgetListBoxGetSelected(s_list, &selected);
	UnicodeString selectedText;
	void *selectedData = nullptr;
	if (selected >= 0)
	{
		selectedText = GadgetListBoxGetText(s_list, selected);
		selectedData = GadgetListBoxGetItemData(s_list, selected);
	}
	const Int top = GadgetListBoxGetTopVisibleEntry(s_list);

	const UnicodeString needle = s_search != nullptr ? GadgetTextEntryGetText(s_search) : UnicodeString::TheEmptyString;
	std::vector<const Row *> shown;
	std::vector<const Row *> rest;
	for (size_t i = 0; i < s_rows.size(); ++i)
	{
		const Row &row = s_rows[i];
		if ((Int)i < s_pinned)
		{
			shown.push_back(&row);
			continue;
		}
		Bool match = needle.isEmpty();
		for (size_t c = 0; !match && c < row.size(); ++c)
			match = contains(row[c].text, needle);
		if (!match)
			match = contains(row.extra, needle);
		if (match)
			rest.push_back(&row);
	}
	if (s_sortColumn >= 0)
	{
		const Int column = s_sortColumn;
		const Bool descending = s_descending;
		std::stable_sort(rest.begin(), rest.end(), [column, descending](const Row *a, const Row *b)
		{
			if (column >= (Int)a->size() || column >= (Int)b->size())
				return false;
			const Int order = compareRows(*a, *b, column);
			return descending ? order > 0 : order < 0;
		});
	}
	shown.insert(shown.end(), rest.begin(), rest.end());

	GadgetListBoxReset(s_list);
	Int reselect = -1;
	for (const Row *row : shown)
	{
		Int index = -1;
		for (size_t c = 0; c < row->size(); ++c)
		{
			const Cell &cell = (*row)[c];
			if (c == 0)
				index = GadgetListBoxAddEntryText(s_list, cell.text, cell.color, -1, 0);
			else if (index >= 0 && !cell.text.isEmpty())
				GadgetListBoxAddEntryText(s_list, cell.text, cell.color, index, (Int)c);
			if (index >= 0 && cell.data != nullptr)
				GadgetListBoxSetItemData(s_list, cell.data, index, (Int)c);
		}
		if (index >= 0 && selected >= 0 && reselect < 0 && (*row)[0].data == selectedData && (*row)[0].text.compare(selectedText) == 0)
			reselect = index;
	}
	const Int count = GadgetListBoxGetNumEntries(s_list);
	if (reselect < 0 && selected >= 0 && count > 0)
		reselect = 0;
	if (reselect >= 0)
		GadgetListBoxSetSelected(s_list, reselect);
	if (count > 0)
		GadgetListBoxSetTopVisibleEntry(s_list, (std::min)(top, count - 1));
}

void drawHeader(GameWindow *window, WinInstanceData *instData)
{
	for (Int i = 0; i < s_count; ++i)
	{
		if (s_headers[i] == window)
		{
			const Int sort = i == s_sortColumn ? (s_descending ? 2 : 1) : 0;
			GadgetListBoxDrawHeaderCell(window, instData, 0, sort, i == 0, i == s_count - 1);
			return;
		}
	}
}

// The strip draws nothing itself; it keeps its search field on top and its header cells over the list columns.
void drawStrip(GameWindow *strip, WinInstanceData *)
{
	if (s_list == nullptr)
		return;
	Int x, y, width, height, listX, listY, listWidth, listHeight;
	strip->winGetScreenPosition(&x, &y);
	strip->winGetSize(&width, &height);
	s_list->winGetScreenPosition(&listX, &listY);
	s_list->winGetSize(&listWidth, &listHeight);
	if (s_search != nullptr)
		setScreenRect(s_search, x, y, width, scaled(FIELD));
	const Int headerY = y + height - scaled(HEADER);
	Int left = listX;
	for (Int i = 0; i < s_count; ++i)
	{
		// the last cell also covers the scroll bar column
		const Int cellWidth = i == s_count - 1 ? listX + listWidth - left : GadgetListBoxGetColumnWidth(s_list, i);
		setScreenRect(s_headers[i], left, headerY, cellWidth, scaled(HEADER));
		left += cellWidth;
	}
}

void giveBackCarvedHeight()
{
	if (s_list == nullptr || s_carvedHeight == 0)
		return;
	Int x, y, width, height;
	s_list->winGetScreenPosition(&x, &y);
	s_list->winGetSize(&width, &height);
	setScreenRect(s_list, x, y - s_carvedHeight, width, height + s_carvedHeight);
}

void forgetList()
{
	s_strip = nullptr;
	s_search = nullptr;
	for (GameWindow *&header : s_headers)
		header = nullptr;
	s_count = 0;
	s_list = nullptr;
	s_extraText = nullptr;
	s_rows.clear();
	s_pinned = 0;
	s_carvedHeight = 0;
}

WindowMsgHandledType stripSystem(GameWindow *strip, UnsignedInt msg, WindowMsgData mData1, WindowMsgData)
{
	GameWindow *control = reinterpret_cast<GameWindow *>(mData1);
	switch (msg)
	{
	case GWM_DESTROY:
		if (strip == s_strip)
			forgetList();
		return MSG_HANDLED;
	case GEM_UPDATE_TEXT:
		if (control != nullptr && control == s_search)
		{
			apply();
			return MSG_HANDLED;
		}
		break;
	case GBM_SELECTED:
		for (Int i = 0; i < s_count; ++i)
		{
			if (control != nullptr && control == s_headers[i])
			{
				s_descending = s_sortColumn == i ? !s_descending : FALSE;
				s_sortColumn = i;
				apply();
				return MSG_HANDLED;
			}
		}
		break;
	}
	return MSG_IGNORED;
}
}

void GenOnlineListViewAttach(GameWindow *listbox, const GenOnlineListColumn *columns, Int count, const char *hintLabel,
	const wchar_t *hintFallback, Bool carve, Int sortColumn, Bool descending)
{
	GenOnlineListViewDetach();
	if (listbox == nullptr)
		return;
	s_list = listbox;
	s_count = (std::min)((std::min)(count, GadgetListBoxGetNumColumns(listbox)), MAX_COLUMNS);
	s_sortColumn = sortColumn < s_count ? sortColumn : -1;
	s_descending = descending;

	Int x, y, width, height;
	listbox->winGetScreenPosition(&x, &y);
	listbox->winGetSize(&width, &height);
	const Int stripHeight = scaled(FIELD) + scaled(GAP) + scaled(HEADER);
	s_strip = TheWindowManager->winCreate(listbox->winGetParent(), WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, width, stripHeight, stripSystem, nullptr);
	if (s_strip == nullptr)
	{
		s_list = nullptr;
		return;
	}
	s_strip->winSetDrawFunc(drawStrip);
	if (carve)
	{
		setScreenRect(listbox, x, y + stripHeight, width, height - stripHeight);
		setScreenRect(s_strip, x, y, width, stripHeight);
		s_carvedHeight = stripHeight;
	}

	// the search field takes the font of the other text fields, the header cells the small label font
	GameFont *entryFont = TheHeaderTemplateManager->getFontFromTemplate("GOTextEntry");
	GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOLabelSmall");
	const Color white = GameMakeColor(255, 255, 255, 255);
	const Color black = GameMakeColor(0, 0, 0, 255);
	WinInstanceData entryInstance;
	entryInstance.init();
	entryInstance.m_style = GWS_ENTRY_FIELD;
	EntryData entryData;
	memset(&entryData, 0, sizeof(entryData));
	entryData.maxTextLen = 32;
	s_search = TheWindowManager->gogoGadgetTextEntry(s_strip, WIN_STATUS_ENABLED | WIN_STATUS_IMAGE, 0, 0, width, scaled(FIELD), &entryInstance, &entryData, entryFont, FALSE);
	if (s_search != nullptr)
	{
		if (entryFont != nullptr)
			GadgetTextEntrySetFont(s_search, entryFont);
		GenOnlineSetKitTextEntryArt(s_search);
		s_search->winSetEnabledTextColors(white, black);
		s_search->winSetHiliteTextColors(white, black);
		s_search->winSetDisabledTextColors(white, black);
		GenOnlineMakeKitSearchField(s_search, TheGameText->FETCH_OR_SUBSTITUTE(hintLabel, hintFallback));
	}

	for (Int i = 0; i < s_count; ++i)
	{
		WinInstanceData instance;
		instance.init();
		instance.m_style = GWS_PUSH_BUTTON | GWS_MOUSE_TRACK;
		s_headers[i] = TheWindowManager->gogoGadgetPushButton(s_strip, WIN_STATUS_ENABLED | WIN_STATUS_IMAGE, 0, 0, 1, scaled(HEADER), &instance, font, FALSE);
		if (s_headers[i] == nullptr)
		{
			s_count = i;
			break;
		}
		GadgetButtonSetText(s_headers[i], TheGameText->FETCH_OR_SUBSTITUTE(columns[i].label, columns[i].fallback));
		s_headers[i]->winSetDrawFunc(drawHeader);
	}
}

GameWindow *GenOnlineListViewStrip()
{
	return s_strip;
}

void GenOnlineListViewSetExtraText(GenOnlineListExtraText extraText)
{
	s_extraText = extraText;
}

void GenOnlineListViewRefresh(GameWindow *listbox, Int pinned)
{
	if (listbox == nullptr || listbox != s_list)
		return;
	s_pinned = pinned;
	snapshot();
	apply();
}

void GenOnlineListViewDetach()
{
	giveBackCarvedHeight();
	if (s_strip != nullptr)
		TheWindowManager->winDestroy(s_strip);
	forgetList();
}

UnsignedInt GenOnlineListViewTimeKey(Int year, Int month, Int day, Int hour, Int minute, Int second)
{
	// seconds from 2000 with every month 31 days long: wrong as a span, right as an order, and fits 32 bits until 2130
	const Int years = (std::max)(year - 2000, 0);
	return ((((UnsignedInt)(years * 12 + month) * 31 + day) * 24 + hour) * 60 + minute) * 60 + second;
}
