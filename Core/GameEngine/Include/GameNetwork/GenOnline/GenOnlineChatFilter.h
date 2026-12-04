#pragma once

#include "GameNetwork/GenOnline/GenOnlineChatFilterList.h"
#include "GameNetwork/GenOnline/json.hpp"

// The key under chat in settings.client.json that holds the filter level for text other players wrote.
#define GENONLINE_CHAT_FILTER_LEVEL_KEY "filter_level"

// The client never filters text it sends. It filters text of other players when it is shown, at the level the player chose.
namespace GenOnlineChatFilter
{
	using GenOnlineChatFilterList::Level;

	// chat.filter_level of settings: off, extreme, standard or strict. A missing key or any other value gives standard.
	inline Level LevelFromSettings(const nlohmann::json& settings)
	{
		Level level = Level::Standard;
		if (!settings.is_object())
		{
			return level;
		}
		const auto chat = settings.find("chat");
		if (chat == settings.end() || !chat->is_object())
		{
			return level;
		}
		const auto value = chat->find(GENONLINE_CHAT_FILTER_LEVEL_KEY);
		if (value == chat->end() || !value->is_string() || !GenOnlineChatFilterList::ReadLevel(value->get<std::string>(), level, true))
		{
			return Level::Standard;
		}
		return level;
	}

	inline bool FiltersLine(Level level, bool bFromLocalPlayer)
	{
		return level != Level::Off && !bFromLocalPlayer;
	}

	// The retail langdata.dat words count as standard, and they stand in only until a service list was loaded once.
	inline bool UsesRetailWords(Level level, bool bServiceListLoaded)
	{
		return !bServiceListLoaded && (level == Level::Standard || level == Level::Strict);
	}
}
