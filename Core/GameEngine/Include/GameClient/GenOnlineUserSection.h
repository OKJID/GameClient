#pragma once

class GameWindow;

// The dock in the bottom right of the ruler on the online screens: the communicator button with the unread conversations and friend requests, a presence dot and the display name that open an upward mini profile with the persona, the name and its edit field, the stats, the presence statuses, the profile and sign out, with a tab for every open private conversation left of the communicator button.
void GenOnlineUserSectionShow(GameWindow *parent);
void GenOnlineUserSectionHide();

// Screen rectangle left of the communicator button that is kept free for the conversation tabs, valid once the dock has drawn.
void GenOnlineDockGetChatArea(int *left, int *top, int *right, int *bottom);

// The right edge of the communicator button and the top of the dock, where the communicator window rises from. FALSE while no dock shows.
bool GenOnlineDockGetCommunicatorAnchor(int *right, int *top);

// Sinks the open conversation window and closes the dock menus, so only one dock window is up at a time.
void GenOnlineDockCloseWindows();
