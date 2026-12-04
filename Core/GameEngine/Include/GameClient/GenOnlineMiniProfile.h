#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"

#include <string>
#include <vector>

class DisplayString;
class PSPlayerStats;

// The mini profile of a player: the persona of the welcome screen, the name, the presence and the stats. The user
// section shows it for the local player and the hover card shows it for a player under the mouse in the online menus.

struct GenOnlineProfileLine
{
	UnicodeString label;
	UnicodeString value;
};

struct GenOnlinePlayerCardInfo
{
	int64_t user = -1;
	UnicodeString name;
	// A presence of the user section dots, or empty for a player whose presence is not known.
	std::string presence;
	UnicodeString activity;
	// Lines the menu adds below the stats, such as the connection of a game setup slot.
	std::vector<GenOnlineProfileLine> lines;
};

// Draws the persona in a square, the new player image while the stats are not known.
void GenOnlineDrawPersona(const PSPlayerStats *stats, Int x, Int y, Int size);

// Draws rating, monthly rating and win rate as three columns and returns the bottom of the row.
Int GenOnlineDrawProfileStats(const PSPlayerStats *stats, DisplayString *value, DisplayString *label, Int left, Int top, Int right);

// Draws a count as a value over a small label, centred in the cell, with "-" for a negative count that is not known.
void GenOnlineDrawCountStat(DisplayString *value, DisplayString *label, Int count, const UnicodeString &labelText, Int left, Int top, Int right, Int bottom);

// Shows the hover card of a player beside the screen rectangle under the mouse. The card waits a moment before it
// shows and hides once the mouse leaves the rectangle.
void GenOnlineShowPlayerCard(const GenOnlinePlayerCardInfo &info, Int left, Int top, Int right, Int bottom);
void GenOnlineHidePlayerCard();

// TRUE while the hover card is drawn, which starts once its show delay passed.
Bool GenOnlinePlayerCardShown();
