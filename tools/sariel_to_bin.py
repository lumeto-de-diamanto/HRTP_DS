#!/usr/bin/env python3
"""Sariel GPU caches: Konngara-style source composition/2x2 averaging, done at
build time. No runtime native-page composition, colour reduction or drawn masks.
The source-derived alpha unions become256-colour shield/dress OBJ footprints.
"""
import argparse
from pathlib import Path
import struct
import numpy as np
from grp_to_bin import decode_grp
from mono_bmp_to_h import load_bmp

HEADER=struct.Struct('<4s23I')

def rgb(samples,palette,flash=False,inversion=0):
    pal=np.asarray(palette,dtype=np.int32)
    if flash: pal=pal.copy();pal[3:6]=15
    pal=((pal*(16-inversion)+pal[np.arange(16)^2]*inversion)*17)//16
    sums=(pal[samples]//4).sum(axis=-2)
    return ((sums[...,0]>>3)|((sums[...,1]>>3)<<5)|((sums[...,2]>>3)<<10)).astype(np.uint16)

def quads(image):
    return np.stack((image[::2,::2],image[::2,1::2],image[1::2,::2],image[1::2,1::2]),axis=-1)

def indigo(colors):
    c=colors.astype(np.int32)
    light=(77*(c&31)+150*((c>>5)&31)+29*((c>>10)&31)+128)>>8
    component=31-(19*light+15)//31
    return (component|(component<<5)|(31<<10)).astype(np.uint16)

def u16(data): return np.asarray(data,dtype='<u2').tobytes()

def build_arena3(hdi,packfile):
    image,palette,size=decode_grp((hdi/'BOSS6_A3.GRP').read_bytes())
    if size!=(400,640): raise ValueError('A3 must be640x400')
    image=np.asarray(image,dtype=np.uint8);palette=np.asarray(palette)//17
    raw=(packfile/'BOSS6_3.BOS').read_bytes();plane=1152
    bits=np.unpackbits(np.frombuffer(raw,dtype=np.uint8,count=plane*5,offset=64).reshape(5,96,12),axis=-1)
    region=image[192:288,280:376];mask=bits[0]==0
    region[mask]=sum(bits[n]<<(n-1) for n in range(1,5))[mask]
    samples=quads(image)[8:]
    native=(samples.astype(np.uint16)*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16).reshape(-1).tolist()
    # Lossless PackBits of native quads, not a reduced/hand-cleaned image.
    packed=bytearray();i=0
    while i<len(native):
        run=1
        while i+run<len(native) and native[i+run]==native[i] and run<128: run+=1
        if run>=3:
            packed.append(0x80|run-1);packed.extend(struct.pack('<H',native[i]));i+=run
        else:
            run=1
            while i+run<len(native) and run<128:
                if i+run+2<len(native) and native[i+run]==native[i+run+1]==native[i+run+2]: break
                run+=1
            packed.append(run-1);packed.extend(struct.pack('<'+'H'*run,*native[i:i+run]));i+=run
    codes=np.arange(65536,dtype=np.uint16)
    samples=np.stack([(codes>>(4*i))&15 for i in range(4)],axis=-1)
    normal=rgb(samples,palette);flash=rgb(samples,palette,True)
    pairs,indices=np.unique(np.stack((normal,flash),axis=-1),axis=0,return_inverse=True)
    colors=b''.join(u16(c|0x8000) for c in (pairs[:,0],pairs[:,1],indigo(pairs[:,0]),indigo(pairs[:,1])))
    solid=np.repeat(np.arange(16,dtype=np.uint8)[:,None],4,axis=1)
    palette_data=u16(np.stack((rgb(solid,palette),rgb(solid,palette,True))))
    codes_offset=40;colors_offset=codes_offset+65536*2;packed_offset=colors_offset+len(colors)
    palette_offset=packed_offset+len(packed)+(len(packed)&1)
    end=palette_offset+len(palette_data)
    if end>256000 or len(pairs)>3876: raise ValueError('A3 must fit the released intro-map cache')
    return struct.pack('<4s9I',b'SA31',end,len(pairs),codes_offset,colors_offset,packed_offset,len(packed),61440,palette_offset,0)+u16(indices)+colors+packed+bytes(len(packed)&1)+palette_data

def build(hdi,packfile,masks):
    images=[];palettes=[]
    for name in ('BOSS6_L.GRP','BOSS6_H.GRP','BOSS6_A1.GRP'):
        image,palette,size=decode_grp((hdi/name).read_bytes())
        if size!=(400,640): raise ValueError('Sariel requires640x400 pages')
        images.append(np.asarray(image,dtype=np.uint8));palettes.append(np.asarray(palette)//17)
    scroll=[]
    for i in (0,1):
        below=np.roll(images[i],-1,axis=0).copy()
        if i==1: below[-1]=images[0][0] # odd source wrap row399->uncopied L row0
        samples=np.stack((images[i][:,::2],images[i][:,1::2],below[:,::2],below[:,1::2]),axis=-1)
        scroll.append(np.stack((rgb(samples,palettes[1]),rgb(samples,palettes[2])),axis=-1))
    pairs=np.concatenate([p.reshape(-1,2) for p in scroll])
    unique,indices=np.unique(pairs,axis=0,return_inverse=True)
    if len(unique)>256: raise ValueError('scroll dictionary exceeds byte indices')
    scroll_maps=indices.astype(np.uint8).tobytes()
    scroll_palettes=u16(unique.T|0x8000)
    arena=quads(images[2])[8:]
    signatures=np.sort(arena,axis=-1).astype(np.uint16)
    codes=(signatures*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16)
    signatures,flash_map=np.unique(codes,return_inverse=True)
    sig_samples=np.stack([(signatures>>(4*i))&15 for i in range(4)],axis=-1)
    flash_palettes=b''.join(u16(rgb(sig_samples,palettes[2],inversion=i)|0x8000) for i in range(17))
    # Reuse the intro signature map for combat scenery; retain exact RGB, not
    # four redundant full-size images. Expansion is staged outside VBlank.
    normal=rgb(sig_samples,palettes[2]);flashed=rgb(sig_samples,palettes[2],True)
    worlds=b''.join(u16(c|0x8000) for c in (normal,flashed,indigo(normal),indigo(flashed)))
    frames=[];shield_samples=[];dress_samples=[]
    for name,left,top,bw,h,side in (('BOSS6_1.BOS',304,144,6,48,32),('BOSS6_3.BOS',280,192,12,96,64)):
        raw=(packfile/name).read_bytes();plane=bw*h
        if raw[:4]!=b'BOSS' or (raw[4],raw[6],raw[8])!=(bw,h,4) or len(raw)!=64+4*plane*5:
            raise ValueError('unexpected Sariel BOS extent')
        decoded=[];alpha=[]
        for cel in range(4):
            planes=np.frombuffer(raw,dtype=np.uint8,count=plane*5,offset=64+cel*plane*5).reshape(5,h,bw)
            bits=np.unpackbits(planes,axis=-1).reshape(5,h,bw*8)
            alpha.append(bits[0]==0)
            decoded.append(sum(bits[n].astype(np.uint8)<<(n-1) for n in range(1,5)))
        union=np.any(np.stack(alpha),axis=0)
        union=union.reshape(h//2,2,bw*4,2).any(axis=(1,3))
        page=images[2].copy();part=[]
        for put in range(8):
            if put:
                cel=put%4;region=page[top:top+h,left:left+bw*8];region[alpha[cel]]=decoded[cel][alpha[cel]]
            samples=quads(page[top:top+h,left:left+bw*8])
            if name=='BOSS6_1.BOS': shield_samples.append(samples.copy())
            else: dress_samples.append(samples.copy())
            part.append((np.stack((rgb(samples,palettes[2]),rgb(samples,palettes[2],True)),axis=-1),union,side))
        frames.append(part)
    obj_pairs=np.concatenate([colors[mask] for part in frames for colors,mask,_ in part])
    obj_colors=np.unique(obj_pairs,axis=0)
    if len(obj_colors)>144: raise ValueError('Sariel OBJ palette exceeds reserved112..255')
    obj_lookup={tuple(map(int,p)):112+i for i,p in enumerate(obj_colors)}
    obj_palettes=np.zeros((2,144),dtype=np.uint16);obj_palettes[:,:len(obj_colors)]=obj_colors.T
    textures=[]
    for part in frames:
        payload=bytearray()
        for colors,mask,side in part:
            texture=np.zeros((side,side),dtype=np.uint8)
            for y,x in zip(*np.nonzero(mask)): texture[y,x]=obj_lookup[tuple(map(int,colors[y,x]))]
            payload+=texture.reshape(side//8,8,side//8,8).transpose(0,2,1,3).tobytes()
        textures.append(bytes(payload))
    image,w,h=load_bmp(masks)
    if (w,h)!=(80,8): raise ValueError('unexpected source interleave sheet')
    mask_data=bytes(sum(image[y][cel*8+x]<<(7-x) for x in range(8)) for cel in range(3) for y in range(8))
    sections=[scroll_maps,scroll_palettes,u16(flash_map),flash_palettes,worlds,u16(obj_palettes),*textures,mask_data]
    offsets=[];end=HEADER.size
    for section in sections: offsets.append(end);end+=len(section)
    fields=[end,len(unique),len(signatures),*offsets,len(obj_colors),320,192,400,8,24,48]
    fields+=([0]*(23-len(fields)))
    raw_samples=np.repeat(np.arange(16,dtype=np.uint8)[:,None],4,axis=1)
    raw_palettes=u16(np.stack((rgb(raw_samples,palettes[2]),rgb(raw_samples,palettes[2],True))))
    # Wand is a bounded RGB background patch: another64x64 OBJ would exceed
    # addressable OBJ VRAM and its exact colour pairs exceed the shared palette.
    raw=(packfile/'BOSS6_2.BOS').read_bytes();plane=12*96
    if raw[:4]!=b'BOSS' or (raw[4],raw[6],raw[8])!=(12,96,2) or len(raw)!=64+2*plane*5:
        raise ValueError('expected two96x96 wand cels')
    region=images[2][48:144,296:392].copy();wand=[];wand_samples=[]
    for pose in range(3):
        if pose:
            bits=np.unpackbits(np.frombuffer(raw,dtype=np.uint8,count=plane*5,offset=64+(pose-1)*plane*5).reshape(5,96,12),axis=-1)
            alpha=bits[0]==0
            region[alpha]=sum(bits[n]<<(n-1) for n in range(1,5))[alpha]
        wand_samples.append(quads(region).copy())
        normal=rgb(quads(region),palettes[2]);flash=rgb(quads(region),palettes[2],True)
        wand.append(b''.join(u16(c|0x8000) for c in (normal,flash,indigo(normal),indigo(flash))))
    wand=b''.join(wand)
    grc=(packfile/'BOSS6GR1.GRC').read_bytes()
    if struct.unpack_from('<4shhB',grc)!=(b'GRCG',4,32,6) or len(grc)!=832:
        raise ValueError('expected six32x32 vortex/debris masks')
    vortex=bytearray()
    for cel in range(3):
        source=np.unpackbits(np.frombuffer(grc,dtype=np.uint8,count=128,offset=64+cel*128).reshape(32,4),axis=-1)
        for shift in range(4):
            area=np.zeros((34,34),dtype=np.uint8);dy,dx=shift//2,shift%2
            area[dy:dy+32,dx:dx+32]=source
            vortex.extend((quads(area)*np.array([1,2,4,8])).sum(axis=-1).astype(np.uint8).tobytes())
    # Vortices share the same native quad/RGB dictionary as birds.
    fields[19:23]=[end+64,end+64+len(wand),end+64+len(wand)+len(vortex),0]
    base=b''.join(sections)+raw_palettes+wand+vortex
    # Native quad codes let bounded GRC footprints overlap in source space.
    # Exhaustive RGB lookup avoids per-frame palette math or native arena work.
    samples=np.concatenate([arena.reshape(-1,4),*[s.reshape(-1,4) for s in shield_samples+wand_samples+dress_samples]])
    native=u16((samples.astype(np.uint16)*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16))
    codes=np.arange(65536,dtype=np.uint16)
    samples=np.stack([(codes>>(4*i))&15 for i in range(4)],axis=-1)
    normal=rgb(samples,palettes[2]);flash=rgb(samples,palettes[2],True)
    pairs,indices=np.unique(np.stack((normal,flash),axis=-1),axis=0,return_inverse=True)
    if len(pairs)>3876: raise ValueError('exact RGB-pair dictionary exceeds signature bound')
    codes_map=u16(indices)
    colors=b''.join(u16(c|0x8000) for c in (pairs[:,0],pairs[:,1],indigo(pairs[:,0]),indigo(pairs[:,1])))
    fields[22]=len(pairs)
    cels=[]
    for name,count in (('BOSS6GR2.GRC',8),('BOSS6GR3.GRC',2)):
        raw=(packfile/name).read_bytes()
        if struct.unpack_from('<4shhB',raw)!=(b'GRCG',4,32,count) or len(raw)!=64+count*128:
            raise ValueError('unexpected bird/star GRC extent')
        source=np.unpackbits(np.frombuffer(raw,dtype=np.uint8,offset=64).reshape(count,32,4),axis=-1)
        for cel in range(count):
            # Original hatch cels accumulate over the egg before flight.
            cels.append(np.any(source[:cel+1],axis=0) if name=='BOSS6GR2.GRC' and 1<=cel<=5 else source[cel])
    masks=bytearray()
    for source in cels:
        for shift in range(4):
            area=np.zeros((34,34),dtype=np.uint8);dy,dx=shift//2,shift%2
            area[dy:dy+32,dx:dx+32]=source
            masks.extend((quads(area)*np.array([1,2,4,8])).sum(axis=-1).astype(np.uint8).tobytes())
    color_offset=32+len(native)+len(codes_map);mask_offset=color_offset+len(colors);end=mask_offset+len(masks)
    birds=struct.pack('<4s7I',b'SBR2',end,len(native)//2,color_offset,mask_offset,10,17,4)+native+codes_map+colors+masks
    # First arena handoff: A2's unchanged source palette shares the existing
    # exhaustive quad dictionary. The source puts dress cel0 after GRP copy.
    arena2,palette,size=decode_grp((hdi/'BOSS6_A2.GRP').read_bytes())
    if size!=(400,640) or not np.array_equal(np.asarray(palette)//17,palettes[2]):
        raise ValueError('A2 must match the source first-form palette/extent')
    arena2=np.asarray(arena2,dtype=np.uint8)
    raw=(packfile/'BOSS6_3.BOS').read_bytes();plane=12*96
    bits=np.unpackbits(np.frombuffer(raw,dtype=np.uint8,count=plane*5,offset=64).reshape(5,96,12),axis=-1)
    opaque=bits[0]==0;region=arena2[192:288,280:376]
    region[opaque]=sum(bits[n]<<(n-1) for n in range(1,5))[opaque]
    samples=quads(arena2)[8:]
    arena2=u16((samples.astype(np.uint16)*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16))
    alpha=b''.join(bytes(v^255 for v in raw[64+cel*plane*5:64+cel*plane*5+plane]) for cel in range(4))
    extra=bytearray()
    for name,plane,count in (('BOSS6_1.BOS',288,4),('BOSS6_2.BOS',1152,2)):
        raw=(packfile/name).read_bytes()
        extra.extend(v^255 for cel in range(count) for v in raw[64+cel*plane*5:64+cel*plane*5+plane])
    shapes,w,h=load_bmp(Path(__file__).resolve().parents[1]/'assets/sprites/shape8x8.bmp')
    if (w,h)!=(56,8): raise ValueError('expected original seven8x8 shapes')
    extra.extend(sum(shapes[y][cel*8+x]<<(7-x) for x in range(8)) for cel in (1,2) for y in range(8))
    extra_offset=32+len(arena2)+len(alpha)
    transition=struct.pack('<4s7I',b'SAT2',extra_offset+len(extra),61440,32,32+len(arena2),1152,4,extra_offset)+arena2+alpha+extra
    fields[0]=HEADER.size+len(base)+len(birds)+len(transition)
    if fields[0]+393216>1400000: raise ValueError('Sariel exceeds DS resident-audio heap budget')
    return HEADER.pack(b'SRA7',*fields)+base+birds+transition

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('hdi','packfile','masks','output'): parser.add_argument(name,type=Path)
    args=parser.parse_args();data=build(args.hdi,args.packfile,args.masks)
    args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_bytes(data)
    arena3=build_arena3(args.hdi,args.packfile);args.output.with_name('sariel_arena3.bin').write_bytes(arena3)
    fields=HEADER.unpack_from(data)
    print(f'Sariel GPU cache: {len(data)} bytes; {fields[2]} scroll colors, {fields[3]} flash signatures, {fields[13]} exact OBJ colors; source-derived shield/dress256-colour cels')
    print(f'Sariel A3 cache: {len(arena3)} bytes, preloaded into the released256000-byte intro maps; no additional resident allocation')
