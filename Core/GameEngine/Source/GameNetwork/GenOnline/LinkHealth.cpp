#include "GameNetwork/GenOnline/LinkHealth.h"

#include <algorithm>
#include <cmath>

namespace GenOnlineLinkHealth
{
	static const double RTT_LIMITS_MS[4] = { 150, 225, 300, 500 };
	static const double LOSS_LIMITS_PERCENT[4] = { 1, 3, 6, 20 };
	static const double JITTER_LIMITS_MS[4] = { 30, 60, 100, 200 };

	static int Band(double value, const double (&limits)[4])
	{
		for (int i = 0; i < 4; ++i)
		{
			if (value <= limits[i])
			{
				return BARS_BEST - i;
			}
		}
		return 1;
	}

	int Bars(const GenOnlineRealtime::LinkReport& link)
	{
		if (!link.connected)
		{
			return BARS_DISCONNECTED;
		}
		int bars = Band(link.rtt_ms, RTT_LIMITS_MS);
		if (link.loss_percent.has_value())
		{
			bars = (std::min)(bars, Band(*link.loss_percent, LOSS_LIMITS_PERCENT));
		}
		if (link.jitter_ms.has_value())
		{
			bars = (std::min)(bars, Band(*link.jitter_ms, JITTER_LIMITS_MS));
		}
		return bars;
	}

	GenOnlineRealtime::LinkReport MakeReport(int64_t peer, int rttMs, float lossPercent, int jitterMs, const char* transport, bool connected)
	{
		GenOnlineRealtime::LinkReport report;
		report.user_id = peer;
		report.rtt_ms = (std::max)(rttMs, 0);
		if (lossPercent >= 0.0f)
		{
			report.loss_percent = static_cast<double>((std::min)(lossPercent, 100.0f));
		}
		if (jitterMs >= 0)
		{
			report.jitter_ms = jitterMs;
		}
		report.transport = transport;
		report.connected = connected;
		return report;
	}

	const char* WireTransport(bool relayed, bool pluginTransport)
	{
		if (!relayed)
		{
			return "direct";
		}
		return pluginTransport ? "relay" : "turn";
	}

	bool Reporter::Due(const std::vector<GenOnlineRealtime::LinkReport>& links, int64_t nowMs)
	{
		if (links.empty())
		{
			return false;
		}

		std::map<int64_t, int> bars;
		for (const GenOnlineRealtime::LinkReport& link : links)
		{
			bars[link.user_id] = Bars(link);
		}

		if (bars == m_bars && m_lastSendMs >= 0 && nowMs - m_lastSendMs < REPORT_INTERVAL_MS)
		{
			return false;
		}
		m_bars = bars;
		m_lastSendMs = nowMs;
		return true;
	}

	void Reporter::Reset()
	{
		m_bars.clear();
		m_lastSendMs = -1;
	}

	void Board::Apply(const GenOnlineRealtime::LobbyHealthEvent& event)
	{
		m_lobbyId = event.lobby_id;
		m_players.clear();
		for (const GenOnlineRealtime::PlayerHealth& player : event.players)
		{
			m_players[player.user_id] = player;
		}
	}

	void Board::Clear()
	{
		m_lobbyId = -1;
		m_players.clear();
	}

	const GenOnlineRealtime::PlayerHealth* Board::Find(int64_t lobbyId, int64_t userId) const
	{
		if (lobbyId != m_lobbyId)
		{
			return nullptr;
		}
		const auto it = m_players.find(userId);
		return it == m_players.end() ? nullptr : &it->second;
	}

	Board& TheBoard()
	{
		static Board board;
		return board;
	}

	static std::wstring Route(const std::string& transport)
	{
		return transport == "direct" ? L"direct" : L"relayed";
	}

	static std::wstring Loss(int lossPercent)
	{
		return lossPercent >= 1 ? L", " + std::to_wstring(lossPercent) + L"% loss" : std::wstring();
	}

	std::wstring LinkText(bool connected, int rttMs, int lossPercent, const std::string& transport)
	{
		if (!connected)
		{
			return L"Not connected";
		}
		return std::to_wstring(rttMs) + L" ms, " + Route(transport) + Loss(lossPercent);
	}

	std::wstring WaitingForText(const std::vector<std::wstring>& names)
	{
		std::wstring text;
		for (const std::wstring& name : names)
		{
			text += text.empty() ? L"Waiting for " : L", ";
			text += name;
		}
		return text;
	}

	std::vector<CardLine> CardLines(const GenOnlineRealtime::PlayerHealth& health, int64_t viewerId, const std::wstring& playerName,
		const OwnLink& own, const std::function<std::wstring(int64_t)>& nameOf)
	{
		std::vector<CardLine> lines;
		const bool viewerIsPlayer = health.user_id == viewerId;
		if (!viewerIsPlayer)
		{
			CardLine line;
			line.label = L"You to " + playerName;
			if (own.known)
			{
				line.value = LinkText(own.connected, own.rttMs, own.lossPercent, own.transport);
				line.bars = own.connected ? own.bars : BARS_DISCONNECTED;
			}
			else
			{
				line.value = L"Measuring";
			}
			lines.push_back(line);
		}
		for (const GenOnlineRealtime::PlayerLink& link : health.links)
		{
			if (link.user_id == viewerId)
			{
				continue;
			}
			CardLine line;
			line.label = (viewerIsPlayer ? std::wstring(L"You") : playerName) + L" to " + nameOf(link.user_id);
			const int loss = link.loss_percent.has_value() ? static_cast<int>(std::lround(*link.loss_percent)) : -1;
			line.value = LinkText(link.connected, link.rtt_ms, loss, link.transport);
			line.bars = link.connected ? link.bars : BARS_DISCONNECTED;
			lines.push_back(line);
		}
		return lines;
	}
}
