#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineLobbyDockMenu.h"
#include "GameClient/GenOnlineLobbyDock.h"

#include "Common/GOUIColors.h"
#include "GameClient/Display.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GameSpy/LobbyUtils.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"

namespace
{
// Layout sizes in 800x600 units, every size and gap a multiple of 4 like the layout grid.
constexpr Int HANDLE = 16;			///< the drag handle square over the top left corner of each section, shown while the mouse is over that corner
constexpr Int FIELD = 20;			///< the search field
constexpr Int FILTERS = 76;			///< the Filters button right of the search field
constexpr Int ENTRY = FIELD;		///< the chat field and its send button, as tall as every other field
constexpr Int GAP = 8;				///< between sections, where the splitters sit, and between the parts of a section
constexpr Int MIN_SECTION = 100;
constexpr Int OUTER_MARGIN = 16;	///< a drop this close to the border of the dock area spans that whole side
constexpr Int DRAG_START = 4;		///< screen pixels the mouse moves before a press on a drag handle starts a drag
constexpr UnsignedInt DOUBLE_CLICK_MS = 400;

GenOnlineLobbyDockWindows s_windows;
GameWindow *s_container = nullptr;
GameWindow *s_headers[LOBBY_DOCK_SECTION_COUNT] = {};
GameWindow *s_splitters[LOBBY_DOCK_SECTION_COUNT - 1] = {};
GameWindow *s_preview = nullptr;

GenOnlineLobbyDockNode s_root;
GenOnlineLobbyDockRect s_area;
GenOnlineLobbyDockPlacement s_placement;
Int s_gameListHeaderHeight = 0;
Int s_gameListHeadHeight = 0;
Int s_sendWidth = 0;

Int s_dragSection = -1;
Bool s_dragging = FALSE;
Int s_pressX = 0;
Int s_pressY = 0;
Int s_dropTarget = -1;
GenOnlineLobbyDockEdge s_dropEdge = LOBBY_DOCK_EDGE_NONE;
Int s_dragSplitter = -1;
GenOnlineLobbyDockRect s_dragSplitterArea;
GenOnlineLobbyDockNode s_dragSplitterRoot;	///< the layout the splitter drag applies on release
Int s_lastClickSection = -1;
UnsignedInt s_lastClickTime = 0;

Int scaled(Int units)
{
	return GameWindowManager::winScaleLayoutSize(units);
}

// A splitter position on the 4 unit layout grid, counted from the start of the area it divides.
Int snapToGrid(Int position, Int start)
{
	const Int screen = GameWindowManager::winLayoutScreenHeight();
	if (screen <= 0)
	{
		return position;
	}
	const Int units = ((position - start) * 600 + screen * 2) / (screen * 4) * 4;
	return start + scaled(units);
}

GenOnlineLobbyDockRect screenRect(GameWindow *window)
{
	GenOnlineLobbyDockRect rect;
	Int width, height;
	window->winGetScreenPosition(&rect.left, &rect.top);
	window->winGetSize(&width, &height);
	rect.right = rect.left + width;
	rect.bottom = rect.top + height;
	return rect;
}

void setScreenRect(GameWindow *window, Int x, Int y, Int width, Int height)
{
	if (window == nullptr)
	{
		return;
	}
	Int parentX = 0, parentY = 0;
	if (window->winGetParent() != nullptr)
	{
		window->winGetParent()->winGetScreenPosition(&parentX, &parentY);
	}
	window->winSetPosition(x - parentX, y - parentY);
	window->winSetSize((std::max)(width, 1), (std::max)(height, 1));
}

Color withAlpha(Color color, UnsignedByte alpha)
{
	UnsignedByte r, g, b, a;
	GameGetColorComponents(color, &r, &g, &b, &a);
	return GameMakeColor(r, g, b, alpha);
}

void placeSection(Int section, const GenOnlineLobbyDockRect &rect)
{
	const Int gap = scaled(GAP);
	const Int width = rect.width();
	Int y = rect.top;
	setScreenRect(s_headers[section], rect.left, rect.top, scaled(HANDLE), scaled(HANDLE));
	switch (section)
	{
	case LOBBY_DOCK_GAMES:
		if (s_windows.search == nullptr)
		{
			// the LAN lobby has no search field, its list starts at the top of the section
		}
		else if (s_windows.filters != nullptr)
		{
			const Int filtersWidth = (std::min)(scaled(FILTERS), width / 3);
			setScreenRect(s_windows.search, rect.left, y, width - filtersWidth - gap, scaled(FIELD));
			setScreenRect(s_windows.filters, rect.right - filtersWidth, y, filtersWidth, scaled(FIELD));
		}
		else
		{
			setScreenRect(s_windows.search, rect.left, y, width, scaled(FIELD));
		}
		if (s_windows.search != nullptr)
		{
			y += scaled(FIELD) + gap;
		}
		if (s_windows.gameListHead != nullptr)
		{
			setScreenRect(s_windows.gameListHead, rect.left, y, width, s_gameListHeadHeight);
			y += s_gameListHeadHeight;
		}
		setScreenRect(s_windows.gameList, rect.left, y, width, rect.bottom - y);
		setScreenRect(s_windows.gameListBox, rect.left, y + s_gameListHeaderHeight, width, rect.bottom - y - s_gameListHeaderHeight);
		break;
	case LOBBY_DOCK_PLAYERS:
		// The room picker sets the players under it, so it heads their section on the row of the search field.
		if (s_windows.rooms != nullptr)
		{
			setScreenRect(s_windows.rooms, rect.left, y, width, scaled(FIELD));
			y += scaled(FIELD) + gap;
		}
		setScreenRect(s_windows.players, rect.left, y, width, rect.bottom - y);
		break;
	case LOBBY_DOCK_CHAT:
	{
		const Int entryTop = rect.bottom - scaled(ENTRY);
		setScreenRect(s_windows.chat, rect.left, y, width, entryTop - gap - y);
		setScreenRect(s_windows.chatEntry, rect.left, entryTop, width - s_sendWidth - gap, scaled(ENTRY));
		setScreenRect(s_windows.chatSend, rect.right - s_sendWidth, entryTop, s_sendWidth, scaled(ENTRY));
		break;
	}
	default:
		break;
	}
}

void relayout()
{
	s_placement = GenOnlineLobbyDockPlacement();
	GenOnlineLobbyDockPlace(s_root, s_area, scaled(GAP), s_placement);
	for (Int section = 0; section < LOBBY_DOCK_SECTION_COUNT; ++section)
	{
		placeSection(section, s_placement.sections[section]);
	}
	for (Int i = 0; i < LOBBY_DOCK_SECTION_COUNT - 1; ++i)
	{
		if (s_splitters[i] != nullptr && i < (Int)s_placement.splitters.size())
		{
			const GenOnlineLobbyDockRect &rect = s_placement.splitters[i].rect;
			setScreenRect(s_splitters[i], rect.left, rect.top, rect.width(), rect.height());
			// The window manager shows the resize cursor its name asks for.
			s_splitters[i]->winGetInstanceData()->m_decoratedNameString = s_placement.splitters[i].stacked
				? "GenOnlineLobbyDock:CursorResizeVertical" : "GenOnlineLobbyDock:CursorResizeHorizontal";
		}
	}
	GenOnlineAlignGameListHeaders();
}

void saveLayout()
{
	const nlohmann::json layout = GenOnlineLobbyDockToJson(s_root);
	// The default layout saves as no layout, so a later default reaches players who never changed theirs.
	GenOnlineServicesManager::Settings.Lobby_SetLayout(layout == GenOnlineLobbyDockToJson(GenOnlineLobbyDockDefault()) ? std::string() : layout.dump());
}

Int sectionOf(GameWindow *window, GameWindow *const *windows, Int count)
{
	for (Int i = 0; i < count; ++i)
	{
		if (windows[i] == window)
		{
			return i;
		}
	}
	return -1;
}

void updateDrop(Int x, Int y)
{
	s_dropTarget = -1;
	s_dropEdge = GenOnlineLobbyDockOuterZone(s_area, x, y, scaled(OUTER_MARGIN));
	GenOnlineLobbyDockRect preview = s_area;
	if (s_dropEdge != LOBBY_DOCK_EDGE_NONE)
	{
		preview = GenOnlineLobbyDockPreview(s_area, s_dropEdge, 0.35f);
	}
	else
	{
		for (Int section = 0; section < LOBBY_DOCK_SECTION_COUNT; ++section)
		{
			const GenOnlineLobbyDockRect &rect = s_placement.sections[section];
			const GenOnlineLobbyDockEdge edge = GenOnlineLobbyDockZone(rect, x, y);
			if (edge != LOBBY_DOCK_EDGE_NONE && section != s_dragSection)
			{
				s_dropTarget = section;
				s_dropEdge = edge;
				preview = GenOnlineLobbyDockPreview(rect, edge, 0.5f);
				break;
			}
		}
	}
	if (s_preview == nullptr)
	{
		return;
	}
	if (s_dropEdge == LOBBY_DOCK_EDGE_NONE)
	{
		s_preview->winHide(TRUE);
		return;
	}
	setScreenRect(s_preview, preview.left, preview.top, preview.width(), preview.height());
	s_preview->winHide(FALSE);
	s_preview->winBringToTop();
}

WindowMsgHandledType headerInput(GameWindow *window, UnsignedInt msg, WindowMsgData, WindowMsgData)
{
	const Int section = sectionOf(window, s_headers, LOBBY_DOCK_SECTION_COUNT);
	const MouseIO *mouse = TheMouse->getMouseStatus();
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	{
		// The window system turns a double click into a second press, so two quick presses on one header reset the layout.
		const UnsignedInt now = mouse->time;
		if (section == s_lastClickSection && now - s_lastClickTime < DOUBLE_CLICK_MS)
		{
			s_lastClickSection = -1;
			s_root = GenOnlineLobbyDockDefault();
			relayout();
			saveLayout();
			return MSG_HANDLED;
		}
		s_lastClickSection = section;
		s_lastClickTime = now;
		s_dragSection = section;
		s_dragging = FALSE;
		s_pressX = mouse->pos.x;
		s_pressY = mouse->pos.y;
		TheWindowManager->winCapture(window);
		return MSG_HANDLED;
	}
	case GWM_LEFT_DRAG:
		if (s_dragSection < 0)
		{
			return MSG_IGNORED;
		}
		if (!s_dragging && abs(mouse->pos.x - s_pressX) + abs(mouse->pos.y - s_pressY) < DRAG_START)
		{
			return MSG_HANDLED;
		}
		s_dragging = TRUE;
		updateDrop(mouse->pos.x, mouse->pos.y);
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (s_dragSection < 0)
		{
			return MSG_IGNORED;
		}
		TheWindowManager->winRelease(window);
		if (s_preview != nullptr)
		{
			s_preview->winHide(TRUE);
		}
		if (s_dragging)
		{
			s_lastClickSection = -1;
		}
		if (s_dragging && GenOnlineLobbyDockMove(s_root, s_dragSection, s_dropTarget, s_dropEdge))
		{
			relayout();
			saveLayout();
		}
		s_dragSection = -1;
		s_dragging = FALSE;
		return MSG_HANDLED;
	default:
		return MSG_IGNORED;
	}
}

void headerDraw(GameWindow *window, WinInstanceData *)
{
	const Int section = sectionOf(window, s_headers, LOBBY_DOCK_SECTION_COUNT);
	if (section < 0)
	{
		return;
	}
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const GenOnlineLobbyDockRect rect = screenRect(window);
	const Bool hot = s_dragSection == section || rect.contains(mouse->pos.x, mouse->pos.y);
	if (!hot)
	{
		return;
	}
	const Color fill = GameMakeColor(43, 52, 184, 191);
	const Color edge = GOUIColor(GOUICOLOR_TOOLTIP_BORDER, GameMakeColor(125, 134, 255, 255));
	const Color grip = GOUIColor(GOUICOLOR_HILITE, GameMakeColor(186, 255, 12, 255));
	TheDisplay->drawFillRect(rect.left, rect.top, rect.width(), rect.height(), fill);
	TheDisplay->drawOpenRect(rect.left, rect.top, rect.width(), rect.height(), (Real)(std::max)(1, scaled(1)), edge);
	const Int dot = (std::max)(1, scaled(2));
	const Int step = dot * 2;
	const Int left = rect.left + (rect.width() - step - dot) / 2;
	const Int top = rect.top + (rect.height() - 2 * step - dot) / 2;
	for (Int column = 0; column < 2; ++column)
	{
		for (Int row = 0; row < 3; ++row)
		{
			TheDisplay->drawFillRect(left + column * step, top + row * step, dot, dot, grip);
		}
	}
}

WindowMsgHandledType splitterInput(GameWindow *window, UnsignedInt msg, WindowMsgData, WindowMsgData)
{
	const Int splitter = sectionOf(window, s_splitters, LOBBY_DOCK_SECTION_COUNT - 1);
	const MouseIO *mouse = TheMouse->getMouseStatus();
	switch (msg)
	{
	case GWM_LEFT_DOWN:
		if (splitter < 0 || splitter >= (Int)s_placement.splitters.size())
		{
			return MSG_IGNORED;
		}
		s_dragSplitter = splitter;
		s_dragSplitterArea = s_placement.splitters[splitter].area;
		s_dragSplitterRoot = s_root;
		TheWindowManager->winCapture(window);
		return MSG_HANDLED;
	case GWM_LEFT_DRAG:
		if (s_dragSplitter < 0)
		{
			return MSG_IGNORED;
		}
	{
		// Only the splitter follows the mouse, because resizing the lists on every move makes the drag stutter.
		GenOnlineLobbyDockDragSplitter(s_dragSplitterRoot, s_dragSplitter, s_dragSplitterArea,
			s_placement.splitters[s_dragSplitter].stacked ? snapToGrid(mouse->pos.y, s_dragSplitterArea.top) : snapToGrid(mouse->pos.x, s_dragSplitterArea.left),
			scaled(MIN_SECTION), scaled(GAP));
		GenOnlineLobbyDockPlacement placement;
		GenOnlineLobbyDockPlace(s_dragSplitterRoot, s_area, scaled(GAP), placement);
		const GenOnlineLobbyDockRect &rect = placement.splitters[s_dragSplitter].rect;
		setScreenRect(window, rect.left, rect.top, rect.width(), rect.height());
		return MSG_HANDLED;
	}
	case GWM_LEFT_UP:
		if (s_dragSplitter < 0)
		{
			return MSG_IGNORED;
		}
		TheWindowManager->winRelease(window);
		s_dragSplitter = -1;
		s_root = s_dragSplitterRoot;
		relayout();
		saveLayout();
		return MSG_HANDLED;
	default:
		return MSG_IGNORED;
	}
}

void splitterDraw(GameWindow *window, WinInstanceData *)
{
	const Int splitter = sectionOf(window, s_splitters, LOBBY_DOCK_SECTION_COUNT - 1);
	const GenOnlineLobbyDockRect rect = screenRect(window);
	const MouseIO *mouse = TheMouse->getMouseStatus();
	if (splitter < 0)
	{
		return;
	}
	const Bool dragging = s_dragSplitter == splitter;
	if (!dragging && !rect.contains(mouse->pos.x, mouse->pos.y))
	{
		return;
	}
	const Color color = dragging ? GOUIColor(GOUICOLOR_TOOLTIP_BORDER, GameMakeColor(125, 134, 255, 255))
		: GOUIColor(GOUICOLOR_LINE_HILITE, GameMakeColor(84, 95, 255, 255));
	const Int thickness = (std::max)(2, scaled(2));
	if (rect.width() > rect.height())
	{
		TheDisplay->drawFillRect(rect.left, rect.top + (rect.height() - thickness) / 2, rect.width(), thickness, color);
	}
	else
	{
		TheDisplay->drawFillRect(rect.left + (rect.width() - thickness) / 2, rect.top, thickness, rect.height(), color);
	}
}

void previewDraw(GameWindow *window, WinInstanceData *)
{
	const GenOnlineLobbyDockRect rect = screenRect(window);
	const Color line = GOUIColor(GOUICOLOR_LINE_HILITE, GameMakeColor(74, 108, 230, 255));
	TheDisplay->drawFillRect(rect.left, rect.top, rect.width(), rect.height(), withAlpha(line, 64));
	TheDisplay->drawOpenRect(rect.left, rect.top, rect.width(), rect.height(), 2.0f, line);
}

GameWindow *createChild(UnsignedInt status, GameWinInputFunc input, GameWinDrawFunc draw)
{
	GameWindow *window = TheWindowManager->winCreate(s_container, status, 0, 0, 1, 1, nullptr, nullptr);
	if (window != nullptr)
	{
		if (input != nullptr)
		{
			window->winSetInputFunc(input);
		}
		window->winSetDrawFunc(draw);
	}
	return window;
}
}

void GenOnlineLobbyDockCreate(const GenOnlineLobbyDockWindows &windows)
{
	GenOnlineLobbyDockDestroy();
	GameWindow *const required[] = { windows.gameList, windows.gameListBox, windows.players,
		windows.chat, windows.chatEntry, windows.chatSend };
	for (GameWindow *window : required)
	{
		if (window == nullptr)
		{
			return;
		}
	}
	s_windows = windows;
	s_container = windows.players->winGetParent();

	// The dock area is the space the layout gives the sections.
	s_area = screenRect(windows.gameList);
	for (GameWindow *window : required)
	{
		const GenOnlineLobbyDockRect rect = screenRect(window);
		s_area.left = (std::min)(s_area.left, rect.left);
		s_area.top = (std::min)(s_area.top, rect.top);
		s_area.right = (std::max)(s_area.right, rect.right);
		s_area.bottom = (std::max)(s_area.bottom, rect.bottom);
	}
	s_gameListHeaderHeight = screenRect(windows.gameListBox).top - screenRect(windows.gameList).top;
	s_gameListHeadHeight = windows.gameListHead != nullptr ? screenRect(windows.gameListHead).height() : 0;
	s_sendWidth = screenRect(windows.chatSend).width();

	s_root = GenOnlineLobbyDockDefault();
	const std::string &saved = GenOnlineServicesManager::Settings.Lobby_Layout();
	if (!saved.empty())
	{
		GenOnlineLobbyDockNode read;
		if (GenOnlineLobbyDockFromJson(nlohmann::json::parse(saved, nullptr, false), read))
		{
			s_root = read;
		}
	}

	// Each drag handle and splitter takes input only over its own square or gap, so the lists keep every other click.
	for (Int section = 0; section < LOBBY_DOCK_SECTION_COUNT; ++section)
	{
		s_headers[section] = createChild(WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, headerInput, headerDraw);
		if (s_headers[section] != nullptr)
		{
			s_headers[section]->winGetInstanceData()->m_decoratedNameString = "GenOnlineLobbyDock:CursorMove";
		}
	}
	for (Int i = 0; i < LOBBY_DOCK_SECTION_COUNT - 1; ++i)
	{
		s_splitters[i] = createChild(WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, splitterInput, splitterDraw);
	}
	s_preview = createChild(WIN_STATUS_NO_INPUT, nullptr, previewDraw);
	if (s_preview != nullptr)
	{
		s_preview->winHide(TRUE);
	}
	relayout();
}

void GenOnlineLobbyDockRaiseHandles()
{
	if (s_container == nullptr || s_headers[0] == nullptr)
	{
		return;
	}
	GameWindow *front = s_container->winGetChild();
	if (front == s_preview)
	{
		return;
	}
	for (GameWindow *window : s_headers)
	{
		if (window == front)
		{
			return;
		}
	}
	for (GameWindow *window : s_splitters)
	{
		if (window != nullptr)
		{
			window->winBringToTop();
		}
	}
	for (GameWindow *window : s_headers)
	{
		if (window != nullptr)
		{
			window->winBringToTop();
		}
	}
}

void GenOnlineLobbyDockDestroy()
{
	GameWindow *capture = TheWindowManager != nullptr ? TheWindowManager->winGetCapture() : nullptr;
	for (GameWindow *&window : s_headers)
	{
		if (window != nullptr)
		{
			if (capture == window)
			{
				TheWindowManager->winRelease(window);
			}
			TheWindowManager->winDestroy(window);
			window = nullptr;
		}
	}
	for (GameWindow *&window : s_splitters)
	{
		if (window != nullptr)
		{
			if (capture == window)
			{
				TheWindowManager->winRelease(window);
			}
			TheWindowManager->winDestroy(window);
			window = nullptr;
		}
	}
	if (s_preview != nullptr)
	{
		TheWindowManager->winDestroy(s_preview);
		s_preview = nullptr;
	}
	s_windows = GenOnlineLobbyDockWindows();
	s_container = nullptr;
	s_dragSection = -1;
	s_dragging = FALSE;
	s_dragSplitter = -1;
}
