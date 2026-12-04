#pragma once
#include <vector>

// The value lists of the combo boxes of the Options menu and the mapping between a saved value and a list position.
namespace GenOnlineOptionValues
{
	// ResolutionFontAdjustment of Options.ini saves a negative percent for the automatic text scale.
	constexpr int TextScaleAutomatic = -1;

	std::vector<int> TextScalePercents();
	std::vector<int> ChatFadeSeconds();
	std::vector<int> JpegQualities();
	// The font sizes of the in game readouts, 0 hides the readout.
	std::vector<int> HudFontSizes();
	std::vector<int> ObserverFontSizes();

	// Adds saved at its sorted place when the list does not have it yet, so a value from the file is never lost.
	std::vector<int> WithSaved(std::vector<int> values, int saved);
	// The position of value in values, or -1.
	int IndexOf(const std::vector<int>& values, int value);
	// The value at index, or fallback for a position outside the list.
	int ValueAt(const std::vector<int>& values, int index, int fallback);
}
