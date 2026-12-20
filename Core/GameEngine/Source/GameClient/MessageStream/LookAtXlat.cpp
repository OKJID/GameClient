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

// LookAtXlat.cpp
// Translate raw input events into camera movement commands
// Author: Michael S. Booth, April 2001

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/FramePacer.h"
#include "Common/GameType.h"
#include "Common/GameEngine.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/Recorder.h"
#include "Common/StatsCollector.h"
#include "Common/OptionPreferences.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameClient/Display.h"
#include "GameClient/GameText.h"
#include "GameClient/Mouse.h"
#include "GameClient/Shell.h"
#include "GameClient/GameClient.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/View.h"
#include "GameClient/Drawable.h"
#if defined(GENONLINE)
#include "GameClient/GenOnlineInGamePanel.h"
#endif
#include "GameClient/LookAtXlat.h"
#include "GameLogic/Module/UpdateModule.h"
#include "GameLogic/GameLogic.h"

#include "Common/GlobalData.h"			// for camera pitch angle only
#if defined(GENONLINE)
#include "GameClient/GenOnlineScrollScale.h"
#endif

LookAtTranslator *TheLookAtTranslator = nullptr;

enum
{
	DIR_UP = 0,
	DIR_DOWN,
	DIR_LEFT,
	DIR_RIGHT
};

static Bool scrollDir[4] = { false, false, false, false };

#if !defined(GENONLINE)
// TheSuperHackers @tweak Introduces the SCROLL_MULTIPLIER for all scrolling to
//
//  1. bring the RMB scroll speed back to how it was at 30 FPS in the retail game version
//  2. increase the upper limit of the Scroll Factor when set from the Options Menu (0.20 to 2.90 instead of 0.10 to 1.45)
//  3. increase the scroll speed for Edge/Key scrolling to better fit the high speeds of RMB scrolling
//
// The multiplier of 2 was logically chosen because originally the Scroll Factor did practically not affect the RMB scroll speed
// and because the default Scroll Factor is/was 0.5, it needs to be doubled to get to a neutral 1x multiplier.

constexpr const Real SCROLL_MULTIPLIER = 2.0f;
#endif
constexpr const Real SCROLL_AMT = 100.0f * SCROLL_MULTIPLIER;

static const Int edgeScrollSize = 3;

static Mouse::MouseCursor prevCursor = Mouse::ARROW;

//-----------------------------------------------------------------------------
void LookAtTranslator::setScrolling(ScrollType scrollType)
{
	if (!TheInGameUI->getInputEnabled())
		return;

	prevCursor = TheMouse->getMouseCursor();
	m_isScrolling = true;
	TheInGameUI->setScrolling( TRUE );
	TheTacticalView->setMouseLock( TRUE );
	m_scrollType = scrollType;
	if(TheStatsCollector)
		TheStatsCollector->startScrollTime();
}

//-----------------------------------------------------------------------------
void LookAtTranslator::stopScrolling()
{
	m_isScrolling = false;
	TheInGameUI->setScrolling( FALSE );
#if defined(GENONLINE)
	// GenOnline @bugfix arcticdolphin 15/12/2026 An area selection that runs on keeps the mouse, so no window takes the release that ends it.
	TheTacticalView->setMouseLock( TheInGameUI->isSelecting() );
#else
	TheTacticalView->setMouseLock( FALSE );
#endif
	TheMouse->setCursor(prevCursor);
	m_scrollType = SCROLL_NONE;

	// increment the stats if we have a stats collector
	if(TheStatsCollector)
		TheStatsCollector->endScrollTime();

}

//-----------------------------------------------------------------------------
Bool LookAtTranslator::canScrollAtScreenEdge() const
{
	if (!TheMouse->isCursorCaptured())
		return false;

	if (TheDisplay->getWindowed())
	{
		if ((m_screenEdgeScrollMode & ScreenEdgeScrollMode_EnabledInWindowedApp) == 0)
			return false;
	}
	else
	{
		if ((m_screenEdgeScrollMode & ScreenEdgeScrollMode_EnabledInFullscreenApp) == 0)
			return false;
	}

	return true;
}

#ifdef __APPLE__
static const Int MIDDLE_CLICK_DEAD_ZONE_PIXELS = 5;

//-----------------------------------------------------------------------------
void LookAtTranslator::updateRotationDragState()
{
	if (m_isRotationDragging)
		return;

	const Int dx = abs(m_currentPos.x - m_originalAnchor.x);
	const Int dy = abs(m_currentPos.y - m_originalAnchor.y);
	if (dx <= MIDDLE_CLICK_DEAD_ZONE_PIXELS && dy <= MIDDLE_CLICK_DEAD_ZONE_PIXELS)
		return;

	m_isRotationDragging = true;
	m_originalAnchor = m_currentPos;
}

//-----------------------------------------------------------------------------
void LookAtTranslator::resetCameraToHome()
{
	TheTacticalView->userResetPivotToGround();
#if defined(GENONLINE)
	if (GenOnlineInGamePanelApplyDefaultView())
		return;
#endif
	TheTacticalView->userSetAngleToDefault();
	TheTacticalView->userSetPitchToDefault();
	TheTacticalView->userSetZoomToDefault();
}
#endif

//-----------------------------------------------------------------------------
LookAtTranslator::LookAtTranslator() :
	m_isScrolling(false),
	m_isRotating(false),
	m_isPitching(false),
	m_isPitchingToDefault(false),
	m_isChangingFOV(false),
	m_middleButtonDownTimeMsec(0),
	m_lastPlaneID(INVALID_DRAWABLE_ID),
	m_lastMouseMoveTimeMsec(0),
	m_scrollType(SCROLL_NONE)
{
	m_anchor.x = m_anchor.y = 0;
	m_currentPos.x = m_currentPos.y = 0;
	m_originalAnchor.x = m_originalAnchor.y = 0;

	OptionPreferences prefs;
	m_screenEdgeScrollMode = prefs.getScreenEdgeScrollMode();

	DEBUG_ASSERTCRASH(!TheLookAtTranslator, ("Already have a LookAtTranslator - why do you need two?"));
	TheLookAtTranslator = this;
}

//-----------------------------------------------------------------------------
LookAtTranslator::~LookAtTranslator()
{
	if (TheLookAtTranslator == this)
		TheLookAtTranslator = nullptr;
}

const ICoord2D* LookAtTranslator::getRMBScrollAnchor()
{
	if (m_isScrolling && m_scrollType == SCROLL_RMB)
	{
		return &m_anchor;
	}
	return nullptr;
}

Bool LookAtTranslator::hasMouseMovedRecently()
{
	const UnsignedInt now = timeGetTime();
	const UnsignedInt lastMove = m_lastMouseMoveTimeMsec;

	const UnsignedInt elapsedMsec = now - lastMove;

	return elapsedMsec <= MSEC_PER_SECOND;
}

void LookAtTranslator::setCurrentPos( const ICoord2D& pos )
{
	m_currentPos = pos;
}

void LookAtTranslator::setScreenEdgeScrollMode(ScreenEdgeScrollMode mode)
{
	m_screenEdgeScrollMode = mode;
}

//-----------------------------------------------------------------------------
/**
 * The LookAt Translator is responsible for camera movements. It is directly responsible for
 * right mouse button scrolling, and CTRL-<F key> bookmarking. It also responds to certain
 * LOOKAT message on the message stream.
 */
GameMessageDisposition LookAtTranslator::translateGameMessage(const GameMessage *msg)
{
	GameMessageDisposition disp = KEEP_MESSAGE;

	GameMessage::Type t = msg->getType();
	switch (t)
	{
		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_KEY_DOWN:
		case GameMessage::MSG_RAW_KEY_UP:
		{
			// get key and state from args
			UnsignedByte key		= msg->getArgument( 0 )->integer;
			UnsignedByte state	= msg->getArgument( 1 )->integer;
			Bool isPressed = !(BitIsSet( state, KEY_STATE_UP ));

			if (TheShell && TheShell->isShellActive())
				break;

			switch (key)
			{
			case KEY_UP:
				scrollDir[DIR_UP] = isPressed;
				break;
			case KEY_DOWN:
				scrollDir[DIR_DOWN] = isPressed;
				break;
			case KEY_LEFT:
				scrollDir[DIR_LEFT] = isPressed;
				break;
			case KEY_RIGHT:
				scrollDir[DIR_RIGHT] = isPressed;
				break;
#ifdef __APPLE__
			case KEY_W:
			case KEY_A:
			case KEY_S:
			case KEY_D:
			{
				static const Bool s_wasdMapScroll = OptionPreferences().getWASDMapScroll();
				if (!s_wasdMapScroll)
					break;
				if (key == KEY_W)
					scrollDir[DIR_UP] = isPressed;
				else if (key == KEY_S)
					scrollDir[DIR_DOWN] = isPressed;
				else if (key == KEY_A)
					scrollDir[DIR_LEFT] = isPressed;
				else
					scrollDir[DIR_RIGHT] = isPressed;
				break;
			}
#endif
			}

			if (TheInGameUI->isSelecting() || (m_isScrolling && m_scrollType != SCROLL_KEY))
				break;

			// see if we need to start/stop scrolling
			Int numDirs = 0;
			for (Int i=0; i<4; ++i)
			{
				if (scrollDir[i])
					numDirs++;
			}

			if (numDirs && !m_isScrolling)
			{
				setScrolling( SCROLL_KEY );
			}
			else if (!numDirs && m_isScrolling)
			{
				stopScrolling();
			}
			break;
		}

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_MOUSE_RIGHT_BUTTON_DOWN:
		{
			m_lastMouseMoveTimeMsec = timeGetTime();

			m_anchor = msg->getArgument( 0 )->pixel;
			m_currentPos = msg->getArgument( 0 )->pixel;

			const Bool userWantsRMBScroll = !TheGlobalData->m_useAlternateMouse || TheGlobalData->m_useRightMouseScrollWithAlternateMouse;

			if (userWantsRMBScroll && !TheInGameUI->isSelecting() && !m_isScrolling)
			{
				setScrolling(SCROLL_RMB);
			}
			break;
		}

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_MOUSE_RIGHT_BUTTON_UP:
		{
			m_lastMouseMoveTimeMsec = timeGetTime();

			if (m_scrollType == SCROLL_RMB)
			{
				stopScrolling();
			}
			break;
		}

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_MOUSE_MIDDLE_BUTTON_DOWN:
		{
			const UnsignedInt now = timeGetTime();
			m_lastMouseMoveTimeMsec = now;
			m_middleButtonDownTimeMsec = now;

			m_isRotating = true;
			m_anchor = msg->getArgument( 0 )->pixel;
			m_anchorAngle = TheTacticalView->getAngle();
#ifdef __APPLE__
			m_anchorPitch = TheTacticalView->getPitch();
			m_isRotationDragging = false;
#endif
			m_originalAnchor = msg->getArgument( 0 )->pixel;
			m_currentPos = msg->getArgument( 0 )->pixel;
			break;
		}

#ifdef __APPLE__
		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_MOUSE_MIDDLE_DOUBLE_CLICK:
		{
			m_lastMouseMoveTimeMsec = timeGetTime();
			resetCameraToHome();
			break;
		}
#endif

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_MOUSE_MIDDLE_BUTTON_UP:
		{
			const UnsignedInt now = timeGetTime();
			m_lastMouseMoveTimeMsec = now;

#ifdef __APPLE__
			const UnsignedInt CLICK_DURATION_MSEC = 350;
#else
			const UnsignedInt CLICK_DURATION_MSEC = 167;
#endif
			const UnsignedInt PIXEL_OFFSET = 5;

			m_isRotating = false;
			Int dx = m_currentPos.x-m_originalAnchor.x;
			if (dx<0) dx = -dx;
			Int dy = m_currentPos.y-m_originalAnchor.y;
			Bool didMove = dx>PIXEL_OFFSET || dy>PIXEL_OFFSET;
#ifdef __APPLE__
			didMove = m_isRotationDragging;
#endif

			const UnsignedInt elapsedMsec = now - m_middleButtonDownTimeMsec;

			// if middle button is "clicked", reset to "home" orientation
			if (!didMove && elapsedMsec < CLICK_DURATION_MSEC)
			{
				TheTacticalView->userResetPivotToGround();
#if defined(GENONLINE)
				// GenOnline @feature arcticdolphin 01/12/2026 The home view is the one saved in the camera menu when there is one.
				if (!GenOnlineInGamePanelApplyDefaultView())
#endif
				{
					TheTacticalView->userSetAngleToDefault();
					TheTacticalView->userSetPitchToDefault();
					TheTacticalView->userSetZoomToDefault();
				}
			}

			break;
		}

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_MOUSE_POSITION:
		{
			if (m_currentPos.x != msg->getArgument( 0 )->pixel.x || m_currentPos.y != msg->getArgument( 0 )->pixel.y)
				m_lastMouseMoveTimeMsec = timeGetTime();

			m_currentPos = msg->getArgument( 0 )->pixel;

			UnsignedInt height = TheDisplay->getHeight();
			UnsignedInt width  = TheDisplay->getWidth();

			if (TheInGameUI->getInputEnabled() == FALSE) {
				// We don't care how we're scrolling, just stop.
				if (m_isScrolling)
					stopScrolling();
				break;
			}

			if (canScrollAtScreenEdge())
			{
				if (m_isScrolling)
				{
					if ( m_scrollType == SCROLL_SCREENEDGE && (m_currentPos.x >= edgeScrollSize && m_currentPos.y >= edgeScrollSize && m_currentPos.y < height-edgeScrollSize && m_currentPos.x < width-edgeScrollSize) )
					{
						stopScrolling();
					}
				}
				else
				{
					if ( m_currentPos.x < edgeScrollSize || m_currentPos.y < edgeScrollSize || m_currentPos.y >= height-edgeScrollSize || m_currentPos.x >= width-edgeScrollSize )
					{
						setScrolling(SCROLL_SCREENEDGE);
					}
				}
			}

			// rotate the view
#ifdef __APPLE__
			if (m_isRotating)
				updateRotationDragState();

			if (m_isRotating && m_isRotationDragging)
#else
			if (m_isRotating)
#endif
			{
				const Real FACTOR = 0.01f;
				const Real angle = FACTOR * (m_currentPos.x - m_originalAnchor.x);
				Real targetAngle = m_anchorAngle + angle;

				// TheSuperHackers @tweak Stubbjax 13/11/2025 Snap angle to nearest 45 degrees
				// while using force attack mode for convenience.
				if (TheInGameUI->isInForceAttackMode())
				{
					const Real snapRadians = DEG_TO_RADF(45);
					targetAngle = WWMath::Roundf(targetAngle / snapRadians) * snapRadians;
				}

				TheTacticalView->userSetAngle(targetAngle);
#ifdef __APPLE__
				if (!TheGameLogic->isInMultiplayerGame())
				{
					const Real pitchDelta = FACTOR * (m_currentPos.y - m_originalAnchor.y);
					TheTacticalView->userSetPitch(m_anchorPitch - pitchDelta);
				}
#endif
				m_anchor = msg->getArgument( 0 )->pixel;
			}

			// rotate the view up/down
			if (m_isPitching)
			{
				constexpr const Real Scale = 0.01f;
				const Real angle = Scale * (m_currentPos.y - m_anchor.y);
				TheTacticalView->userSetPitch( TheTacticalView->getPitch() - angle );
				m_anchor = msg->getArgument( 0 )->pixel;
			}

#if defined(RTS_DEBUG)
			if (m_isPitchingToDefault)
			{
				constexpr const Real Scale = 0.01f;
				const Real angle = Scale * (m_currentPos.y - m_anchor.y);
				TheTacticalView->userSetDefaultPitch( TheTacticalView->getDefaultPitch() - angle );
				TheTacticalView->userSetPitchToDefault();
				m_anchor = msg->getArgument( 0 )->pixel;
			}

			// adjust the field of view
			if (m_isChangingFOV)
			{
				constexpr const Real Scale = 0.01f;
				const Real angle = Scale * (m_currentPos.y - m_anchor.y);
				TheTacticalView->userSetFieldOfView( TheTacticalView->getFieldOfView() + angle );
				m_anchor = msg->getArgument( 0 )->pixel;
			}
#endif
			break;
		}

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_RAW_MOUSE_WHEEL:
		{
			m_lastMouseMoveTimeMsec = timeGetTime();

			const Real spin = msg->getArgument( 1 )->real;
#if defined(GENONLINE)
			const Real zoom = -spin * View::ZoomHeightPerSecond * SCROLL_MULTIPLIER * TheGlobalData->m_cameraZoomFactor;
#else
			const Real zoom = -spin * View::ZoomHeightPerSecond;
#endif
			TheTacticalView->userZoom(zoom);

			break;
		}

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_META_OPTIONS:
		{
			// stop the scrolling
			stopScrolling();
			// let the message drop through, cause we need to process this message for
			// selection as well.
			break;
		}

		//-----------------------------------------------------------------------------
		case GameMessage::MSG_FRAME_TICK:
		{
			Coord2D offset = {0, 0};

			if (m_isScrolling && !TheInGameUI->isScrolling())
			{
				// If we've been forced to stop scrolling (script action?)
				TheInGameUI->setScrollAmount(offset);
				TheTacticalView->scrollBy(&offset);
				stopScrolling();
			}
			else if (m_isScrolling)
			{
				// Scroll the view
				// TheSuperHackers @bugfix Mauller 07/06/2025 The camera scrolling is now decoupled from the render update.
				const Real fpsRatio = TheFramePacer->getBaseOverUpdateFpsRatio();

#if defined(GENONLINE)
				// GenOnline @bugfix arcticdolphin 18/11/2026 One speed factor now serves both axes, so the camera scrolls
				// equally fast in X and Y. The faster retail vertical factor only made up for the smaller vertical room of 4:3 screens.
				const Real speedFactor = TheGlobalData->m_horizontalScrollSpeedFactor;

#endif
				switch (m_scrollType)
				{
				case SCROLL_RMB:
					{
						if (TheInGameUI->shouldMoveRMBScrollAnchor())
						{
							Int maxX = TheDisplay->getWidth()/2;
							Int maxY = TheDisplay->getHeight()/2;

							if (m_currentPos.x + maxX < m_anchor.x)
								m_anchor.x = m_currentPos.x + maxX;
							else if (m_currentPos.x - maxX > m_anchor.x)
								m_anchor.x = m_currentPos.x - maxX;

							if (m_currentPos.y + maxY < m_anchor.y)
								m_anchor.y = m_currentPos.y + maxY;
							else if (m_currentPos.y - maxY > m_anchor.y)
								m_anchor.y = m_currentPos.y - maxY;
						}

						// TheSuperHackers @fix Mauller 16/06/2025 fix RMB scrolling to allow it to scale with the user adjusted scroll factor
						Coord2D vec;
						vec.x = (m_currentPos.x - m_anchor.x);
						vec.y = (m_currentPos.y - m_anchor.y);
						// TheSuperHackers @info calculate the length of the vector to obtain the movement speed before the vector is normalized
						float vecLength = vec.length();
						vec.normalize();
#if defined(GENONLINE)
						offset.x = speedFactor * fpsRatio * vecLength * vec.x * SCROLL_MULTIPLIER * TheGlobalData->m_keyboardScrollFactor;
						offset.y = speedFactor * fpsRatio * vecLength * vec.y * SCROLL_MULTIPLIER * TheGlobalData->m_keyboardScrollFactor;
#else
						offset.x = TheGlobalData->m_horizontalScrollSpeedFactor * fpsRatio * vecLength * vec.x * SCROLL_MULTIPLIER * TheGlobalData->m_keyboardScrollFactor;
						offset.y = TheGlobalData->m_verticalScrollSpeedFactor * fpsRatio * vecLength * vec.y * SCROLL_MULTIPLIER * TheGlobalData->m_keyboardScrollFactor;
#endif
					}
					break;
				case SCROLL_KEY:
					{
						if (scrollDir[DIR_UP])
						{
#if defined(GENONLINE)
							offset.y -= speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.y -= TheGlobalData->m_verticalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
						if (scrollDir[DIR_DOWN])
						{
#if defined(GENONLINE)
							offset.y += speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.y += TheGlobalData->m_verticalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
						if (scrollDir[DIR_LEFT])
						{
#if defined(GENONLINE)
							offset.x -= speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.x -= TheGlobalData->m_horizontalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
						if (scrollDir[DIR_RIGHT])
						{
#if defined(GENONLINE)
							offset.x += speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.x += TheGlobalData->m_horizontalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
					}
					break;
				case SCROLL_SCREENEDGE:
					{
						UnsignedInt height = TheDisplay->getHeight();
						UnsignedInt width  = TheDisplay->getWidth();
						if (m_currentPos.y < edgeScrollSize)
						{
#if defined(GENONLINE)
							offset.y -= speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.y -= TheGlobalData->m_verticalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
						if (m_currentPos.y >= height-edgeScrollSize)
						{
#if defined(GENONLINE)
							offset.y += speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.y += TheGlobalData->m_verticalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
						if (m_currentPos.x < edgeScrollSize)
						{
#if defined(GENONLINE)
							offset.x -= speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.x -= TheGlobalData->m_horizontalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
						if (m_currentPos.x >= width-edgeScrollSize)
						{
#if defined(GENONLINE)
							offset.x += speedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#else
							offset.x += TheGlobalData->m_horizontalScrollSpeedFactor * fpsRatio * SCROLL_AMT * TheGlobalData->m_keyboardScrollFactor;
#endif
						}
					}
					break;
				}

#if defined(GENONLINE)
				// GenOnline @tweak arcticdolphin 18/11/2026 Scrolling now moves the same share of the view at any zoom.
				// The speed scales with the camera height, so a higher camera scrolls faster and a lower camera scrolls slower.
				// This also covers the higher camera that wide screens allow.
				// GenOnline @bugfix arcticdolphin 22/11/2026 The scale uses the zoom height the player chose, because the measured
				// height above the terrain changes every frame over hills and at the map border and made the speed uneven.
				// GenOnline @tweak arcticdolphin 28/11/2026 The scale is relative to the start height of the view, so the
				// ScrollFactor speed at the start zoom does not depend on the aspect ratio or the map.
				{
					const Real heightScale = GenOnlineScrollScale::HeightScale(TheTacticalView->getHeightAboveGround(), TheTacticalView->getScrollStartHeight());
					offset.x *= heightScale;
					offset.y *= heightScale;
				}

#endif
				TheInGameUI->setScrollAmount(offset);
				TheTacticalView->userScrollBy( &offset );
			}
			else
			{
				//not scrolling so reset amount
				TheInGameUI->setScrollAmount(offset);
				TheTacticalView->scrollBy(&offset);
			}

			//if (TheGlobalData->m_saveCameraInReplay /*&& TheRecorder->getMode() != RECORDERMODETYPE_PLAYBACK *//**/&& (TheGameLogic->isInSinglePlayerGame() || TheGameLogic->isInSkirmishGame())/**/)
			//if (TheGlobalData->m_saveCameraInReplay && (TheGameLogic->isInMultiplayerGame() || TheGameLogic->isInSinglePlayerGame() || TheGameLogic->isInSkirmishGame()))
			if (TheGlobalData->m_saveCameraInReplay && (TheGameLogic->isInSinglePlayerGame() || TheGameLogic->isInSkirmishGame()))
			{
				ViewLocation currentView;
				TheTacticalView->getLocation(&currentView);
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_SET_REPLAY_CAMERA );
				msg->appendLocationArgument( currentView.getPosition() );
				msg->appendRealArgument( currentView.getAngle() );
				msg->appendRealArgument( currentView.getPitch() );
				msg->appendRealArgument( currentView.getZoom() );
				msg->appendIntegerArgument( (Int)TheMouse->getMouseCursor() );
				msg->appendPixelArgument( m_currentPos );
				// TheSuperHackers @tweak Save 3D camera position and direction to recover optimal playback precision
				msg->appendLocationArgument( TheTacticalView->get3DCameraPosition() );
				msg->appendLocationArgument( TheTacticalView->get3DCameraDirection() );
			}
			break;
		}

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_BEGIN_ADJUST_PITCH:
		{
			DEBUG_ASSERTCRASH(!m_isPitching, ("hmm, mismatched m_isPitching"));
			m_isPitching = true;
			m_anchor = m_currentPos;
			disp = DESTROY_MESSAGE;
			break;
		}
#endif // #if defined(RTS_DEBUG)

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_END_ADJUST_PITCH:
		{
			DEBUG_ASSERTCRASH(m_isPitching, ("hmm, mismatched m_isPitching"));
			m_isPitching = false;
			disp = DESTROY_MESSAGE;
			break;
		}
#endif // #if defined(RTS_DEBUG)

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_BEGIN_ADJUST_DEFAULTPITCH:
		{
			DEBUG_ASSERTCRASH(!m_isPitchingToDefault, ("hmm, mismatched m_isPitchingToDefault"));
			m_isPitchingToDefault = true;
			m_anchor = m_currentPos;
			disp = DESTROY_MESSAGE;
			break;
		}
#endif // #if defined(RTS_DEBUG)

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_END_ADJUST_DEFAULTPITCH:
		{
			DEBUG_ASSERTCRASH(m_isPitchingToDefault, ("hmm, mismatched m_isPitchingToDefault"));
			m_isPitchingToDefault = false;
			disp = DESTROY_MESSAGE;
			break;
		}
#endif // #if defined(RTS_DEBUG)

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_DESHROUD:
		{
			ThePartitionManager->revealMapForPlayerPermanently( ThePlayerList->getLocalPlayer()->getPlayerIndex() );
			break;
		}
#endif // #if defined(RTS_DEBUG)

		// ------------------------------------------------------------------------
#if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
		case GameMessage::MSG_CHEAT_DESHROUD:
		{
			if (!TheGameLogic->isInMultiplayerGame())
			{
				ThePartitionManager->revealMapForPlayerPermanently( ThePlayerList->getLocalPlayer()->getPlayerIndex() );
			}
			break;
		}
#endif // #if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_ENSHROUD:
		{
			// Need to first undo the permanent Look laid down by DEMO_DESHROUD, then blast a shroud dollop.
			ThePartitionManager->undoRevealMapForPlayerPermanently( ThePlayerList->getLocalPlayer()->getPlayerIndex() );
			ThePartitionManager->shroudMapForPlayer( ThePlayerList->getLocalPlayer()->getPlayerIndex() );
			break;
		}
#endif // #if defined(RTS_DEBUG)

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_BEGIN_ADJUST_FOV:
		{
			//DEBUG_ASSERTCRASH(!m_isChangingFOV, ("hmm, mismatched m_isChangingFOV"));
			m_isChangingFOV = true;
			m_anchor = m_currentPos;
			disp = DESTROY_MESSAGE;
			break;
		}
#endif // #if defined(RTS_DEBUG)

		// ------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_END_ADJUST_FOV:
		{
		//	DEBUG_ASSERTCRASH(m_isChangingFOV, ("hmm, mismatched m_isChangingFOV"));
			m_isChangingFOV = false;
			disp = DESTROY_MESSAGE;
			break;
		}
#endif // #if defined(RTS_DEBUG)

		//-----------------------------------------------------------------------------------------
		case GameMessage::MSG_META_SAVE_VIEW1:
		case GameMessage::MSG_META_SAVE_VIEW2:
		case GameMessage::MSG_META_SAVE_VIEW3:
		case GameMessage::MSG_META_SAVE_VIEW4:
		case GameMessage::MSG_META_SAVE_VIEW5:
		case GameMessage::MSG_META_SAVE_VIEW6:
		case GameMessage::MSG_META_SAVE_VIEW7:
		case GameMessage::MSG_META_SAVE_VIEW8:
		{
			Int slot = t - GameMessage::MSG_META_SAVE_VIEW1 + 1;
			if ( slot > 0 && slot <= MAX_VIEW_LOCS )
			{
				TheTacticalView->getLocation( &m_viewLocation[slot-1] );
				UnicodeString msg;
				msg.format( TheGameText->fetch( "GUI:BookmarkXSet" ), slot );
				TheInGameUI->message( msg );
			}
			disp = DESTROY_MESSAGE;
			break;
		}

		//-----------------------------------------------------------------------------------------
		case GameMessage::MSG_META_VIEW_VIEW1:
		case GameMessage::MSG_META_VIEW_VIEW2:
		case GameMessage::MSG_META_VIEW_VIEW3:
		case GameMessage::MSG_META_VIEW_VIEW4:
		case GameMessage::MSG_META_VIEW_VIEW5:
		case GameMessage::MSG_META_VIEW_VIEW6:
		case GameMessage::MSG_META_VIEW_VIEW7:
		case GameMessage::MSG_META_VIEW_VIEW8:
		{
			Int slot = t - GameMessage::MSG_META_VIEW_VIEW1 + 1;
			if ( slot > 0 && slot <= MAX_VIEW_LOCS )
			{
				TheTacticalView->userSetLocation( &m_viewLocation[slot-1] );
			}
			disp = DESTROY_MESSAGE;
			break;
		}

		//-----------------------------------------------------------------------------
#if defined(RTS_DEBUG)
		case GameMessage::MSG_META_DEMO_LOCK_CAMERA_TO_PLANES:
		{
			Drawable *first = nullptr;

			if (m_lastPlaneID)
				first = TheGameClient->findDrawableByID( m_lastPlaneID );

			if (first == nullptr)
				first = TheGameClient->firstDrawable();

			if (first)
			{
				Drawable *d = first;
				Bool done = false;

				while(!done)
				{
					// get next Drawable, wrapping around to head of list if necessary
					d = d->getNextDrawable();
					if (d == nullptr)
						d = TheGameClient->firstDrawable();

					// if we've found an airborne object, lock onto it
// "isAboveTerrain" only indicates that we are currently in the air, but that
// could be the case if we are a buggy jumping a hill, or a unit being paradropped.
// the right thing would be to look at the locomotors.
// so this isn't really right, but will suffice for demo purposes.
					if (d->getObject() && d->getObject()->isAboveTerrain() )
					{
						Bool doLock = true;

						// but don't lock onto projectiles
						ProjectileUpdateInterface* pui = nullptr;
						for (BehaviorModule** u = d->getObject()->getBehaviorModules(); *u; ++u)
						{
							if ((pui = (*u)->getProjectileUpdateInterface()) != nullptr)
							{
								doLock = false;
								break;
							}
						}

						if (doLock)
						{
							TheTacticalView->userSetCameraLock( d->getObject()->getID() );
							m_lastPlaneID = d->getID();
							done = true;
							break;
						}
					}

					// if we're back to the first, quit
					if (d == first)
						break;
				}
			}

			disp = DESTROY_MESSAGE;
			break;
		}
#endif // #if defined(RTS_DEBUG)

	}

	return disp;

}

void LookAtTranslator::resetModes()
{
	m_isScrolling = FALSE;
	m_isRotating = FALSE;
	m_isPitching = FALSE;
	m_isPitchingToDefault = FALSE;
	m_isChangingFOV = FALSE;
}
