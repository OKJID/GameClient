#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeMenuTextColor.h"

using namespace GenOnlineRealtime;

namespace
{
constexpr uint32_t NORMAL = 1;
constexpr uint32_t HOVER = 2;
constexpr uint32_t DANGER = 3;
constexpr uint32_t DANGER_HOVER = 4;
}

TEST(GenOnlineMenuTextColor, NormalEntryLightsUnderTheMouse)
{
	EXPECT_EQ(MenuTextColor(false, false, NORMAL, HOVER, DANGER, DANGER_HOVER), NORMAL);
	EXPECT_EQ(MenuTextColor(false, true, NORMAL, HOVER, DANGER, DANGER_HOVER), HOVER);
}

TEST(GenOnlineMenuTextColor, DangerEntryStaysRedAndNeverTakesTheHoverColour)
{
	EXPECT_EQ(MenuTextColor(true, false, NORMAL, HOVER, DANGER, DANGER_HOVER), DANGER);
	EXPECT_EQ(MenuTextColor(true, true, NORMAL, HOVER, DANGER, DANGER_HOVER), DANGER_HOVER);
	EXPECT_NE(MenuTextColor(true, true, NORMAL, HOVER, DANGER, DANGER_HOVER), HOVER);
}
