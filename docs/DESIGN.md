# MSX and V9990 design

## Cartridge and memory

The cartridge is a 4 MiB ASCII16 image. Bank zero supplies the fixed
`$4000–$7FFF` engine. Writes to `$7000` select the bank visible at
`$8000–$BFFF`. `v9990/arcade/pack.py` starts its data at bank one and emits
assembler symbols plus loader descriptors for bank/address/length runs.
Bank 255 carries the mapper signature used during startup.

Code copied to RAM can select data banks without paging out its own
instructions. `ActorLogic` and `PlayerArt` are explicit code reservations,
not empty data. Panel, rendering and audio routines share the page-2 mapper
window; a caller must not keep pointers into it across an ownership change.

Working RAM starts at `$C000`. The fixed engine defines the common fields;
included modules define their additional state. Examples:

| Address | Ownership |
| --- | --- |
| `$C000` | Game-over timer |
| `$C001` | Main scene/phase |
| `$C004` | Player screen X |
| `$C006` | Travelled distance |
| `$C013` | Startup Z80/R800 choice |
| `$C040` | HUD staging buffer |
| `$C080` | Stage and road bank selectors |
| `$C300` | Visible car records |
| `$C400` | Sprite attribute staging |

Use the assembler symbols rather than hard-coding these addresses in new
code. The assembler listing supplies the complete map.

## Display pipeline

- **Plane A:** road, terrain and background scenery.
- **Plane B:** fixed status bar.
- **Sprites:** player, traffic, weapons and active stage actors.
- **Four P1 palettes:** stage background, player, HUD and title/scene content;
  individual phases also install actor-specific colors.

The playfield is 256×204, with eight lower scanlines reserved for the HUD.
Most courses contain up to 768 pixels of world width. Two 512×256 pages
share the middle strip so that the horizontal camera can cross between
world sections without losing the common scenery.

The build deduplicates road rows and arranges 128-byte cached name-table
rows so that they never cross an ASCII16 bank boundary. At runtime, the
engine streams newly exposed rows and updates the scroll registers. Dense
hedges can remain in the background until an interaction promotes them to
sprites.

Game logic builds the next frame's state in RAM. The VBlank publication
path commits scroll, pattern changes, SAT and HUD in a controlled order.
The mapper window, V9990 register selector and VRAM address counter are
shared hardware state; uploads cannot be interrupted by another writer.
`DI`/`EI` do not nest. Helpers must preserve their caller's interrupt contract.

## Gameplay and stages

The Z80 implements driving, jumping, weapons, collision response, traffic,
scoring and scene transitions. It reads converted tables, not 68000 opcodes.
Driving and steering use eight fractional bits. Each stage has its own road,
terrain, traffic, palette and actor records.

| Stage | Gate distance |
| --- | ---: |
| City qualifying | 32,512 px |
| Country roads | 29,440 px |
| Freeway | 12,800 px |
| Volcano | 38,656 px |
| Ranch and airport | 39,168 px |

After a gate, the road stops while the car continues through its exit.
The panel converts remaining time into points and prepares the next limit.
The airport sequence leads to the following lap without resetting points.

## Audio

MoonSound uses converted OPL4 command streams and a 521,078-byte gameplay
sample bank. Five concurrent software streams cover music, FM/engine
effects, PCM effects, SCC-derived effects and the player's wreck.
`audio_pack.py` restricts each stream to its assigned wave slots and rejects
cross-stream ownership violations.

The audio player owns the mapper window only between complete graphics
operations. Stream pointers contain both bank and `$8000`-window address.
The packer preserves VGM waits and explicit loop pointers across banks.
The studio opening has its own bitmap, sample image and score.

## Startup and presentation

The startup panel initializes MSX text output, suppresses the BIOS keyboard
click, checks mapper bank 255 and reports `V9990 found!` or
`V9990 NOT found!`. This is the deliberate pre-takeover use of MSX video.
The studio opening, interlaced B3 cover, title and game use V9990.

On a turbo R the cartridge enables R800 after audio initialization unless
**R** is held at startup. The Z80 path reduces volcanic rock-launch attempts
by one quarter. Other CPU-dependent rendering choices are local to the
sprite and upload routines.

## Original-data boundary

Native arcade data are rebuilt privately from the user's World set.
Extraction scripts execute the original CPUs through MAME; conversion
scripts produce P1 graphics, Z80 tables and OPL4 streams. The repository
contains neither the original chips nor native captures or disassemblies.
See [BUILDING.md](BUILDING.md) for the inputs and generated directories,
and [SOURCE_GUIDE.md](SOURCE_GUIDE.md) for module entry points.
