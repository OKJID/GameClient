#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

namespace MeshReconnectPolicy
{
// A direct step that connects through the relay candidate of the peer fails outside a match, since a match keeps any working link.
inline bool RejectsRelayedConnect(const GenOnlineRealtime::ConnectionStep& step, bool bRelayed, bool bInMatch)
{
	return step.IsValid() && !step.IsPlugin() && !step.relay && bRelayed && !bInMatch;
}

// The RequestSignalling calls that waited for the hub, the latest one per peer.
class PendingSignallingRequests
{
public:
	using Request = std::pair<int64_t, std::optional<int>>;

	void Put(int64_t userID, std::optional<int> failedAttempt)
	{
		m_requests[userID] = failedAttempt;
	}

	std::vector<Request> Take()
	{
		std::vector<Request> requests(m_requests.begin(), m_requests.end());
		m_requests.clear();
		return requests;
	}

	void Clear()
	{
		m_requests.clear();
	}

	bool IsEmpty() const
	{
		return m_requests.empty();
	}

private:
	std::map<int64_t, std::optional<int>> m_requests;
};
}
