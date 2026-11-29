#!/usr/bin/env python3
"""Shared host, sanitizer and packaged-release entry points (run via Make)."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import fcntl
import hashlib
import importlib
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
    # Publish only complete builds/fixtures, never a partially written stamp.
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
        self.identity = {
            'command': self.cxx,
            'executable': digest(shutil.which(self.cxx[0]) or self.cxx[0]),
            'version': subprocess.check_output([*self.cxx, '--version'], text=True),
            'machine': subprocess.check_output([*self.cxx, '-dumpmachine'], text=True),
        }

    def build(self, name, sources, includes, link=()):
        return self.build_many([(name, sources, includes, link)])[0]

    def build_many(self, requests):
        started = time.monotonic()
        pending, builds, binaries = {}, [], []
        object_directory = self.directory / 'objects'
        object_directory.mkdir(exist_ok=True)
        for name, sources, includes, link in requests:
            flags = [*self.flags, *('-I' + str(p) for p in includes)]
            # Rescan included .cpp files too, and detect newly shadowed headers.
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
        if builds:
            print(f'  build host: {len(builds)} binaries, {len(pending)} unique units '
                  f'({jobs} compile jobs)', flush=True)
        deadline = started + 120

        def compile_source(item):
            source, obj, identity = item
            with tempfile.TemporaryDirectory(prefix='compile-', dir=object_directory) as directory:
                temporary = Path(directory) / 'unit.o'
                subprocess.run([*self.cxx, *identity['flags'], '-c', source, '-o', str(temporary)],
                               check=True, timeout=max(1, deadline-time.monotonic()))
                temporary.replace(obj)
            save_stamp(obj.with_suffix('.json'), dict(signature=identity, output=digest(obj)))

        # Cache compilation units, never test outcomes. Flags, compiler bytes,
        # complete header content and object integrity all participate; a failed
        # link cannot publish a new executable stamp or destroy valid old objects.
        # Start the largest dependency closures first so an expensive harness
        # does not become a lone tail job after all the small sources finish.
        work = sorted(pending.values(), reverse=True,
                      key=lambda item: sum(Path(p).stat().st_size for p in item[2]['inputs']))
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            list(pool.map(compile_source, work))
        for binary, signature, objects in builds:
            with tempfile.TemporaryDirectory(prefix=binary.name + '-', dir=self.directory) as directory:
                temporary = Path(directory) / binary.name
                subprocess.run([*self.cxx, *signature['flags'], *objects, *signature['link'], '-o', str(temporary)],
                               check=True, timeout=max(1, deadline-time.monotonic()))
                temporary.replace(binary)
            save_stamp(binary.with_suffix('.json'), dict(signature=signature, output=digest(binary)))
        if builds:
            print(f'  built: {len(builds)} binaries in {time.monotonic()-started:.2f}s '
                  f'({len(pending)} compiled units)', flush=True)
        return binaries


def fixtures(module_name, runtime):
    module = importlib.import_module(module_name)
    # Independent pixel oracles consume original GRP/BOS/GRZ data and staged
    # graphics, not just renderer inputs. Hash content rather than timestamps.
    inputs = [Path(__file__), Path('assets/font.bmp')]
    for directory, pattern in [('tests', '*.py'), ('tools', '*.py'),
                                ('assets/hdi_dump', '*'), ('assets/packfile', '*'),
                                ('assets/fonts', '*.bdf'),
                                ('assets/sprites/radar', '*.png'),
                               ('nitrofs', '*.bin')]:
        inputs += [p for p in Path(directory).glob(pattern) if p.is_file()]
    signature = snapshot(inputs)
    stamp = CACHE / (module_name + '.json')
    previous = load_stamp(stamp)
    outputs = [p for p in runtime.rglob('*') if p.is_file()]
    if (previous and previous.get('inputs') == signature and outputs
            and previous.get('outputs') == snapshot(outputs)):
        print(f'  cached fixtures: {module_name}', flush=True)
        return
    print(f'  prepare fixtures: {module_name}', flush=True)
    started = time.monotonic()
    stamp.unlink(missing_ok=True)
    module.run_renderer(None)
    save_stamp(stamp, dict(inputs=signature,
                          outputs=snapshot(p for p in runtime.rglob('*') if p.is_file())))
    print(f'  prepared: {module_name} in {time.monotonic()-started:.2f}s', flush=True)


def python_tests(names):
    # These two expensive converter audits only read repository inputs and
    # write private TemporaryDirectories. Isolate their imports/global state in
    # child processes; keep Sariel in this process so fixture generation can
    # reuse its independently checked source data (never a cached test outcome).
    independent = {'test_boss_assets', 'test_konngara_art_assets'}
    parallel = [name for name in names if name in independent]
    if parallel:
        # The runner regressions deliberately patch subprocess.run globally.
        # Finish them before starting any child-audit launcher threads.
        if 'test_test_runner' in names:
            python_tests(['test_test_runner'])
            names = [name for name in names if name != 'test_test_runner']
        environment = dict(os.environ, PYTHONPATH=os.pathsep.join(sys.path))
        def isolated(name):
            started = time.monotonic()
            result = subprocess.run([sys.executable, '-B', '-m', 'unittest', '-v', name],
                                    capture_output=True, text=True, env=environment, timeout=120)
            return result, time.monotonic()-started
        with ThreadPoolExecutor(max_workers=2) as pool:
            pending = [(name, pool.submit(isolated, name)) for name in parallel]
            python_tests([name for name in names if name not in independent])
            for name, future in pending:
                result, elapsed = future.result()
                print(result.stdout + result.stderr, end='', flush=True)
                if result.returncode:
                    raise SystemExit(result.returncode)
                print(f'  completed: {name} in {elapsed:.2f}s (isolated parallel audit)', flush=True)
        return
    for name in names:
        started = time.monotonic()
        print(f'  run python: {name}', flush=True)
        suite = unittest.defaultTestLoader.loadTestsFromName(name)
        if not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful():
            raise SystemExit(1)
        print(f'  completed: {name} in {time.monotonic()-started:.2f}s', flush=True)


def run_binary(binary, *, cwd=None, arguments=(), sanitize=False):
    budget = 120 if sanitize else 60
    started = time.monotonic()
    print(f'  run host: {Path(binary).name} (limit {budget}s)', flush=True)
    try:
        subprocess.run([str(binary), *arguments], cwd=cwd, check=True, timeout=budget)
    except subprocess.TimeoutExpired:
        raise SystemExit(f'{Path(binary).name}: exceeded {budget}s; last running case identifies the stall')
    print(f'  completed: {Path(binary).name} in {time.monotonic()-started:.2f}s', flush=True)


def host_tests(args):
    selected = lambda suite: args.suite in ('all', suite)
    if args.mode == 'test':
        names = ['test_test_runner'] if args.suite == 'all' else []
        if selected('graphics'):
            names += ['test_game_asset_inputs', 'test_font16x16', 'test_boss_assets',
                      'test_radar_assets', 'test_vram_budget',
                      'test_viewport_assets', 'test_konngara_assets', 'test_konngara_art_assets', 'test_sariel_assets', 'test_sariel_form_change',
                      'test_kikuri_assets', 'test_yuugenmagan_assets', 'test_elis_assets']
        if selected('audio'):
            names += ['test_vendored_dependencies', 'test_native_build_cache', 'test_native_audio', 'test_native_sfx', 'test_opna_rhythm',
                      'test_recording_comparison']
        if names:
            python_tests(names)

    builder = HostBuilder(args.cxx, args.mode == 'sanitize')
    engine = 'source/engine/'
    platform = 'source/platform/'
    base = [Path(args.blocksds) / 'libs/libnds/include', 'source/engine', 'source/platform']
    graphics = ['tools/viewport_stubs', *base, 'assets/processed', 'build/native_soundtrack']
    heap = ['-Wl,--wrap=malloc,--wrap=free,--wrap=fread']

    requests, actions = [], []

    def build(name, sources, includes=base, link=()):
        requests.append((name, sources, includes, link))
        return builder.directory / name

    def enqueue_binary(binary, **kwargs):
        actions.append(lambda: run_binary(binary, **kwargs))

    def run(name, sources, includes=base, arguments=()):
        enqueue_binary(build(name, sources, includes), arguments=arguments, sanitize=args.mode=='sanitize')

    def eng(*paths):
        return [engine + p + '.cpp' for p in paths]

    if selected('gameplay'):
        run('timer', ['tests/test_timer.cpp', *eng('main/stage/timer')])
        run('card_scoring', ['tests/test_card_scoring.cpp', *eng('main/stage/card')])
        projectiles = eng('main/player/orb', 'main/player/shot', 'main/bullet/pellet',
                          'main/math/vector', 'main/math/trig')
        run('projectiles', ['tests/test_projectiles_portals.cpp',
                            *eng('main/stage/stageobj'), *projectiles])
        run('boss', ['tests/test_boss.cpp', *eng('main/boss/boss', 'main/boss/singyoku',
                                               'main/random'), *projectiles])
        combat = eng('main/boss/konngara_phase1', 'main/boss/boss', 'main/player/shot',
                     'main/math/vector', 'main/math/trig')
        run('phase1', ['tests/test_konngara_phase1.cpp', *combat])
        run('mima_phase1', ['tests/test_mima_phase1.cpp',
                            *eng('main/boss/mima_phase1','main/bullet/missile','main/bullet/shootout_laser','main/boss/boss',
                                  'main/player/shot','main/math/vector','main/math/trig')])
        run('kikuri_phase1', ['tests/test_kikuri_phase1.cpp',
                              *eng('main/boss/kikuri_phase1','main/boss/boss','main/player/shot','main/math/trig','main/bullet/shootout_laser')])
        run('kikuri_phase5', ['tests/test_kikuri_phase5.cpp',
                              *eng('main/boss/kikuri_phase1','main/boss/boss','main/player/shot','main/math/trig','main/bullet/shootout_laser')])
        run('kikuri_phase6', ['tests/test_kikuri_phase6.cpp',
                              *eng('main/boss/kikuri_phase1','main/boss/boss','main/player/shot','main/math/trig','main/bullet/shootout_laser')])
        for phase in (3, 5):
            run(f'phase{phase}', [f'tests/test_konngara_phase{phase}.cpp', *combat,
                                  *eng('main/boss/konngara', 'main/bullet/shootout_laser')])

    if selected('graphics'):
        run('file_load', ['tests/test_file_load.cpp'])
        viewport = ['tests/test_viewport.cpp', 'tests/heap_probe.cpp',
                    'tests/test_stage_entrance.cpp', 'tests/test_konngara_review.cpp',
                    'tests/test_mima_review.cpp','tests/test_mima_phase1_review.cpp',
                    'tests/test_kikuri_art.cpp','tests/test_kikuri_render.cpp','tests/test_kikuri_defeat.cpp',
                    'tests/test_sariel.cpp', 'tests/test_sariel_arena2.cpp', 'tests/test_sariel_arena3.cpp',
                    'tests/test_sariel_arena4.cpp', 'tests/test_sariel_form2.cpp', 'tests/test_sariel_leaves.cpp',
                    'tests/test_sariel_leaf_continuations.cpp', 'tests/test_sariel_lifecycle.cpp',
                    'tests/test_yuugenmagan.cpp','tests/test_yuugenmagan_phase1.cpp','tests/test_yuugenmagan_combat.cpp',
                    'tests/test_yuugenmagan_patterns.cpp','tests/test_yuugenmagan_pentagram.cpp',
                    'tests/test_yuugenmagan_phase13.cpp','tests/test_yuugenmagan_defeat.cpp','tests/test_elis_entrance.cpp','tests/test_elis_phase1.cpp','tests/test_elis_phase3.cpp','tests/test_elis_phase5.cpp','tests/test_elis_defeat.cpp']
        for pattern in ('main/player/*.cpp', 'main/boss/*.cpp', 'main/bullet/*.cpp',
                        'main/math/*.cpp'):
            viewport += sorted(str(p) for p in Path('source/engine').glob(pattern))
        viewport += eng('main/stage/stageobj', 'main/stage/card', 'main/stage/item',
                        'main/stage/timer', 'main/random', 'main/bonus')
        viewport += [platform + p + '.cpp' for p in (
            'camera canvas video tiles stage_render background upper_hud hud_render font16x16 '
            'player_render orb_render shot_render item_render pellet_render popup boss_render '
            'palette_fx text_layer stage_entrance boss_gfx '
            'konngara_combat_render konngara_defeat_render '
            'konngara_intro_render menu_render bomb_render round_results mima_render '
            'mima_combat_render mima_entrance mima_defeat_render kikuri_render kikuri_entrance kikuri_defeat_render '
            'yuugenmagan_render yuugenmagan_combat_render yuugenmagan_defeat_render elis_render elis_entrance elis_defeat_render sariel_render').split()]
        viewport += [f'tests/support/{name}.cpp' for name in (
            'konngara_combat_review', 'mima_art_review', 'mima_combat_review')]
        intro = ['tests/test_konngara.cpp', 'tests/heap_probe.cpp',
                 *eng('main/boss/konngara_intro', 'main/math/trig')]
        intro += [platform + p + '.cpp' for p in
                  'konngara_intro_render camera canvas video font16x16'.split()]
        art = ['tests/test_konngara_art.cpp', 'tests/heap_probe.cpp',
               *eng('main/math/trig', 'main/bullet/shootout_laser')]
        art += [platform + p + '.cpp' for p in (
            'konngara_combat_render boss_gfx camera canvas video '
            'font16x16 konngara_defeat_render text_layer').split()]
        for name, sources, module, runtime in (
                ('viewport', viewport, 'test_viewport_assets', 'build/viewport/tests/runtime'),
                ('intro', intro, 'test_konngara_assets', 'build/konngara/tests/runtime'),
                ('art', art, 'test_konngara_art_assets', 'build/konngara/art-tests/runtime')):
            binary = build(name, sources, graphics, heap)
            actions.append(lambda module=module, runtime=runtime: fixtures(module, Path(runtime)))
            enqueue_binary(binary,cwd=runtime,sanitize=args.mode=='sanitize')

    if selected('audio'):
        run('lfo', ['tests/test_audio_lfo.cpp'], ['tools'])
        enqueue_binary(build('sfx', ['tests/test_native_sfx.cpp'], ['.', 'native_audio/service_stubs', 'tools'],
                         ['-Wl,--wrap=memalign,--wrap=fread']),
                   arguments=['nitrofs/audio/sfx.bin'],sanitize=args.mode=='sanitize')
        run('sfx_hooks', ['tests/test_sfx_gameplay_hooks.cpp',
                         *eng('main/player/shot', 'main/stage/card', 'main/stage/item', 'main/random')])
        binaries = {'engine': build('engine', ['tests/test_native_audio.cpp'], ['.', 'tools'])}
        if args.mode != 'sanitize':
            # These service/diagnostic/music RAM models map fixed DS addresses
            # that conflict with sanitizer shadow memory on some hosts.
            for name in ('service', 'diagnostic'):
                binaries[name] = build(name, [f'tests/test_native_{name}.cpp'],
                                       ['native_audio/service_stubs', 'native_audio', 'tools'])
            binaries['music'] = build('music', ['tests/test_native_music.cpp', platform + 'music.cpp'],
                                       ['native_audio/test_stubs', 'native_audio',
                                        'build/native_soundtrack', 'source/platform'])
            binaries['patch'] = Path('build/native_tools/test_opna_patch')
            binaries['tuning'] = Path('build/native_tools/test_opna_tuning')
        actions.append(lambda: importlib.import_module('test_native_soundtrack').check(
            binaries, lambda binary, **kwargs: run_binary(binary, sanitize=args.mode=='sanitize', **kwargs)))

    # Compile every requested binary through one pool: small executables no
    # longer leave seven workers idle. Deduplicate shared objects across plans.
    # Only compilation is parallel; linking, fixture writes and assertions keep
    # their original deterministic order and unchanged runtime watchdogs.
    builder.build_many(requests)
    for action in actions:
        action()


def main():
    started = time.monotonic()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('test', 'sanitize', 'release'))
    parser.add_argument('--suite', choices=('all', 'gameplay', 'graphics', 'audio'), default='all')
    parser.add_argument('--cxx', default='g++')
    parser.add_argument('--blocksds', default=('/opt/blocksds/core' if Path('/opt/blocksds/core').exists()
                                             else '/opt/wonderful/thirdparty/blocksds/core'))
    args = parser.parse_args()
    if args.mode == 'release' and args.suite != 'all':
        parser.error('release always checks the complete packaged ROMs')
    os.chdir(ROOT)
    os.environ.setdefault('UBSAN_OPTIONS', 'halt_on_error=1')
    CACHE.mkdir(parents=True, exist_ok=True)
    # Serialize publication and runtime use across normal/sanitized runners.
    with (CACHE / 'runner.lock').open('w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if args.mode == 'release':
            # Disposable clean-build/recovery is a release audit, not something
            # to rebuild from scratch on every C++ edit/test cycle.
            python_tests(['test_vendored_dependencies', 'test_asset_build', 'test_rom_packaging'])
            importlib.import_module('check_audio_release').check_release()
        else:
            host_tests(args)
    print(f'{args.mode} ({args.suite}): passed in {time.monotonic()-started:.2f}s', flush=True)


if __name__ == '__main__':
    main()
