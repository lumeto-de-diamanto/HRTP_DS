"""Build-only paired-palette reduction and deterministic, anchored error diffusion.

Flash coverage (0..4 native samples) is categorical: clustering and diffusion
never move a pixel into another coverage class. Index0 is ONLY four COL_AIR
samples; index1 is opaque black. No runtime quantization or gameplay RNG.
"""
from pathlib import Path
import struct
import numpy as np
from grp_to_bin import decode_grp
from sariel_to_bin import quads, rgb

COLORS=208
RECTS=((152,64,24,24),(136,88,56,48),(144,16,56,48))

def channels(values):
    return np.stack([(values>>(5*c))&31 for c in range(3)],axis=-1).astype(np.int64)

def source_entries(hdi,packfile,arena,initial_dress=False):
    image,palette,_=decode_grp((hdi/f'BOSS6_A{arena+1}.GRP').read_bytes())
    image=np.asarray(image,dtype=np.uint8);palette=np.asarray(palette)//17
    def put(page,name,cel,left,top):
        raw=(packfile/name).read_bytes();bw,h=raw[4],raw[6];plane=bw*h
        bits=np.unpackbits(np.frombuffer(raw,dtype=np.uint8,count=plane*5,offset=64+cel*plane*5).reshape(5,h,bw),axis=-1)
        mask=bits[0]==0;region=page[top:top+h,left:left+bw*8]
        region[mask]=sum(bits[n]<<(n-1) for n in range(1,5))[mask]
    if arena or initial_dress: put(image,'BOSS6_3.BOS',0,280,192)
    entries=[quads(image)[8:]]
    for name,left,top,part,poses in (('BOSS6_1.BOS',304,144,0,8),('BOSS6_3.BOS',280,192,1,8),('BOSS6_2.BOS',296,48,2,3)):
        page=image.copy();x,y,w,h=RECTS[part]
        for pose in range(poses):
            if pose: put(page,name,pose-1 if part==2 else pose%4,left,top)
            entries.append(quads(page)[8:][y:y+h,x:x+w].copy())
    entries.append(quads(image)[:8].copy()) # source rows0..15, outside the approved viewport
    return entries,palette

def features(samples,palette):
    normal=rgb(samples,palette);flash=rgb(samples,palette,True)
    values=np.concatenate((channels(normal),channels(flash)),axis=-1)
    coverage=((samples>=3)&(samples<=5)).sum(axis=-1).astype(np.int64)
    coverage[np.all(samples==12,axis=-1)]=-1
    return values,coverage

def palette_for(entries,palette):
    values=[]
    for samples in entries:
        v,c=features(samples,palette);values.append(np.concatenate((v.reshape(-1,6),c.reshape(-1,1)),axis=-1))
    unique,weights=np.unique(np.concatenate(values),axis=0,return_counts=True)
    # Weighted six-dimensional median cut; source-pair medoids retain exact
    # source flash semantics instead of inventing a hue during clustering.
    boxes=[np.flatnonzero(unique[:,6]==c) for c in range(5)]
    boxes=[b for b in boxes if len(b)]
    def score(b):
        v=unique[b,:6];w=weights[b];mean=np.average(v,axis=0,weights=w)
        return float((((v-mean)**2)*w[:,None]).sum()) if len(b)>1 else -1
    while len(boxes)<COLORS-2:
        at=max(range(len(boxes)),key=lambda i:(score(boxes[i]),-i));b=boxes[at]
        if len(b)<2: break
        axis=int(np.argmax(np.ptp(unique[b,:6],axis=0)))
        order=b[np.argsort(unique[b,axis],kind='stable')]
        split=int(np.searchsorted(np.cumsum(weights[order]),weights[order].sum()/2))+1
        split=min(max(split,1),len(order)-1);boxes[at:at+1]=[order[:split],order[split:]]
    result=[np.zeros(6,dtype=np.int64),np.zeros(6,dtype=np.int64)];classes=[255,0]
    for b in boxes:
        mean=np.average(unique[b,:6],axis=0,weights=weights[b])
        medoid=b[int(np.argmin(((unique[b,:6]-mean)**2).sum(axis=1)))]
        result.append(unique[medoid,:6]);classes.append(int(unique[medoid,6]))
    while len(result)<COLORS: result.append(result[1]);classes.append(0)
    return np.stack(result),np.asarray(classes,dtype=np.uint8)

def dither(samples,palette,colors,classes):
    values,coverage=features(samples,palette);height,width=coverage.shape
    output=np.zeros((height,width),dtype=np.uint8)
    candidates=[np.flatnonzero(classes==c) for c in range(5)]
    scaled=colors*256
    # Reset diffusion at fixed world8x8 boundaries. This makes cached BOS
    # patches stable across animation, camera movement, pauses and hit flashes.
    for ty in range(0,height,8):
        for tx in range(0,width,8):
            error=np.zeros((8,8,6),dtype=np.int64)
            for y in range(min(8,height-ty)):
                direction=1 if y%2==0 else -1
                for x in (range(min(8,width-tx)) if direction==1 else range(min(8,width-tx)-1,-1,-1)):
                    c=int(coverage[ty+y,tx+x])
                    if c<0: continue
                    original=values[ty+y,tx+x]
                    if not original.any(): output[ty+y,tx+x]=1;continue
                    target=original*256+error[y,x]
                    ids=candidates[c];dist=((scaled[ids]-target)**2).sum(axis=1)
                    index=int(ids[int(np.argmin(dist))]);output[ty+y,tx+x]=index
                    residual=target-scaled[index]
                    for dx,dy,weight in ((direction,0,7),(-direction,1,3),(0,1,5),(direction,1,1)):
                        nx,ny=x+dx,y+dy
                        if 0<=nx<8 and ny<8 and tx+nx<width and ty+ny<height and coverage[ty+ny,tx+nx]==c:
                            error[ny,nx]+=residual*weight//16
    return output

def pack_bytes(raw):
    raw=bytes(raw);out=bytearray();at=0
    while at<len(raw):
        run=1
        while at+run<len(raw) and raw[at+run]==raw[at] and run<128: run+=1
        if run>=3: out.extend((128|run-1,raw[at]));at+=run
        else:
            run=1
            while at+run<len(raw) and run<128:
                if at+run+2<len(raw) and raw[at+run]==raw[at+run+1]==raw[at+run+2]: break
                run+=1
            out.append(run-1);out.extend(raw[at:at+run]);at+=run
    return bytes(out)

def build(hdi,packfile,arenas=range(3)):
    palettes=bytearray();labels=bytearray();images=[]
    for arena in arenas:
        entries,palette=source_entries(hdi,packfile,arena);colors,classes=palette_for(entries[:20],palette)
        words=(colors[:,0::3]|(colors[:,1::3]<<5)|(colors[:,2::3]<<10)).T.astype('<u2')
        palettes.extend(words.tobytes());labels.extend(classes.tobytes())
        images.extend(dither(s,palette,colors,classes).tobytes() for s in entries)
    entry_offset=32+len(palettes)+len(labels);offset=entry_offset+len(images)*12
    table=bytearray();packed=bytearray()
    for image in images:
        block=pack_bytes(image);table.extend(struct.pack('<3I',offset,len(block),len(image)));packed.extend(block);offset+=len(block)
    return struct.pack('<4s7I',b'SIQ2',offset,len(arenas),COLORS,21,32,32+len(palettes),entry_offset)+palettes+labels+table+packed

def build_arena4(hdi,packfile):
    indexed=build(hdi,packfile,(3,))
    _,palette,_=decode_grp((hdi/'BOSS6_A4.GRP').read_bytes());palette=np.asarray(palette)//17
    solid=np.repeat(np.arange(16,dtype=np.uint8)[:,None],4,axis=1)
    native=np.stack((rgb(solid,palette),rgb(solid,palette,True))).astype('<u2').tobytes()
    palette_offset=16+len(indexed)+(len(indexed)&1)
    return struct.pack('<4s3I',b'SA41',palette_offset+64,len(indexed),palette_offset)+indexed+bytes(len(indexed)&1)+native

def build_effects(packfile):
    # Binary coverage reduction: a source 2x2 block becomes one opaque DS
    # pixel if any source mask bit is set. No background-colour samples.
    def masks(name,count):
        raw=(packfile/name).read_bytes()
        if len(raw)!=64+count*128 or raw[:4]!=b'GRCG': raise ValueError(f'unexpected {name} layout')
        return np.unpackbits(np.frombuffer(raw,dtype=np.uint8,offset=64).reshape(count,32,4),axis=-1)
    birds=masks('BOSS6GR2.GRC',8)
    for cel in range(1,6): birds[cel]|=birds[cel-1] # accumulated source hatch
    grc=masks('BOSS6GR1.GRC',6)
    native=np.concatenate((birds,masks('BOSS6GR3.GRC',2),grc[3:],grc[:3]))
    scaled=native.reshape(16,16,2,16,2).any(axis=(2,4)).astype(np.uint8).tobytes()
    return struct.pack('<4s3I',b'SFX1',16+len(scaled),16,16)+scaled

def build_return(hdi,packfile,indexed):
    # The source GRP copy is followed by dress cel0, NOT a steady-state dress
    # assembled during the opening. Use the APPROVED first-arena palette and
    # anchored diffusion for its fresh56x48 patch; never recluster/rewrite art.
    words=np.frombuffer(indexed,dtype='<u2',count=416,offset=32).reshape(2,208)
    colors=np.concatenate([channels(words[state]) for state in range(2)],axis=-1)
    classes=np.frombuffer(indexed,dtype=np.uint8,count=208,offset=32+3*832)
    entries,palette=source_entries(hdi,packfile,0,True)
    patch=dither(entries[0][88:136,136:192],palette,colors,classes).tobytes()
    # Fresh0 -> fresh0+1 -> fresh0+1+2. After put3 the existing steady cel3
    # cache is exact; all subsequent cels reuse the approved indexed entries.
    extra=b''.join(dither(entries[10+i],palette,colors,classes).tobytes() for i in range(2))
    _,palette=source_entries(hdi,packfile,3)
    samples=np.array([[ink,ink,12,12] for ink in (2,3,4)],dtype=np.uint8)
    wind=np.stack((rgb(samples,palette),rgb(samples,palette,True))).astype('<u2').tobytes()
    return struct.pack('<4s3I',b'SR12',16+len(patch)+len(wind)+len(extra),56,48)+patch+wind+extra

def build_arena2_native(hdi,packfile):
    entries,_=source_entries(hdi,packfile,1)
    codes=(entries[0].astype(np.uint16)*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16)
    packed=pack_bytes(codes.astype('<u2').tobytes())
    return struct.pack('<4s4I',b'SN21',20+len(packed),20,len(packed),122880)+packed

if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('hdi','packfile','output'): parser.add_argument(name,type=Path)
    args=parser.parse_args();data=build(args.hdi,args.packfile)
    art=args.output.with_name('sariel_art.bin').read_bytes()
    if len(data)+len(art)+262144>1400000:
        raise ValueError('indexed cache exceeds resident-audio renderer budget')
    arena4=build_arena4(args.hdi,args.packfile)
    if (args.output.with_name('sariel_arena3.bin').stat().st_size+3)//4*4+len(arena4)>256000:
        raise ValueError('A3/A4 preloads exceed the released intro-map allocation')
    args.output.with_name('sariel_effects.bin').write_bytes(build_effects(args.packfile))
    args.output.with_name('sariel_return.bin').write_bytes(build_return(args.hdi,args.packfile,data))
    native2=build_arena2_native(args.hdi,args.packfile)
    flash_start,flash_end=struct.unpack_from('<2I',art,28)
    tail=256000-(args.output.with_name('sariel_arena3.bin').stat().st_size+3)//4*4-len(arena4)
    if len(native2)-20>tail+flash_end-flash_start+18432: raise ValueError('A2 restore preload exceeds retired intro/scratch space')
    args.output.with_name('sariel_arena2_native.bin').write_bytes(native2)
    args.output.with_name('sariel_arena4.bin').write_bytes(arena4)
    args.output.write_bytes(data);print(f'Sariel indexed backgrounds: {len(data)} bytes;208 colours/arena, protected flash coverage, world-anchored paired Floyd-Steinberg diffusion')
    print(f'Sariel A4 indexed cache: {len(arena4)} bytes, preloaded beside A3 in released intro RAM')
