# Building the V9990 prototype

This repository publishes the Z80 and V9990 P1 demonstration cartridge. It shows a vertically scrolling road, two tile planes, a fixed status bar and sprites. The Python script draws the demonstration graphics and writes the binary patterns and tile maps.

## Requirements

- GNU Make
- Python 3
- SJASM 0.42c

From the repository root, run `make`. The output is `build/p1-probe.rom`. The prototype uses its own generated graphics and needs no arcade files.

| File | Purpose |
| --- | --- |
| `src/p1-probe.asm` | V9990 setup, scroll, sprite table updates, VBlank and controls |
| `tools/probe_art.py` | Procedural P1 graphics, lookup tables and maps |
| `Makefile` | Generate assets and assemble the prototype cartridge |

## Full MSX cartridge build

The private development tree builds the full cartridge with `make arcade` and writes `v9990/build/arcade/citybomber.rom`. Its compilation uses Python 3, FFmpeg and SJASM. It has three stages:

1. Prepare MSX graphics and the status bar from the development assets.
2. Assemble the presentation bank, then pack the graphics, course data and OPL4 streams into 16 KiB cartridge banks.
3. Assemble the fixed boot and gameplay code and combine it with the banks into a 4 MiB ASCII16 image.

The full build consumes previously exported sprite sheets and metadata, graphics and course data, separate presentation art, and a prepared OPL4 sample bank and command streams. Supplying the arcade ROM set alone does not provide those inputs. The public Makefile builds the P1 prototype.
