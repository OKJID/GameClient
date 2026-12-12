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
		while (m_order.size() > MAX_KEPT)
		{
			m_texts.erase(m_order.front());
			m_order.pop_front();
		}
	}

	const std::string* ForMessage(const std::string& messageID) const
	{
		return Find(messageID);
	}

	const std::string* ForMatchLine(int64_t authorID, const std::string& utf8Text) const
	{
		return Find(MatchKey(authorID, MatchChatText(utf8Text)));
	}

	void Clear()
	{
		m_texts.clear();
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
	std::deque<std::string> m_order;
};
} // namespace GenOnlineRealtime
