#!/usr/bin/env python3
"""Extract a TH01 HDI and stage its game directory under stable logical names.

Translated distributions may put the game in a subdirectory and rename the
packfile. Discover that archive by its validated index, never by its filename.
The generic HDI extractor retains responsibility for FAT/container decoding.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import tempfile

from extract_pf import FILE_COUNT, HEADER_ENTRY_SIZE, HEADER_TABLE_SIZE, read_header
from hdi_extract import main as extract_hdi

PACKFILE_NAME = '東方靈異.伝'  # logical build input, not a required source name
ARCHIVE_MEMBERS = {'MIKO.PTN', 'STG.PTN', 'STAGE0.DAT', 'BOSS1.BOS'}
LOOSE_MEMBERS = {'ST0.GRP', 'BOSS1.GRP', 'REIMU.MDT', 'MDRV98.COM'}


def is_game_archive(path):
    with path.open('rb') as stream:
        entries = read_header(stream.read(HEADER_TABLE_SIZE))
    size = path.stat().st_size
    names = [entry.fn_str().upper() for entry in entries]
    # Shipped archives start payloads after their terminator, not necessarily
    # after all 64 possible entries (the original starts at byte 1344).
    header_end = min(FILE_COUNT, len(entries)+1) * HEADER_ENTRY_SIZE
    return (ARCHIVE_MEMBERS <= set(names) and len(set(names)) == len(names)
            and all(re.fullmatch(r'[A-Z0-9_]{1,8}\.[A-Z0-9_]{1,3}', name) for name in names)
            and all(entry.offset >= header_end and entry.packsize > 0
                    and entry.orgsize > 0 and entry.offset + entry.packsize <= size
                    for entry in entries))


def stage_game_assets(extracted, output, required=(), tracks=()):
    required = LOOSE_MEMBERS | {name.upper() for name in required}
    candidates = []
    for path in sorted(extracted.rglob('*')):
        if not path.is_file() or path.stat().st_size < HEADER_ENTRY_SIZE:
            continue
        if is_game_archive(path):
            candidates.append(path)
    if len(candidates) != 1:
        raise ValueError(f'expected one TH01 game archive, found {len(candidates)}: '
                         + ', '.join(str(p.relative_to(extracted)) for p in candidates))
    archive = candidates[0]
    files = {}
    for path in sorted(archive.parent.iterdir()):
        if not path.is_file():
            continue
        name = path.name.upper()
        if name in files:
            raise ValueError(f'ambiguous case-insensitive game filename: {name}')
        files[name] = path
    for track in tracks:
        names = [track['source'], *track.get('aliases', [])]
        available = [files[name] for name in names if name in files]
        if not available:
            raise ValueError('game directory is missing music: ' + ' / '.join(names))
        if any(path.read_bytes() != available[0].read_bytes() for path in available[1:]):
            raise ValueError('nonidentical music aliases: ' + ' / '.join(names))
        for name in names:
            files[name] = available[0]
    missing = required - files.keys()
    if missing:
        raise ValueError('game directory is missing: ' + ', '.join(sorted(missing)))
    # Validate the whole input set before publishing anything. Do not flatten
    # unrelated DOS/system directories or mix files from multiple game installs.
    if PACKFILE_NAME in files and files[PACKFILE_NAME] != archive:
        raise ValueError('logical packfile name conflicts with another game file')
    files[PACKFILE_NAME] = archive
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.publish-', dir=output.parent) as directory:
        staging, previous = Path(directory) / 'next', Path(directory) / 'previous'
        staging.mkdir()
        for name, path in files.items():
            shutil.copyfile(path, staging / name)
        # Publish the complete generated directory, not an overlay: a missing
        # input in the new HDI must never fall back to an older staged file.
        if output.exists():
            output.replace(previous)
        try:
            staging.replace(output)
        except OSError:
            if previous.exists():
                previous.replace(output)
            raise
    return archive.relative_to(extracted)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--require', nargs='*', default=[])
    parser.add_argument('--music-catalog', type=Path, required=True)
    args = parser.parse_args()
    try:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        # Fresh extraction avoids selecting stale files from an earlier HDI.
        with tempfile.TemporaryDirectory(prefix='.hdi-', dir=args.output.parent) as directory:
            extracted = Path(directory)
            extract_hdi([str(args.image), '-o', str(extracted)])
            tracks = json.loads(args.music_catalog.read_text())['tracks']
            archive = stage_game_assets(extracted, args.output, args.require, tracks)
        print(f'TH01 game inputs staged from {archive} to {args.output}')
    except (OSError, ValueError) as error:
        parser.exit(1, f'error: {error}\n')


if __name__ == '__main__':
    main()
