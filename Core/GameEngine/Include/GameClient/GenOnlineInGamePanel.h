#pragma once

#include "Lib/BaseType.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// The in-game panel, a window the player can move that starts at the left edge, with the Communicator, Diplomacy and Quick Options tabs.
// It only reads the match, moves the local camera and changes local settings, so it never reaches the simulation.

enum GenOnlineInGamePanelTab
{
	GENONLINE_PANEL_COMMUNICATOR,
	GENONLINE_PANEL_DIPLOMACY,
	GENONLINE_PANEL_QUICK_OPTIONS,
};

// The states the retail Diplomacy screen shows for a player.
enum GenOnlinePlayerState
{
	GENONLINE_PLAYER_ALIVE,
	GENONLINE_PLAYER_DEFEATED,
	GENONLINE_PLAYER_OBSERVER,
	GENONLINE_PLAYER_LEFT,
	GENONLINE_PLAYER_OBSERVER_LEFT,
};

// A player who left shows as left whatever else holds, and one still in the game as alive, defeated or an observer.
inline GenOnlinePlayerState GenOnlineInGamePanelPlayerState(Bool inGame, Bool alive, Bool observer)
{
	if (!inGame)
	{
		return observer ? GENONLINE_PLAYER_OBSERVER_LEFT : GENONLINE_PLAYER_LEFT;
	}
	if (alive)
	{
		return GENONLINE_PLAYER_ALIVE;
	}
	return observer ? GENONLINE_PLAYER_OBSERVER : GENONLINE_PLAYER_DEFEATED;
}

enum GenOnlineMatchChatTarget
{
	GENONLINE_MATCH_CHAT_ALL,
	GENONLINE_MATCH_CHAT_ALLIES,
	GENONLINE_MATCH_CHAT_OBSERVERS,
};

// The match chats the local player writes to, which the Communicator tab lists above the conversations. A player writes to All
// and Allies, an observer to the Observers, and an observer the service marked for chat.observer_everyone to All. canChat is
// FALSE in a replay and in a game without other players.
inline Int GenOnlineInGamePanelMatchChatTargets(Bool canChat, Bool localObserver, Bool observerToEveryone, GenOnlineMatchChatTarget* targets)
{
	Int count = 0;
	if (!canChat)
	{
		return count;
	}
	if (!localObserver)
	{
		targets[count++] = GENONLINE_MATCH_CHAT_ALL;
		targets[count++] = GENONLINE_MATCH_CHAT_ALLIES;
	}
	else
	{
		targets[count++] = observerToEveryone ? GENONLINE_MATCH_CHAT_ALL : GENONLINE_MATCH_CHAT_OBSERVERS;
	}
	return count;
}

// Splits text at spaces into lines no wider than width, as measure reports it. A word wider than width gets a line of its own.
inline std::vector<std::wstring> GenOnlineInGamePanelWrap(const std::wstring& text, Int width, const std::function<Int(const std::wstring&)>& measure)
{
	std::vector<std::wstring> lines;
	std::wstring line;
	size_t start = 0;
	while (start <= text.size())
	{
		size_t end = text.find(L' ', start);
		if (end == std::wstring::npos)
		{
			end = text.size();
		}
		const std::wstring word = text.substr(start, end - start);
		if (!word.empty())
		{
			const std::wstring joined = line.empty() ? word : line + L" " + word;
			if (!line.empty() && measure(joined) > width)
			{
				lines.push_back(line);
				line = word;
			}
			else
			{
				line = joined;
			}
		}
		start = end + 1;
	}
	if (!line.empty() || lines.empty())
	{
		lines.push_back(line);
	}
	return lines;
}

// Whether the panel shows, which tab it shows and whether it holds the keyboard.
struct GenOnlineInGamePanelState
{
	Bool open;
	GenOnlineInGamePanelTab tab;
	Bool keyboard;
};

// The key of a tab opens a closed panel on it with the keyboard, switches an open panel to it and closes an open panel that
// already shows it. An open panel without the keyboard takes the keyboard back instead of closing.
inline GenOnlineInGamePanelState GenOnlineInGamePanelPressTab(GenOnlineInGamePanelState state, GenOnlineInGamePanelTab pressed)
{
	GenOnlineInGamePanelState next = { TRUE, pressed, TRUE };
	if (state.open && state.keyboard && state.tab == pressed)
	{
		next.open = FALSE;
		next.keyboard = FALSE;
	}
	return next;
}

// Who holds the keyboard while the panel shows.
enum GenOnlineKeyboardHolder
{
	GENONLINE_KEYBOARD_NOBODY,
	GENONLINE_KEYBOARD_PANEL,
	GENONLINE_KEYBOARD_TEXT_FIELD,
	GENONLINE_KEYBOARD_OTHER_WINDOW,
};

// The open panel holds the keyboard. It leaves it to a text field and to a modal screen such as the quit menu, and takes it back
// from any other window, such as a list box that keeps the focus after a click.
inline Bool GenOnlineInGamePanelTakesKeyboard(Bool open, GenOnlineKeyboardHolder holder, Bool modalShown)
{
	return open && !modalShown && (holder == GENONLINE_KEYBOARD_NOBODY || holder == GENONLINE_KEYBOARD_OTHER_WINDOW);
}

// Enter, Space and Escape act on the release, and a release acts only after its press reached the panel, so the Enter that sends a
// chat line or the Escape that closes the quit menu opens or closes nothing in the panel. pressed holds the key of the last press
// that reached the panel, 0 for none.
inline Bool GenOnlineInGamePanelReleaseActs(UnsignedByte& pressed, UnsignedByte key, Bool down)
{
	const Bool acts = !down && pressed == key;
	if (down || acts)
	{
		pressed = down ? key : 0;
	}
	return acts;
}

// Moves the keyboard focus by step over the rows of a tab, where -1 is the tab strip. Rows that take no focus are skipped, a
// step above the first focusable row reaches the tab strip and a step below the last one keeps the focus where it is.
inline Int GenOnlineInGamePanelStepFocus(const Bool* focusable, Int count, Int current, Int step)
{
	for (Int index = current + step; index >= 0 && index < count; index += step)
	{
		if (focusable[index])
		{
			return index;
		}
	}
	return step < 0 ? -1 : current;
}

// Where the panel shows and how tall its page of rows is, in screen pixels.
struct GenOnlineInGamePanelPlacement
{
	Int top;
	Int pageHeight;
};

// The page is as tall as the content of the open tab. A panel that would reach past limit moves up from wantedTop until it fits
// and scrolls its page only when the content is taller than the space above limit. A panel the player put below limit, where
// minimumPage no longer fits above it, reaches down to screenBottom instead.
inline GenOnlineInGamePanelPlacement GenOnlineInGamePanelPlace(Int wantedTop, Int stripHeight, Int contentHeight, Int minimumPage, Int limit, Int screenBottom)
{
	if (wantedTop + stripHeight + minimumPage > limit)
	{
		limit = screenBottom;
	}
	GenOnlineInGamePanelPlacement placement;
	const Int space = limit - stripHeight;
	placement.pageHeight = contentHeight < space ? contentHeight : space;
	if (placement.pageHeight < minimumPage)
	{
		placement.pageHeight = minimumPage;
	}
	placement.top = wantedTop;
	if (placement.top + stripHeight + placement.pageHeight > limit)
	{
		placement.top = limit - stripHeight - placement.pageHeight;
	}
	if (placement.top < 0)
	{
		placement.top = 0;
	}
	return placement;
}

// Opens the panel on the Communicator tab with the conversation of a DM peer or a group key.
void GenOnlineInGamePanelOpenConversation(int64_t key);

// TRUE during a match or replay, where the panel replaces the menu communicator and the Diplomacy screen.
Bool GenOnlineInGamePanelIsAvailable();

// Opens the panel on the tab, switches to it, or closes the panel when the tab is already open.
// While the interface is hidden it shows the interface again instead.
void GenOnlineInGamePanelToggle(GenOnlineInGamePanelTab tab);

// Gives the keyboard back to the open panel when GenOnlineInGamePanelTakesKeyboard says so. The window system calls it before
// every key because other windows, such as the control bar on a selection change, clear the focus between two engine updates.
void GenOnlineInGamePanelClaimKeyboard();

// Runs once per engine update and applies the saved default view once per match.
void GenOnlineInGamePanelUpdate();

// Moves the camera by one step of the Quick Options tab. A positive direction raises the pitch or zooms out.
void GenOnlineInGamePanelStepPitch(Int direction);
void GenOnlineInGamePanelStepZoom(Int direction);

// Moves the camera to the view saved by Save as default. FALSE when no view is saved.
Bool GenOnlineInGamePanelApplyDefaultView();

// Hides the control bar with the radar, the panel, every other window, the messages, the overlays and the unit icons, leaving
// the 3D view, or shows again what was visible before.
void GenOnlineInGamePanelToggleInterface();

// TRUE while the panel hides the interface and the unit icons.
Bool GenOnlineInGamePanelIsInterfaceHidden();
