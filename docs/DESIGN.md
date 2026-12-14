# MSX and V9990 design

## Public P1 prototype

The demonstration exposes the split between moving scenery and screen-space graphics. It builds from Z80 assembly and tiles drawn by a Python script.

| Component | Role |
| --- | --- |
| Plane A | Repeating road and scenery with vertical scroll |
| Plane B | Fixed status bar |
| Sprite table | Player and moving traffic demonstration |
| Z80 | Keyboard input, movement, collision checks and updates on vertical blank |

The Python script produces the tiles, tile maps, sprite patterns and HUD row before assembly. The assembly includes those binaries in a cartridge with an MSX startup header. See [Building the prototype](BUILDING.md).

## Full port architecture

The full port uses a 4 MiB ASCII16 cartridge. The Z80 runs the core from a fixed bank and selects other banks for compact track rows, tile data, sprite poses and audio. On an MSX turbo R, the cartridge switches to R800 following audio initialization unless the player holds **R** at startup.

- **Road and HUD.** Track rows stream into the V9990 map as the camera moves. The foreground plane carries the fixed HUD. Dense hedges can stay in the background until a vehicle or shot triggers their interaction.
- **Sprite poses.** The player and common actors use resident patterns. Curved roads, jumps and end-of-stage scenes select from pre-scaled sprites and glyphs. Display updates are published at vertical blank.
- **Audio.** Music and effects are stored as VGM command streams for the OPL4. PCM instruments and effects use MoonSound sample SRAM. The cartridge requires at least 512 KiB of sample SRAM.
- **Startup.** The MSX text output shows the credits, version and V9990 detection result. The opening and game use the V9990 output.
