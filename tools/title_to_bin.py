#!/usr/bin/env python3
"""Native-size redrawn title, custom yin-yang orb, selected-HDI menu frame."""
import argparse
from pathlib import Path
import struct

import numpy as np
from PIL import Image, ImageFilter
from grp_to_bin import decode_grp

ORB_SOURCE = 512
ORB_REDS = np.array((0, 32, 64, 112), dtype=np.int16)


def image(path):
    pixels, palette, _ = decode_grp(path.read_bytes())
    result = Image.new('P', (len(pixels[0]), len(pixels)))
    result.putpalette([c for rgb in palette for c in rgb])
    result.putdata([v for row in pixels for v in row])
    colors = [(r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) for r, g, b in palette]
    return result, colors


def packed(pixels):
    return bytes(pixels[i] | (pixels[i + 1] << 4) for i in range(0, len(pixels), 2))


def lettering():
    result = Image.new('L', (256, 192))
    masters = []
    for name in ('title_kanji.pgm', 'title_latin.pgm'):
        with Image.open(Path('assets/fonts') / name) as master:
            if master.mode != 'L' or master.width > 240:
                raise ValueError(f'Invalid native-size title lettering: {name}')
            if not set(master.getdata()) <= {0, 255}:
                raise ValueError(f'Title lettering must be monochrome: {name}')
            masters.append(master.copy())
    top = (192 - sum(master.height for master in masters) - 5) // 2
    for master in masters:
        result.paste(master, ((256 - master.width) // 2, top))
        top += master.height + 5
    # Stationary, hinted 1-bit type with a one-native-pixel opaque black border.
    outline = result.filter(ImageFilter.MaxFilter(3))
    ink, edge = np.asarray(result, dtype=np.uint16), np.asarray(outline)
    return np.where(edge, 1 + (ink * 31 + 127) // 255, 0).astype(np.uint8).tobytes()


def orb_texture():
    # ONE high-resolution texture. Runtime BG3 performs all rotation and
    # non-integer downscaling; no pre-rendered angles or frame sequence.
    y, x = np.mgrid[:ORB_SOURCE, :ORB_SOURCE].astype(np.float32)
    x = (x + .5) * 2 / ORB_SOURCE - 1
    y = (y + .5) * 2 / ORB_SOURCE - 1
    radius_squared = x*x + y*y
    radius = np.sqrt(radius_squared)
    shadow_radius = np.maximum(0, 2*radius - .98)  # half-width radial shadow
    light = np.sqrt(np.maximum(0, 1 - (shadow_radius/.98)**2))
    lit = 112 * (.48 + .52*light)
    bright = x < 0
    upper, lower = radius_squared + .95*y, radius_squared - .95*y
    bright = np.where(upper < 0, True, bright)
    bright = np.where(lower < 0, False, bright)
    eye = .475**2 - (.98*.05)**2  # 5% of the orb's diameter
    bright = np.where(upper + eye < 0, False, bright)
    bright = np.where(lower + eye < 0, True, bright)
    red = np.where(bright, lit, 0)  # dark half is genuinely black
    red = np.where(radius > .94, 32, red)  # inward rim overlaps the lobe tips
    red = np.where(radius < .98, red, 0).astype(np.uint8)
    indices = np.abs(red[..., None].astype(np.int16) - ORB_REDS).argmin(axis=2).astype(np.uint8)
    groups = indices.reshape(-1, 4)
    return (groups[:, 0] | groups[:, 1] << 2 | groups[:, 2] << 4 | groups[:, 3] << 6).tobytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    menu, menu_colors = image(args.directory / 'OP_WIN.GRP')
    title_pixels = lettering()
    # RGB555 quantization of #000000, #200000, #400000, #700000; no other orb hues.
    colors = [0] + [value | (value << 5) | (value << 10) for value in range(32)]
    colors += [int(red) >> 3 for red in ORB_REDS]
    colors += [0] * (256 - len(colors))
    # Include the original 1996 ZUN notice below the box. Index 15 was the
    # original color key, not a white rectangle behind that notice.
    menu_pixels = [0 if pixel==15 else pixel for pixel in menu.crop((210, 245, 418, 399)).getdata()]
    static = struct.pack('<256H', *colors) + title_pixels
    static += struct.pack('<16H', *menu_colors) + packed(menu_pixels)
    texture = orb_texture()
    size = 28 + len(static) + len(texture)
    header = struct.pack('<8s8HI', b'HTITLE5\0', 256, 192, 208, 154, ORB_SOURCE, ORB_SOURCE,
                         1, 2, size)  # one texture, packed 2bpp
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open('wb') as output:
        output.write(header)
        output.write(static)
        output.write(texture)


if __name__ == '__main__':
    main()
