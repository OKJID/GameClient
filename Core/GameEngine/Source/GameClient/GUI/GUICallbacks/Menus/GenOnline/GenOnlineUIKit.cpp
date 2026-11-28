#include "PreRTS.h"

#include "GameClient/GenOnlineUIKit.h"

#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"
#include "Common/GOUIColors.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Image.h"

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
}

void GenOnlineDrawKitButton(Int left, Int top, Int width, Int height, Bool lit)
{
	drawBar(lit ? "Buttons-HiLite-" : "Buttons-", "Left", "Middle", "Right", left, top, width, height);
}

void GenOnlineDrawKitTab(Int left, Int top, Int width, Int height, Bool open, Bool lit)
{
	// The Retail style has no tab hover art, so a tab under the mouse keeps its enabled art there.
	const Bool hover = lit && kitImage("RadioButtonHover", "Left") != nullptr;
	drawBar(open ? "RadioButtonHilighted" : hover ? "RadioButtonHover" : "RadioButtonEnabled", "Left", "Middle", "Right", left, top, width, height);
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
