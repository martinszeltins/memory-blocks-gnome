#!/usr/bin/env python3
"""Regenerate the game's assets from the original files.

usage: extract_assets.py BLOCKS.EXE vgasys.fon PROJECT_DIR

Sprites are rebuilt from BLOCKS.EXE exactly as the original draws them:
tenth-of-a-millimetre polygon tables scaled to 96 dpi, then FillRgn, LineTo and
StretchBlt.  Output, one row of 63x75 cells per colour mode:
  flip0..3  face00..31  remove0..4
The status bar font is Wine's "System" bitmap font (vgasys.fon, LGPL-2.1+).
"""
import struct, sys, os
from PIL import Image

HORZRES, HORZSIZE, VERTRES, VERTSIZE = 1920, 508, 1080, 286   # 96 dpi
sx = lambda v: v * HORZRES // (HORZSIZE * 10)
sy = lambda v: v * VERTRES // (VERTSIZE * 10)
BLACK, WHITE, CYAN = (0, 0, 0), (255, 255, 255), (0, 255, 255)
YELLOW, OLIVE = (255, 255, 0), (192, 192, 0)
FLIP = [0x79a, 0x7cc, 0x7fe, 0x830, 0x862]
REMOVE = [0x8c4, 0x8f6, 0x928, 0x95a, 0x98c]



class Exe:
    def __init__(self, path):
        self.d = d = open(path, 'rb').read()
        w = lambda o: struct.unpack_from('<H', d, o)[0]
        ne = struct.unpack_from('<I', d, 0x3c)[0]
        al = w(ne + 0x32)
        st = ne + w(ne + 0x22)
        self.data = w(st + 8) << al
        rt = ne + w(ne + 0x24)
        sh = w(rt)
        p = rt + 2
        self.res = {}
        while w(p):
            t, n = w(p) & 0x7fff, w(p + 2)
            p += 8
            for _ in range(n):
                self.res[t, w(p + 6) & 0x7fff] = d[w(p) << sh:(w(p) + w(p + 2)) << sh]
                p += 12

    def polys(self, a):
        v = struct.unpack_from('<24h', self.d, self.data + a + 2)
        P = [[[sx(v[k * 8 + 2 * i]), sy(v[k * 8 + 2 * i + 1])] for i in range(4)] for k in range(3)]
        if a in (0x79a, 0x862):         # original forces a 45 degree bevel here
            for q in P[:2]:
                b = min(P[0][0][0] - P[0][1][0], P[0][1][1] - P[0][0][1])
                q[1] = [q[0][0] - b, q[0][1] + b]
                q[2] = [q[3][0] - b, q[3][1] + b]
        return P

    def bitmap(self, n):
        b = self.res[2, n]
        w, h, _, bpp = struct.unpack_from('<iiHH', b, 4)
        used = struct.unpack_from('<I', b, 32)[0] or 1 << bpp
        pal = [tuple(b[40 + 4 * i + 2 - c] for c in range(3)) for i in range(used)]
        off, stride = 40 + 4 * used, (w * bpp + 31) // 32 * 4
        px = lambda x, y: pal[b[off + (h - 1 - y) * stride + x * bpp // 8] >> (8 - bpp - x * bpp % 8) & (1 << bpp) - 1]
        return [[px(x, y) for x in range(w)] for y in range(h)]


def fill(im, poly, col):
    """Region scan conversion: edges [ymin, ymax), pixels [left, right)."""
    e = [(poly[i], poly[(i + 1) % 4]) for i in range(4)]
    for y in range(im.height):
        xs = []
        for (x0, y0), (x1, y1) in e:
            if y0 > y1: x0, y0, x1, y1 = x1, y1, x0, y0
            if y0 <= y < y1:
                n, dn = (y - y0) * (x1 - x0), y1 - y0
                xs.append(x0 + -(-n // dn))
        xs.sort()
        for a, b in zip(xs[::2], xs[1::2]):
            for x in range(max(a, 0), min(b, im.width)): im.putpixel((x, y), col)


def line(im, p, q):
    (x, y), (x1, y1) = p, q
    dx, dy = abs(x1 - x), abs(y1 - y)
    ix, iy = (x1 > x) - (x1 < x), (y1 > y) - (y1 < y)
    major = dx >= dy
    a, b = (dx, dy) if major else (dy, dx)
    err = 2 * b - a
    # GDI resolves exact ties toward the smaller coordinate, whichever end it starts from
    bias = 1 if (iy < 0 if major else ix < 0) else 0
    for _ in range(a):
        if x < im.width and y < im.height: im.putpixel((x, y), BLACK)
        if err + bias > 0:
            if major: y += iy
            else: x += ix
            err += 2 * b - 2 * a
        else: err += 2 * b
        if major: x += ix
        else: y += iy


def stretch(src, dw, dh):
    """StretchBlt in BLACKONWHITE mode: when a row shrinks, the pixels that
    land on the same column are ANDed; growing rows sample at pixel centres."""
    sw, sh = len(src[0]), len(src)
    X, i, err = [[] for _ in range(dw)], 0, 2 * dw - sw
    for k in range(sw):
        X[i].append(k)
        if err > 0:
            i += 1
            err += 2 * dw - 2 * sw
        else: err += 2 * dw
    res = []
    for j in range(dh):
        line_, row = src[(2 * j + 1) * sh // (2 * dh)], []
        for xs in X:
            v = [255] * 3
            for x in xs: v = [a & b for a, b in zip(v, line_[x])]
            row.append(tuple(v))
        res.append(row)
    return res


def sprites(exe):
    out = {}
    W, H = sx(167), sy(200)
    rx, ry, rw, rh = sx(30), sy(27), sx(118), sy(118)
    for mode, bg, side, first in (('color', CYAN, OLIVE, 1), ('mono', WHITE, WHITE, 101)):
        def block(a):
            im = Image.new('RGB', (W, H), bg)
            top = YELLOW if mode == 'color' and 0x79a <= a < 0x830 else WHITE
            for poly, col in zip(exe.polys(a), (side, side, top)):
                fill(im, poly, col)
                for i in range(4): line(im, poly[i], poly[(i + 1) % 4])
            return im
        for i, a in enumerate(FLIP[:4]): out[mode, f'flip{i}'] = block(a)
        for i, a in enumerate(REMOVE): out[mode, f'remove{i}'] = block(a)
        for n in range(32):
            im = block(0x862)
            for y, row in enumerate(stretch(exe.bitmap(first + n), rw, rh)):
                for x, c in enumerate(row): im.putpixel((rx + x, ry + y), c)
            out[mode, f'face{n:02d}'] = im
        out[mode, 'gone'] = Image.new('RGB', (W, H), bg)
    return out


def icon_svg(exe):
    """Icon 2: the 16 colour version, traced pixel run by pixel run."""
    b = exe.res[3, 2]
    pal = ['#%02x%02x%02x' % (b[42 + 4 * i], b[41 + 4 * i], b[40 + 4 * i]) for i in range(16)]
    xor, mask = 40 + 64, 40 + 64 + 32 * 16
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" '
           'viewBox="0 0 32 32" shape-rendering="crispEdges">']
    for y in range(32):
        r = 31 - y
        row = [None if b[mask + r * 4 + x // 8] >> (7 - x % 8) & 1 else
               pal[b[xor + r * 16 + x // 2] >> (0 if x & 1 else 4) & 15] for x in range(32)]
        x = 0
        while x < 32:
            n = x
            while n < 32 and row[n] == row[x]: n += 1
            if row[x]: out.append(f'<path fill="{row[x]}" d="M{x} {y}h{n - x}v1H{x}z"/>')
            x = n
    return '\n'.join(out + ['</svg>', ''])


def font_header(path):
    d = open(path, 'rb').read()
    w = lambda o: struct.unpack_from('<H', d, o)[0]
    ne = struct.unpack_from('<I', d, 0x3c)[0]
    p = ne + w(ne + 0x24)
    sh, p = w(p), p + 2
    while w(p) != 0x8008: p += 8 + 12 * w(p + 2)            # RT_FONT
    f = d[w(p + 8) << sh:]
    h, first = struct.unpack_from('<H', f, 88)[0], f[95]
    out = ['/* Generated by tools/extract_assets.py from Wine\'s vgasys.fon ("System").',
           ' * Copyright (C) 2004 Huw D M Davies, Dmitry Timoshkov.  LGPL-2.1-or-later. */',
           '#pragma once', '#include <stdint.h>', '', f'#define SYSFONT_HEIGHT {h}',
           '#define SYSFONT_FIRST 32', '#define SYSFONT_LAST 126', '',
           'static const struct { uint8_t width; uint16_t rows[SYSFONT_HEIGHT]; } sysfont[] = {']
    for c in range(32, 127):
        gw, off = struct.unpack_from('<HI', f, 148 + 6 * (c - first))
        rows = [sum(f[off + k * h + y] << (8 * (1 - k)) for k in range(min(2, (gw + 7) // 8))) for y in range(h)]
        out.append(f'  {{ {gw}, {{ ' + ', '.join(f'0x{r:04x}' for r in rows) + ' } }, /* '
                   + (chr(c) if chr(c) not in '*/\\' else hex(c)) + ' */')
    return '\n'.join(out + ['};', ''])


if __name__ == '__main__':
    exe, dst = Exe(sys.argv[1]), sys.argv[3]
    S = sprites(exe)
    names = [f'flip{i}' for i in range(4)] + [f'face{i:02d}' for i in range(32)] + [f'remove{i}' for i in range(5)]
    for mode in ('color', 'mono'):
        im = Image.new('RGB', (63 * len(names), 75))
        for i, n in enumerate(names): im.paste(S[mode, n], (63 * i, 0))
        im.save(f'{dst}/src/assets/{mode}.png', optimize=True)
    open(f'{dst}/src/sysfont.h', 'w').write(font_header(sys.argv[2]))
    open(f'{dst}/data/icons/hicolor/scalable/apps/lv.martinsz.MemoryBlocks.svg', 'w').write(icon_svg(exe))
