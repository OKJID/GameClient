#include "PreRTS.h"

#include "GameClient/GenOnlineTextEntryEdit.h"

#include "GameClient/DisplayString.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GenOnlineChatWrap.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GenOnlineUIKit.h"

#include <algorithm>
#include <stdlib.h>

namespace
{
// The press that cleared a field is remembered because the menu behind reacts to the release of a click.
GameWindow *s_clearedWindow = nullptr;

// A key consumed on its press has its release consumed too, because the text has changed by then and the test would differ.
GameWindow *s_consumedWindow = nullptr;
UnsignedInt s_consumedKey = 0;

// The field a press started in, so a drag over it carries its own selection and a drag over another field carries none.
GameWindow *s_pressedWindow = nullptr;

// A field that takes no input is never edited, because the chosen item of a plain drop down reaches this input too.
Bool takesInput(GameWindow *window)
{
	return window != nullptr && BitIsSet(window->winGetStatus(), WIN_STATUS_NO_INPUT) == FALSE;
}

EntryData *entryData(GameWindow *window)
{
	if (window == nullptr || BitIsSet(window->winGetStyle(), GWS_ENTRY_FIELD) == FALSE)
	{
		return nullptr;
	}
	EntryData *e = (EntryData *)window->winGetUserData();
	if (e == nullptr || e->text == nullptr || e->sText == nullptr || e->completionHint == nullptr)
	{
		return nullptr;
	}
	return e;
}

DisplayString *displayedText(EntryData *e)
{
	return e->secretText ? e->sText : e->text;
}

// Returns the text length and brings the caret and the anchor back inside the text, which a foreign setText can leave behind.
Int clampCaret(EntryData *e)
{
	const Int len = e->text->getTextLength();
	if ((Int)e->charPos > len)
	{
		e->charPos = (UnsignedShort)len;
	}
	if (e->selectAnchor > len)
	{
		e->selectAnchor = len;
	}
	return len;
}

// Puts the caret at a position inside the text. A move that does not extend the selection drops it.
void setCaret(EntryData *e, Int pos, Int len, Bool extend)
{
	if (extend && e->selectAnchor < 0)
	{
		e->selectAnchor = e->charPos;
	}
	e->charPos = (UnsignedShort)(std::min)((std::max)(pos, 0), len);
	if (!extend)
	{
		e->selectAnchor = -1;
	}
	else if (e->selectAnchor == (Int)e->charPos)
	{
		e->selectAnchor = -1;
	}
}

// Gives the selected range of a field whose caret is already inside the text. Returns FALSE when nothing is selected.
Bool selection(EntryData *e, Int &from, Int &to)
{
	if (e->selectAnchor < 0 || e->selectAnchor == (Int)e->charPos)
	{
		return FALSE;
	}
	from = (std::min)((Int)e->charPos, e->selectAnchor);
	to = (std::max)((Int)e->charPos, e->selectAnchor);
	return TRUE;
}

Bool hasTypingFocus(GameWindow *window)
{
	GameWindow *focus = TheWindowManager->winGetFocus();
	if (focus == window)
	{
		return TRUE;
	}
	GameWindow *parent = window->winGetParent();
	return parent != nullptr && BitIsSet(parent->winGetStyle(), GWS_COMBO_BOX) && focus == parent;
}

// A word is a run of letters, digits, underscores or characters outside ASCII, which is what the other single line inputs use.
Bool isWordChar(WideChar c)
{
	if (c == L'_')
	{
		return TRUE;
	}
	if (c <= L' ')
	{
		return FALSE;
	}
	if (c < 0x80)
	{
		return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
	}
	return TRUE;
}

Int prevWordPos(const UnicodeString &text, Int pos)
{
	while (pos > 0 && !isWordChar(text.getCharAt(pos - 1)))
	{
		--pos;
	}
	while (pos > 0 && isWordChar(text.getCharAt(pos - 1)))
	{
		--pos;
	}
	return pos;
}

Int nextWordPos(const UnicodeString &text, Int pos)
{
	const Int len = text.getLength();
	while (pos < len && isWordChar(text.getCharAt(pos)))
	{
		++pos;
	}
	while (pos < len && !isWordChar(text.getCharAt(pos)))
	{
		++pos;
	}
	return pos;
}

// Puts the text back with the caret at the given index and tells the owner, as typing at the end of the text does.
void applyText(GameWindow *window, EntryData *e, const UnicodeString &text, Int caret)
{
	e->text->setText(text);
	const Int len = text.getLength();
	// The secret string is rebuilt rather than edited, because the composition path leaves it a different length.
	e->sText->setText(UnicodeString::TheEmptyString);
	for (Int i = 0; i < len; ++i)
	{
		e->sText->appendChar(L'*');
	}
	e->charPos = (UnsignedShort)(std::min)((std::max)(caret, 0), len);
	e->selectAnchor = -1;
	e->completionHint->setText(UnicodeString::TheEmptyString);
	TheWindowManager->winSendSystemMsg(window->winGetOwner(), GEM_UPDATE_TEXT, (WindowMsgData)window, 0);
}

// Removes the characters in [from, to) and inserts ch at that point. A zero character inserts nothing.
void replaceRange(GameWindow *window, EntryData *e, Int from, Int to, WideChar ch)
{
	const UnicodeString text = e->text->getText();
	const Int len = text.getLength();
	from = (std::min)((std::max)(from, 0), len);
	to = (std::min)((std::max)(to, from), len);

	WideChar buffer[ENTRY_TEXT_LEN + 2];
	Int out = 0;
	for (Int i = 0; i < from && out < ENTRY_TEXT_LEN; ++i)
	{
		buffer[out++] = text.getCharAt(i);
	}
	if (ch != 0 && out < ENTRY_TEXT_LEN)
	{
		buffer[out++] = ch;
	}
	const Int caret = out;
	for (Int i = to; i < len && out < ENTRY_TEXT_LEN; ++i)
	{
		buffer[out++] = text.getCharAt(i);
	}
	buffer[out] = 0;

	UnicodeString next;
	next.set(buffer);
	applyText(window, e, next, caret);
}
}

static Bool insertAtCaret(GameWindow *window, WideChar ch)
{
	EntryData *e = entryData(window);
	if (e == nullptr || !takesInput(window))
	{
		return FALSE;
	}
	const Int len = clampCaret(e);
	Int from = e->charPos;
	Int to = from;
	selection(e, from, to);
	// The limit counts the text that is left, not the caret, because the character takes the place of the selected text.
	if (len - (to - from) >= e->maxTextLen - 1)
	{
		return FALSE;
	}
	replaceRange(window, e, from, to, ch);
	return TRUE;
}

Bool GenOnlineTextEntryInsertChar(GameWindow *window, WideChar ch)
{
	// Ctrl with Backspace reaches the window as the delete control character, which is not text to insert.
	if (ch < L' ' || ch == 0x7F)
	{
		return FALSE;
	}
	return insertAtCaret(window, ch);
}

Bool GenOnlineTextEntryInsertLineBreak(GameWindow *window)
{
	return insertAtCaret(window, L'\n');
}

Bool GenOnlineTextEntryKey(GameWindow *window, UnsignedInt key, UnsignedInt state)
{
	EntryData *e = entryData(window);
	if (e == nullptr || !takesInput(window))
	{
		return FALSE;
	}

	if (BitIsSet(state, KEY_STATE_DOWN) == FALSE)
	{
		if (s_consumedWindow == window && s_consumedKey == key)
		{
			s_consumedWindow = nullptr;
			s_consumedKey = 0;
			return TRUE;
		}
		return FALSE;
	}

	const Int len = clampCaret(e);
	const Int caret = e->charPos;
	const Bool control = BitIsSet(state, KEY_STATE_CONTROL) && !BitIsSet(state, KEY_STATE_ALT);
	const Bool extend = BitIsSet(state, KEY_STATE_SHIFT);
	Int selFrom = 0;
	Int selTo = 0;
	const Bool selected = selection(e, selFrom, selTo);
	Bool handled = FALSE;

	switch (key)
	{
	case KEY_LEFT:
		// A selection collapses to its start, which is what every other single line input does with the plain key.
		if (!extend && selected)
		{
			setCaret(e, selFrom, len, FALSE);
			handled = TRUE;
		}
		else if (caret > 0 || extend)
		{
			setCaret(e, control ? (e->secretText ? 0 : prevWordPos(e->text->getText(), caret)) : caret - 1, len, extend);
			handled = TRUE;
		}
		break;

	case KEY_RIGHT:
		if (!extend && selected)
		{
			setCaret(e, selTo, len, FALSE);
			handled = TRUE;
		}
		else if (caret < len || extend)
		{
			setCaret(e, control ? (e->secretText ? len : nextWordPos(e->text->getText(), caret)) : caret + 1, len, extend);
			handled = TRUE;
		}
		break;

	case KEY_HOME:
		// An empty field with nothing selected leaves the key to the menu, so nothing that worked before changes.
		if (len > 0 || selected)
		{
			setCaret(e, 0, len, extend);
			handled = TRUE;
		}
		break;

	case KEY_END:
		if (len > 0 || selected)
		{
			setCaret(e, len, len, extend);
			handled = TRUE;
		}
		break;

	// Ctrl with A takes the whole text, which is the only use of a letter key inside a field.
	case KEY_A:
		if (control && !extend && len > 0)
		{
			e->selectAnchor = 0;
			e->charPos = (UnsignedShort)len;
			handled = TRUE;
		}
		break;

	case KEY_DEL:
		// A composition in progress belongs to the IME, which ends it with its own Backspace messages.
		if (e->conCharPos != 0)
		{
			break;
		}
		if (selected)
		{
			replaceRange(window, e, selFrom, selTo, 0);
			handled = TRUE;
		}
		else if (caret < len)
		{
			const Int to = control ? (e->secretText ? len : nextWordPos(e->text->getText(), caret)) : caret + 1;
			replaceRange(window, e, caret, to, 0);
			handled = TRUE;
		}
		break;

	case KEY_BACKSPACE:
		if (e->conCharPos != 0)
		{
			break;
		}
		if (selected)
		{
			replaceRange(window, e, selFrom, selTo, 0);
			handled = TRUE;
		}
		else if (caret > 0)
		{
			const Int from = control ? (e->secretText ? 0 : prevWordPos(e->text->getText(), caret)) : caret - 1;
			replaceRange(window, e, from, caret, 0);
			handled = TRUE;
		}
		break;
	}

	if (handled)
	{
		s_consumedWindow = window;
		s_consumedKey = key;
	}
	return handled;
}

Bool GenOnlineTextEntryCaretAtEnd(GameWindow *window)
{
	EntryData *e = entryData(window);
	if (e == nullptr)
	{
		return TRUE;
	}
	return (Int)e->charPos >= e->text->getTextLength();
}

void GenOnlineTextEntryGetClearRect(GameWindow *window, Int &left, Int &top, Int &size)
{
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Int inset = (std::max)(2, height / 5);
	size = height - 2 * inset;
	left = x + width - inset - size;
	top = y + inset;
}

void GenOnlineTextEntrySetClearButton(GameWindow *window, Bool clearButton)
{
	EntryData *e = entryData(window);
	if (e != nullptr)
	{
		e->clearButton = clearButton;
	}
}

Bool GenOnlineTextEntryHasClearButton(GameWindow *window)
{
	EntryData *e = entryData(window);
	if (e == nullptr || !e->clearButton || e->text->getTextLength() == 0)
	{
		return FALSE;
	}
	if (BitIsSet(window->winGetStatus(), WIN_STATUS_ENABLED) == FALSE)
	{
		return FALSE;
	}
	if (BitIsSet(window->winGetStatus(), WIN_STATUS_NO_INPUT))
	{
		return FALSE;
	}
	// Only a field that takes the shared input has the button, so the hotkey capture field and any custom field keep their own look.
	if (window->winGetInputFunc() != GadgetTextEntryInput)
	{
		return FALSE;
	}
	// The edit box of a combo has the drop down arrow at its right end already.
	GameWindow *parent = window->winGetParent();
	if (parent != nullptr && BitIsSet(parent->winGetStyle(), GWS_COMBO_BOX))
	{
		return FALSE;
	}
	Int left, top, size;
	GenOnlineTextEntryGetClearRect(window, left, top, size);
	Int width, height;
	window->winGetSize(&width, &height);
	// A field with no room for both the button and a line of text keeps all of its width for the text.
	return size >= GameWindowManager::winScaleLayoutSize(6) && width >= 4 * size;
}

Bool GenOnlineTextEntryIsClearHit(GameWindow *window, Int mouseX, Int mouseY)
{
	if (!GenOnlineTextEntryHasClearButton(window))
	{
		return FALSE;
	}
	Int left, top, size;
	GenOnlineTextEntryGetClearRect(window, left, top, size);
	return mouseX >= left && mouseX < left + size && mouseY >= top && mouseY < top + size;
}

void GenOnlineTextEntrySetLayout(GameWindow *window, Int textLeft, Int textWidth, Bool clearButton)
{
	EntryData *e = entryData(window);
	if (e == nullptr)
	{
		return;
	}
	e->layoutTextLeft = textLeft;
	e->layoutTextWidth = textWidth;
	e->layoutClearButton = clearButton;
}

Int GenOnlineTextEntryUpdateScroll(GameWindow *window, Int textWidth, Int visibleWidth)
{
	EntryData *e = entryData(window);
	if (e == nullptr)
	{
		return 0;
	}
	clampCaret(e);
	// A field that takes no input, and a field that draws from its start and is not being typed in, show their text
	// from the start. Everywhere else the scroll follows the caret, which keeps the end of the text in view as before.
	if (textWidth <= visibleWidth || visibleWidth <= 0 || !takesInput(window) ||
		(e->drawTextFromStart && !hasTypingFocus(window)))
	{
		e->scrollOffset = 0;
		return 0;
	}

	const Int maxScroll = textWidth - visibleWidth;
	const Int caretX = displayedText(e)->getWidth(e->charPos);
	Int scroll = (std::min)((std::max)(e->scrollOffset, 0), maxScroll);
	if (caretX - scroll > visibleWidth - 2)
	{
		scroll = caretX - visibleWidth + 2;
	}
	if (caretX - scroll < 0)
	{
		scroll = caretX;
	}
	e->scrollOffset = (std::min)((std::max)(scroll, 0), maxScroll);
	return e->scrollOffset;
}

Bool GenOnlineTextEntryGetSelection(GameWindow *window, Int &from, Int &to)
{
	EntryData *e = entryData(window);
	// Only the field being typed in shows its selection, so a field left behind draws as it always did.
	if (e == nullptr || !hasTypingFocus(window))
	{
		return FALSE;
	}
	clampCaret(e);
	return selection(e, from, to);
}

void GenOnlineTextEntryClearSelection(GameWindow *window)
{
	if (s_pressedWindow == window)
	{
		s_pressedWindow = nullptr;
	}
	EntryData *e = entryData(window);
	if (e != nullptr)
	{
		e->selectAnchor = -1;
	}
}

namespace
{
// The character boundary nearest a point, measured against what the last draw put on screen.
Int caretAtPoint(EntryData *e, Int len, Int mouseX)
{
	if (len <= 0 || e->layoutTextWidth <= 0)
	{
		return e->charPos;
	}
	// Right-to-left text is drawn in display order with the caret at its left edge, which is the end of the typed text.
	if (!e->secretText && GenOnlineHasRtlText(e->text->getText()))
	{
		return len;
	}
	DisplayString *text = displayedText(e);
	const Int wanted = mouseX - e->layoutTextLeft;
	Int best = 0;
	Int bestDistance = abs(wanted);
	for (Int i = 1; i <= len; ++i)
	{
		const Int distance = abs(wanted - text->getWidth(i));
		if (distance < bestDistance)
		{
			bestDistance = distance;
			best = i;
		}
	}
	return best;
}
}

void GenOnlineTextEntryMouseDown(GameWindow *window, Int mouseX, Int mouseY)
{
	EntryData *e = entryData(window);
	if (e == nullptr || !takesInput(window))
	{
		return;
	}

	// A press that misses the button leaves no clearing press behind, because a release outside the field never arrives.
	s_clearedWindow = nullptr;
	s_pressedWindow = nullptr;

	if (GenOnlineTextEntryIsClearHit(window, mouseX, mouseY))
	{
		GenOnlinePlayKitClick();
		GadgetTextEntrySetText(window, UnicodeString::TheEmptyString);
		GenOnlineTextEntryClearSelection(window);
		TheWindowManager->winSendSystemMsg(window->winGetOwner(), GEM_UPDATE_TEXT, (WindowMsgData)window, 0);
		s_clearedWindow = window;
		return;
	}

	const Int len = clampCaret(e);
	setCaret(e, caretAtPoint(e, len, mouseX), len, FALSE);
	s_pressedWindow = window;
}

Bool GenOnlineTextEntryMouseDrag(GameWindow *window, Int mouseX, Int mouseY)
{
	EntryData *e = entryData(window);
	if (e == nullptr || s_pressedWindow != window || !takesInput(window) || !hasTypingFocus(window))
	{
		return FALSE;
	}
	const Int len = clampCaret(e);
	setCaret(e, caretAtPoint(e, len, mouseX), len, TRUE);
	return TRUE;
}

Bool GenOnlineTextEntryMouseUp(GameWindow *window)
{
	s_pressedWindow = nullptr;
	if (s_clearedWindow != window)
	{
		return FALSE;
	}
	s_clearedWindow = nullptr;
	return TRUE;
}

void GenOnlineTextEntryForget(GameWindow *window)
{
	if (s_clearedWindow == window)
	{
		s_clearedWindow = nullptr;
	}
	if (s_consumedWindow == window)
	{
		s_consumedWindow = nullptr;
		s_consumedKey = 0;
	}
	if (s_pressedWindow == window)
	{
		s_pressedWindow = nullptr;
	}
}
