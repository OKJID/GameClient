#include <gtest/gtest.h>

#if !defined(_WIN32)

#include <string>

#include "Utility/compat.h"

namespace
{
std::wstring Widen(const std::string &utf8, unsigned long flags = 0)
{
	const int length = MultiByteToWideChar(CP_UTF8, flags, utf8.data(), (int)utf8.size(), nullptr, 0);
	std::wstring wide(length > 0 ? length : 0, L'\0');
	if (length > 0)
		MultiByteToWideChar(CP_UTF8, flags, utf8.data(), (int)utf8.size(), &wide[0], length);
	return wide;
}

std::string Narrow(const std::wstring &wide)
{
	const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
	std::string utf8(length > 0 ? length : 0, '\0');
	if (length > 0)
		WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), &utf8[0], length, nullptr, nullptr);
	return utf8;
}
}

TEST(WcharCompat, DecodesUtf8BeyondAscii)
{
	// lobby chat holds names like this; the old mbstowcs macro returned -1 for them in the C locale
	EXPECT_EQ(Widen("h\xc3\xa9llo"), std::wstring(L"héllo"));
}

TEST(WcharCompat, KeepsCharactersPastTheBmpWhole)
{
	// a 32-bit wchar_t holds U+1F5A4 as one value, as ICU and std::filesystem write it
	const std::wstring expected = { L'a', static_cast<wchar_t>(0x1F5A4) };
	EXPECT_EQ(Widen("a\xf0\x9f\x96\xa4"), expected);
	EXPECT_EQ(MultiByteToWideChar(CP_UTF8, 0, "\xf0\x9f\x96\xa4", 4, nullptr, 0), 1);
}

TEST(WcharCompat, EncodesBothWideForms)
{
	const std::wstring pair = { static_cast<wchar_t>(0xD83D), static_cast<wchar_t>(0xDDA4) };
	const std::wstring whole = { static_cast<wchar_t>(0x1F5A4) };
	EXPECT_EQ(Narrow(pair), std::string("\xf0\x9f\x96\xa4"));
	EXPECT_EQ(Narrow(whole), std::string("\xf0\x9f\x96\xa4"));
}

TEST(WcharCompat, RoundTripsEveryLength)
{
	const std::string utf8 = "a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";
	EXPECT_EQ(Narrow(Widen(utf8)), utf8);
	EXPECT_EQ(Narrow(L"aé€"), std::string("a\xc3\xa9\xe2\x82\xac"));
}

TEST(WcharCompat, CountsTheTerminatorForMinusOne)
{
	EXPECT_EQ(MultiByteToWideChar(CP_UTF8, 0, "ab", -1, nullptr, 0), 3);
	EXPECT_EQ(WideCharToMultiByte(CP_UTF8, 0, L"é", -1, nullptr, 0, nullptr, nullptr), 3);
}

TEST(WcharCompat, ReplacesALoneSurrogate)
{
	const std::wstring lone = { L'a', static_cast<wchar_t>(0xD83D), L'b' };
	EXPECT_EQ(Narrow(lone), std::string("a\xef\xbf\xbd" "b"));
	EXPECT_EQ(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, lone.data(), 3, nullptr, 0, nullptr, nullptr), 0);
}

TEST(WcharCompat, ReplacesOrRejectsInvalidInput)
{
	EXPECT_EQ(Widen("a\xff" "b"), std::wstring(L"a�b"));
	EXPECT_EQ(Widen("\xc0\xaf"), std::wstring(L"��"));  // overlong form
	EXPECT_EQ(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, "a\xff", 2, nullptr, 0), 0);
}

TEST(WcharCompat, FailsWithZeroWhenTheOutputIsTooSmall)
{
	wchar_t wide[2];
	EXPECT_EQ(MultiByteToWideChar(CP_UTF8, 0, "abc", 3, wide, 2), 0);
	char narrow[2];
	EXPECT_EQ(WideCharToMultiByte(CP_UTF8, 0, L"éx", 2, narrow, 2, nullptr, nullptr), 0);
}

#endif
