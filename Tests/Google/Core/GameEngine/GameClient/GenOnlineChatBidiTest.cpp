#include <gtest/gtest.h>
#include <string>

#include "GameClient/GenOnlineChatWrap.h"
#include "ICU/bidi.h"
#include "WW3D2/render2dsentence.h"

namespace
{

// Every visible character is one unit wide and a span marker takes no space.
Int CountWidth(const UnicodeString &text)
{
	Int width = 0;
	const WideChar *p = text.str();
	while (*p != 0)
	{
		const Int span = Sentence_Span_Length(p);
		if (span > 0)
		{
			p += span;
			continue;
		}
		++width;
		++p;
	}
	return width;
}

std::wstring Layout(const UnicodeString &text, Int maxWidth = 0)
{
	return GenOnlineLayoutRtlText(text, maxWidth, CountWidth).str();
}

std::wstring PlainText(const UnicodeString &text)
{
	return GenOnlineStripSpans(text).str();
}

// Windows before 10 1903 and Wine without icu.dll keep the text in stored order.
bool IcuAvailable()
{
	int level = 0;
	return Bidi_Get_Paragraph_Level(L"a", 1, &level);
}

#define REQUIRE_ICU() \
	if (!IcuAvailable()) \
	{ \
		GTEST_SKIP() << "icu.dll is unavailable"; \
	}

// The Arabic word marhaba and its joined forms from left to right on screen.
const wchar_t *const Marhaba = L"\u0645\u0631\u062D\u0628\u0627";
const wchar_t *const MarhabaOnScreen = L"\uFE8E\uFE92\uFEA3\uFEAE\uFEE3";

GenOnlineChatLineParts ChatLine(const wchar_t *name, const wchar_t *message)
{
	GenOnlineChatLineParts parts;
	parts.name = UnicodeString(name);
	parts.nameColor = GameMakeColor(178, 183, 255, 255);
	parts.dimColor = GameMakeColor(106, 109, 150, 255);
	parts.message = UnicodeString(message);
	return parts;
}

}

TEST(GenOnlineChatBidi, JoinsAndReversesArabic)
{
	REQUIRE_ICU();
	EXPECT_EQ(Layout(UnicodeString(Marhaba)), MarhabaOnScreen);
}

TEST(GenOnlineChatBidi, JoinsLamAlefIntoOneLigature)
{
	REQUIRE_ICU();
	// Salam: seen, lam, alef, meem, where lam and alef become one character.
	EXPECT_EQ(Layout(UnicodeString(L"\u0633\u0644\u0627\u0645")), L"\uFEE1\uFEFC\uFEB3");
}

TEST(GenOnlineChatBidi, KeepsDigitsLeftToRight)
{
	REQUIRE_ICU();
	// Adad 123, where the number stays in reading order to the left of the word.
	EXPECT_EQ(Layout(UnicodeString(L"\u0639\u062F\u062F 123")), L"123 \uFEA9\uFEAA\uFECB");
}

TEST(GenOnlineChatBidi, KeepsALatinNameInFrontOfAnArabicMessage)
{
	REQUIRE_ICU();
	const UnicodeString line = GenOnlineLayoutRtlText(GenOnlineChatLine(ChatLine(L"Ahmad", Marhaba)), 0, CountWidth);
	EXPECT_EQ(PlainText(line), std::wstring(L"Ahmad: ") + MarhabaOnScreen);
}

TEST(GenOnlineChatBidi, KeepsAnArabicNameInFrontOfALatinMessage)
{
	REQUIRE_ICU();
	// Ahmad in Arabic letters would make the line right to left without the isolates around it.
	const UnicodeString line = GenOnlineLayoutRtlText(GenOnlineChatLine(ChatLine(L"\u0623\u062D\u0645\u062F", L"hello 2 you")), 0, CountWidth);
	EXPECT_EQ(PlainText(line), L"\uFEAA\uFEE4\uFEA3\uFE83: hello 2 you");
}

TEST(GenOnlineChatBidi, KeepsTheNameStyleAfterReordering)
{
	REQUIRE_ICU();
	const UnicodeString chat = GenOnlineChatLine(ChatLine(L"\u0623\u062D\u0645\u062F", Marhaba));
	const UnicodeString line = GenOnlineLayoutRtlText(chat, 0, CountWidth);
	const std::wstring expected = std::wstring(L"\uFEAA\uFEE4\uFEA3\uFE83: ") + MarhabaOnScreen;
	EXPECT_EQ(PlainText(line), expected);

	// The name keeps the bold span and its colour, bold ends after it and the message has the colour of the line.
	const std::wstring text = line.str();
	const size_t name = text.find(L'\uFEAA');
	ASSERT_EQ(name, 6u);
	const wchar_t nameSpans[] = { SENTENCE_SPAN_STYLE, SENTENCE_SPAN_CHANNEL + SENTENCE_STYLE_BOLD,
		SENTENCE_SPAN_COLOR, SENTENCE_SPAN_CHANNEL + 178, SENTENCE_SPAN_CHANNEL + 183, SENTENCE_SPAN_CHANNEL + 255, 0 };
	EXPECT_EQ(text.substr(0, name), nameSpans);
	EXPECT_EQ(text.substr(name + 4, 2), (std::wstring{ (wchar_t)SENTENCE_SPAN_STYLE, (wchar_t)SENTENCE_SPAN_CHANNEL }));
	EXPECT_EQ(text.substr(text.size() - 6), std::wstring(L" ") + MarhabaOnScreen);
}

TEST(GenOnlineChatBidi, ReordersEachWrappedLineInReadingOrder)
{
	REQUIRE_ICU();
	// Three Hebrew words where the first two fit on the first line.
	EXPECT_EQ(Layout(UnicodeString(L"\u05D0\u05D1\u05D2 \u05D3\u05D4\u05D5 \u05D6\u05D7\u05D8"), 7),
		L"\u05D5\u05D4\u05D3 \u05D2\u05D1\u05D0\n\u05D8\u05D7\u05D6");
}

TEST(GenOnlineChatBidi, WrapsWithTheWidthsOfTheJoinedLetters)
{
	REQUIRE_ICU();
	// Salam is four letters but three joined characters, so two of them fit on a line of seven.
	EXPECT_EQ(Layout(UnicodeString(L"\u0633\u0644\u0627\u0645 \u0633\u0644\u0627\u0645"), 7), L"\uFEE1\uFEFC\uFEB3 \uFEE1\uFEFC\uFEB3");
}

TEST(GenOnlineChatBidi, LeavesLatinTextUnchanged)
{
	GenOnlineChatLineParts parts = ChatLine(L"ArcticDolphin", L"welcome back to the lobby");
	parts.time = UnicodeString(L"13:35");
	const UnicodeString chat = GenOnlineChatLine(parts);
	EXPECT_EQ(std::wstring(chat.str()).find(L'\u2068'), std::wstring::npos);
	EXPECT_EQ(Layout(chat, 5), std::wstring(chat.str()));
	EXPECT_EQ(Layout(UnicodeString(L"caf\u00E9 \u4E2D\u6587")), L"caf\u00E9 \u4E2D\u6587");
}
