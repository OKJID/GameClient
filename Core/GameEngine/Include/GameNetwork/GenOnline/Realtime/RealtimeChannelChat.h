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

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace GenOnlineRealtime
{

// A message the chat shows. The key names its chat line and is never 0.
struct ChannelChatLine
{
	uint32_t key = 0;
	// A live message came as MessageCreate, otherwise it came with the history.
	bool live = false;
	// The row of a line of an older page, counted from the top of the lines the chat shows. -1 for a line that appends.
	int olderRow = -1;
	// The line replaces the shown line of its key with the translated text.
	bool translated = false;
	ChatMessage message;
};

// The request for the page of messages before the one with the given id.
inline GetHistoryRequest OlderHistoryRequest(const std::string& channelID, const std::string& beforeID, int limit)
{
	GetHistoryRequest request;
	request.channel_id = channelID;
	request.before = beforeID;
	request.limit = limit;
	return request;
}

struct ChannelChatUpdate
{
	std::vector<ChannelChatLine> shown;
	// Shown lines whose message is now deleted. They keep their place and show a placeholder.
	std::vector<ChannelChatLine> deleted;
};

// Every start waits for the ChannelHistory that follows ChannelMembers. Live messages
// wait with it, so the history shows before them. A message id shows once per channel.
class ChannelChatLog
{
public:
	// The number of message ids remembered, which is also as many messages as older pages can add.
	static constexpr size_t MAX_SHOWN = 1000;
	// The messages one request for older history asks for.
	static constexpr int OLDER_PAGE = 50;

	// Starts the chat of a channel. A different channel forgets the shown messages.
	void Start(const std::string& channelID)
	{
		if (channelID != m_channelID)
		{
			m_shown.clear();
			m_channelID = channelID;
			m_oldestID.clear();
			m_hasMore = false;
		}
		m_waiting.clear();
		m_awaitingHistory = true;
		m_olderPending = false;
		m_olderFailed = false;
	}

	// Forgets the channel. Nothing shows until the next start.
	void Clear()
	{
		m_channelID.clear();
		m_shown.clear();
		m_waiting.clear();
		m_awaitingHistory = false;
		m_oldestID.clear();
		m_hasMore = false;
		m_olderPending = false;
		m_olderFailed = false;
	}

	const std::string& ChannelID() const { return m_channelID; }
	bool IsAwaitingHistory() const { return m_awaitingHistory; }

	// The lines a MessageCreate adds. A message waits while the history is awaited.
	std::vector<ChannelChatLine> AddLive(const ChatMessage& message)
	{
		std::vector<ChannelChatLine> lines;
		if (m_channelID.empty() || message.channel_id != m_channelID || message.IsDeleted() || IsKnown(message.id))
		{
			return lines;
		}
		if (m_awaitingHistory)
		{
			m_waiting.push_back(message);
			return lines;
		}
		lines.push_back(Show(message, true));
		return lines;
	}

	// The lines a ChannelHistory adds, oldest first, then the live messages that waited for it.
	// A tombstone never shows and removes the line of its message when that line shows.
	ChannelChatUpdate AddHistory(const ChannelHistoryEvent& history)
	{
		ChannelChatUpdate update;
		if (m_channelID.empty() || history.channel_id != m_channelID)
		{
			return update;
		}
		// The first history fixes where older pages start, a later one repeats the newest messages.
		if (m_oldestID.empty() && !history.messages.empty())
		{
			m_oldestID = history.messages.front().id;
			m_hasMore = history.has_more;
		}
		m_olderFailed = false;
		for (const ChatMessage& message : history.messages)
		{
			if (message.IsDeleted())
			{
				if (std::optional<ChannelChatLine> line = Forget(message.id))
				{
					update.deleted.push_back(*line);
				}
				continue;
			}
			if (!IsKnown(message.id))
			{
				update.shown.push_back(Show(message, false));
			}
		}
		std::vector<ChannelChatLine> waiting = ReleaseWaiting();
		update.shown.insert(update.shown.end(), waiting.begin(), waiting.end());
		return update;
	}

	// True when the service holds messages older than the shown ones and no request for them is open or has failed.
	bool CanLoadOlder() const
	{
		return m_hasMore && !m_olderPending && !m_olderFailed && !m_awaitingHistory && !m_oldestID.empty()
			&& m_shown.size() + OLDER_PAGE <= MAX_SHOWN;
	}

	// The request for the next older page, empty when CanLoadOlder is false. One request is open at a time.
	std::optional<GetHistoryRequest> BeginOlder()
	{
		if (!CanLoadOlder())
		{
			return std::nullopt;
		}
		m_olderPending = true;
		return OlderHistoryRequest(m_channelID, m_oldestID, OLDER_PAGE);
	}

	// A failed request stays failed until the next start or history, so a broken link is not asked again at once.
	void OlderFailed()
	{
		m_olderPending = false;
		m_olderFailed = true;
	}

	// The lines an older page adds, oldest first. Each carries the row it takes above the shown lines.
	ChannelChatUpdate AddOlder(const ChannelHistoryEvent& history)
	{
		ChannelChatUpdate update;
		if (m_channelID.empty() || history.channel_id != m_channelID)
		{
			return update;
		}
		m_olderPending = false;
		m_hasMore = history.has_more && !history.messages.empty();
		if (!history.messages.empty())
		{
			m_oldestID = history.messages.front().id;
		}
		int row = 0;
		for (const ChatMessage& message : history.messages)
		{
			if (!message.IsDeleted() && !IsKnown(message.id))
			{
				ChannelChatLine line = Show(message, false, true);
				line.olderRow = row++;
				update.shown.push_back(line);
			}
		}
		return update;
	}

	// Ends the wait for the history and returns the lines of the live messages that waited.
	std::vector<ChannelChatLine> ReleaseWaiting()
	{
		std::vector<ChannelChatLine> lines;
		m_awaitingHistory = false;
		for (const ChatMessage& message : m_waiting)
		{
			if (!IsKnown(message.id))
			{
				lines.push_back(Show(message, true));
			}
		}
		m_waiting.clear();
		return lines;
	}

	// The shown line a MessageDelete turns into a placeholder, empty for an unknown id or another channel.
	std::optional<ChannelChatLine> Remove(const std::string& channelID, const std::string& messageID)
	{
		if (m_channelID.empty() || channelID != m_channelID)
		{
			return std::nullopt;
		}
		for (std::vector<ChatMessage>::iterator it = m_waiting.begin(); it != m_waiting.end(); ++it)
		{
			if (it->id == messageID)
			{
				ChatMessage forgotten;
				forgotten.id = messageID;
				m_waiting.erase(it);
				Remember(forgotten, 0);
				return std::nullopt;
			}
		}
		return Forget(messageID);
	}

	// The shown line of a message with its content replaced by text, empty for an unknown or deleted id or another channel.
	std::optional<ChannelChatLine> Translated(const std::string& channelID, const std::string& messageID, const std::string& text) const
	{
		if (m_channelID.empty() || channelID != m_channelID)
		{
			return std::nullopt;
		}
		for (const ShownID& shown : m_shown)
		{
			if (shown.id == messageID && shown.key != 0)
			{
				ChannelChatLine line;
				line.key = shown.key;
				line.translated = true;
				line.message = shown.message;
				line.message.content = text;
				return line;
			}
		}
		return std::nullopt;
	}

	// The message id and author of a shown line, for its context menu. False for a removed line,
	// or one older than the MAX_SHOWN messages the log remembers.
	bool MessageOf(uint32_t key, std::string& messageID, int64_t& authorID) const
	{
		if (key == 0)
		{
			return false;
		}
		for (const ShownID& shown : m_shown)
		{
			if (shown.key == key)
			{
				messageID = shown.id;
				authorID = shown.authorID;
				return true;
			}
		}
		return false;
	}

	// The author of a shown line, which stays known after the author leaves the channel.
	const Member* AuthorOf(uint32_t key) const
	{
		for (const ShownID& shown : m_shown)
		{
			if (key != 0 && shown.key == key)
			{
				return &shown.message.author;
			}
		}
		return nullptr;
	}

private:
	struct ShownID
	{
		std::string id;
		// 0 once the message is deleted. The id stays known so a late copy does not show again.
		uint32_t key;
		int64_t authorID;
		// The author and time of the line, which its placeholder keeps.
		ChatMessage message;
	};

	bool IsKnown(const std::string& messageID) const
	{
		for (const ShownID& shown : m_shown)
		{
			if (shown.id == messageID)
			{
				return true;
			}
		}
		return false;
	}

	void Remember(const ChatMessage& message, uint32_t key, bool older = false)
	{
		if (older)
		{
			if (m_shown.size() < MAX_SHOWN)
			{
				ChatMessage kept = message;
				kept.content.clear();
				kept.mentions.reset();
				m_shown.push_front(ShownID{ message.id, key, message.author.id, kept });
			}
			return;
		}
		if (m_shown.size() >= MAX_SHOWN)
		{
			m_shown.pop_front();
		}
		ChatMessage kept = message;
		kept.content.clear();
		kept.mentions.reset();
		m_shown.push_back(ShownID{ message.id, key, message.author.id, kept });
	}

	// Marks a message as deleted and returns its shown line as a placeholder, empty when no line shows it.
	std::optional<ChannelChatLine> Forget(const std::string& messageID)
	{
		for (ShownID& shown : m_shown)
		{
			if (shown.id == messageID && shown.key != 0)
			{
				ChannelChatLine line;
				line.key = shown.key;
				line.message = shown.message;
				line.message.deleted = true;
				shown.key = 0;
				return line;
			}
		}
		return std::nullopt;
	}

	ChannelChatLine Show(const ChatMessage& message, bool live, bool older = false)
	{
		ChannelChatLine line;
		line.key = NextKey();
		line.live = live;
		line.message = message;
		Remember(message, line.key, older);
		return line;
	}

	uint32_t NextKey()
	{
		++m_lastKey;
		if (m_lastKey == 0)
		{
			++m_lastKey;
		}
		return m_lastKey;
	}

	std::string m_channelID;
	std::deque<ShownID> m_shown;
	std::vector<ChatMessage> m_waiting;
	bool m_awaitingHistory = false;
	uint32_t m_lastKey = 0;
	// The id of the oldest message held, where the next older page starts.
	std::string m_oldestID;
	bool m_hasMore = false;
	bool m_olderPending = false;
	bool m_olderFailed = false;
};

// The messages a client fetches for a channel the service sends no ChannelHistory for.
inline constexpr int CHANNEL_HISTORY_LIMIT = 50;

// The index of a channel in the channel list, or -1 when the list no longer holds it.
inline int ChannelIndex(const std::vector<ChannelInfo>& channels, int64_t channelID)
{
	for (size_t i = 0; i < channels.size(); ++i)
	{
		if (channels[i].id == channelID)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}

// A GetHistory result shows as the ChannelHistory of a join does.
inline ChannelHistoryEvent HistoryOf(const std::string& channelID, const GetHistoryResult& result)
{
	ChannelHistoryEvent history;
	history.channel_id = channelID;
	history.messages = result.messages;
	history.has_more = result.has_more;
	return history;
}

// Holds a ChannelHistory that arrives before its chat starts, as the lobby history of a join does
// between LobbyState and the JoinLobby Result. Only the newest history is kept.
class PendingChannelHistory
{
public:
	void Hold(const ChannelHistoryEvent& history)
	{
		m_history = history;
	}

	void Clear()
	{
		m_history.reset();
	}

	bool IsHolding(const std::string& channelID) const
	{
		return m_history.has_value() && !channelID.empty() && m_history->channel_id == channelID;
	}

	// Takes the held history of a channel. A held history of another channel is dropped.
	bool Take(const std::string& channelID, ChannelHistoryEvent& history)
	{
		const bool bHolding = IsHolding(channelID);
		if (bHolding)
		{
			history = *m_history;
		}
		m_history.reset();
		return bHolding;
	}

private:
	std::optional<ChannelHistoryEvent> m_history;
};


static constexpr size_t MENTION_NOTICE_CONTENT_MAX = 80;

// True when the message mentions the user and another user wrote it.
inline bool MentionsUser(const ChatMessage& message, int64_t userID)
{
	if (message.IsDeleted() || !message.mentions.has_value() || message.author.id == userID)
	{
		return false;
	}
	for (int64_t mentioned : *message.mentions)
	{
		if (mentioned == userID)
		{
			return true;
		}
	}
	return false;
}

// The name of a channel: channel in the Ready channel list, or the channel id when the list does not hold it.
inline std::string ChannelNameOf(const std::vector<ChannelInfo>& channels, const std::string& channelID)
{
	static const std::string PREFIX = "channel:";
	if (channelID.compare(0, PREFIX.size(), PREFIX) == 0)
	{
		const std::string number = channelID.substr(PREFIX.size());
		for (const ChannelInfo& channel : channels)
		{
			if (std::to_string(channel.id) == number)
			{
				return channel.name;
			}
		}
	}
	return channelID;
}

inline int64_t SlowModeSeconds(const ChannelInfo& room)
{
	return room.slow_mode_s.value_or(0) > 0 ? *room.slow_mode_s : 0;
}

inline bool IsRoomLocked(const ChannelInfo& room)
{
	return room.locked.value_or(false);
}

// A whole number of hours or minutes reads in that unit.
inline std::string SlowModeIntervalText(int64_t seconds)
{
	auto unit = [](int64_t count, const char* name)
	{
		return std::to_string(count) + " " + name + (count == 1 ? "" : "s");
	};
	if (seconds % 3600 == 0)
	{
		return unit(seconds / 3600, "hour");
	}
	if (seconds % 60 == 0)
	{
		return unit(seconds / 60, "minute");
	}
	return unit(seconds, "second");
}

// The part after the room name in the chat field hint, empty for a room without rules.
inline std::string RoomRulesTag(const ChannelInfo& room)
{
	std::string tag;
	if (IsRoomLocked(room))
	{
		tag = "locked";
	}
	if (SlowModeSeconds(room) > 0)
	{
		tag += (tag.empty() ? "" : ", ") + std::string("slow mode ") + SlowModeIntervalText(SlowModeSeconds(room));
	}
	return tag.empty() ? tag : " (" + tag + ")";
}

// The chat line on entering a room, empty for a room without rules.
inline std::string RoomRulesText(const ChannelInfo& room)
{
	std::string text;
	if (IsRoomLocked(room))
	{
		text = "This room is locked. Only staff can post in it.";
	}
	if (SlowModeSeconds(room) > 0)
	{
		text += (text.empty() ? "" : " ") + std::string("This room is in slow mode. You can post once every ") + SlowModeIntervalText(SlowModeSeconds(room)) + ".";
	}
	return text;
}

// The chat line when staff change the rules of the room the session is in, empty when they stay the same.
inline std::string RoomRulesChangeText(const ChannelInfo& before, const ChannelInfo& after)
{
	std::string text;
	auto add = [&text](const std::string& sentence)
	{
		text += (text.empty() ? "" : " ") + sentence;
	};
	if (IsRoomLocked(after) != IsRoomLocked(before))
	{
		add(IsRoomLocked(after) ? "This room is now locked. Only staff can post in it." : "This room is no longer locked.");
	}
	const int64_t slowMode = SlowModeSeconds(after);
	if (slowMode != SlowModeSeconds(before))
	{
		add(slowMode > 0 ? "This room is now in slow mode. You can post once every " + SlowModeIntervalText(slowMode) + "." : "This room is no longer in slow mode.");
	}
	return text;
}

// UTF-8 text of at most maxCharacters characters. Longer text is cut on a character boundary and ends with "...".
inline std::string ShortenUtf8(const std::string& text, size_t maxCharacters)
{
	size_t characters = 0;
	size_t cut = 0;
	const size_t keep = maxCharacters > 3 ? maxCharacters - 3 : 0;
	for (size_t i = 0; i < text.size(); ++i)
	{
		// A continuation byte belongs to the character before it.
		if ((static_cast<unsigned char>(text[i]) & 0xC0) == 0x80)
		{
			continue;
		}
		if (characters == keep)
		{
			cut = i;
		}
		++characters;
	}
	if (characters <= maxCharacters)
	{
		return text;
	}
	return text.substr(0, cut) + "...";
}

// The chat line that tells the user about a mention in another channel.
inline std::string MentionNoticeText(const MentionCreateEvent& mention, const std::vector<ChannelInfo>& channels)
{
	return mention.message.author.name + " mentioned you in " + ChannelNameOf(channels, mention.channel_id) + ": "
		+ ShortenUtf8(mention.message.content, MENTION_NOTICE_CONTENT_MAX);
}

// Decides which MentionCreate events show a notice. Each message id shows once.
class MentionNoticeLog
{
public:
	static constexpr size_t MAX_REMEMBERED = 64;

	// True the first time a mention by another user arrives.
	bool Accept(const MentionCreateEvent& mention, int64_t localUserID)
	{
		if (!MentionsUser(mention.message, localUserID))
		{
			return false;
		}
		for (const std::string& id : m_ids)
		{
			if (id == mention.message.id)
			{
				return false;
			}
		}
		if (m_ids.size() >= MAX_REMEMBERED)
		{
			m_ids.pop_front();
		}
		m_ids.push_back(mention.message.id);
		return true;
	}

private:
	std::deque<std::string> m_ids;
};

} // namespace GenOnlineRealtime
