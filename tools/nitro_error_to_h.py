#!/usr/bin/env python3
"""Embed only the fallen Reimu illustration; runtime needs no NitroFS."""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image
from grp_to_bin import decode_grp


def resize_indices(image, size):
    # As in halve_dither(), palette entries are categorical coverage channels,
    # not scalar colors: interpolating index numbers would invent unrelated
    # colors between neighboring entries. Resize each one-hot channel instead.
    indices = np.asarray(image)
    coverage = np.stack([
        np.asarray(Image.fromarray((indices == index).astype(np.float32)).resize(
            size, Image.Resampling.BICUBIC))
        for index in range(16)
    ], axis=-1).astype(np.float64)
    # Cubic ringing can overshoot. Restore valid coverage before diffusion;
    # propagated quantization errors themselves must remain unclipped.
    np.clip(coverage, 0, 1, out=coverage)
    coverage /= coverage.sum(axis=-1, keepdims=True)
    width, height = size
    result = []
    for y in range(height):
        for x in range(width):
            chosen = int(np.argmax(coverage[y, x]))
            result.append(chosen)
            error = coverage[y, x].copy()
            error[chosen] -= 1
            if x + 1 < width:
                coverage[y, x + 1] += error * (7 / 16)
            if y + 1 < height:
                if x:
                    coverage[y + 1, x - 1] += error * (3 / 16)
                coverage[y + 1, x] += error * (5 / 16)
                if x + 1 < width:
                    coverage[y + 1, x + 1] += error * (1 / 16)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('grp', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    pixels, palette, _ = decode_grp(args.grp.read_bytes())
    image = Image.new('P', (len(pixels[0]), len(pixels)))
    image.putpalette([component for color in palette for component in color])
    image.putdata([pixel for row in pixels for pixel in row])
    bounds = image.convert('RGB').getbbox()
    if bounds is None:
        raise ValueError('game-over illustration is empty')
    image = image.crop(bounds)
    width, height = image.size
    scale = min(1, 240 / width, 160 / height)
    width, height = max(1, round(width * scale)), max(1, round(height * scale))
    data = resize_indices(image, (width, height))
    # One nibble per pixel, padded to a full halfword on each row.
    words = []
    for y in range(height):
        for x in range(0, width, 4):
            words.append(sum(data[y * width + x + i] << (i * 4)
                             for i in range(min(4, width - x))))
    colors = [(r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)
              for r, g, b in palette]
    lines = ['// Generated from GAME_O.GRP; cubic index coverage + Floyd-Steinberg.',
             '#pragma once', f'static constexpr int NitroError_width = {width};',
             f'static constexpr int NitroError_height = {height};',
             'static const unsigned short NitroError_palette[16] = {',
             '    ' + ', '.join(hex(color) for color in colors), '};',
             'static const unsigned short NitroError_pixels[] = {']
    for i in range(0, len(words), 16):
        lines.append('    ' + ', '.join(hex(word) for word in words[i:i + 16]) + ',')
    lines.extend(['};', ''])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text('\n'.join(lines))


if __name__ == '__main__':
    main()
