#!/usr/bin/env python3
"""Maintenance-only: rasterize title outlines at their final DS pixel sizes.

Normal builds use the checked-in PGM masters, not installed/system fonts.
"""
import argparse
import ctypes as C
from ctypes.util import find_library
from pathlib import Path

from PIL import Image


class Vector(C.Structure):
    _fields_ = [('x', C.c_long), ('y', C.c_long)]


class Generic(C.Structure):
    _fields_ = [('data', C.c_void_p), ('finalizer', C.c_void_p)]


class Bitmap(C.Structure):
    _fields_ = [('rows', C.c_uint), ('width', C.c_uint), ('pitch', C.c_int),
                ('buffer', C.POINTER(C.c_ubyte)), ('num_grays', C.c_ushort),
                ('pixel_mode', C.c_ubyte), ('palette_mode', C.c_ubyte), ('palette', C.c_void_p)]


class Slot(C.Structure):
    _fields_ = [('library', C.c_void_p), ('face', C.c_void_p), ('next', C.c_void_p),
                ('glyph_index', C.c_uint), ('generic', Generic), ('metrics', C.c_long * 8),
                ('linearHoriAdvance', C.c_long), ('linearVertAdvance', C.c_long),
                ('advance', Vector), ('format', C.c_uint), ('bitmap', Bitmap),
                ('bitmap_left', C.c_int), ('bitmap_top', C.c_int)]


class Face(C.Structure):
    _fields_ = [(name, C.c_long) for name in
                ('num_faces', 'face_index', 'face_flags', 'style_flags', 'num_glyphs')] + [
        ('family_name', C.c_char_p), ('style_name', C.c_char_p), ('num_fixed_sizes', C.c_int),
        ('available_sizes', C.c_void_p), ('num_charmaps', C.c_int), ('charmaps', C.c_void_p),
        ('generic', Generic), ('bbox', C.c_long * 4), ('units_per_EM', C.c_ushort)] + [
        (name, C.c_short) for name in ('ascender', 'descender', 'height', 'max_advance_width',
                                     'max_advance_height', 'underline_position', 'underline_thickness')] + [
        ('glyph', C.POINTER(Slot))]


def strip(text, path, width, height):
    """Native FreeType hinting + MONO target/rendering, never AA then threshold.

    Width/height are set on the outlines before grid-fitting. Pair kerning and
    the hinted advances are retained; the resulting bitmap is only ink-cropped.
    """
    ft = C.CDLL(find_library('freetype') or 'libfreetype.so.6')
    signatures = {
        'FT_Init_FreeType': [C.POINTER(C.c_void_p)],
        'FT_New_Face': [C.c_void_p, C.c_char_p, C.c_long, C.POINTER(C.POINTER(Face))],
        'FT_Set_Pixel_Sizes': [C.POINTER(Face), C.c_uint, C.c_uint],
        'FT_Get_Char_Index': [C.POINTER(Face), C.c_ulong],
        'FT_Get_Kerning': [C.POINTER(Face), C.c_uint, C.c_uint, C.c_uint, C.POINTER(Vector)],
        'FT_Load_Char': [C.POINTER(Face), C.c_ulong, C.c_int32],
        'FT_Done_Face': [C.POINTER(Face)], 'FT_Done_FreeType': [C.c_void_p],
    }
    for name, arguments in signatures.items():
        getattr(ft, name).argtypes = arguments
        getattr(ft, name).restype = C.c_uint if name == 'FT_Get_Char_Index' else C.c_int

    def check(error):
        if error:
            raise ValueError(f'FreeType error {error}: {path}')

    library, face = C.c_void_p(), C.POINTER(Face)()
    check(ft.FT_Init_FreeType(C.byref(library)))
    try:
        check(ft.FT_New_Face(library, str(path).encode(), 0, C.byref(face)))
        check(ft.FT_Set_Pixel_Sizes(face, width, height))
        dots, pen, previous = [], 0, 0
        for ch in text:
            index = ft.FT_Get_Char_Index(face, ord(ch))
            if not index:
                raise ValueError(f'Missing glyph {ch!r}: {path}')
            kerning = Vector()
            check(ft.FT_Get_Kerning(face, previous, index, 0, C.byref(kerning)))
            pen += kerning.x
            # FT_LOAD_RENDER | NO_BITMAP | MONOCHROME | TARGET_MONO.
            check(ft.FT_Load_Char(face, ord(ch), 4 | 8 | 4096 | (2 << 16)))
            glyph = face.contents.glyph.contents
            bitmap = glyph.bitmap
            if bitmap.rows and bitmap.pixel_mode != 1:  # FT_PIXEL_MODE_MONO
                raise ValueError('FreeType did not return a monochrome bitmap')
            for y in range(bitmap.rows):
                row = y if bitmap.pitch >= 0 else bitmap.rows - y - 1
                for x in range(bitmap.width):
                    if bitmap.buffer[row * abs(bitmap.pitch) + x // 8] & (0x80 >> (x & 7)):
                        dots.append((pen // 64 + glyph.bitmap_left + x, y - glyph.bitmap_top))
            pen += glyph.advance.x
            previous = index
        left, top = min(x for x, _ in dots), min(y for _, y in dots)
        right, bottom = max(x for x, _ in dots), max(y for _, y in dots)
        result = Image.new('L', (right - left + 1, bottom - top + 1))
        for x, y in dots:
            result.putpixel((x - left, y - top), 255)
        return result
    finally:
        if face:
            ft.FT_Done_Face(face)
        ft.FT_Done_FreeType(library)


def pgm(image, path):
    pixels = list(image.getdata())
    text = 'P2\n# HRTP Title Lettering; hinted monochrome. See ../licenses/TitleFonts-OFL.txt\n'
    text += f'{image.width} {image.height}\n255\n'
    text += '\n'.join(' '.join(map(str, pixels[y:y + image.width]))
                      for y in range(0, len(pixels), image.width)) + '\n'
    path.write_text(text)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kanji-font', type=Path, required=True)
    parser.add_argument('--latin-font', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=Path('assets/fonts'))
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    pgm(strip('東方靈異伝', args.kanji_font, 44, 44),
        args.output / 'title_kanji.pgm')
    pgm(strip('The Highly Responsive to Prayers', args.latin_font, 9, 9),
        args.output / 'title_latin.pgm')


if __name__ == '__main__':
    main()
