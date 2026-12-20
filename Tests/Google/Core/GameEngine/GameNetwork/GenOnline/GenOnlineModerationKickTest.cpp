#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/Realtime/RealtimeHubSession.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeNoticeText.h"

TEST(GenOnlineModerationKick, KickClosureReturnsToLogin)
{
	EXPECT_EQ(GenOnlineRealtime::ActionForCloseCode("moderation.kicked", true), GenOnlineRealtime::DisconnectAction::ReturnToLogin);
	EXPECT_EQ(GenOnlineRealtime::ActionForCloseCode("moderation.kicked", false), GenOnlineRealtime::DisconnectAction::ReturnToLogin);
}

TEST(GenOnlineModerationKick, KickDialogSaysTheSessionEnded)
{
	EXPECT_EQ(GenOnlineRealtime::KickDialogText(), "A moderator removed you from Generals Online. You can sign in again.");
}
