#!/usr/bin/env python3
"""Compose Konngara's entrance pages and downsample colors at build time.

KGI3 stores 17 opaque RGB555 palettes (normal, then 16 Siddham color steps)
and three 320x200 u16 color-ID maps. Only ordinary 2x2 downsampled rows are
stored; scrolling snaps to whole DS pixels without odd-row variants. Four-pixel
averages are resolved here, never on the DS. Black-in uses native DS brightness.
"""
from array import array
from pathlib import Path
import argparse
import struct
import sys

from grp_to_bin import decode_grp

WIDTH, HEIGHT, PAGES = 320, 200, 3
HEADER = struct.Struct('<4sHHHHI')


def source_pages(directory):
    def load(name):
        image, palette, size = decode_grp((directory / name).read_bytes())
        if size != (400, 640):
            raise ValueError(f'{name}: expected 640x400, got {size}')
        return image, palette

    scroll, _ = load('BOSS7_D1.GRP')
    arena, palette = load('BOSS8_A1.GRP')
    # The pan stops at y16; untouched y0..15 remains the scroll page.
    final = [row[:] for row in scroll[:16] + arena[16:]]
    for i in range(1, 5):
        overlay, _ = load(f'BOSS8_D{i}.GRP')
        for y, row in enumerate(overlay):
            for x, pixel in enumerate(row):
                if pixel != 15:  # GPF_COLORKEY, not color zero!
                    final[y][x] = pixel
    # GPF_PALETTE_SHOW on A1 is the most recent palette load before black-in;
    # the four color-keyed GRPs keep that hardware palette.
    rgb4 = bytes(c // 17 for color in palette for c in color)
    return (scroll, arena, final), rgb4


def build(directory):
    pages, palette = source_pages(directory)
    signatures, lookup, maps = [], {}, array('H')
    for image in pages:
        for y in range(0, HEIGHT*2, 2):
            row, below = image[y], image[y+1]
            for x in range(0, 640, 2):
                pixels = sorted((row[x], row[x + 1], below[x], below[x + 1]))
                signature = sum(p << (i * 4) for i, p in enumerate(pixels))
                if signature not in lookup:
                    lookup[signature] = len(signatures)
                    signatures.append(signature)
                maps.append(lookup[signature])
    if len(signatures) > 3876:  # C(16+4-1,4), all sorted four-color multisets
        raise ValueError('invalid signature dictionary')
    colors = array('H')
    for step in range(-1, 16):
        components = [list(palette[i:i+3]) for i in range(0, len(palette), 3)]
        if step >= 0:
            # Original post-decrement color-9 recoloring, not a whole-scene fade.
            components[9] = [max(target, 14-step) for target in (0, 9, 10)]
        for signature in signatures:
            sums = [sum(components[(signature >> (pixel*4)) & 15][c]*17//4
                        for pixel in range(4)) >> 3 for c in range(3)]
            colors.append(0x8000 | sums[0] | (sums[1] << 5) | (sums[2] << 10))
    if sys.byteorder != 'little':
        colors.byteswap()
        maps.byteswap()
    size = HEADER.size + len(colors)*2 + len(maps)*2
    return HEADER.pack(b'KGI3', WIDTH, HEIGHT, PAGES, len(signatures), size) + colors.tobytes() + maps.tobytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('assets', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = build(args.assets)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)
    print(f'Konngara intro: {len(data)} bytes, {struct.unpack_from("<H", data, 10)[0]} colors per baked palette')


if __name__ == '__main__':
    main()
