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

#include "GameClient/GenOnlineKitMessageBox.h"

#include "Common/NameKeyGenerator.h"
#include "GameClient/Gadget.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"

namespace
{
Bool isKitDialog(GameWindow *parent, const AsciiString &menuName)
{
	AsciiString headerName = menuName;
	headerName.concat("DialogHeader");
	return TheWindowManager->winGetWindowFromId(parent, TheNameKeyGenerator->nameToKey(headerName)) != nullptr;
}

void alignMessageLeft(GameWindow *message)
{
	if (message == nullptr)
		return;

	TextData *messageData = (TextData *)message->winGetUserData();
	if (messageData == nullptr)
		return;

	messageData->centered = FALSE;
}

void packButtonsRight(const GenOnlineMessageBoxButtons &buttons, const Int slotX[3], const Int slotY[3])
{
	Int noWidth, cancelWidth, buttonHeight;
	buttons.no->winGetSize(&noWidth, &buttonHeight);
	buttons.cancel->winGetSize(&cancelWidth, &buttonHeight);

	const Int gap = slotX[2] - (slotX[1] + noWidth);
	const Bool slotsOverlap = gap < 0;
	if (slotsOverlap)
		return;

	Int right = slotX[2] + cancelWidth;
	GameWindow *const rightToLeft[] = { buttons.cancel, buttons.no, buttons.yes, buttons.ok };
	for (GameWindow *button : rightToLeft)
	{
		if (button->winIsHidden())
			continue;

		Int buttonWidth;
		button->winGetSize(&buttonWidth, &buttonHeight);
		right -= buttonWidth;
		button->winSetPosition(right, slotY[2]);
		right -= gap;
	}
}
}

void GenOnlineArrangeKitMessageBox(GameWindow *parent, const AsciiString &menuName, GameWindow *message,
	const GenOnlineMessageBoxButtons &buttons, const Int slotX[3], const Int slotY[3])
{
	if (!isKitDialog(parent, menuName))
		return;

	alignMessageLeft(message);
	packButtonsRight(buttons, slotX, slotY);
}
