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

import os

# The slot count of the layouts the generator makes: the retail 8, or 12 for the 12 row variants it writes under names ending in 12.
SLOTS = int(os.environ.get("GENONLINE_WND_SLOTS", "8"))
SETUP_ROWS = SLOTS  # player rows of the online setup screen


def _setup_rects(zero_hour=True):
    """Layout G2 of the online game setup screen: the player rows and the chat on the left, the Game panel on the right, the
    buttons at the retail width. The status cell is the ping window: the accept box, the anti-cheat shield and the connection bars in that order, the accept markers stay hidden, the kick and ban buttons sit right of the team.
    The Game panel holds a fixed grid of options and the status list under the map. Generals has no starting cash, superweapon or army controls."""
    p = "GameSpyGameOptionsMenu.wnd:"
    rects = {
        p + "StaticTextPlayers": (99, 85, 243, 109),
        p + "StaticTextColor": (247, 85, 303, 109),
        p + "StaticTextFaction": (307, 85, 427, 109),
        p + "StaticTextTeam": (431, 85, 493, 109),
        p + "ListboxChatWindowGameSpyGameSetup": (47, 379, 531, 480) if SETUP_ROWS > 8 else (47, 309, 531, 480),
        p + "TextEntryChat": (47, 486, 497, 511),
        p + "ButtonEmote": (501, 486, 531, 511),
        p + "ButtonStart": (47, 517, 219, 553),
        p + "ButtonBack": (581, 517, 753, 553),
        p + "PanelGame": (537, 85, 753, 511),
        p + "StaticTextMapPreview": (545, 89, 745, 109),
        p + "ButtonEditLobby": (727, 48, 751, 72),
        p + "MapWindow": (572, 113, 718, 259),
        p + "TextEntryMapDisplay": (545, 263, 745, 287),
        p + "ButtonSelectMap": (545, 290, 745, 314),
    }
    # the options under SELECT MAP are a fixed grid of two columns, Generals keeps the camera height in the left one
    left, right = (545, 643), (647, 745)
    camera = left if not zero_hour else right
    cash = right if not zero_hour else left
    rects[p + "MaxCameraHeightLabel"] = (camera[0], 320, camera[1], 336)
    rects[p + "TextEntryMaxCameraHeight"] = (camera[0], 338, camera[1], 358)
    rects[p + "StartingCashLabel"] = (cash[0], 320, cash[1], 336)
    rects[p + "ComboBoxStartingCash"] = (cash[0], 338, cash[1], 358)
    # the check boxes stack under the cash and camera row, the status list takes the rest of the panel and holds every row without scrolling
    checks = 364
    if zero_hour:
        rects[p + "CheckboxLimitSuperweapons"] = (545, 364, 745, 382)
        rects[p + "CheckBoxLimitArmies"] = (545, 384, 745, 402)
        checks = 404
    rects[p + "CheckBoxUseStats"] = (545, 364, 745, 382)
    rects[p + "CheckBoxAllowObservers"] = (545, checks, 745, checks + 18)
    rects[p + "ListboxInfo"] = (545, checks + 24, 745, 503)
    # 12 rows take a 22 unit pitch and the chat shrinks to the space under them
    rows, pitch = (SETUP_ROWS, 22) if SETUP_ROWS > 8 else (8, 24)
    for i in range(rows):
        top = 111 + i * pitch
        # the status cell packs the accept box, the shield and the connection bars, the player column takes the rest
        rects[p + f"GenericPing{i}"] = (47, top, 95, top + 20)
        rects[p + f"StaticTextPlayer{i}"] = (99, top, 243, top + 20)
        rects[p + f"ComboBoxPlayer{i}"] = (99, top, 243, top + 20)
        rects[p + f"ComboBoxColor{i}"] = (247, top, 303, top + 20)
        rects[p + f"ComboBoxPlayerTemplate{i}"] = (307, top, 427, top + 20)
        rects[p + f"ComboBoxTeam{i}"] = (431, top, 493, top + 20)
        # Remove and its menu of remove options form one split button: the wide remove segment and the narrow menu segment touch.
        rects[p + f"ButtonKick{i}"] = (497, top, 517, top + 20)
        rects[p + f"ButtonBan{i}"] = (517, top, 531, top + 20)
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
WELCOME_BUTTONS = (581, 753)        # left and right edge of the button column at the right of the message box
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
    """The map source tabs of a map select menu: one strip of equal tabs as wide as the list at the Options tab height. The line
    under the strip is the top of the content, where the search field and the player filter narrow the maps of the open tab
    above the list header row. The map count moves up into the row of the tabs."""
    tabs = ("All", "Official", "User", "Favourites", "QuickMatch")
    rects = {f"{menu}.wnd:ButtonTabMaps{tab}": (140 + 66 * i, 141, 206 + 66 * i, 165) for i, tab in enumerate(tabs)}
    rects[f"{menu}.wnd:TextEntryMapSearch"] = (146, 170, 370, 190)
    rects[f"{menu}.wnd:ComboBoxMapPlayers"] = (376, 170, 464, 190)
    rects[f"{menu}.wnd:StaticTextMapCount"] = (480, 143, 660, 163)
    return rects


def _player_info_rects(zero_hour=True):
    """The persona popup at about 70 percent of the retail size, centred on the screen. Its fonts keep their size, so the stats
    form one label and value column across the frame right of the rank card, as the retail layout hides the second column,
    and the honors list takes the space under them."""
    p = "PopupPlayerInfo.wnd:"
    rects = {
        p + "PopupParent": (136, 94, 663, 506),
        p + "PopupParentOld": (140, 119, 648, 487),
        p + "StaticTextPlayerStatisticsLabel": (152, 123, 568, 142),
        p + "StaticTextStats": (572, 123, 636, 142),
        p + "Line": (140, 144, 648, 145),
        p + "PlayerInfoParent": (152, 146, 636, 301),
        p + "StaticTextRank": (152, 148, 636, 166),
        p + "RankBorder": (152, 168, 267, 299),
        p + "WinRank": (153, 169, 265, 281),
        p + "RankLine": (153, 282, 267, 283),
        p + "ProgressBarRank": (153, 283, 265, 297),
        p + "StaticTextInProgress": (153, 216, 265, 235),
        p + "PanelStats": (271, 168, 636, 299),
        p + "StaticTextBattleHonors": (152, 305, 496, 324),
        p + "ListboxInfo": (152, 327, 496, 471),
        p + "ButtonCommunicator": (505, 305, 636, 328),
        p + "CheckBoxAsianText": (505, 334, 636, 352),
        p + "CheckBoxNonAsianText": (505, 356, 636, 374),
        p + "ButtonSetLocale": (505, 382, 636, 405),
        p + "ButtonDeleteAccount": (505, 415, 636, 438),
        p + "ButtonClose": (505, 448, 636, 471),
    }
    if zero_hour:
        rects[p + "FactionImage"] = (232, 248, 265, 281)
    else:
        rects[p + "StaticTextFavoriteSideValue"] = (152, 148, 216, 166)
        rects[p + "StaticTextRank"] = (220, 148, 636, 166)
    columns = (("GamesPlayed", "Wins", "Losses", "Disconnects", "BestStreak", "Streak", "WinPercent"),
               ("TotalKills", "TotalDeaths", "TotalBuilt", "BuildingsKilled", "BuildingsLost", "BuildingsBuilt", "LastLadder"))
    for (label_left, value_left, value_right), stats in zip(((275, 455, 632), (457, 585, 632)), columns):
        for row, stat in enumerate(stats):
            top = 171 + row * 18
            # the retail layout spells the last ladder windows with a trailing r
            label, value = ("LastLadderr", "LastLadderValuer") if stat == "LastLadder" else (stat, stat + "Value")
            rects[p + "StaticText" + label] = (label_left, top, value_left, top + 17)
            rects[p + "StaticText" + value] = (value_left, top, value_right, top + 17)
    return rects


FIXES = {
    "Window/Menus/PopupPlayerInfo.wnd": _player_info_rects(),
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
    # the games list takes two thirds of the width at full height, the third beside it holds the room picker over the players of
    # the room under their header (about 40 percent) and the chat under its header (about 60 percent), with the chat entry and
    # send button under the chat
    "Window/Menus/WOLCustomLobby.wnd": {
        "WOLCustomLobby.wnd:ParentGameListLarge": (47, 77, 519, 511),
        "WOLCustomLobby.wnd:ListboxGamesLarge": (47, 97, 519, 511),
        "WOLCustomLobby.wnd:TextEntrySearch": (47, 49, 519, 69),
        "WOLCustomLobby.wnd:ComboBoxGroupRooms": (525, 49, 753, 69),
        # the hidden lock header cell has no width, so it never overlaps the header cells over the name
        "WOLCustomLobby.wnd:StaticTextHeaderLock": (47, 77, 47, 97),
        "WOLCustomLobby.wnd:ListboxPlayers": (525, 91, 753, 241),
        "WOLCustomLobby.wnd:ListboxChat": (525, 261, 753, 480),
        "WOLCustomLobby.wnd:TextEntryChat": (525, 486, 717, 511),
        "WOLCustomLobby.wnd:ButtonEmote": (723, 486, 753, 511),
    },
}

# the same overrides for the Generals layouts, which start from the Generals retail layouts: its score screen runs 30 units past the ruler,
# so the chat list shortens and the chat entry and the button row move up inside the frame
GENERALS_FIXES = {
    "Window/Menus/PopupPlayerInfo.wnd": _player_info_rects(False),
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

# names for the unnamed windows of a layout in file order, so FIXES can place them; no code looks them up
WINDOW_NAMES = {
    "Window/Menus/PopupPlayerInfo.wnd": ("StaticTextBattleHonors", "PanelStats", "StaticTextStats"),
}

# the WINDOW_FILL colour of odd/design/DECISION.md for window panels that draw their own colour slots, at 0.94 for a popup
# so the window under it does not show through
WINDOW_FILLS = {
    "Window/Menus/PopupPlayerInfo.wnd": {"PopupPlayerInfo.wnd:PopupParentOld": (7, 10, 24, 240)},
}

# the communicator buttons the user section in the ruler strip replaces, they stay in the layouts for the code's lookups but never show
HIDDEN_WINDOWS = {
    "Window/Menus/WOLWelcomeMenu.wnd": tuple("WOLWelcomeMenu.wnd:" + name for name in (
        "ButtonBuddies", "RankLine", "ProgressBarRank", "RankBorder", "WinRank", "StaticTextRank")),
    "Window/Menus/WOLQuickMatchMenu.wnd": ("WOLQuickMatchMenu.wnd:ButtonBuddies",),
    "Window/Menus/GameSpyGameOptionsMenu.wnd": ("GameSpyGameOptionsMenu.wnd:ButtonCommunicator",
                                                *(f"GameSpyGameOptionsMenu.wnd:ButtonAccept{i}" for i in range(SETUP_ROWS))),
    "Window/Menus/ScoreScreen.wnd": ("ScoreScreen.wnd:ButtonBuddy",),
    # the lobby list follows the service in real time, so the lobby has no refresh button
    # the game list hover cards show the game details, so the details panel never shows
    # the search field takes the whole width above the list, so the filter drop-down never shows
    # the players header cell reaches over the lock, observer, ranked and anti-cheat columns, so the lock header cell never shows
    "Window/Menus/WOLCustomLobby.wnd": ("WOLCustomLobby.wnd:ButtonRefresh", "WOLCustomLobby.wnd:ParentGameDetails",
                                        "WOLCustomLobby.wnd:ComboBoxLobbyFilter", "WOLCustomLobby.wnd:StaticTextHeaderLock"),
}

# the Generals online setup screen hides the accept markers of its player rows like Zero Hour
GENERALS_HIDDEN_WINDOWS = {
    "Window/Menus/GameSpyGameOptionsMenu.wnd": ("GameSpyGameOptionsMenu.wnd:ButtonCommunicator",
                                                *(f"GameSpyGameOptionsMenu.wnd:ButtonAccept{i}" for i in range(SETUP_ROWS))),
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
                None,  # lock, the players header reaches over the lock, observer, ranked and anti-cheat icon columns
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
