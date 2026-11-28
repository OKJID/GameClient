#pragma once

namespace GenOnlineScrollScale
{
	// The scale is 1 at the start height and also when the view has no start height yet.
	inline float HeightScale(float height, float startHeight)
	{
		if (startHeight <= 0.0f)
		{
			return 1.0f;
		}
		if (height < 1.0f)
		{
			height = 1.0f;
		}
		return height / startHeight;
	}
}
