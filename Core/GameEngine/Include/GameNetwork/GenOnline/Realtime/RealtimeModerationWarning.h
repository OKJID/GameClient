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

#include <cstdint>
#include <deque>
#include <string>

namespace GenOnlineRealtime
{

inline std::string WarningDialogText()
{
	return "A moderator gave you a formal warning. It does not restrict your account.";
}

struct ModerationWarning
{
	int64_t sanctionID = 0;
	std::string reason;
};

// Warnings wait here until the menus can show them, one dialog at a time and one dialog per sanction id.
class ModerationWarningQueue
{
public:
	// A reconnect before the acknowledgement sends the same warning again.
	void Add(int64_t sanctionID, const std::string& reason)
	{
		if (sanctionID <= 0 || sanctionID == m_shown.sanctionID)
		{
			return;
		}
		for (const ModerationWarning& warning : m_waiting)
		{
			if (warning.sanctionID == sanctionID)
			{
				return;
			}
		}
		m_waiting.push_back({ sanctionID, reason });
	}

	// The warning to show now, or nullptr while a dialog is open, nothing waits or bCanShow is false.
	const ModerationWarning* Next(bool bCanShow)
	{
		if (!bCanShow || m_shown.sanctionID != 0 || m_waiting.empty())
		{
			return nullptr;
		}
		m_shown = m_waiting.front();
		m_waiting.pop_front();
		return &m_shown;
	}

	// The sanction id to acknowledge for the closed dialog, 0 when a sign-out cleared the queue while it was open.
	int64_t Close()
	{
		const int64_t sanctionID = m_shown.sanctionID;
		m_shown = ModerationWarning();
		return sanctionID;
	}

	void Clear()
	{
		m_waiting.clear();
		m_shown = ModerationWarning();
	}

private:
	std::deque<ModerationWarning> m_waiting;
	ModerationWarning m_shown;
};

} // namespace GenOnlineRealtime
