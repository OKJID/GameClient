#pragma once

#include "Lib/BaseType.h"

class GameWindow;
class LANGameInfo;

// GenOnline @feature arcticdolphin 11/12/2026 The LAN lobby takes the dock, the game cards and the clear button of the online lobby.
void GenOnlineLanLobbyInit(GameWindow *nameEntry, GameWindow *games, GameWindow *players, GameWindow *chat, GameWindow *chatEntry,
	GameWindow *chatSend);
void GenOnlineLanLobbyShutdown();
LANGameInfo *GenOnlineLanGameAtRow(GameWindow *games, Int row);
// The accept buttons of the LAN setup rows draw the ready boxes of the online setup; the array stays valid while the screen is open.
void GenOnlineLanReadyBoxes(GameWindow *const *buttons, Int count);
