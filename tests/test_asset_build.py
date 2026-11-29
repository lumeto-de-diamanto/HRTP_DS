#!/usr/bin/env python3
"""Real clean/incremental/parallel graphics builds in disposable workspaces.

Only original inputs and tools are shared read-only via symlinks. Never clean
or delete the production assets tree to exercise dependency recovery.
"""
from pathlib import Path
import hashlib
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class AssetBuildTests(unittest.TestCase):
    def make_assets(self, root, jobs):
        result = subprocess.run(['make', f'-j{jobs}', '-f', 'assets/Makefile', 'assets'],
                                cwd=root, capture_output=True, text=True, timeout=90)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result.stdout

    def snapshot(self, root):
        return {str(p.relative_to(root)): (p.stat().st_mtime_ns,
                                          hashlib.sha256(p.read_bytes()).hexdigest())
                for directory in ('assets/processed', 'nitrofs')
                for p in (root / directory).rglob('*') if p.is_file()}

    def test_clean_builds_and_missing_output_recovery(self):
        # One clean parallel build is enough. Exercise serial no-op/recovery
        # below in the same workspace instead of rebuilding every asset twice.
        for jobs in (8,):
            with self.subTest(jobs=jobs), tempfile.TemporaryDirectory(
                    prefix='hrtp-assets-', dir='/tmp/opencode') as directory:
                root = Path(directory)
                (root / 'assets').mkdir()
                (root / 'tools').symlink_to(ROOT / 'tools', target_is_directory=True)
                for name in ('Makefile', 'th01.hdi', 'font.bmp', 'sprites', 'fonts', 'licenses'):
                    (root / 'assets' / name).symlink_to(ROOT / 'assets' / name)
                output = self.make_assets(root, jobs)
                self.assertEqual(output.count('ASSETS  extracting assets/hdi_dump/'), 1)
                self.assertEqual(output.count('file(s) extracted to '), 1)
                before = self.snapshot(root)
                for scene in range(8):
                    self.assertIn(f'assets/processed/stagedat/stagedat{scene}.h', before)
                self.assertIn('nitrofs/konngara_intro.bin', before)
                self.assertIn('nitrofs/konngara_art.bin', before)
                self.assertIn('nitrofs/konngara_combat.bin', before)
                self.assertIn('nitrofs/konngara_slash.bin', before)
                self.assertIn('nitrofs/konngara_defeat.bin', before)
                self.assertIn('assets/processed/sprites/BombKuji.h', before)
                self.assertIn('assets/processed/sprites/OrbArrow.h', before)
                self.assertIn('assets/processed/sprites/BossArrow.h', before)
                self.assertIn('assets/processed/sprites/RadarIcons.h', before)
                self.assertIn('assets/processed/backgrounds/boss3.h', before)
                self.assertIn('nitrofs/boss3.bin', before)
                self.assertIn('nitrofs/mima_art.bin', before)
                self.assertIn('nitrofs/kikuri_art.bin', before)
                self.assertIn('nitrofs/yuugenmagan_art.bin', before)
                self.assertIn('nitrofs/elis_art.bin', before)
                self.assertIn('nitrofs/sariel_art.bin', before)
                self.assertIn('nitrofs/sariel_arena3.bin', before)
                self.assertIn('nitrofs/sariel_indexed.bin', before)
                self.assertIn('nitrofs/sariel_arena4.bin', before)
                self.assertIn('nitrofs/sariel_effects.bin', before)
                self.assertIn('nitrofs/sariel_return.bin', before)
                self.assertIn('nitrofs/sariel_arena2_native.bin', before)
                self.assertIn('nitrofs/sariel_form_change.bin', before)
                self.assertIn('nitrofs/sariel_form2.bin', before)
                self.assertIn('assets/processed/sprites/SarielLeaf.h', before)
                for name in ('Missile','PelletCloud','Pillar'):
                    self.assertIn(f'assets/processed/sprites/{name}.h', before)
                self.assertIn('assets/processed/backgrounds/MimaPaletteFx.h', before)
                self.assertIn('assets/processed/backgrounds/MimaDefeatPalette.h', before)
                self.assertIn('assets/processed/backgrounds/HudPattern.h', before)
                self.assertIn('assets/processed/backgrounds/RoundResults.h', before)
                self.assertIn('assets/processed/fonts/ResultsSerif.h', before)
                self.assertIn('nitrofs/licenses/LibreBodoni-OFL.txt', before)
                for scene in range(7):
                    self.assertEqual((root / f'nitrofs/st{scene}.bin').stat().st_size, 61440)
                self.assertIn('FONT16X16_GLYPH_COUNT 272',
                              (root / 'assets/processed/fonts/font16x16.h').read_text())
                self.make_assets(root, 1)
                self.assertEqual(self.snapshot(root), before, 'second build must be a no-op')

                (root / 'nitrofs/konngara_combat.bin').unlink()
                self.make_assets(root, 1)
                recovered = self.snapshot(root)
                self.assertEqual(recovered['nitrofs/konngara_combat.bin'][1], before['nitrofs/konngara_combat.bin'][1])
                self.assertEqual({p: v for p, v in recovered.items() if p != 'nitrofs/konngara_combat.bin'},
                                 {p: v for p, v in before.items() if p != 'nitrofs/konngara_combat.bin'})

                # Recover each half of a converter's paired output, as well as
                # missing extraction members with their old stamps still present.
                for path in ('nitrofs/st0.bin', 'assets/processed/backgrounds/boss1.h',
                              'nitrofs/sariel_form2.bin',
                              'assets/processed/sprites/SarielLeaf.h', 'assets/packfile/BOSS6GR4.GRC',
                              'assets/packfile/STAGE0.DAT', 'assets/hdi_dump/BOSS8_D2.GRP',
                              'assets/hdi_dump/ST7.MDT', 'assets/hdi_dump/ZIPANGU.MDT',
                             'nitrofs/konngara_art.bin', 'nitrofs/konngara_combat.bin', 'nitrofs/konngara_slash.bin', 'assets/packfile/BOSS8_E1.BOS',
                              'assets/hdi_dump/BOSS8.GRZ', 'nitrofs/konngara_defeat.bin',
                               'assets/packfile/KUZI1.GRC', 'assets/processed/sprites/BombKuji.h',
                               'assets/hdi_dump/CLEAR3.GRP', 'assets/processed/backgrounds/HudPattern.h',
                                'assets/processed/backgrounds/RoundResults.h',
                                'assets/processed/fonts/ResultsSerif.h',
                                 'assets/processed/sprites/OrbArrow.h',
                                  'assets/processed/sprites/BossArrow.h',
                                  'assets/processed/sprites/RadarIcons.h',
                                 'assets/processed/backgrounds/boss3.h', 'nitrofs/boss3.bin',
                                  'nitrofs/mima_art.bin', 'assets/hdi_dump/BOSS3.GRP',
                                  'nitrofs/kikuri_art.bin', 'assets/hdi_dump/BOSS4.GRP',
                                  'assets/packfile/TAMASII.BOS', 'assets/packfile/TAMASII2.BOS',
                                   'assets/packfile/TAMAYEN.PTN',
                                   'nitrofs/yuugenmagan_art.bin', 'assets/hdi_dump/BOSS2.GRP',
                                    'assets/packfile/BOSS2.BOS',
                                     'nitrofs/elis_art.bin', 'assets/hdi_dump/BOSS5.GRP',
                                        'nitrofs/sariel_art.bin', 'nitrofs/sariel_arena3.bin', 'nitrofs/sariel_indexed.bin', 'nitrofs/sariel_arena4.bin', 'nitrofs/sariel_effects.bin', 'nitrofs/sariel_return.bin', 'nitrofs/sariel_arena2_native.bin', 'nitrofs/sariel_form_change.bin', 'assets/hdi_dump/BOSS6_L.GRP', 'assets/hdi_dump/BOSS6_H.GRP', 'assets/hdi_dump/BOSS6_A1.GRP', 'assets/hdi_dump/BOSS6_A2.GRP', 'assets/hdi_dump/BOSS6_A3.GRP', 'assets/hdi_dump/BOSS6_A4.GRP', 'assets/hdi_dump/BOSS6_A5.GRP', 'assets/hdi_dump/BOSS6_A6.GRP',
                                      'assets/packfile/BOSS6_1.BOS', 'assets/packfile/BOSS6_2.BOS', 'assets/packfile/BOSS6_3.BOS', 'assets/packfile/BOSS6GR1.GRC', 'assets/packfile/BOSS6GR2.GRC', 'assets/packfile/BOSS6GR3.GRC',
                                    'assets/packfile/BOSS5.BOS', 'assets/packfile/BOSS5_2.BOS', 'assets/packfile/BOSS5_3.BOS', 'assets/packfile/BOSS5_GR.GRC',
                                  'assets/packfile/BOSS3_1.BOS', 'assets/packfile/BOSS3_2.BOS',
                                  'assets/packfile/BOSS3_M.PTN',
                                  'assets/processed/sprites/Missile.h',
                                   'assets/processed/sprites/PelletCloud.h',
                                   'assets/processed/sprites/Pillar.h',
                                   'assets/processed/backgrounds/MimaPaletteFx.h',
                                   'assets/processed/backgrounds/MimaDefeatPalette.h',
                                'nitrofs/licenses/LibreBodoni-OFL.txt'):
                    (root / path).unlink()
                self.make_assets(root, jobs)
                after = self.snapshot(root)
                self.assertEqual({p: v[1] for p, v in before.items()},
                                 {p: v[1] for p, v in after.items()})
                self.make_assets(root, jobs)
                self.assertEqual(self.snapshot(root), after)
                # A different valid PC-98 font must not rebuild or replace the
                # separate approved serif. Modify ONLY the disposable input,
                # never the user's symlink target/original font.bmp.
                alternate = bytearray((root / 'assets/font.bmp').read_bytes())
                offset = int.from_bytes(alternate[10:14], 'little')
                x, y = (0x23 - 0x20) * 16 + 7, 0x41 * 16 + 7  # fullwidth A
                alternate[offset + (2047-y)*256 + x//8] ^= 1 << (7-x%8)
                x,y=(0x45-0x20)*16+7,0x28*16+7  # enemy glyph: 敵
                alternate[offset + (2047-y)*256 + x//8] ^= 1 << (7-x%8)
                (root / 'assets/font.bmp').unlink()
                (root / 'assets/font.bmp').write_bytes(alternate)
                self.make_assets(root, jobs)
                variant = self.snapshot(root)
                self.assertEqual(variant['assets/processed/fonts/ResultsSerif.h'],
                                 after['assets/processed/fonts/ResultsSerif.h'])
                self.assertNotEqual(variant['assets/processed/fonts/font16x16.h'][1],
                                     after['assets/processed/fonts/font16x16.h'][1])
                self.assertNotEqual(variant['assets/processed/sprites/RadarIcons.h'][1],
                                    after['assets/processed/sprites/RadarIcons.h'][1])
                self.assertFalse((root / 'assets/sprites/radar/boss.png').exists())


if __name__ == '__main__':
    unittest.main()
