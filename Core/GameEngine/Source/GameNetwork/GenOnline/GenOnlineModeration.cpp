#include "GameNetwork/GenOnline/GenOnlineModeration.h"

#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineLobbyInterface.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineRoomsInterface.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GameSpy/MainMenuUtils.h"
#include "GameNetwork/GenOnline/GenOnlineMainMenuUtils.h"
#include "GameClient/GUICallbacks.h"
#include "GameClient/GenOnlineMenus.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeNoticeText.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/GenOnlineGame.h"
#include "GameNetwork/LANAPICallbacks.h"

#include <chrono>
#include <map>
#include <stdexcept>
#include <windows.h>
#include <shellapi.h>

namespace
{
	enum class EModerationDialogContext
	{
		LOGIN,
		ACTIVE_SESSION
	};

	void LeaveLoginScreen()
	{
		TheShell->pop();
	}

	void OpenDiscord()
	{
		ShellExecuteA(nullptr, "open", "https://discord.generals.online", nullptr, nullptr, SW_SHOWNORMAL);
	}

	void OpenDiscordFromLogin()
	{
		OpenDiscord();
		LeaveLoginScreen();
	}

	std::wstring GetNormalizedReason(const std::string& reason)
	{
		try
		{
			return NormalizeSingleLineText(from_utf8(reason));
		}
		catch (const std::range_error&)
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[MODERATION]: Ignoring an invalid UTF-8 reason");
			return std::wstring();
		}
	}

	void AppendReason(std::wstring& message, const std::string& reason)
	{
		const std::wstring normalizedReason = GetNormalizedReason(reason);
		if (!normalizedReason.empty())
		{
			message += L"\n\nReason: ";
			message += normalizedReason;
		}
	}

	void ShowModerationDialog(
		UnicodeString title,
		std::wstring message,
		const std::string& reason,
		EModerationDialogContext context)
	{
		AppendReason(message, reason);
		message += L"\n\nVisit Discord for more information or support.";

		GameWinMsgBoxFunc discordCallback = OpenDiscord;
		GameWinMsgBoxFunc closeCallback = nullptr;
		if (context == EModerationDialogContext::LOGIN)
		{
			discordCallback = OpenDiscordFromLogin;
			closeCallback = LeaveLoginScreen;
		}

		GSMessageBoxOkCancelWithLabels(
			title,
			UnicodeString(message.c_str()),
			UnicodeString(L"Discord"),
			UnicodeString(L"Close"),
			discordCallback,
			closeCallback);
	}

	void ShowBanDialog(const OnlineBanDetails& ban, EModerationDialogContext context)
	{
		ShowModerationDialog(
			UnicodeString(L"Banned"),
			from_utf8(GenOnlineRealtime::BanDialogText(ban.expiresAt, ban.bKnown, GenOnlineLocalTimeText)),
			ban.reason,
			context);
	}
}

void ShowLoginBanDialog(const OnlineBanDetails& ban)
{
	// GenOnline @feature arcticdolphin 09/11/2026 The ban notice ends a sign-in in the dialog, which closes first, so its buttons then have no screen to leave.
	if (GOSignInDialogIsOpen())
	{
		GenOnlineCancelPatchCheckCallbackAndReopenDropdown();
		ShowBanDialog(ban, EModerationDialogContext::ACTIVE_SESSION);
		return;
	}

	ShowBanDialog(ban, EModerationDialogContext::LOGIN);
}

void ShowChatRateLimitNotice(const std::string& reason, const std::string& scopeType)
{
	using namespace std::chrono;

	const std::wstring normalizedReason = GetNormalizedReason(reason);
	if (normalizedReason.empty())
	{
		return;
	}

	using NoticeKey = std::pair<std::string, std::wstring>;
	static std::map<NoticeKey, steady_clock::time_point> lastNotices;

	const auto now = steady_clock::now();
	const auto window = seconds(9);
	for (auto it = lastNotices.begin(); it != lastNotices.end();)
	{
		if (now - it->second >= window)
		{
			it = lastNotices.erase(it);
		}
		else
		{
			++it;
		}
	}

	const NoticeKey key(scopeType, normalizedReason);
	if (lastNotices.find(key) != lastNotices.end())
	{
		return;
	}
	lastNotices[key] = now;

	UnicodeString message(normalizedReason.c_str());
	const Color color = DetermineSystemNoticeColor(true, false);
	if (scopeType == "lobby")
	{
		GenOnlineLobbyInterface* lobbyInterface =
			GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
		if (lobbyInterface != nullptr && lobbyInterface->m_OnChatCallback != nullptr)
		{
			lobbyInterface->m_OnChatCallback(message, color);
		}
		return;
	}

	GenOnlineRoomsInterface* roomsInterface =
		GenOnlineServicesManager::GetInterface<GenOnlineRoomsInterface>();
	if (roomsInterface != nullptr && roomsInterface->m_OnChatCallback != nullptr)
	{
		roomsInterface->m_OnChatCallback(message, color);
	}
}

void HandleModerationBan(const OnlineBanDetails& ban)
{
	GenOnlineServicesManager* manager = GenOnlineServicesManager::GetInstance();
	if (manager == nullptr || IsModerationTeardownReason(manager->GetTeardownReason()))
	{
		return;
	}
	manager->SetPendingFullTeardown(EGOTearDownReason::MODERATION_BAN);
	ShowBanDialog(ban, EModerationDialogContext::ACTIVE_SESSION);
}

void HandleModerationKick(const std::string& reason)
{
	GenOnlineServicesManager* manager = GenOnlineServicesManager::GetInstance();
	if (manager == nullptr || IsModerationTeardownReason(manager->GetTeardownReason()))
	{
		return;
	}
	manager->SetPendingFullTeardown(EGOTearDownReason::MODERATION_KICK);
	ShowModerationDialog(
		UnicodeString(L"Kicked"),
		from_utf8(GenOnlineRealtime::KickDialogText()),
		reason,
		EModerationDialogContext::ACTIVE_SESSION);
}

namespace
{
	GenOnlineRealtime::ChatMute s_ownChatMute;
	GenOnlineRealtime::ChatMuteList s_memberChatMutes;
	GenOnlineRealtime::MatchReportLedger s_matchReports;
	GenOnlineRealtime::MatchChatMirrorLimit s_mirrorLimit;

	int64_t UtcNowMs()
	{
		using namespace std::chrono;
		return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
	}
}

void RefreshOwnChatMute()
{
	GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const int64_t requestedUserID = pAuth != nullptr ? pAuth->GetUserID() : -1;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, GenOnlineRealtime::RestMePath(), std::string(), [requestedUserID](const GenOnlineRealtime::RestOutcome& outcome)
		{
			// A sign-out or another sign-in while the call ran must not leave the mute of the earlier user behind.
			GenOnlineAuthInterface* pCurrentAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
			if (requestedUserID <= 0 || pCurrentAuth == nullptr || pCurrentAuth->GetUserID() != requestedUserID)
			{
				return;
			}
			GenOnlineRealtime::MeChatMuteResponse me;
			if (!outcome.Data(me))
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[MODERATION]: The chat mute could not be read, status %d", outcome.status);
				return;
			}
			s_ownChatMute = GenOnlineRealtime::ChatMuteFromField(me.muted_until);
		});
}

void ApplyModerationNoticeToChatMute(const GenOnlineRealtime::ModerationNoticeEvent& notice)
{
	s_ownChatMute = GenOnlineRealtime::OwnChatMuteAfterNotice(s_ownChatMute, notice);
}

void SetMemberChatMute(int64_t userID, const std::optional<std::string>& mutedUntil)
{
	s_memberChatMutes.Set(userID, GenOnlineRealtime::ChatMuteFromField(mutedUntil));
}

void ClearChatMutes()
{
	s_ownChatMute = GenOnlineRealtime::ChatMute();
	s_memberChatMutes.Clear();
}

bool IsOnlineMatch()
{
	return TheGameLogic != nullptr && TheGameLogic->getGameMode() == GAME_INTERNET && TheGenOnlineGame != nullptr;
}

std::wstring OwnMatchChatBlockedText()
{
	if (!GenOnlineRealtime::BlocksOwnMatchChat(IsOnlineMatch(), s_ownChatMute, UtcNowMs()))
	{
		return std::wstring();
	}
	return from_utf8(GenOnlineRealtime::MutedSendText(s_ownChatMute, GenOnlineLocalTimeText));
}

bool DropsIncomingMatchChatFromSlot(int slot, bool bFromLocalPlayer)
{
	const bool bOnline = IsOnlineMatch();
	const int64_t senderUserID = bOnline ? TheGenOnlineGame->getUserOfSlot(slot) : -1;
	return GenOnlineRealtime::DropsIncomingMatchChat(bOnline, bFromLocalPlayer, senderUserID, s_memberChatMutes, UtcNowMs());
}

void MirrorMatchChatLine(const std::wstring& text, GenOnlineRealtime::MatchChatScope scope, int playerMask)
{
	if (!IsOnlineMatch())
	{
		return;
	}
	GenOnlineLobbyInterface* pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	const uint64_t matchID = pLobby != nullptr ? pLobby->GetCurrentMatchID() : 0;
	if (matchID == 0)
	{
		return;
	}
	std::vector<int64_t> slotUserIDs;
	for (Int slot = 0; slot < MAX_SLOTS; ++slot)
	{
		slotUserIDs.push_back(TheGenOnlineGame->getUserOfSlot(slot));
	}
	GenOnlineRealtime::MatchChatBody body;
	if (!GenOnlineRealtime::BuildMatchChatBody(scope, to_utf8(text), playerMask, slotUserIDs, TheGenOnlineGame->getLocalSlotNum(), body))
	{
		return;
	}
	const GenOnlineRealtime::MirrorAdmission admission = s_mirrorLimit.Admit(UtcNowMs());
	if (admission != GenOnlineRealtime::MirrorAdmission::Allowed)
	{
		if (admission == GenOnlineRealtime::MirrorAdmission::StartsDropping)
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[MODERATION]: In-game chat mirror over 20 lines per 10 seconds, dropping lines until it recovers");
		}
		return;
	}
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestMatchChatPath((int64_t)matchID), nlohmann::json(body).dump(), [](const GenOnlineRealtime::RestOutcome& outcome)
		{
			if (!outcome.Succeeded())
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[MODERATION]: In-game chat mirror dropped: %s", GenOnlineRealtime::MatchChatFailureText(outcome).c_str());
			}
		});
}

namespace
{
	int64_t CurrentMatchID()
	{
		GenOnlineLobbyInterface* pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
		return pLobby != nullptr ? (int64_t)pLobby->GetCurrentMatchID() : 0;
	}

	void ShowMatchLine(const std::wstring& text)
	{
		if (TheInGameUI != nullptr)
		{
			TheInGameUI->message(L"%ls", text.c_str());
		}
	}
}

bool ShowsMatchReportForSlot(int slot)
{
	const bool bOnline = IsOnlineMatch();
	const GameSlot* pSlot = bOnline ? TheGenOnlineGame->getConstSlot(slot) : nullptr;
	if (pSlot == nullptr)
	{
		return false;
	}
	const int64_t userID = TheGenOnlineGame->getUserOfSlot(slot);
	const bool bReplay = TheGameLogic != nullptr && TheGameLogic->isInReplayGame();
	return GenOnlineRealtime::ShowsMatchReport(bOnline, bReplay, pSlot->isHuman(), slot == TheGenOnlineGame->getLocalSlotNum(), userID, s_matchReports.Has(CurrentMatchID(), userID));
}

void ReportMatchPlayer(int slot, int categoryIndex)
{
	if (!ShowsMatchReportForSlot(slot))
	{
		return;
	}
	const int64_t matchID = CurrentMatchID();
	const int64_t userID = TheGenOnlineGame->getUserOfSlot(slot);
	GenOnlineRealtime::ReportBody body;
	if (!GenOnlineRealtime::BuildMatchReportBody(userID, categoryIndex, matchID, body) || !s_matchReports.Claim(matchID, userID))
	{
		return;
	}
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestReportsPath(), nlohmann::json(body).dump(), [matchID, userID](const GenOnlineRealtime::RestOutcome& outcome)
		{
			if (!GenOnlineRealtime::KeepsMatchReportClaim(outcome))
			{
				s_matchReports.Release(matchID, userID);
			}
			ShowMatchLine(outcome.Succeeded() ? from_utf8(GenOnlineRealtime::MatchReportSentText()) : GenOnlineRealtimeBridge::FailureText(outcome));
			// The Report control hides for a reported player and comes back after a failure.
			GenOnlineRefreshDiplomacyReport();
		});
}
