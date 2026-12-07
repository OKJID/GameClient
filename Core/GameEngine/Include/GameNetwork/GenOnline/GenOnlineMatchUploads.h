#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "GameNetwork/GenOnline/json.hpp"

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

	// The presigned upload URL has no size limit of its own, so the client enforces this one on every upload.
	constexpr size_t UploadMaxBytes = 8 * 1024 * 1024;

	// The failure reason the service takes for a capture that cannot upload, nullptr when it can.
	inline const char* CaptureFailureReason(size_t bytes)
	{
		if (bytes == 0)
		{
			return "read_failed";
		}
		return bytes > UploadMaxBytes ? "size_limit" : nullptr;
	}

	enum class ScoreScreenCapture
	{
		None,
		Wait,
		Capture,
		Missed,	// the score screen closed before it was ever drawn, so the service is told the file failed
	};

	// The back buffer holds the whole score screen only once a draw follows the end of its show transition, and a screen that closes takes the capture with it.
	inline ScoreScreenCapture DecideScoreScreenCapture(bool pending, bool drawn, bool settled, bool closing)
	{
		if (!pending)
		{
			return ScoreScreenCapture::None;
		}
		if (settled || (closing && drawn))
		{
			return ScoreScreenCapture::Capture;
		}
		return closing ? ScoreScreenCapture::Missed : ScoreScreenCapture::Wait;
	}

	// A quit or logout waits at most this long for the match uploads, so the player is never held for long.
	constexpr int64_t DrainLimitMS = 15000;

	inline bool KeepDraining(bool uploadsPending, bool skipped, int64_t startedMS, int64_t nowMS)
	{
		return uploadsPending && !skipped && nowMS - startedMS < DrainLimitMS;
	}

	// The result and files of a match whose uploads have not finished, kept on disk so the next sign-in can send them.
	struct PendingUploadRecord
	{
		uint64_t matchID = 0;
		int64_t userID = 0;
		std::string environment;
		int64_t createdAt = 0;	// Unix seconds
		std::string resultBody;
		std::string replayPath;	// empty when the replay is not uploaded
		std::string statsPath;	// empty when the stats file is not uploaded
		std::string replayStamp;	// the size and write time of the replay, a later match that overwrote it has another one
		std::string statsStamp;
	};

#if defined(_WIN32) || defined(__APPLE__)
	// Text in one code page converted to another, empty when the conversion fails.
	inline std::string ConvertCodePage(const std::string& text, UINT fromCodePage, UINT toCodePage)
	{
		if (text.empty())
		{
			return std::string();
		}
		const int wideLength = MultiByteToWideChar(fromCodePage, 0, text.data(), (int)text.size(), nullptr, 0);
		if (wideLength <= 0)
		{
			return std::string();
		}
		std::wstring wide(wideLength, L'\0');
		MultiByteToWideChar(fromCodePage, 0, text.data(), (int)text.size(), &wide[0], wideLength);
		const int length = WideCharToMultiByte(toCodePage, 0, wide.data(), wideLength, nullptr, 0, nullptr, nullptr);
		if (length <= 0)
		{
			return std::string();
		}
		std::string converted(length, '\0');
		WideCharToMultiByte(toCodePage, 0, wide.data(), wideLength, &converted[0], length, nullptr, nullptr);
		return converted;
	}
#else
#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
	// POSIX paths are UTF-8 already, so the text passes through unchanged.
	inline std::string ConvertCodePage(const std::string& text, UINT, UINT)
	{
		return text;
	}
#endif

	// The service accepts the result of a match again for 24 hours.
	constexpr int64_t PendingRecordLifetimeSeconds = 24 * 60 * 60;

	inline std::string PendingRecordToText(const PendingUploadRecord& record)
	{
		nlohmann::json json;
		json["match_id"] = record.matchID;
		json["user_id"] = record.userID;
		json["environment"] = record.environment;
		json["created_at"] = record.createdAt;
		json["result"] = record.resultBody;
		// The paths are ANSI in memory and UTF-8 in the file because the JSON writer throws on bytes that are not UTF-8.
		json["replay_path"] = ConvertCodePage(record.replayPath, CP_ACP, CP_UTF8);
		json["stats_path"] = ConvertCodePage(record.statsPath, CP_ACP, CP_UTF8);
		json["replay_stamp"] = record.replayStamp;
		json["stats_stamp"] = record.statsStamp;
		return json.dump();
	}

	inline bool PendingRecordFromText(const std::string& text, PendingUploadRecord& record)
	{
		const nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
		if (!json.is_object() || !json.contains("match_id") || !json["match_id"].is_number_unsigned() || !json.contains("user_id") || !json["user_id"].is_number_integer()
			|| !json.contains("environment") || !json["environment"].is_string() || !json.contains("created_at") || !json["created_at"].is_number_integer()
			|| !json.contains("result") || !json["result"].is_string())
		{
			return false;
		}
		record = PendingUploadRecord();
		record.matchID = json["match_id"].get<uint64_t>();
		record.userID = json["user_id"].get<int64_t>();
		record.environment = json["environment"].get<std::string>();
		record.createdAt = json["created_at"].get<int64_t>();
		record.resultBody = json["result"].get<std::string>();
		if (json.contains("replay_path") && json["replay_path"].is_string())
		{
			record.replayPath = ConvertCodePage(json["replay_path"].get<std::string>(), CP_UTF8, CP_ACP);
		}
		if (json.contains("stats_path") && json["stats_path"].is_string())
		{
			record.statsPath = ConvertCodePage(json["stats_path"].get<std::string>(), CP_UTF8, CP_ACP);
		}
		if (json.contains("replay_stamp") && json["replay_stamp"].is_string())
		{
			record.replayStamp = json["replay_stamp"].get<std::string>();
		}
		if (json.contains("stats_stamp") && json["stats_stamp"].is_string())
		{
			record.statsStamp = json["stats_stamp"].get<std::string>();
		}
		return record.matchID != 0 && !record.resultBody.empty();
	}

	// A record from the future comes from a clock that was set back, so it is not trusted either.
	inline bool IsPendingRecordExpired(const PendingUploadRecord& record, int64_t nowSeconds)
	{
		const int64_t age = nowSeconds - record.createdAt;
		return age < 0 || age >= PendingRecordLifetimeSeconds;
	}

	// The index of the newest record the signed in player can still send in this environment, -1 when there is none.
	inline int NewestResumableRecord(const std::vector<PendingUploadRecord>& records, int64_t userID, const std::string& environment, int64_t nowSeconds)
	{
		int newest = -1;
		for (size_t i = 0; i < records.size(); ++i)
		{
			const PendingUploadRecord& record = records[i];
			if (record.userID == userID && record.environment == environment && !IsPendingRecordExpired(record, nowSeconds)
				&& (newest < 0 || record.createdAt > records[newest].createdAt))
			{
				newest = (int)i;
			}
		}
		return newest;
	}
}
