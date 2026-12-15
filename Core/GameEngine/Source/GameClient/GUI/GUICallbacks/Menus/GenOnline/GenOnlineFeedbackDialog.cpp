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

#include "GameClient/GenOnlineFeedbackDialog.h"

#include "Common/GlobalData.h"
#include "Common/NameKeyGenerator.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "GameClient/Gadget.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "Common/GOUIColors.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GenOnlineTextEntryEdit.h"
#include "GameClient/GameWindowTransitions.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/InGameUI.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/WindowLayout.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineFeedback.h"
#include "GameNetwork/GenOnline/GenOnlineGameFolder.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineLobbyInterface.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"
#include "gitinfo.h"

using namespace GenOnlineRealtime;

namespace
{
const char *const ESC_MENU_BUTTON_SUFFIX = ":ButtonFeedback";

struct Dialog
{
	WindowLayout *layout = nullptr;
	GameWindow *root = nullptr;
	GameWindow *title = nullptr;
	GameWindow *categoryLabel = nullptr;
	GameWindow *categories[GenOnlineFeedback::CATEGORY_COUNT] = {};
	GameWindow *factionLabel = nullptr;
	GameWindow *factions[GenOnlineFeedback::FACTION_COUNT] = {};
	GameWindow *descriptionLabel = nullptr;
	GameWindow *description = nullptr;
	GameWindow *message = nullptr;
	GameWindow *send = nullptr;
	GameWindow *cancel = nullptr;
	GenOnlineFeedback::Report report;
	bool sending = false;
};

Dialog s_dialog;
// The description is typed in a one line field and drawn as a box of wrapped lines in which Enter starts a new line.
DisplayString *s_descriptionText = nullptr;
UnicodeString s_descriptionShown;
UnicodeString s_descriptionHint;
// A reply that arrives after its dialog closed is shown as a game message instead.
unsigned s_generation = 0;

GameWindow *control(const char *name)
{
	return TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey(name));
}

void setMessage(const UnicodeString &text)
{
	GadgetStaticTextSetText(s_dialog.message, text);
}

void showNotice(const UnicodeString &text)
{
	if (TheInGameUI != nullptr && TheGameLogic != nullptr && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame())
	{
		TheInGameUI->messageNoFormat(text);
	}
}

// The chosen choice keeps the pressed look of a check like button, which the layout art gives only under the mouse.
void showChoice(GameWindow *const *buttons, int count, int chosen)
{
	for (int i = 0; i < count; ++i)
	{
		GameWindow *button = buttons[i];
		button->winSetStatus(WIN_STATUS_CHECK_LIKE);
		GadgetButtonSetLeftEnabledSelectedImage(button, GadgetButtonGetLeftHiliteSelectedImage(button));
		GadgetButtonSetMiddleEnabledSelectedImage(button, GadgetButtonGetMiddleHiliteSelectedImage(button));
		GadgetButtonSetRightEnabledSelectedImage(button, GadgetButtonGetRightHiliteSelectedImage(button));
		GadgetCheckLikeButtonSetVisualCheck(button, i == chosen);
	}
}

void showChoices()
{
	showChoice(s_dialog.categories, GenOnlineFeedback::CATEGORY_COUNT, s_dialog.report.category);
	showChoice(s_dialog.factions, GenOnlineFeedback::FACTION_COUNT, s_dialog.report.faction);
}

// What the client knows about its build and the match on screen, read when the screen opens. After a match the lobby still
// names the match that ended, and the players and map of the score screen are still loaded.
GenOnlineFeedback::Report readContext(Bool afterMatch)
{
	GenOnlineFeedback::Report report;
	report.clientVersion = CompatibilityVersion(GitReleaseTag, GitCommitDate);
	report.game = GenOnlineGameFolder::RunningGameKey();
	if (TheGlobalData != nullptr)
	{
		report.exeCrc = TheGlobalData->m_exeCRC;
		report.iniCrc = TheGlobalData->m_iniCRC;
	}
	// The faction starts as the side the player plays or just played, and outside a game as not faction specific.
	const Bool inGame = TheGameLogic != nullptr && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame();
	Player *local = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
	const PlayerTemplate *played = (inGame || afterMatch) && local != nullptr ? local->getPlayerTemplate() : nullptr;
	if (played != nullptr)
	{
		report.faction = GenOnlineFeedback::FactionOfSide(played->getBaseSide().str());
	}
	GenOnlineLobbyInterface *lobby = GenOnlineServicesManager::GetInterface<GenOnlineLobbyInterface>();
	const Bool inMatch = inGame && TheGameLogic->isInMultiplayerGame();
	if (lobby == nullptr || (!inMatch && !afterMatch) || lobby->GetCurrentMatchID() == 0)
	{
		return report;
	}
	report.matchID = lobby->GetCurrentMatchID();
	report.frame = TheGameLogic != nullptr ? TheGameLogic->getFrame() : 0;
	if (TheGameInfo != nullptr)
	{
		report.map = GenOnlineFeedback::MapName(TheGameInfo->getMap().str());
	}
	if (played != nullptr)
	{
		report.army = to_utf8(played->getDisplayName().str());
	}
	return report;
}

void releaseDescriptionText()
{
	if (s_descriptionText != nullptr && TheDisplayStringManager != nullptr)
	{
		TheDisplayStringManager->freeDisplayString(s_descriptionText);
	}
	s_descriptionText = nullptr;
	s_descriptionShown.clear();
}

// Draws the description box with its text wrapped over the lines of the box. The caret shows where the next character goes,
// and a text longer than the box shows its last lines.
void drawDescription(GameWindow *window, WinInstanceData *instData)
{
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	const Bool focused = TheWindowManager->winGetFocus() == window;
	TheDisplay->drawFillRect(x, y, width, height, GOUIColor(GOUICOLOR_FIELD_FILL, GameMakeColor(6, 8, 18, 255)));
	// The frame keeps the look of the fields around it in every state, since the caret already marks the focus.
	const Color edge = GOUIColor(GOUICOLOR_LINE_HILITE, GameMakeColor(40, 96, 220, 255));
	const Int frame = GadgetListBoxGetKitScrollLineWidth();
	if (frame > 0)
	{
		GadgetListBoxDrawKitFrame(edge, x, y, width, height);
	}
	else
	{
		TheDisplay->drawOpenRect(x, y, width, height, 1.0f, edge);
	}
	const Int inset = (std::max)(1, frame);

	if (s_descriptionText == nullptr && TheDisplayStringManager != nullptr)
	{
		s_descriptionText = TheDisplayStringManager->newDisplayString();
	}
	if (s_descriptionText == nullptr)
	{
		return;
	}
	UnicodeString text = GadgetTextEntryGetText(window);
	Color color = window->winGetEnabledTextColor();
	if (text.isEmpty() && !focused)
	{
		text = s_descriptionHint;
		color = GOUIColor(GOUICOLOR_DISABLED, GameMakeColor(96, 100, 120, 255));
	}
	else if (focused)
	{
		const EntryData *entry = (const EntryData *)window->winGetUserData();
		const Int caret = entry != nullptr ? (std::min)((Int)entry->charPos, text.getLength()) : text.getLength();
		UnicodeString withCaret(text.str(), caret);
		withCaret.concat((WideChar)'|');
		withCaret.concat(text.str() + caret);
		text = withCaret;
	}
	const Int pad = GameWindowManager::winScaleLayoutSize(6);
	if (s_descriptionText->getFont() != window->winGetFont())
	{
		s_descriptionText->setFont(window->winGetFont());
	}
	s_descriptionText->setWordWrap(width - 2 * pad);
	if (text.compare(s_descriptionShown) != 0)
	{
		s_descriptionShown = text;
		s_descriptionText->setText(text);
	}
	IRegion2D clip;
	clip.lo.x = x + inset;
	clip.lo.y = y + inset;
	clip.hi.x = x + width - inset;
	clip.hi.y = y + height - inset;
	s_descriptionText->setClipRegion(&clip);
	Int textWidth, textHeight;
	s_descriptionText->getSize(&textWidth, &textHeight);
	Int top = y + pad;
	if (textHeight > height - 2 * pad)
	{
		top = y + height - pad - textHeight;
	}
	s_descriptionText->draw(x + pad, top, color, GameMakeColor(0, 0, 0, 255));
}

void finish()
{
	releaseDescriptionText();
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
	s_dialog.report.description = to_utf8(GadgetTextEntryGetText(s_dialog.description).str());
	switch (GenOnlineFeedback::Check(s_dialog.report))
	{
	case GenOnlineFeedback::Input::NoCategory:
		setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackChooseCategory", L"Choose what you are sending: a bug, balance, a feature or feedback."));
		return;
	case GenOnlineFeedback::Input::NoDescription:
		setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackNeedsText", L"Describe what happened and what you expected."));
		return;
	case GenOnlineFeedback::Input::DescriptionTooLong:
		setMessage(TheGameText->FETCH_OR_SUBSTITUTE_FORMAT("GUI:GOFeedbackTooLong", L"The description is too long. It can have up to %d characters.", GenOnlineFeedback::MaxDescriptionLength));
		return;
	default:
		break;
	}
	s_dialog.sending = true;
	s_dialog.send->winEnable(FALSE);
	setMessage(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOSending", L"Sending..."));
	const unsigned generation = s_generation;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Post, RestFeedbackPath(), GenOnlineFeedback::RequestBody(s_dialog.report).dump(),
		[generation](const RestOutcome &outcome)
		{
			const bool open = generation == s_generation && s_dialog.layout != nullptr;
			if (outcome.Succeeded())
			{
				if (open)
				{
					finish();
				}
				showNotice(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackSent", L"Thank you, your feedback was sent."));
				return;
			}
			const UnicodeString failure(GenOnlineRealtimeBridge::FailureText(outcome).c_str());
			if (!open)
			{
				showNotice(failure);
				return;
			}
			// A refusal keeps the dialog and its text, so the player can send again.
			s_dialog.sending = false;
			s_dialog.send->winEnable(TRUE);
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
		if (source == s_dialog.send)
		{
			send();
			return MSG_HANDLED;
		}
		for (int i = 0; i < GenOnlineFeedback::CATEGORY_COUNT; ++i)
		{
			if (source == s_dialog.categories[i])
			{
				s_dialog.report.category = i;
				setMessage(UnicodeString::TheEmptyString);
			}
		}
		for (int i = 0; i < GenOnlineFeedback::FACTION_COUNT; ++i)
		{
			if (source == s_dialog.factions[i])
			{
				s_dialog.report.faction = i;
			}
		}
		showChoices();
		return MSG_HANDLED;
	}
	case GEM_EDIT_DONE:
		// Enter in the description box starts a new line, so a report goes out only from the Send report button.
		if ((GameWindow *)mData1 == s_dialog.description)
		{
			GenOnlineTextEntryInsertLineBreak(s_dialog.description);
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

// A copy of a button of a menu, with the art, colours, font and drawing of that button, so it reads as one of the menu buttons.
GameWindow *cloneButton(GameWindow *look, const AsciiString &name, Int x, Int y, Int width, Int height)
{
	const WinInstanceData *data = look->winGetInstanceData();
	WinInstanceData copy;
	copy.init();
	copy.m_style = data->m_style;
	for (Int i = 0; i < MAX_DRAW_DATA; ++i)
	{
		copy.m_enabledDrawData[i] = data->m_enabledDrawData[i];
		copy.m_disabledDrawData[i] = data->m_disabledDrawData[i];
		copy.m_hiliteDrawData[i] = data->m_hiliteDrawData[i];
	}
	copy.m_enabledText = data->m_enabledText;
	copy.m_disabledText = data->m_disabledText;
	copy.m_hiliteText = data->m_hiliteText;
	copy.m_imageOffset = data->m_imageOffset;
	copy.m_font = data->m_font;
	copy.m_headerTemplateName = data->m_headerTemplateName;
	copy.m_decoratedNameString = name;
	// The default gadget look would replace the copied art, so the button keeps the look it is given.
	GameWindow *button = TheWindowManager->gogoGadgetPushButton(look->winGetParent(), look->winGetStatus() & ~WIN_STATUS_HIDDEN, x, y, width, height, &copy, data->m_font, FALSE);
	if (button == nullptr)
	{
		return nullptr;
	}
	button->winSetDrawFunc(look->winGetDrawFunc());
	button->winSetWindowId(TheNameKeyGenerator->nameToKey(name));
	GadgetButtonSetText(button, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackEscMenu", L"Send feedback"));
	return button;
}

Bool endsWith(const AsciiString &name, const char *suffix)
{
	const Int nameLength = name.getLength();
	const Int suffixLength = static_cast<Int>(strlen(suffix));
	return nameLength >= suffixLength && strcmp(name.str() + nameLength - suffixLength, suffix) == 0;
}
}

Bool GenOnlineFeedbackAvailable()
{
	GenOnlineServicesManager *manager = GenOnlineServicesManager::GetInstance();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	return manager != nullptr && manager->GetServiceConfig().feedback.enabled && auth != nullptr && auth->GetUserID() > 0;
}

void GenOnlineCloseFeedbackDialog()
{
	finish();
}

void GenOnlineOpenFeedbackDialog(Bool afterMatch)
{
	finish();
	if (TheWindowManager == nullptr || !GenOnlineFeedbackAvailable())
	{
		return;
	}
	WindowLayout *layout = TheWindowManager->winCreateLayout(AsciiString("Menus/GenOnlineFeedbackDialog.wnd"));
	if (layout == nullptr)
	{
		return;
	}
	Dialog d;
	d.layout = layout;
	d.root = control("FeedbackDialog.wnd:FeedbackDialogRoot");
	d.title = control("FeedbackDialog.wnd:StaticTextTitle");
	d.categoryLabel = control("FeedbackDialog.wnd:StaticTextCategory");
	d.factionLabel = control("FeedbackDialog.wnd:StaticTextFaction");
	d.descriptionLabel = control("FeedbackDialog.wnd:StaticTextDescription");
	d.description = control("FeedbackDialog.wnd:TextEntryDescription");
	d.message = control("FeedbackDialog.wnd:StaticTextMessage");
	d.send = control("FeedbackDialog.wnd:ButtonSend");
	d.cancel = control("FeedbackDialog.wnd:ButtonCancel");
	bool complete = d.root && d.title && d.categoryLabel && d.factionLabel && d.descriptionLabel && d.description && d.message && d.send && d.cancel;
	for (int i = 0; i < GenOnlineFeedback::CATEGORY_COUNT; ++i)
	{
		AsciiString name;
		name.format("FeedbackDialog.wnd:ButtonCategory%d", i);
		d.categories[i] = control(name.str());
		complete = complete && d.categories[i] != nullptr;
	}
	for (int i = 0; i < GenOnlineFeedback::FACTION_COUNT; ++i)
	{
		AsciiString name;
		name.format("FeedbackDialog.wnd:ButtonFaction%d", i);
		d.factions[i] = control(name.str());
		complete = complete && d.factions[i] != nullptr;
	}
	if (!complete)
	{
		layout->destroyWindows();
		deleteInstance(layout);
		return;
	}
	d.report = readContext(afterMatch);
	s_dialog = std::move(d);

	GadgetStaticTextSetText(s_dialog.title, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackTitle", L"Send feedback"));
	GadgetStaticTextSetText(s_dialog.categoryLabel, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackCategory", L"Category"));
	GadgetStaticTextSetText(s_dialog.factionLabel, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackFaction", L"Faction"));
	GadgetStaticTextSetText(s_dialog.descriptionLabel, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackDescription", L"Description"));
	GadgetButtonSetText(s_dialog.categories[GenOnlineFeedback::CATEGORY_BUG], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackBug", L"Bug"));
	GadgetButtonSetText(s_dialog.categories[GenOnlineFeedback::CATEGORY_BALANCE], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackBalance", L"Balance"));
	GadgetButtonSetText(s_dialog.categories[GenOnlineFeedback::CATEGORY_FEATURE], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackFeature", L"Feature"));
	GadgetButtonSetText(s_dialog.categories[GenOnlineFeedback::CATEGORY_FEEDBACK], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackOther", L"Feedback"));
	GadgetButtonSetText(s_dialog.factions[GenOnlineFeedback::FACTION_USA], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackUSA", L"USA"));
	GadgetButtonSetText(s_dialog.factions[GenOnlineFeedback::FACTION_CHINA], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackChina", L"China"));
	GadgetButtonSetText(s_dialog.factions[GenOnlineFeedback::FACTION_GLA], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackGLA", L"GLA"));
	GadgetButtonSetText(s_dialog.factions[GenOnlineFeedback::FACTION_NONE], TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackAnyFaction", L"Not specific"));
	s_descriptionHint = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackHint", L"What happened, and what did you expect?");
	s_dialog.description->winSetDrawFunc(drawDescription);
	GadgetButtonSetText(s_dialog.send, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOFeedbackSend", L"Send report"));
	GadgetButtonSetText(s_dialog.cancel, TheGameText->fetch("GUI:Cancel"));
	showChoices();
	setMessage(UnicodeString::TheEmptyString);

	s_dialog.root->winSetSystemFunc(dialogSystem);
	s_dialog.root->winSetInputFunc(dialogInput);
	layout->hide(FALSE);
	layout->bringForward();
	s_dialog.root->winBringToTop();
	TheWindowManager->winSetModal(s_dialog.root);
	TheWindowManager->winSetFocus(s_dialog.description);
}

namespace
{
// The Esc menu flashes its buttons in and out through the transition groups of its layout, the feedback button with Options.
void animateLikeOptions(const AsciiString &name, const AsciiString &optionsName)
{
	if (TheTransitionHandler == nullptr)
	{
		return;
	}
	const char *group = optionsName.startsWithNoCase("QuitNoSave.wnd:") ? "QuitNoSave" : optionsName.startsWithNoCase("QuitMenu.wnd:") ? "QuitFull" : nullptr;
	if (group == nullptr)
	{
		return;
	}
	AsciiString back(group);
	back.concat("Back");
	TheTransitionHandler->addWindowLike(group, name, optionsName);
	TheTransitionHandler->addWindowLike(back, name, optionsName);
}
}

void GenOnlineShowEscMenuFeedbackButton(GameWindow *optionsButton)
{
	GameWindow *parent = optionsButton != nullptr ? optionsButton->winGetParent() : nullptr;
	if (parent == nullptr || TheWindowManager == nullptr)
	{
		return;
	}
	const AsciiString &optionsName = optionsButton->winGetInstanceData()->m_decoratedNameString;
	const Int colon = optionsName.find(':') != nullptr ? (Int)(optionsName.find(':') - optionsName.str()) : -1;
	AsciiString name = colon >= 0 ? AsciiString(optionsName.str(), colon) : AsciiString("EscMenu");
	name.concat(ESC_MENU_BUTTON_SUFFIX);
	const NameKeyType id = TheNameKeyGenerator->nameToKey(name);
	GameWindow *button = TheWindowManager->winGetWindowFromId(parent, id);
	const Bool available = GenOnlineFeedbackAvailable();
	if (button != nullptr)
	{
		button->winHide(!available);
		animateLikeOptions(name, optionsName);
		return;
	}
	if (!available)
	{
		return;
	}

	Int x, y, width, height;
	optionsButton->winGetPosition(&x, &y);
	optionsButton->winGetSize(&width, &height);
	// The row pitch is the button height and the gap to the nearest button under Options.
	Int gap = -1;
	for (GameWindow *child = parent->winGetChild(); child != nullptr; child = child->winGetNext())
	{
		Int cx, cy;
		child->winGetPosition(&cx, &cy);
		if (child != optionsButton && cy >= y + height && (gap < 0 || cy - (y + height) < gap))
		{
			gap = cy - (y + height);
		}
	}
	const Int pitch = height + (gap >= 0 ? gap : 8);
	for (GameWindow *child = parent->winGetChild(); child != nullptr; child = child->winGetNext())
	{
		Int cx, cy;
		child->winGetPosition(&cx, &cy);
		if (child != optionsButton && cy >= y + height)
		{
			child->winSetPosition(cx, cy + pitch);
		}
	}
	Int parentWidth, parentHeight;
	parent->winGetSize(&parentWidth, &parentHeight);
	parent->winSetSize(parentWidth, parentHeight + pitch);

	cloneButton(optionsButton, name, x, y + pitch, width, height);
	animateLikeOptions(name, optionsName);
}

Bool GenOnlineIsEscMenuFeedbackButton(GameWindow *control)
{
	return control != nullptr && endsWith(control->winGetInstanceData()->m_decoratedNameString, ESC_MENU_BUTTON_SUFFIX);
}

namespace
{
const char *const SCORE_SCREEN_ROW[] = { "ScoreScreen.wnd:ButtonSaveReplay", "ScoreScreen.wnd:ButtonBuddy", "ScoreScreen.wnd:ButtonContinue" };
const char *const SCORE_SCREEN_FEEDBACK = "ScoreScreen.wnd:ButtonFeedback";
const Int SCORE_SCREEN_ROW_COUNT = (sizeof(SCORE_SCREEN_ROW) / sizeof(SCORE_SCREEN_ROW[0])) + 2;

// The bottom row of the shown score screen: its buttons from left to right with the feedback button before OK, the place the
// layout gave each retail button, and which buttons showed when it was last laid out.
struct ScoreScreenRow
{
	GameWindow *ok = nullptr;
	GameWindow *buttons[SCORE_SCREEN_ROW_COUNT] = {};
	Int slotX[SCORE_SCREEN_ROW_COUNT] = {};
	Int slotWidth[SCORE_SCREEN_ROW_COUNT] = {};
	Int y = 0;
	Int height = 0;
	Int gap = 0;
	UnsignedInt shown = 0xFFFFFFFF;
};

ScoreScreenRow s_scoreRow;

void placeButton(GameWindow *button, Int x, Int width)
{
	button->winSetPosition(x, s_scoreRow.y);
	button->winSetSize(width, s_scoreRow.height);
}

}

void GenOnlineUpdateScoreScreenFeedbackButton(GameWindow *okButton)
{
	GameWindow *parent = okButton != nullptr ? okButton->winGetParent() : nullptr;
	if (parent == nullptr || TheWindowManager == nullptr)
	{
		return;
	}
	const Int feedbackIndex = SCORE_SCREEN_ROW_COUNT - 2;
	const Int okIndex = SCORE_SCREEN_ROW_COUNT - 1;
	if (s_scoreRow.ok != okButton)
	{
		if (!GenOnlineFeedbackAvailable())
		{
			return;
		}
		ScoreScreenRow row;
		row.ok = okButton;
		Int okX, okWidth;
		okButton->winGetPosition(&okX, &row.y);
		okButton->winGetSize(&okWidth, &row.height);
		row.buttons[okIndex] = okButton;
		row.slotX[okIndex] = okX;
		row.slotWidth[okIndex] = okWidth;
		Int previousRight = -1;
		for (Int i = 0; i < feedbackIndex; ++i)
		{
			GameWindow *button = TheWindowManager->winGetWindowFromId(parent, TheNameKeyGenerator->nameToKey(SCORE_SCREEN_ROW[i]));
			row.buttons[i] = button;
			if (button == nullptr)
			{
				continue;
			}
			Int unusedY, unusedHeight;
			button->winGetPosition(&row.slotX[i], &unusedY);
			button->winGetSize(&row.slotWidth[i], &unusedHeight);
			// The gap of the layout between two neighbouring buttons of the row.
			if (previousRight >= 0 && row.slotX[i] > previousRight && row.gap == 0)
			{
				row.gap = row.slotX[i] - previousRight;
			}
			previousRight = row.slotX[i] + row.slotWidth[i];
		}
		if (row.gap == 0)
		{
			row.gap = 6;
		}
		row.buttons[feedbackIndex] = cloneButton(okButton, AsciiString(SCORE_SCREEN_FEEDBACK), okX, row.y, okWidth, row.height);
		if (row.buttons[feedbackIndex] == nullptr)
		{
			return;
		}
		s_scoreRow = row;
	}

	GameWindow *feedback = s_scoreRow.buttons[feedbackIndex];
	feedback->winHide(!GenOnlineFeedbackAvailable());
	UnsignedInt shown = 0;
	for (Int i = 0; i < SCORE_SCREEN_ROW_COUNT; ++i)
	{
		if (s_scoreRow.buttons[i] != nullptr && !s_scoreRow.buttons[i]->winIsHidden())
		{
			shown |= 1u << i;
		}
	}
	if (shown == s_scoreRow.shown)
	{
		return;
	}
	s_scoreRow.shown = shown;

	// The retail buttons keep the places of the layout.
	for (Int i = 0; i < SCORE_SCREEN_ROW_COUNT; ++i)
	{
		if (i != feedbackIndex && s_scoreRow.buttons[i] != nullptr)
		{
			placeButton(s_scoreRow.buttons[i], s_scoreRow.slotX[i], s_scoreRow.slotWidth[i]);
		}
	}
	if ((shown & (1u << feedbackIndex)) == 0)
	{
		return;
	}
	// The feedback button takes the place of a hidden retail button, the one nearest to OK first.
	for (Int i = feedbackIndex - 1; i >= 0; --i)
	{
		if (s_scoreRow.buttons[i] != nullptr && (shown & (1u << i)) == 0)
		{
			placeButton(feedback, s_scoreRow.slotX[i], s_scoreRow.slotWidth[i]);
			return;
		}
	}
	// With every retail button shown, the buttons share the row in equal parts.
	Int left = s_scoreRow.slotX[okIndex];
	for (Int i = 0; i < feedbackIndex; ++i)
	{
		if (s_scoreRow.buttons[i] != nullptr)
		{
			left = (std::min)(left, s_scoreRow.slotX[i]);
		}
	}
	const Int right = s_scoreRow.slotX[okIndex] + s_scoreRow.slotWidth[okIndex];
	Int count = 0;
	for (Int i = 0; i < SCORE_SCREEN_ROW_COUNT; ++i)
	{
		count += (shown & (1u << i)) != 0 ? 1 : 0;
	}
	const Int width = (right - left - s_scoreRow.gap * (count - 1)) / count;
	Int slot = 0;
	for (Int i = 0; i < SCORE_SCREEN_ROW_COUNT; ++i)
	{
		if ((shown & (1u << i)) == 0)
		{
			continue;
		}
		// The last button ends on the right edge of the row, so the rounding of the widths stays inside it.
		const Int x = left + slot * (width + s_scoreRow.gap);
		placeButton(s_scoreRow.buttons[i], x, slot == count - 1 ? right - x : width);
		++slot;
	}
}

void GenOnlineForgetScoreScreenFeedbackButton()
{
	s_scoreRow = ScoreScreenRow();
}

Bool GenOnlineIsScoreScreenFeedbackButton(GameWindow *control)
{
	return control != nullptr && control->winGetInstanceData()->m_decoratedNameString.compare(SCORE_SCREEN_FEEDBACK) == 0;
}

void GenOnlineUpdateMenuFeedbackButton(GameWindow *first, GameWindow *last, Int slot, Int slots)
{
	GameWindow *parent = last != nullptr ? last->winGetParent() : nullptr;
	if (first == nullptr || parent == nullptr || slots <= 0 || TheWindowManager == nullptr)
	{
		return;
	}
	const AsciiString &lastName = last->winGetInstanceData()->m_decoratedNameString;
	const char *colon = lastName.find(':');
	AsciiString name = colon != nullptr ? AsciiString(lastName.str(), (Int)(colon - lastName.str())) : AsciiString("Menu");
	name.concat(ESC_MENU_BUTTON_SUFFIX);
	GameWindow *button = TheWindowManager->winGetWindowFromId(parent, TheNameKeyGenerator->nameToKey(name));
	const Bool available = GenOnlineFeedbackAvailable();
	if (button != nullptr)
	{
		button->winHide(!available);
		return;
	}
	if (!available)
	{
		return;
	}
	Int firstX, firstY, lastX, lastY, width, height;
	first->winGetPosition(&firstX, &firstY);
	last->winGetPosition(&lastX, &lastY);
	last->winGetSize(&width, &height);
	cloneButton(last, name, firstX + (lastX - firstX) * slot / slots, lastY, width, height);
}

Bool GenOnlineIsMenuFeedbackButton(GameWindow *control)
{
	return GenOnlineIsEscMenuFeedbackButton(control);
}
