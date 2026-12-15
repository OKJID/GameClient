"""Reads Generals and Zero Hour .map files: RefPack (EAR) and zlib (ZL1 to ZL9) decompression, the CkMp chunk table, objects and terrain blends."""
import struct
import zlib


def refpack(src):
    if src[:4] == b'EAR\0':
        src = src[8:]
    i = 0
    flags = src[0] << 8 | src[1]
    i = 2
    if flags & 0x8000:
        i += 4 if not flags & 0x0100 else 8
    else:
        if flags & 0x0100:
            i += 3
        size = src[i] << 16 | src[i + 1] << 8 | src[i + 2]
        i += 3
    out = bytearray()
    while i < len(src):
        b0 = src[i]
        if b0 < 0x80:
            b1 = src[i + 1]
            plain = b0 & 3
            n = ((b0 & 0x1C) >> 2) + 3
            off = ((b0 & 0x60) << 3) + b1 + 1
            i += 2
        elif b0 < 0xC0:
            b1, b2 = src[i + 1], src[i + 2]
            plain = b1 >> 6
            n = (b0 & 0x3F) + 4
            off = ((b1 & 0x3F) << 8) + b2 + 1
            i += 3
        elif b0 < 0xE0:
            b1, b2, b3 = src[i + 1], src[i + 2], src[i + 3]
            plain = b0 & 3
            n = ((b0 & 0x0C) << 6) + b3 + 5
            off = ((b0 & 0x10) << 12) + (b1 << 8) + b2 + 1
            i += 4
        elif b0 < 0xFC:
            plain = ((b0 & 0x1F) << 2) + 4
            n = 0
            off = 0
            i += 1
        else:
            plain = b0 & 3
            n = 0
            off = 0
            i += 1
            out += src[i:i + plain]
            break
        out += src[i:i + plain]
        i += plain
        for _ in range(n):
            out.append(out[-off])
    return bytes(out)


class R:
    def __init__(s, d, p=0):
        s.d, s.p = d, p

    def u(s, f):
        v = struct.unpack_from(f, s.d, s.p)
        s.p += struct.calcsize(f)
        return v if len(v) > 1 else v[0]

    def astr(s):
        n = s.u('<H')
        v = s.d[s.p:s.p + n].decode('latin1')
        s.p += n
        return v


def parse(path):
    raw = open(path, 'rb').read()
    if raw[:2] == b'ZL' and raw[3:4] == b'\0':
        d = zlib.decompress(raw[8:])
    else:
        d = refpack(raw) if raw[:4] != b'CkMp' else raw
    assert d[:4] == b'CkMp', d[:4]
    r = R(d, 4)
    names = {}
    for _ in range(r.u('<i')):
        n = r.u('<B')
        nm = d[r.p:r.p + n].decode()
        r.p += n
        names[r.u('<i')] = nm
    return d, r.p, names


def read_dict(r, names):
    out = {}
    for _ in range(r.u('<H')):
        kt = r.u('<i')
        key, typ = names.get(kt >> 8, kt >> 8), kt & 0xFF
        if typ == 0:
            v = bool(r.u('<B'))
        elif typ == 1:
            v = r.u('<i')
        elif typ == 2:
            v = r.u('<f')
        elif typ == 3:
            v = r.astr()
        elif typ == 4:
            n = r.u('<H')
            v = r.d[r.p:r.p + 2 * n].decode('utf-16le')
            r.p += 2 * n
        else:
            raise ValueError(typ)
        out[key] = v
    return out


def walk(d, p, end, names, cb, depth=0):
    while p < end:
        cid, ver, size = struct.unpack_from('<iHi', d, p)
        p += 10
        cb(names[cid], ver, d, p, size, depth)
        p += size


def summary(path):
    d, p, names = parse(path)
    info = {'objects': [], 'chunks': []}

    def cb(name, ver, d, p, size, depth):
        info['chunks'].append((depth, name, ver, size))
        if name == 'HeightMapData':
            r = R(d, p)
            w, h, border = r.u('<iii')
            info['size'] = (w, h, border)
            if ver >= 3:
                nb = r.u('<i')
                for _ in range(nb):
                    r.u('<ii')
            n = r.u('<i')
            info['heights'] = list(d[r.p:r.p + n])
        elif name == 'ObjectsList':
            walk(d, p, p + size, names, cb, depth + 1)
        elif name == 'Object':
            r = R(d, p)
            x, y, z, ang, flags = r.u('<ffffi')
            t = r.astr()
            props = read_dict(r, names)
            info['objects'].append({'t': t, 'x': x, 'y': y, 'z': z, 'a': ang, 'p': props})
        elif name == 'WorldInfo':
            info['world'] = read_dict(R(d, p), names)
        elif name == 'SidesList':
            r = R(d, p)
            sides = []
            for _ in range(r.u('<i')):
                sd = read_dict(r, names)
                nbl = r.u('<i')
                for _ in range(nbl):
                    r.astr(); r.astr(); r.u('<B'); r.u('<B'); r.u('<B')
                sides.append(sd)
            info['sides'] = sides
    walk(d, p, len(d), names, cb)
    return info


def chunks(d, p, names):
    out = []
    while p < len(d):
        cid, ver, size = struct.unpack_from('<iHi', d, p)
        out.append((names[cid], ver, d[p + 10:p + 10 + size]))
        p += 10 + size
    return out


def decode_blend(data, ver, w, h):
    r = R(data)
    n = r.u('<i')
    assert n == w * h
    arr = lambda: list(struct.unpack_from('<%dh' % n, r.d, r.p)) or None
    out = {}
    out['tile'] = arr(); r.p += 2 * n
    out['blend'] = arr(); r.p += 2 * n
    out['extra'] = arr() if ver >= 6 else [0] * n
    if ver >= 6:
        r.p += 2 * n
    out['cliff'] = arr() if ver >= 5 else [0] * n
    if ver >= 5:
        r.p += 2 * n
    if ver >= 7:
        bw = (w + 1) // 8 if ver == 7 else (w + 7) // 8
        out['cliffbits'] = r.d[r.p:r.p + h * bw]
        r.p += h * bw
    out['tail_start'] = r.p
    out['numBitmapTiles'] = r.u('<i')
    out['numBlended'] = r.u('<i')
    out['numCliff'] = r.u('<i') if ver >= 5 else 1
    classes = []
    for _ in range(r.u('<i')):
        first, num, width, legacy = r.u('<iiii')
        classes.append((first, num, width, r.astr()))
    out['classes'] = classes
    return out
