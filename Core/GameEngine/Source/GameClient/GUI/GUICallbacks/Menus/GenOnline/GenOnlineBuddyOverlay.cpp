/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////
// Author: Chris Huybregts, November 2001
// Description: Lan Lobby Menu
///////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineContextMenu.h"
#include "GameClient/GenOnlineDockChat.h"
#include "GameClient/GenOnlineInGamePanel.h"
#include "GameClient/GenOnlineMenus.h"
#include "GameClient/GenOnlineMyReportsDialog.h"
#include "GameClient/GenOnlineSanctionDialog.h"
#include "GameClient/GenOnlineUserSection.h"
#include "GameClient/InGameUI.h"

#include "Common/AudioEventRTS.h"
#include "Common/GlobalData.h"
#include "Common/GOUIColors.h"
#include "Common/PlayerList.h"
#include "Common/Player.h"
#include "GameClient/GameText.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/Shell.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GUI/ChatCompletionSets.h"
#include "GameClient/GadgetRadioButton.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/Image.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeToastRect.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/BuddyDefs.h"
#include "GameNetwork/GameSpy/BuddyThread.h"
#include "GameNetwork/GameSpy/LobbyUtils.h"
#include "GameNetwork/GameSpy/PersistentStorageDefs.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GameSpy/ThreadUtils.h"
#include "GameNetwork/GenOnline/GenOnlineSocialInterface.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineLobbyInterface.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/GenOnlineModeration.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeMessageActions.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"
#include "GameClient/DisplayString.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GenOnline/GenOnlineRoomsInterface.h"
#include <algorithm>
#include <unordered_set>

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////

// The player and message menus and the notification box. The communicator window itself is GenOnlineCommunicator.cpp.
static NameKeyType buttonNotificationID = NAMEKEY_INVALID;
static GameWindow *rcMenu = nullptr;
static WindowLayout *noticeLayout = nullptr;
static UnsignedInt noticeExpires = 0;
static UnsignedInt noticeStart = 0;
static Int noticeWidth = 0;
static Int noticeHeight = 0;
static Int noticePadding = 0;

	enum { NOTIFICATION_EXPIRES = 5000, NOTIFICATION_SLIDE = 280 };

void GenOnlineSetPlayerMenuText( WindowLayout *layout, AsciiString nick, GPProfile id);
static void closeRightClickMenu(GameWindow *win);
void GenOnlineShowNotificationBox( AsciiString nick, UnicodeString message, bool bPlaySound);
void GenOnlineDeleteNotificationBox();
static Bool lastNotificationWasStatus = FALSE;
static Int numOnlineInNotification = 0;
static AsciiString rcWindowFile( WindowLayout *layout );
void GenOnlineRequestBuddyAdd(Int profileID, AsciiString nick);

// The conversation a click on the notification box opens, -1 for none.
static int64_t s_noticePeer = -1;


// The dot of a friend: offline, or the presence status of an online friend.
static std::string FriendDot(const FriendsEntry& entry)
{
	return entry.online ? (entry.status.empty() ? std::string("online") : entry.status) : std::string("offline");
}

static std::wstring FriendStatusText(const FriendsEntry& entry)
{
	if (!entry.online)
	{
		return L"Offline";
	}
	if (entry.status == "idle")
	{
		return L"Away";
	}
	if (entry.status == "do_not_disturb")
	{
		return entry.presence.empty() ? std::wstring(L"Do not disturb") : L"Do not disturb \u00B7 " + from_utf8(entry.presence);
	}
	return entry.presence.empty() ? std::wstring(L"Online") : from_utf8(entry.presence);
}

std::string GenOnlineFriendDot(const FriendsEntry& entry)
{
	return FriendDot(entry);
}

std::wstring GenOnlineFriendStatusText(const FriendsEntry& entry)
{
	return FriendStatusText(entry);
}

// The name of any user the communicator knows: friends, requests, conversations, search results and recent players.
static std::wstring CommunicatorPeerName(GenOnlineSocialInterface* pSocial, int64_t userID)
{
	for (const auto& list : { pSocial->GetCachedFriendsList(), pSocial->GetCachedRequestsList(), pSocial->GetCachedSentRequestsList(), pSocial->GetCachedBlockedList() })
	{
		auto it = list.find(userID);
		if (it != list.end())
		{
			return from_utf8(it->second.display_name);
		}
	}
	for (const auto& conversation : pSocial->GetNonFriendConversations())
	{
		if (conversation.first == userID)
		{
			return from_utf8(conversation.second);
		}
	}
	for (const GenOnlineRealtime::Member& member : pSocial->GetFoundPlayers())
	{
		if (member.id == userID)
		{
			return from_utf8(member.name);
		}
	}
	const std::unordered_map<int64_t, FriendsEntry>& recent = pSocial->GetRecentlyPlayedWithList();
	auto it = recent.find(userID);
	return it != recent.end() ? from_utf8(it->second.display_name) : std::wstring();
}

// The name, presence dot and status line the communicator shows for the other player of a conversation, also used by the dock tabs.
void GenOnlineGetConversationPeer(int64_t userID, UnicodeString& name, std::string& dot, UnicodeString& status)
{
	GenOnlineSocialInterface* pSocial = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	name.clear();
	status.clear();
	dot = "offline";
	if (pSocial == nullptr)
	{
		return;
	}
	if (GenOnlineRealtime::IsGroupConversationKey(userID))
	{
		const int64_t groupID = GenOnlineRealtime::GroupIdOfKey(userID);
		const GenOnlineRealtime::Group* pGroup = pSocial->FindGroup(groupID);
		name = UnicodeString(from_utf8(pSocial->GetGroupTitle(groupID)).c_str());
		dot = "online";
		const std::wstring kind = pGroup == nullptr ? L"Group chat" : pGroup->IsClan() ? L"Clan chat" : pGroup->IsStaff() ? L"Staff chat" : L"Group chat";
		status = UnicodeString((kind + (pGroup != nullptr ? L" \u00B7 " + std::to_wstring(pGroup->members.size()) + L" members" : L"")).c_str());
		return;
	}
	name = UnicodeString(CommunicatorPeerName(pSocial, userID).c_str());
	const std::unordered_map<int64_t, FriendsEntry> friends = pSocial->GetCachedFriendsList();
	auto it = friends.find(userID);
	if (it != friends.end())
	{
		dot = FriendDot(it->second);
		status = UnicodeString(FriendStatusText(it->second).c_str());
	}
	else
	{
		status = UnicodeString(pSocial->IsUserPendingRequest(userID) ? L"Wants to be your friend" : L"Not a friend");
	}
}

static std::vector<int64_t> RunningMatchUsers(Bool bInProgress)
{
	std::vector<int64_t> matchUsers;
	for (Int i = 0; bInProgress && i < MAX_SLOTS; ++i)
	{
		GenOnlineGameSlot* slot = TheGenOnlineGame->getGameSpySlot(i);
		if (slot != nullptr && slot->isHuman())
		{
			matchUsers.push_back(slot->m_userID);
		}
	}
	return matchUsers;
}

Bool GenOnlineIsPrivateMessageBlockedInMatch(int64_t peerID)
{
	const Bool bInProgress = TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress();
	return GenOnlineRealtime::BlocksPrivateMessageInMatch(bInProgress, RunningMatchUsers(bInProgress), peerID);
}

std::vector<GenOnlineRealtime::ConversationEntry> GenOnlineGetConversationList()
{
	GenOnlineSocialInterface* pSocial = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocial == nullptr)
	{
		return std::vector<GenOnlineRealtime::ConversationEntry>();
	}
	const Bool bInProgress = TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress();
	return pSocial->GetConversationList(bInProgress, RunningMatchUsers(bInProgress));
}

void GenOnlineConversationOpen(int64_t key)
{
	// In a match the in-game panel shows the conversation, as the communicator never opens there.
	if (GenOnlineInGamePanelIsAvailable())
	{
		GenOnlineInGamePanelOpenConversation(key);
		return;
	}
	GenOnlineOpenCommunicator(GENONLINE_COMMUNICATOR_MESSAGES, key);
}

// Sends one line to the other player of a conversation, shared by the communicator and the dock. FALSE keeps the line in the entry, the failure text is set when there is a reason to show.
Bool GenOnlineSendConversationLine(int64_t peerID, UnicodeString text, UnicodeString* failure)
{
	if (GenOnlineRealtime::IsGroupConversationKey(peerID))
	{
		std::shared_ptr<WebSocket> pGroupWS = GenOnlineServicesManager::GetWebSocket();
		text.trim();
		if (pGroupWS == nullptr)
		{
			return FALSE;
		}
		GenOnlineSocialInterface* pSocial = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
		GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
		const GenOnlineRealtime::Group* group = pSocial != nullptr ? pSocial->FindGroup(GenOnlineRealtime::GroupIdOfKey(peerID)) : nullptr;
		const bool bMatchInProgress = TheGenOnlineGame != nullptr && TheGenOnlineGame->isGameInProgress();
		// An unknown group cannot be checked against the match, and the service refuses it there, so it is not sent.
		if (group == nullptr && bMatchInProgress)
		{
			if (failure != nullptr)
			{
				*failure = UnicodeString(GenOnlineRealtime::MATCH_GROUP_MESSAGE_TEXT);
			}
			return FALSE;
		}
		if (group != nullptr && bMatchInProgress)
		{
			std::vector<int64_t> matchUsers;
			for (Int i = 0; i < MAX_SLOTS; ++i)
			{
				GenOnlineGameSlot* slot = TheGenOnlineGame->getGameSpySlot(i);
				if (slot && slot->isHuman())
				{
					matchUsers.push_back(slot->m_userID);
				}
			}
			if (GenOnlineRealtime::BlocksGroupMessageInMatch(bMatchInProgress, matchUsers, *group, pAuth != nullptr ? pAuth->GetUserID() : -1))
			{
				if (failure != nullptr)
				{
					*failure = UnicodeString(GenOnlineRealtime::MATCH_GROUP_MESSAGE_TEXT);
				}
				return FALSE;
			}
		}
		if (!text.isEmpty())
		{
			pGroupWS->SendData_GroupMessage(text, GenOnlineRealtime::GroupIdOfKey(peerID));
		}
		return TRUE;
	}
	// Block chatting with a buddy who is currently in the same game as us
	if (GenOnlineIsPrivateMessageBlockedInMatch(peerID))
	{
		if (failure != nullptr)
		{
			*failure = UnicodeString(GenOnlineRealtime::MATCH_PRIVATE_MESSAGE_TEXT);
		}
		return FALSE;
	}

	std::shared_ptr<WebSocket> pWS = GenOnlineServicesManager::GetWebSocket();
	if (pWS == nullptr)
	{
		return FALSE;
	}
	text.trim();
	if (!text.isEmpty())
	{
		pWS->SendData_FriendMessage(text, peerID);
	}
	return TRUE;
}

void GenOnlineShowCommunicatorNotice(long long peerUserID, UnicodeString message)
{
	GenOnlineShowNotificationBox(AsciiString::TheEmptyString, message, true);
	s_noticePeer = peerUserID;
}

// The toast fades in and out with its slide.
static Int noticeAlpha(Int alpha)
{
	const Int elapsed = static_cast<Int>(timeGetTime() - noticeStart);
	return static_cast<Int>(alpha * GenOnlineRealtime::ToastShown(elapsed, NOTIFICATION_EXPIRES, NOTIFICATION_SLIDE) + 0.5f);
}

static Color withAlpha(Color color, Int alpha)
{
	return (color & 0x00FFFFFF) | (static_cast<UnsignedInt>(alpha) << 24);
}

// The toast text in the kit label font, which keeps the case of the message where the button font is all capitals.
static DisplayString *s_noticeText = nullptr;

static DisplayString *noticeText()
{
	if (s_noticeText == nullptr)
	{
		s_noticeText = TheDisplayStringManager->newDisplayString();
		GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOLabelRegular");
		if (font != nullptr)
		{
			s_noticeText->setFont(font);
		}
	}
	return s_noticeText;
}

// The toast draws the panel fill, the lit kit edge, an accent bar at its start and the message, its button only takes the click.
static void DrawNoticePanel(GameWindow *window, WinInstanceData *)
{
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Color hilite = GOUIColor(GOUICOLOR_LINE_HILITE, GameMakeColor(37, 52, 255, 255));
	TheWindowManager->winFillRect(withAlpha(GOUIColor(GOUICOLOR_POPUP_FILL, GameMakeColor(0, 0, 0, 240)), noticeAlpha(240)), 1.0f, x, y, x + width, y + height);
	GadgetListBoxDrawKitFrame(withAlpha(GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255)), noticeAlpha(255)), x, y, width, height);
	const Int bar = GameWindowManager::winScaleRounded(3, TheDisplay->getWidth(), 800);
	TheWindowManager->winFillRect(withAlpha(hilite, noticeAlpha(255)), 1.0f, x + 1, y + 1, x + 1 + bar, y + height - 1);
	if (s_noticeText != nullptr)
	{
		Int textWidth = 0, textHeight = 0;
		s_noticeText->getSize(&textWidth, &textHeight);
		const Color text = GOUIColor(GOUICOLOR_TEXT, GameMakeColor(255, 255, 255, 255));
		s_noticeText->draw(x + noticePadding, y + (height - textHeight) / 2, withAlpha(text, noticeAlpha(255)), GameMakeColor(0, 0, 0, noticeAlpha(255)));
	}
}

// The toast sits centred at the top of the screen and slides in and out by the clock, so the animation does not depend on the frame rate.
static void PlaceNotice(GameWindow *button)
{
	GameWindow *parent = button->winGetParent();
	if (parent == nullptr)
	{
		return;
	}
	const Int displayWidth = TheDisplay->getWidth();
	const Int elapsed = static_cast<Int>(timeGetTime() - noticeStart);
	const GenOnlineRealtime::ToastRect rect = GenOnlineRealtime::PlaceToast(displayWidth, noticeWidth, noticeHeight, GameWindowManager::winScaleRounded(6, displayWidth, 800), elapsed, NOTIFICATION_EXPIRES, NOTIFICATION_SLIDE);
	parent->winSetPosition(rect.left, rect.top);
	parent->winSetSize(noticeWidth, noticeHeight);
	// the button wraps its text at its own width, so it is inset to keep the padding on wrapped lines
	button->winSetPosition(noticePadding, 0);
	button->winSetSize(noticeWidth - 2 * noticePadding, noticeHeight);
	const Color clear = GameMakeColor(0, 0, 0, 0);
	button->winSetEnabledTextColors(clear, clear);
	button->winSetHiliteTextColors(clear, clear);
}

void GenOnlineHandleBuddyResponses()
{

	if (noticeLayout == nullptr)
	{
		return;
	}
	if (timeGetTime() > noticeExpires)
	{
		GenOnlineDeleteNotificationBox();
		return;
	}
	GameWindow *button = TheWindowManager->winGetWindowFromId(nullptr, buttonNotificationID);
	if (button != nullptr)
	{
		PlaceNotice(button);
	}
}

void GenOnlineShowNotificationBox(AsciiString nick, UnicodeString message, bool bPlaySound)
{
//	if(!GameSpyIsOverlayOpen(GSOVERLAY_BUDDY))
//		return;
	// Headless runs have no windows to show it in.
	if (TheGlobalData->m_headless)
		return;
	s_noticePeer = -1;
	if( !noticeLayout )
		noticeLayout = TheWindowManager->winCreateLayout( "Menus/GenOnlinePopupBuddyListNotification.wnd" );
	noticeLayout->hide( FALSE );
	if (buttonNotificationID == NAMEKEY_INVALID)
	{
		buttonNotificationID = TheNameKeyGenerator->nameToKey("PopupBuddyListNotification.wnd:ButtonNotification");
	}
	GameWindow *win = TheWindowManager->winGetWindowFromId(nullptr,buttonNotificationID);
	if(!win)
	{
		GenOnlineDeleteNotificationBox();
		return;
	}

	if (win->winGetParent() != nullptr && win->winGetParent()->winGetDrawFunc() != DrawNoticePanel)
	{
		win->winGetParent()->winSetDrawFunc(DrawNoticePanel);
		// The layout marks the parent see through, which skips its draw function, so the panel would never show.
		win->winGetParent()->winClearStatus(WIN_STATUS_SEE_THRU);
		for (Int i = 0; i < 9; ++i)
		{
			win->winSetEnabledImage(i, nullptr);
			win->winSetHiliteImage(i, nullptr);
			win->winSetEnabledColor(i, GameMakeColor(0, 0, 0, 0));
			win->winSetEnabledBorderColor(i, GameMakeColor(0, 0, 0, 0));
			win->winSetHiliteColor(i, GameMakeColor(0, 0, 0, 0));
			win->winSetHiliteBorderColor(i, GameMakeColor(0, 0, 0, 0));
		}
	}

	if (lastNotificationWasStatus && numOnlineInNotification > 1)
	{
		message = TheGameText->FETCH_OR_SUBSTITUTE("Buddy:GOMultipleOnlineNotification", L"You have friends online");
	}

	if (nick.isNotEmpty())
	{
		// Generals Online nicks are UTF-8 display names
		message.format(WidenFormatSpecifiers(message.str()).c_str(), from_utf8(nick.str()).c_str());
	}
	GadgetButtonSetText(win, message);
	//GadgetStaticTextSetText(win, message);

	const Int displayWidth = TheDisplay->getWidth();
	const Int displayHeight = TheDisplay->getHeight();
	Int textWidth = 0, textHeight = 0;
	DisplayString *measure = noticeText();
	measure->setWordWrap(0);
	measure->setText(message);
	measure->getSize(&textWidth, &textHeight);
	// the size follows the measured text, because the font size depends on the resolution and on the Language.ini of mods
	noticePadding = GameWindowManager::winScaleRounded(18, displayWidth, 800);
	noticeWidth = (std::min)(textWidth + 2 * noticePadding, GameWindowManager::winScaleRounded(480, displayWidth, 800));
	measure->setWordWrap(noticeWidth - 2 * noticePadding);
	measure->getSize(&textWidth, &textHeight);
	noticeHeight = textHeight + 2 * GameWindowManager::winScaleRounded(7, displayHeight, 600);
	noticeStart = timeGetTime();
	noticeExpires = noticeStart + NOTIFICATION_EXPIRES + 2 * NOTIFICATION_SLIDE;
	PlaceNotice(win);
	noticeLayout->bringForward();

	AudioEventRTS buttonClick("GUICommunicatorIncoming");

	if (TheAudio && bPlaySound)
	{
		TheAudio->addAudioEvent( &buttonClick );
	}

}

// GenOnline @bugfix arcticdolphin 07/11/2026 A notification was raised only when it appeared, so the next shell screen
// and its ruler were drawn over it. The shell raises it again after every screen change.
void GenOnlineRaiseNotificationBox()
{
	if (noticeLayout != nullptr && !noticeLayout->isHidden())
	{
		noticeLayout->bringForward();
	}
}

void GenOnlineDeleteNotificationBox()
{
	if (s_noticeText != nullptr)
	{
		TheDisplayStringManager->freeDisplayString(s_noticeText);
		s_noticeText = nullptr;
	}
	lastNotificationWasStatus = FALSE;
	numOnlineInNotification = 0;
	if(noticeLayout)
	{
		noticeLayout->destroyWindows();
		deleteInstance(noticeLayout);
		noticeLayout = nullptr;
	}
}

WindowMsgHandledType GenOnlinePopupBuddyNotificationSystem( GameWindow *window, UnsignedInt msg,
														 WindowMsgData mData1, WindowMsgData mData2 )
{
	switch( msg )
	{
		case GWM_CREATE:
			{
				break;
			}

		case GWM_DESTROY:
			{
				break;
			}

		case GBM_SELECTED:
			{
				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();

				if (controlID == buttonNotificationID)
				{
					// Friends are listed as conversations, so only waiting requests lead to the Players tab.
					GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
					const Bool requests = s_noticePeer < 0 && social != nullptr && !social->GetCachedRequestsList().empty();
					GenOnlineOpenCommunicator(requests ? GENONLINE_COMMUNICATOR_FRIENDS : GENONLINE_COMMUNICATOR_MESSAGES, s_noticePeer);
				}
				break;
			}

		default:
			return MSG_IGNORED;

	}

	return MSG_HANDLED;
}

static NameKeyType buttonAddID = NAMEKEY_INVALID;
static NameKeyType buttonDeleteID = NAMEKEY_INVALID;
static NameKeyType buttonPlayID = NAMEKEY_INVALID;
static NameKeyType buttonIgnoreID = NAMEKEY_INVALID;
static NameKeyType buttonStatsID = NAMEKEY_INVALID;
static NameKeyType buttonReportsID = NAMEKEY_INVALID;
// Window Pointers ------------------------------------------------------------------------
//static GameWindow *rCparent = nullptr;


// The GenOnline right click layouts keep the retail window names, so the names leave out the GenOnline file prefix.
static AsciiString rcWindowFile( WindowLayout *layout )
{
	AsciiString name = layout->getFilename().str() + 6;
	if (name.startsWith("GenOnline"))
	{
		name = name.str() + 9;
	}
	return name;
}

//-------------------------------------------------------------------------------------------------
/** WOL Buddy Overlay Right Click menu callbacks */
//-------------------------------------------------------------------------------------------------
void GenOnlineBuddyOverlayRCMenuInit( WindowLayout *layout, void *userData )
{
	AsciiString controlName;
	controlName.format("%s:ButtonAdd",rcWindowFile(layout).str());
	buttonAddID =  TheNameKeyGenerator->nameToKey( controlName );
	controlName.format("%s:ButtonDelete",rcWindowFile(layout).str());
	buttonDeleteID =  TheNameKeyGenerator->nameToKey( controlName );
	controlName.format("%s:ButtonPlay",rcWindowFile(layout).str());
	buttonPlayID =  TheNameKeyGenerator->nameToKey( controlName );
	controlName.format("%s:ButtonIgnore",rcWindowFile(layout).str());
	buttonIgnoreID =  TheNameKeyGenerator->nameToKey( controlName );
	controlName.format("%s:ButtonStats",rcWindowFile(layout).str());
	buttonStatsID =  TheNameKeyGenerator->nameToKey( controlName );
	controlName.format("%s:ButtonReports",rcWindowFile(layout).str());
	buttonReportsID = TheNameKeyGenerator->nameToKey( controlName );
}
static void closeRightClickMenu(GameWindow *win)
{

	if(win)
	{
		WindowLayout *winLay = win->winGetLayout();
		if(!winLay)
			return;
		winLay->destroyWindows();
		deleteInstance(winLay);
		winLay = nullptr;

	}
}

void GenOnlineRequestBuddyAdd(Int profileID, AsciiString nick);

static GameWindow *messageMenu = nullptr;
static std::string messageMenuID;
static int64_t messageMenuAuthorID = 0;
static AsciiString messageMenuAuthorName;
static NameKeyType buttonReportMessageID = NAMEKEY_INVALID;
static NameKeyType buttonDeleteMessageID = NAMEKEY_INVALID;
static NameKeyType buttonProfileMessageID = NAMEKEY_INVALID;
static NameKeyType buttonFriendMessageID = NAMEKEY_INVALID;
static NameKeyType buttonBlockMessageID = NAMEKEY_INVALID;

static void ReportChatMessage(const std::string& messageID)
{
	GenOnlineRealtime::ReportBody body;
	body.message_id = messageID;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestReportsPath(), nlohmann::json(body).dump(), [](const GenOnlineRealtime::RestOutcome& outcome)
		{
			const UnicodeString text = outcome.Succeeded()
				? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMessageReported", L"Message reported. Staff will review it.")
				: UnicodeString(GenOnlineRealtimeBridge::FailureText(outcome).c_str());
			GenOnlineShowNotificationBox(AsciiString::TheEmptyString, text, false);
		});
}

// Every receiver gets MessageDelete from the service, which removes the line in each chat
static void DeleteChatMessage(const std::string& messageID)
{
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Delete, GenOnlineRealtime::RestMessagePath(messageID), nlohmann::json(GenOnlineRealtime::ReasonBody()).dump(), [](const GenOnlineRealtime::RestOutcome& outcome)
		{
			if (!outcome.Succeeded())
			{
				GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(GenOnlineRealtimeBridge::FailureText(outcome).c_str()), false);
			}
		});
}

void GenOnlineCloseRightClickMenus()
{
	if (rcMenu != nullptr)
	{
		closeRightClickMenu(rcMenu);
		rcMenu = nullptr;
	}
	if (messageMenu != nullptr)
	{
		closeRightClickMenu(messageMenu);
		messageMenu = nullptr;
		messageMenuID.clear();
	}
	// the player menu of the lobby is held by the lobby screen alone and shares the system callback
	GameWindow *lone = TheWindowManager->winGetLoneWindow();
	if (lone != nullptr && lone->winGetSystemFunc() == GenOnlineBuddyOverlayRCMenuSystem)
	{
		closeRightClickMenu(lone);
	}
}

void GenOnlineMessageRCMenuInit( WindowLayout *layout, void *userData )
{
	buttonReportMessageID = TheNameKeyGenerator->nameToKey("RCMessageMenu.wnd:ButtonReport");
	buttonDeleteMessageID = TheNameKeyGenerator->nameToKey("RCMessageMenu.wnd:ButtonDelete");
	buttonProfileMessageID = TheNameKeyGenerator->nameToKey("RCMessageMenu.wnd:ButtonProfile");
	buttonFriendMessageID = TheNameKeyGenerator->nameToKey("RCMessageMenu.wnd:ButtonFriend");
	buttonBlockMessageID = TheNameKeyGenerator->nameToKey("RCMessageMenu.wnd:ButtonBlock");
}

void GenOnlineOpenMessageMenu( GameWindow *listbox, Int row, Int mouseX, Int mouseY, const char *messageID, int64_t authorID, const char *authorName )
{
	// A channel line outlives the room membership of its author, so its name comes from the remembered members.
	const std::string rememberedName = (authorName == nullptr || *authorName == 0) && authorID > 0 ? GenOnlineRealtimeBridge::NameOf(authorID) : std::string();
	if (!rememberedName.empty())
	{
		authorName = rememberedName.c_str();
	}
	GenOnlineAuthInterface* pAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineSocialInterface* pSocial = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	const int64_t localUserID = pAuth != nullptr ? pAuth->GetUserID() : -1;
	const std::string id = messageID != nullptr ? messageID : "";
	const GenOnlineRealtime::MessageMenu menu = GenOnlineRealtime::MessageMenuFor(id, authorID, localUserID, GenOnlineRealtimeBridge::HasPermission(GenOnlineRealtime::PERMISSION_DELETE_ANY));
	// The author entries need a real other player, a system line or the local player only gets the message entries.
	const Bool authorEntries = authorID > 0 && authorID != localUserID && pSocial != nullptr;
	if (listbox != nullptr && row >= 0)
	{
		GadgetListBoxSetSelected(listbox, row);
	}
	if (!menu.Any() && !authorEntries)
	{
		return;
	}

	WindowLayout *layout = TheWindowManager->winCreateLayout("Menus/GenOnlineRCMessageMenu.wnd");
	if (layout == nullptr)
	{
		return;
	}
	GameWindow *menuWindow = layout->getFirstWindow();
	layout->runInit();

	struct MenuEntry
	{
		NameKeyType id;
		Bool shown;
	};
	const MenuEntry entries[] =
	{
		{ buttonProfileMessageID, authorEntries },
		{ buttonFriendMessageID, authorEntries },
		{ buttonBlockMessageID, authorEntries },
		{ buttonReportMessageID, menu.report },
		{ buttonDeleteMessageID, menu.remove },
	};

	GameWindow *buttonProfile = TheWindowManager->winGetWindowFromId(menuWindow, buttonProfileMessageID);
	GameWindow *buttonFriend = TheWindowManager->winGetWindowFromId(menuWindow, buttonFriendMessageID);
	GameWindow *buttonBlock = TheWindowManager->winGetWindowFromId(menuWindow, buttonBlockMessageID);
	GameWindow *buttonReport = TheWindowManager->winGetWindowFromId(menuWindow, buttonReportMessageID);
	if (buttonProfile != nullptr)
		GadgetButtonSetText(buttonProfile, UnicodeString(L"Profile"));
	if (buttonFriend != nullptr && authorEntries)
		GadgetButtonSetText(buttonFriend, UnicodeString(pSocial->IsUserFriend(authorID) ? L"Remove friend" : L"Add friend"));
	if (buttonBlock != nullptr && authorEntries)
		GadgetButtonSetText(buttonBlock, UnicodeString(pSocial->IsUserIgnored(authorID) ? L"Unblock" : L"Block"));
	if (buttonReport != nullptr)
		GadgetButtonSetText(buttonReport, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOReportMessage", L"Report"));
	// The retail GUI:Delete string reads Remove.
	GameWindow *buttonDelete = TheWindowManager->winGetWindowFromId(menuWindow, buttonDeleteMessageID);
	if (buttonDelete != nullptr)
		GadgetButtonSetText(buttonDelete, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODeleteMessage", L"Delete"));
	GenOnlineShowStaffMenuButtons(menuWindow, "RCMessageMenu.wnd", authorEntries ? authorID : 0);

	// The shown entries stack from the first row in layout order, and the menu shrinks by the rows left over.
	Int firstX = 0, firstY = 0, rowStep = 0, shownCount = 0, entryCount = 0;
	for (const MenuEntry& entry : entries)
	{
		GameWindow *button = TheWindowManager->winGetWindowFromId(menuWindow, entry.id);
		if (button == nullptr)
			continue;
		Int x, y;
		button->winGetPosition(&x, &y);
		if (entryCount == 0)
		{
			firstX = x;
			firstY = y;
		}
		else if (entryCount == 1)
		{
			rowStep = y - firstY;
		}
		++entryCount;
	}
	for (const MenuEntry& entry : entries)
	{
		GameWindow *button = TheWindowManager->winGetWindowFromId(menuWindow, entry.id);
		if (button == nullptr)
			continue;
		button->winHide(!entry.shown);
		if (entry.shown)
		{
			button->winSetPosition(firstX, firstY + shownCount * rowStep);
			++shownCount;
		}
	}
	Int width, height;
	menuWindow->winGetSize(&width, &height);
	menuWindow->winSetSize(width, height - (entryCount - shownCount) * rowStep);
	GenOnlineStyleContextMenu(menuWindow, authorEntries && authorName != nullptr ? UnicodeString(from_utf8(authorName).c_str()) : UnicodeString::TheEmptyString);

	ICoord2D size, pos;
	menuWindow->winGetSize(&size.x, &size.y);
	pos.x = mouseX;
	pos.y = mouseY;
	const Int displayWidth = (Int)TheDisplay->getWidth();
	const Int displayHeight = (Int)TheDisplay->getHeight();
	if (pos.x + size.x > displayWidth)
		pos.x = displayWidth - size.x;
	if (pos.y + size.y > displayHeight)
		pos.y = displayHeight - size.y;
	menuWindow->winSetPosition(pos.x, pos.y);
	menuWindow->winBringToTop();
	menuWindow->winHide(FALSE);

	messageMenu = menuWindow;
	messageMenuID = id;
	messageMenuAuthorID = authorEntries ? authorID : 0;
	messageMenuAuthorName = authorName != nullptr ? authorName : "";
	TheWindowManager->winSetLoneWindow(menuWindow);
}

WindowMsgHandledType GenOnlineMessageRCMenuSystem( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	switch (msg)
	{
		case GWM_CREATE:
			break;

		case GWM_DESTROY:
			if (messageMenu == window)
			{
				messageMenu = nullptr;
				messageMenuID.clear();
			}
			break;

		case GGM_CLOSE:
			closeRightClickMenu(window);
			break;

		case GBM_SELECTED:
		{
			const Int controlID = ((GameWindow *)mData1)->winGetWindowId();
			const std::string id = messageMenuID;
			const int64_t authorID = messageMenuAuthorID;
			const AsciiString authorName = messageMenuAuthorName;
			const std::optional<GenOnlineRealtime::SanctionType> staffAction = GenOnlineStaffMenuButtonType((GameWindow *)mData1);
			closeRightClickMenu(window);
			GenOnlineSocialInterface* pSocial = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
			if (authorID > 0 && pSocial != nullptr)
			{
				if (staffAction.has_value())
				{
					GenOnlineOpenPlaceSanctionDialog(*staffAction, authorID, UnicodeString(from_utf8(authorName.str()).c_str()));
					break;
				}
				if (controlID == buttonProfileMessageID)
				{
					GenOnlineSetLookAtPlayer(authorID, UnicodeString(from_utf8(authorName.str()).c_str()));
					GameSpyOpenOverlay(GSOVERLAY_PLAYERINFO);
					break;
				}
				if (controlID == buttonFriendMessageID)
				{
					if (pSocial->IsUserFriend(authorID))
						pSocial->RemoveFriend(authorID);
					else
						GenOnlineRequestBuddyAdd((Int)authorID, authorName);
					break;
				}
				if (controlID == buttonBlockMessageID)
				{
					if (pSocial->IsUserIgnored(authorID))
						pSocial->UnignoreUser(authorID);
					else
						pSocial->IgnoreUser(authorID);
					GenOnlineUpdateBuddyInfo();
					GenOnlineRefreshIgnoreList();
					GenOnlinePopulateLobbyPlayerListbox();
					break;
				}
			}
			if (id.empty())
			{
				break;
			}
			if (controlID == buttonReportMessageID)
			{
				ReportChatMessage(id);
			}
			else if (controlID == buttonDeleteMessageID)
			{
				DeleteChatMessage(id);
			}
			break;
		}

		default:
			return MSG_IGNORED;
	}
	return MSG_HANDLED;
}

void GenOnlineRequestBuddyAdd(Int profileID, AsciiString nick)
{

	// request to add a buddy
	GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocialInterface == nullptr)
	{
		return;
	}
	pSocialInterface->AddFriend(profileID);
	if (nick.isEmpty())
	{
		nick = GenOnlineRealtimeBridge::NameOf(profileID).c_str();
	}

	// TODO_GENONLINE: Use the SH localization system for strings instead

	DEBUG_LOG(("Inserting buddy add request"));

	// put message on screen

	// play audio notification
	AudioEventRTS buddyMsgAudio("GUIMessageReceived");
	if (TheAudio)
	{
		TheAudio->addAudioEvent(&buddyMsgAudio);
	}

	lastNotificationWasStatus = FALSE;
	numOnlineInNotification = 0;
	GenOnlineShowNotificationBox(nick, UnicodeString(nick.isEmpty() ? L"Friend request sent." : L"Friend request sent to %hs"));
}

WindowMsgHandledType GenOnlineBuddyOverlayRCMenuSystem( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{

	switch( msg )
	{

		case GWM_CREATE:
			{

				break;
			}

		case GWM_DESTROY:
			{
				// a menu closed without picking an entry still holds its data
				delete (GameSpyRCMenuData*)window->winGetUserData();
				window->winSetUserData(nullptr);
				if (rcMenu == window)
					rcMenu = nullptr;
				break;
			}

		case GGM_CLOSE:
			{
				closeRightClickMenu(window);
				break;
			}


		case GBM_SELECTED:
			{
				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();
				GameSpyRCMenuData *rcData = (GameSpyRCMenuData*)window->winGetUserData();
				if(!rcData)
					break;
				DEBUG_ASSERTCRASH(rcData, ("WOLBuddyOverlayRCMenuSystem GBM_SELECTED:: we're attempting to read the GameSpyRCMenuData from the window, but the data's not there"));
				GPProfile profileID = rcData->m_id;
				AsciiString nick = rcData->m_nick;

				Bool isBuddy = false, isRequest = false;
				Bool isGameSpyUser = profileID > 0;
				if (rcData->m_itemType == ITEM_BUDDY)
					isBuddy = TRUE;
				else if (rcData->m_itemType == ITEM_REQUEST)
					isRequest = TRUE;

				delete rcData;
				rcData = nullptr;

				window->winSetUserData(nullptr);
				//DEBUG_ASSERTCRASH(profileID > 0, ("Bad profile ID in user data!"));

				if( controlID == buttonAddID )
				{
					if(!isGameSpyUser)
						break;
					DEBUG_LOG(("ButtonAdd was pushed"));
					if (isRequest)
					{
						GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
						if (pSocialInterface != nullptr)
						{
							pSocialInterface->AcceptPendingRequest(profileID);
						}
					}
					else if (!isBuddy)
					{
						GenOnlineRequestBuddyAdd(profileID, nick);
					}
				}
				else if( controlID == buttonDeleteID )
				{
					if(!isGameSpyUser)
						break;
					if (isBuddy)
					{
						// delete the buddy

						GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
						if (pSocialInterface != nullptr)
						{
							pSocialInterface->RemoveFriend(profileID);
						}
					}
					else
					{
						GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
						if (pSocialInterface != nullptr)
						{
							pSocialInterface->RejectPendingRequest(profileID);
						}
					}

				}
				else if( controlID == buttonPlayID )
				{
					DEBUG_LOG(("buttonPlayID was pushed"));
				}
				else if( controlID == buttonIgnoreID )
				{
					GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
					if (pSocialInterface != nullptr)
					{
						if (pSocialInterface->IsUserIgnored(profileID))
						{
							pSocialInterface->UnignoreUser(profileID);
						}
						else
						{
							pSocialInterface->IgnoreUser(profileID);
						}
					}

					// TODO_SOCIAL: do this in a callback above
					GenOnlineUpdateBuddyInfo();
					GenOnlineRefreshIgnoreList();
					// repopulate our player listboxes now
					GenOnlinePopulateLobbyPlayerListbox();
				}
				else if( controlID == buttonStatsID )
				{
					DEBUG_LOG(("buttonStatsID was pushed"));

					GenOnlineSetLookAtPlayer(profileID, UnicodeString(from_utf8(nick.str()).c_str()));
					GameSpyOpenOverlay(GSOVERLAY_PLAYERINFO);
				}
				else if( controlID == buttonReportsID )
				{
					GenOnlineOpenMyReportsDialog();
				}
				else if (const std::optional<GenOnlineRealtime::SanctionType> staffAction = GenOnlineStaffMenuButtonType(control))
				{
					GenOnlineOpenPlaceSanctionDialog(*staffAction, profileID, UnicodeString(from_utf8(nick.str()).c_str()));
				}
				closeRightClickMenu(window);
				break;
			}
		default:
			return MSG_IGNORED;

	}
	return MSG_HANDLED;
}


// Every player menu uses the same labels, whatever the retail layout says.
static void GenOnlinePlayerMenuSetText( WindowLayout *layout, const char *button, const UnicodeString& text)
{
	AsciiString controlName;
	controlName.format("%s:%s", rcWindowFile(layout).str(), button);
	GameWindow *win = TheWindowManager->winGetWindowFromId(layout->getFirstWindow(), TheNameKeyGenerator->nameToKey(controlName));
	if (win != nullptr)
	{
		GadgetButtonSetText(win, text);
	}
}

void GenOnlineSetPlayerMenuText( WindowLayout *layout, AsciiString nick, GPProfile id)
{
	GenOnlineShowStaffMenuButtons(layout->getFirstWindow(), rcWindowFile(layout), id);
	GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocialInterface == nullptr)
	{
		return;
	}

	GenOnlinePlayerMenuSetText(layout, "ButtonStats", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfile", L"Profile"));
	GenOnlinePlayerMenuSetText(layout, "ButtonReports", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineMyReports", L"My reports"));
	if (rcWindowFile(layout).compareNoCase("RCNonBuddiesMenu.wnd") == 0)
	{
		GenOnlinePlayerMenuSetText(layout, "ButtonAdd", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOAddFriend", L"Add friend"));
	}
	GenOnlinePlayerMenuSetText(layout, "ButtonIgnore", UnicodeString(pSocialInterface->IsUserIgnored(id) ? L"Unblock" : L"Block"));
	if (pSocialInterface->IsUserFriend(id))
	{
		GenOnlinePlayerMenuSetText(layout, "ButtonDelete", UnicodeString(L"Remove friend"));
	}
}

// The player menu of a friend, a request or any other player, opened at the mouse and kept on screen.
void GenOnlineOpenPlayerMenu(int64_t userID, const UnicodeString& name, Int mouseX, Int mouseY)
{
	GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocialInterface == nullptr || userID <= 0)
	{
		return;
	}
	GenOnlineCloseRightClickMenus();
	const Bool isBuddy = pSocialInterface->IsUserFriend(userID);
	const Bool isRequest = !isBuddy && pSocialInterface->IsUserPendingRequest(userID);
	WindowLayout *rcLayout = TheWindowManager->winCreateLayout(isBuddy ? "Menus/GenOnlineRCBuddiesMenu.wnd" : isRequest ? "Menus/GenOnlineRCBuddyRequestMenu.wnd" : "Menus/GenOnlineRCNonBuddiesMenu.wnd");
	if (rcLayout == nullptr)
	{
		return;
	}
	rcMenu = rcLayout->getFirstWindow();
	rcLayout->runInit();
	rcMenu->winBringToTop();
	rcMenu->winHide(FALSE);

	ICoord2D rcSize, rcPos;
	rcMenu->winGetSize(&rcSize.x, &rcSize.y);
	rcPos.x = (std::min)(mouseX, (Int)TheDisplay->getWidth() - rcSize.x);
	rcPos.y = (std::min)(mouseY, (Int)TheDisplay->getHeight() - rcSize.y);
	rcMenu->winSetPosition(rcPos.x, rcPos.y);

	GameSpyRCMenuData *rcData = NEW GameSpyRCMenuData;
	rcData->m_id = (GPProfile)userID;
	rcData->m_nick = AsciiString(to_utf8(name.str()).c_str());
	rcData->m_itemType = isBuddy ? ITEM_BUDDY : isRequest ? ITEM_REQUEST : ITEM_NONBUDDY;
	GenOnlineSetPlayerMenuText(rcLayout, rcData->m_nick, rcData->m_id);
	UnicodeString title = GenOnlineRolePrefix(userID);
	title.concat(name);
	title.concat(GenOnlineTagText(userID));
	GenOnlineStyleContextMenu(rcMenu, title);
	rcMenu->winGetSize(&rcSize.x, &rcSize.y);
	rcPos.x = (std::min)(mouseX, (Int)TheDisplay->getWidth() - rcSize.x);
	rcPos.y = (std::min)(mouseY, (Int)TheDisplay->getHeight() - rcSize.y);
	rcMenu->winSetPosition(rcPos.x, rcPos.y);
	rcMenu->winSetUserData((void *)rcData);
	TheWindowManager->winSetLoneWindow(rcMenu);
}

static GameWindow *reportMenu = nullptr;
static int64_t reportMenuUser = 0;
static UnicodeString reportMenuName;
static std::function<void(const std::wstring &)> reportMenuNotify;

static WindowMsgHandledType GenOnlineMatchReportMenuSystem( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	switch (msg)
	{
		case GWM_DESTROY:
			if (reportMenu == window)
			{
				reportMenu = nullptr;
			}
			break;

		case GGM_CLOSE:
			GenOnlineCloseMatchReportMenu();
			break;

		case GBM_SELECTED:
		{
			const Int controlID = ((GameWindow *)mData1)->winGetWindowId();
			const int64_t userID = reportMenuUser;
			const std::function<void(const std::wstring &)> notify = reportMenuNotify;
			GenOnlineCloseMatchReportMenu();
			for (Int i = 0; i < GenOnlineRealtime::MATCH_REPORT_CATEGORY_COUNT; ++i)
			{
				AsciiString name;
				name.format("RCReportMenu.wnd:ButtonCategory%d", i);
				if (controlID == (Int)NAMEKEY(name))
				{
					ReportMatchUser(userID, i, notify);
					break;
				}
			}
			break;
		}

		default:
			return MSG_IGNORED;
	}
	return MSG_HANDLED;
}

void GenOnlineOpenMatchReportMenu( Int slot, const UnicodeString &playerName, Int x, Int y )
{
	GenOnlineOpenPlayerReportMenu(UserOfMatchSlot(slot), ShowsMatchReportForSlot(slot), playerName, x, y, [](const std::wstring &text)
		{
			if (TheInGameUI != nullptr)
			{
				TheInGameUI->message(L"%ls", text.c_str());
			}
		});
}

void GenOnlineOpenPlayerReportMenu( int64_t userID, Bool report, const UnicodeString &playerName, Int x, Int y,
	std::function<void(const std::wstring &)> notify )
{
	GenOnlineCloseMatchReportMenu();
	if (userID <= 0 || !report)
	{
		return;
	}
	WindowLayout *layout = TheWindowManager->winCreateLayout("Menus/GenOnlineRCReportMenu.wnd");
	if (layout == nullptr)
	{
		return;
	}
	GameWindow *menuWindow = layout->getFirstWindow();
	if (menuWindow == nullptr)
	{
		layout->destroyWindows();
		deleteInstance(layout);
		return;
	}
	menuWindow->winSetSystemFunc(GenOnlineMatchReportMenuSystem);
	for (Int i = 0; i < GenOnlineRealtime::MATCH_REPORT_CATEGORY_COUNT; ++i)
	{
		AsciiString name;
		name.format("RCReportMenu.wnd:ButtonCategory%d", i);
		GameWindow *button = TheWindowManager->winGetWindowFromId(menuWindow, NAMEKEY(name));
		if (button != nullptr)
		{
			GadgetButtonSetText(button, UnicodeString(from_utf8(GenOnlineRealtime::MatchReportCategoryAt(i).label).c_str()));
		}
	}
	GenOnlineStyleContextMenu(menuWindow, TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOReportPlayerTitle", L"Report %ls", playerName.str()));

	Int width, height;
	menuWindow->winGetSize(&width, &height);
	menuWindow->winSetPosition((std::min)(x, (Int)TheDisplay->getWidth() - width), (std::min)(y, (Int)TheDisplay->getHeight() - height));
	menuWindow->winBringToTop();
	menuWindow->winHide(FALSE);

	reportMenu = menuWindow;
	reportMenuUser = userID;
	reportMenuName = playerName;
	reportMenuNotify = std::move(notify);
	TheWindowManager->winSetLoneWindow(menuWindow);
}

Bool GenOnlineAnyPlayerMenuOpen()
{
	// the player menu of the lobby is held by the lobby screen alone and shares the system callback
	GameWindow *lone = TheWindowManager->winGetLoneWindow();
	const Bool loneMenu = lone != nullptr && lone->winGetSystemFunc() == GenOnlineBuddyOverlayRCMenuSystem;
	int64_t removeUser = 0;
	UnicodeString removeName;
	const Bool removeMenu = GenOnlineGameSetupRemoveMenuPlayer(lone, &removeUser, &removeName);
	return rcMenu != nullptr || messageMenu != nullptr || reportMenu != nullptr || loneMenu || removeMenu || GenOnlineCommunicatorMenuOpen();
}

Bool GenOnlineContextMenuPlayer(GameWindow *menu, int64_t *user, UnicodeString *name)
{
	if (menu == nullptr)
	{
		return FALSE;
	}
	if (menu == messageMenu && messageMenuAuthorID > 0)
	{
		*user = messageMenuAuthorID;
		*name = UnicodeString(from_utf8(messageMenuAuthorName.str()).c_str());
		return TRUE;
	}
	if (menu->winGetSystemFunc() == GenOnlineBuddyOverlayRCMenuSystem)
	{
		const GameSpyRCMenuData *data = (const GameSpyRCMenuData *)menu->winGetUserData();
		if (data != nullptr && data->m_id > 0)
		{
			*user = data->m_id;
			*name = UnicodeString(from_utf8(data->m_nick.str()).c_str());
			return TRUE;
		}
	}
	return FALSE;
}

void GenOnlineCloseMatchReportMenu()
{
	if (reportMenu != nullptr)
	{
		GameWindow *menu = reportMenu;
		reportMenu = nullptr;
		closeRightClickMenu(menu);
	}
	reportMenuUser = 0;
	reportMenuNotify = nullptr;
}
