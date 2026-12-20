#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineLobbyFilterMenu.h"

#include "Common/GOUIColors.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"

#include <vector>

namespace
{
// Layout sizes in 800x600 units.
constexpr Int ROW = 20;
constexpr Int PADDING = 8;
constexpr Int BOX = 8;

enum RowKind
{
	ROW_MODE,		///< one kind of game, only one of these rows is on
	ROW_TOGGLE,
	ROW_CLEAR,
};

struct Row
{
	RowKind kind;
	Int value;		///< the toggle index, or the GenOnlineLobbyMode
	Int top = 0;
	Int bottom = 0;
};

GameWindow *s_button = nullptr;
GameWindow *s_popup = nullptr;
GameWindow *s_catcher = nullptr;
DisplayString *s_text = nullptr;
GenOnlineLobbyFilterChangedFunc s_onChange = nullptr;
std::vector<Row> s_rows;

Int scaled(Int units)
{
	return GameWindowManager::winScaleLayoutSize(units);
}

template <class Filter> auto &toggle(Filter &filter, Int index)
{
	switch (index)
	{
	case 0: return filter.openSlots;
	case 1: return filter.hidePassworded;
	case 2: return filter.anticheatOnly;
	case 3: return filter.rankedOnly;
	default: return filter.sameGame;
	}
}

UnicodeString toggleText(Int index)
{
	switch (index)
	{
	case 0: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterOpenSlots", L"Open slots");
	case 1: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterHidePassworded", L"No password");
	case 2: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterAnticheat", L"Easy Anti-Cheat");
	case 3: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterRanked", L"Record stats");
	default:
#if RTS_GENERALS
		return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterSameGameGenerals", L"Generals only");
#else
		return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterSameGameZeroHour", L"Zero Hour only");
#endif
	}
}

UnicodeString modeText(Int mode)
{
	switch (mode)
	{
	case GENONLINE_LOBBY_MODE_1V1: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterMode1v1", L"1v1");
	case GENONLINE_LOBBY_MODE_TEAM: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterModeTeam", L"Team");
	case GENONLINE_LOBBY_MODE_FFA: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterModeFFA", L"FFA");
	case GENONLINE_LOBBY_MODE_AOD: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterModeAOD", L"AOD");
	default: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterModeAll", L"All types");
	}
}

UnicodeString rowText(const Row &row)
{
	if (row.kind == ROW_MODE)
	{
		return modeText(row.value);
	}
	if (row.kind == ROW_TOGGLE)
	{
		return toggleText(row.value);
	}
	return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilterClear", L"Clear filters");
}

Int textWidth(const UnicodeString &text)
{
	Int width = 0, height = 0;
	s_text->setText(text);
	s_text->getSize(&width, &height);
	return width;
}

void buildRows()
{
	s_rows.clear();
	for (Int mode = 0; mode < GENONLINE_LOBBY_MODE_COUNT; ++mode)
	{
		s_rows.push_back({ ROW_MODE, mode });
	}
	for (Int i = 0; i < 5; ++i)
	{
		s_rows.push_back({ ROW_TOGGLE, i });
	}
	s_rows.push_back({ ROW_CLEAR, 0 });
}

void closePopup()
{
	if (s_popup != nullptr)
	{
		TheWindowManager->winDestroy(s_popup);
		s_popup = nullptr;
	}
	if (s_catcher != nullptr)
	{
		TheWindowManager->winDestroy(s_catcher);
		s_catcher = nullptr;
	}
}

void apply(const GenOnlineLobbyFilter &filter)
{
	GenOnlineServicesManager::Settings.Lobby_SetFilter(filter);
	if (s_onChange != nullptr)
	{
		s_onChange();
	}
}

void choose(const Row &row)
{
	GenOnlineLobbyFilter filter = GenOnlineServicesManager::Settings.Lobby_Filter();
	switch (row.kind)
	{
	case ROW_MODE:
		filter.mode = row.value;
		break;
	case ROW_TOGGLE:
		toggle(filter, row.value) = !toggle(filter, row.value);
		break;
	case ROW_CLEAR:
		filter = GenOnlineLobbyFilter();
		break;
	default:
		return;
	}
	apply(filter);
}

Bool rowIsOn(const Row &row, const GenOnlineLobbyFilter &filter)
{
	return row.kind == ROW_MODE ? filter.mode == row.value : row.kind == ROW_TOGGLE && toggle(filter, row.value);
}

const Row *rowAt(Int x, Int y)
{
	if (s_popup == nullptr)
	{
		return nullptr;
	}
	Int left, top, width, height;
	s_popup->winGetScreenPosition(&left, &top);
	s_popup->winGetSize(&width, &height);
	if (x < left || x >= left + width)
	{
		return nullptr;
	}
	for (const Row &row : s_rows)
	{
		if (y >= row.top && y < row.bottom)
		{
			return &row;
		}
	}
	return nullptr;
}

void drawPopup(GameWindow *window, WinInstanceData *)
{
	if (s_text == nullptr || s_button == nullptr)
	{
		return;
	}
	const GenOnlineLobbyFilter &filter = GenOnlineServicesManager::Settings.Lobby_Filter();
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	const Color muted = GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
	const Color accent = GOUIColor(GOUICOLOR_HILITE, GameMakeColor(255, 194, 15, 255));
	const Int padding = scaled(PADDING);
	const Int rowHeight = scaled(ROW);
	const Int box = scaled(BOX);

	Int widest = 0;
	for (const Row &row : s_rows)
	{
		widest = (std::max)(widest, textWidth(rowText(row)));
	}
	Int buttonX, buttonY, buttonWidth, buttonHeight;
	s_button->winGetScreenPosition(&buttonX, &buttonY);
	s_button->winGetSize(&buttonWidth, &buttonHeight);
	const Int width = (std::max)(buttonWidth, 2 * padding + box + scaled(6) + widest);
	const Int height = (Int)s_rows.size() * rowHeight + 2 * scaled(3);
	const Int left = (std::max<Int>)(0, (std::min<Int>)(buttonX + buttonWidth - width, (Int)TheDisplay->getWidth() - width));
	const Int top = (std::max<Int>)(0, (std::min<Int>)(buttonY + buttonHeight + scaled(2), (Int)TheDisplay->getHeight() - height));
	Int parentX = 0, parentY = 0;
	if (window->winGetParent() != nullptr)
	{
		window->winGetParent()->winGetScreenPosition(&parentX, &parentY);
	}
	window->winSetPosition(left - parentX, top - parentY);
	window->winSetSize(width, height);

	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(line, left, top, width, height);

	Int y = top + scaled(3);
	for (Row &row : s_rows)
	{
		row.top = y;
		row.bottom = y + rowHeight;
		y += rowHeight;
		Int textW = 0, textH = 0;
		s_text->setText(rowText(row));
		s_text->getSize(&textW, &textH);
		const Int textY = row.top + (rowHeight - textH) / 2;
		const Bool enabled = row.kind != ROW_CLEAR || filter.ActiveCount() > 0;
		const Bool hot = enabled && mouse->pos.x >= left && mouse->pos.x < left + width && mouse->pos.y >= row.top && mouse->pos.y < row.bottom;
		if (hot)
		{
			GenOnlineDrawKitRow(left + scaled(2), row.top, left + width - scaled(2), row.bottom, TRUE);
		}
		Int textX = left + padding;
		if (row.kind != ROW_CLEAR)
		{
			const Int boxTop = row.top + (rowHeight - box) / 2;
			TheWindowManager->winOpenRect(hot ? accent : muted, 1.0f, textX, boxTop, textX + box, boxTop + box);
			if (rowIsOn(row, filter))
			{
				const Int inset = (std::max)(2, box / 4);
				TheWindowManager->winFillRect(accent, 1.0f, textX + inset, boxTop + inset, textX + box - inset, boxTop + box - inset);
			}
			textX += box + scaled(6);
		}
		const Color color = !enabled ? GOUIColor(GOUICOLOR_DISABLED, GameMakeColor(96, 100, 120, 255)) : GenOnlineKitTextColor(hot);
		s_text->draw(textX, textY, color, GameMakeColor(0, 0, 0, 255));
	}
}

WindowMsgHandledType inputPopup(GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	const MouseIO *mouse = TheMouse->getMouseStatus();
	switch (msg)
	{
	case GWM_CHAR:
		if (mData1 == KEY_ESC)
		{
			if (BitIsSet(mData2, KEY_STATE_UP))
			{
				closePopup();
			}
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	case GWM_LEFT_DOWN:
		if (rowAt(mouse->pos.x, mouse->pos.y) != nullptr)
		{
			GenOnlinePlayKitClick();
		}
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	{
		// The menu stays open, so the player can change several toggles in a row.
		const Row *row = rowAt(mouse->pos.x, mouse->pos.y);
		if (row != nullptr)
		{
			const Row chosen = *row;
			choose(chosen);
		}
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

// A full screen window under the menu, a click anywhere else closes only the menu.
WindowMsgHandledType inputCatcher(GameWindow *, UnsignedInt msg, WindowMsgData, WindowMsgData)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	case GWM_RIGHT_UP:
		closePopup();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

void openPopup()
{
	if (s_button == nullptr || s_popup != nullptr)
	{
		return;
	}
	GameWindow *root = s_button;
	while (root->winGetParent() != nullptr)
	{
		root = root->winGetParent();
	}
	buildRows();
	s_catcher = TheWindowManager->winCreate(root, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(), nullptr, nullptr);
	s_popup = TheWindowManager->winCreate(root, WIN_STATUS_ENABLED, 0, 0, scaled(120), scaled(ROW), nullptr, nullptr);
	if (s_catcher != nullptr)
	{
		s_catcher->winSetInputFunc(inputCatcher);
	}
	if (s_popup != nullptr)
	{
		s_popup->winSetInputFunc(inputPopup);
		s_popup->winSetDrawFunc(drawPopup);
		TheWindowManager->winSetFocus(s_popup);
	}
}

UnicodeString buttonText()
{
	const Int active = GenOnlineServicesManager::Settings.Lobby_Filter().ActiveCount();
	const UnicodeString label = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFilters", L"Filters");
	if (active == 0)
	{
		return label;
	}
	UnicodeString text;
	text.format(L"%ls (%d)", label.str(), active);
	return text;
}

void drawButton(GameWindow *window, WinInstanceData *)
{
	if (s_text == nullptr)
	{
		return;
	}
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Bool lit = s_popup != nullptr || (mouse->pos.x >= x && mouse->pos.x < x + width && mouse->pos.y >= y && mouse->pos.y < y + height);
	GenOnlineDrawKitButton(x, y, width, height, lit);
	Int textW = 0, textH = 0;
	s_text->setText(buttonText());
	s_text->getSize(&textW, &textH);
	const Color color = GenOnlineServicesManager::Settings.Lobby_Filter().ActiveCount() > 0
		? GOUIColor(GOUICOLOR_HILITE, GameMakeColor(255, 194, 15, 255)) : GenOnlineKitTextColor(lit);
	s_text->draw(x + (width - textW) / 2, y + (height - textH) / 2, color, GameMakeColor(0, 0, 0, 255));
}

WindowMsgHandledType inputButton(GameWindow *, UnsignedInt msg, WindowMsgData, WindowMsgData)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
		GenOnlinePlayKitClick();
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (s_popup != nullptr)
		{
			closePopup();
		}
		else
		{
			openPopup();
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}
}

GameWindow *GenOnlineLobbyFilterCreate(GameWindow *parent, GenOnlineLobbyFilterChangedFunc onChange)
{
	GenOnlineLobbyFilterDestroy();
	if (parent == nullptr)
	{
		return nullptr;
	}
	s_onChange = onChange;
	s_text = TheDisplayStringManager->newDisplayString();
	GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOLabelRegular");
	if (font != nullptr)
	{
		s_text->setFont(font);
	}
	s_text->setWordWrap(0);
	s_button = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED, 0, 0, scaled(72), scaled(20), nullptr, nullptr);
	if (s_button != nullptr)
	{
		s_button->winSetInputFunc(inputButton);
		s_button->winSetDrawFunc(drawButton);
		s_button->winSetTooltip(TheGameText->FETCH_OR_SUBSTITUTE("TOOLTIP:GOFilters", L"Show only the games that match the filters"));
	}
	return s_button;
}

void GenOnlineLobbyFilterDestroy()
{
	closePopup();
	s_button = nullptr;
	s_onChange = nullptr;
	s_rows.clear();
	if (s_text != nullptr)
	{
		TheDisplayStringManager->freeDisplayString(s_text);
		s_text = nullptr;
	}
}
