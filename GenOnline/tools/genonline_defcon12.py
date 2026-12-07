r"""Builds the 12 player map Defcon 12 from the retail Zero Hour map Defcon6.

Usage: genonline_defcon12.py <Defcon6.map>

Defcon6.map is Maps\Defcon6\Defcon6.map from MapsZH.big. One base wedge of Defcon6 is copied to 12 starts around a
round play area, so every base has the same ground, resources and distance to the middle. The tool writes
GenOnline/data/zerohour/Maps/Defcon 12/Defcon 12.map, its preview Defcon 12.tga and Maps/MapCache_GenOnline.ini.
"""
import math, os, struct, sys
from collections import Counter
import genonline_map_file as mapread

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "zerohour")
GAME_PATH = r"Maps\Defcon 12\Defcon 12.map"

SIZE = 540          # playable cells, square
A0 = -5.0           # source wedge [A0, A0 + 60) holds Player_1_Start (34 degrees) and the supply cluster at 355 degrees
CENTER_R = 0.42     # normalized radius of the shared middle bowl
EDGE_R = 1.0        # playable circle, outside is a raised rim
OBJ_R = 0.95        # outermost radius for resources
RIM_RISE = 90       # rim height above the highest plateau, in height units
CELL = 10.0
BASES = 12

if len(sys.argv) != 2:
    sys.exit(__doc__)
src_path = sys.argv[1]
out_dir = os.path.join(DATA, 'Maps', 'Defcon 12')
d, p, names = mapread.parse(src_path)
ids = {v: k for k, v in names.items()}
chunks = []
while p < len(d):
    cid, ver, size = struct.unpack_from('<iHi', d, p)
    chunks.append([names[cid], ver, d[p + 10:p + 10 + size]])
    p += 10 + size
chunk = {c[0]: c for c in chunks}

hm = mapread.R(chunk['HeightMapData'][2])
sw, sh, sb = hm.u('<iii')
for _ in range(hm.u('<i')):
    hm.u('<ii')
n = hm.u('<i')
sheights = hm.d[hm.p:hm.p + n]

bt_ver, bt = chunk['BlendTileData'][1], mapread.R(chunk['BlendTileData'][2])
assert bt.u('<i') == sw * sh
stile = struct.unpack_from('<%dh' % n, bt.d, bt.p); bt.p += 2 * n
sblend = struct.unpack_from('<%dh' % n, bt.d, bt.p); bt.p += 2 * n
bt.p += 2 * n  # extra blends
bt.p += 2 * n  # cliff info indexes
bt.p += sh * ((sw + 7) // 8)  # cliff bits (version 8)
num_bitmap = bt.u('<i'); num_blended = bt.u('<i'); num_cliff = bt.u('<i')
classes = []
for _ in range(bt.u('<i')):
    first, num, width, legacy = bt.u('<iiii')
    classes.append((first, num, width, legacy, bt.astr()))
num_edge_tiles = bt.u('<i')
assert bt.u('<i') == 0, 'edge texture classes are not handled'
sblendinfo = [None]
for _ in range(1, num_blended):
    ndx, hz, vt, rd, ld, inv, lg, edge, flag = bt.u('<iBBBBBBii')
    sblendinfo.append((ndx, hz, vt, rd, ld, inv, lg, edge))
assert num_cliff == 1


def class_of_tile(t):
    t >>= 2
    for i, c in enumerate(classes):
        if c[0] <= t < c[0] + c[1]:
            return i
    raise ValueError(t)


def tile_for_class(c, x, y):
    first, num, wd = classes[c][:3]
    return ((first + ((y // 2) % wd) * wd + (x // 2) % wd) << 2) | ((x & 1) + 2 * (y & 1))


sclass = [class_of_tile(t) for t in stile]
# A class blends over a neighbour class when the source blends it that way more often.
dominance = Counter()
for i in range(n):
    if sblend[i]:
        dominance[(class_of_tile(sblendinfo[sblend[i]][0]), sclass[i])] += 1

spw, sph = (sw - 2 * sb) * CELL, (sh - 2 * sb) * CELL
scx, scy = spw / 2, sph / 2
W = H = SIZE + 2 * sb
npw = SIZE * CELL
ncx = ncy = npw / 2


def src_polar(x, y):
    u, v = (x - scx) / scx, (y - scy) / scy
    return math.hypot(u, v), math.degrees(math.atan2(v, u)) % 360


def new_polar(x, y):
    u, v = (x - ncx) / ncx, (y - ncy) / ncy
    return math.hypot(u, v), math.degrees(math.atan2(v, u)) % 360


def src_xy(r, a):
    return scx + r * math.cos(math.radians(a)) * scx, scy + r * math.sin(math.radians(a)) * scy


def new_xy(r, a):
    return ncx + r * math.cos(math.radians(a)) * ncx, ncy + r * math.sin(math.radians(a)) * ncy


def to_src(x, y):
    """New world position to the source world position it copies, or None on the rim."""
    r, a = new_polar(x, y)
    if r > EDGE_R:
        return None
    ao = A0 + (a % 30.0) * 2.0 if r > CORE[1] else a
    return src_xy(r, ao)


def to_new(x, y, k):
    """Source world position inside the base wedge to the copy for base k, with the local turn in degrees."""
    r, a = src_polar(x, y)
    rel = (a - A0 + 180) % 360 - 180
    an = 30 * k + rel / 2
    nx, ny = new_xy(r, an)
    return nx, ny, an - a


def sh_at(x, y):
    fx, fy = x / CELL + sb, y / CELL + sb
    i, j = int(math.floor(fx)), int(math.floor(fy))
    tx, ty = fx - i, fy - j
    g = lambda ii, jj: sheights[min(sh - 1, max(0, jj)) * sw + min(sw - 1, max(0, ii))]
    return (g(i, j) * (1 - tx) * (1 - ty) + g(i + 1, j) * tx * (1 - ty)
            + g(i, j + 1) * (1 - tx) * ty + g(i + 1, j + 1) * tx * ty)


SEAM = 4.0     # degrees on each side of a wedge edge where heights cross-fade
CORE = (0.05, 0.09)  # radius band where the untouched middle fades into the wedge copies


def seamless_height(x, y):
    """Height of a new position, continuous across wedge edges and around the middle."""
    r, a = new_polar(x, y)
    phi = a % 30.0
    hw = sh_at(*src_xy(r, A0 + 2 * phi))
    if phi < SEAM:
        t = 0.5 * (1 - phi / SEAM)
        hw = (1 - t) * hw + t * sh_at(*src_xy(r, A0 + 60 + 2 * phi))
    elif phi > 30 - SEAM:
        t = 0.5 * (1 - (30 - phi) / SEAM)
        hw = (1 - t) * hw + t * sh_at(*src_xy(r, A0 + 2 * phi - 60))
    if r >= CORE[1]:
        return hw
    hc = sh_at(*src_xy(r, a))
    if r <= CORE[0]:
        return hc
    t = (r - CORE[0]) / (CORE[1] - CORE[0])
    return (1 - t) * hc + t * hw


rim = min(255, max(sheights) + RIM_RISE)
cliff_class = next(i for i, c in enumerate(classes) if c[4].startswith('CliffLarge'))
heights = bytearray(W * H)
nclass = [0] * (W * H)
for j in range(H):
    for i in range(W):
        x, y = (i - sb) * CELL, (j - sb) * CELL
        s = to_src(x, y)
        if s is None:
            heights[j * W + i] = rim
            nclass[j * W + i] = cliff_class
        else:
            heights[j * W + i] = int(round(seamless_height(x, y)))
            si = min(sw - 1, max(0, int(s[0] / CELL + sb + 0.5)))
            sj = min(sh - 1, max(0, int(s[1] / CELL + sb + 0.5)))
            nclass[j * W + i] = sclass[sj * sw + si]

tiles = [tile_for_class(nclass[k], k % W, k // W) for k in range(W * H)]
blends = [0] * (W * H)
blendinfo = [None]
blendindex = {}


def cls(i, j):
    return nclass[min(H - 1, max(0, j)) * W + min(W - 1, max(0, i))]


def neighbours(i, j, c):
    sides = total = 0
    for di in (-1, 0, 1):
        for dj in (-1, 0, 1):
            if (di or dj) and cls(i + di, j + dj) == c:
                total += 1
                sides += (di == 0 or dj == 0)
    return sides, total


def add_blend(i, j, si, sj, c, long_diag):
    info = [tile_for_class(c, i, j), 0, 0, 0, 0, 0, 1 if long_diag else 0, -1]
    if sj == j:
        info[1] = 1; info[5] = int(si < i)
    elif si == i:
        info[2] = 1; info[5] = int(sj < j)
    else:
        if si > i:
            info[3] = 1
        else:
            info[4] = 1
        info[5] = int(sj < j)
        if long_diag:
            info[5] ^= 1; info[3] ^= 1; info[4] ^= 1
    key = tuple(info)
    if key not in blendindex:
        blendindex[key] = len(blendinfo)
        blendinfo.append(key)
    blends[j * W + i] = blendindex[key]


# A cell nearly surrounded by a dominant class takes that class, as WorldBuilder does.
for j in range(H):
    for i in range(W):
        mine = nclass[j * W + i]
        for c in set(cls(i + di, j + dj) for di in (-1, 0, 1) for dj in (-1, 0, 1)) - {mine}:
            if dominance[(c, mine)] > dominance[(mine, c)]:
                s, t = neighbours(i, j, c)
                if s > 2 or t > 5:
                    nclass[j * W + i] = c
                    tiles[j * W + i] = tile_for_class(c, i, j)
                    break

for j in range(H):
    for i in range(W):
        mine = nclass[j * W + i]
        cands = set(cls(i + di, j + dj) for di in (-1, 0, 1) for dj in (-1, 0, 1)) - {mine}
        cands = [c for c in cands if dominance[(c, mine)] > dominance[(mine, c)]]
        if not cands:
            continue
        c = max(cands, key=lambda c: dominance[(c, mine)])
        s, t = neighbours(i, j, c)
        if s == 0:
            for di in (-1, 0, 1):
                for dj in (-1, 0, 1):
                    if (di or dj) and cls(i + di, j + dj) == c:
                        add_blend(i, j, i + di, j + dj, c, False)
                        break
                else:
                    continue
                break
        elif s == 1:
            for di, dj in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                if cls(i + di, j + dj) == c:
                    add_blend(i, j, i + di, j + dj, c, False)
                    break
        elif s == 2:
            si, sj = i, j
            if cls(i, j + 1) == c: sj -= 1
            if cls(i, j - 1) == c: sj += 1
            if cls(i - 1, j) == c: si += 1
            if cls(i + 1, j) == c: si -= 1
            add_blend(i, j, si, sj, c, True)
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
    if o['t'] == '*Waypoints/Waypoint' or o['t'] == 'NuclearBunker':
        continue
    r, a = src_polar(o['x'], o['y'])
    if r < CENTER_R:
        if o['t'] == 'TechOilRefinery':
            emit(o, ncx, ncy)
        continue
    if (a - A0) % 360 >= 60:
        continue
    if r > EDGE_R - 0.02:
        if o['t'] not in resource:
            continue
        r = OBJ_R
    sx, sy = src_xy(r, a)
    for k in range(BASES):
        nx, ny, turn = to_new(sx, sy, k)
        emit(o, nx, ny, turn)

# The middle holds six docks between neighbouring bases and one small pile toward every base.
base_a = (34 - A0) / 2
for k in range(6):
    x, y = new_xy(0.26, base_a + 15 + 60 * k)
    emit(template['SupplyDock'], x, y)
for k in range(BASES):
    x, y = new_xy(0.17, base_a + 30 * k)
    emit(template['SupplyPileSmall'], x, y)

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

def astr(s):
    b = s.encode('latin1')
    return struct.pack('<H', len(b)) + b


def wchunk(name, ver, data):
    return struct.pack('<iHi', ids[name], ver, len(data)) + data


hm_out = struct.pack('<iiiiiii', W, H, sb, 1, SIZE, SIZE, W * H) + bytes(heights)
wn = W * H
bt_out = struct.pack('<i', wn) + struct.pack('<%dh' % wn, *tiles) + struct.pack('<%dh' % wn, *blends) \
    + bytes(2 * wn) + bytes(2 * wn)
bt_out += struct.pack('<iii', num_bitmap, len(blendinfo), 1) + struct.pack('<i', len(classes))
for first, num, width, legacy, nm in classes:
    bt_out += struct.pack('<iiii', first, num, width, legacy) + astr(nm)
bt_out += struct.pack('<ii', num_edge_tiles, 0)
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
    elif name == 'BlendTileData': body += wchunk(name, 6, bt_out)
    elif name == 'WorldInfo': body += wchunk(name, ver, wi_out)
    elif name == 'ObjectsList': body += wchunk(name, ver, obj_out)
    elif name == 'PolygonTriggers': body += wchunk(name, pt_ver, poly_out)
    elif name == 'WaypointsList': body += wchunk(name, ver, struct.pack('<i', len(new_links)) + b''.join(struct.pack('<ii', *l) for l in new_links))
    else: body += wchunk(name, ver, data)

table = struct.pack('<i', len(names)) + b''.join(struct.pack('<B', len(v)) + v.encode() + struct.pack('<i', k) for k, v in names.items())
os.makedirs(out_dir, exist_ok=True)
map_bytes = b'CkMp' + table + body
open(os.path.join(out_dir, 'Defcon 12.map'), 'wb').write(map_bytes)

starts = [o for o in out_objs if str(prop(o, 'waypointName') or '').startswith('Player_')]
assert sorted(prop(o, 'waypointName') for o in starts) == sorted('Player_%d_Start' % (k + 1) for k in range(BASES))
dist = {round(math.hypot(o['x'] - ncx, o['y'] - ncy), 1) for o in starts}
assert len(dist) == 1, dist
per_base = Counter(o['t'] for o in out_objs if o['t'] in resource)
print('size', W, H, 'objects', len(out_objs), 'blend infos', len(blendinfo) - 1, 'links', len(new_links), 'polygons', len(new_polys))
print('start distance to middle', dist, 'resources', dict(per_base))


CLASS_COLOUR = {'Grass': (96, 120, 60), 'Cliff': (120, 110, 95), 'Dirt': (125, 100, 70), 'Concrete': (150, 150, 145)}
class_colour = [next(v for k, v in CLASS_COLOUR.items() if c[4].startswith(k)) for c in classes]


def preview_colour(x, y):
    k = y * W + x
    c = class_colour[nclass[k]]
    slope = heights[k] - heights[y * W + min(W - 1, x + 1)] + heights[k] - heights[min(H - 1, y + 1) * W + x]
    shade = max(0.55, min(1.35, 1.0 + 0.04 * slope + (heights[k] - 60) / 400))
    return tuple(min(255, int(v * shade)) for v in c)


pixels = bytearray()
for ty in range(128):
    for tx in range(128):
        r, g, bl = preview_colour(sb + int((tx + 0.5) * SIZE / 128), sb + int((ty + 0.5) * SIZE / 128))
        pixels += bytes((bl, g, r, 255))
tga = bytes([0, 0, 2]) + bytes(9) + struct.pack('<HHBB', 128, 128, 32, 0) + pixels + bytes(8) + b'TRUEVISION-XFILE.\0'
open(os.path.join(out_dir, 'Defcon 12.tga'), 'wb').write(tga)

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
lines = [r'; FILE: Maps\MapCache_GenOnline.ini',
         '; Map cache entries of the maps in the Generals Online data pack, written by GenOnline/tools/genonline_defcon12.py',
         '',
         'MapCache %s' % quoted(GAME_PATH),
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
lines += ['  Player_%d_Start = %s' % (k, pos(by_start['Player_%d_Start' % k])) for k in range(1, BASES + 1)]
lines += ['  techPosition = %s' % pos(o) for o in out_objs if o['t'] in ('TechOilDerrick', 'TechOilRefinery')]
lines += ['  supplyPosition = %s' % pos(o) for o in out_objs if o['t'] in ('SupplyDock', 'SupplyPileSmall')]
lines.append('END')
open(os.path.join(DATA, 'Maps', 'MapCache_GenOnline.ini'), 'w', newline='').write('\r\n'.join(lines) + '\r\n')
