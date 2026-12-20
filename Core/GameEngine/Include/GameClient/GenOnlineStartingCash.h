#pragma once

#include "Lib/BaseType.h"

class GameWindow;
class UnicodeString;

// GenOnline @feature arcticdolphin 11/12/2026 One typed starting cash field for the online, skirmish and LAN setup screens.
// The field takes any amount, its drop-down lists the INI amounts.
void GenOnlineStartingCashSetup(GameWindow *combo);
// Shows the amount as a plain number unless the field already shows it.
void GenOnlineStartingCashShow(GameWindow *combo, UnsignedInt value);
// The digits of the field rounded to the nearest 5000, or 0 when it holds none.
UnsignedInt GenOnlineStartingCashParse(const UnicodeString &text);
// TRUE once when the typing focus leaves the field, so a typed amount applies as Enter does.
Bool GenOnlineStartingCashLeft(GameWindow *combo, Bool &focused);

// The camera height field of the skirmish and LAN setup screens, as on the online setup screen: its label and a number entry.
void GenOnlineCameraFieldSetup(GameWindow *label, GameWindow *entry);
// Gives the column headings and the starting cash label of a skirmish or LAN setup the look of the lobby section labels,
// as on the online setup. The starting cash label has no name in the layout, so it is found by its text.
void GenOnlineStyleSetupHeadings(GameWindow *parent, const char *layoutName);
// Shows the limit unless the field already shows it, 0 shows the default limit.
void GenOnlineCameraFieldShow(GameWindow *entry, Int height);
// The typed limit moved into the accepted range, or current when the field is empty.
Int GenOnlineCameraFieldRead(GameWindow *entry, Int current);
// TRUE once when the typing focus leaves the field.
Bool GenOnlineFieldLeft(GameWindow *field, Bool &focused);
