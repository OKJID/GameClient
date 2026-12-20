#pragma once

#include <algorithm>
#include <climits>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

namespace MeshReconnectPolicy
{
// The timings of the race and of the make before break repair, see GenOnline/docs/peer-reconnect.md.
constexpr int64_t DirectWindowMs = 1500;
constexpr int64_t LoserDrainMs = 2000;
constexpr int64_t LoserDrainCapMs = 10000;
constexpr int64_t FollowerSelectWaitMs = 5000;
constexpr int64_t MatchSilenceMs = 3000;

// A pair holds at most one link of each kind, so the kind names a link on both sides.
enum class LinkKind : uint8_t
{
	Gns = 0,
	Plugin = 1
};

inline LinkKind LinkKindOf(const GenOnlineRealtime::ConnectionStep& step)
{
	return step.IsPlugin() ? LinkKind::Plugin : LinkKind::Gns;
}

// What the race knows about one candidate link of a pair.
struct CandidateView
{
	bool present = false;
	bool failed = false;
	bool connected = false;
	bool direct = false;
	LinkKind kind = LinkKind::Gns;
	int64_t connectedMs = 0;
	int medianRttMs = -1;
};

inline bool IsUsable(const CandidateView& candidate)
{
	return candidate.present && !candidate.failed && candidate.connected;
}

inline bool IsDead(const CandidateView& candidate)
{
	return !candidate.present || candidate.failed;
}

enum class RacePick
{
	Pending,
	First,
	Second,
	AllFailed
};

inline RacePick FasterOf(const CandidateView& first, const CandidateView& second)
{
	const int firstRtt = first.medianRttMs >= 0 ? first.medianRttMs : INT_MAX;
	const int secondRtt = second.medianRttMs >= 0 ? second.medianRttMs : INT_MAX;
	if (firstRtt != secondRtt)
	{
		return firstRtt < secondRtt ? RacePick::First : RacePick::Second;
	}
	return second.connectedMs < first.connectedMs ? RacePick::Second : RacePick::First;
}

// The winner rule of a race. A direct link gives the other link the direct window to become direct too, then the lower
// median round trip wins. A relayed link waits until the other link failed, and a plugin relay beats a relayed GNS link.
inline RacePick PickWinner(const CandidateView& first, const CandidateView& second, int64_t nowMs)
{
	if (IsDead(first) && IsDead(second))
	{
		return RacePick::AllFailed;
	}

	const bool bFirstDirect = IsUsable(first) && first.direct;
	const bool bSecondDirect = IsUsable(second) && second.direct;
	if (bFirstDirect && bSecondDirect)
	{
		const int64_t windowEndMs = (std::min)(first.connectedMs, second.connectedMs) + DirectWindowMs;
		return nowMs < windowEndMs ? RacePick::Pending : FasterOf(first, second);
	}
	if (bFirstDirect)
	{
		return IsDead(second) || nowMs >= first.connectedMs + DirectWindowMs ? RacePick::First : RacePick::Pending;
	}
	if (bSecondDirect)
	{
		return IsDead(first) || nowMs >= second.connectedMs + DirectWindowMs ? RacePick::Second : RacePick::Pending;
	}

	if (IsUsable(first) && IsUsable(second))
	{
		return second.kind == LinkKind::Plugin && first.kind != LinkKind::Plugin ? RacePick::Second : RacePick::First;
	}
	if (IsUsable(first) && IsDead(second))
	{
		return RacePick::First;
	}
	if (IsUsable(second) && IsDead(first))
	{
		return RacePick::Second;
	}
	return RacePick::Pending;
}

enum class ReplacePick
{
	Pending,
	Old,	///< The old link delivered again, the candidate loses.
	New,	///< The candidate can send, the old link loses.
	Abandon,	///< The candidate failed while the old link still stands.
	AllFailed
};

// The make before break rule of a match: whichever link delivers first wins, and the old link is never dropped for a candidate that cannot send.
inline ReplacePick PickReplacement(bool bOldDelivered, bool bOldAlive, const CandidateView& candidate)
{
	if (bOldDelivered && bOldAlive)
	{
		return ReplacePick::Old;
	}
	if (IsUsable(candidate))
	{
		return ReplacePick::New;
	}
	if (IsDead(candidate))
	{
		return bOldAlive ? ReplacePick::Abandon : ReplacePick::AllFailed;
	}
	return ReplacePick::Pending;
}

// The side with the lower user id picks the link of a pair and tells the other side with a SELECT frame.
inline bool DecidesLink(int64_t localUserID, int64_t remoteUserID)
{
	return localUserID < remoteUserID;
}

// The side with the higher user id asks the hub to repair a silent link, so both sides rarely ask at once.
inline bool AsksForRepair(int64_t localUserID, int64_t remoteUserID)
{
	return localUserID > remoteUserID;
}

// The SELECT of the attempt that a pair races. A SELECT can arrive before this side starts that attempt.
class LinkAgreement
{
public:
	void Begin(int attempt)
	{
		m_attempt = attempt;
		m_selected.reset();
		if (m_earlyAttempt == attempt)
		{
			m_selected = m_earlyKind;
		}
		m_earlyAttempt = 0;
	}

	// The decider picks once per attempt, true when the SELECT is due.
	bool Decide(LinkKind kind)
	{
		if (m_attempt <= 0 || m_selected.has_value())
		{
			return false;
		}
		m_selected = kind;
		return true;
	}

	// True when the SELECT picks the link of the current attempt.
	bool Receive(int attempt, LinkKind kind)
	{
		if (attempt > m_attempt)
		{
			m_earlyAttempt = attempt;
			m_earlyKind = kind;
			return false;
		}
		if (attempt != m_attempt || m_selected.has_value())
		{
			return false;
		}
		m_selected = kind;
		return true;
	}

	int Attempt() const
	{
		return m_attempt;
	}

	std::optional<LinkKind> Selected() const
	{
		return m_selected;
	}

private:
	int m_attempt = 0;
	std::optional<LinkKind> m_selected;
	int m_earlyAttempt = 0;
	LinkKind m_earlyKind = LinkKind::Gns;
};

// A loser keeps receiving for the drain time, so the frames the peer sent before the SELECT arrive. It closes once its
// reliable sends drained, or at the cap when they never drain or the transport cannot count them.
class LoserDrain
{
public:
	void Begin(int64_t nowMs)
	{
		m_beginMs = nowMs;
		m_active = true;
	}

	bool IsActive() const
	{
		return m_active;
	}

	/// pendingReliableBytes is negative when the transport cannot count them.
	bool TakeDue(int64_t nowMs, int pendingReliableBytes)
	{
		if (!m_active)
		{
			return false;
		}
		const bool bDrained = pendingReliableBytes == 0 && nowMs >= m_beginMs + LoserDrainMs;
		if (!bDrained && nowMs < m_beginMs + LoserDrainCapMs)
		{
			return false;
		}
		m_active = false;
		return true;
	}

private:
	int64_t m_beginMs = 0;
	bool m_active = false;
};

// The anticheat messages a link sent, so a link that loses a repair hands the ones it may not have delivered to the winner.
class SentAnticheatLog
{
public:
	static constexpr size_t MaxMessages = 64;
	// A message sent this long before the last packet of the peer counts as delivered.
	static constexpr int64_t AckMarginMs = 1000;

	void Record(std::vector<uint8_t> payload, int64_t nowMs, int64_t lastDeliveredMs)
	{
		while (!m_sent.empty() && (m_sent.front().sentMs < lastDeliveredMs - AckMarginMs || m_sent.size() >= MaxMessages))
		{
			m_sent.pop_front();
		}
		m_sent.push_back(Sent{ std::move(payload), nowMs });
	}

	/// The messages sent since the link went quiet, oldest first, none when the transport reports every reliable send drained.
	std::vector<std::vector<uint8_t>> TakeUndelivered(int64_t lastDeliveredMs, int pendingReliableBytes)
	{
		std::vector<std::vector<uint8_t>> undelivered;
		if (pendingReliableBytes != 0)
		{
			for (Sent& sent : m_sent)
			{
				if (sent.sentMs >= lastDeliveredMs - AckMarginMs)
				{
					undelivered.push_back(std::move(sent.payload));
				}
			}
		}
		m_sent.clear();
		return undelivered;
	}

private:
	struct Sent
	{
		std::vector<uint8_t> payload;
		int64_t sentMs;
	};
	std::deque<Sent> m_sent;
};

// The side that follows a SELECT waits for the selected link to send, and after the wait takes the link that can send,
// so its race always settles.
class FollowerWait
{
public:
	std::optional<LinkKind> Winner(std::optional<LinkKind> selected, const CandidateView& main, const CandidateView& candidate, int64_t nowMs)
	{
		if (!selected.has_value())
		{
			m_sinceMs.reset();
			return std::nullopt;
		}
		const CandidateView& chosen = *selected == main.kind ? main : candidate;
		if (IsUsable(chosen))
		{
			m_sinceMs.reset();
			return selected;
		}
		if (!m_sinceMs.has_value())
		{
			m_sinceMs = nowMs;
		}
		if (nowMs < *m_sinceMs + FollowerSelectWaitMs)
		{
			return std::nullopt;
		}
		if (IsUsable(main))
		{
			return main.kind;
		}
		if (IsUsable(candidate))
		{
			return candidate.kind;
		}
		return std::nullopt;
	}

private:
	std::optional<int64_t> m_sinceMs;
};

// Asks for a repair once per outage of a link that carried game packets, and only after the synced match start finished,
// so a stalled loader or a dragged window before it never starts one.
class MatchSilenceTrigger
{
public:
	bool Take(int64_t silentMs, bool bMatchStarted, bool bPeerSentGame, bool bAsks)
	{
		if (silentMs < MatchSilenceMs)
		{
			m_sent = false;
			return false;
		}
		if (m_sent || !bMatchStarted || !bPeerSentGame || !bAsks)
		{
			return false;
		}
		m_sent = true;
		return true;
	}

private:
	bool m_sent = false;
};

// Silence counts from the last packet, from the connect or from the end of the synced match start, whichever is latest.
inline int64_t SilentMs(int64_t nowMs, int64_t lastPacketMs, int64_t connectedMs, int64_t matchStartMs = 0)
{
	return nowMs - (std::max)((std::max)(lastPacketMs, connectedMs), matchStartMs);
}

// The links this side builds for a step. A plugin link needs the plugin transport of this client, a pair holds one link
// of each kind, and a repair beside a working link skips the kind of that link.
inline std::vector<GenOnlineRealtime::ConnectionStep> CandidateSteps(const GenOnlineRealtime::ConnectionStep& step,
	const std::string& ownPluginTransport, std::optional<LinkKind> keepKind)
{
	std::vector<GenOnlineRealtime::ConnectionStep> steps;
	bool bHasKind[2] = { false, false };
	for (const GenOnlineRealtime::SignallingCandidate& candidate : step.candidates)
	{
		GenOnlineRealtime::ConnectionStep one = step;
		one.transport = candidate.transport;
		one.relay = candidate.relay;
		one.candidates.assign(1, candidate);
		const LinkKind kind = LinkKindOf(one);
		if (bHasKind[static_cast<int>(kind)] || (keepKind.has_value() && *keepKind == kind)
			|| (kind == LinkKind::Plugin && one.transport != ownPluginTransport))
		{
			continue;
		}
		bHasKind[static_cast<int>(kind)] = true;
		steps.push_back(one);
	}

	// Without a link this side can build, the first link runs and fails as it did before the race.
	if (steps.empty() && !keepKind.has_value() && step.IsValid())
	{
		GenOnlineRealtime::ConnectionStep first = step;
		first.candidates.clear();
		steps.push_back(first);
	}
	return steps;
}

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
