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

#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>

namespace GenOnlineRealtime
{

struct MatchReportCategory
{
	// The category name of POST /api/v1/reports.
	const char* id;
	// The menu entry, also sent as the reason.
	const char* label;
};

const int MATCH_REPORT_CATEGORY_COUNT = 6;

inline const MatchReportCategory& MatchReportCategoryAt(int index)
{
	static const MatchReportCategory CATEGORIES[MATCH_REPORT_CATEGORY_COUNT] =
	{
		{ "chat", "Chat" },
		{ "cheating", "Cheating" },
		{ "griefing", "Griefing" },
		{ "name", "Offensive name" },
		{ "harassment", "Harassment" },
		{ "other", "Other" },
	};
	return CATEGORIES[index];
}

inline const char* MatchReportSentText()
{
	return "Report sent. Staff will review it.";
}

// Only another human player of a game started through the service can be reported, once per match.
inline bool ShowsMatchReport(bool bOnlineGame, bool bReplay, bool bHuman, bool bLocalPlayer, int64_t userID, bool bAlreadyReported)
{
	return bOnlineGame && !bReplay && bHuman && !bLocalPlayer && userID > 0 && !bAlreadyReported;
}

// Block shows for the same players as Report, also after a report.
inline bool ShowsMatchBlock(bool bOnlineGame, bool bReplay, bool bHuman, bool bLocalPlayer, int64_t userID)
{
	return ShowsMatchReport(bOnlineGame, bReplay, bHuman, bLocalPlayer, userID, false);
}

inline const wchar_t* MatchBlockLabel(bool bBlocked)
{
	return bBlocked ? L"Unblock" : L"Block";
}

inline bool BuildMatchReportBody(int64_t userID, int categoryIndex, int64_t matchID, ReportBody& body)
{
	if (userID <= 0 || categoryIndex < 0 || categoryIndex >= MATCH_REPORT_CATEGORY_COUNT)
	{
		return false;
	}
	const MatchReportCategory& category = MatchReportCategoryAt(categoryIndex);
	body = ReportBody();
	body.user_id = userID;
	body.category = category.id;
	body.reason = category.label;
	if (matchID > 0)
	{
		body.match_id = matchID;
	}
	return true;
}

// A report the service took or already holds stays sent. Every other failure lets the player try again.
inline bool KeepsMatchReportClaim(const RestOutcome& outcome)
{
	return outcome.Succeeded() || outcome.error.code == "report.duplicate";
}

// The players the local player reported, one report per player and match.
class MatchReportLedger
{
public:
	bool Has(int64_t matchID, int64_t userID) const
	{
		return m_reported.count(std::make_pair(matchID, userID)) != 0;
	}

	bool Claim(int64_t matchID, int64_t userID)
	{
		return m_reported.insert(std::make_pair(matchID, userID)).second;
	}

	void Release(int64_t matchID, int64_t userID)
	{
		m_reported.erase(std::make_pair(matchID, userID));
	}

private:
	std::set<std::pair<int64_t, int64_t>> m_reported;
};

} // namespace GenOnlineRealtime
