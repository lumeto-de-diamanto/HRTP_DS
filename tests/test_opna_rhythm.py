#!/usr/bin/env python3
"""Synthetic-only native PCM import tests; no Yamaha waveform is included."""
import hashlib
from pathlib import Path
import struct
import tempfile
import unittest
import wave

from import_opna_rhythm import DRUMS, load_rhythm
from native_audio.approval import rhythm_reference


def fixture(directory, *, silent=False):
    for i, (_, name) in enumerate(DRUMS):
        amplitude = 0 if silent else 1000 * (i + 1)
        with wave.open(str(directory / f'2608_{name}.WAV'), 'wb') as f:
            f.setparams((1, 2, 22050, 0, 'NONE', 'not compressed'))
            f.writeframes(struct.pack('<128h', *([amplitude, -amplitude] * 64)))


class RhythmTests(unittest.TestCase):
    def test_independent_reference_covers_formats_rates_rounding_and_padding(self):
        with tempfile.TemporaryDirectory(dir='/tmp/opencode') as d:
            directory = Path(d)
            for rate in (4000, 22050, 44100, 192000):
                for channels in (1, 2):
                    for width in (1, 2):
                        with self.subTest(rate=rate, channels=channels, width=width):
                            for _, name in DRUMS:
                                values = [((i*7919) % 65536)-32768 for i in range(257*channels)]
                                raw = (struct.pack('<'+'h'*len(values), *values) if width == 2
                                       else bytes((v+32768)//256 for v in values))
                                with wave.open(str(directory / f'2608_{name}.WAV'), 'wb') as out:
                                    out.setparams((channels, width, rate, 0, 'NONE', 'not compressed'))
                                    out.writeframes(raw)
                            actual, reference = load_rhythm(directory), rhythm_reference(directory)
                            for key, _ in DRUMS:
                                self.assertEqual(actual[key]['rate'], reference[key]['rate'])
                                self.assertEqual(actual[key]['pcm'], reference[key]['pcm'])
            for _, name in DRUMS:
                with wave.open(str(directory / f'2608_{name}.WAV'), 'wb') as out:
                    out.setparams((2, 2, 8000, 0, 'NONE', 'not compressed'))
                    out.writeframes(struct.pack('<32h', *([127, 129, 383, 385, -127, -129, -383, -385]*4)))
            self.assertEqual(rhythm_reference(directory)[36]['pcm'], bytes([0, 2, 0, 254]*4))

    def test_reference_rejects_missing_duplicate_silent_and_truncated_inputs(self):
        with tempfile.TemporaryDirectory(dir='/tmp/opencode') as d:
            directory = Path(d); fixture(directory)
            path = directory / '2608_BD.WAV'
            raw = path.read_bytes()
            path.unlink()
            with self.assertRaisesRegex(ValueError, 'missing'):
                rhythm_reference(directory)
            path.write_bytes(raw)
            duplicate = path.with_name(path.name.lower()); duplicate.write_bytes(raw)
            with self.assertRaisesRegex(ValueError, 'ambiguous'):
                rhythm_reference(directory)
            duplicate.unlink(); path.write_bytes(raw[:-1])
            with self.assertRaisesRegex(ValueError, 'truncated'):
                rhythm_reference(directory)
            fixture(directory, silent=True)
            with self.assertRaisesRegex(ValueError, 'silent'):
                rhythm_reference(directory)

    def test_common_gain_preserves_drum_level_differences(self):
        with tempfile.TemporaryDirectory() as d:
            directory = Path(d); fixture(directory)
            before = {p.name: p.read_bytes() for p in directory.iterdir()}
            samples = load_rhythm(directory)
            self.assertEqual(len(samples), 6)
            self.assertEqual(samples[36]['pcm'][0], 4)
            self.assertEqual(samples[37]['pcm'][0], 23)
            self.assertEqual(samples[36]['rate'], 22050)
            self.assertEqual(before, {p.name: p.read_bytes() for p in directory.iterdir()})
            for sample in samples.values():
                self.assertEqual(len(sample['pcm']) % 4, 0)
                self.assertEqual(sample['source_sha256'],
                                 hashlib.sha256(before[sample['source_file']]).hexdigest())
                self.assertEqual(sample['pcm_sha256'], hashlib.sha256(sample['pcm']).hexdigest())

    def test_lowercase_user_filenames_are_accepted_without_renaming(self):
        with tempfile.TemporaryDirectory() as d:
            directory = Path(d); fixture(directory)
            for p in directory.glob('*.WAV'):
                p.rename(p.with_name(p.name.lower()))
            samples = load_rhythm(directory)
            self.assertEqual(samples[36]['source_file'], '2608_bd.wav')
            self.assertTrue((directory / '2608_bd.wav').is_file())

    def test_silent_input_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            directory = Path(d); fixture(directory, silent=True)
            with self.assertRaisesRegex(ValueError, 'silent'):
                load_rhythm(directory)


if __name__ == '__main__':
    unittest.main()
