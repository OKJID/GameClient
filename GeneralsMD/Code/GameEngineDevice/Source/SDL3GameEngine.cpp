/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
*/

#include "SDL3GameEngine.h"

#if defined(SAGE_USE_SDL3)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(_WIN32)
// TheSuperHackers @build bobtista 08/06/2026 strings.h is POSIX; MSVC has no such header.
// strcasecmp lives in <string.h> as _stricmp on Windows.
#include <string.h>
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif

#include "Common/AudioRequest.h"
#include "Common/Debug.h"
#include "Common/GameAudio.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "WWLib/GgcRuntimeFlags.h"
#include "GameClient/Display.h"
#include "GameClient/Gadget.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/InGameUI.h"
#include "GameClient/Keyboard.h"
#include "GameClient/Mouse.h"
#include "GameClient/ParticleSys.h"
#include "GameClient/Shell.h"
#include "GameClient/View.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/NetworkInterface.h"
#if defined(RTS_HAS_MODERN_MEDIA)
#include "OpenALAudioDevice/MediaBackend.h"
#include "OpenALAudioDevice/OpenALAudioManager.h"
#endif
#if defined(RTS_HAS_LEGACY_MEDIA)
#include "MilesAudioDevice/MilesAudioManager.h"
#endif
#if defined(GENONLINE)
#include "../GenOnlineInit.h"
#endif
#include "SDL3Device/GameClient/SDL3Keyboard.h"
#include "SDL3Device/GameClient/SDL3Mouse.h"
#include "Common/BIGFileSystem.h"
#include "StdDevice/Common/StdLocalFileSystem.h"
#if defined(_WIN32)
#include "Win32Device/Common/Win32LocalFileSystem.h"
#endif
#include "W3DDevice/Common/W3DFunctionLexicon.h"
#include "W3DDevice/Common/W3DModuleFactory.h"
#include "W3DDevice/Common/W3DRadar.h"
#include "W3DDevice/Common/W3DThingFactory.h"
#include "W3DDevice/GameClient/W3DGameClient.h"
#include "W3DDevice/GameClient/W3DParticleSys.h"
#include "W3DDevice/GameLogic/W3DGameLogic.h"
#include "WW3D2/Renderer.h"

extern Mouse *TheMouse;
extern Keyboard *TheKeyboard;

#if defined(GENONLINE)
// Same rules as Win32GameEngine::shouldKeepRunningInBackground.
static Bool shouldKeepRunningInBackground()
{
	if (TheNetwork != NULL || TheLAN != NULL)
	{
		return TRUE;
	}

	if (TheGameLogic != NULL)
	{
		if (TheGameLogic->isInMultiplayerGame())
		{
			return TRUE;
		}

		if (TheGameLogic->isInGame() && !TheGameLogic->isInShellGame())
		{
			return FALSE;
		}
	}

	if (GenOnlineServicesManager::GetInstance() != NULL)
	{
		return TRUE;
	}

	return FALSE;
}
#endif

SDL3GameEngine::SDL3GameEngine() :
	m_sdlWindow(NULL),
	m_textInputActive(false),
	m_layoutsNeedRebuild(false)
{
}

SDL3GameEngine::~SDL3GameEngine()
{
}

void SDL3GameEngine::init()
{
	m_sdlWindow = TheSDL3Window;
	GameEngine::init();
}

void SDL3GameEngine::reset()
{
	GameEngine::reset();
}

void SDL3GameEngine::update()
{
	pollSDL3Events();
#if defined(__linux__)
	rebuildLayoutsWhenIdle();  // here and not in the event pump: the score screen and load screen pump events inside their own loops
#endif
	GameEngine::update();

	// TheSuperHackers @bugfix bobtista 13/07/2026 Idle while minimized like the Win32 engine did
	// when iconic, instead of simulating and rendering at full speed in the background. Multiplayer
	// keeps running its logic, and TheLAN stays serviced so lobby peers still see us.
	if (m_sdlWindow != NULL)
	{
		while ((SDL_GetWindowFlags(m_sdlWindow) & SDL_WINDOW_MINIMIZED) != 0)
		{
			SDL_Delay(5);
			serviceWindowsOS();

			if (TheLAN != NULL)
			{
				TheLAN->setIsActive(isActive());
				TheLAN->update();
			}

#if defined(GENONLINE)
			if (GenOnlineServicesManager::GetInstance() != NULL)
			{
				GenOnlineServicesManager::GetInstance()->Tick();
			}

			if (getQuitting() || shouldKeepRunningInBackground())
#else
			if (getQuitting() || TheGameLogic->isInInternetGame() || TheGameLogic->isInLanGame())
#endif
			{
				break;
			}
		}
	}

	static bool autoExitInitialized = false;
	static Uint64 autoExitStartTicks = 0;
	static int autoExitSeconds = 0;
	if (!autoExitInitialized)
	{
		autoExitInitialized = true;
		autoExitStartTicks = SDL_GetTicks();
		autoExitSeconds = GgcFlags::IntValue(GgcFlag_AutoExitSeconds);
	}
	if (autoExitSeconds > 0 && SDL_GetTicks() - autoExitStartTicks >= static_cast<Uint64>(autoExitSeconds) * MSEC_PER_SECOND)
	{
		// TheSuperHackers @bugfix bobtista 12/07/2026 Was std::exit(0), which
		// bypassed engine shutdown: the texture-loader thread then died at
		// atexit and unregistered into the already-destructed exception-handler
		// thread list (0xC0000005 on every win64 harness exit). Quit through
		// the engine like the window close path, so auto-exit runs exercise
		// the same teardown players get.
		setQuitting(true);
	}
}

void SDL3GameEngine::serviceWindowsOS()
{
	pollSDL3Events();
}

Bool SDL3GameEngine::isActive()
{
	return m_isActive;
}

void SDL3GameEngine::setIsActive(Bool isActive)
{
	m_isActive = isActive;
}

// TheSuperHackers @bugfix bobtista 13/07/2026 Route window close through the message stream like
// the Win32 WM_CLOSE handler: in a match this opens the quit menu (and a repeat triggers the
// self destruct and a sequenced quit) instead of instantly killing the process without a clean
// multiplayer disconnect.
static void requestApplicationQuit(GameEngine *engine)
{
	if (engine != NULL && !engine->getQuitting())
	{
		if (TheMessageStream != NULL && TheMessageStream->isReadyForMessages())
		{
			TheMessageStream->appendMessage(GameMessage::MSG_META_DEMO_INSTANT_QUIT);
		}
		else
		{
			engine->setQuitting(TRUE);
		}
	}
}

#if defined(__linux__)
// The menus rebuild for a resolution the window took by itself, as the options menu does after a change. Only with
// the shell up and idle: in a match or a map load the rebuild would tear down and run again every screen on the
// shell stack (the LAN lobby leaves and rejoins), and with the options open it would close them. Until then the
// screens keep the old layout. shortcut: a match keeps its old layout to the end, as the options never change the
// resolution in a match; rebuild the control bar there too if that matters.
void SDL3GameEngine::rebuildLayoutsWhenIdle()
{
	if (!m_layoutsNeedRebuild || TheShell == nullptr || !TheShell->isShellActive() || TheShell->getOptionsLayout(FALSE) != nullptr
		|| (TheGameLogic != nullptr && TheGameLogic->isLoadingMap()))
	{
		return;
	}
	m_layoutsNeedRebuild = false;
	TheShell->recreateWindowLayouts();
	if (TheInGameUI != nullptr)
	{
		TheInGameUI->recreateControlBar();
		TheInGameUI->refreshCustomUiResources();
		TheInGameUI->calcUnitInfoScaleFactor();
	}
}
#endif

void SDL3GameEngine::pollSDL3Events()
{
	updateTextInputState();

	SDL_Event event;
	while (SDL_PollEvent(&event))
	{
		switch (event.type)
		{
			case SDL_EVENT_QUIT:
				requestApplicationQuit(this);
				break;

			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_WINDOW_FOCUS_GAINED:
			case SDL_EVENT_WINDOW_FOCUS_LOST:
			case SDL_EVENT_WINDOW_MOUSE_ENTER:
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			case SDL_EVENT_WINDOW_RESIZED:
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
				handleWindowEvent(event.window);
				break;

			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP:
				handleKeyboardEvent(event.key);
				break;

			case SDL_EVENT_TEXT_INPUT:
				handleTextInputEvent(event.text);
				break;

			case SDL_EVENT_MOUSE_MOTION:
				handleMouseMotionEvent(event.motion);
				break;

			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
				handleMouseButtonEvent(event.button);
				break;

			case SDL_EVENT_MOUSE_WHEEL:
				handleMouseWheelEvent(event.wheel);
				break;

			default:
				break;
		}
	}

}

void SDL3GameEngine::handleKeyboardEvent(const SDL_KeyboardEvent &event)
{
	SDL3Keyboard *keyboard = static_cast<SDL3Keyboard *>(TheKeyboard);
	if (keyboard != NULL)
	{
		keyboard->addSDL3KeyEvent(event);
	}

	// TheSuperHackers @bugfix bobtista 09/06/2026 SDL does not emit a TEXT_INPUT event for Return,
	// and the text-entry gadget only commits on GWM_IME_CHAR(VK_RETURN) - the form the Windows IME
	// delivers. Bridge Return here so chat and other text fields submit on Enter. Only text-entry
	// gadgets act on GWM_IME_CHAR(VK_RETURN); the regular key path still drives buttons and lists.
	if (event.down != 0 && event.repeat == 0 && TheWindowManager != NULL &&
		(event.scancode == SDL_SCANCODE_RETURN || event.scancode == SDL_SCANCODE_KP_ENTER))
	{
		GameWindow *focus = TheWindowManager->winGetFocus();
		if (focus != NULL)
		{
			TheWindowManager->winSendInputMsg(focus, GWM_IME_CHAR, VK_RETURN, 0);
		}
	}
}

void SDL3GameEngine::handleTextInputEvent(const SDL_TextInputEvent &event)
{
	if (TheWindowManager == NULL || event.text == NULL)
	{
		return;
	}

	GameWindow *window = TheWindowManager->winGetFocus();
	if (window == NULL)
	{
		return;
	}

	const char *text = event.text;
	size_t remaining = SDL_strlen(text);
	while (remaining > 0)
	{
		Uint32 codepoint = SDL_StepUTF8(&text, &remaining);
		if (codepoint == SDL_INVALID_UNICODE_CODEPOINT)
		{
			continue;
		}
		if (codepoint >= 32 || codepoint == '\n')
		{
			TheWindowManager->winSendInputMsg(window, GWM_IME_CHAR, static_cast<WindowMsgData>(codepoint), 0);
		}
	}
}

void SDL3GameEngine::handleMouseMotionEvent(const SDL_MouseMotionEvent &event)
{
	// TheSuperHackers @bugfix bobtista 02/09/2026 A headless run installs MouseDummy, which is
	// not an SDL3Mouse, so a real mouse event reaching this cast wrote through a bogus buffer.
	if (TheGlobalData != NULL && TheGlobalData->m_headless)
	{
		return;
	}
	SDL3Mouse *mouse = static_cast<SDL3Mouse *>(TheMouse);
	if (mouse != NULL)
	{
		mouse->addSDL3MotionEvent(event);
	}
}

void SDL3GameEngine::handleMouseButtonEvent(const SDL_MouseButtonEvent &event)
{
	// TheSuperHackers @bugfix bobtista 02/09/2026 A headless run installs MouseDummy, which is
	// not an SDL3Mouse, so a real mouse event reaching this cast wrote through a bogus buffer.
	if (TheGlobalData != NULL && TheGlobalData->m_headless)
	{
		return;
	}
	SDL3Mouse *mouse = static_cast<SDL3Mouse *>(TheMouse);
	if (mouse != NULL)
	{
		mouse->addSDL3ButtonEvent(event);
	}
}

void SDL3GameEngine::handleMouseWheelEvent(const SDL_MouseWheelEvent &event)
{
	// TheSuperHackers @bugfix bobtista 02/09/2026 A headless run installs MouseDummy, which is
	// not an SDL3Mouse, so a real mouse event reaching this cast wrote through a bogus buffer.
	if (TheGlobalData != NULL && TheGlobalData->m_headless)
	{
		return;
	}
	SDL3Mouse *mouse = static_cast<SDL3Mouse *>(TheMouse);
	if (mouse != NULL)
	{
		mouse->addSDL3WheelEvent(event);
	}
}

void SDL3GameEngine::handleWindowEvent(const SDL_WindowEvent &event)
{
	if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
	{
		requestApplicationQuit(this);
	}
	else if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
	{
		setIsActive(true);
		if (TheKeyboard != NULL)
		{
			TheKeyboard->resetKeys();
		}
		if (TheMouse != NULL)
		{
			TheMouse->regainFocus();
			if (SDL_GetMouseFocus() == m_sdlWindow)
			{
				TheMouse->onCursorMovedInside();
			}
			else if (TheMouse->isCursorInside())
			{
				TheMouse->onCursorMovedOutside();
			}
		}
	}
	else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
	{
#if defined(__linux__)
		// The Linux game resolution is the window size in pixels (SDL_WINDOW_HIGH_PIXEL_DENSITY). Moving to a monitor
		// with another scale, a scale change, or a fullscreen window mapped after startup changes the pixel size; follow
		// it, or bgfx renders at the new size while the game draws at the old one. Once per size, so a mode that SDL
		// cannot match exactly cannot bounce.
		static int s_lastW = 0;
		static int s_lastH = 0;
		int w = 0;
		int h = 0;
		SDL_GetWindowSizeInPixels(m_sdlWindow, &w, &h);
		// remember every size seen, also the ones that need no change, so a later return to a size is followed
		if (w > 0 && h > 0 && (w != s_lastW || h != s_lastH))
		{
			s_lastW = w;
			s_lastH = h;
			if (TheDisplay != NULL && (w != (Int)TheDisplay->getWidth() || h != (Int)TheDisplay->getHeight()))
			{
				if (TheDisplay->setDisplayMode(w, h, TheDisplay->getBitDepth(), TheDisplay->getWindowed()))
				{
					TheWritableGlobalData->m_xResolution = TheDisplay->getWidth();
					TheWritableGlobalData->m_yResolution = TheDisplay->getHeight();
					if (TheHeaderTemplateManager != nullptr)
						TheHeaderTemplateManager->onResolutionChanged();
					if (TheMouse != nullptr)
						TheMouse->onResolutionChanged();
					m_layoutsNeedRebuild = true;
				}
				else
				{
					s_lastW = 0;  // a failed size is tried again when the window comes back to it
					s_lastH = 0;
				}
			}
		}
#endif
	}
	else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST)
	{
		setIsActive(false);
		if (TheKeyboard != NULL)
		{
			TheKeyboard->resetKeys();
		}
		if (TheMouse != NULL)
		{
			TheMouse->loseFocus();
			if (TheMouse->isCursorInside())
			{
				TheMouse->onCursorMovedOutside();
			}
		}
	}
	else if (event.type == SDL_EVENT_WINDOW_MOUSE_ENTER)
	{
		if (TheMouse != NULL)
		{
			TheMouse->onCursorMovedInside();
			// TheSuperHackers @bugfix bobtista 11/07/2026 The window frequently
			// appears under an already-stationary cursor (save loads launched from
			// a harness or shortcut), in which case SDL never sends a motion event.
			// Reconcile the engine's position with the real cursor; reading the
			// live OS state makes this safe to repeat.
			TheMouse->syncPositionToSystemCursor();
		}
	}
	else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
	{
		if (TheMouse != NULL && TheMouse->isCursorInside())
		{
			TheMouse->onCursorMovedOutside();
		}
	}
}

void SDL3GameEngine::updateTextInputState()
{
	if (m_sdlWindow == NULL)
	{
		return;
	}

	Bool wantsTextInput = FALSE;
	if (TheWindowManager != NULL && isActive())
	{
		GameWindow *focus = TheWindowManager->winGetFocus();
		if (focus != NULL)
		{
			const UnsignedInt style = focus->winGetStyle();
			wantsTextInput = ((style & GWS_ENTRY_FIELD) != 0 || (style & GWS_COMBO_BOX) != 0);
		}
	}

	if (wantsTextInput && !m_textInputActive)
	{
		m_textInputActive = SDL_StartTextInput(m_sdlWindow) ? TRUE : FALSE;
	}
	else if (!wantsTextInput && m_textInputActive)
	{
		SDL_StopTextInput(m_sdlWindow);
		m_textInputActive = FALSE;
	}
}

GameLogic *SDL3GameEngine::createGameLogic()
{
	return NEW W3DGameLogic;
}

GameClient *SDL3GameEngine::createGameClient()
{
	return NEW W3DGameClient;
}

ModuleFactory *SDL3GameEngine::createModuleFactory()
{
	return NEW W3DModuleFactory;
}

ThingFactory *SDL3GameEngine::createThingFactory()
{
	return NEW W3DThingFactory;
}

FunctionLexicon *SDL3GameEngine::createFunctionLexicon()
{
	return NEW W3DFunctionLexicon;
}

LocalFileSystem *SDL3GameEngine::createLocalFileSystem()
{
#if defined(_WIN32)
	return NEW Win32LocalFileSystem;
#else
	return NEW StdLocalFileSystem;
#endif
}

ArchiveFileSystem *SDL3GameEngine::createArchiveFileSystem()
{
	return NEW BIGFileSystem;
}

NetworkInterface *SDL3GameEngine::createNetwork()
{
	return NetworkInterface::createNetwork();
}

Radar *SDL3GameEngine::createRadar(Bool dummy)
{
	if (dummy)
	{
		return NEW RadarDummy;
	}
	return NEW W3DRadar;
}

AudioManager *SDL3GameEngine::createAudioManager(Bool dummy)
{
#if defined(RTS_HAS_MODERN_MEDIA)
	// TheSuperHackers @bugfix bobtista 30/04/2026 GGC_NO_AUDIO=1 forces the dummy audio manager.
	if (GgcFlags::Enabled(GgcFlag_NoAudio))
	{
		dummy = TRUE;
	}
#endif
#if defined(GENONLINE)
#if defined(RTS_HAS_MODERN_MEDIA)
	if (isOpenALMediaSelected())
		return NEW OpenALAudioManager(dummy);
#endif
#if defined(RTS_HAS_LEGACY_MEDIA)
	if (dummy)
		return NEW MilesAudioManagerDummy;
	return NEW MilesAudioManager;
#else
	return NEW OpenALAudioManager(dummy);
#endif
#elif defined(RTS_HAS_MODERN_MEDIA)
	return NEW OpenALAudioManager(dummy);
#else
	return NULL;
#endif
}

ParticleSystemManager *SDL3GameEngine::createParticleSystemManager(Bool dummy)
{
	if (dummy)
	{
		return NEW ParticleSystemManagerDummy;
	}
	return NEW W3DParticleSystemManager;
}

GameEngine *CreateGameEngine()
{
	return NEW SDL3GameEngine;
}

BOOL GGC_GetClientRect_SDL3(HWND hwnd, LPRECT rect)
{
	if (rect == nullptr)
	{
		return FALSE;
	}
	rect->left = 0;
	rect->top = 0;
	rect->right = 0;
	rect->bottom = 0;
	if (TheSDL3Window != nullptr)
	{
		int w = 0, h = 0;
		SDL_GetWindowSize(TheSDL3Window, &w, &h);
		rect->right = w;
		rect->bottom = h;
	}
	return TRUE;
}

#endif
