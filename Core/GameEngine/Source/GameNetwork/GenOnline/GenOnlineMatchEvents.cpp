#include "GameNetwork/GenOnline/json.hpp"
#include "GameNetwork/GenOnline/GenOnlineMatchEvents.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "../GenOnlineInit.h"

#include "GameLogic/GameLogic.h"

static GenOnlineMatchEventLog s_log;

// The match of the events, or 0 when nothing is recorded. A new match starts an empty list.
static uint64_t RecordingMatchID()
{
	GenOnlineServicesManager* manager = GenOnlineServicesManager::GetInstance();
	if (manager == nullptr || !manager->GetServiceConfig().telemetry.match_events)
	{
		return 0;
	}
	GenOnlineLobbyInterface* lobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	const uint64_t matchID = lobby != nullptr ? lobby->GetCurrentMatchID() : 0;
	if (matchID != 0 && matchID != s_log.MatchID())
	{
		s_log.Reset(matchID);
	}
	return matchID;
}

static int64_t UserOfSlot(int slot)
{
	return TheGenOnlineGame != nullptr ? TheGenOnlineGame->getUserOfSlot(slot) : 0;
}

void GenOnlineSendMatchEvents()
{
	const uint64_t matchID = RecordingMatchID();
	if (matchID == 0 || !s_log.HasUnsent())
	{
		return;
	}
	GenOnlineRealtime::MatchEventsBody body;
	for (const GenOnlineMatchEvent& event : s_log.TakeUnsent())
	{
		GenOnlineRealtime::MatchEventBody entry;
		entry.seq = event.seq;
		entry.type = event.type;
		entry.frame = event.frame;
		if (event.subjectUserID > 0)
		{
			entry.subject_user_id = event.subjectUserID;
		}
		if (event.actorUserID > 0)
		{
			entry.actor_user_id = event.actorUserID;
		}
		if (!event.reason.empty())
		{
			entry.reason = event.reason;
		}
		body.events.push_back(entry);
	}
	const size_t count = body.events.size();
	GenOnlineRealtimeBridge::CallRestWithRetry(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestMatchEventsPath((int64_t)matchID), nlohmann::json(body).dump(),
		[matchID, count](const GenOnlineRealtime::RestOutcome& outcome)
		{
			if (!outcome.Succeeded())
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[REST] %d match events for match %llu failed: status %d code %s", (int)count, matchID, outcome.status, outcome.error.code.c_str());
			}
		});
}

void GenOnlineNotePlayerRemoved(int slot, const char* reason)
{
	const int64_t userID = UserOfSlot(slot);
	if (userID <= 0 || RecordingMatchID() == 0)
	{
		return;
	}
	if (s_log.AddRemoval(TheGameLogic->getFrame(), userID, reason))
	{
		// A removal goes out at once, this client may not live to send its result.
		GenOnlineSendMatchEvents();
	}
}

void GenOnlineNoteDisconnectVote(int voterSlot, int targetSlot, uint32_t frame)
{
	const int64_t voter = UserOfSlot(voterSlot);
	const int64_t target = UserOfSlot(targetSlot);
	if (voter <= 0 || target <= 0 || RecordingMatchID() == 0)
	{
		return;
	}
	s_log.AddVote(frame, voter, target);
}

void GenOnlineNoteDesync()
{
	if (RecordingMatchID() == 0)
	{
		return;
	}
	if (s_log.AddDesync(TheGameLogic->getFrame()))
	{
		GenOnlineSendMatchEvents();
	}
}
