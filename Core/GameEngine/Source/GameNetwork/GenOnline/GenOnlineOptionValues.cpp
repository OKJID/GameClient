#include "GameNetwork/GenOnline/GenOnlineOptionValues.h"

#include <algorithm>

namespace GenOnlineOptionValues
{
	std::vector<int> TextScalePercents()
	{
		return { TextScaleAutomatic, 80, 90, 100, 110, 120, 130, 140, 150 };
	}

	std::vector<int> ChatFadeSeconds()
	{
		return { 10, 20, 30, 60, 120 };
	}

	std::vector<int> JpegQualities()
	{
		return { 50, 60, 70, 80, 90, 95 };
	}

	std::vector<int> HudFontSizes()
	{
		return { 0, 6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20 };
	}

	std::vector<int> ObserverFontSizes()
	{
		std::vector<int> sizes;
		for (int size = 0; size <= 15; ++size)
		{
			sizes.push_back(size);
		}
		return sizes;
	}

	std::vector<int> WithSaved(std::vector<int> values, int saved)
	{
		if (std::find(values.begin(), values.end(), saved) == values.end())
		{
			values.insert(std::upper_bound(values.begin(), values.end(), saved), saved);
		}
		return values;
	}

	int IndexOf(const std::vector<int>& values, int value)
	{
		const auto found = std::find(values.begin(), values.end(), value);
		return found == values.end() ? -1 : static_cast<int>(found - values.begin());
	}

	int ValueAt(const std::vector<int>& values, int index, int fallback)
	{
		return index >= 0 && index < static_cast<int>(values.size()) ? values[index] : fallback;
	}
}
