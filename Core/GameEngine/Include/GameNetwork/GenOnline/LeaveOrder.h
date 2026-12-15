#pragma once

// The frame a player's own leave order runs on, or 0 when no leave order of that player has arrived.
// A player that quits sends this order and then closes its connections, which can reach the others first.
// Until that frame the leave runs like any other command, so the hold for a player that left is not needed.
inline bool LeaveOrderPending(unsigned int leaveOrderFrame, unsigned int currentFrame)
{
	return leaveOrderFrame != 0 && currentFrame <= leaveOrderFrame;
}
