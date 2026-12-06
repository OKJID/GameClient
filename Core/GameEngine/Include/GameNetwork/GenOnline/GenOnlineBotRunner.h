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

#pragma once

#include <string>

// Headless bot client for -botRunner <playlistId>. It signs in with the refresh token file named by GENONLINE_BOT_TOKEN_FILE,
// queues for quick match on the playlist, plays the match and then exits with code 0 so the process manager starts the next one.
// A login or setup failure exits with a non zero code.
namespace GenOnlineBotRunner
{
// True with -botRunner.
bool IsActive();

// Called once per engine update.
void Tick();

// The refresh token lives in the file named by GENONLINE_BOT_TOKEN_FILE and is never logged.
bool LoadRefreshToken(std::string& token);
bool SaveRefreshToken(const std::string& token);

// The process exit code, 0 unless the runner failed.
int ExitCode();
}
