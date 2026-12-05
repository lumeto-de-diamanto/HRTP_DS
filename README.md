# Touhou Reiiden ~ The Highly Responsive to Prayers — DS port

A work-in-progress port of *Touhou Reiiden* (東方靈異伝 ～ The Highly Responsive to Prayers, 1997)
to the Nintendo DS, based on the game's fully decompiled source code at
[ReC98](https://github.com/nmlgc/ReC98) (`anniversary` branch).

## How to build

Requirements:

* G++ with C++17 support
* GNU Make 4.3 or newer
* Python 3.11 or newer, with NumPy and Pillow installed
* The Wonderful Toolchain package manager
  [(instructions)](https://wonderful.asie.pl/wiki/doku.php?id=getting_started)
* BlocksDS [(instructions)](https://blocksds.skylyrac.net/docs/setup/)
* An .hdi image containing HRtP, placed into `assets/th01.hdi`
* PC-98 drum samples in `assets/` as .wav files (`2608_bd.wav`, `2608_sd.wav`, `2608_top.wav`,
  `2608_hh.wav`, `2608_tom.wav`, and `2608_rim.wav`, case-insensitive).
* A PC-98 font file, placed into `assets/font.bmp` (must be a 2048×2048, 1-bit PC-98 sheet)

Once everything is set up, simply type:

```bash
make
```

The build produces two ROMs:

* **`hrtp_ds_emulator.nds`** — Slot-1 EEPROM saving, with no SD image required.
* **`hrtp_ds_flashcart.nds`** — FAT-file saving through the flashcart's DLDI driver.

**Don't run the emulator ROM on a physical flashcart or unrelated cartridge.**
It deliberately accesses cartridge backup memory.

To repeat a fully cold build in a disposable copy, `make clean assets-clean`
removes both compiled outputs and extracted/converted assets, then `make` rebuilds
them. These clean targets retain source dependencies and raw input files.

The separate music test ROM can also be built with `make native-audio`.

## Screenshots

![Screenshot 1](images/image1.png)
![Screenshot 2](images/image2.png)

## Checks

* `make test` — final-game gameplay/physics, controls, resource/error handling,
  audio runtime behavior, title/Continue/ending handoffs, score storage/input/layout
  and failure recovery, and targeted kanji/Sariel intro regressions.
* `make sanitize` — the portable behavior checks under AddressSanitizer/UBSan.
  Fixed-address ARM7 service and music-adapter models run in normal mode only.
* `make check-release` — build both gameplay ROMs and verify their boot headers,
  executable/memory ranges, required resources and audio-container bounds.

For focused host runs, append `TEST_SUITE=gameplay`, `graphics` or `audio` to
`make test` or `make sanitize` (the default is `all`). `HOST_CXX` selects the host
compiler. Host compilation units and executables are
content-cached under `build/`; a changed source/header recompiles only affected
units. Compiler/flag changes and corrupt objects invalidate reuse. Assertions
still run every time: test results are never cached. `make clean` clears the cache.

## Current status

* [x] Display
  * [x] Bullets
  * [x] Lasers, thin and thick
  * [x] Missiles
  * [x] Bitmap background
  * [x] Tiles, turrets and barriers
  * [x] HUD
    * [x] Top screen HUD
    * [x] Bottom screen HUD
  * [x] Orb and boss arrows
  * [x] Font
* [x] Core gameplay
  * [x] Player controls
  * [x] Orb
  * [x] Bombs
  * [x] Damage and game over
  * [x] Pause screen
  * [x] Stage results
* [x] Music and SFX engine
  * [x] Music
  * [x] SFX
* [x] Bosses
  * [x] SinGyoku
  * [x] YuugenMagan
  * [x] Mima
  * [x] Elis
  * [x] Kikuri
  * [x] Sariel
  * [x] Konngara
* [ ] Other screens
  * [x] Start-up screen
  * [x] Title screen and menu
  * [x] Round results
  * [x] Endings and credits
  * [x] Score table/game over and name registration
  * [x] Game results
  * [ ] Language select
* [x] Miscellanea
  * [x] Icon
  * [x] Smooth transitions (transitions to be added as scenes are added)
    * [x] Between two regular stages
    * [x] From a regular stage to a boss stage
    * [x] From boss defeat results to regular stage
    * [x] From game over screen to regular stage
    * [x] From game over screen to boss stage
    * [x] From main menu to game
    * [x] Startup
* [ ] Languages
  * [x] Japanese
  * [ ] English

## Layout

* `source/engine/` — game logic (ported from ReC98 `th01/`, kept verbatim
  where validated)
* `source/platform/` — DS hardware layer (OAM renderers, tile/canvas/text
  layers, subscreen HUD, menus)
* `source/main.cpp` — entry point and the game loop
* `tools/` — asset converters, native audio tooling, local source dependencies
* `tests/` — code and asset tests
* `assets/` — original game data, plus extracted and converted assets
* `arm7/` — various ARM7-related BlocksDS services
* `native_audio/` — native DS music and SFX driver

## Controls

Current controls:
* **Left/Right** — move Reimu; **A** — swing gohei; **B** — shoot ofuda
  (and serve the orb at the start of a card stage)
* **X** or **Y**, or **A + B twice** — bomb.
* **START** — pause/resume.
* **SELECT + d-pad** — dev stage navigator (←/→: stage, ↑/↓: scene)

* **SELECT + A/B** — preview Makai's good/bad ending during gameplay.
* **SELECT + X/Y** — preview Jigoku's good/bad ending during gameplay.
* **SELECT + L** — preview results using the current run's statistics.
* **SELECT + R** — preview the next of all 18 original verdict titles with sample statistics.

## AI disclaimer

AI assistance is used throughout this codebase (tooling, engine, and platform
layers).

## Special thanks

### Original game and restoration

* **ZUN / ZUN Soft** — for *The Highly Responsive to Prayers*, its game design,
  artwork and music, and Touhou Project itself.
* **Nmlgc and the [ReC98](https://github.com/nmlgc/ReC98) contributors** — for
  the complete HRtP decompilation, documentation and `anniversary` fixes on
  which this port is based.
* **A. Koizuka and the master.lib contributors** — for the original PC-98
  support library, including the integer trigonometry ported through ReC98.
* **Regulus** — for the original [MDRV2 music system](https://www.vector.co.jp/soft/dos/art/se018677.html)
  and the audio format used by HRtP.

### Nintendo DS development

* **Antonio Niño Díaz and all the [BlocksDS](https://blocksds.skylyrac.net/)
  contributors** — for the SDK, project templates and NitroFS tutorial.
* **Michael Noland (joat), Jason Rogers (dovoto), Dave Murphy (WinterMute),
  Michael Chisholm (Chishm), and the libnds contributors** — for the DS
  hardware, filesystem and system libraries underlying the port.
* **ChaN** — for FatFs, used by the SDK's filesystem support.
* **Stephen Stair (sgstair), Dave Murphy, Max Thomas (ShinyQuagsire), Antonio
  Niño Díaz, and the DSWiFi contributors** — for the library used by the ARM7 core.
* **Adrian “asie” Siekierka and the [Wonderful Toolchain](https://wonderful.asie.pl/)
  contributors** — for the toolchain and development environment.
* **Martin Korth** — for [GBATEK](https://problemkaputt.de/gbatek.htm), the hardware
  reference used during development.

### Audio and asset tools

* **Aaron Giles and the [ymfm](https://github.com/aaronsgiles/ymfm) contributors** —
  for the Yamaha sound cores used on the host to render instrument and SFX PCM.
* **Lmocinemod** — for [MDT Parsing Tools](https://github.com/Lmocinemod/MDTParsingTools),
  whose retained decoder and portamento maps are used by the native audio build.
* **HertzDevil** — for the original [MDRV2 MDT-to-MML unconverter](https://gist.github.com/HertzDevil/036304c692b0f26b7a9d7cfe1126a0ac)
  on which that decoder is based.
* **Kirinn Bunnylin / Mooncore** — for [SuperSakura](https://gitlab.com/bunnylin/supersakura)
  and the Pi decoder from which the GRP conversion tools were ported.
* **Yanagisawa** — for the original Pi image format and its documentation.
* **The GCC, GNU binutils, GNU Make, Python, NumPy and Pillow contributors** —
  for compilation, host-side asset tools and validation;
  **the FreeType and HarfBuzz contributors** — for font
  rasterization and shaping used to prepare the fixed bitmap artwork.

### Fonts

* **Yuji Kataoka, Kinuta Font Factory and the Yuji Project authors** — for
  [Yuji Syuku](https://github.com/Kinutafontfactory/Yuji), used for the icon
  ([SIL Open Font License 1.1](assets/licenses/Yuji-OFL.txt)).
* **Pablo Impallari, Rodrigo Fuenzalida and the Libre Bodoni Project Authors** —
  for [Libre Bodoni](https://github.com/googlefonts/Libre-Bodoni), adapted as the
  round-results bitmap serif
  ([SIL Open Font License 1.1](assets/licenses/LibreBodoni-OFL.txt)).
* **Adobe, Google, Red Hat, and the Noto/Liberation contributors** — for Noto
  Serif CJK JP and Liberation Sans Italic, used for hinted native-size title lettering
  ([SIL Open Font License 1.1](assets/licenses/TitleFonts-OFL.txt)).
* **Brian Swetland and Robey Pointer** — for the tiny 4×6 / Tom Thumb font
  underlying the 3×5 playfield text.
* **pk / PK** — for the [packed tiny font and retrieval routine](https://hackaday.io/project/6309-vga-graphics-over-spi-and-serial-vgatonic/log/20759-a-tiny-4x6-pixel-font-that-will-fit-on-almost-any-microcontroller-license-mit)
  from VGATonic; **Leonhard Seidel (CamelCaseName)** — for the
  [HUB75nano font adaptation](https://github.com/CamelCaseName/HUB75nano/blob/master/src/fonts/3x5font.h)
  used as this port's immediate reference.
