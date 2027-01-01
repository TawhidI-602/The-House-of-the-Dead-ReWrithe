"""Remake Gallery: the title "GALLERY" vs the HOTD1 / HOTD2 section switch on its row (names pass, 2026-12-22).

    python tools/gallery_switch_overlap.py <A.png> <B.png>

A: the Remake Gallery with a HOTD2 mod On (title + "HOTD2 >"), B: the same page and window size with --no-mods (title
only); both from HOTD_GALLERY_SHOT=t38,arcade,0,40,<png> --menu-style remake --size WxH. In the title band (units 16-50
of the 480-unit height, the window's left half): T = columns lit in B (mean > 110: the title), S = columns lit in A where
A differs from B by > 60 (the switch). Overlapping lit columns = |T & S|: 0 passes (and the switch must be found).
Checked at 960x720, 1152x720, 1280x720, 1680x720 (4:3, 16:10, 16:9, 21:9); mutant (the switch right-aligned in the
column as before): 960x720 5 overlapping columns. Standard library only (8-bit RGB / RGBA PNGs as the game writes them).
"""
import struct, sys, zlib


def load(path):
    b = open(path, 'rb').read()
    assert b[:8] == b'\x89PNG\r\n\x1a\n', path
    i, idat, w = 8, b'', 0
    while i < len(b):
        n, t = struct.unpack('>I4s', b[i:i + 8])
        d = b[i + 8:i + 8 + n]
        if t == b'IHDR':
            w, h, depth, ctype = struct.unpack('>IIBB', d[:10])
            assert depth == 8 and ctype in (2, 6), 'only 8-bit RGB / RGBA'
            bpp = 3 if ctype == 2 else 4
        elif t == b'IDAT':
            idat += d
        i += 12 + n
    raw, stride, rows, prev = zlib.decompress(idat), w * bpp, [], bytearray(w * bpp)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            c = prev[x - bpp] if x >= bpp else 0
            up = prev[x]
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + up) & 255
            elif f == 3: line[x] = (line[x] + (a + up) // 2) & 255
            elif f == 4:
                p = a + up - c
                pa, pb, pc = abs(p - a), abs(p - up), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else up if pb <= pc else c)) & 255
        rows.append(line)
        prev = line
    return w, h, bpp, rows


def main(a_png, b_png):
    w, h, bpp, A = load(a_png)
    w2, h2, bpp2, B = load(b_png)
    assert (w, h) == (w2, h2), 'the two pictures differ in size'
    y0, y1 = int(16 * h / 480), int(50 * h / 480)
    T, S = set(), set()
    for y in range(y0, y1):
        ra, rb = A[y], B[y]
        for x in range(w // 2):
            pa, pb = ra[x * bpp:x * bpp + 3], rb[x * bpp2:x * bpp2 + 3]
            if sum(pb) / 3 > 110:
                T.add(x)
            if sum(pa) / 3 > 110 and max(abs(p - q) for p, q in zip(pa, pb)) > 60:
                S.add(x)
    ov = len(T & S)
    ok = ov == 0 and len(S) > 0
    gap = min(S) - max(T) if S and T else None
    print('%dx%d: title cols %d, switch cols %d, gap %s px, overlapping lit columns %d %s' % (
        w, h, len(T), len(S), gap, ov, 'PASS' if ok else 'FAIL'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2]))
