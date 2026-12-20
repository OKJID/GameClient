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

#include "GameNetwork/GenOnline/Realtime/RealtimeNoticeText.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace GenOnlineRealtime
{

// Milliseconds since the Unix epoch of a UTC time such as 2026-11-28T10:15:30Z, or empty when it does not parse.
// Fractions of a second are left out.
inline std::optional<int64_t> UtcTextToEpochMs(const std::string& text)
{
	static const char PATTERN[] = "dddd-dd-ddTdd:dd:dd";
	const size_t length = sizeof(PATTERN) - 1;
	if (text.size() < length)
	{
		return std::nullopt;
	}
	for (size_t i = 0; i < length; ++i)
	{
		const bool bDigit = text[i] >= '0' && text[i] <= '9';
		if (PATTERN[i] == 'd' ? !bDigit : text[i] != PATTERN[i])
		{
			return std::nullopt;
		}
	}
	auto number = [&text](size_t pos, size_t count)
	{
		int64_t value = 0;
		for (size_t i = pos; i < pos + count; ++i)
		{
			value = value * 10 + (text[i] - '0');
		}
		return value;
	};
	int64_t year = number(0, 4);
	const int64_t month = number(5, 2);
	const int64_t day = number(8, 2);
	const int64_t hour = number(11, 2);
	const int64_t minute = number(14, 2);
	const int64_t second = number(17, 2);
	if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 60)
	{
		return std::nullopt;
	}
	// Days from the civil date, after Howard Hinnant.
	year -= month <= 2 ? 1 : 0;
	const int64_t era = year / 400;
	const int64_t yearOfEra = year - era * 400;
	const int64_t dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
	const int64_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
	const int64_t days = era * 146097 + dayOfEra - 719468;
	return ((days * 24 + hour) * 60 + minute) * 60000 + second * 1000;
}

// The moderator chat mute of one player.
struct ChatMute
{
	bool bMuted = false;
	// INT64_MAX when the end is unknown, then the mute holds until the service lifts it.
	int64_t untilMs = INT64_MAX;
	// The end as the service sent it, absent when it is unknown.
	std::optional<std::string> until;

	// A mute ends by itself at its end time.
	bool IsActive(int64_t nowMs) const
	{
		return bMuted && nowMs < untilMs;
	}
};

// A mute that holds until expiresAt, or with an unknown end when it is absent or does not parse.
inline ChatMute ChatMuteUntil(const std::optional<std::string>& expiresAt)
{
	ChatMute mute;
	mute.bMuted = true;
	if (HasNoticeText(expiresAt))
	{
		const std::optional<int64_t> untilMs = UtcTextToEpochMs(*expiresAt);
		if (untilMs.has_value())
		{
			mute.untilMs = *untilMs;
			mute.until = expiresAt;
		}
	}
	return mute;
}

// The mute of a muted_until field, which is absent when the player is not muted.
inline ChatMute ChatMuteFromField(const std::optional<std::string>& mutedUntil)
{
	return HasNoticeText(mutedUntil) ? ChatMuteUntil(mutedUntil) : ChatMute();
}

// The mute of the local player after a ModerationNotice. Other actions and a mute in one room leave it as it is.
inline ChatMute OwnChatMuteAfterNotice(const ChatMute& current, const ModerationNoticeEvent& notice)
{
	if (notice.channel_id.has_value())
	{
		return current;
	}
	if (notice.action == "mute")
	{
		return ChatMuteUntil(notice.expires_at);
	}
	if (notice.action == "unmute")
	{
		return ChatMute();
	}
	return current;
}

// The local line of an in-game line the mute of the local player held back.
inline std::string MutedSendText(const ChatMute& mute, const TimeTextFormatter& format)
{
	return "You are muted" + UntilText(mute.until, format) + ".";
}

// The mutes of other players by service user id.
class ChatMuteList
{
public:
	void Set(int64_t userID, const ChatMute& mute)
	{
		if (mute.bMuted)
		{
			m_mutes[userID] = mute;
		}
		else
		{
			m_mutes.erase(userID);
		}
	}

	bool IsMuted(int64_t userID, int64_t nowMs) const
	{
		auto it = m_mutes.find(userID);
		return it != m_mutes.end() && it->second.IsActive(nowMs);
	}

	void Clear()
	{
		m_mutes.clear();
	}

private:
	std::map<int64_t, ChatMute> m_mutes;
};

// Only online games follow the mutes of the service. Offline and LAN games send every line.
inline bool BlocksOwnMatchChat(bool bOnlineGame, const ChatMute& own, int64_t nowMs)
{
	return bOnlineGame && own.IsActive(nowMs);
}

// An online game drops an incoming in-game line of a player who is muted when it arrives.
inline bool DropsIncomingMatchChat(bool bOnlineGame, bool bFromLocalPlayer, int64_t senderUserID, const ChatMuteList& mutes, int64_t nowMs)
{
	return bOnlineGame && !bFromLocalPlayer && mutes.IsMuted(senderUserID, nowMs);
}

enum class MatchChatScope
{
	Everyone,
	Allies,
	Self
};

inline const char* MatchChatScopeName(MatchChatScope scope)
{
	switch (scope)
	{
	case MatchChatScope::Allies:
		return "allies";
	case MatchChatScope::Self:
		return "self";
	default:
		return "everyone";
	}
}

// The service user ids of the other players in playerMask, in slot order. A slot without a player has an id of zero or less.
inline std::vector<int64_t> MatchChatRecipients(MatchChatScope scope, int playerMask, const std::vector<int64_t>& slotUserIDs, int localSlot)
{
	std::vector<int64_t> recipients;
	if (scope == MatchChatScope::Self)
	{
		return recipients;
	}
	for (size_t slot = 0; slot < slotUserIDs.size() && slot < 32; ++slot)
	{
		if ((playerMask & (1 << slot)) != 0 && static_cast<int>(slot) != localSlot && slotUserIDs[slot] > 0)
		{
			recipients.push_back(slotUserIDs[slot]);
		}
	}
	return recipients;
}

static constexpr size_t MATCH_CHAT_MAX_CHARACTERS = 140;

// The UTF-8 text the service takes: trimmed of spaces and cut to MATCH_CHAT_MAX_CHARACTERS code points.
inline std::string MatchChatText(const std::string& utf8)
{
	const char* SPACES = " \t\r\n";
	const size_t first = utf8.find_first_not_of(SPACES);
	if (first == std::string::npos)
	{
		return std::string();
	}
	const size_t last = utf8.find_last_not_of(SPACES);
	const std::string trimmed = utf8.substr(first, last - first + 1);
	size_t characters = 0;
	for (size_t i = 0; i < trimmed.size(); ++i)
	{
		const bool bContinuation = (static_cast<unsigned char>(trimmed[i]) & 0xC0) == 0x80;
		if (!bContinuation && characters++ == MATCH_CHAT_MAX_CHARACTERS)
		{
			return trimmed.substr(0, i);
		}
	}
	return trimmed;
}

// Fills the mirror of an in-game line. Returns false when no text is left to mirror.
inline bool BuildMatchChatBody(MatchChatScope scope, const std::string& utf8, int playerMask, const std::vector<int64_t>& slotUserIDs, int localSlot, MatchChatBody& body)
{
	body.text = MatchChatText(utf8);
	if (body.text.empty())
	{
		return false;
	}
	body.scope = MatchChatScopeName(scope);
	body.recipient_user_ids = MatchChatRecipients(scope, playerMask, slotUserIDs, localSlot);
	return true;
}

enum class MirrorAdmission
{
	Allowed,
	// The first line over the limit since the limit last had room.
	StartsDropping,
	Dropped
};

// The service takes 20 mirrored lines per rolling 10 seconds, so the client sends no more than that.
class MatchChatMirrorLimit
{
public:
	static constexpr size_t MAX_LINES = 20;
	static constexpr int64_t WINDOW_MS = 10000;

	MirrorAdmission Admit(int64_t nowMs)
	{
		while (!m_sent.empty() && m_sent.front() <= nowMs - WINDOW_MS)
		{
			m_sent.pop_front();
		}
		if (m_sent.size() < MAX_LINES)
		{
			m_sent.push_back(nowMs);
			m_bDropping = false;
			return MirrorAdmission::Allowed;
		}
		if (m_bDropping)
		{
			return MirrorAdmission::Dropped;
		}
		m_bDropping = true;
		return MirrorAdmission::StartsDropping;
	}

private:
	std::deque<int64_t> m_sent;
	bool m_bDropping = false;
};

// The log text of a failed mirror. Every failure drops the mirror, the line itself already went out.
inline std::string MatchChatFailureText(const RestOutcome& outcome)
{
	if (!outcome.delivered)
	{
		return "the service could not be reached";
	}
	const std::string& code = outcome.error.code;
	if (code.empty())
	{
		return "status " + std::to_string(outcome.status);
	}
	const nlohmann::json& params = outcome.error.params;
	const char* detailKey = nullptr;
	if (code == "chat.rate_limited")
	{
		detailKey = "retry_after_ms";
	}
	else if (code == "chat.too_long")
	{
		detailKey = "max";
	}
	else if (code == "not_found")
	{
		detailKey = "what";
	}
	else if (code == "invalid")
	{
		detailKey = "field";
	}
	auto it = detailKey != nullptr ? params.find(detailKey) : params.end();
	if (it == params.end())
	{
		return code;
	}
	const std::string value = it->is_string() ? it->get<std::string>() : it->dump();
	return code == "chat.rate_limited" || code == "chat.too_long" ? code + " " + detailKey + " " + value : code + " " + value;
}

} // namespace GenOnlineRealtime
