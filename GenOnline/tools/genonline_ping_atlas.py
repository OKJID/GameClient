# Builds the map ping atlases of the shared data, one per faction (SCPingWheel512_USA.tga, _China.tga, _GLA.tga),
# and their MappedImage INI. Each atlas holds the four map markers, the wheel and its four selection wedges.
# The art is made from crops of Control Bar Pro (MIT, GenOnline/licenses/ControlBarPro-LICENSE.txt) in ping_atlas_source:
# the edge and the panel glass of each faction's command bar.
# Image names end in the faction: UIPingDangerUSA, UIPingWheelChina.
# Run it from anywhere: python GenOnline/tools/genonline_ping_atlas.py
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "ping_atlas_source")
SS = 4  # supersample
ATLAS = 512

CELL = 104
ICON_NAMES = ["UIPingEnemyMissing", "UIPingDanger", "UIPingAssist", "UIPingOnMyWay"]
ICON_X = [8, 128, 248, 368]

# The meaning of a ping keeps one glyph colour in every faction, as the command buttons light their glyph in yellow.
ICON_COLOURS = [
    ((255, 228, 92), (226, 180, 28)),   # enemy missing, yellow
    ((255, 112, 92), (214, 44, 30)),    # danger, red
    ((128, 236, 140), (48, 180, 76)),   # assist me, green
    ((132, 200, 255), (52, 134, 222)),  # on my way, blue
]

# The wheel is WHEEL px square with an outer radius of WHEEL/2, and DEAD_RATIO sets its hub as in InGameUI.cpp.
WHEEL = 256
WHEEL_POS = (8, 128)
DEAD_RATIO = 0.34
WEDGE_SCALE = 0.5
WEDGE_NAMES = ["UIPingWheelUp", "UIPingWheelRight", "UIPingWheelDown", "UIPingWheelLeft"]
# The wheel glass lets half of the battlefield through, and the frame, the dividers and the icons stay solid.
GLASS_ALPHA = 128

# the selection glow takes the light of each faction's frame
GLOW = {"USA": (170, 214, 240), "China": (236, 86, 60), "GLA": (226, 198, 140)}


def s(v):
    return int(round(v * SS))


def disc(n, r):
    m = Image.new("L", (n, n), 0)
    c = n / 2.0
    ImageDraw.Draw(m).ellipse((c - r, c - r, c + r, c + r), fill=255)
    return m


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def font(size):
    for name in ("impact.ttf", "arialbd.ttf"):
        path = os.path.join(os.environ.get("WINDIR", "C:\\Windows"), "Fonts", name)
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


# Glyphs are silhouettes in a mask of the cell size: 255 is the glyph, 0 cuts details out of it.
def glyph_enemy_missing(m):
    d = ImageDraw.Draw(m)
    f = font(s(66))
    box = d.textbbox((0, 0), "?", font=f)
    w, h = box[2] - box[0], box[3] - box[1]
    d.text(((m.width - w) / 2 - box[0], (m.height - h) / 2 - box[1]), "?", font=f, fill=255)


def glyph_danger(m):
    d = ImageDraw.Draw(m)
    c = m.width / 2.0
    top, base, half = s(20), s(82), s(37)
    d.polygon([(c, top), (c + half, base), (c - half, base)], fill=255)
    w = s(6)
    d.polygon([(c - w, s(42)), (c + w, s(42)), (c + w * 0.62, s(64)), (c - w * 0.62, s(64))], fill=0)
    r = s(5)
    d.ellipse((c - r, s(68), c + r, s(68) + 2 * r), fill=0)


def glyph_assist(m):
    d = ImageDraw.Draw(m)
    c = m.width / 2.0
    top, mid, bot, half = s(20), s(56), s(84), s(27)
    d.polygon([(c - half, top + s(6)), (c, top), (c + half, top + s(6)), (c + half, mid), (c, bot), (c - half, mid)], fill=255)
    a, b = s(4.5), s(14)
    cy = s(50)
    d.rectangle((c - a, cy - b, c + a, cy + b), fill=0)
    d.rectangle((c - b, cy - a, c + b, cy + a), fill=0)


def glyph_on_my_way(m):
    d = ImageDraw.Draw(m)
    cy = m.height / 2.0
    t = s(12)
    for x0 in (s(23), s(50)):
        d.polygon([(x0, cy - s(26)), (x0 + t, cy - s(26)), (x0 + t + s(19), cy), (x0 + t, cy + s(26)), (x0, cy + s(26)), (x0 + s(19), cy)], fill=255)


GLYPHS = [glyph_enemy_missing, glyph_danger, glyph_assist, glyph_on_my_way]
# the ping of each wheel quarter, up, right, down, left, as indexes into GLYPHS and ICON_COLOURS
QUARTER_GLYPHS = [3, 2, 0, 1]


def glyph_layer(colours, glyph):
    # a coloured glyph with the soft dark halo of the command button glyphs, at CELL * SS
    n = CELL * SS
    mask = Image.new("L", (n, n), 0)
    glyph(mask)
    layer = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    halo = mask.filter(ImageFilter.MaxFilter(s(2) * 2 + 1)).filter(ImageFilter.GaussianBlur(s(3)))
    layer.paste(Image.new("RGBA", (n, n), (0, 0, 0, 255)), (0, s(1)), halo.point(lambda v: v * 190 // 255))
    edge = mask.filter(ImageFilter.MaxFilter(s(0.75) * 2 + 1))
    top, bottom = colours
    layer.paste(Image.new("RGBA", (n, n), lerp(bottom, (0, 0, 0), 0.55) + (255,)), (0, 0), edge)
    fill = Image.new("RGBA", (n, n))
    fd = ImageDraw.Draw(fill)
    for y in range(n):
        fd.line((0, y, n, y), fill=lerp(top, bottom, y / float(n - 1)) + (255,))
    layer.paste(fill, (0, 0), mask)
    return layer


def marker(colours, glyph):
    # The map marker is the glyph of the wheel on its own, with the same dark halo, so it reads over any ground.
    return glyph_layer(colours, glyph).resize((CELL, CELL), Image.LANCZOS)


def ring_from_strip(img, strip, r_out, width, repeats, phase=0.0):
    # wraps a vertical frame strip (outer edge on its left) around a ring, so the brushed metal runs along the ring
    n = img.width
    c = n / 2.0
    sw, sh = strip.size
    src = strip.load()
    dst = img.load()
    r_in = r_out - width
    lo, hi = int(c - r_out - 1), int(c + r_out + 2)
    for y in range(max(0, lo), min(n, hi)):
        dy = y + 0.5 - c
        for x in range(max(0, lo), min(n, hi)):
            dx = x + 0.5 - c
            dist = math.hypot(dx, dy)
            if dist > r_out or dist < r_in:
                continue
            sx = min(sw - 1, int((r_out - dist) / width * sw))
            angle = (math.atan2(dy, dx) / (2 * math.pi) - phase) % 1.0
            sy = int(angle * sh * repeats) % sh
            r, g, b, a = src[sx, sy]
            cover = min(1.0, r_out - dist, dist - r_in + 1.0)
            if cover <= 0:
                continue
            br, bg, bb, ba = dst[x, y]
            k = cover * a / 255.0
            dst[x, y] = (int(r * k + br * (1 - k)), int(g * k + bg * (1 - k)), int(b * k + bb * (1 - k)), max(ba, int(255 * k)))


# The bar edge crops, edge_<faction>.png, run from Control Bar Pro's outer shell down through its two trims, rows 648
# to 706 of the command bar texture. Columns hold one ribbon piece with its stepped ends and plain shell after it.
EDGE_SHELL_ROWS = 20
# the shell rows once condensed_edge has grown them by half
CONDENSED_SHELL_ROWS = EDGE_SHELL_ROWS * 3 // 2
RIBBON_SHARE = 0.45


def condensed_edge(edge):
    # The ring is far narrower than the bar edge, so the coloured band between the two trims shrinks to a thin line and
    # the shell with its ribbon grows by half.
    ew, eh = edge.size
    shell = edge.crop((0, 0, ew, EDGE_SHELL_ROWS)).resize((ew, CONDENSED_SHELL_ROWS), Image.LANCZOS)
    band = edge.crop((0, 28, ew, 47)).resize((ew, 5), Image.LANCZOS)
    parts = [shell, edge.crop((0, EDGE_SHELL_ROWS, ew, 28)), band, edge.crop((0, 47, ew, eh))]
    out = Image.new("RGBA", (ew, sum(part.height for part in parts)))
    y = 0
    for part in parts:
        out.paste(part, (0, y))
        y += part.height
    return out


def edge_parts(edge):
    # Splits the edge crop into its ribbon piece and the plain shell after it: a column belongs to the ribbon where its
    # shell rows differ from the last column, which is always plain.
    ew, eh = edge.size
    ep = edge.load()
    plain_x = ew - 1
    ribbon = [x for x in range(ew) if sum(abs(ep[x, y][i] - ep[plain_x, y][i]) for y in range(EDGE_SHELL_ROWS) for i in range(4)) > 400]
    first, last = ribbon[0], ribbon[-1] + 1
    return edge.crop((first - 2, 0, last + 2, eh)), edge.crop((last + 4, 0, ew, eh))


def quarter_strip(edge):
    # One quarter of the ring as a vertical strip with its outer edge on the left: plain shell, the ribbon centred on
    # the quarter, then plain shell again, so each ribbon lies along the ring with the trim over its inner edge.
    piece, plain = edge_parts(edge)
    total = int(piece.width / RIBBON_SHARE)
    row = Image.new("RGBA", (total, edge.height))
    for x in range(0, total, plain.width):
        row.paste(plain, (x, 0))
    row.paste(piece, ((total - piece.width) // 2, 0))
    return row.transpose(Image.TRANSPOSE)


def wheel_base(faction):
    n = WHEEL * SS
    c = n / 2.0
    r = n / 2.0 - s(2)
    frame = s(14)
    dead = (n / 2.0) * DEAD_RATIO
    edge = condensed_edge(Image.open(os.path.join(SOURCE, "edge_%s.png" % faction)).convert("RGBA"))
    ring = quarter_strip(edge)
    # the hub ring is the bar's trim, its coloured band and the inner trim, without the shell
    plain = edge_parts(edge)[1]
    trim = plain.crop((0, CONDENSED_SHELL_ROWS, plain.width, plain.height)).transpose(Image.TRANSPOSE)
    glass = Image.open(os.path.join(SOURCE, "glass_%s.png" % faction)).convert("RGBA")

    # The panel glass: each row takes the mean colour of that row of the bar, which keeps its scanlines and its
    # shading from the top without the seams a tiled crop would show.
    gw, gh = glass.size
    gp = glass.load()
    rows = []
    for gy in range(gh):
        total = [0, 0, 0, 0]
        for gx in range(gw):
            for i, v in enumerate(gp[gx, gy]):
                total[i] += v
        rows.append(tuple(v // gw for v in total))
    tiled = Image.new("RGBA", (n, n))
    td = ImageDraw.Draw(tiled)
    pitch = SS // 2
    for y in range(0, n, pitch):
        row = rows[min(gh - 1, int(y / float(n) * gh)) // 2 * 2 + (y // pitch) % 2]
        td.rectangle((0, y, n, y + pitch - 1), fill=row[:3] + (GLASS_ALPHA,))
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    img.paste(tiled, (0, 0), disc(n, r - frame + s(1)))

    # steel dividers between the four segments, light line over a dark edge as on the bar
    light = trim.getpixel((1, 0))[:3]
    dark = trim.getpixel((8, 0))[:3]
    d = ImageDraw.Draw(img)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        x0, y0 = c + math.cos(a) * dead, c + math.sin(a) * dead
        x1, y1 = c + math.cos(a) * (r - frame), c + math.sin(a) * (r - frame)
        d.line((x0, y0, x1, y1), fill=dark + (255,), width=s(5))
        d.line((x0, y0, x1, y1), fill=light + (255,), width=s(2))

    # each quarter strip starts at 0 degrees, so the ribbons centre on the dividers at 45 degrees and every quarter after
    ring_from_strip(img, ring, r, frame, 4)
    # the wheel is a ring, so the battlefield shows through the hole in its middle, inside the hub trim
    img.paste(Image.new("RGBA", (n, n), (0, 0, 0, 0)), (0, 0), disc(n, dead - s(3)))
    ring_from_strip(img, trim, dead + s(4), s(8), 24)

    # Each quarter carries its ping, in the order of PingWheelSegments in InGameUI.cpp: up, right, down, left.
    centre_radius = (dead + r - frame) / 2.0
    size = s(54)
    for k, index in enumerate(QUARTER_GLYPHS):
        a = math.radians(-90 + 90 * k)
        layer = glyph_layer(ICON_COLOURS[index], GLYPHS[index]).resize((size, size), Image.LANCZOS)
        x = int(round(c + math.cos(a) * centre_radius - size / 2.0))
        y = int(round(c + math.sin(a) * centre_radius - size / 2.0))
        img.alpha_composite(layer, (x, y))
    return img.resize((WHEEL, WHEEL), Image.LANCZOS)


def wheel_wedges(faction):
    n = WHEEL * SS
    c = n / 2.0
    r_out = n / 2.0 - s(15)
    r_in = (n / 2.0) * DEAD_RATIO + s(5)
    # the wheel geometry of wheel_base, for the icon of each quarter
    r = n / 2.0 - s(2)
    frame = s(14)
    dead = (n / 2.0) * DEAD_RATIO
    glow = GLOW[faction]
    out = []
    for k in range(4):  # up, right, down, left
        centre = -90 + 90 * k
        m = Image.new("L", (n, n), 0)
        ImageDraw.Draw(m).pieslice((c - r_out, c - r_out, c + r_out, c + r_out), centre - 45 + 2.5, centre + 45 - 2.5, fill=255)
        m = ImageChops.subtract(m, disc(n, r_in))
        fill = Image.new("RGBA", (n, n), glow + (0,))
        fill.putalpha(m.point(lambda v: v * 80 // 255))
        edge = ImageChops.subtract(m, m.filter(ImageFilter.MinFilter(3 * SS + 1)))
        rim = Image.new("RGBA", (n, n), lerp(glow, (255, 255, 255), 0.3) + (0,))
        rim.putalpha(edge.point(lambda v: v * 220 // 255))
        img = Image.alpha_composite(fill, rim)
        # the quarter's icon is drawn again over the glow, a little larger, so the glow lights it and never covers it
        size = int(s(54) * 1.12)
        icon_radius = (dead + r - frame) / 2.0
        a = math.radians(centre)
        layer = glyph_layer(ICON_COLOURS[QUARTER_GLYPHS[k]], GLYPHS[QUARTER_GLYPHS[k]]).resize((size, size), Image.LANCZOS)
        img.alpha_composite(layer, (int(round(c + math.cos(a) * icon_radius - size / 2.0)), int(round(c + math.sin(a) * icon_radius - size / 2.0))))
        box = m.getbbox()
        if faction == "USA" and k == 0:
            half = n / 2.0
            print("wedge half width %.3f outer %.3f inner %.3f" % ((c - box[0]) / half, (c - box[1]) / half, (c - box[3]) / half))
        size = (max(1, int(round((box[2] - box[0]) / SS * WEDGE_SCALE))), max(1, int(round((box[3] - box[1]) / SS * WEDGE_SCALE))))
        out.append(img.crop(box).resize(size, Image.LANCZOS))
    return out


def mapped_image(name, texture, x, y, w, h):
    return (
        "MappedImage %s\n  Texture = %s\n  TextureWidth = %d\n  TextureHeight = %d\n"
        "  Coords = Left:%d Top:%d Right:%d Bottom:%d\n  Status = NONE\nEnd\n" % (name, texture, ATLAS, ATLAS, x, y, x + w, y + h)
    )


def main():
    data = os.path.join(HERE, "..", "data", "core")
    entries = []
    for faction in ("USA", "China", "GLA"):
        texture = "SCPingWheel512_%s.tga" % faction
        atlas = Image.new("RGBA", (ATLAS, ATLAS), (0, 0, 0, 0))
        for index, name in enumerate(ICON_NAMES):
            cell = marker(ICON_COLOURS[index], GLYPHS[index])
            atlas.alpha_composite(cell, (ICON_X[index], 8))
            entries.append(mapped_image(name + faction, texture, ICON_X[index], 8, CELL, CELL))

        base = wheel_base(faction)
        atlas.alpha_composite(base, WHEEL_POS)
        entries.append(mapped_image("UIPingWheel" + faction, texture, WHEEL_POS[0], WHEEL_POS[1], WHEEL, WHEEL))

        x, y = WHEEL_POS[0] + WHEEL + 8, WHEEL_POS[1]
        for name, wedge in zip(WEDGE_NAMES, wheel_wedges(faction)):
            if x + wedge.width > ATLAS - 4:
                x, y = WHEEL_POS[0] + WHEEL + 8, y + 100
            atlas.alpha_composite(wedge, (x, y))
            entries.append(mapped_image(name + faction, texture, x, y, wedge.width, wedge.height))
            x += wedge.width + 8

        atlas.save(os.path.join(data, "Art", "Textures", texture), compression=None)

    ini = os.path.join(data, "Data", "INI", "MappedImages", "TextureSize_512", "ZZ_GenOnline_PingWheel.INI")
    with open(ini, "w", newline="\r\n") as f:
        f.write("; Generated by GenOnline/tools/genonline_ping_atlas.py\n\n" + "\n".join(entries))


if __name__ == "__main__":
    main()
