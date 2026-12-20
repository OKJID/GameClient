#pragma once

#include "Lib/BaseType.h"

class GameWindow;
class Player;

// The Report and Block buttons of the score screen rows keep the user of each player from the time the rows are filled,
// since the game data of the match is cleared once the score screen opens.

// Hides every row button and forgets the rows, and a null parent only forgets them for the score screen shutdown.
void GenOnlineScoreActionsReset(GameWindow *parent);
// Remembers the player shown in row. onlineMatch is false for skirmish, LAN, campaign and replay score screens.
void GenOnlineScoreActionsSetRow(Int row, Player *player, Bool onlineMatch);
// Shows the buttons of the rows that offer them and keeps the Block labels and the Report visibility current.
void GenOnlineScoreActionsUpdate();
// Handles a click on a row button, true when control was one.
Bool GenOnlineScoreActionsSelected(GameWindow *control);
