#include "PreRTS.h"

#include "GameClient/GenOnlineUIKit.h"

#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"
#include "Common/GOUIColors.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Image.h"
#include "GameClient/Mouse.h"

#include <algorithm>
#include <iterator>
#include <vector>

namespace
{
const Image *kitImage(const char *prefix, const char *piece)
{
	AsciiString name;
	name.format("%s%s", prefix, piece);
	return TheMappedImageCollection->findImageByName(name);
}

void drawBar(const char *prefix, const char *left, const char *center, const char *right, Int x, Int y, Int width, Int height)
{
	TheWindowManager->winDrawThreePieceImage(kitImage(prefix, left), kitImage(prefix, center), nullptr, kitImage(prefix, right), x, y, width, height);
}

// The clear button is a square at the right end of the field, inset from its edge.
void searchClearRect(GameWindow *entry, Int &left, Int &top, Int &size)
{
	Int x, y, width, height;
	entry->winGetScreenPosition(&x, &y);
	entry->winGetSize(&width, &height);
	const Int inset = (std::max)(2, height / 5);
	size = height - 2 * inset;
	left = x + width - inset - size;
	top = y + inset;
}

Bool searchClearHit(GameWindow *entry, Int mouseX, Int mouseY)
{
	Int left, top, size;
	searchClearRect(entry, left, top, size);
	return GadgetTextEntryGetText(entry).getLength() > 0 && mouseX >= left && mouseX < left + size && mouseY >= top && mouseY < top + size;
}

// An empty field shows its window text as a muted hint where the typed text starts.
void drawEntryHint(GameWindow *window, WinInstanceData *instData)
{
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	DisplayString *hint = instData->getTextDisplayString();
	if (hint == nullptr || hint->getTextLength() == 0)
	{
		return;
	}
	if (hint->getFont() != window->winGetFont())
	{
		hint->setFont(window->winGetFont());
	}
	hint->setWordWrap(0);
	IRegion2D clip;
	clip.lo.x = x;
	clip.lo.y = y;
	clip.hi.x = x + width;
	clip.hi.y = y + height;
	hint->setClipRegion(&clip);
	const Int textY = y + (height - TheWindowManager->winFontHeight(window->winGetFont())) / 2;
	hint->draw(x + GameWindowManager::winScaleLayoutSize(7), textY, GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255)), GameMakeColor(0, 0, 0, 255));
}

void drawEntry(GameWindow *window, WinInstanceData *instData)
{
	const GameWinDrawFunc entryDraw = BitIsSet(window->winGetStatus(), WIN_STATUS_IMAGE) ? TheWindowManager->getTextEntryImageDrawFunc() : TheWindowManager->getTextEntryDrawFunc();
	if (entryDraw != nullptr)
	{
		entryDraw(window, instData);
	}
}

void drawHintField(GameWindow *window, WinInstanceData *instData)
{
	drawEntry(window, instData);
	if (GadgetTextEntryGetText(window).getLength() == 0)
	{
		drawEntryHint(window, instData);
	}
}

void drawSearchField(GameWindow *window, WinInstanceData *instData)
{
	drawEntry(window, instData);
	if (GadgetTextEntryGetText(window).getLength() > 0)
	{
		Int left, top, size;
		searchClearRect(window, left, top, size);
		const MouseIO *mouse = TheMouse->getMouseStatus();
		const Color color = GenOnlineKitTextColor(searchClearHit(window, mouse->pos.x, mouse->pos.y));
		const Int pad = size / 4;
		const Real thickness = (Real)(std::max)(1, GameWindowManager::winScaleLayoutSize(1));
		TheDisplay->drawLine(left + pad, top + pad, left + size - pad, top + size - pad, thickness, color);
		TheDisplay->drawLine(left + pad, top + size - pad, left + size - pad, top + pad, thickness, color);
		return;
	}
	drawEntryHint(window, instData);
}

std::vector<std::vector<GameWindow *> > s_tabStrips;

Bool isOpenTab(GameWindow *tab)
{
	return tab != nullptr && BitIsSet(tab->winGetInstanceData()->getState(), WIN_STATE_SELECTED);
}

void drawStripTab(GameWindow *window, WinInstanceData *instData)
{
	const std::vector<GameWindow *> *strip = nullptr;
	size_t index = 0;
	for (const std::vector<GameWindow *> &candidate : s_tabStrips)
	{
		const std::vector<GameWindow *>::const_iterator it = std::find(candidate.begin(), candidate.end(), window);
		if (it != candidate.end())
		{
			strip = &candidate;
			index = (size_t)(it - candidate.begin());
			break;
		}
	}
	if (strip == nullptr)
	{
		return;
	}
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Bool open = isOpenTab(window);
	const Bool enabled = BitIsSet(window->winGetStatus(), WIN_STATUS_ENABLED);
	const Bool lit = enabled && !open && BitIsSet(instData->getState(), WIN_STATE_HILITED);
	const Bool nextOpen = index + 1 < strip->size() && isOpenTab((*strip)[index + 1]);
	GenOnlineDrawKitStripTab(x, y, width, height, index == 0, open, nextOpen, lit);

	DisplayString *text = instData->getTextDisplayString();
	if (text == nullptr || text->getTextLength() == 0)
	{
		return;
	}
	if (text->getFont() != window->winGetFont())
	{
		text->setFont(window->winGetFont());
	}
	text->setWordWrap(0);
	Color textColor = window->winGetEnabledTextColor();
	Color dropColor = window->winGetEnabledTextBorderColor();
	if (!enabled)
	{
		textColor = window->winGetDisabledTextColor();
		dropColor = window->winGetDisabledTextBorderColor();
	}
	else if (lit)
	{
		textColor = window->winGetHiliteTextColor();
		dropColor = window->winGetHiliteTextBorderColor();
	}
	Int textWidth, textHeight;
	text->getSize(&textWidth, &textHeight);
	text->draw(x + (width - textWidth) / 2, y + (height - textHeight) / 2, textColor, dropColor);
}

WindowMsgHandledType inputSearchField(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	if (msg == GWM_LEFT_DOWN || msg == GWM_LEFT_UP)
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		if (searchClearHit(window, mouse->pos.x, mouse->pos.y))
		{
			if (msg == GWM_LEFT_DOWN)
			{
				GenOnlinePlayKitClick();
				GadgetTextEntrySetText(window, UnicodeString::TheEmptyString);
				TheWindowManager->winSendSystemMsg(window->winGetOwner(), GEM_UPDATE_TEXT, (WindowMsgData)window, 0);
			}
			return MSG_HANDLED;
		}
	}
	return GadgetTextEntryInput(window, msg, mData1, mData2);
}
}

void GenOnlineDrawKitButton(Int left, Int top, Int width, Int height, Bool lit)
{
	drawBar(lit ? "Buttons-HiLite-" : "Buttons-", "Left", "Middle", "Right", left, top, width, height);
}

void GenOnlineDrawKitButtonSegment(Int left, Int top, Int width, Int height, Bool lit, Bool plainLeft, Bool plainRight, Bool disabled)
{
	drawBar(disabled ? "Buttons-Disabled-" : lit ? "Buttons-HiLite-" : "Buttons-", plainLeft ? "Middle" : "Left", "Middle", plainRight ? "Middle" : "Right", left, top, width, height);
}

void GenOnlineDrawKitTab(Int left, Int top, Int width, Int height, Bool open, Bool lit, Bool plainLeft, Bool plainRight)
{
	// Art without tab hover images keeps the enabled art of a tab under the mouse.
	const Bool hover = lit && kitImage("RadioButtonHover", "Left") != nullptr;
	drawBar(open ? "RadioButtonHilighted" : hover ? "RadioButtonHover" : "RadioButtonEnabled", plainLeft && !open ? "Middle" : "Left", "Middle",
		plainRight && !open ? "Middle" : "Right", left, top, width, height);
}

void GenOnlineSetKitTabEnds(GameWindow *tab, Bool plainLeft, Bool plainRight)
{
	// A radio button keeps its right end in image slot 2, a push button in slot 6.
	const Int rightSlot = BitIsSet(tab->winGetStyle(), GWS_RADIO_BUTTON) ? 2 : 6;
	const char *prefixes[] = { "RadioButtonEnabled", "RadioButtonHover", "RadioButtonDisabled" };
	for (Int state = 0; state < 3; ++state)
	{
		const Image *left = kitImage(prefixes[state], plainLeft ? "Middle" : "Left");
		const Image *right = kitImage(prefixes[state], plainRight ? "Middle" : "Right");
		if (left == nullptr || right == nullptr)
		{
			continue;
		}
		if (state == 0)
		{
			tab->winSetEnabledImage(0, left);
			tab->winSetEnabledImage(rightSlot, right);
		}
		else if (state == 1)
		{
			tab->winSetHiliteImage(0, left);
			tab->winSetHiliteImage(rightSlot, right);
		}
		else
		{
			tab->winSetDisabledImage(0, left);
			tab->winSetDisabledImage(rightSlot, right);
		}
	}
}

void GenOnlineDrawKitStripTab(Int x, Int y, Int width, Int height, Bool first, Bool open, Bool nextOpen, Bool lit)
{
	const Int line = (std::max)(1, GadgetListBoxGetKitScrollLineWidth());
	const Color frame = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	const Color edge = GOUIColor(GOUICOLOR_LINE_HILITE, GameMakeColor(98, 109, 250, 255));
	if (lit)
	{
		TheWindowManager->winFillRect(GameMakeColor(43, 52, 184, 96), 1.0f, x, y, x + width, y + height);
	}
	TheWindowManager->winFillRect(open ? edge : frame, 1.0f, x, y, x + width, y + line);
	if (!open)
	{
		TheWindowManager->winFillRect(frame, 1.0f, x, y + height - line, x + width, y + height);
	}
	if (first)
	{
		TheWindowManager->winFillRect(open ? edge : frame, 1.0f, x, y, x + line, y + height);
	}
	TheWindowManager->winFillRect(open || nextOpen ? edge : frame, 1.0f, x + width - line, y, x + width, y + height);
}

void GenOnlineJoinKitTabs(GameWindow *const *tabs, Int count, Int left, Int right, Int bottom)
{
	for (Int i = 0; i < count; ++i)
	{
		GameWindow *tab = tabs[i];
		if (tab == nullptr)
		{
			continue;
		}
		Int width, height;
		tab->winGetSize(&width, &height);
		const Int x = left + (right - left) * i / count;
		const Int nextX = left + (right - left) * (i + 1) / count;
		Int parentX = 0;
		Int parentY = 0;
		if (GameWindow *parent = tab->winGetParent())
		{
			parent->winGetScreenPosition(&parentX, &parentY);
		}
		tab->winSetPosition(x - parentX, bottom - height - parentY);
		tab->winSetSize(nextX - x, height);
		tab->winSetDrawFunc(drawStripTab);
	}
	std::vector<GameWindow *> strip;
	std::copy_if(tabs, tabs + count, std::back_inserter(strip), [](GameWindow *tab) { return tab != nullptr; });
	// A menu builds its tabs again each time it opens, so a strip that shares a window with the new one is stale.
	s_tabStrips.erase(std::remove_if(s_tabStrips.begin(), s_tabStrips.end(), [&strip](const std::vector<GameWindow *> &old)
		{
			return std::find_first_of(old.begin(), old.end(), strip.begin(), strip.end()) != old.end();
		}), s_tabStrips.end());
	s_tabStrips.push_back(strip);
}

void GenOnlineDrawKitRow(Int left, Int top, Int right, Int bottom, Bool underMouse)
{
	drawBar(underMouse ? "ListBoxHiliteSelectedItem" : "ListBoxHiliteItem", "LeftEnd", "RepeatingCenter", "RightEnd", left, top, right - left, bottom - top);
}

Color GenOnlineKitTextColor(Bool lit)
{
	return lit ? GOUIColor(GOUICOLOR_HILITE, GameMakeColor(186, 255, 12, 255)) : GameMakeColor(255, 255, 255, 255);
}

void GenOnlinePlayKitClick()
{
	AudioEventRTS click("GUIClick");
	if (TheAudio != nullptr)
	{
		TheAudio->addAudioEvent(&click);
	}
}

void GenOnlineMakeKitSearchField(GameWindow *entry, const UnicodeString &hint)
{
	if (entry == nullptr)
	{
		return;
	}
	entry->winSetText(hint);
	entry->winSetDrawFunc(drawSearchField);
	entry->winSetInputFunc(inputSearchField);
}

void GenOnlineSetKitFieldHint(GameWindow *entry, const UnicodeString &hint)
{
	if (entry == nullptr)
	{
		return;
	}
	entry->winSetText(hint);
	entry->winSetDrawFunc(drawHintField);
}

void GenOnlineSetKitTextEntryArt(GameWindow *entry)
{
	static const char *const pieces[4] = { "LeftEnd", "RightEnd", "RepeatingCenter", "SmallRepeatingCenter" };
	for (Int i = 0; i < 4; ++i)
	{
		entry->winSetEnabledImage(i, kitImage("TextEntryEnabled", pieces[i]));
		entry->winSetDisabledImage(i, kitImage("TextEntryDisabled", pieces[i]));
		entry->winSetHiliteImage(i, kitImage("TextEntryHilite", pieces[i]));
	}
}
