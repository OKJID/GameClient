#include "GameNetwork/GenOnline/GenOnlineChatFilterList.h"

#include "GameNetwork/GenOnline/json.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cwctype>

namespace GenOnlineChatFilterList
{
namespace
{
	// The ICU of Windows 10 1903 and later, the library the service folds with on its side.
	struct Icu
	{
		typedef int8_t (__cdecl *CharTypeFn)(int32_t);
		typedef int32_t (__cdecl *ToLowerFn)(int32_t);
		typedef const void* (__cdecl *NfkdFn)(int*);
		typedef int32_t (__cdecl *NormalizeFn)(const void*, const wchar_t*, int32_t, wchar_t*, int32_t, int*);

		CharTypeFn charType = nullptr;
		ToLowerFn toLower = nullptr;
		NormalizeFn normalize = nullptr;
		const void* nfkd = nullptr;
	};

	const Icu& GetIcu()
	{
		static const Icu icu = []()
		{
			Icu loaded;
#if !defined(_WIN32) && !defined(__APPLE__)
			// Load ICU on POSIX, libicucore on macOS and libicuuc on Linux. Without it the filter skips normalization.
			return loaded;
#else
			HMODULE module = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
			if (module == nullptr)
			{
				module = LoadLibraryExW(L"icuuc.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
			}
			if (module == nullptr)
			{
				return loaded;
			}
			Icu::NfkdFn getNfkd = reinterpret_cast<Icu::NfkdFn>(GetProcAddress(module, "unorm2_getNFKDInstance"));
			loaded.charType = reinterpret_cast<Icu::CharTypeFn>(GetProcAddress(module, "u_charType"));
			loaded.toLower = reinterpret_cast<Icu::ToLowerFn>(GetProcAddress(module, "u_tolower"));
			loaded.normalize = reinterpret_cast<Icu::NormalizeFn>(GetProcAddress(module, "unorm2_normalize"));
			int error = 0;
			loaded.nfkd = getNfkd != nullptr ? getNfkd(&error) : nullptr;
			if (loaded.charType == nullptr || loaded.toLower == nullptr || loaded.normalize == nullptr || loaded.nfkd == nullptr || error > 0)
			{
				return Icu();
			}
			return loaded;
#endif
		}();
		return icu;
	}

	// UCharCategory values of ICU.
	enum : int8_t
	{
		kUppercaseLetter = 1,
		kModifierLetter = 4,
		kOtherLetter = 5,
		kNonSpacingMark = 6,
		kEnclosingMark = 7,
		kSpacingMark = 8,
		kDecimalDigit = 9,
		kFormat = 16,
	};

	// shortcut: without ICU letters and digits come from the C runtime and NFKD and mark removal are skipped, which only Windows before 1903 hits.
	int8_t CharType(wchar_t c)
	{
		const Icu& icu = GetIcu();
		if (icu.charType != nullptr)
		{
			return icu.charType(c);
		}
		return std::iswdigit(c) ? kDecimalDigit : std::iswalpha(c) ? kOtherLetter : 0;
	}

	wchar_t ToLower(wchar_t c)
	{
		const Icu& icu = GetIcu();
		return icu.toLower != nullptr ? static_cast<wchar_t>(icu.toLower(c)) : static_cast<wchar_t>(std::towlower(c));
	}

	std::wstring Nfkd(const std::wstring& rune)
	{
		const Icu& icu = GetIcu();
		if (icu.normalize == nullptr)
		{
			return rune;
		}
		wchar_t out[64];
		int error = 0;
		const int32_t length = icu.normalize(icu.nfkd, rune.data(), static_cast<int32_t>(rune.size()), out, 64, &error);
		return error > 0 || length < 0 ? rune : std::wstring(out, length);
	}

	struct FoldedChar
	{
		wchar_t c;
		size_t start;
		size_t end;
	};

	struct Run
	{
		wchar_t c;
		int count;
		size_t start;
		size_t end;
		bool bTokenStart;
		bool bTokenEnd;
	};

	typedef std::vector<FoldedChar> Word;

	// TextFolding.Fold of the service: NFKD of each code point, marks, format characters and tatweel dropped, invariant lower case, then the fold map.
	std::vector<FoldedChar> Fold(const List& list, const std::wstring& text)
	{
		std::vector<FoldedChar> folded;
		folded.reserve(text.size());
		size_t index = 0;
		while (index < text.size())
		{
			const size_t start = index;
			std::wstring rune(1, text[index]);
			if (IS_HIGH_SURROGATE(text[index]) && index + 1 < text.size() && IS_LOW_SURROGATE(text[index + 1]))
			{
				rune += text[index + 1];
			}
			else if (IS_HIGH_SURROGATE(text[index]) || IS_LOW_SURROGATE(text[index]))
			{
				rune = L"\xFFFD";
			}
			index += rune.size() == 2 ? 2 : 1;

			for (wchar_t raw : Nfkd(rune))
			{
				const int8_t type = CharType(raw);
				if (type == kNonSpacingMark || type == kEnclosingMark || type == kSpacingMark || type == kFormat || raw == L'\x0640')
				{
					continue;
				}
				const wchar_t c = ToLower(raw);
				const auto mapped = list.fold.find(c);
				if (mapped == list.fold.end())
				{
					folded.push_back(FoldedChar{ c, start, index });
					continue;
				}
				for (wchar_t replacement : mapped->second)
				{
					folded.push_back(FoldedChar{ replacement, start, index });
				}
			}
		}
		return folded;
	}

	bool IsWordChar(const List& list, wchar_t c)
	{
		const int8_t type = CharType(c);
		return (type >= kUppercaseLetter && type <= kOtherLetter) || type == kDecimalDigit || list.leet.count(c) != 0;
	}

	// TextFolding.Words of the service for chat: maximal word pieces, and a row of 3 or more one character pieces joins into one word.
	std::vector<Word> Words(const List& list, const std::vector<FoldedChar>& folded)
	{
		std::vector<Word> pieces;
		bool bInWord = false;
		for (const FoldedChar& c : folded)
		{
			if (IsWordChar(list, c.c))
			{
				if (!bInWord)
				{
					pieces.emplace_back();
					bInWord = true;
				}
				pieces.back().push_back(c);
			}
			else
			{
				bInWord = false;
			}
		}

		std::vector<Word> words;
		size_t i = 0;
		while (i < pieces.size())
		{
			size_t j = i;
			while (j < pieces.size() && pieces[j].size() == 1)
			{
				++j;
			}
			if (j - i >= 3)
			{
				Word joined;
				for (size_t k = i; k < j; ++k)
				{
					joined.push_back(pieces[k][0]);
				}
				words.push_back(joined);
				i = j;
			}
			else
			{
				words.push_back(pieces[i]);
				++i;
			}
		}
		return words;
	}

	bool NeedsAlternative(const List& list, const std::vector<Word>& words)
	{
		for (const Word& word : words)
		{
			for (const FoldedChar& c : word)
			{
				if (list.leetAlt.count(c.c) != 0)
				{
					return true;
				}
			}
		}
		return false;
	}

	// TextFolding.Latin of the service: the leet reading of each character, collapsed into runs of one repeated character.
	std::vector<Run> Reading(const List& list, const std::vector<Word>& words, bool bAlternative)
	{
		std::vector<Run> runs;
		for (const Word& word : words)
		{
			const size_t first = runs.size();
			for (const FoldedChar& folded : word)
			{
				wchar_t c = folded.c;
				const auto alt = list.leetAlt.find(c);
				const auto leet = list.leet.find(c);
				if (bAlternative && alt != list.leetAlt.end())
				{
					c = alt->second;
				}
				else if (leet != list.leet.end())
				{
					c = leet->second;
				}
				if (runs.size() > first && runs.back().c == c)
				{
					++runs.back().count;
					runs.back().end = folded.end;
				}
				else
				{
					runs.push_back(Run{ c, 1, folded.start, folded.end, runs.size() == first, false });
				}
			}
			if (runs.size() > first)
			{
				runs.back().bTokenEnd = true;
			}
		}
		return runs;
	}

	// The reading as matched: run characters with one space between words, and for each position its run or -1 at a space.
	void Stream(const std::vector<Run>& runs, std::wstring& stream, std::vector<int>& runAt)
	{
		for (size_t i = 0; i < runs.size(); ++i)
		{
			if (runs[i].bTokenStart && !stream.empty())
			{
				stream += L' ';
				runAt.push_back(-1);
			}
			stream += runs[i].c;
			runAt.push_back(static_cast<int>(i));
		}
	}

	std::wstring WordBefore(const std::vector<Run>& runs, int run)
	{
		int start = run;
		while (start > 0 && !runs[start].bTokenStart)
		{
			--start;
		}
		std::wstring prefix;
		for (int i = start; i < run; ++i)
		{
			prefix.append(std::min(runs[i].count, 2), runs[i].c);
		}
		return prefix;
	}

	// The run at a stream position, or -1 at a word separator or past the end.
	int StreamRun(const std::vector<int>& runAt, size_t position)
	{
		return position < runAt.size() ? runAt[position] : -1;
	}

	bool Accepts(const List& list, const Key& key, const std::vector<Run>& runs, const std::vector<int>& runAt, size_t startPosition, size_t endPosition)
	{
		const int first = StreamRun(runAt, startPosition);
		const int last = StreamRun(runAt, endPosition);
		if (first < 0 || last < 0 || static_cast<size_t>(first) >= runs.size() || static_cast<size_t>(last) >= runs.size())
		{
			return false;
		}
		for (size_t k = 0; k < key.counts.size(); ++k)
		{
			const int run = StreamRun(runAt, startPosition + k);
			if (run >= 0 && static_cast<size_t>(run) < runs.size() && runs[run].count < key.counts[k])
			{
				return false;
			}
		}
		if (key.match != MatchMode::Word)
		{
			return true;
		}
		if (!runs[last].bTokenEnd)
		{
			return false;
		}
		if (runs[first].bTokenStart)
		{
			return true;
		}
		if (!key.bArabic)
		{
			return false;
		}
		const std::wstring before = WordBefore(runs, first);
		for (const std::wstring& prefix : list.arabicPrefixes)
		{
			if (prefix == before)
			{
				return true;
			}
		}
		return false;
	}

	bool IsActive(Level level, Level setting)
	{
		return level != Level::Off && level <= setting;
	}

	// TextMatcher.Find of the service for one reading, with the hits inside an exception hit dropped.
	void FindInReading(const List& list, const std::vector<Run>& runs, Level setting, std::vector<Span>& spans)
	{
		std::wstring stream;
		std::vector<int> runAt;
		Stream(runs, stream, runAt);

		struct Found
		{
			bool bException;
			int first;
			int last;
		};
		std::vector<Found> found;
		for (const Key& key : list.keys)
		{
			if (!IsActive(key.level, setting) || key.chars.empty() || key.chars.size() > stream.size())
			{
				continue;
			}
			for (size_t position = 0; position + key.chars.size() <= stream.size(); ++position)
			{
				const size_t endPosition = position + key.chars.size() - 1;
				if (stream.compare(position, key.chars.size(), key.chars) == 0 && Accepts(list, key, runs, runAt, position, endPosition))
				{
					found.push_back(Found{ key.bException, StreamRun(runAt, position), StreamRun(runAt, endPosition) });
				}
			}
		}
		for (const Found& hit : found)
		{
			if (hit.bException)
			{
				continue;
			}
			bool bInsideException = false;
			for (const Found& exception : found)
			{
				if (exception.bException && exception.first <= hit.first && hit.last <= exception.last)
				{
					bInsideException = true;
					break;
				}
			}
			if (!bInsideException)
			{
				if (hit.first >= 0 && hit.last >= 0 && static_cast<size_t>(hit.first) < runs.size() && static_cast<size_t>(hit.last) < runs.size())
				{
					spans.push_back(Span{ runs[hit.first].start, runs[hit.last].end });
				}
			}
		}
	}

	// NameKey.LowerRoot of the service: simple lower case mappings, and a dotted capital I becomes i with a combining dot.
	// shortcut: a capital sigma always lowers to the medial form, Java picks the final form at a word end, which only a literal Greek term would notice.
	std::wstring LowerRoot(const std::wstring& text)
	{
		std::wstring lower;
		lower.reserve(text.size());
		for (wchar_t c : text)
		{
			if (c == L'\x0130')
			{
				lower += L"i\x0307";
			}
			else
			{
				lower += ToLower(c);
			}
		}
		return lower;
	}

	std::wstring Widen(const std::string& utf8)
	{
		if (utf8.empty())
		{
			return std::wstring();
		}
		const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
		if (length <= 0)
		{
			return std::wstring();
		}
		std::wstring wide(length, L'\0');
		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
		return wide;
	}

	// A table of one character to a string. A key of another length never occurs in the service tables and is skipped.
	// A value that is empty or holds whitespace would collide with the word separator of the matcher, so the table is refused.
	bool ReadTable(const nlohmann::json& table, std::map<wchar_t, std::wstring>& out)
	{
		if (!table.is_object())
		{
			return false;
		}
		for (auto entry = table.begin(); entry != table.end(); ++entry)
		{
			if (!entry.value().is_string())
			{
				return false;
			}
			const std::wstring from = Widen(entry.key());
			const std::wstring to = Widen(entry.value().get<std::string>());
			if (to.empty() || std::any_of(to.begin(), to.end(), [](wchar_t c) { return std::iswspace(c) != 0; }))
			{
				return false;
			}
			if (from.size() == 1)
			{
				out[from[0]] = to;
			}
		}
		return true;
	}

	// The leet readings replace one character by one. A longer value never occurs in the service tables and is skipped.
	bool ReadReadingTable(const nlohmann::json& table, std::map<wchar_t, wchar_t>& out)
	{
		std::map<wchar_t, std::wstring> read;
		if (!ReadTable(table, read))
		{
			return false;
		}
		for (const auto& entry : read)
		{
			if (entry.second.size() == 1)
			{
				out[entry.first] = entry.second[0];
			}
		}
		return true;
	}

	bool ReadItemLevel(const nlohmann::json& item, Level& level)
	{
		const auto value = item.find("level");
		return value != item.end() && value->is_string() && ReadLevel(value->get<std::string>(), level, false);
	}

	bool IsRevision(const std::string& revision)
	{
		if (revision.empty() || revision.size() > 64)
		{
			return false;
		}
		for (char c : revision)
		{
			if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
			{
				return false;
			}
		}
		return true;
	}

	bool IsBlank(const std::wstring& text)
	{
		return std::all_of(text.begin(), text.end(), [](wchar_t c) { return std::iswspace(c) != 0; });
	}

	// A key is usable when it holds characters and only its word separators are spaces.
	bool IsUsable(const Key& key)
	{
		if (key.chars.empty() || key.chars.front() == L' ' || key.chars.back() == L' ')
		{
			return false;
		}
		for (size_t i = 0; i < key.chars.size(); ++i)
		{
			if ((key.chars[i] == L' ') != (key.counts[i] == 0) || (key.chars[i] != L' ' && std::iswspace(key.chars[i])))
			{
				return false;
			}
		}
		return true;
	}

	// A term or an exception parsed into runs the same way as chat text.
	Key MakeKey(const List& list, const std::wstring& text, MatchMode match, bool bArabic, bool bException)
	{
		Key key;
		key.match = match;
		key.bArabic = bArabic;
		key.bException = bException;
		for (const Run& run : Reading(list, Words(list, Fold(list, text)), false))
		{
			if (run.bTokenStart && !key.chars.empty())
			{
				key.chars += L' ';
				key.counts.push_back(0);
			}
			key.chars += run.c;
			key.counts.push_back(std::min(run.count, 2));
		}
		return key;
	}
}

bool Parse(const std::string& body, List& list)
{
	const nlohmann::json root = nlohmann::json::parse(body, nullptr, false);
	if (root.is_discarded() || !root.is_object())
	{
		return false;
	}
	const auto revision = root.find("revision");
	const auto fold = root.find("fold");
	const auto terms = root.find("terms");
	const auto exceptions = root.find("exceptions");
	if (revision == root.end() || !revision->is_string() || !IsRevision(revision->get<std::string>())
		|| fold == root.end() || !fold->is_object() || terms == root.end() || !terms->is_array() || exceptions == root.end() || !exceptions->is_array())
	{
		return false;
	}

	List parsed;
	parsed.revision = revision->get<std::string>();
	const auto prefixes = fold->find("arabic_prefixes");
	if (!ReadTable(fold->value("map", nlohmann::json()), parsed.fold) || !ReadReadingTable(fold->value("leet", nlohmann::json()), parsed.leet)
		|| !ReadReadingTable(fold->value("leet_alt", nlohmann::json()), parsed.leetAlt) || prefixes == fold->end() || !prefixes->is_array())
	{
		return false;
	}
	for (const nlohmann::json& prefix : *prefixes)
	{
		if (!prefix.is_string())
		{
			return false;
		}
		parsed.arabicPrefixes.push_back(Widen(prefix.get<std::string>()));
	}

	for (const nlohmann::json& term : *terms)
	{
		if (!term.is_object() || !term.contains("text") || !term["text"].is_string() || !term.contains("match") || !term["match"].is_string())
		{
			return false;
		}
		const std::wstring text = Widen(term["text"].get<std::string>());
		const std::string match = term["match"].get<std::string>();
		const bool bArabic = term.contains("language") && term["language"].is_string() && term["language"].get<std::string>() == "ar";
		if (text.empty() || IsBlank(text))
		{
			return false;
		}
		// A level this client does not know is skipped like an unknown match mode, so a newer service list still loads.
		Level level = Level::Extreme;
		if (!ReadItemLevel(term, level))
		{
			continue;
		}
		if (match == "literal")
		{
			parsed.literals.push_back(Literal{ LowerRoot(text), level });
		}
		else if (match == "anywhere" || match == "word")
		{
			Key key = MakeKey(parsed, text, match == "word" ? MatchMode::Word : MatchMode::Anywhere, bArabic, false);
			if (!IsUsable(key))
			{
				return false;
			}
			key.level = level;
			parsed.keys.push_back(std::move(key));
		}
	}
	for (const nlohmann::json& exception : *exceptions)
	{
		if (!exception.is_object() || !exception.contains("text") || !exception["text"].is_string())
		{
			return false;
		}
		const std::wstring text = Widen(exception["text"].get<std::string>());
		Key key = MakeKey(parsed, text, MatchMode::Anywhere, false, true);
		if (text.empty() || IsBlank(text) || !IsUsable(key))
		{
			return false;
		}
		if (!ReadItemLevel(exception, key.level))
		{
			continue;
		}
		parsed.keys.push_back(std::move(key));
	}

	list = std::move(parsed);
	return true;
}

bool ReadLevel(const std::string& text, Level& level, bool bAllowOff)
{
	for (const Level known : { Level::Off, Level::Extreme, Level::Standard, Level::Strict })
	{
		if (text == LevelName(known) && (bAllowOff || known != Level::Off))
		{
			level = known;
			return true;
		}
	}
	return false;
}

const char* LevelName(Level level)
{
	switch (level)
	{
	case Level::Off:
		return "off";
	case Level::Extreme:
		return "extreme";
	case Level::Strict:
		return "strict";
	default:
		return "standard";
	}
}

std::vector<Span> Find(const List& list, const std::wstring& text, Level setting)
{
	std::vector<Span> spans;
	if (text.empty() || setting == Level::Off)
	{
		return spans;
	}

	if (!list.literals.empty())
	{
		const std::wstring lower = LowerRoot(text);
		for (const Literal& entry : list.literals)
		{
			if (!IsActive(entry.level, setting))
			{
				continue;
			}
			const std::wstring& literal = entry.text;
			for (size_t at = lower.find(literal); at != std::wstring::npos; at = lower.find(literal, at + 1))
			{
				// Lower case keeps the length except for a dotted capital I, then the whole text is the span.
				const bool bSameLength = lower.size() == text.size();
				spans.push_back(bSameLength ? Span{ at, at + literal.size() } : Span{ 0, text.size() });
			}
		}
	}

	if (!list.keys.empty())
	{
		const std::vector<Word> words = Words(list, Fold(list, text));
		FindInReading(list, Reading(list, words, false), setting, spans);
		if (NeedsAlternative(list, words))
		{
			FindInReading(list, Reading(list, words, true), setting, spans);
		}
	}
	return spans;
}

bool Mask(const List& list, std::wstring& text, Level setting)
{
	bool bChanged = false;
	for (const Span& span : Find(list, text, setting))
	{
		for (size_t i = span.start; i < span.end && i < text.size(); ++i)
		{
			if (text[i] != L' ' && text[i] != L'*')
			{
				text[i] = L'*';
				bChanged = true;
			}
		}
	}
	return bChanged;
}

std::string IfNoneMatch(const std::string& revision)
{
	return revision.empty() ? std::string() : "\"" + revision + "\"";
}

bool ShouldFetch(const std::string& loadedRevision, const std::string& announcedRevision, bool bSessionStart)
{
	return announcedRevision.empty() ? bSessionStart : announcedRevision != loadedRevision;
}

bool FetchState::Begin(unsigned& generation)
{
	if (m_bFetching)
	{
		m_bAgain = true;
		return false;
	}
	m_bFetching = true;
	generation = m_generation;
	return true;
}

bool FetchState::Finish(unsigned generation, bool& bAgain)
{
	bAgain = false;
	if (!m_bFetching || generation != m_generation)
	{
		return false;
	}
	m_bFetching = false;
	bAgain = m_bAgain;
	m_bAgain = false;
	return true;
}

void FetchState::Reset()
{
	++m_generation;
	m_bFetching = false;
	m_bAgain = false;
}
}
