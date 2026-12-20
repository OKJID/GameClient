#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

using namespace GenOnlineRealtime;

TEST(GenOnlineReleaseTag, LiveAndCandidateTagsAreReleases)
{
	EXPECT_TRUE(IsReleaseTag("v2026.12.3"));
	EXPECT_TRUE(IsReleaseTag("v2026.1.0"));
	EXPECT_TRUE(IsReleaseTag("v2026.12.0-rc.5"));
}

TEST(GenOnlineReleaseTag, BuildsPastATagAreNotReleases)
{
	EXPECT_FALSE(IsReleaseTag("v2026.12.3-25-g4e50dcd227"));
	EXPECT_FALSE(IsReleaseTag("v2026.12.0-rc.5-3-gabcdef0"));
}

TEST(GenOnlineReleaseTag, OtherTagsAreNotReleases)
{
	EXPECT_FALSE(IsReleaseTag(""));
	EXPECT_FALSE(IsReleaseTag("weekly-2026-12-12"));
	EXPECT_FALSE(IsReleaseTag("v2026.13.0"));
	EXPECT_FALSE(IsReleaseTag("v26.12.0"));
	EXPECT_FALSE(IsReleaseTag("v2026.12"));
	EXPECT_FALSE(IsReleaseTag("v2026.12.0-rc."));
	EXPECT_FALSE(IsReleaseTag("v2026.12.0-beta.1"));
}
