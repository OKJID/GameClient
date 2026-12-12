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

A third atlas holds the rank chevrons over units, under their retail names and sizes.

Usage:
    python GenOnline/tools/genonline_ui_kit.py          write the INIs and the theme independent atlases into GenOnline/data/core and the theme
                                                 atlases (the UI kit and the map icons) into the folder of each theme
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
LINE_LAYOUT = 1.0
# the edge of a control a player clicks or types in: three retail lines of one retail pixel each, so each line keeps
# at least one screen pixel at every height
CONTROL_LINE = 3.0
# images drawn with the control edge, the other bordered images keep the kit line
CONTROL_PREFIXES = ("Buttons-", "GOEditLobby", "TextEntry", "ComboField", "VSliderUpButton", "VSliderDownButton", "ReturnButton",
                    "Xbutton", "GOKeepOut", "GOBlock", "GOReport", "LobbyRefresh", "Active-", "Disabled-")
# the weight of every tab line, the kit line of the list and panel frames, so a tab strip and the panel under it share one outline
TAB_WEIGHT = LINE_LAYOUT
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
        "#2534FF": "#B67F20",  # control edge at rest
        "#626DFA": "#E8AB30",  # control edge under the mouse
        "#7BEDFB": "#F4CD71",  # control edge pressed, the focused field and the open drop-down
        "#404159": "#4A4232",  # control edge disabled
        "#4E5073": "#5A4A38",  # unlit rating star
        "#2F37A8": "#6B3A06",  # frame line
        "#BAFF0C": "#FFBF00",  # live accent, the retail Generals hover gold
        "#070A18": "#140C04",  # control fill
        "#2B34B8": "#7A4A10",  # hover fill
        "#4049CD": "#96540D",  # pressed fill
        "#8589C5": "#A08A6E",  # disabled content
        "#00E3FF": "#F0B848",  # control edge core, the retail cyan
        "#5862EC": "#C88A28",  # control edge pressed
        "#8588B9": "#7A6A52",  # control edge core disabled
        "#B2B7FF": "#FFE7B0",  # scroll arrow at rest
    },
}
if THEME and THEME not in THEMES:
    sys.exit("unknown theme " + THEME)


def rgba(hex_color, alpha=1.0):
    hex_color = THEMES.get(THEME, {}).get(hex_color.upper(), hex_color)
    h = hex_color.lstrip("#")
    return (int(h[0:2], 16) / 255.0, int(h[2:4], 16) / 255.0, int(h[4:6], 16) / 255.0, alpha)


TRANSPARENT = (0.0, 0.0, 0.0, 0.0)

# The palette of the Retail refined design (odd/design/r2-refined/spec.md): retail Zero Hour colours in one blue
# family plus the retail hover green. Each retail border is a pair of colours per state, the kit draws the one retail
# colour that sits between them, so the edge brightens in the retail order without the cyan core.
EDGE = rgba("#2534FF")            # at rest, also the value of sliders, progress bars and scroll thumbs
EDGE_HOVER = rgba("#626DFA")      # under the mouse, also a scroll thumb under the mouse or dragged
EDGE_PRESSED = rgba("#7BEDFB")    # pressed
EDGE_OFF = rgba("#404159")        # disabled
FRAME = rgba("#2F37A8")           # windows, lists, panels, tab strips and tracks
ACCENT = rgba("#BAFF0C")          # the retail hover: the text and icon of a control under the mouse, and nothing else
POSITION = EDGE_PRESSED          # where you are: the text field with the typing focus and the open drop-down
# panels, lists, fields and buttons share one strength, so the backdrop shows through each alike (W3DGadgetListBoxDraw)
FILL_ALPHA = 0.72
FILL = rgba("#070A18", FILL_ALPHA)       # a button at rest
FIELD_FILL = rgba("#070A18", FILL_ALPHA)  # text fields, drop-downs and check boxes
FILL_OFF = rgba("#070A18", FILL_ALPHA)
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

# the retail control border per state, outer, core and inner thirds: the retail button art draws a cyan line between two
# blue lines
EDGE3 = (EDGE, rgba("#00E3FF"), EDGE)
EDGE3_HOVER = (EDGE_HOVER, rgba("#00E3FF"), EDGE_HOVER)
EDGE3_PRESSED = (EDGE_HOVER, EDGE_PRESSED, EDGE_HOVER)
EDGE3_OFF = (EDGE_OFF, rgba("#8588B9"), EDGE_OFF)
# a faint glow along the inside of the bottom edge at rest and under the mouse
SHEEN = rgba("#2534FF", 0.25)
SHEEN_HOVER = rgba("#7BEDFB", 0.2)
SHEEN_SHARE = 0.18  # of the piece height

# one look for every control a player clicks, mapping state to (edge, fill, content, sheen), where edge, fill and content all show the
# state and the edge uses the retail border colours of that state.
CONTROL = {
    "Enabled": (EDGE3, FILL, GLYPH, SHEEN),
    "Hilite": (EDGE3_HOVER, HOVER_FADE, GLYPH_HOVER, SHEEN_HOVER),
    "HiliteSelected": (EDGE3_HOVER, HOVER_FADE, GLYPH_HOVER, SHEEN_HOVER),
    "Pushed": (EDGE3_PRESSED, PRESSED_FADE, GLYPH_HOVER, None),
    "Disabled": (EDGE3_OFF, FILL_OFF, GLYPH_DISABLED, None),
}
# a text field is typed in, so only its edge shows the state: the hover edge under the mouse, the pressed edge while typing
FIELD = {
    "Enabled": (EDGE3, FIELD_FILL),
    "Hilite": (EDGE3_HOVER, FIELD_FILL),
    "Focus": (EDGE3_PRESSED, FIELD_FILL),
    "Disabled": (EDGE3_OFF, FILL_OFF),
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
# the empty track is the frame line at half strength, so the value reads against it as the retail lit blocks do against the dark ones
SLIDER_TRACK = rgba("#2F37A8", 0.5)
SLIDER_FILL = EDGE
# the thumb is a plain bar at the value, 4 units wide and 1.75 track heights tall (W3DHorizontalSlider)
# the thumb takes the hover edge tone at rest, so it stands off the value without the cyan of a pressed control, and white under the mouse
SLIDER_MARKER = {
    "": EDGE_HOVER,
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
# scroll bar thumb: a slim plain bar in the middle of the thumb rect, lighter under the mouse or dragged
SCROLL_THUMBS = {
    "Enabled": EDGE,
    "Hilite": EDGE_HOVER,
    "HiliteSelected": EDGE_HOVER,
    "Disabled": EDGE_OFF,
}
SCROLL_THUMB_WIDTH = 7.0
# kit list scroll bar (drawn only by the GO list scroll bar draw): the retail 21 unit column of arrow cells and a thumb box
# the track channel is only drawn where nothing bounds the thumb
SCROLL_TRACK = rgba("#2F37A8", 0.3)
# the thumb is a control box like the arrow cells, in three parts the engine stretches over the column width
SCROLL_THUMB_BOXES = {
    "": (EDGE3, SOFT_FILL),
    "Hilite": (EDGE3_HOVER, HOVER_FILL),
    "Disabled": (EDGE3_OFF, FILL_OFF),
}
SCROLL_THUMB_ART = {"Top": (21, 4), "Center": (21, 2), "Bottom": (21, 4)}
# the square cell behind each scroll arrow: state -> (line, fill)
SCROLL_CELL_ART = 21
SCROLL_CELL_LINE = 1.75  # thinner than CONTROL_LINE, the boxes are small and sit against the list frame
SCROLL_CELLS = {
    "": (EDGE3, FIELD_FILL),
    "Hilite": (EDGE3_HOVER, HOVER_FADE),
    "Pushed": (EDGE3_PRESSED, PRESSED_FADE),
    "Disabled": (EDGE3_OFF, FILL_OFF),
}
# arrow chevrons in the combo arrow states: state -> chevron, drawn on the square cell of the same state
SCROLL_ARROWS = {
    "": rgba("#B2B7FF"),  # the retail scroll arrow lavender
    "Hilite": GLYPH_HOVER,
    "Pushed": GLYPH_HOVER,
    "Disabled": GLYPH_DISABLED,
}
# the solid arrow alone, its ink filling the piece: the engine draws it centred in its cell (GadgetListBoxGetKitScrollSpan)
SCROLL_CHEVRON_ART = (12, 8)
# flat track pieces with square ends: any size draws the same plain bar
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


def over(top, bottom):
    """top composited over bottom."""
    a = top[3] + bottom[3] * (1.0 - top[3])
    if a <= 0.0:
        return TRANSPARENT
    return tuple((t * top[3] + b * bottom[3] * (1.0 - top[3])) / a for t, b in zip(top[:3], bottom[:3])) + (a,)


def lit_fill(fill, sheen, y, h):
    """The fill at height y with the bottom sheen over it."""
    base = fade_fill(fill, y, h)
    if sheen is None:
        return base
    t = 1.0 - (h - CONTROL_LINE - y) / (h * SHEEN_SHARE)
    if t <= 0.0:
        return base
    return over(sheen[:3] + (sheen[3] * min(t, 1.0) ** 2,), base)


def edge_color(line, d, width, under):
    """The edge at distance d inside a width wide band: a single line, or the outer, core and inner thirds of a three line
    border over the fill under it."""
    if not isinstance(line[0], tuple):
        return line
    return over(line[min(int(d * 3 / width), 2)], under)


def button_piece(w, h, side, line, fill, width, sheen=None):
    left, right = ends(side)

    def sample(x, y):
        d = edge(x, y, w, h, left, right)
        under = lit_fill(fill, sheen, y, h)
        return edge_color(line, d, width, under) if d < width else under

    return paint(w, h, sample)


def symbol_piece(w, h, state, glyph_hit):
    """An icon button or check box: the control box with its glyph in the content colour."""
    line, fill, glyph, sheen = CONTROL[state]

    def sample(x, y):
        d = edge(x, y, w, h, True, True)
        under = lit_fill(fill, sheen, y, h)
        if d < CONTROL_LINE:
            return edge_color(line, d, CONTROL_LINE, under)
        return glyph if glyph_hit(x, y) else under

    return paint(w, h, sample)


# a checked box fills with the retail hover blue, under the mouse with the pressed blue, so checked reads at a glance
# the square that fills a checked box like the retail check box, green under the mouse like every other mark
CHECK_SQUARES = {"Enabled": EDGE_HOVER, "Hilite": GLYPH_HOVER, "Disabled": GLYPH_DISABLED}
CHECK_SQUARE_INSET = 5.5  # of the 22 unit art, the gap between the edge and the square


def check_piece(w, h, state, checked):
    """A check box: the control edge on the field fill, checked a solid square inside it."""
    line, _, _, _ = CONTROL[state]
    fill = FIELD_FILL if state != "Disabled" else FILL_OFF
    square = CHECK_SQUARES[state]

    def sample(x, y):
        d = edge(x, y, w, h, True, True)
        if d < CONTROL_LINE:
            return edge_color(line, d, CONTROL_LINE, fill)
        if checked and d >= CHECK_SQUARE_INSET:
            return square
        return fill

    return paint(w, h, sample)


# the arrow cell takes the fill of its field in every state, so a drop-down lights as one control
ARROW_FILLS = {"Enabled": FIELD_FILL, "Hilite": SOFT_FILL, "HiliteSelected": SOFT_FILL, "Pushed": SOFT_FILL, "Disabled": FILL_OFF}


ARROW_GLYPH_SHARE = 0.55
COMBO_FIELD_STATES = ("Enabled", "Hilite", "Disabled")


def arrow_piece(w, h, up, state, edged=True, field=None):
    """The drop-down arrow: the right end of the field box with a stroke chevron and no line on its left,
    so field and arrow read as one control. The chevron takes ARROW_GLYPH_SHARE of the box, the size of the row menu chevron.
    field is a (line, fill) pair that replaces the control edge and fill, for the arrow of a combo that is typed in."""
    line, _, glyph, _ = CONTROL[state]
    fill = ARROW_FILLS[state]
    if field is not None:
        line, fill = field
    weight = CONTROL_LINE if edged else 0
    side = min(w - weight, h) * ARROW_GLYPH_SHARE
    hit = chevron_glyph(w, h, up, ((w - weight - side) / 2.0, (h - side) / 2.0, side, side))

    def sample(x, y):
        d = edge(x, y, w, h, False, True)
        under = fade_fill(fill, y, h)
        if d < weight:
            return edge_color(line, d, CONTROL_LINE, under)
        return glyph if hit(x, y) else under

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
    """A solid retail scroll arrow triangle filling its piece: the engine sizes it and centres it in the arrow cell."""
    texels = paint(w, h, lambda x, y: glyph if triangle_inside(x, y, (0.0, h), (w, h), (w / 2.0, 0.0)) else TRANSPARENT)
    return texels if up else texels[::-1]


def thumb_piece(w, h, part, line, fill):
    """A part of the scroll thumb box: the top and bottom close their end, every part has both sides."""
    def sample(x, y):
        d = min(x, w - x)
        if part == "Top":
            d = min(d, y)
        elif part == "Bottom":
            d = min(d, h - y)
        under = fade_fill(fill, y, h)
        return edge_color(line, d, SCROLL_CELL_LINE, under) if d < SCROLL_CELL_LINE else under

    return paint(w, h, sample)


def pieces():
    """(image name, width, height, texels). Sizes are the retail Coords sizes of each name."""
    out = []
    for prefix, state in BUTTON_STATES.items():
        line, fill, _, sheen = CONTROL[state]
        for side, width in (("Left", 45), ("Middle", 10), ("Right", 45)):
            out.append((f"Buttons-{prefix}{side}", width, 40, button_piece(width, 40, side.lower(), line, fill, CONTROL_LINE, sheen)))
    for state, (line, fill, open_tab) in TABS.items():
        for side in ("Left", "Middle", "Right"):
            name = f"RadioButton{state}{side}"
            out.append((name, 10, 24, tab_piece(10, 24, side.lower(), line, fill, open_tab, TAB_WEIGHT)))
    for state, (line, fill) in FIELD.items():
        out.append((f"TextEntry{state}LeftEnd", 10, 22, button_piece(10, 22, "left", line, fill, CONTROL_LINE)))
        out.append((f"TextEntry{state}RightEnd", 10, 22, button_piece(10, 22, "right", line, fill, CONTROL_LINE)))
        out.append((f"TextEntry{state}RepeatingCenter", 20, 22, button_piece(20, 22, "middle", line, fill, CONTROL_LINE)))
        out.append((f"TextEntry{state}SmallRepeatingCenter", 10, 22, button_piece(10, 22, "middle", line, fill, CONTROL_LINE)))
    # a drop-down that is only clicked, drawn by W3DTextEntry and W3DPushButton for a kit combo with the control edge of its state around
    # the field and its arrow and a fill that shows the state too
    for state in COMBO_FIELD_STATES:
        line, fill = CONTROL[state][0], ARROW_FILLS[state]
        out.append((f"ComboField{state}LeftEnd", 10, 22, button_piece(10, 22, "left", line, fill, CONTROL_LINE)))
        out.append((f"ComboField{state}RepeatingCenter", 20, 22, button_piece(20, 22, "middle", line, fill, CONTROL_LINE)))
        out.append((f"ComboField{state}SmallRepeatingCenter", 10, 22, button_piece(10, 22, "middle", line, fill, CONTROL_LINE)))
        out.append((f"ComboFieldArrow{state}", 21, 22, arrow_piece(21, 22, False, state)))
    # the arrow of a combo that is typed in closes the TextEntry field of the same state
    for state, (line, fill) in FIELD.items():
        glyph_state = "Hilite" if state == "Focus" else state
        out.append((f"TextEntryArrow{state}", 21, 22, arrow_piece(21, 22, False, glyph_state, field=(line, fill))))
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


def people_glyph(w, h):
    """Two people side by side, head and shoulders each."""
    return stroke_glyph(w, h, arcs=[(5.0, 5.5, 1.6, 0.0, 360.0), (11.0, 5.5, 1.6, 0.0, 360.0),
                                    (5.0, 13.0, 3.0, 180.0, 180.0), (11.0, 13.0, 3.0, 180.0, 180.0)])


def sliders_glyph(w, h):
    """Three slider tracks with a square knob each, at different positions."""
    def knob(cx, cy):
        return [((cx - 1.0, cy - 1.75), (cx + 1.0, cy - 1.75), (cx + 1.0, cy + 1.75)),
                ((cx - 1.0, cy - 1.75), (cx + 1.0, cy + 1.75), (cx - 1.0, cy + 1.75))]

    return stroke_glyph(w, h, [[(2.5, 3.5), (13.5, 3.5)], [(2.5, 8.0), (13.5, 8.0)], [(2.5, 12.5), (13.5, 12.5)]],
                        solids=knob(10.0, 3.5) + knob(5.5, 8.0) + knob(9.0, 12.5))


def cog_glyph(w, h):
    """A gear: a stroked ring with eight solid tapered teeth, because a stroked tooth outline fills in at the dock size."""
    def at(r, deg):
        a = math.radians(deg)
        return (8.0 + r * math.cos(a), 8.0 + r * math.sin(a))

    teeth = []
    for i in range(8):
        a = i * 45.0
        p = (at(4.8, a - 12.0), at(7.2, a - 8.0), at(7.2, a + 8.0), at(4.8, a + 12.0))
        teeth += [(p[0], p[1], p[2]), (p[0], p[2], p[3])]
    return stroke_glyph(w, h, arcs=[(8.0, 8.0, 4.0, 0.0, 360.0)], solids=teeth)


def chat_mute_glyph(w, h):
    """The chat bubble crossed by one slash from its bottom left to its top right, with no gap, so the bubble stays whole
    at the size of a row icon."""
    bubble = chat_glyph(w, h)
    slash = stroke_glyph(w, h, [[(2.0, 14.0), (14.0, 2.0)]])
    return lambda x, y: bubble(x, y) or slash(x, y)


def flag_glyph(w, h):
    """A report flag: a pole with a notched pennant at its top."""
    return stroke_glyph(w, h, [[(4.0, 2.0), (4.0, 14.0)]],
                        solids=[((4.5, 3.0), (12.5, 3.0), (10.0, 5.75)), ((4.5, 3.0), (10.0, 5.75), (4.5, 8.5)),
                                ((10.0, 5.75), (12.5, 8.5), (4.5, 8.5))])


# the communicator and dock icons, drawn without a cell in the glyph colours
DOCK_ICON_SIZE = 16
DOCK_ICONS = {
    "GODockChat": chat_glyph,
    "GODockClose": close_glyph,
    "GODockChevronDown": lambda w, h: chevron_glyph(w, h, False),
    "GenOnlineDockChevronUp": lambda w, h: chevron_glyph(w, h, True),
    "GODockChevronRight": chevron_right_glyph,
    "GODockDiplomacy": people_glyph,
    "GODockQuickOptions": sliders_glyph,
    "GODockSettings": cog_glyph,
    "GODockChatMute": chat_mute_glyph,
    "GODockBlock": keep_out_glyph,
    "GODockReport": flag_glyph,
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
    for name in (*genonline_map_icons.ICONS, *genonline_map_icons.PIXEL_ICONS, *genonline_map_icons.GAME_ICONS):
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
    # list scroll bar: the track channel, the thumb box parts, the arrows, the separator and the arrow cells
    pw, ph = SCROLL_PILL_ART
    for part in ("Top", "Center", "Bottom"):
        out.append((f"GOScrollTrack{part}", pw, ph, flat_piece(pw, ph, SCROLL_TRACK)))
        for state, (line, fill) in SCROLL_THUMB_BOXES.items():
            tw, th = SCROLL_THUMB_ART[part]
            out.append((f"GOScrollThumb{state}{part}", tw, th, thumb_piece(tw, th, part, line, fill)))
    cw, ch = SCROLL_CHEVRON_ART
    for state, glyph in SCROLL_ARROWS.items():
        out.append((f"GOScrollUp{state}", cw, ch, scroll_chevron_piece(cw, ch, True, glyph)))
        out.append((f"GOScrollDown{state}", cw, ch, scroll_chevron_piece(cw, ch, False, glyph)))
    out.append(("GOScrollLine", 4, 4, flat_piece(4, 4, SCROLL_LINE)))
    for state, (line, fill) in SCROLL_CELLS.items():
        out.append((f"GOScrollCell{state}", SCROLL_CELL_ART, SCROLL_CELL_ART,
                    button_piece(SCROLL_CELL_ART, SCROLL_CELL_ART, "all", line, fill, SCROLL_CELL_LINE)))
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
# Unit info: the rank chevrons the game draws over selected units (Drawable.cpp drawVeterancy), under the retail names at the
# retail sizes. They are smooth shapes inside one thin dark outline, so they stay clean at any size, a light top edge over the
# retail yellow and orange. The ammo and contain pips keep the retail art. Its own atlas.
# =================================================================================================

UNIT_INFO_TEXTURE_NAME = "GenOnline_UnitInfo.tga"
UNIT_INFO_TEXTURE_PATH = DATA / "Art" / "Textures" / UNIT_INFO_TEXTURE_NAME
UNIT_INFO_INI_PATH = DATA / "Data" / "INI" / "MappedImages" / "TextureSize_512" / "ZZ_GenOnline_UnitInfo.INI"
UNIT_INFO_ATLAS_WIDTH = 64
UNIT_INFO_SCALE = 3  # texels per retail px, about the screen px the engine draws one at, which it shrinks without mipmaps, so no texel is skipped
UNIT_INFO_TITLE = "the unit rank chevrons"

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


def unit_info_pieces():
    """The retail image names at the retail sizes in retail px."""
    chevrons = [(f"SCVeter{count}", 5, unit_chevrons_height(count), unit_chevrons_piece(count)) for count in (1, 2, 3)]
    return chevrons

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
    """The Border of a bordered image in layout pixels: the tab weight for tabs, the control edge for controls, else the kit line."""
    # every tab carries the closed tab's clear inset and top line as its Border, so open and closed tabs round their
    # lines to the same pixel width
    if name.startswith("RadioButton"):
        return TAB_WEIGHT + TAB_INSET
    return CONTROL_LINE if name.startswith(CONTROL_PREFIXES) else LINE_LAYOUT


# the atlases that take the colours of a theme, they go into the folder of the theme
THEME_TEXTURES = (TEXTURE_PATH, TEXTURE2_PATH, ICON_TEXTURE_PATH)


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
        themed = ROOT / "GenOnline" / "data" / THEME
        icon_texture, _ = build(icon_pieces(), ICON_TEXTURE_NAME, ICON_ATLAS_WIDTH, ICON_TITLE)
        textures = (texture, texture2, icon_texture)
        return write_outputs([(themed / path.relative_to(DATA), data) for path, data in zip(THEME_TEXTURES, textures)], args.check)

    _, ini = build()
    _, ini2 = build(pieces2(), TEXTURE2_NAME, ATLAS2_WIDTH, TITLE2)
    unit_texture, unit_ini = build(unit_info_pieces(), UNIT_INFO_TEXTURE_NAME, UNIT_INFO_ATLAS_WIDTH, UNIT_INFO_TITLE, UNIT_INFO_SCALE)
    _, icon_ini = build(icon_pieces(), ICON_TEXTURE_NAME, ICON_ATLAS_WIDTH, ICON_TITLE)
    outputs = [(ICON_INI_PATH, icon_ini.encode("ascii")),
               (UNIT_INFO_TEXTURE_PATH, unit_texture), (UNIT_INFO_INI_PATH, unit_ini.encode("ascii")),
               (INI_PATH, ini.encode("ascii")), (INI2_PATH, ini2.encode("ascii"))]
    result = write_outputs(outputs, args.check)
    # the colours are read when the module loads, so each theme runs in its own process
    for theme in THEMES:
        result |= subprocess.call([sys.executable, __file__, "--theme", theme] + (["--check"] if args.check else []))
    return result


if __name__ == "__main__":
    sys.exit(main())
