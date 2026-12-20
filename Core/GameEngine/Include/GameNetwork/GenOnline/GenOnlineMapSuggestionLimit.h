#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>

// The map suggestion limit of the service, mirrored so the client neither sends a suggestion the service refuses nor
// offers the button while it waits: one suggestion every 10 seconds and at most 3 in every minute. The service stays the
// authority, its refusal sets the wait with HoldFor.
class GenOnlineMapSuggestionLimit
{
public:
	static constexpr int64_t MIN_GAP_MS = 10000;
	static constexpr size_t PER_WINDOW = 3;
	static constexpr int64_t WINDOW_MS = 60000;

	int64_t WaitMs(int64_t nowMs) const
	{
		int64_t wait = (std::max)((int64_t)0, m_heldUntilMs - nowMs);
		size_t inWindow = 0;
		int64_t oldestInWindow = 0;
		for (const int64_t at : m_recent)
		{
			if (nowMs - at < WINDOW_MS)
			{
				if (inWindow == 0)
				{
					oldestInWindow = at;
				}
				++inWindow;
			}
		}
		if (!m_recent.empty())
		{
			wait = (std::max)(wait, m_recent.back() + MIN_GAP_MS - nowMs);
		}
		if (inWindow >= PER_WINDOW)
		{
			wait = (std::max)(wait, oldestInWindow + WINDOW_MS - nowMs);
		}
		return (std::max)((int64_t)0, wait);
	}

	bool TryTake(int64_t nowMs)
	{
		if (WaitMs(nowMs) > 0)
		{
			return false;
		}
		while (!m_recent.empty() && nowMs - m_recent.front() >= WINDOW_MS)
		{
			m_recent.pop_front();
		}
		m_recent.push_back(nowMs);
		return true;
	}

	void HoldFor(int64_t nowMs, int64_t retryAfterMs)
	{
		m_heldUntilMs = (std::max)(m_heldUntilMs, nowMs + retryAfterMs);
	}

	void Clear()
	{
		m_recent.clear();
		m_heldUntilMs = 0;
	}

private:
	std::deque<int64_t> m_recent;
	int64_t m_heldUntilMs = 0;
};
