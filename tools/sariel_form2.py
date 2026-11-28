#!/usr/bin/env python3
"""Exact indexed A6 background plus bounded direct-colour particle tables.
All144 background signatures fit without quantization. Upload indices once;
pulse, hit flash and bomb changes only upload palettes. Retired first-form RAM.
"""
from pathlib import Path
import argparse
import struct
import numpy as np
from grp_to_bin import decode_grp
from sariel_to_bin import quads, rgb, indigo


def build(hdi):
    image,palette,size=decode_grp((hdi/'BOSS6_A6.GRP').read_bytes())
    if size!=(400,640): raise ValueError('expected 640x400 A6')
    palette=np.asarray(palette,dtype=np.int32)//17
    native=np.roll(quads(np.asarray(image,dtype=np.uint8)),-8,axis=0)
    base=np.unique(np.sort(native.reshape(-1,4),axis=-1),axis=0)
    variants=[]
    for mask in range(16):
        q=base.copy()
        for bit in range(4):
            if mask&(1<<bit): q[:,bit]=np.where(q[:,bit]==12,4,q[:,bit])
        variants.append(np.sort(q,axis=-1))
    samples=np.unique(np.concatenate(variants),axis=0)
    codes=np.arange(65536,dtype=np.uint16)
    tuples=np.sort(np.stack([(codes>>(i*4))&15 for i in range(4)],axis=-1),axis=-1)
    code=lambda q: (q.astype(np.uint16)*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16)
    lookup=np.full(65536,65535,dtype=np.uint16);mapping={int(c):i for i,c in enumerate(code(samples))}
    for i,c in enumerate(code(tuples)): lookup[i]=mapping.get(int(c),65535)
    colors=[];solids=[];background_palettes=[]
    background_count=1+len(base) # reserve transparent/backdrop index0, all image pixels opaque
    if background_count>208: raise ValueError('A6 exact background palette exceeds208 slots')
    base_codes=code(base);base_lookup={int(c):i+1 for i,c in enumerate(base_codes)}
    indices=np.array([base_lookup[int(c)] for c in code(np.sort(native,axis=-1)).reshape(-1)],dtype=np.uint8).tobytes()
    solid=np.repeat(np.arange(16,dtype=np.uint8)[:,None],4,axis=1)
    for r in range(11):
        for b in range(7):
            pal=palette.copy();pal[6]=(r,r,b)
            for flash,bomb in ((False,False),(True,False),(False,True),(True,True)):
                def resolve(q):
                    c=rgb(q,pal,flash)
                    return ((indigo(c) if bomb else c)|32768).astype('<u2').tobytes()
                colors.append(resolve(samples));solids.append(resolve(solid))
                background=np.frombuffer(resolve(base),dtype='<u2')&32767
                background_palettes.append(np.concatenate((np.zeros(1,dtype=np.uint16),background)).astype('<u2').tobytes())
    sections=[code(native).astype('<u2').tobytes(),lookup.astype('<u2').tobytes(),
              b''.join(colors),b''.join(solids),palette.astype(np.uint8).tobytes(),
              indices,b''.join(background_palettes)]
    offsets=[];end=64
    for section in sections: offsets.append(end);end+=len(section)
    if end>574810: raise ValueError('second form exceeds retired renderer storage')
    return struct.pack('<4s15I',b'SF22',end,320,200,len(samples),77,*offsets[:5],4,*offsets[5:],background_count,0)+b''.join(sections)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('hdi',type=Path);parser.add_argument('output',type=Path)
    args=parser.parse_args();data=build(args.hdi);args.output.write_bytes(data)
    print(f'Sariel second form: {len(data)} bytes, exact pulse/flash/bomb source colours')
