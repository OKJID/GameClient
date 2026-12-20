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

#include <cstdint>

namespace GenOnlineRealtime
{

// The text colour of a menu entry. A danger entry stays in a red under the mouse and never takes the hover colour of the kit, so a destructive action
// does not light up like a harmless one.
inline uint32_t MenuTextColor(bool bDanger, bool bHovered, uint32_t normal, uint32_t hover, uint32_t dangerNormal, uint32_t dangerHover)
{
	if (bDanger)
	{
		return bHovered ? dangerHover : dangerNormal;
	}
	return bHovered ? hover : normal;
}

} // namespace GenOnlineRealtime
