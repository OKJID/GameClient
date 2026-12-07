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

struct ToastRect
{
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;
};

// The progress of a slide, eased out while the toast comes in and eased in while it leaves, so it settles softly and leaves with speed.
inline float ToastEaseOut(float x)
{
	return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x);
}

inline float ToastEaseIn(float x)
{
	return x * x;
}

// How far a toast is shown, from 0 while hidden to 1 while it stays. The slide and the fade both follow it.
inline float ToastShown(int elapsedMs, int showMs, int slideMs)
{
	if (slideMs > 0 && elapsedMs < slideMs)
	{
		return ToastEaseOut((std::max)(0.0f, static_cast<float>(elapsedMs) / static_cast<float>(slideMs)));
	}
	if (slideMs > 0 && elapsedMs >= slideMs + showMs)
	{
		const float leaving = (std::min)(1.0f, static_cast<float>(elapsedMs - slideMs - showMs) / static_cast<float>(slideMs));
		return 1.0f - ToastEaseIn(leaving);
	}
	return 1.0f;
}

// A toast is centred at the top of the screen. It slides down from above the edge, stays for showMs and slides back up, so it is fully hidden at both ends of its life.
inline ToastRect PlaceToast(int screenWidth, int width, int height, int margin, int elapsedMs, int showMs, int slideMs)
{
	ToastRect rect;
	rect.left = (screenWidth - width) / 2;
	rect.right = rect.left + width;

	const int hiddenTop = -height;
	const float shown = ToastShown(elapsedMs, showMs, slideMs);
	rect.top = hiddenTop + static_cast<int>(static_cast<float>(margin - hiddenTop) * shown + 0.5f);
	rect.bottom = rect.top + height;
	return rect;
}

} // namespace GenOnlineRealtime
