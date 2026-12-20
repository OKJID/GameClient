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

// Lets the external bot program see the game and give orders in bot runner mode.
//
// Every second of game time it:
//   1. writes  ClaudeBridge\state.json    (what the local player can see)
//   2. reads   ClaudeBridge\commands.txt  (orders from the bot), runs them, deletes the file
//
// Only active with -botRunner, so a normal game is unaffected. Orders go out as messages of the local player only.

class GenOnlineBotBridge
{
public:
	// Call once per logic frame, at the end of GameLogic::update().
	static void update();
};
