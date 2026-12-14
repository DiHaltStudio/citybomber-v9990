# City Bomber for MSX + V9990

**Escape a crooked casino and race to the airport with the gang on your tail.**

An unofficial homage by **DiHalt Studio**, 2026, based on Konami's 1987 arcade game.

![City Bomber on MSX, from city streets and tall grass to the ranch](docs/img/hero.png)

## Version 1.0

See the [v1.0 release notes and manual downloads](https://github.com/DiHaltStudio/citybomber-v9990/releases/tag/v1.0).

- [English manual (PDF)](docs/manual/manual-en.pdf)
- [Manual en español (PDF)](docs/manual/manual-es.pdf)

## Playing on MSX

The MSX version uses a **4 MiB ASCII16 MegaROM**, a V9990 video cartridge and a MoonSound-compatible OPL4 cartridge with 512 KiB of sample SRAM. The startup credits and version number appear on the MSX video output. The title screen and the game appear on the V9990 output.

On an MSX turbo R, the cartridge switches to R800 mode after loading the audio. Hold **R** at startup to play in Z80 mode.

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

## Source and build

The repository includes the Z80 source and asset script for the stand-alone P1 prototype. Run `make` to build its demonstration cartridge. The [build guide](docs/BUILDING.md) explains the tools and the extra inputs used by the full development build.

### Repository layout

| Path | Contents |
| --- | --- |
| [src/](src/) | Z80 source for the V9990 P1 demonstration |
| [tools/](tools/) | Generator for the demonstration graphics |
| [docs/BUILDING.md](docs/BUILDING.md) | Build commands, tools and inputs |
| [docs/DESIGN.md](docs/DESIGN.md) | Display, memory, sound and startup architecture |
| [docs/manual/](docs/manual/) | Illustrated English and Spanish manuals |
| [docs/img/](docs/img/) | Screenshots from the MSX version |

## Credits and rights

Konami created the original City Bomber in 1987. The MSX version is an unofficial homage by DiHalt Studio. City Bomber and its original artwork and audio belong to their respective rights holders.
