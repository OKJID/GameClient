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

// FILE: GadgetListBox.h //////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright (C) 2001 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
// Project:    RTS3
//
// File name:  GadgetListBox.h
//
// Created:    Colin Day, June 2001
//
// Desc:       Helpful interface for ListBoxes
//
//-----------------------------------------------------------------------------
///////////////////////////////////////////////////////////////////////////////

#pragma once

// SYSTEM INCLUDES ////////////////////////////////////////////////////////////

// USER INCLUDES //////////////////////////////////////////////////////////////
#include "GameClient/Gadget.h"
#include "GameClient/GameWindow.h"

// FORWARD REFERENCES /////////////////////////////////////////////////////////

// TYPE DEFINES ///////////////////////////////////////////////////////////////
typedef struct _RightClickStruct
{
	Int mouseX;
	Int mouseY;
	Int pos;
} RightClickStruct;

#if defined(GENONLINE)
enum ListRowAnimMode
{
    LIST_ROW_ANIM_ID = 1,      // key by item ID, for lists that change order or have insertions/deletions
    LIST_ROW_ANIM_SLOT = 2     // key by slot index, for append-only lists that don't change order
};

// GenOnline @feature arcticdolphin 08/11/2026 Kit list scroll bar images, used instead of the retail scroll bar when all exist.
enum KitScrollImage
{
	KIT_SCROLL_TRACK_TOP,
	KIT_SCROLL_TRACK_CENTER,
	KIT_SCROLL_TRACK_BOTTOM,
	KIT_SCROLL_THUMB_TOP,
	KIT_SCROLL_THUMB_CENTER,
	KIT_SCROLL_THUMB_BOTTOM,
	KIT_SCROLL_THUMB_HILITE_TOP,
	KIT_SCROLL_THUMB_HILITE_CENTER,
	KIT_SCROLL_THUMB_HILITE_BOTTOM,
	KIT_SCROLL_THUMB_DISABLED_TOP,
	KIT_SCROLL_THUMB_DISABLED_CENTER,
	KIT_SCROLL_THUMB_DISABLED_BOTTOM,
	KIT_SCROLL_UP,
	KIT_SCROLL_UP_HILITE,
	KIT_SCROLL_UP_PUSHED,
	KIT_SCROLL_UP_DISABLED,
	KIT_SCROLL_DOWN,
	KIT_SCROLL_DOWN_HILITE,
	KIT_SCROLL_DOWN_PUSHED,
	KIT_SCROLL_DOWN_DISABLED,
	KIT_SCROLL_LINE,
	KIT_SCROLL_CELL,
	KIT_SCROLL_CELL_HILITE,
	KIT_SCROLL_CELL_PUSHED,
	KIT_SCROLL_CELL_DISABLED,

	KIT_SCROLL_IMAGE_COUNT
};

// GenOnline @bugfix arcticdolphin 08/11/2026 Spans across a kit scroll column that all centre on one line.
enum KitScrollSpan
{
	KIT_SCROLL_SPAN_CONTENT, ///< the column left of the list frame line
	KIT_SCROLL_SPAN_CHEVRON, ///< the arrow chevrons
	KIT_SCROLL_SPAN_THUMB ///< the thumb box, as wide as the arrow cells
};

#endif
///////////////////////////////////////////////////////////////////////////////
// INLINING ///////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
#if defined(GENONLINE)
extern void SetListBoxRowAnimMode(GameWindow *window, ListRowAnimMode mode);
extern void ApplyListBoxRowAnimation(GameWindow *window, Int rowIndex, Int rowHeight, Int &drawY);
#endif
extern Int GadgetListBoxGetEntryBasedOnXY( GameWindow *listbox, Int x, Int y, Int &row, Int &column);
extern void GadgetListboxCreateScrollbar( GameWindow *listbox );
#if defined(GENONLINE)
extern Bool GadgetListBoxHasKitScrollBar( void ); ///< TRUE when every kit scroll bar image exists
extern const Image *GadgetListBoxGetKitScrollImage( KitScrollImage which ); ///< nullptr unless GadgetListBoxHasKitScrollBar
extern Int GadgetListBoxGetKitComboFrame( GameWindow *listbox ); ///< kit combo drop-down frame thickness, 0 for other lists
extern Int GadgetListBoxGetKitComboRowTrim( GameWindow *listbox ); ///< blank font rows a kit combo drop-down trims off each text row's top, 0 for other lists
extern Int GadgetListBoxGetKitComboHeight( GameWindow *listbox, Int rows ); ///< kit combo drop-down height for rows, 0 for other lists
extern Int GadgetListBoxGetKitListFrame( GameWindow *listbox ); ///< kit frame of a colour drawn list: the combo field border for drop-downs, the kit line for bordered lists, else 0
extern Int GadgetListBoxGetTextInset( GameWindow *listbox ); ///< height the list text drawing loses to its top inset and frame, 0 for kit combo drop-downs
extern Int GadgetListBoxGetKitScrollLineWidth( void ); ///< kit scroll column separator thickness, 0 without the kit
extern void GadgetListBoxGetKitScrollSpan( KitScrollSpan which, Int columnX, Int columnWidth, Int *spanX, Int *spanWidth ); ///< a kit scroll column span, centred on the column line
extern Bool GadgetListBoxKitScrollHasTravel( GameWindow *slider ); ///< FALSE when the kit thumb fills its track because the whole list fits
extern Bool GadgetListBoxIsIdleKitScrollPart( GameWindow *button ); ///< TRUE for the hidden thumb and the grey arrows of a kit list that fits
extern void GadgetListBoxDrawKitLines( Int x, Int y, Int width, Int height,
																			 Bool left, Bool top, Bool right, Bool bottom ); ///< kit line edges inside a rect
extern void GadgetListBoxDrawHeaderCell( GameWindow *cell, WinInstanceData *instData, Int labelInset, Int sort,
																				 Bool left, Bool right ); ///< sortable list header cell, sort 0 none, 1 ascending, 2 descending
extern Bool GadgetListBoxGetKitFrameColor( Color layoutBorder, Color *frameColor ); ///< TRUE when a layout border draws as a kit frame
extern void GadgetListBoxDrawKitFrame( Color color, Int x, Int y, Int width, Int height ); ///< kit weight frame, or a rule for thin windows
#endif
extern void GadgetListBoxAddMultiSelect( GameWindow *listbox );
extern void GadgetListBoxRemoveMultiSelect( GameWindow *listbox );
extern void GadgetListBoxSetListLength( GameWindow *listbox, Int newLength );
extern Int  GadgetListBoxGetListLength( GameWindow *listbox ); ///< Returns the maximum possible number of list entries. Length is synonymous to rows
extern Int  GadgetListBoxGetMaxSelectedLength( GameWindow *listbox ); ///< Returns the maximum possible number of list entries that can be selected
extern Int  GadgetListBoxGetNumEntries( GameWindow *listbox );
extern Int  GadgetListBoxGetNumColumns( GameWindow *listbox );
extern Int  GadgetListBoxGetColumnWidth( GameWindow *listbox, Int column );

extern void GadgetListBoxSetFont( GameWindow *listbox, GameFont *font );
extern UnicodeString GadgetListBoxGetText( GameWindow *listbox, Int row, Int column = 0);
extern UnicodeString GadgetListBoxGetTextAndColor( GameWindow *listbox, Color *color, Int row, Int column = 0);
extern Int GadgetListBoxAddEntryText( GameWindow *listbox,	UnicodeString text,	Color color, Int row, Int column = -1, Bool overwrite = TRUE);
extern Int GadgetListBoxAddEntryImage( GameWindow *listbox, const Image *image,
																			Int row, Int column = -1,
																			Bool overwrite = TRUE, Color color = 0xFFFFFFFF );
extern Int GadgetListBoxAddEntryImage( GameWindow *listbox, const Image *image,
																			Int row, Int column,
																			Int hight, Int width,
																			Bool overwrite = TRUE, Color color = 0xFFFFFFFF );
extern void GadgetListBoxSetSelected( GameWindow *listbox, Int selectIndex );
extern void GadgetListBoxSetSelected( GameWindow *listbox, const Int *selectList, Int selectCount = 1 );
extern void GadgetListBoxGetSelected( GameWindow *listbox, Int *selectList );
extern void GadgetListBoxReset( GameWindow *listbox );
#if defined(GENONLINE)

// Defers per-entry height/scrollbar recompute until End. Not nestable.
extern void GadgetListBoxBeginBatchAdd( GameWindow *listbox );
extern void GadgetListBoxEndBatchAdd( GameWindow *listbox );

// RAII Begin/End pair.
class GadgetListBoxBatchAddScope
{
public:
	explicit GadgetListBoxBatchAddScope( GameWindow *listbox ) : m_listbox( listbox ) { GadgetListBoxBeginBatchAdd( m_listbox ); }
	~GadgetListBoxBatchAddScope() { GadgetListBoxEndBatchAdd( m_listbox ); }
	GadgetListBoxBatchAddScope( const GadgetListBoxBatchAddScope& ) = delete;
	GadgetListBoxBatchAddScope& operator=( const GadgetListBoxBatchAddScope& ) = delete;
private:
	GameWindow *m_listbox;
};
#endif
extern void GadgetListBoxSetItemData( GameWindow *listbox,  void *data, Int row, Int column = 0);
extern void *GadgetListBoxGetItemData( GameWindow *listbox, Int row, Int column = 0);

extern bool GadgetListBoxIsFull(GameWindow *window);

extern Int GadgetListBoxGetBottomVisibleEntry( GameWindow *window );
extern void GadgetListBoxSetBottomVisibleEntry( GameWindow *window, Int newPos );

extern Int GadgetListBoxGetTopVisibleEntry( GameWindow *window );
extern void GadgetListBoxSetTopVisibleEntry( GameWindow *window, Int newPos );

extern void GadgetListBoxSetAudioFeedback( GameWindow *listbox, Bool enable );

//
// you can use this to set the colors for the list box all at once, note that
// it will also automatically change the colors for any attached slider
// and those slider buttons and thumb
//
extern void GadgetListBoxSetColors( GameWindow *listbox,
																	  Color enabledColor,
																	  Color enabledBorderColor,
																	  Color enabledSelectedItemColor,
																	  Color enabledSelectedItemBorderColor,
																	  Color disabledColor,
																	  Color disabledBorderColor,
																	  Color disabledSelectedItemColor,
																	  Color disabledSelectedItemBorderColor,
																	  Color hiliteColor,
																	  Color hiliteBorderColor,
																	  Color hiliteSelectedItemColor,
																	  Color hiliteSelectedItemBorderColor );

inline void GadgetListBoxSetEnabledImage( GameWindow *g, const Image *image )													{ g->winSetEnabledImage( 0, image ); }
inline void GadgetListBoxSetEnabledColor( GameWindow *g, Color color )													{ g->winSetEnabledColor( 0, color ); }
inline void GadgetListBoxSetEnabledBorderColor( GameWindow *g, Color color )										{ g->winSetEnabledBorderColor( 0, color ); }
inline void GadgetListBoxSetEnabledSelectedItemImageLeft( GameWindow *g, const Image *image )					{ g->winSetEnabledImage( 1, image ); }
inline void GadgetListBoxSetEnabledSelectedItemImageRight( GameWindow *g, const Image *image )				{ g->winSetEnabledImage( 2, image ); }
inline void GadgetListBoxSetEnabledSelectedItemImageCenter( GameWindow *g, const Image *image )				{ g->winSetEnabledImage( 3, image ); }
inline void GadgetListBoxSetEnabledSelectedItemImageSmallCenter( GameWindow *g, const Image *image )	{ g->winSetEnabledImage( 4, image ); }
inline void GadgetListBoxSetEnabledSelectedItemColor( GameWindow *g, Color color )							{ g->winSetEnabledColor( 1, color ); }
inline void GadgetListBoxSetEnabledSelectedItemBorderColor( GameWindow *g, Color color )				{ g->winSetEnabledBorderColor( 1, color ); }
inline const Image *GadgetListBoxGetEnabledImage( GameWindow *g )												{ return g->winGetEnabledImage( 0 ); }
inline Color  GadgetListBoxGetEnabledColor( GameWindow *g )												{ return g->winGetEnabledColor( 0 ); }
inline Color  GadgetListBoxGetEnabledBorderColor( GameWindow *g )									{ return g->winGetEnabledBorderColor( 0 ); }
inline const Image *GadgetListBoxGetEnabledSelectedItemImageLeft( GameWindow *g )				{ return g->winGetEnabledImage( 1 ); }
inline const Image *GadgetListBoxGetEnabledSelectedItemImageRight( GameWindow *g )			{ return g->winGetEnabledImage( 2 ); }
inline const Image *GadgetListBoxGetEnabledSelectedItemImageCenter( GameWindow *g )			{ return g->winGetEnabledImage( 3 ); }
inline const Image *GadgetListBoxGetEnabledSelectedItemImageSmallCenter( GameWindow *g ){ return g->winGetEnabledImage( 4 ); }
inline Color	GadgetListBoxGetEnabledSelectedItemColor( GameWindow *g )						{ return g->winGetEnabledColor( 1 ); }
inline Color	GadgetListBoxGetEnabledSelectedItemBorderColor( GameWindow *g )			{ return g->winGetEnabledBorderColor( 1 ); }

inline void GadgetListBoxSetDisabledImage( GameWindow *g, const Image *image )												{ g->winSetDisabledImage( 0, image ); }
inline void GadgetListBoxSetDisabledColor( GameWindow *g, Color color )													{ g->winSetDisabledColor( 0, color ); }
inline void GadgetListBoxSetDisabledBorderColor( GameWindow *g, Color color )										{ g->winSetDisabledBorderColor( 0, color ); }
inline void GadgetListBoxSetDisabledSelectedItemImageLeft( GameWindow *g, const Image *image )				{ g->winSetDisabledImage( 1, image ); }
inline void GadgetListBoxSetDisabledSelectedItemImageRight( GameWindow *g, const Image *image )				{ g->winSetDisabledImage( 2, image ); }
inline void GadgetListBoxSetDisabledSelectedItemImageCenter( GameWindow *g, const Image *image )			{ g->winSetDisabledImage( 3, image ); }
inline void GadgetListBoxSetDisabledSelectedItemImageSmallCenter( GameWindow *g, const Image *image )	{ g->winSetDisabledImage( 4, image ); }
inline void GadgetListBoxSetDisabledSelectedItemColor( GameWindow *g, Color color )							{ g->winSetDisabledColor( 1, color ); }
inline void GadgetListBoxSetDisabledSelectedItemBorderColor( GameWindow *g, Color color )				{ g->winSetDisabledBorderColor( 1, color ); }
inline const Image *GadgetListBoxGetDisabledImage( GameWindow *g )												{ return g->winGetDisabledImage( 0 ); }
inline Color	GadgetListBoxGetDisabledColor( GameWindow *g )												{ return g->winGetDisabledColor( 0 ); }
inline Color	GadgetListBoxGetDisabledBorderColor( GameWindow *g )									{ return g->winGetDisabledBorderColor( 0 ); }
inline const Image *GadgetListBoxGetDisabledSelectedItemImageLeft( GameWindow *g )				{ return g->winGetDisabledImage( 1 ); }
inline const Image *GadgetListBoxGetDisabledSelectedItemImageRight( GameWindow *g )				{ return g->winGetDisabledImage( 2 ); }
inline const Image *GadgetListBoxGetDisabledSelectedItemImageCenter( GameWindow *g )			{ return g->winGetDisabledImage( 3 ); }
inline const Image *GadgetListBoxGetDisabledSelectedItemImageSmallCenter( GameWindow *g	)	{ return g->winGetDisabledImage( 4 ); }
inline Color	GadgetListBoxGetDisabledSelectedItemColor( GameWindow *g )						{ return g->winGetDisabledColor( 1 ); }
inline Color	GadgetListBoxGetDisabledSelectedItemBorderColor( GameWindow *g )			{ return g->winGetDisabledBorderColor( 1 ); }

inline void GadgetListBoxSetHiliteImage( GameWindow *g, const Image *image )												{ g->winSetHiliteImage( 0, image ); }
inline void GadgetListBoxSetHiliteColor( GameWindow *g, Color color )													{ g->winSetHiliteColor( 0, color ); }
inline void GadgetListBoxSetHiliteBorderColor( GameWindow *g, Color color )										{ g->winSetHiliteBorderColor( 0, color ); }
inline void GadgetListBoxSetHiliteSelectedItemImageLeft( GameWindow *g, const Image *image )				{ g->winSetHiliteImage( 1, image ); }
inline void GadgetListBoxSetHiliteSelectedItemImageRight( GameWindow *g, const Image *image )				{ g->winSetHiliteImage( 2, image ); }
inline void GadgetListBoxSetHiliteSelectedItemImageCenter( GameWindow *g, const Image *image )			{ g->winSetHiliteImage( 3, image ); }
inline void GadgetListBoxSetHiliteSelectedItemImageSmallCenter( GameWindow *g, const Image *image )	{ g->winSetHiliteImage( 4, image ); }
inline void GadgetListBoxSetHiliteSelectedItemColor( GameWindow *g, Color color )							{ g->winSetHiliteColor( 1, color ); }
inline void GadgetListBoxSetHiliteSelectedItemBorderColor( GameWindow *g, Color color )				{ g->winSetHiliteBorderColor( 1, color ); }
inline const Image *GadgetListBoxGetHiliteImage( GameWindow *g )												{ return g->winGetHiliteImage( 0 ); }
inline Color	GadgetListBoxGetHiliteColor( GameWindow *g )												{ return g->winGetHiliteColor( 0 ); }
inline Color	GadgetListBoxGetHiliteBorderColor( GameWindow *g )									{ return g->winGetHiliteBorderColor( 0 ); }
inline const Image *GadgetListBoxGetHiliteSelectedItemImageLeft( GameWindow *g )				{ return g->winGetHiliteImage( 1 ); }
inline const Image *GadgetListBoxGetHiliteSelectedItemImageRight( GameWindow *g )				{ return g->winGetHiliteImage( 2 ); }
inline const Image *GadgetListBoxGetHiliteSelectedItemImageCenter( GameWindow *g )			{ return g->winGetHiliteImage( 3 ); }
inline const Image *GadgetListBoxGetHiliteSelectedItemImageSmallCenter( GameWindow *g )	{ return g->winGetHiliteImage( 4 ); }
inline Color	GadgetListBoxGetHiliteSelectedItemColor( GameWindow *g )						{ return g->winGetHiliteColor( 1 ); }
inline Color	GadgetListBoxGetHiliteSelectedItemBorderColor( GameWindow *g )			{ return g->winGetHiliteBorderColor( 1 ); }

inline GameWindow *GadgetListBoxGetSlider( GameWindow *g )
{
	ListboxData *listData = (ListboxData *)g->winGetUserData();

	if( listData && listData->slider )
		return listData->slider;
	return nullptr;
}
inline GameWindow *GadgetListBoxGetUpButton( GameWindow *g )
{
	ListboxData *listData = (ListboxData *)g->winGetUserData();

	if( listData && listData->upButton )
		return listData->upButton;
	return nullptr;
}
inline GameWindow *GadgetListBoxGetDownButton( GameWindow *g )
{
	ListboxData *listData = (ListboxData *)g->winGetUserData();

	if( listData && listData->downButton )
		return listData->downButton;
	return nullptr;

}

// EXTERNALS //////////////////////////////////////////////////////////////////
