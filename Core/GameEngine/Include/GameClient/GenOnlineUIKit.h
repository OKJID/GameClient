#pragma once

#include "Lib/BaseType.h"
#include "GameClient/Color.h"

class GameWindow;

// These functions draw the UI kit art of the theme for the controls the GenOnline menus draw themselves, so those
// controls match the layout controls in Zero Hour and in Generals.

// Draws the text button art, lit under the mouse.
void GenOnlineDrawKitButton(Int left, Int top, Int width, Int height, Bool lit);

// Draws the tab art of the radio buttons: the open tab as the front card of its page, the hover fill under the mouse. Tabs sit
// edge to edge and a plain end leaves out its side line, so each seam carries one line.
void GenOnlineDrawKitTab(Int left, Int top, Int width, Int height, Bool open, Bool lit, Bool plainLeft = FALSE, Bool plainRight = FALSE);

// Gives a layout tab plain or lined ends in its closed states, so each seam between two tabs carries one line.
void GenOnlineSetKitTabEnds(GameWindow *tab, Bool plainLeft, Bool plainRight);

// Draws the lit row art of the lists with its accent bar, full under the mouse and faint for a row that is only chosen.
void GenOnlineDrawKitRow(Int left, Int top, Int right, Int bottom, Bool underMouse);

// Returns white, or the hover colour of the theme for the text and icon of a lit control.
Color GenOnlineKitTextColor(Bool lit);

// Plays the click of the layout push buttons for a custom drawn control the player presses.
void GenOnlinePlayKitClick();

// Makes a text entry a search field: the hint shows while it is empty, and a clear button at its right end empties it and
// sends GEM_UPDATE_TEXT to its owner, as typing does, so the owner filters again. The hint is kept as the window text.
void GenOnlineMakeKitSearchField(GameWindow *entry, const UnicodeString &hint);

// Gives a text entry created with WIN_STATUS_IMAGE the field art of the layout text entries.
void GenOnlineSetKitTextEntryArt(GameWindow *entry);
