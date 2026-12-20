#include "GameNetwork/GenOnline/json.hpp"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlinePresence.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeNameTag.h"
#include "GameNetwork/GenOnline/GenOnlineModeration.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/RankPointValue.h"
#include "../GenOnlineInit.h"
#include "../HTTP/HTTPManager.h"
#include "GameClient/GameText.h"
#include "GameClient/GenOnlineChatWrap.h"
#include "GameClient/GenOnlineDockChat.h"
#include "GameClient/GenOnlineMenus.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameLogic/VictoryConditions.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameClient/MetaEvent.h"

GenOnlineSocialInterface::GenOnlineSocialInterface()
{

}

GenOnlineSocialInterface::~GenOnlineSocialInterface()
{

}

void GenOnlineSocialInterface::GetFriendsList(bool bUseCache, std::function<void()> cb)
{
	// The hub keeps the cache current, so there is nothing to fetch.
	if (cb != nullptr)
	{
		cb();
	}
}

void GenOnlineSocialInterface::GetBlockList(std::function<void(BlockedResult blockResult)> cb)
{
	BlockedResult blockedResult;
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		for (const auto& entry : m_mapBlocked)
		{
			blockedResult.vecBlocked.push_back(entry.second);
		}
	}
	if (cb != nullptr)
	{
		cb(blockedResult);
	}
}

void GenOnlineSocialInterface::AddFriend(int64_t target_user_id)
{
	GenOnlineRealtime::FriendRequestBody body;
	body.user_id = target_user_id;
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestFriendRequestsPath(), nlohmann::json(body).dump(), [target_user_id](GenOnlineSocialInterface* pThis)
		{
			FriendsEntry entry;
			entry.user_id = target_user_id;
			entry.display_name = pThis->FindDisplayName(target_user_id);
			std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
			// A request to a player who asked first makes both friends, the hub then sends FriendRequestAccepted.
			if (!pThis->m_mapFriends.contains(target_user_id) && !pThis->m_mapPendingRequests.contains(target_user_id))
			{
				pThis->m_mapSentRequests.insert_or_assign(target_user_id, entry);
			}
		});
}

void GenOnlineSocialInterface::CancelSentRequest(int64_t target_user_id)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestFriendRequestPath(target_user_id), std::string(), [target_user_id](GenOnlineSocialInterface* pThis)
		{
			std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
			pThis->m_mapSentRequests.erase(target_user_id);
		});
}

void GenOnlineSocialInterface::RemoveFriend(int64_t target_user_id)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestFriendPath(target_user_id), std::string(), [target_user_id](GenOnlineSocialInterface* pThis)
		{
			std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
			pThis->m_mapFriends.erase(target_user_id);
		});
}

void GenOnlineSocialInterface::IgnoreUser(int64_t target_user_id)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Put, GenOnlineRealtime::RestBlockPath(target_user_id), std::string(), [target_user_id](GenOnlineSocialInterface* pThis)
		{
			FriendsEntry entry;
			entry.user_id = target_user_id;
			entry.display_name = pThis->FindDisplayName(target_user_id);
			entry.online = false;
			std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
			pThis->m_mapFriends.erase(target_user_id);
			pThis->m_mapPendingRequests.erase(target_user_id);
			pThis->m_mapSentRequests.erase(target_user_id);
			pThis->m_mapBlocked.insert_or_assign(target_user_id, entry);
		});
}

void GenOnlineSocialInterface::UnignoreUser(int64_t target_user_id)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestBlockPath(target_user_id), std::string(), [target_user_id](GenOnlineSocialInterface* pThis)
		{
			std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
			pThis->m_mapBlocked.erase(target_user_id);
		});
}

void GenOnlineSocialInterface::AcceptPendingRequest(int64_t target_user_id)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestFriendRequestAcceptPath(target_user_id), std::string(), [target_user_id](GenOnlineSocialInterface* pThis)
		{
			// The FriendPresence of the new friend usually arrived before this answer and is kept on the request.
			std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
			GenOnlineRealtime::MoveAcceptedRequest(pThis->m_mapFriends, pThis->m_mapPendingRequests, target_user_id);
			pThis->NoteNewFriendConversation(target_user_id);
		},
		[target_user_id](GenOnlineSocialInterface* pThis, const GenOnlineRealtime::RestOutcome& outcome)
		{
			if (GenOnlineRealtime::IsMissingFriendRequest(outcome))
			{
				std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
				pThis->m_mapPendingRequests.erase(target_user_id);
			}
		});
	if (m_numTotalNotifications > 0) --m_numTotalNotifications;
	TriggerCallback_OnNumberGlobalNotificationsChanged();
}

void GenOnlineSocialInterface::RejectPendingRequest(int64_t target_user_id)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestFriendRequestPath(target_user_id), std::string(), [target_user_id](GenOnlineSocialInterface* pThis)
		{
			std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
			pThis->m_mapPendingRequests.erase(target_user_id);
		},
		[target_user_id](GenOnlineSocialInterface* pThis, const GenOnlineRealtime::RestOutcome& outcome)
		{
			if (GenOnlineRealtime::IsMissingFriendRequest(outcome))
			{
				std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
				pThis->m_mapPendingRequests.erase(target_user_id);
			}
		});
	if (m_numTotalNotifications > 0) --m_numTotalNotifications;
	TriggerCallback_OnNumberGlobalNotificationsChanged();
}

void GenOnlineSocialInterface::OnChatMessage(int64_t source_user_id, int64_t target_user_id, UnicodeString unicodeStr)
{
	// also cache it incase UI isnt visible
	GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (pAuthInterface != nullptr)
	{
		int64_t user_id_to_store = -1;

		// was it me chatting?
		if (pAuthInterface->GetUserID() == source_user_id)
		{
			// cache under target user
			user_id_to_store = target_user_id;
		}
		else
		{
			// cache under source user
			user_id_to_store = source_user_id;
		}

		GetConversation(user_id_to_store).AddNote(std::wstring(unicodeStr.str()));
		OnConversationLine(user_id_to_store, pAuthInterface->GetUserID() == source_user_id, 0, unicodeStr);
	}
}

GenOnlineRealtime::DirectConversation& GenOnlineSocialInterface::GetConversation(int64_t peer_user_id)
{
	auto it = m_mapCachedMessages.find(peer_user_id);
	if (it == m_mapCachedMessages.end())
	{
		it = m_mapCachedMessages.emplace(peer_user_id, GenOnlineRealtime::DirectConversation(GenOnlineRealtime::ConversationChannel(peer_user_id))).first;
	}
	return it->second;
}

void GenOnlineSocialInterface::OnConversationNote(int64_t conversationKey, const UnicodeString& unicodeStr)
{
	GetConversation(conversationKey).AddNote(std::wstring(unicodeStr.str()));
	OnConversationLine(conversationKey, true, 0, unicodeStr);
}

static bool ConversationNotificationsEnabled()
{
	if (TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress())
	{
		return GenOnlineServicesManager::Settings.Social_Notifications_FriendComesOnline_Gameplay();
	}
	return GenOnlineServicesManager::Settings.Social_Notifications_FriendComesOnline_Menus();
}

// The notification box timer only runs in the menus, so a line during a match or replay shows in the message area.
static bool ShowsInGameMessageLines()
{
	return TheGameLogic != nullptr && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame();
}

void GenOnlineSocialInterface::OnConversationLine(int64_t user_id_to_store, bool bFromMe, uint32_t key, const UnicodeString& unicodeStr)
{
	m_lastConversationPeer = user_id_to_store;
	if (!bFromMe)
	{
		m_lastIncomingPeer = user_id_to_store;
	}
	// only if I am not the sender and overlay isnt active
	if (!bFromMe && !m_bOverlayActive)
	{
		if (m_unreadConversations.AddUnread(user_id_to_store))
		{
			++m_numTotalNotifications; // only increase this if we dont already have unread messages from the person
			TriggerCallback_OnNumberGlobalNotificationsChanged();
		}
		// show popup for incoming message
		if (ConversationNotificationsEnabled() && !NotificationsMuted())
		{
#if defined(GENONLINE)
			if (ShowsInGameMessageLines())
			{
				RGBColor violet;
				violet.setFromInt(0xB2B7FF);
				// Key 0 marks a local note such as a lobby invite, which has no author to name.
				TheInGameUI->messageColor(true, &violet, UnicodeString(key != 0 ? L"From %ls" : L"%ls"), unicodeStr.str());
			}
			else
			{
				// A notification button centres its text, and centred text draws span markers as glyphs.
				GenOnlineShowCommunicatorNotice(user_id_to_store, GenOnlineStripSpans(unicodeStr));
			}
#else
			GenOnlineShowNotificationBox(AsciiString::TheEmptyString, unicodeStr);
#endif
		}
	}
	if (m_cbOnChatMessage != nullptr)
	{
		m_cbOnChatMessage(user_id_to_store, key, unicodeStr);
	}
	if (m_cbDockChatMessage != nullptr)
	{
		m_cbDockChatMessage(user_id_to_store, key, unicodeStr);
	}
}

void GenOnlineSocialInterface::OnOnlineStatusChanged(std::string strDisplayName, bool bOnline)
{
	bool bShowNotification = false;
	if (bOnline)
	{
		if (TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress())
		{
			bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_FriendComesOnline_Gameplay();
		}
		else
		{
			bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_FriendComesOnline_Menus();
		}
	}
	else
	{
        if (TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress())
        {
            bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_FriendGoesOffline_Gameplay();
        }
        else
        {
            bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_FriendGoesOffline_Menus();
        }
	}

	// TODO_SOCIAL: Update communicator if its active
	if (bShowNotification && !NotificationsMuted())
	{
		GenOnlineShowNotificationBox(AsciiString(strDisplayName.c_str()), bOnline ? TheGameText->fetch("Buddy:OnlineNotification") : UnicodeString(L"%hs went offline"));
	}
}

bool GenOnlineSocialInterface::NotificationsMuted()
{
	return GenOnlineServicesManager::Settings.Social_PresenceStatus() == "do_not_disturb";
}

void GenOnlineSocialInterface::SendLocalPresenceStatus()
{
	GenOnlineRealtime::SetPresenceStatusRequest request;
	request.status = GenOnlinePresence::EffectiveStatus(GenOnlineServicesManager::Settings.Social_PresenceStatus(), m_bAutoAway);
	InvokeRealtimeHub(request, nullptr);
}

void GenOnlineSocialInterface::TickAutoAway()
{
#if !defined(_WIN32) && !defined(__APPLE__)
	// Read the idle time from the SDL input events for auto away on POSIX.
	return;
#else
	LASTINPUTINFO lastInput = { sizeof(LASTINPUTINFO), 0 };
	if (!GetLastInputInfo(&lastInput))
	{
		return;
	}
	const bool bAway = GetTickCount() - lastInput.dwTime >= GenOnlinePresence::AUTO_AWAY_MS;
	if (bAway == m_bAutoAway)
	{
		return;
	}
	m_bAutoAway = bAway;
	if (GenOnlineServicesManager::Settings.Social_PresenceStatus() == "online")
	{
		SendLocalPresenceStatus();
	}
#endif
}

void GenOnlineSocialInterface::SetLocalPresenceStatus(const std::string& status)
{
	GenOnlineServicesManager::Settings.Social_SetPresenceStatus(status);
	SendLocalPresenceStatus();
}

void GenOnlineSocialInterface::OnFriendRequestAccepted(std::string strDisplayName)
{
	bool bShowNotification = true;
    if (TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress())
    {
        bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_PlayerAcceptsRequest_Gameplay();
    }
    else
    {
        bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_PlayerAcceptsRequest_Menus();
    }

	if (bShowNotification && !NotificationsMuted())
	{
		GenOnlineShowNotificationBox(AsciiString(strDisplayName.c_str()), UnicodeString(L"%hs accepted your friend request."));
	}
}

bool GenOnlineSocialInterface::IsUserIgnored(int64_t target_user_id)
{
	const std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
	return m_mapBlocked.contains(target_user_id);
}
bool GenOnlineSocialInterface::IsUserFriend(int64_t target_user_id)
{
	const std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
	return m_mapFriends.contains(target_user_id);
}
bool GenOnlineSocialInterface::IsUserPendingRequest(int64_t target_user_id)
{
	std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
    return m_mapPendingRequests.contains(target_user_id);
}

void GenOnlineSocialInterface::RegisterForRealtimeServiceUpdates()
{
	m_bOverlayActive = true;
}

void GenOnlineSocialInterface::DeregisterForRealtimeServiceUpdates()
{
	m_bOverlayActive = false;
}

void GenOnlineSocialInterface::InvokeCallback_NewFriendRequest(std::string strDisplayName)
{
	// only if overlay isnt active
	if (!m_bOverlayActive)
	{
        ++m_numTotalNotifications;
        TriggerCallback_OnNumberGlobalNotificationsChanged();
	}

	if (m_cbOnNewFriendRequest != nullptr)
	{
		m_cbOnNewFriendRequest(strDisplayName);
	}

    bool bShowNotification = true;
    if (TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress())
    {
        bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_PlayerSendsRequest_Gameplay();
    }
    else
    {
        bShowNotification = GenOnlineServicesManager::Settings.Social_Notifications_PlayerSendsRequest_Menus();
    }

	if (bShowNotification && !NotificationsMuted())
	{
		GenOnlineShowNotificationBox(AsciiString(strDisplayName.c_str()), TheGameText->FETCH_OR_SUBSTITUTE("Buddy:GOAddNotification", L"Friend request from %hs"));
	}
}

void GenOnlineSocialInterface::CommitLobbyPlayerListToRecentlyPlayedWithList()
{
    GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
    int64_t user_id = pAuthInterface != nullptr ? pAuthInterface->GetUserID() : -1;

    m_mapRecentlyPlayedWith.clear();

	RecentMatch match;
	GenOnlineLobbyInterface* pLobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	if (pLobby != nullptr && pLobby->IsInLobby())
	{
		match.map_name = pLobby->GetCurrentLobby().map_name;
		match.max_players = pLobby->GetCurrentLobby().max_players;
	}
	match.ended_at = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	Player* pLocalPlayer = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
	if (TheVictoryConditions != nullptr && pLocalPlayer != nullptr)
	{
		match.result = TheVictoryConditions->hasAchievedVictory(pLocalPlayer) ? 1 : TheVictoryConditions->hasBeenDefeated(pLocalPlayer) ? -1 : 0;
	}
	GenOnlineGameSlot* pLocalSlot = nullptr;

        if (TheGenOnlineGame != nullptr)
        {
            for (Int i = 0; i < MAX_SLOTS; ++i)
            {
                GenOnlineGameSlot* slot = TheGenOnlineGame->getGameSpySlot(i);
                if (slot != nullptr && slot->isHuman() && slot->m_userID == user_id)
                {
                    pLocalSlot = slot;
                }
            }
            for (Int i = 0; i < MAX_SLOTS; ++i)
            {
                GenOnlineGameSlot* slot = TheGenOnlineGame->getGameSpySlot(i);
                if (slot && slot->isHuman())
                {
                    int64_t profileID = slot->m_userID;

                    // dont allow self
                    if (profileID != user_id)
                    {
                        // A player without a team plays against everyone.
                        RecentMatchPlayer player;
                        player.user_id = profileID;
                        player.display_name = to_utf8(slot->getName().str());
                        player.ally = pLocalSlot != nullptr && slot->getTeamNumber() >= 0 && slot->getTeamNumber() == pLocalSlot->getTeamNumber();
                        match.players.push_back(player);

                        // dont show if already friends
                        if (!IsUserFriend(profileID))
                        {
                            FriendsEntry newEntry;
                            newEntry.user_id = profileID;
                            newEntry.display_name = to_utf8(slot->getName().str());
                            m_mapRecentlyPlayedWith.emplace(profileID, newEntry);
                        }
                    }
                }
            }
        }

	m_RecentlyPlayedWithTimestamp = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();

	if (!match.players.empty())
	{
		m_recentMatches.push_front(match);
		if (m_recentMatches.size() > RECENT_MATCHES_KEPT)
		{
			m_recentMatches.pop_back();
		}
	}
}


// The communicator read the cache before the service answered, so its lists are drawn again.
static void RefreshCommunicator()
{
	extern void GenOnlineUpdateBuddyInfo(bool bIsAutoRefresh, bool bUseCache);
	extern void GenOnlineRefreshIgnoreList();
	GenOnlineUpdateBuddyInfo(true, true);
	GenOnlineRefreshIgnoreList();
}

void GenOnlineSocialInterface::CallSocialRest(GenOnlineRealtimeBridge::RestMethod method, const std::string& path, const std::string& body, std::function<void(GenOnlineSocialInterface* pThis)> onSuccess,
	std::function<void(GenOnlineSocialInterface* pThis, const GenOnlineRealtime::RestOutcome& outcome)> onFailure)
{
	GenOnlineRealtimeBridge::CallRest(method, path, body, [onSuccess, onFailure](const GenOnlineRealtime::RestOutcome& outcome)
		{
			GenOnlineSocialInterface* pThis = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
			if (pThis == nullptr)
			{
				return;
			}
			if (!outcome.Succeeded())
			{
				if (onFailure)
				{
					onFailure(pThis, outcome);
					RefreshCommunicator();
				}
				GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(GenOnlineRealtimeBridge::FailureText(outcome).c_str()));
				return;
			}
			if (onSuccess)
			{
				onSuccess(pThis);
			}
			RefreshCommunicator();
		});
}

// The tip names the keys the communicator commands are bound to, so a key changed in CommandMap.ini shows as bound.
static UnicodeString CommunicatorKeyText(GameMessage::Type meta)
{
	if (TheMetaMap == nullptr)
		return UnicodeString::TheEmptyString;
	for (const MetaMapRec *rec = TheMetaMap->getFirstMetaMapRec(); rec != nullptr; rec = rec->m_next)
	{
		if (rec->m_meta != meta || rec->m_key == MK_NONE)
			continue;
		for (const LookupListRec *keyName = KeyNames; keyName->name != nullptr; ++keyName)
		{
			if (keyName->value != rec->m_key)
				continue;
			AsciiString name(keyName->name);
			if (name.startsWith("KEY_"))
				name = AsciiString(name.str() + 4);
			// Letters after the first stay capitals only in a function key such as F10.
			AsciiString pretty;
			for (Int i = 0; i < name.getLength(); ++i)
			{
				const char c = name.getCharAt(i);
				pretty.concat(i > 0 && name.getCharAt(0) != 'F' ? (char)tolower(c) : c);
			}
			AsciiString text;
			if (rec->m_modState & CTRL)
				text.concat("Ctrl+");
			if (rec->m_modState & ALT)
				text.concat("Alt+");
			if (rec->m_modState & SHIFT)
				text.concat("Shift+");
			text.concat(pretty);
			UnicodeString result;
			result.translate(text);
			return result;
		}
	}
	return UnicodeString::TheEmptyString;
}

static FriendsEntry ToFriendsEntry(const GenOnlineRealtime::Member& member, bool bOnline)
{
	FriendsEntry entry;
	entry.user_id = member.id;
	entry.display_name = member.name;
	entry.online = bOnline;
	GenOnlineRealtimeBridge::RememberMember(member);
	return entry;
}

std::string GenOnlineSocialInterface::FindDisplayName(int64_t user_id)
{
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		for (const auto* pMap : { &m_mapFriends, &m_mapPendingRequests, &m_mapSentRequests, &m_mapBlocked })
		{
			auto it = pMap->find(user_id);
			if (it != pMap->end())
			{
				return it->second.display_name;
			}
		}
		for (const GenOnlineRealtime::Member& member : m_vecFoundPlayers)
		{
			if (member.id == user_id)
			{
				return member.name;
			}
		}
	}
	auto recent = m_mapRecentlyPlayedWith.find(user_id);
	if (recent != m_mapRecentlyPlayedWith.end())
	{
		return recent->second.display_name;
	}
	GenOnlineRoomsInterface* pRooms = GenOnlineServicesManager::GetInterface<GenOnlineRoomsInterface>();
	NetworkRoomMember* pMember = pRooms != nullptr ? pRooms->GetRoomMemberFromID(user_id) : nullptr;
	return pMember != nullptr ? pMember->display_name : std::string();
}

void GenOnlineSocialInterface::OnRealtimeFriends(const GenOnlineRealtime::FriendsEvent& event)
{
	int numOnline = 0;
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		m_mapFriends.clear();
		m_mapPendingRequests.clear();
		m_mapSentRequests.clear();
		m_mapBlocked.clear();
		for (const GenOnlineRealtime::FriendEntry& entry : event.friends)
		{
			FriendsEntry friendEntry = ToFriendsEntry(entry, entry.online);
			friendEntry.presence = GenOnlineRealtimeBridge::ActivityText(entry.activity);
			friendEntry.activity = entry.activity;
			friendEntry.status = entry.status.value_or("online");
			m_mapFriends.insert_or_assign(entry.id, friendEntry);
			numOnline += entry.online ? 1 : 0;
		}
		for (const GenOnlineRealtime::Member& member : event.incoming)
		{
			m_mapPendingRequests.insert_or_assign(member.id, ToFriendsEntry(member, false));
		}
		for (const GenOnlineRealtime::Member& member : event.outgoing)
		{
			m_mapSentRequests.insert_or_assign(member.id, ToFriendsEntry(member, false));
		}
		for (const GenOnlineRealtime::Member& member : event.blocked)
		{
			m_mapBlocked.insert_or_assign(member.id, ToFriendsEntry(member, false));
		}
	}

	// The Friends snapshot follows Ready on every connect, and the service forgets the status with the connection.
	SendLocalPresenceStatus();

	// The first snapshot after a login greets the player.
	if (m_bRealtimeWelcomePending)
	{
		m_bRealtimeWelcomePending = false;
		const int numPending = static_cast<int>(event.incoming.size());
		UnicodeString strText;
		const wchar_t *friends = numOnline == 1 ? L"friend" : L"friends";
		const wchar_t *requests = numPending == 1 ? L"friend request" : L"friend requests";
		if (numOnline > 0 && numPending > 0)
		{
			strText.format(L"%d %ls online and %d %ls waiting", numOnline, friends, numPending, requests);
		}
		else if (numOnline > 0)
		{
			strText.format(L"%d %ls online", numOnline, friends);
		}
		else if (numPending > 0)
		{
			strText.format(L"%d %ls waiting", numPending, requests);
		}
		else
		{
			const UnicodeString shellKey = CommunicatorKeyText(GameMessage::MSG_META_TOGGLE_COMMUNICATOR);
			const UnicodeString anyKey = CommunicatorKeyText(GameMessage::MSG_META_ALT_TOGGLE_COMMUNICATOR);
			if (!shellKey.isEmpty() && !anyKey.isEmpty() && shellKey.compare(anyKey) != 0)
				strText.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineCommunicatorKeysHint", L"Press %ls or %ls to bring up the communicator.").str(), shellKey.str(), anyKey.str());
			else if (!shellKey.isEmpty() || !anyKey.isEmpty())
				strText.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineCommunicatorKeyHint", L"Press %ls to bring up the communicator.").str(), (anyKey.isEmpty() ? shellKey : anyKey).str());
		}
		if (numPending > 0)
		{
			RegisterInitialPendingRequestsUponLogin(numPending);
		}
		if (!strText.isEmpty())
			GenOnlineShowNotificationBox(AsciiString::TheEmptyString, strText);
	}
	RefreshCommunicator();
}

void GenOnlineSocialInterface::OnRealtimeFriendRequestReceived(const GenOnlineRealtime::Member& from)
{
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		m_mapPendingRequests.insert_or_assign(from.id, ToFriendsEntry(from, false));
	}
	InvokeCallback_NewFriendRequest(from.name);
}

void GenOnlineSocialInterface::OnRealtimeFriendRequestAccepted(const GenOnlineRealtime::Member& by)
{
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		m_mapPendingRequests.erase(by.id);
		m_mapSentRequests.erase(by.id);
		m_mapFriends.insert_or_assign(by.id, ToFriendsEntry(by, true));
	}
	NoteNewFriendConversation(by.id);
	OnFriendRequestAccepted(by.name);
	RefreshCommunicator();
}

void GenOnlineSocialInterface::OnRealtimeFriendRemoved(int64_t user_id)
{
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		m_mapFriends.erase(user_id);
		m_mapPendingRequests.erase(user_id);
		m_mapSentRequests.erase(user_id);
	}
	// The service lists the conversation of a former friend no more.
	m_unreadConversations.Forget(user_id);
	m_conversationActivity.erase(user_id);
	RefreshCommunicator();
}

void GenOnlineSocialInterface::OnRealtimeFriendPresence(const GenOnlineRealtime::FriendPresenceEvent& event)
{
	const std::string strPresence = GenOnlineRealtimeBridge::ActivityText(event.activity);
	GenOnlineRealtime::FriendPresenceChange change;
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		change = GenOnlineRealtime::ApplyFriendPresence(m_mapFriends, m_mapPendingRequests, event, strPresence);
	}
	if (change.onlineChanged)
	{
		OnOnlineStatusChanged(change.displayName, event.online);
	}
	if (change.friendChanged)
	{
		RefreshCommunicator();
	}
}

void GenOnlineSocialInterface::OnRealtimeMemberUpdate(const GenOnlineRealtime::Member& member)
{
	bool bChanged = false;
	{
		std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
		for (auto* pMap : { &m_mapFriends, &m_mapPendingRequests, &m_mapBlocked })
		{
			GenOnlineRealtimeBridge::RememberMember(member);
			auto it = pMap->find(member.id);
			if (it != pMap->end() && it->second.display_name != member.name)
			{
				it->second.display_name = member.name;
				bChanged = true;
			}
		}
	}
	if (bChanged)
	{
		RefreshCommunicator();
	}
}

// A direct message is cached under the other player of the conversation, a group message under the key of its group.
// The channel dm:<id> names the other player, also for an own message sent from another connection.
void GenOnlineSocialInterface::OnRealtimeDirectMessage(const GenOnlineRealtime::ChatMessage& message)
{
	GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (pAuth == nullptr)
	{
		return;
	}
	const int64_t peerID = GenOnlineRealtime::ConversationKey(message.channel_id);
	if (peerID < 0)
	{
		return;
	}
	GenOnlineRealtime::DirectChatLine line;
	if (!GetConversation(peerID).AddLive(message, line))
	{
		return;
	}
	// a staff member who is no friend can write, and the communicator then lists the conversation
	m_unreadConversations.NoteConversation(peerID);
	std::string& newest = m_conversationActivity[peerID];
	if (message.created_at > newest)
	{
		newest = message.created_at;
	}
	GenOnlineRealtimeBridge::RememberMember(message.author);
	if (message.author.id == peerID && !message.author.name.empty())
	{
		m_mapConversationNames[peerID] = message.author.name;
	}
	const bool bFromMe = message.author.id == pAuth->GetUserID();
	// The notification box plays its own sound, so a mention it shows plays no second sound.
	const bool bNoticeSound = !bFromMe && !m_bOverlayActive && ConversationNotificationsEnabled() && !ShowsInGameMessageLines();
	OnConversationLine(peerID, bFromMe, line.key, GetChatLineText(line));
	if (!bNoticeSound && GenOnlineRealtime::MentionsUser(message, pAuth->GetUserID()))
	{
		GenOnlinePlayMentionSound();
	}
}

bool GenOnlineSocialInterface::CanChatWith(int64_t target_user_id)
{
	return GenOnlineRealtime::CanChatWith(IsUserFriend(target_user_id), GenOnlineRealtimeBridge::HasPermission(GenOnlineRealtime::PERMISSION_MESSAGE_ANYONE), m_unreadConversations.HasConversation(target_user_id));
}

std::vector<std::pair<int64_t, std::string>> GenOnlineSocialInterface::GetNonFriendConversations()
{
	std::vector<std::pair<int64_t, std::string>> conversations;
	for (int64_t peer : m_unreadConversations.Peers())
	{
		if (GenOnlineRealtime::IsGroupConversationKey(peer) || IsUserFriend(peer) || IsUserPendingRequest(peer))
		{
			continue;
		}
		auto it = m_mapConversationNames.find(peer);
		std::string name = it != m_mapConversationNames.end() ? it->second : FindDisplayName(peer);
		if (name.empty())
		{
			name = "Player " + std::to_string(peer);
		}
		conversations.emplace_back(peer, name);
	}
	return conversations;
}

std::vector<GenOnlineRealtime::ConversationEntry> GenOnlineSocialInterface::GetConversationList(bool matchInProgress, const std::vector<int64_t>& matchUserIds)
{
	GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineRealtime::ConversationInputs inputs;
	inputs.self = pAuth != nullptr ? pAuth->GetUserID() : -1;
	inputs.matchInProgress = matchInProgress;
	const std::unordered_map<int64_t, FriendsEntry> friends = GetCachedFriendsList();
	auto activityOf = [this](int64_t key)
	{
		auto it = m_conversationActivity.find(key);
		return it != m_conversationActivity.end() ? it->second : std::string();
	};
	for (int64_t peer : m_unreadConversations.Peers())
	{
		if (GenOnlineRealtime::IsGroupConversationKey(peer) || IsUserPendingRequest(peer))
		{
			continue;
		}
		GenOnlineRealtime::ConversationDmInput dm;
		dm.peer = peer;
		dm.unread = m_unreadConversations.Unread(peer);
		dm.lastActivity = activityOf(peer);
		auto friendEntry = friends.find(peer);
		if (friendEntry != friends.end())
		{
			dm.name = friendEntry->second.display_name;
			dm.online = friendEntry->second.online;
		}
		else
		{
			auto named = m_mapConversationNames.find(peer);
			dm.name = named != m_mapConversationNames.end() ? named->second : FindDisplayName(peer);
		}
		if (dm.name.empty())
		{
			dm.name = "Player " + std::to_string(peer);
		}
		inputs.dms.push_back(dm);
	}
	for (const auto& entry : m_groups)
	{
		GenOnlineRealtime::ConversationGroupInput group;
		group.group = entry.second;
		group.unread = m_unreadConversations.Unread(GenOnlineRealtime::GroupConversationKey(entry.first));
		group.lastActivity = activityOf(GenOnlineRealtime::GroupConversationKey(entry.first));
		inputs.groups.push_back(group);
	}
	return GenOnlineRealtime::BuildConversationList(inputs, matchUserIds);
}

void GenOnlineSocialInterface::FindPlayers(const std::string& strName)
{
	// The service searches names only, so a typed Name#tag searches the name and keeps the players with that tag.
	const GenOnlineRealtime::NameAndTag typed = GenOnlineRealtime::SplitNameTag(GenOnlineRealtime::PlayerSearchTerm(strName));
	const std::string term = GenOnlineRealtime::PlayerSearchTerm(typed.name);
	if (term.empty())
	{
		{
			std::scoped_lock<std::mutex> lock(m_friendsMapMutex);
			m_vecFoundPlayers.clear();
		}
		RefreshCommunicator();
		return;
	}
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, GenOnlineRealtime::RestPlayerSearchPath(term), std::string(), [typedTag = typed.tag](const GenOnlineRealtime::RestOutcome& outcome)
		{
			GenOnlineSocialInterface* pThis = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
			if (pThis == nullptr)
			{
				return;
			}
			GenOnlineRealtime::PlayerListResponse found;
			if (!outcome.Succeeded() || !outcome.Data(found))
			{
				GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(GenOnlineRealtimeBridge::FailureText(outcome).c_str()), false);
				return;
			}
			std::erase_if(found.players, [&typedTag](const GenOnlineRealtime::Member& player)
				{
					return !GenOnlineRealtime::MatchesTypedTag(player.tag, typedTag);
				});
			for (const GenOnlineRealtime::Member& player : found.players)
			{
				GenOnlineRealtimeBridge::RememberMember(player);
			}
			if (found.players.empty())
			{
				GenOnlineShowNotificationBox(AsciiString::TheEmptyString, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GONoPlayerFound", L"No player has a name that starts with that."));
			}
			{
				std::scoped_lock<std::mutex> lock(pThis->m_friendsMapMutex);
				pThis->m_vecFoundPlayers = found.players;
			}
			RefreshCommunicator();
		});
}

bool GenOnlineSocialInterface::GetLatestLobbyInvite(int64_t peer, GenOnlineRealtime::DirectChatLine& invite)
{
	auto it = m_mapCachedMessages.find(peer);
	if (it == m_mapCachedMessages.end())
	{
		return false;
	}
	const std::vector<GenOnlineRealtime::DirectChatLine>& lines = it->second.Lines();
	for (auto line = lines.rbegin(); line != lines.rend(); ++line)
	{
		if (line->inviteLobbyID != 0)
		{
			invite = *line;
			return true;
		}
	}
	return false;
}

void GenOnlineSocialInterface::MarkLobbyInviteActed(int64_t peer, int64_t lobbyID)
{
	auto it = m_mapCachedMessages.find(peer);
	if (it != m_mapCachedMessages.end())
	{
		it->second.MarkInviteActed(lobbyID);
	}
}

UnicodeString GenOnlineSocialInterface::GetChatLineText(const GenOnlineRealtime::DirectChatLine& line)
{
	if (line.IsNote())
	{
		return UnicodeString(line.note.c_str());
	}
	GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const bool bOwn = pAuth != nullptr && pAuth->GetUserID() == line.message.author.id;
	GenOnlineChatLineParts parts;
	GenOnlineRealtimeBridge::FillChatAuthor(parts, line.message.author, bOwn);
	parts.action = line.message.type == "action";
	parts.deleted = line.message.IsDeleted();
	parts.message = UnicodeString(from_utf8(FilterInboundText(line.message.content, line.message.author.id)).c_str());
	return GenOnlineChatLine(parts);
}

// Every connect sends the snapshot, so each conversation loads its history again when it is viewed.
void GenOnlineSocialInterface::OnRealtimeConversations(const GenOnlineRealtime::ConversationsEvent& event)
{
	const int numBecameUnread = m_unreadConversations.ApplySnapshot(event);
	std::string newestLine;
	int64_t newestPeer = -1;
	for (const GenOnlineRealtime::Conversation& conversation : event.conversations)
	{
		const int64_t peer = GenOnlineRealtime::DirectMessagePeer(conversation.channel_id);
		// The peer of the snapshot names the other user even when the last message is the local player's own.
		if (peer >= 0 && conversation.peer.has_value() && conversation.peer->id == peer && !conversation.peer->name.empty())
		{
			m_mapConversationNames[peer] = conversation.peer->name;
			GenOnlineRealtimeBridge::RememberMember(*conversation.peer);
		}
		else if (peer >= 0 && !conversation.last.isNull && conversation.last.value.author.id == peer && !conversation.last.value.author.name.empty())
		{
			m_mapConversationNames[peer] = conversation.last.value.author.name;
		}
		const int64_t key = GenOnlineRealtime::ConversationKey(conversation.channel_id);
		if (key >= 0 && !conversation.Activity().empty())
		{
			m_conversationActivity[key] = conversation.Activity();
		}
		// ISO 8601 UTC times of the service sort as text.
		if (peer >= 0 && !conversation.last.isNull && conversation.last.value.created_at > newestLine)
		{
			newestLine = conversation.last.value.created_at;
			newestPeer = peer;
		}
	}
	if (m_lastConversationPeer < 0)
	{
		m_lastConversationPeer = newestPeer;
	}
	for (auto& kvPair : m_mapCachedMessages)
	{
		kvPair.second.ForgetHistory();
	}
	if (numBecameUnread > 0)
	{
		m_numTotalNotifications += numBecameUnread;
		TriggerCallback_OnNumberGlobalNotificationsChanged();
	}
	ApplyGroupSnapshot(event);
	if (m_cbOnConversationReloaded != nullptr)
	{
		m_cbOnConversationReloaded(-1);
	}
	if (m_cbDockReloaded != nullptr)
	{
		m_cbDockReloaded(-1);
	}
	RefreshCommunicator();
}

void GenOnlineSocialInterface::OnRealtimeReadMarker(const GenOnlineRealtime::ReadMarkerEvent& event)
{
	if (m_unreadConversations.ApplyReadMarker(event))
	{
		RefreshCommunicator();
	}
}

void GenOnlineSocialInterface::OnRealtimeDirectMessageDelete(const GenOnlineRealtime::MessageDeleteEvent& event)
{
	const int64_t peerID = GenOnlineRealtime::ConversationKey(event.channel_id);
	auto it = m_mapCachedMessages.find(peerID);
	if (it == m_mapCachedMessages.end())
	{
		return;
	}
	const std::optional<GenOnlineRealtime::ChannelChatLine> shown = it->second.Remove(event.message_id);
	if (!shown.has_value())
	{
		return;
	}
	GenOnlineRealtime::DirectChatLine line;
	line.key = shown->key;
	line.message = shown->message;
	const UnicodeString text = GetChatLineText(line);
	if (m_cbOnChatLineReplaced != nullptr)
	{
		m_cbOnChatLineReplaced(peerID, line.key, text);
	}
	if (m_cbDockLineReplaced != nullptr)
	{
		m_cbDockLineReplaced(peerID, line.key, text);
	}
}

void GenOnlineSocialInterface::LoadOlderConversation(int64_t target_user_id)
{
	std::shared_ptr<WebSocket> pWS = GenOnlineServicesManager::GetWebSocket();
	auto it = m_mapCachedMessages.find(target_user_id);
	if (pWS == nullptr || it == m_mapCachedMessages.end())
	{
		return;
	}
	const std::optional<GenOnlineRealtime::GetHistoryRequest> request = it->second.BeginOlder();
	if (!request.has_value())
	{
		return;
	}
	pWS->InvokeHub(*request, [target_user_id](const GenOnlineRealtime::InvokeOutcome& outcome)
		{
			GenOnlineSocialInterface* pThis = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
			if (pThis == nullptr)
			{
				return;
			}
			GenOnlineRealtime::DirectConversation& conversation = pThis->GetConversation(target_user_id);
			GenOnlineRealtime::GetHistoryResult result;
			if (!outcome.Data(result))
			{
				conversation.OlderFailed();
				return;
			}
			const size_t added = conversation.AddOlder(result);
			if (added > 0 && pThis->m_cbDockOlderLoaded != nullptr)
			{
				pThis->m_cbDockOlderLoaded(target_user_id, static_cast<int>(added));
			}
		});
}

void GenOnlineSocialInterface::ViewConversation(int64_t target_user_id)
{
	GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	std::shared_ptr<WebSocket> pWS = GenOnlineServicesManager::GetWebSocket();
	if (pAuth == nullptr || pWS == nullptr)
	{
		m_unreadConversations.Clear(target_user_id);
		return;
	}
	GenOnlineRealtime::DirectConversation& conversation = GetConversation(target_user_id);
	if (conversation.NeedsHistory())
	{
		conversation.BeginHistory();
		GenOnlineRealtime::GetHistoryRequest request;
		request.channel_id = conversation.ChannelID();
		request.limit = GenOnlineRealtime::DIRECT_HISTORY_LIMIT;
		pWS->InvokeHub(request, [target_user_id](const GenOnlineRealtime::InvokeOutcome& outcome)
			{
				GenOnlineSocialInterface* pThis = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
				if (pThis == nullptr)
				{
					return;
				}
				GenOnlineRealtime::DirectConversation& conversation = pThis->GetConversation(target_user_id);
				GenOnlineRealtime::GetHistoryResult result;
				if (!outcome.Data(result))
				{
					conversation.HistoryFailed();
					return;
				}
				conversation.AddHistory(result);
				if (pThis->m_cbOnConversationReloaded != nullptr)
				{
					pThis->m_cbOnConversationReloaded(target_user_id);
				}
				if (pThis->m_cbDockReloaded != nullptr)
				{
					pThis->m_cbDockReloaded(target_user_id);
				}
			});
	}

	// Viewing an unread conversation marks the whole conversation read.
	if (m_unreadConversations.Unread(target_user_id) == 0)
	{
		return;
	}
	m_unreadConversations.Clear(target_user_id);
	GenOnlineRealtime::MarkReadRequest request;
	request.channel_id = conversation.ChannelID();
	pWS->InvokeHub(request, nullptr);
}

void GenOnlineSocialInterface::InviteToLobby(int64_t target_user_id, std::function<void(std::wstring strFailure)> cb)
{
	GenOnlineRealtime::InviteToLobbyRequest request;
	request.user_id = target_user_id;
	InvokeRealtimeHub(request, [cb](const GenOnlineRealtime::InvokeOutcome& outcome)
		{
			if (cb == nullptr)
			{
				return;
			}
			if (outcome.Succeeded())
			{
				cb(std::wstring());
			}
			// A service without lobby invites refuses the unknown hub method without a Result.
			else if (!outcome.delivered && outcome.transportError != "not connected")
			{
				cb(L"Lobby invites are not available on the online service yet.");
			}
			else
			{
				cb(GenOnlineRealtimeBridge::FailureText(outcome));
			}
		});
}

void GenOnlineSocialInterface::OnRealtimeLobbyInvite(const GenOnlineRealtime::LobbyInviteEvent& event)
{
	if (IsUserIgnored(event.from_user_id))
	{
		return;
	}
	std::wstring text = from_utf8(event.from_name) + L" invited you to " + from_utf8(FilterInboundText(event.lobby_name, event.from_user_id));
	const std::wstring details = from_utf8(event.map_name) + L" \x00B7 " + std::to_wstring(event.players) + L"/" + std::to_wstring(event.max_players);
	if (!event.from_name.empty() && !m_mapConversationNames.contains(event.from_user_id))
	{
		m_mapConversationNames[event.from_user_id] = event.from_name;
	}
	GenOnlineRealtime::LobbyInviteCard card;
	card.lobbyName = FilterInboundText(event.lobby_name, event.from_user_id);
	card.mapName = event.map_name;
	card.players = event.players;
	card.maxPlayers = event.max_players;
	card.expiresAt = event.expires_at;
	GetConversation(event.from_user_id).AddNote(text + L"   " + details, event.lobby_id, card);
	m_lastConversationPeer = event.from_user_id;
	if (!m_bOverlayActive && m_unreadConversations.AddUnread(event.from_user_id))
	{
		++m_numTotalNotifications;
		TriggerCallback_OnNumberGlobalNotificationsChanged();
	}
	if (m_cbOnChatMessage != nullptr)
	{
		m_cbOnChatMessage(event.from_user_id, 0, UnicodeString(text.c_str()));
	}
	if (m_cbDockChatMessage != nullptr)
	{
		m_cbDockChatMessage(event.from_user_id, 0, UnicodeString(text.c_str()));
	}
	// An invite pops up like a friend request, also while the communicator is open.
	const bool bInGame = TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress();
	const bool bShowNotification = bInGame ? GenOnlineServicesManager::Settings.Social_Notifications_PlayerSendsRequest_Gameplay() : GenOnlineServicesManager::Settings.Social_Notifications_PlayerSendsRequest_Menus();
	if (bShowNotification && !NotificationsMuted())
	{
		GenOnlineShowCommunicatorNotice(event.from_user_id, UnicodeString(text.c_str()));
	}
}

std::vector<GenOnlineRealtime::Group> GenOnlineSocialInterface::GetGroups() const
{
	std::vector<GenOnlineRealtime::Group> groups;
	for (const auto& entry : m_groups)
	{
		groups.push_back(entry.second);
	}
	return groups;
}

const GenOnlineRealtime::Group* GenOnlineSocialInterface::FindGroup(int64_t groupID) const
{
	auto it = m_groups.find(groupID);
	return it != m_groups.end() ? &it->second : nullptr;
}

const GenOnlineRealtime::Group* GenOnlineSocialInterface::GetClan() const
{
	for (const auto& entry : m_groups)
	{
		if (entry.second.IsClan())
		{
			return &entry.second;
		}
	}
	return nullptr;
}

std::string GenOnlineSocialInterface::GetGroupTitle(int64_t groupID) const
{
	const GenOnlineRealtime::Group* pGroup = FindGroup(groupID);
	if (pGroup == nullptr)
	{
		return "Group chat";
	}
	GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const std::string title = GenOnlineRealtime::GroupTitle(*pGroup, pAuth != nullptr ? pAuth->GetUserID() : -1);
	return pGroup->IsClan() && pGroup->tag.has_value() ? "[" + *pGroup->tag + "] " + title : title;
}

// A new friend is an empty conversation on top until the next snapshot dates it by the start of the friendship.
void GenOnlineSocialInterface::NoteNewFriendConversation(int64_t userID)
{
	m_unreadConversations.NoteConversation(userID);
	const std::time_t now = std::time(nullptr);
	std::tm utc = {};
	gmtime_s(&utc, &now);
	char text[32];
	std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc);
	std::string& activity = m_conversationActivity[userID];
	if (activity.empty())
	{
		activity = text;
	}
}

void GenOnlineSocialInterface::ForgetGroupConversation(int64_t groupID)
{
	const int64_t key = GenOnlineRealtime::GroupConversationKey(groupID);
	m_unreadConversations.Clear(key);
	m_mapCachedMessages.erase(key);
	m_conversationActivity.erase(key);
	GenOnlineDockCloseConversation(key);
}

void GenOnlineSocialInterface::ApplyGroupSnapshot(const GenOnlineRealtime::ConversationsEvent& event)
{
	std::vector<int64_t> gone;
	for (const auto& entry : m_groups)
	{
		const bool bListed = std::any_of(event.groups.begin(), event.groups.end(), [&entry](const GenOnlineRealtime::Group& group) { return group.id == entry.first; });
		if (!bListed)
		{
			gone.push_back(entry.first);
		}
	}
	m_groups.clear();
	for (const GenOnlineRealtime::Group& group : event.groups)
	{
		m_groups[group.id] = group;
		for (const GenOnlineRealtime::Member& member : group.members)
		{
			GenOnlineRealtimeBridge::RememberMember(member);
		}
	}
	m_groupInvites = event.invites.value_or(std::vector<GenOnlineRealtime::GroupInvite>());
	const GenOnlineRealtime::Group* pClan = GetClan();
	std::erase_if(m_sentClanInvites, [pClan](const auto& invite)
		{
			return pClan == nullptr || GenOnlineRealtime::IsMemberOf(*pClan, invite.first);
		});
	for (int64_t groupID : gone)
	{
		ForgetGroupConversation(groupID);
	}
}

void GenOnlineSocialInterface::OnRealtimeGroupUpsert(const GenOnlineRealtime::Group& group)
{
	auto previous = m_groups.find(group.id);
	if (group.IsClan() && (previous == m_groups.end() || !previous->second.IsClan()))
	{
		m_sentClanInvites.clear();
	}
	m_groups[group.id] = group;
	for (const GenOnlineRealtime::Member& member : group.members)
	{
		GenOnlineRealtimeBridge::RememberMember(member);
		if (group.IsClan())
		{
			m_sentClanInvites.erase(member.id);
		}
	}
	RefreshCommunicator();
}

void GenOnlineSocialInterface::OnRealtimeGroupRemoved(const GenOnlineRealtime::GroupRemovedEvent& event)
{
	const GenOnlineRealtime::Group* pGroup = FindGroup(event.group_id);
	if (pGroup != nullptr && event.reason == "removed")
	{
		const std::wstring text = L"You were removed from " + from_utf8(GetGroupTitle(event.group_id)) + L".";
		GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(text.c_str()), false);
	}
	if (pGroup != nullptr && pGroup->IsClan())
	{
		m_sentClanInvites.clear();
	}
	ForgetGroupConversation(event.group_id);
	m_groups.erase(event.group_id);
	RefreshCommunicator();
}

void GenOnlineSocialInterface::OnRealtimeGroupInviteCreate(const GenOnlineRealtime::GroupInvite& invite)
{
	GenOnlineRealtimeBridge::RememberMember(invite.invited_by);
	std::erase_if(m_groupInvites, [&invite](const GenOnlineRealtime::GroupInvite& open) { return open.group_id == invite.group_id; });
	m_groupInvites.push_back(invite);
	const std::wstring text = from_utf8(invite.invited_by.name) + L" invited you to the clan " + from_utf8(invite.name.value_or(std::string())) + L" [" + from_utf8(invite.tag.value_or(std::string())) + L"].";
	const bool bInGame = TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress();
	const bool bShowNotification = bInGame ? GenOnlineServicesManager::Settings.Social_Notifications_PlayerSendsRequest_Gameplay() : GenOnlineServicesManager::Settings.Social_Notifications_PlayerSendsRequest_Menus();
	if (bShowNotification && !NotificationsMuted())
	{
		GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(text.c_str()), true);
	}
	RefreshCommunicator();
}

void GenOnlineSocialInterface::OnRealtimeGroupInviteRemove(const GenOnlineRealtime::GroupInviteRemoveEvent& event)
{
	std::erase_if(m_groupInvites, [&event](const GenOnlineRealtime::GroupInvite& open) { return open.group_id == event.group_id; });
	RefreshCommunicator();
}

void GenOnlineSocialInterface::CreateFriendGroup(const std::vector<int64_t>& userIDs, const std::string& name)
{
	GenOnlineRealtime::GroupCreateBody body;
	body.user_ids = userIDs;
	if (!name.empty())
	{
		body.name = name;
	}
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestGroupsPath(), nlohmann::json(body).dump(), [](const GenOnlineRealtime::RestOutcome& outcome)
		{
			GenOnlineRealtime::GroupCreateResponse created;
			if (!outcome.Succeeded() || !outcome.Data(created))
			{
				GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(GenOnlineRealtimeBridge::FailureText(outcome).c_str()));
				return;
			}
			RefreshCommunicator();
			GenOnlineConversationOpen(GenOnlineRealtime::GroupConversationKey(created.group_id));
		});
}

void GenOnlineSocialInterface::AddToFriendGroup(int64_t groupID, const std::vector<int64_t>& userIDs)
{
	GenOnlineRealtime::GroupMembersBody body;
	body.user_ids = userIDs;
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestGroupMembersPath(groupID), nlohmann::json(body).dump(), nullptr);
}

void GenOnlineSocialInterface::RemoveGroupMember(int64_t groupID, int64_t userID)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestGroupMemberPath(groupID, userID), std::string(), nullptr);
}

void GenOnlineSocialInterface::CreateClan(const std::string& name, const std::string& tag)
{
	GenOnlineRealtime::ClanCreateBody body;
	body.name = name;
	body.tag = tag;
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestGroupsPath(), nlohmann::json(body).dump(), nullptr);
}

void GenOnlineSocialInterface::InviteToClan(int64_t groupID, int64_t userID, const std::string& name)
{
	GenOnlineRealtime::GroupMembersBody body;
	body.user_ids = { userID };
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestGroupInvitesPath(groupID), nlohmann::json(body).dump(), [userID, name](GenOnlineSocialInterface* pThis)
		{
			pThis->m_sentClanInvites[userID] = name;
		});
}

void GenOnlineSocialInterface::RevokeClanInvite(int64_t groupID, int64_t userID)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestGroupInvitePath(groupID, userID), std::string(), [userID](GenOnlineSocialInterface* pThis)
		{
			pThis->m_sentClanInvites.erase(userID);
		},
		[userID](GenOnlineSocialInterface* pThis, const GenOnlineRealtime::RestOutcome&)
		{
			pThis->m_sentClanInvites.erase(userID);
		});
}

void GenOnlineSocialInterface::AnswerGroupInvite(int64_t groupID, bool bAccept)
{
	auto drop = [groupID](GenOnlineSocialInterface* pThis)
		{
			std::erase_if(pThis->m_groupInvites, [groupID](const GenOnlineRealtime::GroupInvite& open) { return open.group_id == groupID; });
		};
	CallSocialRest(bAccept ? GenOnlineRealtimeBridge::RestMethod::Post : GenOnlineRealtimeBridge::RestMethod::Delete,
		bAccept ? GenOnlineRealtime::RestMyGroupInviteAcceptPath(groupID) : GenOnlineRealtime::RestMyGroupInvitePath(groupID), std::string(), drop,
		[drop](GenOnlineSocialInterface* pThis, const GenOnlineRealtime::RestOutcome&)
		{
			drop(pThis);
		});
}

void GenOnlineSocialInterface::SetClanRank(int64_t groupID, int64_t userID, bool bOfficer)
{
	GenOnlineRealtime::GroupRankBody body;
	body.rank = bOfficer ? "officer" : "member";
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Put, GenOnlineRealtime::RestGroupMemberRankPath(groupID, userID), nlohmann::json(body).dump(), nullptr);
}

void GenOnlineSocialInterface::TransferClan(int64_t groupID, int64_t userID)
{
	GenOnlineRealtime::GroupOwnerBody body;
	body.user_id = userID;
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Put, GenOnlineRealtime::RestGroupOwnerPath(groupID), nlohmann::json(body).dump(), nullptr);
}

void GenOnlineSocialInterface::DisbandGroup(int64_t groupID)
{
	CallSocialRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestGroupPath(groupID), std::string(), nullptr);
}
