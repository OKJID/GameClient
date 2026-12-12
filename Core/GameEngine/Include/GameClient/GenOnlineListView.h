#pragma once

#include "Lib/BaseType.h"

class GameWindow;

struct GenOnlineListColumn
{
	const char *label;			///< string key of the header
	const wchar_t *fallback;	///< header text without that string
};

// A search field and one sortable header cell per list column over a list box. With carve the list gives up the room at
// its top for them; without it the caller places GenOnlineListViewStrip itself.
void GenOnlineListViewAttach(GameWindow *listbox, const GenOnlineListColumn *columns, Int count, const char *hintLabel,
	const wchar_t *hintFallback, Bool carve, Int sortColumn = -1, Bool descending = FALSE);
GameWindow *GenOnlineListViewStrip();
// After each fill of the list: keeps its first pinned rows in place and filters and sorts the others.
// A column past the first sorts by the number in its item data when a row has one, else by its text.
/// Text a row is also found by in the search without showing it, read from the freshly filled list before its sort.
typedef UnicodeString (*GenOnlineListExtraText)(GameWindow *listbox, Int row);
void GenOnlineListViewSetExtraText(GenOnlineListExtraText extraText);
void GenOnlineListViewRefresh(GameWindow *listbox, Int pinned);
void GenOnlineListViewDetach();
// A packed time that sorts in time order, for the item data of a date column.
UnsignedInt GenOnlineListViewTimeKey(Int year, Int month, Int day, Int hour, Int minute, Int second);
