r"""Builds the 12 player map Defcon 12 v3 from the retail Zero Hour map Defcon6.

Usage: genonline_defcon12.py <Defcon6.map>

Defcon6.map is Maps\Defcon6\Defcon6.map from MapsZH.big. One base of Defcon6 gives the starts, resources, AI paths and AI
perimeters, which are copied to 12 bases around a round play area. The terrain is built from 12 equal plateaus with a
canyon between each two neighbours, so every base has the same ground, resources and distance to the middle. A river
surrounds the round play area, because water also stops the units that climb cliffs, and the ground beyond it is an
impassable mountain range. The polygon trigger PlayableArea makes the engine close the ground outside
the circle and keep aircraft inside it. The tool writes
GenOnline/data/zerohour/Maps/Defcon 12 v3/Defcon 12 v3.map, its preview Defcon 12 v3.tga and its own entry in Maps/MapCache_GenOnline.ini.
"""
import math, os, random, struct, sys, zlib
from collections import Counter
import genonline_map_file as mapread

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "zerohour")
NAME = 'Defcon 12 v3'
GAME_PATH = 'Maps\\%s\\%s.map' % (NAME, NAME)

SIZE = 620          # playable cells, square
A0 = -5.0           # source wedge [A0, A0 + 60) holds Player_1_Start (34 degrees) and the supply cluster at 355 degrees
CENTER_R = 0.42     # normalized radius of the shared middle bowl
EDGE_R = 1.0        # playable circle, outside are impassable mountains
BORDER = 4          # layout cells from the playable circle to the border that the engine closes for ground units and aircraft
OBJ_R = 0.95        # outermost radius for resources
CELL = 10.0
BASES = 12
RADIUS = 270        # playable circle in layout cells, the unit of all measures of the layout below
SCALE = SIZE / 2 / RADIUS  # map cells per layout cell

# Terrain heights in height units of 0.625 world units.
PLATEAU = 150
RING = 70           # road around the middle and canyon mouths
BOWL = 20           # middle
CANYON_END = 84     # closed outer end of a canyon
BASIN = 172         # missile site in each map corner
MOAT = 10           # depth of the river bed around the play area
MOAT_WIDTH = 6      # cells
WATER = 4           # water level below the plateaus
PEAK = 252

BASE_A = (34 - A0) / 2          # middle of base 0 in degrees
CANYON_A = BASE_A - 15          # middle of the canyon before base 0
CANYON_TIP = 260    # cells from the middle to the closed end of a canyon
CANYON_WIDTH = [(100, 34), (113, 29), (130, 18), (150, 12), (175, 10), (195, 10), (212, 14), (226, 16), (238, 14)]  # cells from the middle, half width of the canyon floor in cells
RAMP_T = 221        # cells from the middle to the two side ramps of a canyon
RAMP_HALF = 10      # half width of a side ramp in cells
FRONT = 126         # cells from the middle to the cliff at the front of a base
FRONT_RAMP = (119, 150)  # cells from the middle to the foot and the top of the front ramp of a base
FRONT_RAMP_HALF = (14, 27)  # half width of the front ramp at its foot and its top in cells
RAMP_S = (6, 21)    # cells from the canyon middle to the foot and the top of a side ramp
WALL = 3.6          # width of a canyon wall in cells
SITE = 222          # cells from the middle to a missile site along both axes
SEED = 12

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

sw, sh, sb = mapread.R(chunk['HeightMapData'][2]).u('<iii')
spw, sph = (sw - 2 * sb) * CELL, (sh - 2 * sb) * CELL
scx, scy = spw / 2, sph / 2
W = H = SIZE + 2 * sb
npw = SIZE * CELL
ncx = ncy = npw / 2


def src_polar(x, y):
    u, v = (x - scx) / scx, (y - scy) / scy
    return math.hypot(u, v), math.degrees(math.atan2(v, u)) % 360


def new_xy(r, a):
    return ncx + r * math.cos(math.radians(a)) * ncx, ncy + r * math.sin(math.radians(a)) * ncy


def src_xy(r, a):
    return scx + r * math.cos(math.radians(a)) * scx, scy + r * math.sin(math.radians(a)) * scy


def to_new(x, y, k):
    """Source world position inside the base wedge to the copy for base k, with the local turn in degrees."""
    r, a = src_polar(x, y)
    rel = (a - A0 + 180) % 360 - 180
    an = 30 * k + rel / 2
    nx, ny = new_xy(r, an)
    return nx, ny, an - a


def clamp(v, lo=0.0, hi=1.0):
    return lo if v < lo else hi if v > hi else v


def smooth(v):
    v = clamp(v)
    return v * v * (3 - 2 * v)


def lerp(a, b, t):
    return a + (b - a) * t


def curve(points, x):
    if x <= points[0][0]:
        return points[0][1]
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        if x <= x1:
            return lerp(y0, y1, smooth((x - x0) / (x1 - x0)))
    return points[-1][1]


def canyon_width(t):
    if t <= 238:
        return curve(CANYON_WIDTH, t)
    u = (t - 238) / (CANYON_TIP - 238)
    return 14 * math.sqrt(1 - u * u) if u < 1 else -(t - CANYON_TIP)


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


edge_noise, rim_noise, peak_noise, paint_noise, wood_noise = (Noise(SEED + k) for k in range(5))


class Place:
    """Where a cell corner lies: cells from the middle, and its position in the local frame of the nearest canyon."""

    def __init__(self, i, j):
        self.x, self.y = (i - sb) / SCALE - RADIUS, (j - sb) / SCALE - RADIUS
        self.dist = math.hypot(self.x, self.y)
        a = math.degrees(math.atan2(self.y, self.x))
        self.turn = turn = (a - CANYON_A + 15) % 30 - 15
        self.s, self.t = self.dist * math.sin(math.radians(turn)), self.dist * math.cos(math.radians(turn))
        # Cells along and across the line from the middle to the nearest base.
        base = math.radians((a - BASE_A + 15) % 30 - 15)
        self.u, self.v = self.dist * math.cos(base), self.dist * math.sin(base)
        # Cells outside the canyon floor, negative inside. The noise is equal in all canyons.
        wobble = 2.2 * edge_noise.fbm(self.s / 9, self.t / 9, 2) * smooth((20 - abs(self.s) + canyon_width(self.t)) / 10)
        self.wall = abs(self.s) + wobble - canyon_width(self.t)
        # Zero on the side ramps of a canyon, growing to the sides of a ramp.
        self.ramp = max(0.0, abs(self.t - RAMP_T) - RAMP_HALF) if RAMP_S[0] - 2 < abs(self.s) < RAMP_S[1] + 2 else 99.0
        # Cells outside the playable circle. The noise is equal for all bases.
        self.out = self.dist - RADIUS + 1.6 * edge_noise.fbm(abs(turn) * 1.1 + 50, 3.3, 2)
        self.site = math.hypot(abs(self.x) - SITE, abs(self.y) - SITE)
        # Cells from the road that leaves a missile site through the map corner.
        ux, uy = abs(self.x) - SITE, abs(self.y) - SITE
        bend = 7 * math.sin((ux + uy) / 17)
        self.road = abs(ux - uy + bend) / 1.414 if ux + uy > 0 else 99.0


def ground(p):
    """Height of a cell corner in height units. Cliffs keep their width in map cells at every map size, so they stay steep."""
    # The front of a base is a cliff with one ramp in its middle.
    climb = (p.u - FRONT_RAMP[0]) / (FRONT_RAMP[1] - FRONT_RAMP[0])
    ramp = lerp(RING, PLATEAU, 0.35 * smooth(climb) + 0.65 * clamp(climb))
    half = lerp(FRONT_RAMP_HALF[0], FRONT_RAMP_HALF[1], clamp(climb))
    front = lerp(ramp, lerp(RING, PLATEAU, smooth((p.dist - FRONT) * SCALE / 4)), smooth((abs(p.v) - half) / 6))
    low = lerp(BOWL, RING, smooth((p.dist - 80) / 30))
    if p.dist < 113:
        return low
    floor = lerp(RING, CANYON_END, smooth((p.t - 125) / 120))
    h = lerp(min(floor, front), front, smooth(p.wall * SCALE / WALL))
    if p.ramp < 99:
        slope = lerp(floor, front, smooth((abs(p.s) - RAMP_S[0]) / (RAMP_S[1] - RAMP_S[0])) * 0.35
                     + clamp((abs(p.s) - RAMP_S[0]) / (RAMP_S[1] - RAMP_S[0])) * 0.65)
        h = lerp(slope, h, smooth(p.ramp * SCALE / 3))
    if p.out <= 0:
        return h
    step = 34 + 14 * rim_noise.fbm(p.x / 26, p.y / 26, 2)
    ridge = (1 - abs(peak_noise.fbm(p.x / 40, p.y / 40, 3)) * 2.5) * 78 + 11 * rim_noise.fbm(p.x / 13, p.y / 13, 2)
    far = p.out - MOAT_WIDTH
    m = h - MOAT * smooth(p.out * SCALE / 1.5) + (step + MOAT) * smooth(far * SCALE / 3.2) + max(-14.0, ridge) * smooth((far - 3) / 20)
    m = lerp(BASIN + 3 * rim_noise.fbm(p.x / 9, p.y / 9, 2), m, smooth((p.site - 19) / 17))
    m = lerp(BASIN + 2 * rim_noise.fbm(p.x / 9, p.y / 9, 2), m, smooth((p.road - 4) / 13))
    return min(m, PEAK - 12 + 12 * math.tanh((m - PEAK + 12) / 24)) if m > PEAK - 12 else m


places = [Place(i, j) for j in range(H) for i in range(W)]
fheights = [ground(p) for p in places]
heights = bytearray(int(round(clamp(h, 0, 255))) for h in fheights)


def steepness(i, j):
    """Height range of a cell in height units, the measure of the engine for cliffs."""
    i, j = min(i, W - 2), min(j, H - 2)
    c = [heights[j * W + i], heights[j * W + i + 1], heights[(j + 1) * W + i], heights[(j + 1) * W + i + 1]]
    return max(c) - min(c)


CLIFF_STEP = 15.68  # PATHFIND_CLIFF_SLOPE_LIMIT_F of 9.8 world units
steep = [steepness(k % W, k // W) for k in range(W * H)]
# The engine reads these bits as impassable cells and refuses landings, parachute targets and buildings there.
blocked = [p.out > 0.5 or s > CLIFF_STEP for p, s in zip(places, steep)]

# Texture classes from the lowest to the highest blend layer: name, texture cells per side.
CLASSES = [('GrassMediumType22', 8), ('GrassMediumType21', 8), ('GrassMediumType5', 8), ('GrassMediumType26', 8),
           ('GrassMediumType37d', 8), ('DirtMediumType3', 8), ('ConcreteType1', 4), ('CliffMediumType17', 8),
           ('CliffMediumType15b', 8)]
GRASS, DRY, WORN, TUFT, WOOD, DIRT, CONCRETE, SLOPE, CLIFF = range(len(CLASSES))
SOFT = (WORN, DRY, TUFT, WOOD, SLOPE)  # these give way to grass where three classes meet
classes = []
for name, side in CLASSES:
    wd = side // 2
    classes.append((classes[-1][0] + classes[-1][1] if classes else 0, wd * wd, wd, 0, name))
num_bitmap = classes[-1][0] + classes[-1][1]


def tile_for_class(c, x, y):
    first, num, wd = classes[c][:3]
    return ((first + ((y // 2) % wd) * wd + (x // 2) % wd) << 2) | ((x & 1) + 2 * (y & 1))


# The ground of a base in its own frame: cells along and across the line from the middle to the base.
base_marks = []
for x, y, size in ((0.764, 19.31, 15), (0.867, 20.13, 14), (0.95, 25.56, 6), (0.95, 23.77, 6), (0.815, 19.8, 15)):
    t = math.radians(y - BASE_A)
    base_marks.append((x * RADIUS * math.cos(t), x * RADIUS * math.sin(t), size))


def paint(k):
    """Texture class of a cell before smoothing."""
    p, i, j = places[k], k % W, k // W
    rough = paint_noise.fbm(p.x / 11, p.y / 11, 3)
    fine = paint_noise.fbm(p.x / 4 + 200, p.y / 4, 2)
    near = max(steep[min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))] for di in (-1, 0, 1) for dj in (-1, 0, 1))
    if p.out > -1.5:
        if p.site < 8 + 1.5 * fine:
            return CONCRETE
        if p.site < 15 + 6 * rough or p.road < 3.2 + 1.2 * fine and p.site < 110:
            return DIRT
        if 0.3 < p.out < MOAT_WIDTH - 0.3:
            return DIRT
        if near > 13.5 or 0 < p.out - MOAT_WIDTH < 3.4:
            return CLIFF
        if near > 9.5 + 3 * rough:
            return SLOPE
        if wood_noise.fbm(p.x / 18, p.y / 18, 2) > 0.02:
            return WOOD
        return WORN if rough > 0.3 else GRASS
    if near > CLIFF_STEP - 1.5:
        return CLIFF
    if p.dist < 14 + 1.5 * fine:
        return CONCRETE
    if p.dist < 76 + 16 * rough + 4 * fine:
        slab = paint_noise.fbm(p.x / 9 + 400, p.y / 9, 2)
        if 26 < p.dist < 66 and slab > 0.3:
            return CONCRETE
        thin = 0.75 * rough + 0.45 * fine + 0.35 * (1 - p.dist / 76)
        if thin <= -0.08:
            return DRY if thin > -0.27 else GRASS
        patch = paint_noise.fbm(p.x / 6 + 700, p.y / 6, 2)
        return TUFT if patch > 0.4 else WORN if patch < -0.42 else DRY if slab < -0.42 else DIRT
    if p.dist < 108:
        patch = paint_noise.fbm(p.x / 6 + 700, p.y / 6, 2)
        return DRY if rough > 0.2 else TUFT if rough < -0.4 or patch > 0.45 else WORN if patch < -0.4 else GRASS
    # The ring road, with a track into each canyon that widens around the supply piles. Tracks are equal at all bases.
    track = 1.2 * edge_noise.fbm(p.t / 8 + 300, p.s / 8, 2)
    if abs(p.dist - 117 - 3 * math.cos(math.radians(p.turn * 12)) - 2.5 * rough) < 3.2 + 1.3 * fine + track:
        return DIRT
    lane = p.s + 4.5 * edge_noise.at(p.t / 17, 70.5) * smooth((p.t - 118) / 12)
    yard = 8.5 * smooth(1 - abs(p.t - 230) / 17)
    if p.wall < -2.5 and abs(lane) < 2.3 + 1.2 * fine + track + yard * (1 + 0.5 * rough):
        return DIRT
    if p.ramp < 1 and abs(p.s) < RAMP_S[1] - 1 + fine and abs(p.t - RAMP_T) < RAMP_HALF - 2 + fine + track:
        return DIRT
    turn = math.radians((math.degrees(math.atan2(p.y, p.x)) - BASE_A + 15) % 30 - 15)
    u, v = p.dist * math.cos(turn), p.dist * math.sin(turn)
    if p.wall > WALL + 3:
        shape = edge_noise.fbm(u / 10 + 120, v / 10, 2)
        pad = min(math.hypot(u - bu, v - bv) - size for bu, bv, size in base_marks)
        if math.hypot(u - base_marks[1][0], v - base_marks[1][1]) < 6.5 + 7 * shape + 1.5 * fine:
            return CONCRETE
        if pad < 13 * shape + 2 * fine - 1:
            return DIRT
    # The dirt covers the front ramp and narrows to a track on top of it.
    climb = clamp((u - FRONT_RAMP[0]) / (FRONT_RAMP[1] - FRONT_RAMP[0]))
    wide = lerp(lerp(FRONT_RAMP_HALF[0], FRONT_RAMP_HALF[1], climb) - 4, 2.0, smooth((u - FRONT_RAMP[1] - 2) / 22))
    if abs(v + 5 * edge_noise.at(u / 19, 33.5) * smooth((u - FRONT_RAMP[1]) / 20)) < wide + 1.2 * fine + track and 116 < u < 205:
        return DIRT
    if near > 11 or -2 < p.wall < 0.5 and p.t > 125 and rough > -0.2:
        return WORN
    return DRY if rough > 0.2 else TUFT if rough < -0.4 else GRASS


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
    changed = 0
    for dj in (-1, 0, 1):
        for di in (-1, 0, 1):
            k = min(H - 1, max(0, j + dj)) * W + min(W - 1, max(0, i + di))
            if nclass[k] == give:
                nclass[k] = take
                changed += 1
    return changed


def separate():
    """Changes cells until no cell borders two higher classes. The engine draws a second blend in a cell for only a few
    hundred cells per frame and leaves the edges of all others hard."""
    changed = 0
    for j in range(H):
        for i in range(W):
            near = near_classes(i, j)
            if len(near) < 3 or sum(c > nclass[j * W + i] for c in near) < 2:
                continue
            soft = [c for c in SOFT if c in near]
            give, take = (soft[0], GRASS) if soft else (CONCRETE, DIRT) if CONCRETE in near and CLIFF not in near else (DIRT, GRASS)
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


def fill(grow):
    """Removes borders that no single blend can draw. Classes below cliffs shrink instead of growing once grow is off, so
    that the work always ends."""
    changed = 0
    for j in range(H):
        for i in range(W):
            mine = nclass[j * W + i]
            for c in sorted(near_classes(i, j), reverse=True):
                if c > mine and closes(i, j, c):
                    if grow or c == CLIFF:
                        nclass[j * W + i] = c
                        changed += 1
                    else:
                        changed += replace(i, j, c, DIRT if c == CONCRETE else GRASS)
                    break
    return changed


despeckle()
rounds = 0
while separate() + fill(rounds < 8):
    rounds += 1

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


sobjs = read_objects(chunk['ObjectsList'][2])
out_objs = []
counter = Counter()
resource = {'SupplyDock', 'SupplyPileSmall', 'TechOilDerrick', 'CivilianBunker01'}


def emit(o, x, y, turn=0.0):
    o = dict(o, p=[list(e) for e in o['p']], x=x, y=y, a=o['a'] + math.radians(turn))
    if prop(o, 'uniqueID') is not None and o['t'] != '*Waypoints/Waypoint':
        counter[o['t']] += 1
        prop(o, 'uniqueID', '%s %d' % (o['t'], counter[o['t']]))
    out_objs.append(o)
    return o


template = {}
for o in sobjs:
    template.setdefault(o['t'], o)
    r, a = src_polar(o['x'], o['y'])
    if o['t'] == 'TechOilRefinery' and r < CENTER_R:
        emit(o, ncx, ncy)
    if o['t'] not in resource or r < CENTER_R or (a - A0) % 360 >= 60:
        continue
    if r > EDGE_R - 0.02:
        r = OBJ_R
    if o['t'] == 'SupplyPileSmall':
        a += 2 * (CANYON_A - 0.45)  # to the middle of the canyon, as far from one base as from the other
    sx, sy = src_xy(r, a)
    for k in range(BASES):
        nx, ny, turn = to_new(sx, sy, k)
        emit(o, nx, ny, turn)

# The middle holds six docks between neighbouring bases and one small pile toward every base.
for k in range(6):
    x, y = new_xy(0.26, BASE_A + 15 + 60 * k)
    emit(template['SupplyDock'], x, y)
for k in range(BASES):
    x, y = new_xy(0.17, BASE_A + 30 * k)
    emit(template['SupplyPileSmall'], x, y)

# Decoration. It is neutral, not selectable and not a target, so it never matters to a match.
rng = random.Random(SEED)
plain = template['TreePine']
TREES = ['TreePine', 'TreePine3', 'TreeSpruce2', 'TreeSpruce05']
BUSHES = ['Bush02', 'Bush11', 'Bush08', 'Bush03']
ROCKS = ['RockClusterLarge01', 'RockClusterMedium01', 'RockClusterSmall01', 'Boulders', 'Rocks2', 'Rocks5']


def decorate(kind, x, y, angle=None, z=0.0):
    """Places a prop at a position in layout cells from the middle."""
    o = dict(plain, t=kind, z=z, a=math.radians(rng.uniform(-180, 180) if angle is None else angle))
    emit(o, ncx + x * SCALE * CELL, ncy + y * SCALE * CELL)


def place_at(x, y):
    return places[min(H - 1, max(0, int(round((y + RADIUS) * SCALE)) + sb)) * W + min(W - 1, max(0, int(round((x + RADIUS) * SCALE)) + sb))]


def steep_at(x, y):
    return steep[min(H - 1, max(0, int(math.floor((y + RADIUS) * SCALE)) + sb)) * W + min(W - 1, max(0, int(math.floor((x + RADIUS) * SCALE)) + sb))]


def class_at(x, y):
    return cls(int(math.floor((x + RADIUS) * SCALE)) + sb, int(math.floor((y + RADIUS) * SCALE)) + sb)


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


# Mountains: forest on the gentle ground, rocks at the foot of cliffs, nothing on the missile sites and their roads.
woods, stones = Spacing(), Spacing()
edge = RADIUS - 0.8
border = RADIUS + (sb - 3) / SCALE  # trees are no game objects, so they also cover the border of the map
for _ in range(60000):
    x, y = rng.uniform(-border, border), rng.uniform(-border, border)
    p = place_at(x, y)
    if p.out < MOAT_WIDTH + 3.5 or p.site < 18 or p.road < 6:
        continue
    s = steep_at(x, y)
    dense = class_at(x, y) == WOOD
    if not dense and wood_noise.fbm(p.x / 18, p.y / 18, 2) < -0.35:
        continue
    if s < 12 and len(out_objs) < 2750 and woods.free(x, y, 2.9 if dense else 6.5):
        woods.add(x, y)
        if rng.random() < 0.84:
            decorate(rng.choice(TREES), x, y)
        else:
            decorate(rng.choice(BUSHES), x, y)
for _ in range(9000):
    x, y = rng.uniform(-edge, edge), rng.uniform(-edge, edge)
    p = place_at(x, y)
    if p.out < MOAT_WIDTH + 4 or p.site < 17 or p.road < 5 or not 5 < steep_at(x, y) < 15:
        continue
    if stones.free(x, y, 7.5) and woods.free(x, y, 1.5):
        stones.add(x, y)
        decorate(rng.choice(ROCKS), x, y, z=-4.0)

# Missile site: bunker, sandbags, fuel and stores. None of the structures can be garrisoned.
SITE_PROPS = [('NuclearBunker', 0, 0, 0), ('WaterTower', -9, 7, 0), ('GasStorageTank01', 9, -6, 90),
              ('GasStorageTank01', 12.6, -6, 90), ('SearchLight', 6.5, 6.5, 45), ('SearchLight', -6.5, -6.5, 225),
              ('MissleCacheRack', -6, 2, 0), ('MissleCacheRack', -6, 0.2, 0), ('StackedBoxes', -7.5, -2.5, 20),
              ('Crate', -6, -3.5, 70), ('55GallonDrum', 8.2, -2.6, 0), ('55GallonDrum', 9, -2.2, 60), ('Pump', 6.4, -5, 0)]
for q in range(4):
    sx, sy = (1, -1, -1, 1)[q] * SITE, (1, 1, -1, -1)[q] * SITE
    spin = 45 + 90 * q
    c, s = math.cos(math.radians(spin)), math.sin(math.radians(spin))
    ring = [('SandBagWall02', 10.5 * math.cos(math.radians(b)), 10.5 * math.sin(math.radians(b)), b + 90)
            for b in range(35, 326, 15) if b not in (125, 140, 320)]
    for kind, u, v, angle in SITE_PROPS + ring:
        decorate(kind, sx + (u * c - v * s) / SCALE, sy + (u * s + v * c) / SCALE, spin + angle)

# Middle: shrubs on the grass around the bowl, the same toward every base.
for _ in range(5):
    r, turn = rng.uniform(84, 106), rng.uniform(-15, 15)
    kind, angle = rng.choice(BUSHES + TREES[:1]), rng.uniform(-180, 180)
    for k in range(BASES):
        a = math.radians(CANYON_A + turn + 30 * k)
        decorate(kind, r * math.cos(a), r * math.sin(a), angle + 30 * k)

# Play area: the same decoration at every base, away from the starts, resources, ramps and roads.
marks = [(o['x'] / CELL / SCALE - RADIUS, o['y'] / CELL / SCALE - RADIUS) for o in out_objs if o['t'] in resource]
shared = []
base_woods = Spacing()
for _ in range(9000):
    r, turn = rng.uniform(116, 267), rng.uniform(-15, 15)
    x = r * math.cos(math.radians(CANYON_A + turn))
    y = r * math.sin(math.radians(CANYON_A + turn))
    p = place_at(x, y)
    s = steep_at(x, y)
    if s > 11 or class_at(x, y) in (DIRT, CONCRETE, CLIFF) or min(math.hypot(x - a, y - b) for a, b in marks) < 7:
        continue
    if abs(p.t - RAMP_T) < RAMP_HALF + 5 and 6 < abs(p.s) < RAMP_S[1] + 5:
        continue
    kinds, gap = None, 2.6
    grove = wood_noise.fbm(p.t / 13, p.s / 13, 2)
    if -9 - 9 * grove < p.out < -1.5 and p.wall > WALL and grove > 0.08:
        kinds = TREES * 2 + BUSHES[:2]
    elif p.t > 140 and -4.5 < p.wall < -0.6 and grove < 0.05:
        kinds = ROCKS + BUSHES + TREES[:2]
        gap = 3.6
    elif p.t > 150 and WALL + 1.5 < p.wall < WALL + 6 and grove > 0.2:
        kinds = TREES + BUSHES[:2]
        gap = 3.2
    if kinds and len(shared) < 80 and base_woods.free(x, y, gap):
        base_woods.add(x, y)
        shared.append((rng.choice(kinds), x, y, rng.uniform(-180, 180)))
for kind, x, y, angle in shared:
    for k in range(BASES):
        c, s = math.cos(math.radians(30 * k)), math.sin(math.radians(30 * k))
        decorate(kind, x * c - y * s, x * s + y * c, angle + 30 * k, -4.0 if kind in ROCKS else 0.0)

# The start and the AI paths of player 1 are copied to every base.
wps = [o for o in sobjs if o['t'] == '*Waypoints/Waypoint']
p1 = [o for o in wps if prop(o, 'waypointName') == 'Player_1_Start'
      or str(prop(o, 'waypointPathLabel1') or '').endswith('Path1') or prop(o, 'waypointPathLabel1') == 'Flank1']
lr = mapread.R(chunk['WaypointsList'][2])
links = [lr.u('<ii') for _ in range(lr.u('<i'))]
p1ids = {prop(o, 'waypointID') for o in p1}
next_id = 1
new_links = []
for k in range(BASES):
    idmap = {}
    for o in p1:
        nx, ny, turn = to_new(o['x'], o['y'], k)
        w = emit(o, nx, ny)
        idmap[prop(o, 'waypointID')] = next_id
        prop(w, 'waypointID', next_id)
        name = prop(o, 'waypointName')
        if name == 'Player_1_Start':
            name = 'Player_%d_Start' % (k + 1)
        else:
            label = prop(o, 'waypointPathLabel1')
            prop(w, 'waypointPathLabel1', label[:-1] + str(k + 1))
            name = 'Waypoint %d' % next_id
        prop(w, 'waypointName', name)
        prop(w, 'uniqueID', name)
        next_id += 1
    new_links += [(idmap[a], idmap[b]) for a, b in links if a in p1ids and b in p1ids]

# The AI perimeters of player 1 are copied to every base.
pr = mapread.R(chunk['PolygonTriggers'][2])
pt_ver = chunk['PolygonTriggers'][1]
polys = []
for _ in range(pr.u('<i')):
    name = pr.astr(); layer = pr.astr(); tid = pr.u('<i'); water = pr.u('<B'); river = pr.u('<B'); rstart = pr.u('<i')
    pts = [pr.u('<iii') for _ in range(pr.u('<i'))]
    polys.append((name, layer, water, river, rstart, pts))
new_polys = []
for name, layer, water, river, rstart, pts in polys:
    if not name.endswith('Perimeter1'):
        continue
    for k in range(BASES):
        npts = []
        for x, y, z in pts:
            nx, ny, _ = to_new(x, y, k)
            npts.append((int(round(nx)), int(round(ny)), z))
        new_polys.append((name[:-1] + str(k + 1), layer, water, river, rstart, npts))

# The river is drawn as water areas, one flat piece per 5 degrees, at one level.
water_z = int((PLATEAU - WATER) * 0.625)
for k in range(72):
    ring = [new_xy(r / RADIUS, 5 * k + da) for r, da in ((RADIUS - 2, 0), (RADIUS - 2, 5.2), (RADIUS + MOAT_WIDTH + 4, 5.2),
                                                           (RADIUS + MOAT_WIDTH + 4, 0))]
    new_polys.append(('River%d' % (k + 1), '', 1, 0, 0, [(int(round(x)), int(round(y)), water_z) for x, y in ring]))

# The polygon trigger PlayableArea is the area GenOnlinePlayableArea in the engine closes the ground and player aircraft to,
# a circle just beyond the river.
area_r = (RADIUS + BORDER) * SCALE * CELL
new_polys.append(('PlayableArea', '', 0, 0, 0, [(int(round(ncx + area_r * math.cos(math.radians(a)))),
                                                 int(round(ncy + area_r * math.sin(math.radians(a)))), 0) for a in range(0, 360, 5)]))


def astr(s):
    b = s.encode('latin1')
    return struct.pack('<H', len(b)) + b


def wchunk(name, ver, data):
    return struct.pack('<iHi', ids[name], ver, len(data)) + data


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
    elif name == 'PolygonTriggers': body += wchunk(name, pt_ver, poly_out)
    elif name == 'WaypointsList': body += wchunk(name, ver, struct.pack('<i', len(new_links)) + b''.join(struct.pack('<ii', *l) for l in new_links))
    else: body += wchunk(name, ver, data)

table = struct.pack('<i', len(names)) + b''.join(struct.pack('<B', len(v)) + v.encode() + struct.pack('<i', k) for k, v in names.items())
os.makedirs(out_dir, exist_ok=True)
# The engine unpacks a map file that starts with this tag and the unpacked size. A packed map transfers faster.
plain = b'CkMp' + table + body
map_bytes = b'ZL9\0' + struct.pack('<I', len(plain)) + zlib.compress(plain, 9)
open(os.path.join(out_dir, NAME + '.map'), 'wb').write(map_bytes)

starts = [o for o in out_objs if str(prop(o, 'waypointName') or '').startswith('Player_')]
assert sorted(prop(o, 'waypointName') for o in starts) == sorted('Player_%d_Start' % (k + 1) for k in range(BASES))
dist = {round(math.hypot(o['x'] - ncx, o['y'] - ncy), 1) for o in starts}
assert len(dist) == 1, dist
per_base = Counter(o['t'] for o in out_objs if o['t'] in resource)
print('size', W, H, 'objects', len(out_objs), 'blend infos', len(blendinfo) - 1, 'links', len(new_links), 'polygons', len(new_polys))
trees = sum(o['t'].startswith(('Tree', 'Bush')) for o in out_objs)
assert trees < 3600, trees  # the engine draws 4000 trees at most
print('trees', trees, 'other', len(out_objs) - trees, 'blocked', sum(blocked))
print('start distance to middle', dist, 'resources', dict(per_base))


CLASS_COLOUR = [(109, 121, 70), (112, 108, 58), (126, 118, 84), (88, 120, 62), (72, 66, 42), (164, 138, 114), (140, 142, 140),
                (112, 104, 80), (118, 112, 88)]
dark = {(int(o['x'] / CELL) + sb, int(o['y'] / CELL) + sb) for o in out_objs if o['t'] in TREES}


def preview_colour(x, y):
    k = y * W + x
    c = (44, 62, 34) if any((x + a, y + b) in dark for a in (0, 1) for b in (0, 1)) else CLASS_COLOUR[nclass[k]]
    slope = heights[k] - heights[y * W + min(W - 1, x + 1)] + heights[k] - heights[min(H - 1, y + 1) * W + x]
    shade = max(0.55, min(1.35, 1.0 + 0.04 * slope + (heights[k] - 90) / 400))
    return tuple(min(255, int(v * shade)) for v in c)


pixels = bytearray()
for ty in range(128):
    for tx in range(128):
        r, g, bl = preview_colour(sb + int((tx + 0.5) * SIZE / 128), sb + int((ty + 0.5) * SIZE / 128))
        pixels += bytes((bl, g, r, 255))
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
by_start = {prop(o, 'waypointName'): o for o in starts}
entry = ['MapCache %s' % quoted(GAME_PATH),
         '  fileSize = %d' % len(map_bytes),
         '  fileCRC = %d' % crc(map_bytes),
         '  timestampLo = 0',
         '  timestampHi = 0',
         '  isOfficial = yes',
         '  isMultiplayer = yes',
         '  numPlayers = %d' % BASES,
         '  extentMin = X:0.00 Y:0.00 Z:0.00',
         '  extentMax = X:%.2f Y:%.2f Z:0.00' % (npw, npw),
         '  InitialCameraPosition = X:0.00 Y:0.00 Z:0.00']
entry += ['  Player_%d_Start = %s' % (k, pos(by_start['Player_%d_Start' % k])) for k in range(1, BASES + 1)]
entry += ['  techPosition = %s' % pos(o) for o in out_objs if o['t'] in ('TechOilDerrick', 'TechOilRefinery')]
entry += ['  supplyPosition = %s' % pos(o) for o in out_objs if o['t'] in ('SupplyDock', 'SupplyPileSmall')]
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
