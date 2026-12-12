#include "PreRTS.h"

#include "GameClient/GenOnlineContextMenu.h"

#include "Common/GOUIColors.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/GenOnlineMenuColor.h"
#include "GameClient/GenOnlineMiniProfile.h"
#include "GameClient/GenOnlineUIKit.h"

#include <algorithm>
#include <cwchar>
#include <vector>

namespace
{
// These sizes are layout units of the 800x600 screen.
const Int MENU_INSET = 4;
const Int TEXT_PADDING = 8;
const Int MENU_MIN_WIDTH = 80;
const Int SHADOW_OFFSET = 4;

Int scaleX(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getWidth(), 800);
}

Int scaleY(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getHeight(), 600);
}

Int textWidth(DisplayString *string)
{
	Int width = 0, height = 0;
	if (string != nullptr)
	{
		string->getSize(&width, &height);
	}
	return width;
}

Bool endsWith(const AsciiString &name, const char *suffix)
{
	const Int nameLength = name.getLength();
	const Int suffixLength = static_cast<Int>(strlen(suffix));
	return nameLength >= suffixLength && strcmp(name.str() + nameLength - suffixLength, suffix) == 0;
}

// Delete, report, block, remove friend and the staff actions take something away or flag someone, so they read as destructive, while unblock and add friend do not.
Bool isDestructive(GameWindow *button)
{
	WinInstanceData *data = button->winGetInstanceData();
	const AsciiString &name = data->m_decoratedNameString;
	if (endsWith(name, ":ButtonDelete") || endsWith(name, ":ButtonReport") || endsWith(name, ":ButtonKick") || endsWith(name, ":ButtonMute") || endsWith(name, ":ButtonBan"))
	{
		return TRUE;
	}
	if (endsWith(name, ":ButtonIgnore") || endsWith(name, ":ButtonBlock"))
	{
		return wcscmp(data->getText().str(), L"Unblock") != 0;
	}
	if (endsWith(name, ":ButtonFriend"))
	{
		return wcscmp(data->getText().str(), L"Remove friend") == 0;
	}
	return FALSE;
}

// The menu of a player shows the card of that player in place of the title, so the entries and the panel move to fit the card each frame as its stats arrive.
Bool layoutCard(GameWindow *window, GenOnlinePlayerCardInfo &info, Int &cardHeight)
{
	if (!GenOnlineContextMenuPlayer(window, &info.user, &info.name))
	{
		return FALSE;
	}
	Int width, height;
	window->winGetSize(&width, &height);
	const Int insetX = scaleX(MENU_INSET);
	const Int insetY = scaleY(MENU_INSET);
	const Int innerWidth = (std::max)(width - 2 * insetX, GenOnlinePlayerCardHeaderWidth());
	cardHeight = GenOnlineDrawPlayerCardHeader(info, 0, 0, innerWidth, FALSE);
	Int rowTop = height;
	Bool anyRow = FALSE;
	for (GameWindow *child = window->winGetChild(); child != nullptr; child = child->winGetNext())
	{
		if (!child->winIsHidden())
		{
			Int childX, childY;
			child->winGetPosition(&childX, &childY);
			rowTop = (std::min)(rowTop, childY);
			anyRow = TRUE;
		}
	}
	const Int shift = insetY + cardHeight + insetY - rowTop;
	const Int grow = innerWidth + 2 * insetX - width;
	if (!anyRow || (shift == 0 && grow == 0))
	{
		return TRUE;
	}
	for (GameWindow *child = window->winGetChild(); child != nullptr; child = child->winGetNext())
	{
		Int childX, childY;
		child->winGetPosition(&childX, &childY);
		child->winSetPosition(childX, childY + shift);
		if (grow != 0 && BitIsSet(child->winGetStyle(), GWS_PUSH_BUTTON))
		{
			Int childWidth, childHeight;
			child->winGetSize(&childWidth, &childHeight);
			child->winSetSize(childWidth + grow, childHeight);
		}
	}
	window->winSetSize(width + grow, height + shift);
	Int x, y;
	window->winGetPosition(&x, &y);
	window->winSetPosition((std::max)(0, (std::min)(x, (Int)TheDisplay->getWidth() - (width + grow))), (std::max)(0, (std::min)(y, (Int)TheDisplay->getHeight() - (height + shift))));
	return TRUE;
}

void drawMenuPanel(GameWindow *window, WinInstanceData *instData)
{
	GenOnlinePlayerCardInfo card;
	Int cardHeight = 0;
	const Bool hasCard = layoutCard(window, card, cardHeight);
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Int shadow = scaleX(SHADOW_OFFSET);
	TheWindowManager->winFillRect(GameMakeColor(0, 0, 0, 128), 1.0f, x + shadow, y + shadow, x + width + shadow, y + height + shadow);
	TheWindowManager->winFillRect(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), 1.0f, x, y, x + width, y + height);
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	GadgetListBoxDrawKitFrame(line, x, y, width, height);

	if (hasCard)
	{
		const Int insetX = scaleX(MENU_INSET);
		const Int insetY = scaleY(MENU_INSET);
		GenOnlineDrawPlayerCardHeader(card, x + insetX, y + insetY, width - 2 * insetX, TRUE);
		TheWindowManager->winFillRect(line, 1.0f, x + insetX, y + insetY + cardHeight, x + width - insetX, y + insetY + cardHeight + (std::max)(1, scaleY(1) / 2));
		return;
	}

	DisplayString *title = instData->getTextDisplayString();
	if (title == nullptr || title->getTextLength() == 0)
	{
		return;
	}
	GameWindow *first = window->winGetChild();
	Int rowTop = y + height;
	for (GameWindow *child = first; child != nullptr; child = child->winGetNext())
	{
		if (!child->winIsHidden())
		{
			Int childX, childY;
			child->winGetScreenPosition(&childX, &childY);
			rowTop = (std::min)(rowTop, childY);
		}
	}
	Int titleWidth, titleHeight;
	title->getSize(&titleWidth, &titleHeight);
	const Int inset = scaleY(MENU_INSET);
	const Int headerBottom = rowTop - inset;
	const Int textY = y + inset + (headerBottom - y - inset - titleHeight) / 2;
	title->draw(x + scaleX(MENU_INSET) + scaleX(TEXT_PADDING), textY, GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255)), GameMakeColor(0, 0, 0, 255));
	TheWindowManager->winFillRect(line, 1.0f, x + scaleX(MENU_INSET), headerBottom, x + width - scaleX(MENU_INSET), headerBottom + (std::max)(1, scaleY(1) / 2));
}

void drawMenuItem(GameWindow *window, WinInstanceData *instData)
{
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Bool enabled = BitIsSet(window->winGetStatus(), WIN_STATUS_ENABLED);
	const Bool lit = enabled && BitIsSet(instData->getState(), WIN_STATE_HILITED);
	const Bool destructive = isDestructive(window);

	if (lit)
	{
		GenOnlineDrawKitRow(x, y, x + width, y + height, TRUE);
	}

	DisplayString *text = instData->getTextDisplayString();
	if (text == nullptr)
	{
		return;
	}
	Int textW, textH;
	text->getSize(&textW, &textH);
	Color color = GenOnlineMenuTextColor(destructive, lit);
	if (!enabled)
	{
		color = GOUIColor(GOUICOLOR_DISABLED, GameMakeColor(127, 127, 127, 255));
	}
	text->draw(x + scaleX(TEXT_PADDING), y + (height - textH) / 2, color, GameMakeColor(0, 0, 0, 255));
}
}

void GenOnlineStyleContextMenu(GameWindow *menu, const UnicodeString &title)
{
	if (menu == nullptr)
	{
		return;
	}
	// A hover card under a menu that opens would overlap it, so the card closes.
	GenOnlineHidePlayerCard();

	std::vector<GameWindow *> rows;
	for (GameWindow *child = menu->winGetChild(); child != nullptr; child = child->winGetNext())
	{
		if (BitIsSet(child->winGetStyle(), GWS_PUSH_BUTTON) && !child->winIsHidden())
		{
			rows.push_back(child);
		}
	}
	std::sort(rows.begin(), rows.end(), [](GameWindow *a, GameWindow *b)
		{
			Int ax, ay, bx, by;
			a->winGetPosition(&ax, &ay);
			b->winGetPosition(&bx, &by);
			return ay < by;
		});

	// The title and the rows take the regular label font of the online menus, so the menu reads at the size of the lists it opens from.
	GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOLabelRegular");
	if (font == nullptr && !rows.empty())
	{
		font = rows.front()->winGetFont();
	}
	for (GameWindow *row : rows)
	{
		if (font != nullptr)
		{
			row->winSetFont(font);
		}
		// Push buttons show their labels in capitals, a menu entry reads in sentence case.
		const UnicodeString label = row->winGetText();
		UnicodeString sentence;
		for (Int i = 0; i < label.getLength(); ++i)
		{
			const WideChar c = label.getCharAt(i);
			sentence.concat((WideChar)(i == 0 ? towupper(c) : towlower(c)));
		}
		row->winSetText(sentence);
	}
	menu->winSetText(title);
	DisplayString *titleString = menu->winGetInstanceData()->getTextDisplayString();
	if (titleString != nullptr && font != nullptr)
	{
		titleString->setFont(font);
	}
	menu->winSetDrawFunc(drawMenuPanel);

	const Int insetX = scaleX(MENU_INSET);
	const Int insetY = scaleY(MENU_INSET);
	const Int padding = 2 * scaleX(TEXT_PADDING);
	// The menu fits its entries rather than the layout width, and each row is its text with a small margin.
	Int width = scaleX(MENU_MIN_WIDTH);
	Int rowHeight = 0;
	for (GameWindow *row : rows)
	{
		Int textW = 0, textH = 0;
		DisplayString *text = row->winGetInstanceData()->getTextDisplayString();
		if (text != nullptr)
		{
			text->getSize(&textW, &textH);
		}
		rowHeight = (std::max)(rowHeight, textH + scaleY(4));
		width = (std::max)(width, textWidth(row->winGetInstanceData()->getTextDisplayString()) + padding);
	}
	const Bool hasTitle = title.getLength() > 0;
	if (hasTitle)
	{
		width = (std::max)(width, textWidth(menu->winGetInstanceData()->getTextDisplayString()) + padding);
	}

	Int top = insetY + (hasTitle ? rowHeight + insetY : 0);
	for (GameWindow *row : rows)
	{
		row->winSetPosition(insetX, top);
		row->winSetSize(width, rowHeight);
		row->winSetDrawFunc(drawMenuItem);
		top += rowHeight;
	}
	menu->winSetSize(width + 2 * insetX, top + insetY);
}
