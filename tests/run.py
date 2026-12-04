#!/usr/bin/env python3
"""Three entry points covering final-game behavior and ROM validity."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'tests'), str(ROOT / 'tools'), str(ROOT)]
CACHE = ROOT / 'build/tests'


def digest(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def snapshot(paths):
    return {str(p): digest(p) for p in sorted(set(map(Path, paths)))}


def load_stamp(path):
    try:
        value = json.loads(path.read_text())
        return value if isinstance(value, dict) else None
    except (OSError, ValueError):
        return None


def save_stamp(path, value):
    with tempfile.NamedTemporaryFile(mode='w', dir=path.parent, delete=False) as out:
        temporary = Path(out.name)
        try:
            json.dump(value, out, sort_keys=True)
            out.close()
            temporary.replace(path)
        finally:
            temporary.unlink(missing_ok=True)


class HostBuilder:
    def __init__(self, cxx, sanitize, directory=CACHE):
        self.cxx = shlex.split(cxx)
        self.directory = directory / ('sanitize' if sanitize else 'host')
        self.directory.mkdir(parents=True, exist_ok=True)
        self.flags = ['-std=c++17', '-Wall', '-Wextra', '-DHRTP_HOST_TEST'] + (
            ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
             '-fno-pie', '-no-pie'] if sanitize else ['-O2'])
        self.identity = dict(command=self.cxx,
            executable=digest(shutil.which(self.cxx[0]) or self.cxx[0]),
            version=subprocess.check_output([*self.cxx, '--version'], text=True),
            machine=subprocess.check_output([*self.cxx, '-dumpmachine'], text=True))

    def build_many(self, requests):
        started = time.monotonic()
        pending, builds, binaries = {}, [], []
        object_directory = self.directory / 'objects'
        object_directory.mkdir(exist_ok=True)
        for name, sources, includes, link in requests:
            flags = [*self.flags, *('-I' + str(p) for p in includes)]
            dependencies = subprocess.check_output(
                [*self.cxx, *flags, '-MM', '-MT', 'target', *sources], text=True)
            units = [shlex.split(line.split(': ', 1)[1])
                     for line in dependencies.replace('\\\n', '').splitlines()]
            if len(units) != len(sources):
                raise RuntimeError('compiler did not return one dependency rule per source')
            inputs = snapshot(path for unit in units for path in unit)
            signature = dict(compiler=self.identity, flags=flags, sources=sources,
                             link=list(link), inputs=inputs)
            binary = self.directory / name
            binaries.append(binary)
            previous = load_stamp(binary.with_suffix('.json'))
            if (binary.is_file() and previous and previous.get('signature') == signature
                    and previous.get('output') == digest(binary)):
                print(f'  cached host: {name}', flush=True)
                continue
            objects = []
            for source, unit in zip(sources, units):
                identity = dict(compiler=self.identity, flags=flags, source=source,
                                inputs={path: inputs[path] for path in sorted(set(unit))})
                key = hashlib.sha256(json.dumps(identity, sort_keys=True).encode()).hexdigest()
                obj = object_directory / (key + '.o')
                objects.append(str(obj))
                cached = load_stamp(obj.with_suffix('.json'))
                if not (obj.is_file() and cached and cached.get('signature') == identity
                        and cached.get('output') == digest(obj)):
                    pending[key] = (source, obj, identity)
            builds.append((binary, signature, objects))
        cpus = len(os.sched_getaffinity(0)) if hasattr(os, 'sched_getaffinity') else os.cpu_count() or 1
        jobs = min(8, max(1, len(pending)), cpus)
        deadline = started + 120

        def compile_source(item):
            source, obj, identity = item
            with tempfile.TemporaryDirectory(prefix='compile-', dir=object_directory) as directory:
                temporary = Path(directory) / 'unit.o'
                subprocess.run([*self.cxx, *identity['flags'], '-c', source, '-o', str(temporary)],
                               check=True, timeout=max(1, deadline - time.monotonic()))
                temporary.replace(obj)
            save_stamp(obj.with_suffix('.json'), dict(signature=identity, output=digest(obj)))

        # Hashes here only invalidate compiled-artifact caches; no test outcome
        # or expected image/audio bytes are cached or compared against a golden.
        if builds:
            print(f'  build host: {len(builds)} binaries, {len(pending)} units ({jobs} jobs)', flush=True)
        work = sorted(pending.values(), reverse=True,
                      key=lambda item: sum(Path(p).stat().st_size for p in item[2]['inputs']))
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            list(pool.map(compile_source, work))
        for binary, signature, objects in builds:
            with tempfile.TemporaryDirectory(prefix=binary.name + '-', dir=self.directory) as directory:
                temporary = Path(directory) / binary.name
                subprocess.run([*self.cxx, *signature['flags'], *objects, *signature['link'], '-o', str(temporary)],
                               check=True, timeout=max(1, deadline - time.monotonic()))
                temporary.replace(binary)
            save_stamp(binary.with_suffix('.json'), dict(signature=signature, output=digest(binary)))
        return binaries


def host_tests(args):
    selected = lambda suite: args.suite in ('all', suite)
    builder = HostBuilder(args.cxx, args.mode == 'sanitize')
    base = [Path(args.blocksds) / 'libs/libnds/include', 'source/engine', 'source/platform']
    graphics = ['tools/viewport_stubs', *base, 'assets/processed', 'build/native_soundtrack']
    requests, actions = [], []

    def run(name, sources, includes=base, link=(), arguments=(), cwd=None):
        requests.append((name, sources, includes, link))
        if cwd is None:
            cwd = CACHE / 'runtime' / name
        Path(cwd).mkdir(parents=True, exist_ok=True)
        actions.append((builder.directory / name, arguments, cwd))

    def eng(*names):
        return [f'source/engine/{name}.cpp' for name in names]

    if selected('gameplay'):
        run('score_backup', ['tests/test_score_backup.cpp'])
        run('timer', ['tests/test_timer.cpp', *eng('main/stage/timer')])
        run('card_scoring', ['tests/test_card_scoring.cpp', *eng('main/stage/card')])
        projectiles = eng('main/player/orb', 'main/player/shot', 'main/bullet/pellet', 'main/math/vector', 'main/math/trig')
        run('projectiles', ['tests/test_projectiles_portals.cpp', *eng('main/stage/stageobj'), *projectiles])
        run('boss', ['tests/test_boss.cpp', *eng('main/boss/boss', 'main/boss/singyoku', 'main/random'), *projectiles])
        combat = eng('main/boss/konngara_phase1', 'main/boss/boss', 'main/player/shot', 'main/math/vector', 'main/math/trig')
        run('phase1', ['tests/test_konngara_phase1.cpp', *combat])
        for phase in (3, 5):
            run(f'phase{phase}', [f'tests/test_konngara_phase{phase}.cpp', *combat,
                                *eng('main/boss/konngara', 'main/bullet/shootout_laser')])

    if selected('graphics'):
        run('file_load', ['tests/test_file_load.cpp'])
        sources = ['tests/test_game_flow.cpp', 'tests/heap_probe.cpp']
        for pattern in ('main/player/*.cpp', 'main/boss/*.cpp', 'main/bullet/*.cpp', 'main/math/*.cpp'):
            sources += sorted(str(p) for p in Path('source/engine').glob(pattern))
        sources += eng('main/stage/stageobj', 'main/stage/card', 'main/stage/item', 'main/stage/timer', 'main/random', 'main/bonus')
        sources += [f'source/platform/{name}.cpp' for name in (
            'startup_filesystem startup_logo title_render ending_render verdict_render score_render score_store camera canvas video tiles stage_render background upper_hud hud_render font16x16 subscreen '
            'player_render orb_render shot_render item_render pellet_render popup boss_render '
            'palette_fx text_layer stage_entrance boss_gfx konngara_combat_render konngara_defeat_render '
            'konngara_intro_render menu_render bomb_render round_results mima_render mima_combat_render '
            'mima_entrance mima_defeat_render kikuri_render kikuri_entrance kikuri_defeat_render '
            'yuugenmagan_render yuugenmagan_combat_render yuugenmagan_defeat_render '
            'elis_render elis_entrance elis_defeat_render sariel_render').split()]
        runtime = CACHE / 'runtime' / 'game_flow'
        destination = runtime / 'nitro:'
        destination.mkdir(parents=True, exist_ok=True)
        # The real generated ROM resources are enough. No independent full-frame
        # decoder, synthetic artwork reference or captured audio is constructed.
        for path in Path('nitrofs').glob('*.bin'):
            shutil.copyfile(path, destination / path.name)
        music_directory = destination / 'audio/native'
        music_directory.mkdir(parents=True, exist_ok=True)
        for track in ('tensi', 'shugen'):
            shutil.copyfile(Path('nitrofs/audio/native') / (track + '.nsq'),
                            music_directory / (track + '.nsq'))
        run('game_flow', sources, graphics, ['-Wl,--wrap=malloc,--wrap=free,--wrap=fread,--wrap=__fread_chk,--wrap=fwrite,--wrap=fflush,--wrap=fclose'], cwd=runtime)

    if selected('audio'):
        run('lfo', ['tests/test_audio_lfo.cpp'], ['tools'])
        run('sfx', ['tests/test_native_sfx.cpp'], ['.', 'native_audio/service_stubs', 'tools'],
            ['-Wl,--wrap=memalign,--wrap=fread'], [str(ROOT / 'nitrofs/audio/sfx.bin')])
        run('sfx_hooks', ['tests/test_sfx_gameplay_hooks.cpp', *eng('main/player/shot', 'main/stage/card', 'main/stage/item', 'main/random')])
        tracks = json.loads(Path('audio/tracks.json').read_text())['tracks']
        run('music_engine', ['tests/test_music_engine.cpp'], ['.', 'tools'], arguments=[
            str(ROOT / f'nitrofs/audio/native/{track["id"]}.nsq') for track in tracks if track.get('playable', True)])
        if args.mode != 'sanitize':
            # Actual production ARM7 service and ARM9 music adapter. Fixed RAM
            # addresses conflict with sanitizer shadow memory; run these once.
            run('service', ['tests/test_native_service.cpp'], ['native_audio/service_stubs', 'native_audio', 'tools'])
            run('music', ['tests/test_native_music.cpp', 'source/platform/music.cpp'],
                ['native_audio/test_stubs', 'native_audio', 'build/native_soundtrack', 'source/platform'])

    builder.build_many(requests)
    for binary, arguments, cwd in actions:
        print(f'  run: {binary.name}', flush=True)
        subprocess.run([str(binary), *arguments], cwd=cwd, check=True, timeout=120 if args.mode == 'sanitize' else 60)


def main():
    started = time.monotonic()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('test', 'sanitize', 'release'))
    parser.add_argument('--suite', choices=('all', 'gameplay', 'graphics', 'audio'), default='all')
    parser.add_argument('--cxx', default='g++')
    parser.add_argument('--blocksds', default=('/opt/blocksds/core' if Path('/opt/blocksds/core').exists()
                                             else '/opt/wonderful/thirdparty/blocksds/core'))
    args = parser.parse_args()
    os.chdir(ROOT)
    os.environ.setdefault('UBSAN_OPTIONS', 'halt_on_error=1')
    CACHE.mkdir(parents=True, exist_ok=True)
    scratch = CACHE / 'scratch'
    scratch.mkdir(exist_ok=True)
    os.environ['TMPDIR'] = str(scratch)  # compiler/linker children also stay in the project
    with (CACHE / 'runner.lock').open('w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if args.mode == 'release':
            suite = unittest.defaultTestLoader.loadTestsFromName('test_rom_runtime')
            if not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful():
                raise SystemExit(1)
        else:
            host_tests(args)
    print(f'{args.mode} ({args.suite}): passed in {time.monotonic() - started:.2f}s', flush=True)


if __name__ == '__main__':
    main()
