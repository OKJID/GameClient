#include <gtest/gtest.h>

#include "WW3D2/dx8wrapper.h"

// The layer header sits on an include path that only WW3D2 sees, and the test links the layer through WW3D2.
extern "C" bool GenOnlineD3D8To9ShouldLogFailure(unsigned int count);
extern "C" unsigned int GenOnlineD3D8To9ClampLod(unsigned int width, unsigned int height, unsigned int levels, unsigned int lod, unsigned int blockSize);

TEST(GenOnlineRenderBackend, LogsTheFirstFailuresAndThenEvery256th)
{
	for (unsigned int count = 1; count <= 32; ++count)
	{
		EXPECT_TRUE(GenOnlineD3D8To9ShouldLogFailure(count)) << count;
	}
	EXPECT_FALSE(GenOnlineD3D8To9ShouldLogFailure(33));
	EXPECT_FALSE(GenOnlineD3D8To9ShouldLogFailure(255));
	EXPECT_TRUE(GenOnlineD3D8To9ShouldLogFailure(256));
	EXPECT_FALSE(GenOnlineD3D8To9ShouldLogFailure(257));
	EXPECT_TRUE(GenOnlineD3D8To9ShouldLogFailure(512));
}

TEST(GenOnlineRenderBackend, LodSkipsTheTopLevelsAsked)
{
	EXPECT_EQ(0u, GenOnlineD3D8To9ClampLod(256, 256, 9, 0, 1));
	EXPECT_EQ(2u, GenOnlineD3D8To9ClampLod(256, 256, 9, 2, 1));
	EXPECT_EQ(2u, GenOnlineD3D8To9ClampLod(512, 128, 10, 2, 1));
}

TEST(GenOnlineRenderBackend, LodKeepsAtLeastOneLevel)
{
	EXPECT_EQ(8u, GenOnlineD3D8To9ClampLod(256, 256, 9, 20, 1));
	EXPECT_EQ(0u, GenOnlineD3D8To9ClampLod(256, 256, 1, 3, 1));
	EXPECT_EQ(0u, GenOnlineD3D8To9ClampLod(256, 256, 0, 3, 1));
}

TEST(GenOnlineRenderBackend, LodKeepsWholeBlocksForCompressedTextures)
{
	// 256 >> 6 is 4, the smallest top level a 4x4 block format keeps.
	EXPECT_EQ(6u, GenOnlineD3D8To9ClampLod(256, 256, 9, 7, 4));
	EXPECT_EQ(6u, GenOnlineD3D8To9ClampLod(256, 256, 9, 8, 4));
	EXPECT_EQ(2u, GenOnlineD3D8To9ClampLod(256, 256, 9, 2, 4));
	// The shorter side decides, 16 >> 2 is 4 and 16 >> 3 is 2.
	EXPECT_EQ(2u, GenOnlineD3D8To9ClampLod(64, 16, 7, 3, 4));
	// A top level that is no whole block keeps it.
	EXPECT_EQ(0u, GenOnlineD3D8To9ClampLod(6, 6, 2, 1, 4));
}

TEST(GenOnlineRenderBackend, FallsBackToD3D8OnlyWhenTheD3D9ExDeviceFails)
{
	EXPECT_TRUE(DX8Wrapper::Should_Fall_Back_To_D3D8(true, E_FAIL));
	EXPECT_TRUE(DX8Wrapper::Should_Fall_Back_To_D3D8(true, D3DERR_NOTAVAILABLE));
	EXPECT_FALSE(DX8Wrapper::Should_Fall_Back_To_D3D8(true, D3D_OK));
	EXPECT_FALSE(DX8Wrapper::Should_Fall_Back_To_D3D8(false, E_FAIL));
	EXPECT_FALSE(DX8Wrapper::Should_Fall_Back_To_D3D8(false, D3D_OK));
}

TEST(GenOnlineRenderBackend, RecognisesARemovedOrHungDevice)
{
	EXPECT_TRUE(DX8Wrapper::Is_Device_Removed_Result(static_cast<long>(0x88760870)));
	EXPECT_TRUE(DX8Wrapper::Is_Device_Removed_Result(static_cast<long>(0x88760874)));
	EXPECT_FALSE(DX8Wrapper::Is_Device_Removed_Result(D3DERR_DEVICELOST));
	EXPECT_FALSE(DX8Wrapper::Is_Device_Removed_Result(D3DERR_DEVICENOTRESET));
	EXPECT_FALSE(DX8Wrapper::Is_Device_Removed_Result(D3D_OK));
}

TEST(GenOnlineRenderBackend, BorderlessWindowCoversTheMonitor)
{
	const RECT monitor = { 1920, 0, 4480, 1440 };
	RECT rect = {};
	DX8Wrapper::Fullscreen_Window_Rect(monitor, true, 1280, 720, rect);
	EXPECT_EQ(1920, rect.left);
	EXPECT_EQ(0, rect.top);
	EXPECT_EQ(4480, rect.right);
	EXPECT_EQ(1440, rect.bottom);
}

TEST(GenOnlineRenderBackend, ExclusiveWindowStartsAtTheMonitorCornerWithTheModeSize)
{
	const RECT monitor = { 1920, -200, 4480, 1240 };
	RECT rect = {};
	DX8Wrapper::Fullscreen_Window_Rect(monitor, false, 1280, 720, rect);
	EXPECT_EQ(1920, rect.left);
	EXPECT_EQ(-200, rect.top);
	EXPECT_EQ(3200, rect.right);
	EXPECT_EQ(520, rect.bottom);
}

TEST(GenOnlineRenderBackend, PresentsComposedWhenMinimizedOrWithoutFocusForASecond)
{
	EXPECT_FALSE(DX8Wrapper::Should_Present_Composed(false, true, 0));
	EXPECT_FALSE(DX8Wrapper::Should_Present_Composed(false, false, 0));
	EXPECT_FALSE(DX8Wrapper::Should_Present_Composed(false, false, 999));
	EXPECT_TRUE(DX8Wrapper::Should_Present_Composed(false, false, 1000));
	EXPECT_TRUE(DX8Wrapper::Should_Present_Composed(true, false, 0));
	EXPECT_TRUE(DX8Wrapper::Should_Present_Composed(true, true, 0));
}
