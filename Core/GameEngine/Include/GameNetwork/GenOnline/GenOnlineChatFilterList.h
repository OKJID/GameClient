#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

// The chat filter list of the service, GET /api/v1/chat/filter, applied to inbound text the way the service folds and matches it.
// The rules follow the services chat filter contract and the TextFolding and TextMatcher code of the service.
namespace GenOnlineChatFilterList
{
	// The filter setting of the player and the level of a listed item, in rising order. An item is active at its level and every higher setting.
	enum class Level
	{
		Off,
		Extreme,
		Standard,
		Strict,
	};

	// Reads extreme, standard or strict, and off when bAllowOff is TRUE. Returns FALSE for any other text.
	bool ReadLevel(const std::string& text, Level& level, bool bAllowOff);

	const char* LevelName(Level level);

	enum class MatchMode
	{
		Anywhere,
		Word,
		Literal,
	};

	// A term or an exception as the matcher reads it. chars holds the run characters with one space between words and counts
	// holds the repeats each run needs, capped at 2, with 0 at a space.
	struct Key
	{
		std::wstring chars;
		std::vector<int> counts;
		MatchMode match = MatchMode::Anywhere;
		Level level = Level::Extreme;
		bool bArabic = false;
		bool bException = false;
	};

	// A literal term in lower case, matched on the unfolded text.
	struct Literal
	{
		std::wstring text;
		Level level = Level::Extreme;
	};

	struct List
	{
		std::string revision;
		// A folded character becomes the whole string, which may hold several characters.
		std::map<wchar_t, std::wstring> fold;
		std::map<wchar_t, wchar_t> leet;
		std::map<wchar_t, wchar_t> leetAlt;
		std::vector<std::wstring> arabicPrefixes;
		std::vector<Literal> literals;
		std::vector<Key> keys;
	};

	// Half open range of UTF-16 positions in the original text.
	struct Span
	{
		size_t start = 0;
		size_t end = 0;
	};

	// Reads a list body. Returns FALSE and leaves list untouched when the body is not a list with a revision of lowercase hex characters.
	bool Parse(const std::string& body, List& list);

	// The spans of text that a term active at the setting matches, after the active exceptions dropped the hits inside them.
	std::vector<Span> Find(const List& list, const std::wstring& text, Level setting);

	// Replaces every character of a matched span with the mask character of the retail LanguageFilter, spaces excepted.
	// Returns TRUE when text changed.
	bool Mask(const List& list, std::wstring& text, Level setting);

	// The If-None-Match value for the revision the client holds, empty without a revision.
	std::string IfNoneMatch(const std::string& revision);

	// TRUE when the client fetches the list. A service that announces no revision gets one fetch at the start of the session.
	bool ShouldFetch(const std::string& loadedRevision, const std::string& announcedRevision, bool bSessionStart);

	// Keeps one list download at a time. A teardown drops the running download without its answer, so Reset lets the next one start.
	class FetchState
	{
	public:
		// Returns FALSE while a download runs and asks for one more after it.
		bool Begin(unsigned& generation);
		// Returns FALSE for the answer of a download that a Reset dropped. bAgain is TRUE when a request came during the download.
		bool Finish(unsigned generation, bool& bAgain);
		void Reset();

	private:
		unsigned m_generation = 0;
		bool m_bFetching = false;
		bool m_bAgain = false;
	};
}
