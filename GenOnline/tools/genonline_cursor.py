#!/usr/bin/env python3
"""Generals Online shell cursors: the hand over clickable controls, the text beam over text fields, the move cross
over drag handles and the two resize arrows over splitters.

The art follows the retail UI pointer Data/Cursors/sccpointer.ani: a 32x32 one frame animated cursor with a 4 bit
image in the 16 colour VGA palette, a black outline, a white body shaded towards the bottom right in silver and grey.
The hand hangs right and down from the hotspot at 13,13, the tip of the index finger. The other cursors centre on
their hotspot.

Outputs (GenOnline/data/core), one set per cursor:
    Data/Cursors/GenOnline_Cursor<Name>.ani    the Windows cursor (the default CursorMode)
    Art/Textures/GenOnline_Cursor<Name>.tga    the same image for the DX8 and polygon cursor modes
    Data/INI/Mouse/GenOnline_Cursor.ini        the MouseCursor definitions, loaded after Data/INI/Mouse.ini
    Data/INI/MappedImages/TextureSize_512/ZZ_GenOnline_Cursor.INI   the polygon mode images

Usage:
    python GenOnline/tools/genonline_cursor.py           write the files
    python GenOnline/tools/genonline_cursor.py --check   exit 1 when a file is missing or out of date
"""

import argparse
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "GenOnline" / "data" / "core"

MOUSE_INI = "Data/INI/Mouse/GenOnline_Cursor.ini"
IMAGE_INI = "Data/INI/MappedImages/TextureSize_512/ZZ_GenOnline_Cursor.INI"

SIZE = 32
HOTSPOT = (13, 13)  # the retail pointer's hotspot, here the fingertip
CENTRE = (15, 15)  # the hotspot of the centred cursors

# the palette of sccpointer.ani, RGB
VGA_PALETTE = ["000000", "800000", "008000", "808000", "000080", "800080", "008080", "c0c0c0",
               "808080", "ff0000", "00ff00", "ffff00", "0000ff", "ff00ff", "00ffff", "ffffff"]
# K outline, G shadow edge, S shading next to the shadow, W body, the retail pointer uses the same four
COLOR_INDEX = {"K": 0, "G": 8, "S": 7, "W": 15}

# K outline, # body (shaded by shade()), . transparent, the fingertip is the middle of the first row's outline
HAND = [
    "......KKK.........",
    ".....K###K........",
    ".....K###K........",
    ".....K###K........",
    ".....K###KKK......",
    ".....K###K##KKK...",
    ".....K###K##K##KK.",
    ".....K###K##K##K#K",
    ".KK..K###K##K##K#K",
    "K##K.K###########K",
    "K###KK###########K",
    ".K###############K",
    ".K###############K",
    "..K##############K",
    "..K#############K.",
    "...K############K.",
    "....K##########K..",
    "....K##########K..",
    "....KKKKKKKKKKKK..",
]


def shade(art):
    """Shade the body: grey where the outline is right or below, silver one step in from that, white elsewhere."""
    h, w = len(art), len(art[0])

    def body(x, y):
        return 0 <= x < w and 0 <= y < h and art[y][x] == "#"

    out = []
    for y in range(h):
        row = ""
        for x in range(w):
            c = art[y][x]
            if c != "#":
                row += c
            elif not body(x + 1, y) or not body(x, y + 1):
                row += "G"
            elif (not body(x + 2, y) or not body(x, y + 2)) and body(x - 1, y) and body(x, y - 1):
                row += "S"
            else:
                row += "W"
        out.append(row)
    return out


def outline(body):
    """Body rows of # and . with a one pixel margin, every empty pixel next to the body turned into outline K."""
    h, w = len(body), len(body[0])
    out = []
    for y in range(h):
        row = ""
        for x in range(w):
            near = any(0 <= x + dx < w and 0 <= y + dy < h and body[y + dy][x + dx] == "#"
                       for dx in (-1, 0, 1) for dy in (-1, 0, 1))
            row += body[y][x] if body[y][x] == "#" else ("K" if near else ".")
        out.append(row)
    return out


def grid(size, inside):
    """A size by size body with a one pixel margin, # where inside(x, y) holds for the centred coordinates."""
    c = size // 2
    return ["." * (size + 2)] + ["." + "".join("#" if inside(x - c, y - c) else "." for x in range(size)) + "."
                                 for y in range(size)] + ["." * (size + 2)]


def arrow(length, along):
    """A double headed arrow along one axis: 3 pixel stem, heads 5 pixels deep and 9 wide."""
    end = length // 2

    def inside(x, y):
        a, b = (x, y) if along == "x" else (y, x)
        depth = end - abs(a)
        return (depth < 5 and abs(b) <= depth) or (depth >= 5 and abs(b) <= 1)
    return inside


def cross(size):
    """The move cross: a horizontal and a vertical arrow."""
    horizontal, vertical = arrow(size, "x"), arrow(size, "y")
    return lambda x, y: horizontal(x, y) or vertical(x, y)


def beam(x, y):
    """The text beam: a 2 pixel stem 14 high with 3 pixel serifs at both ends."""
    stem = -1 <= x <= 0 and abs(y + 0.5) <= 7.5
    serif = y in (-8, 7) and -3 <= x <= 2 and x not in (-1, 0)
    return stem or serif


# name: (art rows of K/#/., anchor in the art that lands on the hotspot, hotspot)
CURSORS = {
    "Hand": (HAND, None, HOTSPOT),
    "Text": (outline(grid(17, beam)), (9, 9), CENTRE),
    "Move": (outline(grid(23, cross(23))), (12, 12), CENTRE),
    "ResizeHorizontal": (outline(grid(23, arrow(23, "x"))), (12, 12), CENTRE),
    "ResizeVertical": (outline(grid(23, arrow(23, "y"))), (12, 12), CENTRE),
}


def build_image(name="Hand"):
    """Return the 32x32 cursor as rows of K/G/S/W/. with its anchor on its hotspot."""
    rows, anchor, hotspot = CURSORS[name]
    art = shade(rows)
    if anchor is None:
        anchor = ((art[0].index("K") + art[0].rindex("K")) // 2, 0)
    left, top = hotspot[0] - anchor[0], hotspot[1] - anchor[1]
    if left < 0 or top < 0 or left + len(art[0]) > SIZE or top + len(art) > SIZE:
        raise SystemExit(f"the {name} cursor does not fit")
    image = [["."] * SIZE for _ in range(SIZE)]
    for y, row in enumerate(art):
        for x, c in enumerate(row):
            if c != ".":
                image[top + y][left + x] = c
    return ["".join(r) for r in image]


def cur_bytes(image, hotspot=HOTSPOT):
    """One image .cur (type 2) with a 4 bit XOR bitmap and the AND mask, bottom row first like sccpointer.ani."""
    xor_stride, and_stride = SIZE // 2, SIZE // 8
    xor, mask = bytearray(), bytearray()
    for row in reversed(image):
        for x in range(0, SIZE, 2):
            hi = COLOR_INDEX.get(row[x], 0)
            lo = COLOR_INDEX.get(row[x + 1], 0)
            xor.append((hi << 4) | lo)
        bits = 0
        for x in range(SIZE):
            bits = (bits << 1) | (1 if row[x] == "." else 0)
        mask += bits.to_bytes(and_stride, "big")
    assert len(xor) == xor_stride * SIZE
    palette = b"".join(bytes.fromhex(c)[::-1] + b"\0" for c in VGA_PALETTE)
    # biSizeImage as the retail pointer writes it: the XOR and AND bitmaps
    header = struct.pack("<IiiHHIIiiII", 40, SIZE, 2 * SIZE, 1, 4, 0, len(xor) + len(mask), 0, 0, 16, 0)
    bitmap = header + palette + bytes(xor) + bytes(mask)
    entry = struct.pack("<BBBBHHII", SIZE, SIZE, 0, 0, hotspot[0], hotspot[1], len(bitmap), 22)
    return struct.pack("<HHH", 0, 2, 1) + entry + bitmap


def chunk(cid, payload):
    return cid + struct.pack("<I", len(payload)) + payload + (b"\0" if len(payload) & 1 else b"")


def build_ani(name="Hand"):
    """The cursor as a one frame ACON RIFF file laid out like sccpointer.ani."""
    info = chunk(b"LIST", b"INFO" + chunk(b"INAM", name.encode("ascii") + b"\0") + chunk(b"IART", b"Generals Online\0"))
    # cbSize, frames, steps, cx, cy, bit count, planes, jiffies per frame, AF_ICON
    anih = chunk(b"anih", struct.pack("<9I", 36, 1, 1, 0, 0, 4, 1, 10, 1))
    frames = chunk(b"LIST", b"fram" + chunk(b"icon", cur_bytes(build_image(name), CURSORS[name][2])))
    body = b"ACON" + info + anih + frames
    return b"RIFF" + struct.pack("<I", len(body)) + body


def build_tga(name="Hand"):
    """The cursor as an uncompressed 32 bit TGA, bottom row first, alpha from the AND mask."""
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, SIZE, SIZE, 32, 0x08)
    body = bytearray()
    for row in reversed(build_image(name)):
        for c in row:
            if c == ".":
                body += b"\0\0\0\0"
            else:
                body += bytes.fromhex(VGA_PALETTE[COLOR_INDEX[c]])[::-1] + b"\xff"
    return header + bytes(body)


def ini_name(name):
    """Retail already owns the MouseCursor name Move for the in match move order."""
    return "MoveShell" if name == "Move" else name


def mouse_ini_text():
    text = (
        "; Generals Online: the shell cursors over clickable controls, text fields, drag handles and splitters.\n"
        "; Generated by GenOnline/tools/genonline_cursor.py; edit the script, not this file.\n"
        "; Data/INI/Mouse.ini loads first so a mod's Mouse.ini keeps every retail cursor, and\n"
        "; without these entries the shell shows the Normal cursor.\n"
    )
    for name, (_, _, hotspot) in CURSORS.items():
        text += (
            "\n"
            f"MouseCursor {ini_name(name)}\n"
            f"  Texture             = GenOnline_Cursor{name}\n"
            f"  Image               = GenOnline_Cursor{name}\n"
            f"  HotSpot             = X:{hotspot[0]} Y:{hotspot[1]}\n"
            "End\n"
        )
    return text


def image_ini_text():
    text = (
        "; Generals Online: the shell cursor images for the polygon cursor mode.\n"
        "; Generated by GenOnline/tools/genonline_cursor.py; edit the script, not this file.\n"
    )
    for name in CURSORS:
        text += (
            "\n"
            f"MappedImage GenOnline_Cursor{name}\n"
            f"  Texture = GenOnline_Cursor{name}.tga\n"
            f"  TextureWidth = {SIZE}\n"
            f"  TextureHeight = {SIZE}\n"
            f"  Coords = Left:0 Top:0 Right:{SIZE} Bottom:{SIZE}\n"
            "  Status = NONE\n"
            "End\n"
        )
    return text


def crlf(text):
    """INI bytes with CRLF line ends, like the other GO INIs."""
    return text.replace("\n", "\r\n").encode("ascii")


def outputs():
    """(path, bytes) of every generated file."""
    files = []
    for name in CURSORS:
        files.append((DATA / f"Data/Cursors/GenOnline_Cursor{name}.ani", build_ani(name)))
        files.append((DATA / f"Art/Textures/GenOnline_Cursor{name}.tga", build_tga(name)))
    return files + [
        (DATA / MOUSE_INI, crlf(mouse_ini_text())),
        (DATA / IMAGE_INI, crlf(image_ini_text())),
    ]


def check():
    """Return the generated files that are missing or differ from what the script writes."""
    return [f"out of date: {path.relative_to(ROOT).as_posix()}"
            for path, data in outputs() if not path.exists() or path.read_bytes() != data]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="fail when a cursor file is missing or out of date")
    args = parser.parse_args()
    if args.check:
        problems = check()
        for problem in problems:
            print(problem)
        return 1 if problems else 0
    for path, data in outputs():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        print(f"wrote {path.relative_to(ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
