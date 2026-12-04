#include <gtest/gtest.h>
#include <string>

#include "GameClient/GenOnlineMotd.h"
#include "WW3D2/render2dsentence.h"

namespace
{

const Color White = GameMakeColor(255, 255, 255, 255);

// The line with each span marker written as {c:RRGGBB}, {s:N} or {r}, so a test reads the whole row at once.
std::wstring Show(const UnicodeString &line)
{
	std::wstring out;
	const WideChar *p = line.str();
	while (*p != 0)
	{
		const int length = Sentence_Span_Length(p);
		if (length == 4)
		{
			wchar_t buffer[16];
			swprintf(buffer, 16, L"{c:%02X%02X%02X}", p[1] - SENTENCE_SPAN_CHANNEL, p[2] - SENTENCE_SPAN_CHANNEL, p[3] - SENTENCE_SPAN_CHANNEL);
			out += buffer;
		}
		else if (length == 2)
		{
			out += L"{s:" + std::to_wstring(p[1] - SENTENCE_SPAN_CHANNEL) + L"}";
		}
		else if (length == 1)
		{
			out += L"{r}";
		}
		else
		{
			out += *p;
			++p;
			continue;
		}
		p += length;
	}
	return out;
}

std::wstring Row(const wchar_t *line)
{
	return Show(GenOnlineMotdLine(UnicodeString(line), White).text);
}

} // namespace

TEST(GenOnlineMotdTest, PlainLineStaysAsWritten)
{
	const GenOnlineMotdRow row = GenOnlineMotdLine(UnicodeString(L"  Thanks for testing.\r"), White);
	EXPECT_EQ(Show(row.text), L"Thanks for testing.");
	EXPECT_EQ(row.color, White);
}

TEST(GenOnlineMotdTest, EmptyLineIsABlankRow)
{
	EXPECT_EQ(Row(L""), L" ");
}

TEST(GenOnlineMotdTest, HeadingIsBoldInTheNoticeColour)
{
	const GenOnlineMotdRow row = GenOnlineMotdLine(UnicodeString(L"# Community rules"), White);
	EXPECT_EQ(Show(row.text), L"{s:2}Community rules");
	EXPECT_EQ(row.color, GameMakeColor(255, 194, 15, 255));
}

TEST(GenOnlineMotdTest, EscapedHashIsText)
{
	EXPECT_EQ(Row(L"\\# 1 rule"), L"# 1 rule");
}

TEST(GenOnlineMotdTest, RetailColourPrefixStillColoursTheLine)
{
	const GenOnlineMotdRow row = GenOnlineMotdLine(UnicodeString(L"\\ffff8800Notes"), White);
	EXPECT_EQ(Show(row.text), L"Notes");
	EXPECT_EQ(row.color, GameMakeColor(255, 136, 0, 255));
	EXPECT_EQ(Row(L"\\\\path"), L"\\path");
}

TEST(GenOnlineMotdTest, RoleAndHexColoursAreSpans)
{
	EXPECT_EQ(Row(L"Visit [c=error]now[/c] or [c=#00FF7f]later[/c]."),
		L"Visit {r}{c:FF5E5E}now{r} or {r}{c:00FF7F}later{r}.");
}

TEST(GenOnlineMotdTest, ColoursNestAndPopBack)
{
	EXPECT_EQ(Row(L"[c=notice]a[c=error]b[/c]c[/c]d"), L"{c:FFC20F}a{r}{c:FF5E5E}b{r}{c:FFC20F}c{r}d");
}

TEST(GenOnlineMotdTest, LinkAndBold)
{
	EXPECT_EQ(Row(L"See [link]playgenerals.online[/link] [b]now[/b]"),
		L"See {r}{c:7D86FF}playgenerals.online{r} {r}{s:2}now");
}

TEST(GenOnlineMotdTest, ClosingTagsOnlyCloseTheirOwnKind)
{
	EXPECT_EQ(Row(L"[link]a[/c]b[/link]c"), L"{c:7D86FF}a[/c]b{r}c");
	EXPECT_EQ(Row(L"[c=error]a[/link]b[/c]"), L"{c:FF5E5E}a[/link]b");
	EXPECT_EQ(Row(L"a[/b]b"), L"a[/b]b");
}

TEST(GenOnlineMotdTest, HeadingStaysBoldAfterClosingBold)
{
	EXPECT_EQ(Row(L"# A [b]b[/b] c"), L"{s:2}A b c");
}

TEST(GenOnlineMotdTest, UnknownTagsAndDoubledBracketShowAsText)
{
	EXPECT_EQ(Row(L"[[x] [c=nope]y[/c] [img=1] [c=red"), L"[x] [c=nope]y[/c] [img=1] [c=red");
}

TEST(GenOnlineMotdTest, InjectedSpanMarkersAreRemoved)
{
	UnicodeString line(L"a");
	line.concat((WideChar)SENTENCE_SPAN_COLOR);
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + 255));
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL));
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL));
	line.concat(L"b");
	EXPECT_EQ(Show(GenOnlineMotdLine(line, White).text), L"ab");
}

TEST(GenOnlineMotdTest, SplitsRowsOnNewlines)
{
	std::vector<GenOnlineMotdRow> rows;
	GenOnlineMotdRows(AsciiString("# Title\r\nline [c=success]ok[/c]\n"), White, rows);
	ASSERT_EQ(rows.size(), 3u);
	EXPECT_EQ(Show(rows[0].text), L"{s:2}Title");
	EXPECT_EQ(Show(rows[1].text), L"line {r}{c:5FD38A}ok");
	EXPECT_EQ(Show(rows[2].text), L" ");
}

TEST(GenOnlineMotdTest, EmptyLinesAreBlankRows)
{
	std::vector<GenOnlineMotdRow> rows;
	GenOnlineMotdRows(AsciiString("a\n\nb"), White, rows);
	ASSERT_EQ(rows.size(), 3u);
	EXPECT_EQ(Show(rows[0].text), L"a");
	EXPECT_EQ(Show(rows[1].text), L" ");
	EXPECT_EQ(Show(rows[2].text), L"b");
}

namespace
{
const char *const ImageId = "0123456789abcdef0123456789abcdef";
}

TEST(GenOnlineMotdTest, ImageLineIsExactAfterTrimming)
{
	AsciiString id;
	EXPECT_TRUE(GenOnlineMotdImageLine(UnicodeString(L"  [img=0123456789abcdef0123456789abcdef]\r"), id));
	EXPECT_STREQ(id.str(), ImageId);
}

TEST(GenOnlineMotdTest, ImageLineRejectsOtherForms)
{
	AsciiString id;
	EXPECT_FALSE(GenOnlineMotdImageLine(UnicodeString(L"[img=0123456789ABCDEF0123456789abcdef]"), id));
	EXPECT_FALSE(GenOnlineMotdImageLine(UnicodeString(L"[img=0123456789abcdef0123456789abcde]"), id));
	EXPECT_FALSE(GenOnlineMotdImageLine(UnicodeString(L"[img=0123456789abcdef0123456789abcdef0]"), id));
	EXPECT_FALSE(GenOnlineMotdImageLine(UnicodeString(L"text [img=0123456789abcdef0123456789abcdef]"), id));
	EXPECT_FALSE(GenOnlineMotdImageLine(UnicodeString(L"[img=0123456789abcdef0123456789abcdeg]"), id));
	EXPECT_FALSE(GenOnlineMotdImageLine(UnicodeString(L"[IMG=0123456789abcdef0123456789abcdef]"), id));
}

TEST(GenOnlineMotdTest, OnlyTheFirstFourImageLinesAreImageRows)
{
	std::vector<GenOnlineMotdRow> rows;
	GenOnlineMotdRows(AsciiString("[img=0123456789abcdef0123456789abcdef]\n[img=0123456789abcdef0123456789abcdef]\n[img=0123456789abcdef0123456789abcdef]\n[img=0123456789abcdef0123456789abcdef]\n[img=0123456789abcdef0123456789abcdef]\ntext\n"), White, rows);
	ASSERT_EQ(rows.size(), 7u);
	for (int i = 0; i < 4; ++i)
	{
		EXPECT_STREQ(rows[i].imageId.str(), ImageId);
		EXPECT_EQ(Show(rows[i].text), L" ");
	}
	EXPECT_TRUE(rows[4].imageId.isEmpty());
	EXPECT_EQ(Show(rows[4].text), L"[img=0123456789abcdef0123456789abcdef]");
	EXPECT_TRUE(rows[5].imageId.isEmpty());
}
