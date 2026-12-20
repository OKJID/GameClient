/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

///////////////////////////////////////////////////////////////////////////////

#pragma once

#include "GameNetwork/GenOnline/Realtime/RealtimeChatMute.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>

namespace GenOnlineRealtime
{
// The English texts the service sent through MessageTranslation, which only staff receive.
// A lobby or room line is found by its message id, a match line by its author and its text as the sender mirrored it.
class ChatTranslationStore
{
public:
	static constexpr size_t MAX_KEPT = 500;

	void Add(const MessageTranslationEvent& event)
	{
		if (event.translation.empty())
		{
			return;
		}
		const std::string key = event.channel_id.compare(0, 6, "match:") == 0 ? MatchKey(event.author_id, MatchChatText(event.content)) : event.message_id;
		if (m_texts.find(key) == m_texts.end())
		{
			m_order.push_back(key);
		}
		m_texts[key] = event.translation;
		m_originals[key] = event.content;
		m_languages[key] = event.language;
		while (m_order.size() > MAX_KEPT)
		{
			m_texts.erase(m_order.front());
			m_originals.erase(m_order.front());
			m_languages.erase(m_order.front());
			m_order.pop_front();
		}
	}

	const std::string* ForMessage(const std::string& messageID) const
	{
		return Find(messageID);
	}

	// The text as its author wrote it, for the tooltip of a line that shows its translation.
	const std::string* OriginalOfMessage(const std::string& messageID) const
	{
		const auto it = m_originals.find(messageID);
		return it != m_originals.end() ? &it->second : nullptr;
	}

	// The language a translated message came from, as the service names it, or nullptr.
	const std::string* LanguageOfMessage(const std::string& messageID) const
	{
		const auto it = m_languages.find(messageID);
		return it != m_languages.end() && !it->second.empty() ? &it->second : nullptr;
	}

	const std::string* LanguageOfMatchLine(int64_t authorID, const std::string& utf8Text) const
	{
		const auto it = m_languages.find(MatchKey(authorID, MatchChatText(utf8Text)));
		return it != m_languages.end() && !it->second.empty() ? &it->second : nullptr;
	}

	// The English text without the "[FR] " tag a newer service puts in front of it, as a chat line marks it with an icon.
	static std::string Plain(const std::string& translation)
	{
		const size_t end = translation.size() > 3 && translation[0] == '[' ? translation.find("] ") : std::string::npos;
		return end != std::string::npos && end <= 12 ? translation.substr(end + 2) : translation;
	}

	// The language in capitals, from the tag of the text or else from the event, empty when neither names one.
	static std::string LanguageTag(const std::string& translation, const std::string* language)
	{
		const size_t end = translation.size() > 3 && translation[0] == '[' ? translation.find("] ") : std::string::npos;
		std::string tag = end != std::string::npos && end <= 12 ? translation.substr(1, end - 1) : (language != nullptr ? *language : std::string());
		for (char& c : tag)
		{
			c = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
		}
		return tag;
	}

	const std::string* ForMatchLine(int64_t authorID, const std::string& utf8Text) const
	{
		return Find(MatchKey(authorID, MatchChatText(utf8Text)));
	}

	void Clear()
	{
		m_texts.clear();
		m_originals.clear();
		m_languages.clear();
		m_order.clear();
	}

private:
	// A message id is digits only, so the prefix keeps the two kinds of keys apart.
	static std::string MatchKey(int64_t authorID, const std::string& text)
	{
		return "m" + std::to_string(authorID) + ":" + text;
	}

	const std::string* Find(const std::string& key) const
	{
		const auto it = m_texts.find(key);
		return it != m_texts.end() ? &it->second : nullptr;
	}

	std::unordered_map<std::string, std::string> m_texts;
	std::unordered_map<std::string, std::string> m_originals;
	std::unordered_map<std::string, std::string> m_languages;
	std::deque<std::string> m_order;
};
} // namespace GenOnlineRealtime
