"""Compilation reuse is content-addressed; test execution is never cached."""
from pathlib import Path
import os
import re
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from run import HostBuilder, python_tests


class HostObjectCacheTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix='host-cache-', dir='/tmp/opencode')
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.common = self.root / 'common.hpp'
        self.private = self.root / 'private.hpp'
        self.main = self.root / 'main.cpp'
        self.other = self.root / 'other.cpp'
        self.common.write_text('#define COMMON 3\nint value();\n')
        self.private.write_text('#define PRIVATE 7\n')
        self.main.write_text('#include "common.hpp"\nint main(){return value()<0;}\n')
        self.other.write_text('#include "common.hpp"\n#include "private.hpp"\nint value(){return COMMON+PRIVATE;}\n')
        self.builder = HostBuilder('g++', False, self.root / 'cache')
        self.compiled = []
        actual_run = subprocess.run

        def record(command, **kwargs):
            if '-c' in command:
                self.compiled.append(command[command.index('-c') + 1])
            return actual_run(command, **kwargs)

        recorder = patch('run.subprocess.run', side_effect=record)
        recorder.start()
        self.addCleanup(recorder.stop)

    def build(self, link=()):
        self.compiled.clear()
        binary = self.builder.build('example', [str(self.main), str(self.other)], [], link)
        subprocess.run([binary], check=True)  # even a cached binary still runs
        return binary

    def test_unchanged_and_link_only_changes_reuse_units(self):
        self.build()
        self.assertCountEqual(self.compiled, [str(self.main), str(self.other)])
        self.build()
        self.assertEqual(self.compiled, [])
        self.build(['-Wl,--build-id=none'])
        self.assertEqual(self.compiled, [])

    def test_private_and_shared_headers_invalidate_by_content_not_mtime(self):
        self.build()
        before = self.private.stat()
        self.private.write_text('#define PRIVATE 8\n')
        os.utime(self.private, ns=(before.st_atime_ns, before.st_mtime_ns))
        self.build()
        self.assertEqual(self.compiled, [str(self.other)])
        self.common.write_text('#define COMMON 4\nint value();\n')
        self.build()
        self.assertCountEqual(self.compiled, [str(self.main), str(self.other)])

    def test_corrupt_object_and_changed_flags_are_not_cache_hits(self):
        binary = self.build()
        next((self.builder.directory / 'objects').glob('*.o')).write_bytes(b'corrupt')
        binary.unlink()
        self.build()
        self.assertEqual(len(self.compiled), 1)
        self.builder.flags.append('-DCHANGED_BUILD_FLAG=1')
        self.build()
        self.assertCountEqual(self.compiled, [str(self.main), str(self.other)])

    def test_batch_compiles_shared_units_once_and_runs_both_binaries(self):
        second = self.root / 'second.cpp'
        second.write_text('#include "common.hpp"\nint main(){return value()!=10;}\n')
        requests = [('first', [str(self.main), str(self.other)], [], ()),
                    ('second', [str(second), str(self.other)], [], ())]
        for binary in self.builder.build_many(requests):
            subprocess.run([binary], check=True)
        self.assertCountEqual(self.compiled, [str(self.main), str(self.other), str(second)])
        self.compiled.clear()
        self.private.write_text('#define PRIVATE 8\n')
        self.builder.build_many(requests)
        self.assertEqual(self.compiled, [str(self.other)])

    def test_failed_batch_does_not_publish_or_replace_valid_binaries(self):
        binary = self.build()
        before = binary.read_bytes(), binary.with_suffix('.json').read_bytes()
        self.other.write_text('int value(){return deliberate_compile_failure;}\n')
        with self.assertRaises(subprocess.CalledProcessError):
            self.build()
        self.assertEqual((binary.read_bytes(), binary.with_suffix('.json').read_bytes()), before)


class PythonAuditTests(unittest.TestCase):
    def test_only_three_make_test_entry_points(self):
        root = Path(__file__).resolve().parents[1]
        pattern = r'^([\w-]*(?:test|sanitize|check-release)[\w-]*)\s*:'
        self.assertEqual(re.findall(pattern, (root / 'Makefile').read_text(), re.M),
                         ['test', 'sanitize', 'check-release'])
        self.assertEqual(re.findall(pattern, (root / 'native_audio/Makefile').read_text(), re.M), [])

    def test_isolated_audit_failure_is_not_ignored(self):
        failed = subprocess.CompletedProcess([], 1, 'audit output\n', 'assertion failed\n')
        with patch('run.subprocess.run', return_value=failed) as launch:
            with self.assertRaises(SystemExit) as error:
                python_tests(['test_boss_assets'])
        self.assertEqual(error.exception.code, 1)
        self.assertEqual(launch.call_args.args[0][-1], 'test_boss_assets')
