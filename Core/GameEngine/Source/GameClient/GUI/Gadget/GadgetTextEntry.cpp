/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: TextEntry.cpp ////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright (C) 2001 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
// Project:   RTS3
//
// File name: TextEntry.cpp
//
// Created:   Colin Day, June 2001
//
// Desc:      Text entry GUI gadget
//
//-----------------------------------------------------------------------------
///////////////////////////////////////////////////////////////////////////////

// SYSTEM INCLUDES ////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

// USER INCLUDES //////////////////////////////////////////////////////////////
#include "Common/Language.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GameWindow.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/IMEManager.h"
#if defined(GENONLINE)
#include "GameClient/GenOnlineTextEntryEdit.h"
#include "GameClient/Mouse.h"
#endif

// DEFINES ////////////////////////////////////////////////////////////////////

// PRIVATE TYPES //////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
// PRIVATE DATA ///////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
static Byte drawCnt = 0;
// static TbIME *ourIME = nullptr;  ///< @todo need this for IME kanji support
static GameWindow *curWindow = nullptr;  /**< so we can keep track of the input
																					 window when using IME */

// PUBLIC DATA ////////////////////////////////////////////////////////////////

// PRIVATE PROTOTYPES /////////////////////////////////////////////////////////

// PRIVATE FUNCTIONS //////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
// PUBLIC FUNCTIONS ///////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

// GadgetTextEntryInput =======================================================
/** Handle input for text entry field */
//=============================================================================
WindowMsgHandledType GadgetTextEntryInput( GameWindow *window, UnsignedInt msg,
													 WindowMsgData mData1, WindowMsgData mData2 )
{
	EntryData *e = (EntryData *)window->winGetUserData();
	WinInstanceData *instData = window->winGetInstanceData();

	if ( TheIMEManager && TheIMEManager->isAttachedTo( window) && TheIMEManager->isComposing())
	{
		// ignore input while IME has focus
		return MSG_HANDLED;
	}

	switch( msg )
	{
		// ------------------------------------------------------------------------
		case GWM_IME_CHAR:
		{
			WideChar ch = (WideChar) mData1;

			// --------------------------------------------------------------------
			if ( ch == VK_RETURN )
			{
				// Done with this edit
			 		TheWindowManager->winSendSystemMsg( window->winGetOwner(),
			 																				GEM_EDIT_DONE,
			 																				(WindowMsgData)window,
			 																				0 );
				return MSG_HANDLED;
			};

			if( ch )
			{
				// Constrain keys based on rules for entry box.
				if( e->numericalOnly )
				{
					if( TheWindowManager->winIsDigit( ch ) == 0 )
						return MSG_HANDLED;
				}
				if( e->alphaNumericalOnly )
				{
					if( TheWindowManager->winIsAlNum( ch ) == 0 )
						return MSG_HANDLED;
				}
				if ( e->aSCIIOnly )
				{
					if ( TheWindowManager->winIsAscii( ch ) == 0 )
					{
						return MSG_HANDLED;
					}
				}

#if defined(GENONLINE)
				// GenOnline @feature jawadyzbk 03/12/2026 The character goes in at the caret instead of at the end of the text.
				GenOnlineTextEntryInsertChar( window, ch );
#else
				if( e->charPos < e->maxTextLen-1 )
				{
						e->text->appendChar( ch );
						e->sText->appendChar( L'*' );
						e->charPos++;
						TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																						GEM_UPDATE_TEXT,
																						(WindowMsgData)window,
																						0 );
				}
#endif
			}
			break;
		}
		// ------------------------------------------------------------------------
		case GWM_CHAR:
#if defined(GENONLINE)
			// GenOnline @feature jawadyzbk 03/12/2026 The caret keys and A take Ctrl for the word jumps and for select all while every other combination stays with the menu.
			if ( BitIsSet( mData2, KEY_STATE_DOWN ) && BitIsSet( mData2, KEY_STATE_ALT | KEY_STATE_CONTROL ) )
			{
				const Bool caretKey = mData1 == KEY_LEFT || mData1 == KEY_RIGHT || mData1 == KEY_HOME ||
															mData1 == KEY_END || mData1 == KEY_BACKSPACE || mData1 == KEY_DEL ||
															mData1 == KEY_A;
				if ( BitIsSet( mData2, KEY_STATE_ALT ) || caretKey == FALSE )
				{
					return MSG_IGNORED;
				}
			}
#else
			if ( BitIsSet( mData2, KEY_STATE_DOWN ) && BitIsSet( mData2, KEY_STATE_ALT | KEY_STATE_CONTROL ) )
			{
				return MSG_IGNORED; // text extries shouldn't care about CTRL+* or ALT+*
			}
#endif

			switch( mData1 )
			{
				/*
				// --------------------------------------------------------------------
				case KEY_KPENTER:
				case KEY_ENTER:
					// Done with this edit
					if( BitIsSet( mData2, KEY_STATE_DOWN ) )
					{
						if( e->receivedUnichar == FALSE )
						{
							TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																									GEM_EDIT_DONE,
																									(WindowMsgData)window,
																									0 );
						}
					}

					break;
				 */
				// --------------------------------------------------------------------
#if defined(GENONLINE)
				// GenOnline @feature arcticdolphin 01/12/2026 Escape clears a filled field before the menu sees it
				case KEY_ESC:
				{
					// The release of the clearing press is swallowed too because menus back out on release.
					static GameWindow *s_escClearedWindow = nullptr;
					if( BitIsSet( mData2, KEY_STATE_DOWN ) && !e->text->getText().isEmpty() )
					{
						GadgetTextEntrySetText( window, UnicodeString::TheEmptyString );
						TheWindowManager->winSendSystemMsg( window->winGetOwner(), GEM_UPDATE_TEXT, (WindowMsgData)window, 0 );
						s_escClearedWindow = window;
						return MSG_HANDLED;
					}
					if( BitIsSet( mData2, KEY_STATE_UP ) && s_escClearedWindow == window )
					{
						s_escClearedWindow = nullptr;
						return MSG_HANDLED;
					}
					return MSG_IGNORED;
				}
#endif
				// Don't process these keys
#if !defined(GENONLINE)
				case KEY_ESC:
#endif
				case KEY_PGUP:
				case KEY_PGDN:
#if !defined(GENONLINE)
				case KEY_HOME:
				case KEY_END:
#endif
				case KEY_F1:
				case KEY_F2:
				case KEY_F3:
				case KEY_F4:
				case KEY_F5:
				case KEY_F6:
				case KEY_F7:
				case KEY_F8:
				case KEY_F9:
				case KEY_F10:
				case KEY_F11:
				case KEY_F12:
				case KEY_CAPS:
#if !defined(GENONLINE)
				case KEY_DEL:
#endif
					return MSG_IGNORED;

#if defined(GENONLINE)
				// GenOnline @feature jawadyzbk 03/12/2026 Home, End and Delete work on the caret and only reach the menu when the field is empty.
				case KEY_HOME:
				case KEY_END:
				case KEY_DEL:

					if( GenOnlineTextEntryKey( window, mData1, mData2 ) )
					{
						break;
					}
					return MSG_IGNORED;

				// GenOnline @feature jawadyzbk 03/12/2026 Ctrl with A selects the whole text and a plain A stays a character to insert.
				case KEY_A:

					GenOnlineTextEntryKey( window, mData1, mData2 );
					break;
#endif

				// --------------------------------------------------------------------
#if defined(GENONLINE)
				case KEY_TAB:

					if( e->completionEnabled )
					{
						// The completion replaces the whole text, so it only runs while the caret sits after the last character.
						if( BitIsSet( mData2, KEY_STATE_DOWN ) && GenOnlineTextEntryCaretAtEnd( window ) )
						{
							TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																									GEM_TAB_COMPLETE,
																									(WindowMsgData)window,
																									BitIsSet( mData2, KEY_STATE_SHIFT ) );
						}
						break;
					}
					FALLTHROUGH;

#endif
				case KEY_DOWN:
#if !defined(GENONLINE)
				case KEY_RIGHT:
				case KEY_TAB:
#endif

					if( BitIsSet( mData2, KEY_STATE_DOWN ) )
					{
						GameWindow *parent;
						parent = window->winGetParent();
						if(parent && !BitIsSet(parent->winGetStyle(), GWS_COMBO_BOX))
							parent = nullptr;
						if(parent)
							TheWindowManager->winNextTab(parent);
						else
							TheWindowManager->winNextTab(window);
					}

					break;

				// --------------------------------------------------------------------
				case KEY_UP:
#if !defined(GENONLINE)
				case KEY_LEFT:
#endif

					if( BitIsSet( mData2, KEY_STATE_DOWN ) )
					{
						GameWindow *parent;
						parent = window->winGetParent();
						if(parent && !BitIsSet(parent->winGetStyle(), GWS_COMBO_BOX))
							parent = nullptr;
						if(parent)
							TheWindowManager->winPrevTab(parent);
						else
							TheWindowManager->winPrevTab(window);
					}
					break;

#if defined(GENONLINE)
				// --------------------------------------------------------------------
				// GenOnline @feature jawadyzbk 03/12/2026 Left and Right move the caret through the text and only move the focus from its ends.
				case KEY_LEFT:
				case KEY_RIGHT:

					if( GenOnlineTextEntryKey( window, mData1, mData2 ) )
					{
						break;
					}
					// A Ctrl combination that moved no caret goes back to the menu, as it did before the word jumps.
					if( BitIsSet( mData2, KEY_STATE_DOWN ) && BitIsSet( mData2, KEY_STATE_CONTROL ) )
					{
						return MSG_IGNORED;
					}
					// A held key stops at the end of the text instead of moving the focus away mid typing.
					if( BitIsSet( mData2, KEY_STATE_DOWN ) && BitIsSet( mData2, KEY_STATE_AUTOREPEAT ) == FALSE )
					{
						GameWindow *parent;
						parent = window->winGetParent();
						if(parent && !BitIsSet(parent->winGetStyle(), GWS_COMBO_BOX))
							parent = nullptr;
						if( mData1 == KEY_LEFT )
							TheWindowManager->winPrevTab( parent ? parent : window );
						else
							TheWindowManager->winNextTab( parent ? parent : window );
					}
					break;
#endif

				// --------------------------------------------------------------------
				case KEY_BACKSPACE:

#if defined(GENONLINE)
					// GenOnline @feature jawadyzbk 03/12/2026 Backspace takes the character before the caret and Ctrl takes the word before it.
					GenOnlineTextEntryKey( window, mData1, mData2 );
#else
					if( BitIsSet( mData2, KEY_STATE_DOWN ) )
					{
						// if conCharPos != 0 this will fall through to next case.
						// it should be noted that conCharPos can only != 0 in Jap & Kor
						if( e->conCharPos == 0 )
						{
							if( e->charPos > 0 )
							{

								e->text->removeLastChar();
								e->sText->removeLastChar();
								e->charPos--;
								TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																								GEM_UPDATE_TEXT,
																								(WindowMsgData)window,
																								0 );
							}
						}
					}
#endif
					break;

			}

			break;

		// ------------------------------------------------------------------------
		case GWM_LEFT_DOWN:
#if defined(GENONLINE)
		{
			// GenOnline @feature jawadyzbk 03/12/2026 A press puts the caret where it landed, or empties the field from the clear button.
			const MouseIO *mouse = TheMouse->getMouseStatus();
			GenOnlineTextEntryMouseDown( window, mouse->pos.x, mouse->pos.y );
		}
#endif
			BitSet( instData->m_state, WIN_STATE_HILITED );
			TheWindowManager->winSetFocus( window );
			break;

#if defined(GENONLINE)
		// ------------------------------------------------------------------------
		case GWM_LEFT_UP:
			// The release of the press that emptied the field is swallowed too, because the menus act on the release of a click.
			if( GenOnlineTextEntryMouseUp( window ) == FALSE )
			{
				return MSG_IGNORED;
			}
			break;
#endif

		// ------------------------------------------------------------------------
		case GWM_MOUSE_ENTERING:

			if (BitIsSet( instData->getStyle(), GWS_MOUSE_TRACK ) )
			{

				BitSet( instData->m_state, WIN_STATE_HILITED );
				TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																						GBM_MOUSE_ENTERING,
																						(WindowMsgData)window, 0 );
				//TheWindowManager->winSetFocus( window );
			}

			break;

		// ------------------------------------------------------------------------
		case GWM_MOUSE_LEAVING:

			if( BitIsSet( instData->getStyle(), GWS_MOUSE_TRACK ) )
			{

				BitClear( instData->m_state, WIN_STATE_HILITED );
				TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																						GBM_MOUSE_LEAVING,
																						(WindowMsgData)window, 0 );
			}
			break;

		// ------------------------------------------------------------------------
		case GWM_LEFT_DRAG:
#if defined(GENONLINE)
		{
			// GenOnline @feature jawadyzbk 03/12/2026 A drag that began inside the field carries the selection to the character under the mouse.
			const MouseIO *mouse = TheMouse->getMouseStatus();
			GenOnlineTextEntryMouseDrag( window, mouse->pos.x, mouse->pos.y );
		}
#endif

			if( BitIsSet( instData->getStyle(), GWS_MOUSE_TRACK ) )
				TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																						GGM_LEFT_DRAG,
																						(WindowMsgData)window, 0 );
			break;

		// ------------------------------------------------------------------------
		default:
			return MSG_IGNORED;

	}

	return MSG_HANDLED;

}

// GadgetTextEntrySystem ======================================================
/** Handle system messages for entry field */
//=============================================================================
WindowMsgHandledType GadgetTextEntrySystem( GameWindow *window, UnsignedInt msg,
														WindowMsgData mData1, WindowMsgData mData2 )
{
	EntryData *e = (EntryData *)window->winGetUserData();
	WinInstanceData *instData = window->winGetInstanceData();

	switch( msg )
	{

		// ------------------------------------------------------------------------
		case GEM_GET_TEXT:
			*(UnicodeString*)mData2 = e->text->getText();
			break;

		// ------------------------------------------------------------------------
		case GEM_SET_TEXT:
		{

			const UnicodeString* ustr = (const UnicodeString*)mData1;
#if defined(GENONLINE)
			// GenOnline @bugfix jawadyzbk 08/12/2026 Menus put the typed text back on every edit, so the same text keeps the caret and the selection where they are.
			// A secret field also needs its stars to match, because a finished composition can leave them out of step.
			if( e->text->getText().compare( *ustr ) == 0 && e->constructText->getTextLength() == 0
					&& ( !e->secretText || e->sText->getTextLength() == ustr->getLength() ) )
				break;
#endif
			e->text->setText( *ustr );
			e->charPos = ustr->getLength();
			e->constructText->setText( UnicodeString::TheEmptyString );
			e->conCharPos = 0;
#if defined(GENONLINE)
			e->completionHint->setText( UnicodeString::TheEmptyString );
			e->scrollOffset = 0;
			GenOnlineTextEntryClearSelection( window );
#endif

			// set our secret text string to be filled with '*' the same length
			e->sText->setText( UnicodeString::TheEmptyString );
			Int len = ustr->getLength();
			for( Int i = 0; i < len; i++ )
				e->sText->appendChar( L'*' );

			break;

		}

		// ------------------------------------------------------------------------
		case GWM_CREATE:

			break;

		// ------------------------------------------------------------------------
		case GWM_DESTROY:

			// delete the edit display string
			TheDisplayStringManager->freeDisplayString( e->text );
			TheDisplayStringManager->freeDisplayString( e->sText );
			TheDisplayStringManager->freeDisplayString( e->constructText );
#if defined(GENONLINE)
			TheDisplayStringManager->freeDisplayString( e->completionHint );
			GenOnlineTextEntryForget( window );
			if( e->prefixText != nullptr )
				TheDisplayStringManager->freeDisplayString( e->prefixText );
#endif

			// delete construct list
			if( e->constructList )
				TheWindowManager->winDestroy( e->constructList );

			// free all edit data
			delete( (EntryData *)window->winGetUserData() );
			window->winSetUserData(nullptr);
			e = nullptr;
			break;

		// ------------------------------------------------------------------------
		case GWM_INPUT_FOCUS:
			if( mData1 == FALSE )
			{
				// If we're losing focus
				/// @todo need to enable this for IME support
				// ourIME->UnActivate();
				curWindow = nullptr;
				BitClear( instData->m_state, WIN_STATE_SELECTED );
				BitClear( instData->m_state, WIN_STATE_HILITED );

				if( e->constructList )
					e->constructList->winHide( TRUE );
				e->constructText->setText( UnicodeString::TheEmptyString );
				e->conCharPos = 0;
#if defined(GENONLINE)
				// GenOnline @feature jawadyzbk 03/12/2026 A field that no longer takes typing shows no selection.
				GenOnlineTextEntryClearSelection( window );
#endif
				if(TheIMEManager && TheIMEManager->isAttachedTo(window))
					TheIMEManager->attach(nullptr);
				//TheIMEManager->detach();
			}
			else
			{
				curWindow = window;
				/// @todo need to enable this for IME support
				if (TheIMEManager)
					TheIMEManager->attach( window );
				// ourIME->Activate( (void *)ApplicationHWnd );
				BitSet( instData->m_state, WIN_STATE_SELECTED );
				BitSet( instData->m_state, WIN_STATE_HILITED );
			}

			TheWindowManager->winSendSystemMsg( window->winGetOwner(),
																					GGM_FOCUS_CHANGE,
																					mData1,
																					window->winGetWindowId() );

			*(Bool*)mData2 = TRUE;
			break;

		default:
			return MSG_IGNORED;

	}

	return MSG_HANDLED;

}

/** @todo we might want to do something like this if we use IME for language
	* support in this product */
/*
// used to create interface to IME
BoolCode InitializeEntryGadget()
{
	ourIME = NEW TbIME;

	ourIME->Composition_SetMaxLength( 11 );

	return TRUE;
}

// used to destroy interface to IME
BoolCode ShutdownEntryGadget()
{
	delete ourIME;
	ourIME = nullptr;

	return TRUE;
}

void InformEntry( WideChar c )
{
	Int i, listCount = 0;
	EntryData *e;

	if( ourIME == nullptr || curWindow == nullptr )
		return;

	e = (EntryData *)curWindow->winGetUserData();

	if( (	(OurLanguage == LANGUAGE_ID_JAPANESE)			||
				(OurLanguage == LANGUAGE_ID_KOREAN)	)			&&
			(	(e->aSCIIOnly == FALSE )					&&
				(e->alphaNumericalOnly == FALSE )	&&
				(e->numericalOnly == FALSE ) ) )
	{
		e->receivedUnichar = TRUE;

		// we must eat the following keys
		switch( c )
		{
			case L'\a':
			case L'\b':
			case L'\f':
			case L'\t':
			case L'\v':
				return;

			// we must completely ignore the return key
			case L'\r':
			case L'\n':
				e->receivedUnichar = FALSE;
				return;
		}

		if( e->charPos < e->maxTextLen-1 )
		{
			e->text[ e->charPos++ ] = c;
			e->text[ e->charPos ] = 0;
		}

		// always update the construction buffer after a key has come through here.
		TheWindowManager->winStrcpy( e->constructText, (WideChar *)ourIME->Composition_Get() );
		e->conCharPos = NoxStrlen( e->constructText );

		// we might need to update our listbox
		listCount = ourIME->CandidateList_GetSize();

		if( TRUE )	//listCount == 0)
		{
			// if no entries just hide it and leave
			if( e->constructList )
				e->constructList->winHide( TRUE );
		}
		else
		{
			Int maxWidth = 0;
			ListboxData list = nullptr;
			ICoord2D constructSize, sliderSize;

			WinHide( e->constructList, FALSE );
			list = (ListBoxData)e->constructList->winGetUserData();

			e->constructList->winGetSize( &constructSize.x, &constructSize.y );
			list->slider->winGetSize( &sliderSize.x, &sliderSize.y );

			TheWindowManager->winSendSystemMsg( e->constructList, GLM_DEL_ALL, 0, 0 );

			for( i=0; i<listCount; i++ )
			{
				Int tempWidth;

				WideChar *text = (WideChar *)ourIME->CandidateList_GetItem( i );

				TheWindowManager->winGetTextSize( e->constructList->instData.font,
																					text, nullptr, &tempWidth, 0 );

				if( tempWidth > maxWidth )
					maxWidth = tempWidth;

				UnicodeString tmp(text);
				TheWindowManager->winSendSystemMsg( e->constructList, GLM_ADD_ENTRY,
																						(WindowMsgData)&tmp, -1 );
			}

			e->constructList->winSetSize( maxWidth + sliderSize.y,
																		constructSize.y );
		}
	}
}
*/

// GadgetTextEntrySetFont =====================================================
/** Set the font for a text entry control, we need to set the window
	* text font, the tooltip font, and the edit text display strings for
	* the text data itself and the secret text */
//=============================================================================
void GadgetTextEntrySetFont( GameWindow *g, GameFont *font )
{
	EntryData *entryData = (EntryData *)g->winGetUserData();
	DisplayString *dString;

	// set the font for the display strings all windows have
	dString = g->winGetInstanceData()->getTextDisplayString();
	if( dString )
		dString->setFont( font );
	dString = g->winGetInstanceData()->getTooltipDisplayString();
	if( dString )
		dString->setFont( font );

	// text entry specific
	if( entryData )
	{

		dString = entryData->text;
		if( dString )
			dString->setFont( font );
		dString = entryData->sText;
		if( dString )
			dString->setFont( font );

	}

}

// GadgetTextEntryGetText =======================================================
/** Get the text for a Text entry */
//=============================================================================
UnicodeString GadgetTextEntryGetText( GameWindow *textentry )
{

	// sanity
	if( textentry == nullptr )
		return UnicodeString::TheEmptyString;

	// verify that this is a list box
	if( BitIsSet( textentry->winGetStyle(), GWS_ENTRY_FIELD ) == FALSE )
		return UnicodeString::TheEmptyString;

	UnicodeString result;
	TheWindowManager->winSendSystemMsg( textentry, GEM_GET_TEXT, 0, (WindowMsgData)&result );
	return result;

}

//=============================================================================
void GadgetTextEntrySetMaxLen( GameWindow *g, Short length )
{
	if( g == nullptr )
		return;

	EntryData *data = static_cast<EntryData *>( g->winGetUserData() );

	if( length > ENTRY_TEXT_LEN )
		length = ENTRY_TEXT_LEN;

	data->maxTextLen = length;
}
#if defined(GENONLINE)

//=============================================================================
void GadgetTextEntrySetCompletionEnabled( GameWindow *g, Bool enabled )
{
	if( g == nullptr )
		return;

	EntryData *data = static_cast<EntryData *>( g->winGetUserData() );
	data->completionEnabled = enabled;
	data->completionHint->setText( UnicodeString::TheEmptyString );
}

//=============================================================================
Bool GadgetTextEntryIsCompletionEnabled( GameWindow *g )
{
	if( g == nullptr )
		return FALSE;

	EntryData *data = static_cast<EntryData *>( g->winGetUserData() );
	return data->completionEnabled;
}

//=============================================================================
void GadgetTextEntrySetCompletionHint( GameWindow *g, const UnicodeString &hint )
{
	if( g == nullptr )
		return;

	EntryData *data = static_cast<EntryData *>( g->winGetUserData() );
	data->completionHint->setText( hint );
}

//=============================================================================
void GadgetTextEntrySetPrefixImage( GameWindow *g, const Image *image )
{
	if( g == nullptr )
		return;

	EntryData *data = static_cast<EntryData *>( g->winGetUserData() );
	data->prefixImage = image;
}

//=============================================================================
void GadgetTextEntrySetPrefixText( GameWindow *g, const UnicodeString &text )
{
	if( g == nullptr )
		return;

	EntryData *data = static_cast<EntryData *>( g->winGetUserData() );
	if( data->prefixText == nullptr )
		data->prefixText = TheDisplayStringManager->newDisplayString();
	data->prefixText->setText( text );
}
#endif
