#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineOptionValues.h"

using namespace GenOnlineOptionValues;

TEST(GenOnlineOptionValues, TextScaleStartsWithAutomaticAndIsSorted)
{
	const std::vector<int> values = TextScalePercents();
	ASSERT_FALSE(values.empty());
	EXPECT_EQ(values.front(), TextScaleAutomatic);
	EXPECT_NE(IndexOf(values, 100), -1);
	for (size_t i = 1; i < values.size(); ++i)
	{
		EXPECT_LT(values[i - 1], values[i]);
	}
}

TEST(GenOnlineOptionValues, ChatFadeKeepsTheSteps)
{
	EXPECT_EQ(ChatFadeSeconds(), (std::vector<int>{ 10, 20, 30, 60, 120 }));
}

TEST(GenOnlineOptionValues, JpegQualitiesStayInTheClampedRange)
{
	for (int quality : JpegQualities())
	{
		EXPECT_GE(quality, 50);
		EXPECT_LE(quality, 95);
	}
}

TEST(GenOnlineOptionValues, ObserverFontSizesCoverTheWholeRange)
{
	const std::vector<int> sizes = ObserverFontSizes();
	ASSERT_EQ(sizes.size(), 16u);
	EXPECT_EQ(sizes.front(), 0);
	EXPECT_EQ(sizes.back(), 15);
}

TEST(GenOnlineOptionValues, HudFontSizesStartWithOff)
{
	const std::vector<int> sizes = HudFontSizes();
	ASSERT_FALSE(sizes.empty());
	EXPECT_EQ(sizes.front(), 0);
	EXPECT_NE(IndexOf(sizes, 8), -1);
}

TEST(GenOnlineOptionValues, KnownSavedValueLeavesTheListUnchanged)
{
	const std::vector<int> base = ChatFadeSeconds();
	EXPECT_EQ(WithSaved(base, 30), base);
}

TEST(GenOnlineOptionValues, UnknownSavedValueIsInsertedInOrder)
{
	const std::vector<int> values = WithSaved(ChatFadeSeconds(), 45);
	EXPECT_EQ(values, (std::vector<int>{ 10, 20, 30, 45, 60, 120 }));
	EXPECT_EQ(IndexOf(values, 45), 3);
}

TEST(GenOnlineOptionValues, UnknownSavedValueCanComeFirstOrLast)
{
	EXPECT_EQ(WithSaved({ 30, 60 }, 15), (std::vector<int>{ 15, 30, 60 }));
	EXPECT_EQ(WithSaved({ 30, 60, 1000000 }, 2000000), (std::vector<int>{ 30, 60, 1000000, 2000000 }));
}

TEST(GenOnlineOptionValues, IndexOfMissingValueIsMinusOne)
{
	EXPECT_EQ(IndexOf({ 10, 20 }, 15), -1);
	EXPECT_EQ(IndexOf({}, 1), -1);
}

TEST(GenOnlineOptionValues, ValueAtFallsBackOutsideTheList)
{
	const std::vector<int> values = { 10, 20, 30 };
	EXPECT_EQ(ValueAt(values, 1, -5), 20);
	EXPECT_EQ(ValueAt(values, -1, -5), -5);
	EXPECT_EQ(ValueAt(values, 3, -5), -5);
}
