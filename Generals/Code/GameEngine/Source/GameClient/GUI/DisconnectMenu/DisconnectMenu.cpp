/*
**	Command & Conquer Generals(tm)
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

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/DisconnectMenu.h"
#include "GameClient/GUICallbacks.h"
#include "Common/NameKeyGenerator.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "GameClient/Keyboard.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/NetworkInterface.h"

const char *const DisconnectMenu::m_playerNameTextControlFormat = "DisconnectScreen.wnd:StaticPlayer%dName";
const char *const DisconnectMenu::m_playerTimeoutTextControlFormat = "DisconnectScreen.wnd:StaticPlayer%dTimeout";
const char *const DisconnectMenu::m_playerVoteButtonControlFormat = "DisconnectScreen.wnd:ButtonKickPlayer%d";
const char *const DisconnectMenu::m_playerVoteCountControlFormat = "DisconnectScreen.wnd:StaticPlayer%dVotes";

// GenOnline @bugfix arcticdolphin 28/11/2026 Row windows are numbered from 1, and a missing row looks up as no window.
static NameKeyType playerControlKey(const char *format, Int slot)
{
	AsciiString name;
	name.format(format, slot + 1);
	return TheNameKeyGenerator->nameToKey(name);
}

const char *const DisconnectMenu::m_packetRouterTimeoutControlName = "DisconnectScreen.wnd:StaticPacketRouterTimeout";
const char *const DisconnectMenu::m_packetRouterTimeoutLabelControlName = "DisconnectScreen.wnd:StaticPacketRouterTimeoutLabel";
const char *const DisconnectMenu::m_textDisplayControlName = "DisconnectScreen.wnd:ListboxTextDisplay";

static const Color chatNormalColor =  GameMakeColor(255,0,0,255);

DisconnectMenu *TheDisconnectMenu = nullptr;

DisconnectMenu::DisconnectMenu() {
	m_disconnectManager = nullptr;
}

DisconnectMenu::~DisconnectMenu() {
#if defined(GENONLINE)
	// The network game ends with the menu. Its window must not stay up over the shell.
	if (TheWindowManager != nullptr) {
		hideScreen();
	}
#endif
}

void DisconnectMenu::init() {
	m_disconnectManager = nullptr;
	HideDisconnectWindow();
	m_menuState = DISCONNECTMENUSTATETYPE_SCREENOFF;
}

void DisconnectMenu::attachDisconnectManager(DisconnectManager *disconnectManager) {
	m_disconnectManager = disconnectManager;
}

void DisconnectMenu::showScreen() {
	HideDiplomacy();
	HideInGameChat();
	HideQuitMenu();
	ShowDisconnectWindow();
	m_menuState = DISCONNECTMENUSTATETYPE_SCREENON;
}

void DisconnectMenu::hideScreen() {
	HideDisconnectWindow();
	// The chat entry had the focus and ate a Ctrl release, which left the game in force attack mode.
	TheInGameUI->setForceAttackMode(TheKeyboard->isCtrl());
	m_menuState = DISCONNECTMENUSTATETYPE_SCREENOFF;
}

void DisconnectMenu::setPlayerName(Int playerNum, UnicodeString name) {
	NameKeyType id = playerControlKey(m_playerNameTextControlFormat, playerNum);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);

	if (control != nullptr) {
		if (!name.isEmpty()) {
			GadgetStaticTextSetText(control, name);
//			showPlayerControls(playerNum);
		}
	}

	id = playerControlKey(m_playerTimeoutTextControlFormat, playerNum);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);

	if (control != nullptr) {
		if (!name.isEmpty()) {
			GadgetStaticTextSetText(control, L"");
		}
	}

	if (!name.isEmpty()) {
		showPlayerControls(playerNum);
	} else {
		hidePlayerControls(playerNum);
	}
}

void DisconnectMenu::setPlayerTimeoutTime(Int playerNum, time_t newTime) {
	NameKeyType id = playerControlKey(m_playerTimeoutTextControlFormat, playerNum);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);

	char str[33]; // itoa uses a max of 33 bytes.
	itoa(newTime, str, 10);
	AsciiString asciiNum;
	asciiNum.set(str);
	UnicodeString uninum;
	uninum.translate(asciiNum);
	if (control != nullptr) {
		GadgetStaticTextSetText(control, uninum);
	}
}

void DisconnectMenu::showPlayerControls(Int slot) {
	NameKeyType id = playerControlKey(m_playerNameTextControlFormat, slot);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(FALSE);
	}

	id = playerControlKey(m_playerTimeoutTextControlFormat, slot);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(FALSE);
	}

	id = playerControlKey(m_playerVoteButtonControlFormat, slot);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(FALSE);
		// Disallow voting for 2-player games.  Cheating punk.
		if ( TheGameInfo && TheGameInfo->getNumPlayers() < 3 )
		{
			control->winEnable(FALSE);
		}
		else
		{
			control->winEnable(TRUE);
		}
	}

	id = playerControlKey(m_playerVoteCountControlFormat, slot);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(FALSE);
	}
}

void DisconnectMenu::hidePlayerControls(Int slot) {
	NameKeyType id = playerControlKey(m_playerNameTextControlFormat, slot);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(TRUE);
	}

	id = playerControlKey(m_playerTimeoutTextControlFormat, slot);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(TRUE);
	}

	id = playerControlKey(m_playerVoteButtonControlFormat, slot);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(TRUE);
		// Disallow voting for 2-player games.  Cheating punk.
		if ( TheGameInfo && TheGameInfo->getNumPlayers() < 3 )
		{
			control->winEnable(FALSE);
		}
		else
		{
			control->winEnable(TRUE);
		}
	}

	id = playerControlKey(m_playerVoteCountControlFormat, slot);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);
	if (control != nullptr) {
		control->winHide(TRUE);
	}
}

void DisconnectMenu::showPacketRouterTimeout() {
	NameKeyType id = TheNameKeyGenerator->nameToKey(m_packetRouterTimeoutLabelControlName);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);

	if (control != nullptr) {
		control->winHide(FALSE);
	}

	id = TheNameKeyGenerator->nameToKey(m_packetRouterTimeoutControlName);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);

	if (control != nullptr) {
		GadgetStaticTextSetText(control, L""); // start it off with a blank string.
		control->winHide(FALSE);
	}
}

void DisconnectMenu::hidePacketRouterTimeout() {
	NameKeyType id = TheNameKeyGenerator->nameToKey(m_packetRouterTimeoutLabelControlName);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);

	if (control != nullptr) {
		control->winHide(TRUE);
	}

	id = TheNameKeyGenerator->nameToKey(m_packetRouterTimeoutControlName);
	control = TheWindowManager->winGetWindowFromId(nullptr, id);

	if (control != nullptr) {
		control->winHide(TRUE);
	}
}

void DisconnectMenu::setPacketRouterTimeoutTime(time_t newTime) {
	NameKeyType id = TheNameKeyGenerator->nameToKey(m_packetRouterTimeoutControlName);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);

	char str[33]; // itoa uses a max of 33 bytes.
	itoa(newTime, str, 10);
	AsciiString asciiNum;
	asciiNum.set(str);
	UnicodeString uninum;
	uninum.translate(asciiNum);
	if (control != nullptr) {
		GadgetStaticTextSetText(control, uninum);
	}
}

void DisconnectMenu::sendChat(UnicodeString text) {
	TheNetwork->sendDisconnectChat(text);
}

void DisconnectMenu::showChat(UnicodeString text) {
	NameKeyType displayID = TheNameKeyGenerator->nameToKey(m_textDisplayControlName);
	GameWindow *displayControl = TheWindowManager->winGetWindowFromId(nullptr, displayID);

	if (displayControl != nullptr) {
		GadgetListBoxAddEntryText(displayControl, text, chatNormalColor, -1, -1);
	}
}

void DisconnectMenu::quitGame() {
	TheNetwork->quitGame();
}

void DisconnectMenu::removePlayer(Int slot, UnicodeString playerName) {
	hidePlayerControls(slot);

	NameKeyType displayID = TheNameKeyGenerator->nameToKey(m_textDisplayControlName);
	GameWindow *displayControl = TheWindowManager->winGetWindowFromId(nullptr, displayID);

	UnicodeString text;
//	UnicodeString name;
//	name.translate(playerName);
	text.format(TheGameText->fetch("Network:PlayerLeftGame"), playerName.str());

	if (displayControl != nullptr) {
		GadgetListBoxAddEntryText(displayControl, text, chatNormalColor, -1, -1);
	}
}

void DisconnectMenu::voteForPlayer(Int slot) {
	DEBUG_LOG(("Casting vote for disconnect slot %d", slot));
	TheNetwork->voteForPlayerDisconnect(slot); // Do this next.
}

void DisconnectMenu::updateVotes(Int slot, Int votes) {
	NameKeyType id = playerControlKey(m_playerVoteCountControlFormat, slot);
	GameWindow *control = TheWindowManager->winGetWindowFromId(nullptr, id);

	if (control != nullptr) {
		char votestr[16];
		itoa(votes, votestr, 10);
		AsciiString asciivotes;
		asciivotes.set(votestr);
		UnicodeString unistr;
		unistr.translate(asciivotes);

		GadgetStaticTextSetText(control, unistr);
	}
}
