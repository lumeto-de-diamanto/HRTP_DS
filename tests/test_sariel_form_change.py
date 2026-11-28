"""Independent source/palette oracle; do not import the transition builder."""
from pathlib import Path
import struct
import unittest
import numpy as np
from grp_to_bin import decode_grp


def color(samples, palette):
    components=(palette[samples].astype(np.int64)*17//4).sum(axis=-2)//8
    return (components[...,0]|components[...,1]<<5|components[...,2]<<10).astype(np.uint16)


class SarielFormChangeAssets(unittest.TestCase):
    def test_form2_exact_full_world_pulse_flash_bomb_and_air_puts(self):
        data=Path('nitrofs/sariel_form2.bin').read_bytes();h=struct.unpack_from('<4s15I',data)
        self.assertEqual(h[:4],(b'SF22',len(data),320,200));self.assertEqual(h[5],77)
        self.assertEqual((h[11],h[14],h[15]),(4,145,0))
        sizes=[128000,131072,h[4]*77*4*2,16*77*4*2,48];at=64
        for offset,size in zip(h[6:11],sizes): self.assertEqual(offset,at);at+=size
        self.assertEqual(at,h[12]);at+=64000
        self.assertEqual(at,h[13]);at+=h[14]*77*4*2
        self.assertEqual(at,len(data))
        self.assertLessEqual(400000+len(data),Path('nitrofs/sariel_art.bin').stat().st_size)
        image,palette,_=decode_grp(Path('assets/hdi_dump/BOSS6_A6.GRP').read_bytes())
        image=np.asarray(image,dtype=np.uint8);palette=np.asarray(palette,dtype=np.int64)//17
        quads=np.stack([image[::2,::2],image[::2,1::2],image[1::2,::2],image[1::2,1::2]],axis=-1)
        native=np.concatenate([quads[8:],quads[:8]]).reshape(-1,4)
        codes=np.frombuffer(data,dtype='<u2',count=64000,offset=h[6])
        actual=np.stack([(codes>>(i*4))&15 for i in range(4)],axis=-1)
        self.assertTrue(np.array_equal(actual,native))
        base=np.unique(np.sort(native,axis=-1),axis=0)
        self.assertEqual(len(base),144) # fits exactly; no colour reduction/diffusion
        indices=np.frombuffer(data,dtype=np.uint8,count=64000,offset=h[12])
        self.assertTrue(np.all((indices>0)&(indices<h[14])))
        self.assertTrue(np.array_equal(base[indices-1],np.sort(native,axis=-1)))
        background=np.frombuffer(data,dtype='<u2',count=77*4*h[14],offset=h[13]).reshape(77,4,h[14])
        self.assertTrue(np.all(background[:,:,0]==0))
        lookup=np.frombuffer(data,dtype='<u2',count=65536,offset=h[7])
        present=np.flatnonzero(lookup!=65535);self.assertTrue(np.all(lookup[present]<h[4]))
        # Choose one actual code for every signature; check all other mapped
        # codes are precisely the same source multiset, never RGB clustering.
        representative=np.zeros((h[4],4),dtype=np.uint16)
        all_samples=np.stack([(present>>(i*4))&15 for i in range(4)],axis=-1)
        for code,samples in zip(present,all_samples): representative[lookup[code]]=np.sort(samples)
        self.assertTrue(np.array_equal(representative[lookup[present]],np.sort(all_samples,axis=-1)))
        for mask in range(16):
            modified=native.copy()
            for bit in range(4):
                if mask&(1<<bit): modified[:,bit]=np.where(modified[:,bit]==12,4,modified[:,bit])
            code=sum(modified[:,i].astype(np.uint16)<<(i*4) for i in range(4))
            self.assertTrue(np.all(lookup[code]!=65535))
        colors=np.frombuffer(data,dtype='<u2',count=77*4*h[4],offset=h[8]).reshape(77,4,h[4])
        solids=np.frombuffer(data,dtype='<u2',count=77*4*16,offset=h[9]).reshape(77,4,16)
        for r in range(11):
            for b in range(7):
                for state in range(4):
                    p=palette.copy();p[6]=(r,r,b)
                    if state&1: p[3:6]=15
                    for samples,table,opaque in ((representative,colors,32768),(np.repeat(np.arange(16)[:,None],4,axis=1),solids,32768),(base,background[:,:,1:],0)):
                        expected=color(samples,p)
                        if state&2:
                            channels=np.stack([expected&31,(expected>>5)&31,(expected>>10)&31],axis=-1).astype(np.int64)
                            light=(channels@np.array([77,150,29])+128)//256
                            component=31-(19*light+15)//31
                            expected=component|component<<5|31<<10
                        self.assertTrue(np.array_equal(table[r*7+b,state],expected|opaque))
        self.assertEqual(data[h[10]:h[12]],palette.astype(np.uint8).tobytes())

    def test_exact_centered_independent_images_and_shake_only_palettes(self):
        data=Path('nitrofs/sariel_form_change.bin').read_bytes()
        h=struct.unpack_from('<4s15I',data)
        self.assertEqual(h[:4],(b'SFC2',len(data),256,192));self.assertEqual(h[13:],(2,4,0))
        self.assertLessEqual(len(data),256000)
        sizes=[49152,49152,5632,h[4]*2,h[5]*2,2816,240]
        at=64
        for offset,size in zip(h[6:13],sizes): self.assertEqual(offset,at);at+=size
        self.assertEqual(at,len(data))
        samples=[];palettes=[]
        for arena in range(1,7):
            image,palette,size=decode_grp(Path(f'assets/hdi_dump/BOSS6_A{arena}.GRP').read_bytes())
            self.assertEqual(size,(400,640));image=np.asarray(image,dtype=np.uint8)
            palettes.append(np.asarray(palette,dtype=np.int64)//17)
            if arena>=5:
                # Native centered X64..575, Y16..399; average only image
                # samples, NEVER old/new pixels selected by the checkerboard.
                crop=image[16:,64:576]
                q=np.stack([crop[::2,::2],crop[::2,1::2],crop[1::2,::2],crop[1::2,1::2]],axis=-1)
                unique=np.unique(np.sort(q.reshape(-1,4),axis=-1),axis=0)
                indices=np.frombuffer(data,dtype=np.uint8,count=49152,offset=h[6+arena-5])
                self.assertEqual(len(unique),h[4+arena-5])
                self.assertTrue(np.array_equal(unique[indices],np.sort(q.reshape(-1,4),axis=-1)))
                samples.append(unique)
        target=palettes[4].copy();target[15]=0
        self.assertEqual(data[h[12]:],np.stack([*palettes[:4],target]).astype(np.uint8).tobytes())
        codes=np.frombuffer(data,dtype='<u2',count=4*352,offset=h[11]).reshape(4,352)
        reps=np.stack([(codes>>(4*i))&15 for i in range(4)],axis=-1)
        old=np.frombuffer(data,dtype='<u2',count=4*2*352,offset=h[8]).reshape(4,2,352)
        incoming=np.frombuffer(data,dtype='<u2',count=h[4],offset=h[9])
        # One OWN palette, independent of all four outgoing arenas. No source
        # palette-convergence ramp and no checkerboard old/new RGB mixtures.
        self.assertTrue(np.array_equal(color(samples[0],target)|32768,incoming))
        indexed=Path('nitrofs/sariel_indexed.bin').read_bytes()
        a4=Path('nitrofs/sariel_arena4.bin').read_bytes()[16:]
        art=Path('nitrofs/sariel_art.bin').read_bytes()
        obj_offset=struct.unpack_from('<I',art,36)[0];obj_count=struct.unpack_from('<I',art,52)[0]
        obj=np.frombuffer(art,dtype='<u2',count=288,offset=obj_offset).reshape(2,144)
        for arena in range(4):
            cache=a4 if arena==3 else indexed;local=0 if arena==3 else arena
            approved=np.frombuffer(cache,dtype='<u2',count=416,offset=32+local*832).reshape(2,208)
            classes=np.frombuffer(cache,dtype=np.uint8,count=208,offset=32+(1 if arena==3 else 3)*832+local*208)
            flash=palettes[arena].copy();flash[3:6]=15
            for state,palette in enumerate((palettes[arena],flash)):
                self.assertTrue(np.array_equal(color(reps[arena,2:208],palette),approved[state,2:]))
                if arena==0:
                    self.assertTrue(np.array_equal(color(reps[arena,208:208+obj_count],palette),obj[state,:obj_count]))
            coverage=((reps[arena,2:208]>=3)&(reps[arena,2:208]<=5)).sum(axis=-1)
            self.assertTrue(np.array_equal(coverage,classes[2:]))
            current=palettes[arena].copy();current[15]=0
            white=current.copy();white[15]=15
            stages=[current,white] # ONLY the initial shake; frozen state0 during dissolve
            for state,palette in enumerate(stages):
                expected=color(reps[arena],palette);expected[:2]=0
                expected[208+(obj_count if arena==0 else 0):]=0
                self.assertTrue(np.array_equal(expected,old[arena,state]))
        palette=palettes[5].copy();palette[6]=0
        final=np.frombuffer(data,dtype='<u2',count=h[5],offset=h[10])
        self.assertTrue(np.array_equal(final,color(samples[1],palette)|32768))
        self.assertTrue(np.all(final&32768)) # RGB black is still OPAQUE
