"""Bootability, required resources and memory/format bounds of the final game ROM."""
from pathlib import Path
import json
import re
import struct
import unittest

from nds_files import nitro_files


def crc16(data):
    value = 0xffff
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xa001 if value & 1 else 0)
    return value


class RomRuntimeTests(unittest.TestCase):
    rom_path = 'hrtp_ds_emulator.nds'
    map_path = 'build/arm9.map'
    game_code = b'HRTJ'
    @classmethod
    def setUpClass(cls):
        cls.rom = Path(cls.rom_path).read_bytes()
        cls.files = nitro_files(cls.rom)

    def test_ds_boot_header_integrity_and_load_regions(self):
        self.assertEqual(self.rom[0xc:0x10], self.game_code)
        self.assertEqual(self.rom[0x12], 0)
        self.assertEqual(self.rom[0x1f] & 4, 0)
        self.assertEqual(struct.unpack_from('<I', self.rom, 0x84)[0], 0x4000)
        arm9 = struct.unpack_from('<I', self.rom, 0x20)[0]
        self.assertGreaterEqual(arm9, 0x4000)
        self.assertLess(arm9, 0x8000)
        self.assertEqual(arm9 % 0x200, 0)
        for start, end, checksum in ((arm9, 0x8000, 0x6c), (0, 0x15e, 0x15e), (0xc0, 0x15c, 0x15c)):
            self.assertEqual(crc16(self.rom[start:end]), struct.unpack_from('<H', self.rom, checksum)[0])
        regions = []
        for offset in (0x20, 0x30):
            position, entry, address, size = struct.unpack_from('<4I', self.rom, offset)
            self.assertGreater(size, 0)
            self.assertLessEqual(position + size, len(self.rom))
            self.assertTrue(0x02000000 <= address <= entry < address + size <= 0x02400000)
            regions.append((address, address + size))
        self.assertLessEqual(regions[0][1], regions[1][0])
        banner = struct.unpack_from('<I', self.rom, 0x68)[0]
        self.assertGreaterEqual(banner, 0x200)
        self.assertEqual(len(self.rom[banner:banner + 0x840]), 0x840)
        self.assertEqual(crc16(self.rom[banner + 0x20:banner + 0x840]), struct.unpack_from('<H', self.rom, banner + 2)[0])

    def test_required_scenery_and_boss_resources_are_readable(self):
        for name in [f'st{i}' for i in range(7)] + ['boss1', 'boss3']:
            self.assertEqual(len(self.files[name + '.bin']), 320 * 192)
        magic = {'mima_art': b'MIM1', 'kikuri_art': b'KIK1', 'yuugenmagan_art': b'YMG1',
                 'elis_art': b'ELS4', 'sariel_art': b'SRA7', 'sariel_arena3': b'SA31',
                 'sariel_indexed': b'SIQ2', 'sariel_arena4': b'SA41', 'sariel_effects': b'SFX1',
                 'sariel_return': b'SR12', 'sariel_arena2_native': b'SN21',
                 'sariel_form_change': b'SFC2', 'sariel_form2': b'SF22'}
        for name, signature in magic.items():
            with self.subTest(asset=name):
                blob = self.files[name + '.bin']
                self.assertGreater(len(blob), 16)
                self.assertEqual(blob[:4], signature)
        for name in ('konngara_intro', 'konngara_combat', 'konngara_slash', 'konngara_defeat'):
            self.assertGreater(len(self.files[name + '.bin']), 16)

    def test_music_and_sfx_format_and_sample_bounds(self):
        tracks = json.loads(Path('audio/tracks.json').read_text())['tracks']
        expected = {f'audio/native/{t["id"]}.nsq' for t in tracks if t.get('playable', True)}
        self.assertEqual({name for name in self.files if name.endswith('.nsq')}, expected)
        for name in expected:
            blob = self.files[name]
            h = struct.unpack_from('<8s14I', blob)
            self.assertEqual(h[0:3], (b'HRNSQ01\0', 1, len(blob)))
            self.assertTrue(0 < len(blob) < 1024 * 1024)
            self.assertTrue(h[3] > 0 and h[4] == 15 and h[10] > 0)
            self.assertLessEqual(h[6] + h[3] * 64, len(blob))
            self.assertLessEqual(h[7] + h[4] * 32, len(blob))
            self.assertLessEqual(h[8] + h[5] * 16, len(blob))
            self.assertLessEqual(h[14] + 288, len(blob))
            for i in range(h[3]):
                offset, size, loop_start, loop_end, c5, flags = struct.unpack_from('<6I', blob, h[6] + i * 64)
                self.assertTrue(offset >= h[9] and size >= 16 and offset + size <= len(blob))
                self.assertEqual((offset | size) % 4, 0)
                self.assertGreater(c5, 0)
                if flags:
                    self.assertTrue(0 <= loop_start < loop_end <= size)
            for i in range(h[4]):
                _, slot, first, count, loop, _, _, _ = struct.unpack_from('<8I', blob, h[7] + i * 32)
                self.assertEqual(slot, i)
                self.assertLessEqual(first + count, h[5])
                self.assertTrue(loop == 0xffffffff or loop < count)
        bank = self.files['audio/sfx.bin']
        magic, version, size, count, table, period, gain = struct.unpack_from('<8s6I', bank)
        self.assertEqual((magic, version, size, count), (b'HRNSFX1\0', 1, len(bank), 17))
        self.assertTrue(0 < period <= 65535 and gain <= 65535 and len(bank) < 1024 * 1024)
        self.assertLessEqual(table + count * 8, len(bank))
        for i in range(count):
            offset, length = struct.unpack_from('<II', bank, table + i * 8)
            self.assertTrue(offset >= table + count * 8 and length >= 16 and offset + length <= len(bank))
            self.assertEqual((offset | length) % 4, 0)

    def test_konngara_intro_palettes_and_page_indices_are_bounded(self):
        blob = self.files['konngara_intro.bin']
        magic, width, height, pages, count, size = struct.unpack_from('<4sHHHHI', blob)
        self.assertEqual((magic, width, height, pages, size), (b'KGI3', 320, 200, 3, len(blob)))
        self.assertTrue(0 < count <= 3876)
        offset = 16 + 17*count*2
        self.assertEqual(size, offset + pages*width*height*2)
        self.assertTrue(all(color & 0x8000 for color in struct.unpack_from(f'<{17*count}H', blob, 16)))
        self.assertTrue(all(index < count for (index,) in struct.iter_unpack('<H', blob[offset:])))

    def test_konngara_outro_streamed_pages_and_palettes_are_bounded(self):
        blob = self.files['konngara_defeat.bin']
        magic, width, height, pages, white_red, size = struct.unpack_from('<4sHHHHI', blob)
        self.assertEqual((magic, width, height, pages, size), (b'KGD2', 320, 200, 10, len(blob)))
        self.assertLessEqual(white_red, 15)
        offset = 16 + pages*12
        for page in range(pages):
            count, reserved, palette, pixels = struct.unpack_from('<HHII', blob, 16+page*12)
            self.assertTrue(0 < count <= (207 if page==9 else 255))
            self.assertEqual((reserved, palette, pixels), (0, offset, offset+count*4))
            self.assertLessEqual(count*4+width*height, 65536)  # each fixed staging half-page
            end = pixels + width*height
            self.assertLessEqual(end, len(blob))
            self.assertTrue(all(color < 0x8000 for color in struct.unpack_from(f'<{count*2}H', blob, palette)))
            self.assertTrue(all(0 < index <= count for index in blob[pixels:end]))
            offset = end
        self.assertEqual(offset, size)

    def test_title_art_fits_both_bitmap_screens(self):
        blob = self.files['title.bin']
        (magic, width, height, frame_width, frame_height, orb_width, orb_height,
         textures, bpp, size) = struct.unpack_from('<8s8HI', blob)
        self.assertEqual(magic, b'HTITLE5\0')
        self.assertEqual((width, height, frame_width, frame_height), (256, 192, 208, 154))
        self.assertLessEqual(24 + frame_width, 256)
        self.assertLessEqual(27 + frame_height, 192)
        self.assertEqual((orb_width, orb_height, textures, bpp, size), (512, 512, 1, 2, len(blob)))
        self.assertLessEqual(256*256 + orb_width*orb_height, 384*1024)  # A+B+D bitmap VRAM
        palette = struct.unpack_from('<256H', blob, 28)
        self.assertTrue(all(color < 0x8000 for color in palette))
        self.assertEqual(palette[0], 0)
        offset = 28 + 512
        lettering = blob[offset:offset + width * height]
        self.assertEqual(len(lettering), width * height)
        self.assertTrue(all(index < len(palette) for index in lettering))
        self.assertTrue(any(lettering))
        offset += width * height
        self.assertTrue(all(color < 0x8000 for color in struct.unpack_from('<16H', blob, offset)))
        offset += 32 + frame_width * frame_height // 2
        self.assertEqual(offset + orb_width * orb_height * bpp // 8, len(blob))
        self.assertTrue(any(blob[offset:]))
        self.assertLess(len(blob), 192*1024)  # one packed texture, not an animation sequence

    def test_ending_pictures_fit_without_cropping_or_runtime_allocation(self):
        names = 'ED1A ED1B ED1C ED1D ED1E ED2A ED3A ED3B ED4A ED5A ED5B ED5C ENDB_A ENDB_B'.split()
        expected = {f'ending_{name}.bin' for name in names}
        self.assertEqual({name for name in self.files if name.startswith('ending_')}, expected)
        for name in expected:
            blob = self.files[name]
            magic, width, height, source_width, source_height, pictures, bpp, size = struct.unpack_from('<8s6HI', blob)
            self.assertEqual(magic, b'HREND1\0\0')
            self.assertEqual((width, height, source_width, source_height, pictures, bpp), (256, 160, 320, 200, 4, 4))
            self.assertEqual(width * source_height, height * source_width)
            self.assertTrue(width <= 256 and height <= 192)
            self.assertEqual(size, len(blob))
            self.assertEqual(size, 24 + 32 + pictures * width * height * bpp // 8)
            self.assertLessEqual(size, 256 * 1024)  # existing fixed scene workspace
            self.assertTrue(all(color < 0x8000 for color in struct.unpack_from('<16H', blob, 24)))

    def test_ending_animation_keeps_unchanged_picture_regions_stable(self):
        import numpy as np
        from PIL import Image, ImageFilter
        from grp_to_bin import decode_grp
        # Relational visual regression, not a golden image: equal source
        # neighborhoods must keep their displayed colors between animation cels.
        # A conservative independent9x9 halo covers the production cubic kernel.
        for name in ('ED1C', 'ED1D', 'ED5A'):
            source, _, shape = decode_grp((Path('assets/hdi_dump') / (name + '.GRP')).read_bytes())
            self.assertEqual(shape, (400, 640))
            source = np.asarray(source, dtype=np.uint8)
            quarters = [source[(i//2)*200:(i//2+1)*200, (i%2)*320:(i%2+1)*320] for i in range(4)]
            blob = self.files[f'ending_{name}.bin']
            colors = np.array(struct.unpack_from('<16H', blob, 24))
            packed = np.frombuffer(blob, dtype=np.uint8, offset=56).reshape(4, 160, 128)
            pixels = np.empty((4, 160, 256), dtype=np.uint8)
            pixels[:, :, 0::2] = packed & 15
            pixels[:, :, 1::2] = packed >> 4
            for cel in range(1, 4):
                for previous in range(cel):
                    changed = Image.fromarray((quarters[cel] != quarters[previous]).astype(np.uint8) * 255)
                    halo = changed.filter(ImageFilter.MaxFilter(9)).resize((256, 160), Image.Resampling.NEAREST)
                    same = np.asarray(halo) == 0
                    self.assertFalse(np.any(colors[pixels[cel][same]] != colors[pixels[previous][same]]),
                                     f'{name} cels{previous}/{cel}: unchanged artwork shimmers')

    def test_verdict_preserves_complete_unscaled_portrait_across_both_screens(self):
        import numpy as np
        from grp_to_bin import decode_grp
        blob = self.files['verdict.bin']
        magic, width, height, pw, ph, x, y, size = struct.unpack_from('<8s6HI', blob)
        self.assertEqual((magic, width, height, size), (b'HRVART1\0', 256, 384, len(blob)))
        self.assertEqual(size, 56 + width*height//2)
        self.assertLess(size, 256*1024)
        source, palette, shape = decode_grp(Path('assets/hdi_dump/ENDM_A.GRP').read_bytes())
        self.assertEqual(shape, (400, 640))
        source = np.asarray(source, dtype=np.uint8)
        rgb = np.asarray(palette, dtype=np.uint8)
        ys, xs = np.nonzero(np.any(rgb[source] != 0, axis=2))
        left, top, right, bottom = xs.min(), ys.min(), xs.max()+1, ys.max()+1
        self.assertEqual((pw, ph), (right-left, bottom-top))
        self.assertEqual((x, y), ((width-pw)//2, (height-ph)//2))
        packed = np.frombuffer(blob, dtype=np.uint8, offset=56)
        output = np.empty(width*height, dtype=np.uint8)
        output[0::2], output[1::2] = packed & 15, packed >> 4
        output = output.reshape(height, width)
        colors = struct.unpack_from('<16H', blob, 24)
        self.assertTrue(all(color < 0x8000 for color in colors))
        self.assertTrue(any(colors[i] for row in output[:192] for i in row))
        self.assertTrue(any(colors[i] for row in output[192:] for i in row))
        matte = np.ones((height, width), dtype=bool);matte[y:y+ph, x:x+pw] = False
        self.assertTrue(all(colors[i] == 0 for i in output[matte]))

    def test_boss_and_resident_audio_fit_actual_ds_heap(self):
        link = Path(self.map_path).read_text()
        def address(symbol):
            match = re.search(r'0x([0-9a-fA-F]+)\s+' + re.escape(symbol) + r'\s*=', link)
            self.assertIsNotNone(match, symbol)
            return int(match[1], 16)
        available = address('__eheap_end') - address('__end__')
        largest_song = max(len(blob) for name, blob in self.files.items() if name.endswith('.nsq'))
        size = lambda name: len(self.files[name + '.bin'])
        # The shared render workspace and Sariel's effects/return arrays are
        # already in __end__: do not count fixed RAM a second time as heap.
        # Outgoing artwork is released before these mutually exclusive loads;
        # conservatively pair EVERY phase with the largest packaged PCM bank.
        artwork = max(size('mima_art'), size('yuugenmagan_art'), size('kikuri_art'), size('elis_art'),
                      size('konngara_intro'),
                      size('konngara_combat') + size('konngara_slash'),
                      size('sariel_art') + size('sariel_indexed'), 574810)  # bounded form2 capacity
        required = artwork + len(self.files['audio/sfx.bin']) + largest_song + 65536
        self.assertLess(required, available)


class FlashcartRomRuntimeTests(RomRuntimeTests):
    rom_path = 'hrtp_ds_flashcart.nds'
    map_path = 'build/arm9_flashcart.map'
    game_code = b'####'


if __name__ == '__main__':
    unittest.main()
