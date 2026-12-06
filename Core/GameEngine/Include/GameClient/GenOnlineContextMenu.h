#pragma once

#include "Lib/BaseType.h"

class GameWindow;
class UnicodeString;

// TRUE while any player menu is open: a right click menu, the report and staff menu, or a menu of the communicator. The hover card of a player
// shows only while none is open, and opening a menu hides the card.
Bool GenOnlineAnyPlayerMenuOpen();

// Restyles a right click menu layout as one framed panel of flat rows under its title and resizes it, so the call goes
// after the menu texts are set and before the menu is placed.
void GenOnlineStyleContextMenu(GameWindow *menu, const UnicodeString &title);
