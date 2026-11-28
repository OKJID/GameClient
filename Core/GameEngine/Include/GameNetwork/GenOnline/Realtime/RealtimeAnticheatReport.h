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

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>

namespace GenOnlineRealtime
{

// An anticheat callback of the plugin, reported to the service. The codes are the EOS anticheat enum values.
struct ReportAnticheatEventRequest : WireObject
{
	static constexpr const char* METHOD = "ReportAnticheatEvent";
	static constexpr bool EXPECTS_RESULT = false;

	std::string kind;
	std::optional<int64_t> target_user_id;
	std::optional<int64_t> lobby_id;
	std::optional<std::string> match_id;
	std::optional<int> action;
	std::optional<int> reason_code;
	std::optional<int> violation_type;
	std::string details;

	template <class V> void Fields(V& v)
	{
		v("kind", kind);
		v("target_user_id", target_user_id);
		v("lobby_id", lobby_id);
		v("match_id", match_id);
		v("action", action);
		v("reason_code", reason_code);
		v("violation_type", violation_type);
		v("details", details);
	}
};

const size_t ANTICHEAT_DETAILS_MAX_BYTES = 512;
const int64_t ANTICHEAT_REPORT_DEDUPE_MS = 10000;
const size_t ANTICHEAT_REPORT_QUEUE_MAX = 64;

// Keeps whole UTF-8 sequences up to maxBytes and replaces invalid bytes, since the JSON writer throws on invalid UTF-8.
inline std::string AnticheatDetailsText(const char* szText, size_t maxBytes = ANTICHEAT_DETAILS_MAX_BYTES)
{
	std::string out;
	if (szText == nullptr)
	{
		return out;
	}
	const std::string text(szText);
	size_t i = 0;
	while (i < text.size())
	{
		const unsigned char lead = static_cast<unsigned char>(text[i]);
		size_t length = lead < 0x80 ? 1 : (lead >= 0xC2 && lead <= 0xDF) ? 2 : (lead >= 0xE0 && lead <= 0xEF) ? 3 : (lead >= 0xF0 && lead <= 0xF4) ? 4 : 0;
		for (size_t k = 1; k < length; ++k)
		{
			if (i + k >= text.size() || (static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80)
			{
				length = 0;
				break;
			}
		}
		const std::string piece = length == 0 ? std::string("?") : text.substr(i, length);
		if (out.size() + piece.size() > maxBytes)
		{
			break;
		}
		out += piece;
		i += length == 0 ? 1 : length;
	}
	return out;
}

inline ReportAnticheatEventRequest BuildActionRequiredReport(int64_t targetUserID, int action, int reasonCode, const char* szDetails)
{
	ReportAnticheatEventRequest request;
	request.kind = "action_required";
	request.target_user_id = targetUserID;
	request.action = action;
	request.reason_code = reasonCode;
	request.details = AnticheatDetailsText(szDetails);
	return request;
}

inline ReportAnticheatEventRequest BuildIntegrityViolationReport(int violationType, const char* szDetails)
{
	ReportAnticheatEventRequest request;
	request.kind = "integrity_violation";
	request.violation_type = violationType;
	request.details = AnticheatDetailsText(szDetails);
	return request;
}

// Ids that are zero or negative mean no lobby or no match and stay out of the report.
// A running match names the match only, so the service still finds a target that already left the lobby.
inline void SetAnticheatReportPlace(ReportAnticheatEventRequest& request, int64_t lobbyID, int64_t matchID)
{
	// The match id travels as a decimal string because it can exceed the safe integer range of JSON readers.
	if (matchID > 0)
	{
		request.match_id = std::to_string(matchID);
	}
	else if (lobbyID > 0)
	{
		request.lobby_id = lobbyID;
	}
}

// Holds reports until the hub is ready. Main thread only.
class AnticheatReportOutbox
{
public:
	// Returns false when an identical report was queued within the dedupe window or the queue is full.
	bool Add(const ReportAnticheatEventRequest& request, int64_t nowMs)
	{
		for (auto it = m_lastQueuedMs.begin(); it != m_lastQueuedMs.end();)
		{
			it = nowMs - it->second >= ANTICHEAT_REPORT_DEDUPE_MS ? m_lastQueuedMs.erase(it) : std::next(it);
		}
		const std::string key = nlohmann::json(request).dump();
		if (m_lastQueuedMs.count(key) != 0 || m_queue.size() >= ANTICHEAT_REPORT_QUEUE_MAX)
		{
			return false;
		}
		m_lastQueuedMs[key] = nowMs;
		m_queue.push_back(request);
		return true;
	}

	// Sends the queued reports in order and keeps the rest once a send fails.
	void Flush(const std::function<bool(const ReportAnticheatEventRequest&)>& fnSend)
	{
		while (!m_queue.empty() && fnSend(m_queue.front()))
		{
			m_queue.pop_front();
		}
	}

	size_t Size() const { return m_queue.size(); }

private:
	std::deque<ReportAnticheatEventRequest> m_queue;
	std::map<std::string, int64_t> m_lastQueuedMs;
};

} // namespace GenOnlineRealtime
