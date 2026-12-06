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

///////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Lib/BaseType.h"
#include "GameNetwork/NetworkDefs.h"

class DisplayString;

// What one remote player of the match shows in the player view of the overlay and in the Diplomacy tab of the in-game panel.
struct GenOnlineSlotConnection
{
	Bool used = FALSE;
	Int bars = -1;
	Bool slowPc = FALSE;
	Int pingMs = 0;
	Real lossPercent = 0.0f;
	Real latePercent = 0.0f;
	Int stalls = 0;
	Int lossSeverity = 0;
	Int lateSeverity = 0;
	Int stallSeverity = 0;
};

// The input delay of the match with its trend, and the connection of every slot.
struct GenOnlineMatchConnection
{
	Int delayMs = 0;
	// 1 while the delay rose recently, -1 while it lowered recently, 0 when steady.
	Int trend = 0;
	Bool stalled = FALSE;
	Bool qualityValid = FALSE;
	Int qualityLevel = 0;
	GenOnlineSlotConnection slots[MAX_SLOTS];
};

// Reads the connection data of the running online match. FALSE when there is none.
Bool GenOnlineReadMatchConnection(GenOnlineMatchConnection& out);

// Draws the overlay in the given mode with the font of the given string. Mode 1 is the player view and mode 2 is the dev view.
void GenOnlineDrawNetworkOverlay(Int mode, DisplayString *fontSource, Int gameTimeDropColor);

// Frees the display strings the overlay keeps between frames.
void GenOnlineReleaseNetworkOverlay();
