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

// FILE: InGameChat.cpp ///////////////////////////////////////////////////////////////////////
// Author: Matthew D. Campbell - June 2002
// Desc: GUI callbacks for the in-game chat entry
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include <wctype.h>

#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameClient/DisconnectMenu.h"
#include "GameClient/GameWindow.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameClient.h"
#include "GameClient/GameText.h"
#if defined(GENONLINE)
#include "GameClient/GUI/ChatCompletionSets.h"
#include "GameClient/GenOnlineWhisper.h"
#endif
#include "GameClient/GUICallbacks.h"
#include "GameClient/InGameUI.h"
#include "GameClient/LanguageFilter.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/NetworkInterface.h"

static GameWindow *chatWindow = nullptr;
static GameWindow *chatTextEntry = nullptr;
static GameWindow *chatTypeStaticText = nullptr;
static UnicodeString s_savedChat;
static InGameChatType inGameChatType;

#if defined(GENONLINE)
static ChatTabCycler s_inGameChatCycler;
static int64_t s_whisperPeer = -1;
static UnicodeString s_whisperName;

#include "../GenOnlineGame.h"
extern GenOnlineGame* TheGenOnlineGame;
#include "GameNetwork/GenOnline/GenOnlineModeration.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeDirectMessages.h"
#include "GameClient/GenOnlineMenus.h"

#endif
// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void ShowInGameChat( Bool immediate )
{
#if defined(GENONLINE)
	// GenOnline @feature arcticdolphin 01/12/2026 A replay opens the chat line only in whisper mode.
	if (TheGameLogic->isInReplayGame() && s_whisperPeer < 0)
		return;
#else
	if (TheGameLogic->isInReplayGame())
		return;
#endif

	if (TheInGameUI->isQuitMenuVisible())
		return;

	if (TheDisconnectMenu && TheDisconnectMenu->isScreenVisible())
		return;

	if (chatWindow)
	{
		chatWindow->winHide(FALSE);
		chatWindow->winEnable(TRUE);
		chatTextEntry->winHide(FALSE);
		chatTextEntry->winEnable(TRUE);
		GadgetTextEntrySetText( chatTextEntry, s_savedChat );
		s_savedChat.clear();
	}
	else
	{
		chatWindow = TheWindowManager->winCreateFromScript( "InGameChat.wnd" );

		static NameKeyType textEntryChatID = TheNameKeyGenerator->nameToKey( "InGameChat.wnd:TextEntryChat" );
		chatTextEntry = TheWindowManager->winGetWindowFromId( nullptr, textEntryChatID );
		GadgetTextEntrySetText( chatTextEntry, UnicodeString::TheEmptyString );
#if defined(GENONLINE)
		GadgetTextEntrySetCompletionEnabled( chatTextEntry, TRUE );
#endif

		static NameKeyType chatTypeStaticTextID = TheNameKeyGenerator->nameToKey( "InGameChat.wnd:StaticTextChatType" );
		chatTypeStaticText = TheWindowManager->winGetWindowFromId( nullptr, chatTypeStaticTextID );
	}
#if defined(GENONLINE)
	s_inGameChatCycler.Reset();
#endif
	TheWindowManager->winSetFocus( chatTextEntry );
	SetInGameChatType( INGAME_CHAT_EVERYONE );
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void ResetInGameChat()
{
	if(chatWindow)
		TheWindowManager->winDestroy( chatWindow );
	chatWindow = nullptr;
	chatTextEntry = nullptr;
	chatTypeStaticText = nullptr;
	s_savedChat.clear();
#if defined(GENONLINE)
	s_whisperPeer = -1;
#endif
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void HideInGameChat( Bool immediate )
{
#if defined(GENONLINE)
	s_whisperPeer = -1;
#endif
	if (chatWindow)
	{
		s_savedChat = GadgetTextEntryGetText( chatTextEntry );
		chatWindow->winHide(TRUE);
		chatWindow->winEnable(FALSE);
		chatTextEntry->winHide(TRUE);
		chatTextEntry->winEnable(FALSE);
		TheWindowManager->winSetFocus( nullptr );
	}
	TheWindowManager->winSetFocus( nullptr );
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void SetInGameChatType( InGameChatType chatType )
{
	inGameChatType = chatType;
#if defined(GENONLINE)
	// GenOnline @feature arcticdolphin 01/12/2026 Whisper mode keeps its label until the line closes.
	if (chatTypeStaticText && s_whisperPeer >= 0)
	{
		UnicodeString label;
		label.format(L"To %ls:", s_whisperName.str());
		GadgetStaticTextSetText( chatTypeStaticText, label );
		return;
	}
#endif
	if (chatTypeStaticText)
	{
		switch (inGameChatType)
		{
		case INGAME_CHAT_EVERYONE:
#if defined(GENONLINE)
			// GenOnline @feature arcticdolphin 02/12/2026 An observer with chat.observer_everyone reaches the players too.
			if (ThePlayerList->getLocalPlayer()->isPlayerActive() || LocalObserverChatsToEveryone())
#else
			if (ThePlayerList->getLocalPlayer()->isPlayerActive())
#endif
				GadgetStaticTextSetText( chatTypeStaticText, TheGameText->fetch("Chat:Everyone") );
			else
				GadgetStaticTextSetText( chatTypeStaticText, TheGameText->fetch("Chat:Observers") );
			break;
		case INGAME_CHAT_ALLIES:
			GadgetStaticTextSetText( chatTypeStaticText, TheGameText->fetch("Chat:Allies") );
			break;
		case INGAME_CHAT_PLAYERS:
			GadgetStaticTextSetText( chatTypeStaticText, TheGameText->fetch("Chat:Players") );
			break;
		}
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
Bool IsInGameChatActive() {
	if (chatWindow != nullptr) {
		if (chatWindow->winIsHidden() == FALSE) {
			return TRUE;
		}
	}
	return FALSE;
}

// Slash commands -------------------------------------------------------------------------
extern "C" {
int getQR2HostingStatus();
}
extern int isThreadHosting;

Bool handleInGameSlashCommands(UnicodeString uText)
{
	AsciiString message;
	message.translate(uText);

	if (message.getCharAt(0) != '/')
	{
		return FALSE; // not a slash command
	}

	AsciiString remainder = message.str() + 1;
	AsciiString token;
	remainder.nextToken(&token);
	token.toLower();

	if (token == "host")
	{
		UnicodeString s;
		s.format(L"Hosting qr2:%d thread:%d", getQR2HostingStatus(), isThreadHosting);
		TheInGameUI->message(s);
		return TRUE; // was a slash command
	}

	return FALSE; // not a slash command
}

#if defined(GENONLINE)
// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
static void SendInGameChatLine( UnicodeString msg, InGameChatType chatType )
{
	// GenOnline @feature arcticdolphin 28/11/2026 A moderator mute holds back the in-game lines of an online game.
	const std::wstring blockedText = OwnMatchChatBlockedText();
	if (!blockedText.empty())
	{
		TheInGameUI->message(L"%ls", blockedText.c_str());
		return;
	}

	const Player *localPlayer = ThePlayerList->getLocalPlayer();
	Int playerMask = 0;

	for (Int i=0; i<MAX_SLOTS; ++i)
	{
		const Player *player = ThePlayerList->getPlayerFromSlotIndex(i);
		if (player && localPlayer)
		{
			switch (chatType)
			{
			case INGAME_CHAT_EVERYONE:
				if (!TheGameInfo->getConstSlot(i)->isMuted())
					playerMask |= (1<<i);
				break;
			case INGAME_CHAT_ALLIES:
				if ( (player->getRelationship(localPlayer->getDefaultTeam()) == ALLIES &&
					localPlayer->getRelationship(player->getDefaultTeam()) == ALLIES) || player==localPlayer )
					playerMask |= (1<<i);
				break;
			case INGAME_CHAT_PLAYERS:
				if ( player == localPlayer )
					playerMask |= (1<<i);
				break;
			}
		}
	}
	// GenOnline @feature arcticdolphin 28/11/2026 A sent line goes out as written and each receiver decides the filter.
	TheNetwork->sendChat(msg, playerMask);

	// GenOnline @feature arcticdolphin 28/11/2026 The service gets a copy of each sent line for moderation after the line went out.
	GenOnlineRealtime::MatchChatScope scope = GenOnlineRealtime::MatchChatScope::Everyone;
	if (chatType == INGAME_CHAT_ALLIES)
		scope = GenOnlineRealtime::MatchChatScope::Allies;
	else if (chatType == INGAME_CHAT_PLAYERS)
		scope = GenOnlineRealtime::MatchChatScope::Self;
	MirrorMatchChatLine(msg.str(), scope, playerMask);
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GenOnlineWhisperOpen( int64_t peerID )
{
	if (TheGameLogic == nullptr || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame())
		return;
	if (GenOnlineIsPrivateMessageBlockedInMatch( peerID ))
	{
		TheInGameUI->messageNoFormat( UnicodeString(GenOnlineRealtime::MATCH_PRIVATE_MESSAGE_TEXT) );
		return;
	}

	GenOnlineWhisperPeerName( peerID, s_whisperName );
	s_whisperPeer = peerID;
	ShowInGameChat( FALSE );
	if (!IsInGameChatActive())
		s_whisperPeer = -1;
}

void GenOnlineMatchChatOpen( Int chatType )
{
	if (TheGameLogic == nullptr || !TheGameLogic->isInMultiplayerGame() || TheGameLogic->isInReplayGame())
		return;

	s_whisperPeer = -1;
	ShowInGameChat( FALSE );
	SetInGameChatType( (InGameChatType)chatType );
}

static void EnterWhisperMode( int64_t peerID, const std::wstring& name )
{
	s_whisperPeer = peerID;
	s_whisperName = UnicodeString(name.c_str());
	SetInGameChatType( inGameChatType );
}

// Handles /w, /r and the lines of whisper mode. Returns TRUE when the line was consumed and sets stayOpen when the entry stays open.
static Bool HandleWhisperEntry( const UnicodeString& msg, Bool& stayOpen )
{
	stayOpen = s_whisperPeer >= 0;
	std::wstring command, name, body;
	if (!ParseWhisperCommand( std::wstring(msg.str()), command, name, body ))
	{
		if (s_whisperPeer < 0)
			return FALSE;
		if (msg.isEmpty())
		{
			stayOpen = FALSE;
			return TRUE;
		}
		if (!handleInGameSlashCommands(msg))
			GenOnlineWhisperSend( s_whisperPeer, msg );
		return TRUE;
	}

	int64_t peerID = -1;
	std::wstring peerName;
	if (command == L"r")
	{
		if (!GenOnlineWhisperLastPeer( peerID, peerName ))
		{
			TheInGameUI->messageNoFormat( UnicodeString(L"Nobody has sent you a private message yet.") );
			return TRUE;
		}
	}
	else if (name.empty())
	{
		TheInGameUI->messageNoFormat( UnicodeString(L"Use /w name text to send a private message.") );
		return TRUE;
	}
	else if (!GenOnlineWhisperFindPeer( name, peerID, peerName ))
	{
		UnicodeString unknown;
		unknown.format(L"No friend or conversation named %ls.", name.c_str());
		TheInGameUI->messageNoFormat( unknown );
		return TRUE;
	}
	if (GenOnlineIsPrivateMessageBlockedInMatch( peerID ))
	{
		TheInGameUI->messageNoFormat( UnicodeString(GenOnlineRealtime::MATCH_PRIVATE_MESSAGE_TEXT) );
		stayOpen = FALSE;
		return TRUE;
	}

	if (body.empty())
	{
		EnterWhisperMode( peerID, peerName );
		stayOpen = TRUE;
	}
	else
	{
		GenOnlineWhisperSend( peerID, UnicodeString(body.c_str()) );
	}
	return TRUE;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
Bool SubmitInGameChatLine( const UnicodeString& text, InGameChatType chatType )
{
	if (TheGameLogic == nullptr || TheGameLogic->isInReplayGame() || !TheGameLogic->isInMultiplayerGame())
		return FALSE;
	if (TheGenOnlineGame == nullptr || TheNetwork == nullptr || ThePlayerList == nullptr || ThePlayerList->getLocalPlayer() == nullptr)
		return FALSE;

	UnicodeString msg = text;
	msg.trim();
	if (msg.isEmpty())
		return FALSE;

	// same order as the typed line: slash commands first
	if (handleInGameSlashCommands(msg))
		return TRUE;

	SendInGameChatLine( msg, chatType );
	return TRUE;
}

#endif
// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void ToggleInGameChat( Bool immediate )
{
	static Bool justHid = false;
	if (justHid)
	{
		justHid = false;
		return;
	}

#if defined(GENONLINE)
	const Bool whispering = s_whisperPeer >= 0;
	if (TheGameLogic->isInReplayGame() && !whispering)
		return;

	if (TheGenOnlineGame == nullptr && !whispering)
#else
	if (TheGameLogic->isInReplayGame())
		return;

	if (!TheGameInfo->isMultiPlayer() && TheGlobalData->m_netMinPlayers)
#endif
		return;

	if (chatWindow)
	{
		Bool show = chatWindow->winIsHidden();
		if (show)
			ShowInGameChat( immediate );
		else
		{
			if (chatTextEntry)
			{
				// Send what is there, clear it out, and hide the window
				UnicodeString msg = GadgetTextEntryGetText( chatTextEntry );
				msg.trim();
#if defined(GENONLINE)
				Bool stayOpen = FALSE;
				if (HandleWhisperEntry( msg, stayOpen ))
				{
					GadgetTextEntrySetText( chatTextEntry, UnicodeString::TheEmptyString );
					if (stayOpen)
					{
						TheWindowManager->winSetFocus( chatTextEntry );
						justHid = !TheGameLogic->isInReplayGame();
					}
					else
					{
						HideInGameChat( immediate );
						justHid = !TheGameLogic->isInReplayGame();
					}
					return;
				}
#endif
				if (!msg.isEmpty() && !handleInGameSlashCommands(msg))
				{
#if defined(GENONLINE)
					SendInGameChatLine( msg, inGameChatType );
#else
					const Player *localPlayer = ThePlayerList->getLocalPlayer();
					Int playerMask = 0;

					for (Int i=0; i<MAX_SLOTS; ++i)
					{
						const Player *player = ThePlayerList->getPlayerFromSlotIndex(i);
						if (player && localPlayer)
						{
							switch (inGameChatType)
							{
							case INGAME_CHAT_EVERYONE:
								if (!TheGameInfo->getConstSlot(i)->isMuted())
									playerMask |= (1<<i);
								break;
							case INGAME_CHAT_ALLIES:
								if ( (player->getRelationship(localPlayer->getDefaultTeam()) == ALLIES &&
									localPlayer->getRelationship(player->getDefaultTeam()) == ALLIES) || player==localPlayer )
									playerMask |= (1<<i);
								break;
							case INGAME_CHAT_PLAYERS:
								if ( player == localPlayer )
									playerMask |= (1<<i);
								break;
							}
						}
					}
					TheLanguageFilter->filterLine(msg);
					TheNetwork->sendChat(msg, playerMask);
#endif
				}
				GadgetTextEntrySetText( chatTextEntry, UnicodeString::TheEmptyString );
				HideInGameChat( immediate );
				justHid = true;
			}
		}
	}
	else
	{
		ShowInGameChat( immediate );
	}
}


//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType InGameChatInput( GameWindow *window, UnsignedInt msg,
																			WindowMsgData mData1, WindowMsgData mData2 )
{

	switch( msg )
	{

		// --------------------------------------------------------------------------------------------
		case GWM_CHAR:
		{
			UnsignedByte key = mData1;
//			UnsignedByte state = mData2;

			switch( key )
			{

				// ----------------------------------------------------------------------------------------
				case KEY_ESC:
				{
					HideInGameChat();
					return MSG_HANDLED;
					//return MSG_IGNORED;
				}

			}

			return MSG_HANDLED;

		}

	}

	return MSG_IGNORED;

}

#if defined(GENONLINE)
// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
static void BuildInGameChatCompletionContext( ChatCompletionContext& context, const std::wstring& text )
{
	// GenOnline @feature arcticdolphin 01/12/2026 The name after /w completes over friends and open conversations.
	if (text.size() >= 3 && text[0] == L'/' && towlower(text[1]) == L'w' && text[2] == L' ')
	{
		GenOnlineWhisperNames(context.names);
		return;
	}

	static ChatCommandRegistry s_commands;
	static Bool s_commandsBuilt = FALSE;
	if (!s_commandsBuilt)
	{
		BuildInGameChatCommands(s_commands);
		s_commandsBuilt = TRUE;
	}
	context.commands = &s_commands;

	if (TheGameInfo == nullptr)
		return;

	const Int localSlot = TheGameInfo->getLocalSlotNum();
	for (Int i=0; i<MAX_SLOTS; ++i)
	{
		const GameSlot *slot = TheGameInfo->getConstSlot(i);
		if (slot == nullptr || i == localSlot || !slot->isHuman())
			continue;

		AppendChatName(context.names, std::wstring(slot->getName().str()), std::wstring());
	}
}

static void UpdateInGameChatCompletionHint()
{
	s_inGameChatCycler.Reset();
	const std::wstring text = GadgetTextEntryGetText( chatTextEntry ).str();
	ChatCompletionContext context;
	BuildInGameChatCompletionContext(context, text);
	GadgetTextEntrySetCompletionHint( chatTextEntry, UnicodeString(ChatCompletionHint(text, context).c_str()) );
}

static void CompleteInGameChat( Bool reverse )
{
	std::wstring text = GadgetTextEntryGetText( chatTextEntry ).str();
	ChatCompletionContext context;
	BuildInGameChatCompletionContext(context, text);
	if (!s_inGameChatCycler.Complete(text, context, reverse != FALSE))
		return;

	GadgetTextEntrySetText( chatTextEntry, UnicodeString(text.c_str()) );
	GadgetTextEntrySetCompletionHint( chatTextEntry, UnicodeString(ChatCompletionHint(text, context).c_str()) );
}

#endif
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType InGameChatSystem( GameWindow *window, UnsignedInt msg,
																			 WindowMsgData mData1, WindowMsgData mData2 )
{
	switch( msg )
	{
		//---------------------------------------------------------------------------------------------
		case GGM_FOCUS_CHANGE:
		{
//			Bool focus = (Bool) mData1;
			//if (focus)
				//TheWindowManager->winSetGrabWindow( chatTextEntry );
			break;
		}

		//---------------------------------------------------------------------------------------------
		case GWM_INPUT_FOCUS:
		{
			// if we're givin the opportunity to take the keyboard focus we must say we want it
			if( mData1 == TRUE )
				*(Bool *)mData2 = TRUE;

			return MSG_HANDLED;
		}

#if defined(GENONLINE)
		//---------------------------------------------------------------------------------------------
		case GEM_UPDATE_TEXT:
		{
			if (chatTextEntry == nullptr || (GameWindow *)mData1 != chatTextEntry)
				return MSG_IGNORED;

			UpdateInGameChatCompletionHint();
			break;
		}

		//---------------------------------------------------------------------------------------------
		case GEM_TAB_COMPLETE:
		{
			if (chatTextEntry == nullptr || (GameWindow *)mData1 != chatTextEntry)
				return MSG_IGNORED;

			CompleteInGameChat( mData2 != 0 );
			break;
		}

#endif
		//---------------------------------------------------------------------------------------------
		case GEM_EDIT_DONE:
		{
#if defined(GENONLINE)
			s_inGameChatCycler.Reset();
#endif
			ToggleInGameChat();
			//HideInGameChat();

			break;

		}

		//---------------------------------------------------------------------------------------------
		case GBM_SELECTED:
		{
			GameWindow *control = (GameWindow *)mData1;
			static NameKeyType buttonClearID = TheNameKeyGenerator->nameToKey( "InGameChat.wnd:ButtonClear" );
			if (control && control->winGetWindowId() == buttonClearID)
			{
				if (chatTextEntry)
					GadgetTextEntrySetText( chatTextEntry, UnicodeString::TheEmptyString );
				s_savedChat.clear();
			}
			break;

		}

		//---------------------------------------------------------------------------------------------
		default:
			return MSG_IGNORED;

	}

	return MSG_HANDLED;

}

