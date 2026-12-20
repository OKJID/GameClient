/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include "PreRTS.h"

#include "GameClient/GenOnlineMyReportsDialog.h"

#include "Common/GOUIColors.h"
#include "Common/NameKeyGenerator.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/WindowLayout.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/GenOnlineRoomsInterface.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeReportOutcome.h"

using namespace GenOnlineRealtime;

namespace
{
struct Dialog
{
	WindowLayout *layout = nullptr;
	GameWindow *root = nullptr;
	GameWindow *title = nullptr;
	GameWindow *list = nullptr;
	GameWindow *message = nullptr;
	GameWindow *close = nullptr;
};

Dialog s_dialog;
// A reply that arrives after its dialog closed is dropped.
unsigned s_generation = 0;

GameWindow *control(const char *name)
{
	return TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey(name));
}

void setMessage(const UnicodeString &text)
{
	GadgetStaticTextSetText(s_dialog.message, text);
}

UnicodeString outcomeLabel(const std::string &outcome)
{
	switch (ReportOutcomeKindOf(outcome))
	{
	case ReportOutcomeKind::Open: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineReportOpen", L"Waiting for a moderator");
	case ReportOutcomeKind::ActionTaken: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineReportActionTaken", L"Action was taken");
	case ReportOutcomeKind::NoAction: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineReportNoAction", L"No action");
	default: return UnicodeString(from_utf8(outcome).c_str());
	}
}

void finish()
{
	if (s_dialog.layout == nullptr)
	{
		return;
	}
	TheWindowManager->winUnsetModal(s_dialog.root);
	s_dialog.layout->destroyWindows();
	deleteInstance(s_dialog.layout);
	s_dialog = Dialog();
	++s_generation;
}

void showReports(const MyReportsResponse &response)
{
	GadgetListBoxReset(s_dialog.list);
	const Color text = GOUIColor(GOUICOLOR_TEXT, GameMakeColor(255, 255, 255, 255));
	const Color muted = GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
	for (const MyReport &report : response.reports)
	{
		const Int row = GadgetListBoxAddEntryText(s_dialog.list, UnicodeString(from_utf8(ReportDateText(report.reported_at, GenOnlineLocalTimeText)).c_str()), text, -1, 0);
		GadgetListBoxAddEntryText(s_dialog.list, UnicodeString(from_utf8(ReportCategoryLabel(report.category)).c_str()), text, row, 1);
		GadgetListBoxAddEntryText(s_dialog.list, outcomeLabel(report.outcome), ReportOutcomeKindOf(report.outcome) == ReportOutcomeKind::Open ? muted : text, row, 2);
	}
	setMessage(response.reports.empty()
		? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineMyReportsEmpty", L"You have no reports from the last 30 days.")
		: TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineMyReportsKept", L"A decided report stays here for 30 days."));
}

void load()
{
	setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineMyReportsLoading", L"Loading your reports..."));
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const int64_t userID = auth != nullptr ? auth->GetUserID() : -1;
	const unsigned generation = s_generation;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, RestMyReportsPath(), std::string(), [generation, userID](const RestOutcome &outcome)
		{
			GenOnlineAuthInterface *currentAuth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
			if (generation != s_generation || s_dialog.layout == nullptr || currentAuth == nullptr || currentAuth->GetUserID() != userID)
			{
				return;
			}
			MyReportsResponse response;
			if (!outcome.Data(response))
			{
				setMessage(outcome.Succeeded()
					? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineMyReportsUnreadable", L"Your reports could not be read.")
					: UnicodeString(GenOnlineRealtimeBridge::FailureText(outcome).c_str()));
				return;
			}
			showReports(response);
		});
}

WindowMsgHandledType dialogSystem(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	if (s_dialog.layout == nullptr)
	{
		return MSG_IGNORED;
	}
	switch (msg)
	{
	case GWM_INPUT_FOCUS:
		if (mData1 == TRUE)
		{
			*(Bool *)mData2 = TRUE;
		}
		return MSG_HANDLED;
	case GBM_SELECTED:
		if ((GameWindow *)mData1 == s_dialog.close)
		{
			finish();
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

WindowMsgHandledType dialogInput(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	if (s_dialog.layout != nullptr && msg == GWM_CHAR && (UnsignedByte)mData1 == KEY_ESC)
	{
		if (BitIsSet((UnsignedByte)mData2, KEY_STATE_UP))
		{
			finish();
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}
}

void GenOnlineCloseMyReportsDialog()
{
	finish();
}

void GenOnlineOpenMyReportsDialog()
{
	finish();
	if (TheWindowManager == nullptr)
	{
		return;
	}
	WindowLayout *layout = TheWindowManager->winCreateLayout(AsciiString("Menus/GenOnlineMyReportsDialog.wnd"));
	if (layout == nullptr)
	{
		return;
	}
	Dialog d;
	d.layout = layout;
	d.root = control("MyReportsDialog.wnd:MyReportsDialogRoot");
	d.title = control("MyReportsDialog.wnd:StaticTextTitle");
	d.list = control("MyReportsDialog.wnd:ListboxReports");
	d.message = control("MyReportsDialog.wnd:StaticTextMessage");
	d.close = control("MyReportsDialog.wnd:ButtonClose");
	if (!(d.root && d.title && d.list && d.message && d.close))
	{
		layout->destroyWindows();
		deleteInstance(layout);
		return;
	}
	s_dialog = d;

	GadgetStaticTextSetText(s_dialog.title, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineMyReports", L"My reports"));
	GadgetButtonSetText(s_dialog.close, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineClose", L"Close"));
	s_dialog.root->winSetSystemFunc(dialogSystem);
	s_dialog.root->winSetInputFunc(dialogInput);
	layout->hide(FALSE);
	layout->bringForward();
	s_dialog.root->winBringToTop();
	TheWindowManager->winSetModal(s_dialog.root);
	TheWindowManager->winSetFocus(s_dialog.root);
	load();
}
