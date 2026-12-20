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

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/GenOnline/GenOnlineBotRunner.h"

#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/Recorder.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/VictoryConditions.h"
#include "GameNetwork/GenOnline/GenOnlineGame.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"

#include <stdio.h>
#include <windows.h>

namespace
{
enum EBotState
{
	BOT_START,
	BOT_VERSION_CHECK,
	BOT_LOGIN,
	BOT_PLAYLISTS,
	BOT_QUEUE,
	BOT_QUEUED,
	BOT_STARTING,
	BOT_IN_MATCH,
	BOT_LEAVING,
	BOT_DONE
};

const int64_t PLAYLIST_RETRY_MS = 15000;
const int64_t REQUEUE_DELAY_MS = 5000;
const int64_t START_TIMEOUT_MS = 180000;
const int64_t UPLOAD_WAIT_MS = 60000;
const int64_t LEAVE_SETTLE_MS = 2000;
const UnsignedInt MIN_MATCH_FRAMES = 30;

EBotState s_state = BOT_START;
int s_exitCode = 0;
int64_t s_stateSince = 0;
int64_t s_nextAttempt = 0;
Bool s_playlistRequested = FALSE;
Bool s_leaveSent = FALSE;

void setState(EBotState state)
{
	s_state = state;
	s_stateSince = NowMs();
}

void endProcess(int code, const char* reason)
{
	NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Exiting with code %d: %s", code, reason);
	s_exitCode = code;
	setState(BOT_DONE);
	if (TheGameEngine != nullptr)
	{
		TheGameEngine->setQuitting(TRUE);
	}
}

void queueAgain(int64_t delayMs)
{
	s_nextAttempt = NowMs() + delayMs;
	setState(BOT_QUEUE);
}

// Mirrors the start game callback of the quick match menu without its windows.
void startMatch()
{
	GenOnlineLobbyInterface* pLobbyInterface = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	GenOnlineGame* myGame = pLobbyInterface == nullptr ? nullptr : pLobbyInterface->GetCurrentGame();
	if (TheGenOnlineGame == nullptr || myGame == nullptr || !myGame->isInGame())
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The match could not start, searching again");
		GenOnlineMatchmakingInterface* pMatchmakingInterface = GenOnlineServicesManager::GetInterface<GenOnlineMatchmakingInterface>();
		if (pMatchmakingInterface != nullptr)
		{
			pMatchmakingInterface->CancelMatchmaking();
		}
		queueAgain(REQUEUE_DELAY_MS);
		return;
	}

	// Quick match never transfers maps, so every slot has the map.
	for (int i = 0; i < MAX_SLOTS; i++)
	{
		GameSlot* slot = TheGenOnlineGame->getSlot(i);
		if (slot != nullptr)
		{
			slot->setMapAvailability(TRUE);
		}
	}

	setState(BOT_STARTING);
	*TheGenOnlineGame = *myGame;
	TheGenOnlineGame->startGame(0);
}

void registerCallbacks()
{
	GenOnlineLobbyInterface* pLobbyInterface = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	if (pLobbyInterface == nullptr)
	{
		return;
	}

	pLobbyInterface->RegisterForMatchmakingMessageCallback([](std::string strMsg)
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Matchmaking: %s", strMsg.c_str());
		});

	pLobbyInterface->RegisterForMatchmakingMatchFoundCallback([]()
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Match found");
		});

	// The service queues the bot again by itself after a requeue.
	pLobbyInterface->RegisterForMatchmakingRequeueCallback([]()
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Requeued by the service");
		});

	pLobbyInterface->RegisterForMatchmakingLeftCallback([]()
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Left the queue, searching again");
			if (s_state == BOT_QUEUED)
			{
				queueAgain(REQUEUE_DELAY_MS);
			}
		});

	pLobbyInterface->RegisterForCannotConnectToLobbyCallback([]()
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Could not connect to a player, waiting for the matchmaker");
		});

	pLobbyInterface->RegisterForMatchmakingStartGameCallback([]()
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Start game event");
			if (s_state == BOT_QUEUED)
			{
				startMatch();
			}
		});

	pLobbyInterface->RegisterForJoinLobbyCallback([](EJoinLobbyResult result)
		{
			GenOnlineLobbyInterface* pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
			if (result != EJoinLobbyResult::JoinLobbyResult_Success || pLobby == nullptr || !pLobby->IsInLobby())
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Could not join the match lobby, waiting for the matchmaker");
				return;
			}

			if (TheGenOnlineGame == nullptr)
			{
				TheGenOnlineGame = new GenOnlineGame();
				TheGenOnlineGame->markGameAsQM();
			}
			pLobby->UpdateRoomDataCache(nullptr);
		});
}

void onLogin(ELoginResult result)
{
	if (result == ELoginResult::Success)
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Logged in");
		setState(BOT_PLAYLISTS);
		return;
	}
	if (s_state == BOT_LOGIN)
	{
		endProcess(2, "the login failed");
	}
}

void beginLogin()
{
	GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (pAuthInterface == nullptr)
	{
		endProcess(2, "no auth interface");
		return;
	}
	setState(BOT_LOGIN);
	pAuthInterface->RegisterForLoginCallback(onLogin);
	pAuthInterface->BeginLogin();
}

void requestPlaylists()
{
	GenOnlineMatchmakingInterface* pMatchmakingInterface = GenOnlineServicesManager::GetInterface<GenOnlineMatchmakingInterface>();
	if (pMatchmakingInterface == nullptr)
	{
		return;
	}
	s_playlistRequested = TRUE;
	s_stateSince = NowMs();
	pMatchmakingInterface->RetrievePlaylists([](std::vector<PlaylistEntry> vecPlaylists)
		{
			if (s_state != BOT_PLAYLISTS)
			{
				return;
			}
			for (size_t i = 0; i < vecPlaylists.size(); ++i)
			{
				if (vecPlaylists[i].PlaylistID == (uint16_t)TheGlobalData->m_botRunnerPlaylistId)
				{
					NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Playlist %d is %s with %d maps", TheGlobalData->m_botRunnerPlaylistId, vecPlaylists[i].Name.c_str(), (int)vecPlaylists[i].Maps.size());
					registerCallbacks();
					queueAgain(0);
					return;
				}
			}
			endProcess(3, "the playlist does not exist");
		});
}

void startQueue()
{
	GenOnlineMatchmakingInterface* pMatchmakingInterface = GenOnlineServicesManager::GetInterface<GenOnlineMatchmakingInterface>();
	if (pMatchmakingInterface == nullptr)
	{
		return;
	}
	const uint16_t playlistID = (uint16_t)TheGlobalData->m_botRunnerPlaylistId;

	// The queue takes the positions of the maps in the playlist, and the bot selects all of them.
	std::vector<int> vecSelectedMapIndexes;
	const int numMaps = (int)pMatchmakingInterface->GetCachedPlaylistFromID(playlistID).Maps.size();
	for (int i = 0; i < numMaps; ++i)
	{
		vecSelectedMapIndexes.push_back(i);
	}

	if (TheGenOnlineGame != nullptr)
	{
		TheGenOnlineGame->reset();
	}

	setState(BOT_QUEUED);
	pMatchmakingInterface->StartMatchmaking(playlistID, vecSelectedMapIndexes, [](bool bQueued)
		{
			if (bQueued)
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Queued");
				return;
			}
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Could not queue, trying again");
			if (s_state == BOT_QUEUED)
			{
				queueAgain(2 * REQUEUE_DELAY_MS);
			}
		});
}

// The quit menu has no windows here, so the bot ends the match the way the quit menu does.
void leaveMatch()
{
	if (TheRecorder != nullptr && TheRecorder->getMode() == RECORDERMODETYPE_RECORD)
	{
		TheRecorder->stopRecording();
	}
	TheGameLogic->exitGame();
	NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The match is decided, leaving");
	setState(BOT_LEAVING);
}

void tickMatch()
{
	if (TheGameLogic == nullptr)
	{
		return;
	}

	if (s_state == BOT_STARTING)
	{
		if (TheGameLogic->isInInternetGame() && TheGameLogic->getFrame() > 0)
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The match runs");
			setState(BOT_IN_MATCH);
		}
		else if (NowMs() - s_stateSince > START_TIMEOUT_MS)
		{
			endProcess(4, "the match did not start in time");
		}
		return;
	}

	if (!TheGameLogic->isInGame())
	{
		// The game data is cleared, so the lobby ends and the process exits once the uploads of the match are out.
		if (!s_leaveSent)
		{
			s_leaveSent = TRUE;
			GenOnlineLobbyInterface* pLobbyInterface = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
			if (pLobbyInterface != nullptr)
			{
				pLobbyInterface->LeaveCurrentLobby();
			}
			s_stateSince = NowMs();
			return;
		}
		GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
		const int64_t waited = NowMs() - s_stateSince;
		const Bool uploading = pManager != nullptr && pManager->HasPendingMatchUploads();
		if (waited >= LEAVE_SETTLE_MS && (!uploading || waited >= UPLOAD_WAIT_MS))
		{
			endProcess(0, "the match ended");
		}
		return;
	}

	if (s_state == BOT_IN_MATCH && TheVictoryConditions != nullptr && TheGameLogic->getFrame() > MIN_MATCH_FRAMES
		&& (TheVictoryConditions->isLocalAlliedVictory() || TheVictoryConditions->isLocalAlliedDefeat()))
	{
		leaveMatch();
	}
}
}

bool GenOnlineBotRunner::IsActive()
{
	return TheGlobalData != nullptr && TheGlobalData->m_botRunner;
}

int GenOnlineBotRunner::ExitCode()
{
	return s_exitCode;
}

bool GenOnlineBotRunner::LoadRefreshToken(std::string& token)
{
	char path[MAX_PATH] = {0};
	if (GetEnvironmentVariableA("GENONLINE_BOT_TOKEN_FILE", path, MAX_PATH) == 0)
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] GENONLINE_BOT_TOKEN_FILE is not set");
		return false;
	}
	FILE* f = fopen(path, "rb");
	if (f == nullptr)
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The token file %s cannot be opened", path);
		return false;
	}
	char line[4096] = {0};
	const size_t numRead = fread(line, 1, sizeof(line) - 1, f);
	fclose(f);

	token.assign(line, numRead);
	size_t end = token.find_first_of("\r\n");
	if (end != std::string::npos)
	{
		token.resize(end);
	}
	while (!token.empty() && (token[token.size() - 1] == ' ' || token[token.size() - 1] == '\t'))
	{
		token.resize(token.size() - 1);
	}
	if (token.empty())
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The token file %s is empty", path);
		return false;
	}
	return true;
}

bool GenOnlineBotRunner::SaveRefreshToken(const std::string& token)
{
	char path[MAX_PATH] = {0};
	if (GetEnvironmentVariableA("GENONLINE_BOT_TOKEN_FILE", path, MAX_PATH) == 0)
	{
		return false;
	}
	// The new token goes to a temporary file first, so a crash never leaves the token file empty.
	std::string tmpPath = std::string(path) + ".tmp";
	FILE* f = fopen(tmpPath.c_str(), "wb");
	if (f == nullptr)
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The token file %s cannot be written", tmpPath.c_str());
		return false;
	}
	const Bool written = fwrite(token.c_str(), 1, token.size(), f) == token.size() && fputc('\n', f) != EOF;
	const Bool closed = fclose(f) == 0;
	if (!written || !closed || !MoveFileExA(tmpPath.c_str(), path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The token file %s could not be replaced", path);
		return false;
	}
	return true;
}

void GenOnlineBotRunner::Tick()
{
	if (!IsActive() || s_state == BOT_DONE)
	{
		return;
	}

	if (s_state == BOT_START)
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] Bot runner for playlist %d starts", TheGlobalData->m_botRunnerPlaylistId);
		GenOnlineServicesManager::CreateInstance();
		GenOnlineServicesManager::GetInstance()->Init();
		GenOnlineServicesManager::GetInstance()->ClearPendingFullTeardown();
		setState(BOT_VERSION_CHECK);
		GenOnlineServicesManager::GetInstance()->StartVersionCheck([](bool bSuccess, bool bNeedsUpdate)
			{
				if (!bSuccess)
				{
					endProcess(1, "the service could not be reached");
					return;
				}
#if !defined(GENONLINE_BUILD_ENVIRONMENT)
				if (bNeedsUpdate)
				{
					endProcess(1, "this build is out of date");
					return;
				}
#endif
				beginLogin();
			});
		return;
	}

	GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
	if (pManager == nullptr)
	{
		return;
	}

	// A lost connection or a revoked login ends the process, so the manager of the process starts it again.
	if (pManager->IsPendingFullTeardown())
	{
		endProcess(5, "the online session ended");
		return;
	}

	switch (s_state)
	{
	case BOT_PLAYLISTS:
		if (!s_playlistRequested || NowMs() - s_stateSince > PLAYLIST_RETRY_MS)
		{
			requestPlaylists();
		}
		break;

	case BOT_QUEUE:
		if (NowMs() >= s_nextAttempt)
		{
			startQueue();
		}
		break;

	case BOT_STARTING:
	case BOT_IN_MATCH:
	case BOT_LEAVING:
		tickMatch();
		break;

	default:
		break;
	}
}
