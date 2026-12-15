# Building City Bomber for MSX + V9990

## Requirements

| Tool/input | Purpose |
| --- | --- |
| GNU Make | Build targets |
| Python 3.9 or newer | Extraction orchestration, conversion and packaging; standard library |
| SJASM 0.42c (`sjasm`, not sjasmplus) | Z80 assembly |
| FFmpeg | Image and animation conversion |
| MAME 0.286 (`mame`) | Execute the original arcade CPUs for extraction |
| City Bomber **World** `citybomb.zip` | User-supplied original chips |
| Tectonic | Optional: rebuild the manual PDFs |
| Pillow and DejaVu Sans fonts | Optional: regenerate manual illustrations |
| openMSX, GFX9000 and MoonSound extensions | Optional: play the ROM |

The cartridge requires 64 KiB of MSX RAM, V9990 and an OPL4 cartridge with
512 KiB sample SRAM. The cartridge image uses the ASCII16 mapper and 256
16 KiB banks. It does not contain MSX BIOS, MoonSound system ROMs or other
third-party system software.

## Original arcade input

The original game, native RAM dumps, arcade screenshots, INP recordings and
byte-for-byte arcade disassemblies are not included. Supply the World set,
not the Japanese variant. The extractor reads these ten chips:

| Chips | Role |
| --- | --- |
| `787-g10.15k`, `787-g09.15h` | Low 68000 program and data, interleaved |
| `787-g04.13f`, `787-g03.13d` | High 68000 data, interleaved |
| `787-g08.15f`, `787-g07.15d` | Graphics data |
| `787-e06.14f`, `787-e05.14d` | Graphics data |
| `787-e02.4h` | Z80 sound program |
| `787-e01.1k` | PCM sample data |

[`assets/original-roms.json`](../assets/original-roms.json) identifies each
uncompressed chip by SHA-256; zip compression, file order and zip timestamps
do not matter. Renaming a different set does not make it compatible.

Place the zip at `../arcade/citybomb.zip`, or pass its path explicitly.
The extractor rejects missing or mismatching input rather than substituting
placeholder data. Keep your original archive outside the checkout.

## Quick start

```sh
make ORIGINAL=/path/to/citybomb.zip
make release VERSION=v1.0.1
```

Output: `v9990/build/arcade/citybomber.rom` (4,194,304 bytes).
The first build executes multiple headless MAME passes. Subsequent builds
reuse native extraction results under `build/extraction/`.

Tool overrides:

```sh
make ORIGINAL=/path/to/citybomb.zip SJASM=/path/to/sjasm JOBS=2
make ORIGINAL=/path/to/citybomb.zip \
  MAME="flatpak run --filesystem=$PWD org.mamedev.MAME"
```

The common `mame` shell wrapper for `org.mamedev.MAME` is recognized
automatically. Flatpak must be able to read the original archive's location
as well as the checkout. Native MAME needs no Flatpak permissions.

Capture caches are bound to their Lua sources and compiled input timelines.
Changing either invalidates the corresponding cache. Use `make clean` before
changing the extraction environment or replacing MAME.

## What a full build does

1. Read and hash all ten original chips.
2. Compile the two player-control CSV timelines into transient MAME input
   files. These timelines contain input-port values, not game memory.
3. Execute MAME 0.286 with video/audio devices disabled and isolated settings.
   Lua extractors read the original character RAM, maps, palettes, evaluated
   sprites and sound-chip writes at their designated frames.
4. Reconstruct the five world maps and terrain masks; export TMX maps and
   tile atlases to `original/referencia/mundo/`. Rebuild player poses,
   equipment, actors, opening/ending animations, and OPL4 samples and streams.
5. Convert those private native inputs to P1 patterns, palettes, cached map
   rows and cartridge records under `v9990/build/arcade/`.
6. Assemble the banked startup/results panel; pack data into ASCII16 banks,
   emitting symbols and bank/address/size descriptors.
7. Assemble the fixed engine and its banked code, combining them with the
   packed data into the final cartridge.

Generated native resources remain in `v9990/recursos/`; captures, maps and
temporary original program images are also ignored. Do not add those
directories to a source commit.

## Targets

| Target | Result |
| --- | --- |
| `make` / `make arcade` | Full game cartridge |
| `make assets` | Original-data extraction and conversion inputs |
| `make prototype` | Independent 16 KiB demo at `build/p1-probe.rom`, no originals |
| `make manual` | `docs/manual/manual-en.pdf` and `manual-es.pdf` |
| `make manual-images` | Manual artwork from `docs/manual/manual.json` |
| `make release VERSION=v1.0.1` | ROM, both PDFs, game zip and SHA-256 manifest |
| `make run` | Run downloaded/built ROM on `C-BIOS_MSX1` |
| `make run-turbor` | Run downloaded/built ROM on `Panasonic_FS-A1GT` |
| `make clean` | Remove generated data, preserving originals and release files |
| `make check-tools` | Host-side input compiler and packaging checks, no emulator |
| `make help` | Print target summary |

`make run*` does not invoke extraction or assembly. It selects
`release/City-Bomber-v9990.rom` when present, otherwise the built ROM. It forces
`ASCII16` and enables GFX9000 and MoonSound. These are interactive play targets;
ordinary builds and release packaging never launch openMSX.

## Manuals and release files

The LaTeX roots are `docs/manual/manual-en.tex` and `manual-es.tex`. They share
`manual.tex`, localized fragments, `meta.tex` and the tracked illustrations.
Tectonic may need network access for its initial TeX bundle download.
Rebuilding PDFs does not require the original arcade set.

`make manual-images` reads only the tracked images in `docs/manual/source/`.
The optional `vehicle_icons.py` helper reads the built cartridge's pattern
files; run it only after building the full game.

Release packaging copies the existing bilingual PDFs and the assembled ROM
into `release/`. The versioned zip contains only the cartridge and those two
manuals. Zip entry timestamps and permissions are fixed. A SHA-256 manifest
covers the three deliverables and the zip. Files in `release/` are not tracked;
they are intended as GitHub release attachments.

The GitHub-generated “Source code” archives contain the files at the selected
tag, not the files attached separately to a release. Create future release tags
on the source commit that contains the complete build.
