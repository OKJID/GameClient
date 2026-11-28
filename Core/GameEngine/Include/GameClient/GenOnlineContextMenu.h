#pragma once

#include "Lib/BaseType.h"

class GameWindow;
class UnicodeString;

// Restyles a right click menu layout as one framed panel of flat rows under its title and resizes it, so the call goes
// after the menu texts are set and before the menu is placed.
void GenOnlineStyleContextMenu(GameWindow *menu, const UnicodeString &title);
