#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineSlotValidation.h"

TEST(GenOnlineSlotValidation, KeepsValuesInRange)
{
	EXPECT_EQ(GenOnlineSlotValueOrUnset(0, 8), 0);
	EXPECT_EQ(GenOnlineSlotValueOrUnset(7, 8), 7);
	EXPECT_EQ(GenOnlineSlotValueOrUnset(-1, 8), -1);
}

TEST(GenOnlineSlotValidation, UnsetsValuesOutOfRange)
{
	EXPECT_EQ(GenOnlineSlotValueOrUnset(8, 8), -1);
	EXPECT_EQ(GenOnlineSlotValueOrUnset(40, 8), -1);
	EXPECT_EQ(GenOnlineSlotValueOrUnset(-5, 8), -1);
	EXPECT_EQ(GenOnlineSlotValueOrUnset(0, 0), -1);
}

TEST(GenOnlineSlotValidation, KeepsCameraHeightsInTheLobbyRange)
{
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(100), 100);
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(310), 310);
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(1000), 1000);
}

TEST(GenOnlineSlotValidation, ClampsCameraHeightsOutsideTheLobbyRange)
{
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(99), 100);
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(0), 100);
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(-50), 100);
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(1001), 1000);
	EXPECT_EQ(GenOnlineLobbyCameraHeightInRange(9999), 1000);
}
