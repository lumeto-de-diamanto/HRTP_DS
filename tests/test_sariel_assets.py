"""Original files are the oracle; no Sariel builder used for expectations."""
from pathlib import Path
import shutil
import struct
import hashlib
import re
import unittest
from grp_to_bin import decode_grp
from mono_bmp_to_h import load_bmp

NAMES=('BOSS6_L.GRP','BOSS6_H.GRP','BOSS6_A1.GRP')

def check_all_native_colors(test,data,codes,colors,count,palette):
    """All65536 four-source-pixel combinations, all4 modes, no sampling.

    Vectorize the independent scalar arithmetic rather than making half a
    million Python assertion/generator calls. Never import converter colour code.
    """
    import numpy as np
    indices=np.frombuffer(data,dtype='<u2',count=65536,offset=codes)
    test.assertTrue(np.all(indices<count))
    samples=(np.arange(65536,dtype=np.int64)[:,None]>>np.arange(0,16,4))&15
    source=np.asarray(palette,dtype=np.int64)[samples]
    for flash in range(2):
        components=source.copy()
        if flash: components[(samples>=3)&(samples<=5)]=15
        channels=(components*17//4).sum(axis=1)//8
        normal=32768|channels[:,0]|(channels[:,1]<<5)|(channels[:,2]<<10)
        light=(77*channels[:,0]+150*channels[:,1]+29*channels[:,2]+128)>>8
        shade=31-(19*light+15)//31
        inverted=32768|shade|(shade<<5)|(31<<10)
        for mode,expected in ((flash,normal),(flash+2,inverted)):
            actual=np.frombuffer(data,dtype='<u2',count=count,offset=colors+mode*count*2)[indices]
            np.testing.assert_array_equal(actual,expected,err_msg=f'native palette mode{mode}')

class SarielAssets(unittest.TestCase):
    def test_leaf_masks_are_exact_opaque_source_coverage(self):
        rows=((0x10,0x18,0x18,0x7f,0xfe,0x18,0x18,0x08),
              (0x01,0x0e,0x3e,0x7e,0x7c,0x7c,0xf8,0xc0),
              (0x80,0x70,0x7c,0x7e,0x3e,0x3e,0x1f,0x03))
        for name,expected in zip(('leaf_s.bmp','leaf_l.bmp','leaf_r.bmp'),rows):
            pixels,w,h=load_bmp(Path('assets/sprites',name));self.assertEqual((w,h),(8,8))
            self.assertEqual(tuple(sum(v<<(7-x) for x,v in enumerate(row)) for row in pixels),expected)
        text=Path('assets/processed/sprites/SarielLeaf.h').read_text()
        small=list(map(int,re.findall(r'\b[01]\b',text.split('= {',1)[1].split('};',1)[0])))
        expected=[int(any(row[y*2+dy]&(128>>(x*2+dx)) for dy in range(2) for dx in range(2)))
                  for row in rows for y in range(4) for x in range(4)]
        self.assertEqual(small,expected)
        raw=Path('assets/packfile/BOSS6GR4.GRC').read_bytes();self.assertEqual((raw[:4],len(raw)),(b'GRCG',448))
        splash=list(map(int,re.findall(r'\b[01]\b',text.split('= {')[2].split('};',1)[0])))
        expected=[int(any(raw[64+cel*128+(y*2+dy)*4+(x*2+dx)//8]&(128>>((x*2+dx)%8)) for dy in range(2) for dx in range(2)))
                  for cel in range(3) for y in range(16) for x in range(16)]
        self.assertEqual(splash,expected)

    def test_paired_palette_reduction_and_diffusion(self):
        from sariel_indexed_reference import checked_fixture
        fixture,stats=checked_fixture()
        self.assertEqual(len(fixture),297024)
        data=Path('nitrofs/sariel_indexed.bin').read_bytes()
        approved=bytearray(fixture[:2496]+data[2528:3152])
        for arena in range(3):
            start=2496+arena*98176;approved.extend(fixture[start:start+95616])
        # Frozen from the user-approved SIQ1 cache before adding offscreen rows.
        self.assertEqual(hashlib.sha256(approved).hexdigest(),
                         '542872015d53894477dded41ebd0ccebad47b4e1dc55e0ae1048dd675d7ab585')
        self.assertLessEqual(len(Path('nitrofs/sariel_art.bin').read_bytes())+262144+len(Path('nitrofs/sariel_effects.bin').read_bytes())+len(Path('nitrofs/sariel_return.bin').read_bytes())+len(Path('nitrofs/sariel_indexed.bin').read_bytes()),1400000)
        print('Sariel indexed per-arena joint RGB5 RMSE/max:',stats)

    def test_arena4_indexed_palette_diffusion_and_preload_budget(self):
        from sariel_indexed_reference import checked_arena4_fixture
        fixture,stats=checked_arena4_fixture();self.assertEqual(len(fixture),99008)
        size3=Path('nitrofs/sariel_arena3.bin').stat().st_size
        self.assertLessEqual((size3+3)//4*4+Path('nitrofs/sariel_arena4.bin').stat().st_size,256000)
        print('Sariel A4 independent paired RGB5 RMSE/max:',stats)

    def test_prescaled_binary_effects_from_original_masks(self):
        from sariel_indexed import build_effects
        data=Path('nitrofs/sariel_effects.bin').read_bytes()
        self.assertEqual(struct.unpack_from('<4s3I',data),(b'SFX1',4112,16,16))
        self.assertEqual(data,build_effects(Path('assets/packfile')))
        for cel in range(16):
            name='BOSS6GR2.GRC' if cel<8 else 'BOSS6GR3.GRC' if cel<10 else 'BOSS6GR1.GRC'
            source_cel=cel if cel<8 else cel-8 if cel<10 else cel-7 if cel<13 else cel-13
            raw=Path('assets/packfile',name).read_bytes()
            for y in range(16):
                for x in range(16):
                    expected=any(raw[64+k*128+(y*2+dy)*4+(x*2+dx)//8]&(128>>((x*2+dx)%8))
                                 for k in (range(source_cel+1) if 0<cel<6 else (source_cel,))
                                 for dy in range(2) for dx in range(2))
                    self.assertEqual(data[16+cel*256+y*16+x],int(expected))
        self.assertEqual(set(data[16:]),{0,1}) # no partial alpha/coverage or scenery RGB

    def test_first_arena_return_fresh_dress_and_fourth_arena_wind(self):
        from sariel_indexed_reference import checked_return_fixture
        self.assertEqual(len(checked_return_fixture()),8064)

    def test_arena2_native_restore_uses_retired_intro_and_scratch(self):
        import numpy as np
        from sariel_indexed_reference import frames
        data=Path('nitrofs/sariel_arena2_native.bin').read_bytes()
        self.assertEqual(struct.unpack_from('<4s4I',data),(b'SN21',len(data),20,len(data)-20,122880))
        at=20;raw=bytearray()
        while at<len(data):
            token=data[at];at+=1;n=(token&127)+1
            if token&128: raw.extend([data[at]]*n);at+=1
            else: raw.extend(data[at:at+n]);at+=n
        q=frames(1)[0][0]
        expected=(q.astype(np.uint16)*np.array([1,16,256,4096],dtype=np.uint16)).sum(axis=-1,dtype=np.uint16).astype('<u2').tobytes()
        self.assertEqual(bytes(raw),expected)
        art=Path('nitrofs/sariel_art.bin').read_bytes();start,end=struct.unpack_from('<2I',art,28)
        size3=Path('nitrofs/sariel_arena3.bin').stat().st_size;size4=Path('nitrofs/sariel_arena4.bin').stat().st_size
        self.assertLessEqual(len(data)-20,256000-(size3+3)//4*4-size4+end-start+18432)

    def test_source_derived_gpu_caches(self):
        art=Path('nitrofs/sariel_art.bin').read_bytes();h=struct.unpack_from('<4s23I',art)
        self.assertEqual(h[:2],(b'SRA7',len(art)));n,s=h[2:4];offsets=h[4:13];obj=h[13]
        self.assertTrue(0<n<=256 and 0<s<=3876 and 0<obj<=144)
        self.assertEqual(h[14:20],(320,192,400,8,24,48))
        lengths=(256000,n*4,122880,s*34,s*8,576,8192,32768,24)
        end=96
        for offset,length in zip(offsets,lengths): self.assertEqual(offset,end);end+=length
        wand,vortex,birds,count=h[20:]
        self.assertEqual(wand,end+64);self.assertEqual(vortex,wand+55296)
        self.assertEqual(birds,vortex+3468)
        self.assertTrue(0<count<=3876)
        self.assertEqual(struct.unpack_from('<4s7I',art,birds),(b'SBR2',325448+count*8,91392,313888,313888+count*8,10,17,4))
        self.assertEqual(len(art),birds+325448+count*8+130992)
        self.assertLessEqual(len(art)+262144+4112+8092+len(Path('nitrofs/sariel_indexed.bin').read_bytes()),1400000) # include inline return/effects
        image,w,h=load_bmp(Path('assets/sprites/interleave.bmp'));self.assertEqual((w,h),(80,8))
        self.assertEqual(art[offsets[8]:offsets[8]+24],bytes(sum(image[y][i*8+x]<<(7-x) for x in range(8)) for i in range(3) for y in range(8)))
        pages=[];palettes=[]
        for name in NAMES:
            image,palette,size=decode_grp(Path('assets/hdi_dump',name).read_bytes());self.assertEqual(size,(400,640))
            pages.append(image);palettes.append([[c//17 for c in rgb] for rgb in palette])
        def rgb(samples,palette):
            channels=[sum(palette[p][c]*17//4 for p in samples)//8 for c in range(3)]
            return 0x8000|channels[0]|channels[1]<<5|channels[2]<<10
        for page in (0,1):
            for y in range(400):
                below=pages[0][0] if page==1 and y==399 else pages[page][(y+1)%400]
                for x in range(0,320,13):
                    index=art[offsets[0]+page*128000+y*320+x];self.assertLess(index,n)
                    samples=(pages[page][y][x*2],pages[page][y][x*2+1],below[x*2],below[x*2+1])
                    for state in (0,1): self.assertEqual(struct.unpack_from('<H',art,offsets[1]+(state*n+index)*2)[0],rgb(samples,palettes[1+state]))
        # Transparency is derived solely from the original BOS alpha union,
        # not a rectangle or a hand-authored outline. Padding must stay zero.
        for part,name,side in ((0,'BOSS6_1.BOS',32),(1,'BOSS6_3.BOS',64)):
            raw=Path('assets/packfile',name).read_bytes();bw,height,count=raw[4],raw[6],raw[8];plane=bw*height
            for cel in range(8):
                for y in range(side):
                    for x in range(side):
                        index=art[offsets[6+part]+cel*side*side+((y//8)*(side//8)+x//8)*64+y%8*8+x%8]
                        covered=x<bw*4 and y<height//2 and any(not(raw[64+k*plane*5+(y*2+dy)*bw+(x*2+dx)//8]&(128>>((x*2+dx)%8))) for k in range(count) for dy in (0,1) for dx in (0,1))
                        self.assertEqual(bool(index),covered)
                        if index: self.assertTrue(112<=index<112+obj)

    def test_wand_and_vortex_source_composition(self):
        art=Path('nitrofs/sariel_art.bin').read_bytes();h=struct.unpack_from('<4s23I',art)
        wand,vortex,vmap,count=h[20:];image,palette,_=decode_grp(Path('assets/hdi_dump/BOSS6_A1.GRP').read_bytes())
        pal=[[c//17 for c in rgb] for rgb in palette]
        def color(samples,state):
            c=[sum((15 if state&1 and 3<=p<=5 else pal[p][i])*17//4 for p in samples)//8 for i in range(3)]
            if state&2:
                light=(77*c[0]+150*c[1]+29*c[2]+128)>>8
                c=[31-(19*light+15)//31]*2+[31]
            return 32768|c[0]|c[1]<<5|c[2]<<10
        bos=Path('assets/packfile/BOSS6_2.BOS').read_bytes();region=[row[296:392] for row in image[48:144]]
        for pose in range(3):
            if pose:
                start=64+(pose-1)*5760
                for y in range(96):
                    for x in range(96):
                        p=y*12+x//8;bit=128>>(x%8)
                        if not bos[start+p]&bit: region[y][x]=sum(bool(bos[start+p+n*1152]&bit)<<(n-1) for n in range(1,5))
            for state in range(4):
                for y in range(48):
                    for x in range(48):
                        samples=[region[y*2+dy][x*2+dx] for dy in (0,1) for dx in (0,1)]
                        self.assertEqual(struct.unpack_from('<H',art,wand+((pose*4+state)*2304+y*48+x)*2)[0],color(samples,state))
        grc=Path('assets/packfile/BOSS6GR1.GRC').read_bytes()
        for cel in range(3):
            for shift in range(4):
                for y in range(17):
                    for x in range(17):
                        expected=0
                        for bit,(dy,dx) in enumerate(((0,0),(0,1),(1,0),(1,1))):
                            sx=x*2+dx-shift%2;sy=y*2+dy-shift//2
                            if 0<=sx<32 and 0<=sy<32 and grc[64+cel*128+sy*4+sx//8]&(128>>(sx%8)): expected|=1<<bit
                        self.assertEqual(art[vortex+(cel*4+shift)*289+y*17+x],expected)
        # Vortices now share the exhaustive native-code dictionary below,
        # instead of retaining a second copy of arena/pose maps and RGBs.

    def test_bird_native_compositor_cache(self):
        art=Path('nitrofs/sariel_art.bin').read_bytes();h=struct.unpack_from('<4s23I',art)
        start=h[22];native=start+32;rgb=start+313888;masks=rgb+h[23]*8
        image,palette,_=decode_grp(Path('assets/hdi_dump/BOSS6_A1.GRP').read_bytes())
        expected=[]
        def append(region):
            for y in range(0,len(region),2):
                for x in range(0,len(region[0]),2):
                    expected.append(sum(region[y+dy][x+dx]<<(4*i) for i,(dy,dx) in enumerate(((0,0),(0,1),(1,0),(1,1)))))
        append(image[16:])
        for name,left,top,bw,height,poses in (('BOSS6_1.BOS',304,144,6,48,8),('BOSS6_2.BOS',296,48,12,96,3),('BOSS6_3.BOS',280,192,12,96,8)):
            raw=Path('assets/packfile',name).read_bytes();region=[row[left:left+bw*8] for row in image[top:top+height]];plane=bw*height
            for pose in range(poses):
                if pose:
                    cel=pose-1 if poses==3 else pose%4;offset=64+cel*plane*5
                    for y in range(height):
                        for x in range(bw*8):
                            p=y*bw+x//8;bit=128>>(x%8)
                            if not raw[offset+p]&bit: region[y][x]=sum(bool(raw[offset+p+n*plane]&bit)<<(n-1) for n in range(1,5))
                append(region)
        self.assertEqual(struct.unpack_from('<91392H',art,native),tuple(expected))
        pal=[[c//17 for c in v] for v in palette]
        check_all_native_colors(self,art,start+182816,rgb,h[23],pal)
        all_cels=[]
        for name,count in (('BOSS6GR2.GRC',8),('BOSS6GR3.GRC',2)):
            raw=Path('assets/packfile',name).read_bytes()
            for cel in range(count):
                cels=range(cel+1) if count==8 and 1<=cel<=5 else [cel]
                all_cels.append([int(any(raw[64+k*128+y*4+x//8]&(128>>(x%8)) for k in cels)) for y in range(32) for x in range(32)])
        for cel,source in enumerate(all_cels):
            for shift in range(4):
                for y in range(17):
                    for x in range(17):
                        expected=0
                        for bit,(dy,dx) in enumerate(((0,0),(0,1),(1,0),(1,1))):
                            sx=x*2+dx-shift%2;sy=y*2+dy-shift//2
                            if 0<=sx<32 and 0<=sy<32 and source[sy*32+sx]: expected|=1<<bit
                        self.assertEqual(art[masks+(cel*4+shift)*289+y*17+x],expected)

    def test_arena_handoff_native_samples_and_dress_alpha(self):
        art=Path('nitrofs/sariel_art.bin').read_bytes();h=struct.unpack_from('<4s23I',art)
        start=h[22]+325448+h[23]*8
        self.assertEqual(struct.unpack_from('<4s7I',art,start),(b'SAT2',130992,61440,32,122912,1152,4,127520))
        image,palette,size=decode_grp(Path('assets/hdi_dump/BOSS6_A2.GRP').read_bytes());self.assertEqual(size,(400,640))
        self.assertEqual(palette,decode_grp(Path('assets/hdi_dump/BOSS6_A1.GRP').read_bytes())[1])
        raw=Path('assets/packfile/BOSS6_3.BOS').read_bytes()
        for y in range(96):
            for x in range(96):
                p=y*12+x//8;bit=128>>(x%8)
                if not raw[64+p]&bit: image[192+y][280+x]=sum(bool(raw[64+p+n*1152]&bit)<<(n-1) for n in range(1,5))
        expected=tuple(sum(image[16+y*2+dy][x*2+dx]<<(i*4) for i,(dy,dx) in enumerate(((0,0),(0,1),(1,0),(1,1)))) for y in range(192) for x in range(320))
        self.assertEqual(struct.unpack_from('<61440H',art,start+32),expected)
        alpha=b''.join(bytes(v^255 for v in raw[64+cel*5760:64+cel*5760+1152]) for cel in range(4))
        self.assertEqual(art[start+122912:start+127520],alpha)
        extra=bytearray()
        for name,plane,count in (('BOSS6_1.BOS',288,4),('BOSS6_2.BOS',1152,2)):
            raw=Path('assets/packfile',name).read_bytes()
            extra.extend(v^255 for cel in range(count) for v in raw[64+cel*plane*5:64+cel*plane*5+plane])
        pixels,w,h=load_bmp(Path('assets/sprites/shape8x8.bmp'));self.assertEqual((w,h),(56,8))
        extra.extend(sum(pixels[y][cel*8+x]<<(7-x) for x in range(8)) for cel in (1,2) for y in range(8))
        self.assertEqual(art[start+127520:],extra)

    def test_arena3_exact_palette_and_lossless_native_cache(self):
        data=Path('nitrofs/sariel_arena3.bin').read_bytes()
        magic,size,count,codes,colors,packed,length,quads,palette,reserved=struct.unpack_from('<4s9I',data)
        self.assertEqual((magic,size,codes,colors,packed,quads,reserved),(b'SA31',len(data),40,131112,131112+count*8,61440,0))
        self.assertLessEqual(size,256000) # replaces obsolete intro maps, never an extra allocation
        self.assertEqual(palette,packed+length+(length&1));self.assertEqual(size,palette+64)
        pixels,pal,_=decode_grp(Path('assets/hdi_dump/BOSS6_A3.GRP').read_bytes());pal=[[v//17 for v in c] for c in pal]
        raw=Path('assets/packfile/BOSS6_3.BOS').read_bytes()
        for y in range(96):
            for x in range(96):
                at=y*12+x//8;bit=128>>(x%8)
                if not raw[64+at]&bit: pixels[192+y][280+x]=sum(bool(raw[64+at+i*1152]&bit)<<(i-1) for i in range(1,5))
        decoded=[];at=packed
        while at<packed+length:
            token=data[at];at+=1;n=(token&127)+1
            if token&128:
                decoded.extend([struct.unpack_from('<H',data,at)[0]]*n);at+=2
            else:
                decoded.extend(struct.unpack_from('<'+'H'*n,data,at));at+=n*2
        expected=[sum(pixels[y+dy][x+dx]<<(4*i) for i,(dy,dx) in enumerate(((0,0),(0,1),(1,0),(1,1)))) for y in range(16,400,2) for x in range(0,640,2)]
        self.assertEqual(decoded,expected);self.assertEqual(at,packed+length)
        def color(samples,state):
            c=[sum((15 if state&1 and 3<=p<=5 else pal[p][i])*17//4 for p in samples)//8 for i in range(3)]
            if state&2:
                light=(77*c[0]+150*c[1]+29*c[2]+128)>>8;c=[31-(19*light+15)//31]*2+[31]
            return 32768|c[0]|c[1]<<5|c[2]<<10
        check_all_native_colors(self,data,codes,colors,count,pal)
        for state in range(2):
            for ink in range(16): self.assertEqual(struct.unpack_from('<H',data,palette+(state*16+ink)*2)[0],color([ink]*4,state)&32767)

def make_fixtures(runtime):
    destination=runtime/'nitro:';destination.mkdir(parents=True,exist_ok=True)
    shutil.copyfile('nitrofs/sariel_art.bin',destination/'sariel_art.bin')
    shutil.copyfile('nitrofs/sariel_arena3.bin',destination/'sariel_arena3.bin')
    shutil.copyfile('nitrofs/sariel_indexed.bin',destination/'sariel_indexed.bin')
    shutil.copyfile('nitrofs/sariel_arena4.bin',destination/'sariel_arena4.bin')
    shutil.copyfile('nitrofs/sariel_effects.bin',destination/'sariel_effects.bin')
    shutil.copyfile('nitrofs/sariel_return.bin',destination/'sariel_return.bin')
    shutil.copyfile('nitrofs/sariel_arena2_native.bin',destination/'sariel_arena2_native.bin')
    shutil.copyfile('nitrofs/sariel_form_change.bin',destination/'sariel_form_change.bin')
    shutil.copyfile('nitrofs/sariel_form2.bin',destination/'sariel_form2.bin')
    page,pal,_=decode_grp(Path('assets/hdi_dump/BOSS6_A6.GRP').read_bytes())
    (runtime/'sariel-form2-source.bin').write_bytes(bytes(v for row in page for v in row))
    (runtime/'sariel-form2-palette.bin').write_bytes(bytes(v//17 for color in pal for v in color))
    from sariel_indexed_reference import checked_fixture,checked_arena4_fixture,checked_return_fixture
    (runtime/'sariel-indexed-reference.bin').write_bytes(checked_fixture()[0])
    (runtime/'sariel-arena4-indexed-reference.bin').write_bytes(checked_arena4_fixture()[0])
    (runtime/'sariel-return-reference.bin').write_bytes(checked_return_fixture())
    pages=bytearray();palettes=bytearray()
    for name in NAMES:
        pixels,palette,_=decode_grp(Path('assets/hdi_dump',name).read_bytes())
        pages.extend(p for row in pixels for p in row);palettes.extend(c//17 for rgb in palette for c in rgb)
    (runtime/'sariel-pages.bin').write_bytes(pages);(runtime/'sariel-palettes.bin').write_bytes(palettes)
    image,_,_=decode_grp(Path('assets/hdi_dump/BOSS6_A2.GRP').read_bytes())
    (runtime/'sariel-arena2.bin').write_bytes(bytes(v for row in image for v in row))
    image,palette,_=decode_grp(Path('assets/hdi_dump/BOSS6_A3.GRP').read_bytes())
    (runtime/'sariel-arena3.bin').write_bytes(bytes(v for row in image for v in row))
    (runtime/'sariel-arena3-palette.bin').write_bytes(bytes(c//17 for rgb in palette for c in rgb))
    image,palette,_=decode_grp(Path('assets/hdi_dump/BOSS6_A4.GRP').read_bytes())
    (runtime/'sariel-arena4.bin').write_bytes(bytes(v for row in image for v in row))
    (runtime/'sariel-arena4-palette.bin').write_bytes(bytes(c//17 for rgb in palette for c in rgb))
    for name in ('BOSS6_1.BOS','BOSS6_2.BOS','BOSS6_3.BOS','BOSS6GR1.GRC','BOSS6GR2.GRC','BOSS6GR3.GRC','BOSS6GR4.GRC'):
        shutil.copyfile(Path('assets/packfile',name),runtime/name)
    rows=bytearray()
    for name in ('leaf_s.bmp','leaf_l.bmp','leaf_r.bmp'):
        pixels,_,_=load_bmp(Path('assets/sprites',name))
        rows.extend(sum(v<<(7-x) for x,v in enumerate(row)) for row in pixels)
    (runtime/'sariel-leaf-native.bin').write_bytes(rows)
    image,_,_=load_bmp(Path('assets/sprites/interleave.bmp'))
    (runtime/'sariel-masks.bin').write_bytes(bytes(p for row in image for p in row[:24]))
    image,w,h=load_bmp(Path('assets/sprites/shape8x8.bmp'))
    (runtime/'sariel-shapes.bin').write_bytes(bytes(sum(image[y][cel*8+x]<<(7-x) for x in range(8)) for cel in (1,2) for y in range(8)))
