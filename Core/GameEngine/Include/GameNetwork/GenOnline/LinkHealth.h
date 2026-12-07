#pragma once

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

// The overall connection health of the players of a setup lobby: the local summary of every peer link that goes to the service,
// and the health per player that comes back. The bands of Bars match the scoring of the service.
namespace GenOnlineLinkHealth
{
	enum { REPORT_INTERVAL_MS = 15000 };
	enum { BARS_DISCONNECTED = 0, BARS_BEST = 5 };

	/// 0 for a link that is not connected, else 1..5 from the worst of round trip, loss and jitter.
	int Bars(const GenOnlineRealtime::LinkReport& link);

	/// A negative loss or jitter is unknown and is left out. The transport is the wire name "direct", "relay" or "turn".
	GenOnlineRealtime::LinkReport MakeReport(int64_t peer, int rttMs, float lossPercent, int jitterMs, const char* transport, bool connected);

	/// A direct route is direct, a relayed route of a plugin transport is the relay of its provider, a relayed GNS route goes through TURN.
	const char* WireTransport(bool relayed, bool pluginTransport);

	/// Decides when a summary goes out: when a link changes its bars, and every report interval otherwise.
	class Reporter
	{
	public:
		bool Due(const std::vector<GenOnlineRealtime::LinkReport>& links, int64_t nowMs);
		void Reset();

	private:
		std::map<int64_t, int> m_bars;
		int64_t m_lastSendMs = -1;
	};

	/// The latest health of the lobby the client is in.
	class Board
	{
	public:
		void Apply(const GenOnlineRealtime::LobbyHealthEvent& event);
		void Clear();
		/// Null when the lobby has not sent health for the player, so the caller falls back to its own link.
		const GenOnlineRealtime::PlayerHealth* Find(int64_t lobbyId, int64_t userId) const;

	private:
		int64_t m_lobbyId = -1;
		std::map<int64_t, GenOnlineRealtime::PlayerHealth> m_players;
	};

	Board& TheBoard();

	/// One link as the card words it, such as "45 ms, direct" or "180 ms, relayed, 3% loss".
	std::wstring LinkText(bool connected, int rttMs, int lossPercent, const std::string& transport);

	/// The measurement of the viewer to the shown player, from the viewer's own mesh.
	struct OwnLink
	{
		bool known = false;
		bool connected = false;
		int rttMs = 0;
		int lossPercent = -1;
		std::string transport;
		/// The bars of the link as Bars rates it.
		int bars = 0;
	};

	/// The tooltip of the disabled start button, such as "Waiting for Delta" or "Waiting for Delta, Echo". Empty without names.
	std::wstring WaitingForText(const std::vector<std::wstring>& names);

	/// One link of the connection card, such as "You to Alpha" with "45 ms, direct". Bars is -1 while the link is measured.
	struct CardLine
	{
		std::wstring label;
		std::wstring value;
		int bars = -1;
	};

	/// Line 1 is the link of the viewer to the player, then the links of the player to the others. The own slot lists its links as the links of the viewer.
	std::vector<CardLine> CardLines(const GenOnlineRealtime::PlayerHealth& health, int64_t viewerId, const std::wstring& playerName,
		const OwnLink& own, const std::function<std::wstring(int64_t)>& nameOf);
}
