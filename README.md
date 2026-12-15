# City Bomber for MSX + V9990

**Escape a crooked casino and race to the airport with the gang on your tail.**

An unofficial homage by **DiHalt Studio**, 2026, based on Konami's 1987 arcade game.

![City Bomber on MSX, from city streets and tall grass to the ranch](docs/img/hero.png)

## Play it

Download **City-Bomber-v9990.rom** from the [Releases page](https://github.com/DiHaltStudio/citybomber-v9990/releases). It is a 4 MiB ASCII16 cartridge for an MSX with 64 KiB RAM, V9990 and MoonSound-compatible OPL4 with 512 KiB of sample SRAM.

- [English manual (PDF)](docs/manual/manual-en.pdf)
- [Manual en español (PDF)](docs/manual/manual-es.pdf)

## Playing on MSX

The MSX version uses a **4 MiB ASCII16 MegaROM**, a V9990 video cartridge and a MoonSound-compatible OPL4 cartridge with 512 KiB of sample SRAM. The startup credits and version number appear on the MSX video output. The title screen and the game appear on the V9990 output.

On an MSX turbo R, the cartridge switches to R800 mode after loading the audio. Hold **R** at startup to play in Z80 mode.

For openMSX, force the cartridge mapper:

```sh
openmsx -machine C-BIOS_MSX1 -ext gfx9000 -ext moonsound \
  -cart City-Bomber-v9990.rom -romtype ASCII16
```

Or put the downloaded ROM in `release/` and use `make run` or `make run-turbor`. These targets do not require the arcade originals or build tools.

| Action | Keyboard | Joystick 1 |
| --- | --- | --- |
| Start or skip the robbery | Enter | |
| Steer | Left / Right | Left / Right |
| Accelerate / ease off | Up / Down | Up / Down |
| Brake | Delete | |
| Jump while moving | Space | Button B |
| Fire | M | Button A |

## Screenshots

| Title screen | City qualifying |
| --- | --- |
| ![City Bomber title screen](docs/img/title.png) | ![Tanker truck on the city course](docs/img/camion-cisterna.png) |
| **Freeway** | **Ranch** |
| ![Helicopter over the freeway](docs/img/autopista-helicoptero.png) | ![Cattle crossing the ranch course](docs/img/rancho-vacas.png) |

![Firing the bazooka during the getaway](docs/img/bazoca.png)

## The getaway

Cross five courses and reach the airport with the loot. Destroy coloured cars to collect wings, a faster engine, a bazooka or circular saws. Extra bazookas add fragments and widen the blast. Extra saws extend their running time. Watch the clock and pick your line through the traffic.

## What is this?

This is a Z80 game engine for MSX, not an arcade emulator. It keeps the original five-course route, rivals, equipment, scoring and audio themes. The V9990 renders the road and scenery on plane A, a fixed HUD on plane B, and vehicles as sprites. Graphics are quantized and arranged for P1; the port adds an illustrated cover and DiHalt Studio opening. MoonSound plays converted music and effects. The turbo R path uses R800; the Z80 volcanic stage reduces rock-launch frequency.

The independent P1 demonstration is also retained as `make prototype`; it is not the full game.

## Building from source

The original arcade game is **not distributed**. Supply your own **City Bomber (World)** `citybomb.zip`. The required chip names and SHA-256 values are in [`assets/original-roms.json`](assets/original-roms.json).

Requirements: GNU Make, Python 3.9+, **SJASM 0.42c**, FFmpeg and **MAME 0.286**. MAME runs the original CPUs headlessly to extract the graphics, road data and audio; all native captures and generated inputs remain ignored. No separate asset dump or emulator save state is needed.

```sh
git clone https://github.com/DiHaltStudio/citybomber-v9990.git
cd citybomber-v9990
make ORIGINAL=/path/to/citybomb.zip
make release VERSION=v1.0.1
```

The cartridge is written to `v9990/build/arcade/citybomber.rom`. Extraction is cached under `build/extraction/`. `make manual` compiles both manuals with Tectonic; `make help` lists the other targets. See the [complete build guide](docs/BUILDING.md).

### Repository layout

| Path | Contents |
| --- | --- |
| [v9990/](v9990/) | Full Z80 engine and graphics/audio packers |
| [src/](src/) | Independent V9990 P1 demonstration |
| [assets/](assets/) | Presentation sources and original-chip checksum manifest |
| [tools/](tools/) | Original-data extraction, capture input compiler and release packager |
| [docs/BUILDING.md](docs/BUILDING.md) | Build commands, tools and inputs |
| [docs/DESIGN.md](docs/DESIGN.md) | Display, memory, sound and startup architecture |
| [docs/SOURCE_GUIDE.md](docs/SOURCE_GUIDE.md) | Module map, calling conventions and resource ownership |
| [docs/manual/](docs/manual/) | LaTeX sources, illustrations and English/Spanish PDFs |
| [docs/img/](docs/img/) | Screenshots from the MSX version |

## Make it better

Please improve the game if you feel so! Useful areas include Z80 sprite-upload costs, more editable graphics workflows, accessibility of the HUD, and clearer documentation of the banked routines. Keep changes to gameplay separate from renderer or build-tool changes.

## Credits and rights

Konami created the original City Bomber in 1987. This is an unofficial port made for study, preservation and homage by DiHalt Studio. City Bomber, its original artwork, music and trademarks belong to their respective rights holders; this project is not affiliated with Konami. Presentation artwork includes the original promotional cover, adapted for the MSX presentation and manual.

Build tools include SJASM, Python, GNU Make, FFmpeg and MAME; manual production uses LaTeX, Tectonic and Pillow. openMSX provides an MSX runtime with V9990 and MoonSound extensions.
