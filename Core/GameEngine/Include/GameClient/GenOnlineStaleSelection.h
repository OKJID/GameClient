#pragma once

namespace GenOnlineStaleSelection
{
	// The frame of the release still delivers it, so the selection counts as stale from the frame after.
	constexpr int FramesUntilStale = 2;

	// Counts the frames in which the selection holds the left button while the mouse has it up.
	inline int CountFrames(int frames, bool selectionHoldsButton, bool buttonIsUp)
	{
		return selectionHoldsButton && buttonIsUp ? frames + 1 : 0;
	}

	inline bool IsStale(int frames)
	{
		return frames >= FramesUntilStale;
	}
}
