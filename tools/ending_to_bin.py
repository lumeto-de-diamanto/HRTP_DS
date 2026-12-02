#!/usr/bin/env python3
"""Fit every complete 320x200 ending picture to 256x160, without cropping."""
import argparse
from pathlib import Path
import struct

import numpy as np
from PIL import Image
from grp_to_bin import decode_grp
from nitro_error_to_h import resize_indices


def unchanged_footprints(base, frame, output_size):
    """Match the ENTIRE cubic source footprint, not just the nearest pixel.

    At this 0.8 scale bicubic antialiasing has a 2.5-source-pixel radius.
    Restoring only a center/2x2 sample would also freeze pixels whose neighbors
    genuinely changed. Integral rectangles keep the support comparison bounded
    and cheap, including the truncated kernels at the picture's edges.
    """
    source_height, source_width = base.shape
    width, height = output_size

    def bounds(source, target):
        scale = source / target
        support = 2 * max(1, scale)
        centers = (np.arange(target) + .5) * scale
        first = np.maximum(0, (centers - support + .5).astype(np.int32))
        last = np.minimum(source, (centers + support + .5).astype(np.int32))
        return first, last

    x0, x1 = bounds(source_width, width)
    y0, y1 = bounds(source_height, height)
    changed = np.pad((base != frame).astype(np.int32), ((1, 0), (1, 0))).cumsum(0).cumsum(1)
    counts = (changed[y1[:, None], x1] - changed[y0[:, None], x1]
              - changed[y1[:, None], x0] + changed[y0[:, None], x0])
    return counts == 0


def build(data):
    pixels, palette, shape = decode_grp(data)
    if shape != (400, 640):
        raise ValueError('expected a 640x400 sheet of four 320x200 ending pictures')
    sheet = Image.new('P', (640, 400))
    sheet.putdata([pixel for row in pixels for pixel in row])
    packed = bytearray()
    sources, frames = [], []
    for quarter in range(4):
        x, y = (quarter % 2) * 320, (quarter // 2) * 200
        # Same categorical cubic coverage + Floyd-Steinberg pipeline as the
        # embedded NitroFS illustration. Resize each FULL quarter, not its ink
        # bounds: composition, edges and aspect ratio are preserved.
        picture = sheet.crop((x, y, x + 320, y + 200))
        source = np.asarray(picture)
        indices = np.array(resize_indices(picture, (256, 160)), dtype=np.uint8).reshape(160, 256)
        # As with Mima's body cels: dither normally, then reuse the canonical
        # result wherever the composited source did not change. Compare every
        # earlier cel, so pairs1/2 remain stable even when they differ from0.
        for base, previous in zip(sources, frames):
            same = unchanged_footprints(base, source, (256, 160))
            indices[same] = previous[same]
        sources.append(source)
        frames.append(indices)
        flat = indices.reshape(-1)
        packed.extend((flat[0::2] | flat[1::2] << 4).tobytes())
    colors = [(r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) for r, g, b in palette]
    size = 24 + 32 + len(packed)
    return (struct.pack('<8s6HI', b'HREND1\0\0', 256, 160, 320, 200, 4, 4, size)
            + struct.pack('<16H', *colors) + packed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = build(args.input.read_bytes())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)


if __name__ == '__main__':
    main()
