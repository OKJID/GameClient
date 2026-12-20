#pragma once

#include <cstdint>
#include <unordered_map>

// The players a list asked stats for, with the version of their stats cache at the time. A player is asked again only once
// that version moves on, such as when a match marks the stats of its players stale, so a failed request does not repeat
// on every pass over the visible rows.
class GenOnlineStatsRequests
{
public:
	bool ShouldRequest(int64_t user, bool fresh, uint64_t version) const
	{
		if (fresh)
		{
			return false;
		}
		const auto it = m_requested.find(user);
		return it == m_requested.end() || it->second != version;
	}

	void NoteRequested(int64_t user, uint64_t version)
	{
		m_requested[user] = version;
	}

	void Clear()
	{
		m_requested.clear();
	}

private:
	std::unordered_map<int64_t, uint64_t> m_requested;
};
