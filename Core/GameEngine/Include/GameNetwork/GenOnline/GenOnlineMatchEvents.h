#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The reason this client removed a player from the simulation. A leave signed by the leaver wins over every other sign,
// because a silent player also counts as timed out.
inline const char* GenOnlineRemovalReason(bool ownLeave, bool votedOut, bool leaveNotice, bool timedOut)
{
	if (ownLeave)
	{
		return "left";
	}
	if (votedOut)
	{
		return "voted_out";
	}
	if (leaveNotice)
	{
		return "connection_closed";
	}
	if (timedOut)
	{
		return "timed_out";
	}
	return "removed_by_router";
}

struct GenOnlineMatchEvent
{
	int seq = 0;
	std::string type;
	uint32_t frame = 0;
	int64_t subjectUserID = 0;
	int64_t actorUserID = 0;
	std::string reason;
};

// What this client saw decide a match besides the result: removals, disconnect votes and the desync. The service takes
// the same list from every player and compares them (GenOnline/docs/match-events.md).
class GenOnlineMatchEventLog
{
public:
	static constexpr size_t MAX_EVENTS = 128;
	// A vote flood must not use up the room of the removals and the desync.
	static constexpr size_t MAX_VOTES = 96;

	void Reset(uint64_t matchID)
	{
		m_matchID = matchID;
		m_events.clear();
		m_sent = 0;
	}

	uint64_t MatchID() const
	{
		return m_matchID;
	}

	size_t Size() const
	{
		return m_events.size();
	}

	bool AddRemoval(uint32_t frame, int64_t subjectUserID, const char* reason)
	{
		for (const GenOnlineMatchEvent& event : m_events)
		{
			if (event.type == "player_removed" && event.subjectUserID == subjectUserID)
			{
				return false;
			}
		}
		return Add("player_removed", frame, subjectUserID, 0, reason);
	}

	bool AddVote(uint32_t frame, int64_t voterUserID, int64_t targetUserID)
	{
		size_t votes = 0;
		for (const GenOnlineMatchEvent& event : m_events)
		{
			if (event.type != "vote")
			{
				continue;
			}
			++votes;
			if (event.frame == frame && event.subjectUserID == targetUserID && event.actorUserID == voterUserID)
			{
				return false;
			}
		}
		if (votes >= MAX_VOTES)
		{
			return false;
		}
		return Add("vote", frame, targetUserID, voterUserID, "");
	}

	bool AddDesync(uint32_t frame)
	{
		for (const GenOnlineMatchEvent& event : m_events)
		{
			if (event.type == "desync")
			{
				return false;
			}
		}
		return Add("desync", frame, 0, 0, "");
	}

	bool HasUnsent() const
	{
		return m_sent < m_events.size();
	}

	// The events no earlier call returned. A failed upload is not taken back, the request layer retries it.
	std::vector<GenOnlineMatchEvent> TakeUnsent()
	{
		std::vector<GenOnlineMatchEvent> unsent(m_events.begin() + (std::ptrdiff_t)m_sent, m_events.end());
		m_sent = m_events.size();
		return unsent;
	}

private:
	bool Add(const char* type, uint32_t frame, int64_t subjectUserID, int64_t actorUserID, const char* reason)
	{
		if (m_events.size() >= MAX_EVENTS)
		{
			return false;
		}
		GenOnlineMatchEvent event;
		event.seq = (int)m_events.size() + 1;
		event.type = type;
		event.frame = frame;
		event.subjectUserID = subjectUserID;
		event.actorUserID = actorUserID;
		event.reason = reason;
		m_events.push_back(event);
		return true;
	}

	uint64_t m_matchID = 0;
	std::vector<GenOnlineMatchEvent> m_events;
	size_t m_sent = 0;
};

// The hooks take game slots. Each is a no-op outside a Generals Online match and while telemetry.match_events is off.
void GenOnlineNotePlayerRemoved(int slot, const char* reason);
void GenOnlineNoteDisconnectVote(int voterSlot, int targetSlot, uint32_t frame);
void GenOnlineNoteDesync();
void GenOnlineSendMatchEvents();
