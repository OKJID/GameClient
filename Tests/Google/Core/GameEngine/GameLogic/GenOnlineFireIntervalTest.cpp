#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include <gtest/gtest.h>

#include "Common/GameCommon.h"
#include "Common/GameMemory.h"
#include "Common/INI.h"
#include "GameLogic/Weapon.h"

#if defined(GENONLINE)
namespace
{

// The sweep covers every delay the game data uses with room to spare.
const Int MaxMsec = 20000;
const Int MinRateOfFirePercent = 50;
const Int MaxRateOfFirePercent = 400;

typedef Int (WeaponTemplate::*FrameGetter)(const WeaponBonus&) const;

// The retail game stores a duration as whole 30 Hz frames rounded up, then divides it by the rate of fire bonus and rounds down.
Int retailFrames(Int msec, Real rateOfFire)
{
	const Int frames = (Int)ceilf((Real)msec * ((Real)BaseFps / 1000.0f));
	return (Int)floorf((Real)frames / rateOfFire);
}

// Parses one duration field through the weapon parse table, as the INI loader does.
bool parseWeaponField(INI& ini, WeaponTemplate* weapon, const char* field, Int msec)
{
	char line[64];
	snprintf(line, sizeof(line), "%s = %d", field, msec);
	// The INI tokenizer continues the strtok scan that the loader starts on the field name.
	strtok(line, INI::getSeps());
	for (const FieldParse* parse = weapon->getFieldParse(); parse->token != nullptr; ++parse)
	{
		if (strcmp(parse->token, field) == 0)
		{
			parse->parse(&ini, weapon, (char*)weapon + parse->offset, parse->userData);
			return true;
		}
	}
	return false;
}

// A sweep reports its first mismatch only, because one rounding change breaks thousands of combinations.
void expectRetailTiming(const char* field, FrameGetter getter)
{
	WeaponTemplate* weapon = newInstance(WeaponTemplate);
	INI ini;
	Int mismatches = 0;
	std::string first;

	for (Int msec = 0; msec <= MaxMsec; ++msec)
	{
		ASSERT_TRUE(parseWeaponField(ini, weapon, field, msec)) << field;
		for (Int percent = MinRateOfFirePercent; percent <= MaxRateOfFirePercent; ++percent)
		{
			const Real rateOfFire = (Real)percent / 100.0f;
			WeaponBonus bonus;
			bonus.setField(WeaponBonus::RATE_OF_FIRE, rateOfFire);

			const Int expected = retailFrames(msec, rateOfFire) * LOGICFRAMES_PER_BASEFRAME;
			const Int actual = (weapon->*getter)(bonus);
			if (actual != expected && mismatches++ == 0)
			{
				char text[128];
				snprintf(text, sizeof(text), "%s = %d at %d%% rate of fire gives %d logic frames, retail gives %d",
					field, msec, percent, actual, expected);
				first = text;
			}
		}
	}

	deleteInstance(weapon);
	EXPECT_EQ(mismatches, 0) << first;
}

}

TEST(GenOnlineFireInterval, DelayBetweenShotsMatchesRetailForEveryDelayAndBonus)
{
	expectRetailTiming("DelayBetweenShots", &WeaponTemplate::getDelayBetweenShots);
}

TEST(GenOnlineFireInterval, ClipReloadTimeMatchesRetailForEveryDelayAndBonus)
{
	expectRetailTiming("ClipReloadTime", &WeaponTemplate::getClipReloadTime);
}

// The veteran ECM tank reaches the shorter delay that a rookie one misses.
TEST(GenOnlineFireInterval, VeteranBonusShortensA100MsDelayByOneBaseFrame)
{
	WeaponTemplate* weapon = newInstance(WeaponTemplate);
	INI ini;
	ASSERT_TRUE(parseWeaponField(ini, weapon, "DelayBetweenShots", 100));

	WeaponBonus rookie;
	WeaponBonus veteran;
	veteran.setField(WeaponBonus::RATE_OF_FIRE, 1.2f);
	EXPECT_EQ(weapon->getDelayBetweenShots(rookie), 3 * LOGICFRAMES_PER_BASEFRAME);
	EXPECT_EQ(weapon->getDelayBetweenShots(veteran), 2 * LOGICFRAMES_PER_BASEFRAME);

	deleteInstance(weapon);
}
#endif
