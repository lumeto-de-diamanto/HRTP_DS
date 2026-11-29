"""Storage-independent fingerprint of the user-approved native arrangement.

Sample indices and offsets may change when unused samples are removed. Audible
FM/SSG PCM, tuning, loops, envelopes, event controls, timing and gains may not.
Caller-supplied percussion is validated independently against the selected WAVs.
"""
import hashlib
import io
import json
import math
from functools import lru_cache
from pathlib import Path
import struct
import wave


def fingerprint(blob, *, replaceable_rhythm=False):
    h = struct.unpack_from('<8s14I', blob)
    assert h[0] == b'HRNSQ01\0' and h[1] == 1 and h[2] == len(blob)
    samples = []
    for i in range(h[3]):
        p = h[6] + i * 64
        offset, size = struct.unpack_from('<II', blob, p)
        samples.append(hashlib.sha256(blob[p + 4:p + 64] + blob[offset:offset + size]).hexdigest())
    tracks = []
    attacks = 0
    for slot in range(h[4]):
        source, _, first, count, loop_index, loop_tick, end_tick, _ = struct.unpack_from('<8I', blob, h[7] + slot * 32)
        events = []
        for i in range(count):
            tick, op, s, a, b, c = struct.unpack_from('<IBBHII', blob, h[8] + (first + i) * 16)
            sample = None
            if op == 1:
                sample = samples[b & 65535]
                b >>= 16
                if replaceable_rhythm and slot >= 9:
                    # These two input-dependent fields are checked against the
                    # actual WAV below, not ignored or taken from a manifest.
                    sample = f'caller-rhythm-{slot-9}'
                    b = 0
                attacks += 1
            events.append([tick, op, s, a, b, c, sample])
        tracks.append([source, slot, loop_index, loop_tick, end_tick, events])
    data = dict(timing=h[10:14], gain=blob[h[14]:h[14] + 288].hex(), tracks=tracks)
    return dict(sha256=hashlib.sha256(json.dumps(data, separators=(',', ':')).encode()).hexdigest(),
                first_pass_attacks=attacks)


DRUMS = ((36, 'BD'), (38, 'SD'), (46, 'TOP'), (42, 'HH'), (48, 'TOM'), (37, 'RIM'))


@lru_cache(maxsize=24)
def _reference_pcm(raw):
    """Independent WAV/box-average oracle; never call the production importer.

    Cache computed reference data by full input bytes, not timestamps or outcomes.
    Sum interleaved integer channels before averaging instead of constructing the
    importer's floating-point mono array. All rounding is nearest/even.
    """
    with wave.open(io.BytesIO(raw), 'rb') as stream:
        channels, width, rate, count, compression, _ = stream.getparams()
        if channels not in (1, 2) or width not in (1, 2) or compression != 'NONE':
            raise ValueError('invalid rhythm PCM format')
        if not 4000 <= rate <= 192000 or not 16 <= count <= rate*8:
            raise ValueError('invalid rhythm rate/length')
        frames = stream.readframes(count)
    if len(frames) != count*channels*width:
        raise ValueError('truncated rhythm WAV')
    values = (struct.unpack('<' + 'h'*(len(frames)//2), frames) if width == 2
              else tuple((v-128)*256 for v in frames))
    output_rate = min(rate, 32768)
    length = count*output_rate//rate
    pcm = bytearray()
    for i in range(length):
        first, last = i*count//length, (i+1)*count//length
        last = max(first+1, last)
        value = round(sum(values[first*channels:last*channels]) / ((last-first)*channels*256))
        pcm.append(max(-128, min(127, value)) & 255)
    if not any(pcm):
        raise ValueError('silent rhythm WAV')
    pcm.extend(bytes(max(0, 16-len(pcm))))
    pcm.extend(bytes(-len(pcm) % 4))
    return output_rate, bytes(pcm)


def rhythm_reference(directory):
    directory = Path(directory)
    result = {}
    for key, name in DRUMS:
        matches = [p for p in directory.iterdir() if p.is_file()
                   and p.name.casefold() == f'2608_{name}.wav'.casefold()]
        if len(matches) != 1:
            raise ValueError(f'ambiguous/missing rhythm input: {name}')
        rate, pcm = _reference_pcm(matches[0].read_bytes())
        result[key] = dict(name=name, rate=rate, pcm=pcm)
    return result


def check_rhythm(blob, reference):
    """Check every rhythm NOTE's binding, descriptor, PCM and hardware timer."""
    h = struct.unpack_from('<8s14I', blob)
    for slot in range(9, h[4]):
        if slot >= 15:
            raise ValueError('unexpected native rhythm slot')
        key, name = DRUMS[slot-9]
        drum = reference[key]
        c5 = round(drum['rate'] * 2**((60-key)/12))//4*4
        period = math.floor(16756991/(c5 * 2**((key-60)/12)) + 0.5)
        _, _, first, count, _, _, _, _ = struct.unpack_from('<8I', blob, h[7]+slot*32)
        for i in range(count):
            _, op, actual_slot, note, sample, _ = struct.unpack_from('<IBBHII', blob, h[8]+(first+i)*16)
            if actual_slot != slot:
                raise ValueError('rhythm event slot mismatch')
            if op != 1:
                continue
            index, timer = sample & 65535, sample >> 16
            if note != key or timer != period or index >= h[3]:
                raise ValueError(f'rhythm binding/timer mismatch: {name}')
            p = h[6]+index*64
            offset, size = struct.unpack_from('<II', blob, p)
            expected = struct.pack('<5I32s6BH', len(drum['pcm']), 0, 0, c5, 0,
                                   f'YM2608 {name}'.encode(), *([0]*6), 0)
            if blob[p+4:p+64] != expected or offset < h[9] or offset+size > len(blob):
                raise ValueError(f'rhythm sample descriptor mismatch: {name}')
            if blob[offset:offset+size] != drum['pcm']:
                raise ValueError(f'rhythm PCM does not match selected WAV: {name}')


def validate_playback(blob, manifest):
    directory = Path(__file__).with_name('testdata')
    approved = json.loads((directory / 'approved_soundtrack.json').read_text())['tracks'][manifest['track']]
    core = json.loads((directory / 'approved_soundtrack_core.json').read_text())
    if (hashlib.sha256(Path(manifest['source']).read_bytes()).hexdigest() != manifest['source_sha256']
            or manifest['source_sha256'] != approved['source_sha256']):
        raise ValueError('stale or unapproved musical source')
    if fingerprint(blob, replaceable_rhythm=True) != core['tracks'][manifest['track']]:
        raise ValueError('approved arrangement/FM/SSG/timing/gain changed')
    reference = rhythm_reference(manifest['rhythm']['directory'])
    check_rhythm(blob, reference)
    identity = {v['name']: dict(rate=v['rate'], pcm_sha256=hashlib.sha256(v['pcm']).hexdigest())
                for v in reference.values()}
    if identity == core['canonical_rhythm']:
        # Keep the original, unmodified full audible golden for its input set.
        expected = {key: approved[key] for key in ('sha256', 'first_pass_attacks')}
        if fingerprint(blob) != expected:
            raise ValueError('approved canonical audible playback changed')
