#!/usr/bin/env python3
"""Source-only Sariel leaf masks: any native 2x2 ink becomes an opaque DS pixel."""
import argparse
from pathlib import Path
from mono_bmp_to_h import load_bmp


def build(sprites, packfile):
    small=[]
    for name in ('leaf_s.bmp', 'leaf_l.bmp', 'leaf_r.bmp'):
        image,w,h=load_bmp(sprites/name)
        if (w,h)!=(8,8):
            raise ValueError(f'{name}: expected 8x8 source mask')
        small.append([int(any(image[y*2+dy][x*2+dx] for dy in range(2) for dx in range(2)))
                      for y in range(4) for x in range(4)])
    raw=(packfile/'BOSS6GR4.GRC').read_bytes()
    if len(raw)!=448 or raw[:4]!=b'GRCG':
        raise ValueError('unexpected BOSS6GR4.GRC layout')
    splash=[]
    for cel in range(3):
        splash.append([int(any(raw[64+cel*128+(y*2+dy)*4+(x*2+dx)//8] & (128>>((x*2+dx)%8))
                               for dy in range(2) for dx in range(2))) for y in range(16) for x in range(16)])
    lines=['// Generated from retained ReC98 leaf BMPs and original BOSS6GR4.GRC; do not edit.',
           '// Binary coverage only: opaque white ink, never background mixing.', '#pragma once', '']
    for name,cels in (('SarielLeaf',small),('SarielLeafSplash',splash)):
        lines.append(f'static const unsigned char {name}_cels[3][{len(cels[0])}] = {{')
        lines.extend('    {'+', '.join(map(str,cel))+'},' for cel in cels)
        lines.extend(('};',''))
    return '\n'.join(lines)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sprites',type=Path)
    parser.add_argument('packfile',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    text=build(args.sprites,args.packfile)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(text,encoding='ascii')
