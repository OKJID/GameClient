r"""Builds the 12 player winter map Arctic Frost for two teams of six.

Usage: genonline_arctic_frost.py <Bitter Winter.map>

Bitter Winter.map is Maps\Bitter Winter\Bitter Winter.map from MapsZH.big. It gives the object templates, the sides,
the winter lighting and the snowy weather setting. The terrain is generated: the land is one snowflake of snow on a
sheet of sea ice. Six arms run out from a frozen lake in the middle. Each team owns the two arms on its side of the map
and has a base on a six sided plateau at the tip of each arm and at the tips of its two side branches, with one ramp to
the arm and two to the ice. The arms that point north and south lie between the teams and hold the resources that both
can reach. Units cross the ice between the arms freely. Open water remains around the ice sheet, in a few holes in it
and next to the lake, and it stops every ground unit, also the units that climb cliffs. The east half is the mirror
image of the west half, so both teams have the same ground, resources and distances. Pods of dolphins leap in the open water. Their model, its animation and its texture
are generated as well, and the map.ini next to the map defines their object and turns on the falling snow. The tool
writes Arctic Frost.map, its preview Arctic Frost.tga, map.ini and map.big to GenOnline/data/zerohour/Maps/Arctic Frost, and
its own entry in Maps/MapCache_GenOnline.ini. The map.big is the archive of the map, which the client mounts while the
map is loaded. It holds Art/W3D/SnowDolphin.w3d and Art/Textures/SnowDolphin.tga.
"""
import math, os, random, struct, sys, zlib
from collections import Counter, deque
import genonline_map_file as mapread

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "zerohour")
NAME = 'Arctic Frost'
GAME_PATH = 'Maps\\%s\\%s.map' % (NAME, NAME)

SX, SY = 640, 660   # playable cells
BORDER = 30         # cells around the playable area
HX, HY = SX // 2, SY // 2
CELL = 10.0
SEED = 66

# Terrain heights in height units of 0.625 world units.
WATER = 64          # water level
BED = 34            # sea bed
ICE = 68            # frozen lake and ice bridges
LAND = 74           # snow on the arms
PAD = 114           # plateaus of the bases

# The snowflake in cells from the middle of the map. One quarter is described, with the arm at 30 degrees that a team
# owns and half of the arm at 90 degrees between the teams. The other quarters mirror it.
C30, S30 = math.cos(math.radians(30)), 0.5


def along(dist, turn=0.0, reach=0.0):
    """A point on the arm at 30 degrees, then out along a side branch that turns off it by a number of degrees."""
    t = math.radians(30 + turn)
    return dist * C30 + reach * math.cos(t), dist * S30 + reach * math.sin(t)


HUB = 44            # the lake in the middle is six sided, this is the distance from its middle to its sides
RING = 104          # the ring of ice bridges meets the arms here
ARM = 292           # length of the arms of the teams
MID_ARM = 262       # length of the arms between the teams
FORK = 176          # the side branches leave the arms here
BRANCH = 70         # length of a side branch
ARM_HALF, BRANCH_HALF, RING_HALF = 21, 22, 11  # half widths
PAD_SIZE = 38       # distance from the middle of a base plateau to its sides
RAMP = (30, 58)     # top and foot of the ramp of a base, in cells from the middle of its plateau
RAMP_HALF = 10
SNOW_PARTS = [(along(40), along(ARM), ARM_HALF), ((0, 40), (0, MID_ARM), ARM_HALF),
              (along(FORK), along(FORK, 60, BRANCH), BRANCH_HALF), (along(FORK), along(FORK, -60, BRANCH), BRANCH_HALF),
              ((0, FORK), (BRANCH * C30, FORK + BRANCH * S30), 20)]
# Base plateaus: middle and the direction from the plateau toward the arm it hangs on.
BASES = [(along(FORK, 60, BRANCH), (0.0, -1.0)), (along(ARM), (-C30, -S30)), (along(FORK, -60, BRANCH), (-C30, S30))]
SNOW_PARTS += [((cx, cy), (cx + 62 * wx, cy + 62 * wy), 25) for (cx, cy), (wx, wy) in BASES]  # room beside each ramp
ICE_PARTS = [(along(RING), (0, RING), RING_HALF), (along(RING), (along(RING)[0], 0), RING_HALF)]
# Level six sided plates at the ends of the arm between the teams: middle, size.
PLATES = [((0, MID_ARM), 30), ((BRANCH * C30, FORK + BRANCH * S30), 26)]

SHEET = 212         # the sea ice reaches this far from the middle, and SHEET_EDGE cells around the snowflake
SHEET_EDGE = 34
HOLES = [(70.0, 121.0, 17), (128.0, 0.0, 17)]  # open water in the ice: middle and size

if len(sys.argv) != 2:
    sys.exit(__doc__)
src_path = sys.argv[1]
out_dir = os.path.join(DATA, 'Maps', NAME)
d, p, names = mapread.parse(src_path)
ids = {v: k for k, v in names.items()}
chunks = []
while p < len(d):
    cid, ver, size = struct.unpack_from('<iHi', d, p)
    chunks.append([names[cid], ver, d[p + 10:p + 10 + size]])
    p += 10 + size
chunk = {c[0]: c for c in chunks}

sb = BORDER
W, H = SX + 2 * sb, SY + 2 * sb
MIRROR = 2 * (sb + HX)  # corner i mirrors to corner MIRROR - i, cell i to cell MIRROR - 1 - i


def clamp(v, lo=0.0, hi=1.0):
    return lo if v < lo else hi if v > hi else v


def smooth(v):
    v = clamp(v)
    return v * v * (3 - 2 * v)


def lerp(a, b, t):
    return a + (b - a) * t


class Noise:
    """Smooth value noise in [-1, 1] that is the same on every run."""

    def __init__(self, seed):
        rng = random.Random(seed)
        self.v = [rng.random() * 2 - 1 for _ in range(1024)]
        self.p = list(range(1024))
        rng.shuffle(self.p)

    def at(self, x, y):
        i, j = math.floor(x), math.floor(y)
        u, w = x - i, y - j
        u, w = u * u * (3 - 2 * u), w * w * (3 - 2 * w)
        p, v = self.p, self.v
        a, b = p[i & 1023], p[(i + 1) & 1023]
        j0, j1 = j & 1023, (j + 1) & 1023
        v00, v10, v01, v11 = v[p[(a + j0) & 1023]], v[p[(b + j0) & 1023]], v[p[(a + j1) & 1023]], v[p[(b + j1) & 1023]]
        return (v00 * (1 - u) + v10 * u) * (1 - w) + (v01 * (1 - u) + v11 * u) * w

    def fbm(self, x, y, octaves=3):
        total = norm = 0.0
        amp = 1.0
        for o in range(octaves):
            x, y = 0.8 * x - 0.6 * y, 0.6 * x + 0.8 * y  # hides the lattice of the noise
            total += amp * self.at(x + 37.3 * o, y + 91.7 * o)
            norm += amp
            x, y, amp = x * 2.03, y * 2.03, amp * 0.5
        return total / norm


edge_noise, floe_noise, land_noise, paint_noise, wood_noise = (Noise(SEED + k) for k in range(5))


def to_part(x, y, part):
    """Distance in cells from a point to the middle line of a part of the snowflake."""
    (x0, y0), (x1, y1) = part[0], part[1]
    dx, dy = x1 - x0, y1 - y0
    t = clamp(((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy))
    return math.hypot(x - x0 - t * dx, y - y0 - t * dy)


def six_sided(x, y, turn=0.0):
    """Distance from the middle of a six sided shape to the side that a point looks at. Turn 0 puts corners east and west."""
    return max(abs(x * math.cos(a) + y * math.sin(a)) for a in (turn + math.pi / 2, turn + math.pi / 6, turn - math.pi / 6))


class Place:
    """Where a point lies. ax and ay are the distances from the two middle lines of the map, so all quarters are equal
    but for the noise, which is the same in the west and the east."""

    def __init__(self, ax, y):
        self.ax, self.y = ax, y
        ay = self.ay = abs(y)
        self.line = min(to_part(ax, ay, part) for part in SNOW_PARTS)  # cells to the middle line of an arm or branch
        snow = min(to_part(ax, ay, part) - part[2] for part in SNOW_PARTS)
        for (cx, cy), size in PLATES:
            snow = min(snow, six_sided(ax - cx, ay - cy) - size)
        # The nearest base plateau: cells outside it, and the position on the line from its middle to its arm.
        self.pad = 999.0
        for n, ((cx, cy), (wx, wy)) in enumerate(BASES):
            e = six_sided(ax - cx, ay - cy, math.atan2(wy, wx) + math.pi / 6) - PAD_SIZE
            if e < self.pad:
                self.pad = e
                self.a, self.b = (ax - cx) * wx + (ay - cy) * wy, abs((ax - cx) * wy - (ay - cy) * wx)
                # The nearest of the three ramps: position along and across it, and whether it leads to the ice.
                self.ramp_a, self.ramp_b, self.to_ice = self.a, self.b, False
                for rx, ry in ICE_RAMPS[n]:
                    a, b = (ax - cx) * rx + (ay - cy) * ry, abs((ax - cx) * ry - (ay - cy) * rx)
                    if a > 0 and (b < self.ramp_b or self.ramp_a <= 0):
                        self.ramp_a, self.ramp_b, self.to_ice = a, b, True
        ice = min(six_sided(ax, ay) - HUB, min(to_part(ax, ay, part) - part[2] for part in ICE_PARTS))
        shore = 3 * edge_noise.fbm(ax / 11, y / 11, 2) + 1.2 * edge_noise.fbm(ax / 4 + 60, y / 4, 2) if min(snow, ice, self.pad) < 12 else 0.0
        if self.pad < 12:
            self.pad += 1.5 * edge_noise.fbm(ax / 6 + 130, y / 6, 2)
        self.snow = min(snow, self.pad - 4) + shore   # cells outside the snow covered land, negative on it
        # The sea ice lies around the snowflake and between its arms, but not inside the ring next to the lake.
        far = math.hypot(ax, ay)
        sheet = 99.0
        if six_sided(ax, ay, math.pi / 6) > RING * C30 - 2 and (far < SHEET + 45 or self.snow < SHEET_EDGE + 45):
            wide = 7 * edge_noise.fbm(ax / 27 + 700, y / 27, 2) + 2.5 * edge_noise.fbm(ax / 8 + 20, y / 8, 2)
            sheet = min(self.snow - SHEET_EDGE, far - SHEET) + wide
            for hx, hy, size in HOLES:
                sheet = max(sheet, size - math.hypot(ax - hx, ay - hy) + wide)
        # A strip of open water stays along the edge of the map.
        self.sheet = sheet = max(sheet, 9 - min(HX - ax, HY - ay) + 0.3 * shore)
        self.ice = min(ice + 0.5 * shore, sheet)      # cells outside the lake and the sea ice, negative on them
        self.land = min(self.snow, self.ice)          # cells outside the snowflake, negative on it


def turned(wx, wy, turn):
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return wx * c - wy * s, wx * s + wy * c


def ice_room(x, y):
    """Cells of sea ice around a point of the described quarter, negative on snow, on a plateau and in the water."""
    q = Place(abs(x), abs(y))
    return min(-q.sheet, q.snow)


# Each base plateau has two more ramps, which lead down to the sea ice. They take the two directions with the most
# open ice at their foot, so that none ends in the water, on an arm or at another plateau.
ICE_RAMPS = [[] for _ in BASES]
found = []
for (cx, cy), (wx, wy) in BASES:
    rated = []
    for turn in (60, -60, 120, -120):
        rx, ry = turned(wx, wy, turn)
        rated.append((min(ice_room(cx + rx * t, cy + ry * t) for t in (50, 58, 66)), -abs(turn), turn, (rx, ry)))
    found.append([r[3] for r in sorted(rated, reverse=True)[:2] if r[0] > 6])
ICE_RAMPS = found


def ground(p):
    """Height of a cell corner in height units."""
    ax, y = p.ax, p.y
    bed = BED  # level, because the dolphin animation counts on the depth of the water
    if p.land > 13:
        # The open water holds no ice, so a helicopter finds nothing out there to land on.
        return bed
    top = ICE
    if p.snow < 0:
        top = lerp(ICE, LAND + 5 * smooth(-p.snow / 16) + 1.5 * land_noise.fbm(ax / 17 + 80, y / 17, 2), smooth(-p.snow / 6))
    h = lerp(bed, top, smooth((2.5 - p.land) / 6))
    if p.pad < 0:
        h = lerp(h, PAD, smooth(-p.pad / 3.0))
    if RAMP[0] - 8 < p.ramp_a < RAMP[1] + 5 and p.ramp_b < RAMP_HALF + 4:
        slope = lerp(PAD, ICE if p.to_ice else LAND + 5, clamp((p.ramp_a - RAMP[0]) / (RAMP[1] - RAMP[0])))
        off = max(smooth((p.ramp_b - RAMP_HALF) / 3.5), smooth((RAMP[0] - 4 - p.ramp_a) / 4), smooth((p.ramp_a - RAMP[1]) / 5))
        h = lerp(slope, h, off)
    return h


def corner_x(i):
    return i - sb - HX


# The west half is computed and the east half mirrors it.
HALF = sb + HX + 1  # corners 0 to HALF - 1 lie at or west of the middle
heights = bytearray(W * H)
for j in range(H):
    y = j - sb - HY
    for i in range(HALF):
        v = int(round(clamp(ground(Place(float(-corner_x(i)), float(y))), 0, 255)))
        heights[j * W + i] = v
        if MIRROR - i < W:
            heights[j * W + MIRROR - i] = v


def steepness(i, j):
    """Height range of a cell in height units, the measure of the engine for cliffs."""
    i, j = min(i, W - 2), min(j, H - 2)
    c = [heights[j * W + i], heights[j * W + i + 1], heights[(j + 1) * W + i], heights[(j + 1) * W + i + 1]]
    return max(c) - min(c)


CLIFF_STEP = 15.68  # PATHFIND_CLIFF_SLOPE_LIMIT_F of 9.8 world units
steep = [steepness(k % W, k // W) for k in range(W * H)]


def centre(i, j):
    """Place of the middle of a cell."""
    return Place(abs(corner_x(i) + 0.5), j - sb - HY + 0.5)


def wet(i, j, test=min):
    """True when the water covers a cell. With min one corner under water is enough, with max all four must be."""
    i, j = min(i, W - 2), min(j, H - 2)
    return test(heights[j * W + i], heights[j * W + i + 1], heights[(j + 1) * W + i], heights[(j + 1) * W + i + 1]) < WATER


def cell_of(x, y):
    """Index of the cell at a position in cells from the middle."""
    return (int(math.floor(y + HY)) + sb) * W + int(math.floor(x + HX)) + sb


# The engine reads these bits as impassable cells and refuses landings, parachute targets and buildings there. Cliffs
# are closed, and so is any ground that no unit can walk to from a start position.
blocked = [s > CLIFF_STEP for s in steep]
reached = bytearray(W * H)
todo = deque([cell_of(-BASES[0][0][0], BASES[0][0][1])])
reached[todo[0]] = 1
while todo:
    k = todo.popleft()
    i, j = k % W, k // W
    for ni, nj in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
        n = nj * W + ni
        if sb <= ni < W - sb and sb <= nj < H - sb and not reached[n] and not blocked[n] and not wet(ni, nj, max):
            reached[n] = 1
            todo.append(n)
stray = 0
for k in range(W * H):
    if not reached[k] and not blocked[k] and not wet(k % W, k // W):
        blocked[k] = True
        stray += 1
# Open water and the border outside the playable area are closed too, so that no unit is landed or dropped into the sea.
sea = 0
for k in range(W * H):
    i, j = k % W, k // W
    if not blocked[k] and (wet(i, j, max) or not (sb <= i < W - sb and sb <= j < H - sb)):
        blocked[k] = True
        sea += 1

# Texture classes from the lowest to the highest blend layer: name, texture cells per side.
CLASSES = [('SnowType6', 8), ('SnowLargeType1', 12), ('SnowType7c', 8), ('SnowType1', 4), ('SnowType2', 4),
           ('DirtSnowType1', 8), ('DirtMediumType15Snow', 8), ('ConcreteMediumType1Snow', 8), ('RocksMediumType1Snow', 8),
           ('CliffMediumType17bsnowy', 8)]
SNOW, POWDER, TUFT, WOOD, FROST, DIRT, ICE_CRUST, CONCRETE, SLOPE, CLIFF = range(len(CLASSES))
YIELD = (POWDER, TUFT, WOOD, SLOPE, FROST, DIRT, ICE_CRUST, CONCRETE, CLIFF)  # the first of these gives way where three classes meet
classes = []
for name, side in CLASSES:
    wd = side // 2
    classes.append((classes[-1][0] + classes[-1][1] if classes else 0, wd * wd, wd, 0, name))
num_bitmap = classes[-1][0] + classes[-1][1]


def tile_for_class(c, x, y):
    first, num, wd = classes[c][:3]
    return ((first + ((y // 2) % wd) * wd + (x // 2) % wd) << 2) | ((x & 1) + 2 * (y & 1))


def paint(i, j):
    """Texture class of a cell before smoothing."""
    q = centre(i, j)
    ax, y, ay = q.ax, q.y, q.ay
    if wet(i, j, max):
        return FROST
    if q.land > 8:
        return ICE_CRUST
    rough = paint_noise.fbm(ax / 11, y / 11, 3)
    fine = paint_noise.fbm(ax / 4 + 200, y / 4, 2)
    near = max(steep[min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))] for di in (-1, 0, 1) for dj in (-1, 0, 1))
    if near > CLIFF_STEP - 1.5:
        return CLIFF
    wide = 2.2 + 1.1 * fine + 1.2 * edge_noise.fbm(ax / 8 + 300, y / 8, 2)
    if q.a < RAMP[1] + 12 and q.b < 44 and q.pad < 40:
        if RAMP[0] - 3 < q.a and q.b < (RAMP_HALF - 3 + fine if q.a < RAMP[1] + 2 else wide):
            return DIRT
        if math.hypot(q.a, q.b) < 9 + 3 * rough or math.hypot(q.a + 22, q.b) < 9 + 2 * rough:
            return DIRT
        if RAMP[0] - 3 < q.ramp_a < RAMP[1] + 2 and q.ramp_b < RAMP_HALF - 3 + fine:
            return DIRT
        if 0 < q.a < RAMP[0] and q.b < wide:
            return DIRT
    if q.snow > -3 and q.ice < 0:
        yard = math.hypot(ax, ay) < 12 + 1.5 * fine or math.hypot(ax, ay - 140) < 5.5 + fine
        if yard:
            return CONCRETE
        # Snow drifts and bare blue ice break up the sea ice.
        drift = paint_noise.fbm(ax / 17 + 900, y / 17, 2) if q.sheet < 0 else 0.0
        return SNOW if drift > 0.3 else FROST if drift < -0.36 else ICE_CRUST
    if q.land > -2.5 - fine:
        return FROST
    if q.line + 2.5 * edge_noise.fbm(ax / 13 + 500, y / 13, 2) < wide and q.pad > 2:
        return DIRT
    if near > 10:
        return SLOPE
    if wood_noise.fbm(ax / 14, y / 14, 2) > 0.18 and q.line > 9 and (q.pad > 6 or q.pad < -4 and math.hypot(q.a, q.b) > 27):
        return WOOD
    return TUFT if rough < -0.36 else POWDER if rough > 0.28 else SNOW


CELLS_WEST = sb + HX  # cells 0 to CELLS_WEST - 1 lie west of the middle
nclass = [SNOW] * (W * H)
for j in range(H):
    for i in range(CELLS_WEST):
        nclass[j * W + i] = paint(i, j)


def mirror_classes():
    for j in range(H):
        for i in range(CELLS_WEST):
            if MIRROR - 1 - i < W:
                nclass[j * W + MIRROR - 1 - i] = nclass[j * W + i]


AROUND = [(di, dj) for dj in (-1, 0, 1) for di in (-1, 0, 1) if di or dj]
WORK = range(CELLS_WEST)  # the smoothing works on the west half


def cls(i, j):
    return nclass[min(H - 1, max(0, j)) * W + min(W - 1, max(0, i))]


def near_classes(i, j, reach=1):
    return {cls(i + di, j + dj) for di in range(-reach, reach + 1) for dj in range(-reach, reach + 1)}


def despeckle():
    """Each cell takes the most common class around it when almost no neighbour shares its own."""
    old = list(nclass)
    for j in range(H):
        for i in WORK:
            mine = old[j * W + i]
            around = [old[min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))] for di, dj in AROUND]
            if around.count(mine) < 3:
                nclass[j * W + i] = Counter(around).most_common(1)[0][0]


touched = set()  # cells that the smoothing changed in the current round


def replace(i, j, give, take):
    changed = 0
    for dj in (-1, 0, 1):
        for di in (-1, 0, 1):
            k = min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))
            if nclass[k] == give:
                nclass[k] = take
                touched.add(k)
                changed += 1
    return changed


def separate():
    """Changes cells until no cell borders two higher classes. The engine draws a second blend in a cell for only a few
    hundred cells per frame and leaves the edges of all others hard."""
    changed = 0
    for k in pending:
        i, j = k % W, k // W
        mine = nclass[k]
        over = [c for c in near_classes(i, j) if c > mine]
        if len(over) > 1:
            changed += replace(i, j, min(over, key=YIELD.index), mine)
    return changed


def closes(i, j, c):
    """True when no single blend shape can draw the border of class c in this cell."""
    e, w, n, s = cls(i + 1, j) == c, cls(i - 1, j) == c, cls(i, j + 1) == c, cls(i, j - 1) == c
    ne, nw = cls(i + 1, j + 1) == c, cls(i - 1, j + 1) == c
    se, sw_ = cls(i + 1, j - 1) == c, cls(i - 1, j - 1) == c
    sides = e + w + n + s
    if sides > 2 or e and w or n and s:
        return True
    if sides == 2:
        return (ne if s and w else nw if s and e else se if n and w else sw_)
    if sides == 1:
        return (nw or sw_) if e else (ne or se) if w else (se or sw_) if n else (ne or nw)
    return ne + nw + se + sw_ > 1


def fill(grow):
    """Removes borders that no single blend can draw. Classes below cliffs shrink instead of growing once grow is off, so
    that the work always ends."""
    changed = 0
    for k in pending:
        i, j = k % W, k // W
        mine = nclass[k]
        for c in sorted(near_classes(i, j), reverse=True):
            if c > mine and closes(i, j, c):
                if grow or c == CLIFF:
                    nclass[k] = c
                    touched.add(k)
                    changed += 1
                else:
                    changed += replace(i, j, c, mine)
                break
    return changed


despeckle()
mirror_classes()
rounds = 0
pending = [j * W + i for j in range(H) for i in WORK]
while True:
    work = separate() + fill(rounds < 8)
    mirror_classes()
    if not work:
        break
    rounds += 1
    # Only the cells around a change can need more work. A change next to the middle also moved its mirror image.
    near = set()
    for k in touched:
        i, j = k % W, k // W
        for ni in {i, MIRROR - 1 - i}:
            near.update(nj * W + mi for nj in range(max(0, j - 2), min(H, j + 3)) for mi in range(max(0, ni - 2), min(CELLS_WEST, ni + 3)))
    pending = sorted(near)
    touched.clear()

tiles = [tile_for_class(nclass[k], k % W, k // W) for k in range(W * H)]
blends = [0] * (W * H)
blendinfo = [None]
blendindex = {}


def blend_for(i, j, c):
    """Index of the blend that draws class c into a cell from the neighbours of that class."""
    e, w, n, s = cls(i + 1, j) == c, cls(i - 1, j) == c, cls(i, j + 1) == c, cls(i, j - 1) == c
    horiz = vert = right = left = inverted = long_diag = 0
    sides = e + w + n + s
    if sides == 1:
        horiz, vert, inverted = int(e or w), int(n or s), int(w or s)
    else:
        long_diag = int(sides == 2)
        east = e if sides else cls(i + 1, j + 1) == c or cls(i + 1, j - 1) == c
        south = s if sides else cls(i + 1, j - 1) == c or cls(i - 1, j - 1) == c
        right, left, inverted = int(east), int(not east), int(south)
    key = (tile_for_class(c, i, j), horiz, vert, right, left, inverted, long_diag, -1)
    if key not in blendindex:
        blendindex[key] = len(blendinfo)
        blendinfo.append(key)
    return blendindex[key]


for j in range(H):
    for i in range(W):
        over = [c for c in near_classes(i, j) if c > nclass[j * W + i]]
        assert len(over) < 2, (i, j, over)
        if over:
            assert not closes(i, j, over[0]), (i, j, over)
            blends[j * W + i] = blend_for(i, j, over[0])
assert len(blendinfo) < 16192, len(blendinfo)


def read_objects(data):
    r = mapread.R(data)
    objs = []
    while r.p < len(data):
        cid, ver, size = r.u('<iHi')
        end = r.p + size
        x, y, z, ang, flags = r.u('<ffffi')
        t = r.astr()
        props = []
        for _ in range(r.u('<H')):
            kt = r.u('<i')
            typ = kt & 0xFF
            if typ == 0: v = r.u('<B')
            elif typ == 1: v = r.u('<i')
            elif typ == 2: v = r.u('<f')
            elif typ == 3: v = r.astr()
            else: raise ValueError(typ)
            props.append([kt >> 8, typ, v])
        assert r.p == end
        objs.append({'ver': ver, 'x': x, 'y': y, 'z': z, 'a': ang, 'f': flags, 't': t, 'p': props})
    return objs


def prop(o, key, value=None, typ=None):
    """Reads a property of an object, or writes it when a value is given. A type adds the property when it is missing."""
    for e in o['p']:
        if names[e[0]] == key:
            if value is not None:
                e[2] = value
            return e[2]
    if typ is not None:
        if key not in ids:
            ids[key] = max(names) + 1
            names[ids[key]] = key
        o['p'].append([ids[key], typ, value])
        return value
    return None


sobjs = read_objects(chunk['ObjectsList'][2])
template = {}
for o in sobjs:
    template.setdefault(o['t'], o)
out_objs = []
counter = Counter()


def emit(o, x, y, angle=0.0, kind=None, z=0.0):
    """Adds a copy of a template at a position in cells from the middle, with its angle in degrees."""
    o = dict(o, p=[list(e) for e in o['p']], x=(x + HX) * CELL, y=(y + HY) * CELL, z=z, a=math.radians(angle), t=kind or o['t'])
    if o['t'] != '*Waypoints/Waypoint':
        counter[o['t']] += 1
        prop(o, 'uniqueID', '%s %d' % (o['t'], counter[o['t']]))
    out_objs.append(o)
    return o


def emit_pair(o, x, y, angle=0.0, kind=None, z=0.0):
    """Adds an object to the west half and its mirror image to the east half."""
    emit(o, -x, y, 180 - angle, kind, z)
    emit(o, x, y, angle, kind, z)


def emit_four(o, x, y, angle=0.0, kind=None):
    """Adds an object to every quarter of the map."""
    emit_pair(o, x, y, angle, kind)
    emit_pair(o, x, -y, -angle, kind)


dock, pile = template['SupplyDock'], template['SupplyPileSmall']  # the tech buildings take the properties of the dock

# Every base: a supply dock and two small piles on the plateau, one oil derrick beside the ramp to the arm and one out
# on the ice at the foot of a ramp.
for (cx, cy), (wx, wy) in BASES:
    face = math.degrees(math.atan2(wy, wx))
    for a, b, o, kind in ((-22, 0, dock, None), (-6, 19, pile, None), (-6, -19, pile, None), (49, 17, dock, 'TechOilDerrick')):
        emit_four(o, cx + a * wx - b * wy, cy + a * wy + b * wx, face, kind)
    rx, ry = ICE_RAMPS[BASES.index(((cx, cy), (wx, wy)))][0]
    side = max((1, -1), key=lambda s: ice_room(cx + 66 * rx - 16 * s * ry, cy + 66 * ry + 16 * s * rx))
    emit_four(dock, cx + 66 * rx - 16 * side * ry, cy + 66 * ry + 16 * side * rx, face, 'TechOilDerrick')

# Between the teams: an oil refinery on the frozen lake with six small piles around it, and on each of the two arms that
# no team owns an artillery platform, a supply dock with an oil derrick at the tip and a supply dock at the tip of each
# side branch. Four more oil derricks stand on the ice beside the holes next to those arms.
emit(dock, 0, 0, 0, 'TechOilRefinery')
emit_pair(pile, 30, 0)
emit_four(pile, 15, 26)
for s in (1, -1):
    emit(dock, 0, 140 * s, 90 * s, 'TechArtilleryPlatform')
    emit(dock, 0, (MID_ARM + 8) * s, 90 * s)
    emit(dock, 0, (MID_ARM - 16) * s, 0, 'TechOilDerrick')
(px, py), _ = PLATES[1]
emit_four(dock, px + 3, py + 2, 30)
hx, hy, size = HOLES[0]
emit_four(dock, hx - 0.5 * (size + 14), hy - C30 * (size + 14), 0, 'TechOilDerrick')

# Ambient sound: wind along the arms, waves at the open water and crows over the groves.
def sound(kind, x, y):
    emit_four(template.get(kind, pile), x, y, 0, kind)


for dist in (70, 150, 230):
    sound('Amb_WinterNatureWindLoop', *along(dist))
    sound('Amb_WinterNatureWindCold', 0.5, dist)
for hx, hy, size in HOLES:
    sound('Amb_WaterLakeLappingLoop', hx, hy + 0.5)
sound('Amb_WaterLakeLappingLoop', 24, 70)
sound('Amb_WaterLakeLapping', 275, 240)
sound('Amb_WinterNatureCrows', *along(FORK - 40))
sound('Amb_WinterNatureCrows2', 40, 200)

# Dolphins swim where the water is open all around. The game puts the object on the sea bed, so the animation lifts
# the dolphins by the depth of the water.
def open_water(x, y, reach=7):
    k = cell_of(x, y)
    return all(wet(k % W + di, k // W + dj, max) for di in range(-reach, reach + 1) for dj in range(-reach, reach + 1))


DOLPHINS = 'ArcticFrostDolphins'
pods = 0
for x, y in [(h[0], h[1]) for h in HOLES] + [(285, 290), (225, 305), (150, 316), (60, 316), (306, 215), (306, 110), (306, 20)]:
    if open_water(x, y) and (y == 0 or open_water(x, -y)):
        for px, py in {(x, y), (x, -y), (-x, y), (-x, -y)}:
            o = emit(pile, px, py, 0, DOLPHINS)
            o['a'] = math.radians(37.0 * len(out_objs) % 360)
            pods += 1

# Decoration. It is neutral, not selectable and not a target, so it never matters to a match.
rng = random.Random(SEED)
plain = dict(template['TreeSpruceSnow'], p=[list(e) for e in template['TreeSpruceSnow']['p']])
prop(plain, 'objectSelectable', 0, 0)
prop(plain, 'objectTargetable', 0, 0)
TREES = ['TreePine5snow', 'TreePine3snow', 'TreeSpruce05Snow', 'TreeFir09Snow', 'TreeFir01snow', 'TreeSpruceSnow', 'TreePineSnow']
BUSHES = ['Bush14Snow']
ROCKS = ['RockClusterLargeSnow01', 'RockClusterMediumSnow01', 'RockClusterSmallSnow01']
marks = [(abs(o['x'] / CELL - HX), o['y'] / CELL - HY) for o in out_objs] + [(cx, s * cy) for (cx, cy), _ in BASES for s in (1, -1)]


def steep_at(x, y):
    return steep[cell_of(x, y)]


def class_at(x, y):
    return nclass[cell_of(x, y)]


class Spacing:
    """Keeps the props of one kind apart."""

    def __init__(self):
        self.grid = {}

    def free(self, x, y, gap):
        ci, cj = int(x // 8), int(y // 8)
        return all(math.hypot(x - a, y - b) >= gap for di in (-1, 0, 1) for dj in (-1, 0, 1)
                   for a, b in self.grid.get((ci + di, cj + dj), ()))

    def add(self, x, y):
        self.grid.setdefault((int(x // 8), int(y // 8)), []).append((x, y))


# All decoration is placed in the west half and mirrored: trees in the groves and rocks at the foot of the plateaus.
woods, stones = Spacing(), Spacing()
count = 0
for _ in range(60000):
    x, y = rng.uniform(-HX + 2, -2), rng.uniform(-HY + 2, HY - 2)
    if class_at(x, y) != WOOD or steep_at(x, y) > 9 or min(math.hypot(-x - a, y - b) for a, b in marks) < 8:
        continue
    if count < 1500 and woods.free(x, y, 2.8):
        woods.add(x, y)
        count += 1
        emit_pair(plain, -x, y, rng.uniform(-180, 180), rng.choice(TREES) if rng.random() < 0.93 else rng.choice(BUSHES))
count = 0
for _ in range(40000):
    x, y = rng.uniform(-HX + 2, -2), rng.uniform(-HY + 2, HY - 2)
    k = cell_of(x, y)
    if not blocked[k] or wet(k % W, k // W) or steep[k] > 15:
        continue
    q = Place(-x, y)
    if count < 170 and stones.free(x, y, 7.0 if q.land < 8 else 13.0):
        stones.add(x, y)
        count += 1
        emit_pair(plain, -x, y, rng.uniform(-180, 180), rng.choice(ROCKS), -3.0 if q.land < 8 else -1.0)

# Start positions and the paths of the skirmish AI. The AI of the engine looks for the labels Center, Flank and Backdoor
# with the number of the player, so every path carries that label next to its descriptive one.
way = next(o for o in sobjs if prop(o, 'waypointPathLabel1'))
next_id = 1
new_links = []
start_at = {}


def waypoint(x, y, name=None, labels=()):
    global next_id
    w = emit(way, x, y)
    name = name or 'Waypoint %d' % next_id
    prop(w, 'waypointID', next_id)
    prop(w, 'waypointName', name)
    prop(w, 'uniqueID', name)
    for n in (1, 2, 3):
        prop(w, 'waypointPathLabel%d' % n, labels[n - 1] if n <= len(labels) else '', 3)
    next_id += 1
    return next_id - 1


new_polys = []


def polygon(name, x, y, half):
    x0, x1, y0, y1 = max(x - half, -HX), min(x + half, HX), max(y - half, -HY), min(y + half, HY)
    ring = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    new_polys.append((name, '', 0, 0, 0, [(int(round((px + HX) * CELL)), int(round((py + HY) * CELL)), 0) for px, py in ring]))


# Players 1 to 6 hold the west from north to south, players 7 to 12 mirror them in the east. Every path leads from the
# lake along the arm of the base and ends in front of its plateau.
order = [(n, 1) for n in range(3)] + [(n, -1) for n in (2, 1, 0)]
for side, first in ((-1, 1), (1, 7)):
    for k, (n, sy) in enumerate(order):
        (cx, cy), (wx, wy) = BASES[n]
        number = first + k
        start_at[number] = (side * cx, sy * cy)
        waypoint(side * cx, sy * cy, 'Player_%d_Start' % number)
        tip = n == 1
        paths = (('Center', 'CenterPath', [along(210 if tip else FORK), (cx + 60 * wx, cy + 60 * wy), (cx + 24 * wx, cy + 24 * wy)]),
                 ('Flank', None, [along(RING + 16), along(150 if tip else 136), along(190 if tip else 166)]),
                 ('Backdoor', 'BackdoorPath', [along(50), along(76), along(100)]))
        for label, second, points in paths:
            labels = ('%s%d' % (label, number),) + (('%s%d' % (second, number),) if second else ())
            made = [waypoint(side * x, sy * y, labels=labels) for x, y in points]
            new_links.extend(zip(made, made[1:]))
        polygon('InnerPerimeter%d' % number, side * cx, sy * cy, 42)
        polygon('OuterPerimeter%d' % number, side * (cx + 26 * wx), sy * (cy + 26 * wy), 86)

# All water is one flat water area over the whole map. The snowflake lies above it.
water_z = int(WATER * 0.625)
new_polys.append(('Sea', '', 1, 0, 0, [(int(x * CELL), int(y * CELL), water_z)
                                       for x, y in ((-sb, -sb), (SX + sb, -sb), (SX + sb, SY + sb), (-sb, SY + sb))]))


def astr(s):
    b = s.encode('latin1')
    return struct.pack('<H', len(b)) + b


def wchunk(name, ver, data):
    return struct.pack('<iHi', ids[name], ver, len(data)) + data


hm_out = struct.pack('<iiiiiii', W, H, sb, 1, SX, SY, W * H) + bytes(heights)
wn = W * H
bt_out = struct.pack('<i', wn) + struct.pack('<%dh' % wn, *tiles) + struct.pack('<%dh' % wn, *blends) \
    + bytes(2 * wn) + bytes(2 * wn)
bt_out += bytes(sum(blocked[j * W + i + b] << b for b in range(8) if i + b < W) for j in range(H) for i in range(0, W, 8))
bt_out += struct.pack('<iii', num_bitmap, len(blendinfo), 1) + struct.pack('<i', len(classes))
for first, num, width, legacy, nm in classes:
    bt_out += struct.pack('<iiii', first, num, width, legacy) + astr(nm)
bt_out += struct.pack('<ii', 0, 0)
for info in blendinfo[1:]:
    bt_out += struct.pack('<iBBBBBBii', *info, 0x7ADA0000)

obj_out = b''
for o in out_objs:
    body = struct.pack('<ffffi', o['x'], o['y'], o['z'], o['a'], o['f']) + astr(o['t']) + struct.pack('<H', len(o['p']))
    for key, typ, v in o['p']:
        body += struct.pack('<i', key << 8 | typ)
        body += {0: lambda: struct.pack('<B', v), 1: lambda: struct.pack('<i', v), 2: lambda: struct.pack('<f', v),
                 3: lambda: astr(v)}[typ]()
    obj_out += wchunk('Object', o['ver'], body)

poly_out = struct.pack('<i', len(new_polys))
for tid, (name, layer, water, river, rstart, pts) in enumerate(new_polys, 1):
    poly_out += astr(name) + astr(layer) + struct.pack('<iBBii', tid, water, river, rstart, len(pts))
    poly_out += b''.join(struct.pack('<iii', *q) for q in pts)

# WorldInfo keeps the snowy weather of Bitter Winter and drops its name lookup so the map shows its file name.
wi = mapread.R(chunk['WorldInfo'][2])
wi_items = []
for _ in range(wi.u('<H')):
    kt = wi.u('<i')
    v = wi.u('<i') if kt & 0xFF == 1 else wi.astr()
    if names[kt >> 8] != 'mapName':
        wi_items.append((kt, v))
assert (ids['weather'] << 8 | 1, 1) in wi_items
wi_out = struct.pack('<H', len(wi_items)) + b''.join(struct.pack('<i', kt) + (struct.pack('<i', v) if kt & 0xFF == 1 else astr(v)) for kt, v in wi_items)

body = b''
for name, ver, data in chunks:
    if name == 'HeightMapData': body += wchunk(name, ver, hm_out)
    elif name == 'BlendTileData': body += wchunk(name, 8, bt_out)
    elif name == 'WorldInfo': body += wchunk(name, ver, wi_out)
    elif name == 'ObjectsList': body += wchunk(name, ver, obj_out)
    elif name == 'PolygonTriggers': body += wchunk(name, 4, poly_out)
    elif name == 'WaypointsList': body += wchunk(name, ver, struct.pack('<i', len(new_links)) + b''.join(struct.pack('<ii', *l) for l in new_links))
    else: body += wchunk(name, ver, data)

table = struct.pack('<i', len(names)) + b''.join(struct.pack('<B', len(v)) + v.encode() + struct.pack('<i', k) for k, v in names.items())
os.makedirs(out_dir, exist_ok=True)
# The engine unpacks a map stored as ZL9, the unpacked size and a zlib stream, and the lobby transfer sends the smaller file.
plain = b'CkMp' + table + body
map_bytes = b'ZL9\0' + struct.pack('<I', len(plain)) + zlib.compress(plain, 9)
open(os.path.join(out_dir, NAME + '.map'), 'wb').write(map_bytes)

# Every start, resource and waypoint lies on ground that units can walk to, and both halves are equal.
resource = {'SupplyDock', 'SupplyPileSmall', 'TechOilDerrick', 'TechOilRefinery', 'TechArtilleryPlatform'}
for o in out_objs:
    if o['t'] in resource or o['t'] == '*Waypoints/Waypoint':
        assert reached[cell_of(o['x'] / CELL - HX, o['y'] / CELL - HY)], (o['t'], o['x'], o['y'])
assert all(heights[j * W + i] == heights[j * W + MIRROR - i] for j in range(H) for i in range(sb, HALF))
assert all(blocked[j * W + i] == blocked[j * W + MIRROR - 1 - i] for j in range(H) for i in range(sb, CELLS_WEST))
trees = sum(o['t'].startswith(('Tree', 'Bush')) for o in out_objs)
assert trees < 3600, trees  # the engine draws 4000 trees at most
print('size', W, H, 'objects', len(out_objs), 'blend infos', len(blendinfo) - 1, 'links', len(new_links), 'polygons', len(new_polys))
print('trees', trees, 'other', len(out_objs) - trees, 'blocked', sum(blocked), 'stray cells closed', stray, 'sea cells closed', sea, 'smoothing rounds', rounds)
print('dolphin pods', pods)
print('ice ramps', [[tuple(round(v, 2) for v in d) for d in r] for r in ICE_RAMPS])
print('resources', dict(Counter(o['t'] for o in out_objs if o['t'] in resource)))

CLASS_COLOUR = [(226, 228, 232), (240, 241, 244), (214, 214, 196), (196, 204, 192), (196, 212, 232), (168, 162, 156),
                (206, 222, 238), (150, 152, 154), (170, 170, 172), (128, 120, 114)]
dark = {(int(o['x'] / CELL) + sb, int(o['y'] / CELL) + sb) for o in out_objs if o['t'] in TREES}


def preview_colour(x, y):
    k = y * W + x
    if wet(x, y):
        return (40, 66, 98)
    c = CLASS_COLOUR[nclass[k]]
    if any((x + a, y + b) in dark for a in (0, 1) for b in (0, 1)):
        c = (74, 96, 80)
    slope = heights[k] - heights[y * W + min(W - 1, x + 1)] + heights[k] - heights[min(H - 1, y + 1) * W + x]
    shade = max(0.55, min(1.12, 0.94 + 0.03 * slope + (heights[k] - 90) / 500))
    return tuple(min(255, int(v * shade)) for v in c)


pixels = bytearray()
for ty in range(128):
    for tx in range(128):
        r, g, bl = preview_colour(sb + int((tx + 0.5) * SX / 128), sb + int((ty + 0.5) * SY / 128))
        pixels += bytes((bl, g, r, 255))
tga = bytes([0, 0, 2]) + bytes(9) + struct.pack('<HHBB', 128, 128, 32, 0) + pixels + bytes(8) + b'TRUEVISION-XFILE.\0'
open(os.path.join(out_dir, NAME + '.tga'), 'wb').write(tga)


# The dolphin model: five dolphins on five bones that circle the middle of the object and leap out of the water.
MODEL = 'SNOWDOLPHIN'
RINGS = [(-9.0, 0.45, 0.0), (-7.2, 0.9, 0.0), (-4.5, 1.8, 0.1), (-1.5, 2.4, 0.2), (1.8, 2.5, 0.2), (4.8, 2.1, 0.1),
         (6.8, 1.4, -0.1), (8.2, 0.75, -0.35), (9.7, 0.25, -0.5)]  # along the body, half height, lift
AROUND_BODY = 8
SCALE = 1.7       # a dolphin is 32 world units long, about as long as a tank
LEAP = (0.0, 14.0)  # height of the middle of a leap in world units, and half its range
vertices, normals, coords, faces = [], [], [], []
for n, (x, size, lift) in enumerate(RINGS):
    for k in range(AROUND_BODY + 1):
        a = 2 * math.pi * k / AROUND_BODY
        vertices.append((SCALE * x, SCALE * 0.85 * size * math.sin(a), SCALE * (lift + size * math.cos(a))))
        normals.append((0.0, math.sin(a), math.cos(a)))
        coords.append((n / (len(RINGS) - 1), k / AROUND_BODY))
for n in range(len(RINGS) - 1):
    for k in range(AROUND_BODY):
        a, b = n * (AROUND_BODY + 1) + k, (n + 1) * (AROUND_BODY + 1) + k
        faces += [(a, b, b + 1), (a, b + 1, a + 1)]
# Tail fluke, back fin and the two side fins are flat and drawn from both sides.
for fin in ([(-8.6, 0, 0), (-11.9, 3.3, 0.2), (-10.5, 0, 0)], [(-8.6, 0, 0), (-10.5, 0, 0), (-11.9, -3.3, 0.2)],
            [(1.6, 0, 2.5), (-1.8, 0, 2.5), (-2.6, 0, 5.3)],
            [(4.6, 1.6, -1.2), (2.6, 1.7, -1.3), (1.9, 4.3, -2.7)], [(4.6, -1.6, -1.2), (1.9, -4.3, -2.7), (2.6, -1.7, -1.3)]):
    (ax_, ay_, az_), (bx_, by_, bz_), (cx_, cy_, cz_) = fin
    nx, ny, nz = (by_ - ay_) * (cz_ - az_) - (bz_ - az_) * (cy_ - ay_), (bz_ - az_) * (cx_ - ax_) - (bx_ - ax_) * (cz_ - az_), \
        (bx_ - ax_) * (cy_ - ay_) - (by_ - ay_) * (cx_ - ax_)
    length = math.sqrt(nx * nx + ny * ny + nz * nz)
    faces.append(tuple(range(len(vertices), len(vertices) + 3)))
    for point in fin:
        vertices.append(tuple(SCALE * v for v in point))
        normals.append((nx / length, ny / length, nz / length))
        coords.append((0.5, 0.03))


def w3d(kind, data, holds_chunks=False):
    return struct.pack('<II', kind, len(data) | (0x80000000 if holds_chunks else 0)) + data


def name16(text):
    return text.encode().ljust(16, b'\0')


def dolphin_mesh(name):
    lo = [min(v[n] for v in vertices) for n in range(3)]
    hi = [max(v[n] for v in vertices) for n in range(3)]
    mid = [(a + b) / 2 for a, b in zip(lo, hi)]
    radius = max(math.dist(v, mid) for v in vertices)
    out = w3d(0x1F, struct.pack('<II16s16sIIIIiIIII10f', 0x00040002, 0x2000, name16(name), name16(MODEL), len(faces),
                                len(vertices), 1, 0, 0, 0, 0, 3, 1, *lo, *hi, *mid, radius))
    out += w3d(0x02, b''.join(struct.pack('<3f', *v) for v in vertices))
    out += w3d(0x03, b''.join(struct.pack('<3f', *v) for v in normals))
    tris = b''
    for a, b, c in faces:
        (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = vertices[a], vertices[b], vertices[c]
        nx, ny, nz = (y1 - y0) * (z2 - z0) - (z1 - z0) * (y2 - y0), (z1 - z0) * (x2 - x0) - (x1 - x0) * (z2 - z0), \
            (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0)
        length = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
        nx, ny, nz = nx / length, ny / length, nz / length
        tris += struct.pack('<4I4f', a, b, c, 13, nx, ny, nz, nx * x0 + ny * y0 + nz * z0)
    out += w3d(0x20, tris)
    out += w3d(0x22, struct.pack('<%dI' % len(vertices), *range(len(vertices))))
    out += w3d(0x28, struct.pack('<4I', 1, 1, 1, 1))
    look = w3d(0x2C, b'Dolphin\0') + w3d(0x2D, struct.pack('<I16B3f', 0, 255, 255, 255, 0, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0, 1.0, 0.0))
    out += w3d(0x2A, w3d(0x2B, look, True), True)
    out += w3d(0x29, bytes([3, 1, 0, 0, 2, 1, 0, 1, 1, 0, 0, 2, 1, 0, 0, 2]))
    out += w3d(0x30, w3d(0x31, w3d(0x32, b'SnowDolphin.tga\0'), True), True)
    stage = w3d(0x49, struct.pack('<I', 0)) + w3d(0x4A, b''.join(struct.pack('<2f', *c) for c in coords))
    out += w3d(0x38, w3d(0x39, struct.pack('<I', 0)) + w3d(0x3A, struct.pack('<I', 0)) + w3d(0x48, stage, True), True)
    return w3d(0x00, out, True)


POD = [(62.0, 0.0, 0.0), (72.0, 0.07, 1.3), (52.0, 0.15, 2.9), (80.0, 0.52, 4.1), (44.0, 0.61, 5.2)]  # circle in world units, place in the circle, place in the leap
FRAMES, LEAPS = 480, 4  # two turns of the circle, so the turning of the last frame meets the first
bones = [name16('ROOTTRANSFORM') + struct.pack('<i10f', -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1)]
bones += [name16('DOLPHIN%d' % (n + 1)) + struct.pack('<i10f', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1) for n in range(len(POD))]
steady = struct.pack('<12f', 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0) * len(bones)
skeleton = w3d(0x101, struct.pack('<I16sI3f', 0x00040001, name16(MODEL), len(bones), 0, 0, 0)) + w3d(0x102, b''.join(bones)) + w3d(0x103, steady)
moves = w3d(0x201, struct.pack('<I16s16sII', 0x00040001, name16(MODEL), name16(MODEL), FRAMES, 30))
for n, (circle, place, leap) in enumerate(POD):
    xs, ys, zs, turns = [], [], [], []
    for f in range(FRAMES):
        t = 4 * math.pi * (f / FRAMES + place)
        wave = LEAPS * t + leap
        xs.append(circle * math.cos(t))
        ys.append(circle * math.sin(t))
        zs.append((WATER - BED) * 0.625 + LEAP[0] + LEAP[1] * math.sin(wave))
        pitch = math.atan(LEAP[1] * math.cos(wave) * LEAPS / circle)
        heading = t + math.pi / 2
        # Heading around the up axis, then nose up or down around the axis across the body.
        ch, sh, cp, sp = math.cos(heading / 2), math.sin(heading / 2), math.cos(-pitch / 2), math.sin(-pitch / 2)
        turns += [-sh * sp, ch * sp, sh * cp, ch * cp]
    for kind, values in ((0, xs), (1, ys), (2, zs)):
        moves += w3d(0x202, struct.pack('<6H', 0, FRAMES - 1, 1, kind, n + 1, 0) + struct.pack('<%df' % FRAMES, *values))
    moves += w3d(0x202, struct.pack('<6H', 0, FRAMES - 1, 4, 6, n + 1, 0) + struct.pack('<%df' % (4 * FRAMES), *turns))
parts = w3d(0x703, struct.pack('<If', len(POD), 3.4028234663852886e38))
parts += b''.join(w3d(0x704, struct.pack('<I32s', n + 1, ('%s.DOLPHIN%d' % (MODEL, n + 1)).encode())) for n in range(len(POD)))
model = w3d(0x100, skeleton, True) + w3d(0x200, moves, True) + b''.join(dolphin_mesh('DOLPHIN%d' % (n + 1)) for n in range(len(POD)))
model += w3d(0x700, w3d(0x701, struct.pack('<II16s16s', 0x00010000, 1, name16(MODEL), name16(MODEL))) + w3d(0x702, parts, True), True)

# The dolphin texture runs from the tail to the nose and around the body from the back over the belly to the back.
skin = bytearray()
for ty in range(64):
    for tx in range(64):
        u, v = (tx + 0.5) / 64, (ty + 0.5) / 64
        belly = smooth((0.5 - abs(v - 0.5) - 0.27 + 0.04 * math.sin(u * 9)) / 0.1)
        speck = 6 * paint_noise.at(tx / 3.0 + 40, ty / 3.0)
        r, g, bl = (lerp(a, b, belly) + speck for a, b in ((62, 216), (78, 222), (98, 228)))
        if math.hypot((u - 0.86) * 3, min(abs(v - 0.2), abs(v - 0.8))) < 0.03:
            r, g, bl = 14, 16, 20
        skin += bytes(int(clamp(c, 0, 255)) for c in (bl, g, r))
texture = bytes([0, 0, 2]) + bytes(9) + struct.pack('<HHBB', 64, 64, 24, 0) + bytes(skin)

# The archive of the map is a BIG: the magic, the size (little endian), the file count and the data start (big endian),
# then per file its offset, size and path, then the data.
archived = [(b'Art\\W3D\\SnowDolphin.w3d\0', model), (b'Art\\Textures\\SnowDolphin.tga\0', texture)]
start = 16 + sum(8 + len(path) for path, _ in archived)
table, body = b'', b''
for path, data in archived:
    table += struct.pack('>II', start + len(body), len(data)) + path
    body += data
open(os.path.join(out_dir, 'map.big'), 'wb').write(
    b'BIGF' + struct.pack('<I', start + len(body)) + struct.pack('>II', len(archived), start) + table + body)

# The map.ini of a map is read when the map loads. It may define objects that only this map has, and it must add their
# modules with AddModule. ALWAYS_VISIBLE keeps the dolphins drawn under the fog of war, which hides other objects.
MAP_INI = '''; FILE: Maps\\Arctic Frost\\map.ini, written by GenOnline/tools/genonline_arctic_frost.py

Object %s
  AddModule
    Draw = W3DModelDraw ModuleTag_01
      DefaultConditionState
        Model = SnowDolphin
        Animation = SnowDolphin.SnowDolphin
        AnimationMode = LOOP
        Flags = RANDOMSTART
      End
    End
  End
  EditorSorting = MISC_NATURAL
  KindOf = IMMOBILE NO_COLLIDE UNATTACKABLE ALWAYS_VISIBLE
End

Weather
  SnowEnabled = Yes
  SnowTexture = ExSnowFlake1.tga
  SnowBoxDimensions = 100
  SnowBoxDensity = 1
  SnowFrequencyScaleX = 0.0533
  SnowFrequencyScaleY = 0.0275
  SnowAmplitude = 4.0
  SnowVelocity = 3.0
  SnowPointSize = 0.16
  SnowMaxPointSize = 10.0
  SnowMinPointSize = 0.0
  SnowPointSprites = Yes
  SnowQuadSize = 0.5
End
''' % DOLPHINS
open(os.path.join(out_dir, 'map.ini'), 'w', newline='').write(MAP_INI.replace('\n', '\r\n'))


def crc(data):
    """Common/crc.h: shift left by one, add the byte and the bit shifted out."""
    c = 0
    for byte in data:
        c = (((c << 1) & 0xffffffff) + byte + (c >> 31)) & 0xffffffff
    return c


def quoted(path):
    """AsciiStringToQuotedPrintable of the lower case path."""
    return ''.join(ch if ch.isalnum() else '_%02X' % ord(ch) for ch in path.lower())


pos = lambda o: 'X:%.2f Y:%.2f Z:0.00' % (o['x'], o['y'])
entry = ['MapCache %s' % quoted(GAME_PATH),
         '  fileSize = %d' % len(map_bytes),
         '  fileCRC = %d' % crc(map_bytes),
         '  timestampLo = 0',
         '  timestampHi = 0',
         '  isOfficial = yes',
         '  isMultiplayer = yes',
         '  numPlayers = %d' % len(start_at),
         '  extentMin = X:0.00 Y:0.00 Z:0.00',
         '  extentMax = X:%.2f Y:%.2f Z:0.00' % (SX * CELL, SY * CELL),
         '  InitialCameraPosition = X:0.00 Y:0.00 Z:0.00']
entry += ['  Player_%d_Start = X:%.2f Y:%.2f Z:0.00' % (n, (x + HX) * CELL, (y + HY) * CELL) for n, (x, y) in sorted(start_at.items())]
entry += ['  techPosition = %s' % pos(o) for o in out_objs if o['t'].startswith('Tech')]
entry += ['  supplyPosition = %s' % pos(o) for o in out_objs if o['t'] in ('SupplyDock', 'SupplyPileSmall')]
entry.append('END')

# The map cache holds the entries of all maps in the data pack. Only the entry of this map is added or replaced.
cache_path = os.path.join(DATA, 'Maps', 'MapCache_GenOnline.ini')
if os.path.exists(cache_path):
    lines = open(cache_path, newline='').read().replace('\r\n', '\n').rstrip('\n').split('\n')
else:
    lines = [r'; FILE: Maps\MapCache_GenOnline.ini', '; Map cache entries of the maps in the Generals Online data pack']
kept = []
skip = False
for line in lines:
    if line.strip().lower() == entry[0].lower():
        skip = True
    if not skip:
        kept.append(line)
    elif line.strip() == 'END':
        skip = False
while kept and not kept[-1].strip():
    kept.pop()
open(cache_path, 'w', newline='').write('\r\n'.join(kept + [''] + entry) + '\r\n')
