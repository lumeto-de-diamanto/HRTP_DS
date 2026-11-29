#!/usr/bin/env python3
"""DS-only header/integrity checks and exact generated NitroFS/font payloads."""
from pathlib import Path
import os
import re
import struct
import subprocess
import sys
import unittest

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from nds_files import nitro_files
from hud_pattern_to_h import pattern, results_crop
from test_viewport_assets import layout_bytes, results_font_bytes, radar_reference_icons


def crc16(data):
    value = 0xffff
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xa001 if value & 1 else 0)
    return value


class RomPackagingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rom = Path('hrtp_ds.nds').read_bytes()
        position, _, _, size = struct.unpack_from('<4I', cls.rom, 0x20)
        cls.arm9 = cls.rom[position:position + size]

    def test_obsolete_review_ui_is_not_in_arm9(self):
        for text in (b'LEAF + SPRAY CHECKPOINT\0', b'LEAF + RAIN CHECKPOINT\0',
                     b'LEAF + DOUBLE SPRAY CHECKPOINT\0',
                     b'SECOND FORM LOOP CHECKPOINT\0', b'LOOPS %d\0',
                     b'SECOND FORM DEFEAT CHECKPOINT\0', b'PHASE %d PATTERN %d\0',
                     b'LIMIT %d HP %d FRAME %d\0', b'LIMIT NONE HP %d FRAME %d\0',
                     b'SARIEL IMPLEMENTATION LIMIT\0', b'PROGRESSION NOT IMPLEMENTED\0',
                     b'MIMA ART REVIEW\0', b'YUUGENMAGAN ART REVIEW\0',
                     b'PRACTICE OVER\0', b'DEFEAT REVIEW COMPLETE\0'):
            self.assertNotIn(text,self.arm9)
        self.assertIn(b'MAKAI CLEARED\0',self.arm9)
        self.assertIn(b'Sariel %s error\n',self.arm9)
        self.assertIn(b'Native audio error:',self.arm9)

    def test_review_and_isolated_setup_symbols_are_not_in_arm9(self):
        toolchain = Path(os.environ.get('WONDERFUL_TOOLCHAIN', '/opt/wonderful'))
        tools = Path(os.environ.get('ARM_NONE_EABI_PATH',
                                   toolchain / 'toolchain/gcc-arm-none-eabi/bin'))
        result = subprocess.run([str(tools / 'arm-none-eabi-nm'), '-C', '--defined-only',
                                 'build/arm9.elf'], text=True, capture_output=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        symbols = result.stdout
        for name in ('konngara_art_preview(', 'KonngaraArtwork::', 'konngara_art_asset_valid(',
                     'konngara_intro_preview(', 'konngara_combat_review(',
                     'mima_art_review(', 'mima_phase1_review(', 'mima_death_animate(',
                     'yuugenmagan_art_review(', 'yuugenmagan_phase1_review(',
                     'yuugenmagan_death_animate(', 'sariel_checkpoint_text(',
                     'sariel_checkpoint_label(', 'SarielView::begin_form2(',
                     'SarielOpening::form2_checkpoint(', 'SarielOpening::form2_review_limit(',
                     'SarielOpening::reset(bool', 'SarielOpening::start_form2(bool',
                     'MimaPhase1::reset(bool', 'KikuriPhase1::reset(bool',
                     'ElisPhase1::reset(bool', 'YuugenMaganPhase1::reset(bool',
                     'KonngaraCombat::reset(int', 'irand_state(', 'irand_restore('):
            self.assertNotIn(name, symbols)
        for name in ('SarielOpening::reset_full()', 'SarielOpening::start_form2()',
                     'MimaPhase1::reset_full()', 'KikuriPhase1::reset_full()',
                     'ElisPhase1::reset_full()', 'YuugenMaganPhase1::reset_full()',
                     'KonngaraCombat::reset()', 'mima_entrance_play('):
            self.assertIn(name, symbols)

    def test_ds_only_header_and_checksums(self):
        self.assertEqual(self.rom[0x12], 0, 'ROM must identify as DS-only, not DS+DSi')
        self.assertEqual(struct.unpack_from('<I', self.rom, 0x84)[0], 0x4000)
        self.assertEqual(self.rom[0x1f] & 4, 0, 'legacy autostart must not bypass the firmware menu')
        arm9_offset = struct.unpack_from('<I', self.rom, 0x20)[0]
        self.assertGreaterEqual(arm9_offset, 0x4000)
        self.assertLess(arm9_offset, 0x8000)
        self.assertEqual(arm9_offset % 0x200, 0)
        self.assertEqual(crc16(self.rom[arm9_offset:0x8000]),
                         struct.unpack_from('<H', self.rom, 0x6c)[0])
        for start, end, checksum in ((0, 0x15e, 0x15e), (0xc0, 0x15c, 0x15c)):
            self.assertEqual(crc16(self.rom[start:end]),
                             struct.unpack_from('<H', self.rom, checksum)[0])

    def test_executables_fit_original_ds_main_ram(self):
        regions = []
        for cpu, offset in ((9, 0x20), (7, 0x30)):
            position, entry, address, size = struct.unpack_from('<4I', self.rom, offset)
            self.assertGreater(size, 0)
            self.assertGreaterEqual(position, 0x200)
            self.assertLessEqual(position + size, len(self.rom))
            self.assertGreaterEqual(address, 0x02000000)
            self.assertLessEqual(address + size, 0x02400000)
            self.assertTrue(address <= entry < address + size, f'ARM{cpu} entry')
            regions.append((address, address + size))
        self.assertLessEqual(regions[0][1], regions[1][0])

    def test_every_staged_nitrofs_file_is_exact(self):
        expected = {str(p.relative_to('nitrofs')): p.read_bytes()
                    for p in Path('nitrofs').rglob('*') if p.is_file()}
        self.assertTrue(expected)
        self.assertEqual(nitro_files(self.rom), expected)

    def test_mima_combat_assets_are_packaged(self):
        files = nitro_files(self.rom)
        self.assertEqual(len(files['boss3.bin']), 320 * 192)
        art = files['mima_art.bin']
        self.assertEqual(struct.unpack_from('<4sHHHHI', art),
                         (b'MIM1', 64, 96, 47, 3072, 144432))
        self.assertEqual(len(art), 144432)
        for name in ('Missile','PelletCloud','Pillar'):
            text=Path(f'assets/processed/sprites/{name}.h').read_text().split('= {',1)[1].split('};',1)[0]
            payload=bytes(map(int,re.findall(r'\b\d+\b',text)))
            self.assertIn(payload,self.arm9,f'missing/stale {name}')
        text=Path('assets/processed/backgrounds/MimaPaletteFx.h').read_text()
        values=[int(v,16) for v in re.findall(r'0x[0-9A-F]+',text)]
        self.assertIn(struct.pack('<'+'H'*len(values),*values),self.arm9)
        text=Path('assets/processed/backgrounds/MimaDefeatPalette.h').read_text()
        rgb=text.split('= {',1)[1].split('};',1)[0]
        self.assertIn(bytes(map(int,re.findall(r'\b\d+\b',rgb))),self.arm9)
        signatures=[int(v,16) for v in re.findall(r'0x[0-9A-F]+',text)]
        self.assertIn(struct.pack('<'+'I'*len(signatures),*signatures),self.arm9)

    def test_kikuri_asset_is_packaged(self):
        art=nitro_files(self.rom)['kikuri_art.bin']
        self.assertEqual(art,Path('nitrofs/kikuri_art.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s5H',art),(b'KIK1',640,400,3,3,4))
        count=struct.unpack_from('<H',art,14)[0]
        self.assertLessEqual(count,192)
        self.assertEqual(len(art),190736+count*2)

    def test_yuugenmagan_art_is_packaged(self):
        art=nitro_files(self.rom)['yuugenmagan_art.bin']
        self.assertEqual(art,Path('nitrofs/yuugenmagan_art.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s5H',art),(b'YMG1',64,48,7,512,5))
        count=struct.unpack_from('<H',art,14)[0]
        self.assertTrue(0<count<=192)
        self.assertEqual(len(art),61520+count*2+3584)

    def test_elis_art_is_packaged(self):
        art=nitro_files(self.rom)['elis_art.bin']
        self.assertEqual(art,Path('nitrofs/elis_art.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s5H',art),(b'ELS4',128,96,8,5,256))
        count=struct.unpack_from('<H',art,14)[0]
        self.assertEqual(len(art),61520+count*2+27024)

    def test_sariel_opening_is_packaged(self):
        art=nitro_files(self.rom)['sariel_art.bin']
        self.assertEqual(art,Path('nitrofs/sariel_art.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4sI',art),(b'SRA7',len(art)))
        arena3=nitro_files(self.rom)['sariel_arena3.bin']
        self.assertEqual(arena3,Path('nitrofs/sariel_arena3.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4sI',arena3),(b'SA31',len(arena3)))
        self.assertLessEqual(len(arena3),256000) # replaces intro maps inside art, not additional heap
        indexed=nitro_files(self.rom)['sariel_indexed.bin']
        self.assertEqual(indexed,Path('nitrofs/sariel_indexed.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4sI',indexed),(b'SIQ2',len(indexed)))
        arena4=nitro_files(self.rom)['sariel_arena4.bin']
        self.assertEqual(arena4,Path('nitrofs/sariel_arena4.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4sI',arena4),(b'SA41',len(arena4)))
        self.assertLessEqual((len(arena3)+3)//4*4+len(arena4),256000) # BOTH preloads reuse the intro allocation
        effects=nitro_files(self.rom)['sariel_effects.bin']
        self.assertEqual(effects,Path('nitrofs/sariel_effects.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s3I',effects),(b'SFX1',4112,16,16))
        self.assertNotIn('sariel_arena4_native.bin',nitro_files(self.rom))
        returning=nitro_files(self.rom)['sariel_return.bin']
        self.assertEqual(returning,Path('nitrofs/sariel_return.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s3I',returning),(b'SR12',8092,56,48))
        native2=nitro_files(self.rom)['sariel_arena2_native.bin']
        self.assertEqual(native2,Path('nitrofs/sariel_arena2_native.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s4I',native2),(b'SN21',len(native2),20,len(native2)-20,122880))
        change=nitro_files(self.rom)['sariel_form_change.bin']
        self.assertEqual(change,Path('nitrofs/sariel_form_change.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s3I',change),(b'SFC2',len(change),256,192))
        self.assertLessEqual(len(change),256000) # replaces retired first-form data; no new allocation
        form2=nitro_files(self.rom)['sariel_form2.bin']
        self.assertEqual(form2,Path('nitrofs/sariel_form2.bin').read_bytes())
        self.assertEqual(struct.unpack_from('<4s3I',form2),(b'SF22',len(form2),320,200))
        self.assertEqual(struct.unpack_from('<I',form2,56)[0],145)
        self.assertLessEqual(400000+len(form2),len(art)) # inside same old artwork allocation

    def test_sariel_and_resident_audio_fit_linked_ds_heap(self):
        files=nitro_files(self.rom);link=Path('build/arm9.map').read_text()
        def address(symbol):
            found=re.search(r'0x([0-9a-fA-F]+)\s+'+re.escape(symbol)+r'\s*=',link)
            self.assertIsNotNone(found,symbol)
            return int(found[1],16)
        available=address('__eheap_end')-address('__end__')
        largest_song=max(len(v) for k,v in files.items() if k.startswith('audio/native/') and k.endswith('.nsq'))
        required=len(files['sariel_art.bin'])+len(files['sariel_indexed.bin'])+len(files['sariel_effects.bin'])+len(files['sariel_return.bin'])+262144+len(files['audio/sfx.bin'])+largest_song+65536
        self.assertLess(required,available,'Sariel cache + resident audio +64KiB runtime reserve must fit actual ARM9 heap')

    def test_complete_font_is_linked_into_arm9(self):
        text = Path('assets/processed/fonts/font16x16.h').read_text()
        self.assertIn('FONT16X16_GLYPH_COUNT 272', text)
        codes = [int(v, 16) for v in re.findall(r'0x([0-9A-F]{4}), //', text)]
        rows = text.split('font16x16_rows', 1)[1]
        pixels = [int(v, 16) for v in re.findall(r'0x([0-9A-F]{4})', re.sub(r'//[^\n]*', '', rows))]
        for values in (codes, pixels):
            self.assertTrue(values)
            self.assertTrue(struct.pack('<' + 'H' * len(values), *values) in self.arm9,
                            'missing/stale linked font')
        self.assertIn(results_font_bytes(), self.arm9, 'missing/stale Libre Bodoni results font')
        self.assertEqual(nitro_files(self.rom)['licenses/LibreBodoni-OFL.txt'],
                          Path('assets/licenses/LibreBodoni-OFL.txt').read_bytes())

    def test_radar_png_and_current_font_pixels_are_linked_not_runtime_files(self):
        expected=bytearray(1)  # None icon
        for _,_,_,pixels in radar_reference_icons():
            expected.extend(pixels)
        self.assertIn(bytes(expected),self.arm9,'missing/stale radar art')
        self.assertFalse(any('radar' in name.lower() for name in nitro_files(self.rom)))

    def test_linked_stage_tables_and_results_patterns(self):
        clear = Path('assets/hdi_dump/CLEAR3.GRP').read_bytes()
        for payload in (pattern(clear), results_crop(clear)[0]):
            self.assertTrue(payload in self.arm9, 'missing/stale HUD/results pattern')
        # Scene7 is unused beta content; only scenes0..6 are reachable.
        for scene in range(7):
            self.assertTrue(layout_bytes(scene) in self.arm9, f'missing/stale STAGE{scene}')

    def test_linked_singyoku_bos_sheets(self):
        for name in ('SingyokuSphere', 'SingyokuFlash', 'SingyokuPerson', 'OrbArrow', 'BossArrow'):
            text = Path(f'assets/processed/sprites/{name}.h').read_text()
            words = [int(v, 16) for v in re.findall(r'0x[0-9a-fA-F]+', text)]
            self.assertTrue(words)
            self.assertTrue(struct.pack('<' + 'I' * len(words), *words) in self.arm9,
                            f'missing/stale {name}')

    def test_static_red_kanji_icon_is_exact_and_opaque(self):
        with Image.open('icon.gif') as image:
            self.assertEqual(image.size, (32, 32))
            self.assertEqual(image.n_frames, 1)
            self.assertNotIn('transparency', image.info)
            rgb = image.convert('RGB')
        colors = {color for _, color in rgb.getcolors(256)}
        self.assertLessEqual(len(colors), 15)  # plus the DS's reserved transparent slot
        self.assertIn((0, 0, 0), colors)
        self.assertIn((255, 0, 0), colors)
        self.assertTrue(all(g == b == 0 for _, g, b in colors))
        left, top, right, bottom = rgb.getbbox()
        self.assertGreaterEqual(min(left, top), 1)
        self.assertLessEqual(max(right, bottom), 31)
        self.assertEqual(max(right - left, bottom - top), 30)

        position = struct.unpack_from('<I', self.rom, 0x68)[0]
        self.assertGreaterEqual(position, 0x200)
        banner = self.rom[position:position + 0x840]
        self.assertEqual(struct.unpack_from('<H', banner)[0], 1)
        self.assertEqual(struct.unpack_from('<H', banner, 2)[0], crc16(banner[0x20:0x840]))
        palette = struct.unpack_from('<16H', banner, 0x220)
        for y in range(32):
            for x in range(32):
                address = 0x20 + ((y // 8) * 4 + x // 8) * 32 + (y % 8) * 4 + (x % 8) // 2
                index = (banner[address] >> ((x % 2) * 4)) & 15
                self.assertNotEqual(index, 0, 'black icon background must not be transparent')
                r, g, b = rgb.getpixel((x, y))
                self.assertEqual(palette[index], (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10))


if __name__ == '__main__':
    unittest.main()
