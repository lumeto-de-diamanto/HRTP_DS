"""Bundled audio sources must survive a plain source archive without Git."""
import hashlib
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
YMFM = ROOT / 'tools/deps/ymfm'


class VendoredDependencyTests(unittest.TestCase):
    def test_ymfm_upstream_identity_and_license_are_recorded(self):
        manifest = json.loads((YMFM / 'UPSTREAM.json').read_text())
        self.assertEqual(manifest['upstream'], 'https://github.com/aaronsgiles/ymfm')
        self.assertEqual(manifest['revision'], '81aec25ccbb98f4873a255f7551ac4dadac59b4a')
        self.assertEqual(manifest['license'], 'BSD-3-Clause')
        self.assertEqual(len(manifest['files']), 24)
        self.assertIn('LICENSE', manifest['files'])
        self.assertIn('README.md', manifest['files'])

    def test_ymfm_files_match_the_unmodified_upstream_snapshot(self):
        manifest = json.loads((YMFM / 'UPSTREAM.json').read_text())
        for relative, expected in manifest['files'].items():
            with self.subTest(file=relative):
                with (YMFM / relative).open('rb') as stream:
                    self.assertEqual(hashlib.file_digest(stream, 'sha256').hexdigest(), expected)

    def test_ymfm_is_plain_source_without_nested_git_or_build_outputs(self):
        manifest = json.loads((YMFM / 'UPSTREAM.json').read_text())
        entries = list(YMFM.rglob('*'))
        self.assertFalse(any(path.is_symlink() for path in entries))
        self.assertFalse(any(path.name == '.git' for path in entries))
        self.assertEqual({str(path.relative_to(YMFM)) for path in entries if path.is_file()},
                         set(manifest['files']) | {'UPSTREAM.json'})


if __name__ == '__main__':
    unittest.main()
