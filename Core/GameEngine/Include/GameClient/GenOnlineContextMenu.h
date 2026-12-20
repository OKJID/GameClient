#pragma once

#include "Lib/BaseType.h"

#include <cstdint>

class GameWindow;
class UnicodeString;

// TRUE while any player menu is open: a right click menu, the report and staff menu, or a menu of the communicator. The hover card of a player
// shows only while none is open, and opening a menu hides the card.
Bool GenOnlineAnyPlayerMenuOpen();

// Gives the player a right click menu is about, which shows as a card above its entries, and returns FALSE for a menu that is not about a player.
Bool GenOnlineContextMenuPlayer(GameWindow *menu, int64_t *user, UnicodeString *name);

// Gives the player of the slot the game setup remove menu is open for, and returns FALSE for any other menu.
Bool GenOnlineGameSetupRemoveMenuPlayer(GameWindow *menu, int64_t *user, UnicodeString *name);

// Restyles a right click menu layout as one framed panel of flat rows under its title and resizes it, so the call goes
// after the menu texts are set and before the menu is placed.
void GenOnlineStyleContextMenu(GameWindow *menu, const UnicodeString &title);
