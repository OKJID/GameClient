#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineCameraMenu.h"

#include "Common/GlobalData.h"
#include "Common/NameKeyGenerator.h"
#include "Common/OptionPreferences.h"
#include "GameClient/DisconnectMenu.h"
#include "GameClient/Display.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GUICallbacks.h"
#include "GameClient/InGameUI.h"
#include "GameClient/Shell.h"
#include "GameClient/View.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"

namespace
{
	const Real HeightStep = 10.0f;
	const Real PitchStepDegrees = 1.0f;
	const Real RotationStepDegrees = 5.0f;
	const Int JpegStep = 5;
	const Int JpegMin = 50;
	const Int JpegMax = 95;

	Bool s_interfaceHidden = FALSE;
	Bool s_controlBarWasShown = FALSE;
	Bool s_menuWasShown = FALSE;
	Int s_screenshotUpdates = 0;
	Bool s_inMatch = FALSE;
	Bool s_defaultApplied = FALSE;
	UnsignedInt s_lastFrame = 0;

	NameKeyType windowKey(const char* name)
	{
		AsciiString full;
		full.format("GenOnlineCameraMenu.wnd:%s", name);
		return TheNameKeyGenerator->nameToKey(full);
	}

	GameWindow* findWindow(const char* name)
	{
		return TheWindowManager->winGetWindowFromId(nullptr, windowKey(name));
	}

	GameWindow* menuParent()
	{
		return TheWindowManager != nullptr ? findWindow("CameraMenuParent") : nullptr;
	}

	Bool isMenuShown()
	{
		GameWindow* parent = menuParent();
		return parent != nullptr && !parent->winIsHidden();
	}

	Bool isInMatch()
	{
		return TheGameLogic != nullptr && TheGameLogic->isInInteractiveGame() && TheTacticalView != nullptr
			&& !(TheShell != nullptr && TheShell->isShellActive());
	}

	void setText(const char* name, const UnicodeString& text)
	{
		GameWindow* window = findWindow(name);
		if (window == nullptr)
		{
			return;
		}
		if (BitIsSet(window->winGetStyle(), GWS_PUSH_BUTTON))
		{
			GadgetButtonSetText(window, text);
		}
		else if (GadgetStaticTextGetText(window).compare(text) != 0)
		{
			GadgetStaticTextSetText(window, text);
		}
	}

	// The view stretches the camera heights by the width of the screen against 4:3 (W3DView::setDefaultView), the menu shows and
	// saves heights in the 4:3 units of the lobby max camera height.
	Real heightScale()
	{
		const Real aspect = (Real)TheDisplay->getWidth() / (Real)TheDisplay->getHeight();
		return fabs(1.0f + (aspect - 800.0f / 600.0f));
	}

	Real normalizedDegrees(Real radians)
	{
		Real degrees = fmod(RAD_TO_DEGF(radians), 360.0f);
		return degrees < 0.0f ? degrees + 360.0f : degrees;
	}

	void refreshValues()
	{
		UnicodeString text;
		text.format(L"%.0f", TheTacticalView->getHeightAboveGround() / heightScale());
		setText("HeightValue", text);
		text.format(L"%.1f\x00B0", RAD_TO_DEGF(TheTacticalView->getPitch()));
		setText("PitchValue", text);
		text.format(L"%.0f\x00B0", normalizedDegrees(TheTacticalView->getAngle()));
		setText("RotationValue", text);
		text.format(L"%d", TheGlobalData->m_jpegQuality);
		setText("JpegValue", text);
	}

	void setStaticTexts()
	{
		setText("CameraTitle", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraTitle", L"Camera"));
		setText("HeightLabel", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraHeight", L"Height"));
		setText("PitchLabel", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraPitch", L"Pitch"));
		setText("RotationLabel", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraRotation", L"Rotation"));
		setText("ButtonSaveDefault", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraSaveDefault", L"Save as default"));
		setText("ButtonReset", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraReset", L"Reset"));
		setText("CaptureTitle", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraCapture", L"Capture"));
		setText("JpegLabel", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraJpegQuality", L"JPEG quality"));
		setText("ButtonHideInterface", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraHideInterface", L"Hide interface"));
		setText("ButtonScreenshot", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraScreenshot", L"Screenshot"));
		setText("HintText", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraHint", L"Insert shows or hides this menu"));
		const char* steps[] = { "HeightDown", "PitchDown", "RotationDown", "JpegDown" };
		for (const char* step : steps)
		{
			setText(step, UnicodeString(L"-"));
		}
		const char* stepsUp[] = { "HeightUp", "PitchUp", "RotationUp", "JpegUp" };
		for (const char* step : stepsUp)
		{
			setText(step, UnicodeString(L"+"));
		}
	}

	// The user camera calls respect a locked or scripted camera, and the action count is restored because the game moves the camera.
	void applyView(const GenOnlineClientOptions::CameraDefaultView& view)
	{
		const UnsignedInt actions = TheTacticalView->getUserActionCount();
		TheTacticalView->userSetAngle(DEG_TO_RADF(view.angle));
		TheTacticalView->userSetPitch(DEG_TO_RADF(view.pitch));
		TheTacticalView->userZoom(view.height * heightScale() - TheTacticalView->getHeightAboveGround());
		TheTacticalView->restoreUserActionCount(actions);
	}

	void setJpegQuality(Int quality)
	{
		quality = clamp(JpegMin, quality, JpegMax);
		if (quality == TheGlobalData->m_jpegQuality)
		{
			return;
		}
		TheWritableGlobalData->m_jpegQuality = quality;
		OptionPreferences pref;
		AsciiString value;
		value.format("%d", quality);
		pref["JpegQuality"] = value;
		pref.write();
	}

	void setInterfaceHidden(Bool hide)
	{
		if (hide == s_interfaceHidden)
		{
			return;
		}
		s_interfaceHidden = hide;
		GameWindow* controlBar = TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey("ControlBar.wnd:ControlBarParent"));
		GameWindow* parent = menuParent();
		if (hide)
		{
			s_controlBarWasShown = controlBar != nullptr && !controlBar->winIsHidden();
			s_menuWasShown = isMenuShown();
			if (s_controlBarWasShown)
			{
				HideControlBar(TRUE);
			}
			if (parent != nullptr)
			{
				parent->winHide(TRUE);
			}
		}
		else
		{
			if (s_controlBarWasShown)
			{
				ShowControlBar(TRUE);
			}
			if (parent != nullptr && s_menuWasShown)
			{
				parent->winHide(FALSE);
			}
		}
	}

	// The next match shows or hides the control bar itself, so only the flags reset here.
	void resetMatchState()
	{
		s_interfaceHidden = FALSE;
		s_controlBarWasShown = FALSE;
		s_menuWasShown = FALSE;
		s_screenshotUpdates = 0;
		s_defaultApplied = FALSE;
		if (GameWindow* parent = menuParent())
		{
			TheWindowManager->winDestroy(parent);
		}
	}

	WindowMsgHandledType cameraMenuSystem(GameWindow* window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
	{
		if (msg != GBM_SELECTED)
		{
			return MSG_IGNORED;
		}

		static const NameKeyType heightDown = windowKey("HeightDown");
		static const NameKeyType heightUp = windowKey("HeightUp");
		static const NameKeyType pitchDown = windowKey("PitchDown");
		static const NameKeyType pitchUp = windowKey("PitchUp");
		static const NameKeyType rotationDown = windowKey("RotationDown");
		static const NameKeyType rotationUp = windowKey("RotationUp");
		static const NameKeyType jpegDown = windowKey("JpegDown");
		static const NameKeyType jpegUp = windowKey("JpegUp");
		static const NameKeyType saveDefault = windowKey("ButtonSaveDefault");
		static const NameKeyType reset = windowKey("ButtonReset");
		static const NameKeyType hideInterface = windowKey("ButtonHideInterface");
		static const NameKeyType screenshot = windowKey("ButtonScreenshot");

		const NameKeyType id = static_cast<NameKeyType>(reinterpret_cast<GameWindow*>(mData1)->winGetWindowId());
		View* view = TheTacticalView;
		if (id == heightDown || id == heightUp)
		{
			view->userZoom(id == heightUp ? HeightStep : -HeightStep);
		}
		else if (id == pitchDown || id == pitchUp)
		{
			view->userSetPitch(view->getPitch() + DEG_TO_RADF(id == pitchUp ? PitchStepDegrees : -PitchStepDegrees));
		}
		else if (id == rotationDown || id == rotationUp)
		{
			view->userSetAngle(view->getAngle() + DEG_TO_RADF(id == rotationUp ? RotationStepDegrees : -RotationStepDegrees));
		}
		else if (id == jpegDown || id == jpegUp)
		{
			setJpegQuality(TheGlobalData->m_jpegQuality + (id == jpegUp ? JpegStep : -JpegStep));
		}
		else if (id == saveDefault)
		{
			GenOnlineServicesManager::Settings.Camera_SetDefaultView(view->getHeightAboveGround() / heightScale(), RAD_TO_DEGF(view->getPitch()),
				normalizedDegrees(view->getAngle()));
			TheInGameUI->messageNoFormat(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCameraSaved", L"The camera view is the default for new matches"));
		}
		else if (id == reset)
		{
			if (!GenOnlineCameraMenuApplyDefaultView())
			{
				view->userSetAngleToDefault();
				view->userSetPitchToDefault();
				view->userSetZoomToDefault();
			}
		}
		else if (id == hideInterface)
		{
			setInterfaceHidden(TRUE);
		}
		else if (id == screenshot)
		{
			// The screenshot reads the last presented frame, so the interface stays hidden for two updates before the shot.
			setInterfaceHidden(TRUE);
			s_screenshotUpdates = 2;
		}
		else
		{
			return MSG_IGNORED;
		}
		refreshValues();
		return MSG_HANDLED;
	}
}

void GenOnlineCameraMenuToggle()
{
	if (!isInMatch())
	{
		return;
	}
	if (s_interfaceHidden)
	{
		s_screenshotUpdates = 0;
		setInterfaceHidden(FALSE);
		return;
	}

	GameWindow* parent = menuParent();
	if (parent == nullptr)
	{
		parent = TheWindowManager->winCreateFromScript("Menus/GenOnlineCameraMenu.wnd");
		if (parent == nullptr)
		{
			return;
		}
		parent->winSetSystemFunc(cameraMenuSystem);
		parent->winSetInputFunc(GameWinBlockInput);
		setStaticTexts();
	}
	else
	{
		parent->winHide(!parent->winIsHidden());
	}
	if (!parent->winIsHidden())
	{
		refreshValues();
	}
}

void GenOnlineCameraMenuUpdate()
{
	if (!isInMatch())
	{
		if (s_inMatch)
		{
			resetMatchState();
		}
		s_inMatch = FALSE;
		return;
	}

	// A restarted match starts again at frame 0 without leaving the interactive game.
	const UnsignedInt frame = TheGameLogic->getFrame();
	if (!s_inMatch || frame < s_lastFrame)
	{
		resetMatchState();
	}
	s_inMatch = TRUE;
	s_lastFrame = frame;

	if (!s_defaultApplied && frame > 0 && !TheTacticalView->isDoingScriptedCamera() && !TheTacticalView->isUserControlLocked())
	{
		s_defaultApplied = TRUE;
		const GenOnlineClientOptions::CameraDefaultView& saved = GenOnlineServicesManager::Settings.Camera_GetDefaultView();
		if (saved.saved)
		{
			applyView(saved);
		}
	}

	if (s_screenshotUpdates > 0 && --s_screenshotUpdates == 0)
	{
		TheDisplay->takeScreenShot(SCREENSHOT_JPEG, TheGlobalData->m_jpegQuality);
		setInterfaceHidden(FALSE);
	}

	// The quit and disconnect screens always show, so the player is never stuck behind a hidden interface.
	if (s_interfaceHidden && (TheInGameUI->isQuitMenuVisible() || (TheDisconnectMenu != nullptr && TheDisconnectMenu->isScreenVisible())))
	{
		s_screenshotUpdates = 0;
		setInterfaceHidden(FALSE);
	}

	if (isMenuShown())
	{
		refreshValues();
	}
}

Bool GenOnlineCameraMenuApplyDefaultView()
{
	const GenOnlineClientOptions::CameraDefaultView& saved = GenOnlineServicesManager::Settings.Camera_GetDefaultView();
	if (!saved.saved || TheTacticalView == nullptr)
	{
		return FALSE;
	}
	applyView(saved);
	return TRUE;
}

Bool GenOnlineCameraMenuIsInterfaceHidden()
{
	return s_interfaceHidden;
}
