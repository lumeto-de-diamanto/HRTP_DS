"""Independent source/BOS and fixed-point Floyd-Steinberg oracle (no converter imports)."""
from pathlib import Path
import struct
import numpy as np
from grp_to_bin import decode_grp

RECTS=((152,64,24,24),(136,88,56,48),(144,16,56,48))
_fixture=None
_arena4_fixture=None

def frames(arena,initial_dress=False):
    page,palette,_=decode_grp(Path(f'assets/hdi_dump/BOSS6_A{arena+1}.GRP').read_bytes())
    page=np.asarray(page,dtype=np.uint8);palette=np.asarray(palette,dtype=np.int64)//17
    def put(page,name,cel,left,top):
        data=Path('assets/packfile',name).read_bytes();bw,h=data[4],data[6];plane=bw*h;start=64+cel*plane*5
        for y in range(h):
            for x in range(bw*8):
                at=y*bw+x//8;bit=128>>(x%8)
                if not(data[start+at]&bit): page[top+y,left+x]=sum(bool(data[start+at+n*plane]&bit)<<(n-1) for n in range(1,5))
    def samples(page):
        p=page[16:];return np.stack((p[::2,::2],p[::2,1::2],p[1::2,::2],p[1::2,1::2]),axis=-1)
    if arena or initial_dress: put(page,'BOSS6_3.BOS',0,280,192)
    result=[samples(page)]
    for name,left,top,part,count in (('BOSS6_1.BOS',304,144,0,8),('BOSS6_3.BOS',280,192,1,8),('BOSS6_2.BOS',296,48,2,3)):
        body=page.copy();x,y,w,h=RECTS[part]
        for pose in range(count):
            if pose: put(body,name,pose-1 if part==2 else pose%4,left,top)
            result.append(samples(body)[y:y+h,x:x+w].copy())
    p=page[:16];result.append(np.stack((p[::2,::2],p[::2,1::2],p[1::2,::2],p[1::2,1::2]),axis=-1))
    return result,palette

def vectors(samples,palette):
    flash=palette.copy();flash[3:6]=15
    colors=np.concatenate((((palette[samples]*17//4).sum(axis=-2)//8),((flash[samples]*17//4).sum(axis=-2)//8)),axis=-1)
    kind=((samples>=3)&(samples<=5)).sum(axis=-1);kind[np.all(samples==12,axis=-1)]=255
    return colors,kind

def diffuse(values,kinds,pal,labels):
    height,width=kinds.shape;out=np.zeros((height,width),dtype=np.uint8)
    choices={c:np.flatnonzero(labels==c) for c in range(5)}
    for top in range(0,height,8):
        for left in range(0,width,8):
            residual=np.zeros((8,8,6),dtype=np.int64)
            for row in range(8):
                if top+row>=height: break
                sign=1 if not row%2 else -1;columns=range(8) if sign==1 else range(7,-1,-1)
                for col in columns:
                    if left+col>=width: continue
                    kind=int(kinds[top+row,left+col]);v=values[top+row,left+col]
                    if kind==255: continue
                    if not v.any(): out[top+row,left+col]=1;continue
                    corrected=v*256+residual[row,col];ids=choices[kind]
                    delta=corrected-pal[ids]*256;errors=np.einsum('ij,ij->i',delta,delta)
                    chosen=int(ids[int(errors.argmin())]);out[top+row,left+col]=chosen
                    error=corrected-pal[chosen]*256
                    for dx,dy,numerator in ((sign,0,7),(-sign,1,3),(0,1,5),(sign,1,1)):
                        x,y=col+dx,row+dy
                        if 0<=x<8 and y<8 and left+x<width and top+y<height and kinds[top+y,left+x]==kind:
                            residual[y,x]+=np.floor_divide(error*numerator,16)
    return out

def checked_cache(data,first,arenas):
    label_offset=32+arenas*832;table=label_offset+arenas*208
    assert struct.unpack_from('<4s7I',data)==(b'SIQ2',len(data),arenas,208,21,32,label_offset,table)
    palettes=np.frombuffer(data,dtype='<u2',count=arenas*416,offset=32).reshape(arenas,2,208)
    labels=np.frombuffer(data,dtype=np.uint8,count=arenas*208,offset=label_offset).reshape(arenas,208)
    raw=bytearray(data[32:label_offset]);stats=[]
    for arena in range(arenas):
        p=palettes[arena];pal=np.concatenate([np.stack([(p[state]>>(c*5))&31 for c in range(3)],axis=-1) for state in range(2)],axis=-1).astype(np.int64)
        assert labels[arena,0]==255 and all(labels[arena,1:]<=4)
        assert not np.any(p&32768) and np.all(p[:,0]==0) and np.all(p[:,1]==0)
        assert np.all(p[0,labels[arena]==0]==p[1,labels[arena]==0])
        assert np.all(p[0,(labels[arena]>0)&(labels[arena]<5)]!=p[1,(labels[arena]>0)&(labels[arena]<5)])
        entries,palette=frames(first+arena);square=0;count=0;largest=0
        for entry,samples in enumerate(entries):
            offset,size,length=struct.unpack_from('<3I',data,table+(arena*21+entry)*12);end=offset+size;decoded=[]
            while offset<end:
                token=data[offset];offset+=1;n=(token&127)+1
                if token&128: decoded.extend([data[offset]]*n);offset+=1
                else: decoded.extend(data[offset:offset+n]);offset+=n
            assert offset==end and length==samples.shape[0]*samples.shape[1] and len(decoded)==length
            actual=np.asarray(decoded,dtype=np.uint8).reshape(samples.shape[:2]);values,kind=vectors(samples,palette)
            expected=diffuse(values,kind,pal,labels[arena]);assert np.array_equal(actual,expected)
            assert np.array_equal(labels[arena,actual],kind) and np.array_equal(actual==0,np.all(samples==12,axis=-1))
            difference=pal[actual]-values;square+=int((difference*difference).sum());count+=difference.size
            largest=max(largest,int(np.abs(difference).max()));raw.extend(actual.tobytes())
        rmse=(square/count)**.5;assert rmse<1.5 and largest<=10
        stats.append((rmse,largest))
    assert len(raw)==arenas*(832+98176)
    return bytes(raw),stats

def checked_fixture():
    global _fixture
    if _fixture is None: _fixture=checked_cache(Path('nitrofs/sariel_indexed.bin').read_bytes(),0,3)
    return _fixture

def checked_arena4_fixture():
    global _arena4_fixture
    if _arena4_fixture is not None: return _arena4_fixture
    data=Path('nitrofs/sariel_arena4.bin').read_bytes()
    magic,size,indexed,palette_offset=struct.unpack_from('<4s3I',data)
    assert (magic,size,palette_offset)==(b'SA41',len(data),16+indexed+(indexed&1)) and size==palette_offset+64
    assert not any(data[16+indexed:palette_offset])
    _,palette=frames(3);samples=np.repeat(np.arange(16)[:,None],4,axis=1)
    colors,_=vectors(samples,palette)
    expected=np.stack([colors[:,s*3]|(colors[:,s*3+1]<<5)|(colors[:,s*3+2]<<10) for s in range(2)]).astype('<u2').tobytes()
    assert data[palette_offset:]==expected
    _arena4_fixture=checked_cache(data[16:16+indexed],3,1)
    return _arena4_fixture

def checked_return_fixture():
    data=Path('nitrofs/sariel_return.bin').read_bytes()
    assert struct.unpack_from('<4s3I',data)==(b'SR12',8092,56,48) and len(data)==8092
    main=Path('nitrofs/sariel_indexed.bin').read_bytes()
    p=np.frombuffer(main,dtype='<u2',count=416,offset=32).reshape(2,208)
    colors=np.concatenate([np.stack([(p[s]>>(c*5))&31 for c in range(3)],axis=-1) for s in range(2)],axis=-1).astype(np.int64)
    classes=np.frombuffer(main,dtype=np.uint8,count=208,offset=2528)
    entries,palette=frames(0,True);a1_palette=palette;samples=entries[0][88:136,136:192]
    values,kinds=vectors(samples,palette);patch=diffuse(values,kinds,colors,classes).tobytes()
    assert data[16:2704]==patch
    _,palette=frames(3);values,_=vectors(np.array([[i,i,12,12] for i in (2,3,4)]),palette)
    wind=np.stack([values[:,s*3]|(values[:,s*3+1]<<5)|(values[:,s*3+2]<<10) for s in range(2)]).astype('<u2').tobytes()
    assert data[2704:2716]==wind
    extra=b''.join(diffuse(*vectors(entries[10+i],a1_palette),colors,classes).tobytes() for i in range(2))
    assert data[2716:]==extra
    original,_=frames(0)
    assert np.array_equal(entries[12],original[16]) # fresh dress0+1+2+3 == steady cel3
    for pose in range(4,8): assert np.array_equal(entries[9+pose],original[9+pose])
    return patch+extra
