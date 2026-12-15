#include "GameNetwork/GenOnline/json.hpp"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineGameFolder.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/GenOnlineMatchEvents.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/NetworkInterface.h"
#include "GameNetwork/RankPointValue.h"
#include "../GenOnlineInit.h"
#include "../HTTP/HTTPManager.h"

#include "Common/PlayerTemplate.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/GameSpy/LadderDefs.h"
#include "GameNetwork/Online/GameSpy/GameSpyLadder.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <optional>
#include <memory>
#include <unordered_set>

GenOnlineStatsInterface::GenOnlineStatsInterface()
{
	TheRankPointValues = NEW RankPoints;

	// populate ranks
	// TODO_GENONLINE: Perhaps get this from the service?
	TheRankPointValues->m_ranks[RANK_PRIVATE] = 0;
	TheRankPointValues->m_ranks[RANK_CORPORAL] = getPointsForRank(RANK_CORPORAL); // 5
	TheRankPointValues->m_ranks[RANK_SERGEANT] = getPointsForRank(RANK_SERGEANT); // 10
	TheRankPointValues->m_ranks[RANK_LIEUTENANT] = getPointsForRank(RANK_LIEUTENANT); // 20
	TheRankPointValues->m_ranks[RANK_CAPTAIN] = getPointsForRank(RANK_CAPTAIN); // 50
	TheRankPointValues->m_ranks[RANK_MAJOR] = getPointsForRank(RANK_MAJOR); // 100
	TheRankPointValues->m_ranks[RANK_COLONEL] = getPointsForRank(RANK_COLONEL); // 200
	TheRankPointValues->m_ranks[RANK_BRIGADIER_GENERAL] = getPointsForRank(RANK_BRIGADIER_GENERAL); // 500
	TheRankPointValues->m_ranks[RANK_GENERAL] = getPointsForRank(RANK_GENERAL); // 1000
	TheRankPointValues->m_ranks[RANK_COMMANDER_IN_CHIEF] = getPointsForRank(RANK_COMMANDER_IN_CHIEF); // 2000

	// TODO_GENONLINE: Better location
	TheLadderList = NEW GameSpyLadder;
}

GenOnlineStatsInterface::~GenOnlineStatsInterface()
{
	if (TheRankPointValues != nullptr)
	{
		delete TheRankPointValues;
		TheRankPointValues = nullptr;
	}

	if (TheLadderList != nullptr)
	{
		delete TheLadderList;
		TheLadderList = nullptr;
	}
}

// Fills the stats of a player from the service body. The service sends no locale, options, system spec, FPS or ladder.
static PSPlayerStats PlayerStatsFromBody(const GenOnlineRealtime::PlayerStatsBody& body)
{
	PSPlayerStats stats;
	stats.id = (Int)body.user_id;
	stats.elo_rating = (int)body.elo_rating;
	stats.elo_num_matches = (int)body.elo_matches;
	stats.monthly_elo_rating = (int)body.monthly_elo_rating;

	auto copyPerGeneral = [](PerGeneralMap& to, const std::vector<int64_t>& from)
		{
			for (size_t i = 0; i < from.size(); ++i)
			{
				to[(Int)i] = (UnsignedInt)from[i];
			}
		};
	const GenOnlineRealtime::PlayerGeneralStats& generals = body.generals;
	copyPerGeneral(stats.wins, generals.wins);
	copyPerGeneral(stats.losses, generals.losses);
	copyPerGeneral(stats.games, generals.games);
	copyPerGeneral(stats.duration, generals.duration);
	copyPerGeneral(stats.unitsKilled, generals.units_killed);
	copyPerGeneral(stats.unitsLost, generals.units_lost);
	copyPerGeneral(stats.unitsBuilt, generals.units_built);
	copyPerGeneral(stats.buildingsKilled, generals.buildings_killed);
	copyPerGeneral(stats.buildingsLost, generals.buildings_lost);
	copyPerGeneral(stats.buildingsBuilt, generals.buildings_built);
	copyPerGeneral(stats.earnings, generals.earnings);
	copyPerGeneral(stats.techCaptured, generals.tech_captured);
	copyPerGeneral(stats.discons, generals.discons);
	copyPerGeneral(stats.desyncs, generals.desyncs);
	copyPerGeneral(stats.surrenders, generals.surrenders);
	copyPerGeneral(stats.gamesOf2p, generals.games_of_2p);
	copyPerGeneral(stats.gamesOf3p, generals.games_of_3p);
	copyPerGeneral(stats.gamesOf4p, generals.games_of_4p);
	copyPerGeneral(stats.gamesOf5p, generals.games_of_5p);
	copyPerGeneral(stats.gamesOf6p, generals.games_of_6p);
	copyPerGeneral(stats.gamesOf7p, generals.games_of_7p);
	copyPerGeneral(stats.gamesOf8p, generals.games_of_8p);
	copyPerGeneral(stats.customGames, generals.custom_games);
	copyPerGeneral(stats.QMGames, generals.quick_matches);

	stats.gamesAsRandom = (Int)body.games_as_random;
	stats.lastGeneral = (Int)body.last_general;
	stats.gamesInRowWithLastGeneral = (Int)body.games_in_row_with_last_general;
	stats.challengeMedals = (Int)body.challenge_medals;
	stats.battleHonors = (Int)body.battle_honors;
	stats.QMwinsInARow = (Int)body.qm_wins_in_a_row;
	stats.maxQMwinsInARow = (Int)body.max_qm_wins_in_a_row;
	stats.winsInARow = (Int)body.wins_in_a_row;
	stats.maxWinsInARow = (Int)body.max_wins_in_a_row;
	stats.lossesInARow = (Int)body.losses_in_a_row;
	stats.maxLossesInARow = (Int)body.max_losses_in_a_row;
	stats.disconsInARow = (Int)body.discons_in_a_row;
	stats.maxDisconsInARow = (Int)body.max_discons_in_a_row;
	stats.desyncsInARow = (Int)body.desyncs_in_a_row;
	stats.maxDesyncsInARow = (Int)body.max_desyncs_in_a_row;
	stats.builtParticleCannon = (Int)body.built_particle_cannon;
	stats.builtNuke = (Int)body.built_nuke;
	stats.builtSCUD = (Int)body.built_scud;
	return stats;
}

void GenOnlineStatsInterface::GetGlobalStats(std::function<void(GlobalStats)> cb)
{
	// The global stats are anonymous, so they need no session.
	const std::string strOrigin = GenOnlineAuthInterface::ServiceOrigin();
	GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
	if (strOrigin.empty() || pManager == nullptr || pManager->GetHTTPManager() == nullptr)
	{
		cb(GlobalStats());
		return;
	}
	const std::string strURI = strOrigin + GenOnlineRealtime::RestGlobalStatsPath() + "?game=" + GenOnlineGameFolder::RunningGameKey();

	GenOnlineRealtimeBridge::SendWithStandbyRetry("GET /api/v1/stats/global",
		[strURI](GenOnlineRealtimeBridge::HTTPDoneCallback fnAnswer)
		{
			GenOnlineServicesManager* pServices = GenOnlineServicesManager::GetInstance();
			if (pServices == nullptr || pServices->GetHTTPManager() == nullptr)
			{
				fnAnswer(false, 0, std::string(), nullptr);
				return;
			}
			std::map<std::string, std::string> mapHeaders;
			pServices->GetHTTPManager()->SendGETRequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, fnAnswer);
		},
		[=](bool bSuccess, int statusCode, std::string strBody, HTTPRequest* pReq)
		{
			GlobalStats stats;
			GenOnlineRealtime::GlobalStatsResponse global;
			if (GenOnlineRealtime::MakeRestOutcome(bSuccess, statusCode, strBody).Data(global))
			{
				stats.playersOnline = (Int)global.players;
				stats.lobbies = (Int)global.lobbies;
				stats.playersInMatch = global.players_in_match.has_value() ? (Int)*global.players_in_match : -1;
				stats.matchesToday = global.matches_today.has_value() ? (Int)*global.matches_today : -1;
				stats.quickmatchQueue = global.quickmatch_queue.has_value() ? (Int)global.quickmatch_queue->players : -1;
				// Every playable side gets an entry, also one the service leaves out.
				for (int side = 2; side <= 13; ++side)
				{
					const int index = GenOnlineRealtime::GlobalStatsFactionIndex(side);
					stats.wins[index] = 0;
					stats.matches[index] = 0;
				}
				for (const GenOnlineRealtime::FactionStats& faction : global.factions)
				{
					const int index = GenOnlineRealtime::GlobalStatsFactionIndex(faction.side);
					if (index >= 0)
					{
						stats.wins[index] = (UnsignedInt)faction.wins;
						stats.matches[index] = (UnsignedInt)faction.matches;
					}
				}
			}
			else
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[Stats] Global stats failed: status %d", statusCode);
			}

			cb(stats);
		});
}

void GenOnlineStatsInterface::findPlayerStatsByID(int64_t userID, std::function<void(bool, PSPlayerStats)> cb, EStatsRequestPolicy requestPolicy)
{
	// TODO_GENONLINE: this could take a while...
	if (requestPolicy == EStatsRequestPolicy::CACHED_ONLY)
	{
		NetworkLog(ELogVerbosity::LOG_DEBUG, "[StatsRequest] Getting stats for user %lld (cache only, not making request due to policy)", userID);
		PSPlayerStats stats;
		const bool found = getPlayerStatsFromCache(userID, &stats);
		cb(found, stats);
	}
	else
	{
		bool bDoRequest = false;

		if (requestPolicy == EStatsRequestPolicy::BYPASS_CACHE_FORCE_REQUEST)
		{
			bDoRequest = true;
			NetworkLog(ELogVerbosity::LOG_DEBUG, "[StatsRequest] Getting stats for user %lld (bypassing cache, making request due to policy)", userID);
		}
		else if (requestPolicy == EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST)
		{
			if (!HasFreshPlayerStats(userID))
			{
				NetworkLog(ELogVerbosity::LOG_DEBUG, "[StatsRequest] Getting stats for user %lld (cache is missing or stale)", userID);
				bDoRequest = true;
			}
		}

		if (bDoRequest)
		{
#ifdef __APPLE__
			if (requestPolicy == EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST)
			{
				const bool bRequestInFlight = m_playerStatsRequestWaiters.contains(userID);
				m_playerStatsRequestWaiters[userID].push_back(cb);
				if (bRequestInFlight)
				{
					return;
				}

				cb = [this, userID](bool bFound, PSPlayerStats stats) { NotifyPlayerStatsRequestWaiters(userID, bFound, stats); };
			}
#endif

			const uint64_t cacheRevision = AdvancePlayerStatsCacheRevision(userID);

			GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, GenOnlineRealtime::RestPlayerStatsPath(userID), std::string(), [this, userID, cb, cacheRevision](const GenOnlineRealtime::RestOutcome& outcome)
				{
					GenOnlineRealtime::PlayerStatsBody body;
					if (!outcome.Data(body))
					{
						NetworkLog(ELogVerbosity::LOG_RELEASE, "[StatsRequest] Stats for user %lld failed: status %d code %s", userID, outcome.status, outcome.error.code.c_str());
						PSPlayerStats stats;
						stats.id = userID;
						cb(false, stats);
						return;
					}

					const PSPlayerStats stats = PlayerStatsFromBody(body);
					if (stats.id != userID)
					{
						NetworkLog(ELogVerbosity::LOG_RELEASE, "[StatsRequest] Ignored mismatched stats for user %lld (received %d)", userID, stats.id);
						cb(false, PSPlayerStats());
						return;
					}

					// A superseded answer is still fresh from the service, only the newer request may write the cache.
					TryCachePlayerStats(stats, cacheRevision);
					cb(true, stats);
				});
		}
		else // cached data instead
		{
			PSPlayerStats stats;
			const bool found = getPlayerStatsFromCache(userID, &stats);
			cb(found, stats);
		}
		
	}
}

void GenOnlineStatsInterface::findPlayerStatsByBatch(std::vector<int64_t> vecUserIDs, std::function<void(bool)> cb)
{
	// If they asked for nothing, just invoke the callback
	if (vecUserIDs.empty())
	{
		cb(true);
		return;
	}

	struct BatchState
	{
		std::unordered_map<int64_t, uint64_t> cacheRevisions;
		std::unordered_set<int64_t> receivedUserIDs;
		size_t pendingRequests = 0;
		bool parsedAllResults = true;
	};
	auto state = std::make_shared<BatchState>();
	std::vector<int64_t> uniqueUserIDs;
	uniqueUserIDs.reserve(vecUserIDs.size());
	for (int64_t userID : vecUserIDs)
	{
		if (!state->cacheRevisions.contains(userID))
		{
			state->cacheRevisions.emplace(userID, AdvancePlayerStatsCacheRevision(userID));
			uniqueUserIDs.push_back(userID);
		}
	}

	// The service takes at most 100 ids per request, the callback runs once every request answered.
	const std::vector<std::string> paths = GenOnlineRealtime::RestPlayerStatsBatchPaths(uniqueUserIDs);
	state->pendingRequests = paths.size();
	for (const std::string& path : paths)
	{
		GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, path, std::string(), [this, cb, state](const GenOnlineRealtime::RestOutcome& outcome)
			{
				GenOnlineRealtime::PlayerStatsBatchResponse batch;
				if (!outcome.Data(batch))
				{
					state->parsedAllResults = false;
					NetworkLog(ELogVerbosity::LOG_RELEASE, "[StatsBatch] Request failed: status %d code %s", outcome.status, outcome.error.code.c_str());
				}
				else
				{
					for (const GenOnlineRealtime::PlayerStatsBody& body : batch.stats)
					{
						const PSPlayerStats stats = PlayerStatsFromBody(body);
						auto revisionIt = state->cacheRevisions.find(stats.id);
						if (revisionIt == state->cacheRevisions.end())
						{
							state->parsedAllResults = false;
							NetworkLog(ELogVerbosity::LOG_RELEASE, "[StatsBatch] Ignored unexpected stats for user %d", stats.id);
						}
						else if (!state->receivedUserIDs.insert(stats.id).second)
						{
							state->parsedAllResults = false;
							NetworkLog(ELogVerbosity::LOG_RELEASE, "[StatsBatch] Ignored duplicate stats for user %d", stats.id);
						}
						else if (!TryCachePlayerStats(stats, revisionIt->second))
						{
							state->parsedAllResults = false;
						}
					}
				}

				if (--state->pendingRequests > 0)
				{
					return;
				}

				if (state->receivedUserIDs.size() != state->cacheRevisions.size())
				{
					state->parsedAllResults = false;
					NetworkLog(ELogVerbosity::LOG_RELEASE, "[StatsBatch] Response omitted %zu requested user(s)", state->cacheRevisions.size() - state->receivedUserIDs.size());
				}

				cb(state->parsedAllResults);
			});
	}
}

bool GenOnlineStatsInterface::getPlayerStatsFromCache(int64_t userID, PSPlayerStats* outStats)
{
	NetworkLog(ELogVerbosity::LOG_DEBUG, "[StatsRequest] Getting stats for user %lld (cache only, not making request due to policy)", userID);
	if (outStats == nullptr)
	{
		return false;
	}

	auto cacheIt = m_playerStatsCache.find(userID);
	if (cacheIt != m_playerStatsCache.end() && cacheIt->second.hasStats)
	{
		cacheIt->second.lastAccessAt = std::chrono::steady_clock::now();
		*outStats = cacheIt->second.stats;
		return true;
	}

	*outStats = PSPlayerStats();
	return false;
}

bool GenOnlineStatsInterface::HasFreshPlayerStats(int64_t userID)
{
	auto cacheIt = m_playerStatsCache.find(userID);
	if (cacheIt == m_playerStatsCache.end() || !cacheIt->second.hasStats
		|| cacheIt->second.lastRefreshAt == std::chrono::steady_clock::time_point{})
	{
		return false;
	}

	const auto currentTime = std::chrono::steady_clock::now();
	cacheIt->second.lastAccessAt = currentTime;
	return currentTime >= cacheIt->second.lastRefreshAt
		&& currentTime - cacheIt->second.lastRefreshAt < STATS_CACHE_TTL;
}

uint64_t GenOnlineStatsInterface::GetPlayerStatsVersion(int64_t userID) const
{
	const auto cacheIt = m_playerStatsCache.find(userID);
	return cacheIt != m_playerStatsCache.end() ? cacheIt->second.statsVersion : 0;
}

void GenOnlineStatsInterface::MarkPlayerStatsCacheStale(int64_t userID)
{
	PlayerStatsCacheEntry& entry = GetOrCreatePlayerStatsCacheEntry(userID);
	entry.lastRefreshAt = {};
	entry.lastAccessAt = std::chrono::steady_clock::now();
	entry.cacheRevision = ++m_nextStatsCacheRevision;
	entry.statsVersion = ++m_nextStatsVersion;
	NetworkLog(ELogVerbosity::LOG_DEBUG, "[StatsCache] Marked stats stale for user %lld", userID);
}

#ifdef __APPLE__
void GenOnlineStatsInterface::NotifyPlayerStatsRequestWaiters(int64_t userID, bool bFound, const PSPlayerStats& stats)
{
	auto waitersIt = m_playerStatsRequestWaiters.find(userID);
	if (waitersIt == m_playerStatsRequestWaiters.end())
	{
		return;
	}

	const std::vector<std::function<void(bool, PSPlayerStats)>> waiters = std::move(waitersIt->second);
	m_playerStatsRequestWaiters.erase(waitersIt);

	for (const auto& waiter : waiters)
	{
		waiter(bFound, stats);
	}
}
#endif

GenOnlineStatsInterface::PlayerStatsCacheEntry& GenOnlineStatsInterface::GetOrCreatePlayerStatsCacheEntry(int64_t userID)
{
	auto cacheIt = m_playerStatsCache.find(userID);
	if (cacheIt != m_playerStatsCache.end())
	{
		return cacheIt->second;
	}

	if (m_playerStatsCache.size() >= MAX_PLAYER_STATS_CACHE_ENTRIES)
	{
		auto oldestIt = std::min_element(m_playerStatsCache.begin(), m_playerStatsCache.end(), [](const auto& lhs, const auto& rhs)
		{
			return lhs.second.lastAccessAt < rhs.second.lastAccessAt;
		});
		if (oldestIt != m_playerStatsCache.end())
		{
			m_playerStatsCache.erase(oldestIt);
		}
	}

	return m_playerStatsCache.try_emplace(userID).first->second;
}

uint64_t GenOnlineStatsInterface::AdvancePlayerStatsCacheRevision(int64_t userID)
{
	PlayerStatsCacheEntry& entry = GetOrCreatePlayerStatsCacheEntry(userID);
	entry.lastAccessAt = std::chrono::steady_clock::now();
	entry.cacheRevision = ++m_nextStatsCacheRevision;
	return entry.cacheRevision;
}

bool GenOnlineStatsInterface::TryCachePlayerStats(const PSPlayerStats& stats, uint64_t expectedRevision)
{
	auto cacheIt = m_playerStatsCache.find(stats.id);
	if (cacheIt == m_playerStatsCache.end() || cacheIt->second.cacheRevision != expectedRevision)
	{
		NetworkLog(ELogVerbosity::LOG_DEBUG, "[StatsCache] Ignored superseded stats for user %d", stats.id);
		return false;
	}

	PlayerStatsCacheEntry& entry = cacheIt->second;
	entry.stats = stats;
	entry.lastRefreshAt = std::chrono::steady_clock::now();
	entry.lastAccessAt = entry.lastRefreshAt;
	entry.hasStats = true;
	entry.statsVersion = ++m_nextStatsVersion;
	NetworkLog(ELogVerbosity::LOG_DEBUG, "[StatsCache] Cached stats for user %d", stats.id);
	return true;
}

// The last match result, kept so it can be sent again for fresh upload URLs.
static uint64_t s_resultMatchID = 0;
// The human players of the last match, whose cached stats the result makes stale.
static std::vector<int64_t> s_resultPlayers;
static std::string s_resultPath;
static std::string s_resultBody;

// Reads the UTC ISO 8601 time of expires_at, the epoch when it is missing or malformed.
static std::chrono::system_clock::time_point ParseUploadExpiry(const std::optional<std::string>& text)
{
	if (!text.has_value())
	{
		return std::chrono::system_clock::time_point();
	}
	int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
	if (sscanf(text->c_str(), "%d-%d-%dT%d:%d:%d", &year, &month, &day, &hour, &minute, &second) != 6)
	{
		return std::chrono::system_clock::time_point();
	}
	tm utc = {};
	utc.tm_year = year - 1900;
	utc.tm_mon = month - 1;
	utc.tm_mday = day;
	utc.tm_hour = hour;
	utc.tm_min = minute;
	utc.tm_sec = second;
	const time_t seconds = _mkgmtime(&utc);
	return seconds < 0 ? std::chrono::system_clock::time_point() : std::chrono::system_clock::from_time_t(seconds);
}

// The result is safe to send again, so a lost answer or a server error retries.
static void SendMatchResult(uint64_t currentMatchID, bool bRetry)
{
	if (GenOnlineServicesManager::GetInstance() != nullptr)
	{
		GenOnlineServicesManager::GetInstance()->NoteResultSent();
	}
	GenOnlineRealtimeBridge::CallRestWithRetry(GenOnlineRealtimeBridge::RestMethod::Put, s_resultPath, s_resultBody,
		[currentMatchID, bRetry](const GenOnlineRealtime::RestOutcome& outcome)
		{
			GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
			if (pManager != nullptr)
			{
				pManager->NoteUploadURLsAnswered();
			}
			GenOnlineRealtime::MatchResultResponse result;
			if (!outcome.Data(result))
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[REST] Match result for match %llu failed: status %d code %s", currentMatchID, outcome.status, outcome.error.code.c_str());
				return;
			}
			if (pManager == nullptr)
			{
				return;
			}
			pManager->SetScreenshotS3URI_EndMatch(currentMatchID, result.screenshot_url);
			pManager->SetScreenshotS3URI_Replay(currentMatchID, result.replay_url);
			if (result.replay_url.empty())
			{
				pManager->NoteNoReplayURL(currentMatchID);
			}
			// The service may leave out the stats URL
			if (result.stats_url.has_value())
			{
				pManager->SetStatsS3URI(currentMatchID, *result.stats_url);
			}
			else
			{
				pManager->NoteNoStatsURL(currentMatchID);
			}
			pManager->SetResultUploadExpiry(currentMatchID, ParseUploadExpiry(result.expires_at));
			pManager->SetResultUploadForms(currentMatchID, result.screenshot_fields.value_or(UploadFormFields()), result.replay_fields.value_or(UploadFormFields()), result.stats_fields.value_or(UploadFormFields()));
			if (result.loadscreen_url.has_value() && !result.loadscreen_url->empty())
			{
				pManager->SetLoadScreenUploadTarget(currentMatchID, *result.loadscreen_url, result.loadscreen_fields.value_or(UploadFormFields()), ParseUploadExpiry(result.loadscreen_expires_at.has_value() ? result.loadscreen_expires_at : result.expires_at));
			}

			if (bRetry)
			{
				return;
			}

			// The service counts the result into the stats of the player, so the cached own stats are fetched again. The stats of the
			// other players of the match change too, so lists fetch theirs again when they show them.
			GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
			GenOnlineStatsInterface* pStatsInterface = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
			if (pAuthInterface != nullptr && pStatsInterface != nullptr && pAuthInterface->GetUserID() != -1)
			{
				const int64_t localUserID = pAuthInterface->GetUserID();
				for (const int64_t player : s_resultPlayers)
				{
					if (player != localUserID)
						pStatsInterface->MarkPlayerStatsCacheStale(player);
				}
				pStatsInterface->MarkPlayerStatsCacheStale(localUserID);
				pStatsInterface->findPlayerStatsByID(localUserID, [](bool, PSPlayerStats) {}, EStatsRequestPolicy::BYPASS_CACHE_FORCE_REQUEST);
			}
		});
}

void GenOnlineStatsInterface::RetryMatchResult(uint64_t matchID)
{
	if (matchID == s_resultMatchID && !s_resultPath.empty())
	{
		SendMatchResult(matchID, true);
	}
}

std::string GenOnlineStatsInterface::GetMatchResultBody(uint64_t matchID) const
{
	return matchID != 0 && matchID == s_resultMatchID ? s_resultBody : std::string();
}

void GenOnlineStatsInterface::ResendStoredMatchResult(uint64_t matchID, const std::string& body)
{
	s_resultMatchID = matchID;
	s_resultPath = GenOnlineRealtime::RestMatchResultPath((int64_t)matchID);
	s_resultBody = body;
	SendMatchResult(matchID, true);
}

void GenOnlineStatsInterface::ReportUpload(uint64_t matchID, const std::string& key, const char* failureReason, int httpStatus, const char* detail)
{
	GenOnlineRealtime::FileReportBody report;
	report.key = key;
	report.result = failureReason == nullptr ? "uploaded" : "failed";
	if (failureReason != nullptr)
	{
		report.reason = failureReason;
	}
	if (httpStatus >= 100 && httpStatus <= 599)
	{
		report.http_status = httpStatus;
	}
	if (detail != nullptr)
	{
		report.detail = detail;
	}
	GenOnlineRealtimeBridge::CallRestWithRetry(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestMatchFileReportPath((int64_t)matchID), nlohmann::json(report).dump(),
		[matchID](const GenOnlineRealtime::RestOutcome& outcome)
		{
			if (outcome.status < 200 || outcome.status > 299)
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[REST] Upload report for match %llu failed: status %d code %s", matchID, outcome.status, outcome.error.code.c_str());
			}
		});
}

void GenOnlineStatsInterface::CommitMyOutcome(ScoreKeeper* pScoreKeeper, bool bWon)
{
	int buildingsBuilt = 0;
	int buildingsDestroyed = 0;
	int buildingsLost = 0;
	int unitsBuilt = 0;
	int unitsDestroyed = 0;
	int unitsLost = 0;
	int totalMoney = 0;
	if (pScoreKeeper != nullptr)
	{
        buildingsBuilt = pScoreKeeper->getTotalBuildingsBuilt();
        buildingsDestroyed = pScoreKeeper->getTotalBuildingsDestroyed();
        buildingsLost = pScoreKeeper->getTotalBuildingsLost();
        unitsBuilt = pScoreKeeper->getTotalUnitsBuilt();
        unitsDestroyed = pScoreKeeper->getTotalUnitsDestroyed();
        unitsLost = pScoreKeeper->getTotalUnitsLost();
        totalMoney = pScoreKeeper->getTotalMoneyEarned();
	}

	GenOnlineLobbyInterface* pLobbyInterface = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	if (pLobbyInterface != nullptr)
	{

		uint64_t currentMatchID = pLobbyInterface->GetCurrentMatchID();
		// The service creates a match only for two or more humans and no AI, and it refuses a result without one.
		if (currentMatchID == 0)
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[REST] No match result is sent, this game has no match");
			return;
		}

		int resolvedSide = -1;
		GenOnlineGame* myGame = pLobbyInterface->GetCurrentGame();
		s_resultPlayers.clear();
		if (myGame != nullptr)
		{
			for (Int i = 0; i < MAX_SLOTS; ++i)
			{
				const int64_t player = myGame->getUserOfSlot(i);
				if (player > 0)
					s_resultPlayers.push_back(player);
			}
		}

		    if (myGame != nullptr)
			{
				GameSlot* pLocalSlot = myGame->getSlot(myGame->getLocalSlotNum());
				if (pLocalSlot != nullptr)
				{
					resolvedSide = pLocalSlot->getPlayerTemplate();
				}
            }
		
	    const bool desynced = TheNetwork->sawCRCMismatch();
		const uint32_t duration = TheGameLogic->getFrame() / LOGICFRAMES_PER_SECOND;

		GenOnlineRealtime::MatchResultBody request;
		request.won = bWon;
		request.desynced = desynced;
		request.side = resolvedSide;
		request.duration_s = duration;
		request.stats.buildings_built = buildingsBuilt;
		request.stats.buildings_killed = buildingsDestroyed;
		request.stats.buildings_lost = buildingsLost;
		request.stats.units_built = unitsBuilt;
		request.stats.units_killed = unitsDestroyed;
		request.stats.units_lost = unitsLost;
		request.stats.total_money = totalMoney;
		request.stats_file = GenOnlineServicesManager::GetInstance() != nullptr && GenOnlineServicesManager::GetInstance()->HasStatsFile(currentMatchID);
		s_resultMatchID = currentMatchID;
		s_resultPath = GenOnlineRealtime::RestMatchResultPath((int64_t)currentMatchID);
		s_resultBody = nlohmann::json(request).dump();
		// The votes that removed nobody ride along with the result.
		GenOnlineSendMatchEvents();
		SendMatchResult(currentMatchID, false);
	}
}
