#pragma once

#include "Lib/BaseType.h"

// The map ping limit, the same as room chat: at most PING_RATE_COUNT pings in any PING_RATE_WINDOW_SECONDS.
// It counts in logic frames, so the sender and every receiver of a match or a replay decide the same way.
static const Int PING_RATE_COUNT = 3;
static const Int PING_RATE_WINDOW_SECONDS = 9;

struct PingRateLimit
{
	UnsignedInt frames[PING_RATE_COUNT] = {};
	Int count = 0;

	void reset()
	{
		count = 0;
	}

	// Takes one ping at now when the window has room. windowFrames is PING_RATE_WINDOW_SECONDS in logic frames.
	Bool tryTake(UnsignedInt now, UnsignedInt windowFrames)
	{
		// logic frame numbers restart with each match, so a frame from the future belongs to an earlier one
		Int kept = 0;
		for (Int i = 0; i < count; ++i)
		{
			if (frames[i] <= now && now - frames[i] < windowFrames)
			{
				frames[kept++] = frames[i];
			}
		}
		count = kept;
		if (count >= PING_RATE_COUNT)
		{
			return FALSE;
		}
		frames[count++] = now;
		return TRUE;
	}
};
