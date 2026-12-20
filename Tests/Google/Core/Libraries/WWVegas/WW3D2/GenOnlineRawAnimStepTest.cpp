#include <gtest/gtest.h>
#include <cstring>
#include <vector>

#include "WW3D2/motchan.h"
#include "WWLib/RAMFILE.h"
#include "WWLib/chunkio.h"

namespace
{

// Builds a W3D_CHUNK_ANIMATION_CHANNEL that starts at frame 0 and holds the given keys.
std::vector<unsigned char> channelChunk(int type, int vectorLen, const std::vector<float> &keys)
{
	W3dAnimChannelStruct channel = {};
	channel.FirstFrame = 0;
	channel.LastFrame = static_cast<uint16>(keys.size() / vectorLen - 1);
	channel.VectorLen = static_cast<uint16>(vectorLen);
	channel.Flags = static_cast<uint16>(type);
	channel.Data[0] = keys[0];

	const uint32 id = W3D_CHUNK_ANIMATION_CHANNEL;
	const uint32 size = static_cast<uint32>(sizeof(channel) + (keys.size() - 1) * sizeof(float));
	std::vector<unsigned char> bytes(8 + size);
	memcpy(&bytes[0], &id, 4);
	memcpy(&bytes[4], &size, 4);
	memcpy(&bytes[8], &channel, sizeof(channel));
	memcpy(&bytes[8 + sizeof(channel)], &keys[1], (keys.size() - 1) * sizeof(float));
	return bytes;
}

// Loads the keys into a channel and returns the ratio that frame0 + ratio samples with.
float stepAwareRatio(int type, int vectorLen, const std::vector<float> &keys, int frame0, float ratio)
{
	std::vector<unsigned char> bytes = channelChunk(type, vectorLen, keys);
	RAMFileClass file(bytes.data(), static_cast<int>(bytes.size()));
	file.Open(FileClass::READ);
	ChunkLoadClass cload(&file);

	float result = -1.0f;
	if (cload.Open_Chunk())
	{
		MotionChannelClass channel;
		EXPECT_TRUE(channel.Load_W3D(cload));
		result = channel.Get_Step_Aware_Ratio(frame0 - 1, frame0, frame0 + 1, frame0 + 2, ratio);
		cload.Close_Chunk();
	}
	file.Close();
	return result;
}

} // namespace

TEST(GenOnlineRawAnimStep, SamplesTheNearestKeyAcrossAJumpBetweenHeldKeys)
{
	const std::vector<float> keys = { 11.0f, 11.0f, 11.0f, 23.1f, 23.1f, 23.1f };
	EXPECT_FLOAT_EQ(stepAwareRatio(ANIM_CHANNEL_X, 1, keys, 2, 0.3f), 0.0f);
	EXPECT_FLOAT_EQ(stepAwareRatio(ANIM_CHANNEL_X, 1, keys, 2, 0.7f), 1.0f);
}

TEST(GenOnlineRawAnimStep, KeepsTheRatioForSmoothMotion)
{
	const std::vector<float> keys = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f };
	EXPECT_FLOAT_EQ(stepAwareRatio(ANIM_CHANNEL_X, 1, keys, 2, 0.3f), 0.3f);
}

TEST(GenOnlineRawAnimStep, KeepsTheRatioWhereMotionStartsFromAHold)
{
	const std::vector<float> keys = { 0.0f, 0.0f, 0.0f, 1.0f, 2.0f, 3.0f };
	EXPECT_FLOAT_EQ(stepAwareRatio(ANIM_CHANNEL_X, 1, keys, 2, 0.3f), 0.3f);
}

TEST(GenOnlineRawAnimStep, KeepsTheRatioWhereMotionEndsInAHold)
{
	const std::vector<float> keys = { 0.0f, 1.0f, 2.0f, 3.0f, 3.0f, 3.0f };
	EXPECT_FLOAT_EQ(stepAwareRatio(ANIM_CHANNEL_X, 1, keys, 2, 0.3f), 0.3f);
}

TEST(GenOnlineRawAnimStep, SamplesTheNearestKeyAcrossARotationJumpBetweenHeldKeys)
{
	const std::vector<float> keys = {
		0.0f, 0.0f, 0.0f, 1.0f,
		0.0f, 0.0f, 0.0f, 1.0f,
		0.0f, 0.0f, 0.0f, 1.0f,
		0.0f, 0.0f, 0.7071068f, 0.7071068f,
		0.0f, 0.0f, 0.7071068f, 0.7071068f,
		0.0f, 0.0f, 0.7071068f, 0.7071068f,
	};
	EXPECT_FLOAT_EQ(stepAwareRatio(ANIM_CHANNEL_Q, 4, keys, 2, 0.3f), 0.0f);
	EXPECT_FLOAT_EQ(stepAwareRatio(ANIM_CHANNEL_Q, 4, keys, 2, 0.7f), 1.0f);
}
