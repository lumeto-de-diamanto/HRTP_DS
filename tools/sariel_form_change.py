#!/usr/bin/env python3
"""Independent-colour checkerboard transition. Never rewrite approved textures.

Reduced palette entries have lost their source-index provenance. Choose the
first sorted native quad matching BOTH approved normal/flash colours (and its
coverage class). Only the initial palette15 shake uses that representative.
The outgoing palette then stays fixed: incoming A5 uses its OWN direct colours,
not the outgoing arena's palette or a shared convergence ramp. A6 is handed to
the exact indexed combat renderer when gameplay resumes.
"""
from itertools import combinations_with_replacement
from pathlib import Path
import argparse
import struct
import numpy as np
from grp_to_bin import decode_grp
from sariel_to_bin import quads, rgb


def build(hdi, nitro):
    images=[];palettes=[]
    for arena in range(1,7):
        image,palette,size=decode_grp((hdi/f'BOSS6_A{arena}.GRP').read_bytes())
        if size!=(400,640): raise ValueError('expected 640x400 arena')
        images.append(np.asarray(image,dtype=np.uint8))
        palettes.append(np.asarray(palette,dtype=np.int32)//17)
    signatures=[];maps=[]
    for image in images[4:]:
        samples=quads(image)[8:,32:288]
        unique,indices=np.unique(np.sort(samples.reshape(-1,4),axis=-1),axis=0,return_inverse=True)
        if len(unique)>256: raise ValueError('transition signature map exceeds bytes')
        signatures.append(unique);maps.append(indices.astype(np.uint8).tobytes())
    candidates=np.asarray(list(combinations_with_replacement(range(16),4)),dtype=np.uint8)
    coverage=((candidates>=3)&(candidates<=5)).sum(axis=-1)
    codes=(candidates.astype(np.uint16)*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16)
    indexed=(nitro/'sariel_indexed.bin').read_bytes()
    a4=(nitro/'sariel_arena4.bin').read_bytes()[16:]
    art=(nitro/'sariel_art.bin').read_bytes();obj_offset=struct.unpack_from('<I',art,36)[0]
    obj=np.frombuffer(art,dtype='<u2',count=288,offset=obj_offset).reshape(2,144)
    obj_count=struct.unpack_from('<I',art,52)[0]
    old=[];representatives=[]
    target=palettes[4].copy();target[15]=0
    for arena in range(4):
        data=a4 if arena==3 else indexed;local=0 if arena==3 else arena
        approved=np.frombuffer(data,dtype='<u2',count=416,offset=32+local*832).reshape(2,208)
        classes=np.frombuffer(data,dtype=np.uint8,count=208,offset=32+(1 if arena==3 else 3)*832+local*208)
        palette=palettes[arena]
        normal=rgb(candidates,palette);flash=rgb(candidates,palette,True)
        lookup={};obj_lookup={}
        for i in range(len(candidates)):
            pair=(int(normal[i]),int(flash[i]))
            lookup.setdefault((*pair,int(coverage[i])),i);obj_lookup.setdefault(pair,i)
        selected=[0]*352
        # Index0 remains transparent/backdrop black, index1 remains opaque black.
        for i in range(2,208):
            selected[i]=lookup[(int(approved[0,i]),int(approved[1,i]),int(classes[i]))]
        if arena==0:
            for i in range(obj_count): selected[208+i]=obj_lookup[(int(obj[0,i]),int(obj[1,i]))]
        samples=candidates[selected];representatives.append(codes[selected].astype('<u2').tobytes())
        base=palette.copy();base[15]=0;white=base.copy();white[15]=15
        stages=[base,white]
        colors=np.stack([rgb(samples,p) for p in stages]);colors[:,:2]=0
        if arena: colors[:,208:]=0
        else: colors[:,208+obj_count:]=0
        old.append(colors.astype('<u2').tobytes())
    incoming=(rgb(signatures[0],target)|0x8000).astype('<u2').tobytes()
    final_palette=palettes[5].copy();final_palette[6]=0
    final=(rgb(signatures[1],final_palette)|0x8000).astype('<u2').tobytes()
    sections=[*maps,b''.join(old),incoming,final,b''.join(representatives),
              np.stack([*palettes[:4],target]).astype(np.uint8).tobytes()]
    offsets=[];end=64
    for section in sections: offsets.append(end);end+=len(section)
    if end>256000: raise ValueError('transition exceeds retired intro/first-form cache')
    return struct.pack('<4s15I',b'SFC2',end,256,192,len(signatures[0]),len(signatures[1]),*offsets,2,4,0)+b''.join(sections)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('hdi','nitro','output'): parser.add_argument(name,type=Path)
    args=parser.parse_args();data=build(args.hdi,args.nitro);args.output.write_bytes(data)
    print(f'Sariel form change: {len(data)} bytes, independent lookup tables in retired first-form RAM')
