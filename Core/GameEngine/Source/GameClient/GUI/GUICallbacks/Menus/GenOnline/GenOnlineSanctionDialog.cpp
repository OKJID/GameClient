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

#include "GameClient/GenOnlineSanctionDialog.h"

#include "Common/NameKeyGenerator.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/WindowLayout.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineLobbyInterface.h"
#include "GameNetwork/GenOnline/GenOnlineModeration.h"
#include "GameNetwork/GenOnline/GenOnlineRoomsInterface.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeBadges.h"

using namespace GenOnlineRealtime;

namespace
{
struct Dialog
{
	WindowLayout *layout = nullptr;
	GameWindow *root = nullptr;
	GameWindow *title = nullptr;
	GameWindow *durationLabel = nullptr;
	GameWindow *durations[SANCTION_DURATION_MAX_COUNT] = {};
	GameWindow *customLabel = nullptr;
	GameWindow *customDuration = nullptr;
	GameWindow *reasonLabel = nullptr;
	GameWindow *reason = nullptr;
	GameWindow *message = nullptr;
	GameWindow *confirm = nullptr;
	GameWindow *cancel = nullptr;
	SanctionType type = SanctionType::Kick;
	int64_t user = 0;
	std::wstring name;
	int duration = 0;
	// The active mute that the dialog lifts, 0 while the dialog places a sanction.
	int64_t liftID = 0;
	bool confirming = false;
	bool sending = false;
	std::optional<SanctionContext> context;
	std::function<void(const std::wstring &)> notify;
};

Dialog s_dialog;
// A reply that arrives after its dialog closed reports through notify instead.
unsigned s_generation = 0;

GameWindow *control(const char *name)
{
	return TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey(name));
}

UnicodeString actionLabel(SanctionType type)
{
	switch (type)
	{
	case SanctionType::Mute: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMute", L"Mute");
	case SanctionType::Ban: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOBan", L"Ban");
	default: return TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOKick", L"Kick");
	}
}

void setMessage(const std::wstring &text)
{
	GadgetStaticTextSetText(s_dialog.message, UnicodeString(text.c_str()));
}

void showDurations()
{
	const int count = SanctionDurationCount(s_dialog.type);
	for (int i = 0; i < SANCTION_DURATION_MAX_COUNT; ++i)
	{
		GameWindow *button = s_dialog.durations[i];
		button->winHide(i >= count);
		if (i >= count)
		{
			continue;
		}
		// The chosen duration keeps the pressed look of a check like button, which the layout art gives only under the mouse.
		button->winSetStatus(WIN_STATUS_CHECK_LIKE);
		GadgetButtonSetLeftEnabledSelectedImage(button, GadgetButtonGetLeftHiliteSelectedImage(button));
		GadgetButtonSetMiddleEnabledSelectedImage(button, GadgetButtonGetMiddleHiliteSelectedImage(button));
		GadgetButtonSetRightEnabledSelectedImage(button, GadgetButtonGetRightHiliteSelectedImage(button));
		GadgetCheckLikeButtonSetVisualCheck(button, i == s_dialog.duration);
	}
}

void setConfirming(bool confirming)
{
	s_dialog.confirming = confirming;
	if (s_dialog.liftID > 0)
	{
		GadgetButtonSetText(s_dialog.confirm, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUnmute", L"Unmute"));
		return;
	}
	GadgetButtonSetText(s_dialog.confirm, confirming ? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOConfirmBan", L"Confirm ban") : actionLabel(s_dialog.type));
}

std::wstring localTimeText(const std::string &utc)
{
	SYSTEMTIME local;
	wchar_t date[64] = {};
	wchar_t time[64] = {};
	if (!GenOnlineRealtimeBridge::UtcTextToLocalTime(utc, local) || GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &local, nullptr, date, 64) == 0
		|| GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &local, nullptr, time, 64) == 0)
	{
		return std::wstring();
	}
	return std::wstring(date) + L" " + time;
}

// An active mute turns the mute dialog into an unmute dialog, which needs no duration.
void showLift(const Sanction &mute)
{
	s_dialog.liftID = mute.id;
	GadgetStaticTextSetText(s_dialog.title, UnicodeString((std::wstring(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUnmute", L"Unmute").str()) + L" " + s_dialog.name).c_str()));
	s_dialog.durationLabel->winHide(TRUE);
	for (GameWindow *button : s_dialog.durations)
	{
		button->winHide(TRUE);
	}
	s_dialog.customLabel->winHide(TRUE);
	s_dialog.customDuration->winHide(TRUE);
	const std::wstring until = mute.expires_at.isNull ? std::wstring() : localTimeText(mute.expires_at.value);
	setMessage((until.empty()
		? TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOMutedNow", L"%ls is muted.", s_dialog.name.c_str())
		: TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOMutedUntil", L"%ls is muted until %ls.", s_dialog.name.c_str(), until.c_str())).str());
	setConfirming(false);
}

void finish();

void sendLift()
{
	std::string reason = to_utf8(GadgetTextEntryGetText(s_dialog.reason).str());
	if (reason.size() > SANCTION_REASON_MAX)
	{
		setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOReasonTooLong", L"The reason is too long. It can have up to 512 characters.").str());
		return;
	}
	ReasonBody body;
	if (reason.find_first_not_of(" 	") != std::string::npos)
	{
		body.reason = reason;
	}
	s_dialog.sending = true;
	s_dialog.confirm->winEnable(FALSE);
	setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOSending", L"Sending...").str());
	const unsigned generation = s_generation;
	const int64_t user = s_dialog.user;
	const std::wstring name = s_dialog.name;
	std::function<void(const std::wstring &)> notify = s_dialog.notify;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Delete, RestSanctionPath(s_dialog.liftID), nlohmann::json(body).dump(),
		[generation, user, name, notify](const RestOutcome &outcome)
		{
			const bool open = generation == s_generation && s_dialog.layout != nullptr;
			if (outcome.Succeeded())
			{
				SetMemberChatMute(user, std::nullopt);
				if (open)
				{
					finish();
				}
				if (notify)
				{
					notify(TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOUnmuteDone", L"%ls is unmuted.", name.c_str()).str());
				}
				return;
			}
			const std::wstring failure = GenOnlineRealtimeBridge::FailureText(outcome);
			if (!open)
			{
				if (notify)
				{
					notify(failure);
				}
				return;
			}
			s_dialog.sending = false;
			s_dialog.confirm->winEnable(TRUE);
			setMessage(failure);
		});
}

// The mute dialog asks the service for an active mute first, and a failed answer leaves the dialog placing a mute.
void checkActiveMute()
{
	s_dialog.sending = true;
	s_dialog.confirm->winEnable(FALSE);
	setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChecking", L"Checking...").str());
	const unsigned generation = s_generation;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, RestPlayerActiveSanctionsPath(s_dialog.user), std::string(),
		[generation](const RestOutcome &outcome)
		{
			if (generation != s_generation || s_dialog.layout == nullptr)
			{
				return;
			}
			s_dialog.sending = false;
			s_dialog.confirm->winEnable(TRUE);
			setMessage(std::wstring());
			SanctionsResponse response;
			if (outcome.Succeeded() && outcome.Data(response))
			{
				if (const std::optional<Sanction> mute = ActiveMuteOf(response))
				{
					showLift(*mute);
					return;
				}
				SetMemberChatMute(s_dialog.user, std::nullopt);
			}
		});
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

void send()
{
	if (s_dialog.liftID > 0)
	{
		sendLift();
		return;
	}
	SanctionBody body;
	const std::string reason = to_utf8(GadgetTextEntryGetText(s_dialog.reason).str());
	const int64_t customSeconds = s_dialog.duration == SANCTION_CUSTOM_DURATION
		? ParseSanctionDuration(to_utf8(GadgetTextEntryGetText(s_dialog.customDuration).str())) : -1;
	switch (BuildSanctionBody(s_dialog.type, s_dialog.duration, reason, s_dialog.context, body, customSeconds))
	{
	case SanctionInput::ReasonRequired:
		setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOBanNeedsReason", L"A ban needs a reason.").str());
		return;
	case SanctionInput::ReasonTooLong:
		setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOReasonTooLong", L"The reason is too long. It can have up to 512 characters.").str());
		return;
	case SanctionInput::BadDuration:
		setMessage((s_dialog.duration == SANCTION_CUSTOM_DURATION
			? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOTypeDuration", L"Type a duration such as 45m, 12h, 3d, 2w or 6mo, up to 10y.")
			: TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChooseDuration", L"Choose a duration.")).str());
		return;
	default:
		break;
	}
	if (s_dialog.type == SanctionType::Ban && !s_dialog.confirming)
	{
		setConfirming(true);
		const SanctionDuration duration = SanctionDurationChoice(s_dialog.type, s_dialog.duration, customSeconds);
		setMessage((duration.seconds == 0
			? TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOConfirmBanPermanent", L"Ban %ls permanently? Press Confirm ban to send it.", s_dialog.name.c_str())
			: TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOConfirmBanFor", L"Ban %ls for %ls? Press Confirm ban to send it.", s_dialog.name.c_str(), from_utf8(SanctionDurationChoiceLabel(duration)).c_str())).str());
		return;
	}
	s_dialog.sending = true;
	s_dialog.confirm->winEnable(FALSE);
	setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOSending", L"Sending...").str());
	const unsigned generation = s_generation;
	const SanctionType type = s_dialog.type;
	const int durationIndex = s_dialog.duration;
	const std::wstring name = s_dialog.name;
	std::function<void(const std::wstring &)> notify = s_dialog.notify;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Post, RestPlayerSanctionsPath(s_dialog.user), nlohmann::json(body).dump(),
		[generation, type, durationIndex, customSeconds, name, notify](const RestOutcome &outcome)
		{
			const bool open = generation == s_generation && s_dialog.layout != nullptr;
			if (outcome.Succeeded())
			{
				if (open)
				{
					finish();
				}
				if (notify)
				{
					notify(from_utf8(SanctionDoneText(type, durationIndex, to_utf8(name), customSeconds)));
				}
				return;
			}
			const std::wstring failure = GenOnlineRealtimeBridge::FailureText(outcome);
			if (!open)
			{
				if (notify)
				{
					notify(failure);
				}
				return;
			}
			// A refusal keeps the dialog open, so the staff member can change the reason or duration and send again.
			s_dialog.sending = false;
			s_dialog.confirm->winEnable(TRUE);
			setConfirming(false);
			setMessage(failure);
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
	{
		GameWindow *source = (GameWindow *)mData1;
		if (source == s_dialog.cancel)
		{
			finish();
			return MSG_HANDLED;
		}
		if (s_dialog.sending)
		{
			return MSG_HANDLED;
		}
		if (source == s_dialog.confirm)
		{
			send();
			return MSG_HANDLED;
		}
		for (int i = 0; i < SANCTION_DURATION_MAX_COUNT; ++i)
		{
			if (source == s_dialog.durations[i])
			{
				s_dialog.duration = i;
				GadgetTextEntrySetText(s_dialog.customDuration, UnicodeString::TheEmptyString);
				setConfirming(false);
				setMessage(std::wstring());
				break;
			}
		}
		showDurations();
		return MSG_HANDLED;
	}
	case GEM_UPDATE_TEXT:
		// A typed duration replaces the chosen one, and emptying it chooses the first again.
		if ((GameWindow *)mData1 == s_dialog.customDuration && !s_dialog.sending)
		{
			const bool typed = GadgetTextEntryGetText(s_dialog.customDuration).getLength() > 0;
			if (typed != (s_dialog.duration == SANCTION_CUSTOM_DURATION))
			{
				s_dialog.duration = typed ? SANCTION_CUSTOM_DURATION : 0;
				setConfirming(false);
				setMessage(std::wstring());
				showDurations();
			}
		}
		return MSG_HANDLED;
	case GEM_EDIT_DONE:
		if (((GameWindow *)mData1 == s_dialog.reason || (GameWindow *)mData1 == s_dialog.customDuration) && !s_dialog.sending)
		{
			send();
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

StaffMenu GenOnlineStaffMenuFor(int64_t userID)
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	const int64_t self = auth != nullptr ? auth->GetUserID() : -1;
	const bool mayModerate = MayModerateRank(GenOnlineRealtimeBridge::StaffRankOf(self), GenOnlineRealtimeBridge::StaffRankOf(userID));
	return StaffMenuFor(userID, self, GenOnlineRealtimeBridge::HasPermission(PERMISSION_KICK), GenOnlineRealtimeBridge::HasPermission(PERMISSION_MUTE),
		GenOnlineRealtimeBridge::HasPermission(PERMISSION_BAN), mayModerate);
}

void GenOnlineCloseSanctionDialog()
{
	finish();
}

void GenOnlineOpenSanctionDialog(SanctionType type, int64_t userID, const UnicodeString &name, std::optional<SanctionContext> context,
	std::function<void(const std::wstring &)> notify)
{
	finish();
	if (TheWindowManager == nullptr || userID <= 0)
	{
		return;
	}
	WindowLayout *layout = TheWindowManager->winCreateLayout(AsciiString("Menus/GenOnlineSanctionDialog.wnd"));
	if (layout == nullptr)
	{
		return;
	}
	Dialog d;
	d.layout = layout;
	d.root = control("SanctionDialog.wnd:SanctionDialogRoot");
	d.title = control("SanctionDialog.wnd:StaticTextTitle");
	d.durationLabel = control("SanctionDialog.wnd:StaticTextDuration");
	d.reasonLabel = control("SanctionDialog.wnd:StaticTextReason");
	d.reason = control("SanctionDialog.wnd:TextEntryReason");
	d.customLabel = control("SanctionDialog.wnd:StaticTextCustomDuration");
	d.customDuration = control("SanctionDialog.wnd:TextEntryDuration");
	d.message = control("SanctionDialog.wnd:StaticTextMessage");
	d.confirm = control("SanctionDialog.wnd:ButtonConfirm");
	d.cancel = control("SanctionDialog.wnd:ButtonCancel");
	bool complete = d.root && d.title && d.durationLabel && d.reasonLabel && d.reason && d.customLabel && d.customDuration && d.message && d.confirm && d.cancel;
	for (int i = 0; i < SANCTION_DURATION_MAX_COUNT; ++i)
	{
		AsciiString durationName;
		durationName.format("SanctionDialog.wnd:ButtonDuration%d", i);
		d.durations[i] = control(durationName.str());
		complete = complete && d.durations[i] != nullptr;
	}
	if (!complete)
	{
		layout->destroyWindows();
		deleteInstance(layout);
		return;
	}
	d.type = type;
	d.user = userID;
	d.name = name.str();
	d.context = std::move(context);
	d.notify = std::move(notify);
	s_dialog = std::move(d);

	GadgetStaticTextSetText(s_dialog.title, UnicodeString((std::wstring(actionLabel(type).str()) + L" " + s_dialog.name).c_str()));
	GadgetStaticTextSetText(s_dialog.durationLabel, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODuration", L"Duration"));
	GadgetStaticTextSetText(s_dialog.reasonLabel, (type == SanctionType::Ban ? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOReason", L"Reason") : TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOReasonOptional", L"Reason (optional)")));
	for (int i = 0; i < SanctionDurationCount(type); ++i)
	{
		GadgetButtonSetText(s_dialog.durations[i], UnicodeString(from_utf8(SanctionDurationAt(type, i).label).c_str()));
	}
	s_dialog.durationLabel->winHide(SanctionDurationCount(type) == 0);
	GadgetStaticTextSetText(s_dialog.customLabel, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCustomDuration", L"Or type"));
	GenOnlineSetKitFieldHint(s_dialog.customDuration, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCustomDurationHint", L"45m, 12h, 3d, 2w, 6mo"));
	s_dialog.customLabel->winHide(SanctionDurationCount(type) == 0);
	s_dialog.customDuration->winHide(SanctionDurationCount(type) == 0);
	showDurations();
	GadgetButtonSetText(s_dialog.cancel, TheGameText->fetch("GUI:Cancel"));
	setConfirming(false);
	setMessage(std::wstring());

	s_dialog.root->winSetSystemFunc(dialogSystem);
	s_dialog.root->winSetInputFunc(dialogInput);
	layout->hide(FALSE);
	layout->bringForward();
	s_dialog.root->winBringToTop();
	TheWindowManager->winSetModal(s_dialog.root);
	TheWindowManager->winSetFocus(s_dialog.reason);
	if (type == SanctionType::Mute)
	{
		checkActiveMute();
	}
}

std::optional<SanctionContext> GenOnlinePlaceSanctionContext(int64_t userID)
{
	int64_t lobbyID = -1;
	bool inLobby = false;
	GenOnlineLobbyInterface *lobbies = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	if (lobbies != nullptr && lobbies->IsInLobby())
	{
		lobbyID = lobbies->GetCurrentLobby().lobbyID;
		for (const LobbyMemberEntry &member : lobbies->GetCurrentLobby().members)
		{
			inLobby = inLobby || member.user_id == userID;
		}
	}
	int roomID = -1;
	bool inRoom = false;
	GenOnlineRoomsInterface *rooms = GenOnlineServicesManager::GetInterface<GenOnlineRoomsInterface>();
	if (rooms != nullptr && rooms->GetEffectiveRoomID().has_value())
	{
		roomID = *rooms->GetEffectiveRoomID();
		inRoom = rooms->GetMembersListForCurrentRoom().count((uint64_t)userID) > 0;
	}
	return PlaceSanctionContext(lobbyID, inLobby, roomID, inRoom);
}

void GenOnlineOpenPlaceSanctionDialog(SanctionType type, int64_t userID, const UnicodeString &name)
{
	GenOnlineOpenSanctionDialog(type, userID, name, GenOnlinePlaceSanctionContext(userID), [](const std::wstring &text)
		{
			GenOnlineShowNotificationBox(AsciiString::TheEmptyString, UnicodeString(text.c_str()), false);
		});
}

namespace
{
const struct
{
	const char *button;
	SanctionType type;
} STAFF_MENU_BUTTONS[] = { { "ButtonKick", SanctionType::Kick }, { "ButtonMute", SanctionType::Mute }, { "ButtonBan", SanctionType::Ban } };
}

void GenOnlineShowStaffMenuButtons(GameWindow *menu, const AsciiString &windowFile, int64_t userID)
{
	if (menu == nullptr)
	{
		return;
	}
	const StaffMenu staff = GenOnlineStaffMenuFor(userID);
	const bool shown[] = { staff.kick, staff.mute, staff.ban };
	const UnicodeString labels[] = { TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOKick", L"Kick"), IsMemberChatMuted(userID) ? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUnmute", L"Unmute") : TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOMute", L"Mute"),
		TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOBan", L"Ban") };
	for (int i = 0; i < 3; ++i)
	{
		AsciiString name;
		name.format("%s:%s", windowFile.str(), STAFF_MENU_BUTTONS[i].button);
		GameWindow *button = TheWindowManager->winGetWindowFromId(menu, NAMEKEY(name));
		if (button != nullptr)
		{
			GadgetButtonSetText(button, labels[i]);
			button->winHide(!shown[i]);
		}
	}
}

std::optional<SanctionType> GenOnlineStaffMenuButtonType(GameWindow *control)
{
	if (control == nullptr)
	{
		return std::nullopt;
	}
	const AsciiString &name = control->winGetInstanceData()->m_decoratedNameString;
	const char *colon = strrchr(name.str(), ':');
	if (colon == nullptr)
	{
		return std::nullopt;
	}
	for (const auto &entry : STAFF_MENU_BUTTONS)
	{
		if (strcmp(colon + 1, entry.button) == 0)
		{
			return entry.type;
		}
	}
	return std::nullopt;
}
