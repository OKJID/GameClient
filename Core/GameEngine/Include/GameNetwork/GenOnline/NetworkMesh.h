#pragma once

#include "GenOnlineInclude.h"
#include <ws2ipdef.h>
#include <chrono>
#include <mutex>
#include <steam/steamnetworkingcustomsignaling.h>
#include "GameNetwork/GenOnline/Provider/GenOnlinePluginHost.h"
#include "GameNetwork/GenOnline/MeshConnectionTimeoutPolicy.h"
#include "Lib/BaseType.h"
#include "GameNetwork/ConnectionStats.h"
#include "GameNetwork/GenOnline/ConnectionRating.h"
#include "GameNetwork/GenOnline/PacketFeedback.h"
#include "GameNetwork/GenOnline/MatchKeys.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeConnectionTimeline.h"

class NetRoom_ChatMessagePacket;

// trivial signalling client interface
class ISignalingClient
{
public:
	virtual ISteamNetworkingConnectionSignaling* CreateSignalingForConnection(const SteamNetworkingIdentity& identityPeer, SteamNetworkingErrMsg& errMsg) = 0;

	virtual void Poll() = 0;

	/// Disconnect from the server and close down our polling thread.
	virtual void Release() = 0;
};

enum class EConnectionType
{
	Unknown = -1,
	BuiltIn_ValveSockets = 0,
	MiddlewarePluginGeneric = 1
};

class NetworkMesh;
class PlayerConnection
{
public:
 	PlayerConnection()
 	{
		m_ConnectionType = EConnectionType::Unknown;
        m_hSteamConnection = k_HSteamNetConnection_Invalid;
        m_strMiddlewareID = std::string("NOT SET");
 	}

	PlayerConnection(int64_t userID, HSteamNetConnection hSteamConnection);
	PlayerConnection(int64_t userID, const char* szMiddlewareID);

	EConnectionState GetState() const { return m_State; }

	int SendGamePacket(void* pBuffer, uint32_t totalDataSize);
	bool LogInvalidDue();	///< true about every 5 s while the connection stays invalid, the rest of its lines stay out of the log
	int64_t m_nextInvalidLogMs = 0;

	void SendACPacket(const void* pData, uint32_t dataLen);

	void TickProbe(int64_t nowMs);
	void HandleProbe(const uint8_t* payload, size_t len, int64_t arrivalMs);
	void ResetProbe();
	static int64_t GetArrivalMs(const SteamNetworkingMessage_t* msg);	///< transport receive time in steady_clock ms
	ConnectionStats m_probeStats;

	void Close();

	bool IsIPV4();
	bool IsDirect()
	{
		std::string strConnectionType = GetConnectionType();
		return strConnectionType.find("Relayed") == std::string::npos;
	}

	bool IsValid() const
	{
		return m_State != EConnectionState::NOT_CONNECTED && 
		       m_State != EConnectionState::CONNECTION_FAILED && 
		       m_State != EConnectionState::CONNECTION_DISCONNECTED;
	}


	int Recv(SteamNetworkingMessage_t** pMsg, int maxMessages = 255);

	// the p75 probe round trip of the stats window, -1 with too few samples: a spike or a lossy spell must not set the start run ahead
	int GetSeedLatency(int minSamples = k_seedMinSamples) const
	{
		if (m_probeStats.getSampleCount() < minSamples)
		{
			return -1;
		}
		return static_cast<int>(m_probeStats.getLatencyPercentile(k_seedPercentile) + 0.5f);
	}
	static constexpr int k_seedMinSamples = 10;	// the probes a lobby round trip, a jitter or a rating needs, 2.5 s at the lobby interval
	int GetMatchRatingMinSamples() const;	///< Half the probes the stats window holds at the match interval, one lost probe must not drop the probe p75.
	static constexpr int k_seedPercentile = 75;
	float GetSustainedLossPercent(int windowMs);	///< The worse direction of the packet feedback loss from at least 3 reports, -1 if unknown.

	std::string GetStats();

	std::string GetConnectionType();

	// A placeholder without a transport counts as a plugin connection while the service puts every pair on the plugin.
	bool UsesPluginTransport() const;

	void UpdateState(EConnectionState newState, NetworkMesh* pOwningMesh);
	void SetDisconnected(bool bWasError, NetworkMesh* pOwningMesh, bool bIsRetrying);
	
	int64_t m_userID = -1;
	EConnectionType m_ConnectionType = EConnectionType::Unknown;

	EConnectionState m_State = EConnectionState::NOT_CONNECTED;
	
	int m_SignallingAttempts = 0;
	bool m_retryTimeout = false; // keeps the extended timeouts when signalling restarts

	// when signalling for this connection started, for connect-time logging
	int64_t m_connectStartedMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();

	// The attempt of this pair in this lobby for the connection report, 0 when signalling did not create this connection.
	int m_reportAttempt = 0;
	// The step of the connection order that the hub named for this attempt, absent without the order.
	GenOnlineRealtime::ConnectionStep m_step;
	GenOnlineRealtime::StepAttemptWatch m_stepWatch;
	// The state changes of this attempt for the connection report.
	GenOnlineRealtime::ConnectionTimeline m_timeline;
	
	int GetLatency();
	PacketFeedback m_feedback;
	size_t ConsumeEnvelope(const uint8_t* data, size_t len);	///< envelope size, 0 if malformed
	int64_t m_lastPacketMs = 0;	///< steady_clock ms of the last enveloped packet, 0 before the first
	int SendEnveloped(ENetworkChannel channel, const uint8_t* payload, size_t len, int sendFlags);	///< returns an EResult
	int SendFramed(const uint8_t* data, size_t len, int sendFlags);	///< Sends a packet that starts with its channel byte over the transport of this connection, returns an EResult.
	bool CanSend() const;	///< True when the transport of this connection can take a packet.
	bool DispatchControlFrame(ENetworkChannel channel, const uint8_t* payload, size_t len, int64_t arrivalMs);	///< Handles the anticheat, keys, start and ping channels, false for the others.
	void DispatchLiteFrame(const uint8_t* data, size_t len, int64_t arrivalMs);	///< Handles a packet that arrives before the game transport exists, game packets are dropped.
	bool GetOutgoingLoss(int windowMs, PacketFeedback::Summary& summary);	///< the local packets to the peer, false without feedback
	bool GetIncomingLoss(int windowMs, PacketFeedback::Summary& summary);	///< the packets of the peer to this client

	void HandleKeyMessage(const uint8_t* data, size_t len);	///< A match key announcement arrived on this connection.

	int GetJitter();
	int ComputeConnectionRating();	///< 1..5 bars, -1 while it is not known yet, cached for 250 ms.
	int UpdateConnectionRating();
	int64_t m_nextRatingMs = 0;
	int m_ratingResult = -1;

	std::chrono::steady_clock::time_point m_connectedSinceTime = (std::chrono::steady_clock::time_point::min)();
	ConnectionRating::State m_rating;

	// Only set for Steam connections
	HSteamNetConnection m_hSteamConnection = k_HSteamNetConnection_Invalid;

	// Only set for MW connections
	std::string m_strMiddlewareID = std::string("NOT SET");

	void LiteUpdateForAC();

private:
	static constexpr size_t k_probeRingSize = 64;
	static constexpr uint16_t k_noProbeSeq = 0xFFFF;

	struct OutstandingProbe
	{
		uint16_t seq = k_noProbeSeq;	// k_noProbeSeq marks a free slot
		int64_t sendTimeMs = 0;
	};

	OutstandingProbe m_probeRing[k_probeRingSize];	// indexed by seq % k_probeRingSize
	uint16_t m_nextProbeSeq = 0;
	uint16_t m_lastPeerSeq = k_noProbeSeq;	// last probe received from the peer
	int64_t m_lastPeerSeqRecvMs = 0;
	int64_t m_nextProbeMs = 0;
};

struct LobbyMemberEntry;

struct QueuedGamePacket
{
	CBitStream* m_bs = nullptr;
	int64_t m_userID = -1;
};

// Owns the process-wide GameNetworkingSockets library lifetime.
class NetworkMeshLibrary
{
public:
	// Inits once with userID's identity; stays up until Shutdown (a new login always follows a full teardown).
	// Returns false on failure; caller must not create a listen socket/connection in that case.
	static bool EnsureInitialized(int64_t userID);

	// Tears the library down. Safe to call when not initialized.
	static void Shutdown();

	static bool IsInitialized() { return s_bInitialized; }

	// Drives SteamNetworkingSockets()->RunCallbacks(), independent of NetworkMesh lifetime.
	static void Tick();

private:
	static bool s_bInitialized;
};

class NetworkMesh
{
public:
	NetworkMesh();

	~NetworkMesh()
	{
		Disconnect();

		if (m_pSignaling != nullptr)
		{
			delete m_pSignaling;
			m_pSignaling = nullptr;
		}
	}

	void Flush();

	void UpdateConnectivity(PlayerConnection* connection);

	MatchKeys m_matchKeys;

	std::function<void(int64_t, std::wstring, PlayerConnection*)> m_cbOnConnected = nullptr;
	void RegisterForConnectionEvents(std::function<void(int64_t, std::wstring, PlayerConnection*)> cb)
	{
		m_cbOnConnected = cb;
	}

	void DeregisterForConnectionEvents()
	{
		m_cbOnConnected = nullptr;
	}

	bool BeginLobbyKeys();	///< Makes this client's key, call when it joins or creates a lobby.
	void TickLobbyKeys(int64_t nowMs);	///< Announces the key to the peers that lack it and tells them which keys this client holds.
	bool BeginMatchKeys();	///< Binds the keys to the match that is starting, false when a key of the roster is missing.
	void EndMatchKeys();	///< Unbinds from the match, the lobby keys stay.
	void OnKeyAnnouncement(int64_t connectionUserID, const uint8_t* data, size_t len);

	struct LobbyStartBlocker
	{
		int64_t userID;
		bool notConnected;	///< Else the connection is up but the keys are not exchanged with everyone yet.
	};
	void GetLobbyStartBlockers(std::vector<LobbyStartBlocker>& blockers);
	const MatchKeys& GetMatchKeys() const { return m_matchKeys; }
	MatchKeys& GetMatchKeys() { return m_matchKeys; }

	// the highest p75 probe round trip of any connection over the probe stats window, 0 if none has enough samples
	int getSeedProbeLatency()
	{
		int highestLatency = 0;

		for (auto& kvPair : m_mapConnections)
		{
			const int seed = kvPair.second.GetSeedLatency();
			if (seed > highestLatency)
			{
				highestLatency = seed;
			}
		}

		return highestLatency;
	}

	// Start run ahead: players send lobby round trips to the router, which sends the run ahead of frame 1 to all.
	void BeginStartRunAhead(int routerSlot);	///< Call after the network parsed the user list.
	void OnStartRunAheadMessage(int64_t connectionUserID, const uint8_t* data, size_t len);
	bool BeginSyncedStart(int stage);	///< Call when the local part of the stage is done, false if there is nobody to start with.
	bool SyncedStartDone(int stage);	///< Polled while waiting: true once every player is ready and the common leave time came, or on timeout.

	int SendGamePacket(void* pBuffer, uint32_t totalDataSize, int64_t userID);

	// Sends the anti-cheat message over the pair connection, or holds it until the pair connects.
	void SendACPacket(uint32_t userID, const void* pData, uint32_t dataLen);
	// Sends the held anti-cheat messages of the connection in order, call when the pair connects.
	void SendHeldACMessages(PlayerConnection& connection);
	void ClearHeldACMessages(int64_t userID);

	// Takes up to maxPackets pending plugin packets and hands each to handler with the connection of its sender and its receive time.
	// A packet whose sender has no plugin connection is dropped. Returns the number of packets handed to handler.
	using PluginPacketHandler = std::function<void(PlayerConnection& connection, const uint8_t* data, uint32_t len, int64_t arrivalMs)>;
	int ReceivePluginPackets(int maxPackets, const PluginPacketHandler& handler);

	void ApplyConnectionTimeouts(HSteamNetConnection connection, int64_t userID);
	// Applies the ICE settings of the step of the pair to an incoming connection before it is accepted.
	void ApplyConnectionStep(HSteamNetConnection connection, int64_t userID);
	void StartConnectionSignalling(const char* szMiddlewareID, int64_t remoteUserID, uint16_t preferredPort, const GenOnlineRealtime::ConnectionStep& step = GenOnlineRealtime::ConnectionStep());

	// True unless the plugin carries every pair, which is the case when the service turns the plugin transport on and no step arrived.
	bool UsesGameNetworkingSockets() const;
	// Ends the open attempt of a timed step, reports it failed when bReport is set and asks the hub for the next step then.
	void EndStepAttempt(PlayerConnection& connection, const char* szReason, bool bReport);

	// A joiner gets its TURN credentials after its mesh exists; signalling waits for them
	void AwaitTurnCredentials();
	void SetTurnCredentials(const std::string& strUsername, const std::string& strToken);

	void DisconnectUser(int64_t remoteUserID);
	void Disconnect();

	void Tick();

	// false if construction failed; callers must not use a mesh that failed to initialize.
	bool IsInitialized() const { return m_bInitialized; }

	HSteamListenSocket GetListenSocketHandle() const { return m_hListenSock; }

	std::map<int64_t, PlayerConnection>& GetAllConnections()
	{
		return m_mapConnections;
	}

	// Thread-safe: may be invoked from anticheat plugin threads; applied on the main thread in Tick
	void UpdateConnectionStateForUser(int64_t userID, EConnectionState newState)
	{
		std::lock_guard<std::mutex> lock(m_pendingStateUpdatesMutex);
		m_vecPendingStateUpdates.emplace_back(userID, newState);
	}

	// drops a peer that left for good so nothing keeps polling it
	void RemoveConnection(int64_t userID);

	// Resets the connection to the user for a manual retry and creates it when missing.
	void PrepareManualRetry(int64_t userID, int64_t nowMs);

	PlayerConnection* GetConnectionForUser(int64_t user_id)
	{
		if (m_mapConnections.contains(user_id))
		{
			return &m_mapConnections[user_id];
		}

		return nullptr;
	}


private:
	bool m_bInitialized = false;

	std::map<int64_t, PlayerConnection> m_mapConnections;
	mutable std::recursive_mutex m_mapConnectionsMutex;  // Synchronizes access to m_mapConnections
	std::map<int64_t, int> m_reportAttempts;	///< Per peer, the connections signalling created in this lobby. Written under m_mapConnectionsMutex on the main thread.
	GenOnlineRealtime::AnticheatHoldQueue m_heldACMessages;	///< Per peer, the anti-cheat messages that wait for the pair to connect. Guarded by m_mapConnectionsMutex, it outlives connection restarts.

	std::mutex m_pendingStateUpdatesMutex;
	std::vector<std::pair<int64_t, EConnectionState>> m_vecPendingStateUpdates;

	ISignalingClient* m_pSignaling = nullptr;

	HSteamListenSocket m_hListenSock = k_HSteamListenSocket_Invalid;

	bool m_bDisconnected = false;

	bool m_bPairSteps = false;	///< A StartSignalling of this mesh named a step of the connection order.
	bool m_bUsedPluginTransport = false;	///< A pair of this mesh used the plugin transport.
	bool CreateListenSocket();
	void DropParkedSignalling(int64_t remoteUserID);
	void DropPendingStateUpdates(int64_t userID);

	struct KeySync
	{
		int64_t nextAnnounceMs = 0;
		int64_t nextStatusMs = 0;
		std::vector<uint8_t> lastStatus;
	};
	std::map<int64_t, KeySync> m_keySync;	///< Per peer, when the key and the held keys were last sent.

	struct StartRunAheadReport
	{
		uint64_t matchID = 0;
		std::vector<std::pair<int64_t, int>> rtts;	///< user and p75 round trip in ms of each connection of the reporter
		bool directSend = false;	///< the reporter sends its commands directly to every peer, else through the router
	};
	std::map<int64_t, StartRunAheadReport> m_startReports;	///< by reporter, kept until a match with another id begins
	uint64_t m_startMatchID = 0;
	bool m_startActive = false;		///< BeginStartRunAhead ran for m_startMatchID
	bool m_startIsRouter = false;
	bool m_startDecided = false;	///< the router sent its decision, or a peer applied the router's
	int64_t m_startBeginMs = 0;
	int64_t m_startRouterUserID = -1;
	std::vector<int64_t> m_startPlayers;	///< user ids of the other human players of the match
	int64_t m_startLocalUserID = -1;
	struct StartDecision
	{
		uint64_t matchID = 0;
		int runAhead = 0;
		int maxRtt = 0;
		int pairs = 0;
	};
	std::map<int64_t, StartDecision> m_startDecisions;	///< by sender, a decision can come before this client began, only the router's counts
	bool StartReportsComplete() const;
	bool IsStartPlayer(int64_t userID) const;
	bool IsStartPlayerLost(int64_t userID, int64_t nowMs);	///< No usable connection to the user for START_LOST_GRACE_MS
	std::map<int64_t, int64_t> m_startLostSinceMs;	///< by user, when its connection was first seen unusable
	void PruneLostStartPlayers(int64_t nowMs);	///< The router stops waiting for the reports of players that left
	void FallBackToRetailStart();	///< The router left before it decided, every client that has no decision starts at the retail run ahead
	void SanitizeStartReport(int64_t reporter, StartRunAheadReport& report) const;	///< keeps the entries that name a start player, clamps their round trips
	void TickStartRunAhead(int64_t nowMs);
	void DecideStartRunAhead();
	void ApplyStartDecision();
	void SendStartMessage(int64_t userID, const std::vector<uint8_t>& payload);
	// the stages of the synced start: 0 on the load screen, 1 when all the local setup is done
	enum { SYNC_STAGES = 2 };
	struct StartReady
	{
		uint64_t matchID = 0;
		bool direct = false;	///< the sender's direct path to every peer is up, or it waited long enough for it
	};
	struct SyncStage
	{
		std::map<int64_t, StartReady> ready;	///< by sender, can come before this client is ready
		uint64_t goMatchID = 0;	///< the router's go, valid for m_startMatchID only
		int goDelayMs = 0;
		int64_t goReceivedMs = 0;
		int64_t goFromUserID = -1;	///< a go before the router is known is kept only if the router sent it
		bool hasGo = false;
		bool active = false;
		bool readySent = false;
		int64_t beginMs = 0;
		int64_t allInMs = 0;	///< when the last ready came in, 0 while one is missing
		int64_t leaveAtMs = 0;	///< the common leave time once known, 0 before
	};
	SyncStage m_sync[SYNC_STAGES];
	void SendSyncReady(int stage, int64_t nowMs, bool direct);
	int CountSyncMissing(int stage, int64_t nowMs, int& total);	///< start players still to be heard from, players that left do not count
	void FinishSyncedStart(int stage, const char* szReason, int64_t nowMs);

	std::string m_strTurnUsername;
	std::string m_strTurnToken;
	std::string m_strTurnUsernameString;
	std::string m_strTurnTokenString;
	std::string m_strTurnServerList;

	struct PendingSignalling
	{
		std::string strMiddlewareID;
		int64_t remoteUserID;
		uint16_t preferredPort;
		GenOnlineRealtime::ConnectionStep step;
	};
	bool m_bAwaitingTurnCredentials = false;
	std::vector<PendingSignalling> m_vecSignallingAwaitingTurn;

	// k_nSteamNetworkingConfig_P2P_Transport_ICE_Enable_* for this lobby's connections.
	int m_iceEnable = 0;
	int m_iceImplementation = 2;
	int m_reconnectTimeoutMs = MeshConnectionTimeoutPolicy::ReconnectTimeoutMs;
};
