#pragma once

class GameWindow;

// The lobby windows each dock section moves and sizes.
struct GenOnlineLobbyDockWindows
{
	GameWindow *search = nullptr;		///< games: the search field over the list
	GameWindow *filters = nullptr;		///< games: the Filters button right of the search field, optional
	GameWindow *gameList = nullptr;		///< games: the panel that holds the header cells and the list
	GameWindow *gameListBox = nullptr;
	GameWindow *gameListHead = nullptr;	///< games: a strip over the list in its own height, optional
	GameWindow *rooms = nullptr;		///< players: the room picker over the list, optional
	GameWindow *players = nullptr;
	GameWindow *chat = nullptr;
	GameWindow *chatEntry = nullptr;	///< chat: the field under the list
	GameWindow *chatSend = nullptr;		///< chat: the send button right of the field
};

// Lays out the sections from the saved layout and adds the drag headers and the splitters.
void GenOnlineLobbyDockCreate(const GenOnlineLobbyDockWindows &windows);
/// Keeps the drag handles and splitters above a combo box that raised itself on opening.
void GenOnlineLobbyDockRaiseHandles();
void GenOnlineLobbyDockDestroy();
