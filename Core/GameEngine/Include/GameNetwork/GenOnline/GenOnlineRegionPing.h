#pragma once

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <vector>

// Measures the round trip to the UDP echo beacons that the service names in Ready and reports it with ReportRegionLatency.
namespace GenOnlineRegionPing
{
	constexpr int MAX_BEACONS = 20;
	constexpr int PINGS_PER_REGION = 5;
	// A beacon accepts at most 3 packets per second from one sender.
	constexpr int PING_SPACING_MS = 400;
	constexpr int REPLY_TIMEOUT_MS = 1500;
	constexpr int64_t MEASURE_INTERVAL_MS = 15 * 60 * 1000;
	constexpr size_t MIN_REPORT_REGIONS = 2;
	constexpr int REPORT_CHANGE_MS = 10;
	constexpr const char* PAYLOAD_PREFIX = "GenOnlinePing ";

	typedef std::map<std::string, int> LatencyMap;

	// The same rules the service applies to its beacon configuration.
	inline std::vector<GenOnlineRealtime::PingBeacon> ValidBeacons(const std::vector<GenOnlineRealtime::PingBeacon>& beacons)
	{
		static const std::regex region("^[a-z]{2}(-[a-z]+)+-[0-9]$");
		std::vector<GenOnlineRealtime::PingBeacon> valid;
		std::set<std::string> regions;
		for (const GenOnlineRealtime::PingBeacon& beacon : beacons)
		{
			if (valid.size() >= (size_t)MAX_BEACONS)
				break;
			const bool bHost = !beacon.host.empty() && beacon.host.size() <= 253
				&& std::all_of(beacon.host.begin(), beacon.host.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'; });
			if (beacon.region.size() > 32 || !std::regex_match(beacon.region, region) || !bHost || beacon.port < 1 || beacon.port > 65535)
				continue;
			if (regions.insert(beacon.region).second)
				valid.push_back(beacon);
		}
		return valid;
	}

	// Returns -1 without samples.
	inline int Median(std::vector<int> samples)
	{
		if (samples.empty())
			return -1;
		std::sort(samples.begin(), samples.end());
		const size_t middle = samples.size() / 2;
		if (samples.size() % 2 != 0)
			return samples[middle];
		return (samples[middle - 1] + samples[middle] + 1) / 2;
	}

	inline bool ShouldReport(const LatencyMap& lastSent, const LatencyMap& measured)
	{
		if (measured.size() < MIN_REPORT_REGIONS)
			return false;
		if (measured.size() != lastSent.size())
			return true;
		for (const auto& entry : measured)
		{
			auto sent = lastSent.find(entry.first);
			if (sent == lastSent.end() || std::abs(sent->second - entry.second) > REPORT_CHANGE_MS)
				return true;
		}
		return false;
	}

	// bReadyPending is set by every Ready, lastMeasureMs is -1 before the first measurement.
	inline bool IsMeasurementDue(bool bReadyPending, int64_t nowMs, int64_t lastMeasureMs, bool bMatchRunning)
	{
		if (bMatchRunning)
			return false;
		return bReadyPending || (lastMeasureMs >= 0 && nowMs - lastMeasureMs >= MEASURE_INTERVAL_MS);
	}

	inline std::string Payload(uint32_t sequence)
	{
		return PAYLOAD_PREFIX + std::to_string(sequence);
	}

	inline bool ParsePayload(const char* data, size_t length, uint32_t& sequence)
	{
		const std::string prefix = PAYLOAD_PREFIX;
		if (length <= prefix.size() || length > prefix.size() + 10 || std::string(data, prefix.size()) != prefix)
			return false;
		uint64_t value = 0;
		for (size_t i = prefix.size(); i < length; ++i)
		{
			if (data[i] < '0' || data[i] > '9')
				return false;
			value = value * 10 + (uint64_t)(data[i] - '0');
		}
		if (value > UINT32_MAX)
			return false;
		sequence = (uint32_t)value;
		return true;
	}

	// Takes the beacons of a Ready and schedules a measurement.
	void OnReady(const std::vector<GenOnlineRealtime::PingBeacon>& beacons);

	// Starts a due measurement on a worker thread and reports a finished one. Runs on every services tick.
	void Tick();

	void Shutdown();
}
