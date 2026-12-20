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

struct WindowPoint
{
	int x = 0;
	int y = 0;
};

// Keeps a dragged window inside the screen and below the minimum top, which is the dock band. A window larger than the room sticks to the left and top.
inline WindowPoint ClampWindowPosition(int x, int y, int width, int height, int screenWidth, int screenHeight, int minTop)
{
	WindowPoint point;
	point.x = (std::max)(0, (std::min)(x, screenWidth - width));
	point.y = (std::max)(minTop, (std::min)(y, screenHeight - height));
	return point;
}

// A saved position is only kept while the whole window lies on the screen below the minimum top, else the window opens at its default spot.
inline bool SavedWindowPositionUsable(int x, int y, int width, int height, int screenWidth, int screenHeight, int minTop)
{
	return x >= 0 && y >= minTop && x + width <= screenWidth && y + height <= screenHeight;
}

inline WindowPoint ResolveWindowPosition(bool hasSaved, int savedX, int savedY, int width, int height, int screenWidth, int screenHeight, int minTop, int defaultX, int defaultY)
{
	if (hasSaved && SavedWindowPositionUsable(savedX, savedY, width, height, screenWidth, screenHeight, minTop))
	{
		WindowPoint saved;
		saved.x = savedX;
		saved.y = savedY;
		return saved;
	}
	return ClampWindowPosition(defaultX, defaultY, width, height, screenWidth, screenHeight, minTop);
}

} // namespace GenOnlineRealtime
