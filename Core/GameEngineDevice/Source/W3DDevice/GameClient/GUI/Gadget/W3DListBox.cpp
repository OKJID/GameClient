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


// FILE: W3DListBox.cpp ///////////////////////////////////////////////////////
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
// File name: W3DListBox.cpp
//
// Created:   Colin Day, June 2001
//
// Desc:      W3D implementation for the list box control
//
//-----------------------------------------------------------------------------
///////////////////////////////////////////////////////////////////////////////

// SYSTEM INCLUDES ////////////////////////////////////////////////////////////
#include <stdlib.h>

// USER INCLUDES //////////////////////////////////////////////////////////////
#if defined(GENONLINE)
#include "Common/GOUIColors.h"
#endif
#include "GameClient/GameWindowGlobal.h"
#include "GameClient/GameWindowManager.h"
#if defined(GENONLINE)
#include "GameClient/GadgetComboBox.h"
#endif
#include "GameClient/GadgetListBox.h"
#if defined(GENONLINE)
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/Mouse.h"
#endif
#include "W3DDevice/GameClient/W3DGadget.h"
#include "W3DDevice/GameClient/W3DDisplay.h"

// DEFINES ////////////////////////////////////////////////////////////////////

// PRIVATE TYPES //////////////////////////////////////////////////////////////

// PRIVATE DATA ///////////////////////////////////////////////////////////////

// PUBLIC DATA ////////////////////////////////////////////////////////////////

// PRIVATE PROTOTYPES /////////////////////////////////////////////////////////

#if defined(GENONLINE)
extern void W3DGadgetVerticalSliderKitTrackDraw( GameWindow *window, WinInstanceData *instData );
extern void W3DGadgetVerticalSliderKitThumbDraw( GameWindow *window, WinInstanceData *instData );
extern void W3DGadgetPushButtonKitScrollArrowDraw( GameWindow *window, WinInstanceData *instData );
// The fill strength of the kit art, FILL_ALPHA of GenOnline/tools/genonline_ui_kit.py.
static const UnsignedInt KIT_FILL_ALPHA = 184;

#endif
///////////////////////////////////////////////////////////////////////////////
// PRIVATE FUNCTIONS //////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

#if defined(GENONLINE)
// GenOnline @feature arcticdolphin 08/11/2026 Give the list scroll bar the kit draws when the GO kit scroll images exist.
static void assignKitScrollBarDraws( ListboxData *list )
{
	// only scroll bars still on their default draws, so custom draws stay
	if( list == nullptr || list->slider == nullptr || list->slider->winGetDrawFunc() != W3DGadgetVerticalSliderDraw )
		return;
	if( GadgetListBoxHasKitScrollBar() == FALSE )
		return;

	list->slider->winSetDrawFunc( W3DGadgetVerticalSliderKitTrackDraw );

	GameWindow *thumb = list->slider->winGetChild();
	if( thumb && thumb->winGetDrawFunc() == W3DGadgetPushButtonImageDraw )
		thumb->winSetDrawFunc( W3DGadgetVerticalSliderKitThumbDraw );
	if( list->upButton && list->upButton->winGetDrawFunc() == W3DGadgetPushButtonImageDraw )
		list->upButton->winSetDrawFunc( W3DGadgetPushButtonKitScrollArrowDraw );
	if( list->downButton && list->downButton->winGetDrawFunc() == W3DGadgetPushButtonImageDraw )
		list->downButton->winSetDrawFunc( W3DGadgetPushButtonKitScrollArrowDraw );
}

// GenOnline @feature arcticdolphin 08/11/2026 Kit combo drop-down lists line up with and frame like their combo field.
// Kit combo drop-down rows start where the combo field text starts, other rows keep their margin, x is already inside the frame
static Int getListTextOffsetX( GameWindow *window )
{
	Int frame = GadgetListBoxGetKitListFrame( window );
	if( frame <= 0 )
		return GameWindowManager::winScaleLayoutSize( TEXT_X_OFFSET );
	if( GadgetListBoxGetKitComboFrame( window ) <= 0 )
		return GameWindowManager::winScaleLayoutSize( TEXT_X_OFFSET ) - frame;

	GameWindow *editBox = GadgetComboBoxGetEditBox( window->winGetParent() );
	EntryData *e = editBox ? (EntryData *)editBox->winGetUserData() : nullptr;
	Int offset = GameWindowManager::winScaleLayoutSize( 5 );
	if( e && e->drawTextFromStart )
		offset += GameWindowManager::winScaleLayoutSize( 5 );
	else
		offset += GameWindowManager::winScaleLayoutSize( 2 );
	return offset - frame;
}

static void drawKitComboFrame( Int x, Int y, Int width, Int height )
{
	// GenOnline @bugfix arcticdolphin 08/11/2026 An open drop-down hides the controls under it, the kit field fill is translucent.
	TheDisplay->drawFillRect( x, y, width, height, GOUIColor( GOUICOLOR_FIELD_FILL, GameMakeColor( 5, 7, 15, 255 ) ) );
	// GenOnline @tweak arcticdolphin 11/12/2026 Like the retail list, a faint one pixel edge runs down both sides and along the bottom.
	const Color edge = GameMakeColor( 90, 96, 120, 255 );
	TheDisplay->drawFillRect( x, y, 1, height, edge );
	TheDisplay->drawFillRect( x + width - 1, y, 1, height, edge );
	TheDisplay->drawFillRect( x, y + height - 1, width, 1, edge );
}

#endif
// drawHiliteBar ==============================================================
/** Draw image for the hilite bar */
//=============================================================================
static void drawHiliteBar( const Image *left, const Image *right,
													 const Image *center, const Image *smallCenter,
													 Int startX, Int startY,
													 Int endX, Int endY )
{
	ICoord2D barWindowSize;  // end point of bar from window origin
	Int xOffset = 0, yOffset = 0;  // incase we want this functionality later
#if !defined(GENONLINE)
	ICoord2D start, end;
	Int i;
	IRegion2D clipRegion;
#endif



	barWindowSize.x = endX - startX;
	barWindowSize.y = endY - startY;

	//
	// the bar window size will always be at least big enough to accommodate
	// the left and right ends
	//
	if( barWindowSize.x < left->getImageWidth() + right->getImageWidth() )
		barWindowSize.x = left->getImageWidth() + right->getImageWidth();

#if defined(GENONLINE)
	TheWindowManager->winDrawThreePieceImage( left, center, smallCenter, right,
																						 startX + xOffset, startY + yOffset, barWindowSize.x, barWindowSize.y );
#else
	// get image sizes for the ends
	ICoord2D leftSize, rightSize;
	leftSize.x = left->getImageWidth();
	leftSize.y = left->getImageHeight();
	rightSize.x = right->getImageWidth();
	rightSize.y = right->getImageHeight();

	// get two key points used in the end drawing
	ICoord2D leftEnd, rightStart;
	leftEnd.x = startX + leftSize.x + xOffset;
	leftEnd.y = startY + barWindowSize.y + yOffset;
	rightStart.x = startX + barWindowSize.x - rightSize.x + xOffset;
	rightStart.y = startY + yOffset;

	// draw the center repeating bar
	Int centerWidth, pieces;

	// get width we have to draw our repeating center in
	centerWidth = rightStart.x - leftEnd.x;

	// how many whole repeating pieces will fit in that width
	pieces = centerWidth / center->getImageWidth();



	// draw the pieces
	start.x = leftEnd.x;
	start.y = startY + yOffset;
	end.y = start.y + barWindowSize.y;
	for( i = 0; i < pieces; i++ )
	{

		end.x = start.x + center->getImageWidth();
		TheWindowManager->winDrawImage( center,
																		start.x, start.y,
																		end.x, end.y );
		start.x += center->getImageWidth();

	}

	//
	// how many small repeating pieces will fit in the gap from where the
	// center repeating bar stopped and the right image, draw them
	// and overlapping underneath where the right end will go
	//
		// set the text clip region to the outline of the listbox
	clipRegion.lo.x = leftEnd.x;
	clipRegion.lo.y = startY + yOffset;
	clipRegion.hi.x = leftEnd.x + centerWidth;
	clipRegion.hi.y = start.y + barWindowSize.y;
	TheDisplay->setClipRegion(&clipRegion);
	centerWidth = rightStart.x - start.x;
	if( centerWidth )
	{

		pieces = centerWidth / smallCenter->getImageWidth() + 1;
		end.y = start.y + barWindowSize.y;
		for( i = 0; i < pieces; i++ )
		{

			end.x = start.x + smallCenter->getImageWidth();
			TheWindowManager->winDrawImage( smallCenter,
																			start.x, start.y,
																			end.x, end.y );
			start.x += smallCenter->getImageWidth();

		}

	}
	TheDisplay->enableClipping(FALSE);
	// draw left end
	start.x = startX + xOffset;
	start.y = startY + yOffset;
	end = leftEnd;
	TheWindowManager->winDrawImage(left, start.x, start.y, end.x, end.y);

	// draw right end
	start = rightStart;
	end.x = start.x + rightSize.x;
	end.y = start.y + barWindowSize.y;
	TheWindowManager->winDrawImage(right, start.x, start.y, end.x, end.y);
#endif

}

// drawListBoxText ============================================================
/** Draw the text for a listbox */
//=============================================================================
#if defined(GENONLINE)
// GenOnline @tweak arcticdolphin 09/12/2026 Text wider than its column of a multi column list ends in an ellipsis and keeps a gap to the next column.
static void drawKitCellText( DisplayString *string, Bool ellipsis, IRegion2D region, Int x, Int y, Color color, Color dropColor )
{
	Int textWidth = 0;
	Int textHeight = 0;
	string->getSize( &textWidth, &textHeight );
	const Int dot = (std::max)( 1, textHeight / 8 );
	const Int room = region.hi.x - dot * 2 - x;
	if( !ellipsis || textWidth <= room )
	{
		string->setClipRegion( &region );
		string->draw( x, y, color, dropColor );
		return;
	}

	Int fit = 0;
	for( Int lo = 1, hi = string->getTextLength(); lo <= hi; )
	{
		const Int mid = (lo + hi) / 2;
		if( string->getWidth( mid ) + dot * 6 <= room )
		{
			fit = mid;
			lo = mid + 1;
		}
		else
		{
			hi = mid - 1;
		}
	}

	const Int cut = x + string->getWidth( fit );
	// A column too narrow for the dots, such as a hidden one, draws nothing, because the dots are not clipped to it.
	const Bool dotsFit = cut + dot * 6 <= region.hi.x;
	region.hi.x = (std::min)( region.hi.x, cut );
	string->setClipRegion( &region );
	string->draw( x, y, color, dropColor );

	const Int dotY = y + textHeight * 3 / 4 - dot;
	if( !dotsFit || dotY < region.lo.y || dotY + dot > region.hi.y )
	{
		return;
	}
	for( Int k = 0; k < 3; ++k )
	{
		TheDisplay->drawFillRect( cut + dot + k * dot * 2, dotY, dot, dot, color );
	}
}

#endif
static void drawListBoxText( GameWindow *window, WinInstanceData *instData,
														 Int x, Int y, Int width, Int height,
														 Bool useImages )
{
	Int drawY;
	ListboxData *list = (ListboxData *)window->winGetUserData();
	Int i;
	Bool selected;
	Int listLineHeight;
	Color textColor;
//	W3DGameWindow *w3dWindow = static_cast<W3DGameWindow *>(window);
	IRegion2D clipRegion;
	ICoord2D start, end;

	//
	// save the clipping information region cause we're going to use it here
	// in drawing the text
	//
//	TheWindowManager->winGetClipRegion( &clipRegion );

	// set clip region to inside the outline box.
//	TheWindowManager->winSetClipRegion( x, y, width, height );

	// set the text clip region to the outline of the listbox
	clipRegion.lo.x = x + 1;
	clipRegion.lo.y = y -3;
	clipRegion.hi.x = x + width - 1;
	clipRegion.hi.y = y + height - 1;

	drawY = y - list->displayPos;
#if defined(GENONLINE)
	// GenOnline @tweak arcticdolphin 08/11/2026 Compact kit combo drop-down rows draw their text from above the row by the trimmed blank top.
	const Int textTrim = GadgetListBoxGetKitComboRowTrim( window );

	// GenOnline @feature arcticdolphin 08/11/2026 An open kit combo drop-down highlights the row a click would pick, else its selection.
	Int hoverRow = -1;
	if( TheMouse != nullptr && GadgetListBoxGetKitComboFrame( window ) > 0 )
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		if( mouse->pos.x >= x && mouse->pos.x < x + width && mouse->pos.y >= y && mouse->pos.y < y + height )
		{
			Int column;
			GadgetListBoxGetEntryBasedOnXY( window, mouse->pos.x, mouse->pos.y, hoverRow, column );
		}
	}
#endif

	for( i = 0; ; i++ )
	{

		if( i > 0 )
			if( list->listData[(i - 1)].listHeight >
					(list->displayPos + list->displayHeight) )
				break;

		if( i == list->endPos )
			break;

		if( list->listData[i].listHeight < list->displayPos )
		{
			drawY += (list->listData[i].height + 1);
			continue;
		}

		listLineHeight = list->listData[i].height + 1;
		//textColor =  list->listData[i].textColor;
		selected = FALSE;

#if defined(GENONLINE)
		int rowDrawY = drawY;
		ApplyListBoxRowAnimation(window, i, listLineHeight, rowDrawY);

		if (list->multiSelect)
#else
		if( list->multiSelect )
#endif
		{
			Int j = 0;

			while( list->selections[j] >= 0 )
			{
				if( i == list->selections[j] )
				{
					selected = TRUE;
					break;
				}

				j++;
			}
		}
#if defined(GENONLINE)
		else if( hoverRow >= 0 )
		{
			if( i == hoverRow )
				selected = TRUE;
		}
#endif
		else
		{
			if( i == list->selectPos )
				selected = TRUE;
		}

		// this item is selected, draw the selection color or image
		if( selected )
		{

			if( useImages )
			{
				const Image *left, *right, *center, *smallCenter;

				if( BitIsSet( window->winGetStatus(), WIN_STATUS_ENABLED ) == FALSE )
				{

					left				= GadgetListBoxGetDisabledSelectedItemImageLeft( window );
					right				= GadgetListBoxGetDisabledSelectedItemImageRight( window );
					center			= GadgetListBoxGetDisabledSelectedItemImageCenter( window );
					smallCenter = GadgetListBoxGetDisabledSelectedItemImageSmallCenter( window );

				}
				else if( BitIsSet( instData->getState(), WIN_STATE_HILITED ) )
				{

					left				= GadgetListBoxGetHiliteSelectedItemImageLeft( window );
					right				= GadgetListBoxGetHiliteSelectedItemImageRight( window );
					center			= GadgetListBoxGetHiliteSelectedItemImageCenter( window );
					smallCenter = GadgetListBoxGetHiliteSelectedItemImageSmallCenter( window );

				}
				else
				{

					left				= GadgetListBoxGetEnabledSelectedItemImageLeft( window );
					right				= GadgetListBoxGetEnabledSelectedItemImageRight( window );
					center			= GadgetListBoxGetEnabledSelectedItemImageCenter( window );
					smallCenter = GadgetListBoxGetEnabledSelectedItemImageSmallCenter( window );

				}

				// draw select image across area

				//
				// where are we going to draw ... taking into account the clipping
				// region of the edge of the listbox
				//
				start.x = x;
#if defined(GENONLINE)
				start.y = rowDrawY;
#else
				start.y = drawY;
#endif
				end.x = start.x + width;
				end.y = start.y + listLineHeight;
#if defined(GENONLINE)
				// GenOnline @bugfix arcticdolphin 28/11/2026 A lit row of a kit list reaches the scroll column, only the text keeps its gap to the scroll bar.
				if( list->slider && !list->slider->winIsHidden() && GadgetListBoxGetKitScrollLineWidth() > 0 )
					end.x += GameWindowManager::winScaleLayoutSize( 3 );
#endif

				if( end.y > clipRegion.hi.y )
					end.y = clipRegion.hi.y;
				if( start.y < clipRegion.lo.y )
					start.y = clipRegion.lo.y;

				if( left && right && center && smallCenter )
					drawHiliteBar( left, right, center, smallCenter, start.x + 1, start.y, end.x , end.y );

			}
			else
			{
				Color selectColor = WIN_COLOR_UNDEFINED,
							selectBorder = WIN_COLOR_UNDEFINED;

				if( BitIsSet( window->winGetStatus(), WIN_STATUS_ENABLED ) == FALSE )
				{
					selectColor  = GadgetListBoxGetDisabledSelectedItemColor( window );
					selectBorder = GadgetListBoxGetDisabledSelectedItemBorderColor( window );
				}
				else if( BitIsSet( instData->getState(), WIN_STATE_HILITED ) )
				{
					selectColor  = GadgetListBoxGetHiliteSelectedItemColor( window );
					selectBorder = GadgetListBoxGetHiliteSelectedItemBorderColor( window );
				}
				else
				{
					selectColor  = GadgetListBoxGetEnabledSelectedItemColor( window );
					selectBorder = GadgetListBoxGetEnabledSelectedItemBorderColor( window );
				}

				// draw border

				//
				// where are we going to draw ... taking into account the clipping
				// region of the edge of the listbox
				//
				start.x = x;
#if defined(GENONLINE)
				start.y = rowDrawY;
#else
				start.y = drawY;
#endif
				end.x = start.x + width;
				end.y = start.y + listLineHeight;

				if( end.y > clipRegion.hi.y )
					end.y = clipRegion.hi.y;
				if( start.y < clipRegion.lo.y )
					start.y = clipRegion.lo.y;

#if defined(GENONLINE)
				// GenOnline @tweak arcticdolphin 01/12/2026 Lists mark the selected row with its fill only.
				selectBorder = WIN_COLOR_UNDEFINED;
#endif
				if( selectBorder != WIN_COLOR_UNDEFINED )
					TheWindowManager->winOpenRect( selectBorder,
																				 WIN_DRAW_LINE_WIDTH,
																				 start.x, start.y,
																				 end.x, end.y );

				// draw filled inner rect

				//
				// where are we going to draw ... taking into account the clipping
				// region of the edge of the listbox
				//
				start.x = x + 1;
#if defined(GENONLINE)
				start.y = rowDrawY + 1;
#else
				start.y = drawY + 1;
#endif
				end.x = start.x + width - 2;
				end.y = start.y + listLineHeight - 2;

				if( end.y > clipRegion.hi.y )
					end.y = clipRegion.hi.y;
				if( start.y < clipRegion.lo.y )
					start.y = clipRegion.lo.y;

				if( selectColor != WIN_COLOR_UNDEFINED )
					TheWindowManager->winFillRect( selectColor,
																				 WIN_DRAW_LINE_WIDTH,
																				 start.x, start.y,
																				 end.x, end.y );

			}

		}




		Color dropColor = TheWindowManager->winMakeColor( 0, 0, 0, 255 );
		DisplayString *string;
#if defined(GENONLINE)
		// GenOnline @tweak arcticdolphin 08/11/2026 The text margin scales with the screen height.
		const Int textOffsetX = getListTextOffsetX( window );
#endif

		ListEntryCell *cells = list->listData[i].cell;
		Int columnX = x;
		IRegion2D columnRegion;
		if( cells )
		{
			// loop through all the cells
			for( Int j = 0; j < list->columns; j++ )
			{
				// setup the Clip Region size

				columnRegion.lo.x = columnX;
#if defined(GENONLINE)
				columnRegion.lo.y = rowDrawY - textTrim;
#else
				columnRegion.lo.y = drawY;
#endif
				if(list->columns == 1 && list->slider && list->slider->winIsHidden())
					columnRegion.hi.x = columnX + width-3;
				else
					columnRegion.hi.x = columnX + list->columnWidth[j];
#if defined(GENONLINE)
				columnRegion.hi.y = rowDrawY + list->listData[i].height;
#else
				columnRegion.hi.y = drawY + list->listData[i].height;
#endif
				if(columnRegion.lo.y < clipRegion.lo.y )
					columnRegion.lo.y = clipRegion.lo.y;
				if( columnRegion.hi.y > clipRegion.hi.y )
					columnRegion.hi.y = clipRegion.hi.y;

				// Display the Text Case;
				if(cells[j].cellType == LISTBOX_TEXT)
				{
					textColor = cells[j].color;
					string = (DisplayString *)cells[j].data;
					if( BitIsSet( window->winGetStatus(), WIN_STATUS_ONE_LINE ) == TRUE )
					{
						string->setWordWrap(0);
						// make sure the font of the text is the same as the windows
						if( string->getFont() != window->winGetFont() )
							string->setFont( window->winGetFont() );

						// draw this text after setting the clip region for it
						string->setClipRegion( &columnRegion );
#if defined(GENONLINE)
						drawKitCellText( string, list->columns > 1, columnRegion, columnX + textOffsetX,
														 rowDrawY - textTrim, textColor, dropColor );
#else
						string->draw( columnX + TEXT_X_OFFSET,
													drawY,
													textColor,
													dropColor );
#endif

					}
					else
					{

						// make sure the font of the text is the same as the windows
						if( string->getFont() != window->winGetFont() )
							string->setFont( window->winGetFont() );

						// set clip region and draw
						string->setClipRegion( &columnRegion );
#if defined(GENONLINE)
						drawKitCellText( string, list->columns > 1, columnRegion, columnX + textOffsetX,
														 rowDrawY - textTrim, textColor, dropColor );
#else
						string->draw( columnX + TEXT_X_OFFSET,
													drawY,
													textColor,
													dropColor );
#endif
					}
				}
				else if(cells[j].cellType == LISTBOX_IMAGE && cells[j].data)
				{
					Int width, height;
					if (cells[j].width > 0)
						width = cells[j].width;
					else
						width = list->columnWidth[j];
					if(cells[j].height > 0)
						height = cells[j].height;
					else
						height = list->listData[i].height;
					if(j == 0)
						width--;
					Int offsetX,offsetY;
					if(width < list->columnWidth[j])
						offsetX = columnX + ((list->columnWidth[j] - width) / 2);
					else
						offsetX = columnX;
					if(height < list->listData[i].height)
#if defined(GENONLINE)
						offsetY = rowDrawY + ((list->listData[i].height - height) / 2);
#else
						offsetY = drawY + ((list->listData[i].height - height) / 2);
#endif
					else
#if defined(GENONLINE)
						offsetY = rowDrawY;
#else
						offsetY = drawY;
#endif

					offsetY++;
					if(offsetX <x+1)
						offsetX = x+1;
					TheDisplay->setClipRegion( &columnRegion );
					TheWindowManager->winDrawImage( (const Image *)cells[j].data,
																offsetX, offsetY,
																offsetX + width, offsetY + height,cells[j].color );

				}
				columnX = columnX + list->columnWidth[j];
			}
		}


		drawY += listLineHeight;
		TheDisplay->enableClipping(FALSE);
	}

//	TheWindowManager->winSetClipRegion( clipRegion.lo.x, clipRegion.lo.y,
//																			clipRegion.hi.x, clipRegion.hi.y );

}

///////////////////////////////////////////////////////////////////////////////
// PUBLIC FUNCTIONS ///////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

// W3DGadgetListBoxDraw =======================================================
/** Draw colored list box using standard graphics */
//=============================================================================
void W3DGadgetListBoxDraw( GameWindow *window, WinInstanceData *instData )
{
	Int width, height, fontHeight, x, y;
	Color background, border, titleColor, titleBorder;
	ListboxData *list = (ListboxData *)window->winGetUserData();
	ICoord2D size;
	DisplayString *title = instData->getTextDisplayString();

	// get window position and size
	window->winGetScreenPosition( &x, &y );
	window->winGetSize( &size.x, &size.y );

#if defined(GENONLINE)
	assignKitScrollBarDraws( list );

#endif
	// get font height
	fontHeight = TheWindowManager->winFontHeight( instData->getFont() );

	// alias width and height from size
	width = size.x;
	height = size.y;

	// get the right colors
	if( BitIsSet( window->winGetStatus(), WIN_STATUS_ENABLED ) == FALSE )
	{
		background		= GadgetListBoxGetDisabledColor( window );
		border				= GadgetListBoxGetDisabledBorderColor( window );
		titleColor		= window->winGetDisabledTextColor();
		titleBorder		= window->winGetDisabledTextBorderColor();
	}
	else if( BitIsSet( instData->getState(), WIN_STATE_HILITED ) )
	{
		background		= GadgetListBoxGetHiliteColor( window );
		border				= GadgetListBoxGetHiliteBorderColor( window );
		titleColor		= window->winGetHiliteTextColor();
		titleBorder		= window->winGetHiliteTextBorderColor();
	}
	else
	{
		background		= GadgetListBoxGetEnabledColor( window );
		border				= GadgetListBoxGetEnabledBorderColor( window );
		titleColor		= window->winGetEnabledTextColor();
		titleBorder		= window->winGetEnabledTextBorderColor();
	}

	// Draw the title
	if( title && title->getTextLength() )
	{

		// set the font of this text to that of the window if not already
		if( title->getFont() != window->winGetFont() )
			title->setFont( window->winGetFont() );

		// draw the text
		title->draw( x + 1, y, titleColor, titleBorder );

		y += fontHeight + 1;
		height -= fontHeight + 1;

	}

#if defined(GENONLINE)
	// GenOnline @feature arcticdolphin 08/11/2026 Kit combo drop-down lists wear the combo field frame, joined to the field.
	const Int comboFrame = GadgetListBoxGetKitComboFrame( window );
	if( comboFrame > 0 )
	{
		drawKitComboFrame( x, y, width, height );
		border = WIN_COLOR_UNDEFINED;
		background = WIN_COLOR_UNDEFINED;
	}

	// GenOnline @tweak arcticdolphin 08/11/2026 Other kit lists keep their background and draw their border at the kit line weight.
	const Int listFrame = GadgetListBoxGetKitListFrame( window );
	const Bool kitBorder = comboFrame <= 0 && listFrame > 0;
	if( kitBorder )
	{
		border = WIN_COLOR_UNDEFINED;
		// GenOnline @tweak arcticdolphin 09/12/2026 A framed list with a background takes the kit fill at the strength of the kit panels and fields.
		if( background != WIN_COLOR_UNDEFINED && (background >> 24) != 0 )
			background = (GOUIColor( GOUICOLOR_FIELD_FILL, background ) & 0x00FFFFFF) | (KIT_FILL_ALPHA << 24);
	}

#endif
	// draw the back border
	if( border != WIN_COLOR_UNDEFINED )
		TheWindowManager->winOpenRect( border, WIN_DRAW_LINE_WIDTH,
																	 x, y, x + width, y + height );

	// draw background
	if( background != WIN_COLOR_UNDEFINED )
		TheWindowManager->winFillRect( background, WIN_DRAW_LINE_WIDTH,
																	 x + 1, y + 1,
																	 x + width - 1, y + height - 1 );

#if defined(GENONLINE)
	if( kitBorder )
		GadgetListBoxDrawKitLines( x, y, width, height, TRUE, TRUE, TRUE, TRUE );
	// GenOnline @tweak arcticdolphin 01/12/2026 The scroll bar sits in its own column behind one frame line on its left.
	// GenOnline @tweak arcticdolphin 03/12/2026 A list without a frame of its own also separates its scroll column.
	if( comboFrame <= 0 && list->slider && !list->slider->winIsHidden() && GadgetListBoxHasKitScrollBar() )
	{
		Int sliderX, sliderY;
		list->slider->winGetScreenPosition( &sliderX, &sliderY );
		const Int line = GadgetListBoxGetKitScrollLineWidth();
		GadgetListBoxDrawKitLines( sliderX - line, y, line, height, TRUE, FALSE, FALSE, FALSE );
	}

#endif
	// If ScrollBar was requested ... adjust width.
	if( list->slider  && !list->slider->winIsHidden())
	{
		ICoord2D sliderSize;

		list->slider->winGetSize( &sliderSize.x, &sliderSize.y );
#if defined(GENONLINE)
		// GenOnline @tweak arcticdolphin 08/11/2026 Keep the text clear of the scaled scroll bar.
		width -= (sliderSize.x + GameWindowManager::winScaleLayoutSize( 3 ));

	}
#else
		width -= (sliderSize.x +3);
#endif

#if defined(GENONLINE)
	if( listFrame > 0 )
	{
		x += listFrame;
		width -= listFrame;
		if( list->slider == nullptr || list->slider->winIsHidden() )
			width -= listFrame;
#endif
	}

	// draw the text
#if defined(GENONLINE)
	drawListBoxText( window, instData, x, y + 4 , width, height-4-listFrame, TRUE );
#else
	drawListBoxText( window, instData, x, y + 4 , width, height-4, TRUE );
#endif



}

// W3DGadgetListBoxImageDraw ==================================================
/** Draw list box with user supplied images */
//=============================================================================
void W3DGadgetListBoxImageDraw( GameWindow *window, WinInstanceData *instData )
{
	Int width, height, x, y;
	const Image *image;
	ListboxData *list = (ListboxData *)window->winGetUserData();
	ICoord2D size;
	Color titleColor, titleBorder;
	DisplayString *title = instData->getTextDisplayString();

	// get window position and size
	window->winGetScreenPosition( &x, &y );
	window->winGetSize( &size.x, &size.y );

	// save off width and height so we can change them
	width = size.x;
	height = size.y;

#if defined(GENONLINE)
	assignKitScrollBarDraws( list );

#endif
	// If ScrollBar was requested ... adjust width.
	if( list->slider )
	{
		ICoord2D sliderSize;

		list->slider->winGetSize( &sliderSize.x, &sliderSize.y );
		width -= sliderSize.x;

	}

	// get the image
	if( BitIsSet( window->winGetStatus(), WIN_STATUS_ENABLED ) == FALSE )
	{
		image				= GadgetListBoxGetDisabledImage( window );
		titleColor	= window->winGetDisabledTextColor();
		titleBorder = window->winGetDisabledTextBorderColor();
	}
	else if( BitIsSet( instData->getState(), WIN_STATE_HILITED ) )
	{
		image				= GadgetListBoxGetHiliteImage( window );
		titleColor	= window->winGetHiliteTextColor();
		titleBorder = window->winGetHiliteTextBorderColor();
	}
	else
	{
		image				= GadgetListBoxGetEnabledImage( window );
		titleColor	= window->winGetEnabledTextColor();
		titleBorder = window->winGetEnabledTextBorderColor();
	}

	// draw the back image
	if( image )
	{
		ICoord2D start, end;

		start.x = x + instData->m_imageOffset.x;
		start.y = y + instData->m_imageOffset.y;
		end.x = start.x + width;
		end.y = start.y + height;
		TheWindowManager->winDrawImage( image,
																		start.x, start.y,
																		end.x, end.y );

	}

	// Draw the title
	if( title && title->getTextLength() )
	{

		// set font to font of the window if not already
		if( title->getFont() != window->winGetFont() )
			title->setFont( window->winGetFont() );

		// draw the text
		title->draw( x + 1, y, titleColor, titleBorder );

		y += TheWindowManager->winFontHeight( instData->getFont() );
		height -= TheWindowManager->winFontHeight( instData->getFont() ) + 1;

	}

	// draw the listbox text
	drawListBoxText( window, instData, x, y+4, width, height-4, TRUE );



}

