#pragma once

class GameWindow;

// The side of the square top bar buttons in 800x600 layout units, shared by the communicator, the settings cog and the game setup edit button.
constexpr int GENONLINE_TOP_BAR_BUTTON_SIZE = 28;

// The dock in the top right of the ruler on the online screens: the communicator button with the unread conversations and friend requests, a presence dot and the display name that open a downward mini profile with the persona, the name and its edit field, the stats, the presence statuses, the profile and sign out.
void GenOnlineUserSectionShow(GameWindow *parent);
void GenOnlineUserSectionHide();

// The right edge of the communicator button and the bottom of the dock, where the communicator window drops from. FALSE while no dock shows.
bool GenOnlineDockGetCommunicatorAnchor(int *right, int *top);

// Closes the dock menus.
void GenOnlineDockCloseWindows();

// TRUE for the communicator button of the dock.
bool GenOnlineDockIsCommunicatorButton(const GameWindow *window);
