#!/usr/bin/env python3
"""Extract the original ZUN Soft BFNT+ logo from TOUHOU.DAT."""
import argparse
from pathlib import Path
import struct

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = args.input.read_bytes()
    if len(data) < 80 or data[:5] != b'BFNT\x1a' or data[5] != 0x83:
        raise ValueError('expected a 16-color BFNT+ logo with palette')
    width, height, first, last = struct.unpack_from('<4H', data, 8)
    extension, record = struct.unpack_from('<2H', data, 28)
    if (width, height, first, last, extension, record) != (64, 16, 0, 15, 0, 0):
        raise ValueError('unsupported ZUN Soft logo dimensions/extended header')
    if len(data) != 80 + 16 * 64 * 16 // 2:
        raise ValueError('truncated or oversized ZUN Soft logo')
    palette = []
    for i in range(16):
        b, r, g = data[32 + i * 3:35 + i * 3]
        r, g, b = (((component >> 4) * 17) >> 3 for component in (r, g, b))
        palette.append(r | (g << 5) | (b << 10))
    frames = []
    for i in range(16):
        packed = data[80 + i * 512:80 + (i + 1) * 512]
        pixels = [n for byte in packed for n in (byte >> 4, byte & 15)]
        frames.append([pixels[y * 64:(y + 1) * 64] for y in range(16)])
    lines = ['// Generated from TOUHOU.DAT: original 16 logo patterns, unscaled.',
             '#pragma once', 'static const unsigned short StartupLogo_palette[16] = {',
             '    ' + ', '.join(hex(color) for color in palette), '};',
             'static const unsigned char StartupLogo_cels[16][16][64] = {']
    for frame in frames:
        lines.append('    {')
        for row in frame:
            lines.append('        {' + ', '.join(map(str, row)) + '},')
        lines.append('    },')
    lines.extend(['};', ''])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text('\n'.join(lines))


if __name__ == '__main__':
    main()
