#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineChatFilterList.h"

#include <string>

using GenOnlineChatFilterList::Level;
using GenOnlineChatFilterList::List;

namespace
{
	// The fold tables the service exports, shortened to the entries these cases use.
	const char* const kFold = R"("fold": {
		"map": {"\u0430": "a", "\u0432": "b", "\u0435": "e", "\u043a": "k", "\u043c": "m", "\u043d": "h", "\u043e": "o", "\u0440": "p",
			"\u0441": "c", "\u0442": "t", "\u0443": "y", "\u0445": "x", "\u0456": "i", "\u0458": "j", "\u0455": "s", "\u00df": "ss",
			"\u0623": "\u0627", "\u0625": "\u0627", "\u0661": "1", "\u06f1": "1"},
		"leet": {"0": "o", "1": "i", "3": "e", "4": "a", "5": "s", "6": "\u0431", "7": "t", "@": "a", "$": "s", "!": "i", "|": "l"},
		"leet_alt": {"1": "l", "3": "\u0437", "4": "\u0447"},
		"arabic_prefixes": ["\u0627\u0644", "\u0648\u0627\u0644", "\u0628\u0627\u0644", "\u0641\u0627\u0644", "\u0644\u0644", "\u0648", "\u0641", "\u064a\u0627"]})";

	List MakeList(const std::string& terms, const std::string& exceptions = "[]")
	{
		const std::string body = std::string(R"({"revision": "3f2a0000000000000000000000000000", )") + kFold + R"(, "terms": )" + terms + R"(, "exceptions": )" + exceptions + "}";
		List list;
		EXPECT_TRUE(GenOnlineChatFilterList::Parse(body, list)) << body;
		return list;
	}

	std::wstring Masked(const List& list, std::wstring text, Level setting = Level::Strict)
	{
		GenOnlineChatFilterList::Mask(list, text, setting);
		return text;
	}

	bool Hits(const List& list, const std::wstring& text, Level setting = Level::Strict)
	{
		return !GenOnlineChatFilterList::Find(list, text, setting).empty();
	}

	const char* const kShitAnywhere = R"([{"text": "shit", "match": "anywhere", "language": "en", "level": "strict"}])";
}

TEST(GenOnlineChatFilterList, ParseReadsTheRevision)
{
	const List list = MakeList("[]");
	EXPECT_EQ(list.revision, "3f2a0000000000000000000000000000");
}

TEST(GenOnlineChatFilterList, ParseRefusesABodyThatIsNotAList)
{
	List list;
	list.revision = "kept";
	EXPECT_FALSE(GenOnlineChatFilterList::Parse("", list));
	EXPECT_FALSE(GenOnlineChatFilterList::Parse("not json", list));
	EXPECT_FALSE(GenOnlineChatFilterList::Parse("[]", list));
	EXPECT_FALSE(GenOnlineChatFilterList::Parse(R"({"revision": "abc", "terms": [], "exceptions": []})", list));
	EXPECT_FALSE(GenOnlineChatFilterList::Parse(std::string(R"({"revision": "ABC\r\nX", )") + kFold + R"(, "terms": [], "exceptions": []})", list));
	EXPECT_FALSE(GenOnlineChatFilterList::Parse(std::string(R"({"revision": "abc", )") + kFold + R"(, "terms": [{"text": 5}], "exceptions": []})", list));
	EXPECT_EQ(list.revision, "kept");
}

TEST(GenOnlineChatFilterList, ParseSkipsATermOfAnUnknownMatchMode)
{
	const List list = MakeList(R"([{"text": "heck", "match": "sometimes", "language": "en", "level": "strict"}, {"text": "darn", "match": "word", "language": "en", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"heck darn"), L"heck ****");
}

TEST(GenOnlineChatFilterList, EmptyListMasksNothing)
{
	const List list = MakeList("[]");
	std::wstring text = L"what the shit";
	EXPECT_FALSE(GenOnlineChatFilterList::Mask(list, text, Level::Strict));
	EXPECT_EQ(text, L"what the shit");
}

// ChatTextRulesTests.FlagWordsDoNotRefuseChat of the service: flag words are what the client filter list holds.
TEST(GenOnlineChatFilterList, MasksAnywhereTermsWithTheRetailMaskCharacter)
{
	const List list = MakeList(kShitAnywhere);
	EXPECT_EQ(Masked(list, L"what the shit"), L"what the ****");
	EXPECT_EQ(Masked(list, L"SHIT happens"), L"**** happens");
	// The span ends where the last run ends, so a doubled letter after the term is masked too.
	EXPECT_EQ(Masked(list, L"bullshitter"), L"bull*****er");
	EXPECT_EQ(Masked(list, L"good game"), L"good game");
}

TEST(GenOnlineChatFilterList, ReadsLeetAndTheAlternativeReadingOfOne)
{
	const List list = MakeList(R"([{"text": "shit", "match": "anywhere", "language": "en", "level": "strict"}, {"text": "hell", "match": "word", "language": "en", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"5h!7"), L"****");
	EXPECT_EQ(Masked(list, L"sh1t"), L"****");
	EXPECT_EQ(Masked(list, L"he11 no"), L"**** no");
	EXPECT_EQ(Masked(list, L"$h|t"), L"$h|t");
}

TEST(GenOnlineChatFilterList, FoldsLookAlikesWidthAndMarks)
{
	const List list = MakeList(kShitAnywhere);
	// Cyrillic dze reads as s.
	EXPECT_EQ(Masked(list, L"\x0455hit"), L"****");
	// Full width letters fold to ASCII through NFKD.
	EXPECT_EQ(Masked(list, L"\xFF33\xFF48\xFF49\xFF54!"), L"****!");
	// A combining mark drops out and stays inside the span.
	EXPECT_EQ(Masked(list, L"shi\x0301t"), L"*****");
	EXPECT_EQ(Masked(list, L"sh\x00EDt"), L"****");
	// A format character drops out.
	EXPECT_EQ(Masked(list, L"sh\x200Bit"), L"*****");
}

TEST(GenOnlineChatFilterList, JoinsRowsOfThreeOrMoreSingleCharacters)
{
	const List list = MakeList(R"([{"text": "fuck", "match": "word", "language": "en", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"f u c k you"), L"* * * * you");
	EXPECT_EQ(Masked(list, L"f.u.c.k"), L"*******");
	// Two single characters stay apart.
	EXPECT_EQ(Masked(list, L"fu ck"), L"fu ck");
}

TEST(GenOnlineChatFilterList, RunCountsCapAtTwo)
{
	const List list = MakeList(R"([{"text": "fuck", "match": "word", "language": "en", "level": "strict"}, {"text": "ass", "match": "word", "language": "en", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"fuuuuck"), L"*******");
	EXPECT_EQ(Masked(list, L"ass"), L"***");
	EXPECT_EQ(Masked(list, L"asssss"), L"******");
	EXPECT_EQ(Masked(list, L"as"), L"as");
}

TEST(GenOnlineChatFilterList, WordTermsNeedWordEdges)
{
	const List list = MakeList(R"([{"text": "ass", "match": "word", "language": "en", "level": "strict"}, {"text": "white power", "match": "word", "language": "en", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"classic"), L"classic");
	EXPECT_EQ(Masked(list, L"an ass."), L"an ***.");
	EXPECT_EQ(Masked(list, L"WHITE  POWER."), L"*****  *****.");
	// An exclamation mark is a leet character, so it reads as part of the word.
	EXPECT_EQ(Masked(list, L"white power!"), L"white power!");
	EXPECT_EQ(Masked(list, L"whitepower"), L"whitepower");
	EXPECT_EQ(Masked(list, L"white powers"), L"white powers");
}

TEST(GenOnlineChatFilterList, ArabicWordTermsMayFollowAPrefix)
{
	// kalb, dog.
	const List list = MakeList(R"([{"text": "\u0643\u0644\u0628", "match": "word", "language": "ar", "level": "strict"}, {"text": "cat", "match": "word", "language": "en", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"\x0627\x0644\x0643\x0644\x0628"), L"\x0627\x0644***");
	EXPECT_EQ(Masked(list, L"\x0643\x0644\x0628"), L"***");
	EXPECT_EQ(Masked(list, L"\x0645\x0643\x0644\x0628"), L"\x0645\x0643\x0644\x0628");
	// Tatweel drops out.
	EXPECT_EQ(Masked(list, L"\x0643\x0640\x0644\x0628"), L"****");
	// The prefix rule is for Arabic terms only.
	EXPECT_EQ(Masked(list, L"thecat"), L"thecat");
}

TEST(GenOnlineChatFilterList, ArabicLetterFormsFold)
{
	// akh with alef hamza, written with a plain alef in the list.
	const List list = MakeList(R"([{"text": "\u0627\u062e", "match": "word", "language": "ar", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"\x0623\x062E"), L"**");
	EXPECT_EQ(Masked(list, L"\x0625\x062E"), L"**");
}

// The Scunthorpe case of the service: a hit inside an exception is dropped.
TEST(GenOnlineChatFilterList, ExceptionsSuppressHitsInsideThem)
{
	const List list = MakeList(R"([{"text": "sex", "match": "anywhere", "language": "en", "level": "strict"}, {"text": "cunt", "match": "anywhere", "language": "en", "level": "strict"}])", R"([{"text": "sussex", "level": "strict"}, {"text": "scunthorpe", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"Sussex"), L"Sussex");
	EXPECT_EQ(Masked(list, L"Scunthorpe united"), L"Scunthorpe united");
	EXPECT_EQ(Masked(list, L"sex in sussex"), L"*** in sussex");
	EXPECT_EQ(Masked(list, L"cunt"), L"****");
}

TEST(GenOnlineChatFilterList, LiteralTermsMatchTheUnfoldedLowerCaseText)
{
	const List list = MakeList(R"([{"text": "a$$", "match": "literal", "language": "en", "level": "strict"}])");
	EXPECT_EQ(Masked(list, L"A$$hat"), L"***hat");
	EXPECT_EQ(Masked(list, L"a$$ and a$$"), L"*** and ***");
	// Literal terms skip folding, so a look alike misses.
	EXPECT_EQ(Masked(list, L"\x0430$$"), L"\x0430$$");
}

TEST(GenOnlineChatFilterList, IfNoneMatchQuotesTheRevision)
{
	EXPECT_EQ(GenOnlineChatFilterList::IfNoneMatch("3f2a"), "\"3f2a\"");
	EXPECT_EQ(GenOnlineChatFilterList::IfNoneMatch(""), "");
}

TEST(GenOnlineChatFilterList, FetchesWhenTheAnnouncedRevisionDiffers)
{
	EXPECT_TRUE(GenOnlineChatFilterList::ShouldFetch("", "abc", false));
	EXPECT_TRUE(GenOnlineChatFilterList::ShouldFetch("abd", "abc", false));
	EXPECT_FALSE(GenOnlineChatFilterList::ShouldFetch("abc", "abc", false));
	EXPECT_FALSE(GenOnlineChatFilterList::ShouldFetch("abc", "abc", true));
	EXPECT_TRUE(GenOnlineChatFilterList::ShouldFetch("abc", "", true));
	EXPECT_FALSE(GenOnlineChatFilterList::ShouldFetch("abc", "", false));
}

TEST(GenOnlineChatFilterList, ARequestDuringAFetchRunsOneMoreFetchAfterIt)
{
	GenOnlineChatFilterList::FetchState state;
	unsigned generation = 0;
	unsigned other = 0;
	bool bAgain = true;
	ASSERT_TRUE(state.Begin(generation));
	EXPECT_FALSE(state.Begin(other));
	EXPECT_FALSE(state.Begin(other));
	EXPECT_TRUE(state.Finish(generation, bAgain));
	EXPECT_TRUE(bAgain);
	ASSERT_TRUE(state.Begin(generation));
	EXPECT_TRUE(state.Finish(generation, bAgain));
	EXPECT_FALSE(bAgain);
}

TEST(GenOnlineChatFilterList, ATeardownDuringAFetchLetsTheNextFetchStart)
{
	GenOnlineChatFilterList::FetchState state;
	unsigned dropped = 0;
	unsigned generation = 0;
	unsigned other = 0;
	bool bAgain = true;
	ASSERT_TRUE(state.Begin(dropped));
	EXPECT_FALSE(state.Begin(other));
	state.Reset();
	ASSERT_TRUE(state.Begin(generation));
	EXPECT_FALSE(state.Finish(dropped, bAgain));
	EXPECT_FALSE(bAgain);
	EXPECT_FALSE(state.Begin(other));
	EXPECT_TRUE(state.Finish(generation, bAgain));
	EXPECT_TRUE(bAgain);
}

TEST(GenOnlineChatFilterList, ParseRefusesAWhitespaceOrEmptyFoldValue)
{
	const char* const bodies[] = {
		R"({"revision": "abc", "fold": {"map": {}, "leet": {"x": " "}, "leet_alt": {}, "arabic_prefixes": []}, "terms": [], "exceptions": []})",
		R"({"revision": "abc", "fold": {"map": {}, "leet": {}, "leet_alt": {"x": "\t"}, "arabic_prefixes": []}, "terms": [], "exceptions": []})",
		R"({"revision": "abc", "fold": {"map": {"x": " "}, "leet": {}, "leet_alt": {}, "arabic_prefixes": []}, "terms": [], "exceptions": []})",
		R"({"revision": "abc", "fold": {"map": {}, "leet": {"x": ""}, "leet_alt": {}, "arabic_prefixes": []}, "terms": [], "exceptions": []})",
	};
	for (const char* body : bodies)
	{
		List list;
		list.revision = "kept";
		EXPECT_FALSE(GenOnlineChatFilterList::Parse(body, list)) << body;
		EXPECT_EQ(list.revision, "kept");
	}
}

TEST(GenOnlineChatFilterList, ParseRefusesAnEmptyOrWhitespaceTerm)
{
	const char* const kHead = R"({"revision": "abc", "fold": {"map": {}, "leet": {}, "leet_alt": {}, "arabic_prefixes": []}, )";
	const char* const tails[] = {
		R"("terms": [{"text": "", "match": "word"}], "exceptions": []})",
		R"("terms": [{"text": "  ", "match": "word"}], "exceptions": []})",
		R"("terms": [], "exceptions": [{"text": "", "level": "strict"}]})",
		R"("terms": [], "exceptions": [{"text": "  ", "level": "strict"}]})",
	};
	for (const char* tail : tails)
	{
		List list;
		EXPECT_FALSE(GenOnlineChatFilterList::Parse(std::string(kHead) + tail, list)) << tail;
	}
	List list;
	EXPECT_TRUE(GenOnlineChatFilterList::Parse(std::string(kHead) + R"("terms": [{"text": "two words", "match": "word"}], "exceptions": []})", list));
}

// A list built without Parse can hold a key that starts or ends at a word separator, which has no run.
TEST(GenOnlineChatFilterList, MatchingNeverReadsARunAtAWordSeparator)
{
	const GenOnlineChatFilterList::MatchMode modes[] = { GenOnlineChatFilterList::MatchMode::Word, GenOnlineChatFilterList::MatchMode::Anywhere };
	const wchar_t* const keys[] = { L" ", L" b", L"a ", L"a b", L" a b " };
	for (const GenOnlineChatFilterList::MatchMode mode : modes)
	{
		for (const wchar_t* chars : keys)
		{
			List list;
			GenOnlineChatFilterList::Key key;
			key.chars = chars;
			key.match = mode;
			key.counts.assign(key.chars.size(), 1);
			list.keys.push_back(key);
			std::wstring text = L"a b";
			GenOnlineChatFilterList::Mask(list, text, Level::Strict);
			EXPECT_EQ(text.size(), 3u);
		}
	}
}

TEST(GenOnlineChatFilterList, ATermIsActiveAtItsLevelAndEveryHigherSetting)
{
	const List list = MakeList(R"([{"text": "darn", "match": "word", "language": "en", "level": "extreme"},
		{"text": "heck", "match": "word", "language": "en", "level": "standard"},
		{"text": "shoot", "match": "word", "language": "en", "level": "strict"},
		{"text": "a$$", "match": "literal", "language": "en", "level": "standard"}])");
	EXPECT_EQ(Masked(list, L"darn heck shoot a$$", Level::Off), L"darn heck shoot a$$");
	EXPECT_EQ(Masked(list, L"darn heck shoot a$$", Level::Extreme), L"**** heck shoot a$$");
	EXPECT_EQ(Masked(list, L"darn heck shoot a$$", Level::Standard), L"**** **** shoot ***");
	EXPECT_EQ(Masked(list, L"darn heck shoot a$$", Level::Strict), L"**** **** ***** ***");
}

TEST(GenOnlineChatFilterList, ATermOfAnUnknownOrMissingLevelIsSkipped)
{
	const List list = MakeList(R"([{"text": "darn", "match": "word", "language": "en", "level": "loud"},
		{"text": "heck", "match": "word", "language": "en"},
		{"text": "shoot", "match": "anywhere", "language": "en", "level": "strict"}])",
		R"([{"text": "shootout", "level": "loud"}])");
	EXPECT_EQ(Masked(list, L"darn heck shoot shootout"), L"darn heck ***** *****out");
}

TEST(GenOnlineChatFilterList, ParseRefusesAnExceptionThatIsNotAnObject)
{
	const std::string body = std::string(R"({"revision": "abc", )") + kFold + R"(, "terms": [], "exceptions": ["sussex"]})";
	List list;
	EXPECT_FALSE(GenOnlineChatFilterList::Parse(body, list));
	const std::string noText = std::string(R"({"revision": "abc", )") + kFold + R"(, "terms": [], "exceptions": [{"level": "strict"}]})";
	EXPECT_FALSE(GenOnlineChatFilterList::Parse(noText, list));
}

// ChatFilterTests.AnExceptionTakesTheMostSevereLevelOfTheTermsItProtects of the service: an exception applies from its level up.
TEST(GenOnlineChatFilterList, AnExceptionIsActiveAtItsLevelAndEveryHigherSetting)
{
	const List list = MakeList(R"([{"text": "sex", "match": "anywhere", "language": "en", "level": "standard"},
		{"text": "cunt", "match": "anywhere", "language": "en", "level": "standard"}])",
		R"([{"text": "sussex", "level": "strict"}, {"text": "scunthorpe", "level": "standard"}])");
	EXPECT_EQ(Masked(list, L"Sussex", Level::Standard), L"Su****");
	EXPECT_EQ(Masked(list, L"Sussex", Level::Strict), L"Sussex");
	EXPECT_EQ(Masked(list, L"Scunthorpe", Level::Standard), L"Scunthorpe");
	EXPECT_EQ(Masked(list, L"Scunthorpe", Level::Extreme), L"Scunthorpe");
}

// TextLanguageTests.GermanUmlautsFoldToTheirBaseLetter and TheUmlautDigraphsAreNotRead of the service.
TEST(GenOnlineChatFilterList, GermanUmlautsFoldToTheirBaseLetter)
{
	const List list = MakeList(R"([{"text": "blodmann", "match": "word", "language": "de", "level": "standard"}])");
	for (const wchar_t* text : { L"Bl\x00F6" L"dmann", L"BL\x00D6" L"DMANN", L"blodmann", L"bl0dmann", L"b l \x00F6 d m a n n", L"du Bl\x00F6" L"dmann" })
	{
		EXPECT_TRUE(Hits(list, text, Level::Standard));
	}
	EXPECT_FALSE(Hits(list, L"bloedmann"));
	EXPECT_EQ(Masked(list, L"du Bl\x00F6" L"dmann"), L"du ********");
}

// TextLanguageTests.GermanSharpSFoldsToTwoSs of the service: one character of the text folds to the two of the map value.
TEST(GenOnlineChatFilterList, GermanSharpSFoldsToTwoSs)
{
	const List list = MakeList(R"([{"text": "fusspilz", "match": "anywhere", "language": "de", "level": "strict"}])");
	for (const wchar_t* text : { L"Fu\x00DF" L"pilz", L"FU\x1E9E" L"PILZ", L"fusspilz", L"fu55pilz" })
	{
		EXPECT_TRUE(Hits(list, text));
	}
	EXPECT_EQ(Masked(list, L"Fu\x00DF" L"pilz!"), L"*******!");
}

TEST(GenOnlineChatFilterList, AFoldValueOfSeveralCharactersReplacesTheWholeCharacter)
{
	const std::string body = R"({"revision": "abc", "fold": {"map": {"\u00e6": "ae"}, "leet": {}, "leet_alt": {}, "arabic_prefixes": []},
		"terms": [{"text": "aeon", "match": "word", "language": "en", "level": "strict"}], "exceptions": []})";
	List list;
	ASSERT_TRUE(GenOnlineChatFilterList::Parse(body, list));
	EXPECT_EQ(Masked(list, L"an \x00E6on ago"), L"an *** ago");
}

// TextLanguageTests.RussianLookAlikesFoldInBothDirections and RussianTermsStayQuietOnOtherText of the service.
TEST(GenOnlineChatFilterList, RussianLookAlikesFoldInBothDirections)
{
	const List list = MakeList(R"([{"text": "\u0434ypak", "match": "word", "language": "ru", "level": "standard"}])");
	for (const wchar_t* text : { L"\x0434\x0443\x0440\x0430\x043A", L"\x0414\x0423\x0420\x0410\x041A", L"\x0434ypak", L"\x0434\x0443\x0440@\x043A",
		L"\x0434\x0443pa\x043A", L"\x0434 \x0443 \x0440 \x0430 \x043A" })
	{
		EXPECT_TRUE(Hits(list, text, Level::Standard));
	}
	for (const wchar_t* text : { L"\x0434\x0443\x0440\x0430\x043A\x0438", L"\x043A\x0443\x0440\x0430\x043A", L"3 players 4 teams 6 slots" })
	{
		EXPECT_FALSE(Hits(list, text));
	}
	EXPECT_FALSE(Hits(list, L"\x0434\x0443\x0440\x0430\x043A", Level::Extreme));
}

// TextLanguageTests.ARussianTermOfLookAlikesOnlyHitsItsLatinSpelling of the service.
TEST(GenOnlineChatFilterList, ARussianTermOfLookAlikesHitsBothScripts)
{
	const List list = MakeList(R"([{"text": "xam", "match": "word", "language": "ru", "level": "standard"}])");
	for (const wchar_t* text : { L"\x0445\x0430\x043C", L"\x0425\x0410\x041C", L"xam", L"\x0445" L"a\x043C" })
	{
		EXPECT_TRUE(Hits(list, text));
	}
}

// TextLanguageTests.RussianLeetThreeReadsAsZe, RussianLeetSixReadsAsBe and RussianLeetFourReadsAsCheInTheSecondReading of the service.
TEST(GenOnlineChatFilterList, RussianLeetReadsThreeSixAndFour)
{
	const List ze = MakeList(R"([{"text": "\u0437\u043bo\u0438", "match": "word", "language": "ru", "level": "standard"}])");
	for (const wchar_t* text : { L"3\x043B\x043E\x0439", L"\x0437 \x043B \x043E \x0439", L"\x0437\x043B\x043E\x0301\x0439", L"\x0417\x041B\x041E\x0419" })
	{
		EXPECT_TRUE(Hits(ze, text));
	}
	const List be = MakeList(R"([{"text": "\u0431\u043b\u0438h", "match": "word", "language": "ru", "level": "standard"}])");
	EXPECT_TRUE(Hits(be, L"6\x043B\x0438\x043D"));
	EXPECT_TRUE(Hits(be, L"\x0411\x043B\x0438\x043D"));
	const List che = MakeList(R"([{"text": "\u0447ept", "match": "word", "language": "ru", "level": "standard"}])");
	for (const wchar_t* text : { L"4\x0451\x0440\x0442", L"\x0447\x0451\x0440\x0442", L"4\x0435\x0440\x0442" })
	{
		EXPECT_TRUE(Hits(che, text));
	}
}

// TextFolding.NeedsAlternative of the service: the second reading runs for any key of leet_alt.
TEST(GenOnlineChatFilterList, TheSecondReadingRunsForAnyKeyOfTheAlternativeTable)
{
	const std::string body = R"({"revision": "abc", "fold": {"map": {}, "leet": {}, "leet_alt": {"9": "g"}, "arabic_prefixes": []},
		"terms": [{"text": "egg", "match": "word", "language": "en", "level": "strict"}], "exceptions": []})";
	List list;
	ASSERT_TRUE(GenOnlineChatFilterList::Parse(body, list));
	EXPECT_EQ(Masked(list, L"an e99"), L"an ***");
	EXPECT_EQ(Masked(list, L"an e88"), L"an e88");
}
