#pragma once

#include "Lib/BaseType.h"

class GameWindow;

typedef void (*GenOnlineLobbyFilterChangedFunc)();

// Creates the Filters button of the lobby game list as a child of parent, whose click opens a menu of filter toggles that save at once
// and call onChange so the game list filters again, while the lobby dock places the button.
GameWindow *GenOnlineLobbyFilterCreate(GameWindow *parent, GenOnlineLobbyFilterChangedFunc onChange);
// Closes the menu and forgets the windows, which the layout destroys with its other windows.
void GenOnlineLobbyFilterDestroy();
