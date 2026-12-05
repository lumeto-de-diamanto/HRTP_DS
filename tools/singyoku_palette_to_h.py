#!/usr/bin/env python3
"""Bake SinGyoku's selective three-color entrance reveal, not a global fade."""
import argparse
from pathlib import Path
from grp_to_bin import decode_grp, pack_palette


def build(source):
    _, palette, _ = decode_grp(source.read_bytes())
    targets = pack_palette(palette)
    states = []
    for step in range(16):
        colors = []
        for index in (5, 9, 15):
            channels = [min((((targets[index] >> shift) & 31)*15+15)//31, step)*17 >> 3
                        for shift in (0, 5, 10)]
            colors.append(channels[0] | channels[1] << 5 | channels[2] << 10)
        states.append('    {' + ','.join(f'0x{color:04X}' for color in colors) + '},')
    return '\n'.join(['// Generated from BOSS1.GRP; selective colors5/9/15, RGB4 steps.',
                      '#pragma once', 'static const unsigned short Singyoku_entrance_colors[16][3] = {',
                      *states, '};', ''])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(build(args.source), encoding='ascii')
