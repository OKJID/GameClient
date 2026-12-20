#pragma once

#include "Lib/BaseType.h"
#include "GameClient/Color.h"

class GameWindow;

// These functions draw the UI kit art of the theme for the controls the GenOnline menus draw themselves, so those
// controls match the layout controls in Zero Hour and in Generals.

// Draws the text button art, lit under the mouse.
void GenOnlineDrawKitButton(Int left, Int top, Int width, Int height, Bool lit);
// Draws one segment of a split button: the text button art with a plain end where it meets the next segment, so the segments
// share one frame. The caller draws the divider at the seam.
void GenOnlineDrawKitButtonSegment(Int left, Int top, Int width, Int height, Bool lit, Bool plainLeft, Bool plainRight, Bool disabled = FALSE);

// Draws the tab art of the radio buttons: the open tab as the front card of its page, the hover fill under the mouse. Tabs sit
// edge to edge and a plain end leaves out its side line, so each seam carries one line.
void GenOnlineDrawKitTab(Int left, Int top, Int width, Int height, Bool open, Bool lit, Bool plainLeft = FALSE, Bool plainRight = FALSE);

// Gives a layout tab plain or lined ends in its closed states, so each seam between two tabs carries one line.
void GenOnlineSetKitTabEnds(GameWindow *tab, Bool plainLeft, Bool plainRight);

// Lays out a row of layout tabs as one strip of equal tabs from left to right with their bottom edge on bottom, in screen
// pixels, and draws them as one strip. Every line comes from the shared pixel edges of the tabs, so the top and bottom lines
// run on without a break, each seam carries one line over the full height, and the open tab has no line under it.
void GenOnlineJoinKitTabs(GameWindow *const *tabs, Int count, Int left, Int right, Int bottom);

// Draws one tab of a connected strip in screen pixels, for tabs a menu draws itself. Tabs sit edge to edge from left to right,
// first draws the left line of the strip, and nextOpen gives the seam the edge colour of the open tab to its right.
void GenOnlineDrawKitStripTab(Int x, Int y, Int width, Int height, Bool first, Bool open, Bool nextOpen, Bool lit);

// Draws the lit row art of the lists with its accent bar, full under the mouse and faint for a row that is only chosen.
void GenOnlineDrawKitRow(Int left, Int top, Int right, Int bottom, Bool underMouse);

// The ready box of a setup row: a thin kit frame with a crown for the host or a tick for a ready player.
void GenOnlineDrawReadyBox(Int left, Int top, Int box, Bool host, Bool ready);

// Returns white, or the hover colour of the theme for the text and icon of a lit control.
Color GenOnlineKitTextColor(Bool lit);

// Plays the click of the layout push buttons for a custom drawn control the player presses.
void GenOnlinePlayKitClick();

// Gives a static text the look of the lobby section labels: the small label font, the muted colour and upper case text.
void GenOnlineMakeKitSectionLabel(GameWindow *label);
// Shrinks a window that shows an image to the aspect of that image, centred, as a layout scaled to a wide screen stretches it.
void GenOnlineFitWindowToImage(GameWindow *window);

// Makes a text entry a search field: the hint shows while it is empty, and a clear button at its right end empties it and
// sends GEM_UPDATE_TEXT to its owner, as typing does, so the owner filters again. The hint is kept as the window text.
void GenOnlineMakeKitSearchField(GameWindow *entry, const UnicodeString &hint);
// Shows the hint in an empty text field as the search fields do.
void GenOnlineSetKitFieldHint(GameWindow *entry, const UnicodeString &hint);

// Gives a text entry created with WIN_STATUS_IMAGE the field art of the layout text entries.
void GenOnlineSetKitTextEntryArt(GameWindow *entry);
