#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#if defined(_WIN32) || defined(__APPLE__)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <winsock.h>
#endif

#include "GameNetwork/GenOnline/GenOnlineRegionPing.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameLogic/GameLogic.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

#if defined(_WIN32)
#pragma comment(lib, "ws2_32.lib")
#endif

using namespace GenOnlineRealtime;

namespace GenOnlineRegionPing
{

namespace
{

struct Measurement
{
	std::vector<PingBeacon> beacons;
	std::atomic<bool> bCancel{ false };
	std::atomic<bool> bDone{ false };
	// Written by the worker before bDone is set.
	LatencyMap result;
};

struct Target
{
	sockaddr_in address = {};
	bool bResolved = false;
	std::vector<int> samples;
};

std::vector<PingBeacon> s_beacons;
bool s_bReadyPending = false;
int64_t s_lastMeasureMs = -1;
LatencyMap s_lastSent;
std::shared_ptr<Measurement> s_pRunning;

int64_t NowMs()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool IsMatchRunning()
{
	return TheGameLogic != nullptr && ((TheGameLogic->isInGame() && !TheGameLogic->isInShellGame()) || TheGameLogic->isLoadingMap());
}

// shortcut: IPv4 only, add an IPv6 socket when a beacon has no A record.
void Measure(const std::shared_ptr<Measurement>& pMeasurement)
{
	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
	{
		pMeasurement->bDone = true;
		return;
	}

	std::vector<Target> targets(pMeasurement->beacons.size());
	for (size_t i = 0; i < targets.size() && !pMeasurement->bCancel; ++i)
	{
		addrinfo hints = {};
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_DGRAM;
		addrinfo* pResult = nullptr;
		const std::string port = std::to_string(pMeasurement->beacons[i].port);
		if (getaddrinfo(pMeasurement->beacons[i].host.c_str(), port.c_str(), &hints, &pResult) == 0 && pResult != nullptr)
		{
			targets[i].address = *(const sockaddr_in*)pResult->ai_addr;
			targets[i].bResolved = true;
		}
		if (pResult != nullptr)
			freeaddrinfo(pResult);
	}

	SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock != INVALID_SOCKET)
	{
		u_long nonBlocking = 1;
		ioctlsocket(sock, FIONBIO, &nonBlocking);

		const size_t count = targets.size();
		// The sequence is round * count + target index.
		std::vector<int64_t> sentAt(PINGS_PER_REGION * count, -1);
		const int64_t start = NowMs();
		const int64_t deadline = start + (int64_t)(PINGS_PER_REGION - 1) * PING_SPACING_MS + REPLY_TIMEOUT_MS;
		int round = 0;
		while (!pMeasurement->bCancel)
		{
			int64_t now = NowMs();
			if (now >= deadline)
				break;
			if (round < PINGS_PER_REGION && now >= start + (int64_t)round * PING_SPACING_MS)
			{
				for (size_t i = 0; i < count; ++i)
				{
					if (!targets[i].bResolved)
						continue;
					const uint32_t sequence = (uint32_t)(round * count + i);
					const std::string payload = Payload(sequence);
					sentAt[sequence] = NowMs();
					sendto(sock, payload.data(), (int)payload.size(), 0, (const sockaddr*)&targets[i].address, sizeof(targets[i].address));
				}
				++round;
			}

			const int64_t nextEvent = round < PINGS_PER_REGION ? (std::min)(deadline, start + (int64_t)round * PING_SPACING_MS) : deadline;
			// A short wait keeps a cancel quick.
			const int64_t waitMs = (std::max)((int64_t)0, (std::min)(nextEvent - NowMs(), (int64_t)50));
			fd_set readable;
			FD_ZERO(&readable);
			FD_SET(sock, &readable);
#if defined(_WIN32)
			timeval timeout = { 0, (long)(waitMs * 1000) };
			if (select(0, &readable, nullptr, nullptr, &timeout) <= 0)
				continue;
#else
			// POSIX select checks the descriptors below its first argument.
			timeval timeout = { 0, (suseconds_t)(waitMs * 1000) };
			if (select(sock + 1, &readable, nullptr, nullptr, &timeout) <= 0)
				continue;
#endif

			char buffer[64];
			sockaddr_in from = {};
#if defined(_WIN32)
			int fromLength = sizeof(from);
#else
			socklen_t fromLength = sizeof(from);
#endif
			int received;
			while ((received = recvfrom(sock, buffer, sizeof(buffer), 0, (sockaddr*)&from, &fromLength)) > 0)
			{
				now = NowMs();
				uint32_t sequence = 0;
				if (ParsePayload(buffer, (size_t)received, sequence) && sequence < sentAt.size() && sentAt[sequence] >= 0)
				{
					Target& target = targets[sequence % count];
					if (from.sin_addr.s_addr == target.address.sin_addr.s_addr && from.sin_port == target.address.sin_port
						&& now - sentAt[sequence] <= REPLY_TIMEOUT_MS)
					{
						target.samples.push_back((int)(std::max)((int64_t)1, now - sentAt[sequence]));
						// A duplicated reply counts once.
						sentAt[sequence] = -1;
					}
				}
				fromLength = sizeof(from);
			}
		}
		closesocket(sock);
	}
	WSACleanup();

	for (size_t i = 0; i < targets.size(); ++i)
	{
		const int median = Median(targets[i].samples);
		if (median >= 0)
			pMeasurement->result[pMeasurement->beacons[i].region] = median;
	}
	pMeasurement->bDone = true;
}

void Report(const LatencyMap& measured)
{
	ReportRegionLatencyRequest request;
	for (const auto& entry : measured)
	{
		RegionLatency latency;
		latency.region = entry.first;
		latency.rtt_ms = entry.second;
		request.regions.push_back(latency);
	}
	InvokeRealtimeHub(request, [measured](const InvokeOutcome& outcome)
		{
			if (outcome.Succeeded())
			{
				s_lastSent = measured;
				return;
			}
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[RegionPing] Report failed: %s", outcome.delivered ? outcome.result.code.value_or("unknown").c_str() : outcome.transportError.c_str());
		});
}

} // namespace

void OnReady(const std::vector<PingBeacon>& beacons)
{
	s_beacons = ValidBeacons(beacons);
	if (s_beacons.size() != beacons.size())
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[RegionPing] Dropped %d invalid beacons", (int)(beacons.size() - s_beacons.size()));
	}
	s_bReadyPending = !s_beacons.empty();
	// A new service session holds no measurement yet.
	s_lastSent.clear();
}

void Tick()
{
	const bool bMatchRunning = IsMatchRunning();
	if (s_pRunning != nullptr)
	{
		if (bMatchRunning)
		{
			s_pRunning->bCancel = true;
		}
		if (!s_pRunning->bDone)
			return;
		const bool bCancelled = s_pRunning->bCancel;
		const LatencyMap measured = s_pRunning->result;
		s_pRunning.reset();
		if (bCancelled)
		{
			s_bReadyPending = true;
			return;
		}
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[RegionPing] %d of %d regions answered", (int)measured.size(), (int)s_beacons.size());
		if (ShouldReport(s_lastSent, measured))
		{
			Report(measured);
		}
		return;
	}

	if (s_beacons.empty())
		return;
	const int64_t now = NowMs();
	if (!IsMeasurementDue(s_bReadyPending, now, s_lastMeasureMs, bMatchRunning))
		return;
	std::shared_ptr<WebSocket> pWS = GenOnlineServicesManager::GetWebSocket();
	if (pWS == nullptr || !pWS->IsHubReady())
		return;

	s_bReadyPending = false;
	s_lastMeasureMs = now;
	s_pRunning = std::make_shared<Measurement>();
	s_pRunning->beacons = s_beacons;
	// The worker owns its share of the measurement, so a shutdown never waits for DNS.
	std::thread(Measure, s_pRunning).detach();
}

void Shutdown()
{
	if (s_pRunning != nullptr)
	{
		s_pRunning->bCancel = true;
		s_pRunning.reset();
	}
	s_beacons.clear();
	s_bReadyPending = false;
	s_lastMeasureMs = -1;
	s_lastSent.clear();
}

} // namespace GenOnlineRegionPing
