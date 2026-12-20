#include <cmath>

#include <gtest/gtest.h>

#include "Common/GameCommon.h"

#if defined(GENONLINE)
namespace
{

// A per base frame factor applied on every logic frame of one base frame gives the retail factor.
TEST(GenOnlineLogicRate, FrameFactorCompoundsToBaseFrameFactor)
{
	const Real factors[] = { 0.0f, 0.5f, 0.95f, 0.99f, 1.0f, 1.05f };
	for (Real factor : factors)
	{
		const Real perFrame = ConvertBaseFrameFactorToFrameFactor(factor);
		Real compounded = 1.0f;
		for (Int i = 0; i < LOGICFRAMES_PER_BASEFRAME; ++i)
			compounded *= perFrame;
		EXPECT_NEAR(compounded, factor, 1e-5f) << factor;
	}
}

// A turret that steps once per base frame reaches the SCUD launcher fire pitch in the retail 1.5 seconds.
TEST(GenOnlineLogicRate, BaseFrameStepKeepsRetailTurretPitchTime)
{
	const Real pitchRatePerFrame = (60.0f * PI / 180.0f) / (Real)LOGICFRAMES_PER_SECOND;
	const Real stepPerUpdate = pitchRatePerFrame * (Real)LOGICFRAMES_PER_BASEFRAME;
	const Real firePitch = 90.0f * PI / 180.0f;
	const Int updates = (Int)ceilf(firePitch / stepPerUpdate - 1e-4f);
	EXPECT_EQ(ConvertBaseFramesToFrames(updates), (Int)(1.5f * LOGICFRAMES_PER_SECOND));
}

// A count of base frames lasts as long at the logic rate as it did at the base rate.
TEST(GenOnlineLogicRate, BaseFrameCountsKeepTheirDuration)
{
	EXPECT_EQ(ConvertBaseFramesToFrames(BaseFps), LOGICFRAMES_PER_SECOND);
	EXPECT_EQ(ConvertBaseFramesToFrames(0), 0);
}

} // namespace
#endif
