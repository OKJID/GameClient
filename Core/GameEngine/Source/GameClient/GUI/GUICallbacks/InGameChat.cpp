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

#include "../GenOnlineGame.h"
extern GenOnlineGame* TheGenOnlineGame;
#include "GameNetwork/GenOnline/GenOnlineModeration.h"

#endif
// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void ShowInGameChat( Bool immediate )
{
	if (TheGameLogic->isInReplayGame())
		return;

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
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void HideInGameChat( Bool immediate )
{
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
	if (chatTypeStaticText)
	{
		switch (inGameChatType)
		{
		case INGAME_CHAT_EVERYONE:
			if (ThePlayerList->getLocalPlayer()->isPlayerActive())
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

	if (TheGameLogic->isInReplayGame())
		return;

#if defined(GENONLINE)
	if (TheGenOnlineGame == nullptr)
#else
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
static void BuildInGameChatCompletionContext( ChatCompletionContext& context )
{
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
	ChatCompletionContext context;
	BuildInGameChatCompletionContext(context);
	const std::wstring text = GadgetTextEntryGetText( chatTextEntry ).str();
	GadgetTextEntrySetCompletionHint( chatTextEntry, UnicodeString(ChatCompletionHint(text, context).c_str()) );
}

static void CompleteInGameChat( Bool reverse )
{
	ChatCompletionContext context;
	BuildInGameChatCompletionContext(context);
	std::wstring text = GadgetTextEntryGetText( chatTextEntry ).str();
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

