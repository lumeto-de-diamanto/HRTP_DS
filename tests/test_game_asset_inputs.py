"""Layout/name independence without bundling another copyrighted HDI."""
from pathlib import Path
import struct
import tempfile
import unittest

from extract_game_assets import (ARCHIVE_MEMBERS, HEADER_ENTRY_SIZE, LOOSE_MEMBERS,
                                 PACKFILE_NAME, stage_game_assets)


def fixture(root, directory, archive_name, lowercase=False):
    game = root / directory
    game.mkdir(parents=True, exist_ok=True)
    header_end = (len(ARCHIVE_MEMBERS)+1)*HEADER_ENTRY_SIZE
    data = bytearray(header_end)
    for i, name in enumerate(sorted(ARCHIVE_MEMBERS)):
        encoded = bytes(b ^ 255 for b in name.encode()).ljust(13, b'\0')
        struct.pack_into('<2sb13sIIII', data, i*32, b'\1\1', 0, encoded,
                         1, 1, header_end+i, 0)
    data.extend(b'data')
    (game / archive_name).write_bytes(data)
    for name in LOOSE_MEMBERS | {'CLEAR3.GRP', 'ED1A.GRP'}:
        (game / (name.lower() if lowercase else name)).write_bytes(name.encode())
    return game


class GameInputTests(unittest.TestCase):
    def test_music_aliases_are_staged_from_present_source_and_validated(self):
        with tempfile.TemporaryDirectory(dir='/tmp/opencode') as directory:
            root = Path(directory)
            game = fixture(root, 'raw', 'renamed.arc')
            (game / 'ZIPANGU.MDT').write_bytes(b'music')
            tracks = [dict(source='ST7.MDT', aliases=['ZIPANGU.MDT'])]
            out = root / 'out'
            stage_game_assets(game, out, ['ST7.MDT'], tracks)
            self.assertEqual((out / 'ST7.MDT').read_bytes(), b'music')
            (game / 'ST7.MDT').write_bytes(b'different music')
            with self.assertRaisesRegex(ValueError, 'nonidentical music aliases'):
                stage_game_assets(game, out, tracks=tracks)
            self.assertEqual((out / 'ST7.MDT').read_bytes(), b'music')
            (game / 'ST7.MDT').unlink(); (game / 'ZIPANGU.MDT').unlink()
            with self.assertRaisesRegex(ValueError, 'missing music'):
                stage_game_assets(game, out, tracks=tracks)
            self.assertEqual((out / 'ST7.MDT').read_bytes(), b'music')

    def test_root_and_nested_renamed_archive_stage_identical_inputs(self):
        with tempfile.TemporaryDirectory(dir='/tmp/opencode') as directory:
            root = Path(directory)
            for folder, name, lowercase in (('raw1', PACKFILE_NAME, False),
                                             ('raw2/partition1/TH1', 'REIIDENE.TH', True)):
                game = fixture(root, folder, name, lowercase)
                out = root / ('out' + str(lowercase))
                out.mkdir(); (out / 'STALE.MDT').write_bytes(b'old HDI input')
                stage_game_assets(root / folder.split('/')[0], out, ['CLEAR3.GRP'])
                self.assertEqual((out / PACKFILE_NAME).read_bytes(), (game / name).read_bytes())
                for logical in LOOSE_MEMBERS | {'CLEAR3.GRP', 'ED1A.GRP'}:
                    self.assertEqual((out / logical).read_bytes(), logical.encode())
                self.assertFalse((out / 'TH1').exists())
                self.assertFalse((out / 'STALE.MDT').exists())

    def test_archive_with_matching_names_but_invalid_bounds_is_not_selected(self):
        with tempfile.TemporaryDirectory(dir='/tmp/opencode') as directory:
            root = Path(directory)
            game = fixture(root, 'raw', 'renamed.arc')
            archive = game / 'renamed.arc'
            raw = bytearray(archive.read_bytes())
            struct.pack_into('<I', raw, 24, len(raw)+1)
            archive.write_bytes(raw)
            with self.assertRaisesRegex(ValueError, 'found 0'):
                stage_game_assets(game, root / 'out')
            self.assertFalse((root / 'out').exists())

    def test_rejects_ambiguous_missing_and_invalid_inputs_before_publication(self):
        with tempfile.TemporaryDirectory(dir='/tmp/opencode') as directory:
            root = Path(directory)
            raw, out = root / 'raw', root / 'out'
            out.mkdir(); (out / 'keep').write_bytes(b'unchanged')
            one = fixture(raw, 'ONE', 'RENAMED.BIN')
            with self.assertRaisesRegex(ValueError, 'missing:'):
                stage_game_assets(raw, out, ['NOTHERE.GRP'])
            (one / 'st0.grp').write_bytes(b'conflict')
            with self.assertRaisesRegex(ValueError, 'ambiguous case-insensitive'):
                stage_game_assets(raw, out)
            (one / 'st0.grp').unlink()
            two = fixture(raw, 'TWO', 'OTHER.BIN')
            with self.assertRaisesRegex(ValueError, 'found 2'):
                stage_game_assets(raw, out)
            (one / 'RENAMED.BIN').write_bytes(b'bad')
            (two / 'OTHER.BIN').write_bytes(b'bad')
            with self.assertRaisesRegex(ValueError, 'found 0'):
                stage_game_assets(raw, out)
            self.assertEqual(list(out.iterdir()), [out / 'keep'])
            self.assertEqual((out / 'keep').read_bytes(), b'unchanged')
