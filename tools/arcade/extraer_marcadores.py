"""Extract the red time digits and blue result letters from evaluated World-set sprites."""
import struct
import sys
import zlib
from pathlib import Path

from exportar import palette_rgb, sprite_records

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "v9990"))
from arcade_art import pattern_sheet

DIGITS = tuple(range(0, 20, 2)) + (30,)
BLUE = tuple(range(0, 20, 2)) + (36, 62, 60, 74, 70, 42, 80, 72, 50, 58)


def extract(dump, output):
    sprites = {row[0]: row for row in sprite_records((dump / "6742-sprites.bin").read_bytes())}
    if sprites[147][2:6] != (30, 8, 8, 15) or sprites[149][2:6] != (36, 8, 8, 9):
        raise ValueError("Expected the red colon and the first blue B in the bonus panel")
    chars = (dump / "6742-chars.bin").read_bytes()
    palette = palette_rgb((dump / "6742-palette.bin").read_bytes())
    inks = (9, 10, 11, 14)
    colors = bytes(channel >> 3 for bank in (15, 9) for ink in inks
                   for channel in palette[16 * bank + ink])
    tiles = []
    for box, size, letters, first in ((24, 21, DIGITS, 3), (16, 16, DIGITS, 3),
                                      (8, 8, DIGITS, 3), (16, 16, BLUE, 7)):
        remap = dict(zip(inks, range(first, first + 4)))
        remap[0] = 0
        for code in letters:
            packed = chars[code * 32:code * 32 + 32]
            raw = [n for b in packed for n in (b >> 4, b & 15)]
            for y in range(0, box, 8):
                for x in range(0, box, 8):
                    tile = bytearray(64)
                    for dy in range(8):
                        for dx in range(8):
                            sx, sy = x + dx, y + dy
                            if sx < size and sy < size:
                                tile[dy*8+dx] = remap[raw[(sx*8//size)*8+7-sy*8//size]]
                    tiles.append(bytes(tile))
    # Spare tiles 330..347 in the original result sheet. LAP and the time
    # equation use unscaled native glyphs, including its seconds sign.
    small = (30, 56, 34, 64, 42, 60, 58, 82, 72, 50, 36, 62, 74, 70, 98, 100, 88, 116)
    for code in small:
        packed = chars[code*32:(code+1)*32]
        raw = [n for b in packed for n in (b >> 4, b & 15)]
        tiles.append(bytes(remap[raw[x*8+7-y]] for y in range(8) for x in range(8)))
    sheet = pattern_sheet(tiles)
    if len(sheet) != 8192:
        raise ValueError("Unexpected panel pattern count")
    output.write_bytes(zlib.compress(colors + sheet, 9))


if __name__ == "__main__":
    extract(Path(sys.argv[1]), Path(sys.argv[2]))
