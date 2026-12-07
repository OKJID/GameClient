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

namespace GenOnlineRealtime
{

// A hover card shows for a player under the mouse, but never while a player menu or popup menu is open, so the card does not lie under the menu.
inline bool ShouldShowHoverCard(bool bMenuOpen, bool bHovering)
{
	return bHovering && !bMenuOpen;
}

// An open card closes the moment a menu opens. After the menu closes the next hover shows a card again.
inline bool ShouldHideHoverCard(bool bMenuOpen, bool bCardOpen)
{
	return bMenuOpen && bCardOpen;
}

} // namespace GenOnlineRealtime
