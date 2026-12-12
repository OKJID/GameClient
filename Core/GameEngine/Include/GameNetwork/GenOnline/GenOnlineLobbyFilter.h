#pragma once

#include <algorithm>
#include <string>

#include "GameNetwork/GenOnline/json.hpp"

// The kind of game a host announces in the name of the game, the service has no field for it.
enum GenOnlineLobbyMode
{
	GENONLINE_LOBBY_MODE_ALL,	///< no kind found, and the filter value that shows every game
	GENONLINE_LOBBY_MODE_1V1,
	GENONLINE_LOBBY_MODE_TEAM,
	GENONLINE_LOBBY_MODE_FFA,
	GENONLINE_LOBBY_MODE_AOD,
	GENONLINE_LOBBY_MODE_COUNT
};

inline const char *GenOnlineLobbyModeKey(int mode)
{
	static const char *const keys[GENONLINE_LOBBY_MODE_COUNT] = { "all", "1v1", "team", "ffa", "aod" };
	return keys[mode > 0 && mode < GENONLINE_LOBBY_MODE_COUNT ? mode : 0];
}

// Reads the kind out of free text such as "3 vs 3 no rules", "2x2 pros", "FFA 6", "1v1v1" or "[AOD] wave 20".
// A map name is passed too, because an Art of Defense map says so in its name while the host often does not.
inline GenOnlineLobbyMode GenOnlineLobbyDetectMode(const std::string &name, const std::string &map = std::string())
{
	const auto isDigit = [](char c) { return c >= '0' && c <= '9'; };
	const auto lower = [](std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)(c < 0x80 ? tolower(c) : c); });
		return text;
	};
	const auto letters = [](const std::string &text)
	{
		std::string out;
		for (const char c : text)
		{
			if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
			{
				out += c;
			}
		}
		return out;
	};
	const std::string text = lower(name);
	const std::string words = letters(text);
	const std::string mapWords = letters(lower(map));
	for (const char *word : { "aod", "artofdefense", "artofdefence" })
	{
		if (words.find(word) != std::string::npos || mapWords.find(word) != std::string::npos)
		{
			return GENONLINE_LOBBY_MODE_AOD;
		}
	}
	for (const char *word : { "ffa", "freeforall" })
	{
		if (words.find(word) != std::string::npos)
		{
			return GENONLINE_LOBBY_MODE_FFA;
		}
	}

	// Sides written as single digits around v, vs, x or on, with spaces allowed: "2v2", "3 vs 3", "1x1x1", "2on2".
	// A longer number is no side, so "1v1 10k" and "v1.04" find nothing wrong.
	GenOnlineLobbyMode found = GENONLINE_LOBBY_MODE_ALL;
	const size_t length = text.size();
	for (size_t start = 0; start < length; ++start)
	{
		if (!isDigit(text[start]) || (start > 0 && isDigit(text[start - 1])) || (start + 1 < length && isDigit(text[start + 1])))
		{
			continue;
		}
		int sides = 1;
		bool team = text[start] > '1';
		size_t at = start + 1;
		for (;;)
		{
			size_t next = at;
			while (next < length && text[next] == ' ')
			{
				++next;
			}
			size_t separator = 0;
			for (const char *word : { "vs", "v", "x", "on" })
			{
				const size_t size = std::char_traits<char>::length(word);
				if (text.compare(next, size, word) == 0)
				{
					separator = size;
					break;
				}
			}
			next += separator;
			while (next < length && text[next] == ' ')
			{
				++next;
			}
			if (separator == 0 || next >= length || !isDigit(text[next]) || text[next] == '0' || (next + 1 < length && isDigit(text[next + 1])))
			{
				break;
			}
			team = team || text[next] > '1';
			++sides;
			at = next + 1;
		}
		if (sides < 2 || text[start] == '0')
		{
			continue;
		}
		if (team)
		{
			return GENONLINE_LOBBY_MODE_TEAM;
		}
		// "1v1v1" wins over a "1v1" elsewhere in the name
		if (sides > 2)
		{
			return GENONLINE_LOBBY_MODE_FFA;
		}
		found = GENONLINE_LOBBY_MODE_1V1;
		start = at;
	}
	return found;
}

// The toggles of the Filters menu over the custom game list, saved as lobby.filters in settings.client.json.
struct GenOnlineLobbyFilter
{
	// One of GenOnlineLobbyMode, a game of another or of no kind is hidden unless this is ALL.
	int mode = GENONLINE_LOBBY_MODE_ALL;
	bool openSlots = false;
	bool hidePassworded = false;
	bool anticheatOnly = false;
	bool rankedOnly = false;
	// Each game lists only its own games by default, because a join from the other game is refused.
	bool sameGame = true;

	int ActiveCount() const
	{
		const GenOnlineLobbyFilter defaults;
		return (openSlots != defaults.openSlots ? 1 : 0) + (hidePassworded != defaults.hidePassworded ? 1 : 0)
			+ (anticheatOnly != defaults.anticheatOnly ? 1 : 0) + (rankedOnly != defaults.rankedOnly ? 1 : 0)
			+ (sameGame != defaults.sameGame ? 1 : 0) + (mode != defaults.mode ? 1 : 0);
	}

	bool operator==(const GenOnlineLobbyFilter &other) const
	{
		return openSlots == other.openSlots && hidePassworded == other.hidePassworded && anticheatOnly == other.anticheatOnly
			&& rankedOnly == other.rankedOnly && sameGame == other.sameGame && mode == other.mode;
	}
	bool operator!=(const GenOnlineLobbyFilter &other) const { return !(*this == other); }

	nlohmann::json ToJson() const
	{
		return { {"open_slots", openSlots}, {"hide_passworded", hidePassworded}, {"anticheat_only", anticheatOnly},
			{"ranked_only", rankedOnly}, {"same_game", sameGame}, {"mode", GenOnlineLobbyModeKey(mode)} };
	}

	// Keys that are missing or of the wrong type keep their default, so an older or edited file never fails to load.
	static GenOnlineLobbyFilter FromJson(const nlohmann::json &json)
	{
		GenOnlineLobbyFilter filter;
		if (!json.is_object())
		{
			return filter;
		}
		const auto flag = [&json](const char *key, bool &value)
		{
			if (json.contains(key) && json[key].is_boolean())
			{
				value = json[key].get<bool>();
			}
		};
		flag("open_slots", filter.openSlots);
		flag("hide_passworded", filter.hidePassworded);
		flag("anticheat_only", filter.anticheatOnly);
		flag("ranked_only", filter.rankedOnly);
		flag("same_game", filter.sameGame);
		if (json.contains("mode") && json["mode"].is_string())
		{
			const std::string key = json["mode"].get<std::string>();
			for (int mode = 0; mode < GENONLINE_LOBBY_MODE_COUNT; ++mode)
			{
				if (key == GenOnlineLobbyModeKey(mode))
				{
					filter.mode = mode;
				}
			}
		}
		return filter;
	}
};

// What the filter checks of one listed game.
struct GenOnlineLobbyFilterFacts
{
	int currentPlayers = 0;
	int maxPlayers = 0;
	bool passworded = false;
	bool easyAnticheat = false;
	bool ranked = false;
	// The game of the host client, empty from an older service.
	std::string game;
	// The name the host gave the game and the name of its map, where the kind of game is read from.
	std::string name;
	std::string map;
};

// A game with an unknown host game passes the same game toggle, so missing data never hides a game.
inline bool GenOnlineLobbyPassesFilter(const GenOnlineLobbyFilter &filter, const GenOnlineLobbyFilterFacts &facts, const std::string &localGame)
{
	if (filter.openSlots && facts.currentPlayers >= facts.maxPlayers)
	{
		return false;
	}
	if (filter.hidePassworded && facts.passworded)
	{
		return false;
	}
	if (filter.anticheatOnly && !facts.easyAnticheat)
	{
		return false;
	}
	if (filter.rankedOnly && !facts.ranked)
	{
		return false;
	}
	if (filter.sameGame && !facts.game.empty() && facts.game != localGame)
	{
		return false;
	}
	if (filter.mode != GENONLINE_LOBBY_MODE_ALL && GenOnlineLobbyDetectMode(facts.name, facts.map) != filter.mode)
	{
		return false;
	}
	return true;
}
