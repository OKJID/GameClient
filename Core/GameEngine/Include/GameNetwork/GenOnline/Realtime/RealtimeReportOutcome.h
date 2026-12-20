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

#include "GameNetwork/GenOnline/Realtime/RealtimeMatchReport.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeModerationWarning.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeNoticeText.h"

#include <cstdint>
#include <set>
#include <string>

namespace GenOnlineRealtime
{

enum class ReportOutcomeKind
{
	Open,
	ActionTaken,
	NoAction,
	Unknown,
};

inline ReportOutcomeKind ReportOutcomeKindOf(const std::string& outcome)
{
	if (outcome == "open")
	{
		return ReportOutcomeKind::Open;
	}
	if (outcome == "action_taken")
	{
		return ReportOutcomeKind::ActionTaken;
	}
	if (outcome == "no_action")
	{
		return ReportOutcomeKind::NoAction;
	}
	return ReportOutcomeKind::Unknown;
}

// The label of the report menu entry for a category, or the category itself when the client does not know it.
inline std::string ReportCategoryLabel(const std::string& category)
{
	for (int i = 0; i < MATCH_REPORT_CATEGORY_COUNT; ++i)
	{
		if (category == MatchReportCategoryAt(i).id)
		{
			return MatchReportCategoryAt(i).label;
		}
	}
	return category;
}

// The local date of a time of the service, as format turns it into "YYYY-MM-DD HH:MM" or leaves the ISO 8601 text.
inline std::string ReportDateText(const std::string& utcText, const TimeTextFormatter& format)
{
	return (format ? format(utcText) : utcText).substr(0, 10);
}

// Outcome notices wait here like warnings, and each report shows at most once, also when a reconnect or a second copy
// of the service sends it again.
class ReportOutcomeQueue
{
public:
	void Add(int64_t reportID, const std::string& text)
	{
		if (reportID > 0 && m_seen.insert(reportID).second)
		{
			m_queue.Add(reportID, text);
		}
	}

	const ModerationWarning* Next(bool bCanShow)
	{
		return m_queue.Next(bCanShow);
	}

	void Close()
	{
		m_queue.Close();
	}

	void Clear()
	{
		m_queue.Clear();
		m_seen.clear();
	}

private:
	ModerationWarningQueue m_queue;
	std::set<int64_t> m_seen;
};

} // namespace GenOnlineRealtime
