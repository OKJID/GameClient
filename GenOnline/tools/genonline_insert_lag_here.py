r"""Builds the 12 player desert map Insert Lag Here for four teams of three.

Usage: genonline_insert_lag_here.py <Defcon6.map>

Defcon6.map is Maps\Defcon6\Defcon6.map from MapsZH.big. It only gives the object templates, the sides and the lighting.
Four winding rivers run from a lake in the middle to the map edges and cut the desert into four quarters, one per
team. A quarter is equal to the next after a quarter turn, so every team has the same ground, resources and distances,
but a quarter is not mirrored in itself. Each quarter has a low courtyard toward the lake, a mesa in the shape of an L
around it with the two flank bases, and a higher keep in the map corner with the third base. Both flank bases have a
ramp down to the outer ford of their river. Neighbours meet at three wide fords per river and on the island in the lake,
which holds the oil refinery. Players are numbered around the map, so players 1 to 3, 4 to 6, 7 to 9 and 10 to 12 share
a quarter. The tool writes
GenOnline/data/zerohour/Maps/Insert Lag Here/Insert Lag Here.map, its preview Insert Lag Here.tga and its own entry in
Maps/MapCache_GenOnline.ini.
"""
import math, os, random, struct, sys, zlib
from collections import Counter, deque
import genonline_map_file as mapread

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "zerohour")
NAME = "Insert Lag Here"
GAME_PATH = "Maps\\%s\\%s.map" % (NAME, NAME)

SIZE = 560          # playable cells, square
RADIUS = SIZE // 2
CELL = 10.0
SEED = 34
ROOT2 = math.sqrt(2)

# Terrain heights in height units of 0.625 world units.
FLOOR = 44          # courtyards and river banks
BED = 30            # river and lake bed
CROSSING = 42       # fords and the causeways to the island
ISLAND = 47
MESA = 108
KEEP = 160
RIM = 62            # height of the range around the map above the ground inside
PEAK = 250
DUNE = 2.5
WATER_Z = 24        # water level in world units, between the bed and the crossings

# A quarter is laid out in river coordinates: u is the distance from the river on its left, v from the river below it.
BEND = (28, 50, 230)    # sideways swing of a river, cells from the middle to its start, length of one full swing
RIVER = 7               # half width of a river
LAKE, ISLE = 48, 30     # radius of the lake and of its island
CAUSEWAY = 18           # half width of the causeway from each courtyard to the island
FORDS = (90, 150, 215)     # cells from the middle to the fords along a river
FORD = 20               # half width of a ford
VALLEY = 45             # from a river to the mesa cliff
COURT = 150             # the courtyard reaches this far from both rivers
KEEP_AT = 178           # the keep starts this far from both rivers
WALL = 2.2              # width of the mesa cliff
KEEP_WALL = 2.0
# Ramps: level, u and v of the middle, direction up, half width, cells from the middle to the foot and to the top.
RAMPS = [('mesa', 150, 150, 0.7071, 0.7071, 22, -18, 14), ('mesa', 150, 94, 1, 0, 20, -14, 14),
         ('mesa', 94, 150, 0, 1, 20, -14, 14), ('mesa', 215, 45, 0, 1, 18, -14, 14), ('mesa', 45, 215, 1, 0, 18, -14, 14),
         ('keep', 228, 178, 0, 1, 16, -11, 11), ('keep', 178, 228, 1, 0, 16, -11, 11),
         ('keep', 178, 178, 0.7071, 0.7071, 14, -12, 12)]
ROCKS = [(97, 97, 10, 60), (196, 150, 8, 36)]  # u, v, radius, height

START_RIGHT, START_CORNER, START_LEFT = (226, 116), (228, 228), (98, 228)
# Resources of one quarter: kind, u, v, angle in degrees.
RESOURCES = [('SupplyDock', 255, 126, 0), ('SupplyPileSmall', 260, 98, 0), ('SupplyPileSmall', 244, 152, 0),
             ('TechOilDerrick', 262, 66, 0), ('TechOilDerrick', 184, 66, 0),
             ('SupplyDock', 252, 250, 45), ('SupplyPileSmall', 258, 226, 0), ('SupplyPileSmall', 228, 258, 0),
             ('TechOilDerrick', 262, 198, 0), ('TechOilDerrick', 198, 262, 0),
             ('SupplyDock', 84, 256, 90), ('SupplyPileSmall', 64, 240, 0), ('SupplyPileSmall', 124, 258, 0),
             ('TechOilDerrick', 62, 190, 0), ('TechOilDerrick', 142, 222, 0),
             ('SupplyDock', 121, 26, 0), ('TechOilDerrick', 183, 26, 0), ('TechOilDerrick', 35, 120, 0),
             ('TechArtilleryPlatform', 25, 183, 0)]
# Roads as lines of points. Yards are dirt discs: u, v, radius.
ROADS = [[(8, 8), (34, 34), (62, 70), (80, 118), (118, 128), (137, 137), (160, 160)],
         [(160, 160), (186, 132), (208, 124), (226, 116)], [(160, 160), (150, 190), (120, 215), (98, 228)],
         [(118, 128), (126, 106), (138, 98), (164, 98), (192, 96), (226, 116)],
         [(80, 118), (94, 136), (98, 164), (104, 196), (98, 228)],
         [(226, 116), (217, 70), (215, 30), (215, 0)], [(0, 215), (16, 214), (27, 172), (25, 140), (18, 92), (0, 90)], [(0, 150), (25, 140)], [(16, 214), (34, 215), (66, 218), (98, 228)], [(160, 160), (228, 228)],
         [(90, 0), (92, 24), (80, 52), (62, 70)], [(150, 0), (150, 28), (141, 68), (138, 98)], [(226, 116), (232, 146), (228, 168), (228, 190), (228, 228)],
         [(98, 228), (140, 234), (168, 228), (190, 228), (228, 228)], [(226, 116), (255, 126)], [(228, 228), (252, 250)],
         [(98, 228), (84, 256)], [(92, 24), (121, 26)]]
YARDS = [(226, 116, 11), (228, 228, 11), (98, 228, 11), (255, 126, 8), (252, 250, 8), (84, 256, 8), (121, 26, 9)]
# AI approach paths toward a base, from the far end to the base.
PATHS = {START_RIGHT: {'CenterPath': [(70, 70), (140, 100), (190, 100)], 'Flank': [(215, 10), (215, 52), (220, 92)],
                       'BackdoorPath': [(100, 170), (172, 146), (204, 132)]},
         START_CORNER: {'CenterPath': [(150, 150), (172, 222), (205, 228)], 'Flank': [(190, 100), (228, 160), (228, 200)],
                        'BackdoorPath': [(100, 190), (160, 228), (200, 228)]},
         START_LEFT: {'CenterPath': [(70, 70), (100, 140), (100, 190)], 'Flank': [(30, 90), (92, 128), (110, 200)],
                      'BackdoorPath': [(190, 110), (165, 165), (130, 215)]}}
INNER, OUTER = 34, 64   # radius of the AI perimeters around a start in cells

if len(sys.argv) != 2:
    sys.exit(__doc__)
out_dir = os.path.join(DATA, 'Maps', NAME)
d, p, names = mapread.parse(sys.argv[1])
ids = {v: k for k, v in names.items()}
chunks = []
while p < len(d):
    cid, ver, size = struct.unpack_from('<iHi', d, p)
    chunks.append([names[cid], ver, d[p + 10:p + 10 + size]])
    p += 10 + size
chunk = {c[0]: c for c in chunks}
sb = mapread.R(chunk['HeightMapData'][2]).u('<iii')[2]
W = H = SIZE + 2 * sb
npw = SIZE * CELL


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


edge_noise, dune_noise, rock_noise, paint_noise, peak_noise = (Noise(SEED + k) for k in range(5))


def turning(noise, x, y, scale, octaves=2):
    """Noise that is equal after a quarter turn of the map."""
    total = 0.0
    for _ in range(4):
        total += noise.fbm(x / scale, y / scale, octaves)
        x, y = -y, x
    return total / 2


def soft_min(a, b, k):
    """The smaller of both with a round corner of size k."""
    t = clamp(0.5 + 0.5 * (b - a) / k)
    return lerp(b, a, t) - k * t * (1 - t)


def bend(t):
    """Sideways offset of a river at t cells from the middle."""
    return BEND[0] * math.sin(2 * math.pi * (t - BEND[1]) / BEND[2]) * smooth((t - BEND[1]) / 30)


def fade(t):
    """The ground follows the swing of a river only near it."""
    return 1 - smooth((t - 60) / 80)


def river_coords(x, y):
    return x + bend(y) * fade(x), y - bend(x) * fade(y)


def quarter_coords(x, y):
    """River coordinates of a position in the quarter that holds it."""
    u, v = river_coords(x, y)
    if v < 0:
        u, v = river_coords(-y, x)
    elif u < 0:
        u, v = river_coords(y, -x)
    return max(u, 0.0), max(v, 0.0)


def map_coords(u, v):
    """Position in cells from the middle for river coordinates of the first quarter."""
    x, y = u, v
    for _ in range(40):
        x, y = u - bend(y) * fade(x), v + bend(x) * fade(y)
    return x, y


def segment_distance(x, y, a, b):
    ax, ay = a
    bx, by = b
    dx, dy = bx - ax, by - ay
    t = clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy))
    return math.hypot(x - ax - t * dx, y - ay - t * dy)


class Spot:
    """Where a point lies. Points that a quarter turn maps onto each other share one spot."""

    def __init__(self, x, y):
        self.x, self.y = x, y
        self.dist = math.hypot(x, y)
        self.u, self.v = u, v = quarter_coords(x, y)
        self.along, self.river = max(u, v), min(u, v)
        self.lake = LAKE + 3.0 * turning(edge_noise, x, y, 9) - self.dist    # cells inside the lake shore
        self.isle = ISLE + 2.0 * turning(edge_noise, x + 70, y, 8) - self.dist
        self.causeway = CAUSEWAY - abs(abs(x) - abs(y)) / ROOT2
        self.ford = FORD - min(abs(self.along - f) for f in FORDS)
        # Cells inside the mesa and inside the keep, negative outside.
        wobble = 7.0 * turning(edge_noise, x, y, 45, 1) + 1.5 * turning(edge_noise, x, y, 10)
        self.mesa = soft_min(self.river - VALLEY, -soft_min(-u, -v, 20) - COURT, 7) + wobble
        self.keep = soft_min(u - KEEP_AT, v - KEEP_AT, 8) + 1.2 * turning(edge_noise, x + 30, y, 9)
        # Ramps near this point: level, cells beside the ramp, position from 0 at the foot to 1 at the top.
        self.ramps = []
        for level, cu, cv, du, dv, half, foot, top in RAMPS:
            t = (u - cu) * du + (v - cv) * dv
            beside = max(0.0, abs((u - cu) * dv - (v - cv) * du) - half)
            if beside < 6 and foot - 4 < t < top + 2:
                self.ramps.append((level, beside, (t - foot) / (top - foot)))
        self.ramp = min([r[1] for r in self.ramps], default=99.0)
        # Cells inside a rock, negative outside.
        self.rock, self.rock_height = max((r - math.hypot(u - ru, v - rv), h) for ru, rv, r, h in ROCKS)
        self.rock -= 2.5 * turning(rock_noise, x, y, 6)
        self.out = max(abs(x), abs(y)) - RADIUS
        self.paint = None


spots = {}


def spot(x, y):
    while not (x > 0 and y >= 0) and (x or y):
        x, y = y, -x
    if (x, y) not in spots:
        spots[x, y] = Spot(x, y)
    return spots[x, y]


def mix(t):
    """Ramp profile with rounded ends."""
    return 0.35 * smooth(t) + 0.65 * clamp(t)


def ground(s):
    """Height of a cell corner in height units."""
    dry = min(s.river - RIVER, -s.lake)    # cells from the water
    low = FLOOR + DUNE * turning(dune_noise, s.x, s.y, 16) * smooth(dry / 15)
    water = max(smooth((RIVER + 3 - s.river) / 5), smooth((s.lake + 2) / 5)) * (1 - smooth((s.isle + 3) / 5))
    crossing = max(smooth((s.ford + 3) / 5), smooth((s.causeway + 3) / 5) if s.dist < LAKE + 12 else 0.0)
    low = lerp(low, lerp(BED, CROSSING, crossing), water)
    low = lerp(low, ISLAND, smooth(s.isle / 5))
    top = MESA + 1.5 * turning(dune_noise, s.x + 300, s.y, 12)
    h = lerp(low, top, smooth(s.mesa / WALL))
    for level, beside, t in s.ramps:
        if level == 'mesa':
            h = lerp(lerp(low, top, mix(t)), h, smooth(beside / 3))
    high = KEEP + 1.5 * turning(dune_noise, s.x + 300, s.y, 12)
    h = lerp(h, high, smooth(s.keep / KEEP_WALL))
    for level, beside, t in s.ramps:
        if level == 'keep':
            h = lerp(lerp(top, high, mix(t)), h, smooth(beside / 3))
    crag = turning(rock_noise, s.x + 200, s.y, 5)
    h += (s.rock_height + 9 * crag) * smooth(s.rock / WALL)
    if s.out > 0:
        ridge = 16 + 22 * turning(peak_noise, s.x, s.y, 14, 3)
        h += RIM * smooth((s.out - 1.5) / 5) + ridge * smooth((s.out - 6) / 12)
    return min(h, PEAK)


heights = bytearray(int(round(clamp(ground(spot(i - sb - RADIUS, j - sb - RADIUS)), 0, 255)))
                    for j in range(H) for i in range(W))
cells = [spot(k % W - sb - RADIUS + 0.5, k // W - sb - RADIUS + 0.5) for k in range(W * H)]


def corners(i, j):
    i, j = min(i, W - 2), min(j, H - 2)
    return heights[j * W + i], heights[j * W + i + 1], heights[(j + 1) * W + i], heights[(j + 1) * W + i + 1]


CLIFF_STEP = 15.68  # PATHFIND_CLIFF_SLOPE_LIMIT_F of 9.8 world units
steep = [max(c) - min(c) for c in (corners(k % W, k // W) for k in range(W * H))]
# The engine closes a cell for ground units when any of its corners is under water.
wet = [min(corners(k % W, k // W)) * 0.625 < WATER_Z for k in range(W * H)]
# The engine reads these bits as impassable cells and refuses landings, parachute targets and buildings there.
blocked = [s.out > 0 or g > CLIFF_STEP or s.rock > 1 for s, g in zip(cells, steep)]


def playable(k):
    return sb <= k % W < sb + SIZE and sb <= k // W < sb + SIZE


def flood(seed, closed):
    """Cells that a ground unit reaches from the seed cell."""
    seen = bytearray(W * H)
    seen[seed] = 1
    queue = deque([seed])
    while queue:
        k = queue.popleft()
        for n in (k - 1, k + 1, k - W, k + W):
            if not seen[n] and playable(n) and not closed[n]:
                seen[n] = 1
                queue.append(n)
    return seen


def cell_index(x, y):
    """Index of the cell at a position in cells from the middle."""
    return (int(math.floor(y + RADIUS)) + sb) * W + int(math.floor(x + RADIUS)) + sb


def quarter_cell(u, v):
    return cell_index(*map_coords(u, v))


closed = [b or w for b, w in zip(blocked, wet)]
reach = flood(quarter_cell(*START_CORNER), closed)
# Flat ground that no ramp leads to is closed, so that nothing lands on a ledge without a way down.
stray = [k for k in range(W * H) if playable(k) and not closed[k] and not reach[k]]
assert len(stray) < 600, len(stray)
for k in stray:
    blocked[k] = closed[k] = True
# Without the ramps the keep and the mesa are cut off, so the cliffs have no gap.
shut = [c or s.ramp < 5 for c, s in zip(closed, cells)]
sealed = flood(quarter_cell(*START_CORNER), shut)
assert not sealed[quarter_cell(*START_RIGHT)] and not sealed[quarter_cell(*START_LEFT)]
sealed = flood(quarter_cell(*START_RIGHT), shut)
assert sealed[quarter_cell(*START_LEFT)] and not sealed[quarter_cell(90, 60)] and not sealed[quarter_cell(215, 25)]
# Without the fords and the causeways no quarter reaches another one or the island.
shut = [c or s.river < RIVER + 4 or s.dist < LAKE + 6 for c, s in zip(closed, cells)]
sealed = flood(quarter_cell(90, 60), shut)
assert sum(sealed[cell_index(*q)] for q in ((90, 60), (-60, 90), (-90, -60), (60, -90), (0, 0))) == 1

# Texture classes from the lowest to the highest blend layer: name, texture cells per side.
CLASSES = [('SandLargeType3', 12), ('SandLargeType3Rocky1', 12), ('SandMediumType5', 8), ('SandType3wavy', 4),
           ('SandMediumType7Grassy', 8), ('SandType3wet', 4), ('DirtMediumType12', 8), ('ConcreteType1', 4),
           ('CliffMediumType20', 8), ('CliffLargeType10', 8)]
SAND, STONY, CRACKED, WAVY, SCRUB, WET, DIRT, CONCRETE, SLOPE, CLIFF = range(len(CLASSES))
SOFT = (STONY, CRACKED, WAVY, SCRUB, WET, SLOPE)  # these give way to sand where three classes meet
classes = []
for name, side in CLASSES:
    wd = side // 2
    classes.append((classes[-1][0] + classes[-1][1] if classes else 0, wd * wd, wd, 0, name))
num_bitmap = classes[-1][0] + classes[-1][1]


def tile_for_class(c, x, y):
    first, num, wd = classes[c][:3]
    return ((first + ((y // 2) % wd) * wd + (x // 2) % wd) << 2) | ((x & 1) + 2 * (y & 1))


def paint(k):
    """Texture class of a cell before smoothing. Cells that a quarter turn maps onto each other share one class."""
    s = cells[k]
    if s.paint is None:
        s.paint = paint_spot(s, k % W, k // W)
    return s.paint


def paint_spot(s, i, j):
    u, v = s.u, s.v
    rough = turning(paint_noise, s.x, s.y, 11, 3)
    fine = turning(paint_noise, s.x + 200, s.y, 4)
    near = max(steep[min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))] for di in (-1, 0, 1) for dj in (-1, 0, 1))
    if near > CLIFF_STEP - 1.5:
        return CLIFF
    if s.out > 0 or s.rock > 0:
        return SLOPE if near > 6 + 3 * rough or rough > 0.1 else STONY
    if s.dist < 8.5 + fine:
        return CONCRETE
    if s.isle > 13 + 2 * rough:
        return DIRT
    width = 2.2 + 1.3 * fine + 0.9 * rough
    road = any(segment_distance(u, v, p, q) < width for road in ROADS for p, q in zip(road, road[1:]))
    shore = min(s.river - RIVER, -s.lake) if s.isle < 0 else s.isle
    if shore < 2.5:
        return DIRT if road or s.causeway > 1 and s.dist < LAKE + 8 or s.ford > 1 and s.isle < 0 else WET
    if road or any(math.hypot(u - x, v - y) < r * (1 + 0.3 * rough) + fine for x, y, r in YARDS):
        return DIRT
    if s.ramp < 1 and any(-0.15 < t < 1.15 for level, beside, t in s.ramps):
        return DIRT
    if shore < 9 + 4 * rough:
        return SCRUB
    if near > 10 or -2.5 - 2 * fine < s.mesa < WALL + 2.5 + 2.5 * rough or -2.5 < s.keep < KEEP_WALL + 2.5 + 2 * rough:
        return SLOPE
    if s.keep > 0:
        return CRACKED if rough > -0.1 else STONY if rough < -0.5 else SAND
    if s.mesa > 0:
        return STONY if s.mesa < 7 + 4 * fine or rough < -0.42 else CRACKED if rough > 0.3 else SAND
    if s.mesa > -5 - 3 * fine or s.rock > -5:
        return STONY
    return WAVY if turning(dune_noise, s.x, s.y, 16) > 0.12 else STONY if rough < -0.45 else SAND


nclass = [paint(k) for k in range(W * H)]
AROUND = [(di, dj) for dj in (-1, 0, 1) for di in (-1, 0, 1) if di or dj]


def cls(i, j):
    return nclass[min(H - 1, max(0, j)) * W + min(W - 1, max(0, i))]


def near_classes(i, j, reach=1):
    return {cls(i + di, j + dj) for di in range(-reach, reach + 1) for dj in range(-reach, reach + 1)}


def despeckle():
    """Each cell takes the most common class around it when almost no neighbour shares its own."""
    old = list(nclass)
    for j in range(H):
        for i in range(W):
            mine = old[j * W + i]
            around = [old[min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))] for di, dj in AROUND]
            if around.count(mine) < 3:
                nclass[j * W + i] = Counter(around).most_common(1)[0][0]


def replace(i, j, give, take):
    changed = []
    for dj in (-1, 0, 1):
        for di in (-1, 0, 1):
            k = min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))
            if nclass[k] == give:
                nclass[k] = take
                changed.append(k)
    return changed


def separate(todo):
    """Changes cells until no cell borders two higher classes. The engine draws a second blend in a cell for only a few
    hundred cells per frame and leaves the edges of all others hard."""
    changed = []
    for k in todo:
        i, j = k % W, k // W
        near = near_classes(i, j)
        if len(near) < 3 or sum(c > nclass[k] for c in near) < 2:
            continue
        soft = [c for c in SOFT if c in near]
        give, take = (soft[0], SAND) if soft else (CONCRETE, DIRT) if CONCRETE in near and CLIFF not in near else (DIRT, SAND)
        changed += replace(i, j, give, take)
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


def fill(todo, grow):
    """Removes borders that no single blend can draw. Classes below cliffs shrink instead of growing once grow is off, so
    that the work always ends."""
    changed = []
    for k in todo:
        i, j = k % W, k // W
        mine = nclass[k]
        for c in sorted(near_classes(i, j), reverse=True):
            if c > mine and closes(i, j, c):
                if grow or c == CLIFF:
                    nclass[k] = c
                    changed.append(k)
                else:
                    changed += replace(i, j, c, DIRT if c == CONCRETE else SAND)
                break
    return changed


despeckle()
todo = range(W * H)
rounds = 0
while todo:
    changed = separate(todo) + fill(todo, rounds < 8)
    # Only the cells around a change can need more work.
    todo = sorted({min(H - 1, max(0, k // W + dj)) * W + min(W - 1, max(0, k % W + di))
                   for k in changed for di in (-2, -1, 0, 1, 2) for dj in (-2, -1, 0, 1, 2)})
    rounds += 1
    assert rounds < 500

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


def prop(o, key, value=None):
    for e in o['p']:
        if names[e[0]] == key:
            if value is not None:
                e[2] = value
            return e[2]
    return None


template = {}
for o in read_objects(chunk['ObjectsList'][2]):
    template.setdefault(o['t'], o)
waypoint = next(o for o in read_objects(chunk['ObjectsList'][2]) if prop(o, 'waypointPathLabel1'))
out_objs = []
counter = Counter()


def emit(proto, kind, x, y, angle=0.0, z=0.0):
    """Places an object at a position in cells from the middle."""
    o = dict(proto, p=[list(e) for e in proto['p']], t=kind, x=(x + RADIUS) * CELL, y=(y + RADIUS) * CELL, z=z,
             a=math.radians(angle))
    if kind != '*Waypoints/Waypoint':
        counter[kind] += 1
        prop(o, 'uniqueID', '%s %d' % (kind, counter[kind]))
    out_objs.append(o)
    return o


def turned(u, v, angle, quarter):
    """A position in river coordinates and a direction of the first quarter, copied to one of the four quarters."""
    x, y = map_coords(u, v)
    for _ in range(quarter):
        x, y, angle = -y, x, angle + 90
    return x, y, angle


SUPPLY = ('SupplyDock', 'SupplyPileSmall')
TECH = ('TechOilDerrick', 'TechOilRefinery', 'TechArtilleryPlatform')
emit(template['TechOilDerrick'], 'TechOilRefinery', 0, 0)
PILES = [(0, 0, 0), (4.6, 1.4, 70), (1.2, -4.8, 200)]  # a small supply pile stands for a cluster: offsets and angles
for kind, u, v, angle in RESOURCES:
    for du, dv, turn in PILES if kind == 'SupplyPileSmall' else PILES[:1]:
        for quarter in range(4):
            emit(template['SupplyDock' if kind in SUPPLY else 'TechOilDerrick'], kind,
                 *turned(u + du, v + dv, angle + turn, quarter))
marks = [(u, v) for kind, u, v, angle in RESOURCES]

# Decoration. It is neutral, not selectable and not a target, so it never matters to a match.
rng = random.Random(SEED)
plain = template['TreePine']
PALMS = ['TreePalm1', 'TreePalm2', 'TreePalm03', 'TreePalm04', 'TreePalm1short', 'TreePalm2short']
SHRUBS = ['DesertShrub01', 'DesertShrub02', 'DesertShrub03', 'DesertShrub04', 'DesertShrub05', 'DesertShrub06',
          'DesertShrub07', 'DesertShrub08', 'DesertShrub10', 'DesertShrub11', 'DesertShrub12', 'DesertShrub13']
STONES = ['Rocks1Brown', 'Rocks2Brown', 'Rocks3Brown', 'RockClusterMedium01', 'RockClusterSmall01', 'Boulders']


class Spacing:
    """Keeps props apart."""

    def __init__(self):
        self.grid = {}

    def free(self, x, y, gap):
        ci, cj = int(x // 8), int(y // 8)
        return all(math.hypot(x - a, y - b) >= gap for di in (-1, 0, 1) for dj in (-1, 0, 1)
                   for a, b in self.grid.get((ci + di, cj + dj), ()))

    def add(self, x, y):
        self.grid.setdefault((int(x // 8), int(y // 8)), []).append((x, y))


# One quarter is decorated and copied, so every team sees the same props.
props, taken = [], Spacing()
budget = Counter()
for _ in range(60000):
    u, v = rng.uniform(0, RADIUS - 1.5), rng.uniform(0, RADIUS - 1.5)
    x, y = map_coords(u, v)
    s = spot(x, y)
    k = cell_index(x, y)
    if closed[k] or steep[k] > 9 or nclass[k] in (DIRT, CONCRETE, CLIFF) or s.ramp < 4:
        continue
    if min(math.hypot(u - a, v - b) for a, b in marks) < 10 or min(math.hypot(u - a, v - b) for a, b in PATHS) < 44:
        continue
    grove = turning(paint_noise, x + 500, y, 13)
    shore = min(s.river - RIVER, -s.lake) if s.isle < 0 else s.isle
    group, kinds, gap, limit = None, None, 3.0, 0
    if shore < 9:
        if grove > -0.3:
            group, kinds, gap, limit = 'palm', PALMS * 2 + SHRUBS[:3], 2.7, 170
    elif -5 < s.mesa < -1 or -5 < s.rock < -1 or 1 < s.keep < 5:
        if grove > -0.2:
            group, kinds, gap, limit = 'stone', STONES + SHRUBS[:4], 4.2, 110
    elif s.mesa > 0:
        if (s.mesa < 10 or -9 < s.keep < 0) and grove > 0.0:
            group, kinds, gap, limit = 'rim', SHRUBS + STONES[:2], 5.0, 80
    elif grove > 0.2:
        group, kinds, gap, limit = 'dune', SHRUBS, 4.6, 130
    if kinds and budget[group] < limit and taken.free(u, v, gap):
        taken.add(u, v)
        budget[group] += 1
        kind = rng.choice(kinds)
        props.append((kind, u, v, rng.uniform(-180, 180), -3.0 if kind in STONES else 0.0))
for kind, u, v, angle, z in props:
    for quarter in range(4):
        emit(plain, kind, *turned(u, v, angle, quarter), z)
emit(plain, 'Amb_DesertNatureWindThinLoop', 0, 0)
for quarter in range(4):
    emit(plain, 'Amb_DesertNatureWindTreesLoop', *turned(FORDS[0], 12, 0, quarter))

# Starts go around the map: right flank, corner, left flank for each team. Every base gets the three approach paths
# of the AI.
bases = [(start, quarter) for quarter in range(4) for start in (START_RIGHT, START_CORNER, START_LEFT)]
next_id = 1
new_links, new_polys, starts = [], [], []


def add_waypoint(x, y, name, label=''):
    global next_id
    w = emit(waypoint, '*Waypoints/Waypoint', x, y)
    prop(w, 'waypointID', next_id)
    prop(w, 'waypointName', name)
    prop(w, 'uniqueID', name)
    labelled = [e for e in w['p'] if names[e[0]] == 'waypointPathLabel1']
    labelled[0][2] = label
    next_id += 1
    return w


for n, (start, quarter) in enumerate(bases, 1):
    sx, sy, _ = turned(start[0], start[1], 0, quarter)
    starts.append(add_waypoint(sx, sy, 'Player_%d_Start' % n))
    for label, points in PATHS[start].items():
        for step, (u, v) in enumerate(points):
            x, y, _ = turned(u, v, 0, quarter)
            add_waypoint(x, y, 'Waypoint %d' % next_id, label + str(n))
            if step:
                new_links.append((next_id - 2, next_id - 1))
    for label, radius in (('InnerPerimeter', INNER), ('OuterPerimeter', OUTER)):
        ring = []
        for corner in range(8):
            t = math.radians(22.5 + 45 * corner)
            x = clamp((sx + radius * math.cos(t) + RADIUS) * CELL, 20, npw - 20)
            y = clamp((sy + radius * math.sin(t) + RADIUS) * CELL, 20, npw - 20)
            ring.append((int(round(x)), int(round(y)), 0))
        new_polys.append((label + str(n), '', 0, 0, 0, ring))

# One water area covers the map. Only the river beds and the lake bed lie below it.
edge = int(npw + sb * CELL)
new_polys.append(('Rivers', '', 1, 0, 0, [(-int(sb * CELL), -int(sb * CELL), WATER_Z), (edge, -int(sb * CELL), WATER_Z),
                                          (edge, edge, WATER_Z), (-int(sb * CELL), edge, WATER_Z)]))

# Every start, resource and waypoint lies on ground that all players reach.
reach = flood(quarter_cell(*START_CORNER), closed)
for o in out_objs:
    if o['t'] in SUPPLY + TECH + ('*Waypoints/Waypoint',):
        k = (int(o['y'] / CELL) + sb) * W + int(o['x'] / CELL) + sb
        assert reach[k] and -RADIUS + 6 < o['x'] / CELL - RADIUS < RADIUS - 6 and -RADIUS + 6 < o['y'] / CELL - RADIUS < RADIUS - 6, \
            (o['t'], o['x'], o['y'], prop(o, 'waypointName'))
assert not any(playable(k) and not closed[k] and not reach[k] for k in range(W * H))


def astr(s):
    b = s.encode('latin1')
    return struct.pack('<H', len(b)) + b


def wchunk(name, ver, data):
    return struct.pack('<iHi', ids[name], ver, len(data)) + data


AFTERNOON = 2  # time of day with white sun light, the morning light of Defcon6 turns the sand red
hm_out = struct.pack('<iiiiiii', W, H, sb, 1, SIZE, SIZE, W * H) + bytes(heights)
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

# WorldInfo drops the Defcon6 name lookup so the map shows its file name.
wi = mapread.R(chunk['WorldInfo'][2])
wi_items = []
for _ in range(wi.u('<H')):
    kt = wi.u('<i')
    v = wi.u('<i') if kt & 0xFF == 1 else wi.astr()
    if names[kt >> 8] != 'mapName':
        wi_items.append((kt, v))
wi_out = struct.pack('<H', len(wi_items)) + b''.join(struct.pack('<i', kt) + (struct.pack('<i', v) if kt & 0xFF == 1 else astr(v)) for kt, v in wi_items)

body = b''
for name, ver, data in chunks:
    if name == 'HeightMapData': body += wchunk(name, ver, hm_out)
    elif name == 'BlendTileData': body += wchunk(name, 8, bt_out)
    elif name == 'WorldInfo': body += wchunk(name, ver, wi_out)
    elif name == 'ObjectsList': body += wchunk(name, ver, obj_out)
    elif name == 'PolygonTriggers': body += wchunk(name, ver, poly_out)
    elif name == 'GlobalLighting': body += wchunk(name, ver, struct.pack('<i', AFTERNOON) + data[4:])
    elif name == 'WaypointsList': body += wchunk(name, ver, struct.pack('<i', len(new_links)) + b''.join(struct.pack('<ii', *l) for l in new_links))
    else: body += wchunk(name, ver, data)

table = struct.pack('<i', len(names)) + b''.join(struct.pack('<B', len(v)) + v.encode() + struct.pack('<i', k) for k, v in names.items())
os.makedirs(out_dir, exist_ok=True)
unpacked = b'CkMp' + table + body
# The engine unpacks a ZL9 file on load and the smaller file transfers faster between players.
map_bytes = b'ZL9\0' + struct.pack('<I', len(unpacked)) + zlib.compress(unpacked, 9)
open(os.path.join(out_dir, NAME + '.map'), 'wb').write(map_bytes)

trees = sum(o['t'].startswith(('Tree', 'DesertShrub')) for o in out_objs)
assert trees < 3000, trees  # the engine draws 4000 trees at most
print('size', W, H, 'rounds', rounds, 'objects', len(out_objs), 'blend infos', len(blendinfo) - 1, 'links', len(new_links), 'polygons', len(new_polys))
print('trees', trees, 'other', len(out_objs) - trees, 'blocked', sum(blocked), 'closed ledges', len(stray), dict(budget))
print('resources', dict(Counter(o['t'] for o in out_objs if o['t'] in SUPPLY + TECH)))

CLASS_COLOUR = [(214, 178, 120), (206, 176, 128), (222, 196, 140), (196, 158, 100), (170, 160, 96), (140, 112, 70),
                (176, 136, 84), (150, 150, 146), (168, 136, 100), (150, 122, 90)]


def preview_colour(x, y):
    k = y * W + x
    if wet[k] and not blocked[k]:
        return 62, 118, 132
    slope = heights[k] - heights[y * W + min(W - 1, x + 1)] + heights[k] - heights[min(H - 1, y + 1) * W + x]
    shade = max(0.55, min(1.3, 1.0 + 0.04 * slope + (heights[k] - 70) / 400))
    return tuple(min(255, int(v * shade)) for v in CLASS_COLOUR[nclass[k]])


pixels = bytearray()
for ty in range(128):
    for tx in range(128):
        r, g, bl = preview_colour(sb + int((tx + 0.5) * SIZE / 128), sb + int((ty + 0.5) * SIZE / 128))
        pixels += bytes((bl, g, r, 255))
# The footer makes this a TGA 2 file, which the map transfer needs.
tga = bytes([0, 0, 2]) + bytes(9) + struct.pack('<HHBB', 128, 128, 32, 0) + pixels + bytes(8) + b'TRUEVISION-XFILE.\0'
open(os.path.join(out_dir, NAME + '.tga'), 'wb').write(tga)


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
         '  numPlayers = %d' % len(bases),
         '  extentMin = X:0.00 Y:0.00 Z:0.00',
         '  extentMax = X:%.2f Y:%.2f Z:0.00' % (npw, npw),
         '  InitialCameraPosition = X:0.00 Y:0.00 Z:0.00']
entry += ['  Player_%d_Start = %s' % (n, pos(o)) for n, o in enumerate(starts, 1)]
entry += ['  techPosition = %s' % pos(o) for o in out_objs if o['t'] in TECH]
entry += ['  supplyPosition = %s' % pos(o) for o in out_objs if o['t'] in SUPPLY]
entry.append('END')

# The cache file is shared by all maps of the data pack, so only the entry of this map is replaced.
cache_path = os.path.join(DATA, 'Maps', 'MapCache_GenOnline.ini')
if os.path.exists(cache_path):
    lines = open(cache_path, newline='').read().split('\r\n')
else:
    lines = [r'; FILE: Maps\MapCache_GenOnline.ini', '; Map cache entries of the maps in the Generals Online data pack', '']
while lines and not lines[-1]:
    lines.pop()
if entry[0] in lines:
    first = lines.index(entry[0])
    lines[first:lines.index('END', first) + 1] = entry
else:
    lines += ['', *entry]
open(cache_path, 'w', newline='').write('\r\n'.join(lines) + '\r\n')
