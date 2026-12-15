#pragma once

#include <algorithm>
#include <cmath>

// Recurring spikes may add this many frames to the run ahead, so the ceiling always leaves room for them above the floor.
constexpr int RUN_AHEAD_CEILING_HEADROOM_FRAMES = 12;

// The highest run ahead the latency of the match justifies. Stalls that a slow or hitching player causes do not shrink with
// more run ahead, so without this ceiling they raise the input delay of every player up to the configured cap.
inline int RunAheadLatencyCeiling(int ceilingPercent, float estimateMs, float frameMs, int floorFrames, int capFrames)
{
	if (ceilingPercent <= 0 || estimateMs <= 0.0f || frameMs <= 0.0f)
	{
		return capFrames;
	}
	const int frames = (int)std::ceil(estimateMs * (float)ceilingPercent / 100.0f / frameMs);
	return (std::min)(capFrames, (std::max)(floorFrames + RUN_AHEAD_CEILING_HEADROOM_FRAMES, frames));
}

// A run ahead above the ceiling comes down a third of the excess per decision, so the queued frames drain without a jump.
inline int RunAheadStepToCeiling(int oldRunAhead, int wantedRunAhead, int ceilingFrames)
{
	if (wantedRunAhead <= ceilingFrames)
	{
		return wantedRunAhead;
	}
	if (oldRunAhead <= ceilingFrames)
	{
		return ceilingFrames;
	}
	const int step = (std::max)(2, (oldRunAhead - ceilingFrames + 2) / 3);
	return (std::max)(ceilingFrames, (std::min)(wantedRunAhead, oldRunAhead - step));
}
