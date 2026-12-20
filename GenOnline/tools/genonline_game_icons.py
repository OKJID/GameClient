#!/usr/bin/env python3
"""Generals Online game icons: the retail game emblem with the Generals Online radar van in the bottom right corner.

Sources (GenOnline/tools/art/game-icons), taken from the launcher repository GenOnlineLauncher:
    generals.png    the Generals emblem of the launcher sidebar (ui/assets/games/generals.png), 72 px
    zero-hour.png   the Zero Hour emblem of the launcher sidebar (ui/assets/games/zero-hour.png), 72 px
    radar-van.png   the radar van of the launcher icon (ui/assets/generals-online-icon-256.png), 256 px

Outputs:
    Generals/Code/Main/Generals.ico     the icon of genonline_generals.exe, which RTS.RC names
    GeneralsMD/Code/Main/Generals.ico   the icon of genonline_zerohour.exe, which RTS.RC names
The in-game marks of a game, GOLobbyIconGenerals and GOLobbyIconZeroHour of the lobby list, are the plain emblems without
the van: genonline_map_icons.py resamples the emblems of this folder and genonline_ui_kit.py packs them into the UI kit atlas.

The retail emblems exist at no more than 72 px, so the larger frames are scaled up from them. No third party packages.

Usage:
    python GenOnline/tools/genonline_game_icons.py           write the icons
    python GenOnline/tools/genonline_game_icons.py --check   exit 1 when an icon is missing or out of date
"""

import argparse
import math
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import genonline_themes  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = Path(__file__).resolve().parent / "art" / "game-icons"
GAMES = {
    "Generals/Code/Main/Generals.ico": "generals.png",
    "GeneralsMD/Code/Main/Generals.ico": "zero-hour.png",
}
VAN = "radar-van.png"
SIZES = (16, 24, 32, 48, 64, 128, 256)
VAN_SHARE = 0.55  # the van spans this share of the icon, from the bottom right corner


def load(name):
    """A source image as rows of premultiplied (r, g, b, a) floats in 0 .. 1."""
    width, height, rows = genonline_themes.read_png((ART / name).read_bytes())
    return [[(p[0] * p[3] / 65025.0, p[1] * p[3] / 65025.0, p[2] * p[3] / 65025.0, p[3] / 255.0) for p in row] for row in rows]


def sample(src, x, y):
    """The bilinear premultiplied colour of src at the continuous position x, y."""
    h, w = len(src), len(src[0])
    x = min(max(x - 0.5, 0.0), w - 1.0)
    y = min(max(y - 0.5, 0.0), h - 1.0)
    x0, y0 = int(x), int(y)
    x1, y1 = min(x0 + 1, w - 1), min(y0 + 1, h - 1)
    fx, fy = x - x0, y - y0
    top = [a + (b - a) * fx for a, b in zip(src[y0][x0], src[y0][x1])]
    bottom = [a + (b - a) * fx for a, b in zip(src[y1][x0], src[y1][x1])]
    return [a + (b - a) * fy for a, b in zip(top, bottom)]


def resample(src, size):
    """src scaled to size square, each target pixel the mean of enough bilinear samples to cover its source area."""
    scale = len(src) / size
    k = max(4, math.ceil(scale * 2))
    out = []
    for ty in range(size):
        row = []
        for tx in range(size):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in range(k):
                for sx in range(k):
                    s = sample(src, (tx + (sx + 0.5) / k) * scale, (ty + (sy + 0.5) / k) * scale)
                    acc = [a + b for a, b in zip(acc, s)]
            row.append([a / (k * k) for a in acc])
        out.append(row)
    return out


def compose(emblem, van, size):
    """The emblem at size with the van over its bottom right corner, as rows of (r, g, b, a) bytes."""
    canvas = resample(emblem, size)
    side = max(1, round(size * VAN_SHARE))
    small = resample(van, side)
    for y in range(side):
        for x in range(side):
            top = small[y][x]
            under = canvas[size - side + y][size - side + x]
            canvas[size - side + y][size - side + x] = [t + u * (1.0 - top[3]) for t, u in zip(top, under)]
    rows = []
    for row in canvas:
        line = []
        for r, g, b, a in row:
            alpha = min(1.0, max(0.0, a))
            line.append(tuple(round(min(1.0, max(0.0, c / alpha if alpha else 0.0)) * 255) for c in (r, g, b)) + (round(alpha * 255),))
        rows.append(line)
    return rows


def png_bytes(rows):
    raw = b"".join(b"\0" + bytes(v for p in line for v in p) for line in rows)
    chunk = lambda kind, body: struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xffffffff)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def bmp_bytes(rows):
    """A 32 bit icon frame: BITMAPINFOHEADER with the doubled height, BGRA rows from the bottom, then the AND mask."""
    size = len(rows)
    pixels = b"".join(bytes(v for r, g, b, a in rows[y] for v in (b, g, r, a)) for y in reversed(range(size)))
    mask_stride = (size + 31) // 32 * 4
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, len(pixels) + mask_stride * size, 0, 0, 0, 0)
    return header + pixels + bytes(mask_stride * size)


def ico_bytes(frames):
    """An icon of the frames, the 256 px one stored as PNG like Windows Vista and later expect."""
    images = [png_bytes(rows) if len(rows) >= 256 else bmp_bytes(rows) for rows in frames]
    out = struct.pack("<HHH", 0, 1, len(frames))
    offset = 6 + 16 * len(frames)
    for rows, data in zip(frames, images):
        size = len(rows) % 256
        out += struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    return out + b"".join(images)


def outputs():
    """(path, bytes) of every generated icon."""
    van = load(VAN)
    return [(ROOT / path, ico_bytes([compose(load(source), van, size) for size in SIZES])) for path, source in GAMES.items()]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="fail when an icon is missing or out of date")
    args = parser.parse_args()
    files = outputs()
    if args.check:
        stale = [path.relative_to(ROOT).as_posix() for path, data in files if not path.exists() or path.read_bytes() != data]
        for path in stale:
            print(f"out of date: {path}")
        return 1 if stale else 0
    for path, data in files:
        path.write_bytes(data)
        print(f"wrote {path.relative_to(ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
