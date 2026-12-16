#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"
#include "GameClient/GameWindowManager.h"

class GameWindow;

// These functions give the single line text entries a caret the player can move: the insert position, the word jumps, the
// horizontal scroll that keeps the caret in view, the selection and the clear button at the right end of a filled field.

// Inserts a character at the caret. Returns FALSE when the character is not text or the field is full.
Bool GenOnlineTextEntryInsertChar( GameWindow *window, WideChar ch );

// Inserts a line break at the caret for a field its owner draws over several lines, and returns FALSE when the field is full.
Bool GenOnlineTextEntryInsertLineBreak( GameWindow *window );

// Runs the caret keys. Returns TRUE when the key was consumed.
Bool GenOnlineTextEntryKey( GameWindow *window, UnsignedInt key, UnsignedInt state );

// TRUE while the caret sits after the last character, which is what the completion hint and Tab completion assume.
Bool GenOnlineTextEntryCaretAtEnd( GameWindow *window );

// Gives a field the clear button at its right end, for the search fields whose purpose is to be emptied again.
void GenOnlineTextEntrySetClearButton( GameWindow *window, Bool clearButton );

// TRUE when the field shows the clear button.
Bool GenOnlineTextEntryHasClearButton( GameWindow *window );

// Gives the square of the clear button in screen pixels.
void GenOnlineTextEntryGetClearRect( GameWindow *window, Int &left, Int &top, Int &size );

// TRUE when the point is on a shown clear button.
Bool GenOnlineTextEntryIsClearHit( GameWindow *window, Int mouseX, Int mouseY );

// Records where the draw put the first character and how much room it had, so a press maps to the characters on screen.
void GenOnlineTextEntrySetLayout( GameWindow *window, Int textLeft, Int textWidth, Bool clearButton );

// Moves the horizontal scroll so the caret stays in view and returns the pixels of text hidden past the left edge.
Int GenOnlineTextEntryUpdateScroll( GameWindow *window, Int textWidth, Int visibleWidth );

// Gives the selected range as character indexes with from below to. Returns FALSE when nothing is selected.
Bool GenOnlineTextEntryGetSelection( GameWindow *window, Int &from, Int &to );

// Drops the selection, for a field that loses the typing focus or takes text from its owner.
void GenOnlineTextEntryClearSelection( GameWindow *window );

// Handles a press on the field: puts the caret where it landed, or empties or resets the field from its button.
void GenOnlineTextEntryMouseDown( GameWindow *window, Int mouseX, Int mouseY );

// Carries the selection to where the mouse was dragged. Returns TRUE when the drag belongs to this field.
Bool GenOnlineTextEntryMouseDrag( GameWindow *window, Int mouseX, Int mouseY );

// Swallows the release of a press that cleared the field. Returns TRUE when the release was consumed.
Bool GenOnlineTextEntryMouseUp( GameWindow *window );

// Forgets a field that is destroyed, so a new window at the same address does not lose its first key or mouse release.
void GenOnlineTextEntryForget( GameWindow *window );
