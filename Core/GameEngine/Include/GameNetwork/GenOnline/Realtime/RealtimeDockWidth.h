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

#include <algorithm>

namespace GenOnlineRealtime
{

// The width of the dock user button: the end padding, the portrait, the gap, the name, the gap, the chevron and the end padding.
// The cap keeps a long name from growing the button into the screen.
inline int DockButtonWidth(int endPadding, int portrait, int gap, int nameWidth, int chevron, int maxWidth)
{
	return (std::min)(maxWidth, endPadding + portrait + gap + nameWidth + gap + chevron + endPadding);
}

// The room the name has inside a button of the capped width.
inline int DockNameRoom(int endPadding, int portrait, int gap, int chevron, int maxWidth)
{
	return (std::max)(0, maxWidth - (endPadding + portrait + gap + gap + chevron + endPadding));
}

} // namespace GenOnlineRealtime
