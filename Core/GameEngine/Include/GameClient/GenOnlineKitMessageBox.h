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

#pragma once

#include "Lib/BaseType.h"
#include "Common/AsciiString.h"

class GameWindow;

struct GenOnlineMessageBoxButtons
{
	GameWindow *ok;
	GameWindow *yes;
	GameWindow *no;
	GameWindow *cancel;
};

// Gives a message box of the GenOnline UI kit its look: the message lines up left under the title and the shown buttons sit
// together at the right edge. The kit marks its dialogs with a DialogHeader window, and a layout without one keeps the
// placement of its own button slots, so the message boxes of mods and of Control Bar Pro look as their authors laid them out.
void GenOnlineArrangeKitMessageBox(GameWindow *parent, const AsciiString &menuName, GameWindow *message,
	const GenOnlineMessageBoxButtons &buttons, const Int slotX[3], const Int slotY[3]);
