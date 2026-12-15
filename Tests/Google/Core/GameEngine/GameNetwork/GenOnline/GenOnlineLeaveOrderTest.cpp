#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/LeaveOrder.h"

TEST(GenOnlineLeaveOrder, NoOrderMeansNothingPending)
{
	EXPECT_FALSE(LeaveOrderPending(0, 0));
	EXPECT_FALSE(LeaveOrderPending(0, 500));
}

TEST(GenOnlineLeaveOrder, AnOrderIsPendingUpToItsFrame)
{
	EXPECT_TRUE(LeaveOrderPending(1200, 1100));
	EXPECT_TRUE(LeaveOrderPending(1200, 1200));
}

TEST(GenOnlineLeaveOrder, AnOrderPastItsFrameNoLongerCounts)
{
	EXPECT_FALSE(LeaveOrderPending(1200, 1201));
}
