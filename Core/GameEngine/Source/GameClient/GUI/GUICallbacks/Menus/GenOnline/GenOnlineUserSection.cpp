#include "PreRTS.h"

#include "GameClient/GenOnlineMiniProfile.h"
#include "GameClient/GenOnlineUIKit.h"
#include "GameClient/GenOnlineUserSection.h"
#include "GameClient/GenOnlineChatWrap.h"
#include "GameClient/GenOnlineDockChat.h"

#include "Common/GOUIColors.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeBadges.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GenOnlineMenus.h"
#include "GameClient/HeaderTemplate.h"
#include "GameClient/Image.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MessageBox.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineAuth.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"
#include "GameNetwork/GenOnline/GenOnlineOpenWindows.h"
#include "GameNetwork/GenOnline/GenOnlineSocialInterface.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <vector>
#include "GameNetwork/GenOnline/Realtime/RealtimeStaffActions.h"

namespace
{

// 800x600 layout units, right aligned to the content frame and sitting on the bottom ruler strip.
constexpr Int SECTION_RIGHT = 759;
constexpr Int SECTION_BOTTOM = 592;
constexpr Int SECTION_MAX_WIDTH = 190;
constexpr Int SECTION_HEIGHT = 28;
constexpr Int CHAT_RESERVE_WIDTH = 300;
constexpr Int SECTION_PADDING = 8;
constexpr Int SECTION_GAP = 6;
constexpr Int MARKER_PADDING = 3;
constexpr Int COMMUNICATOR_GAP = 4;
constexpr Int PEERS_REFRESH_MS = 500;

constexpr Int PANEL_MIN_WIDTH = 120;
constexpr Int PANEL_PADDING = 8;
constexpr Int PANEL_ROW = 16;
constexpr Int PANEL_BUTTON_HEIGHT = 20;
constexpr Int PANEL_PERSONA = 36;
constexpr Int PANEL_STATS = 26;
constexpr Int PANEL_EDIT_ICON = 14;
constexpr Int PANEL_BUTTONS = 3;
constexpr Int NAME_MIN_LENGTH = 3;
constexpr Int NAME_MAX_LENGTH = 16;

constexpr Int TAB_WIDTH = 100;
constexpr Int OVERFLOW_WIDTH = 40;
constexpr Int OVERFLOW_LIST_WIDTH = 150;
constexpr Int OVERFLOW_ROW = 18;
constexpr Int OVERFLOW_MAX_ROWS = 8;
constexpr int64_t OVERFLOW_TAB = -1;
constexpr Int CHAT_WIDTH = 300;
constexpr Int CHAT_HEIGHT = 330;
constexpr Int CHAT_TITLE = 22;
constexpr Int CHAT_ENTRY = 24;
constexpr Int CHAT_PAD = 4;
constexpr Int CHAT_LINES = 500;

enum PanelAction
{
	ACTION_EDIT_NAME,
	ACTION_PROFILE,
	ACTION_OPTIONS,
	ACTION_SIGN_OUT,
	ACTION_STATUS,
	ACTION_STATUS_MENU
};

struct StatusSpec
{
	const char *value;
	const char *key;
	const WideChar *text;
};

const StatusSpec STATUSES[] = {
	{ "online", "GUI:GOPresenceOnline", L"Online" },
	{ "idle", "GUI:GOPresenceAway", L"Away" },
	{ "do_not_disturb", "GUI:GOPresenceDoNotDisturb", L"Do not disturb" },
	{ "invisible", "GUI:GOPresenceInvisible", L"Invisible" },
};
constexpr Int STATUS_COUNT = 4;

struct PanelHit
{
	Int left, top, right, bottom;
	PanelAction action;
	int64_t userID;
};

GameWindow *s_window = nullptr;
GameWindow *s_communicator = nullptr;
GameWindow *s_catcher = nullptr;
GameWindow *s_panel = nullptr;
GameWindow *s_nameEntry = nullptr;
GameWindow *s_statusPopup = nullptr;
GameWindow *s_statusCatcher = nullptr;
GameWindow *s_tabs = nullptr;
GameWindow *s_chat = nullptr;
GameWindow *s_chatLog = nullptr;
GameWindow *s_chatEntry = nullptr;
GameWindow *s_overflow = nullptr;
GameWindow *s_overflowCatcher = nullptr;
int64_t s_chatPeer = -1;
DisplayString *s_name = nullptr;
DisplayString *s_marker = nullptr;
DisplayString *s_textRegular = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;
DisplayString *s_nameErrorText = nullptr;
Bool s_hovered = FALSE;
Bool s_communicatorHovered = FALSE;
Int s_notifications = -1;
Int s_unreadConversations = 0;
Int s_pendingRequests = 0;
Int s_sectionLeft = 0;
Int s_sectionRight = 0;
Int s_sectionBottom = 0;
Int s_pillRight = 0;
Int s_communicatorLeft = 0;
std::wstring s_displayName;
std::string s_localStatus;
UnicodeString s_nameError;
std::vector<PanelHit> s_hits;
std::vector<PanelHit> s_popupHits;
PanelHit s_pillBadgeHit = {};
Int s_popupLeft = 0;
Int s_popupBottom = 0;

struct ConversationLine
{
	UnicodeString text;
	Color color = 0;
	uint32_t key = 0;
	// The lobby of an invite line, 0 for every other line.
	int64_t inviteLobbyID = 0;
};

// One private conversation of the dock. The lines mirror the cache of the social interface, the tab count is the lines that came in while the window was closed.
struct Conversation
{
	int64_t peer = -1;
	UnicodeString name;
	UnicodeString status;
	std::string presence = "offline";
	std::deque<ConversationLine> lines;
	Int unread = 0;
};

struct TabRect
{
	int64_t peer;
	Int left, top, right, bottom;
};

std::vector<Conversation> s_conversations;
std::vector<TabRect> s_tabRects;
std::vector<TabRect> s_overflowHits;
PanelHit s_closeHit = {};
PanelHit s_endHit = {};
PanelHit s_profileHit = {};
Int s_visibleTabs = 0;
std::chrono::steady_clock::time_point s_lastRefresh;

void resetConversations();
void refreshConversationPeers();
void closeChat();
void closeOverflow();
void onDockMessage(int64_t peer, uint32_t key, UnicodeString text);
void onDockReloaded(int64_t peer);
void addUnreadConversationTabs();
void onDockLineRemoved(int64_t peer, uint32_t key);

Int scaleX(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getWidth(), 800);
}

Int scaleY(Int units)
{
	return GameWindowManager::winScaleRounded(units, TheDisplay->getHeight(), 600);
}

DisplayString *newString(const char *headerTemplate)
{
	DisplayString *string = TheDisplayStringManager->newDisplayString();
	GameFont *font = TheHeaderTemplateManager->getFontFromTemplate(headerTemplate);
	if (font != nullptr)
	{
		string->setFont(font);
	}
	string->setWordWrap(0);
	return string;
}

void freeString(DisplayString *&string)
{
	if (string != nullptr)
	{
		TheDisplayStringManager->freeDisplayString(string);
		string = nullptr;
	}
}

void refresh()
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	const std::wstring name = (auth != nullptr && auth->HasDisplayName()) ? auth->GetDisplayNameW() : std::wstring();
	// The badge counts what still waits for the player, so it clears once the requests are answered and the conversations read.
	s_unreadConversations = (social != nullptr) ? social->GetNumUnreadConversations() : 0;
	s_pendingRequests = (social != nullptr) ? (Int)social->GetCachedRequestsList().size() : 0;
	const Int notifications = s_unreadConversations + s_pendingRequests;

	const auto now = std::chrono::steady_clock::now();
	if (social != nullptr && now - s_lastRefresh >= std::chrono::milliseconds(PEERS_REFRESH_MS))
	{
		refreshConversationPeers();
		s_lastRefresh = now;
	}

	const std::string &localStatus = GenOnlineServicesManager::Settings.Social_PresenceStatus();
	if (name == s_displayName && notifications == s_notifications && localStatus == s_localStatus)
	{
		return;
	}

	// Signing out ends every conversation tab.
	if (name.empty() && !s_displayName.empty())
	{
		resetConversations();
	}
	const Bool signedIn = s_displayName.empty() && !name.empty();
	s_displayName = name;
	if (signedIn)
	{
		addUnreadConversationTabs();
	}
	s_notifications = notifications;
	s_localStatus = localStatus;
	s_name->setText(UnicodeString(name.c_str()));
	UnicodeString marker;
	marker.format(notifications > 9 ? L"9+" : L"%d", notifications);
	s_marker->setText(marker);
}

void closeStatusPopup()
{
	if (s_statusPopup != nullptr)
	{
		TheWindowManager->winDestroy(s_statusPopup);
		s_statusPopup = nullptr;
	}
	if (s_statusCatcher != nullptr)
	{
		TheWindowManager->winDestroy(s_statusCatcher);
		s_statusCatcher = nullptr;
	}
	s_popupHits.clear();
}

void closeDropdown()
{
	closeStatusPopup();
	if (s_panel != nullptr)
	{
		TheWindowManager->winDestroy(s_panel);
		s_panel = nullptr;
	}
	s_nameEntry = nullptr;
	if (s_catcher != nullptr)
	{
		TheWindowManager->winDestroy(s_catcher);
		s_catcher = nullptr;
	}
	s_hits.clear();
}

void signOutConfirmed()
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (auth != nullptr)
	{
		// The teardown waits for the logout, because it cancels the requests that end the session.
		auth->LogoutOfMyAccount([]()
			{
				if (GenOnlineServicesManager::GetInstance() != nullptr)
				{
					GenOnlineServicesManager::GetInstance()->SetPendingFullTeardown(EGOTearDownReason::USER_LOGOUT);
				}
			});
	}
}

void closeNameEntry()
{
	if (s_nameEntry != nullptr)
	{
		TheWindowManager->winDestroy(s_nameEntry);
		s_nameEntry = nullptr;
	}
}

void openNameEntry()
{
	if (s_panel == nullptr || s_nameEntry != nullptr)
	{
		return;
	}
	s_nameError.clear();
	GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOLabelRegular");
	WinInstanceData instance;
	instance.init();
	instance.m_style = GWS_ENTRY_FIELD;
	EntryData entryData;
	memset(&entryData, 0, sizeof(entryData));
	entryData.maxTextLen = NAME_MAX_LENGTH;
	// drawPanel places the field over the name on every frame.
	s_nameEntry = TheWindowManager->gogoGadgetTextEntry(s_panel, WIN_STATUS_ENABLED | WIN_STATUS_IMAGE, 0, 0, scaleX(100), scaleY(PANEL_ROW), &instance, &entryData, font, FALSE);
	if (s_nameEntry == nullptr)
	{
		return;
	}
	if (font != nullptr)
	{
		GadgetTextEntrySetFont(s_nameEntry, font);
	}
	const Color white = GameMakeColor(255, 255, 255, 255);
	const Color black = GameMakeColor(0, 0, 0, 255);
	GenOnlineSetKitTextEntryArt(s_nameEntry);
	s_nameEntry->winSetEnabledTextColors(white, black);
	s_nameEntry->winSetHiliteTextColors(white, black);
	s_nameEntry->winSetDisabledTextColors(white, black);
	GadgetTextEntrySetText(s_nameEntry, UnicodeString(s_displayName.c_str()));
	TheWindowManager->winSetFocus(s_nameEntry);
}

// The service checks the name, so the client only applies the length rule of the /name command before it sends.
void submitName()
{
	if (s_nameEntry == nullptr)
	{
		return;
	}
	UnicodeString name = GadgetTextEntryGetText(s_nameEntry);
	name.trim();
	if (name.str() == s_displayName)
	{
		closeNameEntry();
		return;
	}
	if (name.getLength() < NAME_MIN_LENGTH || name.getLength() > NAME_MAX_LENGTH)
	{
		s_nameError = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GONameLength", L"Your new name must be between 3 and 16 characters.");
		return;
	}
	std::shared_ptr<WebSocket> socket = GenOnlineServicesManager::GetWebSocket();
	if (socket == nullptr)
	{
		s_nameError = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GONotConnected", L"Not connected to Generals Online.");
		return;
	}
	s_nameError.clear();
	socket->SendData_ChangeName(name, [](std::wstring failure) { s_nameError = UnicodeString(failure.c_str()); });
	closeNameEntry();
}

WindowMsgHandledType systemPanel(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	if (msg == GEM_EDIT_DONE && s_nameEntry != nullptr && reinterpret_cast<GameWindow *>(mData1) == s_nameEntry)
	{
		submitName();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

void openStatusPopup(const PanelHit &badge);

void runAction(const PanelHit &hit)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	switch (hit.action)
	{
	case ACTION_STATUS:
		if (social != nullptr)
		{
			social->SetLocalPresenceStatus(STATUSES[hit.userID].value);
		}
		return;
	case ACTION_STATUS_MENU:
		openStatusPopup(hit);
		return;
	case ACTION_EDIT_NAME:
		if (s_nameEntry != nullptr)
		{
			closeNameEntry();
		}
		else
		{
			openNameEntry();
		}
		return;
	case ACTION_PROFILE:
	{
		GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
		closeDropdown();
		if (auth != nullptr)
		{
			GenOnlineSetLookAtPlayer(auth->GetUserID(), UnicodeString(auth->GetDisplayNameW().c_str()));
			GameSpyOpenOverlay(GSOVERLAY_PLAYERINFO);
		}
		return;
	}
	case ACTION_OPTIONS:
		closeDropdown();
		GameSpyOpenOverlay(GSOVERLAY_OPTIONS);
		return;
	case ACTION_SIGN_OUT:
		closeDropdown();
		MessageBoxYesNo(UnicodeString(L"Log Out"), UnicodeString(L"Are you sure you want to log out?"), signOutConfirmed, nullptr);
		return;
	}
}

Bool inside(const PanelHit &hit, Int x, Int y)
{
	return x >= hit.left && x < hit.right && y >= hit.top && y < hit.bottom;
}

Int textWidth(DisplayString *string, const UnicodeString &text)
{
	Int width, height;
	string->setText(text);
	string->getSize(&width, &height);
	return width;
}

Int textHeight(DisplayString *string)
{
	Int width, height;
	string->getSize(&width, &height);
	return height;
}

void drawText(DisplayString *string, const UnicodeString &text, Int x, Int y, Int limit, Color color)
{
	Int width, height;
	string->setText(text);
	string->getSize(&width, &height);
	IRegion2D clip;
	clip.lo.x = x;
	clip.lo.y = y - height;
	clip.hi.x = limit;
	clip.hi.y = y + 2 * height;
	string->setClipRegion(&clip);
	string->draw(x, y, color, GameMakeColor(0, 0, 0, 255));
}

Color statusColor(const std::string &status)
{
	if (status == "idle")
	{
		return GameMakeColor(255, 176, 32, 255);
	}
	if (status == "do_not_disturb")
	{
		return GameMakeColor(255, 74, 74, 255);
	}
	if (status == "invisible")
	{
		return GameMakeColor(140, 148, 170, 255);
	}
	if (status == "offline")
	{
		return GameMakeColor(93, 99, 130, 255);
	}
	return GameMakeColor(56, 224, 122, 255);
}

// The invisible and offline statuses are a ring so the dot never reads as a checkbox.
void drawStatusDot(const std::string &status, Int x, Int y, Int size)
{
	const Bool ring = status == "invisible" || status == "offline";
	const Image *image = TheMappedImageCollection->findImageByName(ring ? "GODotRing" : "GODotDisc");
	if (image != nullptr)
	{
		TheDisplay->drawImage(image, x, y, x + size, y + size, statusColor(status));
	}
}

// The dot sits on the bottom right corner of an image inside a dark ring, and the returned rectangle is what a click can hit.
PanelHit drawStatusBadge(const std::string &status, Int imageRight, Int imageBottom, Int size)
{
	const Int ring = (std::max)(1, size / 5);
	PanelHit hit = {};
	hit.action = ACTION_STATUS_MENU;
	hit.left = imageRight - size - ring;
	hit.top = imageBottom - size - ring;
	hit.right = imageRight + ring;
	hit.bottom = imageBottom + ring;
	if (const Image *disc = TheMappedImageCollection->findImageByName("GODotDisc"))
	{
		TheDisplay->drawImage(disc, hit.left, hit.top, hit.right, hit.bottom, GameMakeColor(5, 7, 15, 255));
	}
	drawStatusDot(status, imageRight - size, imageBottom - size, size);
	return hit;
}

void drawButton(const PanelHit &hit, const UnicodeString &text, Int mouseX, Int mouseY)
{
	UnicodeString label;
	for (Int i = 0; i < text.getLength(); ++i)
	{
		label.concat((WideChar)towupper(text.getCharAt(i)));
	}
	const Bool hot = inside(hit, mouseX, mouseY);
	GenOnlineDrawKitButton(hit.left, hit.top, hit.right - hit.left, hit.bottom - hit.top, hot);
	const Int width = textWidth(s_textSmall, label);
	const Int height = textHeight(s_textSmall);
	drawText(s_textSmall, label, hit.left + (hit.right - hit.left - width) / 2, hit.top + (hit.bottom - hit.top - height) / 2, hit.right, GenOnlineKitTextColor(hot));
}

// The local stats come from the cache the welcome screen and the stats requests fill.
Bool localStats(PSPlayerStats &stats)
{
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	return auth != nullptr && pStats != nullptr && pStats->getPlayerStatsFromCache(auth->GetUserID(), &stats) && stats.id != 0;
}

void drawStatusPopup(GameWindow *window, WinInstanceData *)
{
	if (s_textRegular == nullptr)
	{
		return;
	}
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	const Int padding = scaleX(PANEL_PADDING);
	const Int row = scaleY(PANEL_ROW);
	const Int dot = scaleY(7);
	const Int regularHeight = textHeight(s_textRegular);
	Int widest = 0;
	for (Int i = 0; i < STATUS_COUNT; ++i)
	{
		widest = (std::max)(widest, textWidth(s_textRegular, TheGameText->FETCH_OR_SUBSTITUTE(STATUSES[i].key, STATUSES[i].text)));
	}
	const Int width = 2 * padding + dot + scaleX(6) + widest;
	const Int height = STATUS_COUNT * row + 2 * scaleY(3);
	const Int left = (std::max<Int>)(0, (std::min<Int>)(s_popupLeft, (Int)TheDisplay->getWidth() - width));
	const Int top = (std::max<Int>)(0, s_popupBottom - height);
	window->winSetPosition(left, top);
	window->winSetSize(width, height);

	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 242), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(line, left, top, width, height);

	s_popupHits.clear();
	Int y = top + scaleY(3);
	for (Int i = 0; i < STATUS_COUNT; ++i)
	{
		PanelHit hit = {};
		hit.left = left + scaleX(2);
		hit.right = left + width - scaleX(2);
		hit.top = y;
		hit.bottom = y + row;
		hit.action = ACTION_STATUS;
		hit.userID = i;
		s_popupHits.push_back(hit);
		const Bool current = s_localStatus == STATUSES[i].value;
		const Bool hot = inside(hit, mouse->pos.x, mouse->pos.y);
		if (current || hot)
		{
			GenOnlineDrawKitRow(hit.left, hit.top, hit.right, hit.bottom, hot);
		}
		drawStatusDot(STATUSES[i].value, left + padding, y + (row - dot) / 2, dot);
		drawText(s_textRegular, TheGameText->FETCH_OR_SUBSTITUTE(STATUSES[i].key, STATUSES[i].text), left + padding + dot + scaleX(6), y + (row - regularHeight) / 2, left + width - padding, GenOnlineKitTextColor(hot));
		y += row;
	}
}

WindowMsgHandledType inputStatusPopup(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_CHAR:
		if (mData1 == KEY_ESC)
		{
			if (BitIsSet(mData2, KEY_STATE_UP))
			{
				closeStatusPopup();
			}
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	case GWM_LEFT_DOWN:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const PanelHit &hit : s_popupHits)
		{
			if (inside(hit, mouse->pos.x, mouse->pos.y))
			{
				GenOnlinePlayKitClick();
				break;
			}
		}
		return MSG_HANDLED;
	}
	case GWM_LEFT_UP:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const PanelHit &hit : s_popupHits)
		{
			if (inside(hit, mouse->pos.x, mouse->pos.y))
			{
				const PanelHit chosen = hit;
				runAction(chosen);
				closeStatusPopup();
				break;
			}
		}
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

// A full screen window under the popup, a click anywhere else closes only the popup.
WindowMsgHandledType inputStatusCatcher(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	case GWM_RIGHT_UP:
		closeStatusPopup();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

// The popup opens above the badge and takes the keyboard focus so Esc reaches it.
void openStatusPopup(const PanelHit &badge)
{
	if (s_window == nullptr || s_statusPopup != nullptr)
	{
		return;
	}
	GameWindow *parent = s_window->winGetParent();
	s_popupLeft = badge.left;
	s_popupBottom = badge.top - scaleY(2);
	s_statusCatcher = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(), nullptr, nullptr);
	s_statusPopup = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED, 0, 0, scaleX(PANEL_MIN_WIDTH), scaleY(PANEL_ROW), nullptr, nullptr);
	if (s_statusCatcher != nullptr)
	{
		s_statusCatcher->winSetInputFunc(inputStatusCatcher);
	}
	if (s_statusPopup != nullptr)
	{
		s_statusPopup->winSetInputFunc(inputStatusPopup);
		s_statusPopup->winSetDrawFunc(drawStatusPopup);
		TheWindowManager->winSetFocus(s_statusPopup);
	}
}

void badgeTooltip(GameWindow *, WinInstanceData *, UnsignedInt)
{
	const MouseIO *mouse = TheMouse->getMouseStatus();
	Bool onBadge = inside(s_pillBadgeHit, mouse->pos.x, mouse->pos.y);
	for (const PanelHit &hit : s_hits)
	{
		onBadge = onBadge || (hit.action == ACTION_STATUS_MENU && inside(hit, mouse->pos.x, mouse->pos.y));
	}
	if (onBadge)
	{
		TheMouse->setCursorTooltip(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOChangeStatus", L"Change status"));
	}
}

void drawPanel(GameWindow *window, WinInstanceData *)
{
	if (s_textRegular == nullptr || s_textSmall == nullptr || s_textTiny == nullptr || s_nameErrorText == nullptr)
	{
		return;
	}

	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Color muted = GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
	const Color white = GameMakeColor(255, 255, 255, 255);
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	const Int padding = scaleX(PANEL_PADDING);
	const Int gap = scaleY(4);
	// The panel spans the dock under it, from the communicator button to the right edge of the name.
	const Int width = (std::max)(scaleX(PANEL_MIN_WIDTH), s_pillRight - s_communicatorLeft);
	const Int left = (std::max<Int>)(0, s_pillRight - width);
	const Int textLeft = left + padding;
	const Int textRight = left + width - padding;
	const Int persona = scaleY(PANEL_PERSONA);
	const Int buttonHeight = scaleY(PANEL_BUTTON_HEIGHT);

	// The error wraps inside the panel, so its height is known only after the text is set.
	Int errorHeight = 0;
	if (!s_nameError.isEmpty())
	{
		Int errorWidth;
		s_nameErrorText->setWordWrap(textRight - textLeft);
		s_nameErrorText->setText(s_nameError);
		s_nameErrorText->getSize(&errorWidth, &errorHeight);
		errorHeight += gap;
	}

	// The window grows with the error, so its height comes first.
	const Int height = padding + persona + errorHeight + gap + scaleY(PANEL_STATS) + gap + PANEL_BUTTONS * buttonHeight + (PANEL_BUTTONS - 1) * gap + padding;
	// The panel opens upwards from the pill and stays on screen.
	const Int top = (std::max<Int>)(0, s_sectionBottom - scaleY(SECTION_HEIGHT) - scaleY(2) - height);
	window->winSetPosition(left, top);
	window->winSetSize(width, height);

	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 242), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(line, left, top, width, height);

	s_hits.clear();
	const Int smallHeight = textHeight(s_textSmall);
	const Int regularHeight = textHeight(s_textRegular);
	PSPlayerStats stats;
	const Bool hasStats = localStats(stats);

	// The header shows the persona of the welcome screen, the name with its edit icon and the rank.
	Int y = top + padding;
	GenOnlineDrawPersona(hasStats ? &stats : nullptr, textLeft, y, persona);
	s_hits.push_back(drawStatusBadge(s_localStatus, textLeft + persona, y + persona, scaleY(9)));
	const Int nameLeft = textLeft + persona + scaleX(8);
	const Int half = persona / 2;
	const Int iconSize = scaleY(PANEL_EDIT_ICON);
	const UnicodeString name(s_displayName.c_str());
	PanelHit edit;
	edit.action = ACTION_EDIT_NAME;
	edit.userID = 0;
	edit.top = y + (half - iconSize) / 2;
	edit.bottom = edit.top + iconSize;
	if (s_nameEntry != nullptr)
	{
		edit.right = textRight;
		edit.left = edit.right - iconSize;
		s_nameEntry->winSetPosition(nameLeft - left, y - top);
		s_nameEntry->winSetSize(edit.left - scaleX(4) - nameLeft, half);
	}
	else
	{
		GenOnlineAuthInterface *self = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
		const UnicodeString tag = GenOnlineTagText(self != nullptr ? self->GetUserID() : -1);
		const Int nameRight = (std::min)(nameLeft + textWidth(s_textRegular, name) + textWidth(s_textRegular, tag), textRight - iconSize - scaleX(4));
		drawText(s_textRegular, name, nameLeft, y + (half - regularHeight) / 2, nameRight, white);
		if (!tag.isEmpty())
		{
			drawText(s_textRegular, tag, nameLeft + textWidth(s_textRegular, name), y + (half - regularHeight) / 2, nameRight, muted);
		}
		edit.left = nameRight + scaleX(4);
		edit.right = edit.left + iconSize;
	}
	s_hits.push_back(edit);
	const Bool editHot = inside(edit, mouse->pos.x, mouse->pos.y);
	const Image *editImage = TheMappedImageCollection->findImageByName(editHot || s_nameEntry != nullptr ? "GOEditLobbyHilite" : "GOEditLobbyEnabled");
	if (editImage != nullptr)
	{
		TheWindowManager->winDrawImage(editImage, edit.left, edit.top, edit.right, edit.bottom);
	}
	if (hasStats)
	{
		const Image *rankImage;
		const Image *generalImage;
		UnicodeString rankName;
		GenOnlineGetPersona(stats, &rankImage, &generalImage, &rankName);
		drawText(s_textSmall, rankName, nameLeft, y + half + (half - smallHeight) / 2, textRight, muted);
	}
	{
		// The player sees the own user ID here and on the own persona, nobody else does without the inspect permission.
		GenOnlineAuthInterface *self = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
		if (self != nullptr && self->GetUserID() > 0)
		{
			UnicodeString id;
			id.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUserIDShort", L"GenID %lld"), static_cast<long long>(self->GetUserID()));
			const Int idWidth = textWidth(s_textSmall, id);
			drawText(s_textSmall, id, textRight - idWidth, y + half + (half - smallHeight) / 2, textRight, muted);
		}
	}
	y += persona;
	if (errorHeight > 0)
	{
		y += gap;
		s_nameErrorText->draw(textLeft, y, GOUIColor(GOUICOLOR_ERROR, GameMakeColor(255, 74, 74, 255)), GameMakeColor(0, 0, 0, 255));
		y += errorHeight - gap;
	}
	y += gap;
	y = GenOnlineDrawProfileStats(hasStats ? &stats : nullptr, s_textRegular, s_textTiny, left, y, left + width);
	y += gap;

	struct ButtonSpec
	{
		PanelAction action;
		const char *key;
		const WideChar *text;
	};
	const ButtonSpec specs[PANEL_BUTTONS] = {
		{ ACTION_PROFILE, "GUI:GOUserMyPersona", L"My persona" },
		{ ACTION_OPTIONS, "GUI:Options", L"Options" },
		{ ACTION_SIGN_OUT, "GUI:GOUserSignOut", L"Sign out" },
	};
	// The buttons stack at full width, so the panel stays about as wide as the dock under it.
	for (Int i = 0; i < PANEL_BUTTONS; ++i)
	{
		PanelHit hit;
		hit.left = textLeft;
		hit.right = textRight;
		hit.top = y + i * (buttonHeight + gap);
		hit.bottom = hit.top + buttonHeight;
		hit.action = specs[i].action;
		hit.userID = 0;
		s_hits.push_back(hit);
		drawButton(hit, TheGameText->FETCH_OR_SUBSTITUTE(specs[i].key, specs[i].text), mouse->pos.x, mouse->pos.y);
	}
}

WindowMsgHandledType inputPanel(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const PanelHit &hit : s_hits)
		{
			if (inside(hit, mouse->pos.x, mouse->pos.y))
			{
				GenOnlinePlayKitClick();
				break;
			}
		}
		return MSG_HANDLED;
	}
	case GWM_LEFT_UP:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const PanelHit &hit : s_hits)
		{
			if (inside(hit, mouse->pos.x, mouse->pos.y))
			{
				const PanelHit chosen = hit;
				runAction(chosen);
				break;
			}
		}
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

// A full screen window under the panel, a click anywhere else closes the dropdown.
WindowMsgHandledType inputCatcher(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	case GWM_RIGHT_UP:
		closeDropdown();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

void openDropdown()
{
	if (s_window == nullptr || s_panel != nullptr)
	{
		return;
	}

	closeChat();
	closeOverflow();
	GameSpyCloseOverlay(GSOVERLAY_BUDDY);
	GameWindow *parent = s_window->winGetParent();
	s_catcher = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(), nullptr, nullptr);
	s_panel = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, scaleX(PANEL_MIN_WIDTH), scaleY(PANEL_ROW), systemPanel, nullptr);
	if (s_catcher != nullptr)
	{
		s_catcher->winSetInputFunc(inputCatcher);
	}
	if (s_panel != nullptr)
	{
		s_panel->winSetInputFunc(inputPanel);
		s_panel->winSetDrawFunc(drawPanel);
		s_panel->winSetTooltipFunc(badgeTooltip);
	}
	s_nameError.clear();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	GenOnlineStatsInterface *pStats = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (auth != nullptr && pStats != nullptr)
	{
		pStats->findPlayerStatsByID(auth->GetUserID(), [](bool, PSPlayerStats) {}, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);
	}
}

// The chevron is a little over half the dock height, so it reads as a hint next to the name.
Int chevronSize(Int height)
{
	return (height * 9 + 8) / 16;
}

Int arrowWidth(Int height)
{
	return chevronSize(height) + height / 4;
}

// The dropdown opens upwards, so the chevron points up and has no box of its own.
void drawArrow(Int left, Int top, Int height, Bool lit)
{
	const Int size = chevronSize(height);
	GenOnlineDrawDockIcon("GenOnlineDockChevronUp", lit, left + (arrowWidth(height) - size) / 2, top + (height - size) / 2, size);
}

Bool chatDockReady()
{
	return s_window != nullptr && !s_displayName.empty();
}

Conversation *findConversation(int64_t peer)
{
	for (Conversation &conversation : s_conversations)
	{
		if (conversation.peer == peer)
		{
			return &conversation;
		}
	}
	return nullptr;
}

void closeOverflow()
{
	if (s_overflow != nullptr)
	{
		TheWindowManager->winDestroy(s_overflow);
		s_overflow = nullptr;
	}
	if (s_overflowCatcher != nullptr)
	{
		TheWindowManager->winDestroy(s_overflowCatcher);
		s_overflowCatcher = nullptr;
	}
	s_overflowHits.clear();
}

void closeChat()
{
	if (s_chat != nullptr)
	{
		TheWindowManager->winDestroy(s_chat);
	}
	s_chat = nullptr;
	s_chatLog = nullptr;
	s_chatEntry = nullptr;
	s_chatPeer = -1;
}

void addLogLine(const ConversationLine &line)
{
	const Int row = GadgetListBoxAddEntryText(s_chatLog, GenOnlineBreakLongWords(s_chatLog, line.text), line.color, -1, -1);
	if (row >= 0 && line.key != 0)
	{
		GadgetListBoxSetItemData(s_chatLog, reinterpret_cast<void *>(static_cast<uintptr_t>(line.key)), row, 0);
	}
}

Bool isOwnLine(int64_t peer, uint32_t key)
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	GenOnlineAuthInterface *auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
	if (key == 0 || social == nullptr || auth == nullptr)
	{
		return FALSE;
	}
	const GenOnlineRealtime::ChatMessage *message = social->FindConversationMessage(peer, key);
	return message != nullptr && message->author.id == auth->GetUserID();
}

// Notes of the service are muted and messages take the text colour after the name span of GetChatLineText.
Color lineColor(int64_t peer, uint32_t key)
{
	if (key == 0)
	{
		return GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
	}
	return GOUIColor(GOUICOLOR_TEXT, GameMakeColor(255, 255, 255, 255));
}

void refreshPeer(Conversation &conversation)
{
	UnicodeString name;
	GenOnlineGetConversationPeer(conversation.peer, name, conversation.presence, conversation.status);
	if (!name.isEmpty())
	{
		conversation.name = name;
	}
	else if (conversation.name.isEmpty())
	{
		// A peer whose name is not known yet shows no account detail.
		conversation.name = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOUnknownPlayer", L"Player");
	}
}

void refreshConversationPeers()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	for (Conversation &conversation : s_conversations)
	{
		refreshPeer(conversation);
		// The communicator and the service also mark a conversation read, so the tab count follows them.
		if (social == nullptr || social->GetNumberUnreadChatMessagesForUser(conversation.peer) == 0)
		{
			conversation.unread = 0;
		}
	}
}

void resetConversations()
{
	closeChat();
	closeOverflow();
	s_conversations.clear();
}

// The lines of a conversation come from the cache of the social interface, the same one the communicator shows.
void loadLines(Conversation &conversation)
{
	conversation.lines.clear();
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr)
	{
		return;
	}
	for (const GenOnlineRealtime::DirectChatLine &line : social->GetChatMessagesForUser(conversation.peer))
	{
		ConversationLine entry;
		entry.text = GenOnlineSocialInterface::GetChatLineText(line);
		entry.key = line.key;
		entry.color = lineColor(conversation.peer, line.key);
		entry.inviteLobbyID = line.inviteLobbyID;
		if (line.inviteLobbyID != 0)
		{
			entry.text = UnicodeString(line.note.c_str());
			entry.color = GenOnlineKitTextColor(TRUE);
		}
		conversation.lines.push_back(entry);
		if (static_cast<Int>(conversation.lines.size()) > CHAT_LINES)
		{
			conversation.lines.pop_front();
		}
	}
}

void fillLog(const Conversation &conversation)
{
	if (s_chatLog == nullptr)
	{
		return;
	}
	GadgetListBoxReset(s_chatLog);
	GadgetListBoxBatchAddScope batch(s_chatLog);
	for (const ConversationLine &line : conversation.lines)
	{
		addLogLine(line);
	}
}

Conversation &ensureConversation(int64_t peer, Bool &created)
{
	created = FALSE;
	Conversation *existing = findConversation(peer);
	if (existing != nullptr)
	{
		return *existing;
	}
	Conversation conversation;
	conversation.peer = peer;
	refreshPeer(conversation);
	loadLines(conversation);
	s_conversations.push_back(conversation);
	created = TRUE;
	return s_conversations.back();
}

void addConversationLine(Conversation &conversation, const UnicodeString &text, Color color, uint32_t key, Bool incoming)
{
	ConversationLine line;
	line.text = text;
	line.color = color;
	line.key = key;
	conversation.lines.push_back(line);
	if (static_cast<Int>(conversation.lines.size()) > CHAT_LINES)
	{
		conversation.lines.pop_front();
	}
	if (conversation.peer == s_chatPeer && s_chatLog != nullptr)
	{
		addLogLine(line);
	}
	else if (incoming)
	{
		++conversation.unread;
	}
}

// Runs for every line of every conversation, also while no dock is on screen, so nothing here may hold a window.
void onDockMessage(int64_t peer, uint32_t key, UnicodeString text)
{
	if (peer < 0 || s_displayName.empty())
	{
		return;
	}
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	Bool created;
	Conversation &conversation = ensureConversation(peer, created);
	const Bool incoming = key != 0 && !isOwnLine(peer, key);
	if (created)
	{
		// The new conversation was loaded from the cache that already holds this line.
		conversation.unread = incoming ? 1 : 0;
	}
	else if (key == 0)
	{
		// A local line such as a lobby invite carries its lobby only in the cache.
		loadLines(conversation);
		if (peer == s_chatPeer)
		{
			fillLog(conversation);
		}
	}
	else
	{
		addConversationLine(conversation, text, lineColor(peer, key), key, incoming);
	}
	if (incoming && peer == s_chatPeer && social != nullptr)
	{
		social->ViewConversation(peer);
	}
}

// The snapshot lists conversations that got messages while the player was offline, and only an open tab marks them read.
void addUnreadConversationTabs()
{
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social == nullptr || s_displayName.empty())
	{
		return;
	}
	std::vector<int64_t> tabPeers;
	for (const Conversation &conversation : s_conversations)
	{
		tabPeers.push_back(conversation.peer);
	}
	for (int64_t peer : GenOnlineRealtime::UnreadPeersWithoutTab(social->GetUnreadConversations(), tabPeers))
	{
		Bool created;
		Conversation &conversation = ensureConversation(peer, created);
		conversation.unread = social->GetNumberUnreadChatMessagesForUser(peer);
	}
}

void onDockReloaded(int64_t peer)
{
	if (peer == -1)
	{
		addUnreadConversationTabs();
	}
	for (Conversation &conversation : s_conversations)
	{
		if (peer == -1 || conversation.peer == peer)
		{
			loadLines(conversation);
			if (conversation.peer == s_chatPeer)
			{
				fillLog(conversation);
			}
		}
	}
}

void onDockLineRemoved(int64_t peer, uint32_t key)
{
	Conversation *conversation = findConversation(peer);
	if (conversation == nullptr)
	{
		return;
	}
	for (auto it = conversation->lines.begin(); it != conversation->lines.end(); ++it)
	{
		if (it->key == key)
		{
			conversation->lines.erase(it);
			break;
		}
	}
	if (peer != s_chatPeer || s_chatLog == nullptr)
	{
		return;
	}
	const Int numEntries = GadgetListBoxGetNumEntries(s_chatLog);
	for (Int row = 0; row < numEntries; ++row)
	{
		if (reinterpret_cast<uintptr_t>(GadgetListBoxGetItemData(s_chatLog, row, 0)) == key)
		{
			TheWindowManager->winSendSystemMsg(s_chatLog, GLM_DEL_ENTRY, static_cast<WindowMsgData>(row), 0);
			return;
		}
	}
}

// The entry draws after the window, so its grey hint is drawn by the entry itself.
GameWinDrawFunc s_chatEntryDraw = nullptr;

void drawChatEntry(GameWindow *window, WinInstanceData *instData)
{
	if (s_chatEntryDraw != nullptr)
	{
		s_chatEntryDraw(window, instData);
	}
	if (s_textSmall == nullptr || !GadgetTextEntryGetText(window).isEmpty())
	{
		return;
	}
	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	drawText(s_textSmall, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODockChatHint", L"Press Enter to chat, / for commands"), x + GameWindowManager::winScaleLayoutSize(7), y + (height - textHeight(s_textSmall)) / 2, x + width, GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255)));
}

// The chat list and the entry line are gadgets with the kit art, the window behind them draws the frame.
void createChatGadgets(const Conversation &conversation, Int width, Int height)
{
	GameFont *font = TheHeaderTemplateManager->getFontFromTemplate("GOLabelRegular");
	const Color white = GameMakeColor(255, 255, 255, 255);
	const Color black = GameMakeColor(0, 0, 0, 255);
	const Int pad = scaleX(CHAT_PAD);
	const Int title = scaleY(CHAT_TITLE);
	const Int entryHeight = scaleY(CHAT_ENTRY);
	const Int logHeight = height - title - entryHeight - 2 * pad;

	WinInstanceData logInstance;
	logInstance.init();
	logInstance.m_style = GWS_SCROLL_LISTBOX;
	ListboxData logData;
	memset(&logData, 0, sizeof(logData));
	logData.listLength = CHAT_LINES;
	logData.columns = 1;
	logData.autoPurge = TRUE;
	logData.scrollIfAtEnd = TRUE;
	logData.scrollBar = TRUE;
	s_chatLog = TheWindowManager->gogoGadgetListBox(s_chat, WIN_STATUS_ENABLED, 0, title, width, logHeight, &logInstance, &logData, font, FALSE);
	if (s_chatLog != nullptr)
	{
		if (font != nullptr)
		{
			GadgetListBoxSetFont(s_chatLog, font);
		}
		GadgetListBoxSetEnabledColor(s_chatLog, WIN_COLOR_UNDEFINED);
		GadgetListBoxSetEnabledBorderColor(s_chatLog, WIN_COLOR_UNDEFINED);
		GadgetListBoxSetHiliteColor(s_chatLog, WIN_COLOR_UNDEFINED);
		GadgetListBoxSetHiliteBorderColor(s_chatLog, WIN_COLOR_UNDEFINED);
		GadgetListBoxSetDisabledColor(s_chatLog, WIN_COLOR_UNDEFINED);
		GadgetListBoxSetDisabledBorderColor(s_chatLog, WIN_COLOR_UNDEFINED);
		s_chatLog->winSetEnabledTextColors(white, black);
		s_chatLog->winSetHiliteTextColors(white, black);
		s_chatLog->winSetDisabledTextColors(white, black);
		fillLog(conversation);
	}

	WinInstanceData entryInstance;
	entryInstance.init();
	entryInstance.m_style = GWS_ENTRY_FIELD;
	EntryData entryData;
	memset(&entryData, 0, sizeof(entryData));
	entryData.maxTextLen = 100;
	s_chatEntry = TheWindowManager->gogoGadgetTextEntry(s_chat, WIN_STATUS_ENABLED | WIN_STATUS_IMAGE, pad, height - entryHeight - pad, width - 2 * pad, entryHeight, &entryInstance, &entryData, font, FALSE);
	if (s_chatEntry != nullptr)
	{
		if (font != nullptr)
		{
			GadgetTextEntrySetFont(s_chatEntry, font);
		}
		GenOnlineSetKitTextEntryArt(s_chatEntry);
		s_chatEntryDraw = s_chatEntry->winGetDrawFunc();
		s_chatEntry->winSetDrawFunc(drawChatEntry);
		s_chatEntry->winSetEnabledTextColors(white, black);
		s_chatEntry->winSetHiliteTextColors(white, black);
		s_chatEntry->winSetDisabledTextColors(white, black);
	}
}

// The rows of the log follow the lines of the conversation one to one, both drop their oldest line past CHAT_LINES.
const ConversationLine *logLine(Int row)
{
	const Conversation *conversation = findConversation(s_chatPeer);
	if (conversation == nullptr || row < 0 || row >= static_cast<Int>(conversation->lines.size()))
	{
		return nullptr;
	}
	return &conversation->lines[row];
}

WindowMsgHandledType systemChat(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	if (msg == GLM_SELECTED && s_chatLog != nullptr && reinterpret_cast<GameWindow *>(mData1) == s_chatLog)
	{
		Int row = -1;
		GadgetListBoxGetSelected(s_chatLog, &row);
		const ConversationLine *line = logLine(row);
		if (line != nullptr && line->inviteLobbyID != 0)
		{
			const int64_t lobbyID = line->inviteLobbyID;
			const int64_t peer = s_chatPeer;
			GadgetListBoxSetSelected(s_chatLog, -1);
			UnicodeString failure;
			if (!GenOnlineJoinInvitedLobby(lobbyID, &failure) && !failure.isEmpty())
			{
				Conversation *conversation = findConversation(peer);
				if (conversation != nullptr)
				{
					addConversationLine(*conversation, failure, GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255)), 0, FALSE);
				}
			}
		}
		return MSG_HANDLED;
	}
	if (msg == GLM_RIGHT_CLICKED && s_chatLog != nullptr && reinterpret_cast<GameWindow *>(mData1) == s_chatLog)
	{
		const RightClickStruct *rc = reinterpret_cast<const RightClickStruct *>(mData2);
		const ConversationLine *line = rc != nullptr ? logLine(rc->pos) : nullptr;
		GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
		const GenOnlineRealtime::ChatMessage *message = line != nullptr && line->key != 0 && social != nullptr ? social->FindConversationMessage(s_chatPeer, line->key) : nullptr;
		if (message != nullptr)
		{
			GenOnlineOpenMessageMenu(s_chatLog, rc->pos, rc->mouseX, rc->mouseY, message->id.c_str(), message->author.id, message->author.name.c_str());
		}
		return MSG_HANDLED;
	}
	if (msg != GEM_EDIT_DONE)
	{
		return MSG_IGNORED;
	}
	GameWindow *entry = s_chatEntry;
	const int64_t peer = s_chatPeer;
	if (entry == nullptr || peer < 0 || reinterpret_cast<GameWindow *>(mData1) != entry)
	{
		return MSG_HANDLED;
	}
	UnicodeString text = GadgetTextEntryGetText(entry);
	text.trim();
	if (text.isEmpty())
	{
		GadgetTextEntrySetText(entry, UnicodeString::TheEmptyString);
		return MSG_HANDLED;
	}
	// The line goes out through the send function of the communicator, and the sent line comes back as a message of the conversation.
	UnicodeString failure;
	if (GenOnlineSendConversationLine(peer, text, &failure))
	{
		GadgetTextEntrySetText(entry, UnicodeString::TheEmptyString);
	}
	else if (!failure.isEmpty())
	{
		Conversation *conversation = findConversation(peer);
		if (conversation != nullptr)
		{
			addConversationLine(*conversation, failure, GOUIColor(GOUICOLOR_ERROR, GameMakeColor(255, 0, 0, 255)), 0, FALSE);
		}
	}
	return MSG_HANDLED;
}

void drawChat(GameWindow *window, WinInstanceData *)
{
	Conversation *conversation = findConversation(s_chatPeer);
	if (conversation == nullptr || s_textRegular == nullptr || s_textSmall == nullptr)
	{
		return;
	}

	const Int width = scaleX(CHAT_WIDTH);
	const Int height = scaleY(CHAT_HEIGHT);
	Int right = s_communicatorLeft - scaleX(COMMUNICATOR_GAP);
	for (const TabRect &tab : s_tabRects)
	{
		if (tab.peer == s_chatPeer)
		{
			right = tab.right;
		}
	}
	const Int dockTop = s_sectionBottom - scaleY(SECTION_HEIGHT);
	const Int left = (std::max<Int>)(0, right - width);
	const Int top = (std::max<Int>)(0, dockTop - height);
	window->winSetPosition(left, top);
	window->winSetSize(width, height);

	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Color white = GameMakeColor(255, 255, 255, 255);
	const Color muted = GOUIColor(GOUICOLOR_MUTED, GameMakeColor(154, 163, 199, 255));
	const Color line = GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255));
	const Int pad = scaleX(CHAT_PAD);
	const Int titleHeight = scaleY(CHAT_TITLE);
	const Int regularHeight = textHeight(s_textRegular);
	const Int smallHeight = textHeight(s_textSmall);
	const Int dot = scaleY(7);

	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 242), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(line, left, top, width, height);
	TheWindowManager->winDrawLine(line, 1.0f, left, top + titleHeight, left + width, top + titleHeight);

	// The buttons of the title row sit right aligned: Profile, End and the cross that sinks the window.
	s_closeHit.left = left + width - titleHeight;
	s_closeHit.right = left + width;
	s_closeHit.top = top;
	s_closeHit.bottom = top + titleHeight;
	const Int crossSize = titleHeight * 3 / 4;
	const Int frame = (std::max)(1, GadgetListBoxGetKitScrollLineWidth());
	const Bool closeHot = inside(s_closeHit, mouse->pos.x, mouse->pos.y);
	if (closeHot)
	{
		GenOnlineDrawKitButton(s_closeHit.left, top + frame, titleHeight - frame, titleHeight - frame, TRUE);
	}
	GenOnlineDrawDockIcon("GODockClose", closeHot, s_closeHit.left + (titleHeight - crossSize) / 2, top + (titleHeight - crossSize) / 2, crossSize);
	const UnicodeString endLabel = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODockChatEnd", L"End");
	const UnicodeString profileLabel = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODockChatProfile", L"Profile");
	PanelHit *buttons[2] = { &s_endHit, &s_profileHit };
	const UnicodeString *labels[2] = { &endLabel, &profileLabel };
	Int buttonRight = s_closeHit.left;
	for (Int i = 0; i < 2; ++i)
	{
		buttons[i]->right = buttonRight;
		buttons[i]->left = buttonRight - textWidth(s_textSmall, *labels[i]) - 4 * pad;
		buttons[i]->top = top;
		buttons[i]->bottom = top + titleHeight;
		const Bool hot = inside(*buttons[i], mouse->pos.x, mouse->pos.y);
		if (hot)
		{
			GenOnlineDrawKitButton(buttons[i]->left, top + frame, buttons[i]->right - buttons[i]->left, titleHeight - frame, TRUE);
		}
		drawText(s_textSmall, *labels[i], buttons[i]->left + 2 * pad, top + (titleHeight - smallHeight) / 2, buttons[i]->right, GenOnlineKitTextColor(hot));
		buttonRight = buttons[i]->left;
	}

	Int x = left + pad * 2;
	drawStatusDot(conversation->presence, x, top + (titleHeight - dot) / 2, dot);
	x += dot + scaleX(5);
	UnicodeString title = GenOnlineRolePrefix(conversation->peer);
	title.concat(conversation->name);
	Color titleColor = white;
	GenOnlineRoleColor(conversation->peer, &titleColor);
	drawText(s_textRegular, title, x, top + (titleHeight - regularHeight) / 2, buttonRight - pad, titleColor);
	const UnicodeString tag = GenOnlineTagText(conversation->peer);
	x += textWidth(s_textRegular, title);
	if (!tag.isEmpty())
	{
		drawText(s_textRegular, tag, x, top + (titleHeight - regularHeight) / 2, buttonRight - pad, muted);
		x += textWidth(s_textRegular, tag);
	}
	const Int statusLeft = x + scaleX(8);
	if (statusLeft < buttonRight - pad)
	{
		drawText(s_textSmall, conversation->status, statusLeft, top + (titleHeight - smallHeight) / 2, buttonRight - pad, muted);
	}

}

void openChat(int64_t peer);

// Ends the conversation: the window sinks and the tab goes. The lines stay in the cache of the social interface.
void endConversation(int64_t peer)
{
	if (s_chatPeer == peer)
	{
		closeChat();
	}
	s_conversations.erase(std::remove_if(s_conversations.begin(), s_conversations.end(), [peer](const Conversation &conversation) { return conversation.peer == peer; }), s_conversations.end());
}

void openProfile(int64_t peer)
{
	const Conversation *conversation = findConversation(peer);
	if (conversation == nullptr)
	{
		return;
	}
	const UnicodeString name = conversation->name;
	closeChat();
	GenOnlineSetLookAtPlayer(peer, name);
	GameSpyOpenOverlay(GSOVERLAY_PLAYERINFO);
}

WindowMsgHandledType inputChat(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	const MouseIO *mouse = TheMouse->getMouseStatus();
	switch (msg)
	{
	case GWM_CHAR:
		if (mData1 == KEY_ESC)
		{
			if (BitIsSet(mData2, KEY_STATE_UP))
			{
				closeChat();
			}
			return MSG_HANDLED;
		}
		return MSG_IGNORED;
	case GWM_LEFT_DOWN:
		if (inside(s_closeHit, mouse->pos.x, mouse->pos.y) || inside(s_endHit, mouse->pos.x, mouse->pos.y) || inside(s_profileHit, mouse->pos.x, mouse->pos.y))
		{
			GenOnlinePlayKitClick();
		}
		return MSG_HANDLED;
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (inside(s_closeHit, mouse->pos.x, mouse->pos.y))
		{
			closeChat();
		}
		else if (inside(s_endHit, mouse->pos.x, mouse->pos.y))
		{
			endConversation(s_chatPeer);
		}
		else if (inside(s_profileHit, mouse->pos.x, mouse->pos.y))
		{
			openProfile(s_chatPeer);
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

void openChat(int64_t peer)
{
	closeChat();
	closeOverflow();
	closeDropdown();
	GameSpyCloseOverlay(GSOVERLAY_BUDDY);
	Conversation *conversation = findConversation(peer);
	if (!chatDockReady() || conversation == nullptr)
	{
		return;
	}

	GameWindow *parent = s_window->winGetParent();
	const Int width = scaleX(CHAT_WIDTH);
	const Int height = scaleY(CHAT_HEIGHT);
	s_chat = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, width, height, systemChat, nullptr);
	if (s_chat == nullptr)
	{
		return;
	}
	s_chatPeer = peer;
	conversation->unread = 0;
	s_chat->winSetInputFunc(inputChat);
	s_chat->winSetDrawFunc(drawChat);
	createChatGadgets(*conversation, width, height);
	if (s_chatEntry != nullptr)
	{
		TheWindowManager->winSetFocus(s_chatEntry);
	}
	// Viewing loads the history once and marks the conversation read, as the communicator does.
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social != nullptr)
	{
		social->ViewConversation(peer);
	}
}

// Tabs that do not fit collapse into one "+N" tab, and the open conversation is always moved into a visible slot.
void layoutTabs()
{
	s_tabRects.clear();
	s_visibleTabs = 0;
	if (s_tabs == nullptr)
	{
		return;
	}
	const Int count = static_cast<Int>(s_conversations.size());
	if (count == 0 || s_displayName.empty())
	{
		s_tabs->winHide(TRUE);
		closeOverflow();
		return;
	}

	Int left, top, right, bottom;
	GenOnlineDockGetChatArea(&left, &top, &right, &bottom);
	const Int gap = scaleX(COMMUNICATOR_GAP);
	const Int tabWidth = scaleX(TAB_WIDTH);
	const Int overflowWidth = scaleX(OVERFLOW_WIDTH);
	Int visible = count;
	Int total = count * tabWidth + (count - 1) * gap;
	if (total > right - left)
	{
		visible = (std::max<Int>)(0, (right - left - overflowWidth) / (tabWidth + gap));
		total = visible * (tabWidth + gap) + overflowWidth;
	}
	s_visibleTabs = visible;
	if (visible > 0 && visible < count)
	{
		for (Int i = visible; i < count; ++i)
		{
			if (s_conversations[i].peer == s_chatPeer)
			{
				std::swap(s_conversations[i], s_conversations[visible - 1]);
			}
		}
	}

	Int x = right - total;
	for (Int i = 0; i < visible; ++i)
	{
		TabRect tab = { s_conversations[i].peer, x, top, x + tabWidth, bottom };
		s_tabRects.push_back(tab);
		x += tabWidth + gap;
	}
	if (visible < count)
	{
		TabRect tab = { OVERFLOW_TAB, x, top, x + overflowWidth, bottom };
		s_tabRects.push_back(tab);
	}
	s_tabs->winHide(FALSE);
	s_tabs->winSetPosition(s_tabRects.front().left, top);
	s_tabs->winSetSize(right - s_tabRects.front().left, bottom - top);
}

void drawBadge(Int right, Int tabTop, Int tabHeight, Int unread)
{
	UnicodeString count;
	count.format(unread > 99 ? L"99+" : L"%d", unread);
	const Int badgeHeight = textHeight(s_textSmall) + scaleY(2);
	const Int badgeWidth = (std::max)(badgeHeight, textWidth(s_textSmall, count) + 2 * scaleX(MARKER_PADDING));
	const Int badgeLeft = right - badgeWidth;
	const Int badgeTop = tabTop + (tabHeight - badgeHeight) / 2;
	const Color red = GameMakeColor(255, 74, 74, 255);
	TheWindowManager->winFillRect(red, 1.0f, badgeLeft + 1, badgeTop, badgeLeft + badgeWidth - 1, badgeTop + badgeHeight);
	TheWindowManager->winFillRect(red, 1.0f, badgeLeft, badgeTop + 1, badgeLeft + badgeWidth, badgeTop + badgeHeight - 1);
	drawText(s_textSmall, count, badgeLeft + (badgeWidth - textWidth(s_textSmall, count)) / 2, badgeTop + (badgeHeight - textHeight(s_textSmall)) / 2, badgeLeft + badgeWidth, GameMakeColor(255, 255, 255, 255));
}

void drawTabs(GameWindow *window, WinInstanceData *)
{
	if (s_textSmall == nullptr)
	{
		return;
	}
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Int padding = scaleX(SECTION_PADDING);
	const Int badgeWidth = textHeight(s_textSmall) + scaleY(2) + scaleX(SECTION_GAP);
	const Int dot = scaleY(7);
	for (const TabRect &tab : s_tabRects)
	{
		const PanelHit rect = { tab.left, tab.top, tab.right, tab.bottom, ACTION_PROFILE, 0 };
		const Bool overflow = tab.peer == OVERFLOW_TAB;
		const Conversation *conversation = overflow ? nullptr : findConversation(tab.peer);
		const Bool open = (!overflow && tab.peer == s_chatPeer) || (overflow && s_overflow != nullptr);
		const Bool lit = !open && inside(rect, mouse->pos.x, mouse->pos.y);
		const Int width = tab.right - tab.left;
		const Int height = tab.bottom - tab.top;
		// The tabs are boxed like the chat button and the user section beside them, the accent line marks the open one.
		GenOnlineDrawKitButton(tab.left, tab.top, width, height, lit);
		if (open)
		{
			GenOnlineDrawKitTab(tab.left, tab.top, width, height, TRUE, FALSE);
		}

		if (overflow)
		{
			Int hiddenUnread = 0;
			for (Int i = s_visibleTabs; i < static_cast<Int>(s_conversations.size()); ++i)
			{
				hiddenUnread += s_conversations[i].unread > 0 ? 1 : 0;
			}
			UnicodeString label;
			label.format(L"+%d", static_cast<Int>(s_conversations.size()) - s_visibleTabs);
			Int textRight = tab.right - padding;
			if (hiddenUnread > 0)
			{
				drawBadge(tab.right - padding / 2, tab.top, height, hiddenUnread);
				textRight -= badgeWidth;
			}
			drawText(s_textSmall, label, tab.left + padding, tab.top + (height - textHeight(s_textSmall)) / 2, textRight, GenOnlineKitTextColor(lit));
			continue;
		}
		if (conversation == nullptr)
		{
			continue;
		}

		drawStatusDot(conversation->presence, tab.left + padding, tab.top + (height - dot) / 2, dot);
		Int textRight = tab.right - padding;
		if (conversation->unread > 0)
		{
			drawBadge(tab.right - padding, tab.top, height, conversation->unread);
			textRight -= badgeWidth;
		}
		drawText(s_textSmall, conversation->name, tab.left + padding + dot + scaleX(SECTION_GAP), tab.top + (height - textHeight(s_textSmall)) / 2, textRight, GenOnlineKitTextColor(lit));
	}
}

void drawOverflow(GameWindow *window, WinInstanceData *)
{
	if (s_textSmall == nullptr)
	{
		return;
	}
	s_overflowHits.clear();
	Int tabRight = 0;
	for (const TabRect &tab : s_tabRects)
	{
		if (tab.peer == OVERFLOW_TAB)
		{
			tabRight = tab.right;
		}
	}
	const Int rows = (std::min<Int>)(OVERFLOW_MAX_ROWS, static_cast<Int>(s_conversations.size()) - s_visibleTabs);
	if (rows <= 0 || tabRight == 0)
	{
		return;
	}
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Int pad = scaleX(CHAT_PAD);
	const Int row = scaleY(OVERFLOW_ROW);
	const Int dot = scaleY(7);
	const Int width = scaleX(OVERFLOW_LIST_WIDTH);
	const Int height = rows * row + 2 * pad;
	const Int left = (std::max<Int>)(0, tabRight - width);
	const Int top = (std::max<Int>)(0, s_sectionBottom - scaleY(SECTION_HEIGHT) - scaleY(2) - height);
	window->winSetPosition(left, top);
	window->winSetSize(width, height);
	TheWindowManager->winFillRect(GameMakeColor(5, 7, 15, 242), 1.0f, left, top, left + width, top + height);
	GadgetListBoxDrawKitFrame(GOUIColor(GOUICOLOR_LINE, GameMakeColor(47, 55, 168, 255)), left, top, width, height);
	for (Int i = 0; i < rows; ++i)
	{
		const Conversation &conversation = s_conversations[s_visibleTabs + i];
		TabRect hit = { conversation.peer, left + (std::max)(1, GadgetListBoxGetKitScrollLineWidth()), top + pad + i * row, left + width - (std::max)(1, GadgetListBoxGetKitScrollLineWidth()), top + pad + (i + 1) * row };
		s_overflowHits.push_back(hit);
		const PanelHit rect = { hit.left, hit.top, hit.right, hit.bottom, ACTION_PROFILE, 0 };
		const Bool hot = inside(rect, mouse->pos.x, mouse->pos.y);
		if (hot)
		{
			GenOnlineDrawKitRow(hit.left, hit.top, hit.right, hit.bottom, TRUE);
		}
		drawStatusDot(conversation.presence, hit.left + pad * 2, hit.top + (row - dot) / 2, dot);
		Int textRight = hit.right - pad;
		if (conversation.unread > 0)
		{
			drawBadge(hit.right - pad, hit.top, row, conversation.unread);
			textRight -= textHeight(s_textSmall) + scaleY(2) + pad;
		}
		drawText(s_textSmall, conversation.name, hit.left + pad * 2 + dot + scaleX(5), hit.top + (row - textHeight(s_textSmall)) / 2, textRight, GenOnlineKitTextColor(hot));
	}
}

WindowMsgHandledType inputOverflow(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const TabRect &hit : s_overflowHits)
		{
			if (mouse->pos.x >= hit.left && mouse->pos.x < hit.right && mouse->pos.y >= hit.top && mouse->pos.y < hit.bottom)
			{
				GenOnlinePlayKitClick();
				break;
			}
		}
		return MSG_HANDLED;
	}
	case GWM_LEFT_UP:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const TabRect &hit : s_overflowHits)
		{
			const PanelHit rect = { hit.left, hit.top, hit.right, hit.bottom, ACTION_PROFILE, 0 };
			if (inside(rect, mouse->pos.x, mouse->pos.y))
			{
				// The picked conversation takes a visible slot when its window opens, see layoutTabs.
				openChat(hit.peer);
				break;
			}
		}
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

WindowMsgHandledType inputOverflowCatcher(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	case GWM_RIGHT_UP:
		closeOverflow();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

void openOverflow()
{
	if (s_window == nullptr || s_overflow != nullptr)
	{
		return;
	}
	closeChat();
	closeDropdown();
	GameSpyCloseOverlay(GSOVERLAY_BUDDY);
	GameWindow *parent = s_window->winGetParent();
	s_overflowCatcher = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(), nullptr, nullptr);
	s_overflow = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, scaleX(OVERFLOW_LIST_WIDTH), scaleY(OVERFLOW_ROW), nullptr, nullptr);
	if (s_overflowCatcher != nullptr)
	{
		s_overflowCatcher->winSetInputFunc(inputOverflowCatcher);
	}
	if (s_overflow != nullptr)
	{
		s_overflow->winSetInputFunc(inputOverflow);
		s_overflow->winSetDrawFunc(drawOverflow);
	}
}

WindowMsgHandledType inputTabs(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const TabRect &tab : s_tabRects)
		{
			const PanelHit rect = { tab.left, tab.top, tab.right, tab.bottom, ACTION_PROFILE, 0 };
			if (inside(rect, mouse->pos.x, mouse->pos.y))
			{
				GenOnlinePlayKitClick();
				break;
			}
		}
		return MSG_HANDLED;
	}
	case GWM_LEFT_UP:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		for (const TabRect &tab : s_tabRects)
		{
			const PanelHit rect = { tab.left, tab.top, tab.right, tab.bottom, ACTION_PROFILE, 0 };
			if (inside(rect, mouse->pos.x, mouse->pos.y))
			{
				const int64_t peer = tab.peer;
				closeDropdown();
				if (peer == OVERFLOW_TAB)
				{
					openOverflow();
				}
				else if (peer == s_chatPeer)
				{
					closeChat();
				}
				else
				{
					openChat(peer);
				}
				break;
			}
		}
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

void drawUserSection(GameWindow *window, WinInstanceData *instData)
{
	if (s_name == nullptr)
	{
		return;
	}

	refresh();
	if (s_displayName.empty())
	{
		return;
	}

	const Int padding = scaleX(SECTION_PADDING);
	const Int gap = scaleX(SECTION_GAP);
	const Int height = scaleY(SECTION_HEIGHT);
	const Int arrow = arrowWidth(height);
	Int nameWidth, nameHeight;
	s_name->getSize(&nameWidth, &nameHeight);
	const Int dot = scaleY(8);
	PSPlayerStats stats;
	const Image *rankImage = TheMappedImageCollection->findImageByName("NewPlayer");
	if (localStats(stats))
	{
		const Image *generalImage;
		UnicodeString rankName;
		GenOnlineGetPersona(stats, &rankImage, &generalImage, &rankName);
	}
	const Int rank = height - scaleY(8);
	const Int fixed = padding + rank + 2 * gap + arrow;
	const Int width = (std::min)(scaleX(SECTION_MAX_WIDTH), fixed + nameWidth);

	s_pillRight = s_sectionRight;
	window->winSetSize(width, height);
	window->winSetPosition(s_pillRight - width, s_sectionBottom - height);
	s_sectionLeft = s_pillRight - width;
	s_communicatorLeft = s_sectionLeft - scaleX(COMMUNICATOR_GAP) - height;
	if (s_communicator != nullptr)
	{
		s_communicator->winSetPosition(s_communicatorLeft, s_sectionBottom - height);
	}
	layoutTabs();

	Int x, y;
	window->winGetScreenPosition(&x, &y);
	const Bool lit = s_hovered || s_panel != nullptr;
	GenOnlineDrawKitButton(x, y, width, height, lit);

	const Color shadow = GameMakeColor(0, 0, 0, 255);
	drawArrow(x + width - arrow, y, height, lit);
	Int right = x + width - arrow - gap;

	Int nameX = x + padding;
	if (rankImage != nullptr)
	{
		TheWindowManager->winDrawImage(rankImage, nameX, y + (height - rank) / 2, nameX + rank, y + (height + rank) / 2);
	}
	s_pillBadgeHit = drawStatusBadge(s_localStatus, nameX + rank, y + (height + rank) / 2, dot);
	nameX += rank + gap;
	IRegion2D clip;
	clip.lo.x = nameX;
	clip.lo.y = y;
	clip.hi.x = right;
	clip.hi.y = y + height;
	s_name->setClipRegion(&clip);
	s_name->draw(nameX, y + (height - nameHeight) / 2, GenOnlineKitTextColor(lit), shadow);
}

// A speech bubble with the count of unread conversations and friend requests in a red badge on its top right corner.
void drawCommunicatorButton(GameWindow *window, WinInstanceData *)
{
	if (s_marker == nullptr || s_displayName.empty() || s_sectionLeft == 0)
	{
		return;
	}
	Int x, y, size, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&size, &height);
	const Bool lit = s_communicatorHovered || GameSpyIsOverlayOpen(GSOVERLAY_BUDDY);
	GenOnlineDrawKitButton(x, y, size, height, lit);

	const Int iconSize = (std::min)(size, height) * 3 / 4;
	GenOnlineDrawDockIcon("GODockChat", lit, x + (size - iconSize) / 2, y + (height - iconSize) / 2, iconSize);

	if (s_notifications <= 0)
	{
		return;
	}
	Int textWidth, textHeight;
	s_marker->getSize(&textWidth, &textHeight);
	const Int badgeHeight = textHeight + scaleY(1);
	const Int badgeWidth = (std::max)(badgeHeight, textWidth + 2 * scaleX(MARKER_PADDING));
	const Int badgeX = x + size - badgeWidth / 2 - scaleX(1);
	const Int badgeY = y - badgeHeight / 3;
	const Color red = GameMakeColor(255, 74, 74, 255);
	TheWindowManager->winFillRect(red, 1.0f, badgeX + 1, badgeY, badgeX + badgeWidth - 1, badgeY + badgeHeight);
	TheWindowManager->winFillRect(red, 1.0f, badgeX, badgeY + 1, badgeX + badgeWidth, badgeY + badgeHeight - 1);
	s_marker->draw(badgeX + (badgeWidth - textWidth) / 2, badgeY + (badgeHeight - textHeight) / 2, GameMakeColor(255, 255, 255, 255), GameMakeColor(0, 0, 0, 255));
}

void communicatorTooltip(GameWindow *, WinInstanceData *, UnsignedInt)
{
	std::wstring text = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCommunicator", L"Communicator").str();
	if (s_unreadConversations > 0)
	{
		text += L"\n" + std::to_wstring(s_unreadConversations) + (s_unreadConversations == 1 ? L" unread conversation" : L" unread conversations");
	}
	if (s_pendingRequests > 0)
	{
		text += L"\n" + std::to_wstring(s_pendingRequests) + (s_pendingRequests == 1 ? L" friend request" : L" friend requests");
	}
	TheMouse->setCursorTooltip(UnicodeString(text.c_str()));
}

// Waiting requests open their tab, else the friends list opens with the unread conversations on its rows.
void openCommunicator()
{
	if (GameSpyIsOverlayOpen(GSOVERLAY_BUDDY))
	{
		GameSpyCloseOverlay(GSOVERLAY_BUDDY);
		return;
	}
	if (s_pendingRequests > 0)
	{
		GenOnlineOpenCommunicator(GENONLINE_COMMUNICATOR_REQUESTS, -1);
	}
	else
	{
		GenOnlineOpenCommunicator(GENONLINE_COMMUNICATOR_FRIENDS, -1);
	}
}

WindowMsgHandledType inputCommunicatorButton(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_MOUSE_ENTERING:
		s_communicatorHovered = TRUE;
		return MSG_HANDLED;
	case GWM_MOUSE_LEAVING:
		s_communicatorHovered = FALSE;
		return MSG_HANDLED;
	case GWM_LEFT_DOWN:
		if (!s_displayName.empty())
		{
			GenOnlinePlayKitClick();
		}
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (!s_displayName.empty())
		{
			closeDropdown();
			closeChat();
			closeOverflow();
			openCommunicator();
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

WindowMsgHandledType inputUserSection(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_MOUSE_ENTERING:
		s_hovered = TRUE;
		return MSG_HANDLED;
	case GWM_MOUSE_LEAVING:
		s_hovered = FALSE;
		return MSG_HANDLED;
	case GWM_LEFT_DOWN:
		if (!s_displayName.empty())
		{
			GenOnlinePlayKitClick();
		}
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (!s_displayName.empty())
		{
			const MouseIO *mouse = TheMouse->getMouseStatus();
			if (inside(s_pillBadgeHit, mouse->pos.x, mouse->pos.y))
			{
				closeChat();
				closeOverflow();
				openStatusPopup(s_pillBadgeHit);
			}
			else
			{
				openDropdown();
			}
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

} // namespace

void GenOnlineDrawPresenceDot(const char *status, Int x, Int y, Int size)
{
	drawStatusDot(status != nullptr ? status : "offline", x, y, size);
}

void GenOnlineDrawPresenceBadge(const char *status, Int imageRight, Int imageBottom, Int size)
{
	drawStatusBadge(status != nullptr ? status : "offline", imageRight, imageBottom, size);
}

UnicodeString GenOnlineRolePrefix(int64_t userID)
{
	const std::string role = GenOnlineRealtimeBridge::BadgeTag(GenOnlineRealtimeBridge::BadgesOf(userID));
	return role.empty() ? UnicodeString::TheEmptyString : UnicodeString(from_utf8(GenOnlineRealtime::NameWithTag(role, std::string())).c_str());
}

Bool GenOnlineRoleColor(int64_t userID, Color *color)
{
	int badgeColor = 0;
	if (!GenOnlineRealtimeBridge::BadgeColor(GenOnlineRealtimeBridge::BadgesOf(userID), badgeColor))
	{
		return FALSE;
	}
	*color = (Color)badgeColor;
	return TRUE;
}

UnicodeString GenOnlineTagText(int64_t userID)
{
	const std::string tag = GenOnlineRealtimeBridge::TagOf(userID);
	return tag.empty() ? UnicodeString::TheEmptyString : UnicodeString((L"#" + from_utf8(tag)).c_str());
}

Color GenOnlinePresenceColor(const char *status)
{
	return statusColor(status != nullptr ? status : "offline");
}

void GenOnlineDrawDockIcon(const char *name, Bool lit, Int left, Int top, Int size)
{
	AsciiString imageName;
	imageName.format("%s%s", name, lit ? "Hilite" : "Enabled");
	const Image *image = TheMappedImageCollection->findImageByName(imageName);
	if (image != nullptr)
	{
		TheWindowManager->winDrawImage(image, left, top, left + size, top + size);
	}
}

void GenOnlineDockGetChatArea(Int *left, Int *top, Int *right, Int *bottom)
{
	*right = s_communicatorLeft - scaleX(COMMUNICATOR_GAP);
	*left = *right - scaleX(CHAT_RESERVE_WIDTH);
	*bottom = s_sectionBottom;
	*top = s_sectionBottom - scaleY(SECTION_HEIGHT);
}

bool GenOnlineDockGetCommunicatorAnchor(Int *right, Int *top)
{
	if (s_communicator == nullptr || s_displayName.empty() || s_sectionLeft == 0)
	{
		return false;
	}
	*right = s_communicatorLeft + scaleY(SECTION_HEIGHT);
	*top = s_sectionBottom - scaleY(SECTION_HEIGHT);
	return true;
}

void GenOnlineDockCloseWindows()
{
	closeDropdown();
	closeChat();
	closeOverflow();
}

void GenOnlineUserSectionShow(GameWindow *parent)
{
	if (parent == nullptr)
	{
		return;
	}

	// Windows left from an earlier screen went down with its layout, so only the strings are reused.
	s_window = nullptr;
	s_communicator = nullptr;
	s_panel = nullptr;
	s_nameEntry = nullptr;
	s_catcher = nullptr;
	s_statusPopup = nullptr;
	s_statusCatcher = nullptr;
	s_popupHits.clear();
	s_pillBadgeHit = {};
	s_tabs = nullptr;
	s_chat = nullptr;
	s_chatLog = nullptr;
	s_chatEntry = nullptr;
	s_chatPeer = -1;
	s_overflow = nullptr;
	s_overflowCatcher = nullptr;
	s_hits.clear();
	s_overflowHits.clear();
	s_tabRects.clear();
	freeString(s_name);
	freeString(s_marker);
	freeString(s_textRegular);
	freeString(s_textSmall);
	freeString(s_textTiny);
	freeString(s_nameErrorText);

	s_sectionRight = scaleX(SECTION_RIGHT);
	s_sectionBottom = scaleY(SECTION_BOTTOM);
	s_pillRight = s_sectionRight;
	s_communicatorLeft = 0;
	const Int width = scaleX(SECTION_MAX_WIDTH);
	const Int height = scaleY(SECTION_HEIGHT);
	s_window = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, s_sectionRight - width, s_sectionBottom - height, width, height, nullptr, nullptr);
	if (s_window == nullptr)
	{
		return;
	}

	s_name = newString("GOLabelRegular");
	s_marker = newString("GOLabelSmall");
	s_textRegular = newString("GOLabelRegular");
	s_textSmall = newString("GOLabelSmall");
	s_textTiny = newString("GOLabelTiny");
	s_nameErrorText = newString("GOLabelSmall");
	s_hovered = FALSE;
	s_notifications = -1;
	s_displayName.clear();
	s_localStatus.clear();
	s_window->winSetInputFunc(inputUserSection);
	s_window->winSetDrawFunc(drawUserSection);
	s_window->winSetTooltipFunc(badgeTooltip);

	s_sectionLeft = 0;
	s_communicatorHovered = FALSE;
	s_communicator = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, s_sectionRight - width - scaleX(COMMUNICATOR_GAP) - height, s_sectionBottom - height, height, height, nullptr, nullptr);
	if (s_communicator != nullptr)
	{
		s_communicator->winSetInputFunc(inputCommunicatorButton);
		s_communicator->winSetDrawFunc(drawCommunicatorButton);
		s_communicator->winSetTooltipFunc(communicatorTooltip);
	}

	s_tabs = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS | WIN_STATUS_HIDDEN, 0, 0, height, height, nullptr, nullptr);
	if (s_tabs != nullptr)
	{
		s_tabs->winSetInputFunc(inputTabs);
		s_tabs->winSetDrawFunc(drawTabs);
	}

	// The callbacks only touch the conversation state, so they stay valid when the screen and its windows go.
	GenOnlineSocialInterface *social = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (social != nullptr)
	{
		social->RegisterForDockCallbacks(onDockMessage, onDockReloaded, onDockLineRemoved);
	}
}

void GenOnlineUserSectionHide()
{
	closeDropdown();
	closeChat();
	closeOverflow();
	if (s_tabs != nullptr)
	{
		TheWindowManager->winDestroy(s_tabs);
		s_tabs = nullptr;
	}
	if (s_window != nullptr)
	{
		TheWindowManager->winDestroy(s_window);
		s_window = nullptr;
	}
	if (s_communicator != nullptr)
	{
		TheWindowManager->winDestroy(s_communicator);
		s_communicator = nullptr;
	}
	freeString(s_name);
	freeString(s_marker);
	freeString(s_textRegular);
	freeString(s_textSmall);
	freeString(s_textTiny);
	freeString(s_nameErrorText);
	s_hovered = FALSE;
	GenOnlineHidePlayerCard();
}

void GenOnlineDockOpenConversation(int64_t peerUserID, bool showWindow)
{
	if (peerUserID < 0 || s_displayName.empty())
	{
		return;
	}
	Bool created;
	ensureConversation(peerUserID, created);
	if (showWindow)
	{
		openChat(peerUserID);
	}
}

bool GenOnlineDockConversationOpen()
{
	return s_chatPeer >= 0;
}

bool GenOnlineDockMenuOpen()
{
	return s_panel != nullptr;
}
