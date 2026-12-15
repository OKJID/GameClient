/*
**	Command & Conquer Generals Zero Hour(tm)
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

#include <cstdint>
#include <vector>

class AsciiString;

/// Export game statistics as a JSON file alongside the replay file.
/// @param replayDir Directory containing replays (e.g. "[UserDataPath]/Replays/")
/// @param replayFileName Replay filename with extension (e.g. "LastReplay.rep")
/// @return false when the file could not be written. Uploads only when -statsUrl is set.
bool ExportGameStatsJSON(const AsciiString& replayDir, const AsciiString& replayFileName);

/// Build the path of the stats file of a replay: <replayDir><replay name without extension>.stats.json.gz
void StatsExporterGetStatsPath(AsciiString& statsPath, const AsciiString& replayDir, const AsciiString& replayFileName);

/// Build the path of the stats file that belongs to a replay file path, same folder and base name: C:/x/Replays/Foo.rep -> C:/x/Replays/Foo.stats.json.gz
void StatsExporterGetStatsPathForReplay(AsciiString& statsPath, const AsciiString& replayPath);

/// Records a live game when the player keeps stats files (-exportStats or the setting stats.export) or when it is an online match and the service takes stats uploads.
void StatsExporterStartLiveMatch(bool onlineMatch);

/// Ends the recording of a live game, keeps the compressed stats for the upload and writes them beside the replay only when the player keeps stats files.
void StatsExporterFinishLiveMatch(const AsciiString& replayDir, const AsciiString& replayFileName);

/// The compressed stats of the live game that ended last, empty when it was not recorded or they were taken already.
std::vector<uint8_t> StatsExporterTakeLiveMatchBytes();

/// True while a game is recorded, until its stats are exported.
bool StatsExporterIsActive();

/// Collect a time-series snapshot of all players' stats (called every game logic frame). Does nothing while no recording is active.
/// Snapshots are taken every 30 frames (~1 second) and stored in memory.
void StatsExporterCollectSnapshot();

/// Begin recording stats for a new replay. Activates recording and resets all stored data.
void StatsExporterBeginRecording();

/// Kills, builds, captures and the per frame snapshot reach the export through StatsExporterMatchSink (MatchEvents.h).
