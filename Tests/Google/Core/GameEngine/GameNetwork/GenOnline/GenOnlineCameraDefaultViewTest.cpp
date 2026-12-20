#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineClientOptions.h"

using GenOnlineClientOptions::ReadCameraDefaultView;

TEST(GenOnlineCameraDefaultView, ReadsAllThreeValues)
{
	const auto view = ReadCameraDefaultView({{"default_height", 280.0}, {"default_pitch", 45.5}, {"default_angle", 90.0}});
	EXPECT_TRUE(view.saved);
	EXPECT_FLOAT_EQ(view.height, 280.0f);
	EXPECT_FLOAT_EQ(view.pitch, 45.5f);
	EXPECT_FLOAT_EQ(view.angle, 90.0f);
}

TEST(GenOnlineCameraDefaultView, MissingOrInvalidValueSavesNoView)
{
	EXPECT_FALSE(ReadCameraDefaultView(nlohmann::json::object()).saved);
	EXPECT_FALSE(ReadCameraDefaultView({{"default_height", 280.0}, {"default_pitch", 45.0}}).saved);
	EXPECT_FALSE(ReadCameraDefaultView({{"default_height", "280"}, {"default_pitch", 45.0}, {"default_angle", 0.0}}).saved);
	EXPECT_FALSE(ReadCameraDefaultView({{"default_height", 0.0}, {"default_pitch", 45.0}, {"default_angle", 0.0}}).saved);
	EXPECT_FALSE(ReadCameraDefaultView(nlohmann::json::array()).saved);
}

TEST(GenOnlineCameraDefaultView, ClampsPitchAndWrapsAngle)
{
	const auto view = ReadCameraDefaultView({{"default_height", 300.0}, {"default_pitch", 120.0}, {"default_angle", -30.0}});
	EXPECT_TRUE(view.saved);
	EXPECT_FLOAT_EQ(view.pitch, 89.9f);
	EXPECT_FLOAT_EQ(view.angle, 330.0f);
	EXPECT_FLOAT_EQ(ReadCameraDefaultView({{"default_height", 300.0}, {"default_pitch", -5.0}, {"default_angle", 725.0}}).angle, 5.0f);
	EXPECT_FLOAT_EQ(ReadCameraDefaultView({{"default_height", 300.0}, {"default_pitch", -5.0}, {"default_angle", 725.0}}).pitch, 1.0f);
}
