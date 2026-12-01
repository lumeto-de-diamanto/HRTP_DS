# Round-results serif

`results_serif.bdf` is the fixed bitmap master for **HRTP Results Serif**, a
Libre Bodoni Bold derivative. Game/menu text still uses the selected `assets/font.bmp`;
the redrawn title lettering has its own fixed-size masters below.

* Source: [Libre Bodoni](https://github.com/googlefonts/Libre-Bodoni), by
  Pablo Impallari, Rodrigo Fuenzalida and the Libre Bodoni Project Authors.
* Input: Google Fonts `ofl/librebodoni/LibreBodoni[wght].ttf`, SHA-256
  `0d543665bd869819ffd7d46608804e245497ba835960832d44be89e561b0c717`.
* Weight 700, FreeType light auto-hinting and monochrome rasterization.
  Width/height are set **before** hinting; no rasterized pixels are stretched.
* Numerals: 24 x 21 pixels per em, centered in fixed 16 x 16 cells. All ten
  digits are 16 pixels high; ink widths are 11--15 pixels (the 1 stays narrower).
  One blank column prevents adjacent wide digits from joining. Fixed advances
  preserve rolling and right alignment.
* Labels: 20 x 20 pixels per em, HarfBuzz default shaping/kerning and normal
  proportional advances. Each complete string is precomposed, left-aligned
  in16-pixel-high strips, except the prompt's 24-row strip, which preserves
  the descender in “Key” at the same 20×20 ppem. Padding is only at the end
  and below the bitmap, never between letters.

The BDF contains ten ASCII numerals plus eight private-use strip glyphs:

| Encoding | Text |
| --- | --- |
| U+E000 | STAGE |
| U+E001 | COMPLETE |
| U+E002 | Time |
| U+E003 | Max Combo |
| U+E004 | Bomb/Life |
| U+E005 | Clear |
| U+E006 | Total |
| U+E007 | Hit A or B Key |

The BDF is the build input on purpose: no system font, installed FreeType,
HarfBuzz, network access or rasterizer-version-dependent output is needed to
build the game. `tools/results_serif_to_h.py` validates and packs its exact rows
and strip dimensions, padding 24-row data to two rows of 16×16 cells. It also
exports actual ink bounds for pixel-accurate centering. Runtime uses the existing
BG0 tiles and zipper compositor, not a font engine.

The results refinement centers the combined STAGE/number line and COMPLETE
independently on their visible ink; COMPLETE moves down exactly one pixel.
The full prompt is centered and keeps its bottom ink row at 190. Numerals,
other label pixels, tally positions and animation cadence are unchanged.

Copyright 2012 The Libre Bodoni Project Authors. The bitmap derivative remains
under the [SIL Open Font License 1.1](../licenses/LibreBodoni-OFL.txt).
The full notice is also included in the ROM at `licenses/LibreBodoni-OFL.txt`.

## Native title lettering

`title_kanji.pgm` and `title_latin.pgm` are hinted, monochrome, final-size bitmap
masters named **HRTP Title Lettering**, under the SIL Open Font License 1.1.
They contain only the displayed title strips, not a general-purpose font.

* Kanji: `東方靈異伝`, Noto Serif CJK JP Regular 2.002, 44 ppem. Source:
  [Noto CJK](https://github.com/notofonts/noto-cjk), Japanese face (index 0) of
  `NotoSerifCJK-Regular.ttc`. Copyright 2017–2023 Adobe.
* Latin: `The Highly Responsive to Prayers`, one line in Liberation Sans Italic,
  9 ppem, with the original small oblique sans-serif treatment in mind. Source:
  [Liberation Fonts](https://github.com/liberationfonts), `LiberationSans-Italic.ttf`.
  Copyright 2010 Google Corporation and 2012 Red Hat, Inc.
* Both use FreeType's native hinting with `FT_LOAD_TARGET_MONO`,
  `FT_LOAD_MONOCHROME` and `FT_LOAD_RENDER`; embedded bitmap strikes are disabled.
  This is true 1-bit rasterization after hinting, not thresholded antialiasing.
  Pair kerning and grid-fitted advances are retained, and ink is only cropped.
  No captured lettering is resized, stretched or dithered.
* The combined title is centered: kanji at (19,68), the single-line subtitle at
  (57,115), with a five-pixel gap. `tools/title_to_bin.py` adds a one-pixel opaque
  black border; the type itself remains unscaled, hinted and monochrome.
* These are freely licensed Mincho/oblique-sans alternatives, not exact
  identifications of the original logo's fonts. No MS Mincho is included.

Normal builds read the masters without system fonts, downloads or font-engine
dependencies. To deliberately regenerate them with FreeType and the above fonts:

```sh
python3 -B tools/title_lettering.py --kanji-font /path/to/NotoSerifCJK-Regular.ttc \
  --latin-font /path/to/LiberationSans-Italic.ttf
```

The license and notices are in `assets/licenses/TitleFonts-OFL.txt` and in the
ROM at `licenses/TitleFonts-OFL.txt`.