#!/usr/bin/env python3
"""Generate the Generals Online UI kit: one texture atlas and the MappedImage INI that points
the retail shell gadget image names at it, plus a second atlas and INI for the GO map preview
icons and the map list favourite stars.

The pieces draw a clean take on the retail shell gadgets: the retail blues, one even line on every
edge and flat fills, at SCALE texels per pixel. Coords and
TextureWidth/Height stay in retail pixels, the engine takes the image size from Coords and the
UVs from Coords / TextureWidth, so every piece keeps the size of the retail image it replaces
and only gets sharper. Each piece is padded and its edge texels are extruded so stretched and
tiled pieces do not sample their neighbours.

A fourth atlas holds the radar van that drives on the GO bar art (LoadScreen.cpp drawGoLoadBarVan), from the logo
session's layered art in GenOnline/tools/art/van-side: the body, the dish, four wheel frames and a dust puff.

A fifth atlas holds the rank chevrons and the ammo pips over units, under their retail names and sizes.

Usage:
    python GenOnline/tools/genonline_ui_kit.py          write the INIs and the theme independent atlases into GenOnline/data/core and the theme
                                                 atlases (the UI kit, the map icons and the load road) into the folder of each theme
    python GenOnline/tools/genonline_ui_kit.py --check  exit 1 when the committed files differ from a fresh run
    python GenOnline/tools/genonline_ui_kit.py --theme generals          write only the theme atlases of one theme
    python GenOnline/tools/genonline_ui_kit.py --theme generals --check  exit 1 when those files are out of date

The themes are zerohour, the blue of the Zero Hour interface, and generals, the orange of the Generals interface. A game folder of
GenOnline/data holds the atlases and the Data/INI/GOUIColors.ini of its theme, core holds what both share.
"""

import argparse
import math
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import genonline_map_icons  # noqa: E402
import genonline_themes  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "GenOnline" / "data" / "core"
TEXTURE_NAME = "GenOnline_UIKit.tga"
TEXTURE_PATH = DATA / "Art" / "Textures" / TEXTURE_NAME
INI_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_UIKit.INI"

ATLAS_WIDTH = 256  # in retail pixels
SCALE = 4          # texels per retail pixel
EXTRUDE = 1        # retail pixels of padding around each piece (SCALE texels)
SUPERSAMPLE = 2    # samples per texel and axis
# edge line width in layout pixels, three-piece bars carry it as Border, so the engine keeps it fixed at any bar height
LINE_LAYOUT = 1.5
# the weight of every tab line, the weight the 1 unit divider and frame lines come out at
TAB_WEIGHT = 2.0
# images whose INI entry gets a Border: the engine draws that many edge rows and columns at a fixed weight,
# ceil(Border * H / 600) px, whatever size they are drawn at (three-piece bars, single images as a nine-slice).
# The row art has no edge, its Border keeps the end caps at one width on every row height
BORDER_PREFIXES = ("Buttons-", "GOEditLobby", "RadioButton", "TextEntry", "ComboField", "VSliderUpButton", "VSliderDownButton",
                   "ReturnButton", "Xbutton", "GOKeepOut", "GOBlock", "GOReport", "LobbyRefresh", "Active-", "Disabled-", "ListBoxHilite")
# single images whose Border tells the engine the kit line thickness, and the load screen bar frame (a three-piece bar)
BORDER_NAMES = ("WarSchoolWindow", "GOScrollLine", "LoadingBar_L", "LoadingBar_C", "LoadingBar_R", "GORoadL", "GORoadC", "GORoadR")
BOX_LINE = (1.25 * 1.2, 1.45 * 1.2)  # slider blocks: 11x13 art drawn as squares, so the line differs per axis; small, so a thinner line


# --theme recolours the blues of the kit, and the colour table of the theme (Data/INI/GOUIColors.ini) carries the same colours to the engine
THEME = sys.argv[sys.argv.index("--theme") + 1] if "--theme" in sys.argv else ""
THEMES = {
    "zerohour": {},  # the colours of the kit as drawn
    "generals": {
        "#545FFF": "#B67F20",  # control edge at rest
        "#7D86FF": "#E8AB30",  # control edge under the mouse
        "#B2B7FF": "#F4CD71",  # control edge pressed, the focused field and the open drop-down
        "#404159": "#4A4232",  # control edge disabled
        "#4E5073": "#5A4A38",  # unlit rating star
        "#2F37A8": "#6B3A06",  # frame line
        "#BAFF0C": "#FFBF00",  # live accent, the retail Generals hover gold
        "#070A18": "#140C04",  # control fill
        "#2B34B8": "#7A4A10",  # hover fill
        "#4049CD": "#96540D",  # pressed fill
        "#8589C5": "#A08A6E",  # disabled content
    },
}
if THEME and THEME not in THEMES:
    sys.exit("unknown theme " + THEME)


def rgba(hex_color, alpha=1.0):
    hex_color = THEMES.get(THEME, {}).get(hex_color.upper(), hex_color)
    h = hex_color.lstrip("#")
    return (int(h[0:2], 16) / 255.0, int(h[2:4], 16) / 255.0, int(h[4:6], 16) / 255.0, alpha)


TRANSPARENT = (0.0, 0.0, 0.0, 0.0)

# The palette of the Retail refined design (odd/design/r2-refined/spec.md): retail Zero Hour colours in one violet blue
# family plus the retail hover green. Each retail border is a pair of colours per state, the kit draws the one retail
# colour that sits between them, so the edge brightens in the retail order without the cyan core.
EDGE = rgba("#545FFF")            # at rest, also the value of sliders, progress bars and scroll thumbs
EDGE_HOVER = rgba("#7D86FF")      # under the mouse, also a scroll thumb under the mouse or dragged
EDGE_PRESSED = rgba("#B2B7FF")    # pressed
EDGE_OFF = rgba("#404159")        # disabled
FRAME = rgba("#2F37A8")           # windows, lists, panels, tab strips and tracks
ACCENT = rgba("#BAFF0C")          # the retail hover: the text and icon of a control under the mouse, and nothing else
POSITION = EDGE_PRESSED          # where you are: the text field with the typing focus and the open drop-down
FILL = rgba("#070A18", 0.5)       # a button at rest, the retail black at half strength
FIELD_FILL = rgba("#070A18", 0.6)  # text fields, drop-downs and check boxes
FILL_OFF = rgba("#070A18", 0.5)
WINDOW_FILL = rgba("#070A18", 0.72)  # the window panel, which the open tab shares
SOFT_FILL = rgba("#2B34B8", 0.32)  # a chosen row and a drop-down field under the mouse
HOVER_FILL = rgba("#2B34B8", 0.75)
# under the mouse and pressed, buttons and tabs fill with a vertical fade of the retail hover or pressed blue, faint at
# the top and strongest at the bottom
HOVER_FADE = (rgba("#2B34B8", 0.1), rgba("#2B34B8", 0.55))
PRESSED_FADE = (rgba("#4049CD", 0.15), rgba("#4049CD", 0.65))
PRESSED_FILL = rgba("#4049CD", 0.75)
ROW_FILL = SOFT_FILL               # a chosen row while the mouse is elsewhere
GLYPH = rgba("#FFFFFF")           # icons and marks at rest, the colour of the text beside them
GLYPH_ACTIVE = GLYPH
GLYPH_HOVER = ACCENT
GLYPH_DISABLED = rgba("#8589C5")

# one look for every control a player clicks: state -> (edge, fill, content). Edge, fill and content all show the
# state, the edge in the retail border colour of that state.
CONTROL = {
    "Enabled": (EDGE, FILL, GLYPH),
    "Hilite": (EDGE_HOVER, HOVER_FADE, GLYPH_HOVER),
    "HiliteSelected": (EDGE_HOVER, HOVER_FADE, GLYPH_HOVER),
    "Pushed": (EDGE_PRESSED, PRESSED_FADE, GLYPH_HOVER),
    "Disabled": (EDGE_OFF, FILL_OFF, GLYPH_DISABLED),
}
# a text field is typed in, so only its edge shows the state: the hover edge under the mouse, the position edge while typing
FIELD = {
    "Enabled": (EDGE, FIELD_FILL),
    "Hilite": (EDGE_HOVER, FIELD_FILL),
    "Focus": (POSITION, FIELD_FILL),
    "Disabled": (EDGE_OFF, FILL_OFF),
}
# the image name part of each text button state
BUTTON_STATES = {"": "Enabled", "HiLite-": "Hilite", "Pushed-": "Pushed", "Disabled-": "Disabled"}
# tabs and option rows (radio buttons), the front card design: state -> (line, fill, open). All tabs share one top line.
# A closed tab is an outline in the frame colour with no fill, closing on the line under the row. The open tab is the
# front card of its page: outlined in the control edge colour with no fill and open at the bottom. Under the mouse a closed tab takes a vertical fade of the hover blue. Hover is a kit only state, the layouts
# point their hover slots at it (genonline_wnd_layouts.py HILITE_IMAGES)
TAB_INSET = 0.0
TABS = {
    "Enabled": (FRAME, None, False),
    "Hover": (FRAME, HOVER_FADE, False),
    "Hilighted": (EDGE, None, True),
    "Pushed": (EDGE, None, True),
    "Disabled": (EDGE_OFF, None, False),
}
# horizontal slider blocks: (edge line, fill)
SLIDER_ON = (EDGE, EDGE)
SLIDER_OFF = (FRAME, FILL)
SLIDER_HOVER = rgba("#2B34B8", 0.25)
# track slider (drawn only by the GO track slider draw): plain flat bars with square ends, no outline
SLIDER_TRACK = FRAME
SLIDER_FILL = EDGE
# the thumb is a plain bar at the value, 4 units wide and 1.75 track heights tall (W3DHorizontalSlider)
# the thumb takes the pale edge tone at rest and white under the mouse, a slider has no text, so it never turns green
SLIDER_MARKER = {
    "": EDGE_PRESSED,
    "Hilite": GLYPH,
    "Disabled": EDGE_OFF,
}
SLIDER_TRACK_HEIGHT = 8
SLIDER_MARKER_SIZE = (4, 14)
# every glyph: a 16 unit design grid fitted to its piece, one 2 unit stroke with round caps and joins, 2 units of padding
GLYPH_GRID = 16.0
GLYPH_STROKE_UNITS = 2.0
CHECK_BOXES = {
    "Active-Unchecked": ("Enabled", False),
    "Active-HiLighted": ("Hilite", False),
    "Active-HiLighted-Checked": ("Hilite", True),  # hover over a checked box; the layouts point HILITEDRAWDATA at it
    "Active-Checked": ("Enabled", True),
    "Disabled-Unchecked": ("Disabled", False),
    "Disabled-Checked": ("Disabled", True),
}
RETURN_BUTTONS = {"ReturnButton": "Enabled", "ReturnButtonHilite": "Hilite", "ReturnButtonHilitePushed": "Pushed", "ReturnButtonDisabled": "Disabled"}
CLOSE_BUTTONS = {"XbuttonEnabled": "Enabled", "XbuttonHilite": "Hilite", "XbuttonPushed": "Pushed", "XbuttonDisabled": "Disabled"}
REFRESH_BUTTONS = {"LobbyRefresh": "Enabled", "LobbyRefreshMouseOver": "Hilite", "LobbyRefreshMouseDown": "Pushed"}
# the keep out button of a game setup player row, beside the kick button that uses the Xbutton art
KEEP_OUT_BUTTONS = {"GOKeepOutEnabled": "Enabled", "GOKeepOutHilite": "Hilite"}
# the block button of a score screen player row: a person, where keep out is the no entry sign of a lobby row
BLOCK_BUTTONS = {"GOBlockEnabled": "Enabled", "GOBlockHilite": "Hilite"}
# the report button of a score screen player row, beside the block button
REPORT_BUTTONS = {"GOReportEnabled": "Enabled", "GOReportHilite": "Hilite"}
# the edit button in the game setup screen header that opens the lobby name, access and password popup
EDIT_LOBBY_BUTTONS = {"GOEditLobbyEnabled": "Enabled", "GOEditLobbyHilite": "Hilite", "GOEditLobbyPushed": "Pushed", "GOEditLobbyDisabled": "Disabled"}
# map start positions: a ring. Like a tab, the chosen one takes the position colour and the one under the mouse the hover fill
PLAYER_STARTS = {
    "PlayerStart": (EDGE, FILL),
    "PlayerStartHilite": (EDGE_HOVER, HOVER_FILL),
    "PlayerStartHilitePushed": (POSITION, PRESSED_FILL),
    "PlayerStartDisabled": (EDGE_OFF, FILL_OFF),
}
# scroll bar thumb: a slim plain bar in the middle of the thumb rect, lighter under the mouse or dragged
SCROLL_THUMBS = {
    "Enabled": EDGE,
    "Hilite": EDGE_HOVER,
    "HiliteSelected": EDGE_HOVER,
    "Disabled": EDGE_OFF,
}
SCROLL_THUMB_WIDTH = 7.0
# kit list scroll bar (drawn only by the GO list scroll bar draw): a flat channel, a flat thumb bar and arrow cells
SCROLL_TRACK = SLIDER_TRACK
SCROLL_PILLS = {
    "": SCROLL_THUMBS["Enabled"],
    "Hilite": SCROLL_THUMBS["Hilite"],
    "Disabled": SCROLL_THUMBS["Disabled"],
}
# arrow chevrons in the combo arrow states: state -> chevron, hover and pushed light only the chevron, no cell behind it
SCROLL_ARROWS = {
    "": GLYPH,
    "Hilite": GLYPH_HOVER,
    "Pushed": GLYPH_HOVER,
    "Disabled": GLYPH_DISABLED,
}
# the kit scroll column is 14 layout px wide with a 6 px channel the thumb fills (GadgetListBoxGetKitScrollSpan)
# the chevron alone, its ink filling the piece: the engine draws it centred on the column line the thumb shares
SCROLL_CHEVRON_ART = (12, 8)
# flat track and thumb pieces with square ends: any size draws the same plain bar
SCROLL_PILL_ART = (4, 2)
SCROLL_LINE = FRAME  # kit list frames, cell lines and the column separator the engine draws, Border = LINE_LAYOUT
# a lit list row: faint while the mouse is elsewhere, the hover fill under it, so every list, drop-down and row the
# menus draw themselves shows the same lit row
LIST_SELECTION = {
    "ListBoxHiliteItem": ROW_FILL,
    "ListBoxHiliteSelectedItem": HOVER_FILL,
}


def paint(w, h, sample):
    """Supersample sample(x, y) -> rgba, in retail pixels, over a w x h piece at SCALE texels per pixel."""
    pixels = []
    n = SUPERSAMPLE
    step = 1.0 / (SCALE * n)
    for ty in range(h * SCALE):
        row = []
        for tx in range(w * SCALE):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in range(n):
                for sx in range(n):
                    c = sample((tx * n + sx + 0.5) * step, (ty * n + sy + 0.5) * step)
                    acc[0] += c[0] * c[3]
                    acc[1] += c[1] * c[3]
                    acc[2] += c[2] * c[3]
                    acc[3] += c[3]
            a = acc[3] / (n * n)
            row.append(TRANSPARENT if a <= 0.0 else (acc[0] / acc[3], acc[1] / acc[3], acc[2] / acc[3], a))
        pixels.append(row)
    return pixels


def edge(x, y, w, h, left, right):
    """Distance to the closest closed edge, top and bottom are always closed."""
    d = min(y, h - y)
    if left:
        d = min(d, x)
    if right:
        d = min(d, w - x)
    return d


def fade_fill(fill, y, h):
    """fill at height y of an h tall piece: a (top, bottom) fade, or the colour itself."""
    if isinstance(fill[0], tuple):
        t = y / h
        return tuple(a + (b - a) * t for a, b in zip(*fill))
    return fill


def ends(side):
    return side in ("left", "all"), side in ("right", "all")


def button_piece(w, h, side, line, fill, width):
    left, right = ends(side)

    def sample(x, y):
        d = edge(x, y, w, h, left, right)
        return line if d < width else fade_fill(fill, y, h)

    return paint(w, h, sample)


def symbol_piece(w, h, state, glyph_hit):
    """An icon button or check box: the control box with its glyph in the content colour."""
    line, fill, glyph = CONTROL[state]

    def sample(x, y):
        if edge(x, y, w, h, True, True) < LINE_LAYOUT:
            return line
        return glyph if glyph_hit(x, y) else fade_fill(fill, y, h)

    return paint(w, h, sample)


# a checked box fills with the retail hover blue, under the mouse with the pressed blue, so checked reads at a glance
CHECK_FILLS = {"Enabled": HOVER_FILL, "Hilite": PRESSED_FILL, "Disabled": FILL_OFF}


def check_piece(w, h, state, checked):
    """A check box: the control edge on the field fill, checked a filled box with the check mark."""
    line, _, glyph = CONTROL[state]
    fill = CHECK_FILLS[state] if checked else FIELD_FILL
    mark = check_glyph(w, h) if checked else (lambda x, y: False)
    if checked and state == "Enabled":
        glyph = GLYPH

    def sample(x, y):
        if edge(x, y, w, h, True, True) < LINE_LAYOUT:
            return line
        return glyph if mark(x, y) else fill

    return paint(w, h, sample)


# the arrow cell takes the fill of its field in every state, so a drop-down lights as one control
ARROW_FILLS = {"Enabled": FIELD_FILL, "Hilite": SOFT_FILL, "HiliteSelected": SOFT_FILL, "Pushed": SOFT_FILL, "Disabled": FILL_OFF}


def arrow_piece(w, h, up, state):
    """The drop-down arrow: the right end of the field box with a stroke chevron and no line on its left,
    so field and arrow read as one control."""
    line, _, glyph = CONTROL[state]
    fill = ARROW_FILLS[state]
    hit = chevron_glyph(w, h, up, (0.0, 0.0, w - LINE_LAYOUT, h))

    def sample(x, y):
        if edge(x, y, w, h, False, True) < LINE_LAYOUT:
            return line
        return glyph if hit(x, y) else fade_fill(fill, y, h)

    return paint(w, h, sample)


def tab_piece(w, h, side, line, fill, open_tab, weight):
    """A tab: an outline with a bottom line, below a clear inset unless it is the open tab, which has no bottom line.
    fill is None, a colour, or a (top, bottom) pair for a vertical fade."""
    left, right = ends(side)
    inset = 0.0 if open_tab else TAB_INSET

    def sample(x, y):
        if y < inset:
            return TRANSPARENT
        if y < inset + weight or (left and x < weight) or (right and x >= w - weight):
            return line
        if not open_tab and y >= h - weight:
            return FRAME
        return TRANSPARENT if fill is None else fade_fill(fill, y - inset, h - inset)

    return paint(w, h, sample)


def check_glyph(w, h, box=None):
    """A sharp two segment check, centred between its ink box centre and its heavier lower vertex."""
    return stroke_glyph(w, h, [[(3.5, 7.5), (6.5, 10.5), (12.5, 4.5)]], box=box)
def triangle_inside(x, y, a, b, c):
    def cross(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    d1, d2, d3 = cross(a, b, (x, y)), cross(b, c, (x, y)), cross(c, a, (x, y))
    return not ((d1 < 0 or d2 < 0 or d3 < 0) and (d1 > 0 or d2 > 0 or d3 > 0))


def box_piece(w, h, line, fill):
    lx, ly = BOX_LINE

    def sample(x, y):
        return line if min(x, w - x) < lx or min(y, h - y) < ly else fill

    return paint(w, h, sample)


def flat_piece(w, h, color):
    return paint(w, h, lambda x, y: color)


def glyph_arrow(w, h):
    def sample(x, y):
        return GLYPH if triangle_inside(x, y, (0.0, h), (w, h), (w / 2.0, 0.0)) else TRANSPARENT

    return paint(w, h, sample)


def snap_stroke(v, half_texels):
    """Move a stroke centre, in pixels, so the edges of a stroke half_texels wide land on whole texels."""
    return (round(v * SCALE - half_texels) + half_texels) / SCALE


def snap_point(v):
    """Move a solid shape corner, in pixels, onto a texel edge."""
    return round(v * SCALE) / SCALE


def quad_inside(x, y, a, b, c, d):
    return triangle_inside(x, y, a, b, c) or triangle_inside(x, y, a, c, d)


def line_intersection(p, d, q, e):
    """Point where p + t*d meets q + u*e, None when they are parallel."""
    den = d[0] * e[1] - d[1] * e[0]
    if abs(den) < 1e-9:
        return None
    t = ((q[0] - p[0]) * e[1] - (q[1] - p[1]) * e[0]) / den
    return (p[0] + t * d[0], p[1] + t * d[1])


def stroke_shapes(points, radius):
    """Convex quads covering a polyline stroke with butt caps and mitred joins."""
    quads = []
    dirs = []
    for a, b in zip(points, points[1:]):
        dx, dy = b[0] - a[0], b[1] - a[1]
        length = math.hypot(dx, dy)
        d = (dx / length, dy / length)
        n = (-d[1] * radius, d[0] * radius)
        dirs.append(d)
        quads.append(((a[0] + n[0], a[1] + n[1]), (b[0] + n[0], b[1] + n[1]),
                      (b[0] - n[0], b[1] - n[1]), (a[0] - n[0], a[1] - n[1])))
    for i in range(1, len(points) - 1):
        p, d1, d2 = points[i], dirs[i - 1], dirs[i]
        for side in (1.0, -1.0):
            a = (p[0] - d1[1] * radius * side, p[1] + d1[0] * radius * side)
            b = (p[0] - d2[1] * radius * side, p[1] + d2[0] * radius * side)
            m = line_intersection(a, d1, b, d2)
            if m is not None:
                quads.append((p, a, m, b))
    return quads


def stroke_glyph(w, h, polylines=(), arcs=(), solids=(), box=None):
    """Hit test for a glyph on the 16 unit design grid, fitted to the largest square centred in box (default the piece).
    polylines: lists of grid points stroked with butt caps and mitred joins; arcs: (cx, cy, r, start, sweep) in grid
    units and degrees, y down, with flat radial ends; solids: filled triangles of grid points.
    One stroke of GLYPH_STROKE_UNITS; stroke centres and solid corners snapped to whole texels."""
    bx, by, bw, bh = box if box else (0.0, 0.0, w, h)
    side = min(bw, bh)
    unit = side / GLYPH_GRID
    stroke_texels = max(1, round(GLYPH_STROKE_UNITS * unit * SCALE))
    half = stroke_texels / 2.0
    radius = half / SCALE
    ox = round((bx + (bw - side) / 2.0) * SCALE) / SCALE
    oy = round((by + (bh - side) / 2.0) * SCALE) / SCALE

    def px(p):
        return (snap_stroke(ox + p[0] * unit, half), snap_stroke(oy + p[1] * unit, half))

    def corner(p):
        return (snap_point(ox + p[0] * unit), snap_point(oy + p[1] * unit))

    quads = []
    for line in polylines:
        quads += stroke_shapes([px(p) for p in line], radius)
    rings = [(px((cx, cy)), r * unit, start % 360.0, sweep) for cx, cy, r, start, sweep in arcs]
    triangles = [tuple(corner(p) for p in tri) for tri in solids]

    def hit(x, y):
        for q in quads:
            if quad_inside(x, y, *q):
                return True
        for c, rr, start, sweep in rings:
            if abs(math.hypot(x - c[0], y - c[1]) - rr) < radius:
                if (math.degrees(math.atan2(y - c[1], x - c[0])) - start) % 360.0 <= sweep:
                    return True
        for t in triangles:
            if triangle_inside(x, y, *t):
                return True
        return False

    return hit


def chevron_glyph(w, h, up, box=None):
    """The shared arrow: a sharp 90 degree stroke chevron pointing up or down."""
    if up:
        points = [(4.5, 9.75), (8.0, 6.25), (11.5, 9.75)]
    else:
        points = [(4.5, 6.25), (8.0, 9.75), (11.5, 6.25)]
    return stroke_glyph(w, h, [points], box=box)


def return_glyph(w, h):
    """An angular enter arrow: a stem down from the top right, then left into a solid triangular head."""
    return stroke_glyph(w, h, [[(12.0, 3.5), (12.0, 10.0), (7.0, 10.0)]],
                        solids=[((3.0, 10.0), (7.0, 6.5), (7.0, 13.5))])


def close_glyph(w, h):
    """An X with square ends."""
    return stroke_glyph(w, h, [[(4.5, 4.5), (11.5, 11.5)], [(11.5, 4.5), (4.5, 11.5)]])


def keep_out_glyph(w, h):
    """A circle with a slash from its bottom left to its top right."""
    return stroke_glyph(w, h, [[(5.2, 10.8), (10.8, 5.2)]], arcs=[(8.0, 8.0, 4.0, 0.0, 360.0)])


def block_glyph(w, h):
    """A person, head and shoulders, struck through from the top left to the bottom right. The person keeps a gap to the
    slash, so both read at the size of a row button."""
    person = stroke_glyph(w, h, arcs=[(8.0, 5.0, 2.0, 0.0, 360.0), (8.0, 13.5, 4.0, 180.0, 180.0)])
    slash = stroke_glyph(w, h, [[(3.0, 2.5), (13.5, 13.0)]])
    gap = 1.4 * min(w, h) / GLYPH_GRID * 0.7071

    def hit(x, y):
        if slash(x, y):
            return True
        return person(x, y) and not (slash(x + gap, y - gap) or slash(x - gap, y + gap))

    return hit


def edit_glyph(w, h):
    """A solid pencil pointing to the bottom left: the tip and the body in one shape, a gap, then the eraser."""
    def at(t, side):
        # t runs along the pencil axis from the tip, side across it in half widths
        return (4.0 + t * 0.7071 + side * 1.3, 12.0 - t * 0.7071 + side * 1.3)

    def quad(t0, t1):
        return [(at(t0, -1), at(t1, -1), at(t1, 1)), (at(t0, -1), at(t1, 1), at(t0, 1))]

    return stroke_glyph(w, h, solids=[(at(0, 0), at(3.0, -1), at(3.0, 1))] + quad(3.0, 8.6) + quad(9.8, 11.4))


def warning_glyph(w, h):
    """A solid triangle with an exclamation mark cut out of it."""
    triangle = stroke_glyph(w, h, solids=[((8.0, 1.5), (1.0, 14.0), (15.0, 14.0))])
    mark = stroke_glyph(w, h, [[(8.0, 5.5), (8.0, 9.5)]], solids=[((7.0, 10.75), (9.0, 10.75), (9.0, 12.75)), ((7.0, 10.75), (9.0, 12.75), (7.0, 12.75))])
    return lambda x, y: triangle(x, y) and not mark(x, y)


def refresh_glyph(w, h):
    """A 270 degree arc with flat ends, open at the top right, and a solid triangular head on its top end."""
    return stroke_glyph(w, h, arcs=[(8.0, 9.0, 4.2, 0.0, 270.0)],
                        solids=[((11.2, 4.8), (8.0, 2.3), (8.0, 7.3))])


def ring_piece(w, h, line, fill):
    """A map start marker: a ring with the even 2 unit glyph stroke, filled inside."""
    cx, cy, r = w / 2.0, h / 2.0, min(w, h) / 2.0 - 1.0
    stroke = GLYPH_STROKE_UNITS * min(w, h) / GLYPH_GRID

    def sample(x, y):
        d = r - math.hypot(x - cx, y - cy)
        if d < 0.0:
            return TRANSPARENT
        return line if d < stroke else fill

    return paint(w, h, sample)


def bar_piece(w, h, color, width):
    """A vertical plain bar of the given width, centred, with a pixel of room above and below."""
    left, right = (w - width) / 2.0, (w + width) / 2.0
    return paint(w, h, lambda x, y: color if left <= x < right and 1.0 <= y < h - 1.0 else TRANSPARENT)


def chevron_ink_glyph(w, h):
    """The up chevron_glyph stroke chevron, fitted by its ink rather than its design grid to the piece and centred in it."""
    radius = GLYPH_STROKE_UNITS / 2.0
    corner = radius * math.sqrt(0.5)  # a butt cap end reaches this far past its point on both axes
    ink_w = 7.0 + 2.0 * corner
    ink_h = 3.5 + math.sqrt(2.0) * radius + corner
    unit = min(w / ink_w, h / ink_h)
    cx, top = w / 2.0, (h - ink_h * unit) / 2.0
    apex = top + math.sqrt(2.0) * radius * unit
    feet = apex + 3.5 * unit
    points = [(cx - 3.5 * unit, feet), (cx, apex), (cx + 3.5 * unit, feet)]
    quads = stroke_shapes(points, radius * unit)
    return lambda x, y: any(quad_inside(x, y, *q) for q in quads)


def scroll_chevron_piece(w, h, up, glyph):
    """A scroll arrow chevron filling its piece, no cell: the engine sizes it and centres it on the scroll column line."""
    hit = chevron_ink_glyph(w, h)
    texels = paint(w, h, lambda x, y: glyph if hit(x, y) else TRANSPARENT)
    return texels if up else texels[::-1]


def pieces():
    """(image name, width, height, texels). Sizes are the retail Coords sizes of each name."""
    out = []
    for prefix, state in BUTTON_STATES.items():
        line, fill, _ = CONTROL[state]
        for side, width in (("Left", 45), ("Middle", 10), ("Right", 45)):
            out.append((f"Buttons-{prefix}{side}", width, 40, button_piece(width, 40, side.lower(), line, fill, LINE_LAYOUT)))
    for state, (line, fill, open_tab) in TABS.items():
        for side in ("Left", "Middle", "Right"):
            name = f"RadioButton{state}{side}"
            out.append((name, 10, 24, tab_piece(10, 24, side.lower(), line, fill, open_tab, TAB_WEIGHT)))
    for state, (line, fill) in FIELD.items():
        out.append((f"TextEntry{state}LeftEnd", 10, 22, button_piece(10, 22, "left", line, fill, LINE_LAYOUT)))
        out.append((f"TextEntry{state}RightEnd", 10, 22, button_piece(10, 22, "right", line, fill, LINE_LAYOUT)))
        out.append((f"TextEntry{state}RepeatingCenter", 20, 22, button_piece(20, 22, "middle", line, fill, LINE_LAYOUT)))
        out.append((f"TextEntry{state}SmallRepeatingCenter", 10, 22, button_piece(10, 22, "middle", line, fill, LINE_LAYOUT)))
    # a drop-down under the mouse: the hover edge and a soft wash, its arrow cell takes the full hover fill. W3DTextEntry
    # draws these for a lit kit combo
    line, fill = EDGE_HOVER, SOFT_FILL
    out.append(("ComboFieldHiliteLeftEnd", 10, 22, button_piece(10, 22, "left", line, fill, LINE_LAYOUT)))
    out.append(("ComboFieldHiliteRepeatingCenter", 20, 22, button_piece(20, 22, "middle", line, fill, LINE_LAYOUT)))
    out.append(("ComboFieldHiliteSmallRepeatingCenter", 10, 22, button_piece(10, 22, "middle", line, fill, LINE_LAYOUT)))
    for prefix, color in LIST_SELECTION.items():
        out.append((f"{prefix}LeftEnd", 10, 20, flat_piece(10, 20, color)))
        out.append((f"{prefix}RightEnd", 10, 20, flat_piece(10, 20, color)))
        out.append((f"{prefix}RepeatingCenter", 10, 20, flat_piece(10, 20, color)))
        out.append((f"{prefix}SmallRepeatingCenter", 5, 20, flat_piece(5, 20, color)))
    for state in ("Enabled", "Hilite", "HiliteSelected", "Disabled"):
        out.append((f"VSliderUpButton{state}", 21, 22, arrow_piece(21, 22, True, state)))
        out.append((f"VSliderDownButton{state}", 21, 22, arrow_piece(21, 22, False, state)))
    for state, color in SCROLL_THUMBS.items():
        out.append((f"ScrollBarThumb{state}", 21, 22, bar_piece(21, 22, color, SCROLL_THUMB_WIDTH)))
    for name, (state, checked) in CHECK_BOXES.items():
        out.append((name, 22, 22, check_piece(22, 22, state, checked)))
    # the score screen Tactical Analysis panel: the retail grid texture stretches blurred, the kit draws the frame of a list
    out.append(("WarSchoolWindow", 8, 8, button_piece(8, 8, "all", SCROLL_LINE, rgba("#000000", 0.5), LINE_LAYOUT)))
    for name, state in RETURN_BUTTONS.items():
        out.append((name, 32, 22, symbol_piece(32, 22, state, return_glyph(32, 22))))
    for name, state in CLOSE_BUTTONS.items():
        out.append((name, 21, 21, symbol_piece(21, 21, state, close_glyph(21, 21))))
    for name, state in REFRESH_BUTTONS.items():
        out.append((name, 24, 24, symbol_piece(24, 24, state, refresh_glyph(24, 24))))
    for name, (line, fill) in PLAYER_STARTS.items():
        out.append((name, 25, 25, ring_piece(25, 25, line, fill)))
    out.append(("arrow", 13, 16, glyph_arrow(13, 16)))
    out.append(("hilightedbox", 11, 13, box_piece(11, 13, *SLIDER_ON)))
    out.append(("dehilightedbox", 11, 13, box_piece(11, 13, *SLIDER_OFF)))
    out.append(("linebox", 13, 15, flat_piece(13, 15, SLIDER_HOVER)))
    return out


# =================================================================================================
# GO map select and lobby: map preview icons, lobby symbols and the map list favourite stars.
# They live in their own atlas, GenOnline_UIKit2.tga, because the first atlas is full.
# The icons and symbols are the PNG art in GenOnline/tools/art/map-icons that genonline_map_icons.py renders.
# The favourite stars are drawn here on a 16 unit design grid with points snapped to whole texels.
# =================================================================================================

TEXTURE2_NAME = "GenOnline_UIKit2.tga"
TEXTURE2_PATH = DATA / "Art" / "Textures" / TEXTURE2_NAME
INI2_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_UIKit2.INI"
ATLAS2_WIDTH = 128  # in retail pixels
TITLE2 = "the map preview icons, the lobby symbols and the favourite stars"

MAP_GRID = 16.0      # design grid units across a piece
MAP_ICON_SIZE = 15   # retail px of the art; the engine draws the preview markers at a scaled layout size
STAR_SIZE = 12

MAP_GOLD = rgba("#FFD34D")
STAR_ON = (MAP_GOLD, rgba("#B8901A"))  # fill, edge
STAR_OFF = rgba("#4E5073")


def map_snap(px):
    """Snaps a retail pixel coordinate to a whole texel."""
    return round(px * SCALE) / SCALE


def map_point(size, gx, gy):
    """A grid point in retail pixels of a size px piece, snapped to a whole texel."""
    unit = size / MAP_GRID
    return (map_snap(gx * unit), map_snap(gy * unit))


def map_inside(x, y, pts):
    """Nonzero winding point in polygon test, so mitred offsets with small self loops still fill."""
    winding = 0
    for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
        cross = (bx - ax) * (y - ay) - (x - ax) * (by - ay)
        if ay <= y < by and cross > 0.0:
            winding += 1
        elif by <= y < ay and cross < 0.0:
            winding -= 1
    return winding != 0


def map_star_points(size):
    """A five point star filling the piece with even padding; the points stay sharp."""
    unit = size / MAP_GRID
    cx, cy = map_point(size, 8.0, 8.6)
    outer, inner = 7.4 * unit, 3.0 * unit
    pts = []
    for i in range(10):
        a = math.radians(-90.0 + 36.0 * i)
        r = outer if i % 2 == 0 else inner
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def map_edge_distance(x, y, pts):
    """Distance from a point to the nearest edge of a closed polygon."""
    best = None
    for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
        dx, dy = bx - ax, by - ay
        k = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
        d = math.hypot(x - ax - k * dx, y - ay - k * dy)
        best = d if best is None else min(best, d)
    return best


def map_icon_art(name):
    """A map icon or lobby symbol from the PNG art that genonline_map_icons.py renders."""
    path = genonline_map_icons.ART / f"{name}.png"
    width, height, rows = genonline_themes.read_png(path.read_bytes())
    if (width, height) != (MAP_ICON_SIZE * SCALE, MAP_ICON_SIZE * SCALE):
        raise SystemExit(f"{path.name} is {width}x{height}, expected {MAP_ICON_SIZE * SCALE} square")
    return [[TRANSPARENT if p[3] == 0 else (p[0] / 255.0, p[1] / 255.0, p[2] / 255.0, p[3] / 255.0) for p in row] for row in rows]


def map_star_piece(size, fill, edge, edge_width):
    """A five point star with an edge band inside its silhouette; fill None draws the outline only.
    The silhouette is the star polygon itself, so the points and corners stay sharp and mitred."""
    unit = size / MAP_GRID
    pts = map_star_points(size)
    band = edge_width * unit

    def sample(x, y):
        if not map_inside(x, y, pts):
            return TRANSPARENT
        if map_edge_distance(x, y, pts) < band:
            return edge
        return fill if fill is not None else TRANSPARENT

    return paint(size, size, sample)


def chat_glyph(w, h):
    """A speech bubble outline with its tail at the bottom left, started mid edge so the stroke closes without a notch."""
    return stroke_glyph(w, h, [[(8.0, 4.0), (12.5, 4.0), (12.5, 10.0), (8.5, 10.0), (6.0, 12.5), (6.0, 10.0),
                                (3.5, 10.0), (3.5, 4.0), (8.0, 4.0)]])


def chevron_right_glyph(w, h):
    """The shared chevron turned to point right."""
    return stroke_glyph(w, h, [[(6.25, 4.5), (9.75, 8.0), (6.25, 11.5)]])


# the communicator and dock icons, drawn without a cell in the glyph colours
DOCK_ICON_SIZE = 16
DOCK_ICONS = {
    "GODockChat": chat_glyph,
    "GODockClose": close_glyph,
    "GODockChevronDown": lambda w, h: chevron_glyph(w, h, False),
    "GenOnlineDockChevronUp": lambda w, h: chevron_glyph(w, h, True),
    "GODockChevronRight": chevron_right_glyph,
}


def pieces2():
    """The second atlas: the slider, the map preview icons and the favourite stars."""
    out = []
    # track and fill: one height, flat, square ends
    th = SLIDER_TRACK_HEIGHT
    for part in ("Left", "Center", "Right"):
        out.append((f"GOSliderTrack{part}", th // 2, th, flat_piece(th // 2, th, SLIDER_TRACK)))
        out.append((f"GOSliderFill{part}", th // 2, th, flat_piece(th // 2, th, SLIDER_FILL)))
    mw, mh = SLIDER_MARKER_SIZE
    for state, color in SLIDER_MARKER.items():
        out.append((f"GOSliderThumb{state}", mw, mh, flat_piece(mw, mh, color)))
    for name in (*genonline_map_icons.ICONS, *genonline_map_icons.GAME_ICONS):
        out.append((name, MAP_ICON_SIZE, MAP_ICON_SIZE, map_icon_art(name)))
    out.append(("GOMapFavouriteOn", STAR_SIZE, STAR_SIZE, map_star_piece(STAR_SIZE, STAR_ON[0], STAR_ON[1], 1.0)))
    # the inside band shows the inner half of a centred 2 unit stroke plus a little, so the outline star stays open
    out.append(("GOMapFavouriteOff", STAR_SIZE, STAR_SIZE, map_star_piece(STAR_SIZE, None, STAR_OFF, 1.25)))
    # white, so the game setup slot cell tints it with the notice colour of the theme
    warning = warning_glyph(DOCK_ICON_SIZE, DOCK_ICON_SIZE)
    out.append(("GOConnectionWarning", DOCK_ICON_SIZE, DOCK_ICON_SIZE,
                paint(DOCK_ICON_SIZE, DOCK_ICON_SIZE, lambda x, y: GLYPH_ACTIVE if warning(x, y) else TRANSPARENT)))
    # white discs and rings of the presence status, tinted with the status colour at draw time
    out.append(("GODotDisc", DOCK_ICON_SIZE, DOCK_ICON_SIZE,
                paint(DOCK_ICON_SIZE, DOCK_ICON_SIZE, lambda x, y: GLYPH_ACTIVE if math.hypot(x - 8.0, y - 8.0) <= 7.75 else TRANSPARENT)))
    out.append(("GODotRing", DOCK_ICON_SIZE, DOCK_ICON_SIZE,
                paint(DOCK_ICON_SIZE, DOCK_ICON_SIZE, lambda x, y: GLYPH_ACTIVE if 4.75 <= math.hypot(x - 8.0, y - 8.0) <= 7.75 else TRANSPARENT)))
    return out


# The icon buttons and the dock icons live in their own atlas, together with the list scroll bar.
ICON_TEXTURE_NAME = "GenOnline_Icons.tga"
ICON_TEXTURE_PATH = DATA / "Art" / "Textures" / ICON_TEXTURE_NAME
ICON_INI_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_Icons.INI"
ICON_ATLAS_WIDTH = 128  # in retail pixels
ICON_TITLE = "the icon buttons, the dock icons and the list scroll bar"


def icon_pieces():
    """The icon atlas: the list scroll bar, the icon buttons and the dock icons."""
    out = []
    # list scroll bar: a channel the thumb fills, like the slider track, then the arrow chevrons and the separator
    pw, ph = SCROLL_PILL_ART
    for part in ("Top", "Center", "Bottom"):
        out.append((f"GOScrollTrack{part}", pw, ph, flat_piece(pw, ph, SCROLL_TRACK)))
        for state, color in SCROLL_PILLS.items():
            out.append((f"GOScrollThumb{state}{part}", pw, ph, flat_piece(pw, ph, color)))
    cw, ch = SCROLL_CHEVRON_ART
    for state, glyph in SCROLL_ARROWS.items():
        out.append((f"GOScrollUp{state}", cw, ch, scroll_chevron_piece(cw, ch, True, glyph)))
        out.append((f"GOScrollDown{state}", cw, ch, scroll_chevron_piece(cw, ch, False, glyph)))
    out.append(("GOScrollLine", 4, 4, flat_piece(4, 4, SCROLL_LINE)))
    for name, state in KEEP_OUT_BUTTONS.items():
        out.append((name, 21, 21, symbol_piece(21, 21, state, keep_out_glyph(21, 21))))
    for name, state in BLOCK_BUTTONS.items():
        out.append((name, 21, 21, symbol_piece(21, 21, state, block_glyph(21, 21))))
    for name, state in REPORT_BUTTONS.items():
        out.append((name, 21, 21, symbol_piece(21, 21, state, warning_glyph(21, 21))))
    for name, state in EDIT_LOBBY_BUTTONS.items():
        out.append((name, 24, 24, symbol_piece(24, 24, state, edit_glyph(24, 24))))
    for name, glyph in DOCK_ICONS.items():
        hit = glyph(DOCK_ICON_SIZE, DOCK_ICON_SIZE)
        for state, color in (("Enabled", GLYPH), ("Hilite", GLYPH_HOVER)):
            out.append((f"{name}{state}", DOCK_ICON_SIZE, DOCK_ICON_SIZE,
                        paint(DOCK_ICON_SIZE, DOCK_ICON_SIZE, lambda x, y, hit=hit, color=color: color if hit(x, y) else TRANSPARENT)))
    return out

# ============================== end of the GO map select section ==============================


# =================================================================================================
# Load road: the GO shell load bar drawn as a road seen from the side, the ground the radar van drives on. Asphalt between
# two kit lines (the three pieces carry Border = LINE_LAYOUT, so the lines keep the kit weight), a dashed centre line, and
# a bronze tint with lit dashes behind the van. Its own atlas. LoadScreen.cpp drawGoShellLoadBar draws it over the
# window ShellGameLoadScreen::init sets to LOAD_ROAD_RECT, load_road_dashes mirrors where the dashes go.
# =================================================================================================

LOAD_ROAD_TEXTURE_NAME = "GenOnline_LoadRoad.tga"
LOAD_ROAD_TEXTURE_PATH = DATA / "Art" / "Textures" / LOAD_ROAD_TEXTURE_NAME
LOAD_ROAD_INI_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_LoadRoad.INI"
LOAD_ROAD_ATLAS_WIDTH = 32  # in retail pixels
LOAD_ROAD_TITLE = "the load screen road"
LOAD_ROAD_RECT = (267, 574, 533, 592)  # 800x600 units: a third of the width, centred, near the bottom


def mix(a, b, t):
    """Blend two palette colours, t of b; alpha 1."""
    ca, cb = rgba(a), rgba(b)
    return tuple(round(((1 - t) * x + t * y) * 255) / 255 for x, y in zip(ca[:3], cb[:3])) + (1.0,)


LOAD_ROAD_LINE = EDGE  # the control edge
LOAD_ROAD_ASPHALT = mix(genonline_themes.PALETTE["ground"], genonline_themes.PALETTE["pushed"], 0.4)  # a warm near-black grey
LOAD_ROAD_DASH = rgba(genonline_themes.PALETTE["empty"], 0.55)  # the road ahead
LOAD_ROAD_DASH_LIT = rgba(genonline_themes.PALETTE["tan"])      # the road behind the van
LOAD_ROAD_TINT = rgba(genonline_themes.PALETTE["bronze"], 0.18)
LOAD_ROAD_DASH_UNITS = 6.0  # half a dash period, in 800x600 units


def road_piece(w, h, side, line, fill, width):
    """Asphalt between a top and a bottom edge line; caps round their outer corners by the line width."""
    left, right = ends(side)

    def sample(x, y):
        for on, cx, outside_x in ((left, width, x < width), (right, w - width, x > w - width)):
            if on and outside_x:
                for cy, outside_y in ((width, y < width), (h - width, y > h - width)):
                    if outside_y and math.hypot(x - cx, y - cy) > width:
                        return TRANSPARENT
        return line if min(y, h - y) < width else fill

    return paint(w, h, sample)


def load_road_pieces():
    """The road at its art sizes: two caps and a tiled middle (Border pieces), the dash in two states and the tint."""
    return [
        ("GORoadL", 8, 18, road_piece(8, 18, "left", LOAD_ROAD_LINE, LOAD_ROAD_ASPHALT, LINE_LAYOUT)),
        ("GORoadC", 8, 18, road_piece(8, 18, "middle", LOAD_ROAD_LINE, LOAD_ROAD_ASPHALT, LINE_LAYOUT)),
        ("GORoadR", 8, 18, road_piece(8, 18, "right", LOAD_ROAD_LINE, LOAD_ROAD_ASPHALT, LINE_LAYOUT)),
        ("GORoadDash", 4, 2, flat_piece(4, 2, LOAD_ROAD_DASH)),
        ("GORoadDashLit", 4, 2, flat_piece(4, 2, LOAD_ROAD_DASH_LIT)),
        ("GORoadTint", 4, 4, flat_piece(4, 4, LOAD_ROAD_TINT)),
    ]


def layout_scale(value, numerator, denominator):
    """800x600 units to pixels as parseScreenRect scales a rect."""
    return (value * numerator + denominator // 2) // denominator


def load_road_window(screen_width, screen_height):
    """The road window ShellGameLoadScreen::init sets, in pixels: (x, y, width, height)."""
    left, top, right, bottom = LOAD_ROAD_RECT
    return (layout_scale(left, screen_width, 800), layout_scale(top, screen_height, 600),
            layout_scale(right - left, screen_width, 800), layout_scale(bottom - top, screen_height, 600))


def load_road_dashes(x, y, width, height, screen_height):
    """drawGoShellLoadBar's centre line: (line, [dash rects]). Dashes are whole pixels on an even period, centred in the
    road with the same padding at both ends, and as thick as the kit line (one more pixel when that centres them)."""
    line = max(1, math.ceil(LINE_LAYOUT * screen_height / 600.0 - 0.01))
    thickness = line + ((height - line) & 1)
    half = max(2, math.floor(LOAD_ROAD_DASH_UNITS * screen_height / 600.0 + 0.5))
    period = 2 * half
    length = max(2, 2 * (half // 2))
    span = width - 2 * (height // 2)
    count = (span - length) // period + 1 if span >= length else 0
    total = (count - 1) * period + length if count else 0
    # a road of odd width takes one more pixel per dash, so both ends keep the same whole pixel padding
    if count and (width - total) & 1:
        length, total = length + 1, total + 1
    pad = (width - total) // 2
    top = y + (height - thickness) // 2
    return line, [(x + pad + k * period, top, x + pad + k * period + length, top + thickness) for k in range(count)]

# ============================== end of the load road section ==============================


# =================================================================================================
# Load splash: a Minecraft style line, one per launch, picked from the wall clock (never a game random stream), said by
# the radar van of the GO logo in a speech bubble whose tail points at its dish. LoadScreen.cpp GENONLINE_LOAD_SPLASHES holds the
# same lines as FETCH_OR_SUBSTITUTE labels, drawGoLogoBubble draws the bubble from ShellGameLoadScreen::drawCredit and
# bubble_layout mirrors it with an estimated text size. The bubble art is its own atlas, as it pairs
# with the van art.
# =================================================================================================

LOAD_SPLASHES = (
    ("GUI:GOLoadSplash1", "Working eyes at your disposal."),
    ("GUI:GOLoadSplash2", "Let us see what they are up to."),
    ("GUI:GOLoadSplash3", "Nothing is private."),
    ("GUI:GOLoadSplash4", "GLA radar service."),
    ("GUI:GOLoadSplash5", "What station you need, general?"),
    ("GUI:GOLoadSplash6", "Better reception there?"),
    ("GUI:GOLoadSplash7", "Keep me out of sight."),
    ("GUI:GOLoadSplash8", "Let's go where it is safe."),
    ("GUI:GOLoadSplash9", "We get signal everywhere."),
)
SPLASH_FONT_SIZE = 16      # Consolas bold
BUBBLE_WRAP_UNITS = 260    # the wrap width, scaled like the font: long lines take two lines, short ones one
URL_FONT_SIZE = 14
CREDIT_URL_TOP = 362       # LoadScreen.cpp CREDIT_URL_TOP
LOGO_ASPECT = (1282, 494)  # GOLoadLogo Coords

BUBBLE_TEXTURE_NAME = "GenOnline_LoadBubble.tga"
BUBBLE_TEXTURE_PATH = DATA / "Art" / "Textures" / BUBBLE_TEXTURE_NAME
BUBBLE_INI_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_LoadBubble.INI"
BUBBLE_ATLAS_WIDTH = 64  # in retail pixels
BUBBLE_TITLE = "the load screen speech bubble"
BUBBLE_FILL = rgba(genonline_themes.PALETTE["text"])  # cream
BUBBLE_LINE = rgba(genonline_themes.PALETTE["ink"])   # the van's outline colour
BUBBLE_TEXT = genonline_themes.PALETTE["ink"]
BUBBLE_CORNER = 8          # art units of a corner piece; a 9-slice, so corners keep their size at any line count
BUBBLE_EDGE = 4            # art units of the stretched edges and the centre
BUBBLE_RADIUS = 7.0
BUBBLE_LINE_WIDTH = 1.0    # about the van art's outline at the bubble's size
BUBBLE_TAIL = (12, 10)     # width and height, the tip at the bottom centre
BUBBLE_TAIL_OVER = 1.5     # the tail's top rows cover the bubble's bottom line, so the two read as one shape
# the rules by their LoadScreen.cpp names: the logo van's dish rim in GOLoadLogo texels (logo_dish measures it) and the
# fade in, from the credit's start
BUBBLE_CONSTANTS = {"GENONLINE_LOGO_DISH_X": 306, "GENONLINE_LOGO_DISH_Y": 0, "GENONLINE_BUBBLE_SHOW_MS": 600}
BUBBLE_MARGIN_UNITS = 8.0
BUBBLE_TIP_GAP_UNITS = 2.0  # the tip stops this far over the dish rim, in 800x600 units
LOGO_TEXTURE_PATH = DATA / "Art" / "Textures" / "GenOnline_LoadLogo.tga"
LOGO_COORDS = (383, 9, 1665, 503)  # GOLoadLogo Coords


def bubble_slice(w, h, left, top, right, bottom):
    """One slice of the bubble's 9-slice: cream inside an ink line BUBBLE_LINE_WIDTH wide, corners rounded where two
    closed sides meet; left/top/right/bottom say which sides of the piece are the bubble's edge."""
    r = BUBBLE_RADIUS

    def sample(x, y):
        sides = [d for d, on in ((x, left), (y, top), (w - x, right), (h - y, bottom)) if on]
        d = min(sides) if sides else float("inf")
        cx = r if left else (w - r if right else None)
        cy = r if top else (h - r if bottom else None)
        if cx is not None and cy is not None and (x < r if left else x > w - r) and (y < r if top else y > h - r):
            d = r - math.hypot(x - cx, y - cy)
        if d < 0:
            return TRANSPARENT
        return BUBBLE_LINE if d < BUBBLE_LINE_WIDTH else BUBBLE_FILL

    return paint(w, h, sample)


def bubble_tail(w, h):
    """The tail: a triangle down to its tip at the bottom centre, lined on its two sides, its top rows all cream."""
    half = w / 2.0
    drop = h - BUBBLE_TAIL_OVER
    slope = math.hypot(half, drop)

    def sample(x, y):
        if y < BUBBLE_TAIL_OVER:
            return BUBBLE_FILL
        reach = half * (1 - (y - BUBBLE_TAIL_OVER) / drop)
        if abs(x - half) > reach:
            return TRANSPARENT
        d = (reach - abs(x - half)) * drop / slope  # to the nearer slanted side
        return BUBBLE_LINE if d < BUBBLE_LINE_WIDTH else BUBBLE_FILL

    return paint(w, h, sample)


def bubble_pieces():
    c, e = BUBBLE_CORNER, BUBBLE_EDGE
    tw, th = BUBBLE_TAIL
    return [
        ("GOBubbleTL", c, c, bubble_slice(c, c, True, True, False, False)),
        ("GOBubbleT", e, c, bubble_slice(e, c, False, True, False, False)),
        ("GOBubbleTR", c, c, bubble_slice(c, c, False, True, True, False)),
        ("GOBubbleL", c, e, bubble_slice(c, e, True, False, False, False)),
        ("GOBubbleC", e, e, bubble_slice(e, e, False, False, False, False)),
        ("GOBubbleR", c, e, bubble_slice(c, e, False, False, True, False)),
        ("GOBubbleBL", c, c, bubble_slice(c, c, True, False, False, True)),
        ("GOBubbleB", e, c, bubble_slice(e, c, False, False, False, True)),
        ("GOBubbleBR", c, c, bubble_slice(c, c, False, False, True, True)),
        ("GOBubbleTail", tw, th, bubble_tail(tw, th)),
    ]


def text_size(text, point_size):
    """A generous estimate of a Consolas line in pixels: 0.75 of the point size per character, 1.6 tall."""
    return math.ceil(len(text) * 0.75 * point_size), math.ceil(1.6 * point_size)


def font_scale(screen_width, screen_height):
    """GlobalLanguage ResolutionFontSizeMethod_Strict."""
    return min(screen_width / 800.0, screen_height / 600.0)


def splash_text_block(text, screen_width, screen_height):
    """The splash as the wrapped DisplayString lays it out: (lines, width, height, line height). Greedy word wrap at
    BUBBLE_WRAP_UNITS times the font scale, with text_size's per character estimate."""
    scale = font_scale(screen_width, screen_height)
    point = int(SPLASH_FONT_SIZE * scale)
    wrap = int(BUBBLE_WRAP_UNITS * scale)
    lines = []
    for word in text.split(" "):
        candidate = f"{lines[-1]} {word}" if lines else word
        if lines and text_size(candidate, point)[0] < wrap:
            lines[-1] = candidate
        else:
            lines.append(word)
    line_height = text_size("x", point)[1]
    return lines, max(text_size(line, point)[0] for line in lines), line_height * len(lines), line_height


def logo_rect(screen_width, screen_height):
    unit = screen_height / 600.0
    top, height = int(genonline_themes.LOAD_LOGO_TOP * unit), int(genonline_themes.LOAD_LOGO_HEIGHT * unit)
    width = height * LOGO_ASPECT[0] // LOGO_ASPECT[1]
    left = screen_width // 2 - width // 2
    return left, top, left + width, top + height


def url_rect(screen_width, screen_height):
    w, h = text_size("www.generals.online", int(URL_FONT_SIZE * font_scale(screen_width, screen_height)))
    top = int(CREDIT_URL_TOP * screen_height / 600.0)
    return screen_width // 2 - w // 2, top, screen_width // 2 - w // 2 + w, top + h


def logo_dish(rows=None):
    """The logo van's radar dish rim in GOLoadLogo texels, measured from the art: the topmost opaque row of the logo is
    the rim of the dish pair on the mast, and the rim point is the middle of that row's opaque run."""
    if rows is None:
        rows = genonline_themes.read_tga(LOGO_TEXTURE_PATH.read_bytes())[2]
    left, top, right, bottom = LOGO_COORDS
    for y in range(top, bottom):
        xs = [x for x in range(left, right) if rows[y][x][3] > 128]
        if xs:
            return (min(xs) + max(xs)) // 2 - left, y - top
    raise SystemExit("the logo art is empty")


def logo_dish_screen(screen_width, screen_height):
    """drawCredit: the dish rim on screen, through the logo's own placement."""
    left, top, right, bottom = logo_rect(screen_width, screen_height)
    return (left + BUBBLE_CONSTANTS["GENONLINE_LOGO_DISH_X"] * (right - left) // LOGO_ASPECT[0],
            top + BUBBLE_CONSTANTS["GENONLINE_LOGO_DISH_Y"] * (bottom - top) // LOGO_ASPECT[1])


def bubble_tip(screen_width, screen_height):
    """Where the tail points: BUBBLE_TIP_GAP_UNITS over the dish rim."""
    x, y = logo_dish_screen(screen_width, screen_height)
    return x, y - int(BUBBLE_TIP_GAP_UNITS * screen_height / 600.0)


def bubble_layout(tip, text_width, text_height, line_height, screen_width, screen_height):
    """drawGoLogoBubble: {"bubble", "corner", "tail", "text"}. Every size follows the font's line height: corners of
    3/5 line, padding of a quarter line above and below and half a line at the sides, so the bubble grows upward by a
    line per wrapped line from a bottom edge fixed over the tip. Three quarters of it sit left of the tip, kept on screen
    with a margin; the tail hangs from the bottom to the tip, sliding along the straight part when it is pulled back."""
    tip_x, tip_y = tip
    corner = line_height * 3 // 5
    tail_w, tail_h, over = line_height * 9 // 10, line_height * 3 // 4, line_height * 9 // 80
    height = max(text_height + line_height // 2, 2 * corner)
    width = max(text_width + line_height, 2 * corner + tail_w)
    margin = int(BUBBLE_MARGIN_UNITS * screen_height / 600.0)
    left = max(margin, min(tip_x - width * 3 // 4, screen_width - margin - width))
    bottom = tip_y - tail_h + over
    top = bottom - height
    centre = max(left + corner + tail_w // 2, min(tip_x, left + width - corner - tail_w // 2))
    tail_left, tail_top = centre - tail_w // 2, bottom - over
    text_left, text_top = left + (width - text_width) // 2, top + (height - text_height) // 2
    return {"bubble": (left, top, left + width, bottom), "corner": corner,
            "tail": (tail_left, tail_top, tail_left + tail_w, tail_top + tail_h),
            "text": (text_left, text_top, text_left + text_width, text_top + text_height)}


def bubble_alpha(shown_ms):
    """Hidden until GENONLINE_BUBBLE_SHOW_MS after the credit's start, when the logo has faded in, then whole; it stays."""
    return 255 if shown_ms >= BUBBLE_CONSTANTS["GENONLINE_BUBBLE_SHOW_MS"] else 0


def splash_pick(now):
    """The splash index, picked once per launch from the clock."""
    return now % len(LOAD_SPLASHES)

# ============================== end of the load splash section ==============================


# =================================================================================================
# Load bar van: the GO radar van in side view drives along the shell load road, wheels turning while progress moves,
# dust puffs behind the rear wheel and the body bobbing on its suspension. Every image is drawn on the same 256x156
# canvas, so every layer shares one origin, Coords are texels. LoadScreen.cpp drawGoLoadBarVan draws it from
# drawGoShellLoadBar only, the other bars stay plain. The van_* functions below mirror its rules.
# =================================================================================================

VAN_SOURCES = Path(__file__).resolve().parent / "art" / "van-side"
# the layers, drawn body, dish, wheels on one canvas, and the puff, the full van frames are the reference they stack to
VAN_LAYER_FILES = {"body": "van-layer-body-nodish.png", "dish": "van-layer-dish.png",
                   "wheels": "van-layer-wheels-frames.png", "puff": "van-dust-puff.png"}
VAN_FRAMES_PNG = VAN_SOURCES / "van-side-frames-256.png"  # four full frames, wheels at 0/22.5/45/67.5 degrees
VAN_TEXTURE_NAME = "GenOnline_Van.tga"
VAN_TEXTURE_PATH = DATA / "Art" / "Textures" / VAN_TEXTURE_NAME
VAN_INI_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_Van.INI"
VAN_GAP = 2  # clear texels between images
VAN_WHEEL_FRAMES = 4

# the draw rules, by their LoadScreen.cpp names, art values are canvas texels, times milliseconds
VAN_CONSTANTS = {
    "GENONLINE_VAN_FRAME_WIDTH": 256, "GENONLINE_VAN_FRAME_HEIGHT": 156,
    "GENONLINE_VAN_OUTLINE_TOP": 5, "GENONLINE_VAN_OUTLINE_BOTTOM": 152, "GENONLINE_VAN_OUTLINE_LEFT": 14, "GENONLINE_VAN_OUTLINE_RIGHT": 247,
    "GENONLINE_VAN_TYRE_BOTTOM": 145, "GENONLINE_VAN_REAR_TYRE": 46, "GENONLINE_VAN_BUMPER": 240,
    "GENONLINE_VAN_MIN_HEIGHT": 20, "GENONLINE_VAN_WHEEL_FRAMES": VAN_WHEEL_FRAMES, "GENONLINE_VAN_FRAME_MS": 83, "GENONLINE_VAN_STALL_MS": 500,
    "GENONLINE_VAN_SETTLE_MS": 300, "GENONLINE_VAN_FORGET_MS": 1000, "GENONLINE_VAN_BOB": 2, "GENONLINE_VAN_DISH_LAG_MS": 90, "GENONLINE_VAN_WAVE_MS": 10000,
    "GENONLINE_VAN_PUFFS": 12, "GENONLINE_VAN_PUFF_SPAWN_X": 44, "GENONLINE_VAN_PUFF_SPAWN_Y": 138, "GENONLINE_VAN_PUFF_JITTER": 4,
    "GENONLINE_VAN_PUFF_DRIFT_X": 24, "GENONLINE_VAN_PUFF_DRIFT_Y": 40, "GENONLINE_VAN_PUFF_START": 16, "GENONLINE_VAN_PUFF_END": 40,
    "GENONLINE_VAN_PUFF_LIFE_MS": 500, "GENONLINE_VAN_PUFF_LIFE_SPREAD_MS": 300, "GENONLINE_VAN_PUFF_GAP_MS": 40, "GENONLINE_VAN_PUFF_TRAVEL": 50,
    "GENONLINE_VAN_PUFF_CREDIT": 3, "GENONLINE_VAN_PUFF_ALPHA": 255,
}
VAN_REAL_CONSTANTS = {"GENONLINE_VAN_BOB_HZ_A": 3.3, "GENONLINE_VAN_BOB_HZ_B": 5.1, "GENONLINE_VAN_BOB_PHASE_B": 1.3, "GENONLINE_VAN_BOB_WEIGHT_A": 0.6}
VAN = VAN_CONSTANTS
VAN_SPAN = VAN["GENONLINE_VAN_OUTLINE_BOTTOM"] - VAN["GENONLINE_VAN_OUTLINE_TOP"]  # the van height covers the outline rows


def van_strip_frames(path, frames=VAN_WHEEL_FRAMES):
    """Split a strip of frames side by side into frames of (width, height, rows of byte tuples)."""
    width, height, rows = genonline_themes.read_png(path.read_bytes())
    cell = width // frames
    if cell * frames != width:
        raise SystemExit(f"{path.name} is not {frames} frames wide")
    return [(cell, height, [row[k * cell:(k + 1) * cell] for row in rows]) for k in range(frames)]


def van_images(sources=VAN_SOURCES):
    """The van images as (name, width, height, rows of (r, g, b, a) bytes): body, dish and wheel frames on the 256x156
    canvas, and the puff."""
    body = genonline_themes.read_png((sources / VAN_LAYER_FILES["body"]).read_bytes())
    dish = genonline_themes.read_png((sources / VAN_LAYER_FILES["dish"]).read_bytes())
    puff = genonline_themes.read_png((sources / VAN_LAYER_FILES["puff"]).read_bytes())
    wheels = van_strip_frames(sources / VAN_LAYER_FILES["wheels"])
    out = [("GOVanBody",) + body, ("GOVanDish",) + dish]
    out += [(f"GOVanWheels{k}",) + frame for k, frame in enumerate(wheels)]
    return out + [("GOVanPuff",) + puff]


def van_dilate(width, height, rows):
    """Give every clear texel the colour of its nearest drawn one, alpha kept, so filtering never pulls in the white the
    art stores under its clear texels."""
    out = [list(row) for row in rows]
    frontier = [(x, y) for y in range(height) for x in range(width) if rows[y][x][3]]
    seen = {p for p in frontier}
    while frontier:
        grown = []
        for x, y in frontier:
            for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if 0 <= nx < width and 0 <= ny < height and (nx, ny) not in seen:
                    seen.add((nx, ny))
                    out[ny][nx] = out[y][x][:3] + (0,)
                    grown.append((nx, ny))
        frontier = grown
    if not seen:
        out = [[(0, 0, 0, 0)] * width for _ in range(height)]
    return out


def van_pack(images):
    """Shelf-pack the images with VAN_GAP clear texels between them into the smallest power-of-two texture; returns
    ({name: (left, top)}, (width, height))."""
    best = None
    for width in (256, 512, 1024, 2048):
        placements, x, y, shelf = {}, 0, 0, 0
        for name, w, h, _ in sorted(images, key=lambda it: (-it[2], -it[1], it[0])):
            if w > width:
                break
            if x + w > width:
                x, y, shelf = 0, y + shelf + VAN_GAP, 0
            placements[name] = (x, y)
            x += w + VAN_GAP
            shelf = max(shelf, h)
        else:
            height = 1
            while height < y + shelf:
                height *= 2
            if best is None or width * height < best[1][0] * best[1][1]:
                best = (placements, (width, height))
    return best


def build_van(sources=VAN_SOURCES):
    """Return the van texture TGA, its INI text and the placements {name: (left, top, width, height)}."""
    images = van_images(sources)
    placements, (width, height) = van_pack(images)
    atlas = [[TRANSPARENT] * width for _ in range(height)]
    rects = {}
    for name, w, h, rows in images:
        left, top = placements[name]
        rects[name] = (left, top, w, h)
        for y, row in enumerate(van_dilate(w, h, rows)):
            atlas[top + y][left:left + w] = [tuple(c / 255.0 for c in t) for t in row]
    lines = [
        f"; Generals Online load bar van: points the van images at {VAN_TEXTURE_NAME}.",
        "; Generated by GenOnline/tools/genonline_ui_kit.py from GenOnline/tools/art/van-side; edit the script, not this file. Coords are texels.",
        "",
    ]
    for name in sorted(rects, key=str.lower):
        left, top, w, h = rects[name]
        lines += [
            f"MappedImage {name}",
            f"  Texture = {VAN_TEXTURE_NAME}",
            f"  TextureWidth = {width}",
            f"  TextureHeight = {height}",
            f"  Coords = Left:{left} Top:{top} Right:{left + w} Bottom:{top + h}",
            "  Status = NONE",
            "End",
            "",
        ]
    return tga_bytes(atlas), "\r\n".join(lines), rects


def van_scale(value, height):
    """Canvas texels to pixels for a van height pixels tall over the outline rows, rounded."""
    return (value * height + VAN_SPAN // 2) // VAN_SPAN


def van_above(road):
    """The van height over a bar (about 1.8 times the road height, at least GENONLINE_VAN_MIN_HEIGHT) and the strip above the
    road it can reach at any progress, bob and puffs included: (left, top, right, bottom)."""
    left, top, right, bottom = road
    height = max(VAN["GENONLINE_VAN_MIN_HEIGHT"], (bottom - top) * 9 // 5)
    s = lambda v: van_scale(v, height)  # noqa: E731
    lowest = left + s(VAN["GENONLINE_VAN_BUMPER"] - VAN["GENONLINE_VAN_REAR_TYRE"]) - s(VAN["GENONLINE_VAN_BUMPER"])
    return height, (lowest, top - s(VAN["GENONLINE_VAN_TYRE_BOTTOM"] - VAN["GENONLINE_VAN_OUTLINE_TOP"] + VAN["GENONLINE_VAN_BOB"]), right, top)


def van_layout(road, progress, above_clear):
    """Where placeGoVan puts the van on the shell road: (height, canvas rect), or None when above_clear(strip) says
    another window is in the way. Tyres on the road's top edge; its position marks progress: the rear tyre at the road
    start at 0%, the front of the outline at the road end at 100%."""
    height, strip = van_above(road)
    if not above_clear(strip):
        return None
    s = lambda v: van_scale(v, height)  # noqa: E731
    first = road[0] + s(VAN["GENONLINE_VAN_BUMPER"] - VAN["GENONLINE_VAN_REAR_TYRE"])
    last = road[2] - s(VAN["GENONLINE_VAN_OUTLINE_RIGHT"] - VAN["GENONLINE_VAN_BUMPER"])
    bumper = first + (last - first) * max(0, min(100, progress)) // 100
    x0, y0 = bumper - s(VAN["GENONLINE_VAN_BUMPER"]), road[1] - s(VAN["GENONLINE_VAN_TYRE_BOTTOM"])
    return height, (x0, y0, x0 + s(VAN["GENONLINE_VAN_FRAME_WIDTH"]), y0 + s(VAN["GENONLINE_VAN_FRAME_HEIGHT"]))


def load_road_lit_end(road, progress):
    """Where drawGoShellLoadBar ends the lit road: by progress, so it fills the whole road at 100% under the van."""
    end = road[0] + (road[2] - road[0]) * max(0, min(100, progress)) // 100
    return max(road[0], min(road[2], end))


def van_settle(now, changed_at):
    """(moving, envelope): moving until progress has stood still GENONLINE_VAN_STALL_MS, then the wiggle fades out over
    GENONLINE_VAN_SETTLE_MS."""
    still = now - changed_at
    if still < VAN["GENONLINE_VAN_STALL_MS"]:
        return True, 1.0
    return False, max(0.0, 1.0 - (still - VAN["GENONLINE_VAN_STALL_MS"]) / VAN["GENONLINE_VAN_SETTLE_MS"])


def van_wheel_frame(now, moving, frame):
    """The wheel frame: from the clock at about 12 per second while moving, the last one while parked."""
    return (now // VAN["GENONLINE_VAN_FRAME_MS"]) % VAN["GENONLINE_VAN_WHEEL_FRAMES"] if moving else frame


def van_wave(now):
    """The suspension rhythm in -1..1: two sines at unrelated rates, so the bounce never repeats a beat. The clock wraps
    first, on GENONLINE_VAN_WAVE_MS that holds whole beats of both, so the phase keeps its precision at any uptime."""
    r = VAN_REAL_CONSTANTS
    t = (now % VAN["GENONLINE_VAN_WAVE_MS"]) / 1000.0
    return (r["GENONLINE_VAN_BOB_WEIGHT_A"] * math.sin(2 * math.pi * r["GENONLINE_VAN_BOB_HZ_A"] * t)
            + (1 - r["GENONLINE_VAN_BOB_WEIGHT_A"]) * math.sin(2 * math.pi * r["GENONLINE_VAN_BOB_HZ_B"] * t + r["GENONLINE_VAN_BOB_PHASE_B"]))


def van_wiggle(now, height, envelope):
    """(body bob, dish sway) in whole pixels: the body bobs GENONLINE_VAN_BOB canvas texels at most, the dish follows the same
    rhythm GENONLINE_VAN_DISH_LAG_MS later, one pixel sideways; both settle with the envelope."""
    bob = math.floor(VAN["GENONLINE_VAN_BOB"] * height / VAN_SPAN * envelope * van_wave(now) + 0.5)
    sway = math.floor(envelope * van_wave(now - VAN["GENONLINE_VAN_DISH_LAG_MS"]) + 0.5)
    return bob, sway


def van_hash(value):
    return (value * 2654435761) & 0xFFFFFFFF


def van_puff_life(h):
    """A puff's life from its hash: GENONLINE_VAN_PUFF_LIFE_MS plus a slice of the hash wide enough for the whole spread."""
    return VAN["GENONLINE_VAN_PUFF_LIFE_MS"] + (h >> 20) % VAN["GENONLINE_VAN_PUFF_LIFE_SPREAD_MS"]


class VanBar:
    """One bar's van state as drawGoLoadBarVan keeps it: the progress clock, the wheel frame and a fixed ring of puffs."""

    def __init__(self, now, progress, position):
        self.progress, self.position, self.changed_at = progress, position, now - VAN["GENONLINE_VAN_STALL_MS"] - VAN["GENONLINE_VAN_SETTLE_MS"]
        self.spawned_at, self.frame, self.credit, self.next = now, 0, 0.0, 0
        self.puffs = [None] * VAN["GENONLINE_VAN_PUFFS"]  # (born, life, x, y, height)

    def step(self, now, progress, position, layout):
        """Advance to now and return (moving, envelope); spawns a puff behind the rear wheel of the layout rect as the van
        moves forward (position is its left edge)."""
        if progress != self.progress:
            self.progress, self.changed_at = progress, now
        moving, envelope = van_settle(now, self.changed_at)
        self.frame = van_wheel_frame(now, moving, self.frame)
        travel = max(0, position - self.position)
        self.position = position
        if not moving or layout is None:
            self.credit = 0.0
            return moving, envelope
        height, (x0, y0, _, _) = layout
        self.credit = min(float(VAN["GENONLINE_VAN_PUFF_CREDIT"]),
                          self.credit + travel / max(1, van_scale(VAN["GENONLINE_VAN_PUFF_TRAVEL"], height)))
        if self.credit >= 1.0 and now - self.spawned_at >= VAN["GENONLINE_VAN_PUFF_GAP_MS"]:
            self.credit -= 1.0
            self.spawned_at = now
            h = van_hash(now + self.next)
            jitter = VAN["GENONLINE_VAN_PUFF_JITTER"]
            x = x0 + van_scale(VAN["GENONLINE_VAN_PUFF_SPAWN_X"] + (h >> 8) % (2 * jitter + 1) - jitter, height)
            y = y0 + van_scale(VAN["GENONLINE_VAN_PUFF_SPAWN_Y"] + (h >> 16) % (2 * jitter + 1) - jitter, height)
            life = van_puff_life(h)
            self.puffs[self.next] = (now, life, x, y, height)
            self.next = (self.next + 1) % VAN["GENONLINE_VAN_PUFFS"]
        return moving, envelope

    def puff_rects(self, now, aspect):
        """The live puffs as (left, top, right, bottom, alpha): they drift back and up, grow and fade over their life."""
        out = []
        for puff in self.puffs:
            if puff is None or now - puff[0] >= puff[1]:
                continue
            born, life, x, y, height = puff
            t = (now - born) / life
            size = van_scale(VAN["GENONLINE_VAN_PUFF_START"], height) + (van_scale(VAN["GENONLINE_VAN_PUFF_END"], height)
                                                                  - van_scale(VAN["GENONLINE_VAN_PUFF_START"], height)) * t
            cx = x - van_scale(VAN["GENONLINE_VAN_PUFF_DRIFT_X"], height) * t
            cy = y - van_scale(VAN["GENONLINE_VAN_PUFF_DRIFT_Y"], height) * t
            w, h = int(size), int(size * aspect)
            out.append((int(cx) - w // 2, int(cy) - h // 2, int(cx) - w // 2 + w, int(cy) - h // 2 + h,
                        int(VAN["GENONLINE_VAN_PUFF_ALPHA"] * (1 - t))))
        return out

# ============================== end of the load bar van section ==============================


# =================================================================================================
# Unit info: the rank chevrons and the ammo and contain pips the game draws over selected units (Drawable.cpp drawVeterancy,
# drawAmmo, drawContained), under the retail names at the retail sizes. All are smooth shapes inside one thin dark outline, so
# they stay clean at any size: the rank chevrons a light top edge over the retail yellow and orange, the ammo pips a lit gold
# shell and the contain pips one lozenge for full and empty. Its own atlas.
# =================================================================================================

UNIT_INFO_TEXTURE_NAME = "GenOnline_UnitInfo.tga"
UNIT_INFO_TEXTURE_PATH = DATA / "Art" / "Textures" / UNIT_INFO_TEXTURE_NAME
UNIT_INFO_INI_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_UnitInfo.INI"
UNIT_INFO_ATLAS_WIDTH = 64
UNIT_INFO_SCALE = 3  # texels per retail px, about the screen px the engine draws one at, which it shrinks without mipmaps, so no texel is skipped
UNIT_INFO_TITLE = "the unit rank chevrons and ammo and contain pips"

# A rank chevron is a gold band bent up to a point inside a thin outline, drawn as a smooth shape so it stays clean at any size:
# a light top edge, the retail yellow and the retail orange underside. Each is measured in retail px.
UNIT_CHEVRON_LIGHT = rgba("#FFFBB0")
UNIT_CHEVRON_GOLD = rgba("#F9EC00")
UNIT_CHEVRON_ORANGE = rgba("#EE8900")
UNIT_CHEVRON_OUTLINE = rgba("#0A0B08", 0.95)
UNIT_CHEVRON_APEX = 0.85     # from the top of a chevron down to its point
UNIT_CHEVRON_SLOPE = 1.0     # down per across along each wing, a right angle at the point
UNIT_CHEVRON_INSET = 0.65    # from the sides in to the straight cut wing ends, so the outline stays inside the image
UNIT_CHEVRON_BAND = 1.3      # of gold under the top edge, measured straight down
UNIT_CHEVRON_LIGHT_DEPTH = 0.3  # of the light top edge, measured straight down
UNIT_CHEVRON_EDGE = 0.55     # of outline around the gold, mitred so the point stays sharp
UNIT_CHEVRON_STEP = 2.5      # between stacked chevrons
UNIT_SAMPLES = 3             # samples per texel and axis, so smooth shapes keep soft edges


def unit_polygon_distance(x, y, points):
    """Signed distance from a point to a polygon, negative inside."""
    d = map_edge_distance(x, y, points)
    inside = False
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
        if (ay > y) != (by > y) and x < ax + (y - ay) * (bx - ax) / (by - ay):
            inside = not inside
    return -d if inside else d


def unit_smooth_piece(w, h, sample):
    """sample(x, y) -> rgba or None in retail px, averaged over UNIT_SAMPLES squared points in each texel."""
    step = 1.0 / (UNIT_INFO_SCALE * UNIT_SAMPLES)
    texels = []
    for ty in range(h * UNIT_INFO_SCALE):
        row = []
        for tx in range(w * UNIT_INFO_SCALE):
            hits = [sample((tx * UNIT_SAMPLES + sx + 0.5) * step, (ty * UNIT_SAMPLES + sy + 0.5) * step)
                    for sy in range(UNIT_SAMPLES) for sx in range(UNIT_SAMPLES)]
            hits = [c for c in hits if c is not None]
            if not hits:
                row.append(TRANSPARENT)
                continue
            a = sum(c[3] for c in hits)
            row.append(tuple(sum(c[i] * c[3] for c in hits) / a for i in range(3)) + (a / UNIT_SAMPLES ** 2,))
        texels.append(row)
    return texels


def unit_chevrons_height(count):
    """The image height in retail px of count stacked chevrons."""
    return round(5 + (count - 1) * UNIT_CHEVRON_STEP)


def unit_chevrons_piece(count, w=5):
    """count rank chevrons stacked UNIT_CHEVRON_STEP apart, each wing cut straight down at its end. The outline is the gold
    widened by UNIT_CHEVRON_EDGE along every edge, so it meets in sharp mitres."""
    middle = w / 2.0
    rise = UNIT_CHEVRON_EDGE * math.hypot(1.0, UNIT_CHEVRON_SLOPE)

    def sample(x, y):
        across = abs(x - middle)
        reach = middle - UNIT_CHEVRON_INSET
        for i in range(count):
            depth = y - (i * UNIT_CHEVRON_STEP + UNIT_CHEVRON_APEX + UNIT_CHEVRON_SLOPE * across)
            if 0.0 <= depth <= UNIT_CHEVRON_BAND and across <= reach:
                return UNIT_CHEVRON_LIGHT if depth < UNIT_CHEVRON_LIGHT_DEPTH else UNIT_CHEVRON_GOLD if depth < 0.8 else UNIT_CHEVRON_ORANGE
            # Past the wing end the outline keeps the depth the wing has at its end, so it closes the cut square.
            end_depth = y - (i * UNIT_CHEVRON_STEP + UNIT_CHEVRON_APEX + UNIT_CHEVRON_SLOPE * min(across, reach))
            if -rise <= depth and end_depth <= UNIT_CHEVRON_BAND + rise and across <= reach + UNIT_CHEVRON_EDGE:
                return UNIT_CHEVRON_OUTLINE
        return None

    return unit_smooth_piece(w, unit_chevrons_height(count), sample)


# A full contain pip is near white because the engine tints it green or blue: a white centre column, light grey sides, the
# retail grey V across the upper body and a grey lower facet. An empty one is the retail warm grey, a little see
# through so it sits on the ground.
UNIT_PIP_WHITE = rgba("#FFFFFF")
UNIT_PIP_SIDE = rgba("#CDCDCD")
UNIT_PIP_SHADE = rgba("#818181")
UNIT_PIP_WELL = rgba("#736356", 0.75)
UNIT_PIP_OUTLINE = rgba("#0A0B08", 0.92)
UNIT_PIP_OUTLINE_WIDTH = 0.55  # retail px, about one screen pixel at 1080p
UNIT_PIP_TIP = 1.75            # retail px from a point of the lozenge to its straight sides
UNIT_PIP_V = (3.75, 4.6, 0.45)  # retail px from the top to the centre of the V at the sides and at the middle, and its half thickness
UNIT_PIP_INSET = (0.25, 0.4)   # retail px from the sides and from the ends of the image, so the outline stays inside it


def unit_pip_piece(w, h, full):
    """A contain pip, a narrow vertical hexagon with pointed ends, drawn smooth so its outline is even on every side."""
    left, right, top, bottom, middle = UNIT_PIP_INSET[0], w - UNIT_PIP_INSET[0], UNIT_PIP_INSET[1], h - UNIT_PIP_INSET[1], w / 2.0
    hexagon = [(middle, top), (right, top + UNIT_PIP_TIP), (right, bottom - UNIT_PIP_TIP),
               (middle, bottom), (left, bottom - UNIT_PIP_TIP), (left, top + UNIT_PIP_TIP)]
    lower = hexagon[2:5]

    def sample(x, y):
        d = unit_polygon_distance(x, y, hexagon)
        if d >= 0.0:
            return None
        if d > -UNIT_PIP_OUTLINE_WIDTH:
            return UNIT_PIP_OUTLINE
        if not full:
            return UNIT_PIP_WELL
        v = UNIT_PIP_V[1] - (UNIT_PIP_V[1] - UNIT_PIP_V[0]) * abs(x - middle) / (middle - left)
        if abs(y - v) < UNIT_PIP_V[2] or min(map_edge_distance(x, y, [a, b]) for a, b in zip(lower, lower[1:])) < 2 * UNIT_PIP_OUTLINE_WIDTH:
            return UNIT_PIP_SHADE
        return UNIT_PIP_WHITE if abs(x - middle) < 0.5 else UNIT_PIP_SIDE

    return unit_smooth_piece(w, h, sample)


# An ammo pip is a shell: a pointed tip over a straight case with a dark seam between them, inside the same thin outline as the
# contain pips. A full shell is gold lit from the left with a near white highlight down its upper middle, an empty one the see
# through warm grey of an empty contain pip.
UNIT_AMMO_LIT = rgba("#FFD85A")
UNIT_AMMO_GOLD = rgba("#FFF200")
UNIT_AMMO_SHADE = rgba("#D06A00")
UNIT_AMMO_TIP = rgba("#FF9A10")
UNIT_AMMO_HIGHLIGHT = rgba("#FFFCC8")
UNIT_AMMO_BASE = rgba("#FBAF5D")
UNIT_AMMO_INSET = (0.25, 0.4)  # retail px from the sides and from the ends of the image, so the outline stays inside it
UNIT_AMMO_SHOULDER = 2.1       # retail px from the top to where the tip reaches the full width
UNIT_AMMO_SEAM = (3.0, 3.45)   # retail px from the top to the top and the bottom of the seam
UNIT_AMMO_BASE_HEIGHT = 0.7    # retail px of the lighter base ring


def unit_ammo_piece(w, h, full):
    """An ammo pip, a shell with a pointed tip, drawn smooth so its outline is even on every side."""
    left, right, top, bottom, middle = UNIT_AMMO_INSET[0], w - UNIT_AMMO_INSET[0], UNIT_AMMO_INSET[1], h - UNIT_AMMO_INSET[1], w / 2.0
    shell = [(left, bottom), (left, top + UNIT_AMMO_SHOULDER), (middle - 0.48, top + 0.4), (middle, top), (middle + 0.48, top + 0.4),
             (right, top + UNIT_AMMO_SHOULDER), (right, bottom)]

    def sample(x, y):
        d = unit_polygon_distance(x, y, shell)
        if d >= 0.0:
            return None
        if d > -UNIT_PIP_OUTLINE_WIDTH or UNIT_AMMO_SEAM[0] <= y <= UNIT_AMMO_SEAM[1]:
            return UNIT_PIP_OUTLINE
        if not full:
            return UNIT_PIP_WELL
        share = (x - left) / (right - left)
        if y < UNIT_AMMO_SEAM[0]:
            return UNIT_AMMO_HIGHLIGHT if abs(x - middle) < 0.35 else UNIT_AMMO_TIP if share > 0.5 else UNIT_AMMO_LIT
        if y > bottom - UNIT_PIP_OUTLINE_WIDTH - UNIT_AMMO_BASE_HEIGHT:
            return UNIT_AMMO_BASE
        if share < 0.3:
            return UNIT_AMMO_LIT
        if share > 0.68:
            return UNIT_AMMO_SHADE
        return UNIT_AMMO_HIGHLIGHT if y < UNIT_AMMO_SEAM[1] + 1.6 else UNIT_AMMO_GOLD

    return unit_smooth_piece(w, h, sample)


def unit_info_pieces():
    """The retail image names at the retail sizes in retail px."""
    chevrons = [(f"SCVeter{count}", 5, unit_chevrons_height(count), unit_chevrons_piece(count)) for count in (1, 2, 3)]
    pips = [("SCPPipFull", 4, 10, unit_pip_piece(4, 10, True)), ("SCPPipEmpty", 4, 10, unit_pip_piece(4, 10, False))]
    # As retail, an ammo pip is as wide as a contain pip and five sixths of its height.
    ammo = [("SCPAmmoFull", 4, 8, unit_ammo_piece(4, 8, True)), ("SCPAmmoEmpty", 4, 8, unit_ammo_piece(4, 8, False))]
    return chevrons + ammo + pips

# ============================== end of the unit info section ==============================


def pack(items, atlas_width=ATLAS_WIDTH):
    """Shelf-pack (name, w, h, texels) into the atlas in retail pixels; returns placements and atlas height."""
    order = sorted(items, key=lambda it: (-it[2], -it[1], it[0]))
    placements = {}
    x = y = shelf = 0
    for name, w, h, _ in order:
        cw, ch = w + 2 * EXTRUDE, h + 2 * EXTRUDE
        if cw > atlas_width:
            raise SystemExit(f"{name} is wider than the atlas")
        if x + cw > atlas_width:
            x, y, shelf = 0, y + shelf, 0
        placements[name] = (x + EXTRUDE, y + EXTRUDE)
        x += cw
        shelf = max(shelf, ch)
    used = y + shelf
    height = 1
    while height < used:
        height *= 2
    return placements, height


def build(items=None, texture_name=TEXTURE_NAME, atlas_width=ATLAS_WIDTH, title="the shell gadget images", scale=SCALE):
    """Return the atlas TGA and the INI text, the texels of items at scale texels per retail px."""
    if items is None:
        items = pieces()
    names = [it[0] for it in items]
    if len(names) != len(set(names)):
        raise SystemExit("duplicate image names")
    placements, height = pack(items, atlas_width)
    atlas = [[TRANSPARENT] * (atlas_width * scale) for _ in range(height * scale)]
    pad = EXTRUDE * scale
    for name, w, h, texels in items:
        left, top = placements[name][0] * scale, placements[name][1] * scale
        tw, th = w * scale, h * scale
        for ty in range(-pad, th + pad):
            for tx in range(-pad, tw + pad):
                atlas[top + ty][left + tx] = texels[min(max(ty, 0), th - 1)][min(max(tx, 0), tw - 1)]

    for a in items:
        ax, ay = placements[a[0]]
        for b in items:
            if a[0] >= b[0]:
                continue
            bx, by = placements[b[0]]
            if ax - EXTRUDE < bx + b[1] + EXTRUDE and bx - EXTRUDE < ax + a[1] + EXTRUDE and ay - EXTRUDE < by + b[2] + EXTRUDE and by - EXTRUDE < ay + a[2] + EXTRUDE:
                raise SystemExit(f"{a[0]} overlaps {b[0]}")

    return tga_bytes(atlas), ini_text(items, placements, height, texture_name, atlas_width, title, scale)


def tga_bytes(atlas):
    """32 bit run length encoded TGA (type 10), packets never cross a scanline."""
    height, width = len(atlas), len(atlas[0])
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 10, 0, 0, 0, 0, 0, width, height, 32, 0x08)
    body = bytearray()
    for row in reversed(atlas):
        texels = [bytes((round(b * 255), round(g * 255), round(r * 255), round(a * 255))) for r, g, b, a in row]
        x = 0
        while x < width:
            run = 1
            while x + run < width and run < 128 and texels[x + run] == texels[x]:
                run += 1
            if run > 1:
                body.append(0x80 | (run - 1))
                body += texels[x]
                x += run
                continue
            raw = 1
            while x + raw < width and raw < 128 and (x + raw + 1 >= width or texels[x + raw] != texels[x + raw + 1]):
                raw += 1
            body.append(raw - 1)
            for t in texels[x:x + raw]:
                body += t
            x += raw
    return header + bytes(body)


def ini_text(items, placements, height, texture_name=TEXTURE_NAME, atlas_width=ATLAS_WIDTH, title="the shell gadget images", scale=SCALE):
    lines = [
        f"; Generals Online UI kit: points {title} at {texture_name}.",
        f"; Generated by GenOnline/tools/genonline_ui_kit.py; edit the script, not this file. The texture holds {scale} texels per pixel.",
        "",
    ]
    for name, w, h, _ in sorted(items, key=lambda it: it[0].lower()):
        left, top = placements[name]
        lines += [
            f"MappedImage {name}",
            f"  Texture = {texture_name}",
            f"  TextureWidth = {atlas_width}",
            f"  TextureHeight = {height}",
            f"  Coords = Left:{left} Top:{top} Right:{left + w} Bottom:{top + h}",
            "  Status = NONE",
        ]
        if name.startswith(BORDER_PREFIXES) or name in BORDER_NAMES:
            lines.append(f"  Border = {border_of(name)}")
        lines += ["End", ""]
    return "\r\n".join(lines)


def border_of(name):
    """The Border of a bordered image in layout pixels: the tab weight for tabs, else the kit line."""
    # every tab carries the closed tab's clear inset and top line as its Border, so open and closed tabs round their
    # lines to the same pixel width
    return TAB_WEIGHT + TAB_INSET if name.startswith("RadioButton") else LINE_LAYOUT


# the atlases that take the colours of a theme, they go into the folder of the theme
THEME_TEXTURES = (TEXTURE_PATH, TEXTURE2_PATH, LOAD_ROAD_TEXTURE_PATH, ICON_TEXTURE_PATH)


def write_outputs(outputs, check):
    stale = [p for p, data in outputs if not p.exists() or p.read_bytes() != data]
    if check:
        for p in stale:
            print(f"out of date: {p.relative_to(ROOT)}")
        return 1 if stale else 0
    for p, data in outputs:
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    print("wrote " + ", ".join(str(p.relative_to(ROOT)) for p, _ in outputs))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="fail when the committed files are out of date")
    parser.add_argument("--theme", default="", help="write only the theme atlases of this theme into GenOnline/data/<theme>")
    args = parser.parse_args()
    if THEME:
        texture, _ = build()
        texture2, _ = build(pieces2(), TEXTURE2_NAME, ATLAS2_WIDTH, TITLE2)
        road_texture, _ = build(load_road_pieces(), LOAD_ROAD_TEXTURE_NAME, LOAD_ROAD_ATLAS_WIDTH, LOAD_ROAD_TITLE)
        themed = ROOT / "GenOnline" / "data" / THEME
        icon_texture, _ = build(icon_pieces(), ICON_TEXTURE_NAME, ICON_ATLAS_WIDTH, ICON_TITLE)
        textures = (texture, texture2, road_texture, icon_texture)
        return write_outputs([(themed / path.relative_to(DATA), data) for path, data in zip(THEME_TEXTURES, textures)], args.check)

    _, ini = build()
    _, ini2 = build(pieces2(), TEXTURE2_NAME, ATLAS2_WIDTH, TITLE2)
    van_texture, van_ini, _ = build_van()
    _, road_ini = build(load_road_pieces(), LOAD_ROAD_TEXTURE_NAME, LOAD_ROAD_ATLAS_WIDTH, LOAD_ROAD_TITLE)
    bubble_texture, bubble_ini = build(bubble_pieces(), BUBBLE_TEXTURE_NAME, BUBBLE_ATLAS_WIDTH, BUBBLE_TITLE)
    unit_texture, unit_ini = build(unit_info_pieces(), UNIT_INFO_TEXTURE_NAME, UNIT_INFO_ATLAS_WIDTH, UNIT_INFO_TITLE, UNIT_INFO_SCALE)
    _, icon_ini = build(icon_pieces(), ICON_TEXTURE_NAME, ICON_ATLAS_WIDTH, ICON_TITLE)
    outputs = [(ICON_INI_PATH, icon_ini.encode("ascii")),
               (UNIT_INFO_TEXTURE_PATH, unit_texture), (UNIT_INFO_INI_PATH, unit_ini.encode("ascii")),
               (INI_PATH, ini.encode("ascii")), (INI2_PATH, ini2.encode("ascii")),
               (VAN_TEXTURE_PATH, van_texture), (VAN_INI_PATH, van_ini.encode("ascii")),
               (LOAD_ROAD_INI_PATH, road_ini.encode("ascii")),
               (BUBBLE_TEXTURE_PATH, bubble_texture), (BUBBLE_INI_PATH, bubble_ini.encode("ascii"))]
    result = write_outputs(outputs, args.check)
    # the colours are read when the module loads, so each theme runs in its own process
    for theme in THEMES:
        result |= subprocess.call([sys.executable, __file__, "--theme", theme] + (["--check"] if args.check else []))
    return result


if __name__ == "__main__":
    sys.exit(main())
