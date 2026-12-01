#include "PreRTS.h"

#include "GameClient/GenOnlineUIKit.h"

#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"
#include "Common/GOUIColors.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Image.h"
#include "GameClient/Mouse.h"

#include <algorithm>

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

void drawSearchField(GameWindow *window, WinInstanceData *instData)
{
	const GameWinDrawFunc entryDraw = BitIsSet(window->winGetStatus(), WIN_STATUS_IMAGE) ? TheWindowManager->getTextEntryImageDrawFunc() : TheWindowManager->getTextEntryDrawFunc();
	if (entryDraw != nullptr)
	{
		entryDraw(window, instData);
	}
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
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
