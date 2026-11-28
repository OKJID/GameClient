#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// The rules of the match uploads that need no engine, kept here so they can be tested.
namespace GenOnlineMatchUploads
{
	// The byte order in memory of the back buffer formats the screen capture reads.
	enum class SurfacePixelFormat
	{
		Unsupported,
		BGRX8888,	// A8R8G8B8 and X8R8G8B8
		BGR888,		// R8G8B8
		RGB565,		// R5G6B5
		XRGB1555,	// X1R5G5B5 and A1R5G5B5
	};

	inline int SurfaceBytesPerPixel(SurfacePixelFormat format)
	{
		switch (format)
		{
		case SurfacePixelFormat::BGRX8888: return 4;
		case SurfacePixelFormat::BGR888: return 3;
		case SurfacePixelFormat::RGB565:
		case SurfacePixelFormat::XRGB1555: return 2;
		default: return 0;
		}
	}

	// Tight RGB rows of a locked surface, empty when the format is unsupported or the bytes cannot hold every row.
	inline std::vector<uint8_t> SurfaceToRGB(const uint8_t* bytes, size_t size, int width, int height, int pitch, SurfacePixelFormat format)
	{
		const int bytesPerPixel = SurfaceBytesPerPixel(format);
		if (bytes == nullptr || bytesPerPixel == 0 || width <= 0 || height <= 0 || pitch < width * bytesPerPixel
			|| size < (size_t)(height - 1) * (size_t)pitch + (size_t)width * bytesPerPixel)
		{
			return std::vector<uint8_t>();
		}

		std::vector<uint8_t> rgb((size_t)width * height * 3);
		uint8_t* dst = rgb.data();
		for (int y = 0; y < height; ++y)
		{
			const uint8_t* src = bytes + (size_t)y * pitch;
			for (int x = 0; x < width; ++x, src += bytesPerPixel, dst += 3)
			{
				if (bytesPerPixel >= 3)
				{
					dst[0] = src[2];
					dst[1] = src[1];
					dst[2] = src[0];
					continue;
				}
				const unsigned value = (unsigned)src[0] | ((unsigned)src[1] << 8);
				unsigned red, green, blue;
				if (format == SurfacePixelFormat::RGB565)
				{
					red = (value >> 11) & 0x1F;
					green = (value >> 5) & 0x3F;
					blue = value & 0x1F;
					dst[1] = (uint8_t)((green << 2) | (green >> 4));
				}
				else
				{
					red = (value >> 10) & 0x1F;
					green = (value >> 5) & 0x1F;
					blue = value & 0x1F;
					dst[1] = (uint8_t)((green << 3) | (green >> 2));
				}
				dst[0] = (uint8_t)((red << 3) | (red >> 2));
				dst[2] = (uint8_t)((blue << 3) | (blue >> 2));
			}
		}
		return rgb;
	}

	enum class UploadRetry
	{
		None,
		Backoff,	// the storage or the network failed, the same URL is tried again after a wait
		FreshURL,	// the storage refused the signature, only fresh URLs from the service can work
	};

	// A form upload that the storage refused with a 400 has an expired or bad policy.
	inline UploadRetry ClassifyUploadStatus(int statusCode, bool isForm)
	{
		if (statusCode == 403 || (isForm && statusCode == 400))
		{
			return UploadRetry::FreshURL;
		}
		if (statusCode <= 0 || statusCode == 408 || statusCode >= 500)
		{
			return UploadRetry::Backoff;
		}
		return UploadRetry::None;
	}

	constexpr int MaxBackoffAttempts = 3;

	// The wait before the given retry of the same URL, starting at 1.
	inline int BackoffDelayMS(int attempt)
	{
		const int doublings = attempt <= 1 ? 0 : (attempt - 1 > 4 ? 4 : attempt - 1);
		return 2000 << doublings;
	}

	// A URL that expires before an upload at 64 KB/s and a margin of 30 s could finish is renewed before the upload starts.
	inline bool ShouldRefreshBeforeUpload(int64_t msLeft, size_t bytes)
	{
		return msLeft < 30000 + (int64_t)(bytes / 64);
	}

	constexpr int MaxURLRefreshesPerFile = 2;

	// The fresh URLs one file of a match has asked for, so one failing file cannot use up the refreshes of the others.
	struct RefreshBudget
	{
		uint64_t matchID = 0;
		int used = 0;

		bool TryUse(uint64_t forMatchID, int maxRefreshes)
		{
			if (matchID != forMatchID)
			{
				matchID = forMatchID;
				used = 0;
			}
			if (used >= maxRefreshes)
			{
				return false;
			}
			++used;
			return true;
		}
	};
}
