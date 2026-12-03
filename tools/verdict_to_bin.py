#!/usr/bin/env python3
"""Center the complete ENDM_A portrait in 256x384, unscaled, with dim colors."""
import argparse
from pathlib import Path
import struct

import numpy as np
from grp_to_bin import decode_grp


def build(data):
    pixels, palette, shape = decode_grp(data)
    if shape != (400, 640):
        raise ValueError('expected a 640x400 ENDM_A picture')
    pixels = np.asarray(pixels, dtype=np.uint8)
    rgb = np.asarray(palette, dtype=np.uint8)
    ys, xs = np.nonzero(np.any(rgb[pixels] != 0, axis=2))
    if not len(xs):
        raise ValueError('empty verdict portrait')
    left, top, right, bottom = int(xs.min()), int(ys.min()), int(xs.max())+1, int(ys.max())+1
    width, height = right-left, bottom-top
    if width > 256 or height > 384:
        raise ValueError('complete unscaled verdict portrait does not fit 256x384')
    black = next((i for i, color in enumerate(palette) if not any(color)), None)
    if black is None:
        raise ValueError('verdict portrait needs a black backdrop')
    out = np.full((384, 256), black, dtype=np.uint8)
    x, y = (256-width)//2, (384-height)//2
    out[y:y+height, x:x+width] = pixels[top:bottom, left:right]
    flat = out.reshape(-1)
    packed = (flat[0::2] | flat[1::2] << 4).tobytes()
    # Quarter-bright RGB555 leaves both white statistics and red verdict ink
    # legible. Original source pixels/palette indices are never resampled.
    colors = [(r >> 5) | ((g >> 5) << 5) | ((b >> 5) << 10) for r, g, b in palette]
    size = 24+32+len(packed)
    return (struct.pack('<8s6HI', b'HRVART1\0', 256, 384, width, height, x, y, size)
            + struct.pack('<16H', *colors) + packed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = build(args.input.read_bytes())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)


if __name__ == '__main__':
    main()
