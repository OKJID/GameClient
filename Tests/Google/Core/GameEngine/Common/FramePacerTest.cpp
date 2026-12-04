#include <gtest/gtest.h>

#include "Common/GlobalData.h"
#include "Common/FramePacer.h"
#include "GameNetwork/NetworkInterface.h"

#if defined(GENONLINE)
namespace
{
const Int Uncapped = (Int)RenderFpsPreset::UncappedFpsValue;

class FramePacerTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		// The tests run offline, so the network does not pace the logic.
		ASSERT_EQ(TheNetwork, nullptr);
		if (TheGlobalData == nullptr)
		{
			TheWritableGlobalData = m_ownGlobalData = NEW GlobalData;
		}
		m_savedUseFpsLimit = TheGlobalData->m_useFpsLimit;
	}

	void TearDown() override
	{
		TheWritableGlobalData->m_useFpsLimit = m_savedUseFpsLimit;
		if (m_ownGlobalData != nullptr)
		{
			delete m_ownGlobalData;
			TheWritableGlobalData = nullptr;
		}
	}

	FramePacer pacer;
	GlobalData* m_ownGlobalData = nullptr;
	Bool m_savedUseFpsLimit = FALSE;
};
}

TEST_F(FramePacerTest, NormalSpeedRunsLogicAtLogicRateAtAnyRenderLimit)
{
	for (Bool useFpsLimit : {TRUE, FALSE})
	{
		for (Int renderLimit : {30, 60, 144, Uncapped})
		{
			SCOPED_TRACE(renderLimit);
			TheWritableGlobalData->m_useFpsLimit = useFpsLimit;
			pacer.setFramesPerSecondLimit(renderLimit);
			pacer.resetGameSpeed();
			pacer.beginGameSpeed();
			EXPECT_TRUE(pacer.isLogicTimeScaleEnabled());
			EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), LOGICFRAMES_PER_SECOND);
			pacer.endGameSpeed();
		}
	}
}

TEST_F(FramePacerTest, EndGameSpeedRestoresThePlayerLogicTimeScale)
{
	pacer.resetGameSpeed();
	pacer.beginGameSpeed();
	pacer.endGameSpeed();
	EXPECT_FALSE(pacer.isLogicTimeScaleEnabled());
	EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), Uncapped);
}

TEST_F(FramePacerTest, NormalSpeedKeepsTheLogicTimeScaleOfThePlayer)
{
	pacer.setLogicTimeScaleFps(45);
	pacer.enableLogicTimeScale(TRUE);
	pacer.resetGameSpeed();
	pacer.beginGameSpeed();
	EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), 45);
	pacer.endGameSpeed();
	EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), 45);
}

TEST_F(FramePacerTest, SkirmishGameSpeedRunsThroughTheLogicTimeScale)
{
	pacer.setGameSpeedFps(90);
	pacer.beginGameSpeed();
	EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), 90);
	pacer.setGameSpeedFps(1000);
	pacer.beginGameSpeed();
	EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), Uncapped);
	pacer.endGameSpeed();
	EXPECT_FALSE(pacer.isLogicTimeScaleEnabled());
}

TEST_F(FramePacerTest, UnpauseRestoresTheLogicRate)
{
	pacer.resetGameSpeed();
	pacer.beginGameSpeed();
	pacer.enableLogicTimeScale(FALSE);
	EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), Uncapped);
	pacer.enableLogicTimeScale(TRUE);
	EXPECT_EQ(pacer.getActualLogicTimeScaleFps(), LOGICFRAMES_PER_SECOND);
}

TEST_F(FramePacerTest, OnlineMatchLimitDoesNotOverwriteThePlayerLimit)
{
	TheWritableGlobalData->m_useFpsLimit = FALSE;
	pacer.enableFramesPerSecondLimit(TRUE);
	pacer.setFramesPerSecondLimit(90);

	pacer.setMatchFramesPerSecondLimit(144);
	pacer.setMatchFramesPerSecondLimit(144);
	EXPECT_EQ(pacer.getFramesPerSecondLimit(), 144);
	EXPECT_TRUE(pacer.isActualFramesPerSecondLimitEnabled());

	pacer.endMatchFramesPerSecondLimit();
	EXPECT_EQ(pacer.getFramesPerSecondLimit(), 90);
	EXPECT_FALSE(pacer.isActualFramesPerSecondLimitEnabled());
	EXPECT_FALSE(TheGlobalData->m_useFpsLimit);

	pacer.endMatchFramesPerSecondLimit();
	EXPECT_EQ(pacer.getFramesPerSecondLimit(), 90);
}

TEST_F(FramePacerTest, OnlineMatchLimitOfZeroIsUncapped)
{
	pacer.setFramesPerSecondLimit(90);
	pacer.setMatchFramesPerSecondLimit(0);
	EXPECT_EQ(pacer.getFramesPerSecondLimit(), Uncapped);
	pacer.endMatchFramesPerSecondLimit();
	EXPECT_EQ(pacer.getFramesPerSecondLimit(), 90);
}
TEST_F(FramePacerTest, TimeScaleChosenDuringAGameOutlastsTheGame)
{
	pacer.resetGameSpeed();
	pacer.beginGameSpeed();
	pacer.setLogicTimeScaleFps(45);
	pacer.enableLogicTimeScale(TRUE);
	pacer.keepPlayerLogicTimeScale();
	pacer.endGameSpeed();
	EXPECT_TRUE(pacer.isLogicTimeScaleEnabled());
	EXPECT_EQ(pacer.getLogicTimeScaleFps(), 45);
}

TEST_F(FramePacerTest, RenderLimitChosenDuringAnOnlineMatchOutlastsTheMatch)
{
	pacer.setFramesPerSecondLimit(60);
	pacer.setMatchFramesPerSecondLimit(144);
	pacer.setFramesPerSecondLimit(240);
	pacer.keepPlayerFramesPerSecondLimit();
	pacer.endMatchFramesPerSecondLimit();
	EXPECT_EQ(pacer.getFramesPerSecondLimit(), 240);
}

#endif
