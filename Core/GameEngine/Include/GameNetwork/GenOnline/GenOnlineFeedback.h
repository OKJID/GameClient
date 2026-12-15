#pragma once

#include <cstdint>
#include <string>

#include "GameNetwork/GenOnline/json.hpp"

// The feedback screen of the game: what a player chose and typed, and what the client knew about its build and match.
namespace GenOnlineFeedback
{
	enum Category
	{
		CATEGORY_BUG,
		CATEGORY_BALANCE,
		CATEGORY_FEATURE,
		CATEGORY_FEEDBACK,
		CATEGORY_COUNT
	};

	enum Faction
	{
		FACTION_USA,
		FACTION_CHINA,
		FACTION_GLA,
		FACTION_NONE,
		FACTION_COUNT
	};

	// The service takes up to 2000 characters, the single line field holds half of that.
	constexpr int MaxDescriptionLength = 1000;

	struct Report
	{
		int category = -1;
		int faction = FACTION_NONE;
		std::string description;
		std::string clientVersion;
		std::string game;
		uint32_t exeCrc = 0;
		uint32_t iniCrc = 0;
		// Zero outside a match, which leaves out the map, army and frame too.
		uint64_t matchID = 0;
		std::string map;
		std::string army;
		uint32_t frame = 0;
	};

	enum class Input
	{
		Ok,
		NoCategory,
		NoDescription,
		DescriptionTooLong
	};

	inline const char *CategoryKey(int category)
	{
		static const char *const keys[CATEGORY_COUNT] = { "bug", "balance", "feature", "feedback" };
		return category >= 0 && category < CATEGORY_COUNT ? keys[category] : "";
	}

	// The faction of a player's side, which is America, China or GLA for every general of that side.
	inline int FactionOfSide(const char *side)
	{
		if (side == nullptr)
		{
			return FACTION_NONE;
		}
		const char *const sides[] = { "america", "china", "gla" };
		for (int faction = 0; faction < 3; ++faction)
		{
			const char *a = side;
			const char *b = sides[faction];
			while (*a != 0 && *b != 0 && ((*a >= 'A' && *a <= 'Z') ? char(*a - 'A' + 'a') : *a) == *b)
			{
				++a;
				++b;
			}
			if (*a == 0 && *b == 0)
			{
				return faction;
			}
		}
		return FACTION_NONE;
	}

	inline const char *FactionKey(int faction)
	{
		static const char *const keys[FACTION_COUNT] = { "usa", "china", "gla", "none" };
		return faction >= 0 && faction < FACTION_COUNT ? keys[faction] : "none";
	}

	// The description without its leading and trailing spaces, as the service stores it.
	inline std::string Trimmed(const std::string &text)
	{
		const size_t first = text.find_first_not_of(" \t\r\n");
		if (first == std::string::npos)
		{
			return std::string();
		}
		const size_t last = text.find_last_not_of(" \t\r\n");
		return text.substr(first, last - first + 1);
	}

	// The length counts characters, so the UTF-8 continuation bytes are left out.
	inline size_t CharacterCount(const std::string &utf8)
	{
		size_t count = 0;
		for (unsigned char c : utf8)
		{
			if ((c & 0xC0) != 0x80)
			{
				++count;
			}
		}
		return count;
	}

	inline Input Check(const Report &report)
	{
		if (report.category < 0 || report.category >= CATEGORY_COUNT)
		{
			return Input::NoCategory;
		}
		const std::string description = Trimmed(report.description);
		if (description.empty())
		{
			return Input::NoDescription;
		}
		if (CharacterCount(description) > static_cast<size_t>(MaxDescriptionLength))
		{
			return Input::DescriptionTooLong;
		}
		return Input::Ok;
	}

	// The body of POST /api/v1/feedback.
	inline nlohmann::json RequestBody(const Report &report)
	{
		nlohmann::json body = {
			{ "category", CategoryKey(report.category) },
			{ "faction", FactionKey(report.faction) },
			{ "description", Trimmed(report.description) },
			{ "client_version", report.clientVersion },
			{ "game", report.game },
			{ "exe_crc", report.exeCrc },
			{ "ini_crc", report.iniCrc },
		};
		if (report.matchID != 0)
		{
			body["match_id"] = report.matchID;
			body["frame"] = report.frame;
			if (!report.map.empty())
			{
				body["map"] = report.map;
			}
			if (!report.army.empty())
			{
				body["army"] = report.army;
			}
		}
		return body;
	}

	// The map name of a map path, the file name without its folders and extension.
	inline std::string MapName(const std::string &path)
	{
		const size_t slash = path.find_last_of("\\/");
		std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
		const size_t dot = name.find_last_of('.');
		if (dot != std::string::npos && dot > 0)
		{
			name.resize(dot);
		}
		return name;
	}
}
