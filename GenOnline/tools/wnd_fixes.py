"""Per-layout rect overrides for GenOnline/tools/genonline_wnd_layouts.py.

FIXES maps a layout's archive path to {window NAME: (x0, y0, x1, y1)} in 800x600 units. The rects
are absolute and applied after every rule; descendants move along, and the rules never move these
windows. Add an entry only for what the rules cannot decide, after a screenshot review.

HEADINGS maps a layout's archive path to {heading NAME: column NAME}. After every rule and override
the heading moves sideways, keeping its width, so its left edge is the column window's final left edge.

LIST_HEADERS maps a layout's archive path to {list NAME: {"cells": (header NAME or None per list column), "corner":
NAME, "arrow": NAME}}, corner optional. Every pass the cells sit on the list top over their columns, None for a column
without a header (always for a 0% column), which widens the cell before it, the corner cell over the scroll bar and the sort arrow inside the first sorting
cell; the rules never move them.
"""

def _setup_rects(zero_hour=True):
    """Layout G2 of the online game setup screen: the player rows and the chat on the left, the Game panel on the right, the
    buttons at the retail width. The icon cell is the ping window, the accept markers stay hidden, the kick and ban buttons sit right of the team.
    The Game panel holds a fixed grid of options and the status list under the map. Generals has no starting cash, superweapon or army controls."""
    p = "GameSpyGameOptionsMenu.wnd:"
    rects = {
        p + "StaticTextPlayers": (85, 85, 213, 109),
        p + "StaticTextColor": (217, 85, 293, 109),
        p + "StaticTextFaction": (297, 85, 417, 109),
        p + "StaticTextTeam": (421, 85, 483, 109),
        p + "ListboxChatWindowGameSpyGameSetup": (47, 309, 531, 480),
        p + "TextEntryChat": (47, 486, 497, 511),
        p + "ButtonEmote": (501, 486, 531, 511),
        p + "ButtonStart": (47, 517, 219, 553),
        p + "ButtonBack": (581, 517, 753, 553),
        p + "PanelGame": (537, 85, 753, 511),
        p + "StaticTextMapPreview": (545, 89, 745, 109),
        p + "ButtonEditLobby": (727, 48, 751, 72),
        p + "MapWindow": (560, 113, 730, 283),
        p + "TextEntryMapDisplay": (545, 286, 745, 310),
        p + "ButtonSelectMap": (545, 313, 745, 337),
    }
    # the options under SELECT MAP are a fixed grid of two columns, Generals keeps the camera height in the left one
    left, right = (545, 643), (647, 745)
    camera = left if not zero_hour else right
    rects[p + "MaxCameraHeightLabel"] = (camera[0], 343, camera[1], 359)
    rects[p + "TextEntryMaxCameraHeight"] = (camera[0], 361, camera[1], 381)
    # the check boxes stack under the cash and camera row, the status list takes the rest of the panel
    checks = 407
    if zero_hour:
        rects[p + "StartingCashLabel"] = (left[0], 343, left[1], 359)
        rects[p + "ComboBoxStartingCash"] = (left[0], 361, left[1], 381)
        rects[p + "CheckboxLimitSuperweapons"] = (545, 387, 745, 405)
        rects[p + "CheckBoxLimitArmies"] = (545, 407, 745, 425)
        checks = 427
    rects[p + "CheckBoxUseStats"] = (545, 387, 745, 405)
    rects[p + "CheckBoxAllowObservers"] = (545, checks, 745, checks + 18)
    rects[p + "ListboxInfo"] = (545, checks + 24, 745, 503)
    for i in range(8):
        top = 111 + i * 24
        rects[p + f"GenericPing{i}"] = (47, top, 81, top + 20)
        rects[p + f"StaticTextPlayer{i}"] = (85, top, 213, top + 20)
        rects[p + f"ComboBoxPlayer{i}"] = (85, top, 213, top + 20)
        rects[p + f"ComboBoxColor{i}"] = (217, top, 293, top + 20)
        rects[p + f"ComboBoxPlayerTemplate{i}"] = (297, top, 417, top + 20)
        rects[p + f"ComboBoxTeam{i}"] = (421, top, 483, top + 20)
        rects[p + f"ButtonKick{i}"] = (487, top, 507, top + 20)
        rects[p + f"ButtonBan{i}"] = (511, top, 531, top + 20)
    return rects


# the Generals retail layout has none of the Zero Hour only controls, which the generator adds after the overrides
_GENERALS_ADDED = {"CheckBoxUseStats", "CheckboxLimitSuperweapons", "CheckBoxLimitArmies", "ComboBoxStartingCash", "StartingCashLabel",
                   "MaxCameraHeightLabel", "CheckBoxAllowObservers"}


# the army stats of the welcome screen: a grid with one column per side, the base army on the first row and its generals
# under it in Zero Hour, the three sides alone in Generals. WELCOME_COMMUNITY holds the rects both games share.
WELCOME_ARMIES = (("USA", "AmericaSuperWeaponGeneral", "AmericaLaserGeneral", "AmericaAirForceGeneral"),
                  ("China", "ChinaTankGeneral", "ChinaInfantryGeneral", "ChinaNukeGeneral"),
                  ("GLA", "GLAToxinGeneral", "GLADemolitionGeneral", "GLAStealthGeneral"))
WELCOME_COLUMN = (47, 277)          # left and right edge of the stats column at the left of the message box
WELCOME_BUTTONS = (603, 753)        # left and right edge of the button column at the right of the message box
WELCOME_GRID_TOP, WELCOME_GRID_PITCH, WELCOME_CELL = 291, (75, 36), (72, 32)
WELCOME_RANK_CARD = (147, 255)      # top and bottom of the rank card under the online counts
WELCOME_BUTTON_HEIGHT, WELCOME_BUTTON_GAP = 36, 6
WELCOME_ROW_BOTTOM, WELCOME_TOP = 135, 141  # bottom of the logo and counts row and top of the columns under it


def _welcome_cell(column, row):
    left, top = WELCOME_COLUMN[0] + 4 + WELCOME_GRID_PITCH[0] * column, WELCOME_GRID_TOP + WELCOME_GRID_PITCH[1] * row
    return (left, top, left + WELCOME_CELL[0], top + WELCOME_CELL[1])


def _welcome_panel(rows):
    return (WELCOME_COLUMN[0], WELCOME_GRID_TOP - 8, WELCOME_COLUMN[1], WELCOME_GRID_TOP + WELCOME_GRID_PITCH[1] * (rows - 1) + WELCOME_CELL[1] + 6)


def _welcome_button(top):
    return (WELCOME_BUTTONS[0], top, WELCOME_BUTTONS[1], top + WELCOME_BUTTON_HEIGHT)


WELCOME_COMMUNITY = {
    "StaticTextCommunity": (WELCOME_COLUMN[0], 259, WELCOME_COLUMN[1], 281),
    "CommunityInfoParent": _welcome_panel(1),
    **{"Percent" + names[0]: _welcome_cell(column, 0) for column, names in enumerate(WELCOME_ARMIES)},
}


def _welcome_rects(zero_hour):
    """Layout of the welcome screen: a row under the title with the logo and the online counts across the full width, and under
    it three columns, the rank card and the army stats at the left, the message box in the middle, and Quick Match, Custom
    Match, My Persona and Options at the top of the right column with Main Menu at its foot. The Generals side boxes are not
    in its retail layout, the generator places them at WELCOME_COMMUNITY."""
    p = "WOLWelcomeMenu.wnd:"
    rects = {
        p + "StaticTextNumPlayersOnline": (WELCOME_COLUMN[0], 89, WELCOME_BUTTONS[1], WELCOME_ROW_BOTTOM),
        p + "InfoListbox": (WELCOME_COLUMN[1] + 6, WELCOME_TOP, WELCOME_BUTTONS[0] - 6, 553),
        p + "ButtonQuickMatch": _welcome_button(WELCOME_TOP),
        p + "ButtonCustomMatch": _welcome_button(WELCOME_TOP + WELCOME_BUTTON_HEIGHT + WELCOME_BUTTON_GAP),
        p + "ButtonMyInfo": _welcome_button(WELCOME_TOP + 2 * (WELCOME_BUTTON_HEIGHT + WELCOME_BUTTON_GAP)),
        p + "ButtonOptions": _welcome_button(WELCOME_TOP + 3 * (WELCOME_BUTTON_HEIGHT + WELCOME_BUTTON_GAP)),
        p + "ButtonBack": _welcome_button(553 - WELCOME_BUTTON_HEIGHT),
        p + "RankCard": (WELCOME_COLUMN[0], WELCOME_RANK_CARD[0], WELCOME_COLUMN[1], WELCOME_RANK_CARD[1]),
    }
    rows = len(WELCOME_ARMIES[0]) if zero_hour else 1
    rects[p + "PlayerInfoParent"] = (WELCOME_COLUMN[0], WELCOME_TOP, WELCOME_COLUMN[1], _welcome_panel(rows)[3] + 6)
    if not zero_hour:
        return rects
    rects.update({p + name: rect for name, rect in WELCOME_COMMUNITY.items()})
    rects[p + "CommunityInfoParent"] = _welcome_panel(rows)
    for column, names in enumerate(WELCOME_ARMIES):
        for row, name in enumerate(names):
            rects[p + "Percent" + name] = _welcome_cell(column, row)
    return rects


# the quick match queue count takes the slot of the hidden buddies button beside Start and Widen
QUICKMATCH_RECTS = {"WOLQuickMatchMenu.wnd:StaticTextQueue": (329, 515, 461, 547)}


def _communicator_rects():
    """The communicator: one window the code draws and moves above the communicator button of the dock when it opens,
    so the layout only holds the window at its rect while no dock shows."""
    return {"WOLBuddyOverlay.wnd:BuddyMenuParent": (331, 36, 759, 356)}


def _staff_rows(menu, left, right, top, frame):
    """The Kick, Mute and Ban rows the generator adds under the retail rows of a player menu, and the menu frame grown to hold them."""
    p = menu + ".wnd:"
    rects = {p + "ParentRightClick": (frame[0], frame[1], frame[2], top + 3 * 24 + 4)}
    for i, button in enumerate(("ButtonKick", "ButtonMute", "ButtonBan")):
        rects[p + button] = (left, top + i * 24, right, top + i * 24 + 20)
    return rects


def _map_source_tabs(menu):
    """The map source tabs of a map select menu: one row of equal tabs as wide as the search field above it, sharing their edges like
    the Options menu tabs, at the Options tab height."""
    tabs = ("All", "Official", "User", "Favourites", "QuickMatch")
    return {f"{menu}.wnd:ButtonTabMaps{tab}": (140 + 66 * i, 168, 206 + 66 * i, 192) for i, tab in enumerate(tabs)}


FIXES = {
    "Window/Menus/WOLMapSelectMenu.wnd": _map_source_tabs("WOLMapSelectMenu"),
    "Window/Menus/SkirmishMapSelectMenu.wnd": _map_source_tabs("SkirmishMapSelectMenu"),
    "Window/Menus/LanMapSelectMenu.wnd": _map_source_tabs("LanMapSelectMenu"),
    "Window/Menus/RCBuddiesMenu.wnd": _staff_rows("RCBuddiesMenu", 324, 412, 228, (320, 148, 416)),
    "Window/Menus/RCNonBuddiesMenu.wnd": _staff_rows("RCNonBuddiesMenu", 332, 420, 236, (328, 156, 424)),
    # the game speed slider rect reached 10 units below its row, centred on the row, its label and value box follow it
    "Window/Menus/SkirmishGameOptionsMenu.wnd": {
        "SkirmishGameOptionsMenu.wnd:SliderGameSpeed": (175, 335, 265, 362),
        # the select map button lines up with the map preview and its heading
        "SkirmishGameOptionsMenu.wnd:ButtonSelectMap": (582, 280, 746, 302),
        "SkirmishGameOptionsMenu.wnd:MapWindow": (582, 112, 746, 248),
    },
    "Window/Menus/GameSpyGameOptionsMenu.wnd": _setup_rects(),
    "Window/Menus/WOLWelcomeMenu.wnd": _welcome_rects(True),
    "Window/Menus/WOLQuickMatchMenu.wnd": QUICKMATCH_RECTS,
    "Window/Menus/WOLBuddyOverlay.wnd": _communicator_rects(),
    # layout E: the games list runs the full height, the sidebar holds the players under their header over the chat under its header, the chat entry and emote sit under the chat
    "Window/Menus/WOLCustomLobby.wnd": {
        "WOLCustomLobby.wnd:ParentGameListLarge": (47, 77, 491, 511),
        "WOLCustomLobby.wnd:ListboxGamesLarge": (47, 97, 491, 511),
        "WOLCustomLobby.wnd:ListboxPlayers": (497, 91, 753, 250),
        "WOLCustomLobby.wnd:ListboxChat": (497, 270, 753, 480),
        "WOLCustomLobby.wnd:TextEntryChat": (497, 486, 717, 511),
        "WOLCustomLobby.wnd:ButtonEmote": (723, 486, 753, 511),
        "WOLCustomLobby.wnd:TextEntrySearch": (47, 49, 491, 69),
    },
}

# the same overrides for the Generals layouts, which start from the Generals retail layouts: its score screen runs 30 units past the ruler,
# so the chat list shortens and the chat entry and the button row move up inside the frame
GENERALS_FIXES = {
    "Window/Menus/WOLWelcomeMenu.wnd": _welcome_rects(False),
    "Window/Menus/WOLQuickMatchMenu.wnd": QUICKMATCH_RECTS,
    "Window/Menus/GameSpyGameOptionsMenu.wnd": {k: v for k, v in _setup_rects(False).items() if k.split(":")[-1] not in _GENERALS_ADDED},
    "Window/Menus/ScoreScreen.wnd": {
        "ScoreScreen.wnd:ListboxChatWindowScoreScreen": (69, 387, 735, 480),
        "ScoreScreen.wnd:TextEntryChat": (68, 488, 696, 513),
        "ScoreScreen.wnd:ButtonEmote": (700, 488, 736, 512),
        "ScoreScreen.wnd:ButtonSaveReplay": (68, 518, 241, 554),
        "ScoreScreen.wnd:ButtonBuddy": (252, 518, 425, 554),
        "ScoreScreen.wnd:ButtonContinue": (436, 518, 609, 554),
        "ScoreScreen.wnd:ButtonOk": (620, 518, 748, 554),
    },
}

# the communicator buttons the user section in the ruler strip replaces, they stay in the layouts for the code's lookups but never show
HIDDEN_WINDOWS = {
    "Window/Menus/WOLWelcomeMenu.wnd": tuple("WOLWelcomeMenu.wnd:" + name for name in (
        "ButtonBuddies", "RankLine", "ProgressBarRank", "RankBorder", "WinRank", "StaticTextRank")),
    "Window/Menus/WOLQuickMatchMenu.wnd": ("WOLQuickMatchMenu.wnd:ButtonBuddies",),
    "Window/Menus/GameSpyGameOptionsMenu.wnd": ("GameSpyGameOptionsMenu.wnd:ButtonCommunicator",
                                                *(f"GameSpyGameOptionsMenu.wnd:ButtonAccept{i}" for i in range(8))),
    "Window/Menus/ScoreScreen.wnd": ("ScoreScreen.wnd:ButtonBuddy",),
    # the lobby list follows the service in real time, so the lobby has no refresh button
    # the game list hover cards show the game details, so the details panel never shows
    # the search field takes the whole width above the list, so the filter drop-down never shows
    "Window/Menus/WOLCustomLobby.wnd": ("WOLCustomLobby.wnd:ButtonRefresh", "WOLCustomLobby.wnd:ParentGameDetails",
                                        "WOLCustomLobby.wnd:ComboBoxLobbyFilter"),
}

# column headings of the game setup screens, left aligned over their player list column or map preview
HEADINGS = {
    "Window/Menus/LanGameOptionsMenu.wnd": {
        "LanGameOptionsMenu.wnd:StaticTextFaction": "LanGameOptionsMenu.wnd:ComboBoxPlayerTemplate0",
    },
    "Window/Menus/SkirmishGameOptionsMenu.wnd": {
        "SkirmishGameOptionsMenu.wnd:StaticTextPlayers": "SkirmishGameOptionsMenu.wnd:TextEntryPlayerName",
        "SkirmishGameOptionsMenu.wnd:StaticTextMapPreview": "SkirmishGameOptionsMenu.wnd:MapWindow",
    },
}

# GO signs in on the GameSpy login screen, only the backdrop, the frame, the title and the GO sign-in panel show there
BLANK_LAYOUTS = {
    "Window/Menus/GameSpyLoginProfile.wnd": (
        "GameSpyLoginProfile.wnd:Line",
        # the GO sign-in panel (GenOnline/tools/wnd_sources), WOLLoginMenu.cpp shows the windows of each sign-in state
        "GameSpyLoginProfile.wnd:StaticTextSignInStatus",
        "GameSpyLoginProfile.wnd:ButtonUseAnotherAccount",
        "GameSpyLoginProfile.wnd:ButtonCancel",
    ),
    # retail only pushes the quick login, GO keeps it blank with its backdrop, without the W3DMainMenuDraw strip
    "Window/Menus/GameSpyLoginQuick.wnd": ("GameSpyLoginQuick.wnd:WOLLoginMenuParent",),
}

# sort headers of the online game list, the columns follow the COLUMN_ enum in Core LobbyUtils.cpp
LIST_HEADERS = {
    "Window/Menus/WOLCustomLobby.wnd": {
        "WOLCustomLobby.wnd:ListboxGamesLarge": {
            # one continuous kit header strip on the list top: every cell draws the same fill and bottom line, labelled cells after the first add a faint divider
            "cells": (
                "WOLCustomLobby.wnd:StaticTextHeaderLogo",  # the game logo
                "WOLCustomLobby.wnd:ButtonHeaderName",
                "WOLCustomLobby.wnd:ButtonHeaderMap",
                None,  # ladder
                "WOLCustomLobby.wnd:ButtonHeaderPlayers",
                "WOLCustomLobby.wnd:StaticTextHeaderLock",  # one empty cell over the lock, observer, ranked and anti-cheat icons
                None,  # observers
                None,  # ranked
                None,  # anti-cheat
                "WOLCustomLobby.wnd:ButtonHeaderPing",
            ),
            "corner": "WOLCustomLobby.wnd:StaticTextHeaderCorner",
            "arrow": "WOLCustomLobby.wnd:WindowHeaderArrow",
        },
    },
}
