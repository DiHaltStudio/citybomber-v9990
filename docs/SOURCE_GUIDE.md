# Source guide

## Build entry points

- `tools/prepare_original.py`: chip hashes, control input compilation,
  isolated MAME capture jobs and conversion ordering.
- `tools/inputs/*.csv`: player input-port changes for the two capture paths.
  `frame` is zero-based; `offset` addresses the driver's 82-byte input
  record; `value` is an unsigned little-endian port value. Offset `-1`
  marks the end. There are no pixels, sound samples or CPU memory in them.
- `tools/make_capture_input.py`: MAME 0.286 input serializer, using integer
  attoseconds so host floating-point rounding cannot alter frame timing.
- `tools/arcade/`: Lua memory/audio extractors and Python native-data
  conversion helpers. The temporary `original/herramientas` link preserves
  the extractor scripts' relative includes.
- `v9990/arcade_art.py`: player poses, title, palettes and stage scenery.
- `v9990/arcade/pack.py`: ASCII16 placement and generated assembler symbols.
- `v9990/arcade/game.asm`: full game's assembly root.
- `v9990/arcade/panel.asm`: banked startup, cover and score/result panel.

## Runtime modules

| Files under `v9990/` | Responsibility |
| --- | --- |
| `drive.inc`, `camera.inc`, `stage.inc` | Q8.8 movement, camera windows and stage state |
| `impact.inc`, `cliffs.inc`, `return_lane.inc` | Terrain probes, collisions and safe return |
| `enemy.inc`, `pursuit*.inc`, `police_logic.inc` | Traffic and specialist rival behavior |
| `trucks.inc`, `truck_logic.inc` | Multi-part tanker trucks |
| `shot.inc`, `bazooka.inc`, `pickup.inc` | Projectiles, explosions and equipment |
| `equipment_draw.inc`, `arcade/equipment_poses.inc` | Equipment sprite composition |
| `helicopter.inc`, `heli_logic.inc`, `heli_fall_draw.inc` | Helicopter, bombs and falling animation |
| `cows.inc`, `cow_scan.inc` | Cattle records, movement and contact |
| `roadside.inc`, `tree_logic.inc`, `ranch_decor.inc`, `grass.inc` | Scenery, trees and grass overlays |
| `freeway.inc`, `freeway_player.inc` | Freeway framing and player art |
| `volcan.inc`, `volcan_logic.inc` | Lava, vents and rocks |
| `ending.inc`, `stage-begin.inc`, `progress.inc` | Cutscenes, start signal and progress gauge |
| `arcade/audio.inc` | OPL4 detection, sample upload and concurrent streams |
| `arcade/studio.inc` | RAM-resident studio opening |

The similarly named Python modules convert or pack each subsystem's data.
They are host tools, not code that runs on the MSX.

## Reading the assembly

Assembly includes share one symbol namespace and the RAM definitions in
`game.asm`; they are not standalone modules. Comments beside local entries
describe specialized inputs and preservation rules. Unless stated otherwise,
assume AF, BC, DE and HL are scratch registers. Do not infer preservation
from one call site; inspect the callee and its complete helper chain.

`Boot` maps the cartridge window and initializes state. `Main` separates
logic from VBlank publication. `PanelSelect` transfers mapper ownership to
the panel. `Race` advances gameplay, and `Present` publishes the assembled
video state. Graphics descriptors can cross banks; cached road rows cannot.

The original 68000 addresses in comments identify the source routine/table
whose behavior a module follows. They are provenance annotations, not MSX
call targets. Numeric coordinates can use world, screen or native rotated
axes: retain the local unit/axis comments when changing them.

## Data contracts

`world_art.load_world()` returns RGB555 tiles and rows of tile IDs.
Stages 1, 2, 4 and 5 are 96 tiles wide; stage 3 wraps at 32 tiles.
Increasing row Y advances along the course. Terrain and lateral collision
masks are separate from the displayed quantized colors.

`pack.place()` reserves data and emits bank/window symbols. Its descriptors
are repeated byte-bank, word-address, word-length records terminated by a
zero bank. Bank-aligned resources and 128-byte cached rows have stronger
alignment requirements than ordinary descriptors.

`audio_pack.prepare_wave_writes()` works on VGM command bytes and explicit
cue ranges. It retains timing/loop boundaries while routing wave slots.
Never reuse a slot owned by another concurrent lane.

## Making changes

Keep gameplay changes separate from renderer changes. Rebuild original
inputs after changing a capture script, MAME version or input timeline.
Changing only MSX assembly should not require recapturing the arcade.
Generated `.lst`, `.bin`, `.rom`, native snapshots and extracted TMX/atlas
files belong in ignored directories, not source commits.
