#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include "GameNetwork/GenOnline/json.hpp"

#define GENONLINE_CAMERA_DEFAULT_HEIGHT_KEY "default_height"
#define GENONLINE_CAMERA_DEFAULT_PITCH_KEY "default_pitch"
#define GENONLINE_CAMERA_DEFAULT_ANGLE_KEY "default_angle"

// The defaults and ranges of the settings.client.json settings of the camera and the observer overlay and of the legacy media setting.
namespace GenOnlineClientOptions
{
	// The camera rotate, pitch and zoom factors work like the ScrollFactor of the Options menu. The camera reads the whole number as
	// value / 100 and multiplies it by SCROLL_MULTIPLIER, so the default 50 is a neutral 1x multiplier. A value below 1 becomes 1.
	// The upper bound only keeps the whole number and its float exact, it is far above any usable speed.
	constexpr int CameraFactorDefault = 50;
	constexpr int CameraFactorMin = 1;
	constexpr int CameraFactorMax = 1000000;

	constexpr int ObserverFontSizeMin = 0;
	constexpr int ObserverFontSizeMax = 15;
	constexpr int ObserverStatsFontSizeDefault = 7;
	constexpr int ObserverNotificationFontSizeDefault = 10;
	constexpr bool ObserverNotificationDefault = true;

	constexpr bool LegacyMediaDefault = false;

	// Fullscreen and borderless waited for the vertical blank before the setting existed, so the default keeps that.
	constexpr bool VSyncDefault = true;

	inline float CameraFactorToReal(int factor)
	{
		return factor / 100.0f;
	}

	// Rounds a camera factor to a whole number of at least 1.
	inline int ClampCameraFactor(double factor)
	{
		if (!std::isfinite(factor))
		{
			return CameraFactorDefault;
		}
		const double clamped = std::clamp(factor, static_cast<double>(CameraFactorMin), static_cast<double>(CameraFactorMax));
		return static_cast<int>(std::lround(clamped));
	}

	// The view a match starts with, saved by Save as default in the camera menu. The height is in world units above the ground,
	// the pitch and angle in degrees. The view applies its own height and pitch limits on top.
	struct CameraDefaultView
	{
		bool saved = false;
		float height = 0.0f;
		float pitch = 0.0f;
		float angle = 0.0f;
	};

	// Reads the default view of a camera object. All three keys must be finite numbers and the height above 0, else no view is saved.
	inline CameraDefaultView ReadCameraDefaultView(const nlohmann::json& camera)
	{
		CameraDefaultView view;
		if (!camera.is_object())
		{
			return view;
		}
		const char* keys[] = { GENONLINE_CAMERA_DEFAULT_HEIGHT_KEY, GENONLINE_CAMERA_DEFAULT_PITCH_KEY, GENONLINE_CAMERA_DEFAULT_ANGLE_KEY };
		double values[3];
		for (int i = 0; i < 3; ++i)
		{
			const auto it = camera.find(keys[i]);
			if (it == camera.end() || !it->is_number() || !std::isfinite(it->get<double>()))
			{
				return view;
			}
			values[i] = it->get<double>();
		}
		if (values[0] <= 0.0)
		{
			return view;
		}
		double angle = std::fmod(values[2], 360.0);
		if (angle < 0.0)
		{
			angle += 360.0;
		}
		view.saved = true;
		view.height = static_cast<float>(values[0]);
		view.pitch = static_cast<float>(std::clamp(values[1], 1.0, 89.9));
		view.angle = static_cast<float>(angle);
		return view;
	}

	// Drops the fraction of an observer font size and clamps it to 0 to 15.
	inline int ClampObserverFontSize(double size)
	{
		if (!std::isfinite(size))
		{
			return ObserverFontSizeMin;
		}
		const double clamped = std::clamp(size, static_cast<double>(ObserverFontSizeMin), static_cast<double>(ObserverFontSizeMax));
		return static_cast<int>(clamped);
	}
}
